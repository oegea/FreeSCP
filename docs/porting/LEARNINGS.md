# LEARNINGS — porting-class bugs & debug techniques (READ BEFORE DEBUGGING)

Hard-won lessons from porting the WinSCP engine to native macOS. Each entry is a *class* of bug
that already cost real debugging time — recognize the symptom, apply the known fix, don't
re-derive. All fixes live under `native/` (never edit `source/` except guarded portability fixes
listed in UPSTREAM-PATCHES.md).

---

## 1. `-fshort-wchar`: libc wide-char functions are POISON (literally)

The engine + rtlcompat compile with `-fshort-wchar` → `wchar_t` is **2 bytes** (Delphi UTF-16).
**libc was built with 4-byte `wchar_t`.** Any libc `wchar`/`wcs` function called on our strings
misreads memory.

- **Symptom**: garbage results from string ops that "look right" — e.g. `wcspbrk` matching past the
  end → corrupted filenames (`hello.txt` → `hello.txt01`); `swscanf` failing to parse → "Illegal
  time format"; `LastDelimiter` returning 0.
- **Fix**: route every libc wide function the engine uses through
  `native/rtlcompat/include/winscp/WcsCompat.h` (force-included via `-include` on
  `winscpcore_flags`). It provides 2-byte `winscp_*` reimplementations and `#define`s the libc
  names to them. Currently covers `wcschr/wcsrchr/wcspbrk/wcsstr/wcslen/wcscmp/wcsncmp/wcscpy/
  wcsncpy/wcsdup/swscanf`. **Add any new one here.**
