#!/usr/bin/env python3
"""The end-to-end tests of e2e-features.sh, many at the same time.

  test.py [options] <build-dir> [section | section.part ...]        (default: every section)
    --changed [REV]  only what the changes since REV (default: where the branch left origin/main) can affect; the table is below
    --stacks N    sets of test servers (e2e/servers.sh, E2E_STACK); started when they are not running, and left running
    --jobs N      how many pieces run at the same time
    --root DIR    where the servers' data and the results are (default /tmp/freescp-stacks)
    --run "CMD"   launcher, e.g. "arch -x86_64" (E2E_RUN)
    --down        stop the servers

Nearly all of the time of these tests is waiting, so many of them fit side by side - if they do not meet on a server. A long section is
cut into parts ("part <name>" in e2e-features.sh); parts of one section have the same directories on the server, so they never run on one
set of servers together. How long each piece took is remembered: the longest ones begin. A piece that hangs is ended and counts as failed;
when this program ends, however it ends, everything it has started ends too.
"""
import argparse, atexit, json, os, re, signal, subprocess, sys, tempfile, threading, time

HERE = os.path.dirname(os.path.abspath(__file__))
SUITE, SERVERS = os.path.join(HERE, "e2e-features.sh"), os.path.join(HERE, "e2e", "servers.sh")
ROOT = os.path.dirname(os.path.dirname(HERE))
FIRST_ONLY = {"kerberos"}          # needs a server that only the first set has
# What bash says when it gives up a command - the whole "if want ..." - and goes on behind it. The same in .github/workflows/linux.yml
BROKEN = re.compile(r"^.*\.sh: line \d+: .*(syntax error|error token|unbound variable|bad substitution|command not found|division by 0).*$", re.M)
LONG = 120                         # s: a piece that takes longer has to be made faster or cut (e2e/budget.json lists the ones of before)

