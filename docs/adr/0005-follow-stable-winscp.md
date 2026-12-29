# 5. Follow the stable versions of WinSCP

- Status: accepted
- Date: 2026-11-25

## Context

WinSCP is developed in `dev`; security fixes reach its stable branch quickly.

## Decision

Merge `winscp/master` (stable releases and their fixes) only, never `dev`. The base is recorded in
[UPSTREAM-SYNC](../porting/UPSTREAM-SYNC.md).

## Consequences

Users get tested code and security fixes. New features of WinSCP arrive when WinSCP releases them.
