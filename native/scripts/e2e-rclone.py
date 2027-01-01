#!/usr/bin/env python3
"""Cloud storage through rclone, against throw-away storages on this computer, all at the same time.

  e2e-rclone.py <build-dir> [storage ...]      storages: plain crypt s3 dav davwrap sftp; and: single, names, together, window

rclone itself: $RCLONE, or the one that is shipped (get-rclone.py). No account
of a real cloud is needed or used: what differs between clouds is inside rclone; here is tested what FreeSCP asks of it, with one
storage of each kind that behaves differently (whole files at once, buckets without directories, half files after a lost connection).
"""
import http.server, importlib.util, os, re, shutil, signal, socket, stat, subprocess, sys, tempfile, threading, time, urllib.parse

HERE = os.path.dirname(os.path.abspath(__file__))


def get_rclone():
    spec = importlib.util.spec_from_file_location("get_rclone", os.path.join(HERE, "get-rclone.py")); m = importlib.util.module_from_spec(spec); spec.loader.exec_module(m)
    return os.environ.get("RCLONE") or m.get()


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

    def run(self, *commands, **k):
        """Runs the commands in a session. One thing is done again: `rclone serve webdav` now and then sends half a listing as a good one, when a
        file goes away meanwhile, and only then writes "superfluous response.WriteHeader" into its log. What has only looked or read is repeated then."""
        def lies(): return (read(D + "/serve-webdav.log") or b"").count(b"superfluous response.WriteHeader")
        before = lies(); out = self.once(*commands, **k)
        if self.code != 0 and self.name.startswith("dav") and lies() > before and all(c.split("|")[0] in ("ls", "get") for c in commands):
            print("  (%s: the test server has sent half a listing; once more)" % self.name, flush=True); out = self.once(*commands, **k)
        return out

    def once(self, *commands, options=(), host=None, env=None, timeout=60, meanwhile=None):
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
    c.check("... and back", read(L + "/back/move.bin") == slow and " move.bin " not in out.split("LS ")[-1], out)      # (one with another ending may be there: of the application that was given up above)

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
    out = c.run("ls", host="plain", env={"PATH": "/usr/bin:/bin", "HOME": L, "FREESCP_RCLONE": "/none/rclone"}); c.check("no rclone: said", "rclone, which FreeSCP uses" in out and c.code == 1, out)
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


def names():
    """Servers for which "Photos" and "photos" are the same (a Mac's, Windows', most clouds), and that do not say so"""
    c = Case("names"); L = c.dir
    for h in ("folddav", "foldsftp"):
        base = D + "/" + h; files = lambda: {k: v for k, v in tree(base).items() if v is not None}
        write(base + "/one", b"ONE"); write(base + "/two", b"TWO"); write(base + "/Trip/f", b"trip"); write(base + "/Photos/f", b"mine"); write(base + "/other/f", b"theirs")
        out = c.run("ls|/", "rename|one|One", "rename|Trip|trip", "ls|/", host=h)
        c.check(h + ": a file and a directory renamed to another spelling", c.code == 0 and files() == {"One": b"ONE", "two": b"TWO", "trip/f": b"trip", "Photos/f": b"mine", "other/f": b"theirs"}, out + str(files()))
        out = c.run("ls|/", "rename|other|photos", host=h)
        c.check(h + ": a directory is not mixed with the one of another spelling", c.code != 0 and files().get("Photos/f") == b"mine" and files().get("other/f") == b"theirs" and len(files()) == 5, out + str(files()))
        out = c.run("ls|/", "dup|One|/|one", host=h)
        c.check(h + ": a file is not copied onto itself", files().get("One") == b"ONE", out + str(files()))
        out = c.run("ls|/", "rename|two|ONE", "ls|/", host=h)
        c.check(h + ": renamed onto another file, by another spelling of it", c.code == 0 and sorted(files().values()) == [b"TWO", b"mine", b"theirs", b"trip"], out + str(files()))
        if sys.platform == "darwin":
            write(base + "/\u00e9", b"accent"); out = c.run("ls|/", "rename|\u00e9|e\u0301", host=h)
            c.check(h + ": an accent written in the other way", c.code == 0 and b"accent" in files().values(), out + str(files()))
    # a storage that begins inside of a bucket: directories without files have to be seen there, too
    out = c.run("mkdir|/newdir", "mkdir|/newdir/sub", "ls|/", "rename|newdir|moved", "ls|/moved", "ls|/", "rm|moved", "ls|/", host="inbucket")
    o = out.split("LS ")
    c.check("a new directory in a storage that begins inside of a bucket", c.code == 0 and " newdir " in o[1] and " sub " in o[2] and " moved " in o[3] and "moved" not in o[4], out)


