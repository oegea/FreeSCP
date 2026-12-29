#!/usr/bin/env python3
"""A small FTP server for what the vsftpd of the other tests cannot show (standard library only).

  miniftp.py <port> <logfile> <directory> [option ...]

Options:  acct        logging in needs an account (332 after PASS)
          mlsd        MLST/MLSD are offered; the names listed by MLSD get the suffix ".mlsd"
          badpasv     PASV answers with an address that is not this machine's (a server behind NAT)
          host        HOST is accepted (RFC 7151)
          refuse      the command "SITE REFUSED" is refused
Every command received is a line of <logfile> (the password is not written). Listens on 127.0.0.1 and ::1.
"""
import os, socket, sys, threading, time

port, logfile, root = int(sys.argv[1]), sys.argv[2], sys.argv[3]
opts = sys.argv[4:]


def log(line):
    with open(logfile, "a") as f:
        f.write(line + "\n")


def serve(c, family):
    f = c.makefile("rb")
    cwd, data, first = "/", None, "4" if family == socket.AF_INET else "6"
    log("* connection over IPv" + first)

    def say(text):
        c.sendall((text + "\r\n").encode())

    def path(arg):
        return os.path.normpath(os.path.join(cwd, arg)) if arg else cwd

    def listen():
        s = socket.socket(family, socket.SOCK_STREAM)
        s.bind((c.getsockname()[0], 0))
        s.listen(1)
        s.settimeout(10)
        return s

    def send(blob):
        try:
            d, _ = data.accept()
            d.sendall(blob)
            d.close()
            say("226 Done.")
        except OSError:
            say("425 No data connection.")
        finally:
            data.close()

    say("220 miniftp")
    while True:
        line = f.readline()
        if not line:
            return
        line = line.decode("utf-8", "replace").strip()
        cmd, _, arg = line.partition(" ")
        cmd = cmd.upper()
        log("PASS ***" if cmd == "PASS" else line)
        if cmd == "USER": say("331 Password?")
        elif cmd == "PASS": say("332 Account?" if "acct" in opts else "230 Welcome.")
        elif cmd == "ACCT": say("230 Welcome." if arg == "billing" else "530 Wrong account.")
        elif cmd == "HOST": say("220 Host ok." if "host" in opts else "502 No.")
        elif cmd == "FEAT":
            feats = [" UTF8", " MDTM"] + ([" MLST type*;size*;modify*;"] if "mlsd" in opts else []) + ([" HOST"] if "host" in opts else [])
            say("211-Features:\r\n" + "\r\n".join(feats) + "\r\n211 End")
        elif cmd == "SYST": say("215 UNIX Type: L8")
        elif cmd in ("TYPE", "OPTS", "NOOP", "CLNT", "MODE", "STRU"): say("200 Ok.")
        elif cmd == "SITE": say("550 Refused." if "refuse" in opts and arg == "REFUSED" else "200 Ok.")
        elif cmd == "PWD": say('257 "%s"' % cwd)
        elif cmd == "CWD":
            if os.path.isdir(root + path(arg)): cwd = path(arg); say("250 Ok.")
            else: say("550 No such directory.")
        elif cmd == "PASV":
            if family != socket.AF_INET: say("522 Use EPSV."); continue
            data = listen(); p = data.getsockname()[1]
            say("227 Entering Passive Mode (%s,%d,%d)" % ("127,0,0,9" if "badpasv" in opts else "127,0,0,1", p >> 8, p & 255))
        elif cmd == "EPSV":
            data = listen(); say("229 Entering Extended Passive Mode (|||%d|)" % data.getsockname()[1])
        elif cmd in ("LIST", "MLSD"):
            words = arg.split() if cmd == "LIST" else []
            hidden = "-a" in words
            rows = []
            for n in sorted(os.listdir(root + cwd)):
                if n.startswith(".") and cmd == "LIST" and not hidden: continue
                st = os.stat(root + cwd + "/" + n); d = os.path.isdir(root + cwd + "/" + n)
                if cmd == "MLSD": rows.append("type=%s;size=%d;modify=%s; %s.mlsd" % ("dir" if d else "file", st.st_size, time.strftime("%Y%m%d%H%M%S", time.gmtime(st.st_mtime)), n))
                else: rows.append("%s 1 u g %d %s %s" % ("drwxr-xr-x" if d else "-rw-r--r--", st.st_size, time.strftime("%b %d %H:%M", time.gmtime(st.st_mtime)), n))
            say("150 Here it comes."); send("".join(r + "\r\n" for r in rows).encode())
        elif cmd == "MDTM":
            try: say("213 " + time.strftime("%Y%m%d%H%M%S", time.gmtime(os.stat(root + path(arg)).st_mtime)))
            except OSError: say("550 No.")
        elif cmd == "SIZE":
            try: say("213 %d" % os.stat(root + path(arg)).st_size)
            except OSError: say("550 No.")
        elif cmd == "RETR":
            say("150 Here it comes."); send(open(root + path(arg), "rb").read())
        elif cmd == "QUIT": say("221 Bye."); return
        else: say("502 Not implemented.")


def accept(s, family):
    while True:
        c, _ = s.accept()
        threading.Thread(target=lambda: (serve(c, family), c.close()), daemon=True).start()


for fam, addr in ((socket.AF_INET, "127.0.0.1"), (socket.AF_INET6, "::1")):
    try:
        s = socket.socket(fam, socket.SOCK_STREAM)
        s.setsockopt(socket.SOL_SOCKET, socket.SO_REUSEADDR, 1)
        if fam == socket.AF_INET6: s.setsockopt(socket.IPPROTO_IPV6, socket.IPV6_V6ONLY, 1)
        s.bind((addr, port)); s.listen(20)
        threading.Thread(target=accept, args=(s, fam), daemon=True).start()
    except OSError as e:
        log("* no IPv%s: %s" % ("4" if fam == socket.AF_INET else "6", e))
log("* ready")
while True:
    time.sleep(60)
