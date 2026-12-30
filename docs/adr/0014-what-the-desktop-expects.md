# 14. A few things WinSCP does not have, where the desktop expects them

- Status: accepted
- Date: 2026-12-29

## Context

[Decision 6](0006-replicate-winscp.md) refuses what WinSCP does not have, except what a system demands. For the version after 0.8.1 the
maintainer approved a list in which some entries are not demanded, but missed by people who use a Mac or a Linux desktop. WinSCP does the same
job for Windows with other means: its icon in the taskbar shows the progress, and its tray icon has balloons.

## Decision

These are in, and no others by analogy:

- the progress of the queue on the Dock icon or the launcher, and a notification when it is empty and another application is in front;
- saved passwords in the desktop's keyring on Linux, as in the Keychain on macOS;
- remote files dragged to Finder as promised files;
- updates installed by the application ([decision 11](0011-updates-in-the-application.md)).

What is new has to be the system's own way of doing something WinSCP does on Windows. Anything else, such as cloud storage or plugins, needs the
maintainer's decision and a record of its own.

## Consequences

Decision 6 still answers most proposals. Each of these depends on services that differ between desktops, so each one has to work, or say so, where
the service is missing.
