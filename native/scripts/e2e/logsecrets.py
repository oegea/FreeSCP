#!/usr/bin/env python3
"""logsecrets.py <file or directory> <secret>... : which secrets are in these files, in any form a log could show them:
as they are, base64 (also inside of a longer value, like "user:password"), percent-encoded, UTF-16, and in hexadecimal dumps,
also when they are broken over two lines. Prints them; exit code 1 if there are any, 2 if there is no file to look at."""
import base64, os, re, sys, urllib.parse

def forms(secret):
    raw = secret.encode()
    out = {"plain": raw, "percent": urllib.parse.quote(secret, safe="").encode(), "utf-16": secret.encode("utf-16-le")}
    for shift in range(3):              # what does not depend on the bytes before and after it
        b = base64.b64encode(b"\0" * shift + raw).rstrip(b"=")
        b = b[{0: 0, 1: 2, 2: 3}[shift]:]
        out["base64+%d" % shift] = b[:-1] if (len(raw) + shift) % 3 else b
    out["hex"] = raw.hex().encode()
    return out

def dumped(data):                       # the bytes of "  00000010  77 69 6e ..  win" lines, one after the other
    text = b""
    for line in data.split(b"\n"):
        m = re.search(rb"[0-9a-fA-F]{4,8}[: ]\s+((?:[0-9a-fA-F]{2}[ -]+){1,16})", line)
        if m: text += bytes.fromhex(re.sub(rb"[^0-9a-fA-F]", b"", m.group(1)).decode())
    return text

target, secrets = sys.argv[1], sys.argv[2:]
files = [target] if os.path.isfile(target) else [os.path.join(d, f) for d, _, fs in os.walk(target) for f in fs]
if not files: print("no log to look at: " + target); sys.exit(2)
bad = False
for f in files:
    data = open(f, "rb").read(); dump = dumped(data)
    for s in secrets:
        for name, form in forms(s).items():
            if len(form) >= 5 and (form in data or (name == "plain" and form in dump) or (name == "hex" and form in data.lower())):
                print("%s: '%s' (%s)" % (f, s, name)); bad = True
sys.exit(1 if bad else 0)
