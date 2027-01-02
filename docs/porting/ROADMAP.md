# FreeSCP — WinSCP fidelity roadmap

What WinSCP does that FreeSCP still needs, to pick up later. ✅ done · 🟡 partial · ⬜ todo.
(Engine/protocol parity is essentially complete; this is mostly GUI/UX + auth fidelity.)

## Done (for reference)
✅ 5 protocols (SFTP/SCP/FTP/WebDAV/S3 + TLS) connect/list/transfer/ops · dual-pane Commander ·
session tabs · directory tree · background queue + parallel transfers · drag&drop (panels + Finder→app)
· edit-remote-in-any-editor (watch+reupload) · internal editor · public-key auth (OpenSSH auto-convert)
· host-key verification · overwrite confirmation · Copy/Move dialog · recursive chmod · Properties info
· bookmarks · select-by-mask · copy path/URL · create file · Open Terminal · sync browsing ·
synchronize (collect/apply) · Site Manager (save/load) · preferences · column sort · hidden-files toggle
· **drag OUT to Finder** (files) · app icon · branded alerts · custom About (icon/repo/credit) · richer
toolbar · **signed + notarized macOS release** (v0.1.0) · public repo · **GitHub Pages website**.

✅ Added 2026-11-16: **SSH tunnel** (jump host) · **proxy** (SOCKS4/5, HTTP) · **2FA / keyboard-interactive
prompts** · **FTPS** explicit/implicit + FTP active mode · UTF-8 file names Auto/On/Off · **Transfer
Settings** (text/binary/auto, preserve timestamp, permissions, name case, file mask, newer only,
**resume**, **speed limit**) · **Find Files** · **Calculate Directory Sizes** · **Compare Directories** ·
**Compare Files** (side-by-side local/remote diff) · correct time zones + preserved timestamps everywhere ·
FTP time-outs + keep-alive · each session tab remembers its directories. (Released as **v0.3.0**.)

