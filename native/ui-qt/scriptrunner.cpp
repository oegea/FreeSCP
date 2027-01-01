//---------------------------------------------------------------------------
// scriptrunner.cpp — see scriptrunner.h. Compiled with the engine's flags.
//---------------------------------------------------------------------------
#include <ScriptShim.h>
#include "scriptrunner.h"
#include "scriptbridge.h"
#include "HierarchicalStorage.h"
#include "PuttyTools.h"
#include "PuttyIntf.h"
#include "Cryptography.h"
#include "FileMasks.h"
#include "FtpFileSystem.h"     // GetOpenSSLVersionText
#include "SynchronizeController.h"
#include <StrUtils.hpp>
#include <algorithm>
#include <atomic>
#include <cerrno>
#include <chrono>
#include <csignal>
#include <map>
#include <memory>
#include <mutex>
#include <poll.h>
#include <sys/ioctl.h>
#include <sys/stat.h>
#include <termios.h>
#include <unistd.h>

namespace
{
std::string ToU8(const UnicodeString & s) { return std::string(UTF8String(s).c_str()); }
UnicodeString FromU8(const std::string & s) { return UTF8ToString(RawByteString(s.c_str())); }
std::string T(const char * english) { return scriptbridge::text(english); }
#define TN(english) english       // (translated where it is used)

TScriptApplication g_application;
std::unique_ptr<TScriptGUIConfiguration> g_guiConfiguration;
TScriptWinConfiguration g_winConfiguration;
const scriptrunner::Host * g_host = nullptr;
std::vector<std::string> g_keys;              // converted private keys, deleted at the end
std::map<std::string, engine::ConnectOptions> g_sites;       // without passwords
std::map<std::string, std::string> g_unusable;               // sites that cannot be opened, and why: said when one is, not taken for the name of a host

//--- Ctrl+C ---
// The first one asks the script to stop, which closes its session; whoever presses it again does not want to wait.
volatile sig_atomic_t g_interrupted = 0;
struct termios g_terminal; volatile sig_atomic_t g_terminalChanged = 0;      // how the shell wants to have it back
void Restore() { if (g_terminalChanged) tcsetattr(STDIN_FILENO, TCSANOW, &g_terminal); }
void Interrupted(int)
{
  if (g_interrupted) { Restore(); _exit(RESULT_ANY_ERROR); }
  g_interrupted = 1;
}
void Ended(int Signal) { Restore(); signal(Signal, SIG_DFL); raise(Signal); }
// What is typed is shown only while a command (or the answer to a question that is no secret) is waited for. Turned off for a password alone, it was
// still on for the moment between the question and its answer, and who types fast, or pastes, saw the password.
struct TQuietTerminal
{
  TQuietTerminal()
  {
    // (in the background of a shell it is not ours to change: that would stop the program)
    if (g_terminalChanged || !isatty(STDIN_FILENO) || tcgetpgrp(STDIN_FILENO) != getpgrp() || tcgetattr(STDIN_FILENO, &g_terminal) != 0) return;
    Mine = true; g_terminalChanged = 1;
    for (const int S : { SIGTERM, SIGHUP, SIGQUIT }) signal(S, Ended);
    Set(0, ECHO);
  }
  ~TQuietTerminal() { if (Mine) { tcsetattr(STDIN_FILENO, TCSADRAIN, &g_terminal); g_terminalChanged = 0; } }
  TQuietTerminal(const TQuietTerminal &) = delete;
  static void Set(tcflag_t On, tcflag_t Off)
  {
    struct termios Now;
    if (!g_terminalChanged || tcgetattr(STDIN_FILENO, &Now) != 0) return;
    Now.c_lflag |= (g_terminal.c_lflag & On); Now.c_lflag &= ~Off;
    tcsetattr(STDIN_FILENO, TCSADRAIN, &Now);
  }
  bool Mine = false;
};

enum class TRead { Line, End, TimedOut, Interrupted };
std::string g_unread;                         // what came after the line
TRead ReadLine(std::string & Line, unsigned int TimeoutMs)
{
  auto Until = std::chrono::steady_clock::now() + std::chrono::milliseconds(TimeoutMs);
  for (;;)
  {
    if (const size_t End = g_unread.find('\n'); End != std::string::npos)
    {
      Line = g_unread.substr(0, End); g_unread.erase(0, End + 1);
      if (!Line.empty() && Line.back() == '\r') Line.pop_back();
      return TRead::Line;
    }
    if (g_interrupted) { g_interrupted = 0; g_unread.clear(); return TRead::Interrupted; }
    if (TimeoutMs > 0 && std::chrono::steady_clock::now() >= Until) return TRead::TimedOut;
    struct pollfd P = { STDIN_FILENO, POLLIN, 0 };
    if (poll(&P, 1, 50) <= 0) continue;
    char Buffer[4096];
    const ssize_t Read = ::read(STDIN_FILENO, Buffer, sizeof(Buffer));
    if (Read < 0 && (errno == EINTR || errno == EAGAIN)) continue;
    if (Read <= 0)
    {
      if (g_unread.empty()) return TRead::End;
      Line.swap(g_unread); g_unread.clear();   // a last line without an end
      return TRead::Line;
    }
    g_unread.append(Buffer, Read);
    Until = std::chrono::steady_clock::now() + std::chrono::milliseconds(TimeoutMs);
  }
}

//--- the console ---
class TUnixConsole : public TConsole
{
public:
  TUnixConsole(bool StdOut, bool Chunked, bool StdIn, bool NoInteractiveInput) :
    FStdOut(StdOut), FChunked(Chunked), FStdIn(StdIn), FNoInput(NoInteractiveInput || StdIn), FMessages(StdOut ? STDERR_FILENO : STDOUT_FILENO), FLive(isatty(FMessages)) {}
  virtual __fastcall ~TUnixConsole() { Flush(); }

