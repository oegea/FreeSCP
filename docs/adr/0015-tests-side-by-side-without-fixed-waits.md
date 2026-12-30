# 15. Tests run side by side, and wait for what happens, not for time

- Status: accepted
- Date: 2026-12-30

## Context

At 0.9.0 the end-to-end tests were 2378 checks, one after the other. All their work together took 84 minutes, of which the computer
worked for 12: the rest was waiting, a quarter of all in fixed `sleep`s. One small change cost ten minutes to an hour to test, so tests were
run late, and faults were found late. The waits also hid faults: a program that hung until a time limit of two minutes was a check that
passed slowly, and an idle FTP connection that used a whole processor core was not noticed at all.

Fewer tests would have been the easy way out. They find real faults, so that was not an option.

## Decision

This holds for every test that is added or changed from now on, in all suites.

1. **While working, run what the change can affect**: `native/scripts/test.py --changed`. It should take about a minute. Everything runs
   once, before merging, in the background or in CI. No test is dropped for being slow.
2. **No fixed waits.** Wait until the thing has happened, with an upper limit: `until_true` in the shell, `until`, `untilqueue` and `waitidle`
   in the application's scripts, `quntil` and `qwait` in the client's. A fixed wait is right only where the test is about time itself (a
   connection that has to be silent for so long), and the line says so. Something that needs an older file gives it an older date.
3. **Every section runs by itself, and is cut into parts** (`part`) when it takes more than about a minute. What parts share is made before the
   first one. A part leaves nothing that another one needs, and does not trust what an earlier run has left.
4. **Side by side means servers of one's own.** `test.py` starts several sets (`E2E_STACK`); parts of one section never share a set. Ports of a
   test's own helpers come from `freeport`.
5. **A check does not depend on the speed of the computer**: "finished within 2.5 s" fails on a busy one. Wait for the state and check that.
6. **Slow is a finding.** A check of 5 s or more prints its time. Before it is accepted, look at what is waited for: it may be the program.
7. **A test that hangs is ended and has failed**, and nothing goes on running when the run ends, however it ends.
8. **A budget** (`native/scripts/e2e/budget.json`) holds the fixed waits of each section. ctest (`native/tools/checkwaits.py`) fails when there
   are more, and when there are fewer and that was not written down, so it only goes down. `test.py` fails for a piece longer than two
   minutes. Raising either is an edit of that file that a reviewer sees, with the reason in the pull request.
9. Logic that needs no server is tested without one, in a unit test (ctest, seconds).

This adds to [ADR 9](0009-test-against-real-servers-in-ci.md); what has to pass before merging stays as it is in AGENTS.md.

## Consequences

The answer to a change comes while one still thinks about it. A new test takes a little more care: it has to say what it waits for.
Six sets of servers need about 2 GB of memory in Docker; they stay up until `test.py --down`.

Still open: the fixed waits that are in the budget; `e2e-adversarial.sh`, which has none of this yet; and CI, which runs whole sections on
many machines instead of parts side by side.
