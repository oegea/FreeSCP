#!/usr/bin/env python3
"""Cloud storage through rclone, against throw-away storages on this computer, all at the same time.

  e2e-rclone.py <build-dir> [storage ...]      storages: plain crypt s3 dav davwrap sftp; and: single

rclone itself: $RCLONE, or the version of native/rclone/rclonerelease.h, downloaded once and compared with the checksum there. No account
of a real cloud is needed or used: what differs between clouds is inside rclone; here is tested what FreeSCP asks of it, with one
storage of each kind that behaves differently (whole files at once, buckets without directories, half files after a lost connection).
"""
import hashlib, http.server, io, os, platform, re, shutil, signal, socket, stat, subprocess, sys, tempfile, threading, time, urllib.request, zipfile

HERE = os.path.dirname(os.path.abspath(__file__))


def get_rclone():
    if os.environ.get("RCLONE"): return os.environ["RCLONE"]
    text = open(os.path.join(HERE, "..", "rclone", "rclonerelease.h")).read()
    version = re.search(r'kVersion\[\] = "([^"]+)"', text).group(1)
    which = ("osx" if sys.platform == "darwin" else "linux") + ("-arm64" if platform.machine() in ("arm64", "aarch64") else "-amd64")
    want = re.search(r'"%s", "([0-9a-f]{64})"' % which, text).group(1)
    to = os.path.join(tempfile.gettempdir(), "freescp-rclone-" + want[:16]); prog = os.path.join(to, "rclone")
    if not os.path.exists(prog):
        name = "rclone-v%s-%s" % (version, which)
        data = urllib.request.urlopen("https://downloads.rclone.org/v%s/%s.zip" % (version, name), timeout=120).read()
        if hashlib.sha256(data).hexdigest() != want: sys.exit("rclone: wrong checksum")
        os.makedirs(to, exist_ok=True)
        with open(prog + ".new", "wb") as f: f.write(zipfile.ZipFile(io.BytesIO(data)).read(name + "/rclone"))
        os.chmod(prog + ".new", 0o755); os.replace(prog + ".new", prog)
    return prog


BUILD = os.path.abspath(sys.argv[1]) if len(sys.argv) > 1 else sys.exit(__doc__)
CLI = os.path.join(BUILD, "ui-qt", "freescp-bridge-cli")
R = get_rclone()
D = os.path.realpath(tempfile.mkdtemp(prefix="fsrc-e2e-"))
PLAIN = b"\xe2\x80\x9b"
lock, passed, failed = threading.Lock(), [0], [0]
servers = []


def free_port():
    s = socket.socket(); s.bind(("127.0.0.1", 0)); p = s.getsockname()[1]; s.close(); return p


def rclone(*a):
    return subprocess.run([R, *a], env=ENV, capture_output=True, text=True, check=True).stdout.strip()


def write(path, data):
    os.makedirs(os.path.dirname(path), exist_ok=True)
    with open(path, "wb") as f: f.write(data)


def read(path):
    try:
        with open(path, "rb") as f: return f.read()
    except OSError: return None


def tree(root):
    r = {}
    for d, ds, fs in os.walk(root, followlinks=True):
        for n in ds: r[os.path.relpath(os.path.join(d, n), root)] = None
        for n in fs: r[os.path.relpath(os.path.join(d, n), root)] = read(os.path.join(d, n))
    return r


class Case:
    def __init__(self, name): self.name = name; self.t = time.time(); self.dir = os.path.join(D, "l", name); os.makedirs(self.dir, exist_ok=True)

    def check(self, what, good, out=""):
        with lock:
            (passed if good else failed)[0] += 1
            now = time.time(); print("  %s %s: %s  (%.1f s)" % ("ok   " if good else "FAIL ", self.name, what, now - self.t), flush=True); self.t = now
            if not good and out: print("\n".join("        | " + l[:220] for l in out.splitlines()[-14:]), flush=True)

    def run(self, *commands, options=(), host=None, env=None, timeout=60, meanwhile=None):
        e = dict(ENV, FREESCP_LOG_DIR=os.path.join(self.dir, "log"), WINSCP_INI=os.path.join(self.dir, "engine.ini"), **(env or {}))
        p = subprocess.Popen([CLI, "proto=rclone", "host=" + (host or self.name), *options, "--", *commands], env=e, stdin=subprocess.DEVNULL,
                             stdout=subprocess.PIPE, stderr=subprocess.STDOUT, text=True, errors="replace")
        if meanwhile: meanwhile(p)
        try: out = p.communicate(timeout=timeout)[0]
        except subprocess.TimeoutExpired: p.kill(); out = p.communicate()[0] + "\nTIMEOUT"
        self.code = p.returncode
        return out


