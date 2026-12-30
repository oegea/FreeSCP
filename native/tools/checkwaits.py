#!/usr/bin/env python3
"""The end-to-end tests must not fill up with waits again: once they waited for 85 % of their time (docs/adr/0015-tests-side-by-side-without-fixed-waits.md).

  checkwaits.py            the fixed waits of each section, compared with native/scripts/e2e/budget.json; more of them is an error, and so
                           is less that has not been written down
  checkwaits.py --update   writes down less. More has to be entered by hand, where a reviewer sees it.

Counted, in seconds: "sleep N", "sleep|N" of the command line client, "qsleep|ms" and "wait|ms" of the application's scripts, as often as
they are written (not how often a loop does them). Instead of one: wait until what is waited for has happened (`until_true`, "waitidle", "qwait").
"""
import json, os, re, sys

HERE = os.path.dirname(os.path.abspath(__file__))
SUITE = os.path.join(HERE, "..", "scripts", "e2e-features.sh")
BUDGET = os.path.join(HERE, "..", "scripts", "e2e", "budget.json")

now, section = {}, "(shared)"
for line in open(SUITE, encoding="utf-8"):
    m = re.match(r"if want ([a-z]+); then", line)
    if m: section = m.group(1)
    elif line == "fi\n": section = "(shared)"
    elif line.lstrip().startswith("#"): continue
    n = sum(float(x) for x in re.findall(r"(?:^|[ ;(\"'|&])sleep[ |](\d+(?:\.\d+)?)", line) if float(x) < 900)      # (sleep 987..: a process that is looked for)
    n += sum(int(x) / 1000 for x in re.findall(r"(?:\bqsleep|\bwait)\|(\d+)", line))
    if n: now[section] = round(now.get(section, 0) + n, 2)

data = json.load(open(BUDGET)); then = data.get("waits", {})
more = {s: (then.get(s, 0), n) for s, n in now.items() if n > then.get(s, 0) + 0.001}
less = {s: (n, now.get(s, 0)) for s, n in then.items() if now.get(s, 0) < n - 0.001}
if "--update" in sys.argv and (less or not then) and (not more or not then):
    data["waits"] = dict(sorted(now.items())); json.dump(data, open(BUDGET, "w"), indent=1); open(BUDGET, "a").write("\n")
    print("written: %d s" % sum(now.values())); sys.exit(0)
for s, (a, b) in more.items(): print("%s: %g s of fixed waits, %g s are allowed. Wait until it has happened instead." % (s, b, a))
for s, (a, b) in less.items(): print("%s: %g s of fixed waits instead of %g: good. Write it down: native/tools/checkwaits.py --update" % (s, b, a))
if not more and not less: print("fixed waits: %d s, as written down" % sum(now.values()))
sys.exit(1 if more or less else 0)
