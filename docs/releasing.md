# Releasing

Only when the maintainer asks for it. Signing needs their Developer ID certificate.

1. **Test**: everything in the second column of [What has to pass](../AGENTS.md#what-has-to-pass), on the commit that is going to be
   merged; `E2E_RUN="arch -x86_64"` with the universal build for macOS Intel.
2. **Merge.** The pull request of `next` is green in every job, its description is current, the interface has been looked
   at. In `CHANGELOG.md`, *Unreleased* becomes the version; the same number in `native/ui-qt/CMakeLists.txt`
   (`FREESCP_VERSION`). Merge into `main` (a merge commit: `next` goes on
   from it).
3. **Build**: run the workflows on `main`, download the artifact `FreeSCP-macOS-unsigned`, unpack it.
4. **Sign and notarize**: `native/scripts/release-macos.sh <version> <FreeSCP.app>`.
5. **Test the signed app**, on both architectures: `e2e-ssh.sh` with `E2E_QPA=native` and `E2E_APP`, a login with a key, a
   transfer.
6. **Draft release** with the notes and both zip files; then the annotated tag `v<version>`. The workflow of the tag attaches
   the AppImages and then waits: **approve the environment `release`** on the page of the run, and it adds their signatures (`.sig`).
   Without them Linux users cannot install the update.
7. **Check the files as a user gets them**: download, compare, `spctl`, `stapler validate`, `codesign --verify`; all six files are there. Install the
   update from the previous version on macOS and Linux.
8. **Publish** the draft, update the website (branch `gh-pages`), open the next pull request.

Versions follow [Semantic Versioning](https://semver.org/) loosely: while it is 0.x, new features raise the second number. There
should be days between two releases, unless a published version loses data or exposes secrets; that is the maintainer's
decision too.