- **clang actively fights you**: under `-fshort-wchar`, including `<wchar.h>` in **C** mode makes
  clang `#pragma`-POISON the `wcs*` identifiers (to stop the 4/2-byte mix). So WcsCompat.h includes
  `<stddef.h>` (not `<wchar.h>`) in C, and `#define`-redirects. A macro redirect does NOT survive a
  later `<wchar.h>` include in C (its poison pragma clobbers the macro) — this is why we did NOT
  flip the putty libs to `-fshort-wchar` (their wide-string utils `#include <wchar.h>` and call
  `wcslen`/`wcscpy`; they're off the SFTP path so 4-byte putty is fine — see ../history/status-log-2026.md).
- **Audit command**: `grep -rhoE '\b(wcs[a-z]+|swscanf|swprintf|vswscanf|wmem[a-z]+)\(' source/core/*.cpp`.

## 2. LP64 vs LLP64: `sizeof(unsigned long)`/`sizeof(long)` is 8 here, 4 on Windows

macOS is LP64 (`long`=8); Windows is LLP64 (`long`=4). Any protocol/struct code using
`sizeof(unsigned long)` for a wire field is wrong here.

- **Symptom**: protocol desync — e.g. SFTP `SSH_FXP_NAME count=7` instead of 1 (cardinals
  over-consumed 4 bytes each). Already fixed in `TSFTPPacket::{Peek,Get}Cardinal` (hardcoded 4).
- **Also**: anything packed into `HANDLE`/`void*` must go through `intptr_t` (fd-in-HANDLE pattern;
  see CreateFile/FileSeek/TSafeHandleStream).
- **Watch for more** in any newly-compiled protocol TU.

## 3. genprops `__property` codegen: field-backed props must be LVALUES

`__property T P = { read=FFld, write=FFld }` in Borland gives **direct field (lvalue) access**, so
`obj->P.member = x` mutates the field. A naive by-value getter (`return (T)FFld;`) mutates a
throwaway copy → **the assignment silently vanishes**.

- **Symptom**: a `.Default()`/setter that "runs" but the value stays zero — e.g.
  `Rights.Number = rfDefault` lost → SCP sent file mode **0000** → uploads unreadable.
- **Fix (already in genprops.py)**: for pure field-backed props (`read==write==same field`,
  non-indexed), emit a **non-const reference getter** (`T & __pg_P() { return FFld; }`) + a const
  by-value getter. This was a CLASS bug — *any* `fieldProperty.member = x` across the engine was a
  no-op before the fix.
- **Lesson**: when porting a new header, sub-member assignment through a `__property` is a red flag;
  verify the getter is an lvalue.

## 4. RTL stubs that are silently no-ops / empty

Several `native/rtlcompat` methods started as empty stubs that compiled fine but did nothing at
runtime. Each caused a downstream crash far from the cause.

- `TStrings::Assign` was `{}` → `OutputCopy->Assign(FOutput)` left the copy empty → `Strings[0]`
  out-of-bounds → crash in `basic_string::__is_long`. (Now implemented.)
- **Lesson**: a crash deep in `std::basic_string`/STL with a tiny/garbage `this` usually means an
  rtlcompat method upstream returned nothing/garbage. Grep the rtlcompat impl of the methods on the
  path for `{ }` / `(void)` stubs before lldb-spelunking.

## 5. Delphi property binds to its DECLARING class (static), C++ `__declspec` binds by scope

A `property X read GetX` in a base class always calls *that base's* `GetX`, even if a derived class
redeclares `GetX`. C++ `__declspec(property)` resolves the accessor name in the **use scope**, so a
derived method using the inherited property calls the *derived* accessor → infinite recursion.

- **Symptom**: stack overflow at a function prologue (lldb mis-reports `this=NULL`, EXC_BAD_ACCESS
  code=2 at a stack address) — e.g. `TRemoteDirectoryChangesCache::GetValue` recursing via the
  inherited `Values[]`.
- **Fix**: bind base properties to non-shadowable accessor names (`DoGetValue`/`DoSetValue` etc) so
  a derived shadow can't capture them (see `TStrings` in Classes.hpp).

## 6. `ProcessFiles` requires `TRemoteFile*` as each entry's `Object`

`TStrings` passed to `CopyToLocal`/`DeleteFiles`/`ChangeFilesProperties` must carry the
`TRemoteFile*` as `Objects[i]` (the engine does `FileList->Objects[Index]`). A bare string list →
NULL `File` → crash in `DoAllowRemoteFileTransfer`/`Resolve`. Upload (`CopyToRemote`) tolerates NULL
objects; download/ops do not. Use the live listing (`g_terminal->Files`) — see
`enginebridge::FindInListing`.

## 7. Vendored libs (neon) conflate `WINSCP` with Windows

The WinSCP forks of vendored libs gate *both* WinSCP-integration hooks AND Windows-specific code on
`#ifdef WINSCP`. You need `-DWINSCP` for the hooks the engine expects (e.g. neon's
`NE_207_LIBERAL_ESCAPING`, `NE_DBG_WINSCP_*`), but then the Windows branches (`ioctlsocket`/`FIONBIO`,
`<windows.h>`, `<io.h>`) activate on macOS and break. Fix per-branch: `#if defined(WINSCP) &&
defined(_WIN32)` so unix takes the portable `#else`. Also: a vendored lib's `src/config.h` may be
entirely `#ifdef WIN32` — give it a `#else` that includes a captured autotools config (see
`native/neon/neon_config_unix.h`, generated by an out-of-tree `./configure` then `config.status
config.h`). And disable features you don't want in that captured config (we set `/* #undef
HAVE_GSSAPI */` to avoid a Kerberos link dep). All such edits are `#ifdef`-guarded → Windows build
untouched (UPSTREAM-PATCHES.md).

## 8. genprops over-eager closure wrapping on method DEFINITIONS

The fixed-slot closure rules (ProcessFiles/CalculateFilesChecksum/InitNeonTls/...) match a function
NAME + arg slot. A method DEFINITION with an UNNAMED event-type parameter
(`void T::CalculateFilesChecksum(..., TCalculatedChecksumEvent, ...)`) looks exactly like a call
with a method-ref in that slot, so genprops wrapped the TYPE name in `MakeClosure(...)` → garbage.
Guard: skip tokens matching `T[A-Z]\w*Event$` (a Delphi event TYPE, never a callable). When adding a
new slot rule, remember declarations with NAMED params are already skipped (two tokens fail the
single-token anchor) but unnamed-type params are not.

## 9. Protocol-agnostic test paths

The remote root differs per protocol: SFTP/SCP home = `/config` (the Docker user's home), WebDAV
root = `/`. Hardcoding `/config/...` in a transfer/op test gives 403/409 on WebDAV. Use
`Terminal->CurrentDirectory` (via `UnixIncludeTrailingBackslash`) as the target — works everywhere.
Seed/verify WebDAV with curl: `curl -u u:p -X PROPFIND -H "Depth: 1" http://host/`,
`curl -u u:p -T file http://host/x`. Test server:
`docker run -d --name winscp-test-dav -p 8086:80 -e AUTH_TYPE=Basic -e USERNAME=winscp
-e PASSWORD=winscp123 bytemark/webdav`.

## 10. New protocol/library init must be called explicitly

`CoreInitialize` does library init the harness/bridge skip. WebDAV needs `NeonInitialize()`
(`ne_sock_init`) after `PuttyInitialize()` — without it `RequireNeon` throws "Neon HTTP library
initialization failed". When wiring a new backend, check what global init upstream's CoreMain does.

## 11. rtlcompat string/date methods must match Embarcadero EXACTLY (not std:: intuition)

The engine relies on precise Embarcadero RTL semantics; a "reasonable" std-style implementation
silently corrupts data far away. Confirmed cases (all caused a remote bug):
- **`UnicodeString::SubString(start, count)`**: a `start < 1` is clamped to 1 with **count
  UNCHANGED** (so `SubString(0, n)` = first n chars). std::string-style "reduce count by the
  underflow" drops a char — `S3FileSystem::ParsePath` does `SubString(0, P-1)` and the S3 bucket
  name lost its last char ("testbucket" → "testbucke" → MinIO "bucket does not exist").
- **`AnsiString::data()`** returns **NULL for an empty string** (unlike `c_str()` which returns
  `""`). S3 passes `SecurityToken.data()`; libs3 adds `x-amz-security-token` only when non-NULL — an
  empty `""` sent a bogus signed header → SigV4 "headers not signed".
- **`AnsiString::c_str() const`** returns a non-const `char*` (engine assigns it to C `char*`
  fields like `ne_uri.path`).
- **`FormatDateTime`** must interpret the Delphi picture (yyyy/mm/mmm/dd/ddd/hh/nn/ss/'lit'/am-pm),
  not return ISO — WebDAV's HTTP-date header and any formatted date depend on it.
- **`UnicodeString(wchar_t)`** must be a 1-char string, not the numeric int ctor (L'/' → "/", not
  "47"); see §1-adjacent. **Lesson**: when an engine value is subtly wrong (off by one char, empty,
  wrong format), suspect the rtlcompat primitive and check Delphi/Embarcadero docs for exact
  semantics before assuming std behavior.

---

## DEBUG TECHNIQUES THAT WORKED (use these first)

1. **Read the exception, don't lldb-spelunk.** Harness catch dumps `E.Message` + ExtException
   `MoreMessages`. The harness `OnQueryUser` now also prints `MoreMessages` (the 3rd param) — that's
   where the *real* error hides when an op "succeeds" but does nothing (the query was auto-skipped).
   Example: "Copying file failed" → MoreMessages → "scp: ...: Permission denied" / "Illegal time
   format" pinpointed the bug instantly.
2. **lldb single-frame backtrace = optimized/leaf crash.** When `bt` shows only frame 0 (often a
   libc/STL leaf on a bad pointer), don't trust it. Use a **conditional breakpoint** (`br set -f X.cpp
   -l N -c 'this==0'` then `bt`) or just add targeted `fprintf(stderr,...)` traces — far faster than
   fighting the unwinder. Build is `-O0` already; inlining still flattens frames.
3. **`fprintf` trace bisection.** Drop `fprintf(stderr,"[TAG] ...")` at method entries along the
   suspected path, narrow to the failing statement, then trace the values. Remove before commit
   (these are `source/` edits — `git checkout` the file to revert all at once).
4. **The Docker sshd is the oracle.** `docker exec winscp-test-sshd cat /config/logs/openssh/current`
   (LogLevel DEBUG2). And `stat -c '%a %U %n' <file>` reveals perms/owner — caught both the
   root-owned-seed-file false alarm (chmod) and the mode-0000 upload bug.
5. **Seed-file ownership gotcha**: files created via `docker exec ... echo > /config/x` are
   **root-owned**; the `winscp` SFTP user can't chmod/overwrite them. Test perms/writes against files
   the login user owns (upload one first). A "permission denied" may be the *test*, not the code.

## HARNESS SELF-TESTS (native/harness/main.cpp, env-gated)

- `WINSCP_SCP=1` — use SCP instead of SFTP (`fsSCPonly`).
- `WINSCP_XFER=1` — upload+download round-trip self-test.
- `WINSCP_OPS=1` — mkdir/rename/delete self-test.
- Combine, e.g. `WINSCP_SCP=1 WINSCP_XFER=1 ./native/build/harness/winscp-harness 127.0.0.1 2222 winscp winscp123`.

## GOTCHAS

- After Write, strip any stray `</content>` line: `perl -ni -e 'print unless /^<\/content>\s*$/' <file>`.
- LSP/clangd shows false errors on rtlcompat/engine headers (no flags) — trust `cmake --build`.
- CMake **de-duplicates** repeated compile flags (e.g. a second `-include`); wrap as
  `"SHELL:-include foo.h"` to keep pairs intact.
- macOS has no `timeout`; bound a hanging run with background + `sleep` + `kill -9`.
- Always `cmake --build build` + `ctest` + actually run before claiming green.

## 12. Threading the engine: single connection, not thread-safe

The engine + one `TTerminal` are NOT thread-safe and there is ONE connection. To run transfers in
the background without freezing the UI (and without crashing):
- **Serialize all engine access** behind a recursive mutex in the bridge (`g_engineMutex`,
  `ENGINE_LOCK` at every public entry — recursive because some call each other, e.g. upload ->
  remoteConnected).
- **Only the worker thread touches the engine during a transfer batch**; the GUI gates remote
  actions (connect/disconnect/remote-nav/ops) behind an atomic `gTransferRunning` so they refuse
  while a batch runs. Local browsing (std::filesystem, no engine) stays free.
- **Marshal all Qt updates from the worker to the UI thread** — the OnProgress sink runs on the
  worker, so it must `QMetaObject::invokeMethod(&window, fn, Qt::QueuedConnection)`; touching widgets
  directly from the worker crashes.
- **Capture per-batch data BY VALUE** into the detached `std::thread` (the enclosing lambda returns
  immediately); only app-lifetime objects (window, panels, the queue helpers) may be captured by ref.
- Transfers are serial on the one connection; remote browsing is blocked mid-batch. True parallelism
  needs a second connection (a separate TTerminal) — future work.

## 13. std::wstring is POISONED under -fshort-wchar (libc++ 4-byte instantiation)

libc++ ships an **explicit instantiation** of `std::basic_string<wchar_t>` built with a 4-byte
wchar_t in the dylib. Under `-fshort-wchar` (wchar_t == 2 bytes) every std::wstring method binds to
that 4-byte-ABI code and silently corrupts data — e.g. the FileZilla CString (originally
std::wstring-backed) turned a host "127.0.0.1" into "1", so FTP connected to 0.0.0.1 ("No route to
host"). This is the std::-library analogue of §1 (the libc wcs* poison) and the reason rtlcompat's
UnicodeString uses `std::u16string`, never std::wstring.
- **Rule: NEVER use std::wstring (or anything templated on `char_traits<wchar_t>`) in -fshort-wchar
  code.** Use `std::u16string` (char16_t — consistent 2-byte everywhere) and reinterpret_cast at the
  wchar_t* boundary (both 2-byte). Manual element loops (push_back/index) on std::wstring "look" fine
  but assignment/compare/find/c_str-length go through the 4-byte instantiation and break.
- Fixed across the FileZilla compat: CString, afxconv A2T/T2A pools, MultiByteToWideChar,
  CString::FormatV, the winmsg window-class map — all rebacked on std::u16string.

## 14. FTP (FileZilla) runtime: the non-obvious blockers

Porting FileZilla's async engine, the bugs that actually stalled FTP at runtime (all post-compile):
- **std::wstring is 4-byte-ABI in libc++** (see §13) — corrupted the host string ("127.0.0.1"->"1").
  Reback every 2-byte string container on std::u16string.
- **Non-blocking connect()**: POSIX returns EINPROGRESS; FileZilla checks WSAEWOULDBLOCK. Map it in
  WSAGetLastError.
- **WSAAsyncSelect emulation**: FD_READ must be level-triggered (drives FileZilla's command state
  machine, like Windows re-arming on each recv); FD_CLOSE only on a real peer EOF detected with
  recv(MSG_PEEK|MSG_DONTWAIT) (a blocking peek stalls the select thread; a plain peek races
  FileZilla's reader); dedup per (socket,event) NOT per socket (else a data socket's FD_READ is
  suppressed behind its pending FD_CONNECT); FD_ACCEPT only for real listening sockets (SO_ACCEPTCONN
  — the event mask is always 0x3f).
- **PreserveDownloadFileTime**: FileZilla hands the platform a compat-CFile FILE* where the engine's
  SetFileTime wants an fd-packed HANDLE; the mismatch faults the worker thread, so the transfer-
  complete reply never arrives and the (otherwise finished) download blocks forever. Guarded out.
- **Directory delete**: a dir's FullFileName carries a trailing slash -> UnixExtractFileName "" ->
  FileZilla RemoveDir INVALIDPARAM. Fall back to TRemoteFile->FileName.
- Debug tip: FZ_TRACE=1 (compat wrappers) prints connect/getaddrinfo/send/recv + WSAAsyncSelect/
  post/PostThreadMessage — invaluable for the worker/data-channel choreography.

## 15. The engine tolerates concurrent TTerminal connections (SFTP/WebDAV/S3), FTP does not

Parallel transfers need multiple connections. Each connection = its own TTerminal + TSessionData +
a per-connection mutex; do NOT route them through the global engine mutex (that re-serializes them).
With that, 2 concurrent SFTP downloads are byte-perfect and crash-free across repeated runs — the
PuTTY/neon/OpenSSL globals survive concurrent use for these backends. FTP (FileZilla) is the
exception: its CMainThread/control-socket state machine is effectively a singleton per process, so a
2nd concurrent instance fails (0 bytes); gate FTP to serial (parallelSupported()). Pattern: open a
pool, run N workers pulling from a shared atomic index, each worker sets its connection's own
progress sink (setProgressSinkVia) keyed to its current queue row; a coordinator thread joins them
and marshals completion to the UI thread.

## 16. Uninitialized member → nondeterministic crash: TTerminal::FOperationProgress

`TTerminal::FOperationProgress` is assigned only during an operation (set in DoStartOperation,
cleared after) and is **never initialized in the constructor**. The first `StartOperationWithFile`
(delete, chmod/SetProperties, remote move, calculate size) calls `TryStartOperationWithFile`, which
reads `OperationProgress` and, if non-NULL, dereferences `->Operation`. Uninitialized = garbage =
sometimes 0 ("works"), sometimes not (SIGSEGV) — a classic "deletes a file and sometimes the app just
closes". Upstream relies on it being NULL (there's a `DebugAssert(FOperationProgress == NULL)` before
the first set) but never sets it in the ctor; on Windows it's masked by allocator zeroing / luck.
Fix: `FOperationProgress = NULL;` in the ctor (UPSTREAM-PATCHES). **Audit class**: any engine member
read before its first explicit assignment is a latent nondeterministic crash on a non-zeroing alloc.

## 17. PuTTY socket flow-control: ns_try_flush MUST call plug_sent (the upload-stall bug)

PuTTY's socket backend has a two-way contract: the upper layer pushes data via `sk_write` (our
`ns_write` → bufchain + `ns_try_flush`), and when the OS send buffer **drains** the backend must call
`plug_sent(plug, backlog)` back up. `ssh_sent` (the SSH plug's `sent` handler) does two essential
things on drain: unthrottle the connection AND `queue_idempotent_callback(ic_out_raw)` to push the
NEXT chunk of BPP output. If the platform `ns_try_flush` omits `plug_sent`, then the moment the
socket send buffer backlogs — which happens on ANY real/slow network once you outrun the link — the
first burst goes out and nothing more is ever queued: the transfer freezes and the engine eventually
reports "Timeout waiting for server to respond" (often ~3%, the size of one socket buffer + SSH
window). **It never reproduces on localhost** because the loopback send buffer is huge and instant —
`send()` never returns EAGAIN, the socket never backlogs, so `plug_sent` is never needed. Reproduce
locally by forcing a tiny `SO_SNDBUF` on the connect fd. Fix: in `ns_try_flush`, after sending, if
the backlog shrank call `plug_sent(s->plug, bufchain_size(&s->output))`. **Audit class**: any
hand-written PuTTY platform vtable (network, also the handle/pipe backends) must honor every callback
the upper layers expect on state change, not just the happy-path data move — the bugs only surface
under backpressure/latency that localhost never produces.

## 18. Diagnostics that survive a hard failure

Two failure modes here (a SIGSEGV that closes the app, a transfer that hangs then times out) were
undebuggable from the UI. What cracked them: (a) a file logger that **fflushes every line** (stdio is
block-buffered; on kill -9 or a crash the buffer is lost — the header appeared but the smoking-gun
lines didn't until per-line flush); (b) a **SIGSEGV/SIGABRT/SIGBUS handler** that `backtrace()`s to
that log before re-raising — the backtrace named `TryStartOperationWithFile` and `ns_try_flush`
directly. The engine's own session log (`Configuration->Logging`, LogProtocol=2) is the protocol-level
truth but is heavy (100k+ lines/transfer) and crashed on native until `GetGlobalOptions()` was
null-guarded (it's NULL with no CLI parser) — keep it opt-in (WINSCP_SESSIONLOG=1).

## 19. The 6.7.1 sync + bug-hunt (2026-11-13): what bit, and how it was found

All found by running things end to end, not by reading code. The test matrix that caught them is at
the end of this section — re-run it after any engine/RTL change.

**a. PuTTY expects STATIC error strings.** `ssh.c` does `sk_addr_free(addr); return dupstr(err);`
where `err = sk_addr_error(addr)`. On Windows those are string literals. `uxnet.c` returned a heap
string owned by the freed SockAddr → the "unreadable text" error on connect whenever the host name
did not resolve. Rule: every `const char *` error leaving `uxnet.c` has static lifetime, and uses the
same texts as `windows/network.c` so `SecureShell.cpp`'s translation table fires
(`Host "x" does not exist.`, `Connection to "x" refused.`).

**b. `SO_ERROR` is read-once.** The Winsock emulation fetched it in `WSAEnumNetworkEvents`, then
`select_result` fetched it again, got 0 and treated a refused connection as connected → 15 s
"Timeout waiting for server". The connect is now synchronous with the session timeout and walks all
resolved addresses inside `sk_new` (exactly what WinSCP's MPEXT Windows backend does), so IPv6→IPv4
fallback works too.

**c. libc++ + `-fshort-wchar`.** Newer libc++ (Xcode 26) sends `std::find`/`char_traits` work on
any 2-byte element to `__builtin_wmemchr`/`wcslen`/`wmemcmp` → libc's 4-byte versions.
`std::u16string::find(ch)` silently found nothing: `LastDelimiter` = 0, `ExtractFilePath` = "".
`winscp/ShortWchar.h` (force-included with `-fshort-wchar`, PUBLIC on rtlcompat) replaces the
builtins with width-correct constexpr loops via function-like macros. If a toolchain update breaks
string search again, look there first. `std::wstring` members exported from the libc++ dylib
(`append`, `operator+`) stay unusable — see §13.

**d. `assert()` tests vanish in Release.** The rtlcompat tests "passed" for months without running a
single check (`-DNDEBUG`). They now `#undef NDEBUG`.

**e. VCL zero-fills objects; C++ does not.** `TObject.NewInstance` hands out zeroed memory and the
engine's constructors rely on it (`TSessionData::FUnsafeSettings`, added in 6.7, is only ever
assigned). §16 was one instance; the general fix is `TObject::operator new` = `calloc` in
`winscp/Object.h`. Symptom to remember: works on the first object, crashes on the second (reused
heap), at a random-looking write.

**f. Destructors that throw.** C++Builder destructors may throw; standard ones are `noexcept` →
`std::terminate`. `TIniFileStorage::~TIniFileStorage` → `Flush()` was the live case (INI not
writable). When the app dies with "terminating due to uncaught exception" and the trace shows
`__clang_call_terminate` under a `~T...()`, this is it.

**g. `UTF8String` must transcode.** `UnicodeString(UTF8String)` was widening bytes and
`UTF8String(const wchar_t *)` narrowing them. Everything the engine routes through `UTF8String`
was wrong for non-ASCII: FTP commands (uploads of "ñ"/CJK names failed), S3/WebDAV names,
certificate fields, and — via `EncryptPassword`/`DecryptPassword` — non-ASCII passwords.
AnsiString/RawByteString keep byte-for-byte widening on purpose (lossless Raw→Unicode→Raw).

**h. `TRemoteFile::FullFileName` of a directory ends in "/".** Pass it to `CopyToLocal` as-is and
`UnixExtractFileName()` is empty: the folder's contents land directly in the target directory. The
bridge strips it (`UnixExcludeTrailingBackslash`).

**i. Statics and exit.** Sessions held in a namespace-scope container were destroyed by static
destructors after the engine's own statics → "mutex lock failed" abort on quit. Tear the engine
down explicitly (`engine::shutdown`) before leaving `main`.

**j. Resource ids must be upstream's.** A private enum in the FileZilla shim made every FTP status
line `str#NN`. `LoadStr` text comes from `ResStrings.cpp`, generated from `source/resource`.

**l. Win32 thread/message semantics FileZilla depends on.** `GetMessage` must return 0 for
`WM_QUIT` (it ends `CMainThread::Run`), the handle from `CreateThread` must be waitable
(`CFileZillaApi::Destroy` waits for the thread before its objects are freed) and may be closed by
the thread itself, and messages are per thread (`PostThreadMessage(id)`, windows belong to their
creating thread). The shim had none of the three: the FTP worker outlived every closed session and
occasionally touched freed memory. A 10 s pause when closing an FTP session = that wait timing out,
i.e. the worker did not get its quit message.

**k. The engine's INI location.** By default it is `<executable>.ini` when the program directory is
writable — inside the `.app` bundle. The bridge now sets it explicitly
(`~/.config/winscp-qt.ini`, migrating an older in-bundle file).

### Test servers (Docker, data on the host)

The Docker VM disk can fill up (then uploads/mkdir fail with honest "disk full"-type errors — check
`docker exec <c> df -h` before suspecting the engine). Bind-mount the data dirs:

```sh
D=/some/scratch/dir; mkdir -p $D/{sshhome,ftphome,davdata,s3data/testbucket}; chmod -R 777 $D/davdata $D/ftphome
docker run -d --name freescp-e2e-sshd -e PASSWORD_ACCESS=true -e USER_NAME=winscp -e USER_PASSWORD=winscp123 \
  -e PUID=$(id -u) -e PGID=$(id -g) -p 2223:2222 -v $D/sshhome:/config linuxserver/openssh-server
docker run -d --name freescp-e2e-ftp -e 'USERS=winscp|winscp123|/home/winscp' -e ADDRESS=127.0.0.1 \
  -p 21:21 -p 21000-21010:21000-21010 -v $D/ftphome:/home/winscp delfer/alpine-ftp-server
docker run -d --name freescp-e2e-dav -e AUTH_TYPE=Basic -e USERNAME=winscp -e PASSWORD=winscp123 \
  -p 8087:80 -v $D/davdata:/var/lib/dav bytemark/webdav
docker run -d --name freescp-e2e-s3 -e MINIO_ROOT_USER=minioadmin -e MINIO_ROOT_PASSWORD=minioadmin123 \
  -p 9101:9000 -v $D/s3data:/data minio/minio server /data
```

### Harness hooks (native/harness/main.cpp)

`WINSCP_SCP|FTP|DAV|DAVS|S3=1` protocol · `WINSCP_XFER=1` upload+download round trip ·
`WINSCP_XFER_FILE=<file or directory>` what to round-trip (lands in `/tmp/dl/`) · `WINSCP_OPS=1`
mkdir/rename/delete · `WINSCP_CD=/dir` change directory first (S3: `/testbucket`) ·
`WINSCP_UTF8=1` force UTF-8 names (SCP against a non-UTF-8 server locale) · `WINSCP_PAUSE=<s>` idle
then re-list (restart the server meanwhile) · `WINSCP_INI=<path>` INI location (use an unwritable
one to test save failures).

### The matrix to re-run

1. `ctest` (asserts are live now).
2. Per protocol (SFTP, SCP, FTP, WebDAV, S3): connect+list; `WINSCP_XFER=1 WINSCP_OPS=1`; a 40 MB
   random file with a name like `big ñ file 测试.bin` and `cmp` the download; a directory tree with
   nested/empty/space/non-ASCII entries and `diff -r`.
3. Failures: unknown host, closed port, black-holed IP (10.255.255.1), wrong password, a non-SSH
   port, unwritable INI, server restart during `WINSCP_PAUSE` — each must end in a readable message
   and a normal exit code, never a signal.
4. GUI offscreen: `QT_QPA_PLATFORM=offscreen WINSCP_NO_AUTOLOGIN=1 WINSCP_SHOT=out.png
   WINSCP_AUTOCONNECT=host:port:user:pass:sftp WINSCP_AUTOXFER=a.txt,dir,big.bin winscp-qt` → exit
   code 0, files in `/tmp/dlq`, and look at the PNG. Three or more items exercise the parallel
   connections.

## 20. The feature round (2026-11-16): Win32 semantics the engine silently depends on

Adding UI for features the engine "already supports" (tunnel, proxy, transfer settings, synchronize)
is mostly a test of the platform layer: each feature leaned on a Win32 behaviour that had been
stubbed because nothing exercised it. The pattern to remember — **a stub that returns success is
invisible until a feature needs the value** — and the concrete cases:

**a. Widths.** `DWORD` is 8 bytes here. Anything the engine stores in a narrower type or
reinterprets breaks quietly: `GetCurrentThreadId()` compared against an `unsigned int` copy (the
tunnel thought every callback came from another thread), `FILETIME` read as `__int64`, `FIONREAD`
writing an `int` into a `DWORD`. When something "never matches" or "is never zero", check the width.

**b. Return values are API.** `ResumeThread` returns the previous suspend count and
`TSimpleThread::Start` tests `== 1`; `FindFirst("dir\\*")` on Windows always succeeds because of
`.` and `..`; `GetLastError()` after `SetLastError(WSAEWOULDBLOCK)` is how FileZilla's layers talk
to each other. Emulate the documented result, not "0 = fine".

**c. Edge, not level.** `WSAEventSelect` reports `FD_READ` once until you read and `FD_WRITE` once
until a send blocks. Level-triggered emulation "worked" and burned a core. The socket owner now
re-arms explicitly (`winscp_socket_rearm`).

**d. Time is three separate things.** (1) the zone as a `TIME_ZONE_INFORMATION` with *relative*
transition rules — derived from the tz database by locating this year's offset changes; (2) file
times through `GetFileTime`/`SetFileTime`/find data; (3) Delphi `TDateTime` arithmetic, where
rounding matters twice: decode after rounding to the millisecond (else midnight becomes 24:00 of the
previous day) and `Variant` -> integer rounds to nearest. `test_wintime` pins all three, including
southern-hemisphere and no-DST zones.

**e. `GetTickCount` must not start near zero.** The speed limiter treats second 0 as "no budget
set yet". Use the monotonic clock's own epoch.

**f. macOS cannot answer `SO_ACCEPTCONN`.** Track listening sockets where `listen()` is called.

**g. Report what the engine reports.** Non-fatal command errors arrive through
`OnShowExtendedException`, not as C++ exceptions; without a handler an unreadable directory is an
empty directory and a refused rename is a success.

**h. PuTTY's HTTP proxy negotiator needs one byte after the 407 header block** before it treats the
headers as complete (real proxies send an error page). A body-less keep-alive 407 stalls it — keep
that in mind when writing test doubles (`native/scripts/e2e/proxy.py`).

**i. Test artifacts that looked like engine bugs:** a file created through a Docker bind mount can
be stat'ed with a stale size for a moment (create fixtures with `docker exec` when the server must
see an exact size); `localhost` targets bypass proxies by design; zsh does not word-split `$VAR`
(drive tests from bash scripts).

