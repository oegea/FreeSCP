/*
 * uxnet.c — BSD-socket network backend for the WinSCP PuTTY fork (replaces windows/network.c).
 *
 * Implements the Socket/Plug vtable over POSIX sockets with bufchain output buffering. Like
 * WinSCP's windows/network.c (MPEXT), the connect is synchronous with a timeout and walks the
 * resolved addresses in order inside sk_new; the socket is handed to the engine's event
 * machinery (do_select) only once connected.
 *
 * ERROR STRINGS: every `const char *` error exposed here (sk_addr_error, sk_socket_error,
 * plug_closing_error) has STATIC lifetime, as on Windows. PuTTY relies on that, e.g. ssh.c does
 * `sk_addr_free(addr); return dupstr(err);` — a heap string owned by the SockAddr is read after
 * free there and surfaces as a garbage error message. select_result(fd, events) dispatches readiness to the Plug;
 * winscp_net_select(ms) runs one select() pass over all live sockets (called by the engine's
 * event loop). do_select/first_socket/next_socket round out the WinSCP platform contract.
 */
#include <stdlib.h>
#include <string.h>
#include <errno.h>
#include <unistd.h>
#include <fcntl.h>
#include <netdb.h>
#include <sys/socket.h>
#include <netinet/in.h>
#include <netinet/tcp.h>
#include <arpa/inet.h>
#include <sys/select.h>
#include <poll.h>
#include <signal.h>
#include <pthread.h>
#include <stdio.h>

#include <sys/resource.h>
#include <sys/wait.h>

#include "putty.h"
#include "network.h"
#include "proxy/proxy.h"

struct SockAddr {
    int refcount;
    const char *error;        /* static lifetime (see header comment) */
    struct addrinfo *ais;     /* getaddrinfo result (owned) */
    char hostname[512];
};

typedef struct NetSocket {
    Socket sock;              /* vt first */
    Plug *plug;
    int fd;
    bool connected;
    bool listener;            /* listening socket (port forwarding): readable = a connection to accept */
    bool localhost_only;      /* listener: refuse peers that are not this machine */
    bool frozen;
    bool pending_error;
    int  pending_errno;
    bool notify_connected;    /* connected in sk_new; PLUGLOG_CONNECT_SUCCESS still to be delivered */
    const char *error;        /* static lifetime (see header comment) */
    bufchain output;
    SockAddr *addr;
    struct addrinfo *step;    /* current candidate while connecting */
    int port;
    /* a local proxy command (platform_new_connection) */
    DeferredSocketOpener *opener;  /* until the command has been started */
    pid_t child;                   /* the command, in a process group of its own */
    int errfd;                     /* what it wrote to stderr (a file without a name), or -1 */
    bool any_data;
    struct NetSocket *next, *prev;
} NetSocket;

static NetSocket *g_head = NULL;

/* rtlcompat's WSAEventSelect emulation reports FD_READ / FD_WRITE edge-style, as Windows does: it
 * must be told when we have read from a socket (FD_READ may fire again) and when a send could not
 * complete (FD_WRITE is wanted). */
void winscp_socket_rearm(SOCKET s, long events);
void winscp_socket_mark_listener(SOCKET s);   /* readable = FD_ACCEPT for this socket */

/* The list is shared by every connection of the process and those live on different threads (the
 * thread that services an SSH tunnel, parallel-transfer workers): guard it. */
static pthread_mutex_t g_list_mtx = PTHREAD_MUTEX_INITIALIZER;
static void ns_link(NetSocket *s)
{
    pthread_mutex_lock(&g_list_mtx);
    s->next = g_head; s->prev = NULL; if (g_head) g_head->prev = s; g_head = s;
    pthread_mutex_unlock(&g_list_mtx);
}
static void ns_unlink(NetSocket *s)
{
    pthread_mutex_lock(&g_list_mtx);
    if (s->prev) s->prev->next = s->next; else g_head = s->next;
    if (s->next) s->next->prev = s->prev;
    pthread_mutex_unlock(&g_list_mtx);
}
static NetSocket *ns_find(int fd)
{
    NetSocket *r = NULL;
    pthread_mutex_lock(&g_list_mtx);
    for (NetSocket *s = g_head; s; s = s->next) if (s->fd == fd) { r = s; break; }
    pthread_mutex_unlock(&g_list_mtx);
    return r;
}

