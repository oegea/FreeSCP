#!/usr/bin/env python3
"""TCP forwarder that cuts one connection once, in the middle of a transfer.

    cutfwd.py <port> <target port> <bytes> [<which connection>, 1 = the first]

Everything goes to 127.0.0.1:<target port>. That connection is closed after the client has sent
<bytes>; the others are left alone, so a client that logs in again can finish.
"""
import socket, sys, threading

port, target, limit = map(int, sys.argv[1:4]); which = int(sys.argv[4]) if len(sys.argv) > 4 else 1

def pump(a, b, most):
    sent = 0
    try:
        while True:
            data = a.recv(65536)
            if not data: break
            sent += len(data); b.sendall(data)
            if most and sent > most: print("CUT", flush=True); break
    except OSError: pass
    for s in (a, b):
        try: s.shutdown(socket.SHUT_RDWR)
        except OSError: pass

server = socket.create_server(("127.0.0.1", port)); number = 0; print("ready", flush=True)
while True:
    client, _ = server.accept(); number += 1; up = socket.create_connection(("127.0.0.1", target))
    threading.Thread(target=pump, args=(client, up, limit if number == which else 0), daemon=True).start()
    threading.Thread(target=pump, args=(up, client, 0), daemon=True).start()
