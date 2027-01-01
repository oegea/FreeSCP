//---------------------------------------------------------------------------
// SysUtils.hpp — System::Sysutils subset: Exception, TDateTime, TFormatSettings,
// TSearchRec, EmptyStr, TLibModule. Declarations sufficient to parse the engine headers;
// bodies/behaviour are filled in as the corresponding .cpp files are ported.
//---------------------------------------------------------------------------
#ifndef WINSCP_RTLCOMPAT_SYSUTILS_HPP
#define WINSCP_RTLCOMPAT_SYSUTILS_HPP

#include <cmath>
#include "winscp/rtldefs.h"
#include "winscp/wintypes.h"
#include "winscp/WinCompat.h"
#include "winscp/Object.h"
#include "winscp/UnicodeString.h"
#include "winscp/AnsiStrings.h"
#include "winscp/DynamicArray.h"
#include "winscp/SysStrFuncs.h"
#include <vector>
#include <utility>
#include <memory>

// Delphi date/time = floating day count since 1899-12-30.
class TDateTime
{
public:
  TDateTime() = default;
  TDateTime(double value) : FValue(value) {}
  // C++Builder TDateTime(Hour,Min,Sec,MSec) — time-of-day fraction.
  TDateTime(int H, int M, int S, int MS)
  { FValue = (((H * 60.0 + M) * 60.0 + S) * 1000.0 + MS) / 86400000.0; }
  operator double() const { return FValue; }
  double Val() const { return FValue; }
  TDateTime & operator+=(double d) { FValue += d; return *this; }
  TDateTime & operator-=(double d) { FValue -= d; return *this; }
  TDateTime & operator+=(const TDateTime & o) { FValue += o.FValue; return *this; }
  TDateTime & operator-=(const TDateTime & o) { FValue -= o.FValue; return *this; }
  // Delphi C++Builder TDateTime helpers (bodies in SysExtra.cpp).
  UnicodeString __fastcall DateString() const;
  UnicodeString __fastcall TimeString() const;
  UnicodeString __fastcall DateTimeString() const;
  UnicodeString __fastcall FormatString(const UnicodeString & Fmt) const;
  void __fastcall DecodeDate(Word * Y, Word * M, Word * D) const;
  void __fastcall DecodeTime(Word * H, Word * M, Word * S, Word * MS) const;
private:
  double FValue = 0.0;
};

extern const TDateTime MinDateTime;
extern const TDateTime MaxDateTime;

// Delphi static array (e.g. ShortMonthNames): has .Size() and decays to a pointer.
template <class T, int N>
struct StaticArray
{
  T FData[N];
  T & operator[](int i) { return FData[i]; }
  const T & operator[](int i) const { return FData[i]; }
  int __fastcall Size() const { return N; }
  int __fastcall Length() const { return N; }
  operator T *() { return FData; }
  operator const T *() const { return FData; }
};