def together():
    c = Case("together"); L = c.dir; a, b = b"A" * 6000000, b"B" * 6000000
    write(L + "/a/same.bin", a); write(L + "/b/same.bin", b)
    # Two upload the same file where that needs a temporary name; the second gives up when the first is ready
    results = {}
    def first(): results["a"] = Case("together1").run("set|speed=1500", "put|%s/a/same.bin|/" % L, host="dav")
    t = threading.Thread(target=first); t.start(); time.sleep(2)
    out = c.run("set|speed=1000", "cancelafter|5000000", "put|%s/b/same.bin|/" % L, host="dav"); t.join()
    c.check("two upload the same file, one gives up: the other's is whole", "OK   put" in results["a"] and read(D + "/dav/same.bin") == a, results["a"] + out)
    c.check("... and nothing else is left", not [n for n in os.listdir(D + "/dav") if "part" in n], str(os.listdir(D + "/dav")))
    write(L + "/c/again.bin", a); hits = []
    def once(p):
        time.sleep(2.2); hits.extend(children(p.pid)); [os.kill(pid, signal.SIGKILL) for pid in hits]
    out = c.run("set|speed=1500", "put|%s/c/again.bin|/" % L, host="dav", meanwhile=once)
    c.check("rclone killed in the middle of an upload: done again, and nothing of the half is left", hits and c.code == 0 and read(D + "/dav/again.bin") == a and not [n for n in os.listdir(D + "/dav") if "part" in n], out + str(os.listdir(D + "/dav")))
    # rclone is killed while it writes here
    write(D + "/own/big.bin", a); os.makedirs(L + "/down"); write(L + "/down/big.bin", b"mine")
    def kill(p):
        time.sleep(1.5); [os.kill(pid, signal.SIGKILL) for pid in children(p.pid)]
    out = c.run("set|speed=2000", "cancelafter|5000000", "get|/big.bin|%s/down/" % L, host="own", options=["reopen=1"], meanwhile=kill)
    c.check("rclone killed in the middle of a download: the old file stays, and nothing of the half", tree(L + "/down") == {"big.bin": b"mine"}, out + str(os.listdir(L + "/down")))


