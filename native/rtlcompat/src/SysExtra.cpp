//---------------------------------------------------------------------------
// SysExtra.cpp — bodies for winscp/SysExtra.h.
//---------------------------------------------------------------------------
#include "SysUtils.hpp"
#include "winscp/SysExtra.h"
#include "StrUtils.hpp"
#include <filesystem>
#include <chrono>
#include <ctime>
#include <cmath>
#include <cstring>
#include <cstdio>
#include <map>
#include <mutex>
#include <random>
#include <vector>
#include <unistd.h>
#include <sys/file.h>
#include <sys/stat.h>
#include <fcntl.h>
#include <cerrno>
#ifdef __APPLE__
#include <mach-o/dyld.h>
#endif

namespace fs = std::filesystem;

const UnicodeString sLineBreak = UnicodeString(L"\n");
void * HInstance = nullptr;
static TLibModule TheModule;        // (HInstance is null, and so is its Instance)
void * LibModuleList = &TheModule;

//=== path conversion helpers ===
static std::string ToU8(const UnicodeString & s) { return std::string(UTF8String(s).c_str()); }
static UnicodeString FromU8(const std::string & s) { return UTF8ToString(RawByteString(s.c_str())); }

//=== Windows version: this is not Windows ===
int  __fastcall Win32MajorVersion() { return 0; }
int  __fastcall Win32MinorVersion() { return 0; }
int  __fastcall Win32BuildNumber()  { return 0; }
UnicodeString __fastcall Win32CSDVersion() { return UnicodeString(); }
bool __fastcall CheckWin32Version(int, int) { return false; }

//=== Delphi serial date math (days since 1899-12-30; .frac = time of day) ===
// Gregorian day number for a date, with the 1899-12-30 epoch.
static long DateToSerial(int y, int m, int d)
{
  static const int cum[] = {0,31,59,90,120,151,181,212,243,273,304,334};
  long a = (14 - m) / 12;
  long yy = y + 4800 - a;
  long mm = m + 12 * a - 3;
  long jdn = d + (153 * mm + 2) / 5 + 365 * yy + yy / 4 - yy / 100 + yy / 400 - 32045;
  (void)cum;
  return jdn - 2415019;  // JDN of 1899-12-30
}
static void SerialToDate(long serial, int & y, int & m, int & d)
{
  long jdn = serial + 2415019;
  long a = jdn + 32044;
  long b = (4 * a + 3) / 146097;
  long c = a - (146097 * b) / 4;
  long dd = (4 * c + 3) / 1461;
  long e = c - (1461 * dd) / 4;
  long mm = (5 * e + 2) / 153;
  d = static_cast<int>(e - (153 * mm + 2) / 5 + 1);
  m = static_cast<int>(mm + 3 - 12 * (mm / 10));
  y = static_cast<int>(100 * b + dd - 4800 + mm / 10);
}

TDateTime __fastcall EncodeDate(int Year, int Month, int Day)
{ return TDateTime(static_cast<double>(DateToSerial(Year, Month, Day))); }
TDateTime __fastcall EncodeTime(int Hour, int Min, int Sec, int MSec)
{ return TDateTime((((Hour * 60.0 + Min) * 60.0 + Sec) * 1000.0 + MSec) / MSecsPerDay); }

// Day number + fraction of the day, with the value first rounded to the millisecond (Delphi's own
// resolution). Splitting the raw double instead let a time a hair before midnight (2026-01-01
// 00:00:00 arrives as 46022.99999999999 after the engine's time zone arithmetic) decode as the
// PREVIOUS day at 24:00:00.
static void Split(const TDateTime & dt, long & days, double & frac)
{
  double v = static_cast<double>(dt);
  long long ms = std::llround(v * static_cast<double>(MSecsPerDay));
  long long d = ms / MSecsPerDay, r = ms % MSecsPerDay;
  if (r < 0) { r += MSecsPerDay; --d; }
  days = static_cast<long>(d);
  frac = static_cast<double>(r) / static_cast<double>(MSecsPerDay);
}
void __fastcall DecodeDate(const TDateTime & DT, Word & Year, Word & Month, Word & Day)
{ long days; double f; Split(DT, days, f); int y,m,d; SerialToDate(days, y, m, d);
  Year = static_cast<Word>(y); Month = static_cast<Word>(m); Day = static_cast<Word>(d); }
void __fastcall DecodeTime(const TDateTime & DT, Word & Hour, Word & Min, Word & Sec, Word & MSec)
{ long days; double f; Split(DT, days, f);
  __int64 ms = static_cast<__int64>(std::llround(f * MSecsPerDay));
  MSec = ms % 1000; ms /= 1000; Sec = ms % 60; ms /= 60; Min = ms % 60; Hour = static_cast<Word>(ms / 60); }

TDateTime __fastcall Now()
{
  // with milliseconds, as Delphi's: the session log shows them
  struct timespec ts{}; ::clock_gettime(CLOCK_REALTIME, &ts);
  std::tm lt{}; localtime_r(&ts.tv_sec, &lt);
  return EncodeDate(lt.tm_year + 1900, lt.tm_mon + 1, lt.tm_mday) +
         EncodeTime(lt.tm_hour, lt.tm_min, lt.tm_sec, static_cast<int>(ts.tv_nsec / 1000000));
}
TDateTime __fastcall Date() { long d; double f; TDateTime n = Now(); Split(n, d, f); return TDateTime(static_cast<double>(d)); }
TDateTime __fastcall Time() { long d; double f; TDateTime n = Now(); Split(n, d, f); return TDateTime(f); }
int __fastcall DayOfWeek(const TDateTime & DT) { long d; double f; Split(DT, d, f); return static_cast<int>(((d + 6) % 7) + 1); }

TDateTime __fastcall IncMilliSecond(const TDateTime & DT, __int64 N) { return TDateTime((double)DT + (double)N / MSecsPerDay); }
TDateTime __fastcall IncSecond(const TDateTime & DT, __int64 N) { return IncMilliSecond(DT, N * 1000); }
TDateTime __fastcall IncMinute(const TDateTime & DT, __int64 N) { return IncSecond(DT, N * 60); }
TDateTime __fastcall IncHour(const TDateTime & DT, __int64 N) { return IncMinute(DT, N * 60); }
TDateTime __fastcall IncDay(const TDateTime & DT, int N) { return TDateTime((double)DT + N); }
TDateTime __fastcall IncYear(const TDateTime & DT, int N)
{ Word y,m,d,h,mi,s,ms; DecodeDate(DT,y,m,d); DecodeTime(DT,h,mi,s,ms);
  return EncodeDate(y + N, m, d) + EncodeTime(h, mi, s, ms); }

bool __fastcall IsSameDay(const TDateTime & A, const TDateTime & B)
{ long da,db; double f; Split(A,da,f); Split(B,db,f); return da == db; }
double __fastcall DaysBetween(const TDateTime & A, const TDateTime & B) { return std::fabs((double)A - (double)B); }
double __fastcall HoursBetween(const TDateTime & A, const TDateTime & B) { return DaysBetween(A,B) * 24; }
double __fastcall MinutesBetween(const TDateTime & A, const TDateTime & B) { return DaysBetween(A,B) * MinsPerDay; }
double __fastcall SecondsBetween(const TDateTime & A, const TDateTime & B) { return DaysBetween(A,B) * SecsPerDay; }
__int64 __fastcall MilliSecondsBetween(const TDateTime & A, const TDateTime & B) { return static_cast<__int64>(DaysBetween(A,B) * SecsPerDay * 1000.0 + 0.5); }
double __fastcall MonthsBetween(const TDateTime & A, const TDateTime & B) { return DaysBetween(A,B) / 30.4375; }
double __fastcall YearsBetween(const TDateTime & A, const TDateTime & B) { return DaysBetween(A,B) / 365.25; }
int __fastcall MilliSecondOfTheDay(const TDateTime & DT) { long d; double f; Split(DT,d,f); return static_cast<int>(std::llround(f * MSecsPerDay)); }
int __fastcall MilliSecondOfTheHour(const TDateTime & DT) { return MilliSecondOfTheDay(DT) % (60*60*1000); }
int __fastcall MilliSecondOfTheMinute(const TDateTime & DT) { return MilliSecondOfTheDay(DT) % (60*1000); }
int __fastcall MilliSecondOfTheSecond(const TDateTime & DT) { return MilliSecondOfTheDay(DT) % 1000; }
__int64 __fastcall MilliSecondOfTheYear(const TDateTime & DT) { Word y,m,d; DecodeDate(DT,y,m,d);
  return static_cast<__int64>((double)DT - (double)EncodeDate(y,1,1)) * MSecsPerDay + MilliSecondOfTheDay(DT); }