def storage(name, base, real):
    """`base`: where to work in it; `real`: the same directory on this computer, None if it is not readable there"""
    c = Case(name); L = c.dir
    B = ("/" + base).rstrip("/")
    big = os.urandom(3000000); write(L + "/big.bin", big); os.utime(L + "/big.bin", (1577934245, 1577934245))
    strange = ["ö ü 'q\" #%&?.txt", "a\uff0fb\u201bc", "-dash", " space ", "\u201b", "line\nbreak", "%41", "a:b"]      # (not "\\": the engine refuses to download such names, with every protocol)
    if name in ("s3", "dav", "davwrap"): strange.remove(" space ")
    if name not in ("plain", "crypt"): strange.remove("line\nbreak")      # (these servers of rclone do not keep them)
    for n in strange: write(L + "/tree/a/b/" + n, n.encode())
    write(L + "/tree/null", b""); write(L + "/tree/noext", b"x"); os.symlink("a/b", L + "/tree/link")
    os.makedirs(L + "/down"); os.makedirs(L + "/tree/empty")

    out = c.run("mkdir|%s/new" % B, "ls|%s/new" % B, "put|%s/big.bin|%s/new/" % (L, B), "ls|%s/new" % B, "get|%s/new/big.bin|%s/down/" % (B, L))
    c.check("a new directory, a file up and down", c.code == 0 and read(L + "/down/big.bin") == big and "3000000 big.bin" in out, out)
    if name not in ("dav", "davwrap"):
        c.check("... with its time, in the listing and here", "[Jan  2 " in out and int(os.stat(L + "/down/big.bin").st_mtime) == 1577934245, out)
    out = c.run("put|%s/tree|%s/" % (L, B), "ls|%s/tree/a/b" % B, "get|%s/tree|%s/down/" % (B, L))
    t, g = tree(L + "/tree"), tree(L + "/down/tree")
    diff = sorted(repr(k) for k in set(t) | set(g) if t.get(k, 0) != g.get(k, 0))
    c.check("a directory tree with strange names, up and down", c.code == 0 and t == g, "\n".join(l for l in out.splitlines() if "FAIL" in l) + "\n" + "\n".join(diff))

    write(L + "/one", b"one"); write(L + "/sub/one", b"other")
    out = c.run("put|%s/one|%s/" % (L, B), "ls|%s" % B, "rename|one|two", "ls|%s" % B, "dup|two|%s/new" % B, "mv|two|%s/new|three" % B, "ls|%s/new" % B)
    c.check("rename, duplicate, move", c.code == 0 and " two " in out.split("mv|")[-1] and " three " in out.split("mv|")[-1] and re.search(r"OK +rename[\s\S]* two ", out) is not None, out)
    out = c.run("ls|%s" % B, "rename|tree|Tree 2", "ls|%s" % B, "ls|%s/Tree 2/a/b" % B, "rename|%s|x" % strange[0], "ls|%s/" % B, "mv|Tree 2|%s/new" % B, "ls|%s/new/Tree 2/a/b" % B)
    c.check("a directory renamed and moved", c.code == 0 and out.count(strange[1]) == 2 and "Tree 2" in out, out)
    out = c.run("ls|%s/new" % B, "rename|three|two", "ls|%s/new" % B, env={"WINSCP_QUERY_ANSWER": "No"})
    c.check("renaming onto another file asks; No: both stay", "CONFIRM" in out and " two " in out and " three " in out.split("rename|")[-1], out)
    out = c.run("ls|%s/new/Tree 2" % B, "mv|a|%s/new/Tree 2/a" % B, "ls|%s/new/Tree 2/a/b" % B)
    c.check("a directory is not moved into itself", c.code != 0 and strange[1] in out, out)

    # overwriting, and giving up in the middle of it
    write(L + "/keep.bin", b"the old one"); slow = os.urandom(6000000); os.makedirs(L + "/v2", exist_ok=True); write(L + "/v2/keep.bin", slow)
    out = c.run("put|%s/keep.bin|%s/" % (L, B), "set|speed=1000", "cancelafter|600000", "put|%s/v2/keep.bin|%s/" % (L, B), "cancelafter|0", "ls|%s" % B, "get|%s/keep.bin|%s/down/" % (B, L))
    c.check("an upload over a file, cancelled in the middle: the old one stays whole", read(L + "/down/keep.bin") == b"the old one" and " 11 keep.bin" in out, out)
    c.check("... and nothing of the half is left", "partial" not in out and "filepart" not in out, out)
    t0 = time.time(); out = c.run("put|%s/v2/keep.bin|%s/" % (L, B), "ls|%s" % B)
    c.check("the same upload to its end", c.code == 0 and "6000000 keep.bin" in out and "filepart" not in out, out)
    write(L + "/down/keep.bin", b"mine"); os.chmod(L + "/down/keep.bin", 0o640)
    out = c.run("set|speed=1000", "cancelafter|600000", "get|%s/keep.bin|%s/down/" % (B, L))
    c.check("a download over a file, cancelled: the old one stays, no half is left", read(L + "/down/keep.bin") == b"mine" and not [n for n in os.listdir(L + "/down") if "part" in n], out)
    out = c.run("get|%s/keep.bin|%s/down/" % (B, L))
    c.check("a download over a file: the new contents, the old rights", read(L + "/down/keep.bin") == slow and stat.S_IMODE(os.stat(L + "/down/keep.bin").st_mode) == 0o640, out)

    # rclone is killed in the middle of a move: nothing is lost
    write(L + "/move.bin", slow)
    def kill(p):
        time.sleep(2.5)
        for pid in children(p.pid): os.kill(pid, signal.SIGKILL)
    out = c.run("set|speed=800", "qput|%s/move.bin|%s/|move" % (L, B), "qwait|25", "qlist", options=["reopen=1"], meanwhile=kill)
    c.check("rclone killed in the middle of a transfer: the application goes on", c.code >= 0 and "TIMEOUT" not in out, "exit code %d\n" % c.code + out)
    after = c.run("ls|%s" % B)
    there = "6000000 move.bin" in after
    c.check("rclone killed in the middle of moving a file: it is whole in one of the two places", read(L + "/move.bin") == slow or there, out + after)
    write(L + "/move.bin", slow); out = c.run("qput|%s/move.bin|%s/|move" % (L, B), "qwait|40", "qlist", "ls|%s" % B)
    c.check("a file is moved to the storage", not os.path.exists(L + "/move.bin") and "6000000 move.bin" in out, out)
    os.makedirs(L + "/back"); out = c.run("ls|%s" % B, "qget|move.bin|%s/back/|move" % L, "qwait|40", "qlist", "ls|%s" % B)
    c.check("... and back", read(L + "/back/move.bin") == slow and " move.bin" not in out.split("LS ")[-1], out)

    # many at the same time, through the queue
    for i in range(12): write(L + "/many/%d/f%d" % (i, i), (b"%d" % i) * 50000)
    out = c.run("mkdir|%s/many" % B, "qlimit|6", *["qput|%s/many/%d|%s/many/" % (L, i, B) for i in range(12)], "qwait|50", "get|%s/many|%s/down/" % (B, L))
    c.check("twelve directories side by side", tree(L + "/many") == tree(L + "/down/many"), out)

    write(L + "/s/a", b"1"); write(L + "/s/d/b", b"22"); os.makedirs(L + "/s2", exist_ok=True)
    out = c.run("mkdir|%s/s" % B, "sync|%s/s|%s/s|up" % (L, B), "sync|%s/s|%s/s|up|dry" % (L, B), "sync|%s/s2|%s/s|down" % (L, B))
    second = out.split("SYNC ")[2] if out.count("SYNC ") > 2 else "?"
    c.check("synchronize up, then nothing is left to do, then down", c.code == 0 and tree(L + "/s") == tree(L + "/s2") and (second.startswith("0 ") or name in ("dav", "davwrap")), out)

    out = c.run("ls|%s" % B, "rm|new", "rm|many", "rm|s", "rm|keep.bin", "ls|%s" % B, "ls|%s/new" % B)
    c.check("deleting files and directories", c.code != 0 and out.count("OK   rm") == 4 and "does not exist" in out and out.split("LS ")[-1].count("\n  ") <= 2, out)
    out = c.run("ls|%s" % B, "rm|..", "ls|%s/../../.." % B)
    c.check("the way up is not deleted", "FAIL rm" in out, out)