# What a changed file can affect (--changed). The first line that matches counts; "quick": every piece known to be short, and SMOKE;
# "" is nothing. A new file that is not in here is "quick", and it is said.
SMOKE = "conn ops xfer panels.layout queue.transfer losses.names sites.offscreen"
AFFECTS = [
    (r"docs/|.*\.md$|\.github/|website/|native/packaging/|.*\.(png|icns|svg)$", ""),
    (r"native/scripts/(e2e-ssh|e2e-adversarial|build|deps|package|release|linux-docker)", ""),
    (r"native/scripts/(test\.py|e2e/budget\.json)", ""),
    (r"native/scripts/e2e/servers\.sh", "quick"),
    (r"native/ui-qt/tests/(?!bridgecli)", ""),
    (r"native/ui-qt/(editor|editwith|externaleditor|textmark|consoletext)", "editor editors review losses.edited console"),
    (r"native/ui-qt/(script|winpch)|native/scripts/e2e/scriptpty|source/core/Script|source/windows/(ConsoleRunner|SynchronizeController)", "script"),
    (r"native/ui-qt/console", "console"),
    (r"native/ui-qt/(terminallogic|launcherenv)", "terminal"),
    (r"native/ui-qt/(siteimport)", "sites advanced.commands tls.import leaks.said"),
    (r"native/ui-qt/(sites|sitelogic|logindialog|connectwindow)", "sites workspaces security keychain leaks daily.site gui urls authtools endurance"),
    (r"native/ui-qt/siteadvanced", "advanced tls agent.the encrypt.the kerberos.application authtools"),
    (r"native/ui-qt/(secrets|keychain|keyring)", "security workspaces keychain leaks advanced.s3 tls.dialog encrypt.the"),
    (r"native/ui-qt/agentkeys", "agent.the"),
    (r"native/ui-qt/(keytools|keys)", "authtools terminal conn agent.the"),
    (r"native/ui-qt/customcommands", "custom"),
    (r"native/ui-qt/(drag|desktopstatus)", "dragout"),
    (r"native/ui-qt/(queue|transferdialog|remotetransfer|opwindow)", "queue presets answers between commands.queue xfer"),
    (r"native/ui-qt/overwrite", "answers queue between"),
    (r"native/ui-qt/(syncdialog|panelcompare)", "sync twolocal gui explorer.synchronize keys.synchronize"),
    (r"native/ui-qt/help(pages|button)", "daily.message language gui"),
    (r"native/ui-qt/finddialog", "find gui keys.find"),
    (r"native/ui-qt/(preferences|prefpages|prefwindow|navpages|uioptions|colorbutton|theme)", "prefs presets editors endurance toolbars"),
    (r"native/ui-qt/(toolbars|bardock|barlayout|icons)", "toolbars explorer commands"),
    (r"native/ui-qt/(filepanel|filelist|tilelayout|panellogic|editmask|nameedit|history|keeplogic|locations)", "panels selection commands keys daily explorer"),
    (r"native/ui-qt/keepuptodate", "panels.keep panels.keep-options review"),
    (r"native/ui-qt/propsdialog", "panels.properties ops keys.properties leaks.names advanced.s3-acl advanced.s3-tags"),
    (r"native/ui-qt/(systemproxy|proxylogic)", "advanced.ftp-proxy"),
    (r"native/ui-qt/(update|versioncmp)", "update"),
    (r"native/ui-qt/(sessionurl|urllogic|startlogic|generateurl)", "urls tls.import"),
    (r"native/ui-qt/(translate|mnemonics|i18n|textcheck|messagetext)", "language"),
    (r"native/ui-qt/(diffview|textdiff)", "gui"),
    (r"native/ui-qt/(localops|tempdirs|fileclipboard)", "twolocal commands gui losses prefs.storage"),
    (r"native/ui-qt/(localnetwork|power)", "conn queue.the"),
    (r"source/core/Sftp", "conn xfer resume ops sync advanced encrypt losses queue between queue.speed"),
    (r"source/core/Scp", "conn xfer ops custom advanced.scp losses queue"),
    (r"source/core/Ftp|native/filezilla|source/filezilla", "conn ftps xfer resume ops advanced.ftp tls losses queue proxy advanced.ftp-proxy console"),
    (r"source/core/(WebDAV|Neon)|native/neon", "conn xfer ops tls proxy tunnel queue answers advanced.s3-role"),
    (r"source/core/S3|native/libs3|libs/libs3", "conn xfer ops advanced.s3 advanced.s3-acl advanced.s3-role queue answers"),
    (r"libs/neon|native/neon|source/core/(WebDAV|Neon|Http)", "conn kerberos.webdav tls proxy ops xfer advanced.s3 tunnel"),
    (r"source/core/(SecureShell|Putty)|native/putty|source/putty", "conn auth agent tunnel proxy hostkey endurance kerberos tls advanced.ssh advanced.proxies"),
    (r"source/core/(Cryptography|Security)", "encrypt security keychain"),
    (r"native/scripts/e2e/keys\.cpp", "keys daily"),
]


def read_suite():
    """{section: [part ...]}, and for every line of the suite (section, part); part None: before the parts, or none"""
    found, where, section, inner = {}, [], None, None
    for line in open(SUITE, encoding="utf-8"):
        m = re.match(r"if want ([a-z]+); then", line)
        if m:
            section, inner = m.group(1), None; found.setdefault(section, [])
        elif line == "fi\n":
            where.append((section, inner)); section = inner = None; continue
        elif section:
            m = re.match(r"\s*# parts: (.*)", line)
            if m: found[section] += m.group(1).split()
            m = re.match(r"  if part ([a-z0-9-]+)(;| &&)", line)
            if m: inner = m.group(1)
            elif line == "  fi\n":
                where.append((section, inner)); inner = None; continue
        where.append((section, inner))
    return found, where


def pieces(wanted, found):
    """[(section, part or None)] for names like queue and queue.speed"""
    out = []
    for w in wanted or found:
        s, _, p = w.partition(".")
        if s not in found or (p and p not in found[s]):
            sys.exit("no such section or part: " + w)
        out += [(s, p)] if p else [(s, p) for p in (found[s] or [None])]
    return list(dict.fromkeys(out))