/* ---------- error strings (static lifetime; same texts as windows/network.c so the engine's
 * message translation table in SecureShell.cpp matches) ---------- */
static const char *ux_error_string(int err)
{
    switch (err) {
      case EACCES:        return "Network error: Permission denied";
      case EADDRINUSE:    return "Network error: Address already in use";
      case EADDRNOTAVAIL: return "Network error: Cannot assign requested address";
      case EAFNOSUPPORT:  return "Network error: Address family not supported by protocol family";
      case ECONNABORTED:  return "Network error: Software caused connection abort";
      case ECONNREFUSED:  return "Network error: Connection refused";
      case ECONNRESET:    return "Network error: Connection reset by peer";
      case EPIPE:         return "Network error: Connection reset by peer";
      case EHOSTDOWN:     return "Network error: Host is down";
      case EHOSTUNREACH:  return "Network error: No route to host";
      case EMFILE:        return "Network error: Too many open files";
      case ENETDOWN:      return "Network error: Network is down";
      case ENETRESET:     return "Network error: Network dropped connection on reset";
      case ENETUNREACH:   return "Network error: Network is unreachable";
      case ENOBUFS:       return "Network error: No buffer space available";
      case ENOTCONN:      return "Network error: Socket is not connected";
      case ETIMEDOUT:     return "Network error: Connection timed out";
      default: {
        /* Rare codes: intern "Network error: <strerror>" once per errno (bounded, never freed). */
        static struct { int err; char text[160]; } cache[16];
        static int used = 0;
        const char *result = "Network error: Unknown network error";
        WINSCP_PUTTY_SECTION_ENTER;
        int i;
        for (i = 0; i < used && cache[i].err != err; i++);
        if (i == used && used < (int)lenof(cache)) {
            cache[i].err = err;
            snprintf(cache[i].text, sizeof(cache[i].text), "Network error: %s", strerror(err));
            used++;
        }
        if (i < used) result = cache[i].text;
        WINSCP_PUTTY_SECTION_LEAVE;
        return result;
      }
    }
}

static const char *ux_namelookup_error(int gai)
{
    switch (gai) {
      case EAI_NONAME:
#if defined(EAI_NODATA) && (EAI_NODATA != EAI_NONAME)
      case EAI_NODATA:
#endif
        return "Host does not exist";
      case EAI_AGAIN:
        return "Host not found";
      default:
        return gai_strerror(gai);   /* static storage */
    }
}

/* ---------- init ---------- */
void sk_init(void)
{
    /* A send() to a connection the peer already closed raises SIGPIPE, whose default action
     * kills the process (no Windows equivalent). Sockets here also use SO_NOSIGPIPE/MSG_NOSIGNAL,
     * but the neon/libs3/FileZilla/OpenSSL sockets don't, so ignore it process-wide. */
    signal(SIGPIPE, SIG_IGN);
}
void sk_cleanup(void) {}

/* ---------- address resolution ---------- */
SockAddr *sk_namelookup(const char *host, char **canonical, int address_family)
{
    SockAddr *a = snew(SockAddr);
    memset(a, 0, sizeof(*a));
    a->refcount = 1;
    strncpy(a->hostname, host, sizeof(a->hostname) - 1);
    struct addrinfo hints; memset(&hints, 0, sizeof(hints));
    hints.ai_family = (address_family == 1 ? AF_INET : address_family == 2 ? AF_INET6 : AF_UNSPEC);
    hints.ai_socktype = SOCK_STREAM;
    hints.ai_flags = AI_CANONNAME;
    int rc = getaddrinfo(host, NULL, &hints, &a->ais);
    if (rc != 0) { a->error = ux_namelookup_error(rc); a->ais = NULL; }
    if (canonical) *canonical = dupstr(a->ais && a->ais->ai_canonname ? a->ais->ai_canonname : host);
    return a;
}
SockAddr *sk_nonamelookup(const char *host)
{
    SockAddr *a = snew(SockAddr); memset(a, 0, sizeof(*a));
    a->refcount = 1; strncpy(a->hostname, host, sizeof(a->hostname) - 1);
    return a;
}
void sk_getaddr(SockAddr *addr, char *buf, int buflen)
{
    if (addr->ais) {
        if (getnameinfo(addr->ais->ai_addr, addr->ais->ai_addrlen, buf, buflen, NULL, 0, NI_NUMERICHOST) != 0)
            strncpy(buf, addr->hostname, buflen - 1);
    } else strncpy(buf, addr->hostname, buflen - 1);
    buf[buflen - 1] = '\0';
}
const char *sk_addr_error(SockAddr *addr) { return addr->error; }
bool sk_addr_needs_port(SockAddr *addr) { (void)addr; return true; }
/* As windows/network.c: an address that was never resolved (sk_nonamelookup - the proxy will do the
 * DNS) is ADDRTYPE_NAME; the SOCKS/HTTP negotiators then send the host name instead of an IP. */
