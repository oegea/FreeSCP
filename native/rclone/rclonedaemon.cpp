//---------------------------------------------------------------------------
// rclonedaemon.cpp - see rclonedaemon.h.
//---------------------------------------------------------------------------
#include "rclonedaemon.h"

#include <algorithm>
#include <atomic>
#include <cctype>
#include <cerrno>
#include <chrono>
#include <csignal>
#include <cstdio>
#include <cstring>
#include <dirent.h>
#include <fcntl.h>
#include <poll.h>
#include <spawn.h>
#include <sys/socket.h>
#include <sys/stat.h>
#include <sys/un.h>
#include <sys/wait.h>
#include <thread>
#include <unistd.h>
#include <vector>

extern char ** environ;

namespace rclone {

namespace {

typedef std::chrono::steady_clock Clock;
int millisecondsSince(Clock::time_point t) { return int(std::chrono::duration_cast<std::chrono::milliseconds>(Clock::now() - t).count()); }

const int kSlice = 50;                    // ms between two ticks
void pause(int ms, const Tick & tick)
{
  while (ms > 0)
  {
    const int n = std::min(ms, kSlice);
    std::this_thread::sleep_for(std::chrono::milliseconds(n));
    ms -= n;
    if (tick) tick();
  }
}

std::mutex g_mutex;                       // the four below
std::string g_chosen, g_own;
std::shared_ptr<Daemon> g_daemon;
std::mutex g_starting;                    // one start at a time (it takes a moment, and `tick` runs meanwhile)

bool executable(const std::string & f)
{
  struct stat st;
  return !f.empty() && f[0] == '/' && stat(f.c_str(), &st) == 0 && S_ISREG(st.st_mode) && access(f.c_str(), X_OK) == 0;
}

struct Fd
{
  int fd = -1;
  explicit Fd(int f) : fd(f) {}
  ~Fd() { if (fd >= 0) close(fd); }
  Fd(const Fd &) = delete;
};

// A directory of ours: the socket, the log and links
void clean(const std::string & directory)
{
  if (DIR * d = opendir(directory.c_str()))
  {
    std::vector<std::string> names;
    while (const dirent * e = readdir(d)) names.push_back(e->d_name);
    closedir(d);
    for (const std::string & n : names) if (n != "." && n != "..") unlink((directory + "/" + n).c_str());
  }
  rmdir(directory.c_str());
}

// What an application that crashed left behind
void removeStale(const std::string & parent)
{
  DIR * d = opendir(parent.c_str());
  if (d == nullptr) return;
  std::vector<std::string> old;
  while (const dirent * e = readdir(d))
  {
    int pid = 0;
    if (std::sscanf(e->d_name, "fsrc-%d-", &pid) == 1 && pid > 0 && pid != getpid() && kill(pid, 0) != 0 && errno == ESRCH) old.push_back(parent + "/" + e->d_name);
  }
  closedir(d);
  for (const std::string & x : old)
  {
    struct stat st;
    if (lstat(x.c_str(), &st) != 0 || !S_ISDIR(st.st_mode) || st.st_uid != getuid()) continue;
    clean(x);
  }
}

} // namespace

void setProgram(const std::string & path) { std::lock_guard<std::mutex> l(g_mutex); g_chosen = path; }
void setOwnProgram(const std::string & path) { std::lock_guard<std::mutex> l(g_mutex); g_own = path; }

std::string program()
{
  std::string chosen, own;
  { std::lock_guard<std::mutex> l(g_mutex); chosen = g_chosen; own = g_own; }
  if (const char * test = std::getenv("FREESCP_RCLONE")) return executable(test) ? test : std::string();       // (the tests)
  if (executable(chosen)) return chosen;        // (it may be gone: then the one that comes with FreeSCP is better than none)
  if (executable(own)) return own;
  // (an application started from the Finder does not have the shell's PATH)
  std::string path = std::getenv("PATH") != nullptr ? std::getenv("PATH") : "";
  path += ":/opt/homebrew/bin:/usr/local/bin:/opt/local/bin:/usr/bin";
  if (const char * home = std::getenv("HOME")) path += std::string(":") + home + "/.local/bin:" + home + "/bin";
  for (size_t i = 0; i <= path.size();)
  {
    size_t k = path.find(':', i); if (k == std::string::npos) k = path.size();
    if (k > i && executable(path.substr(i, k - i) + "/rclone")) return path.substr(i, k - i) + "/rclone";
    i = k + 1;
  }
  return std::string();
}

std::shared_ptr<Daemon> Daemon::get(const Tick & tick)
{
  // Not simply lock(): `tick` keeps the windows of the thread alive that waits here for another one's start
  std::unique_lock<std::mutex> starting(g_starting, std::defer_lock);
  while (!starting.try_lock()) pause(20, tick);
  std::shared_ptr<Daemon> old;
  {
    std::lock_guard<std::mutex> l(g_mutex);
    if (g_daemon != nullptr && g_daemon->alive()) return g_daemon;
    old.swap(g_daemon);
  }
  old.reset();
  const std::string p = program();
  if (p.empty()) throw Error("rclone is not installed.");
  std::shared_ptr<Daemon> d(new Daemon());
  d->start(p, tick);
  std::lock_guard<std::mutex> l(g_mutex);
  g_daemon = d;
  return d;
}

void Daemon::shutdown()
{
  std::shared_ptr<Daemon> d;
  { std::lock_guard<std::mutex> l(g_mutex); d.swap(g_daemon); }
  if (d == nullptr) return;
  std::lock_guard<std::mutex> l(d->mutex_);
  if (d->pipe_ >= 0) { close(d->pipe_); d->pipe_ = -1; }        // (the shell ends it)
}

void Daemon::start(const std::string & program, const Tick & tick)
{
  // A Unix socket's path is short (104 characters on macOS)
  std::string parent = std::getenv("TMPDIR") != nullptr ? std::getenv("TMPDIR") : "/tmp";
  while (parent.size() > 1 && parent.back() == '/') parent.pop_back();
  if (parent.size() > 70 || parent.empty() || parent[0] != '/') parent = "/tmp";
  removeStale(parent);
  std::string dir = parent + "/fsrc-" + std::to_string(getpid()) + "-XXXXXX";
  if (mkdtemp(&dir[0]) == nullptr) throw Error("There is no place for rclone's connection: " + dir + ": " + std::strerror(errno));
  directory_ = dir;

  int pipes[2];
  if (::pipe(pipes) != 0) throw Error(std::string("rclone could not be started: ") + std::strerror(errno));
  fcntl(pipes[0], F_SETFD, FD_CLOEXEC); fcntl(pipes[1], F_SETFD, FD_CLOEXEC);

  // The shell stays between the two: when the pipe on its input ends, because this process closed it or is gone, it ends rclone.
  static const char script[] =
    "exec 3<&0 </dev/null; \"$@\" 3<&- & p=$!; "
    "{ cat <&3 >/dev/null; kill $p; sleep 5; kill -9 $p; } 2>/dev/null & w=$!; "
    "exec 3<&-; wait $p; s=$?; kill $w 2>/dev/null; exit $s";
  const std::string address = "unix://" + dir + "/s", logFile = dir + "/log";
  const char * const argv[] = { "sh", "-c", script, "sh", program.c_str(), "rcd", "--rc-no-auth", "--rc-addr", address.c_str(),
    "--ask-password=false", "--log-level", "ERROR", "--contimeout", "20s", "--rc-job-expire-duration", "1h", nullptr };
  // Its configuration may be chosen in the environment, but no option for transfers (transferConfig)
  std::vector<char *> env;
  for (char ** e = environ; *e != nullptr; ++e)
    if (std::strncmp(*e, "RCLONE_", 7) != 0 || std::strncmp(*e, "RCLONE_CONFIG", 13) == 0) env.push_back(*e);
  env.push_back(nullptr);

  int pid = -1, failed = 0;
#ifdef __APPLE__
  posix_spawnattr_t attributes; posix_spawnattr_init(&attributes);
  posix_spawnattr_setflags(&attributes, POSIX_SPAWN_CLOEXEC_DEFAULT | POSIX_SPAWN_SETPGROUP);
  posix_spawn_file_actions_t files; posix_spawn_file_actions_init(&files);
  posix_spawn_file_actions_adddup2(&files, pipes[0], 0);
  posix_spawn_file_actions_addopen(&files, 1, "/dev/null", O_WRONLY, 0);
  posix_spawn_file_actions_addopen(&files, 2, logFile.c_str(), O_WRONLY | O_CREAT | O_TRUNC, 0600);
  failed = posix_spawn(&pid, "/bin/sh", &files, &attributes, const_cast<char * const *>(argv), env.data());
  posix_spawn_file_actions_destroy(&files); posix_spawnattr_destroy(&attributes);
#else
  const int most = int(std::min<long>(65536, std::max<long>(1024, sysconf(_SC_OPEN_MAX))));
  pid = fork();
  if (pid == 0)
  {
    // (only what may be called after a fork in a program with threads)
    setpgid(0, 0);
    const int null = open("/dev/null", O_WRONLY), log = open(logFile.c_str(), O_WRONLY | O_CREAT | O_TRUNC, 0600);
    dup2(pipes[0], 0); dup2(null, 1); dup2(log >= 0 ? log : null, 2);
    for (int i = 3; i < most; ++i) close(i);          // the connections of the sessions
    execve("/bin/sh", const_cast<char * const *>(argv), env.data());
    _exit(127);
  }
  if (pid < 0) failed = errno;
#endif
  close(pipes[0]);
  if (failed != 0) { close(pipes[1]); throw Error(std::string("rclone could not be started: ") + std::strerror(failed)); }
  { std::lock_guard<std::mutex> l(mutex_); pid_ = pid; pipe_ = pipes[1]; }

  const Clock::time_point from = Clock::now();
  struct stat st;
  while (stat((dir + "/s").c_str(), &st) != 0)
  {
    if (!alive())
    {
      const std::string why = log();
      throw Error("rclone could not be started: " + (why.empty() ? std::string("it ended at once.") : why));
    }
    if (millisecondsSince(from) > 30000) throw Error("rclone could not be started: it does not answer.");
    pause(10, tick);
  }
  call("rc/noop", Json::object(), tick);
  std::lock_guard<std::mutex> l(mutex_);
  started_ = true;
}

std::string Daemon::log() const
{
  std::string r;
  if (FILE * f = std::fopen((directory_ + "/log").c_str(), "r"))
  {
    char b[2000]; const size_t n = std::fread(b, 1, sizeof(b), f); r.assign(b, n); std::fclose(f);
  }
  while (!r.empty() && (r.back() == '\n' || r.back() == ' ')) r.pop_back();
  return r;
}

Daemon::~Daemon()
{
  if (pipe_ >= 0) close(pipe_);
  if (pid_ > 0)
  {
    int status = 0;
    const Clock::time_point from = Clock::now();
    while (waitpid(pid_, &status, WNOHANG) == 0 && millisecondsSince(from) < 3000) std::this_thread::sleep_for(std::chrono::milliseconds(10));
  }
  if (!directory_.empty())
  {
    clean(directory_);
  }
}

bool Daemon::alive()
{
  std::lock_guard<std::mutex> l(mutex_);
  if (pid_ <= 0 || pipe_ < 0) return false;
  // The system removes old files from its temporary directories (macOS after three days). Nothing can be said to rclone any more then.
  struct stat st;
  if (started_ && stat((directory_ + "/s").c_str(), &st) != 0) return false;
  int status = 0;
  const pid_t r = waitpid(pid_, &status, WNOHANG);
  if (r == 0 || (r < 0 && errno == EINTR)) return true;
  pid_ = -1;
  return false;
}

Json Daemon::call(const std::string & command, const Json & parameters, const Tick & tick)
{
  const auto lost = [&](const std::string & why) { return Error("rclone does not answer any more (" + why + ").", 0, true); };
  sockaddr_un a; std::memset(&a, 0, sizeof(a)); a.sun_family = AF_UNIX;
  const std::string path = directory_ + "/s";
  if (path.size() >= sizeof(a.sun_path)) throw lost("path");
  std::memcpy(a.sun_path, path.c_str(), path.size() + 1);

  Fd s(socket(AF_UNIX, SOCK_STREAM, 0));
  if (s.fd < 0) throw Error(std::string("socket: ") + std::strerror(errno));
  fcntl(s.fd, F_SETFD, FD_CLOEXEC);
#ifdef SO_NOSIGPIPE
  { int on = 1; setsockopt(s.fd, SOL_SOCKET, SO_NOSIGPIPE, &on, sizeof(on)); }
  const int flags = 0;
#else
  const int flags = MSG_NOSIGNAL;
#endif
  // Refused although it is there: many connections arrive at the same time
  for (int i = 0; connect(s.fd, reinterpret_cast<sockaddr *>(&a), sizeof(a)) != 0; ++i)
  {
    if (errno == EINTR) continue;
    if ((errno != ECONNREFUSED && errno != EAGAIN) || i >= 100 || !alive()) throw lost(std::strerror(errno));
    pause(20, tick);
  }
  fcntl(s.fd, F_SETFL, fcntl(s.fd, F_GETFL, 0) | O_NONBLOCK);

  const std::string body = parameters.type() == Json::Object ? parameters.dump() : "{}";
  // (1.0: the answer is not sent in chunks, its end is the end of the connection)
  const std::string request = "POST /" + command + " HTTP/1.0\r\nHost: localhost\r\nContent-Type: application/json\r\nContent-Length: " + std::to_string(body.size()) + "\r\n\r\n" + body;
  size_t sent = 0; std::string answer;
  for (;;)
  {
    pollfd p = { s.fd, short(sent < request.size() ? POLLOUT : POLLIN), 0 };
    const int n = poll(&p, 1, kSlice);
    if (tick) tick();                                 // (throws to give up: closing the connection ends the command)
    if (n < 0 && errno != EINTR) throw lost(std::strerror(errno));
    if (n <= 0) continue;
    if (sent < request.size())
    {
      const ssize_t w = send(s.fd, request.data() + sent, request.size() - sent, flags);
      if (w > 0) sent += size_t(w);
      else if (w < 0 && errno != EAGAIN && errno != EINTR) throw lost(std::strerror(errno));
      continue;
    }
    char b[65536];
    const ssize_t r = recv(s.fd, b, sizeof(b), 0);
    if (r > 0) answer.append(b, size_t(r));
    else if (r == 0) break;
    else if (errno != EAGAIN && errno != EINTR) throw lost(std::strerror(errno));
  }
  int status = 0;
  const size_t end = answer.find("\r\n\r\n");
  if (end == std::string::npos || std::sscanf(answer.c_str(), "HTTP/%*d.%*d %d", &status) != 1) throw lost("no answer");
  Json r;
  if (!Json::parse(answer.substr(end + 4), r)) throw status == 200 ? lost("half an answer") : Error("rclone: error " + std::to_string(status), status);
  if (status != 200) throw Error(r["error"].string("error " + std::to_string(status)), status);
  return r;
}

Json Daemon::job(const std::string & command, Json parameters, const Tick & tick, const std::function<void(const Progress &)> & progress, bool transfer)
{
  parameters.set("_async", true);
  const Json id = call(command, parameters)["jobid"];
  const Json which = Json::object().set("jobid", id);
  const Json group = Json::object().set("group", "job/" + std::to_string(id.integer()));
  const auto finish = [&] { try { call("core/stats-delete", group); } catch (const Error &) {} };
  Json state;
  try
  {
    int wait = 5; Clock::time_point looked = Clock::now();
    for (;;)
    {
      state = call("job/status", which);
      if (state["finished"].boolean()) break;
      if (progress && millisecondsSince(looked) >= 200)
      {
        looked = Clock::now();
        const Json s = call("core/stats", group);
        Progress p; p.bytes = s["bytes"].integer();
        if (!s["transferring"].items().empty())
        {
          const Json & t = s["transferring"].items()[0];
          p.bytes = t["bytes"].integer(); p.size = t["size"].integer(-1);
        }
        progress(p);
      }
      pause(wait, tick);
      wait = std::min(wait * 2, 100);
    }
  }
  catch (...)
  {
    // Given up, or it could not be asked how it goes (no more file handles, for example): only when it has really ended, nothing is written
    // any more. (When rclone is gone, this fails at once.)
    try
    {
      call("job/stop", which);
      const Clock::time_point from = Clock::now();
      while (!call("job/status", which)["finished"].boolean() && millisecondsSince(from) < 20000)
      {
        std::this_thread::sleep_for(std::chrono::milliseconds(20));
        try { if (tick) tick(); } catch (...) {}
      }
      finish();
    }
    catch (const Error &) {}
    throw;
  }
  if (!state["success"].boolean())
  {
    finish();
    const std::string why = state["error"].string();
    throw Error(why.empty() ? "rclone: unknown error" : why, why.find("not found") != std::string::npos ? 404 : 500);
  }
  if (transfer)
  {
    const Json s = call("core/stats", group);
    if (s["transfers"].integer() < 1 || s["errors"].integer() > 0)
    {
      finish();
      throw Error("rclone did not transfer the file." + (s["lastError"].string().empty() ? std::string() : " " + s["lastError"].string()));
    }
  }
  finish();
  return state["output"];
}

const char * const kLinks = ":local,copy_links=true:/";

Daemon::Link::Link(const std::shared_ptr<Daemon> & daemon, const std::string & target)
{
  static std::atomic<unsigned> count(0);
  std::string ending;
  const size_t dot = target.rfind('.');
  if (dot != std::string::npos && target.size() - dot <= 12 && target.find('/', dot) == std::string::npos)
    ending = target.substr(dot);
  for (size_t i = 1; i < ending.size(); ++i) if (!std::isalnum(static_cast<unsigned char>(ending[i]))) { ending.clear(); break; }
  path_ = daemon->directory_ + "/l" + std::to_string(++count) + ending;
  if (symlink(target.c_str(), path_.c_str()) != 0) throw Error(std::string("symlink: ") + std::strerror(errno));
  remote = path_.substr(1);
}
Daemon::Link::~Link() { unlink(path_.c_str()); }

void Daemon::addEmpty(const std::string & fs, const std::string & path) { std::lock_guard<std::mutex> l(mutex_); empty_.insert({ fs, path }); }
void Daemon::forgetEmpty(const std::string & fs, const std::string & path)
{
  std::lock_guard<std::mutex> l(mutex_);
  for (auto i = empty_.begin(); i != empty_.end();)
    if (i->first == fs && (i->second == path || i->second.compare(0, path.size() + 1, path + "/") == 0)) i = empty_.erase(i); else ++i;
}
void Daemon::copyEmpty(const std::string & fs, const std::string & from, const std::string & to)
{
  std::lock_guard<std::mutex> l(mutex_);
  std::set<std::pair<std::string, std::string>> more;
  for (const auto & e : empty_)
    if (e.first == fs && (e.second == from || e.second.compare(0, from.size() + 1, from + "/") == 0)) more.insert({ fs, to + e.second.substr(from.size()) });
  empty_.insert(more.begin(), more.end());
}
void Daemon::hasFile(const std::string & fs, const std::string & path)
{
  std::lock_guard<std::mutex> l(mutex_);
  for (size_t i = path.rfind('/'); i != std::string::npos && i > 0; i = path.rfind('/', i - 1)) empty_.erase({ fs, path.substr(0, i) });
}
bool Daemon::isEmpty(const std::string & fs, const std::string & path)
{
  std::lock_guard<std::mutex> l(mutex_);
  for (const auto & e : empty_) if (e.first == fs && (e.second == path || e.second.compare(0, path.size() + 1, path + "/") == 0)) return true;
  return false;
}
std::set<std::string> Daemon::emptyIn(const std::string & fs, const std::string & path)
{
  std::lock_guard<std::mutex> l(mutex_);
  std::set<std::string> r;
  const std::string start = path.empty() ? path : path + "/";
  for (const auto & e : empty_)
    if (e.first == fs && e.second.size() > start.size() && e.second.compare(0, start.size(), start) == 0)
      r.insert(e.second.substr(start.size(), e.second.find('/', start.size()) - start.size()));
  return r;
}

namespace {
const std::string kQuote = "\xE2\x80\x9B";                       // U+201B
// U+FF0F "/", U+FF0E ".", U+2400..U+2421 the control characters
bool standIn(const std::string & s, size_t i)
{
  if (s.compare(i, 3, "\xEF\xBC\x8F") == 0 || s.compare(i, 3, "\xEF\xBC\x8E") == 0) return true;
  return s.compare(i, 2, "\xE2\x90") == 0 && i + 2 < s.size() && static_cast<unsigned char>(s[i + 2]) >= 0x80 && static_cast<unsigned char>(s[i + 2]) <= 0xA1;
}
size_t quotes(const std::string & s, size_t i) { size_t n = 0; while (s.compare(i + 3 * n, 3, kQuote) == 0) ++n; return n; }
} // namespace

std::string shownName(const std::string & listed)
{
  std::string r;
  for (size_t i = 0; i < listed.size();)
  {
    const size_t n = quotes(listed, i);
    if (n == 0)
    {
      // (a control character; the one with the number 0 no file can have)
      if (standIn(listed, i) && listed[i] == '\xE2' && listed[i + 2] != '\x80') { const char c = listed[i + 2]; r += c == '\xA1' ? '\x7F' : static_cast<char>(c - '\x80'); i += 3; }
      else r += listed[i++];
      continue;
    }
    i += 3 * n;
    for (size_t k = 0; k < n / 2 + n % 2; ++k) r += kQuote;
    if (n % 2 == 1 && standIn(listed, i)) { r += listed.substr(i, 3); i += 3; }      // it is meant itself
  }
  return r;
}

std::string storedPath(const std::string & shown)
{
  std::vector<std::string> parts;
  for (size_t i = 0; i <= shown.size();)
  {
    size_t e = shown.find('/', i); if (e == std::string::npos) e = shown.size();
    const std::string part = shown.substr(i, e - i);
    i = e + 1;
    if (part.empty() || part == ".") continue;
    if (part == "..") { if (!parts.empty()) parts.pop_back(); continue; }
    std::string r;
    for (size_t k = 0; k < part.size();)
    {
      const unsigned char c = static_cast<unsigned char>(part[k]);
      if (c < 0x20) { r += "\xE2\x90"; r += static_cast<char>(0x80 + c); ++k; continue; }
      if (c == 0x7F) { r += "\xE2\x90\xA1"; ++k; continue; }
      const size_t n = quotes(part, k);
      if (n == 0) { r += part[k++]; continue; }
      k += 3 * n;
      for (size_t q = 0; q < 2 * n - (standIn(part, k) ? 1 : 0); ++q) r += kQuote;
    }
    parts.push_back(r);
  }
  std::string r;
  for (const std::string & p : parts) { if (!r.empty()) r += '/'; r += p; }
  return r;
}

Json transferConfig()
{
  return Json::object().set("DryRun", false).set("Interactive", false).set("IgnoreTimes", true).set("IgnoreExisting", false).set("IgnoreErrors", false)
    .set("SizeOnly", false).set("Immutable", false).set("IgnoreSize", false).set("IgnoreChecksum", false).set("UpdateOlder", false);
}

bool parseTime(const std::string & text, int64_t & seconds)
{
  int y, mo, d, h, mi, s, used = 0;
  if (std::sscanf(text.c_str(), "%4d-%2d-%2dT%2d:%2d:%2d%n", &y, &mo, &d, &h, &mi, &s, &used) != 6 || used != 19) return false;
  if (y < 1902 || mo < 1 || mo > 12 || d < 1 || d > 31 || h > 24 || mi > 59 || s > 60) return false;      // (the year 1 stands for "none")
  size_t i = 19;
  if (i < text.size() && text[i] == '.') { ++i; while (i < text.size() && text[i] >= '0' && text[i] <= '9') ++i; }
  int offset = 0;
  if (i < text.size() && (text[i] == '+' || text[i] == '-'))
  {
    int oh = 0, om = 0;
    if (std::sscanf(text.c_str() + i + 1, "%2d:%2d", &oh, &om) != 2) return false;
    offset = (oh * 60 + om) * 60 * (text[i] == '-' ? -1 : 1);
  }
  else if (i >= text.size() || text[i] != 'Z') return false;
  // days since 1970 in the Gregorian calendar
  const int64_t yy = y - (mo <= 2 ? 1 : 0), era = yy / 400, yoe = yy - era * 400, doy = (153 * (mo + (mo > 2 ? -3 : 9)) + 2) / 5 + d - 1;
  const int64_t days = era * 146097 + yoe * 365 + yoe / 4 - yoe / 100 + doy - 719468;
  seconds = days * 86400 + h * 3600 + mi * 60 + s - offset;
  return true;
}

} // namespace rclone