  virtual void __fastcall Print(UnicodeString Str, bool FromBeginning, bool)
  {
    // Progress is one line, written again and again. In a file only its last state is of any use (as winscp.com).
    std::lock_guard<std::mutex> Lock(FMutex);
    const std::string Text = ToU8(Str);
    if (FromBeginning && !FLive)
    {
      if (!Text.empty() && Text[0] == '\n') { WriteAll(FMessages, FPending + "\n"); FPending = Text.substr(1); }
      else FPending = Text;
      const size_t End = FPending.find_last_not_of(" \b"); FPending.erase(End == std::string::npos ? 0 : End + 1);
      return;
    }
    if (!FPending.empty()) { WriteAll(FMessages, FPending); FPending.clear(); }
    if (FromBeginning && !Text.empty() && Text[0] == '\n') WriteAll(FMessages, "\n\r" + Text.substr(1));
    else WriteAll(FMessages, (FromBeginning ? "\r" : "") + Text);
  }
  virtual bool __fastcall Input(UnicodeString & Str, bool Echo, unsigned int Timer)
  {
    Flush();
    std::string Line;
    TRead Result;
    {
      if (Echo) TQuietTerminal::Set(ECHO, 0);
      Result = ReadLine(Line, Timer);
      if (Echo) TQuietTerminal::Set(0, ECHO);
    }
    if (Result != TRead::Line || !Echo) Print(L"\n", false, false);
    if (Result == TRead::Interrupted) FAbort = true;
    Str = FromU8(Line);
    std::fill(Line.begin(), Line.end(), '\0');
    return Result == TRead::Line;
  }
  virtual int __fastcall Choice(UnicodeString Options, int Cancel, int Break, int, int Timeouted, bool Timeouting, unsigned int Timer, UnicodeString)
  {
    Flush();
    const auto Until = std::chrono::steady_clock::now() + std::chrono::milliseconds(Timer);
    if (!isatty(STDIN_FILENO))
    {
      // nobody is there to choose
      if (!Timeouting) return Break;
      while (std::chrono::steady_clock::now() < Until) { if (Aborting()) return Break; std::this_thread::sleep_for(std::chrono::milliseconds(20)); }
      return Timeouted;
    }
    TQuietTerminal::Set(0, ICANON);
    struct TBack { ~TBack() { TQuietTerminal::Set(ICANON, 0); } } Back;
    for (;;)
    {
      if (Aborting()) return Break;
      if (Timer > 0 && std::chrono::steady_clock::now() >= Until) return Timeouted;
      struct pollfd P = { STDIN_FILENO, POLLIN, 0 };
      if (poll(&P, 1, 50) <= 0) continue;
      char C = 0;
      const ssize_t Read = ::read(STDIN_FILENO, &C, 1);
      if (Read == 0) return Break;
      if (Read < 0) { if (errno == EINTR || errno == EAGAIN) continue; return Break; }
      if (C == 27) { tcflush(STDIN_FILENO, TCIFLUSH); return Cancel; }       // (Escape, or a key that sends more than one character)
      if (static_cast<unsigned char>(C) >= 0x80) continue;
      const int P1 = Options.Pos(AnsiUpperCase(UnicodeString(static_cast<wchar_t>(C), 1)));
      if (C != ' ' && P1 > 0) return P1;
    }
  }
  virtual bool __fastcall HasFlag(TConsoleFlag Flag) const
  {
    switch (Flag)
    {
      case cfLimitedOutput: case cfLiveOutput: return FLive;
      case cfNoInteractiveInput: return FNoInput;
      case cfInteractive: return isatty(STDIN_FILENO);
      case cfCommandLineOnly: return true;
      case cfStdOut: return FStdOut;
      case cfStdIn: return FStdIn;
      default: return false;
    }
  }
  virtual bool __fastcall PendingAbort() { const bool R = FAbort || g_interrupted || FBroken; FAbort = false; g_interrupted = 0; return R; }
  virtual void __fastcall SetTitle(UnicodeString) {}
  virtual void __fastcall WaitBeforeExit() {}
  virtual void __fastcall Progress(TScriptProgress &) {}
  // (FTP calls these two from another thread)
  virtual void __fastcall TransferOut(const unsigned char * Data, size_t Len)
  {
    if (FBroken) return;
    try
    {
    if (FChunked)
    {
      char Head[32]; snprintf(Head, sizeof(Head), "%zx\r\n", Len);
      WriteAll(STDOUT_FILENO, Head);
      if (Len > 0) WriteAll(STDOUT_FILENO, Data, Len);
      WriteAll(STDOUT_FILENO, "\r\n");
    }
    else if (Len > 0) WriteAll(STDOUT_FILENO, Data, Len);
    }
    catch (Exception & E) { Broken(E); }
  }
  virtual size_t __fastcall TransferIn(unsigned char * Data, size_t Len)
  {
    size_t Done = 0;
    while (Done < Len)
    {
      // (the signal of Ctrl+C may have come to another thread: so this does not wait for ever)
      if (g_interrupted || FBroken) { if (std::this_thread::get_id() == FThread) Abort(); break; }
      struct pollfd P = { STDIN_FILENO, POLLIN, 0 };
      if (poll(&P, 1, 200) == 0) continue;
      const ssize_t Read = ::read(STDIN_FILENO, Data + Done, Len - Done);
      if (Read < 0 && (errno == EINTR || errno == EAGAIN)) continue;
      if (Read < 0) { try { throw EOSExtException(L"Cannot read the standard input."); } catch (Exception & E) { Broken(E); break; } }
      if (Read == 0) break;
      Done += Read;
    }
    return Done;
  }
  virtual UnicodeString __fastcall FinalLogMessage() { return UnicodeString(); }

private:
  const bool FStdOut, FChunked, FStdIn, FNoInput;
  const int FMessages;
  const bool FLive;
  bool FAbort = false;
  std::atomic<bool> FBroken{false};         // the standard output or input: what follows is of no use
  const std::thread::id FThread = std::this_thread::get_id();
  std::mutex FMutex;
  std::string FPending;