int sk_addrtype(SockAddr *addr)
{
    if (!addr->ais) return ADDRTYPE_NAME;
    return addr->ais->ai_family == AF_INET6 ? ADDRTYPE_IPV6 :
           addr->ais->ai_family == AF_INET ? ADDRTYPE_IPV4 : ADDRTYPE_NAME;
}
/* Copies the RAW address bytes (4 for IPv4, 16 for IPv6) - what the SOCKS negotiators put on the
 * wire - not the sockaddr structure (which made every SOCKS request name a garbage address). */
void sk_addrcopy(SockAddr *addr, char *buf)
{
    if (!addr->ais) return;
    if (addr->ais->ai_family == AF_INET)
        memcpy(buf, &((struct sockaddr_in *)addr->ais->ai_addr)->sin_addr, sizeof(struct in_addr));
    else if (addr->ais->ai_family == AF_INET6)
        memcpy(buf, &((struct sockaddr_in6 *)addr->ais->ai_addr)->sin6_addr, sizeof(struct in6_addr));
}
SockAddr *sk_addr_dup(SockAddr *addr) { if (addr) addr->refcount++; return addr; }
void sk_addr_free(SockAddr *addr)
{
    if (!addr) return;
    if (--addr->refcount > 0) return;
    if (addr->ais) freeaddrinfo(addr->ais);
    sfree(addr);
}
bool sk_hostname_is_local(const char *name)
{ return !name || !*name || !strcmp(name, "localhost") || !strcmp(name, "127.0.0.1") || !strcmp(name, "::1"); }
bool sk_address_is_local(SockAddr *addr) { return sk_hostname_is_local(addr->hostname); }
bool sk_address_is_special_local(SockAddr *addr) { (void)addr; return false; }

/* ---------- socket vtable ---------- */
static void set_nonblock(int fd) { int fl = fcntl(fd, F_GETFL, 0); fcntl(fd, F_SETFL, fl | O_NONBLOCK); }
#ifdef MSG_NOSIGNAL
#define UX_SEND_FLAGS MSG_NOSIGNAL
#else
#define UX_SEND_FLAGS 0
#endif

static void ns_try_flush(NetSocket *s)
{
    size_t before = bufchain_size(&s->output);
    while (bufchain_size(&s->output) > 0) {
        ptrlen pl = bufchain_prefix(&s->output);
        ssize_t n = send(s->fd, pl.ptr, pl.len, UX_SEND_FLAGS);
        if (n > 0) bufchain_consume(&s->output, n);
        else {
            /* EAGAIN: wait for writable. A real error (peer gone: EPIPE/ECONNRESET...) is
             * remembered and reported from the event loop, not from inside the caller's write. */
            if (n < 0 && errno != EAGAIN && errno != EWOULDBLOCK && errno != EINTR && !s->pending_error) {
                s->pending_error = true; s->pending_errno = errno;
            }
            winscp_socket_rearm(s->fd, FD_WRITE);   /* tell us when it is writable again (or to report the error) */
            break;
        }
    }
    size_t after = bufchain_size(&s->output);
    /* If the send backlog shrank, notify the upper layer (ssh_sent): it unthrottles and queues the
     * next chunk of output. Without this, once the socket backlogs (slow network) the transfer
     * stalls after the first burst — ssh never learns the buffer drained. */
    if (after < before && s->plug) plug_sent(s->plug, after);
}

