# 11. Updates are installed by the application, when the user asks

- Status: accepted
- Date: 2026-12-29

## Context

FreeSCP said that a newer version existed and opened the download page; everybody replaced the application by hand. WinSCP downloads,
verifies and installs its updates. An updater is also a way in: whoever can make it accept a file runs programs on every
computer that has FreeSCP.

## Decision

The notice gets a button *Install*. Nothing is downloaded or installed without it. The file must be genuine:

- **macOS**: signed with the project's Developer ID and notarized by Apple. That certificate stays on the maintainer's computer
  ([ADR 8](0008-distribution.md)).
- **Linux**: an Ed25519 signature over version, file name and SHA-256, checked with the public key in `updatesign.h`. An older genuine
  file is not accepted as a newer one.

The Linux key is a secret of the GitHub *environment* `release`: only runs of a tag `v*` can use it, each after the maintainer's approval,
in a job that builds and runs nothing. It is not a repository secret, so no pull request, from a fork or not, can reach it. A copy is
in the maintainer's keychain. Actions and tools used by the workflows are pinned to exact versions.

The new version is tried before and after it is exchanged; if it does not start, the former one is put back. The exchange is one step of the
file system and happens when FreeSCP has closed its sessions. The files of a published release are never replaced: the workflow refuses.

## Consequences

Users of 0.8.0 and older update by hand once more. A release has one more step, the approval. If the Linux key is lost, a new one means
updating by hand once; if it is stolen, the same plus a warning to all users. The weakest point is the maintainer's GitHub
account: it needs two-factor authentication. The notice is still one request a day to GitHub and can be switched off.