### Test tooling added
- `freescp-bridge-cli key=value... -- "cmd|arg|..."` — the bridge API from the command line (connect
  options, prompts with scripted answers, transfer settings, find, sizes, sync). Exit 0/1/2.
- `WINSCP_UITEST="cmd;cmd"` — scripted GUI: `nav|left|/dir`, `select|right|*.txt`, `xfer|left`,
  `waitidle`, `print|left`, `find|right|mask`, `dirsizes|left`, `comparedirs|time|size`,
  `comparefiles|left`, `setxfer|k=v`, `login`, `loginpreset`, `shot|file.png`.
  `WINSCP_DIALOG_SHOTS=<dir>` renders every dialog that opens to `<dir>/<name>.png` and closes it;
  `WINSCP_PROMPT_ANSWERS=a|b` answers authentication prompts; `WINSCP_AUTOCONNECT_SITE=<name>`
  connects with a saved site. No dialog ever blocks a scripted run.
- `native/scripts/e2e/servers.sh up|down <dir>` + `native/scripts/e2e-features.sh <build> <dir> [sections]`.


### Added by the 0.3.0 bug hunt

**j. HANDLE is two things.** A Win32 `HANDLE` names files and wait objects alike and `CloseHandle`
closes either. Here a file handle is an fd and a wait object an id - they must never share numbers,
and `CloseHandle` must really close the fd (it did not: a descriptor leaked per transferred file).

