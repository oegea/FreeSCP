#!/usr/bin/env python3
"""A tiny FTPS (explicit TLS) server whose data connections present a certificate of their own.

    ftps_datacert.py <port> <control.pem> <control.key> <data.pem> <data.key>

With the control connection's certificate given twice it is a normal server; with another one it
stands for somebody who got in between on the data connection (WinSCP issue 2500): the client must
not send or accept a file there. Uploads are kept in memory and reported on stdout.
"""
import socket, ssl, sys, threading

port = int(sys.argv[1])
def context(cert, key):
    c = ssl.SSLContext(ssl.PROTOCOL_TLS_SERVER); c.load_cert_chain(cert, key); return c
control, data = context(*sys.argv[2:4]), context(*sys.argv[4:6])
BODY = b"file contents\n"

def session(conn):
    private = False; listener = None; f = conn.makefile("rb")
    def say(s): conn.sendall((s + "\r\n").encode())
    def transfer(send):
        say("150 Here it comes"); raw, _ = listener.accept(); raw.settimeout(20)
        try:
            d = data.wrap_socket(raw, server_side=True) if private else raw
            got = b""
            if send is not None: d.sendall(send)
            else:
                while True:
                    b = d.recv(65536)
                    if not b: break
                    got += b
                print("RECEIVED %d bytes" % len(got), flush=True)
            if private:
                try: d = d.unwrap()
                except OSError: pass
            d.close(); say("226 Done")
        except OSError as e:
            print("DATA FAILED %s" % e, flush=True); raw.close(); say("426 Data connection failed")
    say("220 ready")
    while True:
        line = f.readline()          # f changes when TLS starts
        if not line: break
        cmd, _, arg = line.decode("utf-8", "replace").strip().partition(" "); cmd = cmd.upper()
        if cmd == "AUTH":
            say("234 go"); conn = control.wrap_socket(conn, server_side=True); f = conn.makefile("rb")
        elif cmd == "USER": say("331 password")
        elif cmd == "PASS": say("230 in")
        elif cmd == "PWD": say('257 "/"')
        elif cmd == "SYST": say("215 UNIX Type: L8")
        elif cmd == "PROT": private = arg.upper() == "P"; say("200 ok")
        elif cmd == "PASV":
            if listener: listener.close()
            listener = socket.create_server(("127.0.0.1", 0)); listener.settimeout(20); p = listener.getsockname()[1]
            say("227 Entering Passive Mode (127,0,0,1,%d,%d)" % (p >> 8, p & 255))
        elif cmd == "LIST": transfer(b"-rw-r--r-- 1 u g %d Jan 15 2026 remote.txt\r\n" % len(BODY))
        elif cmd == "RETR": transfer(BODY)
        elif cmd == "STOR": transfer(None)
        elif cmd in ("PBSZ", "TYPE", "CWD", "OPTS", "NOOP"): say("250 ok" if cmd == "CWD" else "200 ok")
        elif cmd == "QUIT": say("221 bye"); break
        else: say("502 not implemented")
    conn.close()

def guarded(conn):
    try: session(conn)
    except OSError: pass

s = socket.create_server(("127.0.0.1", port))
print("ready", flush=True)
while True: threading.Thread(target=guarded, args=(s.accept()[0],), daemon=True).start()
