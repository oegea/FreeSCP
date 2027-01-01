/*
 * uxgss.c — finds the system's GSSAPI (Kerberos) library, for PuTTY's gssc.c.
 *
 * Replaces windows/gss.c. The library is loaded when the first SSH connection wants it, never linked:
 * a system without Kerberos behaves as if the option did not exist. We bring none along, for the
 * system's knows its configuration, its ticket caches (API:, KCM:, KEYRING:) and its plugins. (In the AppImage there
 * is one all the same, as Qt Network of Ubuntu is linked with it; the loader then gives us that one.)
 *
 * Nothing here gets a ticket (kinit) or stores one.
 */
#include <dlfcn.h>
#include <pthread.h>
#include <stddef.h>
#include <stdlib.h>
#include <string.h>

#include "putty.h"
#include "ssh/pgssapi.h"
#include "ssh/gss.h"
#include "ssh/gssc.h"

/* The structure that crosses into the library. Apple keeps the packing of the old MIT header on Intel only
 * (GSS/gssapi.h); platform.h gives PuTTY's declaration the same. */
#if defined(__APPLE__) && defined(__x86_64__)
_Static_assert(offsetof(gss_OID_desc, elements) == 4 && sizeof(gss_OID_desc) == 12, "gss_OID_desc is not the system's");
#else
_Static_assert(offsetof(gss_OID_desc, elements) == 8 && sizeof(gss_OID_desc) == 16, "gss_OID_desc is not the system's");
#endif

/* The ids are those of WinSCP's list of libraries (TGssLib: gssapi32, sspi, custom), all of which PuTTY
 * expects to find in the order of preference. Only the first is ever offered here. */
const int ngsslibs = 3;
const char *const gsslibnames[3] = { "System GSSAPI", "SSPI (Windows)", "User-specified GSSAPI" };
const struct keyvalwhere gsslibkeywords[] = {
    { "gssapi32", 0, -1, -1 },
    { "sspi", 1, -1, -1 },
    { "custom", 2, -1, -1 },
};

static const struct { const char *path, *message; } candidates[] = {
#ifdef __APPLE__
    /* (no file there: it is in the system's shared cache, which dlopen knows) */
    { "/System/Library/Frameworks/GSS.framework/GSS", "Using GSSAPI from GSS.framework" },
#else
    { "libgssapi_krb5.so.2", "Using GSSAPI from libgssapi_krb5.so.2" },     /* MIT */
    { "libgssapi.so.3", "Using GSSAPI from libgssapi.so.3" },               /* Heimdal */
#endif
};

static pthread_once_t once = PTHREAD_ONCE_INIT;
static bool found;
static struct ssh_gss_library library;

