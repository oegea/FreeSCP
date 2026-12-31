# Architecture

```
native/ui-qt        the application: windows, dialogs, panels, saved sites (Qt 6 Widgets)
      |  enginebridge.h: plain C++ and UTF-8, no engine types
native/ui-qt/enginebridge.cpp
      |  TTerminal, TTerminalQueue, TSessionData, TConfiguration
source/core         WinSCP's engine: SFTP, SCP, FTP, WebDAV, S3, transfers, synchronization
      |                                   |
native/rtlcompat    Embarcadero's runtime  native/platform, native/putty
(UnicodeString, TStringList, streams,      settings in files, sockets, threads, time,
 __property, threads, XML, INI)            the Unix side of PuTTY
      |
PuTTY (SSH), FileZilla (FTP), neon (WebDAV), libs3 (S3), expat, OpenSSL
```

## Things to know

- **Two kinds of strings and flags.** The engine is compiled with `-fshort-wchar` (UTF-16, as on Windows), the Qt code
  is not. `enginebridge.cpp` is the only file that sees both; its header has only standard types in UTF-8.
- **`__property`** does not exist in clang. A step of the build (`geninclude`) rewrites the engine's headers.
- **One engine lock.** The engine is not thread-safe: every function of the bridge takes a lock. A login or a listing
  runs on the interface's thread, which keeps painting through a callback; background transfers have their own
  connections (`TTerminalQueue`).
- **A tab is a session** of the bridge, known by an id. It can be *dormant*: options without a connection, opened when
  the tab is shown.
- **Cloud storage** is a protocol of the engine, too (`rclonefs.cpp`), but its work is done by a separate process, `rclone rcd`
  (`native/rclone`), one for all sessions. See [ADR 16](adr/0016-cloud-storage-through-rclone.md).
- **Settings.** The application's (sites, preferences, workspaces) are in `QSettings`; the engine's (host keys,
  certificates) in `~/.config/winscp-qt.ini`. Passwords: see [ADR 7](adr/0007-passwords.md).
- **Diagnostics.** `~/Library/Logs/FreeSCP` or `~/.local/state/freescp`. `WINSCP_SESSIONLOG=1` adds the protocol log.
