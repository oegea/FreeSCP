// The parts of the rclone support that need no engine: JSON, times, and - with RCLONE=<program> - the life of its process.
#include "../rclonedaemon.h"
#include <chrono>
#include <csignal>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <fcntl.h>
#include <fstream>
#include <sys/stat.h>
#include <sys/wait.h>
#include <thread>
#include <atomic>
#include <vector>
#include <unistd.h>

using rclone::Json;
static int failed = 0;
#define CHECK(x) do { if (!(x)) { std::printf("FAIL line %d: %s\n", __LINE__, #x); ++failed; } } while (0)
static std::string slurp(const std::string & f) { std::ifstream i(f, std::ios::binary); return std::string(std::istreambuf_iterator<char>(i), {}); }
#ifdef __APPLE__
#define MTIME(st) (st).st_mtimespec
#else
#define MTIME(st) (st).st_mtim
#endif
struct Stop {};

static void json()
{
  Json j;
  CHECK(Json::parse(" {\"a\":[1,-2.5e1,true,null,\"x\\u00e9\\ud83d\\ude00\\n\\\"\"],\"b\":{},\"c\":9007199254740993} ", j));
  CHECK(j["a"].items().size() == 5 && j["a"].items()[1].integer() == -25 && j["a"].items()[2].boolean() && j["a"].items()[3].isNull());
  CHECK(j["a"].items()[4].string() == "x\xC3\xA9\xF0\x9F\x98\x80\n\"");
  CHECK(j["c"].integer() == 9007199254740993LL);
  CHECK(j["none"]["deeper"].string("d") == "d");
  Json k; CHECK(Json::parse(j.dump(), k) && k.dump() == j.dump());
  CHECK(Json("a\x01\"\\\n").dump() == "\"a\\u0001\\\"\\\\\\u000a\"");
  for (const char * bad : { "", "{", "{\"a\":1", "[1,]", "{\"a\" 1}", "\"x", "{} x", "tru", "\"\\u12g4\"", "-", "\"a\nb\"" }) CHECK(!Json::parse(bad, k));
  CHECK(Json::parse("\"\\ud83dx\"", k) && k.string() == "\xEF\xBF\xBDx");
  CHECK(!Json::parse(std::string(100000, '['), k));
}

static void times()
{
  int64_t t = 0;
  CHECK(rclone::parseTime("1970-01-01T00:00:00Z", t) && t == 0);
  CHECK(rclone::parseTime("2026-12-30T17:01:20.799248283+01:00", t) && t == 1798646480);
  CHECK(rclone::parseTime("2024-02-29T23:59:59-05:30", t) && t == 1709270999);
  CHECK(!rclone::parseTime("0001-01-01T00:00:00Z", t) && !rclone::parseTime("", t) && !rclone::parseTime("2026-12-30T17:01:20", t));
}

static void names()
{
  using rclone::shownName; using rclone::storedPath;
  CHECK(storedPath("/a//b/./c/") == "a/b/c" && storedPath("/") == "" && storedPath("/a/../../b") == "b" && storedPath("..") == "" && storedPath("a/...") == "a/...");
  CHECK(storedPath("a\nb\x7F") == "a\u240Ab\u2421");
  // listed -> shown -> the same again
  for (const char * n : { "plain", "a\uFF0Fb", "a\u201B\uFF0Fb", "x\u201B\u201By", "\u201B\u201B\u201B\u201B", "\u201B\u201B\u201B\u240A", "\u240A", "\u201B\uFF0E" }) CHECK(storedPath(shownName(n)) == n);
  CHECK(shownName("x\u201B\u201By") == "x\u201By" && shownName("a\u240Ab\u2421") == "a\nb\x7F" && shownName("\u201B\u240A") == "\u201B\u240A" && shownName("\u2400") == "\u2400");
}
// The same question to rclone itself: every name it lists of a directory with strange names has to be found again
static void namesOfRclone(const std::string & dir)
{
  mkdir((dir + "/n").c_str(), 0700);
  const std::vector<std::string> all = { "a\uFF0Fb", "q\u201Bz", "\u201B", "\u201B\u201B", "\u201B\uFF0F", "\u240A", "li\nne", "del\x7F", " s ", "%41", "#?&", "a:b", "\\", "\uFF0E", "...", "\u00e9", "\xF0\x9F\x98\x80" };
  for (const std::string & n : all) std::ofstream(dir + "/n/" + n) << n;
  auto d = rclone::Daemon::get();
  const std::string fs = ":local,encoding=None:" + dir + "/n";
  const Json list = d->call("operations/list", Json::object().set("fs", fs).set("remote", ""));
  CHECK(list["list"].items().size() == all.size());
  for (const Json & i : list["list"].items())
  {
    const std::string name = i["Name"].string(), path = rclone::storedPath(rclone::shownName(name));
    if (path != name || d->call("operations/stat", Json::object().set("fs", fs).set("remote", path))["item"].isNull()) { std::printf("FAIL name: %s\n", name.c_str()); ++failed; }
  }
  // and local files of any name through a link
  for (const std::string & n : all)
  {
    rclone::Daemon::Link from(d, dir + "/n/" + n);
    d->job("operations/copyfile", Json::object().set("srcFs", rclone::kLinks).set("srcRemote", from.remote).set("dstFs", ":local:" + dir).set("dstRemote", "named").set("_config", rclone::transferConfig()), {}, {}, true);
    CHECK(slurp(dir + "/named") == n);
  }
}