// Delphi-picture FormatDateTime: yyyy/yy, m/mm/mmm/mmmm (month), d/dd/ddd/dddd (day),
// ddddd (short date), dddddd (long date), t (short time), tt (long time), z/zzz (millisecond),
// h/hh (hour), n/nn (minute), s/ss (second), 'literal'/"literal", am/pm. English names (correct
// for the WebDAV HTTP-date header and fine for display). An empty picture -> ISO default.
namespace {
const char * const kDayShort[7]  = { "Sun","Mon","Tue","Wed","Thu","Fri","Sat" };
const char * const kDayLong[7]   = { "Sunday","Monday","Tuesday","Wednesday","Thursday","Friday","Saturday" };
const char * const kMonShort[12] = { "Jan","Feb","Mar","Apr","May","Jun","Jul","Aug","Sep","Oct","Nov","Dec" };
const char * const kMonLong[12]  = { "January","February","March","April","May","June","July","August",
                                     "September","October","November","December" };
void appendNum(UnicodeString & out, int v, int width)
{ UnicodeString s = IntToStr(v); while (s.Length() < width) s = UnicodeString(L"0") + s; out += s; }
}
UnicodeString __fastcall FormatDateTime(const UnicodeString & Fmt, const TDateTime & DT)
{
  Word y,m,d,h,mi,s,ms; DecodeDate(DT,y,m,d); DecodeTime(DT,h,mi,s,ms);
  if (Fmt.IsEmpty())
    return Format(L"%.4d-%.2d-%.2d %.2d:%.2d:%.2d", ARRAYOFCONST(((int)y,(int)m,(int)d,(int)h,(int)mi,(int)s)));
  int dow = DayOfWeek(DT) - 1; if (dow < 0 || dow > 6) dow = 0;   // 0=Sun
  bool ampm = false;  // detect am/pm in the picture for 12h hours
  { UnicodeString lf = Fmt.LowerCase(); ampm = (lf.Pos(L"am/pm") > 0) || (lf.Pos(L"a/p") > 0); }
  int hour12 = (h % 12); if (hour12 == 0) hour12 = 12;
  UnicodeString out;
  int i = 1, n = Fmt.Length();
  while (i <= n)
  {
    wchar_t c = (wchar_t)Fmt[i];
    if (c == L'\'' || c == L'"')   // quoted literal
    {
      wchar_t q = c; ++i;
      while (i <= n && (wchar_t)Fmt[i] != q) { out += UnicodeString((wchar_t)Fmt[i], 1); ++i; }
      ++i; continue;
    }
    // count a run of the same letter
    int run = 1; while (i + run <= n && (wchar_t)Fmt[i + run] == c) ++run;
    wchar_t lc = (wchar_t)towlower(c);
    bool handled = true;
    if (lc == L'd' && run >= 5) out += FormatDateTime(run == 5 ? L"yyyy-mm-dd" : L"dddd, mmmm d, yyyy", DT);
    else if (lc == L't') out += FormatDateTime(run == 1 ? L"hh:nn" : L"hh:nn:ss", DT);
    else if (lc == L'z') appendNum(out, (int)ms, run >= 3 ? 3 : 1);
    else if (lc == L'y') { if (run >= 4) appendNum(out, y, 4); else appendNum(out, y % 100, 2); }
    else if (lc == L'm') {
      if (run == 1) out += IntToStr((int)m);
      else if (run == 2) appendNum(out, (int)m, 2);
      else if (run == 3) out += UnicodeString(kMonShort[(m>=1&&m<=12)?m-1:0]);
      else out += UnicodeString(kMonLong[(m>=1&&m<=12)?m-1:0]);
    }
    else if (lc == L'd') {
      if (run == 1) out += IntToStr((int)d);
      else if (run == 2) appendNum(out, (int)d, 2);
      else if (run == 3) out += UnicodeString(kDayShort[dow]);
      else if (run == 4) out += UnicodeString(kDayLong[dow]);
      // the short and the long date of the system's settings, which this layer does not know: ISO, readable everywhere
      else if (run == 5) { appendNum(out, y, 4); out += L"-"; appendNum(out, (int)m, 2); out += L"-"; appendNum(out, (int)d, 2); }
      else { out += IntToStr((int)d); out += L" "; out += UnicodeString(kMonLong[(m>=1&&m<=12)?m-1:0]); out += L" "; out += IntToStr((int)y); }
    }
    else if (lc == L'h') { int hv = ampm ? hour12 : h; if (run >= 2) appendNum(out, hv, 2); else out += IntToStr(hv); }
    else if (lc == L'n') { if (run >= 2) appendNum(out, (int)mi, 2); else out += IntToStr((int)mi); }
    else if (lc == L's') { if (run >= 2) appendNum(out, (int)s, 2); else out += IntToStr((int)s); }
    else if (lc == L't') {   // the system's short / long time
      appendNum(out, (int)h, 2); out += L":"; appendNum(out, (int)mi, 2); if (run >= 2) { out += L":"; appendNum(out, (int)s, 2); }
    }
    else if (lc == L'a') {   // am/pm or a/p token
      UnicodeString rest = Fmt.SubString(i, 5).LowerCase();
      if (rest == L"am/pm") { out += UnicodeString(h < 12 ? L"AM" : L"PM"); run = 5; }
      else if (Fmt.SubString(i,3).LowerCase() == L"a/p") { out += UnicodeString(h < 12 ? L"a" : L"p"); run = 3; }
      else handled = false;
    }
    else handled = false;
    if (!handled) { out += UnicodeString(c, 1); run = 1; }
    i += run;
  }
  return out;
}
UnicodeString __fastcall FormatDateTime(const UnicodeString & Fmt, const TDateTime & DT, const TFormatSettings &)
{ return FormatDateTime(Fmt, DT); }
// File modification time as a TDateTime (SysUtils.FileAge). Returns false if the file is absent.
bool __fastcall FileAge(const UnicodeString & FileName, TDateTime & DateTime)
{
  struct stat st;
  if (::stat(ToU8(FileName).c_str(), &st) != 0) return false;
  struct tm tmv; time_t t = st.st_mtime; ::localtime_r(&t, &tmv);
  DateTime = EncodeDate(tmv.tm_year + 1900, tmv.tm_mon + 1, tmv.tm_mday) +
             EncodeTime(tmv.tm_hour, tmv.tm_min, tmv.tm_sec, 0);
  return true;
}
// Parse an ISO-8601 timestamp ("YYYY-MM-DDThh:mm:ss[.fff][Z]") to TDateTime. ReturnUTC is honored
// only trivially (the input is treated as already in the desired zone — sufficient for S3, which
// passes UTC strings and compares them against UTC).
TDateTime __fastcall ISO8601ToDate(const UnicodeString & S, bool /*ReturnUTC*/)
{
  std::string n = ToU8(S);
  int y=0,mo=0,d=0,h=0,mi=0,sec=0;
  ::sscanf(n.c_str(), "%d-%d-%dT%d:%d:%d", &y, &mo, &d, &h, &mi, &sec);
  if (y == 0) return TDateTime();
  return EncodeDate(y, mo, d) + EncodeTime(h, mi, sec, 0);
}
// "#,##0" (all that is used: sizes) has no decimals; "%g" made "3e+06 bytes" of three million
UnicodeString __fastcall FormatFloat(const UnicodeString & Picture, double Value)
{
  if (Picture.Pos(L".") > 0) return Format(L"%g", ARRAYOFCONST((Value)));
  char Digits[400]; snprintf(Digits, sizeof(Digits), "%.0f", Value);
  return UnicodeString(Digits);
}
TDateTime __fastcall SystemTimeToDateTime(const SYSTEMTIME & ST)
{ return EncodeDate(ST.wYear, ST.wMonth, ST.wDay) + EncodeTime(ST.wHour, ST.wMinute, ST.wSecond, ST.wMilliseconds); }
TTimeStamp __fastcall DateTimeToTimeStamp(const TDateTime & DT)
{ long d; double f; Split(DT,d,f); TTimeStamp ts; ts.Date = d + DateDelta; ts.Time = static_cast<int>(std::llround(f * MSecsPerDay)); return ts; }
bool __fastcall TryStrToDateTime(const UnicodeString &, TDateTime &) { return false; }
bool __fastcall TryStrToInt(const UnicodeString & S, int & Value)
{ std::string n; for (char16_t c : S.raw()) n.push_back((char)c); char * e=nullptr; long v=std::strtol(n.c_str(),&e,10);
  if (e==n.c_str()||*e) return false; Value=(int)v; return true; }
