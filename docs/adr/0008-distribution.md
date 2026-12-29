# 8. One signed universal app and two AppImages

- Status: accepted
- Date: 2026-11-13

## Context

Users have Apple Silicon and Intel Macs, and many Linux distributions.

## Decision

macOS: one universal app with Qt inside, signed and notarized on the maintainer's computer; the certificate never
goes to CI. Linux: AppImages for x86-64 and ARM64, built in CI on Ubuntu 22.04 (glibc 2.35).

## Consequences

One download for each system, without installers. A release needs the maintainer's computer. Systems older than
macOS 12 or glibc 2.35 are not supported.