  // FTP transfers on a thread of FileZilla's, where nobody catches an exception: the program ended there. It is said, and the script stops.
  void Broken(Exception & E)
  {
    if (std::this_thread::get_id() == FThread) throw;
    if (!FBroken.exchange(true)) fprintf(stderr, "\n%s\n", scriptbridge::explain(E).c_str());
  }
  bool Aborting() { if (g_interrupted) { g_interrupted = 0; FAbort = true; } return FAbort; }
  void Flush() { std::lock_guard<std::mutex> Lock(FMutex); if (!FPending.empty()) { WriteAll(FMessages, FPending); FPending.clear(); } }
  static void WriteAll(int Fd, const std::string & Text) { WriteAll(Fd, reinterpret_cast<const unsigned char *>(Text.data()), Text.size()); }
  static void WriteAll(int Fd, const unsigned char * Data, size_t Len)
  {
    while (Len > 0)
    {
      const ssize_t Written = ::write(Fd, Data, Len);
      if (Written < 0 && errno == EINTR) continue;
      if (Written < 0 && errno == EAGAIN) { struct pollfd P = { Fd, POLLOUT, 0 }; poll(&P, 1, 1000); continue; }
      // A file that goes to the standard output is not complete then. Messages nobody reads are no reason to stop.
      if (Written < 0) { if (Fd == STDOUT_FILENO) throw EOSExtException(L"Cannot write to the standard output."); return; }
      Data += Written; Len -= Written;
    }
  }
};

//--- the command line ---
// WinSCP's switches start with "/" or "-". A path starts with "/" here, so that is a switch only if it is one of these.
const char * const kSwitches[] = { "script", "command", "parameter", "console", "log", "loglevel", "logsize", "xmllog", "xmlgroups", "xmllogrequired", "ini", "rawconfig",
  "stdout", "stdin", "nointeractiveinput", "help", "info", "copyid", "identity", "privatekey", "hostkey", "username", "password", "passphrase", "newpassword",
  "keygen", "output", "comment", "changepassphrase", "fingerprintscan", "passwordsfromfiles", "clientcert", "certificate", "passive", "implicit", "explicit", "timeout", "rawsettings", "sessionname", "filezilla", "rawtransfersettings", "batchsettings" };
std::string SwitchName(const std::string & Argument)
{
  size_t Start = 0;
  if (Argument.compare(0, 2, "--") == 0) Start = 2; else if (!Argument.empty() && (Argument[0] == '-' || Argument[0] == '/')) Start = 1;
  if (Start == 0) return std::string();
  std::string Name = Argument.substr(Start, Argument.find_first_of("=:[", Start) - Start);
  for (char & C : Name) C = static_cast<char>(tolower(static_cast<unsigned char>(C)));
  for (const char * Known : kSwitches) if (Name == Known) return Name;
  return Argument == "/?" || Argument == "-?" ? "help" : std::string();
}
class TScriptParams : public TOptions
{
public:
  explicit TScriptParams(const std::vector<std::string> & Arguments)
  {
    FSwitchMarks = L"-";
    bool Plain = false;
    for (const std::string & A : Arguments)
    {
      if (!Plain && (A == "//" || A == "--")) { Plain = true; Add(L"--"); continue; }        // no switches from here on
      if (Plain) { Add(FromU8(A)); continue; }
      const std::string Name = SwitchName(A);
      if (Name.empty()) { Add(FromU8(A)); continue; }
      const size_t Value = A.find_first_of("=:[", 1);
      Add(FromU8("-" + Name + (Value == std::string::npos ? std::string() : A.substr(Value))));
    }
  }
};

UnicodeString g_exeName;
void Help(TConsole * Console)
{
  // (WinSCP's texts speak of its Windows programs)
  const UnicodeString P = g_exeName;
  Console->PrintLine(FromU8("FreeSCP " + g_host->version));
  Console->PrintLine();
  Console->PrintLine(FromU8(T("Syntax:")));
  Console->PrintLine(P + L" -console [site | URL]");
  Console->PrintLine(P + L" [site | URL] -script=<file> [-parameter // param1 ...]");
  Console->PrintLine(P + L" [site | URL] -command \"cmd1\" \"cmd2\" ...");
  Console->PrintLine(P + L" -copyid -identity=<file> <site | URL>");
  Console->PrintLine(P + L" -keygen <file> [-output=<file>] [-changepassphrase] [-comment=<text>] [-certificate=<file>]");
  Console->PrintLine(P + L" -fingerprintscan <site | URL>");
  Console->PrintLine(P + L" -batchsettings <site mask> <setting1=value1> <setting2=value2> ...");
  Console->PrintLine(P + L" -info");
  Console->PrintLine();
  const std::pair<const wchar_t *, int> Switches[] = {
    { L"-script=", USAGE_SCRIPT }, { L"-command", USAGE_COMMAND }, { L"-parameter", USAGE_PARAMETER }, { L"-stdout", USAGE_STDOUT }, { L"-stdin", USAGE_STDIN },
    { L"-nointeractiveinput", USAGE_INTERACTIVEINPUT }, { L"-log=", USAGE_LOG }, { L"-loglevel=", USAGE_LOGLEVEL }, { L"-logsize=", USAGE_LOGSIZE }, { L"-xmllog=", USAGE_XMLLOG },
    { L"-xmlgroups", USAGE_XMLGROUPS }, { L"-ini=", USAGE_INI }, { L"-rawconfig", USAGE_RAWCONFIG }, { L"-privatekey=", USAGE_PRIVATEKEY }, { L"-hostkey=", USAGE_HOSTKEY },
    { L"-username", USAGE_USERNAME }, { L"-password", USAGE_PASSWORD }, { L"-passwordsfromfiles", USAGE_PASSWORDSFROMFILES }, { L"-clientcert=", USAGE_CLIENTCERT },
    { L"-certificate=", USAGE_CERTIFICATE }, { L"-passphrase=", USAGE_PASSPHRASE }, { L"-passive=", USAGE_PASSIVE }, { L"-implicit", USAGE_IMPLICIT }, { L"-explicit", USAGE_EXPLICIT },
    { L"-timeout=", USAGE_TIMEOUT }, { L"-rawsettings", USAGE_RAWSETTINGS }, { L"-copyid", USAGE_COPYID }, { L"-info", USAGE_INFO }, { L"-help", USAGE_HELP } };
  for (const auto & S : Switches)
  {
    UnicodeString Label = UnicodeString(L" ") + S.first; Label += UnicodeString::StringOfChar(L' ', 23 - Label.Length());
    UnicodeString Desc = ReplaceText(LoadStr(S.second), L"%APP%", P);
    // in lines of 80 characters
    const int Width = 80 - Label.Length() - 1;
    while (!Desc.IsEmpty())
    {
      UnicodeString Line = CutToChar(Desc, L'\n', true);
      do
      {
        int Cut = Line.Length();
        if (Cut > Width) { Cut = Width; while (Cut > 0 && Line[Cut] != L' ') Cut--; if (Cut == 0) Cut = Width; }
        Console->PrintLine(Label + Line.SubString(1, Cut).TrimRight());
        Line.Delete(1, Cut); Line = Line.TrimLeft();
        Label = UnicodeString::StringOfChar(L' ', 23);
      }
      while (!Line.IsEmpty());
    }
  }
  Console->PrintLine();
  Console->PrintLine(FromU8(T("The commands are WinSCP's. \"help\" in the console lists them, \"help <command>\" explains one.")));
  Console->PrintLine(L"https://winscp.net/eng/docs/scripting");
}
void PrintList(TConsole * Console, const UnicodeString & Caption, TStrings * AList)
{
  std::unique_ptr<TStrings> List(AList);
  Console->PrintLine(Caption);
  for (int I = 0; I < List->Count; I++) Console->PrintLine(List->Strings[I]);
  Console->PrintLine();
}
void Info(TConsole * Console)
{
  Console->PrintLine(FORMAT(L"SSH implementation: PuTTY %s", (GetPuTTYVersion())));
  Console->PrintLine();
  PrintList(Console, L"SSH encryption ciphers:", SshCipherList());
  PrintList(Console, L"SSH key exchange algorithms:", SshKexList());
  PrintList(Console, L"SSH host key algorithms:", SshHostKeyList());
  PrintList(Console, L"SSH MAC algorithms:", SshMacList());
  Console->PrintLine(FORMAT(L"TLS/SSL implementation: %s", (GetOpenSSLVersionText())));
  Console->PrintLine();
  PrintList(Console, L"TLS/SSL cipher suites:", TlsCipherList());
}

// /log, /loglevel, /logsize, /xmllog
void Logging(TScriptParams & Params)
{
  // A name without a directory: here, where the user is, not where the engine would put it
  auto FileOf = [](UnicodeString Name) { if (!Name.IsEmpty() && Name[1] != L'/' && Name[1] != L'%') Name = IncludeTrailingBackslash(GetCurrentDir()) + Name; return Name; };
  UnicodeString Value;
  // (what is no number is passed over, as by WinSCP)
  if (Params.FindSwitch(L"loglevel", Value))
  {
    if (const int P = Value.Pos(L"*"); P > 0)
    {
      bool Sensitive = true;
      Value.Delete(P, 1);
      if (P <= Value.Length() && Value[P] == L'-') { Sensitive = false; Value.Delete(P, 1); }
      Value = Value.Trim();
      Configuration->TemporaryLogSensitive(Sensitive);
    }
    int Level = 0;
    if (!Value.IsEmpty() && TryStrToInt(Value, Level) && Level >= -1) Configuration->TemporaryLogProtocol(Level);
  }
  if (Params.FindSwitch(L"logsize", Value))
  {
    int Count = 0; __int64 Size = 0;
    if (const int P = Value.Pos(L"*"); P > 1) { if (!TryStrToInt(Value.SubString(1, P - 1), Count)) Count = -1; Value.Delete(1, P); Value = Value.Trim(); }
    if (Count >= 0 && !Value.IsEmpty() && TryStrToSize(Value, Size)) { Configuration->TemporaryLogMaxCount(Count); Configuration->TemporaryLogMaxSize(Size); }
  }
  if (Params.FindSwitch(L"log", Value) && !Value.IsEmpty()) Configuration->TemporaryLogging(FileOf(Value));
  if (Params.FindSwitch(L"xmllog", Value) && !Value.IsEmpty())
  {
    Configuration->TemporaryActionsLogging(FileOf(Value));
    if (Params.FindSwitch(L"xmllogrequired")) Configuration->LogActionsRequired = true;
  }
}

//--- the saved sites ---
// Their names and settings are known from the start, as `open <name>` looks for them. A password is read when its site is opened.
void LoadSites()
{
  // The engine takes the first one that matches, also as the beginning of "name/directory", and does not tell "Work" from "WORK". So the longer
  // names come first ("Work/web" is a site, not the directory /web of the site "Work"), and names that only differ in case are refused.
  std::vector<std::string> Names = g_host->sites;
  std::stable_sort(Names.begin(), Names.end(), [](const std::string & A, const std::string & B) { return A.size() > B.size(); });
  StoredSessions->AutoSort = false;
  const auto Unusable = [](const std::string & Name, const std::string & Why)
  {
    g_unusable[Name] = Why;
    std::unique_ptr<TSessionData> Data(new TSessionData(L"")); Data->HostName = L"-";
    if (StoredSessions->FindByName(FromU8(Name)) == nullptr) StoredSessions->NewSession(FromU8(Name), Data.get());
  };
  for (const std::string & Name : Names)
  {
    const auto Twin = std::find_if(Names.begin(), Names.end(), [&](const std::string & N) { return N != Name && SameText(FromU8(N), FromU8(Name)); });
    if (Twin != Names.end()) { Unusable(Name, T("There are two saved sites whose names differ only in upper and lower case. Rename one of them.") + " (" + Name + ", " + *Twin + ")"); continue; }
    engine::ConnectOptions O;
    if (!g_host->site(Name, false, O)) continue;
    g_sites[Name] = O;
    std::unique_ptr<TSessionData> Data(new TSessionData(L""));
    std::vector<std::string> None;
    O.commandsUnseen = false; O.encryptFiles = false; O.keyFile.clear();       // (the key for the files is a secret: see Secrets)
    O.keyFile.clear(); O.tunnelKeyFile.clear();
    try { scriptbridge::configure(Data.get(), O, None); } catch (Exception & E) { scriptbridge::removeKeys(None); Unusable(Name, scriptbridge::explain(E)); continue; }
    const engine::ConnectOptions & S = g_sites[Name];
    if (S.protocol == engine::Protocol::Sftp || S.protocol == engine::Protocol::Scp) Data->PublicKeyFile = FromU8(S.keyFile);
    if (S.tunnel) Data->TunnelPublicKeyFile = FromU8(S.tunnelKeyFile);
    Data->RemoteDirectory = FromU8(S.remoteDir); Data->LocalDirectory = FromU8(S.localDir);
    StoredSessions->NewSession(FromU8(Name), Data.get());
  }
}
void Secrets(TSessionData * Data)
{
  if (const auto Bad = g_unusable.find(ToU8(Data->Name)); Bad != g_unusable.end()) throw Exception(FromU8(Bad->second));
  const auto Site = g_sites.find(ToU8(Data->Name));
  if (Site == g_sites.end()) return;
  const engine::ConnectOptions & S = Site->second;
  if (S.commandsUnseen && !engine::siteCommands(S).empty())
    throw Exception(FromU8(T("This site was imported, and its settings have commands that are run on this computer or on the server. Open it in FreeSCP first, where you can see and confirm them.")));
  // "open <site> -username=other", or an address that only looks like a site: not with this site's passwords
  const bool Same = SameText(Data->HostName, FromU8(S.host)) && Data->PortNumber == (S.protocol == engine::Protocol::Rclone ? 0 : S.port) && (Data->UserNameExpanded == FromU8(S.user) || Data->S3CredentialsEnv);
  engine::ConnectOptions O;
  if (!g_host->site(Site->first, true, O)) throw Exception(FromU8(T("The saved site could not be read.")));
  const bool WithKey = !O.keyFile.empty();
  if (Same)
  {
    if (!O.password.empty() && Data->Password.IsEmpty() && Data->Passphrase.IsEmpty() && !Data->S3CredentialsEnv)
    {
      if (!WithKey) Data->Password = FromU8(O.password);
      else if (Data->PublicKeyFile == FromU8(O.keyFile)) Data->Passphrase = FromU8(O.password);
    }
    if (!O.s3Token.empty() && !Data->S3CredentialsEnv) Data->S3SessionToken = FromU8(O.s3Token);
    if (!O.ftpAccount.empty()) Data->FtpAccount = FromU8(O.ftpAccount);
    if (!O.certPass.empty() && Data->Passphrase.IsEmpty() && Data->TlsCertificateFile == FromU8(O.tlsCert)) Data->Passphrase = FromU8(O.certPass);
  }
  if (O.encryptFiles)
  {
    // (as the interface does it: ConfigureSessionData. Without the key the files would go up readable)
    if (O.encryptKey.empty()) throw Exception(FromU8(T("This site encrypts files, and its encryption key could not be read.")));
    if (O.protocol != engine::Protocol::Sftp) throw Exception(FromU8(T("Files can be encrypted with the SFTP protocol only.")));
    Data->FSProtocol = fsSFTPonly; Data->EncryptKey = FromU8(O.encryptKey); Data->UsePosixRename = false;
  }
  if (O.tunnel && Data->Tunnel && SameText(Data->TunnelHostName, FromU8(O.tunnelHost)))
  { if (O.tunnelKeyFile.empty()) Data->TunnelPassword = FromU8(O.tunnelPassword); else Data->TunnelPassphrase = FromU8(O.tunnelPassword); }
  if (!O.proxyPassword.empty() && SameText(Data->ProxyHost, FromU8(O.proxyHost))) Data->ProxyPassword = FromU8(O.proxyPassword);
}
} // namespace

