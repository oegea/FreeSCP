# 6. Replicate WinSCP, and nothing else

- Status: accepted
- Date: 2026-12-28

## Context

People ask for features, and forks add many: cloud storage, deployments, a development editor. One person maintains
FreeSCP.

## Decision

A feature goes in if WinSCP has it, and works and looks as it does there. Exceptions are what a system demands
(Keychain, AppImage, a Mac's shortcuts). Its icons are not copied.

## Consequences

There is a clear answer to every proposal, and WinSCP's sources and documentation are the specification. Good ideas
are refused; they can live in forks.
