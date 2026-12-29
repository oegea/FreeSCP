#ifndef WINSCP_WCSCOMPAT_H
#define WINSCP_WCSCOMPAT_H

#include "ShortWchar.h"   // must precede every standard header (libc++ wide-char builtins)

// The engine is compiled with -fshort-wchar (wchar_t == 2 bytes, Delphi UTF-16), but the libc
// wcs* functions were built with the platform's 4-byte wchar_t. Calling them on our 2-byte
// strings misreads memory: e.g. ValidLocalFileName's wcspbrk scanned past the string and
// "matched" garbage, which corrupted every download filename ("hello.txt" -> "hello.txt01").
//
// This header is force-included (-include) into every engine translation unit. It first pulls
// in the system wide headers so their declarations stay pristine, then redirects the wcs* names
// the engine actually uses to 2-byte-correct implementations in rtlcompat (WcsCompat.cpp).
// rtlcompat's own sources are NOT force-included, so WcsCompat.cpp defines the winscp_* targets
// without the macros interfering.

// In C++ (the engine), including <wchar.h> first keeps the system declarations pristine and is
// harmless. In C (putty) under -fshort-wchar, clang POISONS the wcs* identifiers as soon as
// <wchar.h> is seen (to stop exactly the 4-byte/2-byte mismatch we are correcting), so our
// #define of those names would trip "attempt to use a poisoned identifier". There we include
// only <stddef.h>, which still provides wchar_t and size_t, and never pull <wchar.h>.
#ifdef __cplusplus
#include <wchar.h>
#include <cwchar>   // before the #defines below: libstdc++'s <cwchar> #undefs every wcs*/swscanf name
// libc++ (macOS) transitively declares the narrow str*/mem*/wctype functions via other system
// headers; libstdc++ (Linux) does not, so engine TUs that rely on strcmp/memset/strncpy/towupper
// being in scope (WebDAVFileSystem, S3FileSystem, Configuration, ...) fail to compile there. This
// header is force-included into every engine TU, so pulling the standard C string/wctype headers
// here makes both standard libraries behave identically. Harmless on macOS.
#include <cstring>
#include <cwctype>
#include <cstdlib>
#include <math.h>   // bare fabs() in FtpFileSystem; global-namespace math on libstdc++
#include <algorithm> // std::find in Common.h; newer libstdc++ (GCC 15) no longer brings it in with other headers
#include "PerThread.h" // inet_ntoa, localtime... per thread, as on Windows
#else
#include <stddef.h>
#endif

#ifdef __cplusplus
extern "C" {
#endif
wchar_t * winscp_wcschr(const wchar_t * s, wchar_t c);
wchar_t * winscp_wcsrchr(const wchar_t * s, wchar_t c);
wchar_t * winscp_wcspbrk(const wchar_t * s, const wchar_t * set);
wchar_t * winscp_wcsstr(const wchar_t * haystack, const wchar_t * needle);
size_t    winscp_wcslen(const wchar_t * s);
int       winscp_wcscmp(const wchar_t * a, const wchar_t * b);
int       winscp_wcsncmp(const wchar_t * a, const wchar_t * b, size_t n);
wchar_t * winscp_wcscpy(wchar_t * dst, const wchar_t * src);
wchar_t * winscp_wcsncpy(wchar_t * dst, const wchar_t * src, size_t n);
wchar_t * winscp_wcsdup(const wchar_t * s);
// 2-byte-wchar swscanf: libc's swscanf reads the format/input as 4-byte wchar_t and fails on
// our UTF-16 strings (e.g. SCP's "Illegal time format" parsing the T control record). This shim
// converts the (ASCII) format + input to narrow and forwards to vsscanf. NUMERIC conversions
// only — %s/%ls would write the wrong width; the sole engine call site parses integers.
int winscp_swscanf(const wchar_t * s, const wchar_t * fmt, ...);
// 2-byte-wchar wcstol / wcstoul. libc's read the string as 4-byte characters: FileZilla's MDTM
// reply parser (FtpControlSocket.cpp atoui) got garbage for every field, so a file's UTC time could
// never be read and the FTP server's time zone was never detected.
long winscp_wcstol(const wchar_t * s, wchar_t ** end, int base);
unsigned long winscp_wcstoul(const wchar_t * s, wchar_t ** end, int base);
#ifdef __cplusplus
}
#endif

#define wcschr  winscp_wcschr
#define wcsrchr winscp_wcsrchr
#define wcspbrk winscp_wcspbrk
#define wcsstr  winscp_wcsstr
#undef  wcslen   /* ShortWchar.h may have defined a function-like one (libstdc++) */
#define wcslen  winscp_wcslen
#define wcscmp  winscp_wcscmp
#define wcsncmp winscp_wcsncmp
#define wcscpy  winscp_wcscpy
#define wcsncpy winscp_wcsncpy
#define wcsdup  winscp_wcsdup
#define _wcsdup winscp_wcsdup
#define swscanf winscp_swscanf
// Function-like on purpose: libstdc++'s <string> takes the ADDRESS of std::wcstol / std::wcstoul
// (std::stol(const wstring &) ...), which an object-like macro would rewrite into a non-member.
#define wcstol(s, e, b)  winscp_wcstol((s), (e), (b))
#define wcstoul(s, e, b) winscp_wcstoul((s), (e), (b))

#ifdef __cplusplus
// towupper() / towlower() return wint_t. On Windows that is a 16-bit character type, so the engine
// passes the result where a character is expected - `Digits.Pos(towupper(Hex[i]))` in HexToBytes().
// Here wint_t is `int`, which picked UnicodeString(int): the NUMBER as text ("65" for 'A'). Nothing
// was ever found, HexToBytes() returned an empty string for every input, and with it every
// hex-encoded value of the configuration read back as empty. These return wchar_t.
inline wchar_t winscp_towupper(wchar_t c) { return static_cast<wchar_t>(::towupper(static_cast<wint_t>(c))); }
inline wchar_t winscp_towlower(wchar_t c) { return static_cast<wchar_t>(::towlower(static_cast<wint_t>(c))); }
#define towupper(c) winscp_towupper(static_cast<wchar_t>(c))
#define towlower(c) winscp_towlower(static_cast<wchar_t>(c))
#endif

#endif
