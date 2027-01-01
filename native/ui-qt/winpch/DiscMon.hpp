//---------------------------------------------------------------------------
// DiscMon.hpp — stands in for WinSCP's Delphi component of this name (source/packages/my/DiscMon.pas), for SynchronizeController.cpp: tells
// when something changes in the watched directories. Like the window "Keep up to Date" (keepuptodate.cpp) it looks at them once a second: that
// is the same on every system, and sees a file that is rewritten in place.
//---------------------------------------------------------------------------
#ifndef WINSCP_UIQT_DISCMON_HPP
#define WINSCP_UIQT_DISCMON_HPP
#include <Classes.hpp>
#include <chrono>
#include <filesystem>
#include <functional>
#include <map>
#include <set>
#include <string>
#include <vector>

class TComponent : public TObject {};
typedef std::function<void()> TThreadMethod;
enum TMonitorFilter { moFilename, moDirName, moLastWrite };
struct TMonitorFilters { TMonitorFilters & operator<<(TMonitorFilter) { return *this; } };

namespace Discmon
{
class TDiscMonitor : public TObject
{
public:
  explicit TDiscMonitor(TComponent *) { Current = this; }
  ~TDiscMonitor() { if (Current == this) Current = nullptr; }

  bool SubTree = false, Active = false;
  TMonitorFilters Filters;
  int MaxDirectories = 0;
  unsigned int ChangeDelay = 500;
  std::function<void(TObject *, int & MaxDirectories)> OnTooManyDirectories;
  std::function<void(TObject *, int Directories)> OnDirectoriesChange;
  std::function<void(TObject *, const UnicodeString Directory, bool & Add)> OnFilter;
  std::function<void(TObject *, const UnicodeString Directory, bool & SubdirsChanged)> OnChange;
  std::function<void(TObject *, const UnicodeString Directory, const UnicodeString ErrorStr)> OnInvalid;
  std::function<void(TObject *, TThreadMethod)> OnSynchronize;
  struct TDirectories { int Count = 0; } FDirectories, * Directories = &FDirectories;

  void AddDirectory(const UnicodeString & Directory, bool WithSubdirectories)
  {
    Root = U8(Directory); while (Root.size() > 1 && Root.back() == '/') Root.pop_back();
    Recurse = WithSubdirectories;
    Seen.clear(); Scan(Root, Seen); Count();
  }
  void Open() { Active = true; }
  void Close() { Active = false; }

  // To be called all the time; does something once a second
  static void Poll() { if (Current != nullptr) Current->Look(); }

private:
  struct TEntry { bool Dir; std::uintmax_t Size; std::filesystem::file_time_type Time; bool operator==(const TEntry & o) const { return Dir == o.Dir && (Dir || (Size == o.Size && Time == o.Time)); } };
  typedef std::map<std::string, TEntry> TListing;
  typedef std::map<std::string, TListing> TTree;
  static inline TDiscMonitor * Current = nullptr;
  std::string Root; bool Recurse = false, Looking = false; TTree Seen;
  std::chrono::steady_clock::time_point Next;

  static std::string U8(const UnicodeString & S) { return std::string(UTF8String(S).c_str()); }
  static UnicodeString W(const std::string & S) { return UTF8ToString(RawByteString(S.c_str())); }
  void Count()
  {
    FDirectories.Count = static_cast<int>(Seen.size());
    // (no limit: nothing is opened for a directory. The question is asked so that the user can stop it.)
  }
  bool Wanted(const std::string & Dir) { bool Add = true; if (OnFilter) OnFilter(this, W(Dir), Add); return Add; }
  static bool List(const std::string & Dir, TListing & L, std::error_code & Ec)
  {
    for (std::filesystem::directory_iterator I(Dir, Ec), End; !Ec && I != End; I.increment(Ec))
    {
      std::error_code E1;
      TEntry E{ I->is_directory(E1) && !I->is_symlink(E1), 0, {} };
      // (a file that goes away in this moment is seen as changed the next time)
      if (!E.Dir) { std::error_code E2, E3; E.Size = std::filesystem::file_size(I->path(), E2); E.Time = std::filesystem::last_write_time(I->path(), E3); if (E2 && E3) continue; }
      L[I->path().filename().string()] = E;
    }
    return !Ec;
  }
  void Scan(const std::string & Dir, TTree & Tree)
  {
    std::error_code Ec; TListing L;
    if (!List(Dir, L, Ec) && Dir != Root) return;
    if (Recurse) for (const auto & E : L) if (E.second.Dir) { const std::string Sub = (Dir == "/" ? "" : Dir) + "/" + E.first; if (Wanted(Sub)) Scan(Sub, Tree); }
    Tree[Dir] = std::move(L);
  }
  void Look()
  {
    const auto Now = std::chrono::steady_clock::now();
    if (!Active || Looking || Now < Next) return;
    Looking = true;
    struct TDone { bool & L; ~TDone() { L = false; } } Done{ Looking };
    Next = Now + std::chrono::milliseconds(1000);
    std::error_code Ec;
    if (!std::filesystem::is_directory(Root, Ec))
    {
      Active = false;
      if (OnInvalid) OnInvalid(this, W(Root), W(Ec ? Ec.message() : std::string()));
      return;
    }
    TTree Fresh; Scan(Root, Fresh);
    bool Changed = false;
    for (const auto & D : Fresh) { const auto Was = Seen.find(D.first); Changed = Changed || Was == Seen.end() || !(Was->second == D.second); }
    if (!Changed) { if (Fresh.size() != Seen.size()) { Seen = std::move(Fresh); Count(); } return; }
    // Something is being written: wait until it is not any more, for as long as the changes come in quick succession
    for (int I = 0; I < 20; I++)
    {
      std::this_thread::sleep_for(std::chrono::milliseconds(ChangeDelay));
      TTree Again; Scan(Root, Again);
      const bool Same = Again == Fresh;
      Fresh = std::move(Again);
      if (Same) break;
    }
    // What is there NOW is what is remembered: what changes while it is uploaded is a change for the next time.
    TTree Before = std::move(Seen);
    Seen = Fresh;
    const int Directories = FDirectories.Count;
    Count();
    for (const auto & D : Fresh)
    {
      const auto Was = Before.find(D.first);
      if (Was != Before.end() && Was->second == D.second) continue;
      // (One that is new has gone up with the one it is in - unless the server had it still: deleted and made again, as by a build. So these are
      // looked at, too; the one above comes first.)
      bool SubdirsChanged = false;
      if (Active && OnChange) OnChange(this, W(D.first), SubdirsChanged);
      if (!Active) return;
    }
    if (FDirectories.Count != Directories && OnDirectoriesChange) OnDirectoriesChange(this, FDirectories.Count);
  }
};
}
using Discmon::TDiscMonitor;
#endif
