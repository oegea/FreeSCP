//---------------------------------------------------------------------------
// enginebridge.cpp — the ONLY UI TU compiled with engine flags (-fshort-wchar -fms-extensions).
// Calls the ported engine/rtlcompat and converts UnicodeString <-> UTF-8 std::string.
//---------------------------------------------------------------------------
#include "enginebridge.h"
#ifdef __APPLE__
#include <copyfile.h>
#include <sys/attr.h>
#include <sys/mount.h>
#else
#include <sys/vfs.h>
#include <sys/xattr.h>
#endif
#include "dragfiles.h"
#include "scriptcode.h"
#include "textmark.h"
#include "urllogic.h"
#include "rclonefs.h"
#include "../rclone/rclonedaemon.h"

#include <vcl.h>              // ported RTL + platform layer (rtlcompat): UnicodeString,
                              // FindFirst/TSearchRec, path helpers, GetEnvironmentVariable.
#include "CoreMain.h"         // engine globals (Configuration, ApplicationLog, ...)
#include "PuttyTools.h"       // KeyType/LoadKey/SaveKey (OpenSSH -> .ppk conversion)
#include "Configuration.h"
#include "SessionData.h"
#include "Terminal.h"
#include "FileSystems.h"
#include "HelpCore.h"
#include "Queue.h"
#include <StrUtils.hpp>
#include "CopyParam.h"
#include "GUIConfiguration.h" // TCopyParamRule, TCopyParamList (see CMakeLists.txt)
#include "Interface.h"
#include "RemoteFiles.h"
#include "S3FileSystem.h"     // S3EnvUserName, GetS3Profiles
#include "SessionInfo.h"      // TSessionLog, TActionLog (the console's commands are not logged)
#include "SecureShell.h"
#include "ScpFileSystem.h"    // the shell of the console
#include <openssl/evp.h>
#include <openssl/x509.h>
#include "FileSystems.h"      // dfAlternative
#include "Exceptions.h"
#include "TextsCore.h"        // TUNNEL_INSTRUCTION2 (recognizing prompts asked by the tunnel)
#include "Cryptography.h"     // AES256EncyptWithMAC & co. (master password)
#include <algorithm>
#include <cctype>
#include <climits>
#include <cstdio>
#include <cstdlib>
#include <ctime>
#include <csignal>
#include <cstring>
#include <strings.h>
#include <execinfo.h>
#include <filesystem>
#include <fstream>
#include <deque>
#include <map>
#include <set>
#include <memory>
#include <mutex>
#include <sstream>
#include <atomic>
#include <chrono>
#include <cmath>
#include <thread>
#include <tuple>
#include <unordered_map>
#include <unordered_set>
#include <unistd.h>
#include <sys/random.h>     // getentropy
#include <sys/socket.h>
#include <sys/stat.h>
#include <fcntl.h>

std::string winscp_local_key(const std::string & name, bool foldCase);       // rtlcompat, LocalKey.cpp
extern "C" {
// native/putty/src/uxagent.c
void winscp_agent_set_socket(const char * path);
char * winscp_agent_socket(void);       // malloc'ed, or NULL
bool agent_exists(void);
char * winscp_agent_identities(size_t * len);       // malloc'ed, or NULL
// native/putty/src/uxgss.c
bool uxgss_available(void);
bool uxgss_have_ticket(void);
// native/putty/src/uxkeyexport.c
int freescp_ppk_to_openssh(const char * in, const char * out, const char * passphrase);
}

void __fastcall PuttyInitialize();   // one-time PuTTY init (sk_init + appname)
void __fastcall NeonInitialize();    // ne_sock_init (WebDAV/HTTP)
extern void (*FreeSCPGuiPump)();
extern std::function<void(const UnicodeString &)> FreeSCPCopyText;
extern std::function<bool(UnicodeString &)> FreeSCPPasteText;     // native/harness/interface_stub.cpp: called by ::ProcessGUI()

extern thread_local std::function<bool(const UnicodeString & FileName)> WinscpLeaveOutLocalFile;       // source/core/Terminal.cpp
namespace {

//--- texts in the user's language (translate.h has the same for the interface) ---
std::string (*g_translate)(const std::string &) = nullptr;
std::string T(const char * english) { return g_translate != nullptr ? g_translate(english) : std::string(english); }
// "%1 ... %2", filled in in one pass: a name with "%2" in it stays what it is
template <class... A> std::string T(const char * english, const A &... arguments)
{
  const std::string all[] = { std::string(arguments)... };
  const std::string text = T(english);
  std::string out;
  for (size_t i = 0; i < text.size(); ++i)
  {
    const int n = (text[i] == '%' && i + 1 < text.size()) ? text[i + 1] - '1' : -1;
    if (n >= 0 && n < static_cast<int>(sizeof...(A))) { out += all[n]; ++i; }
    else out += text[i];
  }
  return out;
}
// "**question**, blank line, the rest" (MainInstructions()): `text` keeps the rest. False: it is not one
bool TakeMainInstruction(std::string & text, std::string & main)
{
  const size_t end = text.compare(0, 2, "**") == 0 ? text.find("**", 2) : std::string::npos;
  if (end == std::string::npos || end == 2) return false;
  // (some translations have blanks inside of the asterisks)
  const size_t from = std::min(text.find_first_not_of(' ', 2), end), to = text.find_last_not_of(' ', end - 1);
  main = text.substr(from, to + 1 > from ? to + 1 - from : 0);
  text.erase(0, end + 2);
  text.erase(0, std::min(text.find_first_not_of(" \r\n"), text.size()));
  return true;
}
// What %s stands for in `text`, which was made from this message of the engine; "" if it was not
std::string ArgumentOf(const std::string & text, const std::string & message)
{
  const size_t at = message.find("%s");
  if (at == std::string::npos) return std::string();
  const std::string before = message.substr(0, at), after = message.substr(at + 2);
  if (text.size() < before.size() + after.size() || text.compare(0, before.size(), before) != 0 || text.compare(text.size() - after.size(), after.size(), after) != 0) return std::string();
  return text.substr(before.size(), text.size() - before.size() - after.size());
}


std::string ToU8(const UnicodeString & s) { return std::string(UTF8String(s).c_str()); }
UnicodeString FromU8(const std::string & s) { return UTF8ToString(RawByteString(s.c_str())); }

//--- diagnostics log (flushes every line so the last entry survives a crash) -----------------
std::mutex g_logMtx;
FILE * g_logFp = nullptr;

// The diagnostics logs live in a private per-user directory, never in the shared /tmp: they carry
// user and host names and server messages, and a fixed name in /tmp can be pre-created or linked by
// another local user (the log used to follow a symbolic link there and append to its target).
// macOS ~/Library/Logs/FreeSCP, else $XDG_STATE_HOME/freescp (~/.local/state/freescp);
// FREESCP_LOG_DIR overrides (tests). The directory is 0700, the files 0600, opened without
// following links.
std::string LogDir()
{
  static const std::string Dir = []
  {
    if (const char * Env = getenv("FREESCP_LOG_DIR"); (Env != nullptr) && (*Env != '\0')) return std::string(Env);
    const char * Home = getenv("HOME");
    std::string Base = ((Home != nullptr) && (*Home != '\0')) ? Home : "/tmp";
#ifdef __APPLE__
    return Base + "/Library/Logs/FreeSCP";
#else
    const char * State = getenv("XDG_STATE_HOME");
    return (((State != nullptr) && (State[0] == '/')) ? std::string(State) : Base + "/.local/state") + "/freescp";
#endif
  }();
  return Dir;
}
// Creates the directory (0700) if needed; false when it is not a private directory of this user.
bool EnsurePrivateLogDir()
{
  const std::string Dir = LogDir();
  std::error_code Ec;
  std::filesystem::create_directories(std::filesystem::path(Dir).parent_path(), Ec);
  mkdir(Dir.c_str(), 0700);
  struct stat St;
  if ((lstat(Dir.c_str(), &St) != 0) || !S_ISDIR(St.st_mode) || (St.st_uid != getuid())) return false;
  if ((St.st_mode & 077) != 0) chmod(Dir.c_str(), 0700);
  return true;
}
const size_t kLogRotateSize = 10 * 1024 * 1024;   // then the log becomes <name>.1 (one generation kept)
FILE * OpenPrivateLog(const std::string & Path)
{
  if (!EnsurePrivateLogDir()) return nullptr;
  struct stat St;
  if ((lstat(Path.c_str(), &St) == 0) && S_ISREG(St.st_mode) && (static_cast<size_t>(St.st_size) > kLogRotateSize))
    rename(Path.c_str(), (Path + ".1").c_str());
  int Fd = open(Path.c_str(), O_WRONLY | O_APPEND | O_CREAT | O_NOFOLLOW | O_CLOEXEC, 0600);
  if (Fd < 0) return nullptr;
  if ((fstat(Fd, &St) != 0) || !S_ISREG(St.st_mode) || (St.st_uid != getuid())) { close(Fd); return nullptr; }
  if ((St.st_mode & 077) != 0) fchmod(Fd, 0600);
  FILE * Fp = fdopen(Fd, "a");
  if (Fp == nullptr) close(Fd);
  return Fp;
}
std::string DiagnosticsLogPath() { return LogDir() + "/freescp.log"; }
std::string SessionLogPath() { return LogDir() + "/freescp-session.log"; }

void LogLine(const std::string & s)
{
  std::lock_guard<std::mutex> lk(g_logMtx);
  if (g_logFp == nullptr) g_logFp = OpenPrivateLog(DiagnosticsLogPath());
  if (g_logFp == nullptr) return;
  char ts[32]; time_t t = time(nullptr); struct tm tm; localtime_r(&t, &tm);
  strftime(ts, sizeof(ts), "%H:%M:%S", &tm);
  fprintf(g_logFp, "%s %s\n", ts, s.c_str());
  fflush(g_logFp);
}

// Crash handler: dump signal + backtrace to the log (and stderr) so a hard crash leaves a trace.
void CrashHandler(int sig)
{
  const char * name = (sig == SIGSEGV) ? "SIGSEGV" : (sig == SIGABRT) ? "SIGABRT"
                    : (sig == SIGBUS) ? "SIGBUS" : (sig == SIGILL) ? "SIGILL" : "signal";
  void * bt[64]; int n = backtrace(bt, 64);
  if (g_logFp) { fprintf(g_logFp, "\n*** CRASH: %s ***\n", name); fflush(g_logFp);
                 backtrace_symbols_fd(bt, n, fileno(g_logFp)); fflush(g_logFp); }
  backtrace_symbols_fd(bt, n, 2);
  // Test runs end at once: where macOS's crash reporter does not answer, a crashed process stays until the next start of the computer, with its icon
  if (getenv("FREESCP_LOG_DIR") != nullptr) _exit(128 + sig);
  signal(sig, SIG_DFL); raise(sig);   // re-raise for the default handler / core
}

//--- remote SFTP session state (single session) ---
class BridgeConfiguration : public TConfiguration
{
public:
  __fastcall BridgeConfiguration() : TConfiguration() {}
  virtual UnicodeString TemporaryDir(bool = false) { return UnicodeString(L"/tmp/"); }
};

// Last successful connect options, so we can open additional (parallel) connections to the same server.
// `interactive`: the login needed answers only the user can give (2FA / keyboard-interactive codes) -
// such a session is not silently reconnected for parallel transfers.
struct ConnParams { engine::ConnectOptions o; bool valid = false; bool interactive = false; UnicodeString hostKey, tunnelHostKey;
  std::string typed, tunnelTyped; };          // with a key file: the password typed besides it (o.password is the key's passphrase)

// One open session = one tab. The active session's members are reached via the g_terminal/g_sessionData/
// g_password/g_lastParams macros below, so the ~70 existing call sites are unchanged. When no session
// is active, AS() returns a static empty Sess (null term) so remoteConnected() is simply false.
void RemoveTempKeys(std::vector<std::string> & temps)
{
  for (const std::string & t : temps) ::remove(t.c_str());   // never leave a converted key on disk
  temps.clear();
}
struct Sess {
  std::unique_ptr<TTerminal> term;
  std::unique_ptr<TSessionData> data;
  UnicodeString password;
  ConnParams params;
  std::string label;
  std::vector<std::string> tempKeys;   // converted private keys (see PrepareKey), kept as long as the session:
                                       // the engine logs in again by itself (a broken transfer, a shell session)
  ~Sess() { RemoveTempKeys(tempKeys); }
  std::map<int, int> asked;            // kind of a prompt (2x + 1 for the tunnel's) -> how often it has come up in this login
  int autoAnswers = 0;                 // prompts answered without a user (headless), per connect
  std::string newPassword, retyped;    // a new password typed at the server's demand, see NoteNewPassword
  bool lostReported = false;           // engine::idle() has reported this session lost
  std::string lostReason;              // ... and why
  int uploadsSeen = 0;                 // see g_parallelUploads
  int id = 0;                          // see engine::activeSessionId()
  bool local = false;                  // two local panels: see engine::addLocalSession()
  bool dormant = false;                // not connected on purpose: see engine::addDormantSession()
};
int g_nextSessionId = 1;
std::unique_ptr<TSessionData> g_localData;       // see LocalTerminal()
std::unique_ptr<TTerminal> g_localTerminal;
std::atomic<int> g_parallelUploads(0);     // files the parallel connections wrote: a session's directory cache does not know
std::vector<std::unique_ptr<Sess>> g_sess;
int g_active = -1;
Sess & AS() { static Sess empty; return (g_active >= 0 && g_active < (int)g_sess.size()) ? *g_sess[g_active] : empty; }
void DropActiveSession() {
  if (g_active < 0 || g_active >= (int)g_sess.size()) return;
  Sess * s = g_sess[g_active].get();
  if (s->term) { try { if (s->term->Active) s->term->Close(); } catch (...) {} }
  g_sess.erase(g_sess.begin() + g_active);
  g_active = g_sess.empty() ? -1 : (g_active >= (int)g_sess.size() ? (int)g_sess.size() - 1 : g_active);
}
#define g_terminal    (AS().term)
#define g_sessionData (AS().data)
#define g_password    (AS().password)
#define g_lastParams  (AS().params)

bool g_engineInited = false;
std::function<bool(const engine::TransferProgress &)> g_progressCb;
std::function<bool()> g_opCancel;   // polled from the progress event of a running size calculation
// Set by OnQueryUser / OnShowExtendedException so an operation can report the engine's message.
// Per thread: the engine calls back on the thread running the operation, and parallel transfers
// run several at once (one shared string was both a data race and a way to blame the wrong file).
thread_local std::string g_lastTransferError;
// An error query that offers "Yes" is a way to recover (e.g. "cannot overwrite: delete the file and
// create it again?"). It is taken - but when the recovery fails too the engine asks the same
// question again, and answering Yes for ever was an endless loop: uploading over a read-only file
// in a read-only directory never returned. The same question three times in a row within a few
// seconds is a failure.
struct RecoverState { std::string last; int repeats = 0; std::chrono::steady_clock::time_point at; };
bool RecoverWithYes(const std::string & query, RecoverState & s)
{
  const auto now = std::chrono::steady_clock::now();
  if (query == s.last && (now - s.at) < std::chrono::seconds(5)) ++s.repeats; else s.repeats = 0;
  s.last = query; s.at = now;
  return s.repeats < 2;
}
// Nobody to ask: a file that can only be overwritten by deleting it first (write-protected, another owner's, with other links) stays.
bool WantsToDelete(const TQueryParams * Params);
std::string ProtectedError() { return T("The file on the server cannot be overwritten (it is write-protected, or belongs to somebody else). It was not changed."); }
bool RecoverWithYes(const std::string & query) { thread_local RecoverState s; return RecoverWithYes(query, s); }
// Questions asked while a session opens (engine::ServerQuery): the server's identity above all.
// Connect runs on the caller (UI) thread, so the GUI can show a modal dialog from here.
std::function<int(const engine::ServerQuery &)> g_queryCb;
// True while the UI runs inside an engine call on its thread: the GUI pump, a question or an
// authentication prompt the engine asks. Nothing may call the engine then (engine::insideEngine).
bool g_uiInside = false;
std::string g_stallReason;             // see AskServerQuery: why a session given up on was lost
std::thread::id g_pumpThread;          // the UI thread (engine::setGuiPump)
std::thread::id g_queryThread;         // the thread that installed the query callback (the user's)
// Set when the user declined an engine question during an operation (No / Cancel to "already
// exists. Overwrite?"): the engine then skips the file without an error, which must not be reported
// as done. Reset by the operations that check it.
bool g_userDeclined = false;
struct UiInside
{
  bool Prev;
  UiInside() : Prev(g_uiInside) { g_uiInside = true; }
  ~UiInside() { g_uiInside = Prev; }
};
// True only while connect() runs (the UI thread). g_queryCb shows a modal dialog, so it must
// NEVER be called from a transfer worker thread (Qt GUI off the main thread = crash/deadlock).
bool g_connecting = false;
// Authentication prompts (password, passphrase, keyboard-interactive / 2FA). Same threading rule
// as g_queryCb: only ever called while g_connecting.
std::function<bool(const engine::PromptRequest &, std::vector<std::string> &)> g_promptCb;
bool g_authenticated = false;          // the login of the session being opened has succeeded (what follows may still fail)


// The engine's server-identity questions, told apart by their help keywords (HELP_UNKNOWN_KEY,
// HELP_DIFFERENT_KEY, HELP_VERIFY_CERTIFICATE in source/resource/HelpCore.h).
bool IsIdentityQuery(const TQueryParams * Params)
{
  if (Params == nullptr) return false;
  const std::string Keyword = ToU8(Params->HelpKeyword);
  return (Keyword == "message_host_key") || (Keyword == "message_security_breach") || (Keyword == "ftps");
}
std::string WithoutHotkey(const std::string & Label)
{
  std::string Result;
  for (size_t i = 0; i < Label.size(); i++)
  {
    if (Label[i] != '&') Result += Label[i];
    else if ((i + 1 < Label.size()) && (Label[i + 1] == '&')) { Result += '&'; i++; }
  }
  return Result;
}
// (see EngineLock)
std::atomic<bool> g_lent(false);
struct Lent { Lent() { g_lent = true; } ~Lent() { g_lent = false; } };
// An operation on several files that runs on a thread of its own: see Many() below
struct ManyFiles
{
  const engine::OperationStep & step; engine::ManyResult & result;
  std::map<std::string, std::string> names;             // by full path
  std::string first;                                    // the first error with the entry worked on: of a directory it says more than the last one ("not empty")
  bool noToAll = false;                                 // (the engine does not tell which ones it leaves out after that)
};
ManyFiles * g_many = nullptr;
std::function<bool(const std::string &, std::string *)> g_localDeleter;
// The transfer on the session itself: the file it is at, what is uploaded and where to
std::string g_directFile, g_directSource, g_directTarget;
// A session that encrypts files keeps a file that is not encrypted on the server as it is: what is written into it is not encrypted, either.
// Whoever is asked whether to overwrite it has to know. `at`: the local file, `source`: what is uploaded (a directory it is in, or itself),
// `target`: the directory it goes to.
void StaysPlain(engine::TransferQuestion & q, TTerminal * term, const std::string & at, std::string source, std::string target)
{
  if (term == nullptr || !term->IsEncryptingFiles()) return;
  while (source.size() > 1 && source.back() == '/') source.pop_back();
  while (!target.empty() && target.back() == '/') target.pop_back();
  const std::string above = source.substr(0, source.find_last_of('/') + 1);
  if (at.compare(0, above.size(), above) != 0) return;
  const std::string below = at.substr(above.size()); const size_t slash = below.find_last_of('/');
  const UnicodeString path = FromU8(target + "/" + (slash == std::string::npos ? std::string() : below.substr(0, slash + 1)) + q.file);
  // (one it does not know would be a new file, and those are encrypted)
  struct Access : TTerminal { using TTerminal::IsFileEncrypted; };       // (protected there)
  try { if ((term->*(&Access::IsFileEncrypted))(path, true)) return; } catch (...) { return; }
  q.message += "\n \n" + T("The existing file is not encrypted on the server, and stays so: the new contents will not be encrypted.");
}
// Asks the user a question of the engine: the buttons are the answers it offers, labelled with its
// aliases (WinSCP's "Accept", "Connect Once", "Update", "Add", "Reconnect"). The engine's "Copy Key"
// / "Paste Key" buttons of the identity questions (qaRetry / qaIgnore with a handler) are its `extras`.
// Without a user (Interactive false or no callback) an identity question is refused and a
// timed one is answered as WinSCP does when nobody answers (see NoUserTimedAnswer).
unsigned int NoUserTimedAnswer(unsigned int Answers, const TQueryParams * Params);
thread_local std::string * g_pasteSaid = nullptr;        // while "Copy Key" or "Paste key" is being done: where what the engine says goes
//--- questions of a transfer (engine::TransferQuestion) ---
static_assert(engine::TransferAnswer::Yes == qaYes && engine::TransferAnswer::No == qaNo && engine::TransferAnswer::Cancel == qaCancel && engine::TransferAnswer::YesToAll == qaYesToAll &&
              engine::TransferAnswer::NoToAll == qaNoToAll && engine::TransferAnswer::Retry == qaRetry && engine::TransferAnswer::Rename == qaIgnore && engine::TransferAnswer::Newer == qaAll, "the engine's answers");
std::atomic<bool> g_confirmOverwrite(true);
std::function<engine::TransferAnswer(const engine::TransferQuestion &)> g_transferQuestions;    // set while no transfer runs
// What was answered "to all" for transfers started together
struct TransferGroup { unsigned int overwrite = 0; bool resumeAll = false; };
TransferGroup g_directGroup;
std::string g_deleteTried;              // "delete it and make it anew" was the answer to this question already, and it is asked again: it cannot be deleted
std::string g_renameTo;                 // "New name" of the transfer that runs on the session itself
std::atomic<bool> g_directAppending(false), g_directKept(false), g_directLeft(false), g_directFolder(false);     // kept: perhaps; left: surely ("Newer only" does not say)
enum class Asks { No, Overwrite, AppendOrResume, Resume, DeleteFirst };      // DeleteFirst: it cannot be overwritten, only deleted and made anew
Asks TransferQuery(const TQueryParams * Params)
{
  if (Params == nullptr) return Asks::No;
  const UnicodeString & k = Params->HelpKeyword;
  for (unsigned int i = 0; i < Params->AliasesCount; i++)
    if (Params->Aliases[i].Button == qaYes && Params->Aliases[i].Alias == LoadStr(SFTP_OVERWRITE_DELETE_BUTTON)) return Asks::DeleteFirst;
  return k == HELP_OVERWRITE ? Asks::Overwrite : k == HELP_APPEND_OR_RESUME ? Asks::AppendOrResume : k == HELP_RESUME_TRANSFER ? Asks::Resume : Asks::No;
}
bool WantsToDelete(const TQueryParams * Params) { return TransferQuery(Params) == Asks::DeleteFirst; }
// The answer that has been given already, or 0
unsigned int GroupAnswer(const TransferGroup & g, Asks what, unsigned int Answers)
{
  if (what == Asks::Overwrite && !g_confirmOverwrite && (Answers & qaYes)) return qaYes;
  if (what == Asks::Overwrite && g.overwrite != 0 && (Answers & g.overwrite)) return g.overwrite;
  if (what == Asks::AppendOrResume && g.resumeAll) return qaNoToAll;
  return 0;
}
void RememberAnswer(TransferGroup & g, Asks what, unsigned int Answer)
{
  if (what == Asks::Overwrite && (Answer == qaYesToAll || Answer == qaNoToAll || Answer == qaAll)) g.overwrite = Answer;
  if (what == Asks::AppendOrResume && Answer == qaNoToAll) g.resumeAll = true;
}
// Is the file left as it is with this answer (or may it be)?
bool KeepsFile(Asks what, unsigned int Answer) { return (what == Asks::DeleteFirst && Answer != qaYes && Answer != qaRetry) || (what == Asks::Overwrite && (Answer == qaNo || Answer == qaNoToAll || Answer == qaAll)); }
// An append that breaks off must not be begun again: the engine's second try overwrites the whole file.
// `before`: the state after the question before it (Retry at the first is "append or resume")
bool Appends(Asks what, unsigned int Answer, bool before) { return what == Asks::Overwrite ? Answer == qaRetry : what == Asks::AppendOrResume ? Answer == qaYes : before; }
std::string AppendBroken() { return T("The connection was lost while the file was being appended. The target file may have a part of it at its end: check it before you transfer the file again."); }
engine::TransferQuestion MakeQuestion(const UnicodeString & Query, Asks what, unsigned int Answers, const TQueryParams * Params)
{
  engine::TransferQuestion q;
  q.overwrite = (what == Asks::Overwrite); q.neverAsk = FLAGSET(Params->Params, qpNeverAskAgainCheck);
  q.message = ToU8(Query);
  TakeMainInstruction(q.message, q.mainInstruction);
  // The file's name is in the question only: found by the message it was made from, not by the quotes, which every language has its own of
  for (const int id : { LOCAL_FILE_OVERWRITE2, REMOTE_FILE_OVERWRITE2, APPEND_OR_RESUME2, DIRECTORY_OVERWRITE })
  {
    std::string text = ToU8(LoadStr(id)), main;
    if (!TakeMainInstruction(text, main)) main = text;
    if (q.file = ArgumentOf(q.mainInstruction, main); !q.file.empty()) break;
  }
  q.file = q.file.substr(q.file.find_last_of('/') + 1);
  struct B { unsigned int answer; const char * label; };
  static const B order[] = { { qaYes, TN("Yes") }, { qaYesToAll, TN("Yes to All") }, { qaAll, TN("Newer only") }, { qaRetry, TN("Retry") }, { qaNo, TN("No") }, { qaNoToAll, TN("No to All") }, { qaIgnore, TN("New name") }, { qaSkip, TN("Skip") }, { qaAbort, TN("Abort") }, { qaCancel, TN("Cancel") } };
  for (const B & b : order)
  {
    if (!(Answers & b.answer)) continue;
    std::string label = T(b.label), caption;
    for (unsigned int i = 0; i < Params->AliasesCount; i++)
      if (Params->Aliases[i].Button == b.answer && !Params->Aliases[i].Alias.IsEmpty()) { caption = ToU8(Params->Aliases[i].Alias); label = WithoutHotkey(caption); }
    q.buttons.push_back({ b.answer, label, caption });
  }
  return q;
}
unsigned int AskServerQuery(const UnicodeString & Query, TStrings * MoreMessages, unsigned int Answers,
                            const TQueryParams * Params, TQueryType Type, bool Interactive)
{
  const bool Identity = IsIdentityQuery(Params);
  const bool Timed = (Params != nullptr) && ((Params->Timeout > 0) || (Params->TimerEvent != nullptr));
  if (!Interactive || !g_queryCb)
  {
    if (Identity && (Answers & qaCancel))
    {
      LogLine("  server identity not verified and no user to ask: refused");
      return qaCancel;
    }
    if (Timed) return NoUserTimedAnswer(Answers, Params);
    return (Answers & qaYes) ? qaYes : ((Answers & qaOK) ? qaOK : Answers);
  }
  engine::ServerQuery Q;
  Q.kind = (Type == qtError) ? engine::ServerQuery::Error : (Type == qtInformation) ? engine::ServerQuery::Information
         : (Type == qtConfirmation) ? engine::ServerQuery::Confirmation : engine::ServerQuery::Warning;
  Q.identity = Identity;
  Q.changed = Identity && (ToU8(Params->HelpKeyword) == "message_security_breach");
  std::string Text = ToU8(Query);
  for (int i = 0; (MoreMessages != nullptr) && (i < MoreMessages->Count); i++)
    Text += (Text.empty() ? "" : "\n") + ToU8(MoreMessages->Strings[i]);
  // "**main instruction**\n\nthe rest" (MainInstructions())
  if (TakeMainInstruction(Text, Q.mainInstruction)) {}
  else if (Type == qtError)   // an error's first line is its main instruction
  {
    const size_t Nl = Text.find('\n');
    Q.mainInstruction = Text.substr(0, Nl);
    Text = (Nl == std::string::npos) ? std::string() : Text.substr(Nl + 1);
  }
  Q.message = Text;
  struct TButton { unsigned int Answer; const char * Label; };
  static const TButton IdentityOrder[] = { { qaYes, TN("Yes") }, { qaNo, TN("No") }, { qaOK, TN("OK") }, { qaCancel, TN("Cancel") } };
  static const TButton Order[] = { { qaRetry, TN("Retry") }, { qaYes, TN("Yes") }, { qaYesToAll, TN("Yes to All") }, { qaNo, TN("No") }, { qaNoToAll, TN("No to All") }, { qaOK, TN("OK") },
                                   { qaSkip, TN("Skip") }, { qaAbort, TN("Abort") }, { qaCancel, TN("Cancel") } };
  std::vector<unsigned int> Map;
  for (const TButton & B : (Identity ? std::vector<TButton>(std::begin(IdentityOrder), std::end(IdentityOrder))
                                     : std::vector<TButton>(std::begin(Order), std::end(Order))))
  {
    if ((Answers & B.Answer) == 0) continue;
    std::string Label = T(B.Label);
    for (unsigned int i = 0; (Params != nullptr) && (i < Params->AliasesCount); i++)
      if ((Params->Aliases[i].Button == B.Answer) && !Params->Aliases[i].Alias.IsEmpty())
        Label = ToU8(Params->Aliases[i].Alias);
    if (B.Answer == CancelAnswer(Answers)) Q.cancelIndex = (int)Map.size();         // Escape: Cancel, else No, else Abort
    if (Timed && (Params->Timeout > 0) && (B.Answer == Params->TimeoutAnswer)) Q.timeoutIndex = (int)Map.size();
    Q.buttons.push_back(WithoutHotkey(Label));
    Map.push_back(B.Answer);
  }
  if (Identity && Params != nullptr)
    for (unsigned int i = 0; i < Params->AliasesCount; i++)
    {
      const TQueryButtonAlias & A = Params->Aliases[i];
      if (!A.OnSubmit || (Answers & A.Button) == 0) continue;
      Q.extras.push_back({ WithoutHotkey(ToU8(A.Alias)), [Submit = A.OnSubmit, &Map](std::string & said) -> int {
        // (the key does not match: the engine says it with a question of its own, which is shown by the window instead)
        struct Saying { Saying() { g_pasteSaid = &text; } ~Saying() { g_pasteSaid = nullptr; } std::string text; } saying;
        unsigned int R = 0;
        try { Submit(nullptr, R); } catch (...) { return -1; }
        said = saying.text;
        for (size_t b = 0; R != 0 && b < Map.size(); b++) if (Map[b] == R) return (int)b;
        return -1;
      } });
    }
  unsigned int Polled = 0;
  if (Timed)
  {
    if (Q.timeoutIndex >= 0) Q.timeoutMs = (int)Params->Timeout;
    if (Params->TimerEvent != nullptr)
    {
      Q.pollMs = (Params->Timer > 0) ? (int)Params->Timer : 500;
      Q.poll = [Params, &Polled]() -> bool { unsigned int R = 0; Params->TimerEvent(R); if (R != 0) { Polled = R; return true; } return false; };
    }
  }
  int Chosen;
  // (from an operation on another thread: the callback shows it on the UI thread)
  if (std::this_thread::get_id() == g_queryThread) { UiInside Inside; Chosen = g_queryCb(Q); }
  else { const Lent lent; Chosen = g_queryCb(Q); }
  if (Chosen == -2 && Polled != 0)
  {
    LogLine("  query answered by itself");
    return Polled;
  }
  // The countdown ran out: what WinSCP's dialog returns then is TimeoutResponse, not the button
  // (for "Host is not communicating" qaNo - the engine's timeout error - where the Abort button
  // would read "Terminated by user")
  if ((Chosen == -3) && (Params != nullptr))
  {
    LogLine("  query timed out");
    return (Params->TimeoutResponse != 0) ? Params->TimeoutResponse : Params->TimeoutAnswer;
  }
  const unsigned int Answer = ((Chosen >= 0) && (Chosen < (int)Map.size())) ? Map[Chosen]
                            : CancelAnswer(Answers);
  // Giving up on a host that stopped communicating ends the session with the engine's "Terminated
  // by user": the reason worth showing is the silence
  if ((Answer == qaAbort) && (Params != nullptr) && (ToU8(Params->HelpKeyword) == "message_host_is_not_communicating"))
    g_stallReason = Q.mainInstruction.substr(0, Q.mainInstruction.find('\n'));
  LogLine("  query answered: " + ((Chosen >= 0) && (Chosen < (int)Q.buttons.size()) ? Q.buttons[Chosen] : std::string("(closed)")));
  return Answer;
}
// A timed question with no user to answer it (a transfer on a worker thread): what WinSCP's dialog
// does when nobody touches it - wait for its timeout (watching the timer event, e.g. data that
// arrives after all) and give the timeout answer. The automatic reconnect of a transfer
// (Configuration->SessionReopenAuto, the "Reconnect" countdown) is limited: after
// SessionReopenTimeout - or 2 minutes when that is 0 ("unlimited", which suits a user watching,
// not an unattended transfer that would otherwise retry for ever) - it gives up.
unsigned int NoUserTimedAnswer(unsigned int Answers, const TQueryParams * Params)
{
  const unsigned int GiveUp = (Answers & qaAbort) ? qaAbort : (Answers & qaCancel) ? qaCancel : qaNo;
  if (Params->Timeout == 0) return GiveUp;
  if (Params->TimeoutAnswer == qaRetry)
  {
    thread_local std::chrono::steady_clock::time_point First, Last;
    const auto Now = std::chrono::steady_clock::now();
    if ((First == std::chrono::steady_clock::time_point()) || ((Now - Last) > std::chrono::minutes(5))) First = Now;
    Last = Now;
    const int Limit = (Configuration->SessionReopenTimeout > 0) ? Configuration->SessionReopenTimeout : 120000;
    if (std::chrono::duration_cast<std::chrono::milliseconds>(Now - First).count() > Limit)
    {
      LogLine("  reconnecting for too long without a user: given up");
      return GiveUp;
    }
  }
  const auto Until = std::chrono::steady_clock::now() + std::chrono::milliseconds(Params->Timeout);
  const unsigned int Step = (Params->Timer > 0) ? Params->Timer : 100;
  while (std::chrono::steady_clock::now() < Until)
  {
    std::this_thread::sleep_for(std::chrono::milliseconds(Step));
    if (Params->TimerEvent != nullptr)
    {
      unsigned int R = 0;
      Params->TimerEvent(R);
      if (R != 0) return R;
    }
  }
  LogLine("  timed query: no user, answered by its timeout");
  // as WinSCP's dialog when its time runs out (ConsoleRunner / InitiateDialogTimeout)
  return (Params->TimeoutResponse != 0) ? Params->TimeoutResponse : Params->TimeoutAnswer;
}
// A command of the console (engine::consoleCommand) and the thread that waits for its end
struct ConsoleRun
{
  TTerminal * term = nullptr;               // that it runs on: the session's own, or its shell session
  const std::function<bool()> * cancelled = nullptr;
  bool stopped = false;
  std::function<void()> cut;                // no more data from the server
  bool custom = false;                      // a custom command: what the engine asks is answered as for any other operation
  bool asked = false;                       // the engine is in a question with a timer ("Host is not communicating")
  std::function<bool()> runs;               // custom: the shell works on the command right now. Else it is the session's own connection that is waited
                                            // for (the directory is read again), and giving up in the middle of an answer would break that one
  bool wanted() { if (!stopped && *cancelled && (*cancelled)()) { stopped = true; return true; } return false; }
};
thread_local ConsoleRun * g_console = nullptr;       // (of this thread only: those of the queue come by here, too)
ConsoleRun * ConsoleHere() { return g_console; }

// What the engine asks while a command of the console runs
unsigned int ConsoleAnswer(ConsoleRun * c, const UnicodeString & Query, TStrings * More, unsigned int Answers, const TQueryParams * Params, TQueryType Type)
{
  const unsigned int GiveUp = (Answers & qaAbort) ? qaAbort : (Answers & qaCancel) ? qaCancel : (Answers & qaNo) ? qaNo : qaOK;
  if (IsIdentityQuery(Params)) return AskServerQuery(Query, More, Answers, Params, Type, false);
  if (Params != nullptr && Params->TimerEvent != nullptr)
  {
    // "Host is not communicating": a command may be silent for as long as it likes. Whoever does not want to wait cancels it.
    struct Asked { ConsoleRun * c; explicit Asked(ConsoleRun * r) : c(r) { c->asked = true; } ~Asked() { c->asked = false; } } asked(c);
    for (unsigned int R = 0;;)
    {
      Params->TimerEvent(R);
      if (R != 0) return R;
      // Stopped from in here it would be a fatal error, which takes the session along (see StopCommand): back to waiting, where it is stopped at once
      if (c->custom && !c->stopped && (Answers & qaRetry)) { 
        if (*c->cancelled && (*c->cancelled)())
        {
          if (c->runs()) return qaRetry;
          c->stopped = true; return GiveUp;        // it is the session's own connection that has been silent for a whole timeout: that one is given up
        }
      }
      else if (c->stopped || c->wanted()) return GiveUp;
      std::this_thread::sleep_for(std::chrono::milliseconds(100));
    }
  }
  if (c->stopped) return GiveUp;            // (not "Skip": the command would go on with the next file)
  // (a connection that is lost is not opened again here: the command would run a second time)
  g_lastTransferError = ToU8(RemoveMainInstructionsTag(Query));
  for (int i = 0; More != nullptr && i < More->Count; i++) g_lastTransferError += "\n" + ToU8(More->Strings[i]);
  return (Type == qtError && (Answers & qaSkip)) ? qaSkip : GiveUp;
}
// The host key (and certificate) the user verified for a session, so that the connections opened
// for it without a user - parallel transfers, reconnects - accept exactly that server and no other
// (WinSCP: TTerminal::FillSessionDataForCode). Matters for "Connect Once", whose key is not cached.
void PinVerifiedKeys(TSessionData * Data, const ConnParams & Params)
{
  if (!Params.hostKey.IsEmpty()) Data->HostKey = Params.hostKey;
  if (!Params.tunnelHostKey.IsEmpty()) Data->TunnelHostKey = Params.tunnelHostKey;
}
void RememberVerifiedKeys(TTerminal * Terminal, ConnParams & Params)
{
  std::unique_ptr<TSessionData> Verified(new TSessionData(L""));
  Terminal->FillSessionDataForCode(Verified.get());
  Params.hostKey = Verified->HostKey;
  Params.tunnelHostKey = Verified->TunnelHostKey;
  // ... and for the engine's own reconnect of this session (TTerminal::Reopen, "Reconnect")
  PinVerifiedKeys(Terminal->SessionData, Params);
}

// Serializes ALL engine access. The engine + single TTerminal are not thread-safe; the GUI runs
// transfers on a worker thread, so every public entry point takes this (recursive: some call each
// other, e.g. upload -> remoteConnected). Defensive — the GUI also gates remote UI actions while a
// transfer batch runs, but this guarantees no concurrent engine use even if a gate is missed.
std::recursive_mutex g_engineMutex;

// The GUI's pump (engine::setGuiPump): called through ::ProcessGUI() while the engine waits on the UI
// thread, so the windows repaint and the Connecting window's Cancel works. Whatever runs in the pump
// must not call the engine (it is in the middle of something): a call that does is logged as
// "REENTRANT" (the tests look for it) - the GUI defers such work while engine::insideEngine().
std::function<void()> g_pumpCb;
long g_pumpCount = 0;                // for the tests: the pump really runs while the engine waits
std::atomic<bool> g_cancelConnect(false);
bool g_connectCancelled = false;
std::function<void(const std::string &)> g_informationCb;   // connect steps, UI thread, while g_connecting
struct ReentryCheck
{
  explicit ReentryCheck(const char * Function)
  {
    if (g_uiInside && (std::this_thread::get_id() == g_pumpThread))
      LogLine(std::string("REENTRANT engine call during the GUI pump: ") + Function);
  }
};
// A transfer on the session itself holds the engine, and its question is asked on the UI thread, for which it waits. Whatever the UI
// thread wanted from the engine meanwhile waited for that transfer, and both for ever (macOS lets the menus be opened while a dialog
// waits: "File Custom Commands" was enough). The thread that asks is at rest in its question, so it lends the engine to the UI thread -
// which is "inside the engine" then, as with the questions of a login: it may look, and puts off what works with the session.
struct EngineLock
{
  bool Locked = true;
  EngineLock()
  {
    if (std::this_thread::get_id() != g_pumpThread) { g_engineMutex.lock(); return; }
    // (not simply lock(): the question may come while this waits)
    while (!g_engineMutex.try_lock())
    {
      if (g_lent.load()) { Locked = false; return; }
      std::this_thread::sleep_for(std::chrono::milliseconds(2));
    }
  }
  ~EngineLock() { if (Locked) g_engineMutex.unlock(); }
  EngineLock(const EngineLock &) = delete;
};
#define ENGINE_LOCK EngineLock _elk; ReentryCheck _erc(__func__)
// The list of the sessions, and with which options each was opened, are changed on the UI thread only: it reads them without waiting for
// a transfer. (Opening a menu during a long one used to stop the whole window until its end.)
#define SESSIONS_LOCK std::unique_lock<std::recursive_mutex> _slk(g_engineMutex, std::defer_lock); if (std::this_thread::get_id() != g_pumpThread) _slk.lock()

void StopCommand(ConsoleRun & c)
{
  LogLine("console: cancelled");
  c.cut();
  if (!c.custom || c.term == g_terminal.get()) c.term->FatalAbort();
  // A fatal error, even of the shell session, makes the engine close the session itself when it works on files one by one
  // (TTerminal::CommandError). That one has nothing to do with it: only the shell is closed, and the work is given up.
  try { c.term->FatalAbort(); } catch (Exception &) {}
  Abort();
}

void GuiPump()
{
  // Cancel in the console. A shell without a terminal cannot be sent Ctrl+C: closing its connection is what there is.
  if (ConsoleRun * c = ConsoleHere()) { if (!(c->custom && (c->asked || !c->runs())) && c->wanted()) StopCommand(*c); return; }
  if (!g_pumpCb || g_uiInside || (std::this_thread::get_id() != g_pumpThread)) return;
  ++g_pumpCount;
  {
    UiInside Inside;
    try { g_pumpCb(); } catch (...) {}
  }
  // Cancel of the Connecting window: abort the session being opened, as WinSCP's
  // TTerminalThread::CheckCancel does (FatalAbort throws out of the engine's wait).
  if (g_connecting && g_cancelConnect.exchange(false))
  {
    g_connectCancelled = true;
    LogLine("  connect: cancelled by the user");
    if (g_terminal) g_terminal->FatalAbort();
  }
}

// Converted keys of a process that is gone (it crashed, or was killed)
void RemoveStaleKeys()
{
  std::error_code Ec;
  for (const std::string & Dir : { LogDir(), std::string("/tmp") })
    for (std::filesystem::directory_iterator I(Dir, Ec), End; !Ec && I != End; I.increment(Ec))
    {
      const std::string Name = I->path().filename().string();
      int Pid = 0;
      if (sscanf(Name.c_str(), ".key-%d-", &Pid) != 1 || Pid <= 0 || Pid == getpid()) continue;
      struct stat St;
      if (lstat(I->path().c_str(), &St) == 0 && S_ISREG(St.st_mode) && St.st_uid == getuid() && kill(Pid, 0) != 0 && errno == ESRCH)
        unlink(I->path().c_str());
    }
}

void ApplyLogging();
std::string ExceptionToU8(Exception & E);
void EnsureEngineInited()
{
  if (g_engineInited) return;
  registerRcloneFileSystem([](const char * english) { return T(english); });
  FreeSCPGuiPump = &GuiPump;          // (for Cancel in the console also without an interface)
  RemoveStaleKeys();
  ApplicationLog = new TApplicationLog();          // AppLog macro derefs this unguarded
  Configuration = new BridgeConfiguration();
  // Keep the engine's INI (cached host keys, ...) in the per-user config directory. Left to itself
  // the engine prefers "<executable>.ini" whenever the program directory is writable - i.e. inside
  // the .app bundle (breaking its code-signature seal) or next to the AppImage.
  {
    UnicodeString IniName = L"winscp-qt.ini";
    UnicodeString IniPath = IncludeTrailingBackslash(GetShellFolderPath(CSIDL_APPDATA)) + IniName;
    UnicodeString LegacyPath = ChangeFileExt(ParamStr(0), L".ini");   // where earlier builds may have put it
    std::error_code ec;
    // WINSCP_INI=<path>: a private engine INI (test runs: keeps the host keys / certificates of
    // throw-away test servers out of the user's real cache, and makes "first connection" repeatable).
    const char * iniOverride = getenv("WINSCP_INI");
    const char * script = getenv("WINSCP_UITEST");
    if (iniOverride != nullptr && *iniOverride != 0) IniPath = FromU8(iniOverride);
    else if (script != nullptr && *script != 0) IniPath = FromU8(engine::homeDir() + "/engine.ini");      // never the user's, whatever a test forgets
    else if (!FileExists(IniPath) && FileExists(LegacyPath))
      std::filesystem::copy_file(ToU8(LegacyPath), ToU8(IniPath), ec);
    Configuration->SetExplicitIniFileStorageName(IniPath);
  }
  Configuration->Default();
  // WinSCP has 100 ports for its tunnels, and looks only whether one is free, to use it a second later: two programs at once took the
  // same one ("Address already in use"). Below what the systems give to outgoing connections (32768 on Linux, 49152 on macOS).
  Configuration->TunnelLocalPortNumberLow = 30000; Configuration->TunnelLocalPortNumberHigh = 32700;
  // Test runs: FREESCP_TUNNEL_PORTS=<low>-<high> makes the ports for tunnels scarce, so that tunnels opened at
  // the same time collide if they can.
  if (const char * ports = getenv("FREESCP_TUNNEL_PORTS"))
  {
    int low = 0, high = 0;
    if (sscanf(ports, "%d-%d", &low, &high) == 2 && low > 1024 && high >= low && high < 65536)
    { Configuration->TunnelLocalPortNumberLow = low; Configuration->TunnelLocalPortNumberHigh = high; }
  }
  // CoreInitialize normally creates this; TSessionData::CreateTunnelData reads
  // StoredSessions->DefaultSettings, so an SSH tunnel dereferenced NULL without it.
  if (StoredSessions == nullptr) StoredSessions = new TStoredSessionList();
  PuttyInitialize();
  NeonInitialize();    // ne_sock_init; needed for WebDAV (no-op cost otherwise)
  ApplyLogging();
  g_engineInited = true;
}

//--- logging ---
engine::LogSettings g_logging;
std::mutex g_loggingFailedMtx;
std::function<void(const std::string &)> g_loggingFailedCb;

// What the engine does not expand by itself outside of Windows: "~/", %VARIABLE%, a name without a directory.
std::string LogFilePattern(const std::string & Pattern)
{
  std::string Result;
  for (size_t i = 0; i < Pattern.size(); )
  {
    const size_t End = (Pattern[i] == '%') ? Pattern.find('%', i + 1) : std::string::npos;
    const std::string Name = (End != std::string::npos) ? Pattern.substr(i + 1, End - i - 1) : std::string();
    const char * Value = Name.empty() ? nullptr : getenv(Name.c_str());
    if ((Value == nullptr) && ((Name == "TEMP") || (Name == "TMP"))) { Value = getenv("TMPDIR"); if (Value == nullptr) Value = "/tmp"; }
    if (Value != nullptr) { Result += Value; i = End + 1; continue; }
    Result += Pattern[i++];
  }
  if ((Result.compare(0, 2, "~/") == 0) && (getenv("HOME") != nullptr)) Result = getenv("HOME") + Result.substr(1);
  if (!Result.empty() && (Result[0] != '/')) Result = LogDir() + "/" + Result;
  return Result;
}

void ApplyLogging()
{
  const bool Diagnostics = (getenv("WINSCP_SESSIONLOG") != nullptr);     // that log is turned on by connect()
  Configuration->LogSensitive = g_logging.sensitive;
  Configuration->LogFileAppend = g_logging.append;
  Configuration->LogMaxSize = std::max<std::int64_t>(0, g_logging.maxSize);
  Configuration->LogMaxCount = std::max(0, g_logging.maxCount);
  if (!Diagnostics || g_logging.enabled)
  {
    Configuration->LogProtocol = std::max(-1, std::min(2, g_logging.level));
    // the name first: turned on, it is opened at once
    Configuration->LogFileName = FromU8(LogFilePattern(g_logging.file));
    Configuration->Logging = g_logging.enabled && !g_logging.file.empty();
  }
  Configuration->ActionsLogFileName = FromU8(LogFilePattern(g_logging.xmlFile));
  Configuration->LogActions = g_logging.xml && !g_logging.xmlFile.empty();
  if (g_logging.enabled || g_logging.xml) EnsurePrivateLogDir();
}

// The engine reports a log it cannot write like an error of what it was just doing. It is none: a transfer has not failed
// because of it. True: it was that, and has been told.
bool IsLoggingFailure(Exception & E)
{
  const std::string Text = ExceptionToU8(E);
  if (Text.compare(0, ToU8(RemoveMainInstructionsTag(LoadStr(LOG_GEN_ERROR))).size(), ToU8(RemoveMainInstructionsTag(LoadStr(LOG_GEN_ERROR)))) != 0) return false;
  LogLine("  logging: " + Text);
  std::function<void(const std::string &)> Cb;
  { std::lock_guard<std::mutex> lk(g_loggingFailedMtx); Cb = g_loggingFailedCb; }
  if (Cb) Cb(Text);
  return true;
}

// Flatten an engine exception (incl. ExtException MoreMessages chain) to a UTF-8 string.
std::string ExceptionToU8(Exception & E)
{
  // the "**main instruction**" markup WinSCP's message dialogs render in bold is removed
  UnicodeString msg = RemoveMainInstructionsTag(E.Message);
  ExtException * Ext = dynamic_cast<ExtException *>(&E);
  if ((Ext != nullptr) && (Ext->MoreMessages != nullptr))
    for (int i = 0; i < Ext->MoreMessages->Count; i++)
      msg += UnicodeString(L"\n") + RemoveMainInstructionsTag(Ext->MoreMessages->Strings[i]);
  return std::string(UTF8String(msg).c_str());
}

// TDateTime (days, local time) -> whole seconds; both panels' timestamps go through this, so they
// compare directly.
std::int64_t SecondsOf(const TDateTime & dt)
{
  return (std::int64_t)std::llround(dt.Val() * 86400.0);
}


// PuTTY's authentication only reads .ppk private keys; OpenSSH / ssh.com keys are converted to a
// temporary .ppk (private to the user, removed after the connect). Returns the file to hand to the
// engine; `passphrase` is cleared when the converted copy needs none. Throws on a bad passphrase.
UnicodeString PrepareKey(const std::string & keyFile, UnicodeString & passphrase, std::vector<std::string> & temps)
{
  UnicodeString kf = FromU8(keyFile);
  TKeyType kt = KeyType(kf);
  if (kt == ktOpenSSHPEM || kt == ktOpenSSHNew || kt == ktSSHCom)
  {
    TPrivateKey * pk = LoadKey(kt, kf, passphrase);
    // Encrypted, with a passphrase that exists only in this process: the file lives as long as the
    // session, and one left behind by a crash is of no use to anybody (RemoveStaleKeys deletes it).
    unsigned char secret[32];
    if (getentropy(secret, sizeof(secret)) != 0) { FreeKey(pk); throw Exception(FromU8(T("No random data for the converted key."))); }
    std::string hex;
    for (unsigned char c : secret) { char h[3]; snprintf(h, sizeof(h), "%02x", c); hex += h; }
    std::string name = (EnsurePrivateLogDir() ? LogDir() : std::string("/tmp")) + "/.key-" + std::to_string(getpid()) + "-XXXXXX";
    int fd = mkstemp(&name[0]);                // created 0600
    if (fd < 0) { FreeKey(pk); throw Exception(FromU8(T("The converted key could not be stored."))); }
    close(fd);
    temps.push_back(name);
    try { SaveKey(ktSSH2, FromU8(name), FromU8(hex), pk); }
    catch (...) { FreeKey(pk); throw; }
    FreeKey(pk);
    ::chmod(name.c_str(), 0600);
    passphrase = FromU8(hex);
    return FromU8(name);
  }
  return kf;
}

// "Automatic" switches of engine::SiteOptions: 0 = auto, 1 = on, 2 = off
TAutoSwitch AutoSwitch(int v) { return (v == 1) ? asOn : (v == 2) ? asOff : asAuto; }
int FromAutoSwitch(TAutoSwitch v) { return (v == asOn) ? 1 : (v == asOff) ? 2 : 0; }

const char * const kEncryptionSftpOnly = TN("Files can be encrypted with the SFTP protocol only. Choose SFTP, or turn off \"Encrypt files\" "
  "for this site (with SFTP chosen: Advanced > Environment > Encryption).");

// Which name on the server stands for which file is known from the listings of a connection. Another one (the queue's, the
// panel's) may have changed it since: a file it has just uploaded would be uploaded a second time, under another name.
// Reading the directories again for every file would be slow with many files, so what the connections have changed is noted.
struct TNameChange { long seq; const TTerminal * by; std::string path; };
struct TNamesRead { long seq; std::chrono::steady_clock::time_point at; };
std::mutex g_namesMtx;
long g_nameSeq = 0;
std::deque<TNameChange> g_nameChanges;
std::map<const TTerminal *, TNamesRead> g_namesRead;
std::string NamePath(const UnicodeString & path)
{ std::string s = ToU8(path); while (s.size() > 1 && s.back() == '/') s.pop_back(); for (char & c : s) c = (char)tolower((unsigned char)c); return s; }
// Around an operation of `term` on these paths (full, as shown); `changes`: it may give them other names on the server.
struct TNames
{
  TTerminal * term; std::vector<std::string> paths; bool changes;
  TNames(TTerminal * t, const std::vector<UnicodeString> & list, bool c) : term(t != nullptr && t->IsEncryptingFiles() ? t : nullptr), changes(c)
  {
    if (term == nullptr) return;
    for (const UnicodeString & p : list) paths.push_back(NamePath(p));
    const auto now = std::chrono::steady_clock::now();
    {
      std::lock_guard<std::mutex> lk(g_namesMtx);
      const auto read = g_namesRead.find(term);
      bool again = read == g_namesRead.end() || now - read->second.at > std::chrono::seconds(30) ||      // (another program's changes)
                   (!g_nameChanges.empty() && read->second.seq + 1 < g_nameChanges.front().seq);
      auto below = [](const std::string & a, const std::string & b) { return a == b || b == "/" || (a.size() > b.size() && a.compare(0, b.size(), b) == 0 && a[b.size()] == '/'); };
      for (auto i = g_nameChanges.rbegin(); !again && i != g_nameChanges.rend() && i->seq > read->second.seq; ++i)
        if (i->by != term) for (const std::string & p : paths) again = again || below(p, i->path) || below(i->path, p);
      if (!again) return;
      if (g_namesRead.size() > 200) g_namesRead.clear();      // (of connections that are gone)
      g_namesRead[term] = { g_nameSeq, now };
    }
    if (term->Active) term->ClearCaches();
  }
  ~TNames()
  {
    if (term == nullptr || !changes) return;
    std::lock_guard<std::mutex> lk(g_namesMtx);
    for (const std::string & p : paths) g_nameChanges.push_back({ ++g_nameSeq, term, p });
    while (g_nameChanges.size() > 2000) g_nameChanges.pop_front();
  }
};
// Where an upload writes. (Settings that change the case of names: anywhere in the directory.)
UnicodeString UploadedAs(const UnicodeString & dir, const std::string & source, const TCopyParamType & cp)
{
  const std::string s = source.substr(0, source.find_last_not_of('/') + 1);
  return cp.FileNameCase != ncNoChange ? dir : UnixIncludeTrailingBackslash(dir) + MaskFileName(FromU8(s.substr(s.find_last_of('/') + 1)), cp.FileMask);
}

const struct { TSshBug bug; int engine::SiteOptions::* option; } kSshBugs[] = {
  { sbHMAC2, &engine::SiteOptions::bugHmac }, { sbDeriveKey2, &engine::SiteOptions::bugDeriveKey }, { sbRSAPad2, &engine::SiteOptions::bugRsaPad },
  { sbPKSessID2, &engine::SiteOptions::bugPkSessId }, { sbRekey2, &engine::SiteOptions::bugRekey }, { sbMaxPkt2, &engine::SiteOptions::bugMaxPkt },
  { sbIgnore2, &engine::SiteOptions::bugIgnore }, { sbWinAdj, &engine::SiteOptions::bugWinAdj } };
const TTlsVersion kTlsVersions[] = { tls10, tls11, tls12, tls13 };
int FromTlsVersion(TTlsVersion v) { return (v >= tls13) ? 3 : (v == tls12) ? 2 : (v == tls11) ? 1 : 0; }
bool IsSsh(const engine::ConnectOptions & o) { return o.protocol == engine::Protocol::Sftp || o.protocol == engine::Protocol::Scp; }
// (S3 has none, as in WinSCP)
bool UsesCertificate(const engine::ConnectOptions & o)
{ return o.tls && !o.tlsCert.empty() && (o.protocol == engine::Protocol::Ftp || o.protocol == engine::Protocol::WebDav); }

// The options of Advanced Site Settings (engine::SiteOptions).
void ConfigureSiteOptions(TSessionData * d, const engine::ConnectOptions & o)
{
  d->TimeDifference = TDateTime(double(std::max(-26 * 60, std::min(26 * 60, o.timeOffset))) / (24 * 60));
  d->TimeDifferenceAuto = o.timeOffsetAuto;
  d->DSTMode = o.dstWin ? dstmWin : dstmUnix;
  d->FtpAccount = FromU8(o.ftpAccount);
  d->PostLoginCommands = FromU8(o.ftpPostLogin);
  d->FtpListAll = AutoSwitch(o.ftpListAll);
  d->FtpUseMlsd = AutoSwitch(o.ftpMlsd);
  d->FtpForcePasvIp = AutoSwitch(o.ftpForcePasvIp);
  d->FtpHost = AutoSwitch(o.ftpHost);
  d->AddressFamily = (o.ipVersion == 1) ? afIPv4 : (o.ipVersion == 2) ? afIPv6 : afAuto;
  if (!o.bufferOpt) { d->SendBuf = 0; d->SshSimple = false; }
  if (!o.proxyTelnetCommand.empty()) d->ProxyTelnetCommand = FromU8(o.proxyTelnetCommand);
  d->ProxyLocalCommand = FromU8(o.proxyLocalCommand);
  d->ProxyLocalhost = o.proxyLocalhost;
  d->ProxyDNS = AutoSwitch(o.proxyDns);
  d->Compression = o.compression;
  if (!o.cipherList.empty()) d->CipherList = FromU8(o.cipherList);     // (what a later version of the engine adds is put in)
  if (!o.kexList.empty()) d->KexList = FromU8(o.kexList);
  d->RekeyTime = std::max(0, std::min(1440, o.rekeyMinutes));
  d->RekeyData = FromU8(o.rekeyData.empty() ? "0" : o.rekeyData);
  d->AuthGSSAPI = o.gssapiAuth;            // the tunnel's session takes these from here, too
  d->GSSAPIFwdTGT = o.gssapiDelegate;
  d->AuthGSSAPIKEX = o.gssapiKex;
  if (o.protocol == engine::Protocol::Sftp)
  {
    d->SftpServer = FromU8(o.sftpServer);
    if (o.scpFallback && o.sftpServer.empty()) d->FSProtocol = fsSFTP;
  }
  d->SFTPMaxVersion = (o.sftpMaxVersion < 0) ? SFTPMaxVersionAuto : std::min(6, o.sftpMaxVersion);
  d->UsePosixRename = o.posixRename;
  d->SFTPRealPath = AutoSwitch(o.sftpRealPath);
  d->SFTPBug[sbSymlink] = AutoSwitch(o.sftpBugSymlink);
  d->SFTPBug[sbSignedTS] = AutoSwitch(o.sftpBugSignedTs);
  d->SshNoUserAuth = o.noUserAuth;         // (this and the next three: the tunnel's session, too)
  d->AuthKI = o.authKi;
  d->AuthKIPassword = o.authKiPassword;
  d->Ssh2DES = o.sshLegacyDes;
  if (IsSsh(o) && !o.keyFile.empty()) d->DetachedCertificate = FromU8(o.sshCert);
  for (const auto & b : kSshBugs) d->Bug[b.bug] = AutoSwitch(o.*b.option);
  d->TunnelLocalPortNumber = std::max(0, std::min(65535, o.tunnelLocalPort));
  const int lowest = std::max(0, std::min(3, o.tlsMin));
  d->MinTlsVersion = kTlsVersions[lowest];
  d->MaxTlsVersion = kTlsVersions[std::max(lowest, std::min(3, o.tlsMax))];
  d->SslSessionReuse = o.tlsReuse;
  if (UsesCertificate(o))
  {
    d->TlsCertificateFile = FromU8(o.tlsCert);
    d->Passphrase = FromU8(o.certPass);    // (used for that file only: TTerminal::LoadTlsCertificate)
  }
  d->WebDavLiberalEscaping = o.davLiberalEscaping;
  d->WebDavCrossDomainRedirects = o.davRedirects;
  // also for the shell session that SFTP opens for custom commands (TTerminal::OpenCommandSession)
  d->Shell = FromU8(o.shell);
  d->ReturnVar = FromU8(o.returnVar);
  if (!o.listingCommand.empty()) d->ListingCommand = FromU8(o.listingCommand);
  d->ClearAliases = o.clearAliases;
  d->UnsetNationalVars = o.clearNationalVars;
  d->IgnoreLsWarnings = o.ignoreLsWarnings;
  d->SCPLsFullTime = o.lsFullTime ? asAuto : asOff;
  d->Scp1Compatibility = o.scp1;
  d->LookupUserGroups = AutoSwitch(o.lookupGroups);
  d->UpdateDirectories = o.rememberDir; d->SynchronizeBrowsing = o.syncBrowsing;     // (the interface's business)
  // The cache is only ever used for going to another directory (listRemoteDir): a panel refreshed after an
  // upload showed the directory without the file.
  d->CacheDirectories = o.cacheDirs;
  d->CacheDirectoryChanges = o.cacheDirChanges && (o.cacheDirs || o.protocol != engine::Protocol::Scp);
  d->PreserveDirectoryChanges = o.cachePermanent;
  d->ResolveSymlinks = o.resolveLinks;
  d->FollowDirectorySymlinks = o.followLinks;
  d->DeleteToRecycleBin = o.recycleDeleted;
  d->OverwrittenToRecycleBin = o.recycleOverwritten;
  // Never empty while it is in use: the engine then deletes for good, without a word
  if (o.recycleDeleted || o.recycleOverwritten || !o.recyclePath.empty())
    d->RecycleBinPath = FromU8(o.recyclePath.empty() ? engine::kDefaultRecyclePath : o.recyclePath);
}

// A connection of its own that only transfers: what it would have cached the panels change meanwhile.
void NoCaches(TSessionData * d)
{
  d->CacheDirectories = false;
  d->CacheDirectoryChanges = false;
  d->TunnelLocalPortNumber = 0;             // the session itself has that port
}

// Session settings shared by the primary connection, the parallel-transfer connections and reconnects. The
// tunnel's session (TSessionData::CreateTunnelData) and the queue's take theirs from this one.
void ConfigureSessionData(TSessionData * d, const engine::ConnectOptions & o, std::vector<std::string> & temps)
{
  using engine::Protocol;
  // the last line of defence: connect() has asked
  if (o.commandsUnseen && !engine::siteCommands(o).empty()) throw Exception(FromU8(T("The commands of this imported site have not been confirmed.")));
  d->Default();
  d->HostName = FromU8(o.host);
  d->PortNumber = o.port;
  d->UserName = FromU8(o.user);
  switch (o.protocol)
  {
    case Protocol::Scp:    d->FSProtocol = fsSCPonly; break;
    case Protocol::WebDav: d->FSProtocol = fsWebDAV;
                           d->Ftps = o.tls ? ftpsImplicit : ftpsNone; break;
    case Protocol::S3:     d->FSProtocol = fsS3;
                           d->Ftps = o.tls ? ftpsImplicit : ftpsNone;
                           d->S3UrlStyle = o.s3VirtualHost ? s3usVirtualHost : s3usPath;
                           d->S3DefaultRegion = o.s3Region.empty() ? UnicodeString(L"us-east-1") : FromU8(o.s3Region);
                           d->S3RequesterPays = o.s3RequesterPays;
                           d->S3CredentialsEnv = o.s3Env;
                           d->S3RoleArn = FromU8(o.s3RoleArn);
                           d->S3RoleSessionName = FromU8(o.s3RoleSession);
                           if (o.s3Env) { d->S3Profile = FromU8(o.s3Profile); d->UserName = UnicodeString(); }
                           else d->S3SessionToken = FromU8(o.s3Token);
                           break;
    case Protocol::Rclone: d->FSProtocol = fsRclone; d->PortNumber = 0; break;
    case Protocol::Ftp:    d->FSProtocol = fsFTP;
                           d->Ftps = !o.tls ? ftpsNone : (o.ftpExplicitTls ? ftpsExplicitTls : ftpsImplicit);
                           d->FtpPasvMode = o.ftpPassive; break;
    default:               d->FSProtocol = fsSFTPonly; break;
  }
  d->Timeout = std::max(5, std::min(6000, o.timeout));
  d->PingType = (o.pingType == 1) ? ptNullPacket : (o.pingType == 2) ? ptDummyCommand : ptOff;
  d->PingInterval = std::max(1, std::min(3600, o.pingInterval));
  d->FtpPingType = (o.ftpPingType == 0) ? fptOff : (o.ftpPingType == 2) ? fptDirectoryListing : fptDummyCommand;
  d->FtpPingInterval = std::max(1, std::min(3600, o.ftpPingInterval));
  const bool ssh = (o.protocol == Protocol::Sftp || o.protocol == Protocol::Scp);
  d->AgentFwd = o.agentForward && o.useAgent;
  d->TryAgent = o.useAgent;     // the tunnel's session takes it from here (TSessionData::CreateTunnelData)
  if (ssh && !o.keyFile.empty())   // public-key auth: the password field is the key passphrase
  {
    UnicodeString passphrase = FromU8(o.password);
    d->PublicKeyFile = PrepareKey(o.keyFile, passphrase, temps);
    d->Passphrase = passphrase;
  }
  else if (!d->S3CredentialsEnv)
  {
    d->Password = FromU8(o.password);
  }
  if (o.tunnel && !o.tunnelHost.empty())
  {
    d->Tunnel = true;
    d->TunnelHostName = FromU8(o.tunnelHost);
    d->TunnelPortNumber = o.tunnelPort;
    d->TunnelUserName = FromU8(o.tunnelUser);
    if (!o.tunnelKeyFile.empty())
    {
      UnicodeString passphrase = FromU8(o.tunnelPassword);
      d->TunnelPublicKeyFile = PrepareKey(o.tunnelKeyFile, passphrase, temps);
      d->TunnelPassphrase = passphrase;
    }
    else
    {
      d->TunnelPassword = FromU8(o.tunnelPassword);
    }
  }
  if (o.proxyMethod != 0 && (!o.proxyHost.empty() || o.proxyMethod == 5))
  {
    if (engine::isFtpProxy(o.proxyMethod)) d->FtpProxyLogonType = o.proxyMethod - engine::kFtpProxy;       // (connect() has seen to it that it is FTP)
    else d->ProxyMethod = (o.proxyMethod == 1) ? pmSocks4 : (o.proxyMethod == 2) ? pmSocks5 : (o.proxyMethod == 4) ? pmTelnet : (o.proxyMethod == 5) ? pmCmd : pmHTTP;
    d->ProxyHost = FromU8(o.proxyHost);
    d->ProxyPort = o.proxyPort;
    d->ProxyUsername = FromU8(o.proxyUser);
    d->ProxyPassword = FromU8(o.proxyPassword);
  }
  if (o.serverCrLf) d->EOLType = eolCRLF;
  if (o.utf8Names == 1) d->NotUtf = asOff;        // "UTF-8 encoding for filenames: On"
  else if (o.utf8Names == 2) d->NotUtf = asOn;    // Off
  d->FingerprintScan = false;
  ConfigureSiteOptions(d, o);
  if (o.encryptFiles)
  {
    // connect() has asked for the key; without it, or with SCP (also as a fallback), files would go out readable
    std::string error;
    if (o.protocol != Protocol::Sftp) throw Exception(FromU8(T(kEncryptionSftpOnly)));
    if (!engine::validateEncryptKey(o.encryptKey, &error)) throw Exception(FromU8(error));
    d->FSProtocol = fsSFTPonly;
    d->EncryptKey = FromU8(o.encryptKey);
    // The server would replace the target: contents that are encrypted under a name that is not, or the reverse
    d->UsePosixRename = false;
  }
}

//--- transfer settings -> TCopyParamType ---
std::mutex g_xferMtx;
engine::TransferSettings g_xfer;

// File names are transferred as they are. The engine's default replaces the characters Windows
// forbids in local names (? * : " < > |) by %XX on download and decodes %XX on upload; none of
// that applies to a Unix file system ("what?.txt" arrived as "what%3F.txt", and a local "a%20b"
// would have been uploaded as "a b").
void UnixFileNames(TCopyParamType & cp)
{
  cp.InvalidCharsReplacement = NoReplacement;
}

engine::TransferSettings SettingsInUse(const engine::TransferSettings * own)
{
  if (own != nullptr) return *own;
  std::lock_guard<std::mutex> lk(g_xferMtx);
  return g_xfer;
}

void FillCopyParam(TCopyParamType & cp, const engine::TransferSettings & x)
{
  cp.Default();
  UnixFileNames(cp);
  cp.TransferMode = (x.mode == 1) ? tmAscii : (x.mode == 2) ? tmAutomatic : tmBinary;
  if (!x.textMask.empty()) cp.AsciiFileMask.Masks = FromU8(x.textMask);
  cp.PreserveTime = x.preserveTime;
  cp.PreserveRights = x.setRights;
  if (x.setRights)
  {
    try { cp.Rights.Octal = FromU8(x.rightsOctal); } catch (...) { cp.PreserveRights = false; }
  }
  cp.AddXToDirectories = x.addXToDirs;
  cp.PreserveTimeDirs = x.preserveTimeDirs;
  cp.IgnorePermErrors = x.ignorePermErrors;
  cp.PreserveReadOnly = x.preserveReadOnly;
  cp.CalculateSize = x.calculateSize;
  cp.RemoveBOM = x.removeBomEof;
  cp.RemoveCtrlZ = x.removeBomEof;
  cp.ExcludeEmptyDirectories = x.excludeEmptyDirs;
  cp.FileNameCase = (x.fileNameCase == 1) ? ncUpperCase : (x.fileNameCase == 2) ? ncLowerCase : (x.fileNameCase == 3) ? ncLowerCaseShort : ncNoChange;
  cp.ResumeSupport = (x.resume == 0) ? rsOn : (x.resume == 2) ? rsOff : rsSmart;
  cp.ResumeThreshold = (x.resumeThresholdKB > 0 ? x.resumeThresholdKB : 0) * 1024;
  cp.CPSLimit = (x.speedLimitKB > 0) ? static_cast<unsigned long>(x.speedLimitKB) * 1024UL : 0;
  if (!x.fileMask.empty())
  {
    try { cp.IncludeFileMask.Masks = FromU8(x.fileMask); } catch (...) { cp.IncludeFileMask.Masks = UnicodeString(); }
  }
  cp.NewerOnly = x.newerOnly;
  cp.ExcludeHiddenFiles = x.excludeHidden;
  cp.EncryptNewFiles = x.encryptNewFiles;
  if (!x.newNames.empty()) cp.FileMask = FromU8(x.newNames);
}
void FillCopyParam(TCopyParamType & cp) { FillCopyParam(cp, SettingsInUse(nullptr)); }
std::string WithoutHidden(const std::string & mask)
{
  const std::string hidden = ".*; .*/";
  const size_t bar = mask.find('|');
  const bool more = bar != std::string::npos && mask.find_first_not_of(" ;", bar + 1) != std::string::npos;
  return bar == std::string::npos ? mask + " | " + hidden : more ? mask + "; " + hidden : mask.substr(0, bar) + "| " + hidden;
}
// For downloads. SCP: the engine looks for the dot of a hidden file at the start of its whole path (TSCPFileSystem::SCPSink),
// so that "Exclude hidden files" left nothing out: as a file mask it does.
void FillDownloadCopyParam(TCopyParamType & cp, const engine::TransferSettings & x, TTerminal * term)
{
  FillCopyParam(cp, x);
  if (x.excludeHidden && term->SessionData->FSProtocol == fsSCPonly) cp.IncludeFileMask.Masks = FromU8(WithoutHidden(x.fileMask));
}

TCopyParamRuleData RuleData(const engine::TransferRule & r)
{
  TCopyParamRuleData d;
  d.HostName = FromU8(r.hostName); d.UserName = FromU8(r.userName);
  d.RemoteDirectory = FromU8(r.remoteDir); d.LocalDirectory = FromU8(r.localDir);
  return d;
}

// The server had the password changed while logging in: SSH's own request (pkNewPassword: current, new, new again), or the
// questions PAM asks one by one ("New password: ", "Retype new password: "). Valid once the login has succeeded.
void NoteNewPassword(Sess * self, TPromptKind kind, const engine::PromptRequest & rq, const std::vector<std::string> & answers)
{
  if (rq.forTunnel) return;
  g_authenticated = false;                                  // (that was the tunnel's login)
  if (kind == pkNewPassword && answers.size() == 3) { self->newPassword = answers[1]; return; }
  if (kind == pkPassword) self->newPassword.clear();        // asked for the present one once more: the change was refused
  if (kind != pkKeybInteractive || answers.size() != 1 || rq.echo[0]) return;
  std::string label = rq.prompts[0];
  for (char & c : label) c = (char)tolower((unsigned char)c);
  auto says = [&](const char * w) { return label.find(w) != std::string::npos; };
  if (!says("new") || !says("password")) return;
  if (says("retype") || says("again") || says("confirm") || says("repeat") || says("verify") || says("re-enter") || says("reenter"))
    self->newPassword = (answers[0] == self->retyped) ? answers[0] : std::string();
  else { self->retyped = answers[0]; self->newPassword.clear(); }
}

// Is this prompt asked by the session's SSH tunnel? The terminal knows; the text of the question does not prove it: a server can write
// "Authenticating tunnel through ..." itself, and was given the tunnel's password.
struct TunnelState : TTerminal { static bool opening(const TTerminal * t) { return t->*(&TunnelState::FTunnelOpening); } };
bool IsTunnelPrompt(const TTerminal * t) { return t != nullptr && TunnelState::opening(t); }

// The one place where a stored secret is given away without the user: only what this question is for. Everything else gets nothing: a
// proxy that asks, a new password, a user name - and a server that wants a password when what is stored is the passphrase of a key.
bool StoredAnswer(TPromptKind Kind, bool forTunnel, const ConnParams & p, TStrings * Results)
{
  if (Results == nullptr || Results->Count == 0) return Kind != pkProxyAuth;            // (it only tells something)
  // The passphrase of the client certificate. It is asked for on this computer only, before anything is sent: no server can ask this question.
  if (Kind == pkPassphrase && !forTunnel && UsesCertificate(p.o))
  {
    if (p.o.certPass.empty()) return false;
    for (int i = 0; i < Results->Count; i++) Results->Strings[i] = FromU8(p.o.certPass);
    return true;
  }
  const bool key = !(forTunnel ? p.o.tunnelKeyFile : p.o.keyFile).empty();
  const std::string & kept = forTunnel ? p.o.tunnelPassword : p.o.password, & typed = forTunnel ? p.tunnelTyped : p.typed;
  std::string answer;
  switch (Kind)
  {
    case pkPassphrase: if (!key) return false; answer = kept; break;
    case pkPassword: case pkKeybInteractive: case pkTIS: case pkCryptoCard: if (key && typed.empty()) return false; answer = key ? typed : kept; break;
    default: return false;
  }
  for (int i = 0; i < Results->Count; i++) Results->Strings[i] = FromU8(answer);
  return true;
}
// The engine would remember what is typed, and offer it to the queue's connections for whatever they are asked. We remember it (params).
void DoNotRemember(TStrings * Prompts)
{
  for (int i = 0; Prompts != nullptr && i < Prompts->Count; i++)
    Prompts->Objects[i] = reinterpret_cast<TObject *>(reinterpret_cast<intptr_t>(Prompts->Objects[i]) & ~static_cast<intptr_t>(pupRemember));
}

} // namespace

namespace engine {

void setTranslator(std::string (*translate)(const std::string &)) { g_translate = translate; }

std::string banner()
{
  return "WinSCP — native port (engine RTL + platform layer; local FS via ported FindFirst)";
}

void logLine(const std::string & msg) { LogLine(msg); }
std::string logPath() { return DiagnosticsLogPath(); }
void installCrashHandler()
{
  for (int sig : { SIGSEGV, SIGABRT, SIGBUS, SIGILL }) signal(sig, CrashHandler);
  LogLine("=== session start (crash handler installed) ===");
}

std::string homeDir()
{
  // A scripted run never works in the user's home directory: when a test's login fails, the right panel stays there, and
  // what the script copies, creates or deletes "on the server" next was done to the user's files.
  if (const char * script = getenv("WINSCP_UITEST"); script != nullptr && *script != 0)
  {
    static const std::string own = [] {
      const std::string d = "/tmp/freescp-test-home-" + std::to_string(getuid());
      struct stat st;
      if (mkdir(d.c_str(), 0700) != 0 && (lstat(d.c_str(), &st) != 0 || !S_ISDIR(st.st_mode) || st.st_uid != getuid())) return std::string("/");
      return d;
    }();
    return own;
  }
  UnicodeString h = GetEnvironmentVariable(UnicodeString(L"HOME"));
  return ToU8(h.IsEmpty() ? UnicodeString(L"/") : h);
}

//--- SSH agent (native/putty/src/uxagent.c) ---
void setAgentSocket(const std::string & path)
{
  std::string p = path;
  while (!p.empty() && (p.back() == ' ' || p.back() == '\t')) p.pop_back();
  while (!p.empty() && (p.front() == ' ' || p.front() == '\t')) p.erase(0, 1);
  if (p == "~") p = homeDir();
  else if (p.compare(0, 2, "~/") == 0) p = homeDir() + p.substr(1);
  winscp_agent_set_socket(p.c_str());
  LogLine("ssh-agent socket setting: " + (p.empty() ? std::string("(SSH_AUTH_SOCK)") : p));
}

std::string agentSocket()
{
  char * p = winscp_agent_socket();
  std::string r = (p != nullptr) ? p : "";
  free(p);
  return r;
}

bool agentAvailable() { return agent_exists(); }

bool agentIdentities(std::vector<agentkeys::Key> & keys)
{
  keys.clear();
  size_t n = 0; char * p = winscp_agent_identities(&n);
  const std::string reply = (p != nullptr) ? std::string(p, n) : std::string();
  free(p);
  return agentkeys::parse(reply, keys);
}

std::string engineIniFile()
{
  ENGINE_LOCK;
  EnsureEngineInited();
  return ToU8(Configuration->IniFileStorageName);
}

std::string parentDir(const std::string & utf8Path)
{
  UnicodeString p = ExcludeTrailingBackslash(FromU8(utf8Path));
  int slash = p.LastDelimiter(UnicodeString(L"/"));
  if (slash <= 1) return "/";
  return ToU8(p.SubString(1, slash - 1));
}

std::string joinPath(const std::string & dir, const std::string & name)
{
  return ToU8(IncludeTrailingBackslash(FromU8(dir)) + FromU8(name));
}

namespace {
std::string GroupedPlain(std::int64_t v) { std::string n = std::to_string(v); for (int i = (int)n.size() - 3; i > 0; i -= 3) n.insert((size_t)i, ","); return n; }
std::string (*g_grouped)(std::int64_t) = GroupedPlain;       // set once, before the first window
std::string g_decimalPoint = ".";
}
void setNumberFormat(std::string (*grouped)(std::int64_t), const std::string & decimalPoint) { g_grouped = grouped; g_decimalPoint = decimalPoint; }

// WinSCP's FormatBytes: three significant digits ("28.0 KB", "3.91 KB", "162 KB")
std::string formatSize(std::int64_t bytes)
{
  const char * unit[] = { "B", "KB", "MB", "GB", "TB" };
  double v = static_cast<double>(bytes); int u = 0;
  while (v >= 999.5 && u < 4) { v /= 1024.0; ++u; }
  char buf[48];
  std::snprintf(buf, sizeof(buf), (u == 0 || v >= 99.95) ? "%.0f %s" : (v >= 9.995) ? "%.1f %s" : "%.2f %s", v, unit[u]);
  std::string text = buf;
  if (const size_t point = text.find('.'); point != std::string::npos) text.replace(point, 1, g_decimalPoint);
  return text;
}

// ... and the sizes in the panels (FormatPanelBytes, its default "Kilobytes"): whole KB, rounded up
static std::atomic<int> g_panelSizeFormat(1);
void setPanelSizeFormat(int format) { g_panelSizeFormat = format; }
std::string formatPanelSize(std::int64_t bytes)
{
  if (bytes < 0) bytes = 0;
  if (g_panelSizeFormat == 0) return g_grouped(bytes);
  if (g_panelSizeFormat == 1) return g_grouped((bytes + 1023) / 1024) + " KB";
  // BaseUtils.pas, FormatBytes, fbShort: three digits, cut off and not rounded
  if (bytes < 1024) return std::to_string(bytes) + " B";
  int shift = 10; const char * unit = "KB";
  if (bytes >= (std::int64_t)1000 * 1024 * 1024) { shift = 30; unit = "GB"; }
  else if (bytes >= (std::int64_t)1000 * 1024) { shift = 20; unit = "MB"; }
  const std::int64_t one = (std::int64_t)1 << shift, whole = bytes / one, hundredths = (bytes % one) * 100 / one;
  char fraction[8] = "";
  if (whole < 10) std::snprintf(fraction, sizeof(fraction), "%02d", (int)hundredths);
  else if (whole < 100) std::snprintf(fraction, sizeof(fraction), "%d", (int)(hundredths / 10));
  return g_grouped(whole) + (fraction[0] != 0 ? g_decimalPoint + fraction : std::string()) + " " + unit;
}

bool sameLocalEntry(const std::string & a, const std::string & b)
{
  struct stat x, y;
  // (not what links point to; and two hard links are two entries of one file)
  return ::lstat(a.c_str(), &x) == 0 && ::lstat(b.c_str(), &y) == 0 && x.st_dev == y.st_dev && x.st_ino == y.st_ino && winscp_local_key(a, true) == winscp_local_key(b, true);
}
std::int64_t localSeconds(std::int64_t unixTime)
{ const time_t t = (time_t)unixTime; struct tm at; ::localtime_r(&t, &at); return unixTime + at.tm_gmtoff + (std::int64_t)25569 * 86400; }      // (TDateTime counts from 1899-12-30)
int renameToNew(const std::string & from, const std::string & to)
{
  if (!sameLocalEntry(from, to))
  {
#ifdef __APPLE__
    if (::renamex_np(from.c_str(), to.c_str(), RENAME_EXCL) == 0) return 0;
    if (errno != ENOTSUP && errno != EINVAL) return errno;
#elif defined(RENAME_NOREPLACE)
    if (::renameat2(AT_FDCWD, from.c_str(), AT_FDCWD, to.c_str(), RENAME_NOREPLACE) == 0) return 0;
    if (errno != ENOSYS && errno != EINVAL) return errno;
#endif
    struct stat st; if (::lstat(to.c_str(), &st) == 0) return EEXIST;           // (a disk that cannot do both in one step)
  }
  return ::rename(from.c_str(), to.c_str()) == 0 ? 0 : errno;
}
// Is `dir` the directory `file` is in, or `file` itself or something in it? By what they are, not by their names: links and upper case do not matter.
bool ontoItself(const std::string & file, const std::string & dir, const std::string & as)
{
  namespace fs = std::filesystem; std::error_code ec;
  struct stat here, target, up;
  std::string bare = file; while (bare.size() > 1 && bare.back() == '/') bare.pop_back();
  if (::stat(dir.c_str(), &target) != 0 || ::lstat(bare.c_str(), &here) != 0) return false;
  const std::string parent = bare.substr(0, bare.find_last_of('/') + 1);
  if (::stat(parent.empty() ? "." : parent.c_str(), &up) == 0 && up.st_dev == target.st_dev && up.st_ino == target.st_ino)
    return as.empty() || as == bare.substr(parent.size()) || sameLocalEntry(bare, parent + as);        // (in its own directory, by the same path)
  if (!S_ISDIR(here.st_mode)) return false;
  for (fs::path p = fs::canonical(dir, ec); !ec && !p.empty(); p = p.parent_path())
  {
    if (::stat(p.c_str(), &up) == 0 && up.st_dev == here.st_dev && up.st_ino == here.st_ino) return true;
    if (p == p.root_path()) break;
  }
  return false;
}

namespace {
// While something is copied: told the bytes of each step, false stops.
typedef std::function<bool(const std::filesystem::path & file, std::int64_t done, std::int64_t total)> CopyStep;
struct Descriptor { int fd; explicit Descriptor(int f) : fd(f) {} ~Descriptor() { if (fd >= 0) ::close(fd); } bool close() { const int r = ::close(fd); fd = -1; return r == 0; } };
bool CopyData(int in, int out, const std::filesystem::path & file, std::int64_t total, const CopyStep & step, std::error_code & ec)
{
  std::vector<char> buffer(1 << 20); std::int64_t done = 0;
  auto failed = [&] { ec = std::error_code(errno, std::generic_category()); return false; };
  for (;;)
  {
    if (step && !step(file, done, total)) { ec = std::make_error_code(std::errc::operation_canceled); return false; }
    const ssize_t n = ::read(in, buffer.data(), buffer.size());
    if (n < 0) { if (errno == EINTR) continue; return failed(); }
    if (n == 0) return true;
    for (ssize_t at = 0; at < n; )
    {
      const ssize_t w = ::write(out, buffer.data() + at, (size_t)(n - at));
      if (w < 0) { if (errno == EINTR) continue; return failed(); }
      at += w;
    }
    done += n;
  }
}
// A disk that has no permissions of its own: those it shows are made up (FAT, exFAT)
bool NoPermissions(const std::filesystem::path & file)
{
  struct statfs st;
  if (::statfs(file.c_str(), &st) != 0) return false;
#ifdef __APPLE__
  return std::strcmp(st.f_fstypename, "msdos") == 0 || std::strcmp(st.f_fstypename, "exfat") == 0;
#else
  const unsigned long type = (unsigned long)st.f_type & 0xFFFFFFFFul;
  return type == 0x4D44ul || type == 0x2011BAB0ul;
#endif
}
// What belongs to a file besides its content. Extended attributes first, while it still has its temporary name ...
void CopyExtended(const std::filesystem::path & from, const std::filesystem::path & to)
{
#ifdef __APPLE__
  ::copyfile(from.c_str(), to.c_str(), nullptr, COPYFILE_XATTR | COPYFILE_NOFOLLOW);      // (what the target's disk cannot keep is no failure)
#else
  std::vector<char> names(65536), value;
  const ssize_t n = ::llistxattr(from.c_str(), names.data(), names.size());
  for (ssize_t i = 0; i < n; i += (ssize_t)strlen(names.data() + i) + 1)
  {
    const ssize_t size = ::lgetxattr(from.c_str(), names.data() + i, nullptr, 0);
    if (size < 0) continue;
    value.resize((size_t)size + 1);
    if (::lgetxattr(from.c_str(), names.data() + i, value.data(), value.size()) == size) (void)::lsetxattr(to.c_str(), names.data() + i, value.data(), (size_t)size, 0);
  }
#endif
}
// ... and then what can forbid to rename it ("Locked", an access list), and the time (`time`: as it was before it was read), which FAT sets anew with the name.
void CopyProtection(const std::filesystem::path & from, const std::filesystem::path & to, std::filesystem::perms mode, std::filesystem::file_time_type time)
{
  namespace fs = std::filesystem;
  std::error_code ignored;
#ifdef __APPLE__
  struct stat st; const bool locked = ::lstat(from.c_str(), &st) == 0 && (st.st_flags & (UF_IMMUTABLE | UF_APPEND)) != 0;
  ::copyfile(from.c_str(), to.c_str(), nullptr, COPYFILE_ACL | COPYFILE_STAT | COPYFILE_NOFOLLOW);
  struct stat made; if (locked && ::lstat(to.c_str(), &made) == 0) ::chflags(to.c_str(), made.st_flags & ~(unsigned)(UF_IMMUTABLE | UF_APPEND));
#endif
  fs::permissions(to, mode, ignored);
  fs::last_write_time(to, time, ignored);
#ifdef __APPLE__
  if (locked && ::lstat(to.c_str(), &made) == 0) ::chflags(to.c_str(), made.st_flags | (st.st_flags & (UF_IMMUTABLE | UF_APPEND)));
#endif
}
// A file: written under a name of its own, which it changes for the real one when it is complete. Half a file - the disk full, a stick pulled out -
// had the name of the whole one, and a new date: the next synchronization would have copied it back over the good one.
bool CopyOneFile(const std::filesystem::path & from, std::filesystem::path to, bool over, const CopyStep & step, std::error_code & ec)
{
  namespace fs = std::filesystem;
  auto failed = [&] { ec = std::error_code(errno, std::generic_category()); return false; };
  ec.clear();
  bool replaced = false; struct stat old;
  if (const fs::file_status there = fs::symlink_status(to, ec); fs::exists(there))
  {
    if (!over) { ec = std::make_error_code(std::errc::file_exists); return false; }
    if (fs::is_symlink(there)) { to = fs::canonical(to, ec); if (ec) return false; }      // (what it points to is replaced, not the link)
    if (fs::is_directory(to, ec)) { ec = std::make_error_code(std::errc::is_a_directory); return false; }
    if (::access(to.c_str(), W_OK) != 0) return failed();                                  // (a write-protected file is none to replace)
    replaced = ::stat(to.c_str(), &old) == 0;
  }
  ec.clear();
  Descriptor in(::open(from.c_str(), O_RDONLY | O_CLOEXEC | O_NONBLOCK));                 // (a pipe without a writer would never open)
  struct stat st;
  if (in.fd < 0 || ::fstat(in.fd, &st) != 0) return failed();
  if (!S_ISREG(st.st_mode)) { ec = std::make_error_code(std::errc::not_supported); return false; }
  const fs::file_time_type time = fs::last_write_time(from, ec);
  if (ec) return false;
  std::string temporary = (to.parent_path() / ".freescp-XXXXXX").string();
  Descriptor out(::mkstemp(temporary.data()));
  if (out.fd < 0) return failed();
  bool ok = CopyData(in.fd, out.fd, from, st.st_size, step, ec);
  if (!out.close() && ok) ok = failed();
  if (ok)
  {
    // (a stick would make every file executable that comes back from it)
    const fs::perms mode = (fs::perms)((replaced && NoPermissions(from) ? old.st_mode : st.st_mode) & 07777);
    CopyExtended(from, temporary);
    if (over) { if (::rename(temporary.c_str(), to.c_str()) != 0) ok = failed(); }
    else if (const int e = renameToNew(temporary, to.string()); e != 0) { ec = std::error_code(e, std::generic_category()); ok = false; }
    if (ok) CopyProtection(from, to, mode, time);
  }
  if (!ok) ::unlink(temporary.c_str());
  return ok;
}
struct CopyFailure { std::string file, why; };
// As "cp -Rp": times, permissions, extended attributes, and links as links. A directory of that name gets the content, too. `over`: what is there is replaced;
// else it is an error. What fails is in `failures`, and the rest is copied all the same; false: something failed, or it was stopped.
// `made`: the directory it goes to has just been made - what is there already is another file of the source, whose name is the same for this disk.
bool CopyLocal(const std::filesystem::path & from, const std::filesystem::path & to, bool over, std::vector<CopyFailure> & failures, bool & stopped, const CopyStep & step = nullptr, bool made = false)
{
  namespace fs = std::filesystem;
  std::error_code ec;
  auto fail = [&] {
    if (ec == std::errc::operation_canceled) { stopped = true; return false; }
    const std::string dir = to.parent_path().string();
    failures.push_back({ from.string(), ec == std::errc::file_exists ? T("\"%1\" already exists.", to.string())
                                        : ec == std::errc::permission_denied && ::access(dir.c_str(), W_OK) != 0 ? T("Nothing can be written into the directory '%1'.", dir) : ec.message() });
    return false; };
  const fs::file_status what = fs::symlink_status(from, ec);
  if (ec) return fail();
  if (fs::is_symlink(what))
  {
    if (over && fs::is_symlink(fs::symlink_status(to, ec))) fs::remove(to, ec);
    ec.clear(); fs::copy_symlink(from, to, ec);
    return !ec || fail();
  }
  if (!fs::is_directory(what)) return CopyOneFile(from, to, over, step, ec) || fail();
  const fs::file_time_type time = fs::last_write_time(from, ec);
  ec.clear(); const bool fresh = fs::create_directory(to, ec);
  if (!ec && !fresh && made) ec = std::make_error_code(std::errc::file_exists);
  if (!ec && !fs::is_directory(to, ec) && !ec) ec = std::make_error_code(std::errc::not_a_directory);
  if (ec) return fail();
  std::vector<fs::path> names;
  for (fs::directory_iterator i(from, ec), end; !ec && i != end; i.increment(ec)) names.push_back(i->path().filename());
  if (ec) return fail();
  bool ok = true;
  for (const fs::path & n : names) { ok = CopyLocal(from / n, to / n, over, failures, stopped, step, fresh) && ok; if (stopped) return false; }
  CopyExtended(from, to);
  CopyProtection(from, to, what.permissions(), time);
  return ok;
}
}
bool copyFile(const std::string & srcUtf8, const std::string & dstUtf8, bool move, bool over, std::string * error)
{
  namespace fs = std::filesystem;
  std::error_code ec;
  auto fail = [&](const std::string & why) { if (error) *error = why; return false; };
  // Never over itself, nor into itself: a move deletes the source when it has been copied
  if (ontoItself(srcUtf8, dstUtf8.substr(0, dstUtf8.find_last_of('/') + 1), dstUtf8.substr(dstUtf8.find_last_of('/') + 1))) return fail(T("The source and the target are the same."));
  const fs::file_status there = fs::symlink_status(dstUtf8, ec);
  // on one disk a move is a new name (not over a directory: its content is to be merged)
  if (move && !fs::is_directory(there))
  {
    if (over) { ec.clear(); fs::rename(srcUtf8, dstUtf8, ec); if (!ec) return true; }
    else if (const int e = renameToNew(srcUtf8, dstUtf8); e == 0) return true;
    else if (e == EEXIST) return fail(T("\"%1\" already exists.", dstUtf8));
  }
  ec.clear();
  std::vector<CopyFailure> failures; bool stopped = false;
  if (!CopyLocal(srcUtf8, dstUtf8, over, failures, stopped))
  {
    if (failures.empty()) return fail(T("unknown error"));
    // (in a directory: which one)
    return fail((failures[0].file == srcUtf8 ? std::string() : failures[0].file + ": ") + failures[0].why);
  }
  if (move) { ec.clear(); fs::remove_all(srcUtf8, ec); }
  return !ec || fail(ec.message());
}

bool localMakeDir(const std::string & dirUtf8, const std::string & nameUtf8, std::string * error)
{
  std::error_code ec;
  bool ok = std::filesystem::create_directory(std::filesystem::path(dirUtf8) / nameUtf8, ec);
  if (!ok && error) *error = ec ? ec.message() : T("already exists");
  return ok;
}

bool localDelete(const std::string & dirUtf8, const std::string & nameUtf8, std::string * error)
{
  std::error_code ec;
  std::filesystem::remove_all(std::filesystem::path(dirUtf8) / nameUtf8, ec);
  if (ec && error) *error = ec.message();
  return !ec;
}

bool localRename(const std::string & dirUtf8, const std::string & oldUtf8, const std::string & newUtf8,
                 std::string * error)
{
  // Never replaces an existing entry (rename(2) would, silently - a file, or an empty directory):
  // as on Windows, where the local panel's rename fails when the name is taken. Renaming to another
  // letter case on a case-insensitive volume is the same entry, and allowed.
  namespace fs = std::filesystem;
  const fs::path from = fs::path(dirUtf8) / oldUtf8, to = fs::path(dirUtf8) / newUtf8;
  // (fs::equivalent follows links: a link was given the name of the file it pointed to, and replaced it)
  const int e = renameToNew(from.string(), to.string());
  if (e != 0 && error) *error = e == EEXIST ? T("\"%1\" already exists.", newUtf8) : std::string(std::strerror(e));
  return e == 0;
}

std::vector<DirEntry> listLocalDir(const std::string & utf8Path)
{
  std::vector<DirEntry> result;
  UnicodeString path = IncludeTrailingBackslash(FromU8(utf8Path));

  if (FromU8(utf8Path) != UnicodeString(L"/"))
  {
    DirEntry up; up.name = ".."; up.isDir = true; up.isParent = true;
    result.push_back(up);
  }

  TSearchRec rec;
  if (FindFirst(path + UnicodeString(L"*"), faAnyFile, rec) == 0)
  {
    do
    {
      UnicodeString n = rec.Name;
      if (n == UnicodeString(L".") || n == UnicodeString(L"..")) continue;
      DirEntry e;
      e.name = ToU8(n);
      e.isDir = (rec.Attr & faDirectory) != 0;
      e.size = rec.Size;
      e.modified = ToU8(rec.TimeStamp.DateTimeString());
      e.mtimeSecs = SecondsOf(rec.TimeStamp);
      {
        std::error_code ec;
        const std::filesystem::path full = std::filesystem::path(utf8Path) / e.name;
        struct stat st;
        if (::stat(full.c_str(), &st) == 0) { TRights r((unsigned short)(st.st_mode & 07777)); e.rights = ToU8(r.Text); }
        if (std::filesystem::is_symlink(std::filesystem::symlink_status(full, ec)))
        {
          e.isLink = true;
          const std::filesystem::path target = std::filesystem::read_symlink(full, ec);
          if (!ec) e.linkTarget = target.string();
        }
      }
      result.push_back(e);
    }
    while (FindNext(rec) == 0);
    FindClose(rec);
  }

  std::sort(result.begin() + (result.empty() ? 0 : (result[0].isParent ? 1 : 0)), result.end(),
            [](const DirEntry & a, const DirEntry & b) {
              if (a.isDir != b.isDir) return a.isDir > b.isDir;     // dirs first
              return a.name < b.name;
            });
  return result;
}

//--- remote session -----------------------------------------------------------
// The key for the system ssh client (Open Terminal). OpenSSH reads its own formats (and a .pub
// selecting an agent key) as they are; a .ppk is converted to a 0600 OpenSSH temporary file,
// encrypted with the same passphrase. A path with '%' is given as a temporary link.
TerminalKey terminalKeyFile(const std::string & keyFile, const std::string & passphrase)
{
  TerminalKey r;
  if (keyFile.empty()) return r;
  TKeyType kt = ktUnknown;
  try { kt = KeyType(FromU8(keyFile)); } catch (...) {}
  if (kt != ktSSH2)
  {
    r.path = keyFile;
    // ssh checks that an -i file exists BEFORE expanding its %-tokens, so a path with '%' cannot be
    // given to it in any spelling: hand it a link with a plain name instead.
    if (keyFile.find('%') != std::string::npos)
    {
      std::error_code ec;
      const std::string target = std::filesystem::absolute(keyFile, ec).string();
      char tmpl[] = "/tmp/.freescp-term-key-XXXXXX";
      int fd = mkstemp(tmpl);
      if (fd < 0 || ec) { if (fd >= 0) { close(fd); ::remove(tmpl); } r.path.clear(); r.error = T("Cannot create a temporary link to the key."); return r; }
      close(fd); ::remove(tmpl);
      if (::symlink(target.c_str(), tmpl) != 0) { r.path.clear(); r.error = T("Cannot create a temporary link to the key."); return r; }
      r.path = tmpl; r.temporary = true;
    }
    return r;
  }
  char tmpl[] = "/tmp/.freescp-term-key-XXXXXX";
  int fd = mkstemp(tmpl);                      // created 0600
  if (fd < 0) { r.error = T("Cannot create a temporary file for the key."); return r; }
  close(fd);
  int res = freescp_ppk_to_openssh(keyFile.c_str(), tmpl, passphrase.c_str());
  if (res != 0)
  {
    ::remove(tmpl);
    r.wrongPassphrase = (res == 1);
    r.error = r.wrongPassphrase ? T("The key passphrase is needed to convert the key for ssh.")
                                : T("The key \"%1\" could not be converted to the OpenSSH format.", keyFile);
    return r;
  }
  ::chmod(tmpl, 0600);
  r.path = tmpl; r.temporary = true;
  return r;
}

// Set by reconnect() around its connect(): the keys the lost session had verified.
const ConnParams * g_reconnectPin = nullptr;

// What a stranger wrote, to be read by the user before it is run: with nothing in it that is not seen (a line break behind a "#", what
// turns the direction of the text round).
static std::string Visible(const std::string & text)
{
  const UnicodeString t = FromU8(text);
  std::string r;
  UnicodeString plain;
  auto flush = [&] { r += ToU8(plain); plain = UnicodeString(); };
  for (int i = 1; i <= t.Length(); i++)
  {
    const unsigned c = (unsigned short)t[i];
    if (c >= 0x20 && !(c >= 0x7F && c <= 0xA0) && c != 0xAD && c != 0x61C && c != 0x180E && !(c >= 0x2000 && c <= 0x200F) && !(c >= 0x2028 && c <= 0x202F) && !(c >= 0x205F && c <= 0x206F) && c != 0x3000 && c != 0xFEFF && c != 0xDB40)
    { plain += t[i]; continue; }
    flush();
    char b[16]; snprintf(b, sizeof(b), c == '\n' ? "\\n" : c == '\r' ? "\\r" : c == '\t' ? "\\t" : c < 0x100 ? "\\x%02X" : "\\u%04X", c);
    r += b;
  }
  flush();
  return r;
}
// The commands an imported site brings along are run only after the user has seen them. False: they are not.
namespace { bool ConfirmCommands(ConnectOptions & o, ConnectResult & r)
{
  const std::vector<std::string> commands = siteCommands(o);
  if (o.commandsUnseen && !commands.empty())
  {
    LogLine("connect: imported site with " + std::to_string(commands.size()) + " command(s) not confirmed yet");
    if (!g_queryCb || g_uiInside || (std::this_thread::get_id() != g_queryThread))
    { r.error = T("This site was imported with commands that have not been confirmed yet."); return false; }
    ServerQuery q;
    q.careful = true;
    q.mainInstruction = T("Do you want to connect to this imported site?");
    q.message = T("Connecting to %1 runs or allows the following. Continue only if you know what it does.", Visible(o.host)) + "\n";
    for (const std::string & c : commands) q.message += "\n" + c;
    q.buttons = { T("Connect"), T("Cancel") }; q.cancelIndex = 1;
    int answer;
    { UiInside Inside; answer = g_queryCb(q); }
    LogLine(std::string("  commands: ") + (answer == 0 ? "confirmed" : "refused"));
    if (answer != 0) { r.cancelled = true; r.error = T("The connection was cancelled."); return false; }
  }
  o.commandsUnseen = false;
  return true;
} }

// The session's password from now on, also for the connections opened for it later. (With a private key the field holds the
// key's passphrase, which has nothing to do with it.)
namespace { void UsePassword(Sess * s, const std::string & password)
{
  if (!s->params.o.keyFile.empty()) return;
  s->params.o.password = password; s->password = FromU8(password);
  if (s->term) s->term->SessionData->Password = FromU8(password);
  if (s->data) s->data->Password = FromU8(password);
} }

// A site that encrypts files is not opened without its key (one that could not be read, or a workspace, which has no
// secrets): what is uploaded would be readable on the server.
namespace { bool AskEncryptKey(ConnectOptions & o, ConnectResult & r)
{
  if (!o.encryptFiles) { o.encryptKey.clear(); return true; }
  if (o.protocol != Protocol::Sftp) { r.error = T(kEncryptionSftpOnly); return false; }
  std::string error;
  for (int i = 0; o.encryptKey.empty() || !validateEncryptKey(o.encryptKey, &error); i++)
  {
    if (i == 3 || !g_promptCb || g_uiInside || (std::this_thread::get_id() != g_queryThread))
    { r.error = o.encryptKey.empty() ? T("This site encrypts files, and its encryption key is not available.") : error; return false; }
    PromptRequest rq;
    rq.name = T("Encryption key");
    rq.instructions = (o.encryptKey.empty() ? T("This site encrypts files, and its encryption key is not stored.") : error)
                      + "\n\n" + T("Enter the encryption key of %1.", o.user + "@" + o.host);
    rq.prompts = { T("Encryption &key:") }; rq.echo = { false };
    std::vector<std::string> answers(1);
    bool given;
    { UiInside Inside; given = g_promptCb(rq, answers); }
    if (!given) { r.cancelled = true; r.error = T("The connection was cancelled."); return false; }
    o.encryptKey = answers.empty() ? std::string() : answers[0];
    while (!o.encryptKey.empty() && isspace((unsigned char)o.encryptKey.back())) o.encryptKey.pop_back();
  }
  return true;
} }

// The client certificate can be read with this passphrase. `wrong`: it needs one, or another one. Throws when it is no certificate, or not there.
namespace { void ReadCertificate(const std::string & file, const std::string & passphrase, bool & wrong)
{
  auto parse = [&](const UnicodeString & with) {
    X509 * certificate = nullptr; EVP_PKEY * key = nullptr;
    ParseCertificate(FromU8(file), with, certificate, key, wrong);
    if (key != nullptr) EVP_PKEY_free(key);
    if (certificate != nullptr) X509_free(certificate);
  };
  if (!passphrase.empty()) { parse(FromU8(passphrase)); return; }
  try { parse(UnicodeString()); }
  catch (Exception & E)
  {
    // OpenSSL 3 tries the empty passphrase and says "bad decrypt", which the engine does not take for a missing one: only when there was
    // one does it recognize that as the wrong one.
    const std::string why = ExceptionToU8(E);
    wrong = false;
    try { parse(UnicodeString(L" ")); } catch (...) {}
    if (!wrong) throw Exception(FromU8(why));
  }
}
// Its passphrase is asked for before anything is sent to the server.
bool AskCertificate(ConnectOptions & o, ConnectResult & r)
{
  if (!UsesCertificate(o)) { o.certPass.clear(); return true; }
  for (int i = 0; ; i++)
  {
    bool wrong = false;
    try { ReadCertificate(o.tlsCert, o.certPass, wrong); }
    catch (Exception & E) { r.error = ExceptionToU8(E); return false; }
    if (!wrong) return true;
    if (i == 3 || !g_promptCb || g_uiInside || (std::this_thread::get_id() != g_queryThread))
    { r.error = o.certPass.empty() ? T("The client certificate has a passphrase, which is not known.") : T("The passphrase of the client certificate is wrong."); return false; }
    PromptRequest rq;
    rq.kind = (int)pkPassphrase; rq.passphrase = true; rq.rejected = !o.certPass.empty();
    rq.name = ToU8(LoadStr(CERTIFICATE_PASSPHRASE_TITLE));
    rq.instructions = (rq.rejected ? T("Wrong passphrase. Enter the passphrase of the client certificate again.") + "\n\n" : std::string()) + o.tlsCert;
    rq.prompts = { ToU8(LoadStr(CERTIFICATE_PASSPHRASE_PROMPT)) }; rq.echo = { false };
    std::vector<std::string> answers(1);
    bool given;
    { UiInside Inside; given = g_promptCb(rq, answers); }
    if (!given) { r.cancelled = true; r.error = T("The connection was cancelled."); return false; }
    o.certPass = answers.empty() ? std::string() : answers[0];
  }
} }

std::string generateEncryptKey() { ENGINE_LOCK; EnsureEngineInited(); return ToU8(BytesToHex(GenerateEncryptKey())); }
bool validateEncryptKey(const std::string & key, std::string * error)
{
  ENGINE_LOCK;
  EnsureEngineInited();
  try
  {
    const bool hex = !key.empty() && key.size() % 2 == 0 && key.find_first_not_of("0123456789abcdefABCDEF") == std::string::npos;
    ValidateEncryptKey(hex ? HexToBytes(FromU8(key)) : RawByteString());
    return true;
  }
  catch (Exception & E) { if (error) *error = ExceptionToU8(E); return false; }
}

ConnectResult connect(const ConnectOptions & requested)
{
  ConnectOptions o = requested;
  LogLine("connect(" + o.user + "@" + o.host + ":" + std::to_string(o.port) + " proto=" + std::to_string((int)o.protocol) +
          " key=" + (o.keyFile.empty() ? "no" : "yes") + " agent=" + (!o.useAgent ? "off" : agent_exists() ? "yes" : "none") + (o.tunnel ? " tunnel=" + o.tunnelUser + "@" + o.tunnelHost + ":" + std::to_string(o.tunnelPort) : std::string()) +
          (o.proxyMethod ? " proxy=" + std::to_string(o.proxyMethod) + ":" + o.proxyHost + ":" + std::to_string(o.proxyPort) : std::string()) + ") ...");
  ENGINE_LOCK;
  ConnectResult r;
  if (o.protocol == Protocol::S3 && o.s3Env) { o.user.clear(); o.password.clear(); o.s3Token.clear(); }
  if (o.host.empty()) { r.error = T("Host name is empty."); LogLine("  connect: empty host"); return r; }   // engine produces a garbage message for an empty host
  if (o.tunnel && o.tunnelHost.empty()) { r.error = T("SSH tunnel host name is empty."); return r; }
  if (o.proxyMethod != 0 && o.proxyMethod != 5 && o.proxyHost.empty()) { r.error = T("Proxy host name is empty."); return r; }
  if (o.proxyMethod == 5 && o.proxyLocalCommand.empty()) { r.error = T("The local proxy command is empty."); return r; }
  // (never past the proxy because it cannot be used)
  if (isFtpProxy(o.proxyMethod) && o.protocol != Protocol::Ftp) { r.error = T("FTP proxies are supported for FTP only."); return r; }
  if (isFtpProxy(o.proxyMethod) && o.tunnel) { r.error = T("An FTP proxy cannot be reached through an SSH tunnel."); return r; }
  if (o.proxyMethod > 3 && !isFtpProxy(o.proxyMethod) && !o.tunnel && o.protocol != Protocol::Sftp && o.protocol != Protocol::Scp)
  { r.error = T("Telnet and local proxies are supported for SFTP and SCP only."); return r; }
  if (!ConfirmCommands(o, r)) return r;
  if (!AskEncryptKey(o, r)) return r;
  EnsureEngineInited();
  if (!AskCertificate(o, r)) return r;
  const int before = g_active;
  try
  {
    EnsureEngineInited();
    // Open a NEW session (tab). Each connect adds a tab; closing is via disconnectSftp/closeSession.
    // If it fails, the session that was active is active again: it is the one the window shows.
    // (It was the last one: what was done next in another tab went to that server.)
    g_sess.push_back(std::unique_ptr<Sess>(new Sess()));
    g_active = (int)g_sess.size() - 1;
    Sess * self = g_sess[g_active].get();   // stable: sessions are held by unique_ptr
    self->id = g_nextSessionId++;
    self->label = o.protocol == Protocol::Rclone ? o.host : ((o.user.empty() && o.s3Env) ? s3EnvAccessKey(o.s3Profile) : o.user) + "@" + o.host;
    self->params.o = o;
    // Optional full SSH/SFTP protocol log (heavy — every packet). Off by default; set
    // WINSCP_SESSIONLOG=1 to capture <log dir>/freescp-session.log for diagnosing protocol issues.
    if (getenv("WINSCP_SESSIONLOG") && EnsurePrivateLogDir())
    {
      if (FILE * Fp = OpenPrivateLog(SessionLogPath())) fclose(Fp);   // created 0600; the engine appends
      Configuration->LogProtocol = 2;
      Configuration->LogFileName = FromU8(SessionLogPath());
      Configuration->Logging = true;
      LogLine("protocol log -> " + SessionLogPath());
    }
    g_password = FromU8(o.password);

    g_sessionData.reset(new TSessionData(L""));
    RemoveTempKeys(self->tempKeys);
    ConfigureSessionData(g_sessionData.get(), o, self->tempKeys);
    if (!o.siteName.empty()) g_sessionData->Name = FromU8(o.siteName);     // "!S" in the name of a log
    if (g_reconnectPin != nullptr)   // reconnecting: the server verified when the session was opened
    {
      PinVerifiedKeys(g_sessionData.get(), *g_reconnectPin);
      self->params.hostKey = g_reconnectPin->hostKey;
      self->params.tunnelHostKey = g_reconnectPin->tunnelHostKey;
    }

    g_terminal.reset(new TTerminal(g_sessionData.get(), Configuration));
    g_terminal->OnPromptUser =
      [self](TTerminal * asking, TPromptKind Kind, UnicodeString Name, UnicodeString Instructions, TStrings * Prompts, TStrings * Results, bool & Result, void *)
      {
        DoNotRemember(Prompts);
        if (Results == nullptr) { Result = true; return; }
        if (Kind == pkFileName) { Result = !g_renameTo.empty() && Results->Count == 1; if (Result) Results->Strings[0] = FromU8(g_renameTo); return; }
        const bool forTunnel = IsTunnelPrompt(asking);
        LogLine("  OnPromptUser kind=" + std::to_string((int)Kind) + " prompts=" + std::to_string(Results->Count) + (forTunnel ? " (tunnel)" : ""));
        if (g_promptCb && g_connecting)   // ask the user (connect runs on the UI thread)
        {
          PromptRequest rq;
          rq.kind = (int)Kind; rq.forTunnel = forTunnel; rq.newPassword = (Kind == pkNewPassword); rq.passphrase = (Kind == pkPassphrase);
          {
            // (the engine tries the stored one before it asks)
            const ConnectOptions & po = self->params.o;
            const bool certificate = Kind == pkPassphrase && !forTunnel && UsesCertificate(po);
            const std::string & stored = certificate ? po.certPass : forTunnel ? po.tunnelPassword : po.password;
            const bool again = self->asked[2 * (int)Kind + (forTunnel ? 1 : 0)]++ > 0;
            rq.rejected = (Kind == pkPassword || Kind == pkPassphrase) && Results->Count == 1 && (again || !stored.empty());
            if (certificate && rq.rejected) rq.instructions = T("Wrong passphrase. Enter the passphrase of the client certificate again.");
            else if (certificate) rq.instructions = po.tlsCert;
            else rq.account = forTunnel ? (po.tunnelUser.empty() ? "" : po.tunnelUser + "@") + po.tunnelHost : (po.user.empty() ? "" : po.user + "@") + po.host;
          }
          rq.name = ToU8(Name); if (rq.instructions.empty()) rq.instructions = ToU8(Instructions);
          for (int i = 0; i < Results->Count; i++)
          {
            const bool has = (Prompts != nullptr) && (i < Prompts->Count);
            rq.prompts.push_back(has ? ToU8(Prompts->Strings[i]) : std::string());
            rq.echo.push_back(has && ((reinterpret_cast<intptr_t>(Prompts->Objects[i]) & pupEcho) != 0));
          }
          std::vector<std::string> answers(rq.prompts.size());
          {
            UiInside Inside;
            Result = g_promptCb(rq, answers);
          }
          if (!Result) return;
          answers.resize(rq.prompts.size());
          for (int i = 0; i < Results->Count; i++) Results->Strings[i] = FromU8(answers[i]);
          NoteNewPassword(self, Kind, rq, answers);
          // Remember a typed password / passphrase for the parallel-transfer connections. Anything
          // else (one-time codes, challenge answers) cannot be replayed.
          ConnectOptions & po = self->params.o;
          if ((Kind == pkPassword || Kind == pkPassphrase) && Results->Count == 1)
          {
            // (a password typed because the key was not enough, or refused, is not the key's passphrase)
            if (Kind == pkPassphrase && !forTunnel && UsesCertificate(po)) po.certPass = answers[0];
            else if (Kind == pkPassword && !(forTunnel ? po.tunnelKeyFile : po.keyFile).empty()) (forTunnel ? self->params.tunnelTyped : self->params.typed) = answers[0];
            else if (forTunnel) po.tunnelPassword = answers[0];
            else { po.password = answers[0]; self->password = FromU8(answers[0]); }
          }
          else if (Kind != pkNewPassword) self->params.interactive = true;
        }
        else   // headless / off the UI thread: the stored password is the only thing we can offer
        {
          // ...and only a few times, and never to a proxy: a server that keeps rejecting it would
          // otherwise be re-answered forever (an HTTP proxy with wrong credentials looped at full speed).
          // Nor when the password is to be changed: the old one would have been "chosen" as the new one.
          Result = ++self->autoAnswers <= 3 && StoredAnswer(Kind, forTunnel, self->params, Results);
        }
      };
    g_terminal->OnQueryUser =
      [](TObject *, const UnicodeString & Query, TStrings * MoreMessages, unsigned int Answers, const TQueryParams * Params, unsigned int & Answer, TQueryType Type, void *)
      {
        if (g_pasteSaid != nullptr) { *g_pasteSaid = ToU8(Query); Answer = (Answers & qaOK) ? qaOK : Answers; return; }
        if (ConsoleRun * c = ConsoleHere(); c != nullptr && (!c->custom || c->stopped || (Params != nullptr && Params->TimerEvent != nullptr))) { Answer = ConsoleAnswer(c, Query, MoreMessages, Answers, Params, Type); return; }
        LogLine("  OnQueryUser type=" + std::to_string((int)Type) + " answers=" + std::to_string(Answers) + " msg='" + ToU8(Query) + "'");
        if (const Asks what = TransferQuery(Params); what != Asks::No && g_transferQuestions && std::this_thread::get_id() != g_queryThread)
        {
          Answer = GroupAnswer(g_directGroup, what, Answers);
          if (what == Asks::DeleteFirst && g_deleteTried == ToU8(Query)) { g_lastTransferError = ProtectedError(); Answer = qaSkip; return; }
          if (Answer == 0)
          {
            if (g_directFolder) Answers &= ~qaIgnore;       // see HookQueue
            TransferQuestion question = MakeQuestion(Query, what, Answers, Params);
            if (!g_directSource.empty() && what == Asks::Overwrite) StaysPlain(question, g_terminal.get(), g_directFile, g_directSource, g_directTarget);
            const TransferAnswer a = [&] { const Lent lent; return g_transferQuestions(question); }();
            Answer = (a.answer & Answers) ? a.answer : what == Asks::DeleteFirst ? qaSkip : qaCancel;
            if (a.neverAgain && Answer == qaYes && what == Asks::Overwrite) g_confirmOverwrite = false;
            if (a.neverAgain && Answer == qaYes && what == Asks::Resume) Answer = qaNeverAskAgain;
            g_renameTo = a.newName;
            RememberAnswer(g_directGroup, what, Answer);
            if (what == Asks::DeleteFirst && Answer == qaYes) g_deleteTried = ToU8(Query);
          }
          if (KeepsFile(what, Answer)) { g_directKept = true; if (Answer != qaAll) g_directLeft = true; }
          g_directAppending = Appends(what, Answer, g_directAppending);
        }
        else if (g_directAppending && (Type == qtError) && (Params != nullptr) && (Params->Timeout > 0) && (Answers & qaAbort))
        { g_lastTransferError = AppendBroken(); Answer = qaAbort; }
        else if ((Params != nullptr) && ((Params->Timeout > 0) || (Params->TimerEvent != nullptr)))
          // the connection lost ("Reconnect" countdown) or a host not communicating: the user on the
          // UI thread, else as nobody answering WinSCP's dialog
          Answer = AskServerQuery(Query, MoreMessages, Answers, Params, Type, std::this_thread::get_id() == g_pumpThread || (g_many != nullptr && Params->TimerEvent == nullptr));
        else if (Type == qtError)
        {
          // qaYes here is a recoverable action (e.g. "Delete & recreate" to overwrite a file the
          // server won't truncate) -> take it. Otherwise it's a real failure (permission denied,
          // disk full): record the message and skip so the transfer reports "failed" not "done".
          if (WantsToDelete(Params)) { g_lastTransferError = ProtectedError(); Answer = (Answers & qaSkip) ? qaSkip : qaAbort; }
          else if ((Answers & qaYes) && RecoverWithYes(ToU8(Query))) Answer = qaYes;
          else
          {
            g_lastTransferError = ToU8(Query);
            for (int i = 0; MoreMessages != nullptr && i < MoreMessages->Count; i++) g_lastTransferError += "\n" + ToU8(MoreMessages->Strings[i]);      // (the reason)
            if (g_many != nullptr && g_many->first.empty()) g_many->first = g_lastTransferError;
            Answer = (Answers & qaSkip) ? qaSkip : ((Answers & qaAbort) ? qaAbort : Answers);
          }
        }
        else if (IsIdentityQuery(Params) || (g_connecting && (Answers & qaYes) && (Answers & qaNo)))
          Answer = AskServerQuery(Query, MoreMessages, Answers, Params, Type, g_connecting);   // the user, while connecting (UI thread) - else refused
        else if (g_queryCb && (std::this_thread::get_id() == g_queryThread || g_many != nullptr))
        {
          // An operation the user started on this thread asks (rename / move / duplicate onto an
          // existing name: "Overwrite? All files in the target directory will be deleted!"). As in
          // WinSCP it is the user's decision; it used to be answered Yes here, which replaced the
          // target - a whole directory - without a word.
          Answer = (g_many != nullptr && g_many->noToAll && (Answers & qaNoToAll)) ? qaNo : AskServerQuery(Query, MoreMessages, Answers, Params, Type, true);
          if (g_many != nullptr && Answer == qaNoToAll) { g_many->noToAll = true; Answer = qaNo; }
          if ((Answer == qaNo) || (Answer == qaNoToAll) || (Answer == qaCancel) || (Answer == qaAbort) || (Answer == qaSkip))
            g_userDeclined = true;
        }
        else
        {
          // Off the user's thread: background transfers run with cpNoConfirmation (the interface
          // asks about overwriting before it queues them), so what is left is resume / append.
          Answer = (Answers & qaYes) ? qaYes : ((Answers & qaOK) ? qaOK : Answers);
          LogLine("  answered without asking (background thread): " + std::to_string(Answer));
        }
      };
    g_terminal->OnProgress =
      [](TFileOperationProgressType & P)
      {
        if (P.Operation == foCopy || P.Operation == foMove) g_directFile = ToU8(P.FullFileName);
        if (g_opCancel && g_opCancel()) P.SetCancel(csCancel);
        if (g_many != nullptr && !g_many->step(ToU8(P.FileName), g_many->result.done + (int)g_many->result.failed.size())) { g_many->result.cancelled = true; P.SetCancel(csCancel); }
        if (g_progressCb)
        {
          TransferProgress tp;
          tp.file = ToU8(P.FileName);
          tp.transferred = P.TransferredSize;
          tp.total = P.TransferSize;
          tp.cps = (std::int64_t)P.CPS();
          if (g_progressCb(tp)) P.SetCancel(csCancel);   // sink requested cancel
        }
      };

    g_terminal->OnDeleteLocalFile = [](const UnicodeString FileName, bool, int & Deleted)
    {
      if (!g_localDeleter) { Deleted = RecursiveDeleteFileChecked(FileName, false); return; }
      std::string why;
      if (!g_localDeleter(ToU8(FileName), &why)) throw Exception(FromU8(T("\"%1\" could not be deleted.\n%2", ToU8(FileName), why)));
      Deleted = 1;
    };

    // Command failures that are not fatal to the session (cannot change to / read a directory,
    // rename refused, ...) are REPORTED here by the engine, not thrown. With no handler they were
    // lost: the operation "succeeded" and e.g. an unreadable directory showed up as an empty one.
    g_terminal->OnShowExtendedException =
      [](TTerminal *, Exception * E, void *)
      {
        if ((E == nullptr) || IsLoggingFailure(*E)) return;
        g_lastTransferError = ExceptionToU8(*E);
        if (ConsoleHere() == nullptr) LogLine("  engine error: " + g_lastTransferError);      // (the console's has the command in it)
      };

    g_terminal->OnInformation =
      [](TTerminal *, const UnicodeString & Str, int, const UnicodeString &)
      {
        if (Str.IsEmpty()) return;
        LogLine("  info: " + ToU8(Str));
        if (Str == LoadStr(STATUS_AUTHENTICATED)) g_authenticated = true;
        if (g_informationCb && g_connecting) { UiInside Inside; g_informationCb(ToU8(Str)); }
      };

    g_cancelConnect = false; g_connectCancelled = false; g_authenticated = false;
    g_connecting = true;            // host-key / authentication prompts may fire inside Open() (UI thread)
    try { g_terminal->Open(); } catch (...) { g_connecting = false; throw; }
    g_connecting = false;
    RememberVerifiedKeys(g_terminal.get(), self->params);
    if (!self->newPassword.empty()) { r.newPassword = self->newPassword; UsePassword(self, self->newPassword); LogLine("  connect: the password was changed"); }
    r.ok = true;
    r.currentDir = ToU8(g_terminal->CurrentDirectory);
    self->params.valid = true;      // for parallel connections
    LogLine("  connect: OK, cwd='" + r.currentDir + "'");
  }
  catch (Exception & E)
  {
    g_connecting = false;
    // changed on the server all the same, whatever went wrong afterwards
    if (g_authenticated && g_active >= 0 && g_active < (int)g_sess.size()) r.newPassword = g_sess[g_active]->newPassword;
    r.error = ExceptionToU8(E);
    if (g_connectCancelled) { r.cancelled = true; r.error = T("The connection was cancelled."); }
    // The usual cause with an agent: it holds more keys than the server lets a client try.
    if (o.useAgent && agent_exists() && (r.error.find("Too many authentication failures") != std::string::npos))
      r.error += "\n\n" + T("The SSH agent offered several keys and the server gave up before the right one. Enter the public "
                 "key file (.pub) of the key to use as the site's private key, or turn off the SSH agent for this site "
                 "(Advanced > Authentication).");
    if (g_active >= 0 && g_active < (int)g_sess.size()) RemoveTempKeys(g_sess[g_active]->tempKeys);
    DropActiveSession();   // remove the failed tab
    if (before < (int)g_sess.size()) g_active = before;
    LogLine("  connect: FAILED: " + r.error);
  }
  catch (...)
  {
    g_connecting = false; r.error = T("unknown error");
    if (g_active >= 0 && g_active < (int)g_sess.size()) RemoveTempKeys(g_sess[g_active]->tempKeys);
    DropActiveSession(); LogLine("  connect: unknown exception");
    if (before < (int)g_sess.size()) g_active = before;
  }
  return r;
}

ConnectResult connectSftp(const std::string & host, int port,
                          const std::string & user, const std::string & password,
                          Protocol protocol, bool tls, const std::string & keyFile)
{
  ConnectOptions o;
  o.host = host; o.port = port; o.user = user; o.password = password;
  o.protocol = protocol; o.tls = tls; o.ftpExplicitTls = false; o.keyFile = keyFile;
  return connect(o);
}

void setPromptCallback(const std::function<bool(const PromptRequest &, std::vector<std::string> &)> & cb) { g_promptCb = cb; }
void setTransferSettings(const TransferSettings & settings) { std::lock_guard<std::mutex> lk(g_xferMtx); g_xfer = settings; }
TransferSettings transferSettings() { std::lock_guard<std::mutex> lk(g_xferMtx); return g_xfer; }

bool TransferSettings::operator==(const TransferSettings & o) const
{
  auto all = [](const TransferSettings & x) {
    return std::tie(x.mode, x.textMask, x.preserveTime, x.setRights, x.rightsOctal, x.fileNameCase, x.resume, x.resumeThresholdKB,
                    x.speedLimitKB, x.fileMask, x.newerOnly, x.excludeHidden, x.addXToDirs, x.preserveTimeDirs, x.ignorePermErrors,
                    x.preserveReadOnly, x.calculateSize, x.removeBomEof, x.excludeEmptyDirs, x.encryptNewFiles);
  };
  return all(*this) == all(o);
}

static_assert(tlMaskOnly == cpaIncludeMaskOnly && tlNoMode == cpaNoTransferMode && tlNoMask == cpaNoIncludeMask && tlNoTime == cpaNoPreserveTime &&
              tlNoRights == cpaNoRights && tlNoReadOnly == cpaNoPreserveReadOnly && tlNoIgnorePermErrors == cpaNoIgnorePermErrors &&
              tlNoNewerOnly == cpaNoNewerOnly && tlNoEof == cpaNoRemoveCtrlZ && tlNoBom == cpaNoRemoveBOM && tlNoTimeDirs == cpaNoPreserveTimeDirs &&
              tlNoSize == cpaNoCalculateSize && tlNoEncrypt == cpaNoEncryptNewFiles, "WinSCP's cpa* flags have changed");
int transferLimits(TransferSide side)
{
  if (!engineFree()) return 0;             // a transfer on the session itself holds it for long
  ENGINE_LOCK;
  if (!remoteConnected()) return 0;
  const TUsableCopyParamAttrs a = g_terminal->UsableCopyParamAttrs(0);
  // (TCustomScpExplorerForm::CopyParamDialog)
  const int noNewer = g_terminal->IsCapable[fcNewerOnlyUpload] ? 0 : cpaNoNewerOnly;
  return side == TransferSide::Upload ? a.Upload | noNewer : side == TransferSide::Download ? a.Download : a.General;
}
namespace {
// for saying it: without what is the same for every transfer here (UnixFileNames)
void FillShownCopyParam(TCopyParamType & cp, const TransferSettings & x)
{ FillCopyParam(cp, x); cp.InvalidCharsReplacement = TCopyParamType().InvalidCharsReplacement; }
}
std::string transferInfo(const TransferSettings & settings, const std::string & separator, int limits)
{ TCopyParamType cp; FillShownCopyParam(cp, settings); return ToU8(cp.GetInfoStr(FromU8(separator), limits)); }
bool transferUsable(const TransferSettings & settings, int limits)
{ TCopyParamType cp; FillShownCopyParam(cp, settings); return cp.AnyUsableCopyParam(limits); }

// TGUIConfiguration::DefaultLocalized
std::vector<TransferPreset> defaultTransferPresets()
{
  std::vector<TransferPreset> r(4);
  r[0].name = T("&Text"); r[0].settings.mode = 1;
  r[1].name = T("&Binary");
  r[2].name = T("&New and updated files only"); r[2].settings.newerOnly = true;
  r[3].name = T("Exclude &directories"); r[3].settings.fileMask = "| */";
  return r;
}
bool validatePresetName(const std::string & name, std::string * error)
{
  try { TCopyParamList::ValidateName(FromU8(name)); return true; }
  catch (Exception & E) { if (error) *error = ExceptionToU8(E); return false; }
}
int matchTransferRule(const std::vector<TransferPreset> & presets, const TransferRule & where)
{
  const TCopyParamRuleData here = RuleData(where);
  for (size_t i = 0; i < presets.size(); i++)
    if (presets[i].hasRule)
    {
      const TCopyParamRule rule(RuleData(presets[i].rule));
      // (a mask that cannot be read is refused when it is typed and when it is loaded)
      try { if (!rule.IsEmpty && rule.Matches(here)) return (int)i; } catch (...) {}
    }
  return -1;
}
std::string transferRuleInfo(const TransferRule & rule, const std::string & separator)
{ return ToU8(TCopyParamRule(RuleData(rule)).GetInfoStr(FromU8(separator))); }

std::string defaultTextMask()
{
  TCopyParamType cp; cp.Default();
  return ToU8(cp.AsciiFileMask.Masks);
}
bool splitFileMask(const std::string & mask, FileMaskParts & parts, std::string * error)
{
  try
  {
    TFileMasks m; m.Masks = FromU8(mask);
    auto get = [](TStrings * s) { std::vector<std::string> v; for (int i = 0; i < s->Count; i++) v.push_back(ToU8(s->Strings[i])); return v; };
    parts.includeFiles = get(m.IncludeFileMasksStr); parts.excludeFiles = get(m.ExcludeFileMasksStr);
    parts.includeDirectories = get(m.IncludeDirectoryMasksStr); parts.excludeDirectories = get(m.ExcludeDirectoryMasksStr);
    return true;
  }
  catch (Exception & E) { if (error) *error = ExceptionToU8(E); return false; }
}
bool composeFileMask(const FileMaskParts & parts, std::string & mask, std::string * error)
{
  try
  {
    auto put = [](const std::vector<std::string> & v) { std::unique_ptr<TStrings> s(new TStringList()); for (const std::string & x : v) s->Add(FromU8(x)); return s; };
    const auto a = put(parts.includeFiles), b = put(parts.excludeFiles), c = put(parts.includeDirectories), d = put(parts.excludeDirectories);
    const UnicodeString r = TFileMasks::ComposeMaskStr(a.get(), b.get(), c.get(), d.get());
    TFileMasks check; check.Masks = r;
    mask = ToU8(r);
    return true;
  }
  catch (Exception & E) { if (error) *error = ExceptionToU8(E); return false; }
}
void setTransferQuestions(const std::function<TransferAnswer(const TransferQuestion &)> & cb) { g_directGroup = TransferGroup(); g_deleteTried.clear(); g_transferQuestions = cb; }
void setConfirmations(bool overwrite, bool resume) { ENGINE_LOCK; EnsureEngineInited(); g_confirmOverwrite = overwrite; Configuration->ConfirmResume = resume; }
bool validateFileMask(const std::string & mask, std::string * error)
{
  try { TFileMasks m; m.Masks = FromU8(mask); return true; }
  catch (Exception & E) { if (error) *error = ExceptionToU8(E); return false; }
  catch (...) { if (error) *error = T("invalid mask"); return false; }
}

//--- master password ---
namespace {
bool IsHex(const std::string & s)
{
  if (s.empty() || (s.size() % 2) != 0) return false;
  for (char c : s) if (!((c >= '0' && c <= '9') || (c >= 'a' && c <= 'f') || (c >= 'A' && c <= 'F'))) return false;
  return true;
}
} // namespace

std::string protectSecret(const std::string & plainUtf8, const std::string & masterPassword)
{
  ENGINE_LOCK;
  EnsureEngineInited();
  RawByteString out;
  AES256EncyptWithMAC(RawByteString(plainUtf8.c_str(), static_cast<int>(plainUtf8.size())), FromU8(masterPassword), out);
  return ToU8(BytesToHex(out, false));
}

bool unprotectSecret(const std::string & hex, const std::string & masterPassword, std::string & plainUtf8)
{
  ENGINE_LOCK;
  EnsureEngineInited();
  if (!IsHex(hex)) return false;
  try
  {
    const RawByteString in = HexToBytes(FromU8(hex));
    if (in.Length() < 16) return false;        // shorter than salt + MAC: not something we wrote
    RawByteString out;
    if (!AES256DecryptWithMAC(in, FromU8(masterPassword), out)) return false;
    plainUtf8.assign(out.c_str(), static_cast<size_t>(out.Length()));
    return true;
  }
  catch (...) { return false; }
}

std::string masterVerifier(const std::string & masterPassword)
{
  ENGINE_LOCK;
  EnsureEngineInited();
  RawByteString v;
  AES256CreateVerifier(FromU8(masterPassword), v);
  return ToU8(BytesToHex(v, false));
}

bool masterVerify(const std::string & masterPassword, const std::string & verifierHex)
{
  ENGINE_LOCK;
  EnsureEngineInited();
  if (!IsHex(verifierHex)) return false;
  try
  {
    const RawByteString v = HexToBytes(FromU8(verifierHex));
    if (v.Length() < 20) return false;
    return AES256Verify(FromU8(masterPassword), v);
  }
  catch (...) { return false; }
}

bool matchFileMask(const std::string & mask, const std::vector<DirEntry> & entries, std::vector<bool> & matches, std::string * error)
{
  matches.assign(entries.size(), true);
  if (mask.empty()) return true;
  try
  {
    TFileMasks m; m.Masks = FromU8(mask);
    for (size_t i = 0; i < entries.size(); ++i)
    {
      const DirEntry & e = entries[i];
      if (e.isParent) continue;
      TFileMasks::TParams params;
      params.Size = e.size;
      params.Modification = TDateTime(static_cast<double>(e.mtimeSecs) / 86400.0);
      matches[i] = m.MatchesFileName(FromU8(e.name), e.isDir, &params);
    }
    return true;
  }
  catch (Exception & E) { if (error) *error = ExceptionToU8(E); matches.assign(entries.size(), true); return false; }
  catch (...) { if (error) *error = T("invalid mask"); matches.assign(entries.size(), true); return false; }
}

std::vector<int> firstMatchingMasks(const std::vector<std::string> & masks, const std::string & dir, const std::vector<DirEntry> & entries)
{
  std::vector<int> result(entries.size(), -1);
  // (made once: a panel is drawn often, the masks change seldom)
  static std::mutex mtx; static std::vector<std::string> source; static std::vector<std::unique_ptr<TFileMasks>> made;
  std::lock_guard<std::mutex> lk(mtx);
  if (masks != source)
  {
    made.clear(); source = masks;
    for (const std::string & m : masks)
    {
      std::unique_ptr<TFileMasks> x(new TFileMasks());
      try { x->Masks = FromU8(m); if (m.empty()) x.reset(); } catch (...) { x.reset(); }
      made.push_back(std::move(x));
    }
  }
  if (made.empty()) return result;
  const std::string base = (!dir.empty() && dir.back() == '/') ? dir : dir + "/";
  for (size_t i = 0; i < entries.size(); ++i)
  {
    const DirEntry & e = entries[i];
    if (e.isParent) continue;
    TFileMasks::TParams params;
    params.Size = e.isDir ? 0 : e.size;
    params.Modification = TDateTime(static_cast<double>(e.mtimeSecs) / 86400.0);
    const UnicodeString path = FromU8(base + e.name);
    for (size_t m = 0; m < made.size(); ++m)
    {
      // TCustomScpExplorerForm::DirViewGetItemColor. ("Implicit": a mask that only says what it is not for)
      bool implicit = false;
      if (made[m] && made[m]->Matches(path, false, e.isDir, &params, false, implicit) && !implicit) { result[i] = (int)m; break; }
    }
  }
  return result;
}

void setProgressSink(const std::function<bool(const TransferProgress &)> & cb) { g_progressCb = cb; }
void setQueryCallback(const std::function<int(const ServerQuery &)> & cb) { g_queryCb = cb; g_queryThread = std::this_thread::get_id(); }
void setGuiPump(const std::function<void()> & pump)
{
  g_pumpCb = pump;
  g_pumpThread = std::this_thread::get_id();
}
void questionAnswered() { g_lent = false; }
bool insideEngine() { return g_uiInside || g_lent.load(); }
long pumpCount() { return g_pumpCount; }
void cancelConnect() { if (g_connecting) g_cancelConnect = true; }
void setInformationCallback(const std::function<void(const std::string &)> & cb) { g_informationCb = cb; }

// (a session that somebody works with at this moment is a connected one)
static bool HeldByOther() { return std::this_thread::get_id() == g_pumpThread && !g_uiInside && !engineFree(); }
bool remoteConnected() { if (HeldByOther()) return !sessionDormant(); ENGINE_LOCK; return g_terminal && g_terminal->Active; }

bool sessionLost()
{
  if (HeldByOther()) return false;
  ENGINE_LOCK;
  return g_active >= 0 && g_active < (int)g_sess.size() && AS().params.valid && !AS().dormant && !(g_terminal && g_terminal->Active);
}

namespace { void RetireQueue(int session, std::unique_ptr<Sess> & old); }

ConnectResult reconnect()
{
  ENGINE_LOCK;
  ConnectResult r;
  const int slot = g_active;
  if (slot < 0 || slot >= (int)g_sess.size()) { r.error = T("There is no session to reconnect."); return r; }
  const ConnectOptions o = g_sess[slot]->params.o;   // includes a password typed at the prompt
  const size_t before = g_sess.size();
  LogLine("reconnect: session " + std::to_string(slot));
  const ConnParams pin = g_sess[slot]->params;
  g_reconnectPin = &pin;
  // the log of the session goes on: how the connection was lost is what one wants to read in it
  struct KeepLog
  {
    explicit KeepLog(bool keep) { if (keep && g_engineInited) Configuration->LogFileAppend = true; }
    ~KeepLog() { if (g_engineInited) Configuration->LogFileAppend = g_logging.append; }
  } keepLog(pin.valid);
  try { r = connect(o); } catch (...) { g_reconnectPin = nullptr; throw; }   // adds a session at the end and makes it active (and removes it again on failure)
  g_reconnectPin = nullptr;
  if (r.ok && g_sess.size() == before + 1)
  {
    std::unique_ptr<Sess> fresh = std::move(g_sess.back());
    g_sess.pop_back();
    fresh->id = g_sess[slot]->id;                // still the same tab
    RetireQueue(fresh->id, g_sess[slot]);        // transfers in its queue go on over their own connections
    try { g_sess[slot] = std::move(fresh); }     // the lost session's terminal is destroyed here
    catch (...) { LogLine("reconnect: the old session did not close cleanly"); }
  }
  g_active = slot;
  return r;
}

void setEndurance(const Endurance & e)
{
  ENGINE_LOCK;
  EnsureEngineInited();
  Configuration->SessionReopenAuto = std::max(0, e.reopenAuto);
  Configuration->SessionReopenAutoStall = std::max(0, e.reopenAutoStall);
  Configuration->SessionReopenTimeout = std::max(0, e.reopenTimeout);
}

void setNetworkOptions(const NetworkOptions & n)
{
  ENGINE_LOCK;
  EnsureEngineInited();
  const bool limited = n.portMin > 0 && n.portMax >= n.portMin && n.portMax <= 65535;
  Configuration->ExternalIpAddress = FromU8(n.externalIp);
  Configuration->LocalPortNumberMin = limited ? n.portMin : 0;
  Configuration->LocalPortNumberMax = limited ? n.portMax : 0;
  Configuration->TryFtpWhenSshFails = n.knockFtp;
}

std::vector<LostSession> idle()
{
  std::vector<LostSession> lost;
  if (g_uiInside) return lost;                      // inside an engine call: never
  std::unique_lock<std::recursive_mutex> lk(g_engineMutex, std::try_to_lock);
  if (!lk.owns_lock()) return lost;                 // a transfer holds the engine: it is not idle
  ReentryCheck _erc(__func__);
  for (size_t i = 0; i < g_sess.size(); i++)
  {
    Sess * s = g_sess[i].get();
    if (!s->term || !s->params.valid || s->lostReported || s->dormant) continue;
    std::string reason;
    if (s->term->Active)
    {
      try { s->term->Idle(); }
      catch (Exception & E) { reason = ExceptionToU8(E); }
      catch (...) { reason = T("unknown error"); }
    }
    if (!s->term->Active)
    {
      if (!g_stallReason.empty() && ((int)i == g_active)) { reason = g_stallReason; g_stallReason.clear(); }
      s->lostReported = true;
      s->lostReason = reason;
      LogLine("idle: session " + std::to_string(i) + " lost" + (reason.empty() ? std::string() : ": " + reason));
      LostSession l; l.index = (int)i; l.active = ((int)i == g_active); l.reason = reason;
      lost.push_back(l);
    }
  }
  return lost;
}

std::string sessionLostReason() { SESSIONS_LOCK; return AS().lostReason; }
void acknowledgeLost() { ENGINE_LOCK; if (g_active >= 0 && g_active < (int)g_sess.size()) g_sess[g_active]->lostReported = true; }

void debugDropConnection()
{
  ENGINE_LOCK;
  try { if (g_terminal && g_terminal->Active) g_terminal->Close(); } catch (...) {}
}
bool cachesEmpty() { ENGINE_LOCK; return !remoteConnected() || g_terminal->AreCachesEmpty; }
void setClipboard(const std::function<void(const std::string &)> & copy, const std::function<std::string()> & paste)
{
  FreeSCPCopyText = [copy](const UnicodeString & t) { copy(ToU8(t)); };
  FreeSCPPasteText = [paste](UnicodeString & t) { t = FromU8(paste()); return !t.IsEmpty(); };
}
void clearCaches() { ENGINE_LOCK; if (remoteConnected()) g_terminal->ClearCaches(); }
std::string remoteCurrentDir() { ENGINE_LOCK; return remoteConnected() ? ToU8(g_terminal->CurrentDirectory) : std::string(); }

bool remoteResolvesLinks() { ENGINE_LOCK; return !remoteConnected() || g_terminal->ResolvingSymlinks; }

namespace {
DirEntry EntryOf(TRemoteFile * F)
{
  DirEntry e;
  e.name = ToU8(F->FileName);
  e.isDir = F->IsDirectory;
  e.isParent = (F->FileName == UnicodeString(L".."));
  e.size = F->Size;
  e.modified = e.isParent ? std::string() : ToU8(F->ModificationStr);
  if (e.isParent) return e;
  if (F->ModificationFmt != mfNone)
  {
    e.mtimeSecs = SecondsOf(F->Modification);
    e.mtimeHasSeconds = (F->ModificationFmt == mfFull);
  }
  e.rights = ToU8(F->RightsStr);   // e.g. "rwxr-xr-x"
  UnicodeString owner = F->Owner.DisplayText;
  UnicodeString group = F->Group.DisplayText;
  e.owner = ToU8(group.IsEmpty() ? owner : (owner + UnicodeString(L"/") + group));
  e.ownerName = ToU8(owner); e.groupName = ToU8(group);
  e.isLink = F->IsSymLink;
  if (e.isLink) e.linkTarget = ToU8(F->LinkTo);
  e.encrypted = F->IsEncrypted;
  e.undecryptable = !e.encrypted && F->Terminal != nullptr && F->Terminal->IsEncryptingFiles() && TEncryption::IsEncryptedFileName(F->FileName);
  e.inaccessible = e.isDir && F->IsInaccesibleDirectory;
  return e;
}
}

std::vector<DirEntry> listRemoteDir(const std::string & utf8Path, std::string * error, bool mayUseCache)
{
  ENGINE_LOCK;
  std::vector<DirEntry> result;
  if (error) error->clear();
  if (!remoteConnected()) { if (error) *error = T("not connected"); return result; }
  g_lastTransferError.clear();
  try
  {
    TSessionData * data = g_terminal->SessionData;
    const bool caches = data->CacheDirectories || data->CacheDirectoryChanges;
    if (caches && AS().uploadsSeen != g_parallelUploads) { AS().uploadsSeen = g_parallelUploads; g_terminal->ClearCaches(); }
    if (!utf8Path.empty() && (FromU8(utf8Path) != g_terminal->CurrentDirectory))
    {
      g_terminal->ChangeDirectory(FromU8(utf8Path));
      g_terminal->ReadCurrentDirectory();
    }
    if (caches && !mayUseCache) g_terminal->ReloadDirectory(); else g_terminal->ReadDirectory(false);
    TRemoteFileList * Files = g_terminal->Files;
    if (Files != nullptr)
      for (int i = 0; i < Files->Count; i++)
      {
        if (Files->Files[i]->FileName != UnicodeString(L".")) result.push_back(EntryOf(Files->Files[i]));
      }
  }
  // An unreadable directory used to come back as a silently empty listing.
  catch (Exception & E) { if (error) *error = g_lastTransferError.empty() ? ExceptionToU8(E) : g_lastTransferError; }
  catch (...) { if (error) *error = g_lastTransferError.empty() ? T("unknown error") : g_lastTransferError; }
  if (error && error->empty() && !g_lastTransferError.empty()) *error = g_lastTransferError;

  std::sort(result.begin(), result.end(),
            [](const DirEntry & a, const DirEntry & b) {
              if (a.isParent != b.isParent) return a.isParent > b.isParent;  // ".." first
              if (a.isDir != b.isDir) return a.isDir > b.isDir;              // dirs next
              return a.name < b.name;
            });
  return result;
}

namespace {
// Find an entry by name in the current remote listing (the panel the user is browsing).
TRemoteFile * FindInListing(const UnicodeString & name)
{
  TRemoteFileList * Files = g_terminal ? g_terminal->Files : nullptr;
  if (Files != nullptr)
    for (int i = 0; i < Files->Count; i++)
      if (Files->Files[i]->FileName == name) return Files->Files[i];
  return nullptr;
}
} // namespace

//=== parallel-connection pool (experimental; for queue parallelism) ========
namespace {
struct ParConn
{
  std::unique_ptr<TSessionData> data;
  std::unique_ptr<TTerminal> term;
  std::recursive_mutex mtx;            // serializes THIS connection only (parallelism across conns)
  std::function<bool(const engine::TransferProgress &)> sink;
  std::vector<std::string> tempKeys;
  ~ParConn() { RemoveTempKeys(tempKeys); }
};
std::vector<std::unique_ptr<ParConn>> g_pool;
std::mutex g_poolMtx;
}

// FTP's single-connection state machine doesn't run reliably in parallel instances; gate it out.
// A login that needed one-time codes cannot be repeated without asking the user again; stay serial.
bool parallelSupported() { return g_lastParams.valid && g_lastParams.o.protocol != engine::Protocol::Ftp && !g_lastParams.interactive; }

int openParallelConnection(std::string * error)
{
  std::lock_guard<std::mutex> pk(g_poolMtx);
  if (!g_lastParams.valid) { if (error) *error = T("no primary connection"); return 0; }
  try
  {
    EnsureEngineInited();
    auto c = std::make_unique<ParConn>();
    c->data.reset(new TSessionData(L""));
    const engine::ConnectOptions po = g_lastParams.o;   // includes a password typed at the login prompt
    ConfigureSessionData(c->data.get(), po, c->tempKeys);
    NoCaches(c->data.get());
    PinVerifiedKeys(c->data.get(), g_lastParams);   // the server the user verified, no other
    ParConn * cp = c.get();
    c->term.reset(new TTerminal(c->data.get(), Configuration));
    c->term->ActionLog->Enabled = false;      // as the engine's own secondary sessions (one XML document in a file)
    c->term->OnPromptUser = [params = g_lastParams, asked = std::make_shared<int>(0)](TTerminal * asking, TPromptKind Kind, UnicodeString, UnicodeString, TStrings * Prompts, TStrings * Results, bool & Result, void *)
      { DoNotRemember(Prompts); Result = ++*asked <= 3 && StoredAnswer(Kind, IsTunnelPrompt(asking), params, Results); };
    c->term->OnQueryUser = [](TObject *, const UnicodeString & Query, TStrings *, unsigned int Answers, const TQueryParams * Params, unsigned int & Answer, TQueryType Type, void *)
      { if ((Params != nullptr) && ((Params->Timeout > 0) || (Params->TimerEvent != nullptr))) Answer = AskServerQuery(Query, nullptr, Answers, Params, Type, false);
        else if (Type == qtError) { if (WantsToDelete(Params)) { g_lastTransferError = ProtectedError(); Answer = (Answers & qaSkip) ? qaSkip : qaAbort; }
          else if ((Answers & qaYes) && RecoverWithYes(ToU8(Query))) Answer = qaYes; else { g_lastTransferError = ToU8(Query); Answer = (Answers & qaSkip) ? qaSkip : ((Answers & qaAbort) ? qaAbort : Answers); } }
        else if (IsIdentityQuery(Params)) { g_lastTransferError = T("The server's identity could not be verified."); Answer = AskServerQuery(Query, nullptr, Answers, Params, Type, false); }
        else Answer = (Answers & qaYes) ? qaYes : ((Answers & qaOK) ? qaOK : Answers); };
    c->term->OnProgress = [cp](TFileOperationProgressType & P)
      { if (cp->sink) { engine::TransferProgress tp; tp.file = ToU8(P.FileName); tp.transferred = P.TransferredSize; tp.total = P.TransferSize; tp.cps = (std::int64_t)P.CPS(); if (cp->sink(tp)) P.SetCancel(csCancel); } };
    c->term->OnShowExtendedException = [](TTerminal *, Exception * E, void *)
      { if (E != nullptr && !IsLoggingFailure(*E)) { g_lastTransferError = ExceptionToU8(*E); LogLine("  engine error (parallel): " + g_lastTransferError); } };
    c->term->Open();
    g_pool.push_back(std::move(c));
    return (int)g_pool.size();   // handle = 1-based index
  }
  catch (Exception & E) { if (error) *error = ExceptionToU8(E); return 0; }
  catch (...) { if (error) *error = T("unknown error"); return 0; }
}

static ParConn * poolGet(int handle)
{ return (handle >= 1 && handle <= (int)g_pool.size()) ? g_pool[handle - 1].get() : nullptr; }

bool encryptingFiles() { ENGINE_LOCK; return remoteConnected() && g_terminal->IsEncryptingFiles(); }

void setProgressSinkVia(int handle, const std::function<bool(const engine::TransferProgress &)> & cb)
{ ParConn * c = poolGet(handle); if (c) c->sink = cb; }

bool uploadVia(int handle, const std::string & localPathUtf8, const std::string & remoteDirUtf8, std::string * error)
{
  ParConn * c = poolGet(handle);
  if (!c || !c->term || !c->term->Active) { if (error) *error = T("parallel connection invalid"); return false; }
  std::lock_guard<std::recursive_mutex> lk(c->mtx);
  struct Wrote { ~Wrote() { ++g_parallelUploads; } } wrote;       // also when it failed half-way
  try
  {
    std::unique_ptr<TStrings> files(new TStringList());
    files->Add(FromU8(localPathUtf8));
    TCopyParamType cp; FillCopyParam(cp);
    g_lastTransferError.clear();
    TNames names(c->term.get(), { UploadedAs(FromU8(remoteDirUtf8), localPathUtf8, cp) }, true);
    bool res = c->term->CopyToRemote(files.get(), UnixIncludeTrailingBackslash(FromU8(remoteDirUtf8)), &cp, cpNoConfirmation, nullptr);
    if (!g_lastTransferError.empty()) { if (error) *error = g_lastTransferError; return false; }
    return res;
  }
  catch (Exception & E) { if (error) *error = g_lastTransferError.empty() ? ExceptionToU8(E) : g_lastTransferError; return false; }
  catch (...) { if (error) *error = T("unknown error"); return false; }
}

bool downloadVia(int handle, const std::string & remotePathUtf8, const std::string & localDirUtf8, std::string * error)
{
  ParConn * c = poolGet(handle);
  if (!c || !c->term || !c->term->Active) { if (error) *error = T("parallel connection invalid"); return false; }
  std::lock_guard<std::recursive_mutex> lk(c->mtx);
  try
  {
    UnicodeString remote = FromU8(remotePathUtf8);
    UnicodeString dir = UnixExtractFilePath(remote);
    TNames names(c->term.get(), { remote }, false);
    c->term->ChangeDirectory(dir);
    c->term->ReadCurrentDirectory();
    c->term->ReadDirectory(false);
    TRemoteFile * rf = nullptr;
    UnicodeString fn = UnixExtractFileName(remote);
    for (int i = 0; i < c->term->Files->Count; i++)
      if (c->term->Files->Files[i]->FileName == fn) rf = c->term->Files->Files[i];
    if (!rf) { if (error) *error = T("file not found on parallel connection"); return false; }
    std::unique_ptr<TStrings> files(new TStringList());
    // A directory's FullFileName ends in '/'; the transfer code derives the local name with
    // UnixExtractFileName(), which is then empty - the folder's contents landed directly in the target.
    files->AddObject(UnixExcludeTrailingBackslash(rf->FullFileName), rf);
    TCopyParamType cp; FillCopyParam(cp);
    g_lastTransferError.clear();
    bool res = c->term->CopyToLocal(files.get(), IncludeTrailingBackslash(FromU8(localDirUtf8)), &cp, cpNoConfirmation, nullptr);
    if (!g_lastTransferError.empty()) { if (error) *error = g_lastTransferError; return false; }
    return res;
  }
  catch (Exception & E) { if (error) *error = g_lastTransferError.empty() ? ExceptionToU8(E) : g_lastTransferError; return false; }
  catch (...) { if (error) *error = T("unknown error"); return false; }
}

void closeParallelConnections()
{
  std::lock_guard<std::mutex> pk(g_poolMtx);
  for (auto & c : g_pool) { try { if (c->term && c->term->Active) c->term->Close(); } catch (...) {} }
  g_pool.clear();
}

namespace { bool CloseQueues(int timeoutMs); }
bool shutdown(int timeoutMs)
{
  if (!CloseQueues(timeoutMs)) { LogLine("shutdown: a transfer does not stop, leaving without teardown"); return false; }
  // The transfer worker holds g_engineMutex while a file is in flight: wait a bounded time.
  bool locked = false;
  for (int waited = 0; !(locked = g_engineMutex.try_lock()) && waited < timeoutMs; waited += 50)
    std::this_thread::sleep_for(std::chrono::milliseconds(50));
  if (!locked) { LogLine("shutdown: engine busy, leaving without teardown"); return false; }
  closeParallelConnections();
  while (!g_sess.empty())
  {
    Sess * s = g_sess.back().get();
    if (s->term) { try { if (s->term->Active) s->term->Close(); } catch (...) {} }
    try { g_sess.pop_back(); } catch (...) {}
  }
  g_active = -1;
  synchronizeRelease(); g_localTerminal.reset(); g_localData.reset();
  g_engineMutex.unlock();
  rclone::Daemon::shutdown();
  LogLine("shutdown: sessions closed");
  return true;
}

namespace {
// Notes what the engine reports as not transferred without calling it an error: TTerminal leaves it out and says
// Success = false, for which WinSCP keeps the file selected.
struct WatchSkipped
{
  TTerminal * term; TFileOperationFinished was;
  WatchSkipped(TTerminal * t, std::atomic<bool> * skipped, std::atomic<bool> * appending) : term(t), was(t->OnFinished)
  {
    t->OnFinished = [skipped, appending, before = was](TFileOperation Operation, TOperationSide Side, bool Temp, const UnicodeString & FileName,
                                            bool Success, bool NotCancelled, TOnceDoneOperation & Once)
    {
      if ((Operation == foCopy || Operation == foMove) && !Success) *skipped = true;
      if (appending != nullptr) *appending = false;
      if (before) before(Operation, Side, Temp, FileName, Success, NotCancelled, Once);
    };
  }
  ~WatchSkipped() { term->OnFinished = was; }
};
bool StillThere(const std::string & path) { std::error_code ec; return std::filesystem::symlink_status(path, ec).type() != std::filesystem::file_type::not_found; }
bool IsLocalFolder(const std::string & path) { std::error_code ec; return std::filesystem::is_directory(path, ec); }

// The names of the files an item comes to, for the file list
struct FileLog
{
  std::mutex mtx; std::vector<std::string> names; UnicodeString last;
  void add(const UnicodeString & file)
  {
    if (file.IsEmpty() || file == last) return;         // (called some times a second for the same one)
    last = file;
    const std::string name = ToU8(file);
    if (name.back() == '/') return;                     // a directory
    std::lock_guard<std::mutex> lk(mtx);
    // so was the one before, if this one is in it
    if (!names.empty() && name.compare(0, names.back().size() + 1, names.back() + "/") == 0) names.pop_back();
    if (names.size() < 100000) names.push_back(name);
  }
};

// A queue item that says so, too
template<class T> struct WatchedItem : T
{
  using T::T;
  std::shared_ptr<std::atomic<bool>> skipped = std::make_shared<std::atomic<bool>>(false);
  std::shared_ptr<std::atomic<bool>> appending = std::make_shared<std::atomic<bool>>(false), appendBroken = std::make_shared<std::atomic<bool>>(false);   // see Appends
  std::string movedFrom;                 // a move of this local file or directory
  UnicodeString remotePath; bool changesNames = false;
  std::shared_ptr<FileLog> files = std::make_shared<FileLog>();
protected:
  void __fastcall DoTransferExecute(TTerminal * Terminal, TParallelOperation *) override
  {
    WatchSkipped watch(Terminal, skipped.get(), appending.get());
    TNames names(Terminal, { remotePath }, changesNames);
    // The connection has to be opened again while a file is being appended: not to be done (RefreshQueue ends the item)
    struct Information
    {
      TTerminal * term; TInformationEvent was;
      ~Information() { term->OnInformation = was; }
    } information{ Terminal, Terminal->OnInformation };
    Terminal->OnInformation = [appending = appending, broken = appendBroken, was = information.was](TTerminal * t, const UnicodeString & Str, int Phase, const UnicodeString & Additional)
    {
      if (*appending && !t->Active) { *broken = true; throw Exception(FromU8(AppendBroken())); }
      if (was) was(t, Str, Phase, Additional);
    };
    struct Progress { TTerminal * term; TFileOperationProgressEvent was; ~Progress() { term->OnProgress = was; } } progress{ Terminal, Terminal->OnProgress };
    Terminal->OnProgress = [files = files, was = progress.was](TFileOperationProgressType & P)
    {
      if (P.Operation == foCopy || P.Operation == foMove) files->add(P.FullFileName);
      if (was) was(P);
    };
    // Not as a parallel operation (which is one item over several connections; ours never are): for a copy the engine
    // then drops what is left out from its list without a word, and the item looked as if it had been transferred.
    T::DoTransferExecute(Terminal, nullptr);
    if (!movedFrom.empty() && StillThere(movedFrom)) *skipped = true;
  }
};

// The rest of a deletion, in the background
struct DeleteItem : TRemoteDeleteQueueItem
{
  using TRemoteDeleteQueueItem::TRemoteDeleteQueueItem;
  std::vector<UnicodeString> paths;
  std::shared_ptr<FileLog> files = std::make_shared<FileLog>();
protected:
  void __fastcall DoExecute(TTerminal * Terminal) override
  {
    TNames names(Terminal, paths, true);
    struct Progress { TTerminal * term; TFileOperationProgressEvent was; ~Progress() { term->OnProgress = was; } } progress{ Terminal, Terminal->OnProgress };
    Terminal->OnProgress = [files = files, was = progress.was](TFileOperationProgressType & P) { files->add(P.FullFileName); if (was) was(P); };
    TRemoteDeleteQueueItem::DoExecute(Terminal);
  }
};

// settings: only whether the file is text is taken from them (an external editor's "Force text transfer mode")
void FillPlainCopyParam(TCopyParamType & cp, const TransferSettings * settings = nullptr)
{
  cp.Default();
  if (settings != nullptr && settings->mode == 1) cp.TransferMode = tmAscii;
  UnixFileNames(cp);
  cp.ResumeSupport = rsOff;      // a temporary copy needs no .filepart
  cp.EncryptNewFiles = SettingsInUse(nullptr).encryptNewFiles;
}
}

bool uploadToRemote(const std::string & localPathUtf8, const std::string & remoteDirUtf8,
                    std::string * error, bool plain, const TransferSettings * settings, bool move, LeftOut * left)
{
  LogLine("uploadToRemote('" + localPathUtf8 + "' -> '" + remoteDirUtf8 + "') ...");
  ENGINE_LOCK;
  if (!remoteConnected()) { if (error) *error = T("not connected"); LogLine("  upload: not connected"); return false; }
  g_lastTransferError.clear();
  try
  {
    std::unique_ptr<TStrings> files(new TStringList());
    files->Add(FromU8(localPathUtf8));
    TCopyParamType cp; if (plain) FillPlainCopyParam(cp, settings); else FillCopyParam(cp, SettingsInUse(settings));
    UnicodeString target = UnixIncludeTrailingBackslash(FromU8(remoteDirUtf8));
    LogLine("  upload: CopyToRemote ...");
    g_directFolder = IsLocalFolder(localPathUtf8);
    struct Direct { ~Direct() { g_directSource.clear(); } } direct; g_directSource = localPathUtf8; g_directTarget = remoteDirUtf8;
    std::atomic<bool> skipped{ false };
    bool res;
    TNames names(g_terminal.get(), { UploadedAs(target, localPathUtf8, cp) }, true);
    { WatchSkipped watch(g_terminal.get(), &skipped, &g_directAppending); g_directAppending = g_directKept = g_directLeft = false;
      res = g_terminal->CopyToRemote(files.get(), target, &cp, FLAGMASK(plain || !g_transferQuestions, cpNoConfirmation) | FLAGMASK(move, cpDelete), nullptr); }
    if (left != nullptr) { left->folder = IsLocalFolder(localPathUtf8); left->any = skipped || g_directLeft || (move && StillThere(localPathUtf8)); left->kept = g_directKept; }
    LogLine("  upload: CopyToRemote returned res=" + std::string(res ? "1" : "0"));
    if (!g_lastTransferError.empty()) { if (error) *error = g_lastTransferError; LogLine("  upload: failed: " + g_lastTransferError); return false; }  // skipped-on-error
    LogLine("  upload: OK");
    return res;
  }
  catch (Exception & E) { std::string m = g_lastTransferError.empty() ? ExceptionToU8(E) : g_lastTransferError; if (error) *error = m; LogLine("  upload: EXCEPTION: " + m); return false; }
  catch (...) { if (error) *error = T("unknown error"); LogLine("  upload: unknown exception"); return false; }
}

bool downloadFromRemote(const std::string & remotePathUtf8, const std::string & localDirUtf8,
                        std::string * error, bool plain, const TransferSettings * settings, bool move, LeftOut * left)
{
  LogLine("downloadFromRemote('" + remotePathUtf8 + "' -> '" + localDirUtf8 + "') ...");
  ENGINE_LOCK;
  if (!remoteConnected()) { if (error) *error = T("not connected"); LogLine("  download: not connected"); return false; }
  try
  {
    // CopyToLocal requires each entry's Object to be the TRemoteFile* (ProcessFiles reads
    // FileList->Objects[Index]); a bare string list yields a NULL File and crashes. Find the
    // file in the current listing (the panel the user is browsing) and attach it.
    TRemoteFile * rf = FindInListing(UnixExtractFileName(FromU8(remotePathUtf8)));
    if (rf == nullptr) { if (error) *error = T("file not in current listing"); LogLine("  download: not in listing"); return false; }

    std::unique_ptr<TStrings> files(new TStringList());
    // A directory's FullFileName ends in '/'; the transfer code derives the local name with
    // UnixExtractFileName(), which is then empty - the folder's contents landed directly in the target.
    files->AddObject(UnixExcludeTrailingBackslash(rf->FullFileName), rf);
    TCopyParamType cp; if (plain) FillPlainCopyParam(cp, settings); else FillDownloadCopyParam(cp, SettingsInUse(settings), g_terminal.get());
    UnicodeString target = IncludeTrailingBackslash(FromU8(localDirUtf8));
    g_lastTransferError.clear();
    LogLine("  download: CopyToLocal ...");
    g_directFolder = rf->IsDirectory;
    std::atomic<bool> skipped{ false };
    if (left != nullptr) left->folder = rf->IsDirectory;       // (rf is gone once a move has deleted it)
    bool res;
    TNames names(g_terminal.get(), { rf->FullFileName }, move);
    { WatchSkipped watch(g_terminal.get(), &skipped, &g_directAppending); g_directAppending = g_directKept = g_directLeft = false;
      res = g_terminal->CopyToLocal(files.get(), target, &cp, FLAGMASK(plain || !g_transferQuestions, cpNoConfirmation) | FLAGMASK(move, cpDelete), nullptr); }
    if (left != nullptr) { left->any = skipped || g_directLeft; left->kept = g_directKept; }
    LogLine("  download: CopyToLocal returned res=" + std::string(res ? "1" : "0"));
    if (!g_lastTransferError.empty()) { if (error) *error = g_lastTransferError; LogLine("  download: failed: " + g_lastTransferError); return false; }
    LogLine("  download: OK");
    return res;
  }
  catch (Exception & E) { std::string m = g_lastTransferError.empty() ? ExceptionToU8(E) : g_lastTransferError; if (error) *error = m; LogLine("  download: EXCEPTION: " + m); return false; }
  catch (...) { if (error) *error = T("unknown error"); LogLine("  download: unknown exception"); return false; }
}

bool remoteMakeDir(const std::string & nameUtf8, std::string * error, const std::string & octal)
{
  ENGINE_LOCK;
  if (!remoteConnected()) { if (error) *error = T("not connected"); return false; }
  try
  {
    UnicodeString dir = UnixIncludeTrailingBackslash(g_terminal->CurrentDirectory) + FromU8(nameUtf8);
    TRemoteProperties props;   // CreateDirectory asserts non-null; empty Valid = no extra props
    if (g_terminal->IsEncryptingFiles()) { props.Valid = TValidProperties() << vpEncrypt; props.Encrypt = SettingsInUse(nullptr).encryptNewFiles; }
    if (!octal.empty()) { props.Valid = props.Valid << vpRights; props.Rights.Octal = FromU8(octal); }
    TNames names(g_terminal.get(), { dir }, true);
    g_lastTransferError.clear();
    g_terminal->CreateDirectory(dir, &props);
    if (!g_lastTransferError.empty()) { if (error) *error = g_lastTransferError; return false; }
    return true;
  }
  // Prefer the message the error-query captured (e.g. "Permission denied") over a bare EAbort.
  catch (Exception & E) { if (error) *error = g_lastTransferError.empty() ? ExceptionToU8(E) : g_lastTransferError; return false; }
  catch (...) { if (error) *error = g_lastTransferError.empty() ? T("unknown error") : g_lastTransferError; return false; }
}

std::vector<std::string> s3Profiles()
{
  ENGINE_LOCK;
  std::vector<std::string> r;
  try
  {
    EnsureEngineInited();
    std::unique_ptr<TStrings> l(GetS3Profiles());
    for (int i = 0; i < l->Count; i++) r.push_back(ToU8(l->Strings[i]));
  }
  catch (Exception & E) { LogLine("s3Profiles: " + ExceptionToU8(E)); }
  catch (...) {}
  return r;
}

std::string s3EnvAccessKey(const std::string & profile)
{
  ENGINE_LOCK;
  try { EnsureEngineInited(); return ToU8(S3EnvUserName(FromU8(profile), nullptr, true)); }
  catch (...) { return std::string(); }
}

std::string s3EnvRoleArn(const std::string & profile)
{
  ENGINE_LOCK;
  try { EnsureEngineInited(); return ToU8(S3EnvRoleArn(FromU8(profile), nullptr, true)); }
  catch (...) { return std::string(); }
}

bool isAmazonS3(const std::string & host) { return IsDomainOrSubdomain(FromU8(host).Trim(), S3HostName); }

const char * const kFtpProxyTypes[kFtpProxyCount] = {
  "SITE %host", "USER %proxyuser, USER %user@%host", "OPEN %host", "USER %proxyuser, USER %user", "USER %user@%host",
  "USER %proxyuser@%host", "USER %user@%host %proxyuser", "USER %user@%proxyuser@%host" };

std::string fullAlgorithmList(bool kex, const std::string & list)
{
  ENGINE_LOCK;
  EnsureEngineInited();
  std::unique_ptr<TSessionData> d(new TSessionData(L""));
  if (!list.empty()) { if (kex) d->KexList = FromU8(list); else d->CipherList = FromU8(list); }
  return ToU8(kex ? d->KexList : d->CipherList);
}

bool gssapiAvailable() { return uxgss_available(); }
bool gssapiTicket() { return uxgss_have_ticket(); }

std::string localProxyCommand(const ConnectOptions & o, bool hidePassword)
{
  // as PuTTY's format_connection_setup_command
  const struct { const char * name; std::string value; } patterns[] = {
    { "host", o.tunnel ? o.tunnelHost : o.host }, { "port", std::to_string(o.tunnel ? o.tunnelPort : o.port) }, { "user", o.proxyUser },
    { "pass", hidePassword ? "***" : o.proxyPassword }, { "proxyhost", o.proxyHost }, { "proxyport", std::to_string(o.proxyPort) } };
  const std::string & c = o.proxyLocalCommand;
  std::string r;
  for (size_t i = 0; i < c.size(); )
  {
    if (c[i] == '%' && i + 1 < c.size())
    {
      if (c[i + 1] == '%') { r += '%'; i += 2; continue; }
      bool found = false;
      for (const auto & p : patterns)
        if (strncasecmp(c.c_str() + i + 1, p.name, strlen(p.name)) == 0) { r += p.value; i += 1 + strlen(p.name); found = true; break; }
      if (found) continue;
    }
    else if (c[i] == '\\' && i + 1 < c.size() && strchr("\\%rnt", c[i + 1]) != nullptr)
    { const char e = c[i + 1]; r += (e == 'r') ? '\r' : (e == 'n') ? '\n' : (e == 't') ? '\t' : e; i += 2; continue; }
    else if (c[i] == '\\' && i + 3 < c.size() && (c[i + 1] == 'x' || c[i + 1] == 'X') && isxdigit((unsigned char)c[i + 2]) && isxdigit((unsigned char)c[i + 3]))
    { r += (char)strtol(c.substr(i + 2, 2).c_str(), nullptr, 16); i += 4; continue; }
    r += c[i++];
  }
  return r;
}

std::vector<std::string> siteCommands(const ConnectOptions & o)
{
  const ConnectOptions defaults;
  std::vector<std::string> r;
  // no commands, but as good as some: the server can log in elsewhere in the user's name
  const bool ssh = o.protocol == Protocol::Sftp || o.protocol == Protocol::Scp;
  if (o.agentForward && o.useAgent && (ssh || o.tunnel)) r.push_back(T("The server may use the keys of your SSH agent (agent forwarding)"));
  if (o.gssapiDelegate && o.gssapiAuth && (ssh || o.tunnel)) r.push_back(T("The server gets your Kerberos ticket (credential delegation)"));
  if (o.davRedirects && o.protocol == Protocol::WebDav) r.push_back(T("The server may redirect the session to other hosts, which get your user name and password"));
  if (o.proxyMethod == 5 && !o.proxyLocalCommand.empty()) r.push_back(T("On this computer (local proxy command): %1", Visible(localProxyCommand(o, true))));
  if (o.proxyMethod == 4 && o.proxyTelnetCommand != defaults.proxyTelnetCommand) r.push_back(T("Sent to the proxy (Telnet command): %1", Visible(o.proxyTelnetCommand)));
  if (!o.sftpServer.empty()) r.push_back(T("On the server (SFTP server): %1", Visible(o.sftpServer)));
  if (!o.shell.empty()) r.push_back(T("On the server (shell): %1", Visible(o.shell)));
  if (!o.returnVar.empty() && o.returnVar != "?" && o.returnVar != "status") r.push_back(T("On the server (return code variable): %1", Visible(o.returnVar)));
  if (o.listingCommand != defaults.listingCommand && o.listingCommand != "ls -gla") r.push_back(T("On the server (listing command): %1", Visible(o.listingCommand)));
  std::string line;
  for (char ch : o.ftpPostLogin + "\n")
    if (ch != '\n' && ch != '\r') line += ch;
    else if (!line.empty()) { r.push_back(T("On the server (post login command): %1", Visible(line))); line.clear(); }
  return r;
}

bool setSiteOption(SiteOptions & o, const std::string & key, const std::string & value)
{
  struct Setter
  {
    const std::string & key, & value; bool & found;
    void operator()(const char * k, bool & v) const { if (key == k) { v = (value != "0"); found = true; } }
    void operator()(const char * k, std::string & v) const { if (key == k) { v = value; found = true; } }
    void operator()(const char * k, int & v, int min, int max) const { if (key == k) { v = std::max(min, std::min(max, atoi(value.c_str()))); found = true; } }
  };
  if (key == "ftpAccount") { o.ftpAccount = value; return true; }         // (kept as the passwords are, so not in the list)
  bool found = false;
  eachSiteOption(o, Setter{ key, value, found });
  return found;
}

const char * const kDefaultRecyclePath = "/tmp";   // WinSCP: SiteAdvanced.cpp, DefaultRecycleBinPath

bool deleteRecycles(bool alternative)
{
  ENGINE_LOCK;
  if (!remoteConnected()) return false;
  TSessionData * d = g_terminal->SessionData;
  return (d->DeleteToRecycleBin != alternative) && !d->RecycleBinPath.IsEmpty() &&
         !UnixSamePath(g_terminal->CurrentDirectory, d->RecycleBinPath);     // what is in it already is deleted
}

bool remoteDelete(const std::string & nameUtf8, std::string * error, bool alternative)
{
  LogLine("remoteDelete('" + nameUtf8 + "') ...");
  ENGINE_LOCK;
  if (!remoteConnected()) { if (error) *error = T("not connected"); LogLine("  delete: not connected"); return false; }
  try
  {
    TRemoteFile * rf = FindInListing(FromU8(nameUtf8));
    if (rf == nullptr) { if (error) *error = T("file not in current listing"); LogLine("  delete: not in listing"); return false; }
    LogLine("  delete: found '" + ToU8(rf->FullFileName) + "' isDir=" + (rf->IsDirectory ? "1" : "0") + " -> DeleteFile");
    g_lastTransferError.clear();
    // A directory's FullFileName ends in "/" (LEARNINGS 19h). S3 appends its own "/" to a directory
    // key, so "dir//" was sent and no directory could be deleted there.
    int params = alternative ? dfAlternative : 0;
    g_userDeclined = false;
    TNames names(g_terminal.get(), { rf->FullFileName, g_terminal->SessionData->RecycleBinPath }, true);
    g_terminal->DeleteFile(UnixExcludeTrailingBackslash(rf->FullFileName), rf, &params);
    LogLine("  delete: DeleteFile returned");
    if (!g_lastTransferError.empty()) { if (error) *error = g_lastTransferError; LogLine("  delete: failed: " + g_lastTransferError); return false; }
    if (g_userDeclined) { if (error) *error = T("Not deleted."); return false; }
    LogLine("  delete: OK");
    return true;
  }
  catch (Exception & E) { if (error) *error = ExceptionToU8(E); return false; }
  catch (...) { if (error) *error = T("unknown error"); return false; }
}

bool userDeclined() { return g_userDeclined; }
void setLocalDeleter(const std::function<bool(const std::string &, std::string *)> & cb) { g_localDeleter = cb; }

bool remoteRename(const std::string & oldNameUtf8, const std::string & newNameUtf8, std::string * error)
{
  ENGINE_LOCK;
  if (!remoteConnected()) { if (error) *error = T("not connected"); return false; }
  try
  {
    TRemoteFile * rf = FindInListing(FromU8(oldNameUtf8));
    if (rf == nullptr) { if (error) *error = T("file not in current listing"); return false; }
    if (rf->IsDirectory && AS().params.o.protocol == engine::Protocol::S3)     // the engine only says "Error renaming file"
    { if (error) *error = T("Moving or renaming a folder is not supported on S3 (the files in it can be moved)."); return false; }
    g_lastTransferError.clear();
    g_userDeclined = false;
    TNames names(g_terminal.get(), { rf->FullFileName, UnixIncludeTrailingBackslash(g_terminal->CurrentDirectory) + FromU8(newNameUtf8) }, true);
    g_terminal->RenameFile(rf, FromU8(newNameUtf8));
    if (!g_lastTransferError.empty()) { if (error) *error = g_lastTransferError; return false; }
    if (g_userDeclined) { if (error) *error = T("Not renamed: \"%1\" already exists and was kept.", newNameUtf8); return false; }
    return true;
  }
  catch (Exception & E) { if (error) *error = ExceptionToU8(E); return false; }
  catch (...) { if (error) *error = T("unknown error"); return false; }
}

std::string remoteFileOctal(const std::string & nameUtf8)
{
  ENGINE_LOCK;
  if (!remoteConnected()) return std::string();
  TRemoteFile * rf = FindInListing(FromU8(nameUtf8));
  if ((rf == nullptr) || (rf->Rights == nullptr)) return std::string();
  return ToU8(rf->Rights->Octal);
}

bool remoteChmod(const std::string & nameUtf8, const std::string & octalUtf8, bool recursive, std::string * error)
{
  ENGINE_LOCK;
  if (!remoteConnected()) { if (error) *error = T("not connected"); return false; }
  try
  {
    TRemoteFile * rf = FindInListing(FromU8(nameUtf8));
    if (rf == nullptr) { if (error) *error = T("file not in current listing"); return false; }
    TRemoteProperties props;
    props.Valid = TValidProperties() << vpRights;
    props.Rights.Octal = FromU8(octalUtf8);
    props.Recursive = recursive;   // apply to a directory's contents too
    g_lastTransferError.clear();
    TNames names(g_terminal.get(), { rf->FullFileName }, false);
    g_terminal->ChangeFileProperties(UnixExcludeTrailingBackslash(rf->FullFileName), rf, &props);
    if (!g_lastTransferError.empty()) { if (error) *error = g_lastTransferError; return false; }
    return true;
  }
  catch (Exception & E) { if (error) *error = ExceptionToU8(E); return false; }
  catch (...) { if (error) *error = T("unknown error"); return false; }
}

//=== properties / links / server-side copy and move / information ==========
namespace {
bool AllDigits(const std::string & s)
{
  if (s.empty()) return false;
  for (char c : s) if (c < '0' || c > '9') return false;
  return true;
}
// Owner / group the way WinSCP's Properties dialog handles them (source/forms/Properties.cpp,
// TPropertiesDialog::LoadRemoteToken / StoreRemoteToken; the lists as in
// TCustomScpExplorerForm::SetProperties).
//
// A session that changes ownership by numeric id only (SFTP before version 4) shows a token as
// "name [id]" ("[id]" without a name) and accepts that form, a name it knows, or a number. Other
// sessions (SCP runs chown / chgrp) show and take the name as it is.
bool OwnershipById() { return g_terminal->IsCapable[fcGroupOwnerChangingByID]; }

UnicodeString ShowToken(const TRemoteToken & Token, bool byId)
{
  if (byId && Token.IDValid)
  {
    return Token.NameValid ? Token.Name + UnicodeString(L" [") + IntToStr(int(Token.ID)) + UnicodeString(L"]")
                           : UnicodeString(L"[") + IntToStr(int(Token.ID)) + UnicodeString(L"]");
  }
  return Token.Name;   // be it valid or not
}

// The users / groups to offer: what the server listed, plus those of the first 100 files of the
// current directory (`limit`), plus those of the files in question.
void KnownTokens(bool group, const std::vector<TRemoteFile *> & files, TRemoteTokenList & list, int limit = 100)
{
  const TRemoteTokenList * known = group ? g_terminal->Groups : g_terminal->Users;
  if (known != nullptr) for (int i = 0; i < known->Count(); i++) list.AddUnique(*known->Token(i));
  TRemoteFileList * Files = g_terminal->Files;
  if (Files != nullptr)
  {
    const int count = std::min(Files->Count, limit);
    for (int i = 0; i < count; i++) list.AddUnique(group ? Files->Files[i]->Group : Files->Files[i]->Owner);
  }
  for (TRemoteFile * f : files) list.AddUnique(group ? f->Group : f->Owner);
}

// A user / group id as typed: ASCII digits only, within what an id can be. WinSCP shows an id above
// 2^31 as a negative number ("nobody [-2]" on macOS) and takes it back that way; so does this.
// (Not TryStrToInt: a number beyond 32 bits must not wrap round to another id - 4294967296 is not root.)
bool ParseId(const UnicodeString & Text, unsigned int & ID)
{
  const int len = Text.Length();
  const bool negative = (len > 0) && (Text[1] == L'-');
  const int first = negative ? 2 : 1;
  if ((len < first) || (len - first + 1 > 10)) return false;
  unsigned long long v = 0;
  for (int i = first; i <= len; i++)
  {
    const wchar_t c = Text[i];
    if ((c < L'0') || (c > L'9')) return false;
    v = v * 10 + static_cast<unsigned int>(c - L'0');
  }
  if (negative) { if ((v == 0) || (v > 2147483648ULL)) return false; ID = static_cast<unsigned int>(-static_cast<long long>(v)); }
  else { if (v > 4294967295ULL) return false; ID = static_cast<unsigned int>(v); }
  return true;
}

// What was typed -> the token to send. Throws with WinSCP's messages.
TRemoteToken TokenOf(const std::string & s, bool group, TRemoteFile * file)
{
  TRemoteToken Result;
  UnicodeString Text = FromU8(s).Trim();
  if (Text.IsEmpty()) return Result;
  if (!OwnershipById()) { Result.Name = Text; return Result; }

  // Resolved against everything the session knows - the whole listing, not only what the dialog's
  // list shows - so that the same text means the same account for every file of a selection.
  TRemoteTokenList List;
  std::vector<TRemoteFile *> files; if (file != nullptr) files.push_back(file);
  KnownTokens(group, files, List, INT_MAX);
  auto unknown = [&]() {   // PROPERTIES_UNKNOWN_TOKEN
    throw Exception(FromU8(T("Current session allows changing ownership by UID only. It was not possible to resolve UID from account name \"%1\". Specify UID explicitly instead.", ToU8(Text))));
  };
  auto byId = [&](unsigned int ID, const UnicodeString & Name) {
    const TRemoteToken * Token = List.Find(ID);
    if (Token == nullptr) { Result.ID = ID; Result.Name = Name; }
    else Result = *Token;
  };
  const int IDStart = Text.LastDelimiter(UnicodeString(L"["));
  unsigned int ID;
  if ((IDStart > 0) && (Text[Text.Length()] == L']'))
  {
    if (!ParseId(Text.SubString(IDStart + 1, Text.Length() - IDStart - 1), ID))
      throw Exception(FromU8(group ? T("Enter valid group name.") : T("Enter valid owner name.")));   // PROPERTIES_INVALID_GROUP / _OWNER
    byId(ID, Text.SubString(1, IDStart - 1).Trim());
  }
  else
  {
    const TRemoteToken * Token = List.Find(Text);
    if (Token != nullptr) Result = *Token;
    else if (ParseId(Text, ID)) byId(ID, Text);
    else unknown();
  }
  // A name the session knows without an id (a server that lists names only): the engine would send
  // id 0 - root / wheel - for it. WinSCP has no such check; refusing is the only safe answer.
  if (!Result.IDValid) unknown();
  return Result;
}
// Common tail of the operations below: the engine reports most failures through the error query /
// extended-exception events (captured in g_lastTransferError) instead of throwing.
bool FinishOp(std::string * error)
{
  if (!g_lastTransferError.empty()) { if (error) *error = g_lastTransferError; return false; }
  return true;
}
std::string OpError(Exception & E) { return g_lastTransferError.empty() ? ExceptionToU8(E) : g_lastTransferError; }
} // namespace

OwnershipInfo remoteOwnership(const std::vector<std::string> & names)
{
  ENGINE_LOCK;
  OwnershipInfo r;
  if (!remoteConnected()) return r;
  try
  {
    r.byId = OwnershipById();
    std::vector<TRemoteFile *> files;
    for (const std::string & n : names) { TRemoteFile * f = FindInListing(FromU8(n)); if (f != nullptr) files.push_back(f); }
    // the value shown: the one all the files share (TRemoteProperties::CommonProperties), else nothing
    for (int group = 0; group < 2; group++)
    {
      bool common = !files.empty();
      for (size_t i = 1; common && i < files.size(); i++)
        common = (group ? files[i]->Group : files[i]->Owner) == (group ? files[0]->Group : files[0]->Owner);
      if (common) (group ? r.group : r.owner) = ToU8(ShowToken(group ? files[0]->Group : files[0]->Owner, r.byId));
      if (g_terminal->IsCapable[group ? fcGroupChanging : fcOwnerChanging])
      {
        TRemoteTokenList list;
        KnownTokens(group != 0, files, list);
        for (int i = 0; i < list.Count(); i++)
        {
          const std::string shown = ToU8(ShowToken(*list.Token(i), r.byId));
          if (!shown.empty()) (group ? r.groups : r.owners).push_back(shown);
        }
      }
    }
  }
  catch (...) {}
  return r;
}

namespace {
// Reads the permissions (ACL) of an S3 file into it. Throws if they cannot be read, and never leaves some there that were known before.
void LoadAcl(TRemoteFile * rf)
{
  *rf->Rights = TRights();
  // With one file in the list the engine asks for its tags, too, which not every server has (nor every user may see): the root beside it,
  // for which there is nothing to ask.
  std::unique_ptr<TRemoteFile> Root(new TRemoteDirectoryFile());
  Root->FileName = UnicodeString(L"/");
  std::unique_ptr<TStrings> files(new TStringList());
  files->AddObject(UnicodeString(L"/"), Root.get());
  files->AddObject(UnixExcludeTrailingBackslash(rf->FullFileName), rf);
  g_terminal->LoadFilesProperties(files.get());
  if (rf->Rights->Unknown) throw Exception(FromU8(g_lastTransferError.empty() ? T("The permissions could not be read.") : g_lastTransferError));
}
} // namespace

bool remoteSetProperties(const std::string & nameUtf8, const RemoteProps & p, std::string * error)
{
  ENGINE_LOCK;
  if (!remoteConnected()) { if (error) *error = T("not connected"); return false; }
  if (p.setRights)
  {
    bool valid = (p.octal.size() == 3 || p.octal.size() == 4);
    for (char c : p.octal) if (c < '0' || c > '7') valid = false;
    if (!valid) { if (error) *error = T("Invalid permissions \"%1\": use three or four octal digits, e.g. 644.", p.octal); return false; }
  }
  if ((p.setOwner && p.owner.empty()) || (p.setGroup && p.group.empty())) { if (error) *error = T("Owner and group cannot be empty."); return false; }
  if (p.setRights && !g_terminal->IsCapable[fcModeChanging]) { if (error) *error = T("The server does not support changing permissions."); return false; }
  if (p.setOwner && !g_terminal->IsCapable[fcOwnerChanging]) { if (error) *error = T("The server does not support changing the owner."); return false; }
  if (p.setAcl && !g_terminal->IsCapable[fcAclChangingFiles]) { if (error) *error = T("The server does not support changing permissions."); return false; }
  if (p.setGroup && !g_terminal->IsCapable[fcGroupChanging]) { if (error) *error = T("The server does not support changing the group."); return false; }
  try
  {
    TRemoteFile * rf = FindInListing(FromU8(nameUtf8));
    if (rf == nullptr) { if (error) *error = T("file not in current listing"); return false; }
    TRemoteProperties props;
    TValidProperties valid;
    if (p.setRights) { valid << vpRights; props.Rights.Octal = FromU8(p.octal); props.AddXToDirectories = p.addXToDirs; }
    if (p.setAcl)
    {
      if (rf->IsDirectory) { if (error) *error = T("The permissions of a folder cannot be changed on S3."); return false; }
      g_lastTransferError.clear();
      // What is not to be changed is taken from the file: it has to be known, and as it is now (the engine would take away what is not)
      TNames names(g_terminal.get(), { rf->FullFileName }, false);
      LoadAcl(rf);
      const bool there = ((rf->Rights->NumberSet | p.aclSet) & ~p.aclUnset) == rf->Rights->NumberSet;       // (then only the rest is sent)
      if (!there) valid << vpRights;
      props.Rights.AllowUndef = true; props.Rights.AllUndef();
      for (int r = TRights::rrFirst; r <= TRights::rrLast; r++)
      {
        const TRights::TRight Right = static_cast<TRights::TRight>(r);
        if (p.aclSet & TRights::RightToFlag(Right)) props.Rights.RightUndef[Right] = TRights::rsYes;
        else if (p.aclUnset & TRights::RightToFlag(Right)) props.Rights.RightUndef[Right] = TRights::rsNo;
      }
    }
    if (p.setTags)
    {
      if (rf->IsDirectory || !g_terminal->IsCapable[fcTags]) { if (error) *error = T("The server does not support tags."); return false; }
      std::unique_ptr<TStrings> lines(new TStringList());
      for (const auto & t : p.tags) { lines->Add(FromU8(t.first)); lines->Add(FromU8(t.second)); }
      valid << vpTags; props.Tags = lines->Text;
    }
    if (p.setOwner) { valid << vpOwner; props.Owner = TokenOf(p.owner, false, rf); }
    if (p.setGroup) { valid << vpGroup; props.Group = TokenOf(p.group, true, rf); }
    // blanks only: nothing to send (an unset token would go out as id 0 or as an empty name)
    if ((p.setOwner && !props.Owner.IsSet) || (p.setGroup && !props.Group.IsSet)) { if (error) *error = T("Owner and group cannot be empty."); return false; }
    if (valid.Empty()) return true;
    props.Valid = valid;
    props.Recursive = p.recursive;
    g_lastTransferError.clear();
    TNames names(g_terminal.get(), { rf->FullFileName }, false);
    const UnicodeString full = UnixExcludeTrailingBackslash(rf->FullFileName);
    // SCP runs "chmod -R <mode>" and only then gives the top directory its x back: with a mode
    // without x (644, the usual one for files) chmod locks itself out of the directory on the first
    // step and nothing below is changed. Directories first (with x), then everything else.
    if (p.setRights && p.recursive && p.addXToDirs && rf->IsDirectory && AS().params.o.protocol == engine::Protocol::Scp)
    {
      TRights dirRights = props.Rights; dirRights.AddExecute();
      const UnicodeString q = UnicodeString(L"\"") + DelimitStr(full) + UnicodeString(L"\"");   // as the engine quotes paths
      const UnicodeString cmd =
        UnicodeString(L"find ") + q + UnicodeString(L" -type d -exec chmod ") + dirRights.Octal + UnicodeString(L" {} + && find ") + q +
        UnicodeString(L" ! -type d ! -type l -exec chmod ") + props.Rights.Octal + UnicodeString(L" {} +");
      g_terminal->AnyCommand(cmd, nullptr);
      if (!FinishOp(error)) return false;
      props.Valid = valid - (TValidProperties() << vpRights);     // owner / group, if any, the usual way
      if (props.Valid.Empty()) { g_terminal->ReadDirectory(true); return true; }
    }
    std::unique_ptr<TStrings> files(new TStringList()); files->AddObject(full, rf);
    g_terminal->ChangeFilesProperties(files.get(), &props);      // (as an operation: it says where it is, and can be cancelled)
    return FinishOp(error);
  }
  catch (Exception & E) { if (error) *error = OpError(E); return false; }
  catch (...) { if (error) *error = g_lastTransferError.empty() ? T("unknown error") : g_lastTransferError; return false; }
}

bool remoteCreateLink(const std::string & nameUtf8, const std::string & targetUtf8, bool symbolic, std::string * error)
{
  ENGINE_LOCK;
  if (!remoteConnected()) { if (error) *error = T("not connected"); return false; }
  if (nameUtf8.empty() || targetUtf8.empty()) { if (error) *error = T("The link name and its target cannot be empty."); return false; }
  if (g_terminal->IsEncryptingFiles()) { if (error) *error = T("Links cannot be created while the site encrypts files."); return false; }
  if (!g_terminal->IsCapable[symbolic ? fcSymbolicLink : fcHardLink])
  { if (error) *error = symbolic ? T("The server does not support symbolic links.") : T("The server does not support hard links."); return false; }
  try
  {
    g_lastTransferError.clear();
    g_terminal->CreateLink(FromU8(nameUtf8), FromU8(targetUtf8), symbolic);
    return FinishOp(error);
  }
  catch (Exception & E) { if (error) *error = OpError(E); return false; }
  catch (...) { if (error) *error = g_lastTransferError.empty() ? T("unknown error") : g_lastTransferError; return false; }
}

bool remoteEditLink(const std::string & nameUtf8, const std::string & targetUtf8, std::string * error)
{
  ENGINE_LOCK;
  auto fail = [&](const std::string & m) { if (error) *error = m; return false; };
  if (error) error->clear();
  if (!remoteConnected()) return fail(T("not connected"));
  if (targetUtf8.empty()) return fail(T("The link name and its target cannot be empty."));
  TRemoteFile * rf = FindInListing(FromU8(nameUtf8));
  if (rf == nullptr) return fail(T("file not in current listing"));
  if (!rf->IsSymLink) return fail(T("It is not a symbolic link."));
  if (rf->LinkTo == FromU8(targetUtf8)) return true;
  if (!g_terminal->IsCapable[fcSymbolicLink]) return fail(T("The server does not support symbolic links."));
  const UnicodeString name = FromU8(nameUtf8);
  char tag[32]; unsigned number = 0; (void)getentropy(&number, sizeof(number)); snprintf(tag, sizeof(tag), "%08x", number);
  const UnicodeString fresh = UnicodeString(L".") + name + FromU8(std::string(".new-") + tag), former = UnicodeString(L".") + name + FromU8(std::string(".old-") + tag);
  // FREESCP_EDITLINK_BREAK=<step>: the connection is gone at that step (tests)
  const char * breakAt = getenv("FREESCP_EDITLINK_BREAK");
  int step = 0;
  std::string why;
  auto attempt = [&](const std::function<void()> & f) {
    ++step;
    g_lastTransferError.clear(); g_userDeclined = false;
    try
    {
      if (breakAt != nullptr && atoi(breakAt) == step) g_terminal->Close();
      if (!g_terminal->Active) { why = T("The connection to the server was lost."); return false; }
      f();
      if (!g_lastTransferError.empty()) { why = g_lastTransferError; return false; }
      if (g_userDeclined) { why = T("The name is in use."); return false; }
      return true;
    }
    catch (Exception & E) { why = OpError(E); }
    catch (...) { why = T("unknown error"); }
    return false;
  };
  // (the engine wants the entry it works on, which is in a listing read after it was made)
  auto entry = [&](const UnicodeString & n) {
    g_terminal->ReadDirectory(true);
    TRemoteFile * f = FindInListing(n);
    if (f == nullptr || !f->IsSymLink) throw Exception(FromU8(T("The link is not there.")));
    return f;
  };
  auto rename = [&](const UnicodeString & from, const UnicodeString & to) { return attempt([&] { g_terminal->RenameFile(entry(from), to); }); };
  auto remove = [&](const UnicodeString & n) {
    return attempt([&] { int params = dfNoRecursive | (deleteRecycles(false) ? dfAlternative : 0); /* our own temporary links do not belong in the recycle bin */ TRemoteFile * f = entry(n); g_terminal->DeleteFile(UnixExcludeTrailingBackslash(f->FullFileName), f, &params); }); };
  if (!attempt([&] { g_terminal->CreateLink(fresh, FromU8(targetUtf8), true); })) return fail(why);
  if (!rename(name, former)) { const std::string first = why; remove(fresh); return fail(first); }
  if (!rename(fresh, name))
  {
    const std::string first = why;
    if (rename(former, name)) { remove(fresh); return fail(first); }
    return fail(T("%1\n\nThe former link is now called \"%2\", the new one \"%3\".", first, ToU8(former), ToU8(fresh)));
  }
  if (!remove(former) && error) *error = T("The former link could not be deleted, it is now called \"%1\".\n\n%2", ToU8(former), why);
  return true;
}

namespace {
bool CopyOrMove(bool move, const std::string & nameUtf8, const std::string & targetDirUtf8, const std::string & newNameUtf8, std::string * error, TRemoteFile * held = nullptr, const std::string * mask = nullptr)
{
  ENGINE_LOCK;
  if (!engine::remoteConnected()) { if (error) *error = T("not connected"); return false; }
  if (targetDirUtf8.empty()) { if (error) *error = T("The target directory cannot be empty."); return false; }
  if (!g_terminal->IsCapable[move ? fcRemoteMove : fcRemoteCopy] && (move || !engine::shellAvailable()))
  { if (error) *error = move ? T("The server does not support moving files.") : T("The server does not support duplicating files."); return false; }
  try
  {
    TRemoteFile * rf = held != nullptr ? held : FindInListing(FromU8(nameUtf8));
    if (rf == nullptr) { if (error) *error = T("file not in current listing"); return false; }
    const UnicodeString full = UnixExcludeTrailingBackslash(rf->FullFileName);
    const UnicodeString target = UnixIncludeTrailingBackslash(FromU8(targetDirUtf8));
    const UnicodeString fileMask = mask != nullptr ? FromU8(*mask) : DelimitFileNameMask(newNameUtf8.empty() ? UnixExtractFileName(full) : FromU8(newNameUtf8));
    const UnicodeString newName = MaskFileName(UnixExtractFileName(full), fileMask);
    if ((target + newName) == full) { if (error) *error = T("The source and the target are the same file."); return false; }
    // Moving/copying a directory into itself would never end (or destroy it).
    if (rf->IsDirectory && (target + newName + UnicodeString(L"/")).SubString(1, full.Length() + 1) == (full + UnicodeString(L"/")))
    { if (error) *error = T("A directory cannot be copied or moved into itself."); return false; }
    // SFTP duplicates with the copy-data extension, which works on one file at a time (on a
    // directory it left an empty file under the new name and failed): a directory needs a shell session.
    // S3 has no folder copy either.
    const engine::Protocol proto = AS().params.o.protocol;
    if (!move && rf->IsDirectory && ((proto == engine::Protocol::Sftp && !engine::shellAvailable()) || proto == engine::Protocol::S3))
    { if (error) *error = T("Duplicating a directory is not supported with this protocol. Duplicate the files in it instead."); return false; }
    if (move && rf->IsDirectory && proto == engine::Protocol::S3)
    { if (error) *error = T("Moving or renaming a folder is not supported on S3 (the files in it can be moved)."); return false; }
    std::unique_ptr<TStrings> files(new TStringList());
    files->AddObject(full, rf);
    g_lastTransferError.clear();
    g_userDeclined = false;
    TNames names(g_terminal.get(), { full, target + newName }, true);
    bool ok = move ? g_terminal->MoveFiles(files.get(), target, fileMask, false)
                   : g_terminal->CopyFiles(files.get(), target, fileMask, false);
    if (!g_lastTransferError.empty()) { if (error) *error = g_lastTransferError; return false; }
    if (g_userDeclined)
    { if (error) *error = T("\"%1\" already exists and was kept.", ToU8(target + newName)); return false; }
    if (!ok && error) *error = move ? T("The file could not be moved.") : T("The file could not be duplicated.");
    return ok;
  }
  catch (Exception & E) { if (error) *error = OpError(E); return false; }
  catch (...) { if (error) *error = g_lastTransferError.empty() ? T("unknown error") : g_lastTransferError; return false; }
}
} // namespace

bool remoteDuplicate(const std::string & nameUtf8, const std::string & targetDirUtf8, const std::string & newNameUtf8, std::string * error)
{ return CopyOrMove(false, nameUtf8, targetDirUtf8, newNameUtf8, error); }
bool remoteMoveTo(const std::string & nameUtf8, const std::string & targetDirUtf8, const std::string & newNameUtf8, std::string * error)
{ return CopyOrMove(true, nameUtf8, targetDirUtf8, newNameUtf8, error); }

//--- the same with several files, on a thread of its own ---
static std::map<std::string, std::unique_ptr<TRemoteFile>> * FilesHeld(int held, std::string & why);      // of the session shown
namespace {
// `find`: the entry of a name; `refuse`: why it cannot be done with this one ("" = it can)
ManyResult Many(const std::vector<std::string> & names, const OperationStep & step, bool changesNames, const std::vector<UnicodeString> & otherPaths,
                const std::function<TRemoteFile *(const std::string &)> & find, const std::function<std::string(TRemoteFile *)> & refuse, const std::function<bool(TStrings *)> & work)
{
  ManyResult r;
  ManyFiles many{ step, r, {}, {} };
  const auto failed = [&r](const std::string & name, const std::string & why) { r.failed.push_back(name); if (!why.empty()) r.error = why; };
  if (!remoteConnected()) { for (const std::string & n : names) failed(n, T("not connected")); return r; }
  TTerminal * const term = g_terminal.get();
  std::unique_ptr<TStrings> files(new TStringList());
  std::vector<UnicodeString> paths = otherPaths;
  for (const std::string & n : names)
  {
    TRemoteFile * rf = find(n);
    const std::string why = rf == nullptr ? T("file not in current listing") : refuse(rf);
    if (!why.empty()) { failed(n, why); continue; }
    const UnicodeString full = UnixExcludeTrailingBackslash(rf->FullFileName);
    files->AddObject(full, rf); paths.push_back(full); many.names[ToU8(full)] = n;
  }
  if (files->Count == 0) return r;
  struct Hook
  {
    TTerminal * term; TFileOperationFinished was;
    Hook(TTerminal * t, ManyFiles * m) : term(t), was(t->OnFinished) { g_many = m; }
    ~Hook() { term->OnFinished = was; g_many = nullptr; }
  } hook(term, &many);
  std::set<std::string> over;
  term->OnFinished = [&](TFileOperation, TOperationSide, bool, const UnicodeString & FileName, bool Success, bool NotCancelled, TOnceDoneOperation &)
  {
    const auto n = many.names.find(ToU8(FileName));
    if (n == many.names.end() || !over.insert(n->first).second) return;
    if (!NotCancelled) r.cancelled = true;
    if (Success && g_lastTransferError.empty() && !g_userDeclined) { ++r.done; r.finished.push_back(n->second); }
    else if (!g_lastTransferError.empty()) failed(n->second, many.first.empty() ? g_lastTransferError : many.first);
    else if (g_userDeclined && NotCancelled) failed(n->second, T("\"%1\" already exists there and was kept.", n->second));
    // (else: cancelled in the middle of it)
    g_lastTransferError.clear(); many.first.clear(); g_userDeclined = false;
  };
  g_lastTransferError.clear(); g_userDeclined = false;
  const TNames known(term, paths, changesNames);
  try { work(files.get()); }
  catch (Exception & E) { if (!r.cancelled || !term->Active) { r.error = OpError(E); if (!term->Active) AS().lostReason = r.error; } }
  catch (...) { if (!r.cancelled) r.error = g_lastTransferError.empty() ? T("unknown error") : g_lastTransferError; }
  // what the engine has not come to
  if (!r.cancelled) for (const auto & n : many.names) if (over.count(n.first) == 0) failed(n.second, "");
  LogLine("many: " + std::to_string(r.done) + " of " + std::to_string(names.size()) + (r.cancelled ? ", cancelled" : "") + (r.error.empty() ? "" : ": " + r.error));
  return r;
}
}

ManyResult remoteDeleteMany(const std::vector<std::string> & names, bool alternative, const OperationStep & step)
{
  ENGINE_LOCK;
  LogLine("remoteDeleteMany: " + std::to_string(names.size()));
  return Many(names, step, true, { remoteConnected() ? UnicodeString(g_terminal->SessionData->RecycleBinPath) : UnicodeString() }, [](const std::string & n) { return FindInListing(FromU8(n)); },
              [](TRemoteFile *) { return std::string(); }, [&](TStrings * files) { return g_terminal->DeleteFiles(files, alternative ? dfAlternative : 0); });
}

ManyResult remoteCopyOrMoveMany(bool move, const std::vector<std::string> & names, const std::string & targetDir, const std::string & newName, const OperationStep & step, int held, const std::string * mask)
{
  ENGINE_LOCK;
  ManyResult r;
  auto none = [&](const std::string & why) { r.failed = names; r.error = why; return r; };
  if (!remoteConnected()) return none(T("not connected"));
  if (targetDir.empty()) return none(T("The target directory cannot be empty."));
  if (!g_terminal->IsCapable[move ? fcRemoteMove : fcRemoteCopy] && (move || !shellAvailable()))
    return none(move ? T("The server does not support moving files.") : T("The server does not support duplicating files."));
  std::map<std::string, std::unique_ptr<TRemoteFile>> * kept = nullptr;
  if (held != 0) { std::string why; kept = FilesHeld(held, why); if (kept == nullptr) return none(why); }
  const UnicodeString target = UnixIncludeTrailingBackslash(FromU8(targetDir));
  // (one file with a name of its own; else everything keeps its name)
  const UnicodeString fileMask = mask != nullptr ? FromU8(*mask) : names.size() == 1 && !newName.empty() ? UnicodeString(DelimitFileNameMask(FromU8(newName))) : UnicodeString(L"*.*");
  const Protocol proto = AS().params.o.protocol;
  // what CopyOrMove() refuses, and why, is said there
  auto refuse = [&](TRemoteFile * rf) -> std::string {
    const UnicodeString full = UnixExcludeTrailingBackslash(rf->FullFileName), name = MaskFileName(UnixExtractFileName(full), fileMask);
    if ((target + name) == full) return T("The source and the target are the same file.");
    if (rf->IsDirectory && (target + name + UnicodeString(L"/")).SubString(1, full.Length() + 1) == (full + UnicodeString(L"/"))) return T("A directory cannot be copied or moved into itself.");
    if (!move && rf->IsDirectory && ((proto == Protocol::Sftp && !shellAvailable()) || proto == Protocol::S3)) return T("Duplicating a directory is not supported with this protocol. Duplicate the files in it instead.");
    if (move && rf->IsDirectory && proto == Protocol::S3) return T("Moving or renaming a folder is not supported on S3 (the files in it can be moved).");
    return std::string();
  };
  auto find = [&](const std::string & n) -> TRemoteFile * {
    if (kept == nullptr) return FindInListing(FromU8(n));
    auto f = kept->find(n); if (f == kept->end()) return nullptr;
    f->second->Terminal = g_terminal.get(); return f->second.get();
  };
  return Many(names, step, true, { target }, find, refuse,
              [&](TStrings * files) { return move ? g_terminal->MoveFiles(files, target, fileMask, false) : g_terminal->CopyFiles(files, target, fileMask, false); });
}

std::vector<std::string> checksumAlgorithms()
{
  ENGINE_LOCK;
  std::vector<std::string> r;
  if (!remoteConnected() || g_terminal->IsEncryptingFiles() || (!g_terminal->IsCapable[fcCalculatingChecksum] && !g_terminal->IsCapable[fcSecondaryShell])) return r;
  try { std::unique_ptr<TStrings> algs(new TStringList()); g_terminal->GetSupportedChecksumAlgs(algs.get()); for (int i = 0; i < algs->Count; i++) r.push_back(ToU8(algs->Strings[i])); } catch (...) {}
  return r;
}
bool remoteChecksums(const std::vector<std::string> & names, const std::string & algorithm, std::vector<std::pair<std::string, std::string>> & result, const OperationStep & step, std::string * error)
{
  ENGINE_LOCK;
  auto fail = [&](const std::string & m) { if (error) *error = m; return false; };
  if (!remoteConnected()) return fail(T("not connected"));
  std::unique_ptr<TStrings> files(new TStringList());
  for (const std::string & n : names)
  {
    TRemoteFile * rf = FindInListing(FromU8(n));
    if (rf == nullptr) return fail(T("file not in current listing"));
    files->AddObject(FromU8(n), rf);
  }
  ManyResult r; ManyFiles many{ step, r, {}, {} };
  struct Hook { explicit Hook(ManyFiles * m) { g_many = m; } ~Hook() { g_many = nullptr; } } hook(&many);
  g_lastTransferError.clear();
  try
  {
    g_terminal->CalculateFilesChecksum(FromU8(algorithm), files.get(),
      [&](const UnicodeString & FileName, const UnicodeString &, const UnicodeString & Hash) { result.push_back({ ToU8(FileName), ToU8(Hash) }); r.done = (int)result.size(); });
  }
  catch (Exception & E) { if (!r.cancelled) return fail(many.first.empty() ? OpError(E) : many.first); }
  catch (...) { if (!r.cancelled) return fail(g_lastTransferError.empty() ? T("unknown error") : g_lastTransferError); }
  if (!r.cancelled && !g_lastTransferError.empty()) return fail(many.first.empty() ? g_lastTransferError : many.first);
  return true;
}

ManyResult remoteSetPropertiesMany(const std::vector<std::string> & names, const RemoteProps & p, const OperationStep & step)
{
  ManyResult r;
  // One after the other: an owner or group is looked up, and SCP needs commands of its own, for each
  for (size_t i = 0; i < names.size(); ++i)
  {
    if (!step(names[i], (int)i)) { r.cancelled = true; break; }
    std::string error; bool cancelled = false;
    ENGINE_LOCK;
    {
      ManyResult inside; const OperationStep below = [&](const std::string & file, int) { if (step(file, (int)i)) return true; cancelled = true; return false; };
      ManyFiles many{ below, inside, {}, {} };
      struct Hook { explicit Hook(ManyFiles * m) { g_many = m; } ~Hook() { g_many = nullptr; } } hook(&many);
      if (remoteSetProperties(names[i], p, &error)) { if (!cancelled) ++r.done; }
      else if (!cancelled) { r.failed.push_back(names[i]); r.error = many.first.empty() ? error : many.first; }
    }
    if (cancelled) { r.cancelled = true; break; }
    if (!remoteConnected()) { for (size_t k = i + 1; k < names.size(); ++k) r.failed.push_back(names[k]); break; }
  }
  return r;
}

bool remoteTags(const std::string & nameUtf8, std::vector<std::pair<std::string, std::string>> & tags, std::string * error)
{
  ENGINE_LOCK;
  tags.clear();
  if (!remoteConnected()) { if (error) *error = T("not connected"); return false; }
  try
  {
    g_lastTransferError.clear();
    TRemoteFile * rf = FindInListing(FromU8(nameUtf8));
    if (rf == nullptr) { if (error) *error = T("file not in current listing"); return false; }
    // (one file alone: then the engine asks for the tags, see LoadAcl)
    std::unique_ptr<TStrings> files(new TStringList());
    files->AddObject(UnixExcludeTrailingBackslash(rf->FullFileName), rf);
    g_terminal->LoadFilesProperties(files.get());
    if (!g_lastTransferError.empty()) { if (error) *error = g_lastTransferError; return false; }
    if (rf->Tags == L"\x01") { rf->Tags = EmptyStr; if (error) *error = T("Access denied."); return false; }       // (S3FileSystem.cpp)
    std::unique_ptr<TStrings> lines(TextToStringList(rf->Tags));
    for (int i = 0; i + 1 < lines->Count; i += 2) tags.emplace_back(ToU8(lines->Strings[i]), ToU8(lines->Strings[i + 1]));
    return true;
  }
  catch (Exception & E) { if (error) *error = OpError(E); return false; }
}

ManyResult remoteAclMany(const std::vector<std::string> & names, std::vector<FileAcl> & acls, const OperationStep & step)
{
  ManyResult r;
  for (size_t i = 0; i < names.size(); ++i)
  {
    if (!step(names[i], (int)i)) { r.cancelled = true; break; }
    ENGINE_LOCK;
    FileAcl a; a.name = names[i];
    std::string error;
    if (!remoteConnected()) error = T("not connected");
    else try
    {
      g_lastTransferError.clear();
      TRemoteFile * rf = FindInListing(FromU8(names[i]));
      if (rf == nullptr) error = T("file not in current listing");
      else { LoadAcl(rf); a.bits = rf->Rights->NumberSet; a.text = ToU8(rf->Rights->Text); a.known = true; }
    }
    catch (Exception & E) { error = OpError(E); }
    catch (...) { error = T("unknown error"); }
    if (a.known) ++r.done; else { r.failed.push_back(names[i]); r.error = error; }
    acls.push_back(a);
  }
  return r;
}

bool remoteCapable(Capability capability)
{
  ENGINE_LOCK;
  if (!remoteConnected()) return false;
  TFSCapability c = fcModeChanging;
  switch (capability)
  {
    case Capability::ChangeMode: c = fcModeChanging; break;
    case Capability::ChangeOwner: c = fcOwnerChanging; break;
    case Capability::ChangeGroup: c = fcGroupChanging; break;
    case Capability::SymbolicLink: c = fcSymbolicLink; break;
    case Capability::HardLink: c = fcHardLink; break;
    case Capability::RemoteCopy: c = fcRemoteCopy; break;
    case Capability::RemoteMove: c = fcRemoteMove; break;
    case Capability::SpaceAvailable: c = fcCheckingSpaceAvailable; break;
    case Capability::Rename: c = fcRename; break;
    case Capability::AnyCommand: c = fcAnyCommand; break;
    case Capability::TimestampChanging: c = fcTimestampChanging; break;
    case Capability::Checksum: c = fcCalculatingChecksum; break;
    case Capability::ChangePassword: c = fcChangePassword; break;
    case Capability::ChangeAcl: c = fcAclChangingFiles; break;
    case Capability::Tags: c = fcTags; break;
  }
  // a second name that is not encrypted, for contents that are
  if (c == fcHardLink && g_terminal->IsEncryptingFiles()) return false;
  try { return g_terminal->IsCapable[c]; } catch (...) { return false; }
}

//--- custom commands ---------------------------------------------------------
namespace {
// WinSCP's TLocalCustomCommand (source/windows/GUITools.cpp), for a Unix shell. What a pattern stands
// for is never written into the command, where a file called "$(rm x)" would be code: it goes into an
// environment variable and the command gets "${FREESCP_1}". Quoting decides only how the variable is
// written; judged wrong (nested quotes), a name may be split into words but is still not run.
class TShellCustomCommand : public TFileCustomCommand
{
public:
  TShellCustomCommand() {}
  TShellCustomCommand(const TCustomCommandData & Data, const UnicodeString & RemotePath, const UnicodeString & LocalPath,
                      const UnicodeString & FileName, const UnicodeString & LocalFileName, const std::vector<std::string> & Files,
                      std::vector<std::string> * Environment) :
    TFileCustomCommand(Data, RemotePath, FileName, L""), FLocalPath(LocalPath), FLocalFileName(LocalFileName), FFiles(Files), FEnvironment(Environment) {}
  bool HasLocalFileName(const UnicodeString & Command) { return FindPattern(Command, L'^'); }
  virtual bool __fastcall IsFileCommand(const UnicodeString & Command)
  { return TFileCustomCommand::IsFileCommand(Command) || HasLocalFileName(Command); }
  // To be called before Complete: whether each pattern stands in "..." or '...'
  void Prepare(const UnicodeString & Command)
  {
    FQuotes.clear();
    wchar_t Quote = NoQuote;
    for (int Index = 1; Index <= Command.Length(); )
    {
      int Len; wchar_t Cmd;
      GetToken(Command, Index, Len, Cmd);
      if (Command[Index] != L'!')
        for (int I = Index; I < Index + Len; I++)
        {
          const wchar_t C = Command[I];
          if ((C == L'\\') && (Quote != L'\'')) I++;
          else if (((C == L'"') || (C == L'\'')) && ((Quote == NoQuote) || (Quote == C))) Quote = (Quote == C) ? NoQuote : C;
        }
      else if (Cmd != L'!') FQuotes.push_back(Quote);
      Index += Len;
    }
  }

protected:
  virtual int __fastcall PatternLen(const UnicodeString & Command, int Index)
  {
    const wchar_t Cmd = (Index < Command.Length()) ? Command[Index + 1] : L'\0';
    return (Cmd == L'\\') ? 2 : (Cmd == L'^') ? 3 : TFileCustomCommand::PatternLen(Command, Index);
  }
  virtual bool __fastcall PatternReplacement(int Index, const UnicodeString & Pattern, UnicodeString & Replacement, bool & Delimit)
  {
    const wchar_t Quote = (Index < (int)FQuotes.size()) ? FQuotes[(size_t)Index] : NoQuote;
    Delimit = false;
    if (Pattern == L"!&")
    {
      Replacement = L"";
      for (const std::string & File : FFiles)
        Replacement += UnicodeString(Replacement.IsEmpty() ? L"" : L" ") + Variable(File, NoQuote);
      return true;
    }
    bool Result = true, Ignored = false;
    if (Pattern == L"!\\") Replacement = FLocalPath;
    else if (Pattern == L"!^!") Replacement = FLocalFileName;
    else Result = TFileCustomCommand::PatternReplacement(Index, Pattern, Replacement, Ignored);
    if (Result) Replacement = Variable(ToU8(Replacement), Quote);
    return Result;
  }

private:
  UnicodeString Variable(const std::string & Value, wchar_t Quote)
  {
    if (FEnvironment == nullptr) return UnicodeString();
    const std::string Name = "FREESCP_" + std::to_string(FEnvironment->size() + 1);
    FEnvironment->push_back(Name + "=" + Value);
    const std::string Ref = "${" + Name + "}";
    return FromU8((Quote == L'"') ? Ref : (Quote == L'\'') ? "'\"" + Ref + "\"'" : "\"" + Ref + "\"");
  }

  UnicodeString FLocalPath, FLocalFileName;
  std::vector<std::string> FFiles;
  std::vector<std::string> * FEnvironment = nullptr;
  std::vector<wchar_t> FQuotes;
};

class TAnsweredCustomCommand : public TInteractiveCustomCommand
{
public:
  explicit TAnsweredCustomCommand(TCustomCommand * Child) : TInteractiveCustomCommand(Child) {}
  std::vector<engine::CommandPrompt> Prompts;
  const std::vector<std::string> * Answers = nullptr;
  std::function<bool(const std::string &, std::string &)> OnExecute;
  // the quoting inside "!`command`" is that command's own
  virtual bool __fastcall PatternReplacement(int Index, const UnicodeString & Pattern, UnicodeString & Replacement, bool & Delimit)
  {
    if (Shell != nullptr && Pattern.Length() >= 3 && Pattern[2] == L'`') Shell->Prepare(Pattern.SubString(3, Pattern.Length() - 3));
    return TInteractiveCustomCommand::PatternReplacement(Index, Pattern, Replacement, Delimit);
  }
  TShellCustomCommand * Shell = nullptr;

protected:
  virtual void __fastcall Prompt(int, const UnicodeString & Prompt, UnicodeString & Value)
  {
    const size_t I = Prompts.size();
    Prompts.push_back({ ToU8(Prompt), ToU8(Value) });
    if (Answers != nullptr) Value = (I < Answers->size()) ? FromU8((*Answers)[I]) : UnicodeString();
  }
  virtual void __fastcall Execute(const UnicodeString & Command, UnicodeString & Value)
  {
    Value = L"";
    if (!OnExecute) return;
    std::string Out;
    if (!OnExecute(ToU8(Command), Out)) Abort();
    Value = FromU8(Out);
  }
};

TCustomCommandData CommandData() { return remoteConnected() ? TCustomCommandData(g_terminal.get()) : TCustomCommandData(); }
UnicodeString CommandPath() { return remoteConnected() ? g_terminal->CurrentDirectory : UnicodeString(); }
std::unique_ptr<TFileCustomCommand> FileCommand(bool local, const UnicodeString & localDir = UnicodeString(), std::vector<std::string> * environment = nullptr)
{
  if (local) return std::unique_ptr<TFileCustomCommand>(new TShellCustomCommand(CommandData(), CommandPath(), localDir, L"", L"", {}, environment));
  return std::unique_ptr<TFileCustomCommand>(new TRemoteCustomCommand(CommandData(), CommandPath()));
}
} // namespace

CommandTraits commandTraits(const std::string & command, bool local)
{
  // (no lock: this is about the text only, and menus must not wait for a transfer)
  CommandTraits r;
  try
  {
    std::unique_ptr<TFileCustomCommand> file(local ? new TShellCustomCommand() : new TFileCustomCommand());
    TInteractiveCustomCommand interactive(file.get());
    UnicodeString cmd = FromU8(command);
    interactive.Validate(cmd);
    cmd = interactive.Complete(cmd, false);
    r.fileList = file->IsFileListCommand(cmd);
    r.file = file->IsFileCommand(cmd);
    r.localFile = local && static_cast<TShellCustomCommand *>(file.get())->HasLocalFileName(cmd);
    r.session = file->IsSessionCommand(cmd);
    file->Validate(cmd);
  }
  catch (Exception & E) { r.error = ExceptionToU8(E); }
  return r;
}

const char * winscpVersion() { return "6.7.2"; }        // (changed with the merge of a new version: docs/porting/UPSTREAM-PATCHES.md)

std::string completeForShow(const std::string & text, const std::string & localDir)
{
  ENGINE_LOCK;
  // (as it is, not quoted for a shell: TFileCustomCommand delimits what it puts in)
  struct TShown : TShellCustomCommand
  {
    using TShellCustomCommand::TShellCustomCommand;
    virtual bool __fastcall PatternReplacement(int Index, const UnicodeString & Pattern, UnicodeString & Replacement, bool & Delimit)
    {
      bool Result = true;
      if (Pattern == L"!\\") Replacement = FromU8(Local); else Result = Pattern != L"!&" && Pattern != L"!^!" && TFileCustomCommand::PatternReplacement(Index, Pattern, Replacement, Delimit);
      Delimit = false; return Result;
    }
    std::string Local;
  };
  try { TShown c(CommandData(), CommandPath(), FromU8(localDir), L"", L"", {}, nullptr); c.Local = localDir; return ToU8(c.Complete(FromU8(text), true)); }
  catch (...) { return text; }
}

std::vector<CommandPrompt> commandPrompts(const std::string & command, bool local)
{
  ENGINE_LOCK;
  try
  {
    std::unique_ptr<TFileCustomCommand> file(FileCommand(local));
    TAnsweredCustomCommand interactive(file.get());
    interactive.Complete(FromU8(command), false);
    return interactive.Prompts;
  }
  catch (Exception &) { return {}; }
}

bool answerCommand(const std::string & command, bool local, const std::vector<std::string> & answers, const std::string & localDir,
                   const std::function<bool(const LocalCommandLine &, std::string &)> & execute, std::string & result, std::string * error)
{
  ENGINE_LOCK;
  try
  {
    // "!`command`" runs here, also for a remote command
    LocalCommandLine line;
    std::unique_ptr<TFileCustomCommand> file(FileCommand(true, FromU8(localDir), &line.environment));
    TAnsweredCustomCommand interactive(file.get());
    interactive.Shell = static_cast<TShellCustomCommand *>(file.get());
    interactive.Answers = &answers;
    interactive.OnExecute = [&](const std::string & c, std::string & out)
    { line.command = c; UiInside Inside; const bool ok = execute(line, out); line.environment.clear(); return ok; };
    result = ToU8(interactive.Complete(FromU8(command), false));
    return true;
  }
  catch (EAbort &) { if (error) error->clear(); return false; }
  catch (Exception & E) { if (error) *error = ExceptionToU8(E); return false; }
}

LocalCommandLine completeLocalCommand(const std::string & command, const std::string & fileName, const std::string & localFile,
                                      const std::vector<std::string> & files, const std::string & localDir, std::string * error)
{
  ENGINE_LOCK;
  LocalCommandLine line;
  if (error) error->clear();
  try
  {
    TShellCustomCommand cmd(CommandData(), CommandPath(), FromU8(localDir), FromU8(fileName), FromU8(localFile), files, &line.environment);
    cmd.Prepare(FromU8(command));
    line.command = ToU8(cmd.Complete(FromU8(command), true));
  }
  catch (Exception & E) { if (error) *error = ExceptionToU8(E); }
  return line;
}

bool shellAvailable()
{
  ENGINE_LOCK;
  if (!remoteConnected()) return false;
  if (g_terminal->IsEncryptingFiles()) return false;       // a shell knows neither the names nor the contents (WinSCP)
  try { return g_terminal->IsCapable[fcShellAnyCommand] || g_terminal->CommandSessionOpened; } catch (...) { return false; }
}
bool shellPossible()
{
  ENGINE_LOCK;
  if (!remoteConnected()) return false;
  if (g_terminal->IsEncryptingFiles()) return false;
  try { return g_terminal->IsCapable[fcShellAnyCommand] || g_terminal->IsCapable[fcSecondaryShell]; } catch (...) { return false; }
}

bool openShellSession(std::string * error)
{
  ENGINE_LOCK;
  if (!remoteConnected()) { if (error) *error = T("not connected"); return false; }
  if (shellAvailable()) return true;
  if (!shellPossible()) { if (error) *error = T("The server does not support this operation."); return false; }
  try
  {
    g_lastTransferError.clear();
    TTerminal * shell = g_terminal->CommandSession;
    // Names in the encoding SFTP has shown them in. Left to itself the engine asks the shell for its LANG, and without one takes everything
    // for Latin-1: a command with "ñ" in it found no file, and what it printed was garbled.
    if (AS().params.o.protocol == Protocol::Sftp && AS().params.o.utf8Names != 2) shell->SessionData->NotUtf = asOff;
    PinVerifiedKeys(shell->SessionData, AS().params);     // the server verified when the session was opened, and no other
    // as while connecting: a second factor or a password that was typed is asked for again
    g_cancelConnect = false; g_connectCancelled = false;
    g_connecting = true;
    try { shell->Open(); } catch (...) { g_connecting = false; throw; }
    g_connecting = false;
    LogLine("  separate shell session opened");
    return true;
  }
  catch (Exception & E) { if (error) *error = ExceptionToU8(E); LogLine("  separate shell session: " + ExceptionToU8(E)); return false; }
}

//--- the console ---
namespace {
// Members of the engine's classes that have no way in. (That an explicit instantiation may name them is standard C++.)
template <class Tag, typename Tag::Type Member> struct Reveal { friend typename Tag::Type MemberOf(Tag) { return Member; } };
struct LogSwitch { typedef bool TSessionLog::* Type; friend Type MemberOf(LogSwitch); };
struct ShellOutput { typedef TStrings * TSCPFileSystem::* Type; friend Type MemberOf(ShellOutput); };
template struct Reveal<LogSwitch, &TSessionLog::FLogging>;
template struct Reveal<ShellOutput, &TSCPFileSystem::FOutput>;
struct ShellCapture { typedef TCaptureOutputEvent TSCPFileSystem::* Type; friend Type MemberOf(ShellCapture); };
template struct Reveal<ShellCapture, &TSCPFileSystem::FOnCaptureOutput>;
struct FileSystemOf : TTerminal { static TCustomFileSystem * get(TTerminal * t) { return t->*(&FileSystemOf::FFileSystem); } };

struct ShellOfScp { typedef TSecureShell * TSCPFileSystem::* Type; friend Type MemberOf(ShellOfScp); };
struct ShellSocket { typedef int TSecureShell::* Type; friend Type MemberOf(ShellSocket); };
template struct Reveal<ShellOfScp, &TSCPFileSystem::FSecureShell>;
template struct Reveal<ShellSocket, &TSecureShell::FSocket>;
// Closing a connection the engine waits for as long as something still comes: for ever, with "yes" at the other end.
void CutShell(TTerminal * term)
{
  auto * scp = dynamic_cast<TSCPFileSystem *>(FileSystemOf::get(term));
  TSecureShell * const shell = scp != nullptr ? scp->*MemberOf(ShellOfScp()) : nullptr;
  if (shell != nullptr && shell->*MemberOf(ShellSocket()) >= 0) ::shutdown(shell->*MemberOf(ShellSocket()), SHUT_RDWR);
}

// The logs of a session say nothing while a command of the console runs. (That of its shell session writes into the session's.)
struct ConsoleQuiet
{
  TTerminal * term; bool log = false, actions = false;
  explicit ConsoleQuiet(TTerminal * t) : term(t)
  {
    if (Configuration->LogSensitive) return;
    if (t->Log->Logging) t->LogEvent(L"A command of the console. Neither it nor its output is logged, as passwords are not.");
    log = t->Log->*MemberOf(LogSwitch()); t->Log->*MemberOf(LogSwitch()) = false;
    actions = t->ActionLog->Enabled; t->ActionLog->Enabled = false;
  }
  ~ConsoleQuiet() { if (log) term->Log->*MemberOf(LogSwitch()) = true; if (actions) term->ActionLog->Enabled = true; }
};
}
bool consoleReady()
{
  ENGINE_LOCK;
  if (!remoteConnected() || g_terminal->IsEncryptingFiles()) return false;
  try { return g_terminal->IsCapable[fcAnyCommand] || g_terminal->CommandSessionOpened; } catch (...) { return false; }
}
bool consolePossible()
{
  ENGINE_LOCK;
  if (!remoteConnected() || g_terminal->IsEncryptingFiles()) return false;
  try { return g_terminal->IsCapable[fcAnyCommand] || g_terminal->IsCapable[fcSecondaryShell]; } catch (...) { return false; }
}
ConsoleResult consoleCommand(const std::string & command, const std::function<void(const std::string &, bool)> & output, const std::function<bool()> & cancelled)
{
  ConsoleResult r;
  ENGINE_LOCK;
  if (!consoleReady()) { r.error = T("not connected"); r.lost = !remoteConnected(); return r; }
  // (one line: the rest of several would run without anybody waiting for it)
  std::string line = command;
  for (char & c : line) if (c == '\n' || c == '\r' || c == '\0') c = ' ';
  TTerminal * const term = g_terminal.get();
  try
  {
    ConsoleRun run;
    run.term = term->IsCapable[fcAnyCommand] ? term : term->CommandSession;
    run.cancelled = &cancelled;
    run.cut = [&run] { CutShell(run.term); };
    ConsoleQuiet quiet(term);
    struct Running
    {
      TTerminal * term; bool read;
      Running(TTerminal * t, ConsoleRun * c) : term(t), read(t->AutoReadDirectory)
      { term->AutoReadDirectory = false; term->ExceptionOnFail = true; g_console = c; }
      ~Running() { g_console = nullptr; term->ExceptionOnFail = false; term->AutoReadDirectory = read; }
    };
    TStrings * kept = nullptr;
    if (auto * shell = dynamic_cast<TSCPFileSystem *>(FileSystemOf::get(run.term))) kept = shell->*MemberOf(ShellOutput());
    TCaptureOutputEvent capture = [&](const UnicodeString & Line, TCaptureOutputType Type)
    {
      if (Type != cotOutput && Type != cotError) return;
      // The engine keeps all of it, and asks afterwards only whether there was any: a command that never stops would fill the memory
      if (kept != nullptr && kept->Count > 10000) { kept->Clear(); kept->Add(UnicodeString(L" ")); }
      output(ToU8(Line), Type == cotError);
    };
    g_lastTransferError.clear();
    {
      Running running(term, &run);
      try { term->AnyCommand(FromU8(line), capture); r.ok = true; }
      catch (Exception & E) { r.error = ExceptionToU8(E); }
      catch (...) { r.error = T("unknown error"); }
      if (r.ok && !g_lastTransferError.empty()) { r.ok = false; r.error = g_lastTransferError; }
      // FTP: the engine does not notice a CWD of ours. It went on with the directory it knew, and took the listing of the new one for that of
      // the former one.
      if (term->Active && !run.stopped && term->SessionData->FSProtocol == fsFTP)
      {
        std::string answer;
        try { term->AnyCommand(L"PWD", [&](const UnicodeString & Line, TCaptureOutputType Type) { if (Type == cotOutput) answer = ToU8(Line); }); } catch (...) { answer.clear(); }
        const size_t from = answer.find('"'), to = answer.rfind('"');
        std::string now = (from != std::string::npos && to > from) ? answer.substr(from + 1, to - from - 1) : std::string();
        for (size_t i = now.find("\"\""); i != std::string::npos; i = now.find("\"\"", i + 1)) now.erase(i, 1);        // (a quote in the name is doubled)
        try { if (!now.empty() && now[0] == '/' && !UnixSamePath(FromU8(now), term->CurrentDirectory)) term->ChangeDirectory(FromU8(now)); } catch (...) {}
      }
      // (as WinSCP: also when it has failed)
      if (term->Active && !run.stopped) { try { term->ReadCurrentDirectory(); } catch (...) {} }
    }
    if (run.stopped) { r.ok = false; r.cancelled = true; r.error.clear(); }
  }
  catch (Exception & E) { r.ok = false; r.error = ExceptionToU8(E); }
  catch (...) { r.ok = false; r.error = T("unknown error"); }
  r.lost = !term->Active;
  try { if (!r.lost) { r.directory = ToU8(term->CurrentDirectory); term->ClearCaches(); } } catch (...) {}      // it may have changed any directory
  g_lastTransferError.clear();
  LogLine(std::string("console: a command has ended") + (r.cancelled ? " (cancelled)" : r.ok ? "" : " (failed)") + (r.lost ? ", the connection is closed" : ""));
  return r;
}

bool checkClientCertificate(const std::string & file, bool * encrypted, std::string * error)
{
  ENGINE_LOCK;
  EnsureEngineInited();
  if (encrypted) *encrypted = false;
  try
  {
    bool wrong = false;
    ReadCertificate(file, std::string(), wrong);
    if (encrypted) *encrypted = wrong;
    return true;
  }
  catch (Exception & E) { if (error) *error = ExceptionToU8(E); return false; }
}

bool runRemoteCommand(const std::string & command, const std::vector<std::string> & names, const CommandScope & scope,
                      std::vector<std::string> & output, std::string * error, const std::function<bool()> & cancelled, bool * stopped)
{
  ENGINE_LOCK;
  output.clear();
  if (stopped != nullptr) *stopped = false;
  if (!shellAvailable()) { if (error) *error = T("not connected"); return false; }
  // Stopped as a command of the console: by closing the connection of its shell
  ConsoleRun run;
  run.custom = true; run.cancelled = &cancelled;
  run.term = g_terminal->IsCapable[fcShellAnyCommand] ? g_terminal.get() : g_terminal->CommandSession;
  run.cut = [&run] { CutShell(run.term); };
  run.runs = [&run] { auto * shell = dynamic_cast<TSCPFileSystem *>(FileSystemOf::get(run.term)); return shell != nullptr && (shell->*MemberOf(ShellCapture())) != nullptr; };
  struct Running { explicit Running(ConsoleRun * c) { g_console = c; } ~Running() { g_console = nullptr; } };
  struct Tell { const ConsoleRun & run; bool * to; ~Tell() { if (to != nullptr) *to = run.stopped; } } tell{ run, stopped };
  try
  {
    g_lastTransferError.clear();
    Running running(&run);
    struct Forget { ~Forget() { try { if (g_terminal && g_terminal->Active) g_terminal->ClearCaches(); } catch (...) {} } } forget;   // it may change any directory
    const UnicodeString cmd = FromU8(command);
    TCaptureOutputEvent capture = [&output](const UnicodeString & Line, TCaptureOutputType Type)
    { if (Type == cotOutput || Type == cotError) output.push_back(ToU8(Line)); };
    TRemoteCustomCommand remote(CommandData(), CommandPath());
    if (!remote.IsFileCommand(cmd)) g_terminal->AnyCommand(remote.Complete(cmd, true), capture);
    else
    {
      std::unique_ptr<TStrings> files(new TStringList());
      for (const std::string & n : names)
      {
        TRemoteFile * rf = FindInListing(FromU8(n));
        if (rf == nullptr) { if (error) *error = T("file not in current listing"); return false; }
        files->AddObject(rf->FileName, rf);
      }
      g_terminal->CustomCommandOnFiles(cmd, FLAGMASK(scope.directories, ccApplyToDirectories) | FLAGMASK(scope.recursive, ccRecursive),
                                       files.get(), capture);
    }
    if (run.stopped) return false;
    return FinishOp(error);
  }
  catch (Exception & E) { if (error) *error = OpError(E); return false; }
  catch (...) { if (error) *error = g_lastTransferError.empty() ? T("unknown error") : g_lastTransferError; return false; }
}

bool remoteSpaceAvailable(const std::string & pathUtf8, SpaceInfo & info, std::string * error)
{
  ENGINE_LOCK;
  info = SpaceInfo();
  if (!remoteConnected()) { if (error) *error = T("not connected"); return false; }
  if (!g_terminal->IsCapable[fcCheckingSpaceAvailable]) { if (error) *error = T("The server does not tell how much space is available."); return false; }
  try
  {
    TSpaceAvailable sa;
    g_lastTransferError.clear();
    g_terminal->SpaceAvailable(FromU8(pathUtf8.empty() ? std::string("/") : pathUtf8), sa);
    if (!FinishOp(error)) return false;
    info.total = sa.BytesOnDevice; info.unused = sa.UnusedBytesOnDevice;
    info.totalForUser = sa.BytesAvailableToUser; info.unusedForUser = sa.UnusedBytesAvailableToUser;
    return true;
  }
  catch (Exception & E) { if (error) *error = OpError(E); return false; }
  catch (...) { if (error) *error = g_lastTransferError.empty() ? T("unknown error") : g_lastTransferError; return false; }
}

SessionInformation sessionInformation()
{
  ENGINE_LOCK;
  SessionInformation out;
  if (!remoteConnected()) return out;
  try
  {
    const TSessionInfo & si = g_terminal->GetSessionInfo();
    const TFileSystemInfo & fi = g_terminal->GetFileSystemInfo(true);
    auto row = [](std::vector<InfoRow> & to, const std::string & label, const UnicodeString & v) {
      if (!v.IsEmpty()) to.push_back(InfoRow{ label, ToU8(v) });
    };
    out.protocol = ToU8(fi.ProtocolName);
    out.encrypted = !si.SecurityProtocolName.IsEmpty();
    out.loginSecs = SecondsOf(si.LoginTime);
    row(out.session, T("Session protocol"), si.ProtocolName);
    row(out.session, T("File transfer protocol"), fi.ProtocolName);
    row(out.session, T("Cryptographic protocol"), si.SecurityProtocolName);
    if (si.CSCipher == si.SCCipher) row(out.session, T("Encryption algorithm"), si.CSCipher);
    else { row(out.session, T("Encryption algorithm (client to server)"), si.CSCipher); row(out.session, T("Encryption algorithm (server to client)"), si.SCCipher); }
    if (si.CSCompression == si.SCCompression) row(out.session, T("Compression"), si.CSCompression);
    else { row(out.session, T("Compression (client to server)"), si.CSCompression); row(out.session, T("Compression (server to client)"), si.SCCompression); }
    row(out.session, T("SSH protocol version"), si.SshVersionString);
    row(out.session, T("SSH implementation"), si.SshImplementation);
    row(out.session, T("Server host key fingerprint (SHA-256)"), si.HostKeyFingerprintSHA256);
    row(out.session, T("Server host key fingerprint (MD5)"), si.HostKeyFingerprintMD5);
    row(out.session, T("Certificate fingerprint (SHA-256)"), si.CertificateFingerprintSHA256);
    row(out.session, T("Certificate fingerprint (SHA-1)"), si.CertificateFingerprintSHA1);
    row(out.session, T("Remote system"), fi.RemoteSystem);
    struct { const char * label; TFSCapability cap; } caps[] = {
      { TN("Can change permissions"), fcModeChanging },
      { TN("Can change owner"), fcOwnerChanging },
      { TN("Can change group"), fcGroupChanging },
      { TN("Can execute arbitrary command"), fcAnyCommand },
      { TN("Can create symbolic link"), fcSymbolicLink },
      { TN("Can create hard link"), fcHardLink },
      { TN("Can lookup user groups"), fcUserGroupListing },
      { TN("Can duplicate remote files"), fcRemoteCopy },
      { TN("Can move remote files"), fcRemoteMove },
      { TN("Can check available space"), fcCheckingSpaceAvailable },
      { TN("Can calculate file checksum"), fcCalculatingChecksum },
      { TN("Native text (ASCII) mode transfers"), fcNativeTextMode },
      { TN("Can resume transfers"), fcResumeSupport },
      { TN("Can lock files"), fcLocking },
    };
    for (const auto & c : caps) out.capabilities.push_back(InfoRow{ T(c.label), fi.IsCapable[c.cap] ? T("Yes") : T("No") });
    out.additional = ToU8(fi.AdditionalInfo);
  }
  catch (...) {}
  return out;
}

//=== directory synchronization =============================================
namespace {
TSynchronizeChecklist * g_checklist = nullptr;
int g_syncParams = 0;                       // what it was collected with: applying needs the same
std::string g_syncLocal, g_syncRemote;
std::set<int> g_syncPartSizes;             // directories of which only a part could be counted
TransferSettings g_syncSettings;            // and these
bool g_syncLocalBoth = false;               // two directories of this computer (SyncOptions::localBoth): "remote" is the right one
std::vector<std::string> g_syncLeftOut;       // see synchronizeLeftOut

SyncItem SyncItemOf(int index)
{
  const TSynchronizeChecklist::TItem * it = g_checklist->Item[index];
  SyncItem si;
  si.index = index;
  si.kind = static_cast<SyncItem::Kind>(it->Action);
  si.checked = it->Checked;
  si.sizeKnown = it->HasSize() && g_syncPartSizes.count(index) == 0;
  switch (it->Action)
  {
    case TSynchronizeChecklist::saUploadNew: case TSynchronizeChecklist::saUploadUpdate: si.action = g_syncLocalBoth ? TN("Copy to the right") : TN("Upload"); break;
    case TSynchronizeChecklist::saDownloadNew: case TSynchronizeChecklist::saDownloadUpdate: si.action = g_syncLocalBoth ? TN("Copy to the left") : TN("Download"); break;
    case TSynchronizeChecklist::saDeleteRemote: si.action = g_syncLocalBoth ? TN("Delete on the right") : TN("Delete remote"); break;
    case TSynchronizeChecklist::saDeleteLocal: si.action = g_syncLocalBoth ? TN("Delete on the left") : TN("Delete local"); break;
    default: si.action = "?"; break;
  }
  auto below = [](const std::string & dir, const std::string & base) {
    std::string rel;
    if (dir.size() > base.size() && dir.compare(0, base.size(), base) == 0) rel = dir.substr(base.size());
    while (!rel.empty() && rel.front() == '/') rel.erase(0, 1);
    while (!rel.empty() && rel.back() == '/') rel.pop_back();
    return rel;
  };
  auto side = [&](const TSynchronizeChecklist::TItem::TFileInfo & f, const std::string & base) {
    SyncItem::Side x;
    x.dir = below(ToU8(f.Directory), base);
    x.size = si.sizeKnown ? f.Size : 0;
    x.mtimeSecs = SecondsOf(f.Modification);
    x.secondsKnown = (f.ModificationFmt == mfFull);
    return x;
  };
  si.local = side(it->Info1, g_syncLocal);
  si.remote = side(it->Info2, g_syncRemote);
  // The name with its directory below the synchronized one ("sub/deep/x.txt"): a checklist of a
  // tree otherwise lists same-named files of different directories alike.
  const std::string rel = it->IsRemoteOnly() ? si.remote.dir : si.local.dir;
  si.name = rel.empty() ? ToU8(it->GetFileName()) : rel + "/" + ToU8(it->GetFileName());
  si.isDir = it->IsDirectory;
  si.size = it->IsDirectory ? 0 : it->GetSize();
  return si;
}

// Does the disk of that directory tell "a" from "A"?
bool TellsCase(const std::string & dir)
{
#ifdef __APPLE__
  return ::pathconf(dir.c_str(), _PC_CASE_SENSITIVE) == 1;
#else
  // asked by an example, if there is one: the kind of the disk does not say it of every one
  std::error_code ec;
  for (std::filesystem::directory_iterator i(dir, ec), end; !ec && i != end; i.increment(ec))
  {
    const std::string name = i->path().filename().string(); std::string other = name;
    for (char & c : other) c = (c >= 'a' && c <= 'z') ? (char)(c - 32) : (c >= 'A' && c <= 'Z') ? (char)(c + 32) : c;
    struct stat a, b;
    if (other == name || ::lstat(i->path().c_str(), &a) != 0) continue;
    return ::lstat((i->path().parent_path() / other).c_str(), &b) != 0 || a.st_dev != b.st_dev || a.st_ino != b.st_ino;
  }
  struct statfs st;
  if (::statfs(dir.c_str(), &st) != 0) return true;
  switch ((unsigned long)st.f_type & 0xFFFFFFFFul)      // FAT, exFAT, CIFS, SMB2, SMB, HFS+
  { case 0x4D44ul: case 0x2011BAB0ul: case 0xFF534D42ul: case 0xFE534D42ul: case 0x517Bul: case 0x482Bul: return false; default: return true; }
#endif
}
// The engine's comparison needs a terminal, but no connection (WinSCP's local tab has one, too)
TTerminal * LocalTerminal()
{
  if (g_localTerminal) return g_localTerminal.get();
  EnsureEngineInited();                 // (it may be the first thing done: no session has been opened)
  g_localData.reset(new TSessionData(L""));
  g_localTerminal.reset(new TTerminal(g_localData.get(), Configuration));
  // what cannot be read is left out, and said
  g_localTerminal->OnQueryUser = [](TObject *, const UnicodeString & Query, TStrings * MoreMessages, unsigned int Answers, const TQueryParams *, unsigned int & Answer, TQueryType, void *)
  {
    if (g_lastTransferError.empty())
    {
      g_lastTransferError = ToU8(Query);
      for (int i = 0; MoreMessages != nullptr && i < MoreMessages->Count; i++) g_lastTransferError += "\n" + ToU8(MoreMessages->Strings[i]);
    }
    Answer = (Answers & qaSkip) ? qaSkip : (Answers & qaAbort) ? qaAbort : (Answers & qaCancel) ? qaCancel : qaOK;
  };
  g_localTerminal->OnProgress = [](TFileOperationProgressType & P) { if (g_opCancel && g_opCancel()) P.SetCancel(csCancel); };
  g_localTerminal->OnShowExtendedException = [](TTerminal *, Exception * E, void *)
  { if (E != nullptr && !IsLoggingFailure(*E) && g_lastTransferError.empty()) g_lastTransferError = ExceptionToU8(*E); };
  return g_localTerminal.get();
}
// Does the disk keep extended attributes itself? Else macOS has them in a file "._name" beside each file, which is not one of the user's
bool OwnAttributes(const std::string & dir)
{
#ifdef __APPLE__
  struct attrlist want = {}; want.bitmapcount = ATTR_BIT_MAP_COUNT; want.volattr = ATTR_VOL_INFO | ATTR_VOL_CAPABILITIES;
  struct __attribute__((packed)) { u_int32_t length; vol_capabilities_attr_t can; } has;
  struct statfs st;
  if (::statfs(dir.c_str(), &st) != 0 || ::getattrlist(st.f_mntonname, &want, &has, sizeof(has), 0) != 0) return true;
  return (has.can.valid[VOL_CAPABILITIES_INTERFACES] & has.can.capabilities[VOL_CAPABILITIES_INTERFACES] & VOL_CAP_INT_EXTENDED_ATTR) != 0;
#else
  (void)dir; return true;
#endif
}
// What the comparison of two local directories leaves out, on both sides: what cannot be compared, or would be mistaken for something else
class LeaveOut
{
public:
  LeaveOut(const std::string & left, const std::string & right, bool tellCase) : FTellCase(tellCase), FOwn { OwnAttributes(left), OwnAttributes(right) } {}
  void pair(const std::string & left, const std::string & right) { FOther[bare(left)] = { bare(right), 0 }; FOther[bare(right)] = { bare(left), 1 }; }
  bool operator()(const std::string & file)
  {
    const size_t slash = file.find_last_of('/');
    const std::string dir = bare(file.substr(0, slash + 1)), name = file.substr(slash + 1);
    const auto there = FOther.find(dir);
    if (there == FOther.end()) return false;
    const int side = there->second.second; const std::string & otherDir = there->second.first;
    // the name of a file that is being copied, or was when the program was killed (CopyOneFile)
    if (name.size() == 15 && name.compare(0, 9, ".freescp-") == 0) return true;
    struct stat st, other;
    if (!FOwn[side] && name.size() > 2 && name.compare(0, 2, "._") == 0 && ::lstat((dir + "/" + name.substr(2)).c_str(), &st) == 0) return true;
    if (::lstat(file.c_str(), &st) != 0) return false;
    // Links are compared as links. One that leads into another file, or another directory, would have that one changed
    const std::string counterpart = otherDir + "/" + name;
    const bool exists = ::lstat(counterpart.c_str(), &other) == 0;
    if (exists && (S_ISLNK(st.st_mode) || S_ISLNK(other.st_mode)))
    {
      std::error_code a, b;
      const bool same = S_ISLNK(st.st_mode) && S_ISLNK(other.st_mode) && std::filesystem::read_symlink(file, a) == std::filesystem::read_symlink(counterpart, b) && !a && !b;
      if (!same) say(S_ISLNK(st.st_mode) ? file : counterpart);
      return true;
    }
    if (!S_ISREG(st.st_mode) && !S_ISDIR(st.st_mode) && !S_ISLNK(st.st_mode)) { say(file); return true; }         // (reading a pipe would wait for ever)
    // Two files here whose names are one for the other disk: which of them is the one over there? The wrong one was overwritten, or deleted.
    if (!FTellCase && (twice(dir).count(winscp_local_key(name, true)) != 0 || twice(otherDir).count(winscp_local_key(name, true)) != 0)) { say(file); return true; }
    return false;
  }
private:
  static std::string bare(std::string d) { while (d.size() > 1 && d.back() == '/') d.pop_back(); return d; }
  void say(const std::string & what) { if (std::find(g_syncLeftOut.begin(), g_syncLeftOut.end(), what) == g_syncLeftOut.end()) g_syncLeftOut.push_back(what); }
  const std::set<std::string> & twice(const std::string & dir)
  {
    const auto known = FTwice.find(dir);
    if (known != FTwice.end()) return known->second;
    std::set<std::string> & r = FTwice[dir], once; std::error_code ec;
    for (std::filesystem::directory_iterator i(dir, ec), end; !ec && i != end; i.increment(ec))
      if (const std::string key = winscp_local_key(i->path().filename().string(), true); !once.insert(key).second) r.insert(key);
    return r;
  }
  bool FTellCase, FOwn[2];
  std::map<std::string, std::pair<std::string, int>> FOther;       // directory -> the one it is compared with, and its own side
  std::map<std::string, std::set<std::string>> FTwice;
};
// "" = the two can be synchronized
std::string CannotSynchronize(const std::string & left, const std::string & right)
{
  namespace fs = std::filesystem;
  std::error_code ec;
  for (const std::string & d : { left, right }) if (!fs::is_directory(d, ec)) return T("The directory \"%1\" does not exist.", d);
  // Into itself: every run would copy the copies of the one before, and "Delete files" the originals
  for (const auto & pair : { std::make_pair(left, right), std::make_pair(right, left) })
  {
    struct stat outer, up;
    if (::stat(pair.first.c_str(), &outer) != 0) return T("The directory \"%1\" does not exist.", pair.first);
    for (fs::path p = fs::canonical(pair.second, ec); !ec && !p.empty(); p = p.parent_path())
    {
      if (::stat(p.c_str(), &up) == 0 && up.st_dev == outer.st_dev && up.st_ino == outer.st_ino) return T("The two directories are the same, or one of them is inside the other.");
      if (p == p.root_path()) break;
    }
    if (ec) return ec.message();
  }
  return std::string();
}
} // namespace

std::vector<std::string> synchronizeLeftOut() { ENGINE_LOCK; return g_syncLeftOut; }

std::vector<SyncItem> synchronizeCompare(const std::string & localDir, const std::string & remoteDir, const SyncOptions & o,
                                         const std::function<bool(const std::string & dir)> & progress, std::string * error,
                                         const TransferSettings * settings)
{
  ENGINE_LOCK;
  std::vector<SyncItem> out;
  if (error) error->clear();
  if (!o.localBoth && !remoteConnected()) { if (error) *error = T("not connected"); return out; }
  synchronizeRelease();
  g_syncLeftOut.clear();
  if (o.localBoth)
  { if (const std::string why = CannotSynchronize(localDir, remoteDir); !why.empty()) { if (error) *error = why; return out; } }
  else
  {
    std::error_code ec;      // the engine compares a missing local directory as an empty one
    if (!std::filesystem::is_directory(localDir, ec)) { if (error) *error = T("The local directory \"%1\" does not exist.", localDir); return out; }
  }
  bool stopped = false;
  try
  {
    const TTerminal::TSynchronizeMode m = (o.direction == 1) ? TTerminal::smLocal : (o.direction == 2) ? TTerminal::smBoth : TTerminal::smRemote;
    // the combinations WinSCP's dialog allows (TFullSynchronizeDialog::UpdateControls)
    const bool both = (o.direction == 2), times = (o.mode == 2) && !o.localBoth, mirror = (o.mode == 1) && !both;
    int params = TTerminal::spNoConfirmation;
    if (times) params |= TTerminal::spTimestamp | TTerminal::spExistingOnly | (o.subdirs ? 0 : TTerminal::spNoRecurse);
    else params |= o.subdirs ? TTerminal::spSubDirs : TTerminal::spNoRecurse;
    if (mirror) params |= TTerminal::spMirror;
    if (o.del && !both && !times) params |= TTerminal::spDelete;
    if (o.existingOnly) params |= TTerminal::spExistingOnly;
    if (!o.byTime && !both && !times) params |= TTerminal::spNotByTime;
    if (o.bySize && !both) params |= TTerminal::spBySize;
    if (o.byChecksum && !both && !times) params |= TTerminal::spByChecksum;
    // (two disks can be asked: taken for two files where they are one, the new one would be copied and then deleted as "obsolete")
    if (o.localBoth ? TellsCase(localDir) && TellsCase(remoteDir) : o.caseSensitive) params |= TTerminal::spCaseSensitive;
    if (o.localBoth) params |= TTerminal::spLocalLocal;
    g_lastTransferError.clear();
    g_syncSettings = o.localBoth ? TransferSettings() : SettingsInUse(settings);
    // TFullSynchronizeDialog::GetCopyParams: comparing by time makes no sense for files that do not keep it
    if (!(params & TTerminal::spNotByTime)) g_syncSettings.preserveTime = true;
    g_syncSettings.newerOnly = false;
    TCopyParamType cp; FillCopyParam(cp, g_syncSettings);
    g_syncParams = params; g_syncLocal = localDir; g_syncRemote = remoteDir; g_syncLocalBoth = o.localBoth;
    TSynchronizeDirectory step;
    std::unique_ptr<LeaveOut> leaveOut; struct Hook { ~Hook() { WinscpLeaveOutLocalFile = nullptr; } } hook;
    if (o.localBoth)
    {
      leaveOut.reset(new LeaveOut(localDir, remoteDir, (params & TTerminal::spCaseSensitive) != 0));
      WinscpLeaveOutLocalFile = [&leaveOut](const UnicodeString & file) { return (*leaveOut)(ToU8(file)); };
    }
    if (o.localBoth)
      step = [&](const UnicodeString & Left, const UnicodeString & Right, bool & Continue, bool, const TSynchronizeOptions *)
      {
        if (stopped || (progress && !progress(ToU8(Left)))) { stopped = true; Continue = false; return; }
        leaveOut->pair(ToU8(Left), ToU8(Right));
      };
    else if (progress)
      step = [&](const UnicodeString & Local, const UnicodeString &, bool & Continue, bool, const TSynchronizeOptions *)
      { if (stopped || !progress(ToU8(Local))) { stopped = true; Continue = false; } };
    TSynchronizeOptions options;                // (owns the filter)
    if (o.selectedOnly)
    {
      auto * names = new TStringList(); options.Filter = names;
      // (as they are written: WinSCP does not tell "A" from "a" here, and would take a file along that was not selected)
      names->CaseSensitive = true; names->Duplicates = Types::dupAccept;
      for (const std::string & n : o.selected) names->Add(FromU8(n));
      names->Sort();
    }
    TTerminal * const terminal = o.localBoth ? LocalTerminal() : g_terminal.get();
    g_checklist = terminal->SynchronizeCollect(FromU8(localDir), FromU8(remoteDir), m, &cp, params, step, &options);
    if (stopped) { synchronizeRelease(); return out; }
    // With the wrong key every remote file has a name of its own: "Delete files" would have deleted all that is there
    // (or here), and the rest would have been uploaded once more.
    if (!o.localBoth && g_terminal->IsEncryptingFiles() && g_checklist != nullptr && error != nullptr)
      for (int i = 0; i < g_checklist->Count && error->empty(); i++)
      {
        const TSynchronizeChecklist::TItem * it = g_checklist->Item[i];
        if (it->IsRemoteOnly() && TEncryption::IsEncryptedFileName(it->GetFileName()))
          *error = T("\"%1\" has names that cannot be decrypted with the encryption key of this session, or that are there twice, such as \"%2\". Nothing was compared or changed.\n\nIf the key is right, leave them out with the file mask  | *.aesctr.enc", ToU8(UnixExcludeTrailingBackslash(it->Info2.Directory)), ToU8(it->GetFileName()));
      }
    if (error && !error->empty()) { synchronizeRelease(); return out; }
    if (g_checklist != nullptr) for (int i = 0; i < g_checklist->Count; i++) out.push_back(SyncItemOf(i));
    // a directory that cannot be read is reported, not thrown: without this it compared as empty
    if (error && !g_lastTransferError.empty()) { *error = g_lastTransferError; synchronizeRelease(); out.clear(); }
  }
  catch (Exception & E) { if (error && !stopped) *error = ExceptionToU8(E); synchronizeRelease(); out.clear(); }
  catch (...) { if (error && !stopped) *error = T("unknown error"); synchronizeRelease(); out.clear(); }
  return out;
}

std::vector<SyncItem> synchronizeCollect(const std::string & localDir, const std::string & remoteDir,
                                         int mode, bool del, std::string * error, bool subdirs, const TransferSettings * settings,
                                         bool existingOnly, const std::vector<std::string> & only)
{
  SyncOptions o; o.selectedOnly = !only.empty(); o.selected = only; o.existingOnly = existingOnly; o.direction = (mode == 1) ? 1 : (mode == 2) ? 2 : 0; o.del = del; o.subdirs = subdirs;
  std::vector<SyncItem> out;
  // The checklist also carries what the engine noticed but will NOT do with these options (e.g. files that
  // exist only on the target when "delete" is off): unchecked items. SynchronizeApply skips them, so they are
  // not changes to show.
  for (const SyncItem & i : synchronizeCompare(localDir, remoteDir, o, nullptr, error, settings)) if (i.checked) out.push_back(i);
  return out;
}

SyncItem synchronizeSet(int index, bool checked, bool reverse)
{
  ENGINE_LOCK;
  if (g_checklist == nullptr || index < 0 || index >= g_checklist->Count) return SyncItem();
  const TSynchronizeChecklist::TItem * it = g_checklist->Item[index];
  g_checklist->Update(it, checked, reverse ? TSynchronizeChecklist::Reverse(it->Action) : it->Action);
  return SyncItemOf(index);
}

bool synchronizeMove(const std::vector<int> & from, int to, std::vector<int> & moved, std::string * error)
{
  ENGINE_LOCK;
  typedef TSynchronizeChecklist C;
  moved.clear();
  auto fail = [error](const std::string & why) { if (error) *error = why.empty() ? T("unknown error") : why; return false; };
  auto valid = [](int i) { return g_checklist != nullptr && i >= 0 && i < g_checklist->Count; };
  if (!valid(to) || from.empty()) return fail(T("nothing to synchronize"));
  const C::TItem * target = g_checklist->Item[to];
  const bool remote = target->Action == C::saUploadNew;
  if (!remote && target->Action != C::saDownloadNew) return fail("");
  bool allDirs = true;
  for (int i : from)
  {
    if (!valid(i) || g_checklist->Item[i]->Action != (remote ? C::saDeleteRemote : C::saDeleteLocal)) return fail("");
    allDirs = allDirs && g_checklist->Item[i]->IsDirectory;
  }
  const bool into = from.size() > 1 || allDirs != target->IsDirectory;       // (else it is this one that got another name or place)
  if (into && !target->IsDirectory) return fail("");
  if ((remote ? target->Info2.Directory : target->Info1.Directory).IsEmpty() || (remote ? target->Info1.FileName : target->Info2.FileName).IsEmpty()) return fail("");
  const bool server = remote && !g_syncLocalBoth;
  if (server && !remoteConnected()) return fail(T("not connected"));
  if (server && !g_terminal->IsCapable[fcRemoteMove]) return fail(T("The server does not support moving files."));
  try
  {
    // where the new one would be made
    const auto & there = remote ? target->Info2 : target->Info1; const auto & source = remote ? target->Info1 : target->Info2;
    const UnicodeString place = server ? UnixCombinePaths(there.Directory, source.FileName)
                                       : FromU8(ToU8(there.Directory) + (ToU8(there.Directory).back() == '/' ? "" : "/") + ToU8(source.FileName));
    TCopyParamType cp; FillCopyParam(cp, g_syncSettings);
    g_lastTransferError.clear(); g_userDeclined = false;
    if (into && server) g_terminal->CreateTargetDirectory(place, faDirectory, &cp);
    if (into && !server) { std::error_code ec; std::filesystem::create_directories(ToU8(place), ec); if (ec) return fail(T("Error creating directory '%1'.", ToU8(place)) + "\n\n" + ec.message()); }
    for (int i : from)
    {
      const C::TItem * it = g_checklist->Item[i];
      if (server)
      {
        const UnicodeString full = UnixExcludeTrailingBackslash(it->GetRemotePath()), now = into ? UnixCombinePaths(place, it->Info2.FileName) : place;
        if (it->IsDirectory && AS().params.o.protocol == Protocol::S3) return fail(T("Moving or renaming a folder is not supported on S3 (the files in it can be moved)."));
        TNames names(g_terminal.get(), { full, now }, true);
        if (g_terminal->FileExists(now)) return fail(T("\"%1\" already exists and was kept.", ToU8(now)));
        std::unique_ptr<TStrings> files(new TStringList());
        files->AddObject(full, it->RemoteFile);
        const bool ok = g_terminal->MoveFiles(files.get(), UnixExtractFileDir(now), DelimitFileNameMask(UnixExtractFileName(now)), false);
        if (!g_lastTransferError.empty()) return fail(g_lastTransferError);
        if (g_userDeclined) return fail(T("\"%1\" already exists and was kept.", ToU8(now)));
        if (!ok) return fail(T("The file could not be moved."));
      }
      else
      {
        const std::string full = ToU8(remote ? it->GetLocalPath2() : it->GetLocalPath()), now = into ? ToU8(place) + "/" + ToU8((remote ? it->Info2 : it->Info1).FileName) : ToU8(place);
        const int e = renameToNew(full, now);
        if (e == EEXIST) return fail(T("\"%1\" already exists and was kept.", now));
        if (e != 0) return fail(T("The file could not be moved.") + "\n\n" + full + "\n\n" + std::strerror(e));
      }
      g_checklist->Update(it, false, it->Action);
      moved.push_back(i);
    }
    if (!into) g_checklist->Update(target, false, target->Action);
    return true;
  }
  catch (Exception & E) { return fail(OpError(E)); }
  catch (...) { return fail(g_lastTransferError); }
}

namespace {
// Is the file still the one that was compared? (an hour's difference is the clock's, not the file's)
bool AsCompared(const std::string & path, const TSynchronizeChecklist::TItem::TFileInfo & was)
{
  struct stat st;
  if (::stat(path.c_str(), &st) != 0 || S_ISDIR(st.st_mode) || (std::int64_t)st.st_size != was.Size) return false;
  const std::int64_t apart = std::llabs(localSeconds(st.st_mtime) - SecondsOf(was.Modification));
  return apart <= 2 || std::llabs(apart - 3600) <= 2;
}
// WinSCP has the Windows shell do this (TSynchronizeChecklistFileOperation). Deletions first: they make room, and a name that differs only in how it is
// written is free for the new file. What fails is said, and the rest is done all the same.
bool ApplyLocal(std::string * error, SyncStatistics & st)
{
  typedef TSynchronizeChecklist C;
  std::vector<std::string> problems; bool stopped = false;
  if (const std::string why = CannotSynchronize(g_syncLocal, g_syncRemote); !why.empty()) { if (error) *error = why; return false; }      // (a stick may have been pulled out)
  auto step = [&](const std::filesystem::path & file, std::int64_t done, std::int64_t total) {
    if (!stopped && g_progressCb) { TransferProgress tp; tp.file = file.string(); tp.transferred = done; tp.total = total; stopped = g_progressCb(tp); }
    return !stopped; };
  for (const bool deleting : { true, false })
    for (int n = 0; n < g_checklist->Count && !stopped; n++)
    {
      const C::TItem * it = g_checklist->Item[n];
      if (!it->Checked || it->Action == C::saNone || (it->Action == C::saDeleteRemote || it->Action == C::saDeleteLocal) != deleting) continue;
      std::string why;
      if (deleting)
      {
        const bool right = it->Action == C::saDeleteRemote;
        const std::string path = ToU8(right ? it->GetLocalPath2() : it->GetLocalPath());
        struct stat now;
        if (!step(path, 0, 0)) break;
        if (::lstat(path.c_str(), &now) != 0 && errno == ENOENT) continue;
        if (!it->IsDirectory && !S_ISLNK(now.st_mode) && !AsCompared(path, right ? it->Info2 : it->Info1)) why = T("It was changed after the comparison, and was kept.");
        else if (g_localDeleter) { if (!g_localDeleter(path, &why) && why.empty()) why = T("unknown error"); }
        else { std::error_code ec; std::filesystem::remove_all(path, ec); if (ec) why = ec.message(); }
        if (why.empty()) ++(right ? st.deletedRemote : st.deletedLocal);
        else problems.push_back(T("\"%1\" could not be deleted.\n%2", path, why));
        continue;
      }
      const bool toRight = it->Action == C::saUploadNew || it->Action == C::saUploadUpdate, update = it->Action == C::saUploadUpdate || it->Action == C::saDownloadUpdate;
      const auto & source = toRight ? it->Info1 : it->Info2; const auto & target = toRight ? it->Info2 : it->Info1;
      const std::string from = ToU8(toRight ? it->GetLocalPath() : it->GetLocalPath2());
      const std::string dir = ToU8(toRight ? it->GetLocalTarget2() : it->GetLocalTarget()), to = dir + ToU8(update ? target.FileName : source.FileName);
      std::int64_t files = 0, bytes = 0;
      std::error_code ec; struct stat a, b;
      if (update && !AsCompared(to, target)) why = T("It was changed after the comparison, and was kept.");
      else if (ontoItself(from, dir, ToU8(update ? target.FileName : source.FileName)) || (update && ::stat(from.c_str(), &a) == 0 && ::stat(to.c_str(), &b) == 0 && a.st_dev == b.st_dev && a.st_ino == b.st_ino)) why = T("The source and the target are the same.");
      else
      {
        auto counting = [&](const std::filesystem::path & file, std::int64_t done, std::int64_t total) { if (done == 0) { ++files; bytes += total; } return step(file, done, total); };
        // (a new link stays a link)
        std::vector<CopyFailure> failures; bool ended = false;
        CopyLocal(update ? std::filesystem::canonical(from, ec) : std::filesystem::path(from), to, update, failures, ended, counting);
        for (const CopyFailure & f : failures) { problems.push_back(T("\"%1\" could not be copied.\n%2", f.file, f.why)); struct stat bad; if (files > 0 && ::stat(f.file.c_str(), &bad) == 0 && S_ISREG(bad.st_mode)) { --files; bytes -= bad.st_size; } }
        if (ended && files > 0) --files;                 // (the one in the middle of which it was stopped)
        (toRight ? st.uploaded : st.downloaded) += files; (toRight ? st.uploadedBytes : st.downloadedBytes) += std::max<std::int64_t>(0, bytes);
      }
      if (!why.empty()) problems.push_back(T("\"%1\" could not be copied.\n%2", from, why));
    }
  if (problems.empty()) return true;
  if (error)
  {
    const size_t shown = 5;
    for (size_t i = 0; i < problems.size() && i < shown; i++) *error += (i > 0 ? "\n\n" : "") + problems[i];
    if (problems.size() > shown) *error += "\n\n" + T("... and %1 more.", std::to_string(problems.size() - shown));
  }
  for (const std::string & p : problems) LogLine("synchronize: " + p);
  return false;
}
}

bool synchronizeApply(std::string * error, SyncStatistics * statistics)
{
  ENGINE_LOCK;
  if (g_checklist == nullptr) { if (error) *error = T("nothing to synchronize"); return false; }
  if (g_syncLocalBoth)
  {
    SyncStatistics local; if (error) error->clear();
    const bool ok = ApplyLocal(error, local);
    if (statistics) *statistics = local;
    return ok;
  }
  TFileOperationStatistics st;
  auto report = [&] {
    if (statistics == nullptr) return;
    statistics->uploaded = st.FilesUploaded; statistics->uploadedBytes = st.TotalUploaded;
    statistics->downloaded = st.FilesDownloaded; statistics->downloadedBytes = st.TotalDownloaded;
    statistics->deletedLocal = st.FilesDeletedLocal; statistics->deletedRemote = st.FilesDeletedRemote;
  };
  try
  {
    TCopyParamType cp; FillCopyParam(cp, g_syncSettings);
    g_lastTransferError.clear();
    TNames names(g_terminal.get(), { FromU8(g_syncRemote) }, true);
    g_terminal->SynchronizeApply(g_checklist, &cp, g_syncParams, nullptr, nullptr, nullptr, nullptr, &st);
    report();
    // a file that could not be transferred is reported through the error query (and skipped), not thrown
    if (!g_lastTransferError.empty()) { if (error) *error = g_lastTransferError; return false; }
    return true;
  }
  catch (Exception & E) { report(); if (error) *error = ExceptionToU8(E); return false; }
  catch (...) { report(); if (error) *error = T("unknown error"); return false; }
}

void synchronizeRelease() { delete g_checklist; g_checklist = nullptr; g_syncPartSizes.clear(); }

SyncItem synchronizeItem(int index)
{
  ENGINE_LOCK;
  return g_checklist == nullptr || index < 0 || index >= g_checklist->Count ? SyncItem() : SyncItemOf(index);
}

bool synchronizeCalculateSize(const std::vector<int> & indexes, const std::function<bool(const std::string & name)> & step, std::string * error)
{
  ENGINE_LOCK;
  if (!g_syncLocalBoth && !remoteConnected()) { if (error) *error = T("not connected"); return false; }
  TTerminal * const terminal = g_syncLocalBoth ? LocalTerminal() : g_terminal.get();
  TCopyParamType cp; FillCopyParam(cp, g_syncSettings);
  bool complete = true; int failed = 0;
  // (one by one: given several, the engine mixes the sizes up when one of them does not exist anymore)
  for (int i : indexes)
  {
    if (g_checklist == nullptr || i < 0 || i >= g_checklist->Count) continue;
    const TSynchronizeChecklist::TItem * it = g_checklist->Item[i];
    if (!it->IsDirectory || (!it->IsLocalOnly() && !it->IsRemoteOnly())) continue;
    const std::string name = SyncItemOf(i).name;
    bool stopped = !step(name);
    if (stopped) return false;
    g_lastTransferError.clear();
    std::string why;
    g_opCancel = [&] { return stopped = stopped || !step(name); };
    try
    {
      std::error_code ec;
      const std::string here = ToU8(it->IsLocalOnly() ? it->GetLocalPath() : g_syncLocalBoth ? it->GetLocalPath2() : UnicodeString());
      if (!here.empty() && !std::filesystem::is_directory(here, ec)) why = T("The local directory \"%1\" does not exist.", here);
      else { TSynchronizeChecklist::TItemList one; one.push_back(it); terminal->SynchronizeChecklistCalculateSize(g_checklist, one, &cp, g_syncParams); }
    }
    catch (Exception & E) { why = OpError(E); }
    catch (...) { why = T("unknown error"); }
    g_opCancel = nullptr;
    if (why.empty()) why = g_lastTransferError;
    if (stopped || !why.empty()) g_syncPartSizes.insert(i); else g_syncPartSizes.erase(i);
    if (stopped) return false;
    if (!why.empty())
    {
      complete = false;
      if (error && ++failed <= 5) *error += (error->empty() ? "" : "\n\n") + (failed == 5 ? std::string("\xE2\x80\xA6") : name + "\n" + why);
      if (!g_syncLocalBoth && sessionLost()) return false;
    }
  }
  return complete;
}

bool synchronizePaths(int index, std::string & local, std::string & remote)
{
  ENGINE_LOCK;
  if (g_syncLocalBoth) return false;                   // (one of them on the server)
  if (g_checklist == nullptr || index < 0 || index >= g_checklist->Count) return false;
  const TSynchronizeChecklist::TItem * it = g_checklist->Item[index];
  if (it->IsLocalOnly() || it->IsRemoteOnly() || it->RemoteFile == nullptr) return false;
  local = ToU8(it->GetLocalPath()); remote = ToU8(it->GetRemotePath());
  return true;
}

bool synchronizeFetch(int index, const std::string & localDir, std::string * error)
{
  ENGINE_LOCK;
  if (!remoteConnected()) { if (error) *error = T("not connected"); return false; }
  std::string local, remote;
  if (!synchronizePaths(index, local, remote)) { if (error) *error = T("nothing to synchronize"); return false; }
  try
  {
    TNames names(g_terminal.get(), { FromU8(remote) }, false);
    std::unique_ptr<TStrings> files(new TStringList());
    files->AddObject(FromU8(remote), g_checklist->Item[index]->RemoteFile);
    TCopyParamType cp; FillPlainCopyParam(cp);
    g_lastTransferError.clear();
    const bool ok = g_terminal->CopyToLocal(files.get(), IncludeTrailingBackslash(FromU8(localDir)), &cp, cpNoConfirmation, nullptr);
    if (!g_lastTransferError.empty()) { if (error) *error = g_lastTransferError; return false; }
    if (!ok && error) *error = T("unknown error");
    return ok;
  }
  catch (Exception & E) { if (error) *error = OpError(E); return false; }
  catch (...) { if (error) *error = T("unknown error"); return false; }
}

//=== find files / directory sizes ===========================================
bool remoteFind(const std::string & dir, const std::string & mask,
                const std::function<bool(const FoundFile &)> & onFound,
                const std::function<bool(const std::string &)> & onDirectory, std::string * error)
{
  ENGINE_LOCK;
  if (!remoteConnected()) { if (error) *error = T("not connected"); return false; }
  g_lastTransferError.clear();
  try
  {
    TFileMasks masks;
    masks.Masks = FromU8(mask.empty() ? std::string("*") : mask);   // throws on a malformed mask
    UnicodeString start = FromU8(dir.empty() ? std::string("/") : dir);
    g_terminal->FilesFind(start, masks,
      [&](TTerminal *, const UnicodeString FileName, const TRemoteFile * File, bool & Cancel)
      {
        FoundFile f;
        f.path = ToU8(UnixExcludeTrailingBackslash(FileName));
        f.dir = ToU8(UnixExcludeTrailingBackslash(UnixExtractFilePath(FromU8(f.path))));
        if (f.dir.empty()) f.dir = "/";
        f.name = ToU8(UnixExtractFileName(FromU8(f.path)));
        if (File != nullptr)
        {
          f.isDir = File->IsDirectory;
          f.size = File->IsDirectory ? 0 : File->Size;
          f.modified = ToU8(File->ModificationStr);
          f.mtimeSecs = SecondsOf(File->Modification); f.mtimeHasSeconds = (File->ModificationFmt == mfFull);
        }
        if (onFound && onFound(f)) Cancel = true;
      },
      [&](TTerminal *, const UnicodeString Directory, bool & Cancel)
      {
        if (onDirectory && onDirectory(ToU8(Directory))) Cancel = true;
      });
    // a directory that cannot be read is reported through OnShowExtendedException and skipped
    if (!g_lastTransferError.empty() && error) *error = g_lastTransferError;
    return true;
  }
  catch (Exception & E) { if (error) *error = g_lastTransferError.empty() ? ExceptionToU8(E) : g_lastTransferError; return false; }
  catch (...) { if (error) *error = T("unknown error"); return false; }
}

bool localFind(const std::string & dir, const std::string & mask,
               const std::function<bool(const FoundFile &)> & onFound,
               const std::function<bool(const std::string &)> & onDirectory, std::string * error)
{
  namespace fs = std::filesystem;
  try
  {
    // No engine session involved, but TFileMasks (the same mask language as the remote search) is engine code.
    { ENGINE_LOCK; EnsureEngineInited(); }
    TFileMasks masks;
    masks.Masks = FromU8(mask.empty() ? std::string("*") : mask);
    masks.NoImplicitMatchWithDirExcludeMask = true;
    masks.AllDirsAreImplicitlyIncluded = true;
    std::error_code ec;
    if (!fs::is_directory(dir, ec)) { if (error) *error = T("Directory '%1' does not exist.", dir); return false; }
    std::vector<std::string> pending{ dir };
    while (!pending.empty())
    {
      std::string cur = pending.back(); pending.pop_back();
      if (onDirectory && onDirectory(cur)) return true;
      std::vector<fs::directory_entry> entries;
      for (fs::directory_iterator it(cur, fs::directory_options::skip_permission_denied, ec), end; !ec && it != end; it.increment(ec))
        entries.push_back(*it);
      std::sort(entries.begin(), entries.end(), [](const fs::directory_entry & a, const fs::directory_entry & b) { return a.path() < b.path(); });
      for (const fs::directory_entry & e : entries)
      {
        std::error_code e2;
        const bool isLink = e.is_symlink(e2);
        const bool isDir = e.is_directory(e2);
        FoundFile f;
        f.path = e.path().string();
        f.dir = cur;
        f.name = e.path().filename().string();
        f.isDir = isDir;
        f.size = (!isDir && e.is_regular_file(e2)) ? static_cast<std::int64_t>(e.file_size(e2)) : 0;
        TFileMasks::TParams params;
        params.Size = f.size;
        struct stat st;
        if (::stat(f.path.c_str(), &st) == 0)
        {
          struct tm lt; time_t t = st.st_mtime; localtime_r(&t, &lt);
          TDateTime when = EncodeDate(lt.tm_year + 1900, lt.tm_mon + 1, lt.tm_mday) + EncodeTime(lt.tm_hour, lt.tm_min, lt.tm_sec, 0);
          params.Modification = when;
          f.modified = ToU8(when.DateTimeString());
          f.mtimeSecs = SecondsOf(when);
        }
        // Same rule as the engine's remote search (TTerminal::FileFind): a directory that is only
        // "implicitly" included (so that its contents get searched) is not itself a result, and a
        // directory the mask excludes is not descended into. Paths here use '/', i.e. the mask
        // code's "remote" flavour.
        bool implicitMatch = false;
        if (masks.Matches(FromU8(f.path), false, isDir, &params, false, implicitMatch))
        {
          if (!implicitMatch && onFound && onFound(f)) return true;
          if (isDir && !isLink) pending.push_back(f.path);    // do not follow directory symlinks (cycles)
        }
      }
    }
    return true;
  }
  catch (Exception & E) { if (error) *error = ExceptionToU8(E); return false; }
  catch (...) { if (error) *error = T("unknown error"); return false; }
}

bool remoteCalculateSize(const std::string & name, SizeResult & result,
                         const std::function<bool()> & cancelled, std::string * error)
{
  ENGINE_LOCK;
  result = SizeResult();
  if (!remoteConnected()) { if (error) *error = T("not connected"); return false; }
  g_lastTransferError.clear();
  try
  {
    TRemoteFile * rf = FindInListing(FromU8(name));
    if (rf == nullptr) { if (error) *error = T("file not in current listing"); return false; }
    std::unique_ptr<TStrings> files(new TStringList());
    files->AddObject(UnixExcludeTrailingBackslash(rf->FullFileName), rf);
    TCalculateSizeStats stats;
    TCalculateSizeParams params;
    params.Stats = &stats;
    __int64 size = 0;
    g_opCancel = cancelled;
    bool ok;
    try { ok = g_terminal->CalculateFilesSize(files.get(), size, params); }
    catch (...) { g_opCancel = nullptr; throw; }
    g_opCancel = nullptr;
    result.bytes = size; result.files = stats.Files; result.dirs = stats.Directories;
    if (cancelled && cancelled()) return false;
    if (!ok && error) *error = g_lastTransferError.empty() ? T("Could not read every directory.") : g_lastTransferError;
    return ok;
  }
  catch (Exception & E)
  {
    if (cancelled && cancelled()) return false;
    if (error) *error = g_lastTransferError.empty() ? ExceptionToU8(E) : g_lastTransferError;
    return false;
  }
  catch (...) { if (error && !(cancelled && cancelled())) *error = T("unknown error"); return false; }
}

bool localCalculateSize(const std::string & path, SizeResult & result,
                        const std::function<bool()> & cancelled, std::string * error)
{
  namespace fs = std::filesystem;
  result = SizeResult();
  std::error_code ec;
  fs::file_status st = fs::symlink_status(path, ec);
  if (ec) { if (error) *error = ec.message(); return false; }
  if (!fs::is_directory(st))
  {
    result.files = 1;
    if (fs::is_regular_file(st)) result.bytes = static_cast<std::int64_t>(fs::file_size(path, ec));
    return true;
  }
  result.dirs = 1;
  int n = 0;
  for (fs::recursive_directory_iterator it(path, fs::directory_options::skip_permission_denied, ec), end; !ec && it != end; it.increment(ec))
  {
    if (cancelled && (++n % 256 == 0) && cancelled()) return false;
    std::error_code e2;
    if (it->is_symlink(e2)) { ++result.files; continue; }          // count the link, not its target
    if (it->is_directory(e2)) ++result.dirs;
    else { ++result.files; if (it->is_regular_file(e2)) result.bytes += static_cast<std::int64_t>(it->file_size(e2)); }
  }
  if (ec) { if (error) *error = ec.message(); return false; }
  return true;
}

void disconnectSftp()   // closes + removes the ACTIVE session (tab)
{
  ENGINE_LOCK;
  DropActiveSession();
}

//--- session tabs ---
//--- the transfer queue --------------------------------------------------------
namespace {
// A copy from one session to another one (or within one that cannot do it itself): downloaded into a private directory and
// uploaded from there, as WinSCP does it. It is one item of the queue; behind it are two of the engine's, one after the other.
struct Relay
{
  int from = 0, to = 0;                     // the sessions
  std::string staging, name;                // the temporary copy is staging/name
  std::string reads, writes, target;        // "server:path"; target: the path that is written
  TCopyParamType upload; int params = 0;    // of the second step
  bool downloaded = false, uploading = false;
  bool leftOut = false, cancel = false, stopped = false;
  bool decrypted = false;                   // the session they come from encrypts files
  TQueueItemProxy * first = nullptr;        // the finished first step, until the engine has forgotten it
};
struct QueueEntry
{
  std::shared_ptr<Relay> relay;
  engine::QueueItem item;
  bool ended = false;           // Done / Failed / Cancelled is final
  bool cancelWanted = false;    // not possible at that moment (it was just starting or ending): tried again
  std::shared_ptr<std::atomic<bool>> skipped, appending, appendBroken;
  std::shared_ptr<FileLog> files, sending;      // sending: of the second step of a copy between servers
  std::shared_ptr<TransferGroup> group = std::make_shared<TransferGroup>();   // shared by what was added together
  bool stopped = false;         // ended because of appendBroken
  bool questionOpen = false, answered = false, cancelled = false;             // questionOpen: `question` waits for the user
  engine::TransferQuestion question; Asks asks = Asks::No; unsigned int asksAnswers = 0;
  engine::TransferAnswer answer;
  std::string as;               // the name it gets there
  std::vector<std::string> deleting;            // full paths (item.remove)
  std::string deleteTried;      // see g_deleteTried
  int prompts = 0;
  RecoverState recover;
  // a timed question being waited out (AnswerTimed)
  typedef std::chrono::steady_clock::time_point Time;
  bool asking = false;
  Time askUntil, retryFirst, retryLast;
};
struct TQuestionPending {};     // thrown to the engine's queue: ask again at the next call
struct SessionQueue
{
  int session = 0;
  bool accepts = true;                      // false: the session has reconnected, a newer queue takes its transfers
  ConnParams params;
  std::unique_ptr<Sess> retired;            // that session's former connection: the engine's queue refers to it
  std::unique_ptr<TTerminalQueue> queue;    // (declared after `retired`: destroyed first)
  TTerminalQueueStatus * status = nullptr;
  std::map<TQueueItemProxy *, int> ids;     // a proxy stays the same object as long as its item exists
  ~SessionQueue() { queue.reset(); delete status; }
};
std::vector<std::unique_ptr<SessionQueue>> g_queues;
std::vector<std::unique_ptr<QueueEntry>> g_queueEntries;   // in queue order
QueueEntry * g_askingEntry = nullptr;                      // whose question is being answered (UI thread)
int g_nextQueueId = 1, g_queueLimit = 2;
bool g_queueEnabled = true;
std::atomic<int> g_queuesEnding(0);      // queues being closed on a thread of their own (it may wait for the network)

std::unordered_map<int, QueueEntry *> g_queueIndex;
QueueEntry * FindEntry(int id)
{ auto i = g_queueIndex.find(id); return (i == g_queueIndex.end()) ? nullptr : i->second; }

// NoUserTimedAnswer for a queue item. That one waits; here it would be the UI thread that waits (the
// queue's questions are answered there), so the question is left open until its time is over.
unsigned int AnswerTimed(QueueEntry * e, unsigned int Answers, const TQueryParams * Params)
{
  const unsigned int GiveUp = (Answers & qaAbort) ? qaAbort : (Answers & qaCancel) ? qaCancel : qaNo;
  if (e == nullptr || Params->Timeout == 0) return GiveUp;
  const QueueEntry::Time now = std::chrono::steady_clock::now();
  if (!e->asking)
  {
    if (Params->TimeoutAnswer == qaRetry)
    {
      if (e->retryFirst == QueueEntry::Time() || (now - e->retryLast) > std::chrono::minutes(5)) e->retryFirst = now;
      e->retryLast = now;
      const int limit = (Configuration->SessionReopenTimeout > 0) ? Configuration->SessionReopenTimeout : 120000;
      if ((now - e->retryFirst) > std::chrono::milliseconds(limit)) { LogLine("queue: reconnecting for too long: given up"); return GiveUp; }
    }
    e->asking = true;
    e->askUntil = now + std::chrono::milliseconds(Params->Timeout);
  }
  if (Params->TimerEvent != nullptr)      // "host is not communicating": is there data by now?
  {
    unsigned int R = 0;
    Params->TimerEvent(R);
    if (R != 0) { e->asking = false; return R; }
  }
  if (now < e->askUntil) throw TQuestionPending();
  e->asking = false;
  return (Params->TimeoutResponse != 0) ? Params->TimeoutResponse : Params->TimeoutAnswer;
}

// Questions of a background transfer, as the parallel connections have always answered them.
void HookQueue(SessionQueue * q)
{
  q->queue->OnQueryUser = [](TObject * Sender, const UnicodeString Query, TStrings * More, unsigned int Answers, const TQueryParams * Params, unsigned int & Answer, TQueryType Type, void *)
  {
    QueueEntry * e = g_askingEntry;
    if (const Asks what = TransferQuery(Params); what != Asks::No && e != nullptr)
    {
      // Of a file inside a directory only the name is known here, not where it goes: whether a "New name" is free there
      // cannot be told, and the engine would overwrite a file that has it.
      if (e->item.folder) Answers &= ~qaIgnore;
      Answer = GroupAnswer(*e->group, what, Answers);
      if (what == Asks::DeleteFirst && e->deleteTried == ToU8(Query)) { e->item.error = ProtectedError(); Answer = qaSkip; return; }
      if (Answer == 0)
      {
        if (!e->answered)
        {
          if (!e->questionOpen)
          {
            e->question = MakeQuestion(Query, what, Answers, Params); e->question.upload = e->item.upload || (e->relay && e->relay->uploading);
            if (e->question.upload && what == Asks::Overwrite && e->files)
            {
              FileLog & log = e->sending ? *e->sending : *e->files;
              std::string at; { std::lock_guard<std::mutex> lk(log.mtx); at = ToU8(log.last); }
              StaysPlain(e->question, dynamic_cast<TTerminal *>(Sender), at, e->relay ? e->relay->staging + "/" + e->relay->name : e->item.source, e->item.target);
            }
            e->asks = what; e->asksAnswers = Answers; e->questionOpen = true;
            e->item.state = QueueItem::Question;
            LogLine("queue: asking: " + e->question.mainInstruction);
          }
          throw TQuestionPending();                       // asked again until queueAnswer
        }
        const TransferAnswer a = e->answer;
        e->answered = e->questionOpen = false;
        Answer = (a.answer & Answers) ? a.answer : what == Asks::DeleteFirst ? qaSkip : qaCancel;
        LogLine("queue: answered " + std::to_string(Answer));
        if (a.neverAgain && Answer == qaYes && what == Asks::Overwrite) g_confirmOverwrite = false;
        RememberAnswer(*e->group, what, Answer);
        if (what == Asks::DeleteFirst && Answer == qaYes) e->deleteTried = ToU8(Query);
        if (Answer == qaCancel) e->cancelled = true;
        if (a.neverAgain && Answer == qaYes && what == Asks::Resume) Answer = qaNeverAskAgain;
      }
      else e->questionOpen = e->answered = false;
      if (KeepsFile(what, Answer)) { e->item.kept = true; if (Answer != qaAll && e->skipped) *e->skipped = true; }
      if (e->appending) *e->appending = Appends(what, Answer, *e->appending);
      return;
    }
    if (!IsIdentityQuery(Params) && (Params != nullptr) && ((Params->Timeout > 0) || (Params->TimerEvent != nullptr))) { Answer = AnswerTimed(e, Answers, Params); return; }
    if (IsIdentityQuery(Params))
    {
      if (e != nullptr) e->item.error = T("The server's identity could not be verified.");
      Answer = AskServerQuery(Query, nullptr, Answers, Params, Type, false);
      return;
    }
    if (Type != qtError) { Answer = (Answers & qaYes) ? qaYes : (Answers & qaOK) ? qaOK : Answers; return; }
    if ((Answers & qaYes) && e != nullptr && RecoverWithYes(ToU8(Query), e->recover)) { Answer = qaYes; return; }
    // (of a directory that cannot be deleted the first error says why: a file in it)
    if (e != nullptr && !(e->item.remove && !e->item.error.empty())) e->item.error = ToU8(Query) + (More != nullptr && More->Count > 0 ? "\n" + ToU8(More->Strings[0]) : std::string());      // (why: "Permission denied")
    // "OK | Cancel" is the queue's own question after a failed login: OK would try again for ever
    Answer = (Answers & qaSkip) ? qaSkip : (Answers & qaCancel) ? qaCancel : (Answers & qaAbort) ? qaAbort : Answers;
  };
  q->queue->OnPromptUser = [q](TTerminal * asking, TPromptKind Kind, UnicodeString, UnicodeString, TStrings * Prompts, TStrings * Results, bool & Result, void *)
  {
    DoNotRemember(Prompts);
    QueueEntry * e = g_askingEntry;
    if (e != nullptr && Kind == pkNewPassword) { e->item.error = T("The server wants the password changed. Change it and open the session again."); Result = false; return; }
    if (Kind == pkFileName)                                // "New name" in the overwrite question
    {
      Result = e != nullptr && !e->answer.newName.empty() && Results->Count == 1;
      if (Result) Results->Strings[0] = FromU8(e->answer.newName); else if (e != nullptr) e->cancelled = true;
      return;
    }
    if (e == nullptr || ++e->prompts > 3) { Result = false; return; }     // a server that keeps asking
    const bool forTunnel = IsTunnelPrompt(asking);
    Result = StoredAnswer(Kind, forTunnel, q->params, Results);
  };
  q->queue->OnShowExtendedException = [](TTerminal *, Exception * E, void *)
  { if (E != nullptr && !IsLoggingFailure(*E) && g_askingEntry != nullptr) { g_askingEntry->item.error = ExceptionToU8(*E); LogLine("queue: " + g_askingEntry->item.error); } };
}

// Reads the engine's queue into g_queueEntries. `added`: the ids of the items just put into it, in order.
void RefreshQueue(SessionQueue * q, const std::vector<int> & added = std::vector<int>())
{
  size_t nextAdded = 0;
  std::vector<TQueueItemProxy *> finished;
  q->status = q->queue->CreateStatus(q->status);          // takes over the proxies of the previous one
  std::map<TQueueItemProxy *, int> now;
  std::vector<int> order;
  for (int i = 0; i < q->status->Count; i++)
  {
    TQueueItemProxy * p = q->status->Items[i];
    auto known = q->ids.find(p);
    int id = (known != q->ids.end()) ? known->second : 0;
    if (id == 0 && nextAdded < added.size() && p->Info->Primary) id = added[nextAdded++];
    if (id == 0) continue;
    now[p] = id;
    QueueEntry * e = FindEntry(id);
    if (e == nullptr) continue;
    order.push_back(id);
    if (e->relay && e->relay->first == p) { if (i < q->status->DoneCount) finished.push_back(p); continue; }
    // Seen how it ended: the engine need not keep it. Not before it is among its finished ones - it
    // is marked as done a moment earlier, and "delete" would then mean "cancel" to a thread that is leaving.
    if (e->ended) { if (i < q->status->DoneCount) finished.push_back(p); continue; }
    if (e->cancelWanted) { e->item.error.clear(); if (p->Delete()) e->cancelWanted = false; }
    // One file of a directory could not be read: as in WinSCP nothing of it is uploaded, the rest need not be read
    if (e->relay && !e->relay->uploading && !e->relay->stopped && !e->relay->cancel && !e->item.error.empty()) e->relay->stopped = p->Delete();
    if (e->appendBroken && *e->appendBroken && !e->stopped) { e->stopped = true; if (!p->Delete()) e->cancelWanted = true; }
    if (!TQueueItem::IsUserActionStatus(p->Status)) e->asking = false;
    else
    {
      QueueEntry * outer = g_askingEntry;
      g_askingEntry = e;
      try { p->ProcessUserAction(); }
      catch (const TQuestionPending &) {}
      catch (...) { LogLine("queue: a question could not be answered"); }
      g_askingEntry = outer;
      continue;                                           // its state shows at the next call
    }
    engine::QueueItem & x = e->item;
    switch (p->Status)
    {
      case TQueueItem::qsPending: x.state = QueueItem::Waiting; break;
      case TQueueItem::qsConnecting: x.state = QueueItem::Connecting; break;
      case TQueueItem::qsPaused: x.state = QueueItem::Suspended; break;
      case TQueueItem::qsDone: x.state = e->cancelled ? QueueItem::Cancelled : !x.error.empty() ? QueueItem::Failed : (e->skipped && *e->skipped) ? QueueItem::Skipped : QueueItem::Done; e->ended = true; break;
      default: x.state = QueueItem::Active; break;
    }
    if (TFileOperationProgressType * d = p->ProgressData)
    {
      x.file = ToU8(d->FileName);
      x.transferred = d->TotalTransferred;
      x.cps = (x.state == QueueItem::Active) ? (std::int64_t)d->CPS() : 0;
      x.percent = std::max(0, std::min(100, d->TotalSizeSet ? d->OverallProgress() : d->TransferProgress()));
      x.secondsLeft = (d->TotalSizeSet && x.cps > 0) ? std::max<std::int64_t>(0, (d->TotalSize - d->TotalTransferred) / x.cps) : 0;
    }
    if (e->relay)
    {
      x.percent = (e->relay->uploading ? 50 : 0) + x.percent / 2;
      if (e->ended && !e->relay->uploading)
      {
        if (e->relay->cancel) x.state = QueueItem::Cancelled;
        else if (x.state == QueueItem::Done || x.state == QueueItem::Skipped)
        {
          e->relay->leftOut = (x.state == QueueItem::Skipped); e->relay->downloaded = true; e->relay->first = p;      // AdvanceRelays goes on
          e->ended = false; x.state = QueueItem::Active; x.cps = x.secondsLeft = 0;
          if (i < q->status->DoneCount) finished.push_back(p);
          continue;
        }
      }
    }
    if (e->ended && e->stopped && x.state != QueueItem::Done) { x.state = QueueItem::Failed; x.error = AppendBroken(); }
    if (e->ended) { x.cps = x.secondsLeft = 0; if (x.state == QueueItem::Done) x.percent = 100; }
  }
  // what the engine has dropped: cancelled, or given up before it began
  for (const auto & old : q->ids)
  {
    QueueEntry * e = now.find(old.first) == now.end() ? FindEntry(old.second) : nullptr;
    if (e == nullptr) continue;
    if (e->relay && e->relay->first == old.first) { e->relay->first = nullptr; continue; }
    if (e->ended) continue;
    e->ended = true;
    if (e->stopped) e->item.error = AppendBroken();
    e->item.state = e->item.error.empty() ? QueueItem::Cancelled : QueueItem::Failed;
    e->item.cps = e->item.secondsLeft = 0;
  }
  q->ids.swap(now);
  // the items in the engine's order (waiting ones can be moved)
  const std::unordered_set<int> live(order.begin(), order.end());
  std::vector<size_t> places;
  for (size_t i = 0; i < g_queueEntries.size(); i++) if (live.count(g_queueEntries[i]->item.id) != 0) places.push_back(i);
  bool same = (places.size() != order.size());
  if (!same) { same = true; for (size_t k = 0; same && k < places.size(); k++) same = (g_queueEntries[places[k]]->item.id == order[k]); }
  if (!same)
  {
    std::unordered_map<int, std::unique_ptr<QueueEntry>> taken;
    for (size_t i : places) { const int id = g_queueEntries[i]->item.id; taken[id] = std::move(g_queueEntries[i]); }
    for (size_t k = 0; k < places.size(); k++) g_queueEntries[places[k]] = std::move(taken[order[k]]);
  }
  for (TQueueItemProxy * p : finished) p->Delete();
}

SessionQueue * QueueOf(int id, TQueueItemProxy ** proxy)
{
  for (auto & q : g_queues) for (auto & p : q->ids) if (p.second == id) { *proxy = p.first; return q.get(); }
  return nullptr;
}

// The queue of a session that takes new transfers, made when it is first needed
SessionQueue * AcceptingQueue(Sess & s)
{
  for (auto & x : g_queues) if (x->session == s.id && x->accepts) return x.get();
  std::unique_ptr<SessionQueue> fresh(new SessionQueue());
  fresh->session = s.id; fresh->params = s.params;
  fresh->queue.reset(new TTerminalQueue(s.term.get(), Configuration));
  fresh->queue->TransfersLimit = g_queueLimit;
  fresh->queue->KeepDoneItemsFor = -1;                // until we have seen how they ended (RefreshQueue)
  HookQueue(fresh.get());
  g_queues.push_back(std::move(fresh));
  return g_queues.back().get();
}

// Remote files that are being dragged out, as they were listed when the drag began (engine::dragPrepare)
struct DragFiles
{
  int session = 0;
  std::map<std::string, std::unique_ptr<TRemoteFile>> files;
};
std::map<int, DragFiles> g_drags;
int g_nextDrag = 1;

// The session has a new connection: its queue keeps the former one until its transfers have ended
void RetireQueue(int session, std::unique_ptr<Sess> & old)
{
  for (auto & q : g_queues) if (q->session == session && q->accepts) { q->accepts = false; q->retired = std::move(old); return; }
}

// The temporary copies of what has ended (`all`: of everything, when leaving). Whoever takes them removes them, when nothing writes there anymore.
std::vector<std::string> EndedStagings(bool all = false)
{
  std::vector<std::string> r;
  for (auto & e : g_queueEntries)
    if (e->relay && (e->ended || all) && !e->relay->staging.empty()) { r.push_back(e->relay->staging); e->relay->staging.clear(); }
  return r;
}
void RemoveStagings(const std::vector<std::string> & dirs)
{ for (const std::string & d : dirs) dragfiles::discard(d); }

// Ends a session's queue. Stopping its threads may have to wait for the network: not on this thread.
void DropQueues(int session, std::unique_ptr<Sess> last)
{
  std::vector<std::unique_ptr<SessionQueue>> gone;
  // Copies to this session that are still being read from another one: that one's queue goes on
  for (auto & e : g_queueEntries)
    if (e->relay && !e->ended && (e->relay->to == session || (e->relay->from == session && !e->relay->uploading))) engine::queueCancel(e->item.id);
  for (size_t i = 0; i < g_queues.size(); )
    if (g_queues[i]->session == session)
    {
      for (auto & p : g_queues[i]->ids) if (QueueEntry * e = FindEntry(p.second); e != nullptr && !e->ended) { e->ended = true; e->item.state = QueueItem::Cancelled; }
      if (!g_queues[i]->retired && last) g_queues[i]->retired = std::move(last);
      gone.push_back(std::move(g_queues[i])); g_queues.erase(g_queues.begin() + i);
    }
    else i++;
  const std::vector<std::string> temporary = EndedStagings();
  if (!gone.empty() || !temporary.empty())
  { ++g_queuesEnding; std::thread([gone = std::move(gone), temporary]() mutable { try { gone.clear(); } catch (...) {} RemoveStagings(temporary); --g_queuesEnding; }).detach(); }
}
} // namespace

namespace {
bool CloseQueues(int timeoutMs)
{
  const std::vector<std::string> temporary = EndedStagings(true);
  if (!g_queues.empty() || !temporary.empty())
  {
    ++g_queuesEnding;
    std::thread([all = std::move(g_queues), temporary]() mutable { try { all.clear(); } catch (...) {} RemoveStagings(temporary); --g_queuesEnding; }).detach();
    g_queues.clear();
  }
  // also those of tabs closed a moment ago
  for (int waited = 0; g_queuesEnding.load() > 0 && waited < timeoutMs; waited += 20) std::this_thread::sleep_for(std::chrono::milliseconds(20));
  return g_queuesEnding.load() == 0;
}
}

bool queueSupported() { ENGINE_LOCK; return remoteConnected() && g_lastParams.valid && !g_lastParams.interactive; }

static std::vector<size_t> ConflictsOf(const Sess & session, const std::string & dir, bool upload, const std::vector<std::string> & sources, const std::string & targetDir, const TransferSettings * settings = nullptr);
std::vector<int> queueAdd(bool upload, const std::vector<std::string> & sources, const std::string & targetDir, bool move, std::string * error,
                          const TransferSettings * settings, int held, bool confirm, int ofSession, bool plain)
{
  ENGINE_LOCK;
  std::vector<int> ids;
  auto h = g_drags.find(held);
  if (held != 0 && (upload || h == g_drags.end())) { if (error) *error = T("The files are no longer known."); return ids; }
  Sess * s = &AS();
  if (held != 0 || ofSession != 0) { const int id = held != 0 ? h->second.session : ofSession; s = nullptr; for (auto & x : g_sess) if (x->id == id) s = x.get(); }
  if (s == nullptr || !s->term || !s->params.valid) { if (error) *error = held != 0 || ofSession != 0 ? T("The session has been closed.") : T("not connected"); return ids; }
  if (held == 0 && ofSession == 0 && !remoteConnected()) { if (error) *error = T("not connected"); return ids; }
  TTerminal * const term = s->term.get();
  std::vector<TQueueItem *> items; std::vector<std::unique_ptr<QueueEntry>> entries;
  try
  {
    const int session = s->id;
    SessionQueue * q = AcceptingQueue(*s);
    TCopyParamType cp;                                    // (the items keep a copy of it)
    if (plain) FillPlainCopyParam(cp, settings); else if (upload) FillCopyParam(cp, SettingsInUse(settings)); else FillDownloadCopyParam(cp, SettingsInUse(settings), term);
    const int params = FLAGMASK(!confirm, cpNoConfirmation) | FLAGMASK(move, cpDelete);
    const auto group = std::make_shared<TransferGroup>();
    std::unordered_map<std::string, TRemoteFile *> listing;
    if (held != 0) for (auto & f : h->second.files) { f.second->Terminal = term; listing[f.first] = f.second.get(); }
    else if (!upload && g_terminal->Files != nullptr)
      for (int i = 0; i < g_terminal->Files->Count; i++) listing[ToU8(g_terminal->Files->Files[i]->FileName)] = g_terminal->Files->Files[i];
    if (!upload) for (const std::string & source : sources)       // all or none
      if (listing.count(source) == 0) { if (error) *error = T("file not in current listing"); return ids; }
    if (held != 0 && !sources.empty())
      if (const std::string from = ToU8(UnixExcludeTrailingBackslash(UnixExtractFilePath(UnixExcludeTrailingBackslash(listing[sources[0]]->FullFileName))));
          !ConflictsOf(*s, from, false, sources, targetDir, settings).empty()) { if (error) *error = T("An unfinished transfer is using the same file or folder."); return ids; }
    // Items run at the same time. Two that write the same file mix their contents in it, and both are "done".
    std::map<std::string, std::string> written;
    std::vector<std::string> named;
    for (const std::string & source : sources)
    {
      std::string bare = source; while (bare.size() > 1 && bare.back() == '/') bare.pop_back();
      const UnicodeString name = upload ? FromU8(bare.substr(bare.find_last_of('/') + 1)) : UnixExtractFileName(UnixExcludeTrailingBackslash(listing[source]->FullFileName));
      std::string to = ToU8(cp.ChangeFileName(name, upload ? osLocal : osRemote, true));
      named.push_back(to);
#ifdef __APPLE__
      if (!upload) to = winscp_local_key(to, true);         // (one file on most disks of a Mac)
#endif
      const auto other = written.emplace(to, source);
      if (other.second) continue;
      if (error) *error = T("\"%1\" and \"%2\" would become the same file. Transfer them one after the other, or rename one of them.", other.first->second, source);
      return ids;
    }
    for (const std::string & source : sources)
    {
      std::unique_ptr<TStrings> files(new TStringList());
      std::unique_ptr<QueueEntry> e(new QueueEntry());
      e->group = group;
      e->as = named[entries.size()];
      e->item.id = g_nextQueueId++; e->item.session = session; e->item.upload = upload; e->item.move = move; e->item.target = targetDir;
      if (upload)
      {
        e->item.source = source;
        files->Add(FromU8(source));
        e->item.folder = IsLocalFolder(source);
        auto * item = new WatchedItem<TUploadQueueItem>(term, files.get(), UnixIncludeTrailingBackslash(FromU8(targetDir)), &cp, params, false);
        if (move) item->movedFrom = source;
        item->changesNames = true; item->remotePath = UploadedAs(FromU8(targetDir), source, cp);
        e->skipped = item->skipped; e->appending = item->appending; e->appendBroken = item->appendBroken; e->files = item->files; items.push_back(item);
      }
      else
      {
        auto rf = listing.find(source);
        const UnicodeString full = UnixExcludeTrailingBackslash(rf->second->FullFileName);
        e->item.source = ToU8(full);
        files->AddObject(full, rf->second);
        e->item.folder = rf->second->IsDirectory;
        auto * item = new WatchedItem<TDownloadQueueItem>(term, files.get(), IncludeTrailingBackslash(FromU8(targetDir)), &cp, params, false);
        item->changesNames = move; item->remotePath = full;
        e->skipped = item->skipped; e->appending = item->appending; e->appendBroken = item->appendBroken; e->files = item->files; items.push_back(item);
      }
      LogLine("queue: " + std::string(upload ? "upload " : "download ") + e->item.source + " -> " + targetDir + (move ? " (move)" : ""));
      entries.push_back(std::move(e));
    }
    // The engine finds the proxy of an item by the item's address. That of an item that is gone would
    // be taken for the proxy of a new one at the same address (the new item then "waited" for ever
    // here, though it was transferred): drop those now, when the new items already have theirs.
    RefreshQueue(q);
    // Held back until each has been told apart: one that ended at once would change the order
    q->queue->Enabled = false;
    for (TQueueItem *& item : items) { q->queue->AddItem(item); item = nullptr; }
    for (auto & e : entries) { ids.push_back(e->item.id); g_queueIndex[e->item.id] = e.get(); g_queueEntries.push_back(std::move(e)); }
    RefreshQueue(q, ids);
    q->queue->Enabled = g_queueEnabled;
    return ids;
  }
  catch (Exception & E) { if (error) *error = ExceptionToU8(E); }
  catch (...) { if (error) *error = T("unknown error"); }
  return ids;
}

int thumbnailFetch(const std::string & dir, const std::string & name, const std::string & targetDir, std::string * error)
{
  ENGINE_LOCK;
  auto fail = [&](const std::string & m) { if (error) *error = m; return 0; };
  if (!queueSupported() || ToU8(UnixExcludeTrailingBackslash(g_terminal->CurrentDirectory)) != dir) return fail(T("not connected"));
  TRemoteFile * rf = FindInListing(FromU8(name));
  if (rf == nullptr || rf->IsDirectory) return fail(T("file not in current listing"));
  WatchedItem<TDownloadQueueItem> * item = nullptr;
  try
  {
    SessionQueue * q = AcceptingQueue(AS());
    TCopyParamType cp; FillPlainCopyParam(cp);
    const UnicodeString full = UnixExcludeTrailingBackslash(rf->FullFileName);
    std::unique_ptr<TStrings> files(new TStringList()); files->AddObject(full, rf);
    item = new WatchedItem<TDownloadQueueItem>(g_terminal.get(), files.get(), IncludeTrailingBackslash(FromU8(targetDir)), &cp, cpNoConfirmation, false);
    item->remotePath = full;
    std::unique_ptr<QueueEntry> e(new QueueEntry());
    const int id = g_nextQueueId++;
    e->skipped = item->skipped; e->files = item->files;
    e->item.id = id; e->item.session = AS().id; e->item.source = ToU8(full); e->item.target = targetDir; e->item.hidden = true;
    RefreshQueue(q);                                      // as in queueAdd
    q->queue->Enabled = false;
    q->queue->AddItem(item); item = nullptr;
    g_queueIndex[id] = e.get(); g_queueEntries.push_back(std::move(e));
    RefreshQueue(q, { id });
    q->queue->Enabled = g_queueEnabled;
    return id;
  }
  catch (Exception & E) { delete item; return fail(ExceptionToU8(E)); }
  catch (...) { delete item; return fail(T("unknown error")); }
}

int queueDelete(const std::vector<std::string> & names, bool alternative, std::string * error)
{
  ENGINE_LOCK;
  auto fail = [&](const std::string & m) { if (error) *error = m; return 0; };
  if (!remoteConnected() || !AS().params.valid) return fail(T("not connected"));
  DeleteItem * item = nullptr;
  try
  {
    TTerminal * const term = g_terminal.get();
    std::unique_ptr<TStrings> files(new TStringList());
    std::unique_ptr<QueueEntry> e(new QueueEntry());
    std::vector<UnicodeString> paths;
    for (const std::string & n : names)
    {
      TRemoteFile * rf = FindInListing(FromU8(n));
      if (rf == nullptr) continue;                        // (it has gone meanwhile)
      const UnicodeString full = UnixExcludeTrailingBackslash(rf->FullFileName);
      files->AddObject(full, rf); paths.push_back(full); e->deleting.push_back(ToU8(full));
    }
    if (files->Count == 0) return fail(T("file not in current listing"));
    SessionQueue * q = AcceptingQueue(AS());
    item = new DeleteItem(term, files.get(), alternative ? dfAlternative : 0);
    item->paths = paths; item->paths.push_back(term->SessionData->RecycleBinPath);
    const int id = g_nextQueueId++;
    e->files = item->files;
    e->item.id = id; e->item.session = AS().id; e->item.remove = true; e->item.source = ToU8(UnixExcludeTrailingBackslash(term->CurrentDirectory));
    LogLine("queue: delete " + std::to_string(files->Count) + " in " + e->item.source);
    RefreshQueue(q);                                      // as in queueAdd
    q->queue->Enabled = false;
    q->queue->AddItem(item); item = nullptr;
    g_queueIndex[id] = e.get(); g_queueEntries.push_back(std::move(e));
    RefreshQueue(q, { id });
    q->queue->Enabled = g_queueEnabled;
    return id;
  }
  catch (Exception & E) { delete item; return fail(ExceptionToU8(E)); }
  catch (...) { delete item; return fail(T("unknown error")); }
}

// `session`, `dir`: where the remote files are
namespace {
std::string ServerOf(const ConnectOptions & o)
{
  std::string host = o.host; for (char & c : host) if (c >= 'A' && c <= 'Z') c += 'a' - 'A';
  // (SFTP and SCP to one server are two ways to the same files)
  return o.user + "@" + host + ":" + std::to_string(o.port) + ":" + (o.protocol == Protocol::Scp ? std::to_string((int)Protocol::Sftp) : std::to_string((int)o.protocol));
}
bool Overlap(const std::string & a, const std::string & b)
{ return a == b || (a.size() > b.size() && a.compare(0, b.size() + 1, b + "/") == 0) || (b.size() > a.size() && b.compare(0, a.size() + 1, a + "/") == 0); }
std::string JoinRemote(std::string dir, const std::string & name)
{ while (!dir.empty() && dir.back() == '/') dir.pop_back(); return dir + "/" + name; }
// What the unfinished transfers write to ("local:path" or "server:path")
std::string LocalPlace(std::string s)       // compared as macOS does by default; on Linux this is only a little too careful
{ return "local:" + winscp_local_key(s, true); }
std::vector<std::string> BusyPlaces()
{
  std::vector<std::string> busy;
  std::unordered_map<int, std::string> servers;
  for (auto & q : g_queues) servers[q->session] = ServerOf(q->params.o);
  for (auto & e : g_queueEntries)
    if (!e->ended)
    {
      if (e->relay) { busy.push_back(e->relay->writes); continue; }
      if (e->item.remove) { for (const std::string & p : e->deleting) busy.push_back(servers[e->item.session] + ":" + p); continue; }
      std::string source = e->item.source; while (source.size() > 1 && source.back() == '/') source.pop_back();
      const std::string to = JoinRemote(e->item.target, !e->as.empty() ? e->as : source.substr(source.find_last_of('/') + 1));
      busy.push_back(e->item.upload ? servers[e->item.session] + ":" + to : LocalPlace(to));
    }
  return busy;
}
}
static std::vector<size_t> ConflictsOf(const Sess & session, const std::string & dir, bool upload, const std::vector<std::string> & sources, const std::string & targetDir, const TransferSettings * settings)
{
  auto join = [](std::string dir, const std::string & path) {
    std::string p = path;
    while (p.size() > 1 && p.back() == '/') p.pop_back();
    while (!dir.empty() && dir.back() == '/') dir.pop_back();
    return dir + "/" + p.substr(p.find_last_of('/') + 1);
  };
  const std::vector<std::string> busy = BusyPlaces();
  std::vector<size_t> r;
  if (busy.empty()) return r;
  const std::string here = ServerOf(session.params.o) + ":";
  TCopyParamType cp; FillCopyParam(cp, SettingsInUse(settings));
  auto as = [&](std::string p) {        // what is written, by the name it gets
    while (p.size() > 1 && p.back() == '/') p.pop_back();
    p = p.substr(p.find_last_of('/') + 1);
    try { return "/" + ToU8(cp.ChangeFileName(FromU8(p), upload ? osLocal : osRemote, true)); } catch (...) { return "/" + p; } };      // (not allowed here: queueAdd says so)
  for (size_t i = 0; i < sources.size(); i++)
  {
    const std::string to = upload ? here + join(targetDir, as(sources[i])) : LocalPlace(join(targetDir, as(sources[i])));
    const std::string from = upload ? LocalPlace(sources[i]) : here + join(dir, sources[i]);
    for (const std::string & b : busy) if (Overlap(to, b) || Overlap(from, b)) { r.push_back(i); break; }
  }
  return r;
}

std::vector<size_t> queueConflicts(bool upload, const std::vector<std::string> & sources, const std::string & targetDir, const TransferSettings * settings)
{
  std::string dir; if (!upload && g_terminal) dir = ToU8(UnixExcludeTrailingBackslash(g_terminal->CurrentDirectory));
  return ConflictsOf(AS(), dir, upload, sources, targetDir, settings);
}

//--- dragging out of the application ---
static std::map<std::string, std::unique_ptr<TRemoteFile>> * FilesHeld(int held, std::string & why)
{
  auto h = g_drags.find(held);
  if (h == g_drags.end()) { why = T("The files are no longer known."); return nullptr; }
  if (h->second.session != AS().id) { why = T("The files belong to another session."); return nullptr; }
  return &h->second.files;
}
int dragPrepare(const std::vector<std::string> & names)
{
  ENGINE_LOCK;
  if (!remoteConnected() || g_terminal->Files == nullptr) return 0;
  try
  {
    DragFiles d; d.session = AS().id;
    for (const std::string & name : names)
    {
      TRemoteFile * f = FindInListing(FromU8(name));
      if (f == nullptr) return 0;
      d.files[name].reset(f->Duplicate(true));          // standalone: with its full path, the listing may go
    }
    const int id = g_nextDrag++;
    g_drags[id] = std::move(d);
    return id;
  }
  catch (...) { return 0; }
}
void dragRelease(int drag) { ENGINE_LOCK; g_drags.erase(drag); }

bool heldDuplicate(int held, const std::string & nameUtf8, const std::string & targetDirUtf8, std::string * error, const std::string * mask)
{
  ENGINE_LOCK;
  auto h = g_drags.find(held);
  auto fail = [&](const std::string & m) { if (error) *error = m; return false; };
  if (h == g_drags.end()) return fail(T("The files are no longer known."));
  if (h->second.session != AS().id || !g_terminal) return fail(T("The files belong to another session."));
  auto f = h->second.files.find(nameUtf8);
  if (f == h->second.files.end()) return fail(T("The files are no longer known."));
  f->second->Terminal = g_terminal.get();
  return CopyOrMove(false, nameUtf8, targetDirUtf8, std::string(), error, f->second.get(), mask);
}

int dragDownload(int drag, const std::string & name, const std::string & targetDir, std::string * error)
{
  ENGINE_LOCK;
  auto fail = [&](const std::string & m) { if (error) *error = m; return 0; };
  auto d = g_drags.find(drag);
  if (d == g_drags.end()) return fail(T("The files are no longer known."));
  Sess * s = nullptr;
  for (auto & x : g_sess) if (x->id == d->second.session) s = x.get();
  if (s == nullptr || !s->term || !s->params.valid) return fail(T("The session has been closed."));
  auto f = d->second.files.find(name);
  if (f == d->second.files.end()) return fail(T("The files are no longer known."));
  WatchedItem<TDownloadQueueItem> * item = nullptr;
  try
  {
    f->second->Terminal = s->term.get();                // it may have reconnected since
    const UnicodeString full = UnixExcludeTrailingBackslash(f->second->FullFileName);
    if (!ConflictsOf(*s, ToU8(UnixExcludeTrailingBackslash(UnixExtractFilePath(full))), false, { name }, targetDir).empty())
      return fail(T("An unfinished transfer is using the same file or folder."));
    SessionQueue * q = AcceptingQueue(*s);
    TCopyParamType cp; FillDownloadCopyParam(cp, SettingsInUse(nullptr), s->term.get());
    std::unique_ptr<TStrings> files(new TStringList());
    files->AddObject(full, f->second.get());            // (the item makes its own copy)
    item = new WatchedItem<TDownloadQueueItem>(s->term.get(), files.get(), IncludeTrailingBackslash(FromU8(targetDir)), &cp, cpNoConfirmation, false);
    item->remotePath = full;
    std::unique_ptr<QueueEntry> e(new QueueEntry());
    e->skipped = item->skipped; e->files = item->files; e->item.folder = f->second->IsDirectory;
    const int id = g_nextQueueId++;
    e->item.id = id; e->item.session = s->id; e->item.source = ToU8(full); e->item.target = targetDir;
    LogLine("queue: dragged out " + e->item.source + " -> " + targetDir);
    RefreshQueue(q);                                    // as in queueAdd
    q->queue->Enabled = false;
    q->queue->AddItem(item); item = nullptr;
    g_queueIndex[id] = e.get(); g_queueEntries.push_back(std::move(e));
    RefreshQueue(q, { id });
    q->queue->Enabled = g_queueEnabled;
    return id;
  }
  catch (Exception & E) { delete item; return fail(ExceptionToU8(E)); }
  catch (...) { delete item; return fail(T("unknown error")); }
}

//--- copying from one session to another ---
namespace {
Sess * SessionById(int id) { for (auto & x : g_sess) if (x->id == id) return x.get(); return nullptr; }

// The temporary copy of a directory in which two names differ in a way this computer's disk does not keep apart ("A" and "a" on
// macOS): one of them has taken the place of the other. Returns such a name, or "". `files`: what has been downloaded, with remote paths.
std::string LostName(const Relay & r, const std::string & source, const std::vector<std::string> & files)
{
  std::error_code ec;
  const std::string root = r.staging + "/" + r.name;
  if (!std::filesystem::is_directory(root, ec)) return std::string();
  std::unordered_set<std::string> there;
  for (std::filesystem::recursive_directory_iterator i(root, ec), end; !ec && i != end; i.increment(ec)) there.insert(i->path().string());
  for (const std::string & f : files)
  {
    if (f.compare(0, source.size() + 1, source + "/") != 0) continue;
    // (each directory on the way, too)
    for (size_t at = f.find('/', source.size() + 1); ; at = f.find('/', at + 1))
    {
      const std::string part = root + f.substr(source.size(), at == std::string::npos ? at : at - source.size());
      if (there.count(part) == 0 && dragfiles::present(part)) return f.substr(source.size() + 1);
      if (at == std::string::npos) break;
    }
  }
  return std::string();
}
// The session decrypts what it reads. A file with a name that its key does not decrypt comes as it is on the server: a copy of that would
// look like a file and be of no use to anybody.
std::string NoKeyError(const std::string & name) { return T("\"%1\" cannot be decrypted with the encryption key of its session. Nothing was copied.", name); }
std::string UndecryptedName(const Relay & r)
{
  if (!r.decrypted) return std::string();
  std::error_code ec;
  const std::string root = r.staging + "/" + r.name;
  if (std::filesystem::is_directory(root, ec))
    for (std::filesystem::recursive_directory_iterator i(root, ec), end; !ec && i != end; i.increment(ec))
      if (const std::string n = i->path().filename().string(); TEncryption::IsEncryptedFileName(FromU8(n))) return n;
  return std::string();
}
std::string LostNameError(const std::string & name)
{ return T("\"%1\" and another name differ only in upper and lower case, which the disk with the temporary copy does not distinguish. Nothing was copied.", name); }
const char * const kNothingArrived = TN("Nothing was transferred: it is a link to a directory.");
const char * const kSameFile = TN("The source and the target are the same file.");

// The settings of the two steps. The user's masks, names and permissions are for the target (WinSCP: TemporaryFileCopyParam).
void RelayParams(const TransferSettings & x, const std::string & mask, TCopyParamType & down, TCopyParamType & up)
{
  TransferSettings t = x;
  t.newNames.clear(); t.fileNameCase = 0; t.setRights = t.preserveReadOnly = t.newerOnly = t.excludeHidden = t.excludeEmptyDirs = t.removeBomEof = false; t.fileMask.clear();
  t.preserveTime = true;                    // "newer files only" compares the temporary copy
  FillCopyParam(down, t);
  FillCopyParam(up, x); up.FileMask = FromU8(mask);
}

// The second step of what has been downloaded. Not while the engine is busy: tried again at the next call.
void AdvanceRelays()
{
  std::vector<QueueEntry *> ready;
  std::vector<std::string> reading;                       // still to be read: "a" copied to "xa" waits for "xa" to be copied to "xxa"
  std::unordered_map<std::string, int> firstTo;           // files that are to get the same name: one after the other
  for (auto & e : g_queueEntries)
    if (e->relay && !e->ended)
    {
      auto f = firstTo.emplace(e->relay->writes, e->item.id).first;
      f->second = std::min(f->second, e->item.id);
      if (!e->relay->downloaded) reading.push_back(e->relay->reads);
      else if (!e->relay->uploading && e->relay->first == nullptr) ready.push_back(e.get());
    }
  if (ready.empty() || g_uiInside) return;
  std::unique_lock<std::recursive_mutex> lk(g_engineMutex, std::try_to_lock);
  if (!lk.owns_lock()) return;
  std::map<SessionQueue *, std::vector<std::pair<int, TQueueItem *>>> starting;
  for (QueueEntry * e : ready)
  {
    Relay & r = *e->relay;
    if (firstTo[r.writes] != e->item.id) continue;
    if (std::any_of(reading.begin(), reading.end(), [&r](const std::string & other) { return Overlap(other, r.writes); })) continue;
    auto over = [&](QueueItem::State state, const std::string & error) { e->ended = true; e->item.state = state; e->item.error = error; };
    try
    {
      Sess * s = SessionById(r.to);
      if (s == nullptr || !s->term || !s->params.valid) { over(QueueItem::Failed, T("The session has been closed.")); continue; }
      const std::string copy = r.staging + "/" + r.name;
      if (!dragfiles::present(copy)) { over(r.leftOut ? QueueItem::Skipped : QueueItem::Failed, r.leftOut ? std::string() : T(kNothingArrived)); continue; }
      { std::lock_guard<std::mutex> files(e->files->mtx);
        if (const std::string lost = LostName(r, e->item.source, e->files->names); !lost.empty()) { over(QueueItem::Failed, LostNameError(lost)); continue; } }
      if (const std::string n = UndecryptedName(r); !n.empty()) { over(QueueItem::Failed, NoKeyError(n)); continue; }
      SessionQueue * q = AcceptingQueue(*s);
      std::unique_ptr<TStrings> files(new TStringList()); files->Add(FromU8(copy));
      auto * item = new WatchedItem<TUploadQueueItem>(s->term.get(), files.get(), UnixIncludeTrailingBackslash(FromU8(e->item.target)), &r.upload, r.params, false);
      *item->skipped = r.leftOut;
      item->changesNames = true; item->remotePath = FromU8(r.target);
      e->skipped = item->skipped; e->appending = item->appending; e->appendBroken = item->appendBroken;
      e->sending = item->files; e->recover = RecoverState(); e->asking = false;
      r.uploading = true;
      starting[q].push_back({ e->item.id, item });
      LogLine("queue: copy: upload " + r.name + " -> " + e->item.target);
    }
    catch (Exception & E) { over(QueueItem::Failed, ExceptionToU8(E)); }
    catch (...) { over(QueueItem::Failed, T("unknown error")); }
  }
  for (auto & s : starting)                               // as in queueAdd
  {
    std::vector<int> ids;
    RefreshQueue(s.first);
    s.first->queue->Enabled = false;
    for (auto & i : s.second) { ids.push_back(i.first); s.first->queue->AddItem(i.second); }
    RefreshQueue(s.first, ids);
    s.first->queue->Enabled = g_queueEnabled;
  }
}
// What there is to be known about a held entry before it is copied. Null and `error` if it cannot be.
TRemoteFile * HeldFile(int held, const std::string & name, Sess *& from, std::string * error)
{
  auto h = g_drags.find(held);
  auto f = h == g_drags.end() ? std::map<std::string, std::unique_ptr<TRemoteFile>>::iterator() : h->second.files.find(name);
  if (h == g_drags.end() || f == h->second.files.end()) { if (error) *error = T("The files are no longer known."); return nullptr; }
  from = SessionById(h->second.session);
  if (from == nullptr || !from->term || !from->params.valid) { if (error) *error = T("The session the files were copied from has been closed."); return nullptr; }
  f->second->Terminal = from->term.get();                 // it may have reconnected since
  return f->second.get();
}
}

void clearCachesOf(int tab) { ENGINE_LOCK; if (Sess * s = SessionById(sessionIdAt(tab)); s != nullptr && s->term && s->term->Active) s->term->ClearCaches(); }
bool sessionReady(int session) { ENGINE_LOCK; Sess * s = SessionById(session); return s != nullptr && s->term && s->term->Active; }
bool sessionQueues(int session) { ENGINE_LOCK; Sess * s = SessionById(session); return s != nullptr && s->term && s->params.valid && !s->params.interactive; }
bool sessionDirectoryExists(int session, const std::string & path)
{
  ENGINE_LOCK;
  Sess * s = SessionById(session);
  if (s == nullptr || !s->term || !s->term->Active) return false;
  g_lastTransferError.clear();
  try { TNames names(s->term.get(), { FromU8(path) }, false); return s->term->DirectoryExists(FromU8(path)); } catch (...) { return false; }
}
std::vector<DirEntry> sessionListDir(int session, const std::string & path, std::string * error)
{
  ENGINE_LOCK;
  std::vector<DirEntry> r; std::string why;
  Sess * s = SessionById(session);
  if (s == nullptr || !s->term || !s->term->Active) { if (error) *error = T("not connected"); return r; }
  g_lastTransferError.clear();
  try
  {
    TNames names(s->term.get(), { FromU8(path) }, false);
    std::unique_ptr<TRemoteFileList> files(s->term->ReadDirectoryListing(FromU8(path), TFileMasks()));
    if (files) for (int i = 0; i < files->Count; i++)
      if (!files->Files[i]->IsThisDirectory && !files->Files[i]->IsParentDirectory) r.push_back(EntryOf(files->Files[i]));
    why = !g_lastTransferError.empty() ? g_lastTransferError : files ? std::string() : T("The directory cannot be read.");
  }
  catch (Exception & E) { why = g_lastTransferError.empty() ? ExceptionToU8(E) : g_lastTransferError; }
  catch (...) { why = T("unknown error"); }
  if (error) *error = why;
  return r;
}
bool heldEntry(int held, const std::string & name, DirEntry & entry)
{ ENGINE_LOCK; Sess * from = nullptr; TRemoteFile * f = HeldFile(held, name, from, nullptr); if (f == nullptr) return false; entry = EntryOf(f); return true; }
std::string maskedName(const std::string & name, const std::string & mask) { return ToU8(MaskFileName(FromU8(name), FromU8(mask))); }
std::string nameAsMask(const std::string & name) { return ToU8(DelimitFileNameMask(FromU8(name))); }
std::string nameThere(const std::string & name, const TransferSettings & settings, bool upload)
{ TCopyParamType cp; FillCopyParam(cp, settings); try { return ToU8(cp.ChangeFileName(FromU8(name), upload ? osLocal : osRemote, true)); } catch (...) { return std::string(); } }
bool isNameMask(const std::string & mask) { return IsFileNameMask(FromU8(mask)); }

namespace {
// A directory of its own for the temporary copy of one item: 0700, whatever the umask is
std::string NewStaging(const std::string & temporaryDir, std::string * error)
{
  std::string t = temporaryDir + "/copy-XXXXXX";
  if (::mkdtemp(&t[0]) != nullptr) return t;
  if (error) *error = T("The directory for the temporary copy could not be created: %1", std::string(std::strerror(errno)));
  return std::string();
}
}

std::vector<int> queueCopy(int held, const std::vector<std::string> & names, int toSession, const std::string & targetDir, const std::string & mask,
                           const TransferSettings & settings, bool confirm, const std::string & temporaryDir, std::string * error)
{
  ENGINE_LOCK;
  std::vector<int> ids;
  std::vector<std::unique_ptr<QueueEntry>> entries; std::vector<WatchedItem<TDownloadQueueItem> *> items;
  auto fail = [&](const std::string & m) {
    if (error) *error = m;
    for (auto * i : items) delete i;
    for (auto & e : entries) dragfiles::discard(e->relay->staging);
    return std::vector<int>();
  };
  try
  {
    Sess * to = SessionById(toSession), * from = nullptr;
    if (to == nullptr || !to->term || !to->params.valid) return fail(T("The target session has been closed."));
    TCopyParamType down, up; RelayParams(settings, mask, down, up);
    const std::vector<std::string> busy = BusyPlaces();
    const auto group = std::make_shared<TransferGroup>();
    SessionQueue * q = nullptr;
    for (const std::string & name : names)
    {
      std::string why;
      TRemoteFile * file = HeldFile(held, name, from, &why);
      if (file == nullptr) return fail(why);
      const UnicodeString full = UnixExcludeTrailingBackslash(file->FullFileName);
      std::unique_ptr<QueueEntry> e(new QueueEntry());
      e->relay = std::make_shared<Relay>();
      Relay & r = *e->relay;
      r.from = from->id; r.to = to->id; r.name = name; r.upload = up; r.params = FLAGMASK(!confirm, cpNoConfirmation);
      r.reads = ServerOf(from->params.o) + ":" + ToU8(full);
      r.target = JoinRemote(targetDir, ToU8(up.ChangeFileName(FromU8(name), osLocal, true)));
      r.writes = ServerOf(to->params.o) + ":" + r.target;
      if (r.reads == r.writes) return fail(T(kSameFile));
      r.decrypted = from->term->IsEncryptingFiles();
      if (EntryOf(file).undecryptable) return fail(NoKeyError(name));
      for (const std::string & b : busy) if (Overlap(r.reads, b) || Overlap(r.writes, b)) return fail(T("An unfinished transfer is using the same file or folder."));
      r.staging = NewStaging(temporaryDir, &why);
      if (r.staging.empty()) return fail(why);
      if (q == nullptr) q = AcceptingQueue(*from);
      e->group = group;
      e->item.id = g_nextQueueId++; e->item.session = to->id; e->item.upload = true; e->item.copy = true;
      e->item.source = ToU8(full); e->item.target = targetDir; e->item.folder = file->IsDirectory;
      std::unique_ptr<TStrings> files(new TStringList()); files->AddObject(full, file);
      auto * item = new WatchedItem<TDownloadQueueItem>(from->term.get(), files.get(), IncludeTrailingBackslash(FromU8(r.staging)), &down, cpNoConfirmation, false);
      items.push_back(item);
      item->remotePath = full;
      e->skipped = item->skipped; e->files = item->files;
      LogLine("queue: copy " + e->item.source + " -> session " + std::to_string(to->id) + " " + r.writes);
      entries.push_back(std::move(e));
    }
    if (entries.empty()) return ids;
    RefreshQueue(q);                                      // as in queueAdd
    q->queue->Enabled = false;
    for (auto * i : items) q->queue->AddItem(i);
    items.clear();
    for (auto & e : entries) { ids.push_back(e->item.id); g_queueIndex[e->item.id] = e.get(); g_queueEntries.push_back(std::move(e)); }
    RefreshQueue(q, ids);
    q->queue->Enabled = g_queueEnabled;
    return ids;
  }
  catch (Exception & E) { if (ids.empty()) return fail(ExceptionToU8(E)); if (error) *error = ExceptionToU8(E); }
  catch (...) { if (ids.empty()) return fail(T("unknown error")); if (error) *error = T("unknown error"); }
  return ids;
}

// The same on the sessions themselves, for a login that cannot be repeated
bool copyBetween(int held, const std::string & name, int toSession, const std::string & targetDir, const std::string & mask,
                 const TransferSettings & settings, const std::string & temporaryDir, std::string * error, LeftOut * left)
{
  ENGINE_LOCK;
  auto fail = [&](const std::string & m) { if (error) *error = m; LogLine("  copy: failed: " + m); return false; };
  std::string why;
  Sess * from = nullptr, * to = SessionById(toSession);
  TRemoteFile * file = HeldFile(held, name, from, &why);
  if (file == nullptr) return fail(why);
  if (to == nullptr || !to->term) return fail(T("The target session has been closed."));
  if (!from->term->Active || !to->term->Active) return fail(T("not connected"));
  Relay r; r.name = name;
  struct Remove { Relay & r; ~Remove() { dragfiles::discard(r.staging); } } remove{ r };
  try
  {
    TCopyParamType down, up; RelayParams(settings, mask, down, up);
    const std::string source = ToU8(UnixExcludeTrailingBackslash(file->FullFileName));
    LogLine("copyBetween('" + source + "' -> session " + std::to_string(toSession) + " '" + targetDir + "')");
    if (ServerOf(from->params.o) + ":" + source == ServerOf(to->params.o) + ":" + JoinRemote(targetDir, ToU8(up.ChangeFileName(FromU8(name), osLocal, true)))) return fail(T(kSameFile));
    r.decrypted = from->term->IsEncryptingFiles();
    if (EntryOf(file).undecryptable) return fail(NoKeyError(name));
    r.staging = NewStaging(temporaryDir, &why);
    if (r.staging.empty()) return fail(why);
    if (left != nullptr) left->folder = file->IsDirectory;
    std::atomic<bool> skipped{ false };
    FileLog log;
    g_lastTransferError.clear();
    {
      WatchSkipped watch(from->term.get(), &skipped, nullptr);
      struct Progress { TTerminal * term; TFileOperationProgressEvent was; ~Progress() { term->OnProgress = was; } } progress{ from->term.get(), from->term->OnProgress };
      from->term->OnProgress = [&log, was = progress.was](TFileOperationProgressType & P) { if (P.Operation == foCopy) log.add(P.FullFileName); if (was) was(P); };
      TNames remote(from->term.get(), { FromU8(source) }, false);
      std::unique_ptr<TStrings> files(new TStringList()); files->AddObject(FromU8(source), file);
      const bool ok = from->term->CopyToLocal(files.get(), IncludeTrailingBackslash(FromU8(r.staging)), &down, cpNoConfirmation, nullptr);
      if (!g_lastTransferError.empty()) return fail(g_lastTransferError);
      if (!ok && !skipped) return fail(T("The file could not be read."));
    }
    if (!dragfiles::present(r.staging + "/" + name)) { if (left != nullptr) left->any = skipped; return skipped || fail(T(kNothingArrived)); }
    if (const std::string lost = LostName(r, source, log.names); !lost.empty()) return fail(LostNameError(lost));
    if (const std::string n = UndecryptedName(r); !n.empty()) return fail(NoKeyError(n));
    bool ok;
    {
      WatchSkipped watch(to->term.get(), &skipped, &g_directAppending);
      g_directAppending = g_directKept = g_directLeft = false; g_directFolder = IsLocalFolder(r.staging + "/" + name);
      std::unique_ptr<TStrings> files(new TStringList()); files->Add(FromU8(r.staging + "/" + name));
      TNames remote(to->term.get(), { UnixIncludeTrailingBackslash(FromU8(targetDir)) + up.ChangeFileName(FromU8(name), osLocal, true) }, true);
      ok = to->term->CopyToRemote(files.get(), UnixIncludeTrailingBackslash(FromU8(targetDir)), &up, FLAGMASK(!g_transferQuestions, cpNoConfirmation), nullptr);
    }
    if (left != nullptr) { left->any = skipped || g_directLeft; left->kept = g_directKept; }
    if (!g_lastTransferError.empty()) return fail(g_lastTransferError);
    return ok || skipped;
  }
  catch (Exception & E) { return fail(g_lastTransferError.empty() ? ExceptionToU8(E) : g_lastTransferError); }
  catch (...) { return fail(g_lastTransferError.empty() ? T("unknown error") : g_lastTransferError); }
}

std::vector<QueueItem> queueItems()
{
  for (size_t i = 0; i < g_queues.size(); i++)
  {
    try { RefreshQueue(g_queues[i].get()); g_queues[i]->queue->Idle(); }
    catch (Exception & E) { LogLine("queue: " + ExceptionToU8(E)); }
    catch (...) {}
  }
  AdvanceRelays();
  if (const std::vector<std::string> temporary = EndedStagings(); !temporary.empty())
  { ++g_queuesEnding; std::thread([temporary] { RemoveStagings(temporary); --g_queuesEnding; }).detach(); }
  // a former connection's queue that has finished is no longer needed
  for (size_t i = 0; i < g_queues.size(); )
  {
    bool busy = g_queues[i]->accepts;
    for (auto & p : g_queues[i]->ids) if (QueueEntry * e = FindEntry(p.second); e != nullptr && !e->ended) busy = true;
    if (busy) { i++; continue; }
    std::unique_ptr<SessionQueue> done = std::move(g_queues[i]); g_queues.erase(g_queues.begin() + i);
    ++g_queuesEnding;
    std::thread([done = std::move(done)]() mutable { try { done.reset(); } catch (...) {} --g_queuesEnding; }).detach();
  }
  std::vector<QueueItem> r;
  for (auto & e : g_queueEntries) r.push_back(e->item);
  return r;
}

std::vector<std::string> queueFiles(int id)
{
  QueueEntry * e = FindEntry(id);
  if (e == nullptr || !e->files) return std::vector<std::string>();
  std::lock_guard<std::mutex> lk(e->files->mtx);
  return e->files->names;
}
bool queueQuestion(int id, TransferQuestion & question)
{
  QueueEntry * e = FindEntry(id);
  if (e == nullptr || e->ended || !e->questionOpen || e->answered) return false;
  if (GroupAnswer(*e->group, e->asks, e->asksAnswers) != 0) return false;      // answered with another one of its group meanwhile
  question = e->question;
  return true;
}
void queueAnswer(int id, const TransferAnswer & answer)
{
  QueueEntry * e = FindEntry(id);
  if (e == nullptr || e->ended || !e->questionOpen) return;
  e->answer = answer; e->answered = true;
  if (answer.answer != TransferAnswer::Cancel) return;
  std::vector<int> others;
  for (auto & o : g_queueEntries) if (o.get() != e && !o->ended && o->group == e->group) others.push_back(o->item.id);
  for (int o : others) queueCancel(o);
}
bool queueSuspend(int id) { TQueueItemProxy * p; return QueueOf(id, &p) != nullptr && p->Pause(); }
bool queueResume(int id) { TQueueItemProxy * p; return QueueOf(id, &p) != nullptr && p->Resume(); }
bool queueExecute(int id) { TQueueItemProxy * p; return QueueOf(id, &p) != nullptr && p->ExecuteNow(); }
bool queueSpeed(int id, int & limitKB)
{
  limitKB = 0;
  TQueueItemProxy * p;
  QueueEntry * e = FindEntry(id);
  if (e == nullptr || e->ended || e->item.remove) return false;
  unsigned long limit = 0;
  if (e->relay && e->relay->downloaded && !e->relay->uploading) limit = e->relay->upload.CPSLimit;      // between its two steps
  else if (QueueOf(id, &p) == nullptr || !p->GetCPSLimit(limit)) return false;
  limitKB = static_cast<int>(limit / 1024);
  return true;
}
bool queueSetSpeed(int id, int limitKB)
{
  TQueueItemProxy * p;
  QueueEntry * e = FindEntry(id);
  if (e == nullptr || e->ended || e->item.remove) return false;
  const unsigned long limit = static_cast<unsigned long>(std::max(0, std::min(limitKB, INT_MAX / 1024))) * 1024UL;
  if (e->relay && !e->relay->uploading)
  {
    e->relay->upload.CPSLimit = limit;      // also of what comes after the download
    if (e->relay->downloaded) return true;
  }
  if (QueueOf(id, &p) == nullptr || !p->SetCPSLimit(limit)) return false;
  LogLine("queue: speed limit of " + e->item.source + ": " + (limit == 0 ? std::string("none") : std::to_string(limit / 1024) + " KB/s"));
  return true;
}
bool queueCancel(int id)
{
  TQueueItemProxy * p;
  QueueEntry * e = FindEntry(id);
  if (e == nullptr || e->ended) return false;
  if (e->relay) e->relay->cancel = true;
  if (e->relay && e->relay->downloaded && !e->relay->uploading) { e->ended = true; e->item.state = QueueItem::Cancelled; return true; }     // between its two steps
  if (QueueOf(id, &p) == nullptr) return false;
  if (e->questionOpen) e->cancelled = true;               // (it ends as if the question had been answered so)
  e->item.error.clear();                                  // what it says on the way out is not a failure
  if (!p->Delete()) e->cancelWanted = true;
  return true;
}
bool queueMove(int id, bool sooner)
{
  TQueueItemProxy * p;
  SessionQueue * q = QueueOf(id, &p);
  if (q == nullptr || !p->Move(sooner)) return false;
  RefreshQueue(q);
  return true;
}
void queueRemove(int id)
{
  QueueEntry * e = FindEntry(id);
  if (e == nullptr || !e->ended) return;
  g_queueIndex.erase(id);
  for (size_t i = 0; i < g_queueEntries.size(); i++) if (g_queueEntries[i]->item.id == id) { g_queueEntries.erase(g_queueEntries.begin() + i); break; }
}
void setQueueLimit(int connections)
{ g_queueLimit = std::max(1, std::min(9, connections)); for (auto & q : g_queues) q->queue->TransfersLimit = g_queueLimit; }
void setQueueEnabled(bool enabled)
{ g_queueEnabled = enabled; for (auto & q : g_queues) q->queue->Enabled = enabled; }
std::string logDirectory() { return LogDir(); }
std::string defaultLogFile(bool xml) { return LogDir() + (xml ? "/!S.xml" : "/!S.log"); }
void setLoggingFailedCallback(const std::function<void(const std::string &)> & cb) { std::lock_guard<std::mutex> lk(g_loggingFailedMtx); g_loggingFailedCb = cb; }
bool setLogging(const LogSettings & settings)
{
  if (g_uiInside) return false;
  std::unique_lock<std::recursive_mutex> lk(g_engineMutex, std::try_to_lock);
  if (!lk.owns_lock()) return false;
  g_logging = settings;
  if (!g_engineInited) return true;          // with the first session
  ApplyLogging();
  // (not by Configuration->OnChange: that runs under the configuration's lock, which a session writing to its log waits for)
  for (auto & s : g_sess) if (s->term) s->term->ReflectSettings();
  for (auto & q : g_queues) if (q->retired && q->retired->term) q->retired->term->ReflectSettings();
  return true;
}
bool queueBusy(int session)
{
  for (auto & e : g_queueEntries)
    if (!e->ended && !e->item.hidden && (session == 0 || e->item.session == session || (e->relay && !e->relay->uploading && e->relay->from == session))) return true;
  return false;
}

int cloudTransfers()
{
  // (a queue goes on when its tab is closed)
  auto cloud = [](int session) {
    for (const auto & q : g_queues) if (q->session == session && q->params.o.protocol == Protocol::Rclone) return true;
    SESSIONS_LOCK;
    for (const auto & s : g_sess) if (s->id == session && s->params.o.protocol == Protocol::Rclone) return true;
    return false; };
  int n = 0;
  for (const auto & e : g_queueEntries) if (!e->ended && !e->item.hidden && (cloud(e->item.session) || (e->relay && (cloud(e->relay->from) || cloud(e->relay->to))))) ++n;
  return n;
}

int sessionCount() { SESSIONS_LOCK; return (int)g_sess.size(); }
int activeSession() { SESSIONS_LOCK; return g_active; }
int shownSessionId() { return (g_active >= 0 && g_active < (int)g_sess.size()) ? g_sess[g_active]->id : 0; }
bool engineFree()
{
  if (g_uiInside) return false;
  std::unique_lock<std::recursive_mutex> lk(g_engineMutex, std::try_to_lock);
  return lk.owns_lock();
}
int sessionIdAt(int i) { SESSIONS_LOCK; return (i >= 0 && i < (int)g_sess.size()) ? g_sess[i]->id : 0; }
int activeSessionId() { SESSIONS_LOCK; return (g_active >= 0 && g_active < (int)g_sess.size()) ? g_sess[g_active]->id : 0; }
std::string sessionLabel(int i) { SESSIONS_LOCK; return (i >= 0 && i < (int)g_sess.size()) ? g_sess[i]->label : std::string(); }
void switchSession(int i) { ENGINE_LOCK; if (i >= 0 && i < (int)g_sess.size()) g_active = i; }
void closeSession(int i)
{
  ENGINE_LOCK;
  if (i < 0 || i >= (int)g_sess.size()) return;
  Sess * s = g_sess[i].get();
  bool queued = false;
  for (auto & q : g_queues) queued = queued || (q->session == s->id && q->accepts);
  if (queued) DropQueues(s->id, std::move(g_sess[i]));    // its queue refers to it: they go together
  else
  {
    DropQueues(s->id, nullptr);
    if (s->term) { try { if (s->term->Active) s->term->Close(); } catch (...) {} }
  }
  g_sess.erase(g_sess.begin() + i);
  if (g_sess.empty()) g_active = -1;
  else if (g_active > i) g_active--;
  else if (g_active == i) g_active = std::min(i, (int)g_sess.size() - 1);
}

int addDormantSession(const ConnectOptions & o)
{
  ENGINE_LOCK;
  std::unique_ptr<Sess> s(new Sess());
  s->id = g_nextSessionId++;
  s->label = o.protocol == Protocol::Rclone ? o.host : o.user + "@" + o.host;
  s->params.o = o;
  s->params.valid = true;
  s->dormant = true;
  g_sess.push_back(std::move(s));
  if (g_active < 0) g_active = 0;
  return (int)g_sess.size() - 1;
}
int addLocalSession()
{
  ENGINE_LOCK;
  std::unique_ptr<Sess> s(new Sess());
  s->id = g_nextSessionId++;
  s->local = true;
  g_sess.push_back(std::move(s));
  if (g_active < 0) g_active = 0;
  return (int)g_sess.size() - 1;
}
bool sessionLocal(int i)
{ SESSIONS_LOCK; if (i < 0) i = g_active; return i >= 0 && i < (int)g_sess.size() && g_sess[i]->local; }
bool sessionDormant(int i)
{ SESSIONS_LOCK; if (i < 0) i = g_active; return i >= 0 && i < (int)g_sess.size() && g_sess[i]->dormant; }
void disconnectSession(int i)
{
  ENGINE_LOCK;
  if (i < 0) i = g_active;
  if (i < 0 || i >= (int)g_sess.size() || g_sess[i]->dormant || g_sess[i]->local) return;
  std::unique_ptr<Sess> s(new Sess());
  Sess * old = g_sess[i].get();
  s->id = old->id; s->label = old->label; s->params = old->params; s->password = old->password;
  s->dormant = true;
  std::unique_ptr<Sess> last = std::move(g_sess[i]);
  g_sess[i] = std::move(s);
  bool queued = false;
  for (auto & q : g_queues) queued = queued || (q->session == last->id && q->accepts);
  if (queued) DropQueues(last->id, std::move(last));      // its queue refers to it: they go together
  else
  {
    DropQueues(last->id, nullptr);
    if (last->term) { try { if (last->term->Active) last->term->Close(); } catch (...) {} }
  }
}
void moveSession(int from, int to)
{
  ENGINE_LOCK;
  const int n = (int)g_sess.size();
  if (from < 0 || to < 0 || from >= n || to >= n || from == to) return;
  Sess * active = (g_active >= 0 && g_active < n) ? g_sess[g_active].get() : nullptr;
  std::unique_ptr<Sess> s = std::move(g_sess[from]);
  g_sess.erase(g_sess.begin() + from);
  g_sess.insert(g_sess.begin() + to, std::move(s));
  for (int i = 0; i < n; i++) if (g_sess[i].get() == active) g_active = i;
}
void setSiteName(const std::string & name) { ENGINE_LOCK; if (g_active >= 0 && g_active < (int)g_sess.size()) g_sess[g_active]->params.o.siteName = name; }
ConnectOptions sessionOptions(int i)
{ SESSIONS_LOCK; if (i < 0) i = g_active; return (i >= 0 && i < (int)g_sess.size()) ? g_sess[i]->params.o : ConnectOptions(); }

//--- public keys on the server ---
namespace {
std::string FileText(const std::string & path) { std::ifstream in(path, std::ios::binary); return std::string(std::istreambuf_iterator<char>(in), std::istreambuf_iterator<char>()); }
std::vector<std::string> Words(const std::string & s) { std::vector<std::string> r; std::string w; for (char c : s + " ") if (isspace((unsigned char)c)) { if (!w.empty()) r.push_back(w); w.clear(); } else w += c; return r; }
// "algorithm Base64 comment" of a public key line (options before it are skipped). False: it is none.
bool ParsePublicLine(const std::string & text, std::string & algorithm, std::string & key, std::string & comment)
{
  const std::vector<std::string> w = Words(text.substr(0, text.find('\n')));
  for (size_t i = 0; i + 1 < w.size(); i++)
  {
    RawByteString b;
    if (w[i + 1].size() < 32 || w[i + 1].compare(0, 4, "AAAA") != 0) continue;
    try { b = DecodeBase64ToStr(FromU8(w[i + 1])); } catch (...) { continue; }
    // the key names its algorithm itself: length, name
    if (b.Length() < 4 + (int)w[i].size() || std::string(b.c_str() + 4, w[i].size()) != w[i]) continue;
    algorithm = w[i]; key = w[i + 1]; comment.clear();
    for (size_t k = i + 2; k < w.size(); k++) comment += (comment.empty() ? "" : " ") + w[k];
    return true;
  }
  return false;
}
// The public part of a private key in OpenSSH's own format, which is not encrypted
std::string PublicOfOpenSsh(const std::string & text)
{
  static const std::string Begin = "-----BEGIN OPENSSH PRIVATE KEY-----", End = "-----END";
  const size_t from = text.find(Begin), to = (from == std::string::npos) ? from : text.find(End, from + Begin.size());
  if (to == std::string::npos) return std::string();
  std::string b64; for (char c : text.substr(from + Begin.size(), to - from - Begin.size())) if (!isspace((unsigned char)c)) b64 += c;
  const RawByteString raw = DecodeBase64ToStr(FromU8(b64));
  const std::string b(raw.c_str(), (size_t)raw.Length());
  size_t at = 15;                                                    // "openssh-key-v1" and its NUL
  auto number = [&](size_t i) { return i + 4 <= b.size() ? ((size_t)(unsigned char)b[i] << 24) | ((size_t)(unsigned char)b[i + 1] << 16) | ((size_t)(unsigned char)b[i + 2] << 8) | (unsigned char)b[i + 3] : (size_t)-1; };
  for (int skip = 0; skip < 3; skip++) { const size_t n = number(at); if (n > b.size() || at + 4 + n > b.size()) return std::string(); at += 4 + n; }     // cipher, KDF, its options
  if (number(at) != 1) return std::string();
  at += 4;
  const size_t n = number(at);
  if (n > b.size() || at + 4 + n > b.size()) return std::string();
  const std::string key = b.substr(at + 4, n);
  const size_t name = (key.size() > 4) ? ((size_t)(unsigned char)key[2] << 8 | (unsigned char)key[3]) : 0;
  if (name == 0 || 4 + name > key.size()) return std::string();
  return key.substr(4, name) + " " + ToU8(EncodeStrToBase64(RawByteString(key.c_str(), (int)key.size())));
}
} // namespace

PublicKeyLine publicKeyLine(const std::string & keyFile, const std::string & passphrase)
{
  ENGINE_LOCK;
  PublicKeyLine r;
  std::vector<std::string> temps;
  try
  {
    EnsureEngineInited();
    std::error_code ec;
    if (!std::filesystem::is_regular_file(keyFile, ec)) { r.error = T("The file \"%1\" does not exist.", keyFile); return r; }
    if (std::filesystem::file_size(keyFile, ec) > 1000000) { r.error = T("\"%1\" is not a key.", keyFile); return r; }
    std::string algorithm, key;
    const std::string text = FileText(keyFile);
    const UnicodeString file = FromU8(keyFile);
    const TKeyType type = KeyType(file);
    if (type == ktSSH2 || type == ktOpenSSHPEM || type == ktOpenSSHNew || type == ktSSHCom) { UnicodeString c; r.encrypted = IsKeyEncrypted(type, file, c); }
    if (text.find("PRIVATE KEY") == std::string::npos && ParsePublicLine(text, algorithm, key, r.comment)) {}
    else
    {
      const std::string open = PublicOfOpenSsh(text);
      if (open.empty() || !ParsePublicLine(open, algorithm, key, r.comment))
      {
        UnicodeString comment, pass = FromU8(passphrase), from = file;
        bool certificate = false;
        if (type != ktSSH2)                                          // (a .ppk says it without its passphrase)
        {
          if (type != ktOpenSSHPEM && type != ktOpenSSHNew && type != ktSSHCom) { r.error = T("\"%1\" is not a key.", keyFile); return r; }
          if (IsKeyEncrypted(type, file, comment) && passphrase.empty()) { r.needsPassphrase = true; return r; }
          try { from = PrepareKey(keyFile, pass, temps); }
          catch (Exception & E) { r.needsPassphrase = IsKeyEncrypted(type, file, comment); r.error = ExceptionToU8(E); return r; }
        }
        if (!ParsePublicLine(ToU8(GetPublicKeyLine(from, comment, certificate)), algorithm, key, r.comment)) { r.error = T("\"%1\" is not a key.", keyFile); RemoveTempKeys(temps); return r; }
      }
      // the .pub file beside it, if it is this key's, knows the comment
      std::string a, k, c;
      if (ParsePublicLine(FileText(keyFile + ".pub"), a, k, c) && k == key && !c.empty()) r.comment = c;
    }
    if (r.comment.empty()) r.comment = std::filesystem::path(keyFile).filename().string();
    for (char & c : r.comment) if ((unsigned char)c < 0x20 || c == 0x7F) c = ' ';
    r.certificate = algorithm.find("-cert-") != std::string::npos;
    r.line = algorithm + " " + key + " " + r.comment;
  }
  catch (Exception & E) { r.error = ExceptionToU8(E); }
  catch (...) { r.error = T("unknown error"); }
  RemoveTempKeys(temps);
  return r;
}

std::string sshImplementation() { ENGINE_LOCK; return remoteConnected() ? ToU8(g_terminal->GetSessionInfo().SshImplementation) : std::string(); }
bool sshIsOpenSsh() { ENGINE_LOCK; return remoteConnected() && IsOpenSSH(g_terminal->GetSessionInfo().SshImplementation); }

namespace {
// TTerminal::UploadPublicKey downloads the file, and uploads it as a whole: a connection that breaks then leaves an account
// nobody can log in to, and bytes that are not UTF-8 come back changed. Here the line is only added behind what is there.
struct KeyFile
{
  TTerminal * term;
  std::string dir;                                           // for the copies, on this computer
  TQueryUserEvent query;
  explicit KeyFile(TTerminal * t) : term(t), query(t->OnQueryUser)
  {
    std::string d = (std::filesystem::temp_directory_path() / "freescp-keys-XXXXXX").string();
    if (mkdtemp(&d[0]) == nullptr) throw Exception(FromU8(T("A temporary directory could not be created.")));
    dir = d;
    // Nothing is tried again by itself: a line that has arrived although the answer got lost would be added twice
    term->OnQueryUser = [](TObject *, const UnicodeString & Query, TStrings * More, unsigned int Answers, const TQueryParams *, unsigned int & Answer, TQueryType, void *)
    {
      const std::string text = ToU8(Query);             // (its first line: the others explain buttons that are not there)
      g_lastTransferError = text.substr(0, text.find_first_of("\r\n"));
      for (int i = 0; More != nullptr && i < More->Count; i++) g_lastTransferError += "\n" + ToU8(RemoveMainInstructionsTag(More->Strings[i]));
      Answer = (Answers & qaAbort) ? qaAbort : (Answers & qaCancel) ? qaCancel : (Answers & qaNo) ? qaNo : (Answers & qaSkip) ? qaSkip : qaOK;
    };
  }
  ~KeyFile() { term->OnQueryUser = query; std::error_code ec; std::filesystem::remove_all(dir, ec); }
  std::unique_ptr<TRemoteFile> find(const UnicodeString & path) { return std::unique_ptr<TRemoteFile>(term->TryReadFile(path)); }
  // The error of a file that is there, but cannot be looked at, must not be taken for "it is not there"
  std::unique_ptr<TRemoteFile> listed(const UnicodeString & folder, const UnicodeString & name)
  {
    term->ExceptionOnFail = true;
    std::unique_ptr<TRemoteFileList> l;
    try { l.reset(term->ReadDirectoryListing(folder, TFileMasks())); } catch (...) { term->ExceptionOnFail = false; throw; }
    term->ExceptionOnFail = false;
    if (!l) { check(); throw Exception(FromU8(T("\"%1\" cannot be read.", ToU8(folder)))); }
    TRemoteFile * f = l->FindFile(name);
    return std::unique_ptr<TRemoteFile>(f != nullptr ? f->Duplicate(true) : nullptr);
  }
  void check() { if (!g_lastTransferError.empty()) throw Exception(FromU8(g_lastTransferError)); }
  std::string read(const UnicodeString & path)
  {
    std::unique_ptr<TRemoteFile> f = find(path);
    if (!f) { check(); throw Exception(FromU8(T("\"%1\" cannot be read.", ToU8(path)))); }
    if (f->IsDirectory || f->IsSymLink) throw Exception(FromU8(T("\"%1\" is not a file.", ToU8(path))));
    if (f->Size > 4000000) throw Exception(FromU8(T("\"%1\" is too large for a file of keys.", ToU8(path))));
    f->FullFileName = path;
    std::unique_ptr<TStrings> files(new TStringList()); files->AddObject(path, f.get());
    TCopyParamType cp; FillPlainCopyParam(cp);
    const std::string local = dir + "/" + ToU8(UnixExtractFileName(path));
    std::error_code ec; std::filesystem::remove(local, ec);
    g_lastTransferError.clear();
    const bool ok = term->CopyToLocal(files.get(), FromU8(dir + "/"), &cp, cpNoConfirmation, nullptr);
    check();
    if (!ok || !std::filesystem::is_regular_file(local, ec)) throw Exception(FromU8(T("\"%1\" cannot be read.", ToU8(path))));
    return FileText(local);
  }
  void append(const UnicodeString & path, const std::string & text, bool fresh)
  {
    const std::string local = dir + "/" + ToU8(UnixExtractFileName(path));
    { std::ofstream out(local, std::ios::binary | std::ios::trunc); out << text; if (!out.flush()) throw Exception(FromU8(T("A temporary file could not be written."))); }
    std::unique_ptr<TStrings> files(new TStringList()); files->Add(FromU8(local));
    TCopyParamType cp; FillPlainCopyParam(cp);
    cp.PreserveTime = false; cp.EncryptNewFiles = false;
    if (fresh) { cp.PreserveRights = true; cp.Rights.Number = TRights::rfUserRead | TRights::rfUserWrite; }
    g_lastTransferError.clear();
    const bool ok = term->CopyToRemote(files.get(), UnixIncludeTrailingBackslash(UnixExtractFilePath(path)), &cp, cpNoConfirmation | cpAppend, nullptr);
    check();
    if (!ok) throw Exception(FromU8(T("The public key could not be written.")));
  }
  // sshd ignores the file when others could change it, its directory or the home directory (StrictModes)
  bool tighten(const UnicodeString & path, std::string & changed)
  {
    std::unique_ptr<TRemoteFile> f = find(path);
    if (!f) return false;
    const int others = TRights::rfGroupWrite | TRights::rfOtherWrite;
    if ((f->Rights->Number & others) == 0) return true;
    TRemoteProperties props; props.Valid = TValidProperties() << vpRights;
    props.Rights = *f->Rights; props.Rights.Number = static_cast<unsigned short>(f->Rights->Number & ~others);
    g_lastTransferError.clear();
    try { term->ChangeFileProperties(path, nullptr, &props); } catch (...) { if (!term->Active) throw; }
    g_lastTransferError.clear();
    f = find(path);
    if (!f || (f->Rights->Number & others) != 0) return false;
    changed += (changed.empty() ? "" : ", ") + ToU8(path);
    return true;
  }
};
} // namespace

bool installPublicKey(const std::string & line, std::string * message, std::string * error)
{
  ENGINE_LOCK;
  auto fail = [&](const std::string & m) { LogLine("installPublicKey: " + m); if (error) *error = m; return false; };
  std::string algorithm, key, comment;
  if (!ParsePublicLine(line, algorithm, key, comment) || line.find('\n') != std::string::npos) return fail(T("This is not a public key."));
  if (algorithm.find("-cert-") != std::string::npos) return fail(T("This key contains an OpenSSH certificate.\nIt is not supposed to be added to OpenSSH authorized_keys file."));
  if (!remoteConnected()) return fail(T("not connected"));
  if (g_terminal->FSProtocol != cfsSFTP || g_terminal->IsEncryptingFiles()) return fail(T("A public key can be installed over SFTP only."));
  LogLine("installPublicKey: " + algorithm + " " + comment);
  TTerminal * term = g_terminal.get();
  const bool autoRead = term->AutoReadDirectory;
  struct Restore { TTerminal * t; bool r; ~Restore() { t->AutoReadDirectory = r; } } restore{ term, autoRead };
  term->AutoReadDirectory = false;
  try
  {
    g_lastTransferError.clear();
    KeyFile work(term);
    const UnicodeString home = UnixExcludeTrailingBackslash(term->GetHomeDirectory()), ssh = UnixIncludeTrailingBackslash(home) + UnicodeString(L".ssh");
    const UnicodeString homeListed = home.IsEmpty() ? UnicodeString(L"/") : home;
    if (!work.listed(homeListed, L".ssh"))
    {
      TRemoteProperties props; props.Valid = TValidProperties() << vpRights;
      props.Rights.Number = TRights::rfUserRead | TRights::rfUserWrite | TRights::rfUserExec;
      term->CreateDirectory(ssh, &props);
      work.check();
    }
    UnicodeString path = ssh + UnicodeString(L"/authorized_keys");
    std::string before, added = line + "\n";
    const std::unique_ptr<TRemoteFile> there = work.listed(ssh, L"authorized_keys");
    if (there)
    {
      // A link is followed here: the size of the link itself was taken for the end of the file it points to
      const std::string named = ToU8(path);
      try { path = term->AbsolutePath(path, false); } catch (Exception &) { if (!term->Active) throw; path = UnicodeString(); }
      if (path.IsEmpty() || (there->IsSymLink && !work.find(path))) return fail(T("\"%1\" is a link to a file that cannot be found. It was not changed.", named));
      g_lastTransferError.clear();
      before = work.read(path);
      if (before.find('\0') != std::string::npos) return fail(T("\"%1\" is not a text file. It was not changed.", ToU8(path)));
      std::stringstream lines(before);
      for (std::string l; std::getline(lines, l); )
      {
        const std::vector<std::string> w = Words(l);
        if (w.empty() || w[0][0] == '#' || std::find(w.begin(), w.end(), key) == w.end()) continue;
        std::string changed;
        const bool right = work.tighten(ssh, changed) & work.tighten(path, changed);
        if (message) *message = T("\"%1\" file already contains public key line:", "authorized_keys") + "\n" + l + (right ? "" : "\n\n" + T("Though potentially wrong permissions of \".ssh/authorized_keys\" file and/or its parent folder were detected. Please check them."));
        return true;
      }
      if (!before.empty() && before.back() != '\n') added = "\n" + added;
    }
    try { work.append(path, added, !there); }
    catch (Exception & E)
    {
      const std::string why = ExceptionToU8(E);
      if (!term->Active) return fail(T("%1\n\nThe keys that were in the file are still there. Log in again and repeat it: a key is never added twice.", why));
      return fail(why);
    }
    const std::string after = work.read(path);
    if (after != before + added)
    {
      if (after.compare(0, before.size(), before) == 0) return fail(T("The public key was not written completely (is the disk full?). The keys that were in the file are still there."));
      const std::string copy = (EnsurePrivateLogDir() ? LogDir() : homeDir()) + "/authorized_keys.before";
      { std::ofstream out(copy, std::ios::binary | std::ios::trunc); out << before; }
      return fail(T("Something else has changed \"%1\" at the same time. Please check it. What was in it before is in %2.", ToU8(path), copy));
    }
    std::string changed, text = T("Public key \"%1\" was installed.\n\nYou can now login to the server using the key pair.", comment);
    const bool right = work.tighten(ssh, changed) & work.tighten(path, changed);
    std::unique_ptr<TRemoteFile> h = work.find(homeListed);
    const bool homeOpen = h && (h->Rights->Number & (TRights::rfGroupWrite | TRights::rfOtherWrite)) != 0;
    if (!changed.empty()) text += "\n\n" + T("Others could write to %1, and the server would have ignored the key: the permission was removed.", changed);
    if (!right) text += "\n\n" + T("Though potentially wrong permissions of \".ssh/authorized_keys\" file and/or its parent folder were detected. Please check them.");
    if (homeOpen) text += "\n\n" + T("Others can write to your home directory. Most servers ignore the key until that is changed (permissions 755).");
    g_lastTransferError.clear();
    LogLine("installPublicKey: OK");
    if (message) *message = text;
    return true;
  }
  catch (Exception & E) { return fail(g_lastTransferError.empty() ? ExceptionToU8(E) : g_lastTransferError); }
  catch (...) { return fail(T("unknown error")); }
}

bool changePassword(std::string & newPassword, std::string * error)
{
  ENGINE_LOCK;
  auto fail = [&](const std::string & m) { LogLine("changePassword: " + m); if (error) *error = m; return false; };
  if (!remoteConnected()) return fail(T("not connected"));
  if (!remoteCapable(Capability::ChangePassword)) return fail(T("The server does not support changing the password."));
  if (!g_promptCb) return fail(T("There is nobody to ask for the new password."));
  Sess * self = &AS();
  if (queueBusy(self->id)) return fail(T("Transfers of this session have not finished. They log in with the password that is about to change."));
  LogLine("changePassword ...");
  std::string chosen; bool rejected = false, cancelled = false, changed = false;
  std::vector<std::string> temps;
  try
  {
    std::unique_ptr<TSessionData> data(new TSessionData(L""));
    ConfigureSessionData(data.get(), self->params.o, temps);
    RemoveTempKeys(temps);
    NoCaches(data.get());
    PinVerifiedKeys(data.get(), self->params);
    data->DisableAuthentationsExceptPassword();
    data->ChangePassword = true;
    data->Password = UnicodeString();       // or the engine logs in with it when the change was refused, which looks like success
    std::unique_ptr<TTerminal> term(new TTerminal(data.get(), Configuration));
    const std::string known = self->params.o.keyFile.empty() ? self->params.o.password : std::string();
    term->AutoReadDirectory = false;
    term->OnPromptUser = [&](TTerminal * asking, TPromptKind Kind, UnicodeString Name, UnicodeString Instructions, TStrings * Prompts, TStrings * Results, bool & Result, void *)
    {
      Result = false;
      if (Results == nullptr) { Result = true; return; }
      DoNotRemember(Prompts);
      if (IsTunnelPrompt(asking)) { Result = StoredAnswer(Kind, true, self->params, Results); return; }
      if (Kind != pkNewPassword || Results->Count != 3) { rejected = true; return; }       // it asks for the password again: the current one was wrong
      PromptRequest rq; rq.kind = (int)Kind; rq.newPassword = true; rq.name = ToU8(Name); rq.instructions = ToU8(Instructions);
      for (int i = 0; i < 3; i++) { rq.prompts.push_back(ToU8(Prompts->Strings[i])); rq.echo.push_back(false); }
      std::vector<std::string> answers(3);
      { UiInside Inside; Result = g_promptCb(rq, answers); }
      if (!Result) { cancelled = true; chosen.clear(); return; }
      answers.resize(3);
      if (answers[0].empty()) answers[0] = known;                                         // "blank for previously entered password"
      chosen = answers[1];
      for (int i = 0; i < 3; i++) Results->Strings[i] = FromU8(answers[i]);
    };
    term->OnQueryUser = [](TObject *, const UnicodeString & Query, TStrings * More, unsigned int Answers, const TQueryParams * Params, unsigned int & Answer, TQueryType Type, void *)
    { Answer = AskServerQuery(Query, More, Answers, Params, Type, false); if (Type == qtError && !IsIdentityQuery(Params)) { g_lastTransferError = ToU8(Query); Answer = (Answers & qaAbort) ? qaAbort : (Answers & qaCancel) ? qaCancel : qaOK; } };
    term->OnInformation = [&](TTerminal *, const UnicodeString & Str, int, const UnicodeString &)
    { if (!Str.IsEmpty()) LogLine("  info: " + ToU8(Str)); if (Str == LoadStr(STATUS_AUTHENTICATED) && !chosen.empty()) changed = true; };
    term->Open();
    try { term->Close(); } catch (...) {}
  }
  catch (Exception & E)
  {
    RemoveTempKeys(temps);
    if (changed) LogLine("changePassword: changed; then: " + ExceptionToU8(E));      // the login was all it takes
    else if (cancelled) { if (error) error->clear(); LogLine("changePassword: cancelled"); return false; }
    else return fail(rejected ? T("The password was not changed: the server did not accept the current password.") : T("The password was not changed.\n\n%1", ExceptionToU8(E)));
  }
  catch (...) { RemoveTempKeys(temps); return fail(T("The password was not changed.")); }
  if (chosen.empty()) return fail(T("The server did not ask for a new password."));
  LogLine("changePassword: OK");
  newPassword = chosen;
  UsePassword(self, chosen);
  // an idle queue of this session would log in with the former one
  for (size_t i = 0; i < g_queues.size(); ) if (g_queues[i]->session == self->id && g_queues[i]->accepts) g_queues.erase(g_queues.begin() + i); else i++;
  return true;
}

//--- Generate Session URL/Code, Generate File URL ---
namespace {
// The session as its site describes it: without what is only our own way of running it. No secret is left in it unless asked for.
std::unique_ptr<TSessionData> DataForCode(bool secrets)
{
  const ConnectOptions & o = AS().params.o;
  std::unique_ptr<TSessionData> d(new TSessionData(L""));
  std::vector<std::string> temps;
  ConfigureSessionData(d.get(), o, temps);
  RemoveTempKeys(temps);
  // (never on the stack: its constructor writes through a pointer it has not set yet, which is only NULL from `new`, see Object.h)
  const std::unique_ptr<TSessionData> standard(new TSessionData(L""));
  d->CacheDirectories = standard->CacheDirectories; d->CacheDirectoryChanges = standard->CacheDirectoryChanges; d->PreserveDirectoryChanges = standard->PreserveDirectoryChanges;
  d->PublicKeyFile = FromU8(o.keyFile); d->TunnelPublicKeyFile = FromU8(o.tunnelKeyFile);      // (they may have been converted)
  if (g_terminal && g_terminal->Active) { g_terminal->FillSessionDataForCode(d.get()); d->RemoteDirectory = g_terminal->CurrentDirectory; }
  // Whoever is given the password so that they can log in has not been given the key for the files with it: it is never in here
  d->EncryptKey = L"";
  if (!secrets)
  {
    d->Password = L""; d->Passphrase = L""; d->NewPassword = L""; d->ProxyPassword = L""; d->TunnelPassword = L""; d->TunnelPassphrase = L"";
    // the engine writes these two among the ordinary settings, but they give access as a password does
    d->S3SessionToken = L""; d->FtpAccount = L"";
  }
  return d;
}
}
UrlParts urlParts()
{
  ENGINE_LOCK; UrlParts p;
  if (!remoteConnected()) return p;
  try
  {
    const auto d = DataForCode(true);
    p.userName = !d->UserName.IsEmpty(); p.password = p.userName && (!d->Password.IsEmpty() || !d->Passphrase.IsEmpty()); p.hostKey = !d->HostKey.IsEmpty(); p.remoteDir = true;
    p.rawSettings = DataForCode(false)->HasRawSettingsForUrl();
  }
  catch (Exception & E) { LogLine("generate URL: " + ExceptionToU8(E)); }
  catch (...) {}
  return p;
}
std::string generateUrl(const UrlParts & parts, const std::vector<std::string> & paths, std::string * error)
{
  ENGINE_LOCK;
  if (!remoteConnected()) { if (error) *error = T("not connected"); return std::string(); }
  try
  {
    const auto d = DataForCode(parts.password);
    const UnicodeString base = d->GenerateSessionUrl(FLAGMASK(parts.specific, sufSpecific) | FLAGMASK(parts.userName, sufUserName) | FLAGMASK(parts.password, sufPassword) |
                                                     FLAGMASK(parts.hostKey, sufHostKey) | FLAGMASK(parts.rawSettings, sufRawSettings));
    auto with = [&](UnicodeString path) { if (StartsStr(L"/", path)) path.Delete(1, 1); return ToU8(base + EncodeUrlPath(path)); };
    if (paths.empty())
      return (parts.remoteDir ? with(UnixIncludeTrailingBackslash(d->RemoteDirectory)) : ToU8(base)) + (parts.save ? ";save" : "");
    std::string r;
    for (const std::string & p : paths) r += (r.empty() ? "" : "\n") + with(FromU8(p));
    return r;
  }
  catch (Exception & E) { if (error) *error = ExceptionToU8(E); return std::string(); }
}
namespace {
// The engine writes the switches of a transfer for WinSCP's dialog, as RTF with links (Common.cpp, RtfText and RtfLink): the text of it
std::string TextOfRtf(const UnicodeString & Rtf)
{
  UnicodeString r;
  for (int i = 1; i <= Rtf.Length(); )
  {
    const wchar_t c = Rtf[i];
    if (c == L'{' && Rtf.SubString(i, 3) == L"{\\*")          // the address of a link: to its end
    {
      int depth = 0;
      do { if (Rtf[i] == L'\\') i++; else if (Rtf[i] == L'{') depth++; else if (Rtf[i] == L'}') depth--; i++; } while (depth > 0 && i <= Rtf.Length());
    }
    else if (c == L'{' || c == L'}') i++;
    else if (c == L'\\' && i < Rtf.Length())
    {
      if (Rtf[i + 1] == L'\\' || Rtf[i + 1] == L'{' || Rtf[i + 1] == L'}') { r += Rtf[i + 1]; i += 2; continue; }
      int e = i + 1; while (e <= Rtf.Length() && Rtf[e] >= L'a' && Rtf[e] <= L'z') e++;
      const UnicodeString word = Rtf.SubString(i + 1, e - i - 1);
      const int digits = e; while (e <= Rtf.Length() && Rtf[e] >= L'0' && Rtf[e] <= L'9') e++;
      if (word == L"u") { r += static_cast<wchar_t>(StrToIntDef(Rtf.SubString(digits, e - digits), L'?')); e++; }       // "\\u1234?"
      else if (e <= Rtf.Length() && Rtf[e] == L' ') e++;
      i = e;
    }
    else { r += c; i++; }
  }
  return ToU8(r);
}
}
std::vector<std::string> scriptCommands(bool password, const CodeTransfer * transfer, std::string * error)
{
  ENGINE_LOCK;
  std::vector<std::string> r;
  if (!remoteConnected()) { if (error) *error = T("not connected"); return r; }
  using scriptcode::parameter;
  // (without its key the script would upload readable files, without a word)
  if (AS().params.o.encryptFiles) r.push_back(T("# This site encrypts files. Its key is not in this script: without -rawsettings EncryptKey=... files are uploaded unencrypted."));
  try
  {
    r.push_back("open " + ToU8(DataForCode(password)->GenerateOpenCommandArgs(false))); r.push_back("");
    if (transfer == nullptr) { r.push_back("# Your command 1"); r.push_back("# Your command 2"); }
    else
    {
      const CodeTransfer & t = *transfer;
      const std::string local = "lcd " + parameter(t.localDir), remote = "cd " + parameter(t.remoteDir);
      r.push_back(t.upload ? local : remote); r.push_back(t.upload ? remote : local); r.push_back("");
      TCopyParamType cp; FillShownCopyParam(cp, t.settings);
      const TUsableCopyParamAttrs limits = g_terminal->UsableCopyParamAttrs(0);
      const std::string command = std::string(t.upload ? "put" : "get") + (t.move ? " -delete" : "") + TextOfRtf(cp.GenerateTransferCommandArgs(t.upload ? limits.Upload : limits.Download, UnicodeString()));
      for (const std::string & f : t.files)
        r.push_back(command + " " + parameter(scriptcode::fileName(t.upload ? f : scriptcode::literalMask(f))) + (t.newName.empty() ? std::string() : " " + parameter(scriptcode::fileName(t.newName))));
      // (`put` takes masks, too, and a file called "*" would stand for all of them)
      if (t.upload) for (const std::string & f : t.files) if (f.find_first_of("*?") != std::string::npos) { if (error) *error = T("The name \"%1\" would be taken for a mask in a script.", f); r.clear(); return r; }
      for (const std::string & line : r) if (!scriptcode::writable(line)) { if (error) *error = T("There is a name with a line break in it. It cannot be written into a script."); r.clear(); return r; }
    }
    r.push_back(""); r.push_back("exit");
  }
  catch (Exception & E) { if (error) *error = ExceptionToU8(E); r.clear(); }
  return r;
}

//--- sites of other programs ---
namespace { ImportedSite SiteOf(TSessionData * d, bool winScp); }
bool parseSessionUrl(const std::string & url, ConnectOptions & o, std::string * file)
{
  ENGINE_LOCK;
  try
  {
    int info = 0;
    UnicodeString fileName;
    std::unique_ptr<TSessionData> d(StoredSessions->ParseUrl(FromU8(urllogic::withoutSettings(url)), nullptr, info, file != nullptr ? &fileName : nullptr));
    if (!d || FLAGCLEAR(info, piProtocolDefined) || d->HostName.IsEmpty()) return false;
    // where and who, nothing else: a URL can also carry raw settings, and it may come from anywhere
    const ConnectOptions all = SiteOf(d.get(), false).o;
    o = ConnectOptions();
    o.host = all.host; o.port = all.port; o.user = all.user; o.password = all.password; o.protocol = all.protocol;
    o.tls = all.tls; o.ftpExplicitTls = all.ftpExplicitTls; o.remoteDir = all.remoteDir;
    if (file != nullptr) *file = ToU8(fileName);
    return true;
  }
  catch (...) { return false; }
}
namespace {

// The text of a password as WinSCP stores it in its INI file (source/core/Security.cpp: hexadecimal,
// each byte inverted and XORed; behind the flag, a length and some padding: key + password). The engine's
// own DecryptPassword returns its argument here (interface_stub.cpp): nothing is stored in that form.
// Throws if a master password protects it. Text that is not in this form is the password itself.
std::string FromWinScp(const std::string & stored, const std::string & key)
{
  std::string b;
  if (stored.size() < 8 || stored.size() % 2 != 0) return stored;
  for (size_t i = 0; i < stored.size(); i += 2)
  {
    if (!isxdigit((unsigned char)stored[i]) || !isxdigit((unsigned char)stored[i + 1])) return stored;
    b += (char)(~(strtol(stored.substr(i, 2).c_str(), nullptr, 16) ^ 0xA3) & 0xFF);
  }
  auto at = [&](size_t i) { return i < b.size() ? (unsigned char)b[i] : 0; };
  if (at(0) != 0xFF) return stored;
  size_t length, p;
  if (at(1) == 0) { length = at(2); p = 3; }
  else if (at(1) == 2) { length = (at(2) << 8) + at(3); p = 4; }
  else throw Exception(L"master password");
  p += 1 + at(p);
  const std::string text = (p <= b.size()) ? b.substr(p, length) : std::string();
  if (text.size() != length || text.compare(0, key.size(), key) != 0) return std::string();
  return text.substr(key.size());
}

// A session as WinSCP reads it -> what our sites hold.
ImportedSite SiteOf(TSessionData * d, bool winScp)
{
  ImportedSite s;
  ConnectOptions & o = s.o;
  auto warn = [&](const std::string & w) { s.warning += (s.warning.empty() ? "" : "\n") + w; };
  auto secret = [&](const std::function<UnicodeString()> & get, const std::string & key) -> std::string {
    try { return winScp ? FromWinScp(ToU8(get()), key) : ToU8(get()); }
    catch (...) { warn(T("Its password is protected by a master password and was not imported.")); return std::string(); }
  };
  s.name = ToU8(d->Name);
  o.host = ToU8(d->HostName); o.port = d->PortNumber; o.user = ToU8(d->UserName);
  switch (d->FSProtocol)
  {
    case fsSCPonly: o.protocol = Protocol::Scp; break;
    case fsFTP:     o.protocol = Protocol::Ftp; break;
    case fsWebDAV:  o.protocol = Protocol::WebDav; break;
    case fsS3:      o.protocol = Protocol::S3; break;
    case fsRclone:  o.protocol = Protocol::Rclone; break;
    default:        o.protocol = Protocol::Sftp; break;
  }
  const bool ssh = (o.protocol == Protocol::Sftp || o.protocol == Protocol::Scp);
  o.tls = !ssh && (d->Ftps != ftpsNone);
  o.ftpExplicitTls = (d->Ftps != ftpsImplicit);
  o.ftpPassive = d->FtpPasvMode;
  o.serverCrLf = (d->EOLType == eolCRLF);
  o.utf8Names = (d->NotUtf == asOff) ? 1 : (d->NotUtf == asOn) ? 2 : 0;
  auto keyFile = [&](const UnicodeString & f) -> std::string {
    if (f.IsEmpty()) return std::string();
    if (!FileExists(f)) warn(T("The private key file \"%1\" does not exist on this computer.", ToU8(f)));
    return ToU8(f);
  };
  if (ssh) o.keyFile = keyFile(d->PublicKeyFile);
  o.password = secret([&] { return d->Password; }, o.user + o.host);
  if (!o.keyFile.empty())
    if (const std::string p = secret([&] { return d->Passphrase; }, o.user + o.host); !p.empty()) o.password = p;
  if (o.protocol == Protocol::Sftp && !d->EncryptKey.IsEmpty())
  {
    // without the key the site still says that it encrypts: connect() then asks for it
    o.encryptFiles = true;
    try { o.encryptKey = winScp ? FromWinScp(ToU8(d->EncryptKey), o.user + o.host) : ToU8(d->EncryptKey); } catch (...) {}
    if (std::string ignored; !validateEncryptKey(o.encryptKey, &ignored))
    { o.encryptKey.clear(); warn(T("Its encryption key is protected by a master password or damaged and was not imported. You are asked for it when you connect.")); }
  }
  o.useAgent = d->TryAgent;
  o.agentForward = d->AgentFwd;
  if (d->Tunnel)
  {
    o.tunnel = true;
    o.tunnelHost = ToU8(d->TunnelHostName); o.tunnelPort = d->TunnelPortNumber; o.tunnelUser = ToU8(d->TunnelUserName);
    o.tunnelKeyFile = keyFile(d->TunnelPublicKeyFile);
    o.tunnelPassword = secret([&] { return d->TunnelPassword; }, o.tunnelUser + o.tunnelHost);
    if (!o.tunnelKeyFile.empty())
      if (const std::string p = secret([&] { return d->TunnelPassphrase; }, o.tunnelKeyFile); !p.empty()) o.tunnelPassword = p;
  }
  if (d->ProxyMethod != ::pmNone)
  {
    o.proxyMethod = (d->ProxyMethod == pmSocks4) ? 1 : (d->ProxyMethod == pmSocks5) ? 2 : (d->ProxyMethod == pmHTTP) ? 3
                  : (d->ProxyMethod == pmTelnet && ssh) ? 4 : (d->ProxyMethod == pmCmd && ssh) ? 5 : 0;
    o.proxyTelnetCommand = ToU8(d->ProxyTelnetCommand);
    if (o.proxyMethod == 5) o.proxyLocalCommand = ToU8(d->ProxyLocalCommand);
    if (o.proxyMethod == 0) warn(T("Its proxy type is not supported: the proxy was not imported."));
    else
    {
      o.proxyHost = ToU8(d->ProxyHost); o.proxyPort = d->ProxyPort; o.proxyUser = ToU8(d->ProxyUsername);
      o.proxyPassword = secret([&] { return d->ProxyPassword; }, o.proxyUser + o.proxyHost);
    }
  }
  // (as in WinSCP's dialog: it counts for FTP only, and there more than the other type)
  if (o.protocol == Protocol::Ftp && d->FtpProxyLogonType != 0)
  {
    if (!isFtpProxy(kFtpProxy + d->FtpProxyLogonType)) warn(T("Its FTP proxy type is not supported: the proxy was not imported."));
    else
    {
      o.proxyMethod = kFtpProxy + d->FtpProxyLogonType;
      o.proxyHost = ToU8(d->ProxyHost); o.proxyPort = d->ProxyPort; o.proxyUser = ToU8(d->ProxyUsername);
      o.proxyPassword = secret([&] { return d->ProxyPassword; }, o.proxyUser + o.proxyHost);
      if (!winScp)        // FileZilla has the port in the name, WinSCP's import does not look at it
      {
        const size_t colon = o.proxyHost.rfind(':'); o.proxyPort = 21;
        if (colon != std::string::npos && o.proxyHost.find(':') == colon && atoi(o.proxyHost.c_str() + colon + 1) > 0)
        { o.proxyPort = atoi(o.proxyHost.c_str() + colon + 1); o.proxyHost.erase(colon); }
      }
    }
  }
  o.remoteDir = ToU8(d->RemoteDirectory);
  // a Windows path means nothing here
  if (const std::string l = ToU8(d->LocalDirectory); !l.empty() && l[0] == '/') o.localDir = l;
  o.timeout = d->Timeout;
  o.pingType = (d->PingType == ptNullPacket) ? 1 : (d->PingType == ptDummyCommand) ? 2 : 0;
  o.pingInterval = d->PingInterval;
  o.ftpPingType = (d->FtpPingType == fptOff) ? 0 : (d->FtpPingType == fptDirectoryListing) ? 2 : 1;
  o.ftpPingInterval = d->FtpPingInterval;
  o.timeOffset = TimeToMinutes(d->TimeDifference);
  o.timeOffsetAuto = d->TimeDifferenceAuto;
  o.dstWin = (d->DSTMode == dstmWin);
  o.ftpAccount = ToU8(d->FtpAccount); o.ftpPostLogin = ToU8(d->PostLoginCommands);
  while (!o.ftpPostLogin.empty() && (o.ftpPostLogin.back() == '\n' || o.ftpPostLogin.back() == '\r')) o.ftpPostLogin.pop_back();
  o.ftpListAll = FromAutoSwitch(d->FtpListAll); o.ftpMlsd = FromAutoSwitch(d->FtpUseMlsd);
  o.ftpForcePasvIp = FromAutoSwitch(d->FtpForcePasvIp); o.ftpHost = FromAutoSwitch(d->FtpHost);
  o.ipVersion = (d->AddressFamily == afIPv4) ? 1 : (d->AddressFamily == afIPv6) ? 2 : 0;
  o.bufferOpt = (d->SendBuf > 0) && d->SshSimple;
  if (o.protocol == Protocol::S3)
  {
    o.s3Region = ToU8(d->S3DefaultRegion); o.s3VirtualHost = (d->S3UrlStyle == s3usVirtualHost); o.s3RequesterPays = d->S3RequesterPays;
    o.s3Env = d->S3CredentialsEnv; o.s3Profile = ToU8(d->S3Profile); o.s3Token = ToU8(d->S3SessionToken);
    o.s3RoleArn = ToU8(d->S3RoleArn); o.s3RoleSession = ToU8(d->S3RoleSessionName);
  }
  o.noUserAuth = d->SshNoUserAuth; o.authKi = d->AuthKI; o.authKiPassword = d->AuthKIPassword; o.sshLegacyDes = d->Ssh2DES;
  for (const auto & b : kSshBugs) o.*b.option = FromAutoSwitch(d->Bug[b.bug]);
  if (ssh && !d->DetachedCertificate.IsEmpty())
  {
    o.sshCert = ToU8(d->DetachedCertificate);
    if (!FileExists(d->DetachedCertificate)) warn(T("The certificate file \"%1\" does not exist on this computer.", o.sshCert));
  }
  if (o.tunnel) o.tunnelLocalPort = d->TunnelLocalPortNumber;
  o.tlsMin = FromTlsVersion(d->MinTlsVersion); o.tlsMax = std::max(o.tlsMin, FromTlsVersion(d->MaxTlsVersion)); o.tlsReuse = d->SslSessionReuse;
  if (!d->TlsCertificateFile.IsEmpty() && (o.protocol == Protocol::Ftp || o.protocol == Protocol::WebDav))
  {
    o.tlsCert = ToU8(d->TlsCertificateFile);
    if (!FileExists(d->TlsCertificateFile)) warn(T("The certificate file \"%1\" does not exist on this computer.", o.tlsCert));
    // (WinSCP does not store its passphrase, but asks for it)
    o.certPass = secret([&] { return d->Passphrase; }, o.user + o.host);
  }
  o.davLiberalEscaping = d->WebDavLiberalEscaping; o.davRedirects = d->WebDavCrossDomainRedirects;
  o.compression = d->Compression;
  {
    std::unique_ptr<TSessionData> Defaults(new TSessionData(L""));
    if (d->CipherList != Defaults->CipherList) o.cipherList = ToU8(d->CipherList);
    if (d->KexList != Defaults->KexList) o.kexList = ToU8(d->KexList);
  }
  o.rekeyMinutes = d->RekeyTime; o.rekeyData = ToU8(d->RekeyData);
  o.gssapiAuth = d->AuthGSSAPI; o.gssapiDelegate = d->GSSAPIFwdTGT; o.gssapiKex = d->AuthGSSAPIKEX;
  o.sftpServer = ToU8(d->SftpServer); o.sftpMaxVersion = d->SFTPMaxVersion; o.posixRename = d->UsePosixRename;
  o.scpFallback = (d->FSProtocol == fsSFTP);
  o.sftpRealPath = FromAutoSwitch(d->SFTPRealPath);
  o.sftpBugSymlink = FromAutoSwitch(d->SFTPBug[sbSymlink]); o.sftpBugSignedTs = FromAutoSwitch(d->SFTPBug[sbSignedTS]);
  o.shell = ToU8(d->Shell); o.returnVar = ToU8(d->ReturnVar); o.listingCommand = ToU8(d->ListingCommand);
  o.clearAliases = d->ClearAliases; o.clearNationalVars = d->UnsetNationalVars; o.ignoreLsWarnings = d->IgnoreLsWarnings;
  o.lsFullTime = (d->SCPLsFullTime != asOff); o.scp1 = d->Scp1Compatibility; o.lookupGroups = FromAutoSwitch(d->LookupUserGroups);
  o.proxyLocalhost = d->ProxyLocalhost; o.proxyDns = FromAutoSwitch(d->ProxyDNS);
  o.rememberDir = d->UpdateDirectories; o.syncBrowsing = d->SynchronizeBrowsing;
  o.cacheDirs = d->CacheDirectories; o.cacheDirChanges = d->CacheDirectoryChanges; o.cachePermanent = d->PreserveDirectoryChanges;
  o.resolveLinks = d->ResolveSymlinks; o.followLinks = d->FollowDirectorySymlinks;
  o.recycleDeleted = d->DeleteToRecycleBin; o.recycleOverwritten = d->OverwrittenToRecycleBin;
  o.recyclePath = ToU8(d->RecycleBinPath);
  // WinSCP deletes for good when the box is ticked and the path is empty: importing it as "/tmp" is the safe reading
  if (!winScp)     // what the other program says nothing about: as a new site here, not as one of WinSCP
  {
    const ConnectOptions ours;
    o.rememberDir = ours.rememberDir; o.cacheDirs = ours.cacheDirs; o.cacheDirChanges = ours.cacheDirChanges; o.cachePermanent = ours.cachePermanent;
    o.scpFallback = ours.scpFallback; o.s3VirtualHost = ours.s3VirtualHost;
  }
  const unsigned int c = static_cast<unsigned int>(d->Color) & 0xFFFFFF;     // TColor is 0xBBGGRR
  o.color = static_cast<int>(((c & 0xFF) << 16) | (c & 0xFF00) | (c >> 16));
  o.note = ToU8(d->Note);
  return s;
}

// PuTTY for Unix: a file "Key=Value" per session, the name with %XX
std::vector<ImportedSite> PuttySites(const std::string & dir)
{
  std::vector<ImportedSite> r;
  std::error_code ec;
  for (const auto & e : std::filesystem::directory_iterator(dir, ec))
  {
    if (!e.is_regular_file(ec)) continue;
    std::map<std::string, std::string> v;
    std::ifstream in(e.path());
    for (std::string line; std::getline(in, line); )
      if (const size_t p = line.find('='); p != std::string::npos) v[line.substr(0, p)] = line.substr(p + 1);
    auto num = [&](const char * k, int def) { auto i = v.find(k); return (i == v.end() || i->second.empty()) ? def : atoi(i->second.c_str()); };
    ImportedSite s;
    const std::string f = e.path().filename().string();
    for (size_t i = 0; i < f.size(); i++)
      if (f[i] == '%' && i + 2 < f.size() && isxdigit((unsigned char)f[i + 1]) && isxdigit((unsigned char)f[i + 2]))
      { s.name += (char)strtol(f.substr(i + 1, 2).c_str(), nullptr, 16); i += 2; }
      else s.name += f[i];
    ConnectOptions & o = s.o;
    o.host = v["HostName"]; o.user = v["UserName"]; o.port = num("PortNumber", 22);
    if (const size_t at = o.host.rfind('@'); at != std::string::npos) { o.user = o.host.substr(0, at); o.host.erase(0, at + 1); }
    if (o.host.empty() || (!v["Protocol"].empty() && v["Protocol"] != "ssh") || s.name == "Default Settings") continue;
    o.keyFile = v["PublicKeyFile"];
    if (!o.keyFile.empty() && !std::filesystem::exists(o.keyFile, ec)) s.warning = T("The private key file \"%1\" does not exist on this computer.", o.keyFile);
    o.useAgent = num("TryAgent", 1) != 0;
    o.agentForward = num("AgentFwd", 0) != 0;
    o.gssapiAuth = num("AuthGSSAPI", 1) != 0; o.gssapiDelegate = num("GssapiFwd", 0) != 0; o.gssapiKex = num("AuthGSSAPIKEX", 0) != 0;
    const int proxy = num("ProxyMethod", 0);
    if (proxy >= 1 && proxy <= 5)
    {
      if (proxy == 4 && !v["ProxyTelnetCommand"].empty()) o.proxyTelnetCommand = v["ProxyTelnetCommand"];
      if (proxy == 5) o.proxyLocalCommand = v["ProxyTelnetCommand"];
      if (const int dns = num("ProxyDNS", 1); dns != 1) o.proxyDns = (dns == 2) ? 1 : 2;          // 0 = no, 1 = auto, 2 = yes
      o.proxyLocalhost = num("ProxyLocalhost", 0) != 0;
      o.proxyMethod = proxy; o.proxyHost = v["ProxyHost"]; o.proxyPort = num("ProxyPort", 80); o.proxyUser = v["ProxyUsername"]; o.proxyPassword = v["ProxyPassword"]; }
    else if (proxy != 0) s.warning += (s.warning.empty() ? "" : "\n") + T("Its proxy type is not supported: the proxy was not imported.");
    o.compression = num("Compression", 0) != 0;
    if (const int family = num("AddressFamily", 0); family == 1 || family == 2) o.ipVersion = family;
    if (const int secs = num("PingIntervalSecs", 0) + 60 * num("PingInterval", 0); secs > 0) { o.pingType = 1; o.pingInterval = std::min(3600, secs); }
    r.push_back(s);
  }
  return r;
}

} // namespace

std::vector<ImportedSite> importSites(SiteSource source, const std::string & file, std::string * error)
{
  ENGINE_LOCK;
  std::vector<ImportedSite> r;
  UnicodeString Error;
  try
  {
    EnsureEngineInited();
    if (source == SiteSource::Putty)
    {
      std::error_code ec;
      const char * dirs = getenv("PUTTYDIR");
      std::string dir = !file.empty() ? file : dirs != nullptr ? std::string(dirs) + "/sessions" : homeDir() + "/.config/putty/sessions";
      if (file.empty() && dirs == nullptr && !std::filesystem::is_directory(dir, ec)) dir = homeDir() + "/.putty/sessions";
      r = PuttySites(dir);
      if (r.empty()) Error = FromU8(T("No PuTTY sessions found.\n(%1)", dir));
    }
    else
    {
      std::unique_ptr<TStoredSessionList> List;
      if (source == SiteSource::OpenSsh) List.reset(Configuration->SelectOpensshSessionsForImport(StoredSessions, Error));
      else if (source == SiteSource::WinScpIni)
      {
        if (!std::filesystem::is_regular_file(file)) throw Exception(FromU8(T("The file \"%1\" does not exist.", file)));
        List.reset(Configuration->SelectSessionsForImport(StoredSessions, FromU8(file), Error));
      }
      else
      {
        const std::string dir = homeDir() + "/.config/filezilla/";
        const std::string sites = file.empty() ? dir + "sitemanager.xml" : file;
        if (!std::filesystem::is_regular_file(sites)) throw Exception(FromU8(T("FileZilla site manager file was not found.\n(%1)", sites)));
        List.reset(new TStoredSessionList(true));
        List->DefaultSettings = StoredSessions->DefaultSettings;
        const std::string settings = std::filesystem::path(sites).parent_path().string() + "/filezilla.xml";
        List->ImportFromFilezilla(FromU8(sites), FromU8(settings));
        if (List->Count == 0) Error = FromU8(T("No sites found in the FileZilla site manager file.\n(%1)", sites));
      }
      for (int i = 0; i < List->Count; i++)
      {
        TSessionData * d = List->Sessions[i];
        if (d->IsWorkspace || d->Hidden || d->HostName.IsEmpty()) continue;
        r.push_back(SiteOf(d, source == SiteSource::WinScpIni));
      }
    }
  }
  catch (Exception & E) { r.clear(); Error = FromU8(ExceptionToU8(E)); }
  catch (...) { r.clear(); Error = FromU8(T("The sites could not be read.")); }
  for (ImportedSite & s : r)
    if (const std::vector<std::string> commands = siteCommands(s.o); !commands.empty())
    {
      s.o.commandsUnseen = true;
      s.warning += (s.warning.empty() ? "" : "\n") + T("It runs commands or gives rights when it connects (you are asked before the first time):");
      for (const std::string & c : commands) s.warning += "\n  " + c;
    }
  std::sort(r.begin(), r.end(), [](const ImportedSite & a, const ImportedSite & b) { return a.name < b.name; });
  if (error) *error = r.empty() ? ToU8(RemoveMainInstructionsTag(Error)) : std::string();
  return r;
}

ImportedKeys importHostKeys(const std::string & iniFile, const std::vector<std::string> & names)
{
  ENGINE_LOCK;
  ImportedKeys r;
  try
  {
    EnsureEngineInited();
    UnicodeString Error;
    std::unique_ptr<TStoredSessionList> List(Configuration->SelectSessionsForImport(StoredSessions, FromU8(iniFile), Error));
    std::unique_ptr<THierarchicalStorage> Ini(TIniFileStorage::CreateFromPath(FromU8(iniFile)));
    Ini->AccessMode = smRead;
    // The engine writes over what is there. Whoever sends a file of sites could make another server pass for one the user knows: when any
    // key of a host is known here, none that differs is taken from the file, of whatever algorithm.
    auto keysOf = [](THierarchicalStorage * storage) {
      std::map<UnicodeString, UnicodeString> keys;
      if (storage->OpenSubKey(Configuration->SshHostKeysSubKey, false))
      {
        std::unique_ptr<TStringList> all(new TStringList()); storage->GetValueNames(all.get());
        for (int i = 0; i < all->Count; i++) keys[all->Strings[i]] = storage->ReadStringRaw(all->Strings[i], UnicodeString());
        storage->CloseSubKey();
      }
      return keys;
    };
    bool SessionList = false;
    std::unique_ptr<THierarchicalStorage> Known(Configuration->CreateScpStorage(SessionList));
    Known->AccessMode = smRead;
    const auto known = keysOf(Known.get()), offered = keysOf(Ini.get());
    std::set<std::string> added, refused;
    for (int i = 0; i < List->Count; i++)
    {
      TSessionData * d = List->Sessions[i];
      d->Selected = false;
      if (std::find(names.begin(), names.end(), ToU8(d->Name)) == names.end()) continue;
      const UnicodeString suffix = PuttyMungeStr(FORMAT(L"@%d:%s", (d->PortNumber, d->HostNameExpanded)));
      bool any = false, haveOne = false, differs = false;
      for (const auto & k : known) haveOne = haveOne || EndsText(suffix, k.first);
      for (const auto & k : offered)
      {
        if (!EndsText(suffix, k.first)) continue;
        any = true;
        const auto same = known.find(k.first);
        differs = differs || same == known.end() || same->second != k.second;
      }
      const std::string host = ToU8(d->HostNameExpanded) + ":" + std::to_string(d->PortNumber);
      if (any && haveOne && differs) refused.insert(host);
      else if (any && !haveOne) { d->Selected = true; added.insert(host); }
    }
    TStoredSessionList::ImportHostKeys(Ini.get(), List.get(), true);
    r.added.assign(added.begin(), added.end()); r.refused.assign(refused.begin(), refused.end());
    for (const std::string & h : r.refused) LogLine("importHostKeys: another key is known for " + h);
  }
  catch (Exception & E) { LogLine("importHostKeys: " + ExceptionToU8(E)); }
  catch (...) {}
  return r;
}

} // namespace engine

//--- for scriptrunner.cpp ---
#include "scriptbridge.h"
namespace scriptbridge
{
void init() { EnsureEngineInited(); }
void configure(TSessionData * d, const engine::ConnectOptions & o, std::vector<std::string> & temps) { ConfigureSessionData(d, o, temps); }
// What a site keeps although it is switched off at the moment (a proxy, a tunnel ...) is not in a session made for a login, nor taken from one
#define KEPT_FIELDS(F) F(ProxyHost, proxyHost) F(ProxyUsername, proxyUser) F(ProxyLocalCommand, proxyLocalCommand) \
  F(TunnelHostName, tunnelHost) F(TunnelUserName, tunnelUser) F(TunnelPublicKeyFile, tunnelKeyFile) F(PublicKeyFile, keyFile) F(DetachedCertificate, sshCert) \
  F(TlsCertificateFile, tlsCert) F(RemoteDirectory, remoteDir) F(LocalDirectory, localDir) F(Note, note) \
  F(S3DefaultRegion, s3Region) F(S3Profile, s3Profile) F(S3RoleArn, s3RoleArn) F(S3RoleSessionName, s3RoleSession)
#define KEPT_NUMBERS(F) F(ProxyPort, proxyPort) F(TunnelPortNumber, tunnelPort) F(TunnelLocalPortNumber, tunnelLocalPort) F(S3RequesterPays, s3RequesterPays) F(S3CredentialsEnv, s3Env)
void transfer(TCopyParamType & cp, const engine::TransferSettings & settings)
{
  // (with the mask that hidden files need with SCP: a script opens its sessions later)
  FillCopyParam(cp, settings);
  if (settings.excludeHidden) cp.IncludeFileMask.Masks = FromU8(WithoutHidden(settings.fileMask));
}
void stored(TSessionData * d, engine::ConnectOptions o, std::vector<std::string> & temps)
{
  const engine::ConnectOptions all = o;
  // (nothing is connected: no key has to be there, and no command has to be confirmed)
  o.encryptFiles = false; o.commandsUnseen = false; o.keyFile.clear(); o.tunnelKeyFile.clear(); o.sshCert.clear(); o.tlsCert.clear();
  ConfigureSessionData(d, o, temps);
#define F(Theirs, ours) d->Theirs = FromU8(all.ours);
  KEPT_FIELDS(F)
#undef F
#define F(Theirs, ours) d->Theirs = all.ours;
  KEPT_NUMBERS(F)
#undef F
  if (!all.proxyTelnetCommand.empty()) d->ProxyTelnetCommand = FromU8(all.proxyTelnetCommand);
  d->S3UrlStyle = all.s3VirtualHost ? s3usVirtualHost : s3usPath;
  d->Color = static_cast<int>(((all.color & 0xFF) << 16) | (all.color & 0xFF00) | ((all.color >> 16) & 0xFF));       // 0xBBGGRR
}
engine::ConnectOptions options(TSessionData * d)
{
  engine::ConnectOptions o = engine::SiteOf(d, true).o;
#define F(Theirs, ours) o.ours = ToU8(d->Theirs);
  KEPT_FIELDS(F)
#undef F
#define F(Theirs, ours) o.ours = d->Theirs;
  KEPT_NUMBERS(F)
#undef F
  o.proxyTelnetCommand = ToU8(d->ProxyTelnetCommand); o.s3VirtualHost = d->S3UrlStyle == s3usVirtualHost;
  for (std::string * secret : { &o.password, &o.proxyPassword, &o.tunnelPassword, &o.s3Token, &o.encryptKey, &o.certPass, &o.ftpAccount }) secret->clear();
  return o;
}
UnicodeString prepareKey(const std::string & file, UnicodeString & passphrase, std::vector<std::string> & temps) { return PrepareKey(file, passphrase, temps); }
void removeKeys(std::vector<std::string> & temps) { RemoveTempKeys(temps); }
std::string text(const char * english) { return T(english); }
std::string explain(Exception & E) { return ExceptionToU8(E); }
}
