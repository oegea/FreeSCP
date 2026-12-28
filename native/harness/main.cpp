//---------------------------------------------------------------------------
// main.cpp — headless SFTP connect harness. Builds a TConfiguration + TSessionData + TTerminal,
// wires minimal non-interactive callbacks (password from the session, auto-accept host key),
// opens the session and lists the remote directory. Target server: the staged Docker sshd
// (localhost:2222 winscp/winscp123). First end-to-end runtime test of the ported engine.
//---------------------------------------------------------------------------
#include <vcl.h>
#include "CoreMain.h"
#include "Configuration.h"
#include "SessionData.h"
#include "Terminal.h"
#include "CopyParam.h"
#include "Interface.h"
#include <memory>
#include "RemoteFiles.h"
#include "Exceptions.h"
#include <cstdio>

// PuTTY one-time init (sk_init + sets appname); normally called by CoreInitialize.
void __fastcall PuttyInitialize();
void __fastcall PuttyFinalize();
void __fastcall NeonInitialize();   // ne_sock_init (normally done by CoreInitialize); needed for WebDAV

static void out(const UnicodeString & s)
{ std::string u(UTF8String(s).c_str()); std::fprintf(stderr, "%s\n", u.c_str()); }

// Concrete TConfiguration (the base is abstract on TemporaryDir()).
class THarnessConfiguration : public TConfiguration
{
public:
  __fastcall THarnessConfiguration() : TConfiguration() {}
  virtual UnicodeString TemporaryDir(bool = false) { return UnicodeString(L"/tmp/"); }
};