TScriptApplication * Application = &g_application;
TScriptGUIConfiguration * GUIConfiguration = nullptr;
TScriptWinConfiguration * WinConfiguration = &g_winConfiguration;
bool TScriptWinConfiguration::ValidateMasterPassword(const UnicodeString &) { return true; }     // (the master password is the interface's: secrets.h)
void TScriptWinConfiguration::SetMasterPassword(const UnicodeString &) {}
UnicodeString __fastcall FormatMainFormCaption(const UnicodeString & Caption) { return Caption; }

// The words of the answers; the accelerators are made by the code below that prints them
static void __fastcall ScriptAnswerCaption(unsigned int Answer, UnicodeString &, UnicodeString & Caption)
{
  const struct { unsigned int A; const char * C; } All[] = { { qaYes, TN("&Yes") }, { qaNo, TN("&No") }, { qaOK, TN("OK") }, { qaCancel, TN("Cancel") }, { qaAbort, TN("&Abort") }, { qaRetry, TN("&Retry") }, { qaIgnore, TN("&Ignore") },
    { qaAll, TN("A&ll") }, { qaNoToAll, TN("N&o to All") }, { qaYesToAll, TN("Yes to &All") }, { qaHelp, TN("&Help") }, { qaSkip, TN("&Skip") }, { qaReport, TN("Re&port") } };
  for (const auto & B : All) if (B.A == Answer) { Caption = FromU8(T(B.C)); return; }
  Caption = L"?";
}

