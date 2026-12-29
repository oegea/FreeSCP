# 9. Test against real servers, on every pull request

- Status: accepted
- Date: 2026-12-29

## Context

Most serious bugs were found by using real servers, not by unit tests. The whole suite was run by hand on the
maintainer's Mac, with Linux in emulated containers, which took hours, and CI stayed green when feature tests
failed.

## Decision

CI builds every pull request for macOS and Linux and runs all feature tests on Linux in parallel jobs; a failed
check fails the run. A developer runs only the sections they touch. Pull requests get a read-only token and no
secrets.

## Consequences

Results in minutes, on real Linux machines, also for contributors. The feature suite on macOS and the signed app are
still tested by hand before a release. A flaky check now blocks, and has to be fixed.
