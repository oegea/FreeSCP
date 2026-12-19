#!/usr/bin/env python3
"""TCP forwarder whose behaviour a test changes while it runs (standard library only).

  switchfwd.py <port> <control file>

Listens on 127.0.0.1:<port>. The control file holds one word, read again for every connection and
every second:
  <host>:<port>   forward new connections there (existing ones keep their server)
  drop            close every connection now and refuse new ones
  hang            keep the connections open but pass no data either way (a dead network); new
                  connections are accepted (to the last server named) and get no data either

So one address can be served by another server (another host key: the man in the middle a host
key check must catch), and a session can lose its connection, abruptly or silently.
"""
import os, select, socket, sys, threading, time

PORT, CONTROL = int(sys.argv[1]), sys.argv[2]
conns, lock = [], threading.Lock()
last_target = [None]


def mode():
    try:
        with open(CONTROL) as f:
            return f.read().strip()
    except OSError:
        return "drop"


def close_all():
    with lock:
        for a, b in conns:
            for s in (a, b):
                try:
                    s.shutdown(socket.SHUT_RDWR)
                except OSError:
                    pass
                s.close()
        conns.clear()


def pump(client, server):
    try:
        while True:
            r, _, _ = select.select([client, server], [], [], 0.2)
            if mode() == "hang":
                continue
            for s in r:
                data = s.recv(65536)
                if not data:
                    return
                (server if s is client else client).sendall(data)
    except (OSError, ValueError):
        pass
    finally:
        for s in (client, server):
            try:
                s.close()
            except OSError:
                pass


def watcher():
    while True:
        if mode() == "drop":
            close_all()
        time.sleep(0.2)


def main():
    lsn = socket.socket(socket.AF_INET, socket.SOCK_STREAM)
    lsn.setsockopt(socket.SOL_SOCKET, socket.SO_REUSEADDR, 1)
    lsn.bind(("127.0.0.1", PORT))
    lsn.listen(16)
    threading.Thread(target=watcher, daemon=True).start()
    while True:
        client, _ = lsn.accept()
        target = mode()
        if ":" in target:
            last_target[0] = target
        elif target == "hang" and last_target[0]:
            target = last_target[0]
        else:
            client.close()
            continue
        host, port = target.rsplit(":", 1)
        try:
            server = socket.create_connection((host, int(port)), timeout=10)
            server.settimeout(None)
        except OSError:
            client.close()
            continue
        with lock:
            conns.append((client, server))
        threading.Thread(target=pump, args=(client, server), daemon=True).start()


if __name__ == "__main__":
    main()
