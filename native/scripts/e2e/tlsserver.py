#!/usr/bin/env python3
"""A TLS server that says what the client did: for the page TLS/SSL of Advanced Site Settings (standard library only).

  tlsserver.py ftp|dav <port> <logfile> <directory> <cert.pem> <key.pem> [option ...]

ftp: explicit TLS (AUTH TLS, before it nothing else is answered); dav: WebDAV over HTTPS. User u, password p.
Options:  ca=<file>       the client has to show a certificate of this authority
          min=, max=      TLS versions: 1.0, 1.1, 1.2, 1.3
          reuse           ftp: a data connection that does not continue the TLS session of the control connection is refused
          redirect=<url>  dav: every request is sent on to there
Everything received is a line of <logfile>, the password too: nothing else secret may ever arrive here. Listens on 127.0.0.1.
"""
import base64, http.server, os, socket, ssl, sys, threading, time, urllib.parse, warnings

warnings.simplefilter("ignore", DeprecationWarning)      # (old versions are what it is for)

kind, port, logfile, root, cert, key = sys.argv[1], int(sys.argv[2]), sys.argv[3], sys.argv[4], sys.argv[5], sys.argv[6]
opts = dict(a.partition("=")[::2] for a in sys.argv[7:])
VERSION = {"1.0": ssl.TLSVersion.TLSv1, "1.1": ssl.TLSVersion.TLSv1_1, "1.2": ssl.TLSVersion.TLSv1_2, "1.3": ssl.TLSVersion.TLSv1_3}
context = ssl.SSLContext(ssl.PROTOCOL_TLS_SERVER)
context.set_ciphers("ALL:@SECLEVEL=0")
context.minimum_version = VERSION[opts.get("min", "1.0")]
context.maximum_version = VERSION[opts.get("max", "1.3")]
context.load_cert_chain(cert, key)
if "ca" in opts:
    context.load_verify_locations(opts["ca"])
    context.verify_mode = ssl.CERT_REQUIRED


def log(line):
    with open(logfile, "a") as f:
        f.write(line + "\n")


def secure(conn, what):
    try:
        c = context.wrap_socket(conn, server_side=True)
    except (OSError, ssl.SSLError) as e:
        log("* %s: TLS failed: %s" % (what, getattr(e, "reason", e)))
        raise OSError("TLS")
    who = (c.getpeercert() or {}).get("subject", ())
    log("* %s: %s certificate=%s %s" % (what, c.version(), ",".join(v for r in who for k, v in r if k == "commonName") or "-", "reused" if c.session_reused else "new"))
    return c


def rows(path):
    for n in sorted(os.listdir(path)):
        st = os.stat(path + "/" + n)
        yield n, os.path.isdir(path + "/" + n), st.st_size, st.st_mtime


def ftp(conn):
    f, cwd, listener, private = conn.makefile("rb"), "/", None, False

    def say(s): conn.sendall((s + "\r\n").encode())

    def full(arg): return root + os.path.normpath(os.path.join(cwd, arg))

    def transfer(send=None, to=None):
        say("150 Here it comes")
        raw, _ = listener.accept()
        raw.settimeout(20)
        try:
            d = secure(raw, "data") if private else raw
            if "reuse" in opts and not (private and d.session_reused):
                d.close(); say("522 SSL connection failed: session reuse required"); return
            if to is None: d.sendall(send)
            else:
                with open(to, "wb") as out:
                    while True:
                        b = d.recv(65536)
                        if not b: break
                        out.write(b)
            if private:
                try: d = d.unwrap()
                except OSError: pass
            d.close(); say("226 Done")
        except OSError as e:
            raw.close(); say("426 Data connection failed")

    say("220 ready")
    encrypted = False
    while True:
        line = f.readline()
        if not line: break
        text = line.decode("utf-8", "replace").strip(); log(text)
        cmd, _, arg = text.partition(" "); cmd = cmd.upper()
        if cmd == "AUTH": say("234 go"); conn = secure(conn, "control"); f = conn.makefile("rb"); encrypted = True
        elif not encrypted: say("530 TLS first")
        elif cmd == "USER": say("331 password")
        elif cmd == "PASS": say("230 in" if arg == "p" else "530 no")
        elif cmd == "PWD": say('257 "%s"' % cwd)
        elif cmd == "SYST": say("215 UNIX Type: L8")
        elif cmd == "PROT": private = arg.upper() == "P"; say("200 ok")
        elif cmd == "PASV":
            if listener: listener.close()
            listener = socket.create_server(("127.0.0.1", 0)); listener.settimeout(20); p = listener.getsockname()[1]
            say("227 Entering Passive Mode (127,0,0,1,%d,%d)" % (p >> 8, p & 255))
        elif cmd == "CWD":
            if os.path.isdir(full(arg)): cwd = os.path.normpath(os.path.join(cwd, arg)); say("250 ok")
            else: say("550 no")
        elif cmd == "LIST":
            transfer("".join("%s 1 u g %d %s %s\r\n" % ("drwxr-xr-x" if d else "-rw-r--r--", s, time.strftime("%b %d %H:%M", time.gmtime(t)), n) for n, d, s, t in rows(full(""))).encode())
        elif cmd == "RETR": transfer(open(full(arg), "rb").read())
        elif cmd == "STOR": transfer(to=full(arg))
        elif cmd in ("PBSZ", "TYPE", "OPTS", "NOOP"): say("200 ok")
        elif cmd == "QUIT": say("221 bye"); break
        else: say("502 not implemented")
    conn.close()


