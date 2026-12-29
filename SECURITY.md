# Security

FreeSCP handles passwords, keys and files, so please do report anything that looks wrong.

**[Report it privately](https://github.com/oegea/FreeSCP/security/advisories/new)**, not in a public issue. Say what can happen, how to
reproduce it and which version you used. You will get an answer within a few days, and credit in the release notes if you like.

Only the latest version gets fixes. If the problem is in WinSCP's own engine (`source/`, `libs/`), it probably affects WinSCP too: we
will coordinate with its author.

## Where saved passwords are

In the macOS Keychain, or on Linux in the desktop's keyring (GNOME Keyring, KWallet, KeePassXC); with a master password, encrypted in the
settings. A Linux system without a keyring and without a master password stores them as typed, in a file only its user can read
(*Preferences > Security* says which it is). Why: [ADR 7](docs/adr/0007-passwords.md).
