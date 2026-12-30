//---------------------------------------------------------------------------
// rclonefs.cpp - see rclonefs.h.
//
// A site's host name is the name of a "remote" in rclone's configuration; paths start at its root. Everything is asked of the one
// rclone process of the application (native/rclone). A transfer is one job of it: rclone reads the local file itself, checks size and
// checksum of what has arrived, and reports the end only then - so moving a file deletes the source only when the target is whole.
//
// What is there already is never touched before the new contents are complete. Clouds do that by themselves, for others rclone uses a
// temporary name - except for WebDAV, where a transfer that is cut off leaves half a file under the name of the old one: there it is
// done here (TransferName).
//---------------------------------------------------------------------------
#include <CorePCH.h>
#pragma hdrstop

#include "Terminal.h"
#include "FileSystems.h"
#include "TextsCore.h"
#include "Interface.h"
#include "rclonefs.h"
#include "../rclone/rclonedaemon.h"

#include <atomic>
#include <cerrno>
#include <cstdio>
#include <map>
#include <memory>
#include <mutex>
#include <random>
#include <string>
#include <climits>
#include <fcntl.h>
#include <sys/stat.h>
#include <unistd.h>

using rclone::Json;

namespace {

#define FILE_OPERATION_LOOP_TERMINAL FTerminal

std::string (*g_text)(const char *) = nullptr;
std::string T(const char * english, const std::string & a = std::string())
{
  std::string t = g_text != nullptr ? g_text(english) : std::string(english);
  const size_t i = t.find("%1");
  if (i != std::string::npos) t.replace(i, 2, a);
  return t;
}
std::string ToU8(const UnicodeString & s) { const UTF8String u(s); return std::string(u.c_str(), u.Length()); }
UnicodeString FromU8(const std::string & s) { return UTF8ToString(RawByteString(s.c_str(), static_cast<int>(s.size()))); }

// The names below "/" as rclone wants them
std::string Remote(const UnicodeString & Path) { return rclone::storedPath(ToU8(Path)); }

// A name nobody else uses, in the same directory. (Two that upload the same file - another tab, another computer - would write into one
// temporary file, and the first to be ready would put the other's half in place.) Not longer than a name may be.
std::string Beside(const std::string & path, const char * ending)
{
  const size_t slash = path.rfind('/'), start = slash == std::string::npos ? 0 : slash + 1;
  size_t length = std::min<size_t>(path.size() - start, 150);
  while (length > 0 && start + length < path.size() && (static_cast<unsigned char>(path[start + length]) & 0xC0) == 0x80) --length;
  std::random_device random; char own[16];
  std::snprintf(own, sizeof(own), ".%08x", static_cast<unsigned>(random()));
  return path.substr(0, start + length) + own + ending;
}

// Temporary names that could not be removed, because rclone or the connection had ended: they go with the next upload of the same file
std::mutex g_leftMutex;
std::multimap<std::pair<std::string, std::string>, std::string> g_left;      // storage, file -> temporary name
void Leave(const std::string & fs, const std::string & file, const std::string & name) { std::lock_guard<std::mutex> l(g_leftMutex); g_left.insert({ { fs, file }, name }); }
std::vector<std::string> TakeLeft(const std::string & fs, const std::string & file)
{
  std::lock_guard<std::mutex> l(g_leftMutex);
  std::vector<std::string> r; const auto of = g_left.equal_range({ fs, file });
  for (auto i = of.first; i != of.second; ++i) r.push_back(i->second);
  g_left.erase(of.first, of.second);
  return r;
}

} // namespace

class TRcloneFileSystem : public TCustomFileSystem
{
public:
  explicit TRcloneFileSystem(TTerminal * ATerminal) : TCustomFileSystem(ATerminal)
  {
    FFileSystemInfo.ProtocolBaseName = L"rclone";
    FFileSystemInfo.ProtocolName = FFileSystemInfo.ProtocolBaseName;
  }

