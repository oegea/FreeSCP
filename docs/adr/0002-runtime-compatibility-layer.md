# 2. Reimplement the Embarcadero runtime the engine needs

- Status: accepted
- Date: 2026-06-17

## Context

`source/core` uses `UnicodeString`, `TStringList`, `__property`, `__closure` and streams of the C++Builder runtime
everywhere.

## Decision

Provide those in `native/rtlcompat`, compile the engine with `-fshort-wchar`, and generate headers without
`__property`. The engine's sources stay as they are.

## Consequences

Updates of WinSCP can be merged. A function of the runtime that is missing or behaves differently shows up as a
strange bug far away: the runtime is the first suspect, and [LEARNINGS](../porting/LEARNINGS.md) collects the cases.