**k. `-fshort-wchar` is a promise about libc that we do not keep.** LLVM 20+ recognizes
`while (*p) ++p` over `wchar_t` and emits `wcslen`; it did so inside our own `winscp_wcslen`.
`-fno-builtin-wcslen` goes with `-fshort-wchar`. Check `nm -u` for `_wcslen` after toolchain updates.

**l. Timers are part of the protocol logic.** FileZilla's time-out, keep-alive and speed-limit
refresh hang off `WM_TIMER`, which Windows delivers only when the queue is otherwise empty. Stubbed
timers hid three bugs (no time-outs at all, a `RAND_MAX` overflow, a cancel race); un-prioritized
timers created a fourth (time-out checked before "transfer ended" was processed).

**m. Sanitizers find what tests cannot.** One ASan build + the existing suites found (k) in minutes.
`cmake -B build-asan -DCMAKE_BUILD_TYPE=RelWithDebInfo -DCMAKE_C_FLAGS="-fsanitize=address
-fno-omit-frame-pointer" -DCMAKE_CXX_FLAGS=<same> -DCMAKE_EXE_LINKER_FLAGS=-fsanitize=address`, then
`ASAN_OPTIONS=detect_leaks=0:log_path=/tmp/asan/log` and run `e2e-features.sh build-asan <data>`.