bool __fastcall TryStrToInt64(const UnicodeString & S, __int64 & Value)
{ std::string n; for (char16_t c : S.raw()) n.push_back((char)c); char * e=nullptr; long long v=std::strtoll(n.c_str(),&e,10);
  if (e==n.c_str()||*e) return false; Value=v; return true; }

//=== paths ===
// Only "/" divides a path here. ":" and "\\" can be in a name ("10:30.txt"; a "/" typed in Finder is stored as ":"): taken for the end of
// a drive or directory, "a:x.txt" and "b:x.txt" were both uploaded as "x.txt", one over the other, and moving them deleted both.
UnicodeString __fastcall ExtractFilePath(const UnicodeString & FileName)
{ int p = FileName.LastDelimiter(UnicodeString(L"/")); return (p > 0) ? FileName.SubString(1, p) : UnicodeString(); }
UnicodeString __fastcall ExtractFileDir(const UnicodeString & FileName)
{ int p = FileName.LastDelimiter(UnicodeString(L"/")); if (p > 1) return FileName.SubString(1, p - 1);
  return (p == 1) ? FileName.SubString(1, 1) : UnicodeString(); }
UnicodeString __fastcall ExtractFileDrive(const UnicodeString &) { return UnicodeString(); }
UnicodeString __fastcall ChangeFileExt(const UnicodeString & FileName, const UnicodeString & Ext)
{ int p = FileName.LastDelimiter(UnicodeString(L"./"));
  if (p > 0 && FileName[p] == L'.') return FileName.SubString(1, p - 1) + Ext;
  return FileName + Ext; }
UnicodeString __fastcall IncludeTrailingBackslash(const UnicodeString & S)
{ if (S.IsEmpty() || S[S.Length()] != L'/') return S + UnicodeString(L"/"); return S; }
UnicodeString __fastcall IncludeTrailingPathDelimiter(const UnicodeString & S) { return IncludeTrailingBackslash(S); }
UnicodeString __fastcall ExcludeTrailingBackslash(const UnicodeString & S)
{ if (!S.IsEmpty() && S[S.Length()] == L'/') return S.SubString(1, S.Length() - 1); return S; }
UnicodeString __fastcall ExpandFileName(const UnicodeString & FileName)
{ std::error_code ec; auto p = fs::absolute(ToU8(FileName), ec); return ec ? FileName : FromU8(p.string()); }
UnicodeString __fastcall ExtractShortPathName(const UnicodeString & FileName) { return FileName; }
UnicodeString __fastcall GetCurrentDir() { std::error_code ec; auto p = fs::current_path(ec); return FromU8(p.string()); }
bool __fastcall SetCurrentDir(const UnicodeString & Dir) { std::error_code ec; fs::current_path(ToU8(Dir), ec); return !ec; }
bool __fastcall winscp_is_symlink(const UnicodeString & Path)
{ std::error_code ec; return fs::is_symlink(fs::symlink_status(ToU8(ExcludeTrailingBackslash(Path)), ec)); }
// Does the link lead back to a directory it is in ("self -> .")? Whoever follows it never comes to an end.
bool __fastcall winscp_link_is_loop(const UnicodeString & Path)
{
  std::error_code ec;
  const fs::path link(ToU8(ExcludeTrailingBackslash(Path))), to = fs::canonical(link, ec);
  if (ec) return true;
  const fs::path in = fs::canonical(link.parent_path().empty() ? fs::path(".") : link.parent_path(), ec);
  if (ec) return false;
  auto a = to.begin(), b = in.begin();
  while (a != to.end() && b != in.end() && *a == *b) { ++a; ++b; }
  return a == to.end();
}
bool __fastcall DirectoryExists(const UnicodeString & Dir) { std::error_code ec; return fs::is_directory(ToU8(Dir), ec); }
bool __fastcall FileExists(const UnicodeString & FileName) { std::error_code ec; return fs::exists(ToU8(FileName), ec) && !fs::is_directory(ToU8(FileName), ec); }
bool __fastcall DeleteFile(const UnicodeString & FileName) { std::error_code ec; return fs::remove(ToU8(FileName), ec); }
bool __fastcall RenameFile(const UnicodeString & O, const UnicodeString & N) { std::error_code ec; fs::rename(ToU8(O), ToU8(N), ec); return !ec; }
bool __fastcall RemoveDir(const UnicodeString & Dir) { std::error_code ec; return fs::remove(ToU8(Dir), ec); }
int  __fastcall GetFileAttributes(const wchar_t * FileName)
{ std::error_code ec; UnicodeString fn(FileName); auto st = fs::status(ToU8(fn), ec);
  if (ec || st.type() == fs::file_type::not_found) return -1;
  int a = 0; if (fs::is_directory(st)) a |= faDirectory; return a; }
UnicodeString __fastcall ExpandEnvironmentStrings(const UnicodeString & S) { return S; }
UnicodeString __fastcall GetEnvironmentVariable(const UnicodeString & Name)
{ const char * v = ::getenv(ToU8(Name).c_str()); return v ? FromU8(v) : UnicodeString(); }
bool __fastcall PathIsRelative(const wchar_t * Path) { UnicodeString p(Path); return p.IsEmpty() || (p[1] != L'/' && p[1] != L'\\'); }

