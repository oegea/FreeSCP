/*
 * test_gssapi.c — the system's GSSAPI library through PuTTY's gssc.c, without a ticket and without a network: the
 * structures the library reads are laid out as it expects (they differ between Apple's Intel and ARM libraries), and
 * having no ticket is an ordinary failure. The logins with tickets: section `kerberos` of e2e-features.sh.
 */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "putty.h"
#include "ssh/pgssapi.h"
#include "ssh/gss.h"

#define CHECK(x) do { if (!(x)) { printf("FAIL line %d: %s\n", __LINE__, #x); return 1; } } while (0)

void modalfatalbox(const char *fmt, ...) { (void)fmt; abort(); }        /* the application's (PuttyIntf.cpp) */

int main(void)
{
    setenv("KRB5CCNAME", "FILE:/nonexistent/freescp-test", 1);      /* never the user's own */
    setenv("KRB5_CONFIG", "/dev/null", 1);
    Conf *conf = conf_new();
    struct ssh_gss_liblist *list = ssh_gss_setup(conf, NULL);
    CHECK(list);
    CHECK((list->nlibraries == 1) == uxgss_available());
    CHECK(!uxgss_have_ticket());
    if (list->nlibraries == 0) {
        printf("no GSSAPI library on this system: nothing to test\n");
#ifdef __APPLE__
        return 1;
#endif
    } else {
        struct ssh_gss_library *lib = &list->libraries[0];
        printf("%s\n", lib->gsslogmsg);
        Ssh_gss_name name = GSS_C_NO_NAME;
        CHECK(lib->import_name(lib, "server.example.test", &name) == SSH_GSS_OK);
        CHECK(name != GSS_C_NO_NAME);
        CHECK(lib->release_name(lib, &name) == SSH_GSS_OK);
        Ssh_gss_ctx ctx = NULL;
        CHECK(lib->acquire_cred(lib, &ctx, NULL) != SSH_GSS_OK && ctx == NULL);
        /* the library reads the mechanism's OID here: no ticket, and not "unsupported mechanism" */
        CHECK(GSS_MECH_KRB5->length == 9 && !memcmp(GSS_MECH_KRB5->elements, "\x2a\x86\x48\x86\xf7\x12\x01\x02\x02", 9));
        gss_OID_set_desc krb5 = { 1, GSS_MECH_KRB5 };
        gss_cred_id_t cred = GSS_C_NO_CREDENTIAL;
        OM_uint32 minor, unused, more = 0;
        OM_uint32 major = lib->u.gssapi.acquire_cred(&minor, GSS_C_NO_NAME, GSS_C_INDEFINITE, &krb5, GSS_C_INITIATE, &cred, NULL, NULL);
        gss_buffer_desc text = GSS_C_EMPTY_BUFFER;
        CHECK(lib->u.gssapi.display_status(&unused, minor, GSS_C_MECH_CODE, GSS_MECH_KRB5, &more, &text) == GSS_S_COMPLETE);
        printf("%08x %.*s\n", (unsigned) major, (int) text.length, (char *) text.value);
        CHECK(GSS_ROUTINE_ERROR(major) == GSS_S_NO_CRED || GSS_ROUTINE_ERROR(major) == GSS_S_FAILURE);
        lib->u.gssapi.release_buffer(&unused, &text);
    }
    ssh_gss_cleanup(list);
    conf_free(conf);
    printf("ok\n");
    return 0;
}
