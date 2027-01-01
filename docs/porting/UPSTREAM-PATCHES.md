# Upstream source edits (guarded; Windows build unaffected)

Minimal, guarded edits to source/ for the native port. Each is `#ifdef`-guarded so the
Windows/C++Builder build is byte-identical.

- **source/putty/defs.h** — `HAVE_AES_NI` guarded by `_WIN32` AND x86: only the upstream Windows x86
  build uses hardware AES-NI; the native port (macOS arm64 + Linux x86) uses software AES. (Was
  unconditional `1` under WINSCP; the native AES-NI build garbles decryption — see the Linux section.)
- **source/core/WebDAVFileSystem.cpp**, **libs/neon/src/ne_auth.c** — under `#ifndef _WIN32`: Kerberos is for the sites that allow it, a ticket that is refused is followed by the password,
  and its tokens are not written to the session log ([ADR 13](../adr/0013-kerberos.md)).
- **source/core/S3FileSystem.cpp** — under `#ifndef _WIN32`, tags that the user may not read are marked as such (`"\x01"`) instead of "none": saving the
  page *Tags* would have replaced them.
- **source/core/CopyParam.cpp** — under `#ifndef _WIN32`, the default of *Replace invalid characters* is not to: a script downloaded `a:b.txt` as
  `a%3Ab.txt`, and uploaded `c%3Ad.txt` as `c:d.txt`. (The interface has always set it for itself.)
- **source/core/SecureShell.h** — `typedef UINT_PTR SOCKET;` wrapped in `#ifdef _WIN32`; the
  `#else` branch is `typedef int SOCKET;`, identical to PuTTY platform.h's own
  `typedef int SOCKET` so the two coexist as a legal redefinition. This keeps the header
  self-contained for the header-parse guard (which omits putty includes) while matching the
  putty backend's fd type. Avoids the engine↔putty SOCKET type clash.
- **source/putty/ssh/kex2-client.c** — under `#ifndef _WIN32`, `ssh2_gss_confirm_host_key()`: the host key that a session with GSSAPI key
  exchange learns is compared with the known one; PuTTY does not look at it ([ADR 13](../adr/0013-kerberos.md)).
- **source/putty/ssh/transport2.c** — under `#ifndef _WIN32`, the GSSAPI key exchange asks for the service of `CONF_loghost`, as
  WinSCP's change in userauth2-client.c does for the login: through a tunnel it was that of 127.0.0.1.
- **source/core/Terminal.h** — under `#ifndef _WIN32`, two inline bridges `WinscpToEventEx` /
  `WinscpToEvent` between the 3-arg `TProcessFileEvent` and 4-arg `TProcessFileEventEx`. Delphi
  permits casting between these closures; the ported `std::function` types can't convert, so
  genprops rewrites the two arity casts in Terminal.cpp to call these. Compiled out on Windows
  (the typedefs are `__closure`s there).
- **source/core/FileBuffer.h / FileBuffer.cpp** — extra `TSafeHandleStream(void *)` ctor under
  `#ifndef _WIN32`. Native callers cast OS file handles to `THandle` (which is `void*` in the
  rtlcompat layer, since it doubles as the Win threading HANDLE), so the existing `(int)` ctor
  doesn't match; the new ctor unpacks the fd via `reinterpret_cast<intptr_t>`. On Windows
  `THandle` is integer-convertible so the `(int)` ctor already serves and this is compiled out.

- **source/core/Common.h** — `IsWideChar` made `inline` (was a non-inline function body in a
  header → ODR multiple-definition once more than one TU odr-uses it under clang). `inline` is
  valid on every compiler; no behavior change.
- **source/core/Terminal.cpp** — the FTP/WebDAV/S3 branches of `TTerminal::Open()` are guarded
  `#ifdef _WIN32`; on the native build they `throw` "not supported yet" instead of instantiating
  `T{FTP,WebDAV,S3}FileSystem` (those backends are Phase 4). Keeps the engine SFTP/SCP-only so it
  links without pulling the unported filesystem classes.
- **source/core/SecureShell.cpp** — `EventSelectLoop`: under `#ifndef _WIN32` the forwarded sockets are served from a copy of their set. Serving one can close
  it, which takes it out of the set and left the iterator invalid: with libc++ the tunnel's thread then never came out of the loop, and closing the session
  waited for that thread for ever.