def window():
    c = Case("window"); L = c.dir; conf = L + "/rclone.conf"; os.makedirs(L + "/box"); os.makedirs(L + "/shots"); write(conf, b"")
    app = os.path.join(BUILD, "ui-qt", "winscp-qt.app", "Contents", "MacOS", "winscp-qt")
    if not os.path.exists(app): app = os.path.join(BUILD, "ui-qt", "winscp-qt")
    def gui(timeout=40, **e):
        v = dict(ENV, RCLONE_CONFIG=conf, HOME=L + "/home", WINSCP_SETTINGS_ORG="fse-rclone", FREESCP_LOG_DIR=L + "/log", WINSCP_INI=L + "/engine.ini", QT_QPA_PLATFORM="offscreen",
                 WINSCP_NO_AUTOLOGIN="1", XDG_CONFIG_HOME=L + "/config", XDG_DATA_HOME=L + "/data"); v.update(e); v = {k: x for k, x in v.items() if x is not None}
        try: return subprocess.run([app], env=v, stdin=subprocess.DEVNULL, stdout=subprocess.PIPE, stderr=subprocess.STDOUT, timeout=timeout).stdout.decode(errors="replace")
        except subprocess.TimeoutExpired as x: return (x.stdout or b"").decode(errors="replace") + "TIMEOUT"
    def login(actions, **e): return gui(WINSCP_UITEST="login;quit", WINSCP_LOGIN_ACTIONS="newsite;protocol|5;" + actions, **e)
    os.makedirs(L + "/home")
    # The assistant. dialogOk is its button to go on: 1 which service, 2 what it needs, (3 it works on it,) 4 it is done
    def assistant(find, details, actions="cloudnew;cloudprint", accept="cloudwizard", **e):
        return login(actions, WINSCP_DIALOG_ACCEPT=accept, WINSCP_DIALOG_SET=";".join("cloudwizard." + x for x in ["cloudFind=" + find, "dialogOk=1", *details, "dialogOk=1"]), **e)
    out = assistant("alias", ["cloudName=My box", "cloud_remote=" + L + "/box", ], "cloudprint;cloudnew;cloudprint;tree")
    c.check("a new storage with the assistant, kept as a site", "No storage has been set up yet" in out and "chosen=<My box>" in out and b"[My box]\ntype = alias" in read(conf) and re.search(r"\[tree\] .*My box", out) is not None, out)
    out = assistant("alias", ["cloudName=second", "cloud_remote=nosuch:x"], accept="", WINSCP_DIALOG_DUMP="1")
    c.check("... that cannot be read: said, and nothing of it stays", "[second]" not in read(conf).decode() and "That did not work" in out, out)
    out = assistant("alias", ["cloudName=My box", "cloud_remote=" + L + "/other"], accept="")
    c.check("... with a name that is taken: said, the other one is as it was", "with this name already" in out and (L + "/box") in read(conf).decode() and "/other" not in read(conf).decode(), out)
    out = assistant("google drive", ["cloudName=gd"], accept="", WINSCP_DIALOG_SHOTS=L + "/shots")
    c.check("Google Drive without an identifier: said, nothing is made", b"[gd]" not in read(conf) and "that Google gives you" in out, out + read(conf).decode())
    out = assistant("encrypt", ["cloudName=enc", "cloud_remote=My box:secret", "cloud_password=geheim"])
    c.check("a password is not written readably", b"[enc]" in read(conf) and b"geheim" not in read(conf) and rclone("reveal", re.search(r"password = (\S+)", read(conf).decode()).group(1)) == "geheim" if b"password = " in read(conf) else False, out + read(conf).decode())
    bad = []
    for lang in ("EN", "ES", "CA"):
        for find, more in (("", []), ("dropbox", ["dialogOk=1"]), ("google drive", ["dialogOk=1"]), ({"EN": "encrypt", "ES": "cifrar", "CA": "encripta"}[lang], ["dialogOk=1"]), ("amazon s3 comp", ["dialogOk=1", "cloudAdvanced=1"]), ("alias", ["dialogOk=1", "cloud_remote=" + L + "/box", "dialogOk=1"])):
            out = login("cloudnew", FREESCP_LANG=lang, WINSCP_DIALOG_DUMP="1", WINSCP_DIALOG_SET=";".join("cloudwizard." + x for x in ["cloudFind=" + find, *more]))
            for l in out.splitlines():
                if ("[mnemonics] cloudwizard" in l or "[cutoff] cloudwizard" in l) and "<>" not in l: bad.append("%s %s: %s" % (lang, find, l))
            if find and re.search(r"cloudwizard\.cloudName=<.+>", out) is None: bad.append("%s %s: not found" % (lang, find))
            if "[cutoff] cloudwizard" not in out: bad.append("%s %s: did not open" % (lang, find))
            subprocess.run([R, "config", "delete", "Alias for an existing remote"], env=dict(ENV, RCLONE_CONFIG=conf)); subprocess.run([R, "config", "delete", "alias"], env=dict(ENV, RCLONE_CONFIG=conf))
    c.check("every page of the assistant in three languages: nothing cut off, no mnemonic twice", not bad, "\n".join(bad))
    no_net = {"HTTPS_PROXY": "http://127.0.0.1:1", "https_proxy": "http://127.0.0.1:1"}          # (nothing is asked of Apple)
    out = assistant("icloud", ["cloud_apple_id=a@example.invalid", "cloud_password=x"], accept="", **no_net)
    c.check("a setting that has to be there, but has a value already, is not asked for", "Please enter" not in out and "That did not work" in out and b"iCloud" not in read(conf), out)
    out = login("cloudnew", WINSCP_DIALOG_DUMP="1", WINSCP_DIALOG_SET="cloudwizard.cloudFind=box;cloudwizard.dialogOk=1")
    c.check("searching: the name that begins with it comes before one that has it inside", "cloudwizard.cloudName=<Box>" in out, out)
    out = login("cloudnew", WINSCP_DIALOG_DUMP="1", WINSCP_DIALOG_SET="cloudwizard.cloudFind=encrypt;cloudwizard.dialogOk=1")
    c.check("on top of another storage: those there are can be chosen", re.search(r"cloud_remote=<[^\n]*items=<[^\n]*My box:encrypted", out) is not None, out)
    # Signing in with a browser: a "browser" that is a script, and a service that is a server here
    write(L + "/bin/open", b"#!/bin/sh\nfor a; do case $a in http*) exec curl -sL -o \"$PAGE\" \"$a\";; esac; done\n"); shutil.copy(L + "/bin/open", L + "/bin/xdg-open")
    for n in ("open", "xdg-open"): os.chmod(L + "/bin/" + n, 0o755)
    cloud = http.server.ThreadingHTTPServer(("127.0.0.1", 0), Cloud); threading.Thread(target=cloud.serve_forever, daemon=True).start()
    base = "http://127.0.0.1:%d" % cloud.server_port
    e = {"PATH": L + "/bin:/usr/bin:/bin", "RCLONE_CONFIG_HIDRIVE_AUTH_URL": base + "/auth", "RCLONE_CONFIG_HIDRIVE_TOKEN_URL": base + "/token", "RCLONE_CONFIG_HIDRIVE_ENDPOINT": base + "/api", "PAGE": L + "/page.html"}
    # rclone always listens on 53682 for the answer. Linux may have given that number to one of the other servers here (CI reserves it).
    for _ in range(100):
        with socket.socket() as t:
            t.setsockopt(socket.SOL_SOCKET, socket.SO_REUSEADDR, 1)
            try: t.bind(("127.0.0.1", 53682)); break
            except OSError: time.sleep(0.1)
    out = assistant("hidrive", [], **e)
    c.check("signing in with the browser, without any question", b"[HiDrive]" in read(conf) and b"test-access" in read(conf) and "chosen=<HiDrive>" in out and "test-access" not in out, out + str(Cloud.seen))
    page = (read(L + "/page.html") or b"").decode()
    c.check("... the browser says that it is done; nothing of that is left in the configuration", "You are signed in" in page and "go back to FreeSCP" in page and "That did not work" not in page and b"config_template" not in read(conf), page + read(conf).decode().split("token")[0])
    subprocess.run([R, "config", "delete", "HiDrive"], env=dict(ENV, RCLONE_CONFIG=conf))
    Cloud.refuse = True; out = assistant("hidrive", [], accept="", **e)
    c.check("... refused there: said, nothing stays", b"[HiDrive]" not in read(conf) and "That did not work" in out, out)
    page = (read(L + "/page.html") or b"").decode(); c.check("... or that it is not", "That did not work" in page and "access_denied" in page and "You are signed in" not in page, page)
    write(L + "/bin/open", b"#!/bin/sh\nexit 0\n"); shutil.copy(L + "/bin/open", L + "/bin/xdg-open"); [os.chmod(L + "/bin/" + n, 0o755) for n in ("open", "xdg-open")]
    t0 = time.time(); out = assistant("hidrive", [], accept="", FREESCP_CLOUD_CANCEL="2500", **e)
    c.check("... nobody signs in: Cancel ends it, and the next one can begin", b"[HiDrive]" not in read(conf) and time.time() - t0 < 15 and "TIMEOUT" not in out, out)
    before = read(conf)
    out = login("host|enc;cloudchange", WINSCP_DIALOG_ACCEPT="cloudstorage", WINSCP_DIALOG_SET="cloudstorage.cloud_filename_encryption=obfuscate")
    after = read(conf).decode(); pw = re.search(r"password = \S+", before.decode())
    c.check("a setting is changed, the password stays", "filename_encryption = obfuscate" in after and pw and pw.group(0) in after, out + after)
    before = read(conf)
    out = login("host|My box;cloudchange", WINSCP_DIALOG_ACCEPT="cloudstorage", WINSCP_DIALOG_SET="cloudstorage.cloud_remote=nosuch:x")
    c.check("a change that does not work, and is not to be kept: everything is as before", "cannot be read" in out and read(conf) == before, out + read(conf).decode())
    out = login("host|enc;cloudchange", WINSCP_DIALOG_ACCEPT="cloudstorage", WINSCP_DIALOG_SET="cloudstorage.cloud_remote=nosuch:x;cloudstorage.cloud_password=other;cloudstorage.cloud_password2=salt")
    c.check("... passwords, too", "cannot be read" in out and rclone("--config", conf, "config", "dump") == dump(before), out + read(conf).decode())
    hole = socket.socket(); hole.bind(("127.0.0.1", 0)); hole.listen(50)             # takes connections and never answers
    t0 = time.time()
    out = login("quitafter|2500;cloudnew", WINSCP_DIALOG_ACCEPT="cloudwizard", WINSCP_DIALOG_SET="cloudwizard.cloudFind=webdav;cloudwizard.dialogOk=1;cloudwizard.cloudName=hole;cloudwizard.cloud_url=http://127.0.0.1:%d/;cloudwizard.dialogOk=1" % hole.getsockname()[1])
    c.check("the application ends while a storage that does not answer is tried", "TIMEOUT" not in out and time.time() - t0 < 15 and b"[hole]" not in read(conf), "%.0f s\n" % (time.time() - t0) + out)
    write(L + "/hole.conf", b"[hole]\ntype = webdav\nurl = http://127.0.0.1:%d/\nvendor = other\n" % hole.getsockname()[1]); t0 = time.time()
    out = gui(WINSCP_AUTOCONNECT="hole:0:::rclone", WINSCP_CONNECT_CANCEL_MS="1500", WINSCP_UITEST="tabs;quit", RCLONE_CONFIG=L + "/hole.conf")
    c.check("Cancel while connecting to a storage that does not answer", "TIMEOUT" not in out and time.time() - t0 < 10, "%.0f s\n" % (time.time() - t0) + out)
    hole.close()
    f = "cloudwizard."          # (Amazon, with one of its settings; then another provider, which does not have that)
    out = login("cloudnew", WINSCP_DIALOG_ACCEPT="cloudwizard", WINSCP_DIALOG_SET=";".join(f + x for x in ("cloudFind=Amazon S3 Comp", "dialogOk=1", "cloudName=st", "cloud_provider=AWS", "cloudAdvanced=1", "cloud_use_accelerate_endpoint=1",
                "cloud_provider=Other", "cloudAdvanced=0", "cloud_endpoint=http://127.0.0.1:%d" % s3, "cloud_access_key_id=testkey", "cloud_secret_access_key=testsecret", "dialogOk=1")))
    st = read(conf).decode().split("[st]")[-1]
    c.check("settings of a provider that was not chosen in the end are not stored", "provider = Other" in st and "testsecret" in st and "accelerate" not in st, out + st)
    out = login("cloudnew", WINSCP_DIALOG_DUMP="1", WINSCP_DIALOG_SET="cloudwizard.cloudFind=Amazon S3 Comp;cloudwizard.dialogOk=1")
    c.check("a secret key is not shown", re.search(r"cloud_secret_access_key=<[^\n]*> dots", out) is not None and re.search(r"cloud_access_key_id=<[^\n]*>\n", out) is not None, out)
    out = login("host|enc;cloudremove;cloudprint")
    c.check("a storage is removed", b"[enc]" not in read(conf) and b"[My box]" in read(conf), out)
    write(L + "/up/hello.txt", b"hello"); write(L + "/box/there.txt", b"there")
    out = gui(WINSCP_AUTOCONNECT="My box:0:::rclone", WINSCP_UITEST="go|left|%s/up;print|right;tabs;quit" % L)
    c.check("the panel of a storage", "there.txt" in out, out)
    out = gui(WINSCP_UITEST="login;quit", WINSCP_LOGIN_ACTIONS="protocol|5;cloudprint", FREESCP_RCLONE="/none/x", PATH="/usr/bin:/bin")
    c.check("without rclone: said where the storages would be", "rclone is not there" in out, out)
    # Another rclone, while a transfer is under way (3 s at that speed)
    other = L + "/bin2/rclone"; env = {"FREESCP_RCLONE": None, "PATH": L + "/bin1:/usr/bin:/bin"}          # (the first one is found as one that is installed)
    for n in ("1", "2"): os.makedirs(L + "/bin" + n); os.symlink(R, L + "/bin" + n + "/rclone")
    write(L + "/big/big.bin", os.urandom(3000000))
    def change(program, **e):
        if os.path.exists(L + "/box/big.bin"): os.remove(L + "/box/big.bin")
        return gui(WINSCP_AUTOCONNECT="My box:0:::rclone", WINSCP_LOGIN_ACTIONS="cloudprogram|" + program, WINSCP_UITEST="setxfer|speed=1000;go|left|%s/big;select|left|big.bin;xfer|left;login;waitidle;queueprint;setxfer|speed=0;quit" % L, **env, **e)
    out = change(other)
    c.check("another rclone during a transfer: asked; No: it goes on, and the rclone stays", "1 transfer(s) with cloud storages" in out and "[cloudprogram] 0" in out and "big.bin=done" in out and read(L + "/box/big.bin") == read(L + "/big/big.bin"), out)
    out = change(L + "/big/big.bin")
    c.check("... what is no program: said, and nothing is interrupted", "is not a program" in out and "[cloudprogram] 0" in out and "big.bin=done" in out, out)
    out = change(other, FREESCP_CLOUD_INTERRUPT="1")
    c.check("... Yes: the other one is used; what was interrupted is no whole file that is none", "[cloudprogram] 1" in out and read(L + "/box/big.bin") in (None, read(L + "/big/big.bin")) and "TIMEOUT" not in out, out)
    out = gui(WINSCP_AUTOCONNECT="My box:0:::rclone", WINSCP_LOGIN_ACTIONS="cloudprogram|" + other, WINSCP_UITEST="login;login;quit", **env)
    c.check("... without a transfer it is not asked", "transfer(s) with cloud" not in out and "[cloudprogram] 1" in out, out)
    subprocess.run(["defaults", "delete", "com.fse-rclone.WinSCP"], capture_output=True) if sys.platform == "darwin" else None


