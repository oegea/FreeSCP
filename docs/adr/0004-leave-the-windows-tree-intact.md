# 4. Leave WinSCP's tree intact

- Status: accepted
- Date: 2026-06-17

## Context

The port lives in a copy of WinSCP's repository and has to follow its updates.

## Decision

Everything of the port is in `native/` and `docs/`. An unavoidable edit elsewhere is guarded with `#ifndef _WIN32`
and listed in [UPSTREAM-PATCHES](../porting/UPSTREAM-PATCHES.md).

## Consequences

The Windows build keeps working as the reference, and merges have few conflicts. Some shims are longer than the edit
they avoid.
