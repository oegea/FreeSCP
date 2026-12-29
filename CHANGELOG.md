# Changelog

What users notice, newest first. The format follows [Keep a Changelog](https://keepachangelog.com/); the
[releases](https://github.com/oegea/FreeSCP/releases) have the full notes and the downloads.

## Unreleased

### Added
- **Transfer settings presets**, as in WinSCP: Text, Binary, New and updated files only, Exclude directories and your own (Preferences >
  Transfer). Choose one in the toolbar, or give it a rule - hostname, username, remote or local directory - and it is selected by itself.
- The Upload / Download, Synchronize and Keep Remote Directory up to Date dialogs have a list with the presets next to *Transfer settings...*
- Transfer settings: timestamps of directories, add X to directories, ignore permission errors, remove BOM and EOF marks, preserve
  read-only, calculate total size, exclude empty directories, lower case 8.3.
- SSH agent forwarding for a site (Advanced > SSH > Authentication > Allow agent forwarding), also in Open Terminal. Off by default.
- **Linux: saved passwords are kept in the desktop's keyring** (GNOME Keyring, KWallet, KeePassXC), as in the Keychain on macOS. Those stored
  so far are moved there at start. Without a keyring everything stays as it was; *Preferences > Security* says how passwords are stored
  and can turn it off.
- **Remote files and folders can be dragged to Finder** (and other macOS applications that accept promised files): nothing is downloaded
  before they are dropped, they go through the transfer queue, and they appear when they are complete. What is already there is never
  replaced; the new one is called "name 2".
- On Linux, folders can be dragged to a file manager, too. What takes longer than a moment to download is dragged a second time, when it is
  ready (the status bar says so).
- While transfers run, the Dock icon (macOS) or the launcher (Linux desktops that support it) shows their progress and how many are left.
- A notification when the transfer queue is empty and another application is in front (Preferences > Environment turns it off).
- **A search box in Preferences** and in Advanced Site Settings, as in WinSCP: it lists where the text is, leaves only those pages in the tree
  and marks it there (Ctrl+F).
- **Session log** (Preferences > Logging): to a file of your choice with WinSCP's patterns (`!S`, `!Y`, `!T`...), in four levels, append or
  overwrite, with a maximal size and number of files; and an XML log of what is changed on the servers. Only you can read the files, and
  passwords are not in them unless you ask for it. If a log cannot be written, FreeSCP says so and the session goes on.
- **Light or dark theme** whatever the system uses (Preferences > Environment > Interface); also on Linux desktops that have no such setting.
- Panels: a font of your choice, and file sizes in bytes, kilobytes or a short format (Preferences > Panels).
- Internal editor: font, colors, tabulator size, word wrap and the encoding of new files (Preferences > Editors > Internal editor).
- What a double-click on a file does: open, copy or edit it (Preferences > Panels).
- Preferences > Environment: confirmations for dragging files to the other panel, for closing FreeSCP with open sessions, for the separate shell
  session and the summary after synchronizing; a beep when something that took long has finished.
- Transfer queue: always shown, hidden when empty or always hidden; completed transfers can disappear after a while (Preferences > Transfer >
  Background). Failed ones stay.
- **File colors**: names in the colors you give to file masks, by name, directory, size or age, in both panels; the first mask that matches wins
  (Preferences > Panels > File colors). They stay readable in the light and the dark theme.
- Remote directories you have no permission to enter can be left out of the panel (Preferences > Panels > Remote).
- **Remote recycle bin** for a site (Advanced > Environment > Recycle bin): deleted files, and with SFTP overwritten ones, are moved to a
  directory of the server. What cannot be moved there is not deleted. Shift+Delete deletes for good.
- A site's daylight saving time mode and time zone offset (Advanced > Environment), and MLSD on or off (Advanced > Environment > FTP).
- Advanced > Environment > Directories: *Remember last used directory*, *Synchronize browsing* for a site, caches of visited directories and
  directory changes, *Resolve symbolic links* and *Follow symbolic links to directories* (in transfers; deleting a link never touches what
  it points to).
- Advanced > Connection: Internet protocol version (Auto, IPv4, IPv6) and *Optimize connection buffer size*.
- Proxies of type Telnet and **Local** (a command, as OpenSSH's ProxyCommand) for SFTP, SCP and the SSH tunnel; proxies for connections to this
  computer; where host names are resolved.
- FTP: account, post login commands, listing of hidden files, the address for passive mode, the HOST command.
- SSH: compression, the order of ciphers and key exchange methods, when keys are exchanged again. SFTP: server command, protocol version, SCP
  fallback, POSIX rename, known bugs. SCP/Shell: shell, return code variable, listing command, aliases, `ls` warnings and timestamps.
- S3: default region, URL style, requester pays, session token (kept as the passwords are), and credentials from the AWS environment or a
  profile (in the Login dialog).
- Import Sites takes all of these over. Commands that come with an imported site (a local proxy command, post login commands, shell...) are shown, and only
  run after you have confirmed them.

### Changed
- The transfer settings you had are now the *Default* preset; files are transferred as before.
- *Transfer settings...* in those dialogs is for that one transfer. To keep it: *Set as Default* or *Save as Preset...* in its list.
- When transfers are resumed is set in Preferences > Transfer > Endurance, for all presets.
- Synchronizing by time always keeps the files' time, and ignores "New and updated files only", as WinSCP does.
- Transfer settings that cannot be read (damaged, or saved by a newer version) are no longer replaced by the defaults without a word.
- Dragging a large remote file to the other panel no longer waits until it has been downloaded once for nothing.
- Local folders can be dragged to other applications, not only files.

### Fixed
- SFTP: files from before 1970 were shown with dates after 2038.
- **Moving files with a file mask (or "New and updated files only") in a session with one-time codes deleted also the files that had been
  left out**, without transferring them.
- What the transfer settings leave out of a transfer or a move is shown in the queue as *Skipped* and stays selected; it was shown as
  completed.
- SCP: "Exclude hidden files" had no effect on downloads.
- A site whose second password the Keychain refused was not saved, but its first password had been changed already.

## 0.8.1 - 2026-12-29

### Added
- Folders for saved sites, and a note and a color for each site.
- Workspaces: save the open tabs and open them again, also automatically at startup.
- Tabs can be renamed, moved, duplicated, colored, disconnected and reconnected, and saved as a site.
- Import Sites from FileZilla, PuTTY, OpenSSH and WinSCP.ini.
- Files can be dropped on a folder of a list.
- **Updates can be installed from FreeSCP**: *Install* in the notice of a new version downloads it, checks that it is genuine and replaces
  this one when it closes. Only when you ask for it.
- Synchronize as in WinSCP: mirror and timestamp modes, comparison criteria, existing files only, and a **checklist** where each
  change can be left out or turned round before anything is done.
- Find: edit, download or delete what was found.

### Changed
- Login, Advanced Site Settings, Preferences, the toolbar, the panels and the queue are laid out like WinSCP's.
- The Upload / Download, Find, Synchronize and Transfer settings dialogs, too.
- The private key file of a site is in Advanced > SSH > Authentication.
- The F2-F10 bar is off by default (Options > Hot Keys Toolbar).
- Qt 6.9.3 in the macOS app.

### Fixed
- After connecting, the arrow keys moved in the local list while Delete, Copy and the other commands worked on the remote one: the
  keyboard is now always in the active panel.
- macOS: questions are WinSCP's message boxes; in the system's alert "Reconnect (5 s)" did not count down and the warning sign was missing.
- **macOS: two FTP transfers at the same time could mix up the address of the server**; one of them then failed after 15 seconds
  (in theory, with two different servers, it could have gone to the other one). Since 0.8.0.
- Several transfers at once through an SSH tunnel: now and then one failed with "Error while tunneling the connection", or all of them
  with "Cannot find free local listening port number" after many files.
- Closing FreeSCP asks when a transfer is running in the foreground, too.
- **With two tabs open, a third login that failed sent the next commands to the server of another tab.**
- Open Terminal, Copy Path and Home Directory used the server connected last, not the tab shown.
- Dropping files on the panel they come from tried to copy them over themselves.

## 0.8.0 - 2026-12-29

### Added
- Transfers run in the background in WinSCP's queue: suspend, resume, cancel, reorder, start now. FTP transfers several files at the
  same time.

### Fixed
- With an OpenSSH or PEM private key: custom commands over SFTP, and transfers that lost their connection.

## 0.7.2 - 2026-12-28

### Security
- FTPS accepted any certificate on the data connection (WinSCP 6.7.2).

### Added
- Custom commands, remote and local.

### Fixed
- SFTP uploads to a full disk could hang. SCP file times were in the server's time zone. First connection to the local network on
  macOS 15.

## 0.7.1 - 2026-12-28

### Changed
- Transferred files are deselected; commands work on the focused file when nothing is selected.

## 0.7.0 - 2026-12-21

### Security
- Saved passwords are kept in the macOS Keychain. The settings file on Linux is readable only by its user, and the logs are private.
- FTPS trusts the certificate authorities of the system.

### Fixed
- Renaming, moving or duplicating a remote file onto an existing name replaced it without asking.

## 0.6.0 - 2026-12-19

### Security
- The host key of SSH servers is verified and remembered; before, any key was accepted.

### Added
- Connecting window with Cancel, automatic reconnect, external editors.

## 0.5.2 - 2026-12-19

### Added
- Open Terminal logs in with the site's key. A site remembers its directories.

## 0.5.1 - 2026-12-10

### Added
- Owner and group in Properties as in WinSCP.

### Fixed
- Three rare FTP crashes.

## 0.5.0 - 2026-12-10

### Added
- Login with the keys of a running ssh-agent.

## 0.4.1 - 2026-12-10

### Added
- Group column in the remote panel; a wider default window.

## 0.4.0 - 2026-11-25

### Added
- WinSCP's Commander layout, Keep Remote Directory up to Date, links, Duplicate, Move To, filters, reconnect, master password.

## 0.3.2 - 2026-11-24

### Changed
- Description, category and license in the AppImage's desktop entry.

## 0.3.1 - 2026-11-17

### Added
- A notice when a newer version exists. It can be switched off.

## 0.3.0 - 2026-11-16

### Added
- SSH tunnel, proxies, two-factor logins, FTPS, transfer settings with resume and speed limit, Find Files, directory sizes, Compare
  Directories and Files.

## 0.2.0 - 2026-11-13

### Added
- Intel Macs and Linux on ARM64. Engine of WinSCP 6.7.1.

## 0.1.1 - 2026-06-23

### Added
- Linux on x86-64.

## 0.1.0 - 2026-06-22

First public version: SFTP, SCP, FTP, WebDAV and S3 on Macs with Apple Silicon.
