# Testing

| Suite | What | Time |
|---|---|---|
| `ctest` | runtime, formats, time, the interface's logic | seconds |
| `native/scripts/e2e-ssh.sh` | engine and application against one SSH server | 1 min |
| `native/scripts/e2e-features.sh` | every feature against real servers, the interface included | 15 min; a section 1-3 |
| `native/scripts/e2e-adversarial.sh` | broken names, sizes, interrupted transfers | 10 min |

## The servers

`native/scripts/e2e/servers.sh up <dir>` starts OpenSSH, vsftpd, Apache (WebDAV), MinIO and a Kerberos realm in Docker, with test keys and
data in `<dir>`; `down <dir>` removes them. Then:

```sh
native/scripts/e2e-features.sh native/build <dir>                 # everything
native/scripts/e2e-features.sh native/build <dir> queue sites     # these sections
```

Two runs at the same time need a different `E2E_WORK` and `WINSCP_SETTINGS_ORG`, and sections that do not use the same
server directories. Do not edit the script while it runs.

## CI

Every pull request (one that changes only documentation is not built). `main` accepts a pull request only when the checks
**Linux** and **macOS** pass; each stands for all the jobs of its workflow:

- **Linux**, x86-64 and ARM64: build, unit tests, `e2e-ssh.sh`, an AppImage; then all of `e2e-features.sh` and `e2e-adversarial.sh` in
  parallel jobs. A failed check fails the job; its summary lists the failed and the skipped ones.
- **macOS**: the universal app, unit tests for both architectures, a start of the packaged app. GitHub's Macs have no Docker,
  so the suites run on a developer's Mac before merging. What has to pass when: [AGENTS.md](../AGENTS.md#what-has-to-pass).

`native/scripts/linux-docker.sh <arm64|amd64> build|ssh|features` reproduces a Linux failure on a Mac. The other
architecture is emulated and slow.

## Writing a check

`chk "<what holds>" "<shell condition>"`. The text says the expected behaviour, so that a failure reads like a report. A new
section goes into the default list of its script and into a group in `.github/workflows/linux.yml`.

There are two ways to drive the application:

- `WINSCP_UITEST="command|argument;..."` calls the functions behind the menus (`uiCmd` in `main.cpp`). Dialogs answer by themselves, or with
  `WINSCP_DIALOG_SET` and `WINSCP_DIALOG_ACCEPT`. Quick, and right for what an operation does.
- The section `keys` presses real keys (`native/scripts/e2e/keys.cpp`, loaded into the application; its commands are described at its beginning), and the dialogs
  really open and wait. Use it for keys, focus, marks, questions, and whatever goes on while something else waits. It never presses a key that
  would open another application.