**n. Ask someone who did not write it.** The independent review found the `CloseHandle` and symlink
defects by reading; neither had a failing test. Give the reviewer the diff, not the conclusions.

**o. select() on a socket that is not connected yet differs by kernel.** Linux: writable + readable
(POLLOUT|POLLHUP). BSD/macOS: nothing. Any Windows-event emulation must not watch a socket before
`connect()`/`listen()`; FTP's passive data socket is created one round trip before it connects.
Everything FTP passed on macOS and failed on Linux - run the protocol suites on both.

## 21. The UI fidelity round (2026-11-25): what the new tests turned up

**a. An upstream fix can undo a port-side guarantee.** Issue 2487 replaced our "destructor must not
throw" patch with explicit `Flush()` calls at every writer - and the one in `StoreHostKey` now threw
in the middle of connecting when the cache file was not writable. Nothing failed to compile or
merge; `e2e-ssh.sh` ("unwritable INI does not abort the connection") caught it. After every upstream
merge run `e2e-ssh.sh` as well as the feature suite - they cover different failure paths.

**b. `TRemoteFile::FullFileName` of a directory ends in "/" - again.** §19h was the download; this
time `DeleteFile`: S3 appends its own "/" to a folder key, sent `dir//`, and no folder could be
deleted from the panel (in 0.3.2 too). Every bridge call that hands a listing entry to the engine
uses `UnixExcludeTrailingBackslash(rf->FullFileName)`.

**c. Protocols differ exactly where the dialogs look the same.** One Properties dialog, five
back ends: SFTP-3 carries owner/group as ids only (a name the session cannot translate went out as
id 0 - as root that is a chown to root), SCP runs shell commands (`chmod -R 644` locks itself out of
the directory before "add X" is applied), FTP has chmod and nothing else, WebDAV and S3 have none of
it, S3 cannot move a folder. Test every operation on every protocol, and assert the *refusal text*
where it is not available - "the server does not support ..." instead of whatever the engine says.

**d. A bind mount from a Mac is not a Unix file system.** `chown` to anyone succeeds and does
nothing, setuid is dropped silently. Owner / group / special-bit tests run in the server's own
`/tmp`, not in the mounted home.

**e. Drive the real dialog.** `WINSCP_DIALOG_SET="<dialog>.<field>=<value>;..."` fills the fields
and `WINSCP_DIALOG_ACCEPT` clicks the dialog's own OK button, so its validation runs; a refused
dialog is then cancelled instead of hanging the run. (Before, a scripted "accept" bypassed the
checks.) In a scripted command `;` separates steps and `|` arguments: write a mask list with `,`
and an exclude mask with `^`.

**f. Root hides failures.** The first Linux-in-Docker run "failed" the unwritable-INI check because
root can create any directory. The container runs builds and tests as an ordinary user.

**g. Standard icons are not standard.** `QStyle::standardIcon` and the icon theme differ per desktop
and some themes have none: the toolbars use icons drawn in code (`icons.cpp`), with the platform's
file-type icons only where they exist. A test renders every icon and fails on a blank one.

**h. `QTextDocument::toPlainText()` is not the text.** It turns no-break spaces into spaces (and
paragraph separators into newlines); `QIODevice::Text` does nothing on Unix; `QString::fromUtf8` maps
every invalid byte to U+FFFD. An editor built on those three rewrote any file that was not UTF-8 +
LF. Use `toRawText()`, detect encoding / BOM / line endings from the bytes (`editorlogic.h`) and
assert "open + save = the same bytes" for every kind of file.

**i. An error that is reported instead of thrown is easy to read as "empty".** The engine does not
throw when a directory cannot be listed inside `SynchronizeCollect` - it calls the error event and
carries on with no files. Unhandled, the comparison said "everything here is extra". Every bridge
call that walks directories checks the captured error before trusting an empty result (§19 had the
same for the panel listing).

**j. `spSubDirs` off is not "no recursion".** Synchronize recurses unless `spNoRecurse` is set *and*
`spSubDirs` is clear.

**k. Two test runs at once need two of everything.** `E2E_WORK` (work directory) and
`WINSCP_SETTINGS_ORG` (settings store) let a second run go beside a long one; the remote test
directories are still shared, so only sections with their own directories can overlap.

**l. Windows is LLP64, we are LP64 - and `wint_t` is not a character.** Two bugs that had been in
the port from the start, in code nothing had called until the master password did:
`((unsigned long *)key)[i] ^= pad` for 16 words (64 bytes on Windows, 128 here: a smashed stack and
a wrong HMAC), and `Digits.Pos(towupper(c))`, where `towupper` returns a 16-bit `wint_t` on Windows
(-> a one-character string) and an `int` here (-> `UnicodeString(int)`, the number as text), so
`HexToBytes()` never decoded anything. When wiring up engine code for the first time, look for
`long` used as "32 bits" and for `wint_t` results used as characters - and prove crypto against an
independent implementation, not against itself (a wrong HMAC still round-trips).

**m. The review found what 400 green checks had not.** Sixteen defects by reading, most of them
"state that outlives the action": the session's current listing (every panel operation resolves a
name in it - anything else that lists a directory must give it back), the active tab (a window that
belongs to a session must remember which one: `engine::activeSessionId()`), a form filled without
the secrets it could not decrypt. Tests exercised each feature alone; the bugs were in pairs.
After a feature round: an independent review, then a regression check per finding.