  virtual void __fastcall Open()
  {
    FCurrentDirectory = L"";
    FActive = false;
    FTerminal->Information(LoadStr(STATUS_CONNECT));
    FSessionInfo.LoginTime = Now();
    try
    {
      try
      {
        FDaemon = rclone::Daemon::get([] { ProcessGUI(); });
        const std::string name = ToU8(FTerminal->SessionData->HostNameExpanded);
        Unlock();
        bool known = false;
        const Json all = Call("config/listremotes", Json::object());
        for (const Json & r : all["remotes"].items()) known = known || r.string() == name;
        if (!known) throw Exception(FromU8(T("There is no storage \"%1\" in rclone's configuration.", name)));
        FFs = name + ":";
        const Json info = Call("operations/fsinfo", Json::object().set("fs", FFs));
        FFeatures = info["Features"];
        // (a hundred years: it does not keep times)
        FKeepsTimes = info["Precision"].integer() < 365LL * 86400 * 1000000000LL;
        FType = Call("config/get", Json::object().set("name", name))["type"].string();
        FTemporary = Contains(name, "webdav", 0);
        const std::string version = Call("core/version", Json::object())["version"].string();
        FFileSystemInfo.ProtocolName = FromU8("rclone (" + FType + ")");
        FFileSystemInfo.RemoteSystem = FromU8("rclone " + version + ", " + FType);
        const UnicodeString Path = FTerminal->SessionData->RemoteDirectory;
        TryOpenDirectory(IsUnixRootPath(Path) ? UnicodeString(ROOTDIRECTORY) : Path);
      }
      catch (const rclone::Error & e) { throw Exception(FromU8(Said(e))); }
    }
    catch (Exception & E)
    {
      FDaemon.reset();
      FTerminal->Closed();
      FTerminal->FatalError(&E, LoadStr(CONNECTION_FAILED));
    }
    FActive = true;
  }
  virtual void __fastcall Close() { FDaemon.reset(); FTerminal->Closed(); FActive = false; }
  virtual bool __fastcall GetActive() { return FActive; }
  virtual void __fastcall CollectUsage() {}
  virtual void __fastcall Idle() {}

  virtual UnicodeString __fastcall AbsolutePath(UnicodeString Path, bool /*Local*/)
  { return UnixIsAbsolutePath(Path) ? Path : ::AbsolutePath(GetCurrentDirectory(), Path); }
  virtual void __fastcall ChangeDirectory(const UnicodeString Directory)
  {
    const UnicodeString Path = AbsolutePath(Directory, false);
    TryOpenDirectory(Path);
    FCachedDirectoryChange = Path;
  }
  virtual void __fastcall CachedChangeDirectory(const UnicodeString Directory) { FCachedDirectoryChange = UnixExcludeTrailingBackslash(Directory); }
  virtual void __fastcall HomeDirectory() { ChangeDirectory(ROOTDIRECTORY); }
  virtual void __fastcall ReadCurrentDirectory()
  {
    if (!FCachedDirectoryChange.IsEmpty()) { FCurrentDirectory = FCachedDirectoryChange; FCachedDirectoryChange = L""; }
    else if (FCurrentDirectory.IsEmpty()) FCurrentDirectory = ROOTDIRECTORY;
  }
  virtual void __fastcall DoStartup() {}
  virtual void __fastcall LookupUsersGroups() {}
  virtual void __fastcall AnnounceFileListOperation() {}

  virtual bool __fastcall IsCapable(int Capability) const
  {
    switch (Capability)
    {
      case fcRename: case fcRemoteMove: case fcRemoteCopy: case fcMoveToQueue: case fcSkipTransfer: case fcParallelTransfers:
      case fcMoveOverExistingFile:
      case fcResolveSymlink:                  // (a double click opens a file, instead of trying it as a directory)
        return true;
      case fcPreservingTimestampUpload: return FKeepsTimes;
      case fcCheckingSpaceAvailable: return FFeatures["About"].boolean();
      default: return false;
    }
  }

  virtual void __fastcall ReadDirectory(TRemoteFileList * FileList)
  {
    const UnicodeString Directory = UnixExcludeTrailingBackslash(AbsolutePath(FileList->Directory, false));
    const std::string path = Remote(Directory);
    Json list; bool missing = false;
    Guarded(Directory, [&] {
      try { list = Call("operations/list", At(path).set("opt", Json::object().set("noMimeType", true))); }
      catch (const rclone::Error & e) { if (!e.notFound() || !FDaemon->isEmpty(FFs, path)) throw; missing = true; }
    });
    FileList->AddFile(new TRemoteParentDirectory(FTerminal));
    std::set<std::string> empty = FDaemon->emptyIn(FFs, path);
    if (!missing)
      for (const Json & item : list["list"].items())
      {
        const std::string listed = item["Name"].string(), name = rclone::shownName(listed);
        // (a name that leads somewhere else can only come from a broken or hostile storage)
        if (name.empty() || name == "." || name == ".." || name.find('/') != std::string::npos) continue;
        empty.erase(listed);
        FileList->AddFile(MakeFile(item, UnixCombinePaths(Directory, FromU8(name))));
      }
    for (const std::string & name : empty)
      FileList->AddFile(MakeFile(Json::object().set("Name", name).set("IsDir", true), UnixCombinePaths(Directory, FromU8(rclone::shownName(name)))));
  }

