/*
 * gssapi.h — what neon's ne_auth.c needs of GSSAPI, without a header or a library of the system at build time. The calls go to the library that
 * native/putty/src/uxgss.c has found and loaded, with its time limit for a KDC that does not answer. Without one every call fails, and neon goes on
 * with the next way to log in.
 */
#ifndef FREESCP_NEON_GSSAPI_H
#define FREESCP_NEON_GSSAPI_H

#include <stddef.h>
#include <stdint.h>

typedef uint32_t OM_uint32;
typedef struct gss_ctx_id_struct *gss_ctx_id_t;
typedef struct gss_name_struct *gss_name_t;
typedef struct gss_cred_id_struct *gss_cred_id_t;
typedef struct gss_channel_bindings_struct *gss_channel_bindings_t;
/* (packed on Intel in Apple's library, see platform.h) */
#if defined(__APPLE__) && defined(__x86_64__)
typedef struct __attribute__((packed, aligned(2))) { OM_uint32 length; void *elements; } gss_OID_desc, *gss_OID;
#else
typedef struct { OM_uint32 length; void *elements; } gss_OID_desc, *gss_OID;
#endif
typedef struct { size_t length; void *value; } gss_buffer_desc, *gss_buffer_t;

#define GSS_C_NO_NAME ((gss_name_t)0)
#define GSS_C_NO_BUFFER ((gss_buffer_t)0)
#define GSS_C_NO_OID ((gss_OID)0)
#define GSS_C_NO_CONTEXT ((gss_ctx_id_t)0)
#define GSS_C_NO_CREDENTIAL ((gss_cred_id_t)0)
#define GSS_C_NO_CHANNEL_BINDINGS ((gss_channel_bindings_t)0)
#define GSS_C_EMPTY_BUFFER { 0, NULL }
#define GSS_C_MUTUAL_FLAG 2
#define GSS_C_INDEFINITE 0xfffffffful
#define GSS_C_GSS_CODE 1
#define GSS_C_MECH_CODE 2
#define GSS_S_COMPLETE 0
#define GSS_S_CONTINUE_NEEDED 1
#define GSS_ERROR(x) ((x) & 0xffff0000ul)

/* uxgss.c */
extern void *freescp_gss_hostbased_service(void);
OM_uint32 freescp_gss_import_name(OM_uint32 *, void *, void *, void **);
OM_uint32 freescp_gss_release_name(OM_uint32 *, void **);
OM_uint32 freescp_gss_release_buffer(OM_uint32 *, void *);
OM_uint32 freescp_gss_delete_sec_context(OM_uint32 *, void **, void *);
OM_uint32 freescp_gss_display_status(OM_uint32 *, OM_uint32, int, void *, OM_uint32 *, void *);
OM_uint32 freescp_gss_init_sec_context(OM_uint32 *, void **ctx, void *name, void *mech, OM_uint32 flags, OM_uint32 time_req, void *input, void *output);

#define GSS_C_NT_HOSTBASED_SERVICE freescp_gss_hostbased_service()
#define gss_import_name(min, buf, type, name) freescp_gss_import_name(min, buf, type, (void **)(name))
#define gss_release_name(min, name) freescp_gss_release_name(min, (void **)(name))
#define gss_release_buffer(min, buf) freescp_gss_release_buffer(min, buf)
#define gss_delete_sec_context(min, ctx, buf) freescp_gss_delete_sec_context(min, (void **)(ctx), buf)
#define gss_display_status(min, status, type, mech, context, msg) freescp_gss_display_status(min, status, type, mech, context, msg)
#define gss_init_sec_context(min, cred, ctx, name, mech, flags, time, bindings, in, actual, out, ret, rec) \
    freescp_gss_init_sec_context(min, (void **)(ctx), name, mech, flags, (OM_uint32)(time), in, out)
#endif
