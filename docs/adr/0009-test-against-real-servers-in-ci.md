# 9. Test against real servers, on every pull request

- Status: accepted
- Date: 2026-12-29

## Context

Most serious bugs were found by using real servers, not by unit tests. The whole suite was run by hand on the
maintainer's Mac, with Linux in emulated containers, which took hours, and CI stayed green when feature tests
failed.

## Decision

Every change goes through a pull request. CI builds it for macOS and Linux and runs all feature and adversarial tests on Linux
x86-64 and ARM64 in parallel jobs; a failed check fails the run. This comes on top of what a developer tests before pushing, and of the
macOS suites before merging: no test that was run before is dropped. Pull requests get a read-only token and no secrets.

## Consequences

Results in minutes, on real Linux machines, also for contributors. The suites on macOS and the signed app are still run by hand, before
merging and before a release. A flaky check now blocks, and has to be fixed.
