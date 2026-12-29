# 12. The key for encrypted files is kept like a password, and nothing goes out without it

- Status: accepted
- Date: 2026-12-29

## Context

WinSCP can encrypt files on an SFTP server (AES-256, names too); the engine does it. [ADR 7](0007-passwords.md) says where passwords
are kept. The key differs from a password in two ways: who loses it can never read the files again, and a session that goes on without
it works - and uploads readable files. The format has no checksum: a wrong key gives garbage, not an error.

## Decision

- The key is stored exactly as the passwords are: Keychain, keyring or master password, as typed only where passwords are, and never
  as typed because one of these refused. It has an item of its own, "FreeSCP encryption key".
- "This site encrypts files" is stored apart from it, readable. When the key cannot be read, or was never stored (a workspace, an
  imported site), FreeSCP asks for it and does not connect without. SCP, also as a fallback, is refused.
- Replacing the key, turning encryption off and deleting the site ask first and say what is lost.
- A name that the key does not turn into a possible file name is shown as it is on the server, and so is the file downloaded. Synchronize
  and Keep Remote Directory up to Date refuse a directory with such names: with a wrong key and *Delete files* they would delete everything.
- What is written has to be readable without FreeSCP: the tests compare it with an implementation of their own
  (`native/scripts/e2e/aesctr.py`), made from WinSCP's documentation.

## Consequences

Who loses the computer loses the key, unless there is a copy; the dialog says so. A one- or two-letter name can turn into another possible
name with a wrong key; if a directory has only such names, nothing tells that the key is wrong. WinSCP has the same limits, and does
not refuse. The rules about names are guarded changes in WinSCP's tree ([UPSTREAM-PATCHES](../porting/UPSTREAM-PATCHES.md)).