**n. "Yes" is not always progress.** The bridge answers recoverable error queries with Yes. If the
recovery fails the engine asks again - the answer must change (`RecoverWithYes`), or one read-only
file hangs the application.

## 22. Group column and ssh-agent (2026-12-10): test-environment traps

**a. A bind mount from macOS shows every file as owned by whoever looks.** Docker Desktop's file
sharing reports the accessing user as owner and group: `chgrp` in the container "works" (root sees
root) and the SFTP user still sees its own group. A test that needs real ownership uses the
container's own file system (`/opt/e2e-grp`, created by `servers.sh`).

**b. OpenSSH 9.8+ punishes failed logins.** After a few, sshd drops the source's connections for a
while (`PerSourcePenalties`; "penalty: failed authentication" in its log). On our side that is
"Server unexpectedly closed network connection" on logins that are perfectly valid - and it looks
exactly like an engine bug that appears "after test N". Check the server's log first. The test
servers run with `PerSourcePenalties no`.

**c. The developer's ssh-agent is part of the environment.** With `TryAgent` on (the default, as in
WinSCP) and a working agent client, every login offers the agent's keys first. The suites
`unset SSH_AUTH_SOCK`; a test that wants an agent starts its own on a private socket.

**d. `agent_query()` may answer on the spot.** Its contract (see `ssh2_userauth_agent_query`) is
"return a pending query and call back, or return NULL with the reply". The second form needs no
event-loop integration, which this port does not have for anything but sockets (`uxhandlewait.c`).

**e. The default window size is a test input.** Under the offscreen platform `restoreGeometry`
shrinks a saved 1280 px window (the offscreen screen is 800 px); a check about the default layout
must start from deleted settings.

**f. Widths in pixels are per platform.** "10 Dec 2026 10:53:24" (Linux) needs more room than
"10/12/2026 10:53:24" (macOS) - a column that fits on the Mac is cut on Linux. Measure text with
the font; and look at a Linux screenshot with remote data, not only local panels.

## 23. Open Terminal and key export (2026-12-18)

**a. Writing a key needs PuTTY's PRNG.** `ppk_save_f` and `export_ssh2` (encrypted output: salt,
check bytes) call `random_read`, which crashes (`prng_read` on a NULL pool) unless something holds a
`random_ref()`. The app holds one once the engine is initialised (`PuttyInitialize`), but a tool or
a code path that runs before that does not. `uxkeyexport.c` takes its own `random_ref()` /
`random_unref()` around the write.

**b. Terminal.app: open a `.command` file instead of scripting it.** `tell application "Terminal"
to do script` on a Terminal that is not running opens its default window *and* the script's. `open
-a Terminal x.command` runs the file in one new window (to be confirmed on screen with Terminal not
running) and needs no AppleScript quoting. The file is
an ordinary bash script: it can delete itself (`rm -f "$0"`) and clean up with a `trap`.

**c. A command line built from a site is a command line built from someone else's input.** Sites
are imported and shared. For ssh: a user name `-oProxyCommand=...` is an option (end the options
with `--` and refuse names starting with `-`); a ProxyCommand goes to `sh -c`, so everything in it
is quoted a second time. ssh expands `%h`-style tokens in `-i` paths but checks the file exists
*before* expanding, so `%%` does not work either: a path with `%` has to be given as a link. `tests/logic_test.cpp` checks the result by letting bash split the command.

## 24. Host keys, the Connecting window and reconnecting (2026-12-19)

**a. `retrieve_host_key` has the MPEXT return convention, and the cache is the configuration's.**
`TSecureShell::RetrieveHostKey` sets `PuttyStorage` (the `[SshHostKeys]` section of the engine's
storage) and expects `retrieve_host_key` to return 0 when the key is found, 1 when there is none.
Our `uxstore.c` kept keys in memory with the opposite return, so every key was "unknown" - and the
bridge, which asked only when the answers included `qaNo` (the changed-key case), accepted unknown
keys without a word. The cache is now `native/core/UnixHostKeys.cpp`, on `PuttyStorage`, with
PuTTY's value names (`<type>@<port>:<escaped host>`) - the same INI lines WinSCP writes.

**b. Only the primary connection may ask.** A parallel transfer connection or a reconnect asking
"unknown server" from a worker thread is either a dialog the user cannot place or a silent
accept. WinSCP pins them instead: `TTerminal::FillSessionDataForCode` gives the fingerprints the
session verified (also after "Connect Once"), and `SessionData->HostKey` (with
`OverrideCachedHostKey`, the default) makes any other key a hard "does not match" error.

**c. `ProcessGUI` is where the engine lets the interface live.** `TSecureShell::EventSelectLoop`
and the FTP wait call `::ProcessGUI()`; serving Qt events there keeps the window painted and lets a
Cancel button work during a connect (cancel = `FatalAbort()` from the pump, as WinSCP's
`TTerminalThread::CheckCancel` does). The price is reentrancy: a click handler that calls the
engine from inside the pump would run on top of a half-finished engine call. The bridge logs
`REENTRANT engine call during the GUI pump` and the UI defers such work (`afterEngine`); during a
connect the pump excludes user input except for the Connecting window, which is modal.

**d. Timed queries need a user or a clock.** `DoQueryReopen` (transfer broke: Reconnect after
`SessionReopenAuto`) and `TimeoutPrompt` ("Host is not communicating", with a `TimerEvent` that
answers when data arrives) carry `Params->Timeout` / `TimeoutAnswer`. On a worker thread there is
nobody to show them to: the bridge waits the timeout itself, polling the timer event, and gives up
reconnecting after `SessionReopenTimeout` - otherwise a dead server means a transfer that retries
forever (or, before this, an answer of "all buttons at once" that the engine read as Abort).

**e. Listing errors do not reopen by themselves.** The engine's own reconnect loop covers
transfers and file operations with `folRetryOnFatal` only; a session that breaks while idle is
WinSCP's GUI: `TTerminal::Idle()` from the application's idle handler (keepalives, and finding the
connection gone), then an error with "Reconnect" pressed after `SessionReopenAutoIdle`. The app
runs `engine::idle()` from a 1 s timer with a `try_lock` on the engine, so a transfer holding it
simply skips the upkeep.

## 25. Silent defaults, round two (2026-12-20)

A hunt for the class of 0.6.0's host-key bug (a stub or a default that says "yes" and so hides a
missing decision). Each one was reproduced before it was fixed; each has a regression check.

**a. A stub of a security check is a decision.** `WindowsValidateCertificate` returned false
("n/a on macOS - OpenSSL verifies"). But on Windows it is what makes a Let's Encrypt certificate
trusted for FTPS: FileZilla's OpenSSL has no CA file of its own. Result: every FTPS server asked
"certificate not known", which trains people to press Yes. The test servers use self-signed
certificates, where the question is right, so the suite could not see it: a negative test needs a
positive twin (a CA the test trusts: `freescp-e2e-ftpsca`, `SSL_CERT_FILE`).

**b. A shared accessor is shared.** The first fix made
`TConfiguration::GetCertificateStorageExpanded` fall back to the system bundle - and every S3 /
WebDAV connection over plain HTTP crashed, because neon reads the same value and
`ne_ssl_set_certificates_storage` assumes a TLS session. Change behaviour at the caller that needs
it, not in a getter others use; and run the whole suite, not only the section you changed (the
crash showed up in "panels").

**c. "Answer Yes when nobody is asked" must ask "is somebody there?".** `OnQueryUser` answered Yes
to every confirmation off the connect path. Transfers are fine (they run with `cpNoConfirmation`
after the interface asked), but rename / Move To / Duplicate onto an existing name are engine
questions on the user's thread: "Directory 'x' already exists. Overwrite? All files in the target
directory will be deleted!" was answered Yes - a whole directory gone after F2. Rule now: a
question on the thread that installed the query callback goes to the user; only background threads
get the automatic answer (logged as such). A declined question leaves no error behind
(`g_userDeclined`), so the operation must not be reported as done.

**d. POSIX `rename(2)` replaces; Windows `MoveFile` refuses.** The local panel's rename used
`std::filesystem::rename` and silently replaced an existing file. Any local operation translated
from Win32 must check the target first (`localCopyOrMove` already did).

**e. `/tmp` is shared.** The diagnostics log was a fixed name in `/tmp`, 0644, opened with
`fopen("a")`: another local user could read user and host names, pre-create the file, or plant a
link that the app then appended to. Logs now live in `~/Library/Logs/FreeSCP` /
`$XDG_STATE_HOME/freescp` (0700), files 0600, `O_NOFOLLOW`, rotated at 10 MB; `FREESCP_LOG_DIR`
for tests. Same lesson as the editor's temporary copies in §21m - look for every other fixed path.

**f. Qt's settings file takes the umask.** On Linux `QSettings` writes `~/.config/<org>/<app>.conf`
0644 - with the saved sites' passwords in it when no master password is set. Created 0600 (directory
0700) before the first write; Qt keeps an existing file's permissions. macOS's preferences are 0600
already.

**g. A build that failed is not a build that passed.** `linux-docker.sh build` piped the build
into `tail -25 && ctest`: the pipe's status is tail's, so a compile error (a missing
`<openssl/x509v3.h>` on the Linux-only branch) still ran ctest - green, on the previous day's
binaries - and the feature suite then "tested" those. Now `pipefail`, and the error lines are kept.
After a Linux run, check the binary's date (or a new string in it) before reading the results.
Platform branches (`#ifdef __APPLE__` / `#else`) are only compiled where they apply: build both.

