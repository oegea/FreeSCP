#!/usr/bin/env python3
"""An FTP proxy for each of WinSCP's types ("SITE %host", "USER %proxyuser, USER %user@%host", ...). Standard library only.

  ftpproxy.py <port> <logfile> <type 1-8> <proxy user> <proxy password> <host as it has to be named> <server's port> [refuse]

It takes exactly the login of its type and nothing else, then goes on to the FTP server on <server's port> of 127.0.0.1, also for the data
connections (PASV). `refuse`: it does not go to that host. Every command received is a line of <logfile>, with the passwords (test data):
nothing may come to it that is not meant for it. Listens on 127.0.0.1.
"""
import re, select, socket, sys, threading

port, logfile, kind, puser, ppass, named, target = int(sys.argv[1]), sys.argv[2], int(sys.argv[3]), sys.argv[4], sys.argv[5], sys.argv[6], int(sys.argv[7])
refuse = "refuse" in sys.argv[8:]


def log(line):
    with open(logfile, "a") as f:
        f.write(line + "\n")


class Wrong(Exception):
    pass


def relay(a, b):
    try:
        while True:
            for s in select.select([a, b], [], [], 60)[0]:
                d = s.recv(65536)
                if not d: return
                (b if s is a else a).sendall(d)
    except OSError:
        pass
    finally:
        a.close(); b.close()


def data(to):
    """A listener whose connection is passed on to that port"""
    s = socket.create_server(("127.0.0.1", 0)); s.settimeout(20)

    def go():
        try:
            c, _ = s.accept(); log("* data"); relay(c, socket.create_connection(("127.0.0.1", to), 10))
        except OSError: pass
        finally: s.close()
    threading.Thread(target=go, daemon=True).start()
    return s.getsockname()[1]


def serve(c):
    f = c.makefile("rb")

    def say(t): c.sendall((t + "\r\n").encode())

    def command(name):
        while True:
            line = f.readline()
            if not line: raise OSError("gone")
            t = line.decode("utf-8", "replace").rstrip("\r\n"); log(t)
            cmd, _, arg = t.partition(" ")
            if cmd == name: return arg
            raise Wrong("502 %s expected here, not %s" % (name, cmd))

    def proxy_login(user):
        if command("USER") != user: raise Wrong("530 Who is that?")
        say("331 Password of the proxy?")
        if command("PASS") != ppass: raise Wrong("530 Proxy login incorrect")

    def server(host):
        if host != named or refuse: raise Wrong("550 Not to %s" % host)
        s = socket.create_connection(("127.0.0.1", target), 10); r = s.makefile("rb"); r.readline(); log("* connected"); return s, r

    def ask(s, r, t):
        s.sendall((t + "\r\n").encode()); return r.readline().decode().rstrip("\r\n")

    try:
        say("220 proxy")
        first = None                       # what the server has answered to the last command already sent to it
        if kind in (1, 2, 4): proxy_login(puser); say("230 Hello " + puser)
        if kind == 1: s, r = server(command("SITE")); first = "220 Connected"
        elif kind == 3: s, r = server(command("OPEN")); first = "220 Connected"
        elif kind == 4: s, r = server(named)
        elif kind in (2, 5):
            user, _, host = command("USER").rpartition("@"); s, r = server(host); first = ask(s, r, "USER " + user)
        elif kind == 6:
            proxy_login(puser + "@" + named); s, r = server(named); first = "230 Connected"
        elif kind == 7:
            who, _, fire = command("USER").partition(" "); user, _, host = who.rpartition("@"); s, r = server(host); say("331 Password?")
            password = command("PASS"); say("332 Account of the proxy?")
            if (fire, command("ACCT")) != (puser, ppass): raise Wrong("530 Proxy login incorrect")
            ask(s, r, "USER " + user); first = ask(s, r, "PASS " + password)
        elif kind == 8:
            m = re.match(r"(.*)@([^@]*)@([^@]*)$", command("USER"))
            if not m: raise Wrong("530 USER user@proxyuser@host")
            s, r = server(m.group(3)); say("331 Passwords?")
            password, _, fire = command("PASS").rpartition("@")
            if (m.group(2), fire) != (puser, ppass): raise Wrong("530 Proxy login incorrect")
            ask(s, r, "USER " + m.group(1)); first = ask(s, r, "PASS " + password)
        if first: say(first)
    except Wrong as e:
        log("* refused: %s" % e); say(str(e)); c.close(); return

    def back():
        while True:
            line = r.readline()
            if not line: break
            m = re.match(rb"227 .*\((\d+),(\d+),(\d+),(\d+),(\d+),(\d+)\)", line)
            if m: p = data(int(m.group(5)) * 256 + int(m.group(6))); line = b"227 Entering Passive Mode (127,0,0,1,%d,%d)\r\n" % (p >> 8, p & 255)
            c.sendall(line)
        c.close()
    threading.Thread(target=back, daemon=True).start()
    while True:
        line = f.readline()
        if not line: break
        log(line.decode("utf-8", "replace").rstrip("\r\n")); s.sendall(line)
    s.close()


def guarded(c):
    try: serve(c)
    except OSError: pass
    finally: c.close()


s = socket.create_server(("127.0.0.1", port))
log("* ready")
while True:
    threading.Thread(target=guarded, args=(s.accept()[0],), daemon=True).start()