- **source/core/SessionInfo.cpp** — `TSessionLog::GetCmdLineLog` guards the `TManagementScript`
  (scripting, unported) password-masking under `#ifdef _WIN32`; the headless engine logs no
  command line so there is nothing to mask.
- **source/core/SftpFileSystem.cpp** — `TSFTPPacket::PeekCardinal/GetCardinal/CanGetCardinal`
  used `sizeof(unsigned long)` for the SFTP 4-byte cardinal. `unsigned long` is 8 bytes on LP64
  (macOS/Linux) vs 4 on Windows (LLP64), so reads over-consumed 4 bytes each and desynced every
  SFTP response (e.g. SSH_FXP_NAME count came out as 7 instead of 1). Hardcoded the cardinal width
  to 4 — identical to `sizeof(unsigned long)` on Windows, so no behavior change there.
- **source/core/Configuration.cpp** — `GetStorage()` resolves `stDetect` to `stIniFile` under
  `#ifndef _WIN32`. There is no Windows registry on the native port, so storage (incl. host-key
  storage, which otherwise built a registry-backed `TRegistryStorage` whose `RootKey==NULL` made
  `RootKeyToStr` call `Abort()` during host-key save) must be INI/file-backed. On Windows the
  detection is overridden by TWinConfiguration as before.
- **source/core/SessionData.h / SessionData.cpp, Terminal.h / Terminal.cpp** — under `#ifndef _WIN32`, a protocol `fsRclone` / `cfsRclone` (cloud storage,
  [ADR 16](../adr/0016-cloud-storage-through-rclone.md)): its name, no port, and `TTerminal::Open()` creates its file system through the pointer
  `FreeSCPCreateRcloneFileSystem`. Its number (100) is far from WinSCP's, which may get new ones.
- **source/putty/be_list.c** — `appname` wrapped in `#ifndef MPEXT`; WinSCP's PuttyIntf.cpp supplies
  it under MPEXT (the engine build defines MPEXT), so the PuTTY original would duplicate it at link.
  (The same guard on `get_remote_username` in **settings.c** was DROPPED with the 6.7.1 merge:
  PuttyIntf.cpp no longer defines it, so settings.c is unmodified again.)

All other reconciliation is done outside source/ (native/putty/include shims, genprops, the
rtlcompat/platform layers).

## Phase 4 — neon (libs/neon) guarded portability fixes

The WinSCP neon fork conflates "WINSCP integration" with "Windows". We build neon natively with
`-DWINSCP` (the engine/NeonIntf need the WinSCP hooks: NE_207_LIBERAL_ESCAPING, NE_DBG_WINSCP_*,
etc), so the WINSCP branches that were written for Windows must be `_WIN32`-guarded. All are
`#ifdef`-guarded so the upstream Windows build is byte-identical.

- `libs/neon/src/ne_defs.h` — under `NE_LFS` (WebDAVFileSystem.cpp defines it) `off64_t` was only typedef'd for _MSC_VER/__BORLANDC__; added `#if !defined(_WIN32) && !defined(__BORLANDC__) typedef off_t off64_t;` (off_t is 64-bit on LP64).
- `libs/neon/src/config.h` — the whole config is `#ifdef WIN32`. Added an `#else` (non-Windows)
  branch that `#include "neon_config_unix.h"` (captured autotools output, lives in `native/neon/`).
  Without this, non-Windows builds get an empty config (no NE_FMT_*, no HAVE_*).
- `libs/neon/src/ne_openssl.c` — `#include <windows.h>` (WinSCP Windows cert-store) wrapped in
  `#ifdef _WIN32`.
- `libs/neon/src/ne_socket.c` — three `#ifdef WINSCP` blocks using `ioctlsocket(fd, FIONBIO, …)`
  (Windows non-blocking-socket) changed to `#if defined(WINSCP) && defined(_WIN32)`, so unix takes
  the existing `#else` `fcntl(O_NONBLOCK)` path.

Result: all 26 portable `libs/neon/src/*.c` compile on clang/arm64; `native/neon/CMakeLists.txt`
produces `libneon.a`. (Linking into the engine + the WebDAV/S3 TUs is the next Phase 4 step; see
../history/status-log-2026.md.)

## Phase 4 — Terminal.cpp WebDAV Open() un-guarded