def git(*a):
    return subprocess.run(["git", "-C", ROOT] + list(a), capture_output=True, text=True).stdout


def affected(rev, found, where, known):
    """The pieces that the changes since rev (committed or not) can affect"""
    base = git("merge-base", "HEAD", rev).strip() or sys.exit("no such revision: " + rev)
    files = [f for f in (git("diff", "--name-only", base) + git("ls-files", "--others", "--exclude-standard")).splitlines() if f]
    short = [name(u) for u in pieces([], found) if known.get(name(u), 99) <= 12]
    want, quick = [], []
    for f in files:
        if f == "native/scripts/e2e-features.sh":        # by the lines that have changed
            for m in re.finditer(r"^@@ -\S+ \+(\d+)(?:,(\d+))? @@", git("diff", "-U0", base, "--", f), re.M):
                n = int(m.group(1))
                hit = {where[i - 1] for i in range(n, n + max(1, int(m.group(2) or 1))) if 0 < i <= len(where)}
                want += [s + ("." + p if p else "") for s, p in hit if s]
                if any(s is None and open(SUITE, encoding="utf-8").read().splitlines()[i - 1].strip(" #=") for s, p in hit for i in [n]): quick.append(f)
            continue
        for pattern, what in AFFECTS:
            if re.match(pattern, f): break
        else: what = "quick"
        if what == "quick": quick.append(f)
        elif what:
            print("  %-46s %s" % (f, what)); want += what.split()
    if quick:
        print("  what these touch is not known, or a lot: every short piece and %s\n    %s" % (SMOKE, " ".join(quick[:12])))
        want += SMOKE.split() + short
    return list(dict.fromkeys(want))


def name(u):
    return u[0] + ("." + u[1] if u[1] else "")


def answers(stack):
    n = subprocess.run(["docker", "ps", "-q", "--filter", "name=^freescp-e2e%s-" % (stack or "")], capture_output=True, text=True).stdout.split()
    return len(n) >= (9 if stack == 0 else 8)


def starts(build, run):
    """What is wrong if the program does not even start (a library that is not found), or None. Without this every piece waited until its
    limit: macOS can keep a process that broke off so for ever, which is why nothing here waits for its end."""
    cmd = run.split() + [os.path.join(build, "ui-qt", "freescp-bridge-cli")]
    with tempfile.TemporaryFile("w+") as f:
        try: p = subprocess.Popen(cmd, stdin=subprocess.DEVNULL, stdout=f, stderr=subprocess.STDOUT)
        except OSError as e: return str(e)
        end, code, text = time.time() + 60, None, ""
        while code is None and time.time() < end and "Library not loaded" not in text:
            time.sleep(0.05); code = p.poll(); text = os.pread(f.fileno(), 4000, 0).decode(errors="replace")
        if code is None: p.kill()
    if code is None or code < 0 or code > 125:
        return "%s: %s\n%s" % (" ".join(cmd), "does not end" if code is None else "ended with %d" % code, text[:800])


def start(stack, root, log):
    data = os.path.join(root, str(stack))
    if os.path.exists(os.path.join(data, "env.sh")) and answers(stack):
        return True
    env = dict(os.environ, E2E_STACK=str(stack))
    with open(os.path.join(log, "servers-%d.log" % stack), "w") as f:
        subprocess.run([SERVERS, "up", data], env=env, stdout=f, stderr=subprocess.STDOUT)
    return answers(stack)


