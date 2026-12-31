/*
 * uxagent.c — SSH agent client for Unix / macOS (the counterpart of windows/agent-client.c).
 *
 * Talks the agent protocol over the Unix-domain socket named by SSH_AUTH_SOCK - the agent the
 * user already runs (OpenSSH's ssh-agent, the macOS launchd agent, KeePassXC, 1Password,
 * Secretive, gpg-agent, ...). An agent is never started from here.
 *
 * A query is answered synchronously: agent_query() returns NULL with the reply in *out, which is
 * one of the two behaviours its contract allows (see ssh2_userauth_agent_query). The engine's
 * connect is a blocking call anyway, and there is no waitable-handle list on this port to hang an
 * asynchronous reader on (uxhandlewait.c). The wait is bounded: an agent may be asking its user
 * to confirm the use of a key (Touch ID, a hardware key, a dialog), so signing gets minutes, the
 * rest seconds.
 */
#include <errno.h>
#include <fcntl.h>
#include <poll.h>
#include <pthread.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>
#include <unistd.h>
#include <sys/socket.h>
#include <sys/stat.h>
#include <sys/un.h>

#include "putty.h"
#include "marshal.h"
#include "network.h"
#include "pageant.h" /* for AGENT_MAX_MSGLEN */
#include "ssh.h"
#include "puttyexp.h"

/* Which agent endpoint to talk to on Windows (Pageant vs the OpenSSH named pipe). TConfiguration
 * reads/writes it; on Unix there is one kind of endpoint, so the value is kept and not used. */
AuthAgentImplementation auth_agent_implementation = AAI_PAGEANT;

#define AGENT_CONNECT_TIMEOUT_MS 5000
#define AGENT_REPLY_TIMEOUT_MS 15000
#define AGENT_SIGN_TIMEOUT_MS 180000
#define SSH2_AGENTC_SIGN_REQUEST_ 13

/* The socket to use instead of $SSH_AUTH_SOCK (a setting of the application); empty = none. */
static pthread_mutex_t agent_mutex = PTHREAD_MUTEX_INITIALIZER;
static char agent_socket_override[4096];

void winscp_agent_set_socket(const char *path)
{
    pthread_mutex_lock(&agent_mutex);
    agent_socket_override[0] = '\0';
    if (path != NULL) {
        /* A path too long for a socket address is kept (cut): the setting then names no usable
         * socket, and the environment's agent - a different one - is not used in its place. */
        strncpy(agent_socket_override, path, sizeof(agent_socket_override) - 1);
        agent_socket_override[sizeof(agent_socket_override) - 1] = '\0';
    }
    pthread_mutex_unlock(&agent_mutex);
}

/* The socket path in effect; false when there is none (or it cannot be a socket address). */
static bool agent_socket_path(char *out, size_t size)
{
    const char *path;
    bool ok;
    pthread_mutex_lock(&agent_mutex);
    path = agent_socket_override[0] ? agent_socket_override : getenv("SSH_AUTH_SOCK");
    ok = (path != NULL) && (path[0] != '\0') && (strlen(path) < size);
    if (ok)
        strcpy(out, path);
    pthread_mutex_unlock(&agent_mutex);
    return ok;
}

/* For the log and for messages: the path in effect, or NULL. The caller frees it. */
char *winscp_agent_socket(void)
{
    char path[sizeof(((struct sockaddr_un *)0)->sun_path)];
    return agent_socket_path(path, sizeof(path)) ? dupstr(path) : NULL;
}

bool agent_exists(void)
{
    char path[sizeof(((struct sockaddr_un *)0)->sun_path)];
    struct stat st;
    /* A stale variable (the agent is gone) is common; do not announce an agent then. */
    return agent_socket_path(path, sizeof(path)) && (stat(path, &st) == 0) && S_ISSOCK(st.st_mode);
}

static int agent_remaining(const struct timespec *deadline)
{
    struct timespec now;
    long ms;
    clock_gettime(CLOCK_MONOTONIC, &now);
    ms = (long)(deadline->tv_sec - now.tv_sec) * 1000 + (deadline->tv_nsec - now.tv_nsec) / 1000000;
    return (ms > 0) ? (int)ms : 0;
}

static void agent_deadline(struct timespec *deadline, int ms)
{
    clock_gettime(CLOCK_MONOTONIC, deadline);
    deadline->tv_sec += ms / 1000;
    deadline->tv_nsec += (long)(ms % 1000) * 1000000;
    if (deadline->tv_nsec >= 1000000000) { deadline->tv_sec++; deadline->tv_nsec -= 1000000000; }
}

/* Wait until the socket is readable / writable; false on time-out or error. */
static bool agent_wait(int fd, short events, const struct timespec *deadline)
{
    for (;;) {
        struct pollfd pfd;
        int ms = agent_remaining(deadline), r;
        if (ms <= 0)
            return false;
        pfd.fd = fd; pfd.events = events; pfd.revents = 0;
        r = poll(&pfd, 1, ms);
        if (r > 0)
            return true;      /* readable, writable, or an error the next call reports */
        if (r == 0)
            return false;
        if (errno != EINTR)
            return false;
    }
}

