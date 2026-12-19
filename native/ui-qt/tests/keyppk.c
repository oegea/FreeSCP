/*
 * keyppk.c — test helper for freescp-bridge-cli: write an OpenSSH private key as a PuTTY .ppk
 * (what puttygen does), so the tests can make .ppk fixtures without PuTTY installed.
 */
#include "putty.h"
#include "ssh.h"

/* 0 = written, 1 = wrong passphrase, 2 = other failure */
int freescp_test_openssh_to_ppk(const char *in, const char *out, const char *passphrase)
{
    const char *err = NULL;
    char *pp = (passphrase && *passphrase) ? dupstr(passphrase) : NULL;
    Filename *fin = filename_from_str(in);
    int type = key_type(fin);
    ssh2_userkey *key = import_ssh2(fin, type, pp, &err);
    filename_free(fin);
    if (key == SSH2_WRONG_PASSPHRASE) { sfree(pp); return 1; }
    if (!key) { sfree(pp); return 2; }
    Filename *fout = filename_from_str(out);
    random_ref();          /* the encryption salt and check bytes come from the PRNG */
    bool ok = ppk_save_f(fout, key, pp, &ppk_save_default_parameters);
    random_unref();
    filename_free(fout);
    sfree(pp);
    ssh_key_free(key->key);
    sfree(key->comment);
    sfree(key);
    return ok ? 0 : 2;
}
