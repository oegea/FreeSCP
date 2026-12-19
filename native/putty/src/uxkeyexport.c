/*
 * uxkeyexport.c — convert a PuTTY .ppk private key to the OpenSSH format, so the system `ssh`
 * client (Open Terminal) can authenticate with the key of the session. OpenSSH cannot read .ppk.
 */
#include "putty.h"
#include "ssh.h"

/*
 * Reads the .ppk `in` (decrypted with `passphrase`, may be NULL/empty) and writes it to `out` in
 * the new OpenSSH format, encrypted with the same passphrase. Returns 0 on success, 1 when the
 * passphrase is wrong, 2 on any other failure.
 */
int freescp_ppk_to_openssh(const char *in, const char *out, const char *passphrase)
{
    const char *err = NULL;
    const char *pp = (passphrase && *passphrase) ? passphrase : NULL;
    Filename *fin = filename_from_str(in);
    ssh2_userkey *key = ppk_load_f(fin, pp, &err);
    filename_free(fin);
    if (key == SSH2_WRONG_PASSPHRASE)
        return 1;
    if (!key)
        return 2;
    Filename *fout = filename_from_str(out);
    char *ppw = pp ? dupstr(pp) : NULL;
    random_ref();          /* the encryption salt and check bytes come from the PRNG */
    bool ok = export_ssh2(fout, SSH_KEYTYPE_OPENSSH_NEW, key, ppw);
    random_unref();
    sfree(ppw);
    filename_free(fout);
    ssh_key_free(key->key);
    sfree(key->comment);
    sfree(key);
    return ok ? 0 : 2;
}
