#!/usr/bin/env python3
"""A misbehaving SSH agent on a Unix socket, for native/scripts/e2e-features.sh (section agent).

  fakeagent.py <socket> <mode>

  mute     accepts the connection, reads, never answers
  close    closes the connection as soon as it is made
  garbage  answers with a length field far beyond what an agent may send
  short    announces a 100-byte answer, sends 3 bytes and closes
  failure  answers every request with SSH_AGENT_FAILURE
  http     answers like something that is not an agent at all

A client must survive all of them and go on to the next authentication method.
"""
import os, socket, sys, threading, time

path, mode = sys.argv[1], sys.argv[2]
if os.path.exists(path):
    os.unlink(path)
srv = socket.socket(socket.AF_UNIX, socket.SOCK_STREAM)
srv.bind(path)
srv.listen(8)

def serve(c):
    try:
        if mode == "close":
            return
        if mode == "mute":
            while c.recv(4096):
                pass
            time.sleep(3600)
            return
        while True:
            head = b""
            while len(head) < 4:
                d = c.recv(4 - len(head))
                if not d:
                    return
                head += d
            n = int.from_bytes(head, "big")
            body = b""
            while len(body) < n:
                d = c.recv(n - len(body))
                if not d:
                    return
                body += d
            if mode == "garbage":
                c.sendall(b"\xff\xff\xff\xf0" + b"x" * 64)
            elif mode == "short":
                c.sendall((100).to_bytes(4, "big") + b"abc")
                return
            elif mode == "http":
                c.sendall(b"HTTP/1.1 400 Bad Request\r\n\r\n")
                return
            else:
                c.sendall((1).to_bytes(4, "big") + bytes([5]))   # SSH_AGENT_FAILURE
    except OSError:
        pass
    finally:
        try:
            c.close()
        except OSError:
            pass

print("ready", flush=True)
while True:
    conn, _ = srv.accept()
    threading.Thread(target=serve, args=(conn,), daemon=True).start()