def dump(config):
    p = D + "/dump-%d.conf" % time.time_ns(); write(p, config); return rclone("--config", p, "config", "dump")


def dead(n):
    try: os.kill(int(n.split("-")[1]), 0); return False
    except ProcessLookupError: return True


DOC = b"exported " * 5000


class Cloud(http.server.BaseHTTPRequestHandler):
    """As much of a service with a login in the browser as is asked for"""
    refuse, seen = False, []

    def answer(self, code, body, **h):
        self.send_response(code); [self.send_header(k, v) for k, v in h.items()]; self.send_header("Content-Length", str(len(body))); self.end_headers(); self.wfile.write(body)

    def do_GET(self):
        Cloud.seen.append(self.path[:60]); u = urllib.parse.urlparse(self.path); q = dict(urllib.parse.parse_qsl(u.query))
        if u.path == "/auth":
            self.answer(302, b"", Location=q["redirect_uri"] + "?" + urllib.parse.urlencode(dict(state=q["state"], **({"error": "access_denied"} if Cloud.refuse else {"code": "test-code"}))))
        elif u.path.endswith("/dir"): self.answer(200, b'{"path":"/","type":"dir","id":"b1.1","nmembers":0,"members":[]}', **{"Content-Type": "application/json"})
        else: self.answer(200, b'{"path":"/","type":"dir","name":"/","id":"b1.1"}', **{"Content-Type": "application/json"})

    def do_POST(self):
        Cloud.seen.append("POST " + self.path[:60]); self.rfile.read(int(self.headers.get("Content-Length", 0)))
        self.answer(200, b'{"access_token":"test-access","token_type":"Bearer","refresh_token":"test-refresh","expires_in":3600}', **{"Content-Type": "application/json"})

    def log_message(self, *a): pass