void __fastcall TFreeScpScript::ConnectTerminal(TTerminal * ATerminal)
{
  TSessionData * Data = ATerminal->SessionData;
  if (dynamic_cast<TSecondaryTerminal *>(ATerminal) == nullptr)
  {
    Secrets(Data);
    if (Data->FSProtocol == fsRclone) throw Exception(FromU8(T("Cloud storages cannot be used in scripts yet.")));
    // (the shell leaves "~" alone inside of quotes, and a script file never sees a shell)
    auto Home = [](const UnicodeString & File) { return File.SubString(1, 2) == L"~/" ? GetEnvironmentVariable(L"HOME") + File.SubString(2, File.Length()) : File; };
    Data->PublicKeyFile = Home(Data->PublicKeyFile); Data->TunnelPublicKeyFile = Home(Data->TunnelPublicKeyFile); Data->TlsCertificateFile = Home(Data->TlsCertificateFile);
    // OpenSSH's keys are converted for PuTTY's code, as the interface does
    for (const bool Tunnel : { false, true })
    {
      const UnicodeString File = Tunnel ? (Data->Tunnel ? Data->TunnelPublicKeyFile : UnicodeString()) : Data->PublicKeyFile;
      if (File.IsEmpty() || !IsSshProtocol(Data->FSProtocol)) continue;
      const TKeyType Type = KeyType(File);
      if (Type != ktOpenSSHPEM && Type != ktOpenSSHNew && Type != ktSSHCom) continue;
      UnicodeString Passphrase = Tunnel ? Data->TunnelPassphrase : Data->Passphrase, Comment;
      UnicodeString Ready;
      for (int Attempt = 0; Ready.IsEmpty(); Attempt++)
      {
        if (Passphrase.IsEmpty() && IsKeyEncrypted(Type, File, Comment))
        {
          std::unique_ptr<TStrings> Prompts(new TStringList()), Results(new TStringList());
          Prompts->Add(FMTLOAD(PROMPT_KEY_PASSPHRASE, (Comment))); Results->Add(L"");
          bool Given = false;
          if (OnTerminalPromptUser) OnTerminalPromptUser(ATerminal, pkPassphrase, UnicodeString(), UnicodeString(), Prompts.get(), Results.get(), Given, nullptr);
          Passphrase = Results->Strings[0];
          if (!Given || Passphrase.IsEmpty()) Abort();
        }
        const UnicodeString Tried = Passphrase;
        try { Ready = scriptbridge::prepareKey(ToU8(File), Passphrase, g_keys); }
        catch (Exception & E)
        {
          if (Attempt >= 2 || Tried.IsEmpty() || Batch != TScript::BatchOff) throw;
          PrintLine(FromU8(scriptbridge::explain(E)), true); Passphrase = UnicodeString();
        }
      }
      if (Tunnel) { Data->TunnelPublicKeyFile = Ready; Data->TunnelPassphrase = Passphrase; }
      else { Data->PublicKeyFile = Ready; Data->Passphrase = Passphrase; }
    }
  }
  TManagementScript::ConnectTerminal(ATerminal);
}