//=== FindFirst/Next/Close (std::filesystem) ===
void winscp_stat_to_filetimes(const struct stat & st, FILETIME * creation, FILETIME * access, FILETIME * write);  // WinTime.cpp
namespace {
struct FindState { std::vector<fs::directory_entry> entries; size_t pos = 0; };
std::map<int, FindState *> g_finds; int g_nextHandle = 1;
std::mutex g_findsMtx;   // parallel transfers enumerate local directories from several threads
void Fill(TSearchRec & F, const fs::directory_entry & e)
{
  std::error_code ec;
  F.Name = FromU8(e.path().filename().string());
  F.Attr = e.is_directory(ec) ? faDirectory : 0;
  // Unix convention: a leading dot hides the entry (Windows has an attribute bit for it). The engine
  // reads faHidden for "exclude hidden files" in transfers and synchronization.
  if (F.Name.Length() > 1 && F.Name[1] == L'.' && F.Name != UnicodeString(L"..") && F.Name != UnicodeString(L".")) F.Attr |= faHidden;
  F.Size = e.is_regular_file(ec) ? static_cast<__int64>(e.file_size(ec)) : 0;
  std::memset(&F.FindData, 0, sizeof(F.FindData));
  F.FindData.dwFileAttributes = static_cast<DWORD>(F.Attr);
  // Win32 find data: timestamps + size. TSearchRecSmart::GetLastWriteTime (local side of
  // Synchronize / "newer only") reads ftLastWriteTime, not TimeStamp.
  {
    struct stat st;
    if (::stat(e.path().c_str(), &st) == 0 || ::lstat(e.path().c_str(), &st) == 0)
    {
      winscp_stat_to_filetimes(st, &F.FindData.ftCreationTime, &F.FindData.ftLastAccessTime, &F.FindData.ftLastWriteTime);
      F.FindData.nFileSizeLow = static_cast<DWORD>(static_cast<unsigned long long>(F.Size) & 0xFFFFFFFFULL);
      F.FindData.nFileSizeHigh = static_cast<DWORD>(static_cast<unsigned long long>(F.Size) >> 32);
    }
  }
  // last-write time -> TDateTime (best-effort; file_clock -> system_clock -> local tm).
  auto ftime = fs::last_write_time(e.path(), ec);
  if (!ec)
  {
    auto sctp = std::chrono::time_point_cast<std::chrono::system_clock::duration>(
      ftime - fs::file_time_type::clock::now() + std::chrono::system_clock::now());
    std::time_t tt = std::chrono::system_clock::to_time_t(sctp);
    std::tm lt{}; localtime_r(&tt, &lt);
    F.TimeStamp = EncodeDate(lt.tm_year + 1900, lt.tm_mon + 1, lt.tm_mday) +
                  EncodeTime(lt.tm_hour, lt.tm_min, lt.tm_sec, 0);
  }
}
}
namespace {
// Windows wildcard match of one file name: '*' = any run, '?' = any one character.
bool MaskMatch(const std::u16string & mask, size_t mi, const std::u16string & name, size_t ni)
{
  while (mi < mask.size())
  {
    char16_t m = mask[mi];
    if (m == u'*')
    {
      while (mi < mask.size() && mask[mi] == u'*') ++mi;
      if (mi == mask.size()) return true;
      for (size_t k = ni; k <= name.size(); ++k) if (MaskMatch(mask, mi, name, k)) return true;
      return false;
    }
    if (ni >= name.size()) return false;
    if (m != u'?' && m != name[ni]) return false;
    ++mi; ++ni;
  }
  return ni == name.size();
}
bool FindMaskMatches(const std::u16string & mask, const std::u16string & name)
{
  if (mask == u"*" || mask == u"*.*") return true;            // "*.*" is "everything" on Windows
  if (MaskMatch(mask, 0, name, 0)) return true;
  // "name.*" also matches "name" (no extension), as on Windows
  if (mask.size() > 2 && mask.compare(mask.size() - 2, 2, u".*") == 0)
    return MaskMatch(mask.substr(0, mask.size() - 2), 0, name, 0);
  return false;
}
} // namespace

// FindFirst("<dir>/<name or mask>"): the last path component selects WHAT is returned - one specific
// file, or the entries matching a wildcard mask. (It used to be ignored: every call enumerated the
// whole directory, so a lookup of one file - FileSearchRec - returned whichever entry came first,
// and "does this file exist" was true for any name in a non-empty directory.)
int __fastcall FindFirst(const UnicodeString & Path, int /*Attr*/, TSearchRec & F)
{
  const std::u16string & raw = Path.raw();
  size_t sep = raw.find_last_of(u'/');       // (as in ExtractFilePath: "..\\x" is a name, not a file in the directory above)
  std::u16string dirPart = (sep == std::u16string::npos) ? std::u16string() : raw.substr(0, sep + 1);
  std::u16string mask = (sep == std::u16string::npos) ? raw : raw.substr(sep + 1);
  std::string dirU8 = dirPart.empty() ? std::string(".") : ToU8(UnicodeString(dirPart.c_str(), (int)dirPart.size()));
  std::error_code ec;
  auto * st = new FindState();
  bool wild = (mask.find_first_of(u"*?") != std::u16string::npos);
  // A path that exists as given is that file - even if its name contains '*' or '?'
  // (legal in a Unix file name), which would otherwise be read as a mask.
  {
    struct stat whole;
    const std::string asGiven = ToU8(Path);
    if (!raw.empty() && raw.back() != u'/' && mask != u"*" && mask != u"*.*" && ::lstat(asGiven.c_str(), &whole) == 0)
    {
      st->entries.push_back(fs::directory_entry(fs::path(asGiven), ec));
      { std::lock_guard<std::mutex> lock(g_findsMtx); int h = g_nextHandle++; g_finds[h] = st; F.FindHandle = h; }
      if (FindNext(F) == 0) return 0;
      FindClose(F);
      return ERROR_FILE_NOT_FOUND;
    }
  }
  if (mask.empty())
  {
    delete st; return ERROR_FILE_NOT_FOUND;              // "dir/" names no file (FindFirstFile fails too)
  }
  else if (!wild)
  {
    // one specific entry: no enumeration (also keeps a lookup O(1) in huge directories)
    fs::path p = fs::path(dirU8) / ToU8(UnicodeString(mask.c_str(), (int)mask.size()));
    struct stat sb;
    if (::lstat(p.c_str(), &sb) != 0) { delete st; return ERROR_FILE_NOT_FOUND; }
    st->entries.push_back(fs::directory_entry(p, ec));
  }
  else
  {
    // "*" / "*.*" also return "." and ".." first, as FindFirstFile does. Engine code written for
    // Windows counts on it: a "<dir>\\*" search of an EMPTY directory still succeeds there (see
    // DoRecursiveDeleteFile, which otherwise could not remove an empty directory); every consumer
    // already skips the two entries (IsRealFile).
    if (mask == u"*" || mask == u"*.*")
    {
      std::error_code de;
      if (fs::is_directory(dirU8, de))
      {
        st->entries.push_back(fs::directory_entry(fs::path(dirU8) / ".", de));
        st->entries.push_back(fs::directory_entry(fs::path(dirU8) / "..", de));
      }
    }
    for (auto & e : fs::directory_iterator(dirU8, ec))
    {
      UnicodeString name = FromU8(e.path().filename().string());
      if (FindMaskMatches(mask, name.raw())) st->entries.push_back(e);
    }
    // Delphi returns an OS error code, not -1. A directory that cannot be read is not an empty one: "not found" is no error for the
    // engine, and it was uploaded as empty, and Synchronize found nothing to do.
    if (ec) { const bool gone = (ec == std::errc::no_such_file_or_directory); delete st; return gone ? ERROR_FILE_NOT_FOUND : ERROR_ACCESS_DENIED; }
  }
  { std::lock_guard<std::mutex> lock(g_findsMtx); int h = g_nextHandle++; g_finds[h] = st; F.FindHandle = h; }
  int r = FindNext(F);
  if (r != 0) { FindClose(F); return wild ? r : ERROR_FILE_NOT_FOUND; }
  return 0;
}
int __fastcall FindNext(TSearchRec & F)
{
  // Returns ERROR_NO_MORE_FILES (not -1) at end-of-directory: the engine's FindCheck treats any other
  // non-zero code as a fatal "Error listing directory" (this broke Synchronize's local enumeration).
  FindState * st;
  {
    std::lock_guard<std::mutex> lock(g_findsMtx);
    auto it = g_finds.find(F.FindHandle);
    if (it == g_finds.end()) return ERROR_NO_MORE_FILES;
    st = it->second;                       // a search record is used by one thread at a time
  }
  if (st->pos >= st->entries.size()) return ERROR_NO_MORE_FILES;
  Fill(F, st->entries[st->pos++]);
  return 0;
}
void __fastcall FindClose(TSearchRec & F)
{
  FindState * st = nullptr;
  {
    std::lock_guard<std::mutex> lock(g_findsMtx);
    auto it = g_finds.find(F.FindHandle);
    if (it != g_finds.end()) { st = it->second; g_finds.erase(it); }
  }
  delete st;
  F.FindHandle = -1;
}

