# 17. The master password can be remembered, in the keychain only

- Status: accepted
- Date: 2026-12-31

## Context

WinSCP asks for the master password once in every run and cannot remember it. The maintainer has asked for that. It is a small exception to
[ADR 6](0006-replicate-winscp.md): who has many short runs types it many times a day, and then chooses a weak one, or none.

## Decision

It can be remembered, if the user ticks it: off by default, in the Keychain of macOS or the desktop's keyring (Secret Service), and nowhere else. If there is
none, the box is gray and says why. What was stored is read back before it counts as stored. Unticking it, changing or removing the master password deletes it.

## Consequences

The saved passwords are then protected as well as the keychain is, not better; the dialog says so. There is one more secret in the keychain to be removed.
