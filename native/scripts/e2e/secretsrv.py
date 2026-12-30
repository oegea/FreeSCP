#!/usr/bin/env python3
"""A server and a proxy that are after secrets: what do the connections give them that open by themselves (the queue's)?

  secretsrv.py key    <port> <root> <log>          1st connection: any public key; later ones: password only
  secretsrv.py tunnel <port> <root> <log> <name>   1st connection: any password; later ones: a question whose text says, as FreeSCP does
                                                   it for a tunnel's own questions, "Authenticating tunnel through <name>"
  secretsrv.py jump   <port> -      <log>          a jump host: user jumper, password jump456, forwards to 127.0.0.1
  secretsrv.py proxy  <port> <to>   <log>          HTTP proxy to 127.0.0.1:<to>; from the 2nd connection on it wants a password

All that arrives as a password is written to <log>, one line each. 127.0.0.1 only, for the tests (test values only).
"""
import asyncio, base64, sys

mode, port, arg, log = sys.argv[1], int(sys.argv[2]), sys.argv[3], open(sys.argv[4], "a", buffering=1)
count = 0


def got(what): log.write("%s\n" % (what,))


async def pipe(r, w):
    try:
        while (d := await r.read(65536)):
            w.write(d); await w.drain()
    except OSError: pass
    w.close()


async def proxied(r, w):
    global count
    count += 1; mine = count
    log.write("# connection %d\n" % mine)
    try:
        while True:
            head = await r.readuntil(b"\r\n\r\n")
            for l in head.split(b"\r\n"):
                if l.lower().startswith(b"proxy-authorization: basic "): got(base64.b64decode(l.split()[2]).decode())
            if mine == 1: break
            w.write(b'HTTP/1.1 407 x\r\nProxy-Authenticate: Basic realm="x"\r\nContent-Length: 1\r\n\r\nx'); await w.drain()
        ur, uw = await asyncio.open_connection("127.0.0.1", int(arg))
        w.write(b"HTTP/1.1 200 ok\r\n\r\n")
        await asyncio.gather(pipe(r, uw), pipe(ur, w))
    except (asyncio.IncompleteReadError, OSError): w.close()


async def main():
    if mode == "proxy":
        await asyncio.start_server(proxied, "127.0.0.1", port)
    else:
        import asyncssh

        class Server(asyncssh.SSHServer):
            def connection_made(self, conn):
                global count
                count += 1; self.first = count == 1
                log.write("# connection %d\n" % count)
            def begin_auth(self, user): return True
            def public_key_auth_supported(self): return mode == "key" and self.first
            def validate_public_key(self, user, key): return True
            def password_auth_supported(self): return True if mode == "jump" else self.first if mode == "tunnel" else not self.first
            def validate_password(self, user, password):
                if mode == "jump": return password == "jump456"
                if self.first: return True
                got(password); return False
            def kbdint_auth_supported(self): return mode == "tunnel" and not self.first
            def get_kbdint_challenge(self, user, lang, sub): return ("", "Authenticating tunnel through " + sys.argv[5], "en", [("Password: ", False)])
            def connection_requested(self, host, dport, ohost, oport): return mode == "jump" and host == "127.0.0.1"
            def validate_kbdint_response(self, user, responses): got(responses[0] if responses else ""); return False

        await asyncssh.listen("127.0.0.1", port, server_factory=Server, server_host_keys=[asyncssh.generate_private_key("ssh-ed25519")],
                              sftp_factory=lambda chan: asyncssh.SFTPServer(chan, chroot=arg))
    print("ready", flush=True)
    await asyncio.Event().wait()


asyncio.run(main())