  virtual void __fastcall ReadFile(const UnicodeString FileName, TRemoteFile *& File)
  {
    const UnicodeString Path = AbsolutePath(FileName, false);
    Guarded(Path, [&] { File = Look(Path).release(); });
    if (File == NULL) throw Exception(FMTLOAD(FILE_NOT_EXISTS, (FileName)));
  }
  virtual void __fastcall ReadSymlink(TRemoteFile *, TRemoteFile *&) { DebugFail(); }

  virtual void __fastcall CreateDirectory(const UnicodeString & DirName, bool /*Encrypt*/)
  {
    const std::string path = Remote(AbsolutePath(DirName, false));
    Guarded(DirName, [&] {
      // In a storage of buckets a directory is only part of its files' names; a bucket itself can be made. (Which of the two it is cannot be
      // seen when the storage begins inside of a bucket: making it succeeds then, and nothing is to be seen of it.)
      const bool Keeps = FFeatures["CanHaveEmptyDirectories"].boolean();
      if (Keeps || (FFeatures["BucketBased"].boolean() && path.find('/') == std::string::npos && !path.empty())) Call("operations/mkdir", At(path));
      if (!Keeps) FDaemon->addEmpty(FFs, path);
    });
  }

  virtual void __fastcall DeleteFile(const UnicodeString FileName, const TRemoteFile * File, int Params, TRmSessionAction & Action)
  {
    const UnicodeString Path = AbsolutePath(FileName, false);
    const std::string path = Remote(Path);
    if (path.empty()) throw Exception(FromU8(T("The root of the storage cannot be deleted.")));
    Guarded(Path, [&] {
      std::unique_ptr<TRemoteFile> Found;
      if (File == NULL) { Found = Look(Path); File = Found.get(); if (File == NULL) throw Exception(FMTLOAD(FILE_NOT_EXISTS, (FileName))); }
      if (!File->IsDirectory) { Job("operations/deletefile", At(path)); return; }
      const bool OnlyHere = FDaemon->isEmpty(FFs, path);
      try
      {
        if (FLAGSET(Params, dfNoRecursive)) Job("operations/rmdir", At(path));
        else { Action.Recursive(); Job("operations/purge", At(path)); }
      }
      catch (const rclone::Error & e) { if (!OnlyHere || !e.notFound()) throw; }
      FDaemon->forgetEmpty(FFs, path);
    });
  }

  virtual void __fastcall RenameFile(const UnicodeString & FileName, const TRemoteFile * File, const UnicodeString & NewName, bool Overwrite)
  { Relocate(FileName, File, NewName, Overwrite, true); }
  virtual void __fastcall CopyFile(const UnicodeString & FileName, const TRemoteFile * File, const UnicodeString & NewName, bool Overwrite)
  { Relocate(FileName, File, NewName, Overwrite, false); }

  virtual void __fastcall SpaceAvailable(const UnicodeString Path, TSpaceAvailable & ASpaceAvailable)
  {
    Guarded(Path, [&] {
      const Json a = Call("operations/about", Json::object().set("fs", FFs));
      const __int64 total = a["total"].integer(0), used = a["used"].integer(0), left = a["free"].integer(total > 0 ? total - used : 0);
      ASpaceAvailable.BytesOnDevice = ASpaceAvailable.BytesAvailableToUser = total;
      ASpaceAvailable.UnusedBytesOnDevice = ASpaceAvailable.UnusedBytesAvailableToUser = left;
    });
  }

  virtual void __fastcall CopyToRemote(TStrings * FilesToCopy, const UnicodeString TargetDir, const TCopyParamType * CopyParam,
    int Params, TFileOperationProgressType * OperationProgress, TOnceDoneOperation & OnceDoneOperation)
  { FTerminal->DoCopyToRemote(FilesToCopy, TargetDir, CopyParam, Params & ~cpAppend, OperationProgress, tfPreCreateDir, OnceDoneOperation); }
  virtual void __fastcall CopyToLocal(TStrings * FilesToCopy, const UnicodeString TargetDir, const TCopyParamType * CopyParam,
    int Params, TFileOperationProgressType * OperationProgress, TOnceDoneOperation & OnceDoneOperation)
  { FTerminal->DoCopyToLocal(FilesToCopy, TargetDir, CopyParam, Params & ~cpAppend, OperationProgress, tfNone, OnceDoneOperation); }