/* The local proxy command has been told to end: collect it, not on this thread. */
static void *ns_reap(void *arg)
{
    pid_t child = (pid_t)(intptr_t)arg;
    int status;
    for (int i = 0; i < 50; i++) {
        if (waitpid(child, &status, WNOHANG) != 0) return NULL;
        usleep(100000);
    }
    kill(-child, SIGKILL);
    waitpid(child, &status, 0);
    return NULL;
}
static void ns_end_child(NetSocket *s)
{
    if (s->opener) { deferred_socket_opener_free(s->opener); s->opener = NULL; }
    if (s->errfd >= 0) { close(s->errfd); s->errfd = -1; }
    if (s->child > 0) {
        /* At once, not in the thread: when the application ends now, the thread never runs and the command stayed for ever. */
        kill(-s->child, SIGTERM);
        pthread_t t;
        if (pthread_create(&t, NULL, ns_reap, (void *)(intptr_t)s->child) == 0) pthread_detach(t);
        s->child = 0;
    }
}
/* The connection has ended. A command that ended without ever giving an answer has failed: say what it said. */
static void ns_closed(NetSocket *s)
{
    if (s->child <= 0 || s->any_data) { plug_closing_normal(s->plug); return; }
    char text[600], msg[700]; ssize_t n = 0;
    if (s->errfd >= 0) { usleep(50000); n = pread(s->errfd, text, sizeof(text) - 1, 0); }
    if (n < 0) n = 0;
    while (n > 0 && (unsigned char)text[n - 1] <= ' ') n--;
    text[n] = '\0';
    for (ssize_t i = 0; i < n; i++) if ((unsigned char)text[i] < ' ') text[i] = ' ';
    snprintf(msg, sizeof(msg), "Local proxy command ended without a connection%s%s", n > 0 ? ": " : ".", text);
    plug_closing_error(s->plug, msg);
}

static Plug *ns_plug(Socket *ss, Plug *p) { NetSocket *s = (NetSocket *)ss; Plug *old = s->plug; if (p) s->plug = p; return old; }
static void ns_close(Socket *ss)
{
    NetSocket *s = (NetSocket *)ss;
    if (s->fd >= 0) {
        ns_unlink(s);
        do_select(s->plug, s->fd, false);   /* as windows/network.c: unselect before closing */
        close(s->fd);
    }
    ns_end_child(s);
    bufchain_clear(&s->output);
    sk_addr_free(s->addr);
    sfree(s);
}
static size_t ns_write(Socket *ss, const void *data, size_t len)
{
    NetSocket *s = (NetSocket *)ss;
    bufchain_add(&s->output, data, len);
    if (s->connected) ns_try_flush(s);
    return bufchain_size(&s->output);
}
static size_t ns_write_oob(Socket *ss, const void *data, size_t len) { return ns_write(ss, data, len); }
static void ns_write_eof(Socket *ss) { NetSocket *s = (NetSocket *)ss; if (bufchain_size(&s->output) == 0) shutdown(s->fd, SHUT_WR); }
static void ns_set_frozen(Socket *ss, bool frozen)
{
    NetSocket *s = (NetSocket *)ss;
    s->frozen = frozen;
    if (!frozen && s->fd >= 0) winscp_socket_rearm(s->fd, FD_READ);   /* data that arrived meanwhile */
}
static const char *ns_socket_error(Socket *ss) { return ((NetSocket *)ss)->error; }
static SocketEndpointInfo *ns_endpoint_info(Socket *ss, bool peer) { (void)ss; (void)peer; return NULL; }

static const SocketVtable NetSocket_vt = {
    ns_plug, ns_close, ns_write, ns_write_oob, ns_write_eof,
    ns_set_frozen, ns_socket_error, ns_endpoint_info,
};

/* Connect to one candidate address, waiting up to timeout_ms (<=0: OS default) for completion.
 * Returns the connected non-blocking fd, or -1 with *perr set. */