**h. Run every suite for a release - and in an order that leaves the servers intact.**
`e2e-adversarial.sh` was not run for 0.6.0; six of its checks had been failing since the automatic
reconnect, unnoticed. It also restarts the SSH container, which kills the second sshd (root, port
2225) that `servers.sh` starts in it: run `e2e-features.sh` first, or `servers.sh up` again after
the adversarial suite ("as root ... Server unexpectedly closed network connection" = this).

**i. When a dialog's time runs out, WinSCP answers with `TimeoutResponse`, not with the button.**
The button that counts down (`TimeoutAnswer`) and the answer given when it reaches zero
(`TimeoutResponse`) differ for "Host is not communicating" (Abort vs No). Read upstream's
`ConsoleRunner.cpp` / `WinInterface.cpp` for what a question returns, not only its button list.

**j. Tests and the user's keychain.** `security create-keychain` silently adds the new keychain to
the user's search list - put the list back right away and address the test keychain by file
(`kSecMatchSearchList` / `kSecUseKeychain`). And make scripted runs refuse the default keychain
unless told otherwise: a test that writes to the login keychain leaves items behind on the
developer's Mac, under the developer's account. Never read an item's *password* from the test with
`security find-generic-password -w`: the item's access list names only the app that created it, so
macOS asks the person at the Mac for the keychain's password - a dialog in the middle of a test run,
about a keychain they do not know. Read the passwords through the app; `security` without `-w`
(existence, attributes) asks nothing.

**k. C functions that return their own memory are per thread on Windows, not on Unix.** `inet_ntoa`, `localtime`, `gmtime`
(`gethostbyname` on Linux): two parallel FTP connections read each other's half-written address on macOS, once in some 250 runs.
The engine's sources get per-thread versions (`winscp/PerThread.h`). When upstream starts to use another one, add it there
(`nm -u` on the application lists what is imported). Do not rerun a check that fails once in a while: repeat it in a loop, with the session log.