struct TFormatSettings
{
  Char DecimalSeparator = '.';
  Char ThousandSeparator = ',';
  Char DateSeparator = '/';
  Char TimeSeparator = ':';
  UnicodeString ShortDateFormat;
  UnicodeString LongDateFormat;
  UnicodeString ShortTimeFormat;
  UnicodeString LongTimeFormat;
  StaticArray<UnicodeString, 13> ShortMonthNames;
  StaticArray<UnicodeString, 13> LongMonthNames;
  StaticArray<UnicodeString, 8> ShortDayNames;
  StaticArray<UnicodeString, 8> LongDayNames;
  // English names (the port is not localized; the engine only ever asks for locale 1033 by id, to
  // parse/print RFC 1123 dates). Indexed from 0, as C++Builder's StaticArray is. With these left
  // empty every "Mon, 16 Nov 2026 ..." date failed to parse: WebDAV listings had no timestamps.
  TFormatSettings()
  {
    static const wchar_t * const sm[12] = { L"Jan", L"Feb", L"Mar", L"Apr", L"May", L"Jun", L"Jul", L"Aug", L"Sep", L"Oct", L"Nov", L"Dec" };
    static const wchar_t * const lm[12] = { L"January", L"February", L"March", L"April", L"May", L"June", L"July", L"August",
                                            L"September", L"October", L"November", L"December" };
    static const wchar_t * const sd[7] = { L"Sun", L"Mon", L"Tue", L"Wed", L"Thu", L"Fri", L"Sat" };
    static const wchar_t * const ld[7] = { L"Sunday", L"Monday", L"Tuesday", L"Wednesday", L"Thursday", L"Friday", L"Saturday" };
    for (int i = 0; i < 12; ++i) { ShortMonthNames[i] = sm[i]; LongMonthNames[i] = lm[i]; }
    for (int i = 0; i < 7; ++i) { ShortDayNames[i] = sd[i]; LongDayNames[i] = ld[i]; }
  }
  static TFormatSettings __fastcall Create() { return TFormatSettings(); }
  static TFormatSettings __fastcall Create(int /*Locale*/) { return TFormatSettings(); }
};
extern TFormatSettings FormatSettings;

// Delphi varargs element (ARRAYOFCONST). Richer than the Win layout — carries enough type
// info for Format to render each value. Constructible from the scalar/string types the
// engine passes to FORMAT(...)/FMTLOAD(...).
struct TVarRec
{
  enum TType { vtInteger, vtInt64, vtBoolean, vtFloat, vtString, vtPointer } VType = vtInteger;
  __int64 VI = 0;
  double VF = 0.0;
  UnicodeString VS;
  void * VP = nullptr;

  TVarRec() = default;
  TVarRec(int v)                  : VType(vtInteger), VI(v) {}
  TVarRec(unsigned int v)         : VType(vtInteger), VI(v) {}
  TVarRec(long v)                 : VType(vtInt64),   VI(v) {}
  TVarRec(unsigned long v)        : VType(vtInt64),   VI(static_cast<__int64>(v)) {}
  TVarRec(long long v)            : VType(vtInt64),   VI(v) {}
  TVarRec(unsigned long long v)   : VType(vtInt64),   VI(static_cast<__int64>(v)) {}
  TVarRec(bool v)                 : VType(vtBoolean), VI(v) {}
  TVarRec(double v)               : VType(vtFloat),   VF(v) {}
  TVarRec(long double v)          : VType(vtFloat),   VF(static_cast<double>(v)) {}
  TVarRec(wchar_t v)              : VType(vtString),  VS(UnicodeString(static_cast<char16_t>(v), 1)) {}
  TVarRec(const wchar_t * v)      : VType(vtString),  VS(v) {}
  TVarRec(const char * v)         : VType(vtString),  VS(v) {}
  TVarRec(const UnicodeString & v): VType(vtString),  VS(v) {}
  TVarRec(const AnsiStringBase & v): VType(vtString), VS(v) {}
  TVarRec(void * v)               : VType(vtPointer), VP(v) {}
};

struct TResStringRec { unsigned int * Module; int Identifier; };
typedef TResStringRec * PResStringRec;

// Sysutils::Exception — base of ExtException. Derives TObject so InheritsFrom/ClassName work.
namespace Sysutils {
  class Exception : public TObject
  {
  public:
    __fastcall Exception(const UnicodeString & Msg) : Message(Msg) {}
    __fastcall Exception(const UnicodeString & Msg, int /*HelpContext*/) : Message(Msg) {}
    __fastcall Exception(const UnicodeString & Msg, const TVarRec *, const int) : Message(Msg) {}
    __fastcall Exception(const UnicodeString & Msg, const TVarRec *, const int, int) : Message(Msg) {}
    __fastcall Exception(NativeUInt /*Ident*/) {}
    __fastcall Exception(NativeUInt /*Ident*/, int /*HelpContext*/) {}
    __fastcall Exception(NativeUInt /*Ident*/, const TVarRec *, const int) {}
    __fastcall Exception(PResStringRec, const TVarRec *, const int, int) {}
    virtual __fastcall ~Exception() {}
    UnicodeString Message;
  };
  // Standard Delphi exception hierarchy (subset the engine derives from).
  class EAbort : public Exception { public: using Exception::Exception; };
  class EOSError : public Exception { public: using Exception::Exception; DWORD ErrorCode = 0; };
  class EConvertError : public Exception { public: using Exception::Exception; };
  class EAccessViolation : public Exception { public: using Exception::Exception; };
  class EInOutError : public Exception { public: using Exception::Exception; int ErrorCode = 0; };
}
using Sysutils::Exception;
using Sysutils::EAbort;
using Sysutils::EOSError;
using Sysutils::EConvertError;
using Sysutils::EAccessViolation;
using Sysutils::EInOutError;