  virtual void __fastcall Source(TLocalFileHandle & Handle, const UnicodeString & TargetDir, UnicodeString & DestFileName,
    const TCopyParamType * CopyParam, int Params, TFileOperationProgressType * OperationProgress, unsigned int /*Flags*/,
    TUploadSessionAction & Action, bool & /*ChildError*/)
  {
    std::unique_ptr<TRemoteFile> There;
    // An error here is one: "could not look" is not "nothing is there"
    FILE_OPERATION_LOOP_BEGIN
    {
      Guarded(TargetDir + DestFileName, [&] { There = Look(TargetDir + DestFileName); });
    }
    FILE_OPERATION_LOOP_END(FMTLOAD(TRANSFER_ERROR, (Handle.FileName)));
    if (There != nullptr)
    {
      if (There->IsDirectory) throw Exception(FromU8(T("\"%1\" is a directory on the server.", ToU8(TargetDir + DestFileName))));
      TOverwriteFileParams FileParams;
      FileParams.SourceSize = Handle.Size;
      FileParams.SourceTimestamp = Handle.Modification;
      FileParams.DestSize = There->Size;
      FileParams.DestTimestamp = There->Modification;
      FileParams.DestPrecision = There->ModificationFmt;
      ConfirmOverwrite(Handle.FileName, DestFileName, OperationProgress, &FileParams, CopyParam, Params);
    }
    const UnicodeString DestFullName = TargetDir + DestFileName;
    Action.Destination(DestFullName);
    const std::string from = ToU8(ExpandUNCFileName(Handle.FileName)), to = Remote(DestFullName);

    FILE_OPERATION_LOOP_BEGIN
    {
      Guarded(DestFullName, [&] {
        const std::string name = FTemporary ? Beside(to, ".filepart") : to;
        bool Whole = false;
        const rclone::Daemon::Link link(FDaemon, from);
        try
        {
          Transfer(Json::object().set("srcFs", rclone::kLinks).set("srcRemote", link.remote).set("dstFs", FFs).set("dstRemote", name), OperationProgress);
          Whole = true;
          // (not to be given up: the old file may be gone already, and the new one not yet in its place)
          if (name != to) { const TFinishing Finishing(this); Job("operations/movefile", Pair(name, to)); }
        }
        catch (...)
        {
          // (when it was the move that failed, the old one may be gone: then the new one stays under this name)
          bool Remove = name != to;
          if (Remove && Whole) { const TFinishing Finishing(this); try { Remove = Look(DestFullName) != nullptr; } catch (...) { Remove = false; } }
          if (name != to && !(Remove && Quietly("operations/deletefile", At(name)))) Leave(FFs, to, name);
          throw;
        }
        for (const std::string & old : TakeLeft(FFs, to)) Quietly("operations/deletefile", At(old));
        FDaemon->hasFile(FFs, to);
      });
    }
    FILE_OPERATION_LOOP_END(FMTLOAD(TRANSFER_ERROR, (Handle.FileName)));
  }

  virtual void __fastcall Sink(const UnicodeString & FileName, const TRemoteFile * File, const UnicodeString & TargetDir,
    UnicodeString & DestFileName, int Attrs, const TCopyParamType * CopyParam, int Params, TFileOperationProgressType * OperationProgress,
    unsigned int /*Flags*/, TDownloadSessionAction & Action)
  {
    UnicodeString DestFullName = TargetDir + DestFileName;
    if (FileExists(ApiPath(DestFullName)))
    {
      __int64 Size, MTime;
      FTerminal->OpenLocalFile(DestFullName, GENERIC_READ, NULL, NULL, NULL, &MTime, NULL, &Size);
      TOverwriteFileParams FileParams;
      FileParams.SourceSize = File->Size;
      FileParams.SourceTimestamp = File->Modification;
      FileParams.SourcePrecision = File->ModificationFmt;
      FileParams.DestSize = Size;
      FileParams.DestTimestamp = UnixToDateTime(MTime, FTerminal->SessionData->DSTMode);
      ConfirmOverwrite(FileName, DestFileName, OperationProgress, &FileParams, CopyParam, Params);
      DestFullName = TargetDir + DestFileName;
    }
    const UnicodeString Expanded = ExpandUNCFileName(DestFullName);
    Action.Destination(Expanded);
    const std::string from = Remote(AbsolutePath(FileName, false));

    FILE_OPERATION_LOOP_BEGIN
    {
      // The complete file takes the place of the old one. That must not replace a link, nor get around a write protection.
      std::string to = ToU8(Expanded);
      char real[PATH_MAX];
      if (realpath(to.c_str(), real) != NULL) to = real;
      struct stat Before;
      const bool Existed = stat(to.c_str(), &Before) == 0;
      if (Existed && !S_ISREG(Before.st_mode)) throw Exception(FMTLOAD(NOT_FILE_ERROR, (DestFullName)));
      if (Existed && access(to.c_str(), W_OK) != 0) RaiseLastOSError();
      static std::atomic<unsigned> Count(0);
      const std::string directory = to.substr(0, to.rfind('/') + 1), part = ".freescp-" + std::to_string(getpid()) + "-" + std::to_string(++Count) + ".filepart";
      const std::string whole = directory + part;
      Guarded(FileName, [&] {
        const rclone::Daemon::Link link(FDaemon, directory);
        try
        {
          // (straight into it: a temporary name of rclone's own would stay for good if rclone ended in the middle)
          Transfer(Json::object().set("srcFs", FFs).set("srcRemote", from).set("dstFs", rclone::kLinks).set("dstRemote", link.remote + "/" + part), OperationProgress, true);
        }
        catch (...) { unlink(whole.c_str()); throw; }
      });
      if (Existed) chmod(whole.c_str(), Before.st_mode & 07777);
      if (!CopyParam->PreserveTime) utimensat(AT_FDCWD, whole.c_str(), NULL, 0);
      if (rename(whole.c_str(), to.c_str()) != 0) { const int e = errno; unlink(whole.c_str()); RaiseLastOSError(e); }
    }
    FILE_OPERATION_LOOP_END(FMTLOAD(TRANSFER_ERROR, (FileName)));

    FTerminal->UpdateTargetAttrs(DestFullName, File, CopyParam, Attrs);
  }