static int ns_connect_one(NetSocket *s, struct addrinfo *ai, bool nodelay, bool keepalive,
                          int timeout_ms, int sndbuf, int *perr)
{
    int fd = socket(ai->ai_family, SOCK_STREAM, 0);
    if (fd < 0) { *perr = errno; return -1; }
    if (fd >= FD_SETSIZE) { close(fd); *perr = EMFILE; return -1; }   /* the event loop uses select() */
    set_nonblock(fd);
    fcntl(fd, F_SETFD, FD_CLOEXEC);
    int one = 1;
#ifdef SO_NOSIGPIPE
    setsockopt(fd, SOL_SOCKET, SO_NOSIGPIPE, &one, sizeof(one));
#endif
    if (nodelay) setsockopt(fd, IPPROTO_TCP, TCP_NODELAY, &one, sizeof(one));
    if (keepalive) setsockopt(fd, SOL_SOCKET, SO_KEEPALIVE, &one, sizeof(one));
    if (sndbuf > 0) setsockopt(fd, SOL_SOCKET, SO_SNDBUF, &sndbuf, sizeof(sndbuf));

    /* set the port into a copy of the sockaddr */
    struct sockaddr_storage ss; socklen_t sl = ai->ai_addrlen;
    memcpy(&ss, ai->ai_addr, sl);
    if (ss.ss_family == AF_INET) ((struct sockaddr_in *)&ss)->sin_port = htons(s->port);
    else if (ss.ss_family == AF_INET6) ((struct sockaddr_in6 *)&ss)->sin6_port = htons(s->port);

    int err = 0;
    if (connect(fd, (struct sockaddr *)&ss, sl) != 0) {
        err = errno;
        if (err == EINPROGRESS || err == EINTR) {
            struct pollfd pfd; pfd.fd = fd; pfd.events = POLLOUT; pfd.revents = 0;
            int rc;
            do { rc = poll(&pfd, 1, timeout_ms > 0 ? timeout_ms : -1); } while (rc < 0 && errno == EINTR);
            if (rc == 0) err = ETIMEDOUT;
            else if (rc < 0) err = errno;
            else {
                socklen_t el = sizeof(err);
                if (getsockopt(fd, SOL_SOCKET, SO_ERROR, &err, &el) != 0) err = errno;
            }
        }
    }
    if (err != 0) { close(fd); *perr = err; return -1; }
    return fd;
}

Socket *sk_new(SockAddr *addr, int port, bool privport, bool oobinline,
               bool nodelay, bool keepalive, Plug *p
#ifdef MPEXT
               , int timeout, int sndbuf, const char *srcaddr
#endif
              )
{
    (void)privport; (void)oobinline;
#ifdef MPEXT
    (void)srcaddr;
#else
    int timeout = 0, sndbuf = 0;
#endif
    NetSocket *s = snew(NetSocket);
    memset(s, 0, sizeof(*s));
    s->sock.vt = &NetSocket_vt;
    s->plug = p;
    s->fd = s->errfd = -1;
    s->addr = sk_addr_dup(addr);
    s->port = port;
    bufchain_init(&s->output);

    if (addr && addr->error) { s->error = addr->error; return &s->sock; }

    /* Walk the resolved addresses in order (e.g. IPv6 then IPv4), as windows/network.c does with
     * `do { try_connect } while (err && sk_nextaddr)`: the first one that connects wins. */
    int lasterr = EHOSTUNREACH;
    for (s->step = addr ? addr->ais : NULL; s->step; s->step = s->step->ai_next) {
        plug_log(s->plug, &s->sock, PLUGLOG_CONNECT_TRYING, s->addr, s->port, NULL, 0);
        int fd = ns_connect_one(s, s->step, nodelay, keepalive, timeout, sndbuf, &lasterr);
        if (fd >= 0) { s->fd = fd; break; }
        plug_log(s->plug, &s->sock, PLUGLOG_CONNECT_FAILED, s->addr, s->port, strerror(lasterr), lasterr);
    }
    if (s->fd < 0) { s->error = ux_error_string(lasterr); return &s->sock; }

    s->connected = true;
    s->notify_connected = true;   /* PLUGLOG_CONNECT_SUCCESS is delivered from the event loop */
    ns_link(s);
    /* Register the fd with the engine's event machinery (WinSCP's do_select -> SecureShell ->
     * WSAEventSelect), only after the connect — mirrors windows/network.c under MPEXT. */
    const char *err = do_select(s->plug, s->fd, true);
    if (err && !s->error) s->error = err;
    return &s->sock;
}

/* ---------- local proxy command ----------
 * WinSCP's "Local" proxy: a command whose standard input and output are the connection. On Windows that is a
 * HandleSocket over two pipes; here the command gets one end of a socket pair and the other end is a NetSocket
 * like any other. The command is run by /bin/sh, as PuTTY for Unix does. It is only started once the username and
 * password it may contain are known (local.c), by platform_setup_local_proxy. */