//=== misc string ===
// A Delphi "open array": what is passed with it is the index of its last element, not how many there are. (Taken for the length, the last
// character was lost: the line end of PuTTY's messages, so that two of them ran together in the error of a failed login.)
UnicodeString __fastcall UTF8ArrayToString(const char * Str, int High)
{
  if (Str == nullptr || High < 0) return UnicodeString();
  return UTF8ToString(RawByteString(Str, High + 1));
}
UnicodeString __fastcall UTF8ToString(const RawByteString & S)
{
  const std::string & b = S.raw(); std::u16string w;
  for (size_t i = 0; i < b.size(); )
  {
    unsigned char c = b[i];
    unsigned int cp; int n;
    if (c < 0x80) { cp = c; n = 1; }
    else if ((c >> 5) == 0x6) { cp = c & 0x1F; n = 2; }
    else if ((c >> 4) == 0xE) { cp = c & 0x0F; n = 3; }
    else if ((c >> 3) == 0x1E) { cp = c & 0x07; n = 4; }
    else { cp = c; n = 1; }
    // A multi-byte lead must be followed by n-1 continuation bytes (10xxxxxx). If not, this is not
    // UTF-8 (truncated, or a legacy 8-bit encoding): keep the byte as-is (Latin-1) and resync on the
    // next one, rather than swallowing the bytes that follow.
    bool valid = (i + n <= b.size());
    for (int k = 1; valid && k < n; ++k) valid = ((static_cast<unsigned char>(b[i+k]) & 0xC0) == 0x80);
    if (!valid) { cp = c; n = 1; }
    for (int k = 1; k < n; ++k) cp = (cp << 6) | (b[i+k] & 0x3F);
    i += n;
    if (cp < 0x10000) w.push_back(static_cast<char16_t>(cp));
    else { cp -= 0x10000; w.push_back(static_cast<char16_t>(0xD800 + (cp >> 10))); w.push_back(static_cast<char16_t>(0xDC00 + (cp & 0x3FF))); }
  }
  return UnicodeString(w);
}
UnicodeString __fastcall AnsiLowerCase(const UnicodeString & S) { return S.LowerCase(); }
UnicodeString __fastcall AnsiUpperCase(const UnicodeString & S) { return S.UpperCase(); }
UnicodeString __fastcall AnsiReplaceStr(const UnicodeString & Text, const UnicodeString & From, const UnicodeString & To)
{ return ReplaceStr(Text, From, To); }
UnicodeString __fastcall RightStr(const UnicodeString & S, int Count)
{ if (Count >= S.Length()) return S; return S.SubString(S.Length() - Count + 1, Count); }

//=== Win32 stubs ===
HANDLE __fastcall GetCurrentProcess() { return nullptr; }
DWORD __fastcall GetCurrentProcessId() { return static_cast<DWORD>(getpid()); }
HMODULE __fastcall GetModuleHandle(const wchar_t *) { return nullptr; }
HMODULE __fastcall LoadLibrary(const wchar_t *) { return nullptr; }
BOOL  __fastcall FreeLibrary(HMODULE) { return TRUE; }
void * __fastcall GetProcAddress(HMODULE, const char *) { return nullptr; }
// GetLastError() is errno here, so SetLastError must write it. As a no-op it broke every caller that
// reports a condition this way: FileZilla's TLS layer returns "would block" as
// SetLastError(WSAEWOULDBLOCK) + SOCKET_ERROR, the control socket then read a stale errno, took it
// for a real failure and closed the connection - FTPS could never complete its handshake.
void  __fastcall SetLastError(DWORD Error) { errno = static_cast<int>(Error); }
// FileTimeToSystemTime / FileTimeToLocalFileTime / LocalFileTimeToFileTime / SystemTimeToFileTime:
// see WinTime.cpp.
int   __fastcall StrCmpLogicalW(const wchar_t * a, const wchar_t * b) { return UnicodeString(a).CompareIC(UnicodeString(b)); }
void  __fastcall CoTaskMemFree(void *) {}

//=== TEncoding ===
static TEncoding g_utf8, g_ansi;
TEncoding * TEncoding::UTF8 = &g_utf8;
TEncoding * TEncoding::ANSI = &g_ansi;
TEncoding * TEncoding::Default = &g_utf8;
RawByteString __fastcall TEncoding::GetBytes(const UnicodeString & S) { return RawByteString(UTF8String(S).c_str()); }
UnicodeString __fastcall TEncoding::GetString(const RawByteString & B) { return UTF8ToString(B); }
UnicodeString __fastcall TEncoding::GetString(const System::DynamicArray<System::Byte> & B)
{ RawByteString r; for (int i = 0; i < const_cast<System::DynamicArray<System::Byte>&>(B).Length; ++i) r.raw().push_back((char)const_cast<System::DynamicArray<System::Byte>&>(B)[i]); return UTF8ToString(r); }

//=== TDateTime string helpers + date consts + global FormatSettings ===
const TDateTime MinDateTime = TDateTime(-657434.0);
const TDateTime MaxDateTime = TDateTime(2958465.99999);
TFormatSettings FormatSettings;
UnicodeString __fastcall TDateTime::DateString() const
{ Word y,m,d; ::DecodeDate(*this,y,m,d); return Format(L"%.4d-%.2d-%.2d", ARRAYOFCONST(((int)y,(int)m,(int)d))); }
UnicodeString __fastcall TDateTime::TimeString() const
{ Word h,mi,s,ms; ::DecodeTime(*this,h,mi,s,ms); return Format(L"%.2d:%.2d:%.2d", ARRAYOFCONST(((int)h,(int)mi,(int)s))); }
UnicodeString __fastcall TDateTime::DateTimeString() const { return DateString() + UnicodeString(L" ") + TimeString(); }
UnicodeString __fastcall TDateTime::FormatString(const UnicodeString &) const { return DateTimeString(); }

//=== Base64 (Soap.EncdDecd) ===
static const char B64[] = "ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789+/";
UnicodeString __fastcall EncodeBase64(const void * Data, int Size)
{
  const unsigned char * p = static_cast<const unsigned char *>(Data);
  std::string r;
  for (int i = 0; i < Size; i += 3)
  {
    int n = (p[i] << 16) | ((i+1 < Size ? p[i+1] : 0) << 8) | (i+2 < Size ? p[i+2] : 0);
    r.push_back(B64[(n >> 18) & 63]); r.push_back(B64[(n >> 12) & 63]);
    r.push_back(i+1 < Size ? B64[(n >> 6) & 63] : '=');
    r.push_back(i+2 < Size ? B64[n & 63] : '=');
  }
  return UnicodeString(r.c_str());
}
System::DynamicArray<System::Byte> __fastcall DecodeBase64(const UnicodeString & S)
{
  auto val = [](char c) -> int {
    if (c >= 'A' && c <= 'Z') return c - 'A';
    if (c >= 'a' && c <= 'z') return c - 'a' + 26;
    if (c >= '0' && c <= '9') return c - '0' + 52;
    if (c == '+') return 62; if (c == '/') return 63; return -1; };
  std::string in; for (char16_t c : S.raw()) if (c != u'\n' && c != u'\r' && c != u'=') in.push_back((char)c);
  std::string out;
  for (size_t i = 0; i + 1 < in.size(); )
  {
    int a = val(in[i++]), b = val(in[i++]);
    int c = (i < in.size()) ? val(in[i++]) : -1;
    int d = (i < in.size()) ? val(in[i++]) : -1;
    out.push_back((char)((a << 2) | (b >> 4)));
    if (c >= 0) out.push_back((char)(((b & 15) << 4) | (c >> 2)));
    if (d >= 0) out.push_back((char)(((c & 3) << 6) | d));
  }
  System::DynamicArray<System::Byte> r((int)out.size());
  for (size_t i = 0; i < out.size(); ++i) r[(int)i] = (System::Byte)out[i];
  return r;
}

//=== TPath ===
UnicodeString __fastcall TPath::GetTempPath() { const char * t = ::getenv("TMPDIR"); return FromU8(t ? t : "/tmp"); }
UnicodeString __fastcall TPath::Combine(const UnicodeString & A, const UnicodeString & B)
{ return A.IsEmpty() ? B : IncludeTrailingBackslash(A) + B; }       // (a name without a directory is one in the current directory, not in "/")
UnicodeString __fastcall TPath::GetFileName(const UnicodeString & P)
{ return ExtractFileName(P); }
UnicodeString __fastcall TPath::GetDirectoryName(const UnicodeString & P) { return ExtractFileDir(P); }
UnicodeString __fastcall TPath::GetExtension(const UnicodeString & P)
{ int p = P.LastDelimiter(UnicodeString(L"./")); return (p > 0 && P[p] == L'.') ? P.SubString(p, P.Length()) : UnicodeString(); }
bool __fastcall TPath::IsDriveRooted(const UnicodeString & P)
{ // POSIX: rooted == absolute (leading '/'); also accept Windows "X:\" so config paths round-trip.
  if (P.Length() >= 1 && (P[1] == L'/' || P[1] == L'\\')) return true;
  return (P.Length() >= 2 && P[2] == L':'); }