`source/core/Terminal.cpp` TTerminal::Open(): the WebDAV branch's `#ifdef _WIN32` guard (which
threw "WebDAV protocol is not supported on this build yet") is removed now that TWebDAVFileSystem
builds natively — it unconditionally does `new TWebDAVFileSystem(this); Open()`. The FTP and S3
branches remain guarded (those backends are not built yet). The Windows build is unaffected (it
always ran this code). Marked `// WINSCP-NATIVE-PORT`.

## Phase 4 — libs3 + Terminal.cpp S3 (guarded)

- `libs/libs3/src/request.c`: (1) the `SYSTEMTIME`/`GetSystemTime` request-date block (a WinSCP
  "PuTTY ltime" replacement) is `#ifdef _WIN32`-guarded; the `#else` uses `gmtime_r` (UTC). (2)
  `neon_read_func` return type changed `int` -> `ssize_t` to match neon's `ne_provide_body` typedef
  (C++ rejects the mismatch at `ne_set_request_body_provider`; harmless on Windows). Built as C++.
- `source/core/Terminal.cpp`: S3 branch of TTerminal::Open() un-guarded (TS3FileSystem now builds
  natively via libs3). FTP branch remains guarded.

## source/filezilla S_un.S_addr -> s_addr (FTP port)
AsyncProxySocketLayer.cpp, FtpControlSocket.cpp: `sin_addr.S_un.S_addr` -> `sin_addr.s_addr`.
Safe on Windows too — `<winsock2.h>` defines `#define s_addr S_un.S_addr`, so `.s_addr` is the
portable spelling. Needed because POSIX `struct in_addr` has no `S_un` union member.

## FTP backend (Phase 8) — guarded source edits
- source/core/Terminal.cpp: un-guarded the fsFTP branch of TTerminal::Open() (FileZilla builds now).
- (SUPERSEDED 2026-11-16 - guard removed, see "Feature round" below) source/core/FtpFileSystem.cpp: PreserveDownloadFileTime body `#ifdef _WIN32`-guarded (handle-type
  mismatch on the native CFile); DeleteFile falls back to File->FileName for trailing-slash dir paths
  (both `#ifndef _WIN32`).