static bool bind_functions(void *handle, struct gssapi_functions *f)
{
#define BIND_GSS_FN(name) \
    ((f->name = (t_gss_##name) dlsym(handle, "gss_" #name)) != NULL)
    return BIND_GSS_FN(delete_sec_context) &&
        BIND_GSS_FN(display_status) &&
        BIND_GSS_FN(get_mic) &&
        BIND_GSS_FN(verify_mic) &&
        BIND_GSS_FN(import_name) &&
        BIND_GSS_FN(init_sec_context) &&
        BIND_GSS_FN(release_buffer) &&
        BIND_GSS_FN(release_cred) &&
        BIND_GSS_FN(release_name) &&
        BIND_GSS_FN(acquire_cred) &&
        BIND_GSS_FN(inquire_cred_by_mech);
#undef BIND_GSS_FN
}

/*
 * The first gss_init_sec_context of a login asks the KDC for a ticket for the server. A notebook that is not in the
 * company's network still has a valid ticket, and a KDC that does not answer: Apple's library then waited for 132
 * seconds, longer than sshd gives anybody to log in, so that not even the password worked any more. The library has
 * no time limit to set. So this one call is made in a thread, and given up after a while: the login goes on without
 * Kerberos. For a minute nothing is tried again, or every connection of the session would wait anew.
 */
#define KDC_TIMEOUT 15          /* s: "Server response timeout" of a site is the same by default */
#define KDC_PAUSE 60
#define KDC_MUTE 0x46534350u    /* the minor status when given up (no Kerberos error is in that range) */

typedef OM_uint32 (*t_gss_duplicate_name)(OM_uint32 *, const gss_name_t, gss_name_t *);
static t_gss_init_sec_context real_init_sec_context;
static t_gss_duplicate_name duplicate_name;

struct first_call {
    pthread_cond_t cond;
    bool done, abandoned;
    gss_cred_id_t cred;
    gss_name_t name;            /* our own copy: the connection may be gone before the call returns */
    gss_OID mech;
    OM_uint32 flags, time_req;
    OM_uint32 major, minor, ret_flags, time_rec;
    gss_ctx_id_t ctx;
    gss_buffer_desc token;
};
static pthread_mutex_t call_mutex = PTHREAD_MUTEX_INITIALIZER;  /* of all of them, and of mute_since */
static struct timespec mute_since;      /* 0 = the KDC has not been mute */

static void free_call(struct first_call *c)
{
    OM_uint32 minor;
    if (c->name != GSS_C_NO_NAME)
        library.u.gssapi.release_name(&minor, &c->name);
    pthread_cond_destroy(&c->cond);
    sfree(c);
}

static void *first_call_thread(void *param)
{
    struct first_call *c = (struct first_call *)param;
    OM_uint32 major, minor;
    major = real_init_sec_context(
        &minor, c->cred, &c->ctx, c->name, c->mech, c->flags, c->time_req,
        GSS_C_NO_CHANNEL_BINDINGS, GSS_C_NO_BUFFER, NULL, &c->token, &c->ret_flags, &c->time_rec);
    pthread_mutex_lock(&call_mutex);
    c->major = major;
    c->minor = minor;
    c->done = true;
    bool abandoned = c->abandoned;
    pthread_cond_signal(&c->cond);
    pthread_mutex_unlock(&call_mutex);
    if (abandoned) {            /* nobody waits any more */
        if (c->ctx != GSS_C_NO_CONTEXT)
            library.u.gssapi.delete_sec_context(&minor, &c->ctx, GSS_C_NO_BUFFER);
        library.u.gssapi.release_buffer(&minor, &c->token);
        free_call(c);
    }
    return NULL;
}

static OM_uint32 limited_init_sec_context(
    OM_uint32 *minor, const gss_cred_id_t cred, gss_ctx_id_t *ctx, const gss_name_t name, const gss_OID mech,
    OM_uint32 flags, OM_uint32 time_req, const gss_channel_bindings_t bindings, const gss_buffer_t input,
    gss_OID *actual_mech, gss_buffer_t output, OM_uint32 *ret_flags, OM_uint32 *time_rec)
{
    /* once there is a context, it is only about the server's answer: no network */
    if (*ctx != GSS_C_NO_CONTEXT)
        return real_init_sec_context(minor, cred, ctx, name, mech, flags, time_req, bindings, input,
                                     actual_mech, output, ret_flags, time_rec);

    struct timespec now, until;
    clock_gettime(CLOCK_MONOTONIC, &now);
    pthread_mutex_lock(&call_mutex);
    bool mute = mute_since.tv_sec != 0 && now.tv_sec - mute_since.tv_sec < KDC_PAUSE;
    pthread_mutex_unlock(&call_mutex);
    if (mute) {
        *minor = KDC_MUTE;
        return GSS_S_FAILURE;
    }

    struct first_call *c = snew(struct first_call);
    memset(c, 0, sizeof(*c));
    pthread_cond_init(&c->cond, NULL);
    c->cred = cred;
    c->mech = mech;
    c->flags = flags;
    c->time_req = time_req;
    pthread_attr_t attr;
    pthread_t thread;
    pthread_attr_init(&attr);
    pthread_attr_setdetachstate(&attr, PTHREAD_CREATE_DETACHED);
    pthread_attr_setstacksize(&attr, 2 * 1024 * 1024);
    bool started = duplicate_name(minor, name, &c->name) == GSS_S_COMPLETE &&
        pthread_create(&thread, &attr, first_call_thread, c) == 0;
    pthread_attr_destroy(&attr);
    if (!started) {
        free_call(c);
        return real_init_sec_context(minor, cred, ctx, name, mech, flags, time_req, bindings, input,
                                     actual_mech, output, ret_flags, time_rec);
    }

    clock_gettime(CLOCK_REALTIME, &until);
    until.tv_sec += KDC_TIMEOUT;
    pthread_mutex_lock(&call_mutex);
    while (!c->done && pthread_cond_timedwait(&c->cond, &call_mutex, &until) == 0);
    bool done = c->done;
    if (!done) {
        c->abandoned = true;
        clock_gettime(CLOCK_MONOTONIC, &mute_since);
    } else {
        memset(&mute_since, 0, sizeof(mute_since));
    }
    pthread_mutex_unlock(&call_mutex);
    if (!done) {
        *minor = KDC_MUTE;
        return GSS_S_FAILURE;
    }
    OM_uint32 major = c->major;
    *minor = c->minor;
    *ctx = c->ctx;
    *output = c->token;
    if (ret_flags)
        *ret_flags = c->ret_flags;
    if (time_rec)
        *time_rec = c->time_rec;
    free_call(c);
    return major;
}

static t_ssh_gss_display_status real_display_status;
static Ssh_gss_stat display_status(struct ssh_gss_library *lib, Ssh_gss_ctx ctx, Ssh_gss_buf *buf)
{
    if (((gssapi_ssh_gss_ctx *)ctx)->min_stat != KDC_MUTE)
        return real_display_status(lib, ctx, buf);
    buf->value = dupstr("The Kerberos server (KDC) does not answer.");
    buf->length = strlen((char *)buf->value);
    return SSH_GSS_OK;
}

static void load_library(void)
{
    /* FREESCP_GSSAPI=off: as if there were none (the tests; and a way out if a system's library misbehaves) */
    const char *off = getenv("FREESCP_GSSAPI");
    if (off && !strcmp(off, "off"))
        return;
    for (size_t i = 0; i < lenof(candidates) && !found; i++) {
        void *handle = dlopen(candidates[i].path, RTLD_NOW | RTLD_LOCAL);
        if (!handle)
            continue;
        memset(&library, 0, sizeof(library));
        if (!bind_functions(handle, &library.u.gssapi)) {
            dlclose(handle);
            continue;
        }
        /* Never unloaded from here on: other sessions use it, and MIT's does not survive being loaded twice
         * (see windows/gss.c). */
        library.id = 0;
        library.gsslogmsg = candidates[i].message;
        library.handle = handle;
        ssh_gssapi_bind_fns(&library);
        duplicate_name = (t_gss_duplicate_name) dlsym(handle, "gss_duplicate_name");
        if (duplicate_name) {
            real_init_sec_context = library.u.gssapi.init_sec_context;
            library.u.gssapi.init_sec_context = limited_init_sec_context;
            real_display_status = library.display_status;
            library.display_status = display_status;
        }
        found = true;
    }
}

bool uxgss_available(void)
{
    pthread_once(&once, load_library);
    return found;
}

bool uxgss_have_ticket(void)
{
    Ssh_gss_ctx ctx = NULL;
    time_t expiry = 0;
    if (!uxgss_available() || library.acquire_cred(&library, &ctx, &expiry) != SSH_GSS_OK)
        return false;
    library.release_cred(&library, &ctx);
    return expiry == GSS_NO_EXPIRATION || expiry > time(NULL);
}

struct ssh_gss_liblist *ssh_gss_setup(Conf *conf, LogContext *logctx)
{
    struct ssh_gss_liblist *list = snew(struct ssh_gss_liblist);
    list->libraries = NULL;
    list->nlibraries = 0;
    /* A connection (it has a log) that is not to use Kerberos does not even load the library. */
    if (logctx && !conf_get_bool(conf, CONF_try_gssapi_auth) &&
        !conf_get_bool(conf, CONF_try_gssapi_kex))
        return list;
    if (uxgss_available()) {
        list->libraries = snewn(1, struct ssh_gss_library);
        list->libraries[0] = library;
        list->nlibraries = 1;
    }
    return list;
}

void ssh_gss_cleanup(struct ssh_gss_liblist *list)
{
    sfree(list->libraries);
    sfree(list);
}

void wingss_cleanup(void) {}

/*
 * For WebDAV ("Negotiate"): neon's own GSSAPI code calls these instead of a library it is linked with (native/neon/gss/gssapi/gssapi.h).
 */
static gss_OID_desc hostbased = { 10, "\x2a\x86\x48\x86\xf7\x12\x01\x02\x01\x04" };      /* GSS_C_NT_HOSTBASED_SERVICE */
void *freescp_gss_hostbased_service(void) { return &hostbased; }
OM_uint32 freescp_gss_import_name(OM_uint32 *minor, void *buffer, void *type, void **name)
{
    *name = NULL;
    *minor = 0;
    return uxgss_available() ? library.u.gssapi.import_name(minor, (gss_buffer_t) buffer, (gss_OID) type, (gss_name_t *) name) : GSS_S_FAILURE;
}
OM_uint32 freescp_gss_release_name(OM_uint32 *minor, void **name)
{ return uxgss_available() ? library.u.gssapi.release_name(minor, (gss_name_t *) name) : GSS_S_COMPLETE; }
OM_uint32 freescp_gss_release_buffer(OM_uint32 *minor, void *buffer)
{ return uxgss_available() ? library.u.gssapi.release_buffer(minor, (gss_buffer_t) buffer) : GSS_S_COMPLETE; }
OM_uint32 freescp_gss_delete_sec_context(OM_uint32 *minor, void **ctx, void *buffer)
{ return uxgss_available() ? library.u.gssapi.delete_sec_context(minor, (gss_ctx_id_t *) ctx, (gss_buffer_t) buffer) : GSS_S_COMPLETE; }
OM_uint32 freescp_gss_display_status(OM_uint32 *minor, OM_uint32 status, int type, void *mech, OM_uint32 *context, void *msg)
{
    ((gss_buffer_t) msg)->length = 0;
    ((gss_buffer_t) msg)->value = NULL;
    *context = 0;
    /* (not one of the library's errors) */
    if (!uxgss_available() || (type == GSS_C_MECH_CODE && status == KDC_MUTE))
        return GSS_S_FAILURE;
    return library.u.gssapi.display_status(minor, status, type, (gss_OID) mech, context, (gss_buffer_t) msg);
}
OM_uint32 freescp_gss_init_sec_context(
    OM_uint32 *minor, void **ctx, void *name, void *mech, OM_uint32 flags, OM_uint32 time_req, void *input, void *output)
{
    *minor = 0;
    if (!uxgss_available())
        return GSS_S_FAILURE;
    return library.u.gssapi.init_sec_context(
        minor, GSS_C_NO_CREDENTIAL, (gss_ctx_id_t *) ctx, (gss_name_t) name, (gss_OID) mech, flags, time_req, GSS_C_NO_CHANNEL_BINDINGS,
        (gss_buffer_t) input, NULL, (gss_buffer_t) output, NULL, NULL);
}