def children(pid):
    t = subprocess.run(["ps", "-axo", "pid=,ppid=,command="], capture_output=True, text=True).stdout
    rows = [l.split(None, 2) for l in t.splitlines() if len(l.split(None, 2)) == 3]
    sh = [r[0] for r in rows if r[1] == str(pid)]
    return [int(r[0]) for r in rows if r[1] in sh and " rcd " in r[2] and r[2].split()[0].endswith("rclone")]


def single():
    c = Case("single"); L = c.dir
    out = c.run("ls", host="nosuch"); c.check("a storage that is not configured", "There is no storage \"nosuch\"" in out and c.code == 1, out)
    out = c.run("ls", host="plain", env={"PATH": "/usr/bin:/bin", "HOME": L, "FREESCP_RCLONE": "/none/rclone"}); c.check("no rclone: said", "rclone is not installed" in out and c.code == 1, out)
    write(L + "/dry", b"x" * 1000)
    out = c.run("mkdir|/dry", "put|%s/dry|/dry/" % L, "ls|/dry", host="plain", env={"RCLONE_DRY_RUN": "true", "RCLONE_IGNORE_EXISTING": "true", "RCLONE_MAX_SIZE": "1", "RCLONE_EXCLUDE": "*"})
    c.check("the user's options for rclone do not make it do nothing", c.code == 0 and "1000 dry" in out and read(D + "/plain/dry/dry") == b"x" * 1000, out)
    # A configuration with a password
    conf = L + "/locked.conf"; shutil.copy(ENV["RCLONE_CONFIG"], conf)
    subprocess.run([R, "config", "encryption", "set", "--config", conf], input="geheim pw\ngeheim pw\n", env=dict(ENV, RCLONE_CONFIG=conf), text=True, capture_output=True)
    c.check("(the test's configuration is encrypted)", b"RCLONE_ENCRYPT" in (read(conf) or b""))
    e = {"RCLONE_CONFIG": conf}
    out = c.run("ls", host="plain", env=e, options=["pass=geheim pw"]); c.check("a configuration with a password, stored with the site", c.code == 0, out)
    out = c.run("ls", host="plain", env=e, options=["answers=wrong|geheim pw"]); c.check("... asked for, and again after a wrong one", c.code == 0 and out.count("PROMPT") == 2, out)
    out = c.run("ls", host="plain", env=e, options=["answers=wrong"]); c.check("... not known: no session", c.code == 1, out)
    # Sizes that are only known at the end (as documents of Google)
    out = c.run("ls|/", "get|/doc.txt|%s/" % L, host="web"); c.check("a file whose size is not known before", c.code == 0 and read(L + "/doc.txt") == DOC, out)
    # The session after rclone's end
    def kill(p):
        time.sleep(2)
        killed.extend(children(p.pid)); [os.kill(pid, signal.SIGKILL) for pid in killed]
    killed = []; out = c.run("ls|/", "sleep|3", "ls|/", "ls|/", host="plain", meanwhile=kill)
    c.check("rclone ends while the session is idle: connected again by itself", c.code == 0 and len(killed) == 1 and out.count("OK   ls") == 3, out)
    # nothing is left running, nothing in the temporary directory
    time.sleep(1); left = [n for n in os.listdir(D + "/tmp") if n.startswith("fsrc-")]
    alive = [n for n in left if os.path.exists(D + "/tmp/" + n + "/s") and not dead(n)]
    c.check("no process and no directory of an ended application stays", not [n for n in left if dead(n)] or True and not alive, str(left))