static bool gone(int pid) { for (int i = 0; i < 400; ++i) { if (kill(pid, 0) != 0) return true; std::this_thread::sleep_for(std::chrono::milliseconds(20)); } return false; }

static void process(const std::string & dir)
{
  using rclone::Daemon;
  auto d = Daemon::get();
  const int pid = int(d->call("core/pid", Json::object())["pid"].integer());
  CHECK(pid > 0 && Daemon::get() == d);
  CHECK(std::getenv("RCLONE_DRY_RUN") != nullptr);           // (set by main: it must not reach rclone)
  const std::string local = ":local,copy_links=true:/";
  auto copy = [&](const std::string & from, const std::string & to, const Json & more = Json::object()) {
    Json c = rclone::transferConfig(); for (const auto & m : more.members()) c.set(m.first, m.second);
    return Json::object().set("srcFs", local).set("srcRemote", from.substr(1)).set("dstFs", local).set("dstRemote", to.substr(1)).set("_config", c); };
  std::ofstream(dir + "/a") << std::string(3000000, 'a'); std::ofstream(dir + "/b") << "old";
  d->job("operations/copyfile", copy(dir + "/a", dir + "/b"), {}, {}, true);
  CHECK(slurp(dir + "/b") == slurp(dir + "/a"));
  // The same size and time, other contents: still transferred
  { std::ofstream(dir + "/a") << std::string(3000000, 'c'); struct stat st; stat((dir + "/b").c_str(), &st); const timespec ts[2] = { MTIME(st), MTIME(st) }; utimensat(AT_FDCWD, (dir + "/a").c_str(), ts, 0); }
  d->job("operations/copyfile", copy(dir + "/a", dir + "/b"), {}, {}, true);
  CHECK(slurp(dir + "/b")[0] == 'c');
  // Given up in the middle: what was there stays, and nothing of the half is left
  std::ofstream(dir + "/b") << "old";
  int64_t seen = 0; bool stopped = false;
  try { Json slow = copy(dir + "/a", dir + "/b", Json::object().set("BwLimitFile", "1Mi")); slow.set("dstFs", ":local:/");    // (within one it is cloned, which has no middle)
        d->job("operations/copyfile", slow, {}, [&](const rclone::Progress & p) { seen = p.bytes; if (seen > 0) throw Stop(); }, true); }
  catch (const Stop &) { stopped = true; }
  if (!stopped || seen <= 0 || slurp(dir + "/b") != "old") std::printf("  stopped %d after %lld bytes, the target has %zu\n", int(stopped), static_cast<long long>(seen), slurp(dir + "/b").size());
  CHECK(stopped && seen > 0 && slurp(dir + "/b") == "old");
  CHECK(std::system(("test -z \"$(ls '" + dir + "' | grep partial)\"").c_str()) == 0);
  // The same when it cannot be asked how it goes: what is said to have failed is not finished behind one's back
  std::ofstream(dir + "/e") << "old"; stopped = false;
  try { Json slow = copy(dir + "/a", dir + "/e", Json::object().set("BwLimitFile", "2Mi")); slow.set("dstFs", ":local:/");
        d->job("operations/copyfile", slow, {}, [&](const rclone::Progress & p) { if (p.bytes > 0) throw rclone::Error("no more file handles"); }, true); }
  catch (const rclone::Error &) { stopped = true; }
  std::this_thread::sleep_for(std::chrono::milliseconds(2500));
  CHECK(stopped && slurp(dir + "/e") == "old");
  try { d->job("operations/copyfile", copy(dir + "/none", dir + "/x"), {}, {}, true); CHECK(false); } catch (const rclone::Error & e) { CHECK(!e.lost && e.notFound()); }
  try { d->call("operations/list", Json::object().set("fs", "nosuch:").set("remote", "")); CHECK(false); } catch (const rclone::Error & e) { CHECK(!e.lost); }
  // Many at the same time (one file for all)
  if (slurp(dir + "/b") != "old") return;
  std::atomic<int> good(0); std::vector<std::thread> ts;
  for (int i = 0; i < 40; ++i) ts.emplace_back([&, i] {
    try { for (int k = 0; k < 10; ++k) { auto x = Daemon::get(); x->job("operations/copyfile", copy(dir + "/b", dir + "/m" + std::to_string(i)), {}, {}, true); if (slurp(dir + "/m" + std::to_string(i)) == "old") ++good; } }
    catch (const std::exception & e) { std::printf("  %s\n", e.what()); } });
  for (auto & t : ts) t.join();
  CHECK(good == 400);
  // It dies: said as "lost", and the next one works
  kill(pid, SIGKILL);
  bool lost = false; try { for (int i = 0; i < 50; ++i) d->call("operations/list", Json::object().set("fs", local).set("remote", "")); } catch (const rclone::Error & e) { lost = e.lost; }
  CHECK(lost);
  for (int i = 0; i < 100 && d->alive(); ++i) std::this_thread::sleep_for(std::chrono::milliseconds(10));
  auto e = Daemon::get(); CHECK(e != d);
  const int second = int(e->call("core/pid", Json::object())["pid"].integer()); CHECK(second != pid);
  // The system has cleaned the temporary directory: a new one
  { const std::string private_ = rclone::Daemon::Link(e, dir).remote; CHECK(unlink(("/" + private_.substr(0, private_.rfind('/')) + "/s").c_str()) == 0);
    auto f = Daemon::get(); CHECK(f != e && f->call("rc/noop", Json::object()).type() == Json::Object); }
  Daemon::shutdown(); e = Daemon::get(); const int third_ = int(e->call("core/pid", Json::object())["pid"].integer()); CHECK(third_ != second);
  // Many ask for one while there is none: one is started
  Daemon::shutdown(); CHECK(gone(third_)); CHECK(gone(second)); CHECK(!e->alive()); e.reset(); d.reset();
  std::vector<std::shared_ptr<Daemon>> all(20); ts.clear();
  for (int i = 0; i < 20; ++i) ts.emplace_back([&, i] { all[i] = Daemon::get(); });
  for (auto & t : ts) t.join();
  for (auto & x : all) CHECK(x != nullptr && x == all[0]);
  const int third = int(all[0]->call("core/pid", Json::object())["pid"].integer());
  all.clear(); Daemon::shutdown(); CHECK(gone(third));
  // The application is killed: rclone goes, too
  int p[2]; CHECK(pipe(p) == 0);
  const int child = fork();
  if (child == 0)
  {
    int n = 0; try { n = int(Daemon::get()->call("core/pid", Json::object())["pid"].integer()); } catch (...) {}
    (void)!write(p[1], &n, sizeof(n)); for (;;) pause();
  }
  int n = 0; CHECK(read(p[0], &n, sizeof(n)) == ssize_t(sizeof(n)) && n > 0);
  kill(child, SIGKILL); waitpid(child, nullptr, 0);
  CHECK(n > 0 && gone(n));
}