double __fastcall StrToFloat(const UnicodeString & S)
{ std::string s = ToU8(S); for (auto & c : s) if (c == ',') c = '.'; return std::strtod(s.c_str(), nullptr); }
double __fastcall StrToFloatDef(const UnicodeString & S, double Default)
{ if (S.IsEmpty()) return Default; try { return StrToFloat(S); } catch (...) { return Default; } }
TDateTime __fastcall StrToDateTime(const UnicodeString &)
{ return TDateTime(); }  // TODO: parse Delphi date/time text; config datetime reads stub to 0 for now

int __fastcall FileGetAttr(const UnicodeString & FileName)
{ std::error_code ec; auto st = fs::status(ToU8(FileName), ec); if (ec) return -1;
  int a = 0; if (fs::is_directory(st)) a |= faDirectory;
  if ((st.permissions() & fs::perms::owner_write) == fs::perms::none) a |= faReadOnly; return a; }
int __fastcall FileSetAttr(const UnicodeString & FileName, int Attr)
{ std::error_code ec; auto p = fs::path(ToU8(FileName)); auto perms = fs::status(p, ec).permissions();
  if (ec) return -1;
  if (Attr & faReadOnly) perms &= ~(fs::perms::owner_write | fs::perms::group_write | fs::perms::others_write);
  else perms |= fs::perms::owner_write;
  fs::permissions(p, perms, ec); return ec ? -1 : 0; }
bool __fastcall ForceDirectories(const UnicodeString & Dir)
{ if (Dir.IsEmpty()) return false; std::error_code ec; fs::create_directories(ToU8(Dir), ec);
  return !ec || fs::is_directory(ToU8(Dir), ec); }
UnicodeString __fastcall ExpandUNCFileName(const UnicodeString & FileName) { return ExpandFileName(FileName); }
BOOL __fastcall SetFileAttributes(const wchar_t * FileName, DWORD Attributes)
{ return FileSetAttr(UnicodeString(FileName), (Attributes & FILE_ATTRIBUTE_READONLY) ? faReadOnly : 0) == 0 ? TRUE : FALSE; }

long __fastcall RegSetValueEx(HKEY, const wchar_t *, DWORD, DWORD, const void *, DWORD) { return ERROR_ACCESS_DENIED; }
long __fastcall RegQueryValueEx(HKEY, const wchar_t *, DWORD *, DWORD *, void *, DWORD *) { return ERROR_FILE_NOT_FOUND; }

UnicodeString __fastcall TFile::ReadAllText(const UnicodeString & FileName)
{
  std::FILE * f = std::fopen(ToU8(FileName).c_str(), "rb");
  if (!f) return UnicodeString();
  std::string all; char buf[8192]; size_t n;
  while ((n = std::fread(buf, 1, sizeof(buf), f)) > 0) all.append(buf, n);
  std::fclose(f);
  if (all.size() >= 3 && (unsigned char)all[0] == 0xEF && (unsigned char)all[1] == 0xBB && (unsigned char)all[2] == 0xBF)
    all.erase(0, 3);
  return FromU8(all);
}
void __fastcall TFile::WriteAllText(const UnicodeString & FileName, const UnicodeString & Content)
{
  std::FILE * f = std::fopen(ToU8(FileName).c_str(), "wb");
  if (!f) return;
  std::string s = ToU8(Content);
  if (!s.empty()) std::fwrite(s.data(), 1, s.size(), f);
  std::fclose(f);
}

const UnicodeString CmdLine = ParamStr(0);
BOOL __fastcall GetUserNameEx(int, wchar_t * Buffer, DWORD * Size)
{
  UnicodeString u = GetEnvironmentVariable(UnicodeString(L"USER"));
  if (u.IsEmpty()) u = UnicodeString(L"user");
  if (Buffer && Size && (DWORD)(u.Length() + 1) <= *Size)
  { for (int i = 1; i <= u.Length(); ++i) Buffer[i - 1] = (wchar_t)u[i]; Buffer[u.Length()] = 0;
    *Size = (DWORD)u.Length(); return TRUE; }
  if (Size) *Size = (DWORD)(u.Length() + 1);
  return FALSE;
}
SIZE_T __fastcall VirtualQuery(const void *, struct MEMORY_BASIC_INFORMATION *, SIZE_T) { return 0; }

DWORD __fastcall GetFileSize(HANDLE Handle, DWORD * SizeHigh)
{
  int fd = static_cast<int>(reinterpret_cast<intptr_t>(Handle));
  struct stat st;
  if (::fstat(fd, &st) != 0) return INVALID_FILE_SIZE;
  unsigned long long sz = static_cast<unsigned long long>(st.st_size);
  if (SizeHigh) *SizeHigh = static_cast<DWORD>(sz >> 32);
  return static_cast<DWORD>(sz & 0xFFFFFFFFu);
}

UnicodeString __fastcall ParamStr(int Index)
{ // Index 0 = executable path; other indices = argv (not tracked yet -> empty).
  if (Index == 0)
  {
#ifdef __APPLE__
    uint32_t size = 0; _NSGetExecutablePath(nullptr, &size);
    std::vector<char> buf(size); if (_NSGetExecutablePath(buf.data(), &size) == 0) return FromU8(buf.data());
#elif defined(__linux__)
    std::error_code ec; auto p = fs::read_symlink("/proc/self/exe", ec); if (!ec) return FromU8(p.string());
#endif
  }
  return UnicodeString();
}

int __fastcall TEncoding::GetBufferEncoding(const System::DynamicArray<System::Byte> & Buffer, TEncoding *& E, TEncoding * Default)
{
  E = Default ? Default : TEncoding::UTF8;
  System::DynamicArray<System::Byte> & B = const_cast<System::DynamicArray<System::Byte> &>(Buffer);
  return (B.Length >= 3 && B[0] == 0xEF && B[1] == 0xBB && B[2] == 0xBF) ? 3 : 0;    // the UTF-8 mark is not text
}
UnicodeString __fastcall TEncoding::GetString(const System::DynamicArray<System::Byte> & B, int Offset, int Count)
{ RawByteString r; for (int i = 0; i < Count; ++i) r.raw().push_back((char)const_cast<System::DynamicArray<System::Byte>&>(B)[Offset + i]); return UTF8ToString(r); }

//=== Delphi exception introspection (stubs) ===
TObject * __fastcall ExceptObject() { return nullptr; }
void *    __fastcall ExceptAddr() { return nullptr; }