// TSearchRec — directory enumeration record (base of WinSCP's TSearchRecSmart).
struct TSearchRec
{
  int Time = 0;
  __int64 Size = 0;
  int Attr = 0;
  UnicodeString Name;
  int ExcludeAttr = 0;
  TDateTime TimeStamp;
  TWin32FindData FindData{};
  int FindHandle = -1;
};

typedef UnicodeString TFileName;

// Delphi timestamp (date+time split) and time span.
struct TTimeStamp { int Time = 0; int Date = 0; };
struct TTimeSpan
{
  __int64 Ticks = 0;  // 100ns units
  TTimeSpan() = default;
  explicit TTimeSpan(__int64 ticks) : Ticks(ticks) {}
  double __fastcall GetTotalSeconds() const { return Ticks / 1e7; }
  double __fastcall GetTotalMilliseconds() const { return Ticks / 1e4; }
  double __fastcall GetTotalMinutes() const { return Ticks / 6e8; }
  double __fastcall GetTotalHours() const { return Ticks / 3.6e10; }
  double __fastcall GetTotalDays() const { return Ticks / 8.64e11; }
  __declspec(property(get=GetTotalSeconds)) double TotalSeconds;
  __declspec(property(get=GetTotalMilliseconds)) double TotalMilliseconds;
  __declspec(property(get=GetTotalMinutes)) double TotalMinutes;
  __declspec(property(get=GetTotalHours)) double TotalHours;
  __declspec(property(get=GetTotalDays)) double TotalDays;
  // integer components
  int __fastcall GetSeconds() const { return static_cast<int>((Ticks / 10000000) % 60); }
  int __fastcall GetMinutes() const { return static_cast<int>((Ticks / 600000000) % 60); }
  int __fastcall GetHours() const { return static_cast<int>((Ticks / 36000000000LL) % 24); }
  int __fastcall GetDays() const { return static_cast<int>(Ticks / 864000000000LL); }
  __declspec(property(get=GetSeconds)) int Seconds;
  __declspec(property(get=GetMinutes)) int Minutes;
  __declspec(property(get=GetHours)) int Hours;
  __declspec(property(get=GetDays)) int Days;
  static const TTimeSpan Zero;
  static TTimeSpan __fastcall FromSeconds(double s) { return TTimeSpan(static_cast<__int64>(s * 1e7)); }
  static TTimeSpan __fastcall FromMilliseconds(double m) { return TTimeSpan(static_cast<__int64>(m * 1e4)); }
  bool operator==(const TTimeSpan & o) const { return Ticks == o.Ticks; }
  bool operator!=(const TTimeSpan & o) const { return Ticks != o.Ticks; }
  bool operator<(const TTimeSpan & o) const { return Ticks < o.Ticks; }
  bool operator>(const TTimeSpan & o) const { return Ticks > o.Ticks; }
  bool operator<=(const TTimeSpan & o) const { return Ticks <= o.Ticks; }
  bool operator>=(const TTimeSpan & o) const { return Ticks >= o.Ticks; }
};

class EDirectoryNotFoundException : public Exception { public: using Exception::Exception; };
class EEncodingError : public Exception { public: using Exception::Exception; };