//--- WinSCP's own (see CMakeLists.txt) ---
// %NAME%, as WinSCP expands it in every command (the engine's own function does nothing here: file names have "%" in them). A name that is not set stays.
static UnicodeString ScriptExpandEnvironment(const UnicodeString & Command)
{
  const std::string s = ToU8(Command); std::string r;
  for (size_t i = 0; i < s.size(); )
  {
    const size_t End = s[i] == '%' ? s.find('%', i + 1) : std::string::npos;
    const std::string Name = End == std::string::npos ? std::string() : s.substr(i + 1, End - i - 1);
    const char * Value = Name.empty() || Name.find_first_of(" /=\"'") != std::string::npos ? nullptr : getenv(Name.c_str());
    if (Value != nullptr) { r += Value; i = End + 1; } else r += s[i++];
  }
  return FromU8(r);
}
#define ExpandEnvironmentVariables ScriptExpandEnvironment
#define TManagementScript TFreeScpScript
#define AnswerNameAndCaption ScriptAnswerCaption
#include "ConsoleRunnerPart.cpp"
static int __fastcall HandleException(TConsole * Console, Exception & E)
{
  UnicodeString Message;
  if (ExceptionFullMessage(&E, Message)) Console->PrintLine(Message.TrimRight(), true);
  return RESULT_ANY_ERROR;
}
#define TProgramParams TScriptParams
#define KEYGEN_SWITCH L"KeyGen"              // WinInterface.h
#define KEYGEN_OUTPUT_SWITCH L"Output"
#define KEYGEN_COMMENT_SWITCH L"Comment"
#define KEYGEN_CHANGE_PASSPHRASE_SWITCH L"ChangePassphrase"
#define KEYGEN_CERTIFICATE_SWITCH L"Certificate"
#define FINGERPRINTSCAN_SWITCH L"FingerprintScan"
#define CheckLogParam(P) Logging(*P)
#include "KeyGenPart.cpp"
#undef CheckLogParam
#undef TProgramParams
#undef AnswerNameAndCaption
#undef TManagementScript
#undef ExpandEnvironmentVariables