//=== remaining Win32 stubs (Windows-only code paths; mac-appropriate no-ops) ===
DWORD __fastcall GetTempPathW(DWORD, wchar_t *) { return 0; }
int   __fastcall GetUserDefaultLCID() { return 0; }
int   __fastcall lstrcmp(const wchar_t * a, const wchar_t * b) { return UnicodeString(a).Compare(UnicodeString(b)); }
int   __fastcall lstrcmpi(const wchar_t * a, const wchar_t * b) { return UnicodeString(a).CompareIC(UnicodeString(b)); }
const wchar_t * __fastcall PathSkipRoot(const wchar_t * Path) { return Path; }
bool __fastcall FileGetSymLinkTarget(const UnicodeString & FileName, UnicodeString & Target)
{ std::error_code ec; auto t = fs::read_symlink(ToU8(FileName), ec); if (ec) return false; Target = FromU8(t.string()); return true; }
HANDLE __fastcall CreateFile(const wchar_t * FileName, DWORD Access, DWORD /*Share*/, void * /*Sec*/,
                             DWORD Disposition, DWORD Flags, HANDLE /*Template*/)
{
  int flags = 0;
  bool rd = (Access & GENERIC_READ) != 0, wr = (Access & GENERIC_WRITE) != 0;
  if (rd && wr) flags = O_RDWR; else if (wr) flags = O_WRONLY; else flags = O_RDONLY;
  switch (Disposition)
  {
    case CREATE_NEW:    flags |= O_CREAT | O_EXCL; break;
    case CREATE_ALWAYS: flags |= O_CREAT | O_TRUNC; break;
    case OPEN_ALWAYS:   flags |= O_CREAT; break;
    case OPEN_EXISTING: default: break;
  }
  int fd = ::open(ToU8(UnicodeString(FileName)).c_str(), flags, 0644);
  if (fd < 0) { SetLastError((DWORD)errno); return INVALID_HANDLE_VALUE; }
  // FILE_FLAG_DELETE_ON_CLOSE: POSIX equivalent is unlinking the open file right away (the engine's
  // IsDirectoryWriteable probe relies on it; without this every probe left a wscp_*.tmp behind).
  if ((Flags & FILE_FLAG_DELETE_ON_CLOSE) != 0) ::unlink(ToU8(UnicodeString(FileName)).c_str());
  return reinterpret_cast<HANDLE>((intptr_t)fd);   // fd packed in a HANDLE (see FileSeek/TSafeHandleStream)
}
// Our HANDLE already IS the fd (packed via intptr_t), so _open_osfhandle just unpacks it.
int __fastcall _open_osfhandle(intptr_t Handle, int /*Flags*/) { return static_cast<int>(Handle); }
int __fastcall _close(int FD) { return ::close(FD); }
DWORD __fastcall SetFilePointer(HANDLE h, long DistLow, long * DistHigh, DWORD MoveMethod)
{
  int whence = (MoveMethod == FILE_CURRENT) ? SEEK_CUR : (MoveMethod == FILE_END) ? SEEK_END : SEEK_SET;
  off_t off = DistLow;
  if (DistHigh != nullptr) off |= (static_cast<off_t>(*DistHigh) << 32);
  off_t r = ::lseek(static_cast<int>(reinterpret_cast<intptr_t>(h)), off, whence);
  if (r < 0) { SetLastError((DWORD)errno); return INVALID_SET_FILE_POINTER; }
  if (DistHigh != nullptr) *DistHigh = static_cast<long>(r >> 32);
  return static_cast<DWORD>(r & 0xFFFFFFFF);
}
HANDLE __fastcall CreateToolhelp32Snapshot(DWORD, DWORD) { return INVALID_HANDLE_VALUE; }
HANDLE __fastcall OpenProcess(DWORD, BOOL, DWORD) { return nullptr; }
BOOL  __fastcall Process32First(HANDLE, PROCESSENTRY32 *) { return FALSE; }
BOOL  __fastcall Process32Next(HANDLE, PROCESSENTRY32 *) { return FALSE; }
int   __fastcall SHFileOperation(SHFILEOPSTRUCT *) { return 1; }
long  __fastcall SHGetFolderPath(HWND, int CSIdl, HANDLE, DWORD, wchar_t * Path)
{
  if (Path == nullptr) return -1;
  const char * home = ::getenv("HOME"); if (home == nullptr) home = "/tmp";
  std::string p(home);
  switch (CSIdl)
  {
    case 0x001a: /*CSIDL_APPDATA*/        case 0x001c: /*CSIDL_LOCAL_APPDATA*/
      p += "/.config"; break;
    case 0x0005: /*CSIDL_PERSONAL*/       p += "/Documents"; break;
    case 0x0010: /*CSIDL_DESKTOPDIRECTORY*/ p += "/Desktop"; break;
    case 0x0028: /*CSIDL_PROFILE*/        break;                 // $HOME
    case 0x0023: /*CSIDL_COMMON_APPDATA*/ case 0x002e: /*CSIDL_COMMON_DOCUMENTS*/
      p += "/.config"; break;
    default: break;                                              // $HOME
  }
  std::error_code ec; fs::create_directories(p, ec);             // ensure it exists/writable
  UnicodeString u = FromU8(p);
  int n = u.Length(); if (n > 2 * 260) n = 2 * 260;
  for (int i = 0; i < n; ++i) Path[i] = (wchar_t)u[i + 1];
  Path[n] = 0;
  return 0; /*S_OK*/
}
BOOL  __fastcall GetProductInfo(DWORD, DWORD, DWORD, DWORD, DWORD *) { return FALSE; }
DWORD __fastcall GetModuleFileNameEx(HANDLE, HMODULE, wchar_t *, DWORD) { return 0; }
BOOL  __fastcall EnumProcessModules(HANDLE, HMODULE *, DWORD, DWORD * Needed) { if (Needed) *Needed = 0; return FALSE; }
BOOL  __fastcall IsWow64Process(HANDLE, BOOL * w) { if (w) *w = FALSE; return TRUE; }
void  __fastcall GlobalFree(void *) {}
long  __fastcall FindMimeFromData(void *, const wchar_t *, void *, DWORD, const wchar_t *, DWORD, wchar_t **, DWORD) { return -1; }
// The texts are in one table, whatever the module. (Common.cpp's LoadStr with a length comes here, for the long helps of the script commands.)
int   __fastcall LoadString(HINSTANCE, UINT Id, wchar_t * Buffer, int Max)
{
  const UnicodeString Text = ::LoadStr(static_cast<int>(Id));
  const int Len = std::min(Text.Length(), Max - 1);
  if (Len <= 0) return 0;
  for (int i = 0; i < Len; i++) Buffer[i] = Text[i + 1];
  Buffer[Len] = 0;
  return Len;
}

DWORD __fastcall GetTempPath(DWORD, wchar_t * buf) { if (buf) buf[0] = 0; return 0; }
BOOL  __fastcall GetCPInfoEx(UINT, DWORD, CPINFOEX * info) { if (info) info->MaxCharSize = 1; return TRUE; }
std::FILE * __fastcall _wfopen(const wchar_t * Path, const wchar_t * Mode)
{ return ::fopen(ToU8(UnicodeString(Path)).c_str(), ToU8(UnicodeString(Mode)).c_str()); }
// The session log and the XML log (SessionInfo.cpp calls this instead of _wfopen, see native/core/CMakeLists.txt): names of hosts,
// users and files, and passwords if the user wants them there. So the file is the user's alone, whatever the umask, and a link
// somebody else put in its place (/tmp) is not followed. "Overwrite" empties the file only when nobody is writing to it: a second
// tab, a parallel connection or a second window of the same site adds to it instead of destroying what the first one writes.
std::FILE * __fastcall winscp_log_fopen(const wchar_t * Path, const wchar_t * Mode)
{
  const std::string Name = ToU8(UnicodeString(Path));
  // (O_NONBLOCK: a pipe without a reader must not stop the session)
  const int Fd = ::open(Name.c_str(), O_WRONLY | O_APPEND | O_CREAT | O_NOFOLLOW | O_NONBLOCK | O_CLOEXEC, 0600);
  if (Fd < 0) return nullptr;
  struct stat St;
  int Error = 0;
  if (::fstat(Fd, &St) != 0) Error = errno;
  else if (!S_ISREG(St.st_mode)) Error = EINVAL;
  else if (St.st_uid != ::geteuid()) Error = EPERM;
  else if (((St.st_mode & 077) != 0) && (::fchmod(Fd, 0600) != 0)) Error = errno;
  if ((Error == 0) && (Mode[0] == L'w') && ((::flock(Fd, LOCK_EX | LOCK_NB) == 0) || (errno != EWOULDBLOCK)) && (::ftruncate(Fd, 0) != 0)) Error = errno;
  std::FILE * Result = nullptr;
  if (Error == 0)
  {
    ::flock(Fd, LOCK_SH | LOCK_NB);         // "in use", until it is closed
    Result = ::fdopen(Fd, "a");
    if (Result == nullptr) Error = errno;
  }
  if (Result == nullptr) { ::close(Fd); errno = Error; }
  return Result;
}

//=== additional bodies (overload/signature matches for Common.cpp) ===
UnicodeString __fastcall ExtractFileName(const UnicodeString & FileName)
{ int p = FileName.LastDelimiter(UnicodeString(L"/")); return (p > 0) ? FileName.SubString(p + 1, FileName.Length()) : FileName; }
UnicodeString __fastcall ExtractFileExt(const UnicodeString & FileName)
{ int p = FileName.LastDelimiter(UnicodeString(L"./")); return (p > 0 && FileName[p] == L'.') ? FileName.SubString(p, FileName.Length()) : UnicodeString(); }
DWORD __fastcall ExpandEnvironmentStrings(const wchar_t * Src, wchar_t * Dst, DWORD Size)
{ UnicodeString r = ExpandEnvironmentStrings(UnicodeString(Src));
  DWORD n = static_cast<DWORD>(r.Length()) + 1;
  if (Dst && Size >= n) { for (int i = 1; i <= r.Length(); ++i) Dst[i-1] = static_cast<wchar_t>(r[i]); Dst[r.Length()] = 0; }
  return n; }