struct TLibModule
{
  NativeUInt Instance = 0;   // HINSTANCE-like handle (compared against (unsigned)ptr)
  NativeUInt ResInstance = 0;
  TLibModule * Next = nullptr;
};

// System::Variant (OLE variant). Minimal stub; real conversions added when a .cpp needs them.
// Variant subset: a scalar integer or a 1-D dynamic integer array (the only forms the engine
// uses natively — SFTP packet-number bookkeeping). Array storage is shared on copy (Variant
// arrays are reference-like), which matches the engine's assign-once-then-mutate usage.
class Variant
{
public:
  Variant() = default;
  Variant(int v) : FValue(v), FNull(false) {}
  Variant(unsigned int v) : FValue(v), FNull(false) {}
  Variant(long long v) : FValue(v), FNull(false) {}
  Variant(unsigned long v) : FValue((long long)v), FNull(false) {}
  Variant(double v) : FDbl(v), FIsDbl(true), FNull(false) {}   // e.g. TDateTime difference (days)
  Variant(const UnicodeString & s) : FStr(s), FIsStr(true), FNull(false) {}
  // A floating-point Variant converts to an integer by ROUNDING (to nearest, ties to even), as in
  // Delphi - not by truncation. The engine relies on it: the FTP time-zone detection computes
  // SecsPerDay * (difference in days) and reads it as whole seconds; truncated, 3599.99999 became
  // 3599 and every listed time was off by a second (enough to make synchronized files look different).
  operator int() const { return FIsDbl ? static_cast<int>(std::llrint(FDbl)) : static_cast<int>(FValue); }
  operator unsigned int() const { return FIsDbl ? static_cast<unsigned int>(std::llrint(FDbl)) : static_cast<unsigned int>(FValue); }
  operator long long() const { return FIsDbl ? std::llrint(FDbl) : FValue; }
  operator double() const { return FIsDbl ? FDbl : (FIsStr ? FStr.ToDouble() : static_cast<double>(FValue)); }
  operator UnicodeString() const { return FIsStr ? FStr : UnicodeString(static_cast<long long>(FValue)); }
  bool __fastcall IsNull() const { return FNull; }
  bool operator==(const UnicodeString & o) const { return (UnicodeString)(*this) == o; }
  bool operator!=(const UnicodeString & o) const { return !(*this == o); }
  UnicodeString __fastcall ToString() const { return (UnicodeString)(*this); }

  // --- 1-D array ops (VarArray*) ---
  void __fastcall MakeArray(int Low, int High)
  { FArray = std::make_shared<std::vector<long long>>(); FLow = Low; ArrayRedim(High); }
  int __fastcall ArrayLowBound() const { return FLow; }
  int __fastcall ArrayHighBound() const { return FArray ? (FLow + (int)FArray->size() - 1) : (FLow - 1); }
  void __fastcall ArrayRedim(int NewHigh)
  { if (!FArray) FArray = std::make_shared<std::vector<long long>>();
    FArray->resize(static_cast<size_t>(NewHigh - FLow + 1)); }
  Variant __fastcall GetElement(int Index) const
  { return (FArray && Index >= FLow && Index <= ArrayHighBound()) ? Variant((*FArray)[Index - FLow]) : Variant(); }
  void __fastcall PutElement(const Variant & Value, int Index)
  { if (!FArray) FArray = std::make_shared<std::vector<long long>>();
    if (Index - FLow >= (int)FArray->size()) FArray->resize(static_cast<size_t>(Index - FLow + 1));
    if (Index >= FLow) (*FArray)[Index - FLow] = Value.FValue; }
private:
  long long FValue = 0;
  double FDbl = 0.0;
  bool FIsDbl = false;
  UnicodeString FStr;
  bool FIsStr = false;
  bool FNull = true;        // a default-constructed Variant is Null (Unassigned)
  int FLow = 0;
  std::shared_ptr<std::vector<long long>> FArray;
};
typedef Variant OleVariant;