Socket *platform_new_connection(SockAddr *addr, const char *hostname, int port,
                                bool privport, bool oobinline, bool nodelay, bool keepalive,
                                Plug *plug, Conf *conf, Interactor *itr)
{
    (void)hostname; (void)privport; (void)oobinline; (void)nodelay; (void)keepalive;
    if (conf_get_int(conf, CONF_proxy_type) != PROXY_CMD) return NULL;
    NetSocket *s = snew(NetSocket);
    memset(s, 0, sizeof(*s));
    s->sock.vt = &NetSocket_vt;
    s->plug = plug;
    s->fd = s->errfd = -1;
    s->addr = addr;               /* ours now, as in sk_new's callers */
    s->port = port;
    bufchain_init(&s->output);
    s->opener = local_proxy_opener(addr, port, plug, conf, itr);
    local_proxy_opener_set_socket(s->opener, &s->sock);
    return &s->sock;
}

char *platform_setup_local_proxy(Socket *socket, const char *cmd)
{
    NetSocket *s = container_of(socket, NetSocket, sock);
    int sv[2];
    if (socketpair(AF_UNIX, SOCK_STREAM, 0, sv) != 0)
        return dupprintf("Unable to create a connection to the proxy command: %s", strerror(errno));
    if (sv[0] >= FD_SETSIZE || sv[1] >= FD_SETSIZE) { close(sv[0]); close(sv[1]); return dupstr("Unable to start the proxy command: Too many open files"); }
    fcntl(sv[0], F_SETFD, FD_CLOEXEC);
    fcntl(sv[1], F_SETFD, FD_CLOEXEC);
    const char *tmp = getenv("TMPDIR");
    char *errname = dupprintf("%s/.freescp-proxy-XXXXXX", tmp && *tmp ? tmp : "/tmp");
    int err = mkstemp(errname);
    if (err >= 0) { unlink(errname); fcntl(err, F_SETFD, FD_CLOEXEC); }
    sfree(errname);
    struct rlimit rl;
    int maxfd = (getrlimit(RLIMIT_NOFILE, &rl) == 0 && rl.rlim_cur < 65536) ? (int)rl.rlim_cur : 65536;

    pid_t child = fork();
    if (child == 0) {
        /* only async-signal-safe calls from here on: the process has other threads */
        setsid();
        signal(SIGPIPE, SIG_DFL);
        dup2(sv[1], 0); dup2(sv[1], 1);
        if (err >= 0) dup2(err, 2);
        for (int fd = 3; fd < maxfd; fd++) close(fd);
        execl("/bin/sh", "sh", "-c", cmd, (char *)NULL);
        _exit(127);
    }
    int forkerr = errno;
    close(sv[1]);
    if (child < 0) {
        close(sv[0]); if (err >= 0) close(err);
        return dupprintf("Unable to start the proxy command: %s", strerror(forkerr));
    }
    setpgid(child, child);        /* (setsid in the child does the same; whichever comes first) */
#ifdef SO_NOSIGPIPE
    { int one = 1; setsockopt(sv[0], SOL_SOCKET, SO_NOSIGPIPE, &one, sizeof(one)); }
#endif
    set_nonblock(sv[0]);
    s->fd = sv[0]; s->errfd = err; s->child = child;
    s->connected = s->notify_connected = true;
    deferred_socket_opener_free(s->opener); s->opener = NULL;     /* frees our caller's state: see local.c */
    ns_link(s);
    do_select(s->plug, s->fd, true);
    if (bufchain_size(&s->output) > 0) ns_try_flush(s);
    return NULL;
}

/* ---------- listening sockets (SSH port forwarding: the tunnel's local end) ----------
 * Mirrors windows/network.c: sk_newlistener binds + listens and registers the fd with the engine
 * (do_select); an incoming connection is accepted in select_result and handed to the Plug with
 * plug_accepting(), which calls back ns_accept() to wrap the new fd in a Socket. */
static Socket *ns_accept(accept_ctx_t ctx, Plug *plug)
{
    NetSocket *s = snew(NetSocket);
    memset(s, 0, sizeof(*s));
    s->sock.vt = &NetSocket_vt;
    s->plug = plug;
    s->fd = ctx.i;
    s->errfd = -1;
    s->connected = true;
    s->frozen = true;             /* as on Windows: the forwarding unfreezes it once its channel is open */
    bufchain_init(&s->output);
    if (s->fd < 0) { s->error = ux_error_string(EBADF); return &s->sock; }
    set_nonblock(s->fd);
    fcntl(s->fd, F_SETFD, FD_CLOEXEC);
    {
        int one = 1;
#ifdef SO_NOSIGPIPE
        setsockopt(s->fd, SOL_SOCKET, SO_NOSIGPIPE, &one, sizeof(one));
#endif
        setsockopt(s->fd, IPPROTO_TCP, TCP_NODELAY, &one, sizeof(one));
    }
    ns_link(s);
    const char *err = do_select(plug, s->fd, true);
    if (err) s->error = err;
    return &s->sock;
}

