# Google Drive, OneDrive, Dropbox and others

FreeSCP reaches cloud storage through [rclone](https://rclone.org/), which comes with it. Once connected, it works like any other session.

1. Login dialog > *File protocol*: **Cloud storage (rclone)**.
2. *New…*: choose the service, fill in what it asks for, *Connect*. Many services open your browser to sign in; FreeSCP does not see your password.
3. *Login*, or *Save* it as a site.

Storages that you have set up with rclone already are in the list. They are kept in rclone's configuration (`rclone config file` says where).

## Google Drive

Google wants a *client ID* of your own; the one that rclone shares between everybody is being retired during 2026. It is free and made once: *how to get it* in the
window for the new storage shows the steps (more in
[rclone's guide](https://rclone.org/drive/#making-your-own-client-id)). Enter *Client id* and *Client secret* in FreeSCP. Google then warns that the
application is not verified: it is yours. Documents of Google (Docs, Sheets) are downloaded as Office files; they cannot be uploaded over the original.

## What is different from a server

- A transfer that was cut off begins again; what was there before is whole until the new file is complete.
- No permissions, owners, links, terminal or commands on the server.
- The speed limit of the queue counts from the next file on. Uploaded files always keep their time, if the storage has one.
- Storages of buckets (Google Cloud Storage, Azure, B2) have no empty directories: one you make is there until FreeSCP closes, or for good with a file in it.
- Two files with the same name in one directory (Google Drive allows that) are both shown, but only one of them can be reached.
- macOS 13 or later.

An rclone of your own: the small button beside *New…* > *Use Another rclone*.