  // What clouds do not have
  virtual void __fastcall AnyCommand(const UnicodeString, TCaptureOutputEvent) { DebugFail(); }
  virtual void __fastcall ChangeFileProperties(const UnicodeString, const TRemoteFile *, const TRemoteProperties *, TChmodSessionAction &) { DebugFail(); }
  virtual bool __fastcall LoadFilesProperties(TStrings *) { DebugFail(); return false; }
  virtual void __fastcall CalculateFilesChecksum(const UnicodeString &, TStrings *, TCalculatedChecksumEvent, TFileOperationProgressType *, bool) { DebugFail(); }
  virtual void __fastcall CreateLink(const UnicodeString, const UnicodeString, bool) { DebugFail(); }
  virtual void __fastcall CustomCommandOnFile(const UnicodeString, const TRemoteFile *, UnicodeString, int, TCaptureOutputEvent) { DebugFail(); }
  virtual TStrings * __fastcall GetFixedPaths() { return NULL; }
  virtual const TSessionInfo & __fastcall GetSessionInfo() { return FSessionInfo; }
  virtual const TFileSystemInfo & __fastcall GetFileSystemInfo(bool) { return FFileSystemInfo; }
  virtual bool __fastcall TemporaryTransferFile(const UnicodeString & FileName) { return EndsText(L".filepart", FileName); }
  virtual bool __fastcall GetStoredCredentialsTried() { return FStoredPasswordTried; }
  virtual UnicodeString __fastcall GetUserName() { return L""; }
  virtual void __fastcall GetSupportedChecksumAlgs(TStrings *) {}
  virtual void __fastcall LockFile(const UnicodeString &, const TRemoteFile *) { DebugFail(); }
  virtual void __fastcall UnlockFile(const UnicodeString &, const TRemoteFile *) { DebugFail(); }
  virtual void __fastcall UpdateFromMain(TCustomFileSystem *) {}
  virtual void __fastcall ClearCaches() {}

protected:
  virtual UnicodeString __fastcall GetCurrentDirectory() { return FCurrentDirectory; }

private:
  std::shared_ptr<rclone::Daemon> FDaemon;
  bool FActive = false, FKeepsTimes = false, FTemporary = false, FStoredPasswordTried = false;
  std::string FFs, FType;
  Json FFeatures;
  UnicodeString FCurrentDirectory, FCachedDirectoryChange;
  TSessionInfo FSessionInfo;
  TFileSystemInfo FFileSystemInfo;