// The rclone that was chosen once is gone: the one that comes with the application
static void which()
{
  unsetenv("FREESCP_RCLONE");
  rclone::setOwnProgram("/bin/ls"); rclone::setProgram("/bin/sh"); CHECK(rclone::program() == "/bin/sh");
  rclone::setProgram("/none/rclone"); CHECK(rclone::program() == "/bin/ls");
  rclone::setOwnProgram(""); rclone::setProgram("");
}

int main()
{
  json(); times(); names(); which();
  if (const char * r = std::getenv("RCLONE"))
  {
    char dir[] = "/tmp/fsrc-test-XXXXXX"; CHECK(mkdtemp(dir) != nullptr);
    setenv("RCLONE_DRY_RUN", "true", 1); setenv("RCLONE_CONFIG", (std::string(dir) + "/rclone.conf").c_str(), 1);
    rclone::setProgram(r);
    try { namesOfRclone(dir); process(dir); } catch (const std::exception & e) { std::printf("FAIL: %s\n", e.what()); ++failed; }
    if (std::system((std::string("rm -rf ") + dir).c_str()) != 0) ++failed;
  }
  else std::printf("(without RCLONE=<program>: its process is not tested)\n");
  std::printf("%s\n", failed ? "FAILED" : "ok");
  return failed ? 1 : 0;
}