**l. Secret Service: what the specification does not say.** KeePassXC shows a question for every item that is deleted, and 2.6 answers the
call `Prompt` only after the user did: a normal time limit takes that for a service that hangs. A locked KeePassXC database finds
nothing instead of "found, but locked"; "no such item" is only true when the default keyring is open. The host's libsecret is
not an option in the AppImage: its older GLib is loaded first, and a newer libsecret may need more. Tests: never on the session bus (it starts the user's keyring by itself), but on a
`dbus-daemon` of their own without service directories, and the application gets that address (`FREESCP_KEYCHAIN`).

**m. File promises cannot be tried without a real drag.** `NSFilePromiseReceiver` reads the names from any pasteboard, but in our
trials (macOS 26, one process and two) it never asked the provider to write a file. The tests therefore call the provider's
delegate themselves (`dragout::collect`); that Finder does it has to be checked by hand. Two things Qt does for its own drags and
nobody does for ours: the view must be sent the release of the button (else `QApplication::mouseButtons()` says "pressed" for ever and
the queue stops refreshing the panels), and the pasteboard needs the type `com.trolltech.qt.MimeTypeName`, or Qt's views do not see the drag.

**n. Docker on macOS: the servers see this side's changes up to a second late.** A file deleted on the Mac still "exists" for the server
(14 of 15 times at once, 7 of 15 after half a second, never after one second: `native/scripts/e2e/mountlag.py`), and can then neither be
replaced nor deleted: "Error deleting file", "Could not create file". A check that prepares a server directory from outside waits two seconds
on macOS before the application looks at it. On Linux there is no delay. Two runs at once were the other cause of such failures: the
sections take turns now (`turn` in `e2e-features.sh`).

**o. No `TSessionData` on the stack.** VCL objects are born zero-filled, and the engine relies on it: the constructor of `TSessionData` calls
`Modify()`, which writes through `FUnsafeSettings`, before it sets that pointer to NULL. `Object.h` gives us zeroed memory for `new`
only. `TSessionData d(L"");` works as long as the stack happens to hold zeros there: *Generate Session URL* passed its tests in one branch and
crashed after merging another. Always `std::unique_ptr<TSessionData> d(new TSessionData(L""))`.

**p. `TTerminal::UploadPublicKey` must not be used here.** It ends with `RecursiveDeleteFile(Configuration->TemporaryDir())`, which in WinSCP is a
directory made for that call and in the bridge is `/tmp`. It also rewrites `authorized_keys` as a whole (a connection cut in the middle locks
the user out, bytes that are not UTF-8 change). `engine::installPublicKey` appends. Appending with `cpAppend` starts at the size the server
gives for the path: for a symbolic link that is the size of the link, so the link has to be resolved first; and a session that encrypts files
cannot append, the engine overwrites instead.

**q. `cmd | grep -q` under `set -o pipefail` can fail although it matches:** `grep -q` ends at the first match and `cmd` dies of SIGPIPE; with a `!` in
front, a check for a leaked secret then passes. Write to a file first.

**r. `isalnum()` in a UTF-8 locale of macOS says yes to single bytes above 127**, and Qt sets the user's locale at start. libs3 decides with it
which bytes of an object's name become `%XX`: every S3 file with a name that is not ASCII was refused in the application, while the same
code worked in the command-line test tool, which has no locale. `native/libs3/ascii_ctype.h` replaces it. Test names that are not ASCII
through the application, too.

## 26. Light and dark at run time, log files (2026-12-29)

- **A widget with a style sheet keeps the palette it was first drawn with, and so does everything inside of it.** `QApplication::setPalette()`
  or `setColorScheme()` left the panel toolbars, the tab row and the queue light in a dark window. `theme::renew()` sets the style sheets again.
- `setBackgroundRole(QPalette::Base)` changes the foreground role, too: the text of such a `QLabel` is `QPalette::Text`, not `WindowText`.
- The offscreen platform ignores `setColorScheme()`; so do Qt before 6.8 and some desktops. `theme.cpp` has colors of its own for them.
- `FormatDateTime` of the runtime writes what it does not know as it is: `zzz` was in every line of the session log.
- A log that cannot be written is reported by the engine through the same handler as a failed operation (`IsLoggingFailure`).
- Do not reflect logging settings from `Configuration->OnChange`: it runs under the configuration's lock, and a session that writes to its
  log takes the two locks in the other order.

## 27. Kerberos (2026-12-29)

- **`gss_OID_desc` is packed in Apple's library on Intel, and only there** (`#pragma pack(2)` in GSS/gssapi.h, for i386 and x86_64). PuTTY's
  `pgssapi.h` declares it without: the first call crashed under Rosetta, and works on ARM. `platform.h` corrects it, `uxgss.c` asserts it.
- The library has no time limit: see `limited_init_sec_context` in `uxgss.c`. Apple's asks by UDP first and needs the KDC's UDP port published by
  the container; MIT's goes by the krb5.conf of the tests to TCP.
- Heimdal ignores a ticket cache that others can read, and says "no credentials". `cp` of a 0644 file is such a one.
- In the AppImage `libgssapi_krb5.so.2` is Ubuntu 22.04's: Qt Network is linked with it, so it was in the bundle before.
- zsh: `-v $D:$D:ro` mounts something else (`:r` is a modifier). Write `"${D}:${D}:ro"`.

## 28. Shortcuts, toolbars (2026-12-29)

- **A key bound twice does nothing**: Qt reports it as ambiguous and runs neither action. `QKeySequence(QKeySequence::Refresh)` is Ctrl+R on some
  platforms and F5 on others, and both were bound already. The scripted command `clashes` lists keys and mnemonics used twice.
- A hidden `QToolBar` still counts as a line of the main window: the style draws the last visible one as if another followed (two rows of
  pixels). `Toolbars::apply()` takes hidden ones out of the window.
- `QAction::setVisible(false)` hides it in the menus, too. What a toolbar can hide needs an action of its own there.
- Do not edit `e2e-features.sh` while it runs: the shell reads it piece by piece and goes on in the middle of a line. Run a copy.

## 29. What the reviews found (2026-12-30)

- **`\\` and `:` are ordinary characters of a name here.** Windows' path functions in rtlcompat divide at "/" only. When upstream code is taken over,
  look for what it takes for impossible in a name: line breaks, NUL, a name that differs only in case.
  FileZilla's `CServerPath` and `FindFirst` still divided at "\\" until 2026-12-31: over FTP, deleting the directory `a\b` emptied `/a/b`.
- **A handler that answers "Yes" for the user is a decision.** `RecoverWithYes` deleted protected files, and the prompt handlers gave the stored password to
  whoever asked. `StoredAnswer()` is the only place that gives a secret away without the user; it looks at what is asked, not at the text.
- A text from a server proves nothing: "Authenticating tunnel through ..." can be written by anybody.
- Scripted hooks that call functions directly do not see what keys do. Real key events found half of the defects of the interface.
- Tests that run at the same time: no fixed ports, no shared file names on a server, and every section leaves the environment as it found it.

## 30. Languages (2026-12-30)

- **A text on the screen is never data.** What had to change when the interface was translated: pages found by their title, the operation of a row of
  the queue, the names of the hot keys and of toolbar buttons in the settings, `"Append"` on a button, the file's name taken from between the
  quotes of a question (every language has its own quotes: `ArgumentOf` in enginebridge.cpp), "<none>" and "Ad Hoc". Names of keychain items
  stay English: translated, the passwords would not be found any more. Keep an id beside the text.
- `QString::arg()` after `arg()` replaces a `%2` that was in the first argument, a file's name for instance. `T("...", a, b)` fills in once.
- The texts of a menu change with its state, and so do the clashes of mnemonics: they are resolved when it opens (mnemonics.h).
- A dialog forgets how high its texts of several lines get when it is made narrower: `keepTextsVisible()`.
- The settings domain on macOS is in small letters (`com.my-org.WinSCP` for `My-Org`): `defaults delete` with capitals deletes nothing.
- In `e2e-features.sh`, answers and menu entries are named in English in every language (`sameLabel`, `isCalled` in uicommon.h).

## 31. With real keys (2026-12-30)

- `scripts/e2e/keys.cpp` is a user at the keyboard: it is loaded into the application, presses real keys and lets the dialogs open and wait
  (section `keys` of the suite). A new command needs a check there, not only a `uiCmd`.
- **A question of a transfer on the session itself is asked while its thread holds the engine.** Anything the UI thread wanted from the engine in that
  moment waited for ever; macOS lets the menus be opened while a dialog waits. The thread lends the engine now (`Lent`, `EngineLock` in
  `enginebridge.cpp`). A menu must not ask the engine anything without `engineFree()`, except what is in the list of the sessions (`SESSIONS_LOCK`).
- **A test driver must not process events by itself.** `processEvents()` in a step let a question open *inside* that step, which then never came to its end. It
  looked like a hang of the application, one run in twenty.
- **A driver that goes on after something went wrong is dangerous.** The directory of the test had not been opened, the next lines were Select All and
  Delete, and they deleted the home directory of the test server, with the keys other runs logged in with. `keys.cpp` ends the run at the first line that waits in vain or finds
  nothing.
- `panels` cuts all sessions of the jump host for one check: a second run that uses a tunnel in that second loses its connection, too.
- `std::filesystem::equivalent` follows links: it says "the same" for a link and its target. Whether two *entries* are one is `lstat` (device, inode) and the name
  (`sameLocalEntry`); "replace nothing" is one step of the system (`renameToNew`), not a check followed by a rename.
- Upper and lower case is not A to Z, and a Mac's disk also takes both spellings of "é" for one name: `winscp_local_key`. The directories Docker shares with a
  Mac behave like the Mac's; to have both names on a server, use the container's own `/tmp`.
- The panel's listing is old. Whoever overwrites asks the disk (or the server) again.
- **A Delphi "open array" is passed with the index of its last element, not with its length** (`UTF8ArrayToString(Str, Length - 1)` in WinSCP's code means all of it). The shim took it for the
  length and lost the last character, which was a line end.
- A transfer's new name (`TransferSettings::newNames`) is part of its settings, so that the queue, the check for unfinished transfers and the question about an existing file all see the name
  that is written. `ChangeFileName()` throws for a name the engine does not allow: `nameThere()` catches it.
- Text that Qt shows for a while in a file list (the field to rename in) must not belong to a row: the rows are made anew with every refresh.

## 32. Console, client certificates (2026-12-30)

- **Closing an SSH connection waits as long as something still arrives** (`TSecureShell::Close`): for ever, when the other end runs `yes`. Whoever closes one to stop
  something shuts the socket down first (`CutShell` in enginebridge.cpp).
- The engine keeps everything a command of the shell prints (`TSCPFileSystem::FOutput`), only to ask whether there was any. The console empties it on the way.
- **FTP: a `CWD` typed by the user is not noticed.** The engine listed the new directory and took it for the former one. `consoleCommand` asks with `PWD` and goes there
  with `ChangeDirectory`.
- The shell session of SFTP asks the server for `LANG`, and without one takes everything for Latin-1: names with accents were not found.
- The command is in the exception of a command that fails, in the session log, in the XML log and in our own: all four have to be silent, not only the one that is seen.
- OpenSSL 3 answers a missing passphrase of an encrypted key with "bad decrypt", which `ParseCertificate` takes for a damaged file: `ReadCertificate` tries again
  with one that is wrong, to tell the two apart.
- An editable `QComboBox` has the focus itself, not the line edit in it: an event filter for keys belongs on the box.
- `set -o pipefail` and `grep -q` in a test: `grep` leaves at the first hit, the program before it gets SIGPIPE, and the check fails although the text is there.
- bash reads a script while it runs: do not change `e2e-features.sh` while a section is running; copy the directory first.
- rclone deletes what it finds under the new name before it moves a file. Where "one" and "One" are the same (or an accent is written in another way) that is the
  file itself. Not every storage says that it is so (`CaseInsensitive`), so look whether the name is in the listing (`Relocate` in `rclonefs.cpp`).

## Copying a file on a Mac: what comes before the new name, and what after it

A copy is written under a temporary name, so that half a file never has the name of the whole one. What the review of 2026-12-31 found about the rest: a file that is *Locked* (`uchg`) or
has an access list with "deny delete" cannot be renamed any more, nor deleted: those come after the rename. FAT sets the date anew when a file is renamed: the date comes last. FAT and
exFAT keep extended attributes in a second file `._name`, which must not be taken for one of the user's, and say that every file is executable. And if one disk tells "a" from "A" and
the other does not, one name stands for two files: nothing may be done with them. `twolocal.disks` in e2e-features.sh tries it on real (small) disks.

A style sheet for the buttons of a QToolBar also gets Qt's own button at its end (`qt_toolbar_ext_button`, 12 pixels wide). Padding made the size of its icon negative; AppKit ends the
program for that, with the plugin of the real screen only: the offscreen tests saw nothing. So a change of a toolbar's style has to be looked at on the screen, in both interfaces, also in a narrow window.
