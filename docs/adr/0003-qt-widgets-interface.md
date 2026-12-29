# 3. Qt 6 Widgets, calling the engine in the same process

- Status: accepted
- Date: 2026-06-17

## Context

The interface is VCL and cannot be compiled. Candidates were Qt Widgets, Electron and native toolkits per system.

## Decision

Rebuild it with Qt 6 Widgets, close to VCL in its concepts. The application calls the engine directly through one
file, `enginebridge.cpp`; its header uses only standard types.

## Consequences

One code base for both systems, no protocol between processes. Whoever writes interface code does not need to know
the engine's types. The engine blocks: waiting is handled in the bridge.
