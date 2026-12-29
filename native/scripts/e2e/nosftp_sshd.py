#!/usr/bin/env python3
"""An SSH server without SFTP, for "Allow SCP fallback" (needs asyncssh, see servers.sh).

  nosftp_sshd.py <port> <dir for the host key> <container>

User "shell", password "only-shell". What the client runs is run by sh in that Docker container (never on this
machine); the sftp subsystem is refused. Listens on 127.0.0.1.
"""
import asyncio, os, sys
import asyncssh


class Server(asyncssh.SSHServer):
    def begin_auth(self, username):
        return True

    def password_auth_supported(self):
        return True

    def validate_password(self, username, password):
        return username == "shell" and password == "only-shell"


# Refused before asyncssh takes the session for started: OpenSSH lets a client ask for something else after that
asyncssh.channel.SSHServerChannel._process_subsystem_request = lambda self, packet: False


async def handle(process):
    if "sftp" in (process.command or ""):        # the client looks for the program itself
        process.exit(1)
        return
    args = ["docker", "exec", "-i", sys.argv[3], "sh"] + (["-c", process.command] if process.command else [])
    child = await asyncio.create_subprocess_exec(*args, stdin=asyncio.subprocess.PIPE, stdout=asyncio.subprocess.PIPE, stderr=asyncio.subprocess.PIPE)
    await process.redirect(stdin=child.stdin, stdout=child.stdout, stderr=child.stderr)
    process.exit(await child.wait())


async def main():
    keyfile = os.path.join(sys.argv[2], "nosftp_host_key")
    if not os.path.exists(keyfile):
        asyncssh.generate_private_key("ssh-ed25519").write_private_key(keyfile)
    await asyncssh.create_server(Server, "127.0.0.1", int(sys.argv[1]), server_host_keys=[keyfile], process_factory=handle, encoding=None)
    print("ready", flush=True)
    await asyncio.Event().wait()


asyncio.run(main())