class Groups:
    """The process groups of the pieces that run. A child of its own ends what is left of them when this program is gone, even if it was killed:
    tests that went on by themselves once held a set of servers for over an hour."""
    REAPER = """
import os, signal, sys, time
os.setsid(); left = set()
for s in (signal.SIGINT, signal.SIGTERM, signal.SIGHUP): signal.signal(s, signal.SIG_IGN)
for line in sys.stdin:
    (left.add if line[0] == '+' else left.discard)(int(line[1:]))
for how in (signal.SIGTERM, signal.SIGKILL):
    for g in left:
        try: os.killpg(g, how)
        except OSError: pass
    if left and how == signal.SIGTERM: time.sleep(4)
"""

    def __init__(self):
        self.lock = threading.Lock()
        self.child = subprocess.Popen([sys.executable, "-c", self.REAPER], stdin=subprocess.PIPE, text=True)
        os.set_inheritable(self.child.stdin.fileno(), False); atexit.register(self.child.stdin.close)

    def say(self, sign, group):
        with self.lock:
            self.child.stdin.write("%s%d\n" % (sign, group)); self.child.stdin.flush()

    def run(self, cmd, limit, **kw):
        """False: ended because it took too long"""
        p = subprocess.Popen(cmd, start_new_session=True, **kw); self.say("+", p.pid)
        try: p.wait(limit); return True
        except subprocess.TimeoutExpired: return False
        finally:
            for how, pause in ((signal.SIGTERM, 4), (signal.SIGKILL, 0)):     # (helpers it has left behind, too)
                try: os.killpg(p.pid, how)
                except OSError: break
                try: p.wait(pause or None)
                except subprocess.TimeoutExpired: pass
                if pause:
                    t = time.time()
                    while time.time() - t < pause:
                        try: os.killpg(p.pid, 0); time.sleep(0.1)
                        except OSError: break
            self.say("-", p.pid)