static int agent_open(void)
{
    struct sockaddr_un addr;
    struct timespec deadline;
    int fd, flags;

    memset(&addr, 0, sizeof(addr));
    addr.sun_family = AF_UNIX;
    if (!agent_socket_path(addr.sun_path, sizeof(addr.sun_path)))
        return -1;

    fd = socket(AF_UNIX, SOCK_STREAM, 0);
    if (fd < 0)
        return -1;
    fcntl(fd, F_SETFD, FD_CLOEXEC);
    flags = fcntl(fd, F_GETFL, 0);
    fcntl(fd, F_SETFL, flags | O_NONBLOCK);
#ifdef SO_NOSIGPIPE
    { int one = 1; setsockopt(fd, SOL_SOCKET, SO_NOSIGPIPE, &one, sizeof(one)); }
#endif

    agent_deadline(&deadline, AGENT_CONNECT_TIMEOUT_MS);
    if (connect(fd, (struct sockaddr *)&addr, sizeof(addr)) != 0) {
        int err = 0;
        socklen_t len = sizeof(err);
        if ((errno != EINPROGRESS && errno != EINTR && errno != EAGAIN) ||
            !agent_wait(fd, POLLOUT, &deadline) ||
            getsockopt(fd, SOL_SOCKET, SO_ERROR, &err, &len) != 0 || err != 0) {
            close(fd);
            return -1;
        }
    }
    return fd;
}

agent_pending_query *agent_query(
    strbuf *query, void **out, int *outlen,
    void (*callback)(void *, void *, int), void *callback_ctx, struct callback_set *callback_set)
{
    struct timespec deadline;
    unsigned char *reply = NULL;
    size_t done, have = 0, want = 4, size = 0;
    int fd;
    (void)callback; (void)callback_ctx; (void)callback_set;

    *out = NULL;
    *outlen = 0;

    fd = agent_open();
    if (fd < 0)
        return NULL;

    strbuf_finalise_agent_query(query);
    /* byte 4 = the message type, after the length */
    agent_deadline(&deadline, (query->len > 4 && query->u[4] == SSH2_AGENTC_SIGN_REQUEST_) ?
                                  AGENT_SIGN_TIMEOUT_MS : AGENT_REPLY_TIMEOUT_MS);

    for (done = 0; done < query->len; ) {
#ifdef MSG_NOSIGNAL
        ssize_t n = send(fd, query->s + done, query->len - done, MSG_NOSIGNAL);
#else
        ssize_t n = send(fd, query->s + done, query->len - done, 0);
#endif
        if (n > 0)
            done += (size_t)n;
        else if (n < 0 && (errno == EAGAIN || errno == EWOULDBLOCK || errno == EINTR)) {
            if (!agent_wait(fd, POLLOUT, &deadline))
                goto failure;
        } else
            goto failure;
    }

    /* The reply: a 4-byte length, then that many bytes. *out is the whole thing. */
    while (have < want) {
        ssize_t n;
        if (size < want) {
            reply = sresize(reply, want, unsigned char);
            size = want;
        }
        n = recv(fd, reply + have, want - have, 0);
        if (n > 0) {
            have += (size_t)n;
            if (have == 4 && want == 4) {
                uint32_t length = GET_32BIT_MSB_FIRST(reply);
                if (length == 0 || length > AGENT_MAX_MSGLEN)
                    goto failure;     /* not an agent, or a badly formatted message */
                want = 4 + (size_t)length;
            }
        } else if (n < 0 && (errno == EAGAIN || errno == EWOULDBLOCK || errno == EINTR)) {
            if (!agent_wait(fd, POLLIN, &deadline))
                goto failure;
        } else
            goto failure;             /* closed before the whole reply, or an error */
    }

    close(fd);
    *out = reply;
    *outlen = (int)have;
    return NULL;

  failure:
    close(fd);
    sfree(reply);
    return NULL;
}

/* The agent's answer to "which keys do you have", with its length before it; NULL if there is none. The caller frees it. */
char *winscp_agent_identities(size_t *len)
{
    strbuf *query = strbuf_new_for_agent_query();
    void *out;
    int outlen;
    char *reply = NULL;
    put_byte(query, SSH2_AGENTC_REQUEST_IDENTITIES);
    agent_query(query, &out, &outlen, NULL, NULL, NULL);
    strbuf_free(query);
    if (out != NULL && outlen > 0 && (reply = malloc((size_t)outlen)) != NULL) {
        memcpy(reply, out, (size_t)outlen);
        *len = (size_t)outlen;
    }
    sfree(out);
    return reply;
}

/* Queries complete inside agent_query(), so there is never one pending to cancel. */
void agent_cancel_query(agent_pending_query *q) { (void)q; }

/* A stream connection to the agent, for agent forwarding. Not needed: this version of PuTTY
 * forwards by single queries (ssh/agentf.c, agent_query above). */
Socket *agent_connect(Plug *plug)
{
    return new_error_socket_fmt(plug, "Agent forwarding is not supported");
}
