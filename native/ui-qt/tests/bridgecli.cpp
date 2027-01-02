//---------------------------------------------------------------------------
// bridgecli.cpp — drives the Qt UI's engine bridge (enginebridge.h) from the command line, with no
// Qt involved. The GUI reaches the engine only through that header, so this exercises exactly the
// code path a dialog uses: connection options (SSH tunnel, proxy, key files), authentication
// prompts, transfer settings, find, directory sizes. Used by native/scripts/e2e-features.sh.
//
//   freescp-bridge-cli key=value ... -- "command|arg|arg" ...
//
// Options:  host= port= user= pass= proto=sftp|scp|ftp|dav|s3  key=<file>  tls=0|1|implicit
//           passive=0|1  tunnel=host:port:user:pass  tunnelkey=<file>
//           proxy=socks4|socks5|http|telnet|local|ftp1...ftp8:host:port[:user:pass]
//           x.<key>=<value>   (an option of Advanced Site Settings: engine::eachSiteOption)
//           answers=a|b|c   (queue of answers for authentication prompts; unset = no prompt callback)
//           log=<file> loglevel= logsensitive= logappend= logmax= logkeep= logxml=   (Preferences > Logging)
//           reopen=<ms>     (Preferences > Endurance: keep reconnecting for; default unlimited)
//           externalip=<address> localports=<first>-<last> knock=0   (Preferences > Network)
//           stall=<ms>      (the same: a server that has gone silent is given up after this; default a minute)
// Commands: see the dispatch table in main().
// Exit code: 0 = every command succeeded, 1 = connect failed, 2 = a command failed, 3 = usage.
//---------------------------------------------------------------------------
#include "enginebridge.h"
#include "translate.h"

#include <algorithm>
#include <cstdio>
#include <strings.h>
#include <unistd.h>
#include <fcntl.h>
#include <netinet/in.h>
#include <sys/socket.h>
#include <cstdlib>
#include <deque>
#include <map>
#include <sstream>
#include <string>
#include <chrono>
#include <thread>
#include <vector>

extern "C" int freescp_test_openssh_to_ppk(const char * in, const char * out, const char * passphrase);   // tests/keyppk.c

namespace {

std::vector<std::string> split(const std::string & s, char sep)
{
  std::vector<std::string> out; std::string cur;
  for (char c : s) { if (c == sep) { out.push_back(cur); cur.clear(); } else cur += c; }
  out.push_back(cur);
  return out;
}

std::string arg(const std::vector<std::string> & a, size_t i, const std::string & def = std::string())
{ return (i < a.size()) ? a[i] : def; }

} // namespace

static int g_longestLook = 0;
static void lookAfterQueue()
{
  const auto t0 = std::chrono::steady_clock::now();
  engine::queueItems();
  g_longestLook = std::max(g_longestLook, (int)std::chrono::duration_cast<std::chrono::milliseconds>(std::chrono::steady_clock::now() - t0).count());
}

// lsync|<left>|<right>|right|left|both[|delete][|dry][|mirror][|size][|checksum][|change=<shell command between comparing and doing it>][|stop=<step>]
static bool localSync(const std::vector<std::string> & a, std::string & err)
{
  engine::SyncOptions o; o.localBoth = true; const std::string dir = arg(a, 3, "right"); o.direction = dir == "left" ? 1 : dir == "both" ? 2 : 0;
  bool dry = false; std::string change; int stopAt = -1, steps = 0;
  for (size_t i = 4; i < a.size(); ++i)
  {
    if (a[i] == "delete") o.del = true;
    if (a[i] == "dry") dry = true;
    if (a[i] == "mirror") o.mode = 1;
    if (a[i] == "size") o.bySize = true;
    if (a[i] == "checksum") { o.byChecksum = true; o.byTime = false; }
    if (a[i].compare(0, 7, "change=") == 0) change = a[i].substr(7);
    if (a[i].compare(0, 5, "stop=") == 0) stopAt = std::atoi(a[i].c_str() + 5);
  }
  const auto items = engine::synchronizeCompare(arg(a, 1), arg(a, 2), o, nullptr, &err);
  bool ok = err.empty(); int n = 0;
  for (const auto & it : items) if (it.checked) { ++n; std::printf("  %s: %s%s\n", it.action.c_str(), it.name.c_str(), it.isDir ? "/" : ""); }
  std::printf("LSYNC %d change(s)\n", n);
  for (const std::string & l : engine::synchronizeLeftOut()) std::printf("  left out: %s\n", l.c_str());
  std::fflush(stdout);
  if (!change.empty() && std::system(change.c_str()) != 0) std::printf("  (the command failed)\n");
  if (ok && !dry)
  {
    engine::SyncStatistics st;
    if (stopAt >= 0) engine::setProgressSink([&](const engine::TransferProgress &) { return steps++ >= stopAt; });
    ok = engine::synchronizeApply(&err, &st);
    engine::setProgressSink(nullptr);
    std::printf("DONE right=%lld left=%lld deleted right=%lld left=%lld\n", (long long)st.uploaded, (long long)st.downloaded, (long long)st.deletedRemote, (long long)st.deletedLocal);
  }
  engine::synchronizeRelease();
  return ok;
}

static const char * const stateNames[] = { "waiting", "connecting", "active", "suspended", "question", "done", "failed", "cancelled", "skipped" };

