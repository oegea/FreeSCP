# 1. A native port, without Wine

- Status: accepted
- Date: 2026-06-17

## Context

WinSCP runs only on Windows, and is built with C++Builder. On other systems it can be run under Wine, rewritten, or
its code can be compiled there.

## Decision

Compile WinSCP's own engine natively. No Wine, no reimplementation of the protocols, and the full graphical
application, not a command line tool. macOS first, then Linux, from the same sources.

## Consequences

Twenty years of protocol corner cases come for free and transfers behave as in WinSCP. In exchange the missing
runtime has to be written ([ADR 2](0002-runtime-compatibility-layer.md)) and the interface rebuilt ([ADR
3](0003-qt-widgets-interface.md)).