def main():
    a = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    a.add_argument("build", nargs="?"); a.add_argument("sections", nargs="*")
    a.add_argument("--stacks", type=int, default=6); a.add_argument("--jobs", type=int, default=24)
    a.add_argument("--changed", nargs="?", const="origin/main", metavar="REV")
    a.add_argument("--root", default="/tmp/freescp-stacks"); a.add_argument("--run", default=""); a.add_argument("--down", action="store_true")
    o = a.parse_args()
    log = os.path.join(o.root, "log"); os.makedirs(log, exist_ok=True)
    if o.down:
        for n in sorted(d for d in os.listdir(o.root) if d.isdigit()):
            subprocess.run([SERVERS, "down", os.path.join(o.root, n)], env=dict(os.environ, E2E_STACK=n))
        return 0
    if not o.build:
        a.error("which build directory?")
    if not os.path.isdir(o.build): sys.exit("no such directory: " + o.build)
    wrong = starts(os.path.abspath(o.build), o.run)
    if wrong: sys.exit("the program does not start, nothing was tested: " + wrong)
    # The quick ones first, a few seconds: unit tests, texts without a translation, waits that are too long. They are what CI ends with otherwise.
    quick = subprocess.run(["ctest", "--test-dir", o.build, "-j8", "--output-on-failure"], capture_output=True, text=True)
    if quick.returncode: sys.exit("the unit tests failed, nothing else was tested:\n" + quick.stdout[-3000:])
    o.build = os.path.abspath(o.build); found, where = read_suite()
    known_file = os.path.join(o.root, "times.json")
    try: known = json.load(open(known_file))
    except (OSError, ValueError): known = {}
    if o.changed:
        o.sections += affected(o.changed, found, where, known)
        if not o.sections: print("nothing here that these tests could check"); return 0
    todo = pieces(o.sections, found)
    allowed = json.load(open(os.path.join(HERE, "e2e", "budget.json")))["long pieces"]
    todo.sort(key=lambda u: -known.get(name(u), 60))
    stacks = min(o.stacks, max(1, len(todo)))

    t0 = time.time()
    up = {}
    ts = [threading.Thread(target=lambda n=n: up.__setitem__(n, start(n, o.root, log))) for n in range(stacks)]
    [t.start() for t in ts]; [t.join() for t in ts]
    if not all(up.values()):
        sys.exit("test servers that did not start: %s (see %s)" % ([n for n in up if not up[n]], log))
    if time.time() - t0 > 2:
        print("%d sets of servers started in %d s" % (stacks, time.time() - t0), flush=True)

    t0 = time.time()
    changed, groups = threading.Condition(), Groups()
    running, results = {}, {}

    def work(u, stack):
        n, t = name(u), time.time()
        env = dict(os.environ, E2E_WORK="/tmp/fse/" + n, WINSCP_SETTINGS_ORG="fse-" + n.replace(".", "-"))
        env.pop("E2E_PART", None); env.pop("E2E_SCRIPT", None)
        if u[1]: env["E2E_PART"] = u[1]
        if o.run: env["E2E_RUN"] = o.run
        path = os.path.join(log, n + ".log")
        with open(path, "w") as f:
            done = groups.run(["bash", SUITE, o.build, os.path.join(o.root, str(stack)), u[0]], max(300, 4 * known.get(n, 0)) * (3 if o.run else 1), env=env, stdout=f, stderr=subprocess.STDOUT, stdin=subprocess.DEVNULL)
        text = open(path, errors="replace").read()
        if not done: text += "\nended after %d s: it hangs\n" % (time.time() - t)
        m = re.search(r"^passed (\d+), failed (\d+), skipped (\d+)", text, re.M)
        broken = BROKEN.search(text)
        if broken:                       # the rest of the section was not run, and the suite says "ALL OK"
            text += "\n  FAIL  the suite itself broke off: %s\n" % broken.group(0); m = None
        took = time.time() - t
        with changed:
            results[u] = (tuple(map(int, m.groups())) if m else None, took, text)
            if m and done and not o.run:
                known[n] = round(took, 1); json.dump(known, open(known_file, "w"), indent=0, sort_keys=True)
            del running[u]
            print("%6.1f  %-22s %5.1f s  %s" % (time.time() - t0, n, took, "passed %d, failed %d, skipped %d" % results[u][0] if m else "NO RESULT" if done else "HANGS, ended"), flush=True)
            changed.notify_all()

    os.makedirs("/tmp/fse", exist_ok=True)
    left = list(todo)
    with changed:
        while left:
            best = None
            if len(running) < o.jobs:
                load = {n: 0 for n in range(stacks)}
                for r in running.values(): load[r] += 1
                for u in left:
                    free = [n for n in load if (u[0] not in FIRST_ONLY or n == 0) and not any(r[0] == u[0] and s == n for r, s in running.items())]
                    if free:
                        best = (u, min(free, key=lambda n: load[n])); break
            if best is None:
                changed.wait(); continue
            left.remove(best[0]); running[best[0]] = best[1]
            threading.Thread(target=work, args=best).start()
        while running: changed.wait()

    total, bad = [0, 0, 0], 0
    for u in sorted(results):
        r, took, text = results[u]
        if r is None:
            bad += 1; print("\n== %s: no result\n%s" % (name(u), "\n".join(text.splitlines()[-12:]))); continue
        total = [x + y for x, y in zip(total, r)]
        if r[1] or r[2]:
            print("\n== " + name(u)); lines = text.splitlines()
            for i, l in enumerate(lines):
                if l.startswith(("  FAIL", "  skip")):
                    print("\n".join(x[:260] for x in [l] + [y for y in lines[i + 1:i + 9] if y.startswith("        |")]))
    slow = sorted(((took, name(u)) for u, (r, took, text) in results.items()), reverse=True)
    late = [] if o.run else [n for took, n in slow if took > LONG and n not in allowed]
    print("\nthe slowest: " + ", ".join("%s %d s" % (n, took) for took, n in slow[:8]))
    if late: print("LONGER THAN %d s: %s (make it faster, or cut it into parts: docs/adr/0015-tests-side-by-side-without-fixed-waits.md)" % (LONG, ", ".join(late)))
    print("\n%d s, %d pieces: passed %d, failed %d, skipped %d%s" % (time.time() - t0, len(todo), *total, ", WITHOUT RESULT %d" % bad if bad else ""))
    return 1 if total[1] or bad or late else 0


if __name__ == "__main__":
    for s in (signal.SIGTERM, signal.SIGHUP): signal.signal(s, lambda *a: os._exit(143))      # (Groups ends the rest)
    signal.signal(signal.SIGINT, lambda *a: os._exit(130))
    sys.exit(main())