  // While something is waited for: the windows go on, and what the user gave up ends (a skipped file, a cancelled operation)
  void Tick()
  {
    ProcessGUI();
    TFileOperationProgressType * P = FTerminal->OperationProgress;
    if (P != NULL && P->Cancel != csContinue && !FFinishing)
    {
      if (P->ClearCancelFile()) throw ESkipFile();
      Abort();
    }
  }
  bool FFinishing = false;             // what is done now is not to be given up
  struct TFinishing
  {
    TRcloneFileSystem * Self; bool Was;
    explicit TFinishing(TRcloneFileSystem * ASelf) : Self(ASelf), Was(ASelf->FFinishing) { Self->FFinishing = true; }
    ~TFinishing() { Self->FFinishing = Was; }
    TFinishing(const TFinishing &) = delete;
  };
  // (`Daemon`: the end of the session, which Tick can find out about, takes away FDaemon)
  Json Call(const char * command, const Json & parameters) { const auto Daemon = FDaemon; return Daemon->call(command, parameters, [this] { Tick(); }); }
  Json Job(const char * command, const Json & parameters)
  {
    FTerminal->LogEvent(FORMAT(L"rclone: %s", (UnicodeString(command))));
    const auto Daemon = FDaemon;
    return Daemon->job(command, Json(parameters).set("_config", rclone::transferConfig()), [this] { Tick(); });
  }
  bool Quietly(const char * command, const Json & parameters)
  {
    const TFinishing Finishing(this);
    try { Job(command, parameters); return true; } catch (...) { return false; }
  }
  void Transfer(Json parameters, TFileOperationProgressType * P, bool Inplace = false)
  {
    Json config = rclone::transferConfig().set("Inplace", Inplace);
    // (of this file: rclone cannot change it on the way)
    if (P->CPSLimit > 0) config.set("BwLimitFile", std::to_string(P->CPSLimit) + "B");
    parameters.set("_config", config);
    const auto Advance = [&](__int64 Bytes) {
      if (Bytes > P->TransferSize) P->SetTransferSize(Bytes);           // (a size that was not known)
      if (Bytes > P->TransferredSize) P->AddTransferred(Bytes - P->TransferredSize);
    };
    const auto Daemon = FDaemon;
    Daemon->job("operations/copyfile", parameters, [this] { Tick(); }, [&](const rclone::Progress & p) { Advance(p.bytes); }, true);
    Advance(P->TransferSize);
  }

  Json At(const std::string & path) const { return Json::object().set("fs", FFs).set("remote", path); }
  Json Pair(const std::string & from, const std::string & to) const
  { return Json::object().set("srcFs", FFs).set("srcRemote", from).set("dstFs", FFs).set("dstRemote", to); }

  static std::string Said(const rclone::Error & e)
  {
    std::string s = e.what();
    if (s == "rclone is not installed.") return T("rclone, which FreeSCP uses for cloud storage, is not there.");
    return s;
  }
  // rclone's errors as the engine's: without rclone the session is over (and can be opened again)
  template <class F> void Guarded(const UnicodeString & Path, F Work)
  {
    try
    {
      if (FDaemon == nullptr) throw rclone::Error("closed", 0, true);        // (tried again after the end of the session)
      Work();
    }
    catch (const rclone::Error & e)
    {
      if (e.lost)
      {
        Exception E(FromU8(e.what()));
        FTerminal->FatalError(&E, FromU8(T("rclone has ended unexpectedly.")));
      }
      if (e.notFound()) throw Exception(FMTLOAD(FILE_NOT_EXISTS, (Path)));
      throw Exception(FromU8(Said(e)));
    }
  }

  // The configuration can have a password of its own
  void Unlock()
  {
    UnicodeString Password = NormalizeString(FTerminal->SessionData->Password);
    for (int i = 0; ; ++i)
    {
      std::string why;
      try { Call("config/listremotes", Json::object()); return; }
      catch (const rclone::Error & e) { if (e.lost || ToLower(e.what()).find("decrypt") == std::string::npos) throw; why = e.what(); }
      if ((i > 0 || Password.IsEmpty()) &&
          !FTerminal->PromptUser(FTerminal->SessionData, pkPassword, FromU8(T("Password of rclone's configuration")), L"", FromU8(T("&Password:")), false, 0, Password))
      { throw Exception(LoadStr(CREDENTIALS_NOT_SPECIFIED)); }
      if (i > 5) throw Exception(FromU8(why));
      if (i == 0 && !FTerminal->SessionData->Password.IsEmpty()) FStoredPasswordTried = true;
      try { Call("config/unlock", Json::object().set("configPassword", ToU8(Password))); }
      catch (const rclone::Error & e) { if (e.lost) throw; }
      Password = L"";
    }
  }
  static std::string ToLower(std::string s) { for (char & c : s) c = static_cast<char>(tolower(static_cast<unsigned char>(c))); return s; }

  // Does this remote, or one it is built on (crypt, alias, union ...), have this type?
  bool Contains(const std::string & name, const std::string & type, int depth)
  {
    if (depth > 8) return false;
    Json c;
    try { c = Call("config/get", Json::object().set("name", name)); } catch (const rclone::Error & e) { if (e.lost) throw; return false; }
    if (c["type"].string() == type) return true;
    const std::string below = " " + c["remote"].string() + " " + c["upstreams"].string();
    for (size_t i = below.find(':'); i != std::string::npos; i = below.find(':', i + 1))
    {
      size_t from = below.find_last_of(" =\"", i); from = from == std::string::npos ? 0 : from + 1;
      if (i > from && Contains(below.substr(from, i - from), type, depth + 1)) return true;
      if (below.compare(from, type.size() + 1, ":" + type) == 0) return true;
    }
    return false;
  }

