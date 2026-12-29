#!/usr/bin/env python3
"""SSH/SFTP test server whose users can change their password, or have to (needs asyncssh, see servers.sh).

  passwd_sshd.py <port> <dir> [<container>]     listens on 127.0.0.1, serves <dir>/root

  normal / old-secret     SSH's own password change request (RFC 4252, 8.) at any time
  expired / old-secret    the server demands a new password at the first login (the same request)
  pam / old-secret        the same with keyboard-interactive questions, as OpenSSH with PAM asks them
A new password needs 8 characters; a shorter one is asked for again. <dir>/passwords has the present ones ("user password
[expired]"), <dir>/log what was tried. What a client runs (SCP) is run by sh in that Docker container, never on this machine.
"""
import asyncio, os, sys
import asyncssh

DIR = sys.argv[2]
FILE, LOG = os.path.join(DIR, "passwords"), os.path.join(DIR, "log")


def load():
    return {l.split()[0]: l.split()[1:] for l in open(FILE) if l.strip()}


def store(user, password):
    u = load()
    u[user] = [password]
    with open(FILE + ".new", "w") as f:
        f.writelines(" ".join([k] + v) + "\n" for k, v in u.items())
    os.rename(FILE + ".new", FILE)


def log(*what):
    with open(LOG, "a") as f:
        print(*what, file=f)


class Server(asyncssh.SSHServer):
    def begin_auth(self, username):
        self.user, self.step = username, 0
        return True

    def password_auth_supported(self):
        return self.user != "pam"

    def public_key_auth_supported(self):
        return False

    def kbdint_auth_supported(self):
        return self.user == "pam"

    def validate_password(self, username, password):
        u = load().get(username)
        ok = u is not None and u[0] == password
        log("login", username, "ok" if ok else "wrong")
        if ok and "expired" in u:
            raise asyncssh.PasswordChangeRequired("Your password has expired.")
        return ok

    def change_password(self, username, old_password, new_password):
        u = load().get(username)
        if u is None or u[0] != old_password:
            log("change", username, "wrong")
            return False
        if len(new_password) < 8:
            log("change", username, "short")
            raise asyncssh.PasswordChangeRequired("The new password is too short.")
        store(username, new_password)
        log("change", username, "ok")
        return True

    # pam_unix with an expired password
    def get_kbdint_challenge(self, username, lang, submethods):
        self.step = 0
        return "", "", "en", [("Password: ", False)]

    def validate_kbdint_response(self, username, responses):
        u, r = load()[username], responses[0] if responses else ""
        if self.step in (0, 1):
            log("login", username, "ok" if r == u[0] else "wrong")
            if r != u[0]:
                return False
            if "expired" not in u:
                return True
            self.step += 1
            return "", "", "en", [("Current password: " if self.step == 1 else "New password: ", False)]
        if self.step == 2:
            self.new, self.step = r, 3
            return "", "", "en", [("Retype new password: ", False)]
        if r != self.new or len(r) < 8:
            log("change", username, "refused")
            return False
        store(username, r)
        log("change", username, "ok")
        return True


async def handle(process):
    if len(sys.argv) < 4:
        process.exit(1)
        return
    args = ["docker", "exec", "-i", sys.argv[3], "sh"] + (["-c", process.command] if process.command else [])
    child = await asyncio.create_subprocess_exec(*args, stdin=asyncio.subprocess.PIPE, stdout=asyncio.subprocess.PIPE, stderr=asyncio.subprocess.PIPE)
    await process.redirect(stdin=child.stdin, stdout=child.stdout, stderr=child.stderr)
    process.exit(await child.wait())


async def main():
    os.makedirs(os.path.join(DIR, "root"), exist_ok=True)
    open(LOG, "w").close()
    with open(FILE, "w") as f:
        f.write("normal old-secret\nexpired old-secret expired\npam old-secret expired\n")
    keyfile = os.path.join(DIR, "host_key")
    if not os.path.exists(keyfile):
        asyncssh.generate_private_key("ssh-ed25519").write_private_key(keyfile)
    await asyncssh.create_server(Server, "127.0.0.1", int(sys.argv[1]), server_host_keys=[keyfile],
                                 sftp_factory=lambda chan: asyncssh.SFTPServer(chan, chroot=os.path.join(DIR, "root")),
                                 process_factory=handle, encoding=None)
    print("ready", flush=True)
    await asyncio.Event().wait()


asyncio.run(main())