✅ Added 2026-11-25 (UI fidelity round, released as **v0.4.0**): panels laid out like WinSCP's Commander (per-panel navigation
and operation toolbars, path caption, WinSCP's column sets, one date format, WinSCP's status lines, lock /
protocol / session time in the status bar, menus in WinSCP's order, own icon set) · **Properties** with
owner / group / special bits / several files / "add X to directories", also for local files · **New > Link**
(symbolic, hard) · **Duplicate** and **Move To** (server-side on a remote panel) · panel **filter** by file
mask · Select / Unselect dialog, select all, invert · **Open Directory** with bookmarks + **recent
directories** (persisted) · Tabs > **Sites** · **Server and Protocol Information** (with free space) ·
**reconnect** a lost session in the same tab · Login dialog arranged like WinSCP's (Manage > Rename / Delete) ·
**Keep Remote Directory up to Date** (watch a local directory, upload every change) · **internal editor**
that keeps the file's encoding / byte-order mark / line endings, with find & replace, go to line, reload ·
**master password** (saved passwords encrypted with the engine's AES-256 scheme).

✅ Added 2026-12-18 (GitHub issue #2): **Open Terminal** logs in with the session's private key (`.ppk`
converted for OpenSSH) and jump host, in a single Terminal window · **Advanced Site Settings >
Directories** (remote / local directory the session opens in).

✅ Added 2026-12-28 (GitHub issue #3): **transferred files are deselected**, failed ones stay selected ·
commands work on the **focused file** when nothing is selected · refresh keeps the selection.

✅ Added 2026-12-29: **site folders** (new, rename, delete, drag a site into one, open all) · site **notes and colors** ·
**workspaces** (save, open, automatic) · session tabs: rename, duplicate, color, move, disconnect / reconnect, save
as site, a site's name as caption · **Import Sites** (FileZilla, PuTTY, OpenSSH config, WinSCP.ini) · Login, Advanced
Site Settings, Preferences, main toolbar, queue and panels compared with WinSCP's forms and screenshots and
brought in line (see ../history/status-log-2026.md).

## Commands of WinSCP that are missing (compared with NonVisual.dfm, 2026-12-29)
Of its 300 commands 154 have the same caption here; most of the others are one command repeated for each panel.
- ✅ **Security** (2026-12-29): file encryption ([ADR 12](../adr/0012-file-encryption-key.md)), Install Public Key into Server (also generate and display
  keys), Change Password (SSH servers other than OpenSSH; not FTP, as in WinSCP).
- ✅ **Finding and marking**: same extension, Restore Selection, file mask editor and the search by typing are done. File colors by mask, too.
- 🟡 **Everyday**: Edit With, Edit Link, Generate URL / Code, files on the clipboard, Path from Other Panel, Explore Directory, Clear Caches are done.
  Console and command line (2026-12-30). Not there: "Help" of the console; a program started from the local command line shows no output. Remote files pasted in other applications on Linux (drag them); code for batch files, PowerShell and .NET (they need Windows). *Transfer Files in Clipboard* is an
  empty command in WinSCP, too. *Clear Caches* is gray as long as directories are always read again.
- ✅ **Queue**: Once Empty, Show / Hide when Empty / Hide, file list of an item.
- ✅ **Panels**: sort menu, columns, a tab with two local panels (*Local Tab*, *Default to Remote Tab*).
- ✅ **Synchronize**: moved files (*Find Move Candidate*, *Move*); unlike WinSCP it refuses to overwrite.
- ✅ Location profiles. Extensions ([extensions.md](../extensions.md)): WinSCP's format, run by a shell; its own ones need Windows.

## High value, next
- 🟡 **Drag OUT** — files and folders. macOS: file promises, downloaded by the queue after the drop. Linux: local copies made when the
  drag begins; what is not ready within a second has to be dragged again. Not there: a drop that tells its directory on Linux (XDS on X11,
  Ark's D-Bus interface in KDE), moving instead of copying, the overwrite question (a new name is used).
- ✅ **Synchronize two local directories** (new in WinSCP 6.6). What differs: names are compared as the disks do it; links are compared as links,
  and what is not clear (names that differ only in case, if one disk does not tell them apart) is left out and named; a directory and one inside it are refused; what was changed after the comparison is kept; a file gets its name when it is complete.
- 🟡 **Keep remote directory up to date**: done (delete files, subdirectories, synchronize on start).
  Existing files only, selected files only, continue on error, too. Minimized, to the tray, too. Not there: starting in a new window.

## Auth / connection (fidelity gaps)
- ✅ Time zone offset / DST mode per site.
- ✅ Proxy: SOCKS4/5, HTTP, Telnet, local command (SSH), the FTP proxy types, Autodetect (macOS, GNOME, environment variables; not KDE's). Not there: Open Terminal
  uses the local command only, not the other proxies.
- 🟡 **ssh-agent**: done (keys of the running agent through `SSH_AUTH_SOCK`, per-site switch, socket setting,
  a `.pub` file picks one key). Agent forwarding per site; one of the agent's keys can be chosen from a list.
- ✅ GSSAPI/Kerberos for SSH (SFTP, SCP, the tunnel): login, delegation, key exchange ([ADR 13](../adr/0013-kerberos.md)). WebDAV over TLS (*Negotiate*), too. FTP has none in WinSCP, either (`MPEXT_NO_GSS` in its `stdafx.h`). Not there: a library of the user's choice (WinSCP's raw setting `GSSCustom`).
- ✅ S3: region, URL style, session token, requester pays, credentials from the AWS environment, role ARN, permissions (ACLs) and tags of files.
  A role that has expired is not renewed by itself (nor in WinSCP): reconnect.
- 🟡 **Master password**: done, opt-in (Preferences > Security). Without it the passwords are kept in the Keychain (macOS) or the
  desktop's keyring (Linux, Secret Service) by default, one item per site. It can be remembered, in the keychain
  only ([ADR 17](../adr/0017-remember-the-master-password.md); WinSCP cannot). Not there: making a
  keyring on a Linux desktop that has none; tested with GNOME Keyring and KeePassXC, not with KWallet.

## Compared with WinSCP's screenshots (2026-12-29): settings and buttons still missing
- 🟡 **Advanced Site Settings**: TLS/SSL, WebDAV, Bugs, all of Authentication, single-DES and the local tunnel port are done (2026-12-30). Still missing:
  VMS options. Left out on purpose:
  PuTTY terminal settings.
- 🟡 **Preferences**: search box, logging, theme, fonts, size format, internal editor, double-click, confirmations, beep, queue list and file colors are there (2026-12-29). Window, network, storage and drag & drop
  (Linux), too. Not there: tips, random seed file. Of the confirmations, "Continue on error", "Transfer resuming" and "Exiting on completion" have nothing here they would change.
- ✅ **Transfer settings**: presets with autoselection rules, BOM / EOF marks, ignore permission errors, calculate total size, empty
  directories. Left out, Windows only: replace invalid characters, 'Archive' attribute.
- ✅ **Synchronize**: selected files only, moved files, size calculation and custom commands (for pairs of files) in the checklist.
- 🟡 **Properties**: the checksum tab is done.
- 🟡 Drop-down histories in the dialogs are done where WinSCP has them for targets and masks. Help buttons and F1 open WinSCP's page (not in message boxes).
- ✅ The target of F5 / F6 is a directory with a name or a mask, renaming in the list, WinSCP's message boxes, closing asks (2026-12-30). What differs: two files that would get the same name because of a mask
  are refused instead of asked about, and a directory typed without the slash at its end is one if it exists (WinSCP's Duplicate does that, its Upload dialog does not). Local directories can be renamed in the tree (WinSCP's remote tree cannot, either).
- ✅ A "\\" in a name is kept, also in local files, where WinSCP writes %5C: it is an ordinary character here, and the file would come back under another name.

## Transfer
- ✅ Transfer settings: presets, autoselected by host, user and directory, and settings for one transfer.
- ✅ Resume: automatic via `.filepart` (SFTP); *Append* and *Resume* in the overwrite question (SFTP; FTP: Resume), as WinSCP.
- ✅ Speed limit: per preset, and of an item in the queue while it runs (not of a transfer on the session itself, after a login with a one-time code).
- ✅ Queue (2026-12-28): WinSCP's own, in the background; suspend / resume, order, cancel, execute now per file.
  Progress on the Dock icon / launcher and a notification when it is empty (2026-12-29), speed limit per item (2026-12-30). It is not kept across a restart, as in WinSCP.
- ✅ From one server to another (2026-12-29): Duplicate with a target session, drop on a tab, paste; via a temporary copy in the queue, as in
  WinSCP (which does not move files between servers either). Local files dropped on a tab are uploaded there.

## Navigation / panels
- 🟡 **Explorer interface** (one panel + tree): done (Preferences > Environment > Interface). Large and small icons, list, details, thumbnails (the Commander has the last two, as WinSCP's). Of pictures Qt can read: not SVG; WebP and HEIC where Qt has the plugin. Not there: *Open in PuTTY*.
- ✅ Workspaces, with passwords and *Connect all sessions* (one after the other, each shown while it connects; WinSCP connects them in the background). Not there: a desktop shortcut.
- ✅ Bookmarks: of the site and shared ones (these with keyboard shortcuts), Open Directory dialog (Ctrl+O) and the Local / Remote > Bookmarks menus, the list below the button *Open Directory/Bookmark* (WinSCP has no toolbar for them).
- ✅ Marks and focus as in WinSCP's lists (`filelist.h`), "Explorer-style selection" with two of its three choices ("Never" is not there).
- ✅ Columns: chosen, moved, widths and sort order remembered per side. Numbers in names by their value, directories always by name (Preferences > Panels).

## Scripting
- 🟡 `winscp.com`'s console and scripts ([scripting.md](../scripting.md)): WinSCP's `Script.cpp` and its `TConsoleRunner`, compiled as they are. `-batchsettings` changes the sites of FreeSCP. Scripts use the "Default" transfer settings of Preferences and say so, as WinSCP's do (`-ini=nul`: the factory's). Not there: cloud storages, the .NET assembly. *Generate Code...* makes a script file, command-line arguments or a
  shell script (WinSCP: batch file, PowerShell).

## Operations
- 🟡 Owner / group: by name or id (SFTP-3 sends ids only: a name must be one the session has seen), from a drop-down of those the server
  has named.
- ✅ Touch: a custom command, as in WinSCP (it has no dialog for it).
- ✅ The *Checksum* tab of Properties (remote files; calculated when asked for, WinSCP does it when the tab is opened).
- ✅ Progress window for deleting, moving, duplicating and properties (`opwindow.h`); local files go to the recycle bin.
- ✅ Duplicate: by the server, in a separate shell session (directories over SFTP) or via a local temporary copy; Move To has still our own
  dialog with two fields instead of WinSCP's path with a mask.
- ✅ Custom commands (2026-12-28): remote and local, WinSCP's patterns and default list, prompts, results,
  Enter... / Last, keyboard shortcuts, Preferences > Commands. Not there: seeing what a remote command prints while it runs (the console shows it).
- ✅ Internal editor: encodings detected (UTF-8 / BOM / UTF-16 / ISO-8859-1), and the Encoding button with WinSCP's two (read again and
  saved in it). As in WinSCP, a file is not converted from one to the other.
- ✅ Editor list (0.6.0): Preferences > Editors as in WinSCP - internal editor, an external editor's
  command (`!.!`, a macOS `.app` opened with `open -a`) or the associated application, chosen by
  file mask; F4 uses the first match, a remote file is uploaded on every save; Edit With. Not done: text-only editors, the external editor option "opens each file in separate window (process)" (WinSCP needs it to know when the editor is closed; here the copy is watched until FreeSCP ends).
- 🟡 Compare Files: read-only side-by-side view done; no merge / external diff tool hook (WinSCP does this through extensions, which are there).

## UI / polish
- ✅ Theme (automatic, light, dark), fonts of the panels and the editor (2026-12-29).
- ✅ Toolbars: WinSCP's arrangement, own icons; shown and hidden with their buttons, three icon sizes, text labels. Dragged to another place,
  *Lock Toolbars*. Not there: floating ones, the left and right edge of the window. WinSCP has no command that resets them, either.
- 🟡 Free space: in Server and Protocol Information (SFTP, WebDAV); not in the status bar.
- 🟡 Preferences: logging, integration, editors, presets, languages, storage, network, window are there.
- ✅ Reconnect (0.6.0): WinSCP's error with "Reconnect" pressed by itself, Preferences > Endurance
  (during transfer / while idle / stalls / keep reconnecting for), server response timeout and
  keepalives per site (Advanced > Connection), a broken transfer reconnects and continues, a lost
  background tab is marked. Not done: "reconnect while inactive" (WinSCP's default is off).
- ✅ Host keys (0.6.0): unknown / changed keys asked as in WinSCP and kept in `[SshHostKeys]`;
  parallel connections and reconnects pinned to the verified key. "Copy Key" and
  "Paste key", too.
- ✅ Connecting window with Cancel; the window keeps repainting while the engine waits (0.6.0).
- ✅ **Languages** (2026-12-30): the system's, or one chosen in Preferences > Environment > Languages, from the next start on. WinSCP's own
  translations, for the 32 languages it keeps up; what only FreeSCP says is English in them. **Spanish is complete.** Not taken: languages
  WinSCP itself has less than 90 % of (Ukrainian, Persian, Arabic, Estonian ...), and with them those written from right to left. *Get
  more...* is not needed.
  Texts of the interface that are translated, of 1916 (`native/tools/checktexts.py --coverage`): ES 1916; BE 976, BG 974, CA 965, CH 975, CHS 968, CS 964, DA 956, DE 964, FI 975, FR 946, HR 975, HU 971, IS 978, IT 965, JP 978, KO 978, LT 977, MK 974, NL 960, NO 957, PL 975, PT 966, PTG 966, RO 968, RU 975, SK 968, SL 973, SRL 971, SV 958, TA 980, TR 975.
  Messages of the engine: 1225 to 1245 in each.
  Another complete language needs a file `native/ui-qt/i18n/own_<CODE>.json` with the texts `checktexts.py --list` prints.

- 🟡 Session URLs from outside (2026-12-29): command line, macOS URL events, the desktop file on Linux; Preferences > Integration. Saved sites' names, `-synchronize`, `-keepuptodate`, `-edit`, `-upload`, `-refresh`, `-newinstance`. `-defaults` counts for `-upload` only: a synchronization, which may delete, is always asked about. Not there: `ssh://` (WinSCP
  opens PuTTY), `/defaults=<seconds>`, `/explore`. A path without a slash at the end that is a directory is
  opened; WinSCP offers its download.

## Out of scope (for now)
.NET assembly · Finder/Nautilus shell extension ·
portable INI mode.

## Known deltas vs WinSCP (intentional/simplifications)
- The question before files are deleted has Yes and No, and No is the default (WinSCP: OK and Cancel, OK is the default). *Proceed in Background* is there for deleting: transfers are in the queue
  from the start. After *Cancel* it says how much has been done.
- Local custom commands run with `/bin/sh`; what a pattern stands for is passed in an environment
  variable, not written into the command, so a file name is never run as code. The default "Print"
  command is `lpr`. Results of a remote command open in a plain window, not in a console.
- Updates: installed when the user asks for it, never by themselves (WinSCP can, for donors).
- File names are transferred verbatim: no `%XX` replacement of the characters Windows forbids.
- What the transfer settings leave out is shown as "Skipped" in the queue and stays selected; WinSCP's queue does not say it. Of a copied
  (not moved) folder it is not known.
- The overwrite question has all answers as buttons (WinSCP hides some in drop-downs). *New name* is not offered for a file inside a folder: whether
  the name is free there is not known. Uploads over SCP and local copies are asked about before they start. *Yes to All* is for the files started
  together.
- Edit Link makes the new link before it removes the old one (WinSCP deletes first).
- *Once Empty*: sleep and shut down count down for a minute first.
- SCP, as in WinSCP: uploading cannot tell newer files, and downloading cannot tell empty directories: both are transferred.
- Sync browsing mirror is relative + no-ops if the subdir doesn't exist (WinSCP is similar).
- Every selected file is a queue item of its own, and all transfers go to the queue. WinSCP makes one item of
  the selection, and transfers in the foreground unless told otherwise.
- SCP: "Set permissions recursively" with "Add X to directories" runs `find ... -exec chmod` (directories
  first). WinSCP runs `chmod -R <mode>` and then fixes the top directory only, which fails as soon as
  the mode has no x (e.g. 644).
- S3: folders cannot be renamed, moved or duplicated (same as WinSCP); the panel says so up front.
- The local panel shows a Type column from the file name (MIME description, or "EXT File"), not the
  operating system's registered type names.
- putty libs built with 4-byte wchar_t (off the SFTP path; see LEARNINGS §13) — fine in practice.
