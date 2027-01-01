# Architecture decision records

A short file for each decision that is hard to undo or that people keep asking about: the situation, what was decided, what
follows from it. Decisions 1 to 8 were written down on 2026-12-29 from the notes of the time.

An accepted record is not rewritten. When a decision changes, a new record replaces it and the old one gets the status
"superseded by N". To add one, copy [template.md](template.md) with the next number.

| | Decision | Date |
|---|---|---|
| 1 | [A native port, without Wine](0001-native-port-without-wine.md) | 2026-06-17 |
| 2 | [Reimplement the Embarcadero runtime the engine needs](0002-runtime-compatibility-layer.md) | 2026-06-17 |
| 3 | [Qt 6 Widgets, calling the engine in the same process](0003-qt-widgets-interface.md) | 2026-06-17 |
| 4 | [Leave WinSCP's tree intact](0004-leave-the-windows-tree-intact.md) | 2026-06-17 |
| 5 | [Follow the stable versions of WinSCP](0005-follow-stable-winscp.md) | 2026-11-25 |
| 6 | [Replicate WinSCP, and nothing else](0006-replicate-winscp.md) | 2026-12-28 |
| 7 | [Where saved passwords are kept](0007-passwords.md) | 2026-12-20 |
| 8 | [One signed universal app and two AppImages](0008-distribution.md) | 2026-11-13 |
| 9 | [Test against real servers, on every pull request](0009-test-against-real-servers-in-ci.md) | 2026-12-29 |
| 10 | [Collect changes in `next`, release when asked](0010-collect-changes-in-next.md) | 2026-12-29 |
| 11 | [Updates are installed by the application, when the user asks](0011-updates-in-the-application.md) | 2026-12-29 |
| 12 | [The key for encrypted files is kept like a password, and nothing goes out without it](0012-file-encryption-key.md) | 2026-12-29 |
| 13 | [Kerberos: the system's library, on by default, and the host key still counts](0013-kerberos.md) | 2026-12-29 |
| 14 | [A few things WinSCP does not have, where the desktop expects them](0014-what-the-desktop-expects.md) | 2026-12-29 |
| 15 | [Tests run side by side, and wait for what happens, not for time](0015-tests-side-by-side-without-fixed-waits.md) | 2026-12-30 |
| 16 | [Cloud storage through rclone, as one more protocol of the engine](0016-cloud-storage-through-rclone.md) | 2026-12-30 |
| 17 | [The master password can be remembered, in the keychain only](0017-remember-the-master-password.md) | 2026-12-31 |
