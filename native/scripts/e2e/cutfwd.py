#!/usr/bin/env python3
"""TCP forwarder that cuts the first connection once, in the middle of a transfer.

    cutfwd.py <port> <target port> <bytes>

Everything goes to 127.0.0.1:<target port>. The first connection is closed after the client has sent
<bytes>; the following ones are left alone, so a client that logs in again can finish.
"""
import socket, sys, threading

port, target, limit = map(int, sys.argv[1:4])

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

server = socket.create_server(("127.0.0.1", port)); first = True
while True:
    client, _ = server.accept(); up = socket.create_connection(("127.0.0.1", target))
    threading.Thread(target=pump, args=(client, up, limit if first else 0), daemon=True).start()
    threading.Thread(target=pump, args=(up, client, 0), daemon=True).start()
    first = False
