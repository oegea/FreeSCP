#!/usr/bin/env python3
"""WinSCP's file encryption, written from its documentation (https://winscp.net/eng/docs/file_encryption) and not from
FreeSCP's or WinSCP's code: what FreeSCP writes has to be readable without it, and the reverse. Needs `cryptography`
(comes with asyncssh, see servers.sh). KEY = 64 hexadecimal digits.

  aesctr.py tree <key> <dir>                 every entry below dir: "d|f  <decrypted path>  <size>  <sha256>  enc|plain"
  aesctr.py find <key> <dir> <path>          where the entry with this decrypted path is on the disk
  aesctr.py cat  <key> <file>                the decrypted contents, to standard output
  aesctr.py put  <key> <file> <dir> [name]   an encrypted copy of a file in dir; prints its name
  aesctr.py mkdir <key> <dir> <name>         a directory with an encrypted name; prints it
  aesctr.py wrongkey <key> <dir>             another key, with which no name below dir can be decrypted. A key taken at random makes a
                                             name that looks right of one byte in 36 % of all cases, of five in 1.6 %

A name: Base64 of salt (16 bytes) and AES-256-CTR(name in UTF-8), "/" written as "_", without "=", and ".aesctr.enc".
A file: "aesctr..........", the salt (16 bytes), AES-256-CTR(contents). An empty file stays empty.
"""
import base64, hashlib, os, sys
from cryptography.hazmat.primitives.ciphers import Cipher, algorithms, modes

EXT, MAGIC = ".aesctr.enc", b"aesctr.........."


def ctr(key, salt, data):
    c = Cipher(algorithms.AES(key), modes.CTR(salt)).encryptor()
    return c.update(data) + c.finalize()


def name_of(key, stored):
    if not stored.endswith(EXT):
        return None
    b = stored[:-len(EXT)].replace("_", "/")
    try:
        raw = base64.b64decode(b + "=" * (-len(b) % 4), validate=True)
        return ctr(key, raw[:16], raw[16:]).decode("utf-8")
    except ValueError:             # only looks like one, or another key
        return None


def stored_name(key, name):
    salt = os.urandom(16)
    return base64.b64encode(salt + ctr(key, salt, name.encode("utf-8"))).decode().replace("/", "_").rstrip("=") + EXT


def contents(key, path):
    data = open(path, "rb").read()
    if not data:
        return data
    if data[:16] != MAGIC or len(data) < 32:
        raise SystemExit("not an encrypted file: %s" % path)
    return ctr(key, data[16:32], data[32:])


def entries(key, top, shown=""):
    for n in sorted(os.listdir(top)):
        path, plain = os.path.join(top, n), name_of(key, n)
        name = shown + (n if plain is None else plain)
        yield path, name, plain is not None
        if os.path.isdir(path):
            yield from entries(key, path, name + "/")


def main():
    cmd, key, a = sys.argv[1], bytes.fromhex(sys.argv[2]), sys.argv[3:]
    assert len(key) == 32
    if cmd == "tree":
        for path, name, enc in entries(key, a[0]):
            if os.path.isdir(path):
                print("d", name, "-", "-", "enc" if enc else "plain")
            else:
                data = contents(key, path) if enc else open(path, "rb").read()
                print("f", name, len(data), hashlib.sha256(data).hexdigest(), "enc" if enc else "plain")
    elif cmd == "find":
        found = [p for p, n, _ in entries(key, a[0]) if n == a[1]]
        print("\n".join(found))
        return 0 if len(found) == 1 else 1
    elif cmd == "cat":
        sys.stdout.buffer.write(contents(key, a[0]))
    elif cmd == "put":
        data, salt = open(a[0], "rb").read(), os.urandom(16)
        n = stored_name(key, a[2] if len(a) > 2 else os.path.basename(a[0]))
        with open(os.path.join(a[1], n), "wb") as f:
            f.write(MAGIC + salt + ctr(key, salt, data) if data else b"")
        print(n)
    elif cmd == "wrongkey":
        names = [n for _, dirs, files in os.walk(a[0]) for n in dirs + files if n.endswith(EXT)]
        assert names, "no encrypted names in " + a[0]
        for _ in range(100000):
            other = os.urandom(32)
            if other != key and all(name_of(other, n) is None for n in names):
                print(other.hex())
                return 0
        return 1
    elif cmd == "mkdir":
        n = stored_name(key, a[1])
        os.mkdir(os.path.join(a[0], n))
        print(n)
    return 0


sys.exit(main())