int main(int argc, char ** argv)
{
  // English, whatever this computer says; FREESCP_LANG=ES: the engine's and the bridge's messages in that language
  if (const char * language = std::getenv("FREESCP_LANG"); language != nullptr && *language != 0)
  {
    translate::setup(language);
    engine::setTranslator([](const std::string & english) { return translate::text(QString::fromStdString(english)).toStdString(); });
  }
  std::map<std::string, std::string> opt;
  std::vector<std::string> commands;
  bool inCommands = false;
  for (int i = 1; i < argc; ++i)
  {
    std::string a = argv[i];
    if (!inCommands && a == "--") { inCommands = true; continue; }
    if (inCommands) { commands.push_back(a); continue; }
    size_t eq = a.find('=');
    if (eq == std::string::npos) { std::fprintf(stderr, "bad option: %s\n", a.c_str()); return 3; }
    opt[a.substr(0, eq)] = a.substr(eq + 1);
  }

  engine::ConnectOptions o;
  o.host = opt.count("host") ? opt["host"] : "127.0.0.1";
  o.user = opt["user"]; o.password = opt["pass"]; o.keyFile = opt["key"];
  const std::string proto = opt.count("proto") ? opt["proto"] : "sftp";
  o.protocol = proto == "scp" ? engine::Protocol::Scp : proto == "ftp" ? engine::Protocol::Ftp
             : proto == "dav" ? engine::Protocol::WebDav : proto == "s3" ? engine::Protocol::S3 : proto == "rclone" ? engine::Protocol::Rclone : engine::Protocol::Sftp;
  o.port = opt.count("port") ? std::atoi(opt["port"].c_str()) : 22;
  if (opt.count("tls")) { o.tls = (opt["tls"] != "0"); o.ftpExplicitTls = (opt["tls"] != "implicit"); }
  if (opt.count("passive")) o.ftpPassive = (opt["passive"] != "0");
  if (opt.count("crlf")) o.serverCrLf = (opt["crlf"] != "0");
  if (opt.count("utf8")) o.utf8Names = (opt["utf8"] == "on") ? 1 : (opt["utf8"] == "off") ? 2 : 0;
  if (opt.count("timeout")) o.timeout = std::atoi(opt["timeout"].c_str());   // server response timeout, s
  if (opt.count("reopen") || opt.count("stall"))   // Preferences > Endurance: "keep reconnecting for", "if it stalls"
  {
    engine::Endurance e;
    if (opt.count("reopen")) e.reopenTimeout = std::atoi(opt["reopen"].c_str());
    if (opt.count("stall")) e.reopenAutoStall = std::atoi(opt["stall"].c_str());
    engine::setEndurance(e);
  }
  if (opt.count("externalip") || opt.count("localports") || opt.count("knock"))
  {
    engine::NetworkOptions n; n.externalIp = opt["externalip"]; n.knockFtp = opt["knock"] != "0";
    if (opt.count("localports")) { auto p = split(opt["localports"], '-'); n.portMin = std::atoi(arg(p, 0).c_str()); n.portMax = std::atoi(arg(p, 1).c_str()); }
    engine::setNetworkOptions(n);
  }
  if (opt.count("ping"))                                                // ping=<type>:<interval> (SSH and FTP alike)
  {
    auto p = split(opt["ping"], ':');
    o.pingType = o.ftpPingType = std::atoi(arg(p, 0).c_str());
    o.pingInterval = o.ftpPingInterval = std::atoi(arg(p, 1, "30").c_str());
  }
  for (const auto & kv : opt)
    if (kv.first.compare(0, 2, "x.") == 0 && !engine::setSiteOption(o, kv.first.substr(2), kv.second)) { std::fprintf(stderr, "no site option %s\n", kv.first.c_str()); return 3; }
  if (opt.count("encryptkey")) { o.encryptFiles = true; o.encryptKey = opt["encryptkey"]; }
  o.certPass = opt["certpass"];                                         // certpass=<passphrase of x.tlsCert>
  o.s3Token = opt["s3token"];                                           // s3token=<session token>
  if (opt.count("forward")) o.agentForward = (opt["forward"] != "0");  // forward=1: agent forwarding
  if (opt.count("log") || opt.count("logxml"))       // log=<file> loglevel=-1..2 logsensitive=1 logappend=0 logmax=<bytes> logkeep=<n> logxml=<file>
  {
    engine::LogSettings l;
    l.enabled = opt.count("log") != 0; l.file = opt["log"]; l.level = std::atoi(opt["loglevel"].c_str()); l.sensitive = opt["logsensitive"] == "1";
    l.append = opt["logappend"] != "0"; l.maxSize = std::atoll(opt["logmax"].c_str()); l.maxCount = std::atoi(opt["logkeep"].c_str());
    l.xml = opt.count("logxml") != 0; l.xmlFile = opt["logxml"];
    engine::setLoggingFailedCallback([](const std::string & why) { std::printf("LOGFAILED %s\n", why.c_str()); });
    engine::setLogging(l);
  }
  if (opt.count("agent")) o.useAgent = (opt["agent"] != "0");          // agent=0: do not use the ssh-agent
  if (opt.count("agentsock")) engine::setAgentSocket(opt["agentsock"]);   // instead of $SSH_AUTH_SOCK
  if (opt.count("tunnel"))
  {
    auto t = split(opt["tunnel"], ':');
    o.tunnel = true; o.tunnelHost = arg(t, 0); o.tunnelPort = std::atoi(arg(t, 1, "22").c_str());
    o.tunnelUser = arg(t, 2); o.tunnelPassword = arg(t, 3);
  }
  o.tunnelKeyFile = opt["tunnelkey"];
  if (opt.count("proxy"))
  {
    auto p = split(opt["proxy"], ':');
    o.proxyMethod = arg(p, 0).compare(0, 3, "ftp") == 0 ? engine::kFtpProxy + std::atoi(arg(p, 0).c_str() + 3) : arg(p, 0) == "socks4" ? 1 : arg(p, 0) == "socks5" ? 2 : arg(p, 0) == "telnet" ? 4 : arg(p, 0) == "local" ? 5 : 3;
    o.proxyHost = arg(p, 1); o.proxyPort = std::atoi(arg(p, 2, "0").c_str());
    o.proxyUser = arg(p, 3); o.proxyPassword = arg(p, 4);
  }

  std::deque<std::string> answers;
  if (opt.count("answers"))
  {
    for (const std::string & a : split(opt["answers"], '|')) answers.push_back(a);
    engine::setPromptCallback([&answers](const engine::PromptRequest & rq, std::vector<std::string> & out) -> bool {
      std::printf("PROMPT kind=%d%s tunnel=%d fields=%zu name='%s' instructions='%s'\n",
                  rq.kind, rq.newPassword ? " newpassword" : "", rq.forTunnel ? 1 : 0, rq.prompts.size(), rq.name.c_str(), rq.instructions.c_str());
      for (size_t i = 0; i < rq.prompts.size(); ++i)
      {
        std::printf("  field[%zu] echo=%d label='%s'\n", i, rq.echo[i] ? 1 : 0, rq.prompts[i].c_str());
        if (answers.empty()) { std::printf("  (no answer left -> cancel)\n"); return false; }
        out[i] = answers.front(); answers.pop_front();
      }
      return true;
    });
  }
  // WINSCP_QUERY_ANSWER=<label>: the button to press (default: as the app's dialog - the first one,
  // "Accept" / "Yes"; Cancel for a changed key)
  // noquery=1: no one to ask (as a headless run): an unknown server is refused
  if (opt["noquery"] != "1") engine::setQueryCallback([](const engine::ServerQuery & q) -> int {
    int chosen = ((q.changed || q.careful) && q.cancelIndex >= 0) ? q.cancelIndex : (q.buttons.empty() ? -1 : 0);
    if (const char * want = std::getenv("WINSCP_QUERY_ANSWER"))
    {
      chosen = q.cancelIndex;
      for (size_t i = 0; i < q.buttons.size(); i++) if (strcasecmp(q.buttons[i].c_str(), want) == 0 || q.buttons[i] == T(want).toStdString()) chosen = (int)i;
    }
    std::string bl; for (const std::string & b : q.buttons) bl += (bl.empty() ? "" : "|") + b;
    if (q.careful) std::printf("COMMANDS %s\n", q.message.c_str());
    std::printf("CONFIRM %s%.60s... [%s] -> %s\n", q.changed ? "CHANGED " : "", q.mainInstruction.c_str(), bl.c_str(),
                chosen >= 0 ? q.buttons[chosen].c_str() : "(none)");
    return chosen;
  });

  // offline=1: only commands that need no session (password protection)
  if (opt.count("offline"))
  {
    int bad = 0;
    for (const std::string & c : commands)
    {
      std::vector<std::string> a = split(c, '|');
      bool ok = true;
      if (a[0] == "lsync") { std::string err; ok = localSync(a, err); if (!ok) std::printf("ERROR %s\n", err.c_str()); }
      else if (a[0] == "protect") std::printf("PROTECTED %s\n", engine::protectSecret(arg(a, 1), arg(a, 2)).c_str());        // protect|plain|master
      else if (a[0] == "unprotect")                                                                                     // unprotect|hex|master
      { std::string plain; ok = engine::unprotectSecret(arg(a, 1), arg(a, 2), plain); std::printf("UNPROTECTED ok=%d plain=%s\n", ok ? 1 : 0, plain.c_str()); }
      else if (a[0] == "verifier") std::printf("VERIFIER %s\n", engine::masterVerifier(arg(a, 1)).c_str());             // verifier|master
      else if (a[0] == "verify") { ok = engine::masterVerify(arg(a, 1), arg(a, 2)); std::printf("VERIFY ok=%d\n", ok ? 1 : 0); }   // verify|master|verifier
      else if (a[0] == "toppk")   // toppk|openssh-key|out.ppk|passphrase : make a .ppk fixture (as puttygen would)
      { int rc = freescp_test_openssh_to_ppk(arg(a, 1).c_str(), arg(a, 2).c_str(), arg(a, 3).c_str()); ok = (rc == 0); std::printf("TOPPK rc=%d\n", rc); }
      else if (a[0] == "publine")   // publine|key|passphrase : the line for authorized_keys
      { const engine::PublicKeyLine k = engine::publicKeyLine(arg(a, 1), arg(a, 2)); ok = !k.line.empty();
        std::printf("PUBLINE %s\nneedpass=%d cert=%d error=%s\n", k.line.c_str(), k.needsPassphrase ? 1 : 0, k.certificate ? 1 : 0, k.error.c_str()); }
      else if (a[0] == "termkey")   // termkey|key|passphrase : the key file Open Terminal hands to ssh
      {
        engine::TerminalKey k = engine::terminalKeyFile(arg(a, 1), arg(a, 2));
        ok = k.error.empty();
        std::printf("TERMKEY path=%s temporary=%d wrongpass=%d error=%s\n", k.path.c_str(), k.temporary ? 1 : 0, k.wrongPassphrase ? 1 : 0, k.error.c_str());
      }
      else { std::fprintf(stderr, "unknown offline command: %s\n", a[0].c_str()); return 3; }
      std::printf("%s %s\n", ok ? "OK  " : "FAIL", a[0].c_str());
      if (!ok) bad = 1;
    }
    return bad ? 2 : 0;
  }

  engine::ConnectResult r = engine::connect(o);
  if (!r.ok) { std::printf("CONNECT FAILED: %s\n", r.error.c_str()); engine::shutdown(3000); return 1; }
  std::printf("CONNECTED cwd=%s\n", r.currentDir.c_str());
  if (!r.newPassword.empty()) std::printf("NEWPASSWORD <%s>\n", r.newPassword.c_str());       // (test data only)

  int failed = 0;
  for (const std::string & c : commands)
  {
    std::vector<std::string> a = split(c, '|');
    const std::string & cmd = a[0];
    std::string err; bool ok = true;
    if (cmd == "ls" || cmd == "lsc")   // lsc: going to that directory in a panel (the site's directory cache may answer)
    {
      auto list = engine::listRemoteDir(arg(a, 1), &err, cmd == "lsc");
      ok = err.empty();
      std::printf("LS %s : %zu entries\n", engine::remoteCurrentDir().c_str(), list.size());
      for (const auto & e : list)
        std::printf("  %c %12lld %s  [%s] mtime=%lld%s\n", e.isDir ? 'd' : '-', (long long)e.size, e.name.c_str(),
                    e.modified.c_str(), (long long)e.mtimeSecs, (e.mtimeHasSeconds ? std::string() : std::string(" (minutes)")).append(e.encrypted ? " encrypted" : e.undecryptable ? " undecryptable" : "").c_str());
    }
    else if (cmd == "put") ok = engine::uploadToRemote(arg(a, 1), arg(a, 2), &err);
    else if (cmd == "putplain") ok = engine::uploadToRemote(arg(a, 1), arg(a, 2), &err, true);
    else if (cmd == "getplain")
    {
      std::string path = arg(a, 1); size_t slash = path.rfind('/');
      engine::listRemoteDir(slash == 0 ? "/" : path.substr(0, slash));
      ok = engine::downloadFromRemote(path, arg(a, 2), &err, true);
    }
    else if (cmd == "cancelafter")   // cancelafter|<bytes> : the next transfers are cancelled once that much went through (0 = off)
    {
      const long long limit = std::atoll(arg(a, 1, "0").c_str());
      if (limit <= 0) engine::setProgressSink(nullptr);
      else engine::setProgressSink([limit](const engine::TransferProgress & tp) { return tp.transferred >= limit; });
    }
    else if (cmd == "get")
    {
      // downloadFromRemote looks the file up in the current listing, like the panel does.
      std::string path = arg(a, 1); size_t slash = path.rfind('/');
      const auto listed = engine::listRemoteDir(slash == 0 ? "/" : path.substr(0, slash), &err);
      if (!err.empty()) { std::printf("  (the listing: %s)\n", err.c_str()); err.clear(); } else if (std::getenv("BRIDGE_LISTED")) std::printf("  (%zu listed)\n", listed.size());
      ok = engine::downloadFromRemote(path, arg(a, 2), &err);
    }
    else if (cmd == "set")   // set|key=value|key=value... : transfer settings (unset keys keep their value)
    {
      engine::TransferSettings x = engine::transferSettings();
      for (size_t i = 1; i < a.size(); ++i)
      {
        size_t eq = a[i].find('=');
        std::string k = a[i].substr(0, eq), v = (eq == std::string::npos) ? std::string() : a[i].substr(eq + 1);
        if (k == "mode") x.mode = (v == "text") ? 1 : (v == "auto") ? 2 : 0;
        else if (k == "textmask") x.textMask = v;
        else if (k == "time") x.preserveTime = (v != "0");
        else if (k == "rights") { x.setRights = !v.empty(); x.rightsOctal = v; }
        else if (k == "case") x.fileNameCase = (v == "upper") ? 1 : (v == "lower") ? 2 : (v == "lower83") ? 3 : 0;
        else if (k == "addx") x.addXToDirs = (v != "0");
        else if (k == "timedirs") x.preserveTimeDirs = (v != "0");
        else if (k == "ignoreperm") x.ignorePermErrors = (v != "0");
        else if (k == "readonly") x.preserveReadOnly = (v != "0");
        else if (k == "size") x.calculateSize = (v != "0");
        else if (k == "bom") x.removeBomEof = (v != "0");
        else if (k == "emptydirs") x.excludeEmptyDirs = (v == "exclude");
        else if (k == "resume") x.resume = (v == "on") ? 0 : (v == "off") ? 2 : 1;
        else if (k == "threshold") x.resumeThresholdKB = std::atoll(v.c_str());
        else if (k == "speed") x.speedLimitKB = std::atoi(v.c_str());
        else if (k == "mask") { for (char & c : v) if (c == '^') c = '|'; x.fileMask = v; }   // '^' stands for '|' (the argument separator)
        else if (k == "newer") x.newerOnly = (v != "0");
        else if (k == "hidden") x.excludeHidden = (v == "exclude");
        else if (k == "encrypt") x.encryptNewFiles = (v != "0");
        else { ok = false; err = "unknown setting " + k; }
      }
      engine::setTransferSettings(x);
    }
    else if (cmd == "checkmask") ok = engine::validateFileMask(arg(a, 1), &err);
    else if (cmd == "find" || cmd == "lfind")   // find|<dir>|<mask>[|<stop after N>]
    {
      int n = 0, dirs = 0; const int limit = std::atoi(arg(a, 3, "0").c_str());
      std::string mask = arg(a, 2, "*"); for (char & c : mask) if (c == '^') c = '|';
      auto onFound = [&](const engine::FoundFile & f) -> bool {
        std::printf("  FOUND %c %10lld %s   (dir=%s name=%s) [%s]\n", f.isDir ? 'd' : '-', (long long)f.size, f.path.c_str(), f.dir.c_str(), f.name.c_str(), f.modified.c_str());
        return (++n >= limit) && (limit > 0);
      };
      auto onDir = [&](const std::string &) -> bool { ++dirs; return false; };
      ok = (cmd == "find") ? engine::remoteFind(arg(a, 1), mask, onFound, onDir, &err)
                           : engine::localFind(arg(a, 1), mask, onFound, onDir, &err);
      std::printf("FIND matches=%d directories-searched=%d\n", n, dirs);
      if (ok && !err.empty()) { std::printf("  (warning: %s)\n", err.c_str()); err.clear(); }
    }
    else if (cmd == "du" || cmd == "ldu")   // du|<name in current dir>   ldu|<local path>
    {
      engine::SizeResult r;
      if (cmd == "du") { engine::listRemoteDir(std::string()); ok = engine::remoteCalculateSize(arg(a, 1), r, nullptr, &err); }
      else ok = engine::localCalculateSize(arg(a, 1), r, nullptr, &err);
      std::printf("DU bytes=%lld files=%d dirs=%d\n", (long long)r.bytes, r.files, r.dirs);
    }
    else if (cmd == "sync")   // sync|<local dir>|<remote dir>|up|down|both[|delete][|dry]
    {
      const std::string dir = arg(a, 3, "up");
      const int mode = (dir == "down") ? 1 : (dir == "both") ? 2 : 0;
      bool del = false, dry = false;
      for (size_t i = 4; i < a.size(); ++i) { if (a[i] == "delete") del = true; if (a[i] == "dry") dry = true; }
      auto items = engine::synchronizeCollect(arg(a, 1), arg(a, 2), mode, del, &err);
      ok = err.empty();
      std::printf("SYNC %zu change(s)\n", items.size());
      for (const auto & it : items) std::printf("  %s %s%s\n", it.action.c_str(), it.name.c_str(), it.isDir ? "/" : "");
      if (ok && !dry && !items.empty()) ok = engine::synchronizeApply(&err);
      engine::synchronizeRelease();
    }
    else if (cmd == "fds")   // number of open file descriptors of this process (leak checks)
    {
      int n = 0;
      for (int fd = 0; fd < 4096; ++fd) if (::fcntl(fd, F_GETFD) != -1) ++n;
      std::printf("FDS %d\n", n);
    }
    else if (cmd == "lost") std::printf("LOST %d connected=%d\n", engine::sessionLost() ? 1 : 0, engine::remoteConnected() ? 1 : 0);
    else if (cmd == "drop") engine::debugDropConnection();
    else if (cmd == "reconnect")
    {
      engine::ConnectResult rr = engine::reconnect();
      ok = rr.ok; err = rr.error;
      std::printf("RECONNECT ok=%d cwd=%s sessions=%d active=%d\n", rr.ok ? 1 : 0, rr.currentDir.c_str(), engine::sessionCount(), engine::activeSession());
    }
    else if (cmd == "touchhost") { std::FILE * f = std::fopen(arg(a, 1).c_str(), "w"); ok = (f != nullptr); if (f) { std::fputs("x", f); std::fclose(f); } }   // a file somebody else makes meanwhile
    else if (cmd == "sleep") std::this_thread::sleep_for(std::chrono::seconds(std::atoi(arg(a, 1, "1").c_str())));
    else if (cmd == "mkdir") ok = engine::remoteMakeDir(arg(a, 1), &err);
    else if (cmd == "rename") { engine::listRemoteDir(std::string()); ok = engine::remoteRename(arg(a, 1), arg(a, 2), &err); }   // rename|old|new
    else if (cmd == "rm") { engine::listRemoteDir(std::string()); ok = engine::remoteDelete(arg(a, 1), &err); }
    else if (cmd == "rmalt") { engine::listRemoteDir(std::string()); std::printf("RECYCLES %d/%d\n", engine::deleteRecycles(), engine::deleteRecycles(true)); ok = engine::remoteDelete(arg(a, 1), &err, true); }
    else if (cmd == "lsl")   // lsl[|dir] : long listing (rights, owner, group, link target) of the directory
    {
      auto list = engine::listRemoteDir(arg(a, 1), &err);
      ok = err.empty();
      for (const auto & e : list)
        if (!e.isParent)
          std::printf("  L %c %s %s:%s %s%s%s\n", e.isLink ? 'l' : e.isDir ? 'd' : '-', e.rights.c_str(), e.ownerName.c_str(), e.groupName.c_str(),
                      e.name.c_str(), e.isLink ? " -> " : "", e.linkTarget.c_str());
    }
    else if (cmd == "owninfo")   // owninfo|<name>[|<name>...] : owner / group as the Properties dialog shows them
    {
      engine::listRemoteDir(std::string());
      const engine::OwnershipInfo o = engine::remoteOwnership(std::vector<std::string>(a.begin() + 1, a.end()));
      auto join = [](const std::vector<std::string> & v) { std::string r; for (const std::string & x : v) r += (r.empty() ? "" : "|") + x; return r; };
      std::printf("OWNINFO byid=%d owner=<%s> group=<%s> owners=<%s> groups=<%s>\n", o.byId ? 1 : 0, o.owner.c_str(), o.group.c_str(),
                  join(o.owners).c_str(), join(o.groups).c_str());
    }
    else if (cmd == "props")   // props|<name>|rights=644|owner=x|group=y|recursive|addx  (entry of the current directory)
    {
      engine::listRemoteDir(std::string());
      engine::RemoteProps p;
      for (size_t i = 2; i < a.size(); ++i)
      {
        size_t eq = a[i].find('=');
        std::string k = a[i].substr(0, eq), v = (eq == std::string::npos) ? std::string() : a[i].substr(eq + 1);
        if (k == "rights") { p.setRights = true; p.octal = v; }
        else if (k == "owner") { p.setOwner = true; p.owner = v; }
        else if (k == "group") { p.setGroup = true; p.group = v; }
        else if (k == "aclset") { p.setAcl = true; p.aclSet = (int)std::strtol(v.c_str(), nullptr, 8); }
        else if (k == "aclunset") { p.setAcl = true; p.aclUnset = (int)std::strtol(v.c_str(), nullptr, 8); }
        else if (k == "recursive") p.recursive = true;
        else if (k == "addx") p.addXToDirs = true;
      }
      ok = engine::remoteSetProperties(arg(a, 1), p, &err);
    }
    else if (cmd == "acl")     // acl|<name>[|<name>...] : the permissions of S3 files
    {
      engine::listRemoteDir(std::string());
      std::vector<engine::FileAcl> acls;
      const engine::ManyResult r = engine::remoteAclMany(std::vector<std::string>(a.begin() + 1, a.end()), acls, [](const std::string &, int) { return true; });
      for (const auto & x : acls) std::printf("ACL %s known=%d %04o %s\n", x.name.c_str(), x.known ? 1 : 0, (unsigned)x.bits, x.text.c_str());
      ok = r.failed.empty(); err = r.error;
    }
    else if (cmd == "ln" || cmd == "hardln")   // ln|<name>|<target>
      ok = engine::remoteCreateLink(arg(a, 1), arg(a, 2), cmd == "ln", &err);
    else if (cmd == "dup" || cmd == "mv")      // dup|<name>|<target dir>[|<new name>]   (entry of the current directory)
    {
      engine::listRemoteDir(std::string());
      ok = (cmd == "dup") ? engine::remoteDuplicate(arg(a, 1), arg(a, 2), arg(a, 3), &err)
                          : engine::remoteMoveTo(arg(a, 1), arg(a, 2), arg(a, 3), &err);
    }
    // --- the transfer queue ---   qput|<local path>|<remote dir>[|move]   qget|<name in current dir>|<local dir>[|move]
    else if (cmd == "qput" || cmd == "qget")
    {
      const std::vector<int> ids = engine::queueAdd(cmd == "qput", { arg(a, 1) }, arg(a, 2), arg(a, 3) == "move", &err);
      ok = !ids.empty(); std::printf("QUEUED %d\n", ok ? ids[0] : 0);
    }
    else if (cmd == "qsuspend") ok = engine::queueSuspend(std::atoi(arg(a, 1).c_str()));
    else if (cmd == "qresume") ok = engine::queueResume(std::atoi(arg(a, 1).c_str()));
    else if (cmd == "qcancel") ok = engine::queueCancel(std::atoi(arg(a, 1).c_str()));
    else if (cmd == "qspeed")     // qspeed|<id>[|<KB/s>] : the speed limit of an item; without a number only shown
    { const int id = std::atoi(arg(a, 1).c_str()); int limit = -1; if (a.size() > 2) ok = engine::queueSetSpeed(id, std::atoi(arg(a, 2).c_str()));
      const bool known = engine::queueSpeed(id, limit); ok = ok && known; std::printf("QSPEED %d %d\n", id, limit); }
    else if (cmd == "con")        // con|<cancel after ms, 0 = never>|<command> : the console
    {
      const auto from = std::chrono::steady_clock::now(); const int limit = std::atoi(arg(a, 1).c_str());
      auto ms = [&] { return (int)std::chrono::duration_cast<std::chrono::milliseconds>(std::chrono::steady_clock::now() - from).count(); };
      std::string command = arg(a, 2); for (size_t i = 3; i < a.size(); ++i) command += "|" + a[i];
      if (!engine::consoleReady()) { ok = engine::openShellSession(&err); std::printf("SHELL %d\n", ok ? 1 : 0); }
      long lines = 0;
      const engine::ConsoleResult r = engine::consoleCommand(command, [&](const std::string & line, bool error) { if (++lines <= 200) std::printf("%s %s\n", error ? "ERR" : "OUT", line.c_str()); },
                                                             [&] { return limit > 0 && ms() >= limit; });
      std::printf("CON ok=%d cancelled=%d lost=%d dir=%s lines=%ld ms=%d\n", r.ok ? 1 : 0, r.cancelled ? 1 : 0, r.lost ? 1 : 0, r.directory.c_str(), lines, ms());
      ok = r.ok; err = r.error;
    }
    else if (cmd == "listening")  // listening|<port> : somebody has that port of 127.0.0.1 (not by connecting: that would wait for this very thread)
    {
      const int s = ::socket(AF_INET, SOCK_STREAM, 0); sockaddr_in at{}; at.sin_family = AF_INET; at.sin_port = htons((unsigned short)std::atoi(arg(a, 1).c_str())); at.sin_addr.s_addr = htonl(INADDR_LOOPBACK);
      ok = ::bind(s, reinterpret_cast<sockaddr *>(&at), sizeof(at)) != 0; ::close(s); std::printf("LISTENING %d\n", ok ? 1 : 0);
    }
    else if (cmd == "certcheck") { bool enc = false; ok = engine::checkClientCertificate(arg(a, 1), &enc, &err); std::printf("CERT encrypted=%d\n", enc ? 1 : 0); }
    else if (cmd == "qexec") ok = engine::queueExecute(std::atoi(arg(a, 1).c_str()));
    else if (cmd == "qconflicts") // qconflicts|<name>,<name>...|<local directory> : which of these downloads would meet an unfinished item of the queue
    { std::vector<std::string> names; std::stringstream ss(arg(a, 1)); std::string x; while (std::getline(ss, x, ',')) names.push_back(x);
      std::printf("CONFLICTS"); for (size_t i : engine::queueConflicts(false, names, arg(a, 2))) std::printf(" %s", names[i].c_str()); std::printf("\n"); }
    else if (cmd == "qdelete")    // qdelete|<name>,<name>... : of the current directory
    { std::vector<std::string> names; std::stringstream ss(arg(a, 1)); std::string x; while (std::getline(ss, x, ',')) names.push_back(x); const int id = engine::queueDelete(names, false, &err); ok = id != 0; std::printf("QID %d\n", id); }
    else if (cmd == "qmove") ok = engine::queueMove(std::atoi(arg(a, 1).c_str()), arg(a, 2) == "up");
    else if (cmd == "qremove") engine::queueRemove(std::atoi(arg(a, 1).c_str()));
    else if (cmd == "qlimit") engine::setQueueLimit(std::atoi(arg(a, 1).c_str()));
    else if (cmd == "qenabled") engine::setQueueEnabled(arg(a, 1) != "0");
    else if (cmd == "qsleep")     // qsleep|<ms> : time passes, the queue is looked after
    { for (int ms = std::atoi(arg(a, 1).c_str()); ms > 0; ms -= 50) { lookAfterQueue(); std::this_thread::sleep_for(std::chrono::milliseconds(50)); } }
    else if (cmd == "quntil")     // quntil|<id>|<state>[|<s>] : until that item is so far (at most <s>, default 30)
    {
      for (int ms = std::atoi(arg(a, 3, "30").c_str()) * 1000; ms > 0; ms -= 20)
      {
        lookAfterQueue(); bool there = false;
        for (const engine::QueueItem & i : engine::queueItems()) there = there || (i.id == std::atoi(arg(a, 1).c_str()) && arg(a, 2) == stateNames[i.state]);
        if (there) break;
        std::this_thread::sleep_for(std::chrono::milliseconds(20));
      }
    }
    else if (cmd == "qwait")      // until everything has ended (at most <s>, default 60)
    { int ms = std::atoi(arg(a, 1, "60").c_str()) * 1000; do { lookAfterQueue(); if (!engine::queueBusy()) break; std::this_thread::sleep_for(std::chrono::milliseconds(50)); } while ((ms -= 50) > 0); ok = !engine::queueBusy(); if (!ok) err = "the queue did not finish"; }
    else if (cmd == "qanswer")      // qanswer|<label>[|<s>] : answers every question of the queue so, until all has ended; says how many there were
    {
      int asked = 0;
      for (int ms = std::atoi(arg(a, 2, "30").c_str()) * 1000; ms > 0 && engine::queueBusy(); ms -= 50)
      {
        lookAfterQueue();
        for (const engine::QueueItem & i : engine::queueItems())
        {
          engine::TransferQuestion q; engine::TransferAnswer answer;
          if (i.state != engine::QueueItem::Question || !engine::queueQuestion(i.id, q)) continue;
          for (const auto & b : q.buttons) if (b.label == arg(a, 1) || b.label == T(arg(a, 1).c_str()).toStdString()) answer.answer = b.answer;
          ++asked; engine::queueAnswer(i.id, answer);
        }
        std::this_thread::sleep_for(std::chrono::milliseconds(50));
      }
      ok = !engine::queueBusy(); std::printf("ASKED %d\n", asked);
    }
    else if (cmd == "qlongest") std::printf("LONGEST %d ms\n", g_longestLook);   // one look at the queue: what the interface would stand still
    else if (cmd == "close") engine::closeSession(engine::activeSession());
    else if (cmd == "qlist")
    {
      for (const engine::QueueItem & i : engine::queueItems())
        std::printf("Q %d %s %s %d%% %s -> %s %s\n", i.id, stateNames[i.state], i.remove ? "delete" : i.upload ? "up" : "down", i.percent, i.source.c_str(), i.target.c_str(), i.error.c_str());
    }
    else if (cmd == "cc")      // cc|<command>[|names=a,b][|answers=x,y][|dirs][|recursive][|stop=ms] : a remote custom command
    {
      std::vector<std::string> names, answers, out; engine::CommandScope sc; std::string done; int stopAfter = 0; bool stopped = false;
      auto split = [](const std::string & s) { std::vector<std::string> r; std::stringstream ss(s); std::string x; while (std::getline(ss, x, ',')) r.push_back(x); return r; };
      for (size_t i = 2; i < a.size(); ++i)
      {
        if (a[i].rfind("names=", 0) == 0) names = split(a[i].substr(6));
        else if (a[i].rfind("answers=", 0) == 0) answers = split(a[i].substr(8));
        else if (a[i] == "dirs") sc.directories = true;
        else if (a[i] == "recursive") sc.recursive = true;
        else if (a[i].rfind("stop=", 0) == 0) stopAfter = std::atoi(a[i].c_str() + 5);       // as Cancel after so many ms
      }
      engine::listRemoteDir(std::string());
      std::printf("SHELL now=%d possible=%d\n", engine::shellAvailable() ? 1 : 0, engine::shellPossible() ? 1 : 0);
      ok = engine::openShellSession(&err) &&
           engine::answerCommand(arg(a, 1), false, answers, "", [](const engine::LocalCommandLine &, std::string &) { return false; }, done, &err);
      const auto began = std::chrono::steady_clock::now();
      auto ms = [&] { return (int)std::chrono::duration_cast<std::chrono::milliseconds>(std::chrono::steady_clock::now() - began).count(); };
      ok = ok && engine::runRemoteCommand(done, names, sc, out, &err, [&] { return stopAfter > 0 && ms() >= stopAfter; }, &stopped);
      if (stopAfter > 0) std::printf("STOPPED %d late=%d lost=%d\n", stopped ? 1 : 0, ms() - stopAfter, engine::sessionLost() ? 1 : 0);
      for (const std::string & l : out) std::printf("OUT %s\n", l.c_str());
    }
    else if (cmd == "installkey")   // installkey|<key file>[|<passphrase>]
    {
      const engine::PublicKeyLine k = engine::publicKeyLine(arg(a, 1), arg(a, 2));
      std::string message;
      ok = !k.line.empty() && engine::installPublicKey(k.line, &message, &err);
      if (k.line.empty()) err = k.error;
      std::printf("SERVER %s openssh=%d\nINSTALLED %s\n", engine::sshImplementation().c_str(), engine::sshIsOpenSsh() ? 1 : 0, message.c_str());
    }
    else if (cmd == "passwd")       // Change Password; answers= has the current one, the new one, and the new one again
    { std::string now; ok = engine::changePassword(now, &err); std::printf("PASSWD now=<%s>\n", now.c_str()); }
    else if (cmd == "caps")
    {
      using C = engine::Capability;
      std::printf("CAPS chmod=%d chown=%d chgrp=%d symlink=%d hardlink=%d copy=%d move=%d space=%d passwd=%d\n",
                  engine::remoteCapable(C::ChangeMode), engine::remoteCapable(C::ChangeOwner), engine::remoteCapable(C::ChangeGroup),
                  engine::remoteCapable(C::SymbolicLink), engine::remoteCapable(C::HardLink), engine::remoteCapable(C::RemoteCopy),
                  engine::remoteCapable(C::RemoteMove), engine::remoteCapable(C::SpaceAvailable), engine::remoteCapable(C::ChangePassword));
    }
    else if (cmd == "df")   // df[|path]
    {
      engine::SpaceInfo si;
      ok = engine::remoteSpaceAvailable(arg(a, 1, engine::remoteCurrentDir()), si, &err);
      std::printf("DF total=%lld unused=%lld user-total=%lld user-unused=%lld\n", (long long)si.total, (long long)si.unused,
                  (long long)si.totalForUser, (long long)si.unusedForUser);
    }
    else if (cmd == "info")
    {
      engine::SessionInformation in = engine::sessionInformation();
      std::printf("INFO protocol='%s' encrypted=%d login=%lld\n", in.protocol.c_str(), in.encrypted ? 1 : 0, (long long)in.loginSecs);
      for (const auto & r : in.session) std::printf("  S %s = %s\n", r.label.c_str(), r.value.c_str());
      for (const auto & r : in.capabilities) std::printf("  C %s = %s\n", r.label.c_str(), r.value.c_str());
      ok = !in.protocol.empty();
    }
    else if (cmd == "parallel")
    {
      std::printf("PARALLEL supported=%d\n", engine::parallelSupported() ? 1 : 0);
      if (engine::parallelSupported())
      {
        int h = engine::openParallelConnection(&err);
        ok = (h > 0);
        if (ok && a.size() >= 3) ok = engine::uploadVia(h, arg(a, 1), arg(a, 2), &err);
        engine::closeParallelConnections();
      }
    }
    else { std::fprintf(stderr, "unknown command: %s\n", cmd.c_str()); engine::shutdown(3000); return 3; }
    std::printf("%s %s%s%s\n", ok ? "OK  " : "FAIL", c.c_str(), err.empty() ? "" : " : ", err.c_str());
    if (!ok) failed = 1;
  }

  engine::shutdown(3000);
  return failed ? 2 : 0;
}