// WinSCP's BatchSettings (ConsoleRunner.cpp), for our saved sites: its settings are applied to a session made of the site, and what they
// have changed there is stored. Passwords are never read for it.
int BatchSettings(TConsole * Console, TStrings * Arguments)
{
  if (Arguments->Count < 1) throw Exception(LoadStr(BATCH_SET_NO_MASK));
  if (Arguments->Count < 2) throw Exception(LoadStr(BATCH_SET_NO_SETTINGS));
  TFileMasks Mask(Arguments->Strings[0]);
  Arguments->Delete(0);
  for (int i = 0; i < Arguments->Count; i++)
  {
    const UnicodeString Name = Arguments->Names[i].LowerCase();
    if (Name.IsEmpty()) throw Exception(FromU8(T("This is not a setting with a value (name=value):")) + L" " + Arguments->Strings[i]);
    // (they are kept in the keychain or encrypted, and a command line is seen by others)
    if (Name != L"authkipassword" && (Name.Pos(L"password") > 0 || Name.Pos(L"passphrase") > 0 || Name.Pos(L"encryptkey") > 0 || Name.Pos(L"sessiontoken") > 0 || Name == L"ftpaccount"))
      throw Exception(FromU8(T("Passwords and keys cannot be changed this way:")) + L" " + Arguments->Names[i]);
  }
  std::unique_ptr<TOptionsStorage> Storage(new TOptionsStorage(Arguments, false));
  int Matches = 0, Changes = 0, Result = RESULT_SUCCESS;
  for (const std::string & Site : g_host->sites)
  {
    engine::ConnectOptions Stored;
    if (!Mask.Matches(FromU8(Site), false, false) || !g_host->site(Site, false, Stored)) continue;
    Matches++;
    std::unique_ptr<TSessionData> Data(new TSessionData(L""));
    scriptbridge::stored(Data.get(), Stored, g_keys);
    std::unique_ptr<TSessionData> Original(new TSessionData(L"")); Original->CopyData(Data.get());
    const engine::ConnectOptions Before = scriptbridge::options(Data.get());
    bool Unsafe;
    Data->ApplyRawSettings(Storage.get(), false, true, Unsafe);
    // (the engine takes "automatic" from the offset if it is not told, whatever it was)
    if (!Storage->ValueExists(L"TimeDifference") && !Storage->ValueExists(L"TimeDifferenceAuto")) Data->TimeDifferenceAuto = Original->TimeDifferenceAuto;
    const int Done = g_host->change(Site, Before, scriptbridge::options(Data.get()));
    if (Done == -2)
    {
      Console->PrintLine(FromU8(Site) + L" \u2013 " + LoadStr(BATCH_SET_NOT_CHANGED));
      Console->PrintLine(L"  " + FromU8(T("The stored passphrase of its key would be sent to the server as a password, or the other way round. Change this site in FreeSCP.")));
      Result = RESULT_ANY_ERROR; continue;
    }
    if (Done < 0) throw Exception(FromU8(T("The settings of FreeSCP cannot be written.")));
    if (Done > 0) Changes++;
    Console->PrintLine(FromU8(Site) + L" \u2013 " + LoadStr(Done > 0 ? BATCH_SET_CHANGED : BATCH_SET_NOT_CHANGED));
    // (the engine knows it, but a site of ours does not keep it: "Not changed" alone would sound as if it had been so before)
    if (Done == 0 && !Original->IsSame(Data.get(), false)) { Console->PrintLine(L"  " + FromU8(T("The site cannot keep this setting, or it does not count for it."))); Result = RESULT_ANY_ERROR; }
  }
  Console->PrintLine(FMTLOAD(BATCH_SET_SUMMARY, (Matches, Changes)));
  return Result;
}