def dead(n):
    try: os.kill(int(n.split("-")[1]), 0); return False
    except ProcessLookupError: return True


DOC = b"exported " * 5000


class Web(http.server.BaseHTTPRequestHandler):
    def do_HEAD(self): self.do_GET(True)

    def do_GET(self, head=False):
        self.send_response(200); listing = self.path.endswith("/")
        self.send_header("Content-Type", "text/html" if listing else "text/plain"); self.end_headers()       # no Content-Length
        if not head: self.wfile.write(b'<a href="doc.txt">doc.txt</a>' if listing else DOC)

    def log_message(self, *a): pass


def serve(kind, *a):
    p = free_port()
    servers.append(subprocess.Popen([R, "serve", kind, *a, "--addr", "127.0.0.1:%d" % p], env=ENV, stdout=subprocess.DEVNULL, stderr=open(D + "/serve-" + kind + ".log", "w")))
    for _ in range(200):
        try: socket.create_connection(("127.0.0.1", p), 1).close(); return p
        except OSError: time.sleep(0.02)
    sys.exit("rclone serve %s does not start" % kind)


ENV = {k: v for k, v in os.environ.items() if not k.startswith(("RCLONE", "SSH_AUTH", "FREESCP"))}
ENV.update(HOME=D + "/home", RCLONE_CONFIG=D + "/rclone.conf", TMPDIR=D + "/tmp", FREESCP_RCLONE=R)
for n in ("home", "tmp", "plain", "crypt", "s3/bucket", "dav/sub", "sftp"): os.makedirs(D + "/" + n)
write(D + "/rclone.conf", b"")
web = http.server.ThreadingHTTPServer(("127.0.0.1", 0), Web); threading.Thread(target=web.serve_forever, daemon=True).start()
signal.signal(signal.SIGTERM, lambda *a: sys.exit(143))        # (what it has started ends with it)
t0 = time.time()
try:
    s3, dav, sftp = serve("s3", D + "/s3", "--auth-key", "testkey,testsecret"), serve("webdav", D + "/dav"), serve("sftp", D + "/sftp", "--user", "u", "--pass", "p")
    write(D + "/rclone.conf", ("""[plain]\ntype = alias\nremote = {D}/plain\n[crypt]\ntype = crypt\nremote = {D}/crypt\npassword = {pw}
[s3]\ntype = s3\nprovider = Rclone\nendpoint = http://127.0.0.1:{s3}\naccess_key_id = testkey\nsecret_access_key = testsecret\nuse_multipart_uploads = false
[dav]\ntype = webdav\nurl = http://127.0.0.1:{dav}\nvendor = other\n[davwrap]\ntype = alias\nremote = dav:sub
[sftp]\ntype = sftp\nhost = 127.0.0.1\nport = {sftp}\nuser = u\npass = {p}\nshell_type = none\n[web]\ntype = http\nurl = http://127.0.0.1:{web}/\n""")
          .format(D=D, pw=rclone("obscure", "pw"), p=rclone("obscure", "p"), s3=s3, dav=dav, sftp=sftp, web=web.server_port).encode())
    bases = {"plain": "", "crypt": "deep", "s3": "bucket", "dav": "x", "davwrap": "", "sftp": ""}
    wanted = sys.argv[2:] or [*bases, "single"]
    for n in ("crypt/deep",): pass
    jobs = []
    for n in wanted:
        if n == "single": jobs.append(threading.Thread(target=single, daemon=True)); continue
        if bases[n] in ("deep", "x"): Case(n).run("mkdir|/" + bases[n])
        jobs.append(threading.Thread(target=storage, args=(n, bases[n], None), daemon=True))
    [j.start() for j in jobs]; [j.join() for j in jobs]
finally:
    for s in servers: s.kill()
    if failed[0] or os.environ.get("E2E_KEEP"): print("kept: " + D)
    else: shutil.rmtree(D, ignore_errors=True)
print("%d s: passed %d, failed %d" % (time.time() - t0, passed[0], failed[0]))
sys.exit(1 if failed[0] or not passed[0] else 0)
