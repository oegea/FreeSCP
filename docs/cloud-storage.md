# Google Drive, OneDrive, Dropbox and others

FreeSCP reaches cloud storage through [rclone](https://rclone.org/), which comes with it. Once connected, it works like any other session.

1. Login dialog > *File protocol*: **Cloud storage (rclone)**.
2. An assistant asks where your files are and lets you sign in; with many services that is in your browser, and FreeSCP does not see your password.
3. At the end it opens the storage and keeps it in the list of sites. *New…* adds another one.

Storages that you have set up with rclone already are in the list. They are kept in rclone's configuration (`rclone config file` says where).

## Google Drive

Google wants a *client ID* of your own; the one that rclone shares between everybody is being retired during 2026. It is free and made once: the
assistant shows the steps, with links to each page (more in
[rclone's guide](https://rclone.org/drive/#making-your-own-client-id)). Enter *Client id* and *Client secret* in FreeSCP. Google then warns that the
application is not verified: it is yours. Documents of Google (Docs, Sheets) are downloaded as Office files; they cannot be uploaded over the original.

**Google Photos**: Google only shows a program the photos that were uploaded with it, not the ones you have.

## What is different from a server

- A transfer that was cut off begins again; what was there before is whole until the new file is complete.
- No permissions, owners, links, terminal or commands on the server.
- The speed limit of the queue counts from the next file on. Uploaded files always keep their time, if the storage has one.
- Storages of buckets (Google Cloud Storage, Azure, B2) have no empty directories: one you make is there until FreeSCP closes, or for good with a file in it.
- Two files with the same name in one directory (Google Drive allows that) are both shown, but only one of them can be reached.
- macOS 13 or later.

An rclone of your own: the small button beside *New…* > *Use Another rclone*.
