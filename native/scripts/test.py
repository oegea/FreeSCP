#!/usr/bin/env python3
"""The end-to-end tests of e2e-features.sh, many at the same time.

  test.py [options] <build-dir> [section ...]        (default: every section)
    --stacks N    sets of test servers (e2e/servers.sh, E2E_STACK); started when they are not running, and left running
    --jobs N      how many pieces run at the same time
    --root DIR    where the servers' data and the results are (default /tmp/freescp-stacks)
    --run "CMD"   launcher, e.g. "arch -x86_64" (E2E_RUN)
    --down        stop the servers

Nearly all of the time of these tests is waiting, so many of them fit side by side - if they do not meet on a server. A long section is
cut into parts ("part <name>" in e2e-features.sh); parts of one section have the same directories on the server, so they never run on one
set of servers together. How long each piece took is remembered: the longest ones begin.
"""
import argparse, json, os, re, signal, subprocess, sys, threading, time

HERE = os.path.dirname(os.path.abspath(__file__))
SUITE, SERVERS = os.path.join(HERE, "e2e-features.sh"), os.path.join(HERE, "e2e", "servers.sh")
FIRST_ONLY = {"kerberos"}          # needs a server that only the first set has


def pieces(wanted):
    """[(section, part or None)], as the suite has them"""
    found, section, inside = {}, None, False
    for line in open(SUITE, encoding="utf-8"):
        m = re.match(r"if want ([a-z]+); then", line)
        if m:
            section = m.group(1); found.setdefault(section, []); inside = True
        elif line == "fi\n":
            inside = False
        elif inside:
            m = re.match(r"\s*# parts: (.*)", line)
            if m:
                found[section] += m.group(1).split()
    unknown = [s for s in wanted if s not in found]
    if unknown:
        sys.exit("no such section: " + " ".join(unknown))
    return [(s, p) for s in (wanted or found) for p in (found[s] or [None])]


def answers(stack):
    n = subprocess.run(["docker", "ps", "-q", "--filter", "name=^freescp-e2e%s-" % (stack or "")], capture_output=True, text=True).stdout.split()
    return len(n) >= (9 if stack == 0 else 8)


def start(stack, root, log):
    data = os.path.join(root, str(stack))
    if os.path.exists(os.path.join(data, "env.sh")) and answers(stack):
        return True
    env = dict(os.environ, E2E_STACK=str(stack))
    with open(os.path.join(log, "servers-%d.log" % stack), "w") as f:
        subprocess.run([SERVERS, "up", data], env=env, stdout=f, stderr=subprocess.STDOUT)
    return answers(stack)


def main():
    a = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    a.add_argument("build", nargs="?"); a.add_argument("sections", nargs="*")
    a.add_argument("--stacks", type=int, default=6); a.add_argument("--jobs", type=int, default=24)
    a.add_argument("--root", default="/tmp/freescp-stacks"); a.add_argument("--run", default=""); a.add_argument("--down", action="store_true")
    o = a.parse_args()
    log = os.path.join(o.root, "log"); os.makedirs(log, exist_ok=True)
    if o.down:
        for n in sorted(d for d in os.listdir(o.root) if d.isdigit()):
            subprocess.run([SERVERS, "down", os.path.join(o.root, n)], env=dict(os.environ, E2E_STACK=n))
        return 0
    if not o.build:
        a.error("which build directory?")
    todo = pieces(o.sections)
    name = lambda u: u[0] + ("." + u[1] if u[1] else "")
    known_file = os.path.join(o.root, "times.json")
    try: known = json.load(open(known_file))
    except (OSError, ValueError): known = {}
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
    lock, changed = threading.Lock(), None
    changed = threading.Condition(lock)
    running, results = {}, {}

    def work(u, stack):
        n, t = name(u), time.time()
        env = dict(os.environ, E2E_WORK="/tmp/fse/" + n, WINSCP_SETTINGS_ORG="fse-" + n.replace(".", "-"))
        env.pop("E2E_PART", None); env.pop("E2E_SCRIPT", None)
        if u[1]: env["E2E_PART"] = u[1]
        if o.run: env["E2E_RUN"] = o.run
        path = os.path.join(log, n + ".log")
        with open(path, "w") as f:
            subprocess.run(["bash", SUITE, o.build, os.path.join(o.root, str(stack)), u[0]], env=env, stdout=f, stderr=subprocess.STDOUT, stdin=subprocess.DEVNULL)
        text = open(path, errors="replace").read()
        m = re.search(r"^passed (\d+), failed (\d+), skipped (\d+)", text, re.M)
        took = time.time() - t
        with changed:
            results[u] = (tuple(map(int, m.groups())) if m else None, took, text)
            if m and not o.run:
                known[n] = round(took, 1); json.dump(known, open(known_file, "w"), indent=0, sort_keys=True)
            del running[u]
            print("%6.1f  %-22s %5.1f s  %s" % (time.time() - t0, n, took, "passed %d, failed %d, skipped %d" % results[u][0] if m else "NO RESULT"), flush=True)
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
    print("\n%d s, %d pieces: passed %d, failed %d, skipped %d%s" % (time.time() - t0, len(todo), *total, ", WITHOUT RESULT %d" % bad if bad else ""))
    return 1 if total[1] or bad else 0


if __name__ == "__main__":
    signal.signal(signal.SIGINT, signal.SIG_DFL)
    sys.exit(main())