- source/filezilla/AsyncProxySocketLayer.cpp, FtpControlSocket.cpp: `sin_addr.S_un.S_addr` ->
  `sin_addr.s_addr` (portable; Windows winsock #defines s_addr to S_un.S_addr).
- **source/core/Terminal.cpp** — added `FOperationProgress = NULL;` to the TTerminal constructor
  init block (UNGUARDED — correct on every platform). The member was never initialized in the ctor,
  only assigned during/after an operation (set at DoStartOperation, cleared at line ~4072). Before
  the first `StartOperationWithFile` (delete/chmod/SetProperties/remote-move/calculate-size),
  `TryStartOperationWithFile` reads `OperationProgress` (== FOperationProgress) and, if non-NULL,
  dereferences `->Operation`. With the member uninitialized this was garbage → **nondeterministic
  SIGSEGV on the first delete/chmod/etc.** (the crash a user hit "sometimes" deleting a file). Upstream
  relies on it being NULL (there's a `DebugAssert(FOperationProgress == NULL)` before the first set) but
  never initializes it in the ctor — latent bug, masked on Windows by allocator zeroing / luck. Setting
  it NULL is what upstream already expects, so Windows behavior is unchanged.
- **source/core/SessionInfo.cpp** — (1) `TSessionLog::DoAddStartupInfo` now null-checks
  `GetGlobalOptions()` before `->LogOptions()`. On the native build `GetGlobalOptions()` returns NULL
  (no command-line options parser — interface_stub.cpp), so enabling session logging
  (`Configuration->Logging`) SIGSEGV'd on connect inside DoAddStartupInfo. Null is impossible on
  Windows (real options object), so unchanged there. (2) Added `fflush` after each log-line `fwrite`
  under `#ifndef _WIN32` so a stalled/killed session still leaves a complete log on disk.
All keep the Windows build intact.

## Native platform-layer fixes (native/putty/src — not upstream source/)

- **native/putty/src/uxnet.c `ns_try_flush`** — now calls `plug_sent(s->plug, bufchain_size)` after
  the send backlog shrinks. PuTTY's `ssh_sent` (the plug `sent` callback) unthrottles the connection
  AND queues the next chunk of BPP output; without it, once the socket's send buffer backlogs (any
  real/slow network) the transfer sent its first burst and then stalled forever — "Timeout waiting
  for server to respond" at ~3%. It never reproduced on localhost because the loopback send buffer is
  huge + fast, so the socket never backlogged and `plug_sent` was never needed. Reproduced locally by
  forcing a tiny `SO_SNDBUF`. THE upload-stall bug.
- **native/rtlcompat/src/Threading.cpp `WaitForMultipleObjects`** — `INFINITE` timeout was computed as
  1 ms (so infinite waits returned spuriously after 1 ms). Now loops without a deadline when INFINITE.

## Linux x86-64 port (clang 18 + libstdc++ + GNU ld) — guarded source/ edits

Surfaced bringing up the **Linux x64** build. All keep Windows and macOS byte-identical (guarded or a
true no-op there). Most of the Linux work is in `native/` (no source edit) — see the Linux
section of ../history/status-log-2026.md. The two new `source/` touches (plus the defs.h `_WIN32` tightening above):

- **source/core/Exceptions.h** — `ExtException::FMoreMessages` now has a `= nullptr` member
  initializer (UNGUARDED — correct everywhere, same class as the `FOperationProgress` fix above).
  `AddMoreMessages`/`QueryUserException` test `FMoreMessages == NULL` before allocating/using it, and
  ExtExceptions are usually **thrown as stack temporaries** (never heap-allocated). Delphi zero-fills
  instance fields; standard C++ does not. On Linux (glibc malloc / stack) the field was garbage → the
  error-reporting path crashed (`TStrings::Assign`/`->Count` on a garbage pointer) the moment any remote
  op returned an error (e.g. creating an existing dir, or the existence-probe during rename). macOS
  happened to see zeroed memory; Windows (Borland zero-init) already gets NULL — explicit init changes
  nothing there.
- **source/core/Terminal.cpp** — the 1-arg `TTerminal::LogEvent(const UnicodeString&)` definition
  carried a stray `inline`, so the compiler emitted no out-of-line symbol and cross-TU callers (e.g.
  WebDAVFileSystem) failed to link. Dropped the `inline` **off Windows** via
  `#if defined(_WIN32)`, so Windows keeps the original token byte-for-byte. (It was first dropped on
  Linux only, on the belief that macOS ld64 keeps a weak copy — true only for unoptimized builds; the
  macOS Release build then failed to link with `TTerminal::LogEvent` undefined.)

## Added with the WinSCP 6.7.1 merge (2026-11-13)

- **source/core/Common.cpp** — `FileGetSymLinkTargetSafe()`: the body reads NTFS reparse points
  (`DeviceIoControl(FSCTL_GET_REPARSE_POINT)`). Under `#ifndef _WIN32` it returns
  `FileGetSymLinkTarget()` (a `readlink`), which has the same "does not open the target, does not
  throw" contract. The Windows body is unchanged inside `#else`.
- **source/core/RemoteFiles.cpp** — `TFileOperationProgressSink` and the
  `TSynchronizeChecklistFileOperation` member definitions (local↔local synchronization through the
  Windows shell `IFileOperation` COM API, Issue 2020) are wrapped in `#ifdef _WIN32`. The class is
  still declared in RemoteFiles.h; nothing in the port instantiates it yet. A native implementation
  (plain recursive copy/delete) is the way to expose that feature later.
- **source/core/HierarchicalStorage.cpp** — `TIniFileStorage::Flush()`: a failed *implicit* save
  (the file cannot be created or written: missing/read-only directory, full disk) is logged and
  dropped under `#ifndef _WIN32` instead of thrown. History: the destructor used to call `Flush()`
  and a throwing destructor is `std::terminate()` in standard C++, so we wrapped it. Upstream fixed
  that itself in Issue 2487 (2026-11-19: the destructor swallows, and every writer calls `Flush()`
  explicitly) - our destructor patch is gone, but the explicit `Flush()` in `TSecureShell::StoreHostKey`
  / `TTerminal::CacheCertificate` / `SetBannerData` now throws in the middle of connecting, which
  ended the connection whenever the engine's cache file was not writable ("Can't create file ...
  Authentication failed"). In the port that file is only a cache, so the session carries on as
  "connect once". Explicit saves (`Explicit` storage) still throw. Covered by `e2e-ssh.sh`
  ("unwritable INI does not abort the connection").
- **source/core/Terminal.cpp** — the `LogEvent` `inline` guard is now `#if defined(_WIN32)` (was
  `_WIN32 || __APPLE__`): macOS Release builds do not keep the weak out-of-line copy either.
- **libs/neon/src/ne_socket.c** — `ne_sock_sspi_init()` (new upstream entry point for delayed SSPI
  initialisation) calls `ne_sspi_init()` unconditionally; guarded with `#ifdef HAVE_SSPI`, returning
  0 otherwise (SSPI is Windows integrated authentication).
- **libs/libs3/src/request.c**, **source/core/FileBuffer.{h,cpp}**, **source/core/SessionInfo.cpp**,
  **source/putty/defs.h** — existing patches re-applied on top of upstream's rewritten lines
  (`TSafeHandleStream(NativeUInt)`, the new `HAVE_*` crypto switches, `static_cast<FILE *>`).
- **source/core/Common.h** — our `inline IsWideChar` fix is gone: upstream turned it into a macro.
- **source/filezilla/AsyncProxySocketLayer.cpp** — `sin_addr.S_un.S_addr` → `sin_addr.s_addr` (two
  remaining places; the others vanished with upstream's removal of proxy listen support).
- **source/core/NeonIntf.cpp** — `SetNeonTlsInit` / `ne_init_ssl_session` / `DestroyNeonSession`:
  upstream (6.7) stores the TLS-init `__closure` as its two `TMethod` words and rebuilds it with
  `MakeMethod`. A ported closure is a `std::function` and cannot be split that way (every HTTPS
  WebDAV / S3 connection trapped). Under `#ifndef _WIN32` the session keeps a heap copy of the
  callback instead.
- **source/core/HierarchicalStorage.cpp** — `EscapedBom` was a global initialised from `Bom`, a
  global of Common.cpp: link-order dependent, and with GNU ld it ran first and crashed at program
  start on Linux. Under `#ifndef _WIN32` it is a function-local static built from the literal.

## Feature round 2026-11-16

- **source/core/Configuration.cpp** — `TConfiguration::GetLocalEOLType()` returns `eolLF` under
  `#ifndef _WIN32` (was a hard-coded `eolCRLF`): local text files end lines with LF on macOS/Linux, so
  a text-mode download from a Unix server must not add a CR, and an upload to a CR/LF server must
  convert LF -> CR/LF.
- **source/core/Common.cpp** — `DoRecursiveDeleteFile` enumerates `IncludeTrailingBackslash(FileName) + L"*"`
  under `#ifndef _WIN32` instead of `FileName + L"\\*"`: the literal backslash ended up inside the
  paths of the files to delete, so Synchronize could not remove a local directory with content.
- **source/core/FtpFileSystem.cpp** — REMOVED our earlier `#ifdef _WIN32` guard in
  `TFTPFileSystem::PreserveDownloadFileTime`: the FileZilla compat `CFile` now hands over the same
  fd-packed `HANDLE` as `CreateFile`, and `SetFileTime` is implemented, so the upstream line runs
  unchanged (FTP downloads keep the file time). The file is back to upstream at that spot.

- **source/core/Common.cpp** — `DoRecursiveDeleteFile`, second guard (`#ifndef _WIN32`): an entry that
  is a symbolic link (`FileGetSymLinkTarget`) is deleted as a file. The attribute the port reports
  follows the link, so a link to a directory was entered and its target emptied.
- **source/filezilla/FtpControlSocket.cpp** — `CFtpControlSocket::Cancel` (`#ifndef _WIN32`): when a
  transfer is cancelled in `FILETRANSFER_WAITFINISH`, `m_skipReply` is set only if the final reply
  has not been received yet (`nGotTransferEndReply & 1`). Upstream sets it unconditionally; if the
  226 was already consumed, the reply to the NEXT command is skipped and the session stalls until
  the time-out. (The same race exists upstream; kept guarded so the Windows tree is unchanged.)

## 2026-11-25 - password encryption on 64-bit Unix

- **source/core/Cryptography.cpp** - `hmac_sha1_data()` / `hmac_sha1_end()` xor the HMAC pads into the
  64-byte key through an `unsigned long *`, 16 words at a time. `unsigned long` is 32 bits on Windows
  (LLP64) and 64 bits on Linux and macOS (LP64): there the loop wrote 64 bytes past the key (the
  stack protector aborted the process) and the MAC was wrong. The pointer type is now the typedef
  `hmac_pad_word` = `unsigned int` under `#ifndef _WIN32`, `unsigned long` on Windows (unchanged
  there). This code is WinSCP's AES password protection (master password, `AES256EncyptWithMAC`) and
  its file encryption (`TEncryption`); nothing in the port had called it before the master password
  was added. The result is checked against an independent PBKDF2-HMAC-SHA1 / AES-256-CTR / HMAC-SHA1
  computation in `e2e-features.sh` (section "security"), i.e. it matches what Windows produces.
  Upstream `dev` still has the `unsigned long *`.

## 2026-12-20 - FTPS trusts the system's CAs; neon on http:// sessions

- **source/core/FtpFileSystem.cpp** - `TFTPFileSystem::GetOption(OPTION_MPEXT_CERT_STORAGE)`: when no
  `CertificateStorage` is configured, `UnixSystemCertificateFile()` (`native/core/UnixCertificates.cpp`:
  `$SSL_CERT_FILE`, OpenSSL's default file, the distributions' bundles) under `#ifndef _WIN32`.
  On Windows FileZilla's OpenSSL has no CAs either, but a certificate it cannot verify is then
  checked against the Windows certificate store (`WindowsValidateCertificate`); the port had a stub
  there returning false, so every FTPS server - Let's Encrypt included - was "not known". The
  fallback is deliberately here and not in `TConfiguration::GetCertificateStorageExpanded`: neon
  reads that too (next entry). `WindowsValidateCertificate` itself is now real as well (SecTrust on
  macOS, OpenSSL's default store elsewhere), in `native/core`.
- **source/core/NeonIntf.cpp** - `SetNeonTlsInit` hands the configured `CertificateStorage` to
  neon only for an `https` session (`#ifndef _WIN32`). `ne_ssl_set_certificates_storage`
  dereferences the session's TLS context, which an http:// session (S3 on a plain port, WebDAV
  over HTTP) does not have: with any CertificateStorage set - e.g. from an imported WinSCP.ini -
  such a connection crashed. Found when the first version of the fallback above was put in
  `GetCertificateStorageExpanded`. Upstream has the same latent crash.

## Listing times and temporary credentials (2026-12-28)

All `#ifndef _WIN32`; upstream behaves the same as we did.

- **source/core/RemoteFiles.cpp / .h** — `SetListingStr` skipped the time zone of `ls --full-time`
  (upstream: "skip TZ (TODO)") and took the server's clock for local time, so SCP listings, and
  every decision by time (synchronize, "newer only"), were off by the difference between the zones.
  `ParseUtcOffset` reads the zone and the moment goes through `UnixToDateTime`, as SFTP timestamps
  do. `FModificationExact` marks such a file: the session's "time zone offset" is not added to it.
- **source/core/SessionInfo.cpp**, **S3FileSystem.cpp**, **NeonIntf.cpp** — S3 session tokens were
  written to the session log: in the session's description, when an IMDSv2 token is created, and
  in the logged request headers. They are hidden unless passwords are to be logged (`LogSensitive`).
- **source/core/SftpFileSystem.cpp** — `TSFTPPacket::FMessageCounter` is `std::atomic` (`#ifndef _WIN32`).
  Upstream accepts that two connections get the same number, but an unprotected counter can also be set
  back by a thread that was held up, and then repeats numbers within one connection.
- **source/core/Queue.cpp** — `ItemDelete` (`#ifndef _WIN32`): an item already handed to a terminal that has not
  started on it, or that the terminal is just leaving, was deleted under it / had a null `FTerminalItem`.
  It now returns false and our bridge tries again (`QueueEntry::cancelWanted`).
  Also there (`#ifndef _WIN32`): a cancelled item stops waiting for the answer to its question while another
  thread may be answering it; the question is on the waiting thread's stack (a crash, seen on Linux x86-64
  in CI). `FUserActionSection` keeps the two apart, and `ItemProcessUserAction` / `ItemPause` hold
  `FItemsSection` as long as they use the terminal, which destroys itself when its item ends.

- `source/core/HierarchicalStorage.cpp`, `TCustomIniFileStorage::DoKeyExistsInternal` (`#ifndef _WIN32`): a key that
  has only subkeys ("Sessions") was looked for with a backslash; the port's keys are made with '/'. Needed to read
  the sites of a WinSCP.ini. (Sections written on Windows are converted when the file is read: rtlcompat `IniFiles.cpp`.)

## Tunnels opened at the same time

- **source/core/Terminal.cpp**, `#ifndef _WIN32`: `OpenTunnel()` reserves the local port it chooses (`ReserveTunnelPort`) until
  `CloseTunnel()`. Upstream checks that it is free, but binds it only after the tunnel has authenticated; parallel transfers could choose the
  same one. `IsListenerFree()` sets `SO_REUSEADDR`: on Unix a port is refused for up to a minute after its last connection.
- **source/core/SessionInfo.cpp** — `TSessionLog::DoAddToSelf` returns when `CheckSize` has rotated the log and the new file could not be
  opened (no permission any more, or the path was changed in Preferences meanwhile): it wrote to a NULL file and crashed. Guarded
  with `#ifndef _WIN32`; the same is wrong on Windows.

## Remote recycle bin

All `#ifndef _WIN32`; upstream behaves the same as we did.

- **source/core/Terminal.cpp**, `RecycleFile()`: files of one name recycled within a second (the `index.html` of several directories,
  deleted by Synchronize) got the same name in the bin and replaced each other: the later ones get `-2`, `-3`. And when an overwritten file
  could not be moved to the bin and the error was skipped, the transfer overwrote it after all: now that transfer ends.
- **source/core/SftpFileSystem.cpp**, `SFTPOpenRemote()`: with "Preserve overwritten remote files", the `.filepart` of an upload to be resumed
  was itself moved to the bin and the rest written into a new file: the result lacked its beginning.
- **source/core/Terminal.cpp**, `DeleteContentsIfDirectory()`: with "Follow symbolic links to directories", deleting a link to a directory
  deleted what is in that directory. Links are now only followed by transfers.

## Internet protocol version and buffers with a tunnel

`#ifndef _WIN32`; upstream behaves the same as we did.

- **source/core/SessionData.cpp**, `CreateTunnelData()`: the tunnel's session takes `AddressFamily` and `SendBuf` from the session, as the proxy and
  the ciphers already. **source/core/SecureShell.cpp**, `StoreToConfig()`: the session that goes through the tunnel connects to 127.0.0.1 whatever the
  version is (with "IPv6" it could not).

## Timestamps before 1970 (SFTP)

- **source/core/SftpFileSystem.cpp**, `TSFTPPacket::GetFile()` (`#ifndef _WIN32`): the signed 32-bit time of SFTP version 3 is read through `long`, which
  has 64 bits here: 1960 became 2096.

## File encryption

All `#ifndef _WIN32`. Upstream behaves the same as we did; found with files of another key, mixed directories and a drop directory.

- **source/core/Cryptography.cpp**: `DecryptFileName()` throws when the result cannot be a file name (not UTF-8, a slash, control characters): that is
  how a wrong key shows, upstream makes a name of whatever comes out. `EncryptFileName()` refuses the same names. `~TEncryption()` does not throw
  while another exception is on its way.
- **source/core/Terminal.cpp**, `DecryptFileName()`: a name that cannot be decrypted (another key, or only the extension of an encrypted one) stays
  as it is; upstream the listing of the whole directory failed.
- **source/core/Terminal.cpp / .h**, new `DecryptFileList()`, called by **SftpFileSystem.cpp**, `ReadDirectory()`, instead of decrypting name by name:
  what was known about a directory is forgotten when it is read again (a new file under the name of a renamed, unencrypted one was uploaded
  unencrypted), and of several files with one decrypted name only one gets it (deleting one of them deleted another).
- **source/core/Terminal.cpp**, `GetEncryptedFileName()`, `EncryptFileName()`: the first new file in a directory that cannot be listed was "assumed
  not to be encrypted" and uploaded readable. Now only its parent directories are.

## Local paths in the FTP engine

- **source/filezilla/FtpControlSocket.cpp** — local paths (`#ifdef _WIN32` / `#else`): the overwrite question splits the local
  path at the last `/` instead of `\\`. The whole path was taken for the file's name, and a new name typed there was created in the
  working directory of the process. `:` is no longer replaced by `_` in local paths: it is allowed here (and the whole path was
  searched, directories too).

## File names and links that Windows does not have

All `#ifndef _WIN32`. Section `losses` of `e2e-features.sh`.

- **source/core/Common.cpp**, `ApiPath()`: no `\\?\` in front of long paths: it became a directory of that name.
- **source/core/ScpFileSystem.cpp**, `SCPSource()`: a name with a line break is refused before anything of it is sent (SCP does not go through `TTerminal::Source()`).
- **source/core/Terminal.cpp**, `Source()`: a name with a line break is refused for FTP and SCP. A link to a directory is copied without `cpDelete`, and
  counts as skipped in a move; one that leads back to a directory it is in is skipped. `SinkFile`: a link to a directory that is not
  followed counts as skipped when it is moved, or chosen itself (upstream deletes it). `IsValidFile()`: no NUL in names.
- **source/filezilla/FtpControlSocket.cpp**, `Send()`: refuses a command with a line break in it.
- A backslash is a part of a name (files and directories called `c\x.txt` or `..\..\x` on a server):
  - **source/core/Common.cpp**, `ValidLocalFileName()`: only `/` is refused; upstream refuses both, and such a file could not be downloaded.
  - **source/filezilla/ServerPath.cpp**, constructor and `SetPath()`: `\` becomes `/` only in a path that does not begin with `/`. In that of a Unix
    server `/a\b` was taken for `/a/b`: deleting the directory `a\b` over FTP deleted the files in `/a/b`.
  - **source/filezilla/FtpControlSocket.cpp**, `CheckOverwriteFileAndCreateTarget()`: does not make directories of the parts of a local name.

## The engine's settings are replaced, not overwritten

- **source/core/HierarchicalStorage.cpp**, `#ifndef _WIN32`: `TIniFileStorage::Flush()` writes the INI (accepted host keys, certificates) with
  `winscp_replace_file` (rtlcompat `IniFiles.cpp`): a new file with mode 0600 that takes the place of the old one when all of it is on the disk. Written
  in place, a full disk or a crash left it cut off. If the directory takes no new files, the code of WinSCP goes on as before.

## Names that are one file on a Mac

- **source/core/Terminal.cpp**, `#ifdef __APPLE__`: `TSynchronizeData::MatchLeftFile()` finds a local file also under another spelling of its name (composed or
  not, upper or lower case where the disk does not distinguish them; `winscp_local_key`, rtlcompat `LocalKey.cpp`), and calls it as the server does.

## Two local directories

- **source/core/Terminal.cpp**, under `#ifndef _WIN32`: `GetSupportedChecksumAlgs()` gives none when the terminal was never opened. Two local directories are
  compared by such a terminal, and *Checksum* called a file system that is not there.
- **source/core/Terminal.cpp**, under `#ifndef _WIN32`: `DoAllowLocalFileTransfer()` asks `WinscpLeaveOutLocalFile`, which is set only while two local directories are
  compared: links, pipes, macOS' `._` files, and names that are one for the other disk (class `LeaveOut` in enginebridge.cpp).

## FTP proxies and roles on S3

All `#ifndef _WIN32`, but the last. Sections `proxy.ftp` and `advanced.s3-role` of `e2e-features.sh`.

- **source/core/FtpFileSystem.cpp / .h**, `HandleStatus()`, `HandleReplyStatus()`: when an FTP proxy refuses its own password, the session ends and says so.
  Upstream takes every refused `PASS` for the server's: it asked for a password again and again, and what the user typed (the proxy's) went to the server.
- **source/core/S3FileSystem.cpp**, `AssumeRole()`, and **NeonIntf.cpp / .h**, `NeonHideBody`: the answer of AWS STS has the secret key and the session token of the
  role in it, and was written to the session log, on the usual level too. It is logged only if passwords are.
- **source/core/S3FileSystem.cpp / .h**, `GetUserName()`: with a role it was the temporary access key; background transfers took it as their user name, together with
  the user's own secret key, and failed with "Authentication failed".
- **libs/libs3/src/request.c**, `compose_auth_header()`, in its `__APPLE__` branch (Windows does not compile it): requests were signed for the service "s3" whatever the service was, so on
  a Mac STS refused every one of them.

## A wrong passphrase of a client certificate

- **source/core/Common.cpp**, `ParseCertificate()`, under `#ifndef _WIN32`: a wrong passphrase gives a valid padding by chance, once in 256 times, and OpenSSL calls the key
  "unsupported" then. An encrypted key that cannot be read with the passphrase that was typed is one with a wrong passphrase: it is asked for again.