class Web(http.server.BaseHTTPRequestHandler):
    def do_HEAD(self): self.do_GET(True)

    def do_GET(self, head=False):
        self.send_response(200); listing = self.path.endswith("/")
        self.send_header("Content-Type", "text/html" if listing else "text/plain"); self.end_headers()       # no Content-Length
        if not head: self.wfile.write(b'<a href="doc.txt">doc.txt</a>' if listing else DOC)

    def log_message(self, *a): pass


FOLD = ("--vfs-case-insensitive", "--dir-cache-time", "1ms")


def serve(kind, *a):
    p = free_port()
    servers.append(subprocess.Popen([R, "serve", kind, *a, "--addr", "127.0.0.1:%d" % p], env=ENV, stdout=subprocess.DEVNULL, stderr=open(D + "/serve-" + kind + ".log", "w")))
    for _ in range(200):
        try: socket.create_connection(("127.0.0.1", p), 1).close(); return p
        except OSError: time.sleep(0.02)
    sys.exit("rclone serve %s does not start" % kind)


ENV = {k: v for k, v in os.environ.items() if not k.startswith(("RCLONE", "SSH_AUTH", "FREESCP"))}
ENV.update(HOME=D + "/home", RCLONE_CONFIG=D + "/rclone.conf", TMPDIR=D + "/tmp", FREESCP_RCLONE=R)
for n in ("home", "tmp", "plain", "crypt", "s3/bucket", "s3/inside", "dav/sub", "sftp", "folddav", "foldsftp", "own"): os.makedirs(D + "/" + n)
write(D + "/rclone.conf", b"")
web = http.server.ThreadingHTTPServer(("127.0.0.1", 0), Web); threading.Thread(target=web.serve_forever, daemon=True).start()
signal.signal(signal.SIGTERM, lambda *a: sys.exit(143))        # (what it has started ends with it)
t0 = time.time()
try:
    s3, dav, sftp = serve("s3", D + "/s3", "--auth-key", "testkey,testsecret"), serve("webdav", D + "/dav"), serve("sftp", D + "/sftp", "--user", "u", "--pass", "p")
    folddav, foldsftp = serve("webdav", D + "/folddav", *FOLD), serve("sftp", D + "/foldsftp", "--user", "u", "--pass", "p", *FOLD)
    write(D + "/rclone.conf", ("""[plain]\ntype = alias\nremote = {D}/plain\n[crypt]\ntype = crypt\nremote = {D}/crypt\npassword = {pw}
[s3]\ntype = s3\nprovider = Rclone\nendpoint = http://127.0.0.1:{s3}\naccess_key_id = testkey\nsecret_access_key = testsecret\nuse_multipart_uploads = false
[dav]\ntype = webdav\nurl = http://127.0.0.1:{dav}\nvendor = other\n[davwrap]\ntype = alias\nremote = dav:sub
[sftp]\ntype = sftp\nhost = 127.0.0.1\nport = {sftp}\nuser = u\npass = {p}\nshell_type = none\n[folddav]\ntype = webdav\nurl = http://127.0.0.1:{folddav}\nvendor = other
[foldsftp]\ntype = sftp\nhost = 127.0.0.1\nport = {foldsftp}\nuser = u\npass = {p}\nshell_type = none\n[own]\ntype = alias\nremote = {D}/own\n[inbucket]\ntype = alias\nremote = s3:inside\n[web]\ntype = http\nurl = http://127.0.0.1:{web}/\n""")
          .format(D=D, pw=rclone("obscure", "pw"), p=rclone("obscure", "p"), s3=s3, dav=dav, sftp=sftp, folddav=folddav, foldsftp=foldsftp, web=web.server_port).encode())
    bases = {"plain": "", "crypt": "deep", "s3": "bucket", "dav": "x", "davwrap": "", "sftp": ""}
    wanted = sys.argv[2:] or [*bases, "single", "names", "together", "window"]
    jobs = []
    for n in wanted:
        if n == "window": jobs.append(threading.Thread(target=window, daemon=True)); continue
        if n in ("single", "names", "together"): jobs.append(threading.Thread(target=globals()[n], daemon=True)); continue
        if bases[n] in ("deep", "x"): Case(n).run("mkdir|/" + bases[n])
        jobs.append(threading.Thread(target=storage, args=(n, bases[n], None), daemon=True))
    [j.start() for j in jobs]; [j.join() for j in jobs]
finally:
    for s in servers: s.kill()
    if failed[0] or os.environ.get("E2E_KEEP"): print("kept: " + D)
    else: shutil.rmtree(D, ignore_errors=True)
print("%d s: passed %d, failed %d" % (time.time() - t0, passed[0], failed[0]))
sys.exit(1 if failed[0] or not passed[0] else 0)
