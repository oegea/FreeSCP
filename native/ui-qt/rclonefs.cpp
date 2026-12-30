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
#include <memory>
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
      if (KeepsEmpty(path)) Call("operations/mkdir", At(path)); else FDaemon->addEmpty(FFs, path);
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
        const std::string name = FTemporary ? to + ".filepart" : to;
        const rclone::Daemon::Link link(FDaemon, from);
        try
        {
          Transfer(Json::object().set("srcFs", rclone::kLinks).set("srcRemote", link.remote).set("dstFs", FFs).set("dstRemote", name), OperationProgress);
          if (name != to) Job("operations/movefile", Pair(name, to));
        }
        catch (...)
        {
          // (not when it was the move that failed: then it may be the only whole copy, and nothing says so but its name)
          if (name != to && OperationProgress->TransferredSize < OperationProgress->TransferSize) Quietly("operations/deletefile", At(name));
          throw;
        }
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
          Transfer(Json::object().set("srcFs", FFs).set("srcRemote", from).set("dstFs", rclone::kLinks).set("dstRemote", link.remote + "/" + part), OperationProgress);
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
  bool FFinishing = false;
  Json Call(const char * command, const Json & parameters) { return FDaemon->call(command, parameters, [this] { Tick(); }); }
  Json Job(const char * command, const Json & parameters)
  {
    FTerminal->LogEvent(FORMAT(L"rclone: %s", (UnicodeString(command))));
    return FDaemon->job(command, Json(parameters).set("_config", rclone::transferConfig()), [this] { Tick(); });
  }
  void Quietly(const char * command, const Json & parameters)
  {
    FFinishing = true;
    try { FDaemon->job(command, parameters); } catch (...) {}
    FFinishing = false;
  }
  void Transfer(Json parameters, TFileOperationProgressType * P)
  {
    Json config = rclone::transferConfig();
    // (of this file: rclone cannot change it on the way)
    if (P->CPSLimit > 0) config.set("BwLimitFile", std::to_string(P->CPSLimit) + "B");
    parameters.set("_config", config);
    const auto Advance = [&](__int64 Bytes) {
      if (Bytes > P->TransferSize) P->SetTransferSize(Bytes);           // (a size that was not known)
      if (Bytes > P->TransferredSize) P->AddTransferred(Bytes - P->TransferredSize);
    };
    FDaemon->job("operations/copyfile", parameters, [this] { Tick(); }, [&](const rclone::Progress & p) { Advance(p.bytes); }, true);
    Advance(P->TransferSize);
  }

  Json At(const std::string & path) const { return Json::object().set("fs", FFs).set("remote", path); }
  Json Pair(const std::string & from, const std::string & to) const
  { return Json::object().set("srcFs", FFs).set("srcRemote", from).set("dstFs", FFs).set("dstRemote", to); }

  // In a storage of buckets a directory is only part of its files' names. (A bucket itself can be made.)
  bool KeepsEmpty(const std::string & path) const
  { return FFeatures["CanHaveEmptyDirectories"].boolean() || (FFeatures["BucketBased"].boolean() && path.find('/') == std::string::npos && !path.empty()); }

  static std::string Said(const rclone::Error & e)
  {
    std::string s = e.what();
    if (s == "rclone is not installed.") return T("rclone is not installed. It can be downloaded in the Login dialog.");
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
      // "Photos" -> "photos", where that is the same: what is found there is itself
      const bool OnlyCase = Move && FFeatures["CaseInsensitive"].boolean() && AnsiSameText(Source, Target);
      std::unique_ptr<TRemoteFile> There = OnlyCase ? nullptr : Look(Target);
      if (There != nullptr && (!Overwrite || There->IsDirectory || File->IsDirectory))
        throw Exception(FromU8(T("\"%1\" already exists.", ToU8(Target))));
      if (!File->IsDirectory)
      {
        Job(Move ? "operations/movefile" : "operations/copyfile", Pair(from, to));
        FDaemon->hasFile(FFs, to);
        return;
      }
      if (FDaemon->isEmpty(FFs, from))
      {
        FDaemon->addEmpty(FFs, to);
        if (Move) FDaemon->forgetEmpty(FFs, from);
      }
      const auto Directory = [&](const std::string & a, const std::string & b) {
        Json p = Json::object().set("srcFs", FFs + a).set("dstFs", FFs + b).set("createEmptySrcDirs", true);
        if (Move) p.set("deleteEmptySrcDirs", true);
        try { Job(Move ? "sync/move" : "sync/copy", p); }
        catch (const rclone::Error & e) { if (!e.notFound() || !(FDaemon->isEmpty(FFs, b))) throw; }
      };
      if (!OnlyCase) { Directory(from, to); return; }
      const std::string between = to + ".freescp-rename";
      Directory(from, between);
      try { Directory(between, to); } catch (...) { FFinishing = true; try { Directory(between, from); } catch (...) {} FFinishing = false; throw; }
    });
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
