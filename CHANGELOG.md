# Changelog

What users notice, newest first. The format follows [Keep a Changelog](https://keepachangelog.com/); the
[releases](https://github.com/oegea/FreeSCP/releases) have the full notes and the downloads.

## Unreleased

### Added
- **Extensions**, as WinSCP's: scripts with options of their own, added in Preferences > Commands from a file or an address. WinSCP's own ones need PowerShell for Windows; how to write one:
  [docs/extensions.md](docs/extensions.md).
- **The progress window has WinSCP's other buttons**: *Minimize*; *Proceed in Background* while files are deleted - the transfer queue goes on with the rest, and the session is free again;
  *Once Finished* - disconnect, sleep or shut down when it is done.
- **Thumbnails** of pictures, local and remote: View > Thumbnails in the Explorer interface, Local / Remote > View in the Commander. Only then pictures are downloaded for them, those in view (up to 50 MB each).
- The fields for masks in the transfer settings, for a custom command and for an external editor offer what was entered before.
- **Minimize to the system tray** (Linux) or the menu bar (macOS): Preferences > Window, and *Minimize* in *Keep Remote Directory up to Date*. A question or an error brings the window back. On GNOME it needs
  an extension that shows such icons.

### Fixed
- The transfer queue says why a file failed (*Permission denied*), not only which one.

## 0.12.0 - 2027-01-02

### Added
- **WinSCP's scripting**: `open`, `get`, `put`, `synchronize`, `keepuptodate` and the other commands from a script file, the command line, a pipe or typed at a terminal, without a window
  and without a screen. With the saved sites, WinSCP's exit codes, `-log`, `-xmllog`, `-stdin` and `-stdout`, *Install Public Key* (`-copyid`), keys converted (`-keygen`) and the fingerprints of a
  server (`-fingerprintscan`). See [docs/scripting.md](docs/scripting.md).
- **Command line of the window**, as WinSCP's: a saved site, a site folder or a workspace by its name, `-synchronize [local] [remote]`, `-keepuptodate`, `-edit <file>`, `-newinstance`.
- **Generate Code** of an upload or download (*Transfer settings* > the small button with the list), and of a session: as a script file, command-line arguments or a shell script.
- **Explorer interface: large icons, small icons and list** (*View*), besides the details.
- **Kerberos for WebDAV** over TLS: with a ticket no password is asked for.
- **S3 tags** in *Properties* of a file. If they may not be read there is no page for them, so that they are not lost by saving.
- *Keep Remote Directory up to Date*: **Selected files only**, **Continue on error**, and *Use same options next time*.
- Workspaces: **Save passwords** of sessions that are not saved sites, kept as those of sites are (keychain or master password); **Connect all sessions of opened workspace or site
  folder** (Preferences > Window).
- The synchronization checklist shows the icons of the files.
- `-batchsettings <mask> <setting=value> ...` changes many saved sites at once, as WinSCP's. Passwords are neither read nor changed.
- **Copy Key** and **Paste key** in the question about an unknown or changed server: with the fingerprint you were given in the clipboard, *Paste key* connects only if it is that server.
- Command line of the window: `-upload <file> ...` (with `-defaults` without the dialog) and `-refresh [directory]`, which makes an open window read the directory again.
- Scripts use the *Default* transfer settings of Preferences, as in WinSCP, and say so if they are not the factory's. With `-ini=nul` they are the factory's.
- Explorer interface: the speed limit of a transfer in the *Queue* menu.
- **Keyboard shortcuts for shared bookmarks** (*Open Directory* > Shared bookmarks > *Shortcut...*).
- A **remote custom command can be stopped** (*Cancel* in its window). The shell it runs in is closed; the session goes on, except with SCP, where that is the session itself.
- **Local files dropped on the tab of a session** (from the local panel, Finder or a file manager) are uploaded there.
- External editors: **Force text transfer mode for files edited in external editor**.

### Changed
- *Keep Remote Directory up to Date* stops at an error and says so, as WinSCP, unless *Continue on error* is ticked. It is, for who has used this window before. Its options are kept for the
  next time only if that is ticked.

### Fixed
- macOS: *Synchronize* with *Selected files only* took a file with an accent in its name for another one if the server writes it differently, and uploaded it a second time.
- *Keep Remote Directory up to Date* wrote "Upload" in its log also for a file that could not be uploaded.
- WinSCP's fix for its issue 2510: a session URL cannot turn on agent forwarding (FreeSCP has not let URLs change settings before, either).

## 0.11.0 - 2027-01-01

### Added
- **Synchronize two directories of this computer**: *Synchronize* works with two local panels, too, with the preview, *Delete files*, mirroring, by time, size or
  checksum. Deleted files go to the recycle bin.
- **A tab with two local panels** (*Tabs > New Local or Remote Tab*, Ctrl+Shift+N), kept in workspaces.
- **Toolbars can be moved**: drag them by the grip at their left end, also those of the panels. *Lock Toolbars* keeps them where they are.
- The button *Open Directory/Bookmark* of the panels has the bookmarks below it.
- **Preferences**: new pages *Window* (path in the title, what happens when the last session is closed, tab titles, lost idle sessions, workspace name), *Network* (external
  address and ports for active FTP), *Storage* (temporary directory, clean-up after a crash) and, on Linux, *Drag & Drop*; *Select whole name when renaming file*.
- **FTP proxies**: all of WinSCP's types (`SITE %host`, `USER %proxyuser, USER %user@%host`, ...) in Advanced > Proxy, also imported from WinSCP and FileZilla.
  *Autodetect* takes over the HTTP proxy of the system's settings.
- **S3**: Properties shows and changes the permissions (ACL) of files: owner, AWS users, everyone. *Role ARN*: the session goes on with the temporary credentials of that role.
- **Help** buttons and F1 in the dialogs open WinSCP's page about them.
- Synchronization checklist: the **size of directories** (Tools > Calculate), and custom commands for pairs of files.
- A site's key can be **chosen from the keys of the SSH agent**.
- The **master password can be remembered**, in the Keychain or the desktop's keyring only. Off by default. WinSCP does not have this.
- *Keep Remote Directory up to Date*: *Existing files only*. Local directories can be renamed in the directory tree (a second click on the name, or F2).

### Changed
- Closer to WinSCP's windows: the arrow of *New Tab* with the two kinds of tabs, the places of the options in *Keep Remote Directory up to Date*, *Synchronize* and Preferences > Window.
- As in WinSCP, the Login dialog is shown when the last session has been closed (Preferences > Window), and tab titles are shortened when they do not fit.
- A file copied from one local panel to the other gets its name when it is complete: when the disk is full, the one that was there stays whole.

### Fixed
- **FTP: a directory with a `\` in its name was taken for another one**: deleting `a\b` deleted the files in `a/b`.
- Files and directories with a `\` in their names can be downloaded, edited and synchronized.
- In a narrow window the list of directories above a panel was empty or showed one letter; it shows the name now.
- *Use Another rclone* asks before it interrupts transfers.
- A wrong passphrase of a client certificate was called an unreadable certificate once in 256 times, instead of being asked for again.
- S3 with a role from the AWS configuration: the temporary secret key and token of the role were written to the session log, if there was one. If you have logged such sessions, delete
  the logs. On a Mac the role was always refused, and transfers in the background failed.
- Properties on S3 and WebDAV showed permissions (644) that nobody had read.

## 0.10.0 - 2026-12-31

### Added
- **Cloud storage**: Google Drive, OneDrive, Dropbox, iCloud Drive, Box, Google Cloud Storage, Azure, shared folders of Windows and about 60 more, through
  [rclone](https://rclone.org/), which comes with FreeSCP. *File protocol: Cloud storage (rclone)* in the Login dialog; then it is a session like the others, with the
  queue, synchronizing and editing. An assistant asks for what is needed and lets you sign in with your browser. WinSCP does not have this. How to set it up, and what is different: [cloud-storage.md](docs/cloud-storage.md).
- **Catalan**: the whole interface, also what WinSCP's translation does not have.
- **Numbers in names are sorted by their value**: "photo 2" before "photo 10", in the panels and the trees, as in WinSCP. Letters with accents stand with those without.
  Preferences > Panels turns it off, and has WinSCP's *Always sort directories by name*.
- **Synchronize recognizes files that were only moved**: *Find Move Candidate* and *Move* in the checklist, as in WinSCP. The file moves on its side, at once, instead of being
  deleted and transferred again. Nothing that is already there is overwritten.

### Fixed
- An open FTP session used a whole processor core while nothing was happening.
- SCP: a file with a line break in its name kept the session busy for over a minute and left a piece on the server. It is refused at once now.

## 0.9.0 - 2026-12-30

### Added
- **Console** (Commands > Open Console), as in WinSCP: commands in the shell of the server, or commands of the protocol with FTP, and what they print. After a `cd` the
  panel follows. Over SFTP the shell is a separate session, for which you are asked. A command that waits for input or never ends can be cancelled: it runs on a
  connection of its own over SFTP, with SCP and FTP the session has to be opened again. What you type is written to no log.
- **Command line** below the panels of the Commander (Options > Command Line, Ctrl+Shift+M): Enter runs the command on the server and shows it in the console, or starts
  a program in the directory of the local panel. Ctrl+Enter inserts the names of the selected files. It has a history; what looks like a password, or begins with a blank,
  is not in it.
- **Speed limit of a transfer in the queue**, also while it runs: *Speed* in the queue's menu.
- **Client certificates** for FTP and WebDAV over TLS (Advanced > Connection > TLS/SSL): PEM and PKCS #12. The passphrase is kept as the passwords are, or asked for.
  Also there: the minimum and maximum TLS version (1.2 and 1.3, as before), and *Reuse TLS session ID for data connections* for FTP.
- Advanced > SSH: *Bypass authentication entirely*, keyboard-interactive authentication and whether the password answers its first question, *Certificate to use with
  the private key*, legacy single-DES, the page *Bugs*; *Local tunnel port* of the SSH tunnel; and for WebDAV *Tolerate non-encoded special characters in filenames*
  and *Allow redirects to other hosts* (which get your password; an imported site with it is asked about). Import Sites takes them over.
- Properties of files on the server have a *Checksum* tab, as in WinSCP. Over SFTP that usually needs a separate shell session, for which you are asked.
- **Synchronize only the selected files**: *Selected files only* in the Synchronize dialog, as in WinSCP, when files are marked in one of the panels. Nothing else is
  compared, transferred or deleted.
- **FreeSCP speaks your language.** It follows the system's, or the one you choose in Preferences > Environment > Languages (from the next
  start on). Spanish is complete; 31 more languages have WinSCP's own translations, and what is new in FreeSCP is in English there.
- **WinSCP's Explorer interface**: the remote panel alone, with the directory tree beside it, an address bar, its own menus and toolbars, and
  the keys of a file explorer (F5 refreshes, Ctrl+T downloads, Ctrl+D makes a folder). Downloads go to the directory you say, the last one is
  proposed. Choose it in Preferences > Environment > Interface; it applies on the next start. The Commander stays the default.
- **Transfer settings presets**, as in WinSCP: Text, Binary, New and updated files only, Exclude directories and your own (Preferences >
  Transfer). Choose one in the toolbar, or give it a rule - hostname, username, remote or local directory - and it is selected by itself.
- The Upload / Download, Synchronize and Keep Remote Directory up to Date dialogs have a list with the presets next to *Transfer settings...*
- Transfer settings: timestamps of directories, add X to directories, ignore permission errors, remove BOM and EOF marks, preserve
  read-only, calculate total size, exclude empty directories, lower case 8.3.
- SSH agent forwarding for a site (Advanced > SSH > Authentication > Allow agent forwarding), also in Open Terminal. Off by default.
- **Login with Kerberos** (GSSAPI) for SFTP, SCP and the SSH tunnel: with a valid ticket (`kinit`, or the login to your organization) no
  password is asked for. On by default as in WinSCP (Advanced > SSH > Authentication); without a ticket nothing changes. *Allow GSSAPI
  credential delegation* and *Attempt GSSAPI key exchange* are off by default. FreeSCP uses the system's Kerberos and never gets or stores a
  ticket itself.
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
- **File encryption** for SFTP sites, as in WinSCP and compatible with it (Advanced > Environment > Encryption): files and their names are
  encrypted (AES-256) before they leave the computer. The key is kept as the passwords are; **without it the files cannot be read again, keep a
  copy**. Encrypted files have a lock on their icon. New files can be left unencrypted with *Encrypt new files* in the transfer settings.
  Interrupted transfers of encrypted files start again from the beginning, and text mode, links and custom commands on the server are not
  available for these sites, as in WinSCP. A wrong key is noticed by the names that make no sense; nothing is synchronized then.
- **Install Public Key into Server** (Tabs menu, Login > Tools, Advanced > SSH > Authentication > Tools): adds a key to `authorized_keys` on
  the server. The file is only added to, never rewritten. Also there: *Generate New Key Pair* (with `ssh-keygen`) and *Display Public Key*.
- **Change Password** (Tabs menu) on SSH servers that offer it - not OpenSSH, as in WinSCP. A password that has expired is asked for when you log
  in. The password stored with the site follows once the server has accepted the new one.
- **When a file exists already** WinSCP's question comes for that file, with the sizes and dates of both: *Yes*, *No*, *Newer only*, *Append*,
  *Resume*, *New name*, *Yes / No to All*, *Cancel*, *Never ask me again* - also for transfers in the queue, which waits as *Query*. An
  append that is cut off by a lost connection is not begun again; the queue says so.
- **Columns** can be shown, hidden, dragged to another place, sized automatically and reset, with *Ext* and *Link target* (and permissions of
  local files); each side remembers its own, and its sort order. A menu on the column headers and on the empty part of a list.
- **Search by typing** as in WinSCP: the status line shows it, Tab goes to the next one.
- Mark > *Restore Selection* and *Select / Unselect Files with Same Extension*; Go To > *Explore Directory* and *Path from Other Panel*; *Clear Caches*.
- **Copy to Clipboard and Paste** for files: between the panels, with Finder and other applications (remote files to other applications: macOS
  only). A pasted URL opens the Login dialog with it, a pasted path goes there.
- **Copying from one server to another**, between any two protocols: *Duplicate* (Shift+F5) has a target session now, as in WinSCP; or drop the
  files on the tab of the other session, or copy them in one session and paste them in the other one. They go through a private temporary copy on
  your computer, in the transfer queue, with the usual question when a file exists. Everything of a file or folder is read before anything of it is
  written, and the source is never changed. As in WinSCP there is no moving from one server to another.
  Files of a site that encrypts them arrive readable at a server that does not (and the other way round); names that the key of the session does not
  decrypt are not copied.
- *Duplicate* also works where the server cannot do it: for folders over SFTP (in a separate shell session, or via a temporary copy), on FTP and for
  folders on S3; and it takes masks for the new names (`*.bak`).
- **Links open FreeSCP**: `sftp://`, `scp://`, `ftp://`, `ftps://`, `ftpes://`, `dav://`, `davs://`, `s3://`, and the same with `winscp-` before them, from
  web pages and other programs or on the command line. They fill in the Login dialog, so you see host and user before anything is connected; settings,
  fingerprints and `;save` in a link are ignored, and no saved password is used for it. A link to a file selects it and offers the download. If a
  window is open the link goes there. FreeSCP does not make itself the default for these links: *Preferences > Integration* does, when you ask for it;
  the Linux AppImage is registered there, too.
- **Edit With**: one of the configured editors, the internal one, or another one for this time. **Edit Link**: where a symbolic link points to.
- **File mask editor**: *Edit...* next to the mask in Select, Filter, Find and the transfer settings.
- **Generate Session URL / Code** and **Generate File URL**. A password is only in them when you tick it.
- **Queue**: the files of an item (*File List*), *Once Empty* (disconnect, sleep, shut down - with a minute to cancel it), *Show / Hide when
  Empty / Hide*.
- **Bookmarks of a site** besides the shared ones, and **location profiles**: a local and a remote directory that are opened together.
- **Toolbars** can be shown and hidden, and so can each of their buttons (Options > Toolbars, Left Panel, Right Panel, or a right-click on a
  toolbar > Customize Toolbar); *Toolbar Icons Size* (normal, large, very large) and *Show Selective Text Labels*. New ones, off at first:
  Sessions and Tabs, Sort, Custom Commands, Update. The tabs, the status bars and the queue's toolbar can be hidden, too.
- Queue > *Reset Columns Layout*.
- Internal editor: the **Encoding** button reads the file again as UTF-8 or ISO-8859-1 and saves it so. It asks when there are changes, and a file
  that is no text in that encoding stays as it was.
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
- **Upload, Download, Copy and the same with "and Delete"** (F5, F6): the target is a directory *with a name or a mask*, as in WinSCP. `/dir/*.*` keeps the names,
  `/dir/new.txt` renames the file, `/dir/*.bak` gives all of them another extension. A directory without the slash at its end is still taken for one, if it exists. One name for several
  files is asked about; files that would become one because of a mask are refused. A directory that does not exist is said and the dialog stays open (a local one
  can be made); the other panel stays where it is.
- **Rename in the list** (F2, or a second click on the name), without a dialog: the extension is not selected, Escape cancels.
- **Closing FreeSCP with a session open asks**, as in WinSCP, with *Never ask me again*. If you have saved the Preferences before, your choice stays.
- Login: while a site is edited, Enter saves it, Escape gives up only the edit, and closing the window asks.
- Messages have WinSCP's icon (question, warning, error, information), and only their first sentence is in bold.
- Sizes and numbers have the separators of the system's settings.
- The Commander's window can be made as narrow as 700 pixels: the toolbars leave out their texts, and stand closer together.
- Hidden files are not shown when FreeSCP is started for the first time, as in WinSCP. Who has used it before sees what they saw.
- Spanish: *directorio*, *eliminar*, *añadir* and *equipo* everywhere, and the keys as they are on a Spanish keyboard (Supr, Retroceso, Alt+Izquierda).
- Completed transfers leave the queue after 15 seconds, as in WinSCP (Preferences > Transfer > Background); those that failed stay.
- *Create folder* has WinSCP's *Set permissions* for a folder on the server, and *Use same settings next time*.
- File masks and directories you have entered are remembered, in a drop-down list of the field (also with the arrow keys): Select, Filter, Find Files, Upload / Download,
  Move To, Duplicate, Synchronize, Keep Remote Directory up to Date.
- In a session that encrypts files, the question whether to overwrite a file says so when that file is not encrypted on the server: it stays so, and what is
  written into it is not encrypted.
- **More keys are those of WinSCP** ([the whole table](docs/keyboard-shortcuts.md)): Ctrl+T New Tab (it was Open Terminal, now Ctrl+Shift+T), Ctrl+Shift+D and
  Ctrl+W Close Tab, Alt+F7 Find Files (it was Ctrl+Alt+F, now *Filter*), Alt+F1 and Alt+F2 the paths of the two panels, Ctrl+Alt+P Preferences, Ctrl+Alt+B
  Synchronize Browsing, Escape and F10 close the editor (it asks if something was changed), Ctrl+L and Alt+D the address bar of the Explorer interface.
  Compare Files has Ctrl+Shift+F. On macOS Cmd+T, Cmd+W and Cmd+, do what they do everywhere, and the queue has Control+Q: Cmd+Q quits.
- The queue commands (Execute Now, Suspend, Resume, Cancel, Move Up / Down...) are in Commands > Queue, too.
- After a login that failed or was cancelled the Login dialog is there again with what you typed. The session log no longer opens by itself.
- When a password is asked for again, the window says that it was not accepted, and of which user and server.
- Commands in the menus that cannot be used now - no session, no file - are gray. Hints name the keys as they are on a Mac's keyboard. A long path above a panel is
  shortened at its beginning.
- **Local files are deleted to the recycle bin** (the Trash), as in WinSCP; the question says so. Shift+Delete deletes them for good, and Preferences > Panels >
  Local turns it off. On a disk without one you are asked - nothing is deleted for good without saying so. Also what
  Synchronize deletes on this computer.
- **Deleting, moving, duplicating on the server and changing properties** show WinSCP's progress window with *Cancel*, and the window does not stop meanwhile.
  What could not be done, or was not done because you cancelled, is said and stays marked. Many files are deleted several times as fast. Closing
  FreeSCP meanwhile asks.
- Questions about existing files when moving on the server have *Yes to All* and *No to All*.
- In questions the button that Enter presses is the one of WinSCP (*Yes* or *OK*), except where something would be lost for good.
- **Marking files is as in WinSCP's Commander**: the arrow keys, Home, End and Page keys only move the focus - a frame around the row - and leave the marks
  alone. Insert marks the file and goes on, Space marks it, Shift with these keys marks what they pass. A click still marks one file, Ctrl / Cmd and Shift
  as before. Commands work on what is marked, or on the focused file when nothing is. ".." is never marked. If you want the keyboard to mark as before:
  Preferences > Panels > *Explorer-style selection: Mouse and Keyboard*. The Explorer interface marks as it did.
- In the panel that is not active the marked files are gray.
- With several files marked, F2 renames the focused one.
- The transfer settings you had are now the *Default* preset; files are transferred as before.
- *Transfer settings...* in those dialogs is for that one transfer. To keep it: *Set as Default* or *Save as Preset...* in its list.
- When transfers are resumed is set in Preferences > Transfer > Endurance, for all presets.
- Synchronizing by time always keeps the files' time, and ignores "New and updated files only", as WinSCP does.
- Transfer settings that cannot be read (damaged, or saved by a newer version) are no longer replaced by the defaults without a word.
- Dragging a large remote file to the other panel no longer waits until it has been downloaded once for nothing.
- Local folders can be dragged to other applications, not only files.
- *Copy Path to Clipboard* in the Files menu is now File Names > *Copy to Clipboard* (Ctrl+Shift+C: names) and *... (Include Paths)*
  (Ctrl+Alt+C); for the URL there is *Generate File URL*.
- Sorting by size or date begins with the largest and the newest, as in WinSCP.
- The directory tree of a panel follows the panel, lists a folder when it is opened, and takes files dropped on its folders.
- *Hot Keys Toolbar* is in Options > Toolbars now, as in WinSCP.
- With a session, *Add Path to Bookmarks* asks whether the bookmark is for this site or for all.

### Fixed
- A site is no longer said to be saved when the settings could not be written, for example because the disk is full.
- Copying a directory into itself, with both panels on this computer, went on until the path was too long. It is refused now. A link copied over itself was deleted.
- The error of a failed login said "Using username "x".Access denied" without a line between, and its first sentence twice.
- *New File* and *Create Folder* were narrow, and New File took an empty name. The first column of the queue cut "Download" off.
- *No* to the question whether to overwrite a file when renaming left "Rename failed" in the status bar.
- A session through an SSH tunnel could hang for ever when it was closed while data was still arriving.
- Custom commands over SFTP with accents or other non-English letters in them found no file when the server's shell has no language set, and their output was garbled.
- Found by a second review:
  - **Files that could be lost:**
    - macOS: two files of the server whose names are one name on a Mac's disk (`Äb`, `äb`; or two spellings of `é`), moved down together: one was deleted
      on the server and arrived nowhere. *Synchronize* with *Delete files* downloaded such a file over the local one and then deleted it.
    - Renaming a local link to the name of the file it points to replaced that file.
    - Copying and moving on this computer asks about files that came after the panel was read, and about `file.txt` when `File.txt` is copied. A directory is
      not moved or copied onto or into itself, also not through a link.
  - A file saved in another program while FreeSCP deletes or moves many files stopped the window until the end. Programs that delete the file and write a new
    one are followed.
  - A file name or a link's target from the server that looks like HTML was read as such in Properties, Move To and Duplicate. `<img src="/dev/zero">` stopped
    FreeSCP for good. Names are always shown as they are now.
  - Another server saved under the name of a site, without unlocking the passwords, kept that site's password and would have sent it there.
  - The file with the accepted host keys is replaced in one go, and readable by you only. A full disk or a crash could leave it cut off.
  - Linux: without a `~/.local/share`, files deleted to the recycle bin could end up in another folder. Without a terminal, *Open Terminal* says so, and does not leave
    its script and a converted key behind.
- Find Files: Enter started the search and stopped it at once.
- Escape in the question whether a file may be overwritten when renaming did nothing.
- The Explorer interface: Escape did not leave the address bar.
- **The place in the list**: Backspace focuses the directory you come from; after deleting, the next file is focused; a renamed or new file or folder is focused;
  and the list stays where it is instead of going to its beginning.
- A file that could not be renamed or created is told in a window with the reason, not only in the status bar.
- Escape did nothing in questions with *Yes* and *No*. It is *No* now, and so is the close button.
- Directories with thousands of files: Select All, Invert Selection, selecting by mask and every finished transfer took seconds up to minutes, in which
  the window did not react.
- FreeSCP could stop responding for ever when a menu was opened while the question about an existing file was waiting, on a connection with one-time
  codes; and opening a menu during a long transfer there stopped the window until the end of the transfer. A transfer you cancel is no longer
  reported as failed there.
- The question whether to overwrite a file said "3e+06 bytes" for sizes from a million on.
- **Files that could be lost or end up in the wrong place** (found by a review; most of it was in 0.8.1, too):
  - Names with `:` or `\` (a "/" typed in Finder is stored as ":") were cut on upload: `a:x.txt` and `b:x.txt` both became `x.txt`, one over the
    other, over the `x.txt` of the server, and moving them deleted both. Also in Synchronize and in the editors.
  - Paths of more than 248 characters: parts of a moved directory ended up in a directory called `\\?\`.
  - Two files of one name, pasted or dropped together, were mixed in one file.
  - FTP and SCP: a line break in a file name was sent as a command of its own. Such files are refused.
  - Moving a directory with a link to another directory emptied that one. What a link points to is copied, and stays.
  - Moving a link to a directory from an SFTP server deleted it without transferring anything.
  - A write-protected file on the server was deleted and made anew without a question. You are asked, as in WinSCP.
  - Files edited in another application are uploaded over their own session, whichever tab is shown. If that fails, a message says where your
    changes are, and closing FreeSCP asks.
  - A local directory that cannot be read counted as empty. Moving on this computer lost dates, permissions and links. *New File* could empty a file that
    the panel did not show yet.
- **Passwords that could be given to somebody else** (found by a review; the first two were in 0.8.1, too):
  - The connections of the transfer queue answered every question with the session's password, also a proxy that asked for one.
  - Importing a WinSCP.ini replaced host keys you had accepted. Known ones stay now, and new ones are listed.
  - The passphrase of a private key could be sent to a server as a password, and the password of a tunnel to a server that pretended to be it.
  - The question before the first connection of an imported site shows hidden characters, and includes agent forwarding and Kerberos delegation.
- SSH tunnels opened at the same time by several programs could choose the same port.
- S3 on macOS: files with names that are not plain ASCII (accents, Chinese...) could not be uploaded or downloaded in the application.
- Duplicating or moving a remote file whose name has a `*` or `?` in it gave it another name.
- Ctrl+R (Cmd+R) did not refresh the panel on macOS and some Linux desktops, and F5 did not copy on others: the key was taken twice.
- Dark theme on Linux: the outlines of check boxes, radio buttons and input fields could hardly be seen.
- The directory tree kept showing the folders of the former server after changing the tab.
- With the keyboard in the directory tree, Delete was for the file the list stood on.
- Internal editor: Unicode paragraph separators in a file became line ends when it was saved. Such a file is not opened anymore.
- SFTP: files from before 1970 were shown with dates after 2038.
- **Moving files with a file mask (or "New and updated files only") in a session with one-time codes deleted also the files that had been
  left out**, without transferring them.
- What the transfer settings leave out of a transfer or a move is shown in the queue as *Skipped* and stays selected; it was shown as
  completed.
- SCP: "Exclude hidden files" had no effect on downloads.
- A site whose second password the Keychain refused was not saved, but its first password had been changed already.
- **FTP: "New and updated files only" overwrote a local file that was newer**: the time of the local file was not read.
- FTP: a local file whose name is not ASCII was overwritten without being asked about; `:` in local names and directories became `_`.
- Pasting or dropping a local file into the directory it is in, or a directory into itself, is refused.
- Messages of the engine with a date (a server's certificate, for example) showed "Tuesday tt" instead of it.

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