int main(int argc, char ** argv)
{
  // argv is UTF-8: decode it (UnicodeString(const char *) would widen byte-for-byte)
  auto Arg = [&](int i) { return UnicodeString(UTF8String(argv[i])); };
  UnicodeString Host = (argc > 1) ? Arg(1) : UnicodeString(L"127.0.0.1");
  int Port = (argc > 2) ? atoi(argv[2]) : 2222;
  UnicodeString User = (argc > 3) ? Arg(3) : UnicodeString(L"winscp");
  UnicodeString Pass = (argc > 4) ? Arg(4) : UnicodeString(L"winscp123");

  try
  {
    // The engine's AppLog macro dereferences ApplicationLog with no null guard (CoreInitialize
    // normally creates it). Provide one (Logging defaults off).
    ApplicationLog = new TApplicationLog();
    Configuration = new THarnessConfiguration();
    // Explicit INI path: keeps test runs from dropping winscp-harness.ini into the build tree.
    // WINSCP_INI overrides it (e.g. an unwritable path, to test save-failure handling).
    {
      const char * ini = ::getenv("WINSCP_INI");
      Configuration->SetExplicitIniFileStorageName(UnicodeString(UTF8String(ini ? ini : "/tmp/winscp-harness.ini")));
    }
    Configuration->Default();
    if (const char * log = ::getenv("WINSCP_LOG"))   // the session log, to this file
    {
      Configuration->LogProtocol = 2;
      Configuration->LogFileName = UnicodeString(UTF8String(log));
      Configuration->Logging = true;
    }
    PuttyInitialize();   // sk_init + appname; the engine's CoreInitialize would normally do this    // logging disabled for now
    NeonInitialize();    // ne_sock_init (WebDAV/HTTP); no-op cost for SFTP/SCP runs
    out(L"[harness] Configuration created; PuTTY initialized.");

    std::unique_ptr<TSessionData> Data(new TSessionData(L""));
    Data->Default();
    Data->HostName = Host;
    Data->PortNumber = Port;
    Data->UserName = User;
    Data->Password = Pass;
    if (::getenv("WINSCP_FTP") != nullptr)
    {
      Data->FSProtocol = fsFTP;          // FileZilla backend (Phase 8)
      Data->Ftps = ftpsNone;
    }
    else if (::getenv("WINSCP_DAVS") != nullptr)
    {
      Data->FSProtocol = fsWebDAV;       // HTTPS WebDAV (TLS)
      Data->Ftps = ftpsImplicit;
    }
    else if (::getenv("WINSCP_DAV") != nullptr)
    {
      Data->FSProtocol = fsWebDAV;   // plain-HTTP WebDAV test server (no TLS)
      Data->Ftps = ftpsNone;
    }
    else if (::getenv("WINSCP_S3") != nullptr)
    {
      Data->FSProtocol = fsS3;       // S3 (MinIO test server)
      Data->Ftps = (::getenv("WINSCP_TLS") != nullptr) ? ftpsImplicit : ftpsNone;   // WINSCP_TLS=1: HTTPS
      Data->S3UrlStyle = s3usPath;   // MinIO needs path-style addressing
      Data->S3DefaultRegion = L"us-east-1";
      if (const char * token = ::getenv("WINSCP_S3_TOKEN")) Data->S3SessionToken = UnicodeString(UTF8String(token));
    }
    else
    {
      Data->FSProtocol = (::getenv("WINSCP_SCP") != nullptr) ? fsSCPonly : fsSFTPonly;
    }
    Data->FingerprintScan = false;   // ensure normal connect (not fingerprint-scan mode)
    // WINSCP_UTF8=1 forces UTF-8 file names (session "UTF-8 encoding for filenames: On") instead of
    // auto-detection - for servers that neither advertise FEAT UTF8 (FTP) nor run a UTF-8 locale (SCP).
    if (::getenv("WINSCP_UTF8") != nullptr) Data->NotUtf = asOff;
    out(FORMAT(L"[harness] Session: %s@%s:%d (SFTP)", (User, Host, Port)));

    std::unique_ptr<TTerminal> Terminal(new TTerminal(Data.get(), Configuration));

    Terminal->OnInformation =
      [](TTerminal *, const UnicodeString & Str, int, const UnicodeString &) { out(UnicodeString(L"[info] ") + Str); };
    Terminal->OnPromptUser =
      [&](TTerminal *, TPromptKind Kind, UnicodeString Name, UnicodeString, TStrings * Prompts, TStrings * Results, bool & Result, void *)
      {
        out(FORMAT(L"[prompt] kind=%d name='%s' prompts=%d results=%d",
          ((int)Kind, Name, (Prompts ? Prompts->Count : 0), (Results ? Results->Count : 0))));
        // Fill every requested field with the password (covers password + keyboard-interactive).
        if (Results != nullptr)
          for (int i = 0; i < Results->Count; i++) Results->Strings[i] = Pass;
        Result = true;
      };
    Terminal->OnQueryUser =
      [](TObject *, const UnicodeString & Query, TStrings * More, unsigned int Answers, const TQueryParams *, unsigned int & Answer, TQueryType, void *)
      { out(UnicodeString(L"[query] ") + Query);
        if (More != nullptr) for (int i = 0; i < More->Count; i++) out(UnicodeString(L"   | ") + More->Strings[i]);
        Answer = (Answers & qaYes) ? qaYes : ((Answers & qaOK) ? qaOK : Answers); };
    Terminal->OnShowExtendedException =
      [](TTerminal *, Exception * E, void *)
      {
        out(UnicodeString(L"[exception] ") + (E ? UnicodeString(E->Message) : UnicodeString()));
        ExtException * Ext = dynamic_cast<ExtException *>(E);
        if ((Ext != nullptr) && (Ext->MoreMessages != nullptr))
          for (int i = 0; i < Ext->MoreMessages->Count; i++) out(UnicodeString(L"   | ") + Ext->MoreMessages->Strings[i]);
      };

    out(L"[harness] Opening session...");
    Terminal->Open();
    out(L"[harness] CONNECTED.");

    // The session startup already resolved + read the home directory; just list it.
    TRemoteFileList * Files = Terminal->Files;
    out(FORMAT(L"[harness] %s : %d entries", (Terminal->CurrentDirectory, (Files ? Files->Count : 0))));
    if (Files != nullptr)
      for (int i = 0; i < Files->Count; i++)
      { TRemoteFile * F = Files->Files[i]; out(FORMAT(L"  %s\t%s", (F->FileName, UnicodeString((__int64)F->Size)))); }

    // Optional: WINSCP_PAUSE=<seconds> idles after connecting, then re-reads the directory. Kill or
    // restart the server meanwhile to check that a dropped connection ends in a reported error
    // (not a SIGPIPE death or a hang).
    if (const char * pause = ::getenv("WINSCP_PAUSE"))
    {
      out(L"[harness] pausing...");
      Sleep(1000 * atoi(pause));
      out(L"[harness] re-reading directory after pause");
      Terminal->ReadDirectory(true);
      out(FORMAT(L"[harness] re-read ok: %d entries", (Terminal->Files->Count)));
    }

    // Optional: change to a remote directory first (WINSCP_CD=/path). S3 needs it: the root only
    // lists buckets, so the transfer/ops self-tests must run inside one (WINSCP_CD=/testbucket).
    if (const char * cd = ::getenv("WINSCP_CD"))
    {
      Terminal->ChangeDirectory(UnicodeString(UTF8String(cd)));
      Terminal->ReadCurrentDirectory(); Terminal->ReadDirectory(false);
      out(FORMAT(L"[harness] cd %s : %d entries", (Terminal->CurrentDirectory, Terminal->Files->Count)));
    }

    // Optional transfer self-test (set WINSCP_XFER=1) — exercises CopyToRemote/CopyToLocal on
    // the current protocol (SFTP, or SCP via WINSCP_SCP). Round-trips /tmp/xfer-up.txt.
    if (::getenv("WINSCP_XFER") != nullptr)
    {
      // WINSCP_XFER_FILE=<local path> round-trips that file instead (e.g. a large random file whose
      // checksum the caller compares with the copy downloaded to /tmp/dl/).
      const char * xferFile = ::getenv("WINSCP_XFER_FILE");
      UnicodeString LocalFile = UnicodeString(UTF8String(xferFile ? xferFile : "/tmp/xfer-up.txt"));
      UnicodeString LocalName = ExtractFileName(LocalFile);
      if (xferFile == nullptr) { FILE * f = fopen("/tmp/xfer-up.txt", "w"); fputs("scp xfer test\n", f); fclose(f); }
      std::unique_ptr<TStrings> up(new TStringList()); up->Add(LocalFile);
      TCopyParamType cp; cp.Default();
      UnicodeString remoteDir = UnixIncludeTrailingBackslash(Terminal->CurrentDirectory);  // protocol-agnostic
      bool uok = Terminal->CopyToRemote(up.get(), remoteDir, &cp, cpNoConfirmation, NULL);
      out(FORMAT(L"[harness] SCP/SFTP UPLOAD ok=%d", ((int)uok)));

      Terminal->ReadCurrentDirectory(); Terminal->ReadDirectory(false);
      TRemoteFile * rf = NULL;
      for (int i = 0; i < Terminal->Files->Count; i++)
        if (Terminal->Files->Files[i]->FileName == LocalName) { rf = Terminal->Files->Files[i]; break; }
      std::unique_ptr<TStrings> dn(new TStringList());
      if (rf) dn->AddObject(UnixExcludeTrailingBackslash(rf->FullFileName), rf);   // no trailing '/' for directories
      bool dok = rf && Terminal->CopyToLocal(dn.get(), L"/tmp/dl/", &cp, cpNoConfirmation, NULL);
      out(FORMAT(L"[harness] SCP/SFTP DOWNLOAD ok=%d (rf=%d)", ((int)dok, (int)(rf!=NULL))));
    }

    // Optional file-ops self-test (set WINSCP_OPS=1) — mkdir / rename / delete on the current
    // protocol (SFTP, or SCP via WINSCP_SCP; SCP runs shell mkdir/mv/rm).
    if (::getenv("WINSCP_OPS") != nullptr)
    {
      TRemoteProperties props;
      UnicodeString opsDir = UnixIncludeTrailingBackslash(Terminal->CurrentDirectory);  // protocol-agnostic
      Terminal->CreateDirectory(opsDir + L"optest", &props);
      Terminal->ReadCurrentDirectory(); Terminal->ReadDirectory(false);
      TRemoteFile * d = NULL;
      for (int i = 0; i < Terminal->Files->Count; i++)
        if (Terminal->Files->Files[i]->FileName == UnicodeString(L"optest")) d = Terminal->Files->Files[i];
      out(FORMAT(L"[harness] OPS mkdir ok=%d", ((int)(d!=NULL))));
      if (d) Terminal->RenameFile(d, L"optest2");
      Terminal->ReadCurrentDirectory(); Terminal->ReadDirectory(false);
      TRemoteFile * d2 = NULL;
      for (int i = 0; i < Terminal->Files->Count; i++)
        if (Terminal->Files->Files[i]->FileName == UnicodeString(L"optest2")) d2 = Terminal->Files->Files[i];
      out(FORMAT(L"[harness] OPS rename ok=%d", ((int)(d2!=NULL))));
      if (d2) Terminal->DeleteFile(d2->FullFileName, d2, NULL);
      Terminal->ReadCurrentDirectory(); Terminal->ReadDirectory(false);
      bool gone = true;
      for (int i = 0; i < Terminal->Files->Count; i++)
        if (Terminal->Files->Files[i]->FileName == UnicodeString(L"optest2")) gone = false;
      out(FORMAT(L"[harness] OPS delete ok=%d", ((int)gone)));
    }

    Terminal->Close();
    out(L"[harness] Done.");
    return 0;
  }
  catch (Exception & E)
  {
    out(UnicodeString(L"[FATAL] ") + E.Message);
    ExtException * Ext = dynamic_cast<ExtException *>(&E);
    if ((Ext != nullptr) && (Ext->MoreMessages != nullptr))
      for (int i = 0; i < Ext->MoreMessages->Count; i++)
        out(UnicodeString(L"   | ") + Ext->MoreMessages->Strings[i]);
    return 1;
  }
  catch (...)
  {
    out(L"[FATAL] unknown exception");
    return 2;
  }
}
