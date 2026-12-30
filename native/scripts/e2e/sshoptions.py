#!/usr/bin/env python3
"""SSH servers for the options of Advanced Site Settings that the OpenSSH of the other tests cannot show.

  sshoptions.py kexinit <port> <logfile>          writes down the ciphers each client offers, and hangs up (standard library only)
  sshoptions.py cert <port> <dir> <ca.pub>        lets in who shows a certificate of this authority, and nobody else (needs asyncssh);
                                                  serves <dir>
Both listen on 127.0.0.1.
"""
import os, socket, sys

kind, port, where = sys.argv[1], int(sys.argv[2]), sys.argv[3]


def kexinit():
    s = socket.create_server(("127.0.0.1", port))
    print("ready", flush=True)
    while True:
        c, _ = s.accept()
        c.settimeout(3)
        c.sendall(b"SSH-2.0-kexinit\r\n")
        d = b""
        try:
            while True:
                b = c.recv(4096)
                if not b: break
                d += b
                p = d[d.find(b"\n") + 1:]
                if b"\n" in d and len(p) > 4 and len(p) >= 4 + int.from_bytes(p[:4], "big"): break
        except OSError:
            pass
        lists, q = [], d[d.find(b"\n") + 1:][6 + 16:]        # (length, padding, the message's number, cookie)
        for _ in range(3):
            n = int.from_bytes(q[:4], "big"); lists.append(q[4:4 + n].decode("ascii", "replace")); q = q[4 + n:]
        with open(where, "a") as f:
            f.write(lists[2] + "\n")
        c.close()


async def cert():
    import asyncio, asyncssh
    keyfile = os.path.join(where, "..", "cert_host_key")
    if not os.path.exists(keyfile):
        asyncssh.generate_private_key("ssh-ed25519").write_private_key(keyfile)
    authority = asyncssh.import_authorized_keys("cert-authority " + open(sys.argv[4]).read())
    await asyncssh.create_server(asyncssh.SSHServer, "127.0.0.1", port, server_host_keys=[keyfile], authorized_client_keys=authority, password_auth=False, kbdint_auth=False,
                                 sftp_factory=lambda chan: asyncssh.SFTPServer(chan, chroot=where))
    print("ready", flush=True)
    await asyncio.Event().wait()


if kind == "kexinit": kexinit()
else:
    import asyncio
    asyncio.run(cert())
