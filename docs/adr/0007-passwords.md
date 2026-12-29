# 7. Where saved passwords are kept

- Status: accepted
- Date: 2026-12-20

## Context

Passwords of saved sites were stored as typed.

## Decision

On macOS they go to the Keychain, one item for each site and kind, without asking. A master password (WinSCP's
AES-256 scheme) replaces it on any system. If neither can be used, the site is not saved rather than stored
unprotected. On Linux without a master password they are still stored as typed, in a file only its user can read.

## Consequences

The Mac is safe by default. Linux still needs the desktop's keyring (roadmap). Older versions do not find passwords
that were moved to the Keychain.