namespace scriptrunner
{
bool wanted(const std::vector<std::string> & arguments)
{
  for (const std::string & A : arguments)
  {
    const std::string Name = SwitchName(A);
    for (const char * Mode : { "script", "command", "console", "help", "info", "copyid", "keygen", "fingerprintscan", "batchsettings" }) if (Name == Mode) return true;
  }
  return false;
}

bool askHidden(const std::string & prompt, std::string & answer)
{
  if (!isatty(STDIN_FILENO)) return false;
  TQuietTerminal Quiet;                      // (if it is not already)
  fprintf(stderr, "%s ", prompt.c_str()); fflush(stderr);
  const TRead Result = ReadLine(answer, 0);
  fputs("\n", stderr);
  return Result == TRead::Line && !answer.empty();
}

int run(const std::vector<std::string> & arguments, const Host & host)
{
  g_host = &host;
  signal(SIGPIPE, SIG_IGN);
  struct sigaction Act = {}; Act.sa_handler = Interrupted; sigemptyset(&Act.sa_mask); sigaction(SIGINT, &Act, nullptr);

  int Result = RESULT_SUCCESS;
  TQuietTerminal Quiet;
  std::unique_ptr<TUnixConsole> Console;
  try
  {
    scriptbridge::init();
    FormatSettings.ShortDateFormat = L"yyyy-mm-dd"; FormatSettings.ShortTimeFormat = L"hh:nn:ss";      // `lls`
    TScriptParams Params(arguments);
    g_exeName = FromU8(host.program);
    UnicodeString Value;
    bool StdOut = Params.FindSwitch(L"stdout", Value); const bool Chunked = SameText(Value, L"chunked");
    if (StdOut && !Value.IsEmpty() && !Chunked && !SameText(Value, L"binary")) throw Exception(FMTLOAD(SCRIPT_VALUE_UNKNOWN, (Value, L"stdout")));
    const bool StdIn = Params.FindSwitch(L"stdin", Value);
    if (StdIn && !Value.IsEmpty() && !SameText(Value, L"binary")) throw Exception(FMTLOAD(SCRIPT_VALUE_UNKNOWN, (Value, L"stdin")));
    Console.reset(new TUnixConsole(StdOut, Chunked, StdIn, Params.FindSwitch(L"nointeractiveinput")));

    if (Params.FindSwitch(L"help")) { Help(Console.get()); return RESULT_SUCCESS; }
    if (Params.FindSwitch(L"info")) { Info(Console.get()); return RESULT_SUCCESS; }

    if (Params.FindSwitch(KEYGEN_SWITCH)) { umask(077); return KeyGen(Console.get(), &Params); }      // (a private key is for the user alone; ssh refuses others)

    if (std::unique_ptr<TStrings> Arguments(new TStringList()); Params.FindSwitch(L"batchsettings", Arguments.get()))
    {
      if (Params.FindSwitch(L"ini")) throw Exception(FromU8(T("-batchsettings changes the saved sites of FreeSCP: it cannot be combined with -ini.")));
      Result = BatchSettings(Console.get(), Arguments.get()); scriptbridge::removeKeys(g_keys); return Result;
    }

    // "nul": nothing is read and nothing remembered, no saved sites and no known servers
    bool Sites = true;
    if (Params.FindSwitch(L"ini", Value) && !Value.IsEmpty())
    {
      Sites = false;
      if (SameText(Value, INI_NUL)) Configuration->SetNulStorage();
      else
      {
        if (Value[1] != L'/') Value = IncludeTrailingBackslash(GetCurrentDir()) + Value;
        Configuration->SetExplicitIniFileStorageName(Value);
        bool SessionList = true;
        std::unique_ptr<THierarchicalStorage> Storage(Configuration->CreateScpStorage(SessionList));
        if (Storage->OpenSubKey(Configuration->StoredSessionsSubKey, false)) StoredSessions->Load(Storage.get());
      }
    }
    std::unique_ptr<TStrings> RawConfig(new TStringList());
    if (Params.FindSwitch(L"rawconfig", RawConfig.get())) 
    {
      Configuration->OptionsStorage = RawConfig.get();
      std::unique_ptr<THierarchicalStorage> Storage(Configuration->CreateConfigStorage());
      Configuration->Load(Storage.get());
    }
    if (Sites) LoadSites();
    if (Params.FindSwitch(FINGERPRINTSCAN_SWITCH)) { Result = FingerprintScan(Console.get(), &Params); scriptbridge::removeKeys(g_keys); return Result; }
    g_guiConfiguration.reset(new TScriptGUIConfiguration()); GUIConfiguration = g_guiConfiguration.get();
    if (Sites) scriptbridge::transfer(GUIConfiguration->DefaultCopyParam, g_host->transfer());

    std::unique_ptr<TStrings> Commands(new TStringList()), ScriptParameters(new TStringList());
    const bool CopyId = Params.FindSwitch(L"copyid");
    if (CopyId)
    {
      UnicodeString File;
      if (!Params.FindSwitch(L"identity", File) || File.IsEmpty()) throw Exception(LoadStr(COPYID_IDETITY_MISSING));
      Commands->Add(FORMAT(L"%s \"%s\"", (COPYID_COMMAND, File))); Commands->Add(EXIT_COMMAND);
    }
    else if (Params.FindSwitch(L"script", Value) && !Value.IsEmpty()) LoadScriptFromFile(Value, Commands.get());
    Params.FindSwitch(COMMAND_SWITCH, Commands.get());
    Params.FindSwitch(L"parameter", ScriptParameters.get());

    std::unique_ptr<TConsoleRunner> Runner(new TConsoleRunner(Console.get()));
    try
    {
      Logging(Params);
      UnicodeString Session;
      if (Params.ParamCount >= 1) Session = Params.Param[1];
      Result = Runner->Run(Session, &Params, Commands.get(), ScriptParameters.get(), !CopyId && ((Commands->Count > 0) || !Console->HasFlag(cfInteractive)));
    }
    catch (Exception & E) { Runner->ShowException(&E); Result = RESULT_ANY_ERROR; }
  }
  catch (Exception & E)
  {
    fprintf(stderr, "%s\n", scriptbridge::explain(E).c_str());
    Result = RESULT_ANY_ERROR;
  }
  scriptbridge::removeKeys(g_keys);
  return Result;
}
} // namespace scriptrunner