static bool ux_peer_is_local(const struct sockaddr *sa)
{
    if (sa->sa_family == AF_INET)
        return (ntohl(((const struct sockaddr_in *)sa)->sin_addr.s_addr) >> 24) == 127;
    if (sa->sa_family == AF_INET6)
        return IN6_IS_ADDR_LOOPBACK(&((const struct sockaddr_in6 *)sa)->sin6_addr) != 0;
    return false;
}

static void ns_do_accept(NetSocket *s)
{
    struct sockaddr_storage peer; socklen_t pl = sizeof(peer);
    memset(&peer, 0, sizeof(peer));
    int t = accept(s->fd, (struct sockaddr *)&peer, &pl);
    if (t < 0) return;            /* EAGAIN / aborted before we got to it: nothing to do */
    if (t >= FD_SETSIZE || (s->localhost_only && !ux_peer_is_local((struct sockaddr *)&peer))) { close(t); return; }
    accept_ctx_t actx; actx.i = t;
    if (plug_accepting(s->plug, ns_accept, actx)) close(t);   /* denied or error */
}

Socket *sk_newlistener(const char *srcaddr, int port, Plug *plug, bool local_host_only, int address_family)
{
    NetSocket *s = snew(NetSocket);
    memset(s, 0, sizeof(*s));
    s->sock.vt = &NetSocket_vt;
    s->plug = plug;
    s->fd = s->errfd = -1;
    s->listener = true;
    s->localhost_only = local_host_only;
    s->port = port;
    bufchain_init(&s->output);

    const bool v6 = (address_family == ADDRTYPE_IPV6);
    struct sockaddr_storage ss; socklen_t sl;
    memset(&ss, 0, sizeof(ss));
    if (v6) {
        struct sockaddr_in6 *a6 = (struct sockaddr_in6 *)&ss;
        a6->sin6_family = AF_INET6; a6->sin6_port = htons((unsigned short)port);
        a6->sin6_addr = local_host_only ? in6addr_loopback : in6addr_any;
        if (srcaddr && *srcaddr) inet_pton(AF_INET6, srcaddr, &a6->sin6_addr);
        sl = sizeof(*a6);
    } else {
        struct sockaddr_in *a4 = (struct sockaddr_in *)&ss;
        a4->sin_family = AF_INET; a4->sin_port = htons((unsigned short)port);
        a4->sin_addr.s_addr = htonl(local_host_only ? INADDR_LOOPBACK : INADDR_ANY);
        if (srcaddr && *srcaddr) inet_pton(AF_INET, srcaddr, &a4->sin_addr);
        sl = sizeof(*a4);
    }

    int fd = socket(v6 ? AF_INET6 : AF_INET, SOCK_STREAM, 0);
    if (fd < 0) { s->error = ux_error_string(errno); return &s->sock; }
    if (fd >= FD_SETSIZE) { close(fd); s->error = ux_error_string(EMFILE); return &s->sock; }
    fcntl(fd, F_SETFD, FD_CLOEXEC);
    int one = 1;
    setsockopt(fd, SOL_SOCKET, SO_REUSEADDR, &one, sizeof(one));
    if (bind(fd, (struct sockaddr *)&ss, sl) != 0 || listen(fd, SOMAXCONN) != 0) {
        s->error = ux_error_string(errno);
        close(fd);
        return &s->sock;
    }
    set_nonblock(fd);
    s->fd = fd;
    ns_link(s);
    const char *err = do_select(plug, fd, true);
    if (err) s->error = err;
    winscp_socket_mark_listener(fd);
    return &s->sock;
}

/* ---------- select integration ----------
 * do_select is provided by WinSCP's PuttyIntf.cpp (routes socket events into the engine), so it
 * is not defined here (would duplicate). */