bool __fastcall TryStrToDateTime(const UnicodeString & S, TDateTime & V, const TFormatSettings &)
{ return TryStrToDateTime(S, V); }
int __fastcall ExceptionErrorMessage(TObject *, void *, wchar_t * Buffer, int Len)
{ if (Buffer && Len > 0) Buffer[0] = 0; return 0; }

const TTimeSpan TTimeSpan::Zero;

UnicodeString __fastcall DateTimeToStr(const TDateTime & DT) { return DT.DateTimeString(); }
UnicodeString __fastcall DateToStr(const TDateTime & DT) { return DT.DateString(); }
UnicodeString __fastcall TimeToStr(const TDateTime & DT) { return DT.TimeString(); }

void __fastcall TDateTime::DecodeDate(Word * Y, Word * M, Word * D) const
{ long days; double f; Split(*this, days, f); int y, m, d; SerialToDate(days, y, m, d);
  if (Y) *Y = (Word)y; if (M) *M = (Word)m; if (D) *D = (Word)d; }
void __fastcall TDateTime::DecodeTime(Word * H, Word * M, Word * S, Word * MS) const
{ long days; double f; Split(*this, days, f);
  __int64 ms = (__int64)std::llround(f * MSecsPerDay);
  if (MS) *MS = (Word)(ms % 1000); ms /= 1000; if (S) *S = (Word)(ms % 60); ms /= 60;
  if (M) *M = (Word)(ms % 60); if (H) *H = (Word)(ms / 60); }

// No real PE version resource on the native port — synthesize a VS_FIXEDFILEINFO so the engine's
// version queries succeed. The info block buffer simply IS a VS_FIXEDFILEINFO; VerQueryValue("\\")
// returns it. Other sub-queries (translations/strings) report absent.
#define WINSCP_NATIVE_FILEVER_MS ((6u << 16) | 3u)   /* 6.3.x.x */
#define WINSCP_NATIVE_FILEVER_LS (0u)
DWORD __fastcall GetFileVersionInfoSize(const wchar_t *, DWORD * h)
{ if (h) *h = 0; return (DWORD)sizeof(VS_FIXEDFILEINFO); }
BOOL  __fastcall GetFileVersionInfo(const wchar_t *, DWORD, DWORD, void * data)
{
  if (data == nullptr) return FALSE;
  VS_FIXEDFILEINFO * fi = static_cast<VS_FIXEDFILEINFO *>(data);
  *fi = VS_FIXEDFILEINFO{};
  fi->dwSignature = 0xFEEF04BDu;
  fi->dwStrucVersion = 0x00010000u;
  fi->dwFileVersionMS = WINSCP_NATIVE_FILEVER_MS; fi->dwFileVersionLS = WINSCP_NATIVE_FILEVER_LS;
  fi->dwProductVersionMS = WINSCP_NATIVE_FILEVER_MS; fi->dwProductVersionLS = WINSCP_NATIVE_FILEVER_LS;
  return TRUE;
}
BOOL  __fastcall VerQueryValue(const void * block, const wchar_t * sub, void ** v, UINT * l)
{
  if (block == nullptr || sub == nullptr) { if (v) *v = nullptr; if (l) *l = 0; return FALSE; }
  UnicodeString Sub(sub);
  // "\\" -> the fixed file info block itself.
  if (Sub == UnicodeString(L"\\"))
  { if (v) *v = const_cast<void *>(block); if (l) *l = (UINT)sizeof(VS_FIXEDFILEINFO); return TRUE; }
  // "\\VarFileInfo\\Translation" -> one {langid=0x0409 (en-US), charset=0x04E4 (1252)} entry.
  if (Sub == UnicodeString(L"\\VarFileInfo\\Translation"))
  { static unsigned short Trans[2] = { 0x0409, 0x04E4 };
    if (v) *v = Trans; if (l) *l = (UINT)sizeof(Trans); return TRUE; }
  // "\\StringFileInfo\\<lang><cs>\\<Key>" -> a synthesized default for the key.
  if (StartsStr(UnicodeString(L"\\StringFileInfo\\"), Sub))
  {
    int p = Sub.LastDelimiter(UnicodeString(L"\\"));
    UnicodeString Key = (p > 0) ? Sub.SubString(p + 1, Sub.Length() - p) : UnicodeString();
    static wchar_t Buf[64];
    UnicodeString Val;
    if (SameText(Key, L"ReleaseType")) Val = L"stable";
    else if (Key.Pos(L"Version") > 0) Val = L"6.3.0.0";
    else if (SameText(Key, L"CompanyName")) Val = L"Martin Prikryl";
    else if (SameText(Key, L"ProductName")) Val = L"WinSCP";
    else Val = L"WinSCP";
    int n = (Val.Length() < 63) ? Val.Length() : 63;
    for (int i = 0; i < n; ++i) Buf[i] = (wchar_t)Val[i + 1];
    Buf[n] = 0;
    if (v) *v = Buf; if (l) *l = (UINT)n;
    return TRUE;
  }
  if (v) *v = nullptr; if (l) *l = 0; return FALSE;
}
// Delphi Random(Range): uniform in [0, Range). (Was a constant 0: the engine's "randomized" tunnel
// port selection always started at the same port.)
void  __fastcall Randomize() {}
int   __fastcall Random(int Range)
{
  if (Range <= 0) return 0;
  static thread_local std::mt19937 gen{std::random_device{}()};
  return std::uniform_int_distribution<int>(0, Range - 1)(gen);
}
UnicodeString __fastcall StripHotkey(const UnicodeString & S)
{ UnicodeString r; for (int i = 1; i <= S.Length(); ++i) if (S[i] != L'&') r += UnicodeString(S[i], 1); return r; }

#include <chrono>
// Milliseconds on the monotonic clock (time since boot on macOS/Linux), as on Windows - NOT since
// this process started. The engine's transfer speed limiter keys its per-second budget on
// GetTickCount()/1000 and treats second 0 as "not started yet" (TFileOperationProgressType::
// ClearTransfer sets FLastSecond = 0): counting from process start, a transfer in the program's
// first second ran with an uninitialized budget, i.e. unthrottled.
DWORD __fastcall GetTickCount()
{ using namespace std::chrono;
  // ...and 32 bits wide, wrapping like the Win32 one: the engine keeps tick values in `unsigned int`.
  return (DWORD)(unsigned int)duration_cast<milliseconds>(steady_clock::now().time_since_epoch()).count(); }
int   __fastcall CompareValue(int A, int B) { return (A < B) ? -1 : (A > B ? 1 : 0); }
__int64 __fastcall CompareValue(__int64 A, __int64 B) { return (A < B) ? -1 : (A > B ? 1 : 0); }
double __fastcall CompareValue(double A, double B) { return (A < B) ? -1 : (A > B ? 1 : 0); }
int   random(int Range) { return Random(Range); }
DWORD __fastcall SHGetFileInfo(const wchar_t *, DWORD, TSHFileInfoW *, UINT, UINT) { return 0; }

void  __fastcall Sleep(DWORD ms) { struct timespec ts{ms/1000, (long)(ms%1000)*1000000L}; nanosleep(&ts, nullptr); }
DWORD __fastcall SleepEx(DWORD ms, BOOL) { Sleep(ms); return 0; }

UnicodeString __fastcall SysErrorMessage(int ErrorCode) { return UnicodeString(::strerror(ErrorCode)); }
DWORD __fastcall GetLastError() { return (DWORD)errno; }

long  __fastcall CoInitialize(void *) { return 0; }
long  __fastcall CoInitializeEx(void *, DWORD) { return 0; }
void  __fastcall CoUninitialize() {}

// GetFileTime / SetFileTime: see WinTime.cpp.