  TRemoteFile * MakeFile(const Json & item, const UnicodeString & Path) const
  {
    std::unique_ptr<TRemoteFile> File(new TRemoteFile(NULL));
    File->Terminal = FTerminal;
    File->FullFileName = Path;
    File->FileName = UnixExtractFileName(Path);
    File->Type = item["IsDir"].boolean() ? FILETYPE_DIRECTORY : FILETYPE_DEFAULT;
    // (-1: it is only known when it is read, as with documents of Google)
    File->Size = item["IsDir"].boolean() ? 0 : std::max<int64_t>(0, item["Size"].integer(0));
    int64_t t = 0;
    if (rclone::parseTime(item["ModTime"].string(), t)) { File->Modification = UnixToDateTime(t, FTerminal->SessionData->DSTMode); File->ModificationFmt = mfFull; }
    else File->ModificationFmt = mfNone;
    return File.release();
  }
  // What has this name; null: nothing. Throws rclone::Error if that cannot be said.
  std::unique_ptr<TRemoteFile> Look(const UnicodeString & Path)
  {
    const UnicodeString Name = UnixExcludeTrailingBackslash(Path);
    const std::string path = Remote(Name);
    if (path.empty()) return std::unique_ptr<TRemoteFile>(MakeFile(Json::object().set("IsDir", true), ROOTDIRECTORY));
    Json item;
    try { item = Call("operations/stat", At(path))["item"]; }
    catch (const rclone::Error & e) { if (!e.notFound()) throw; }
    if (item.isNull() && FDaemon->isEmpty(FFs, path)) item = Json::object().set("IsDir", true);
    return std::unique_ptr<TRemoteFile>(item.isNull() ? NULL : MakeFile(item, Name));
  }
  void TryOpenDirectory(const UnicodeString & Directory)
  {
    FTerminal->LogEvent(FORMAT(L"Trying to open directory \"%s\".", (Directory)));
    const std::string path = Remote(Directory);
    Guarded(Directory, [&] {
      if (FDaemon->isEmpty(FFs, path)) return;
      if (path.empty()) { Call("operations/list", At(path).set("opt", Json::object().set("noMimeType", true).set("noModTime", true))); return; }
      std::unique_ptr<TRemoteFile> File = Look(Directory);
      if (File == nullptr) throw rclone::Error("not found", 404);
      if (!File->IsDirectory) throw Exception(FromU8(T("\"%1\" is not a directory.", ToU8(Directory))));
    });
  }

