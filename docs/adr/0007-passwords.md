# 7. Where saved passwords are kept

- Status: accepted
- Date: 2026-12-20; Linux keyring added 2026-12-29

## Context

Passwords of saved sites were stored as typed.

## Decision

On macOS they go to the Keychain, on Linux to the desktop's keyring (GNOME Keyring, KWallet, KeePassXC: the freedesktop
Secret Service), one item for each site and kind, without asking. A master password (WinSCP's AES-256 scheme) replaces it on
any system.

Linux does not always have a keyring (a server, an SSH session). As long as none was ever used, passwords are then stored as
typed, in a file only its user can read, and Preferences > Security says so. From the first password that was put in a keyring
on, one that is missing, locked or refuses is an error: the site is not saved rather than stored unprotected, until the user
turns the keyring off.

The service is called over D-Bus with Qt, not with libsecret: libsecret needs a GLib that fits the system's, and the
AppImage brings its own, older one.

## Consequences

Passwords are safe by default where the system has a keyring. Older versions do not find passwords that were moved to it.
Who uses the same account on the desktop and over SSH has no saved passwords over SSH while the keyring is locked there;
a master password works in both.