void select_result(WPARAM wParam, LPARAM lParam)
{
    int fd = (int)wParam;
    NetSocket *s = ns_find(fd);
    if (!s) return;

    int event = (int)lParam & 0xFF;   /* rtlcompat's WSAMAKESELECTREPLY packs (event | error << 8) */

    if (s->listener) {
        if (event & (FD_ACCEPT | FD_READ)) ns_do_accept(s);
        return;
    }

    if (s->notify_connected) {
        s->notify_connected = false;
        plug_log(s->plug, &s->sock, PLUGLOG_CONNECT_SUCCESS, s->addr, s->port, NULL, 0);
        if ((s = ns_find(fd)) == NULL) return;   /* the plug may have closed us */
    }
    if (event & (FD_WRITE | FD_CONNECT)) ns_try_flush(s);
    if (s->pending_error) {
        /* a send() failed (peer gone): report it once; the plug normally closes the socket */
        int err = s->pending_errno;
        s->pending_error = false;
        plug_closing_error(s->plug, ux_error_string(err));
        return;
    }
    if ((event & FD_CLOSE) && !(event & FD_READ)) {
        ns_closed(s);
        return;
    }
    if ((event & FD_READ) && !s->frozen) {
        char buf[16384];
        ssize_t n = recv(s->fd, buf, sizeof(buf), 0);
        winscp_socket_rearm(s->fd, FD_READ);   /* we have read: more data is news again */
        if (n > 0) { s->any_data = true; plug_receive(s->plug, 0, buf, (size_t)n); }
        else if (n == 0) ns_closed(s);
        else if (errno != EAGAIN && errno != EWOULDBLOCK && errno != EINTR) plug_closing_error(s->plug, ux_error_string(errno));
    }
}

/* iterate live socket fds (WinSCP event-loop helper) */
SOCKET first_socket(int *state)
{
    SOCKET r;
    *state = 0;
    pthread_mutex_lock(&g_list_mtx);
    r = g_head ? g_head->fd : INVALID_SOCKET;
    pthread_mutex_unlock(&g_list_mtx);
    return r;
}
SOCKET next_socket(int *state)
{
    int idx = ++(*state), i = 0;
    SOCKET r = INVALID_SOCKET;
    pthread_mutex_lock(&g_list_mtx);
    for (NetSocket *s = g_head; s; s = s->next, i++) if (i == idx) { r = s->fd; break; }
    pthread_mutex_unlock(&g_list_mtx);
    return r;
}
int socket_writable(SOCKET skt) { NetSocket *s = ns_find(skt); return s && !s->listener && (!s->connected || bufchain_size(&s->output) > 0); }
void socket_reselect_all(void) {}

/* One select() pass over all live sockets; dispatch via select_result. Returns #ready.
   Called by the engine event loop (SecureShell). ms<0 => block. */
int winscp_net_select(int ms)
{
    fd_set rfd, wfd; FD_ZERO(&rfd); FD_ZERO(&wfd);
    int maxfd = -1;
    for (NetSocket *s = g_head; s; s = s->next) {
        if (s->fd < 0) continue;
        if (!s->frozen) FD_SET(s->fd, &rfd);
        if (!s->listener && (!s->connected || bufchain_size(&s->output) > 0)) FD_SET(s->fd, &wfd);
        if (s->fd > maxfd) maxfd = s->fd;
    }
    if (maxfd < 0) return 0;
    struct timeval tv; struct timeval *ptv = NULL;
    if (ms >= 0) { tv.tv_sec = ms / 1000; tv.tv_usec = (ms % 1000) * 1000; ptv = &tv; }
    int rc = select(maxfd + 1, &rfd, &wfd, NULL, ptv);
    if (rc <= 0) return rc;
    /* snapshot fds first (select_result may close/relink) */
    int fds[FD_SETSIZE], events[FD_SETSIZE], nf = 0;
    for (NetSocket *s = g_head; s; s = s->next) {
        if (s->fd < 0 || nf >= FD_SETSIZE) continue;
        int ev = 0;
        if (FD_ISSET(s->fd, &rfd)) ev |= (s->listener ? FD_ACCEPT : FD_READ);
        if (FD_ISSET(s->fd, &wfd)) ev |= (s->connected ? FD_WRITE : FD_CONNECT);
        if (ev) { fds[nf] = s->fd; events[nf] = ev; nf++; }
    }
    for (int i = 0; i < nf; i++) select_result((WPARAM)fds[i], (LPARAM)events[i]);
    return rc;
}
