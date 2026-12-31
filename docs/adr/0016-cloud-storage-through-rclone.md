# 16. Cloud storage through rclone, as one more protocol of the engine

- Status: accepted
- Date: 2026-12-30

## Context

People keep asking for Google Drive, OneDrive and the like. WinSCP does not have them, so [ADR 6](0006-replicate-winscp.md) says no. The
maintainer wants them all the same: one exception, for many storages at once. Writing a client for each is out of the question for one person.
[rclone](https://rclone.org/) (MIT) has about 70, is maintained, and handles the logins, limits and checksums of each.

Ways to use it: mount the storage (needs a kernel extension or FUSE); let rclone serve WebDAV or SFTP on this computer and connect to that; or
give it single commands through its remote control. The second needs the least code, but an upload that is cancelled looks to such a server
like a file that has ended: half a file takes the place of the whole one. "Done" also does not mean that the file has arrived in the cloud.

## Decision

- **A protocol of the engine** (`native/ui-qt/rclonefs.cpp`, a `TCustomFileSystem` like the one for S3). Panels, queue, questions, synchronize,
  editing and saved sites are the same as for every other session. Nothing in the interface knows about rclone but the Login dialog.
- **Every operation is a command of `rclone rcd`**, a transfer is one job. rclone reads the local file itself and reports the end when size and
  checksum of what arrived are right; only then a file that is moved is deleted. What exists is not touched before the new contents are complete.
- **One rclone process for the application**, over a Unix socket in a directory only the user can enter; no port, no password. It ends with the
  application, also when that crashes. (Several processes would overwrite each other's access tokens.)
- **rclone's own configuration** is used, not one of ours: storages set up with rclone are there, and the reverse. FreeSCP never stores a token.
  Passwords in it are only obscured by rclone, as it documents; who wants more sets a password for the configuration, which FreeSCP asks for.
- **rclone is part of the application**: the official program, in the version of `native/rclone/rclonerelease.h`, compared with its checksum when it
  is packaged and signed with the rest. No download later, nothing to install, and everybody has the version that was tested.

## Consequences

- The download grows from 44 to about 110 MB on macOS (two processors) and from 39 to about 70 MB on Linux.
- A new version of rclone (a cloud that changed, a security fix) needs a new version of FreeSCP. In between another rclone can be chosen in the
  Login dialog. Look for new versions before every release.
- Not possible, because clouds or rclone do not have it: continuing a transfer that was cut off, permissions, owners, links, commands, a time that is
  *not* preserved on upload, changing the speed limit of a file while it is transferred.
- Google wants a client ID from every user since rclone's shared one is retired (2026). One of our own would need Google's yearly paid review.
- The tests (`native/scripts/e2e-rclone.py`) use one storage of each kind that behaves differently, on this computer. No account of a real cloud
  is used in them, so what is special about one of them is tested by rclone, not by us.
- This is not a precedent: other features WinSCP does not have are still out of scope.