  void Relocate(const UnicodeString & FileName, const TRemoteFile * File, const UnicodeString & NewName, bool Overwrite, bool Move)
  {
    const UnicodeString Source = AbsolutePath(FileName, false), Target = AbsolutePath(NewName, false);
    const std::string from = Remote(Source), to = Remote(Target);
    Guarded(Source, [&] {
      if (from.empty() || to.empty()) throw Exception(FromU8(T("The root of the storage cannot be moved or replaced.")));
      if (from == to) throw Exception(FromU8(T("The source and the target are the same.")));
      if (to.compare(0, from.size() + 1, from + "/") == 0) throw Exception(FromU8(T("A directory cannot be put into itself.")));
      std::unique_ptr<TRemoteFile> Found;
      if (File == NULL) { Found = Look(Source); File = Found.get(); if (File == NULL) throw rclone::Error("not found", 404); }
      const bool Directory = File->IsDirectory;
      const auto Put = [&](const std::string & a, const std::string & b) {
        if (!Directory) { Job(Move ? "operations/movefile" : "operations/copyfile", Pair(a, b)); return; }
        Json p = Json::object().set("srcFs", FFs + a).set("dstFs", FFs + b).set("createEmptySrcDirs", true);
        if (Move) p.set("deleteEmptySrcDirs", true);
        Job(Move ? "sync/move" : "sync/copy", p);
      };
      enum TState { Free, Replaceable, Taken };
      const auto State = [&]() -> TState {
        std::unique_ptr<TRemoteFile> There = Look(Target);
        // (a directory is only found by its exact name, although another one may be meant by it, too: its files would be mixed with these)
        const bool ThereDirectory = There != nullptr ? There->IsDirectory : Directory && HasDirectory(to);
        return There == nullptr && !ThereDirectory ? Free : !Overwrite || ThereDirectory || Directory ? Taken : Replaceable;
      };
      const auto Exists = [&] { return Exception(FromU8(T("\"%1\" already exists.", ToU8(Target)))); };
      // "Photos" -> "photos", or "e" and an accent written as one: many servers take these for the same name, and not all say so. What is found
      // under the new name is itself then, and rclone deletes what is in the way of a move. So whatever is found under a name that is not
      // in the listing: first out of the way, then looked at again.
      bool Itself = Move && FFeatures["CaseInsensitive"].boolean() && AnsiSameText(Source, Target);
      if (!Itself)
      {
        const TState There = State();
        const bool Other = There != Free && !Listed(to, from);
        if (There != Free && !(Other && Move) && (There == Taken || Other)) throw Exists();
        Itself = Other;
      }
      if (Directory && !HasDirectory(from) && FDaemon->isEmpty(FFs, from)) { }                // (only known here)
      else if (!Itself) Put(from, to);
      else
      {
        const std::string between = Beside(to, ".freescp-rename");
        try
        {
          Put(from, between);
          if (State() == Taken) throw Exists();
          const TFinishing Finishing(this);
          Put(between, to);
        }
        catch (...)
        {
          const TFinishing Finishing(this);
          bool Back = true;
          try { Put(between, from); } catch (...) { Back = false; }
          if (!Back)
          {
            // (not there: it has not even begun)
            bool Left = true;
            try { Left = Directory ? HasDirectory(between) : !Call("operations/stat", At(between))["item"].isNull(); } catch (...) {}
            if (Left) throw Exception(FromU8(T("It could not be renamed. It is called \"%1\" now.", "/" + rclone::shownName(between))));
          }
          throw;
        }
      }
      if (Directory) FDaemon->copyEmpty(FFs, from, to);
      if (Move) FDaemon->forgetEmpty(FFs, from);
      if (!Directory) FDaemon->hasFile(FFs, to);
    });
  }
  // Can this directory be opened? (Also when it is listed with another spelling.) A storage of buckets shows an empty one for every name.
  bool HasDirectory(const std::string & path)
  {
    try
    {
      const Json r = Call("operations/list", At(path).set("opt", Json::object().set("noMimeType", true).set("noModTime", true)));
      return FFeatures["CanHaveEmptyDirectories"].boolean() || !r["list"].items().empty();
    }
    catch (const rclone::Error & e) { if (!e.notFound()) throw; return false; }
  }
  // Is every part of `path` listed with exactly this spelling? What it has in common with `known`, which is, is not looked at.
  bool Listed(const std::string & path, const std::string & known)
  {
    for (size_t start = 0; start < path.size();)
    {
      size_t end = path.find('/', start); if (end == std::string::npos) end = path.size();
      const bool Same = known.compare(0, end, path, 0, end) == 0 && known.size() >= end && (known.size() == end || known[end] == '/');
      if (!Same)
      {
        const std::string above = start == 0 ? std::string() : path.substr(0, start - 1), name = path.substr(start, end - start);
        const Json r = Call("operations/list", At(above).set("opt", Json::object().set("noMimeType", true).set("noModTime", true)));
        bool there = false;
        for (const Json & item : r["list"].items()) there = there || item["Name"].string() == name;
        if (!there && !FDaemon->isEmpty(FFs, path.substr(0, end))) return false;
      }
      start = end + 1;
    }
    return true;
  }

  void ConfirmOverwrite(const UnicodeString & SourceFullFileName, UnicodeString & TargetFileName, TFileOperationProgressType * OperationProgress,
    const TOverwriteFileParams * FileParams, const TCopyParamType * CopyParam, int Params)
  {
    // as TWebDAVFileSystem::ConfirmOverwrite
    int Answers = qaYes | qaNo | qaCancel | qaYesToAll | qaNoToAll | qaAll;
    TQueryButtonAlias Aliases[3];
    Aliases[0] = TQueryButtonAlias::CreateAllAsYesToNewerGrouppedWithYes();
    Aliases[1] = TQueryButtonAlias::CreateYesToAllGrouppedWithYes();
    Aliases[2] = TQueryButtonAlias::CreateNoToAllGrouppedWithNo();
    TQueryParams QueryParams(qpNeverAskAgainCheck);
    QueryParams.Aliases = Aliases;
    QueryParams.AliasesCount = std::size(Aliases);
    unsigned int Answer;
    {
      TSuspendFileOperationProgress Suspend(OperationProgress);
      Answer = FTerminal->ConfirmFileOverwrite(SourceFullFileName, TargetFileName, FileParams, Answers, &QueryParams,
        ReverseOperationSide(OperationProgress->Side), CopyParam, Params, OperationProgress);
    }
    switch (Answer)
    {
      case qaYes: case qaRetry: break;
      case qaNo: throw ESkipFile();
      default: OperationProgress->SetCancelAtLeast(csCancel); Abort();
    }
  }
};

namespace {
TCustomFileSystem * Create(TTerminal * Terminal) { return new TRcloneFileSystem(Terminal); }

} // namespace

void registerRcloneFileSystem(std::string (*text)(const char *)) { g_text = text; FreeSCPCreateRcloneFileSystem = &Create; }