// Variant arithmetic the engine uses (e.g. FtpFileSystem: SecsPerDay * Variant(TDateTime diff)).
// Exact-match int/double overloads beat the ambiguous built-ins (Variant has several conversions).
inline Variant operator*(int a, const Variant & b)    { return Variant(static_cast<double>(a) * static_cast<double>(b)); }
inline Variant operator*(double a, const Variant & b)  { return Variant(a * static_cast<double>(b)); }
inline Variant operator*(const Variant & a, int b)     { return Variant(static_cast<double>(a) * static_cast<double>(b)); }
inline Variant operator*(const Variant & a, double b)  { return Variant(static_cast<double>(a) * b); }

// Variant array type tags (only the ones the engine names) + VarArrayCreate(bounds{low,high}).
enum { varInteger = 3, varLongWord = 19, varInt64 = 20 };
template <class T, class... A> std::vector<T> __fastcall MakeOpenArray(A... a) { return std::vector<T>{ static_cast<T>(a)... }; }
#define OPENARRAY(t, vals) (::MakeOpenArray<t> vals)
inline Variant __fastcall VarArrayCreate(const std::vector<int> & Bounds, int /*VarType*/)
{ Variant v; int low = Bounds.size() > 0 ? Bounds[0] : 0; int high = Bounds.size() > 1 ? Bounds[1] : -1; v.MakeArray(low, high); return v; }

extern const UnicodeString EmptyStr;
extern int RandSeed;
extern const UnicodeString System_Sysconst_SOSError;

// Delphi open-array constructor. Embarcadero ARRAYOFCONST expands to two tokens `data, count`,
// matching every engine API declared as (..., const TVarRec * Args, int Size) (Format,
// FmtLoadStr, Exception ctors, TSCPFileSystem::Command, ...). The temp array is built twice
// (once per token) — args are cheap and both temporaries live to the end of the call.
struct TVarRecArray
{
  std::vector<TVarRec> Items;
  template <class... A> TVarRecArray(A &&... a) { (Items.push_back(TVarRec(std::forward<A>(a))), ...); }
  const TVarRec * data() const { return Items.empty() ? nullptr : Items.data(); }
  int size() const { return static_cast<int>(Items.size()); }
};
#define ARRAYOFCONST(v) (::TVarRecArray v).data(), (::TVarRecArray v).size()

// Delphi Format / FmtLoadStr (resource string + format). FORMAT/FMTLOAD macros in Global.h.
UnicodeString __fastcall Format(const UnicodeString & Fmt, const TVarRec * Args, int Args_Size);
UnicodeString __fastcall FmtLoadStr(int Ident, const TVarRec * Args, int Args_Size);

// Resource strings (ident -> text). Placeholder table until source/resource is wired in.
UnicodeString __fastcall LoadStr(int Ident);

// Raise EOSError for the current/last OS error (errno on POSIX).
void __fastcall RaiseLastOSError();
void __fastcall RaiseLastOSError(int LastError);
NORETURN void __fastcall Abort();   // raises EAbort (silent exception)
#include "winscp/SysExtra.h"

// Low-level file IO (System.SysUtils). Handle is an OS fd here. -1 on error.
int __fastcall FileRead(int Handle, void * Buffer, int Count);
int __fastcall FileWrite(int Handle, const void * Buffer, int Count);
int __fastcall FileRead(int Handle, System::DynamicArray<System::Byte> & Buffer, int Offset, int Count);
int __fastcall FileWrite(int Handle, const System::DynamicArray<System::Byte> Buffer, int Offset, int Count);
// lseek over an OS fd; Origin is a TSeekOrigin (soBeginning/soCurrent/soEnd). -1 on error.
__int64 __fastcall FileSeek(int Handle, __int64 Offset, int Origin);
// THandle overload: on the native port OS file handles are fds packed into a HANDLE (void*).
__int64 __fastcall FileSeek(void * Handle, __int64 Offset, int Origin);

#endif