class Dav(http.server.BaseHTTPRequestHandler):
    protocol_version = "HTTP/1.1"

    def log_message(self, *a): pass

    def answer(self, code, body=b"", **headers):
        self.send_response(code)
        for n, v in headers.items(): self.send_header(n.replace("_", "-"), v)
        self.send_header("Content-Length", str(len(body))); self.end_headers()
        if self.command != "HEAD": self.wfile.write(body)

    def handle_one(self):
        body = self.rfile.read(int(self.headers.get("Content-Length") or 0))
        given = self.headers.get("Authorization") or ""
        try: who = base64.b64decode(given[6:]).decode()
        except ValueError: who = "?"
        log("%s %s [%s]" % (self.command, self.path, who or "-"))
        if "redirect" in opts: return self.answer(301, Location=opts["redirect"] + self.path.lstrip("/"))
        if who != "u:p": return self.answer(401, WWW_Authenticate='Basic realm="test"')
        path = urllib.parse.unquote(self.path); full = root + os.path.normpath(path)
        if self.command == "OPTIONS": return self.answer(200, DAV="1,2", Allow="OPTIONS,GET,PUT,PROPFIND")
        if self.command == "PUT": open(full, "wb").write(body); return self.answer(201)
        if not os.path.exists(full): return self.answer(404)
        if self.command in ("GET", "HEAD"): return self.answer(200, open(full, "rb").read())
        if self.command != "PROPFIND": return self.answer(405)
        out = ['<?xml version="1.0" encoding="utf-8"?><D:multistatus xmlns:D="DAV:">']
        listed = [(path, os.path.isdir(full), os.path.getsize(full), os.path.getmtime(full))]
        if self.headers.get("Depth") == "1" and listed[0][1]: listed += [(path.rstrip("/") + "/" + n + ("/" if d else ""), d, s, t) for n, d, s, t in rows(full)]
        for p, d, s, t in listed:
            # (raw=1: as a server that forgets to encode what is special in a URL)
            href = p if "raw" in opts else urllib.parse.quote(p)
            out.append("<D:response><D:href>%s</D:href><D:propstat><D:prop><D:resourcetype>%s</D:resourcetype><D:getcontentlength>%d</D:getcontentlength><D:getlastmodified>%s</D:getlastmodified>"
                       "</D:prop><D:status>HTTP/1.1 200 OK</D:status></D:propstat></D:response>" % (href.replace("&", "&amp;"), "<D:collection/>" if d else "", s, time.strftime("%a, %d %b %Y %H:%M:%S GMT", time.gmtime(t))))
        self.answer(207, "".join(out + ["</D:multistatus>"]).encode(), Content_Type="application/xml; charset=utf-8")

    do_OPTIONS = do_PROPFIND = do_GET = do_HEAD = do_PUT = handle_one


def guarded(conn):
    try:
        if kind == "ftp": ftp(conn)
        else: Dav(secure(conn, "control"), ("127.0.0.1", port), None)
    except OSError:
        pass
    try: conn.close()
    except OSError: pass


s = socket.create_server(("127.0.0.1", port))
log("* ready")
while True:
    threading.Thread(target=guarded, args=(s.accept()[0],), daemon=True).start()
