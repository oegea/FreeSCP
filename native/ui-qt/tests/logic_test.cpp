//---------------------------------------------------------------------------
// Unit tests for the UI's pure logic: text comparison (textdiff) and Compare Directories
// (panelcompare). No Qt and no engine needed.
//---------------------------------------------------------------------------
#include <cstdio>
#include <cstdlib>
// These tests ARE the asserts. Not those of the library: they end in abort(), and macOS then writes a crash report first, for minutes.
#define assert(...) ((__VA_ARGS__) ? (void)0 : (std::fprintf(stderr, "%s:%d: failed: %s\n", __FILE__, __LINE__, #__VA_ARGS__), std::exit(1)))
#include <random>
#include <string>
#include <vector>
#include "../textdiff.h"
#include "../panelcompare.h"
#include "../panellogic.h"
#include "../extensionlogic.h"
#include "../keeplogic.h"
#include "../scriptcode.h"
#include "../startlogic.h"
#include "../tilelayout.h"
#include "../editorlogic.h"
#include "../terminallogic.h"
#include "../sitelogic.h"
#include "../dragfiles.h"
#include "../queuerun.h"
#include "../urllogic.h"
#include "../proxylogic.h"
#include "../agentkeys.h"
#include "../helppages.h"
#include <fstream>
#include <sstream>

using textdiff::Row;

static std::vector<std::string> L(std::initializer_list<const char *> l) { return std::vector<std::string>(l.begin(), l.end()); }

// "=" same, "~" changed, "<" left only, ">" right only
static std::string shape(const std::vector<Row> & rows)
{
  std::string s;
  for (const Row & r : rows) s += (r.kind == Row::Same) ? '=' : (r.kind == Row::Changed) ? '~' : (r.kind == Row::LeftOnly) ? '<' : '>';
  return s;
}

// Every diff must be a faithful account of both inputs: each line appears exactly once, in order,
// and rows marked Same really are equal.
static void checkConsistent(const std::vector<std::string> & a, const std::vector<std::string> & b, const std::vector<Row> & rows)
{
  int ia = 0, ib = 0;
  for (const Row & r : rows)
  {
    if (r.left >= 0) { assert(r.left == ia); ++ia; }
    if (r.right >= 0) { assert(r.right == ib); ++ib; }
    switch (r.kind)
    {
      case Row::Same: assert(r.left >= 0 && r.right >= 0 && a[(size_t)r.left] == b[(size_t)r.right]); break;
      case Row::Changed: assert(r.left >= 0 && r.right >= 0); break;
      case Row::LeftOnly: assert(r.left >= 0 && r.right < 0); break;
      case Row::RightOnly: assert(r.left < 0 && r.right >= 0); break;
    }
  }
  assert(ia == (int)a.size() && ib == (int)b.size());
}

static engine::DirEntry F(const char * name, long long size, long long mtime, bool secs = true)
{ engine::DirEntry e; e.name = name; e.size = size; e.mtimeSecs = mtime; e.mtimeHasSeconds = secs; return e; }
static engine::DirEntry D(const char * name) { engine::DirEntry e; e.name = name; e.isDir = true; return e; }
static std::string J(const std::vector<std::string> & v) { std::string s; for (auto & x : v) s += x + ","; return s; }

static void siteTests()
{
  using namespace sitelogic;
  assert(key("a/b c/d") == "a%2Fb c%2Fd" && nameOf("a%2Fb c%2Fd") == "a/b c/d");
  assert(nameOf(key("100%/x%2")) == "100%/x%2" && key("plain") == "plain");
  assert(folderOf("a/b/c") == "a/b" && folderOf("c").empty() && baseName("a/b/c") == "c" && baseName("c") == "c");
  assert(isIn("a/b", "a") && isIn("a/b/c", "a") && !isIn("ab/c", "a") && !isIn("a", "a") && isIn("x", ""));
  assert(moved("a/b/c", "a/b", "z") == "z/c" && moved("a/b/c", "a", "") == "b/c" && moved("c", "", "z") == "z/c");
  assert(clean(" /a//b c / ") == "a/b c" && clean("///").empty());
  assert(unique("n", [](const std::string & s) { return s == "n" || s == "n (1)"; }) == "n (2)");
}

#include "versioncmp.h"
#include "../launcherenv.h"
#include "../externaleditor.h"
static int versionTests()
{
  int bad = 0;
  auto expect = [&](bool got, bool want, const char * what) { if (got != want) { printf("FAIL version: %s\n", what); ++bad; } };
  expect(versionIsNewer("v0.3.1", "0.3.0"), true,  "patch");
  expect(versionIsNewer("0.4.0", "0.3.9"),  true,  "minor");
  expect(versionIsNewer("1.0", "0.99.99"),  true,  "major, fewer parts");
  expect(versionIsNewer("0.10.0", "0.9.0"), true,  "numeric, not lexical");
  expect(versionIsNewer("v0.3.0", "0.3.0"), false, "same");
  expect(versionIsNewer("0.3", "0.3.0"),    false, "same, fewer parts");
  expect(versionIsNewer("0.3.0.1", "0.3.0"), true, "extra part");
  expect(versionIsNewer("0.2.9", "0.3.0"),  false, "older");
  expect(versionIsNewer("0.3.0-beta", "0.3.0"), false, "suffix ignored");
  expect(versionIsNewer("", "0.3.0"),       false, "empty");
  expect(versionIsNewer("latest", "0.3.0"), false, "garbage");
  expect(versionIsNewer("99999999999999999999", "0.3.0"), false, "overflow");
  expect(versionIsNewer("<html>", "0.3.0"), false, "html");
  return bad;
}


// The file panels' pure logic: path drop-down, recent directories, date patterns, permissions.
static void testPanelLogic()
{
  using namespace panellogic;
  // --- path hierarchy ---
  { auto h = pathHierarchy("/a/b/c"); assert(h.size() == 4);
    assert(h[0].label == "/" && h[0].path == "/"); assert(h[1].label == "a" && h[1].path == "/a");
    assert(h[2].path == "/a/b"); assert(h[3].label == "c" && h[3].path == "/a/b/c"); }
  { auto h = pathHierarchy("/"); assert(h.size() == 1 && h[0].path == "/"); }
  { auto h = pathHierarchy(""); assert(h.size() == 1 && h[0].path == "/"); }
  { auto h = pathHierarchy("relative/x"); assert(h.size() == 1); }
  { auto h = pathHierarchy("//a///b/"); assert(h.size() == 3 && h[2].path == "/a/b"); }
  { auto h = pathHierarchy("/with space/\xC3\xB1 \xE6\xB5\x8B"); assert(h.size() == 3 && h[2].label == "\xC3\xB1 \xE6\xB5\x8B" && h[2].path == "/with space/\xC3\xB1 \xE6\xB5\x8B"); }
  assert(normalizePath("/a//b/") == "/a/b"); assert(normalizePath("/") == "/"); assert(normalizePath("///") == "/");
  assert(normalizePath("/a/./b") == "/a/./b");      // "." and ".." are the server's business, not ours

  // --- recent directories ---
  { std::vector<std::string> r;
    pushRecent(r, "/a", 3); pushRecent(r, "/b", 3); pushRecent(r, "/a", 3);
    assert(r.size() == 2 && r[0] == "/a" && r[1] == "/b");
    pushRecent(r, "/c", 3); pushRecent(r, "/d", 3);
    assert(r.size() == 3 && r[0] == "/d" && r[1] == "/c" && r[2] == "/a");
    pushRecent(r, "", 3); assert(r.size() == 3 && r[0] == "/d");
    pushRecent(r, "/a", 1); assert(r.size() == 1 && r[0] == "/a"); }

  // --- date / time patterns ---
  assert(fourDigitYear("d/M/yy") == "d/M/yyyy");
  assert(fourDigitYear("dd/MM/yyyy") == "dd/MM/yyyy");
  assert(fourDigitYear("M/d/yy") == "M/d/yyyy");
  assert(fourDigitYear("yy-MM-dd") == "yyyy-MM-dd");
  assert(fourDigitYear("d MMM yyyy") == "d MMM yyyy");
  assert(fourDigitYear("d 'day of yy' yy") == "d 'day of yy' yyyy");
  assert(fourDigitYear("") == "");
  assert(withSeconds("H:mm") == "H:mm:ss");
  assert(withSeconds("HH:mm") == "HH:mm:ss");
  assert(withSeconds("h:mm AP") == "h:mm:ss AP");
  assert(withSeconds("HH:mm:ss") == "HH:mm:ss");
  assert(withSeconds("h 'm' mm a") == "h 'm' mm:ss a");
  assert(withSeconds("HH") == "HH");
  assert(wallSecondsSince1970(25569LL * 86400LL) == 0);
  assert(wallSecondsSince1970(25569LL * 86400LL + 3661) == 3661);

  // --- permissions ---
  assert(octalFromRights("rwxr-xr-x") == 0755);
  assert(octalFromRights("rw-r--r--") == 0644);
  assert(octalFromRights("---------") == 0);
  assert(octalFromRights("rwsr-xr-x") == 04755);
  assert(octalFromRights("rwSr--r--") == 04644);
  assert(octalFromRights("rwxr-sr-x") == 02755);
  assert(octalFromRights("rwxrwxrwt") == 01777);
  assert(octalFromRights("rwxrwxrwT") == 01776);
  assert(octalFromRights("") == -1);
  assert(octalFromRights("rwxr-xr-") == -1);
  assert(octalFromRights("rwxr-xr-xx") == -1);
  assert(octalFromRights("xwrr-xr-x") == -1);
  assert(octalFromRights("rwtr-xr-x") == -1);     // sticky only in the last position
  for (int v = 0; v <= 07777; ++v) assert(octalFromRights(rightsFromOctal(v)) == v);
  assert(rightsFromOctal(0755) == "rwxr-xr-x"); assert(rightsFromOctal(04644) == "rwSr--r--"); assert(rightsFromOctal(01777) == "rwxrwxrwt");
  assert(validOctal("644") && validOctal("0755") && validOctal("4755") && validOctal("000"));
  assert(!validOctal("") && !validOctal("64") && !validOctal("64444") && !validOctal("9z") && !validOctal("68a") && !validOctal("-44"));
  assert(octalString(0755) == "755"); assert(octalString(0) == "000"); assert(octalString(04755) == "4755"); assert(octalString(07) == "007");
  for (int v = 0; v <= 07777; ++v) { const std::string o = octalString(v); assert(validOctal(o)); assert(std::stoi(o, nullptr, 8) == v); }

  // --- session time ---
  assert(elapsedText(0) == "0:00:00"); assert(elapsedText(7) == "0:00:07"); assert(elapsedText(3723) == "1:02:03");
  assert(elapsedText(27 * 3600 + 15 * 60) == "27:15:00"); assert(elapsedText(-5) == "0:00:00");
  std::printf("panel logic: ok\n");
}


static void testTileLayout()
{
  TileLayout t; t.width = 100; t.height = 50; t.viewWidth = 350; t.viewHeight = 120; t.count = 8;      // 0 1 2 / 3 4 5 / 6 7
  assert(t.perLine() == 3 && t.lines() == 3 && t.contentHeight() == 150 && t.contentWidth() == 0);
  assert(t.place(4).x == 100 && t.place(4).y == 50 && t.at(150, 60) == 4 && t.at(320, 60) == -1 && t.at(250, 110) == -1 && t.at(-1, 0) == -1);
  assert(t.moved(4, 0, -1) == 1 && t.moved(4, 0, 1) == 7 && t.moved(5, 0, 1) == 5 && t.moved(0, -1, 0) == 0 && t.moved(2, 1, 0) == 3);
  assert(t.upTo(320, 10) == 2 && t.upTo(10, 999) == 7 && t.upTo(10, -5) == -1 && t.upTo(-5, 60) == 3);
  t.downwards = true;                                                                                   // 0 2 4 6 / 1 3 5 7
  assert(t.perLine() == 2 && t.lines() == 4 && t.contentWidth() == 400 && t.contentHeight() == 0);
  assert(t.place(5).x == 200 && t.place(5).y == 50 && t.at(210, 60) == 5 && t.at(210, 110) == -1);
  assert(t.moved(5, -1, 0) == 3 && t.moved(5, 1, 0) == 7 && t.moved(5, 0, -1) == 4 && t.moved(7, 1, 0) == 7);
  for (int n : { 0, 1, 100000 }) { t.count = n; for (int i = 0; i < n; i += 997) { const TileLayout::Point p = t.place(i); assert(t.at(p.x, p.y) == i); } }
  t.viewWidth = t.viewHeight = 1; assert(t.perLine() == 1 && t.page() == 1);
  std::printf("tiles: ok\n");
}

static void testStartLogic()
{
  using namespace startlogic;
  typedef std::vector<std::string> V;
  Start s = parse({ "Work/web", "-synchronize", "/home/me/web", "/srv/web" });
  assert(s.session == "Work/web" && s.command == Synchronize && s.parameters == (V{ "/home/me/web", "/srv/web" }) && !s.newInstance);
  s = parse({ "/KeepUpToDate", "dir", "-newinstance", "Work/web" });
  assert(s.session == "Work/web" && s.command == KeepUpToDate && s.parameters == V{ "dir" } && s.newInstance);
  s = parse({ "sftp://u@h/", "--edit", "/edit" });                 // (the second one is a switch again, so there is nothing to edit)
  assert(s.session == "sftp://u@h/" && s.command == None);
  s = parse({ "x", "-edit", "/etc/hosts" }); assert(s.command == Edit && s.parameters == V{ "/etc/hosts" });
  s = parse({ "-psn_0_1234", "-AppleLanguages", "(es)" }); assert(s.command == None && s.session.empty());
  s = parse({}); assert(s.session.empty() && s.command == None);
  s = parse({ "a", "-synchronize", "l", "r", "more" }); assert(s.parameters.size() == 2 && s.session == "a");
  s = parse({ "Work/web", "-upload", "a b.txt", "/etc/hosts", "-odd", "-defaults" });
  assert(s.session == "Work/web" && s.command == Upload && s.parameters == (V{ "a b.txt", "/etc/hosts", "-odd" }) && s.defaults);
  s = parse({ "-Upload", "x", "-newinstance", "site" }); assert(s.command == Upload && s.parameters == V{ "x" } && s.session == "site" && !s.defaults);
  s = parse({ "site", "-upload" }); assert(s.command == None);
  s = parse({ "site", "-defaults=5", "-upload", "f" }); assert(!s.defaults && s.session == "site" && s.parameters == V{ "f" });
  s = parse({ "site", "-refresh", "/srv" }); assert(s.command == Refresh && s.parameters == V{ "/srv" } && s.session == "site");
  s = parse({ "-refresh" }); assert(s.command == Refresh && s.parameters.empty() && s.session.empty());
  std::printf("command line: ok\n");
}

// "Generate Code": what the shell makes of it. The program is one that prints its arguments.
static void testScriptCode()
{
  using namespace scriptcode;
  assert(parameter("a") == "a" && parameter("a b") == "\"a b\"" && parameter("a\"b") == "\"a\"\"b\"" && parameter("-x") == "\"-x\"" && parameter("") == "\"\"");
  assert(literalMask("a[1]*?<") == "a[[]1][*][?]<<" && literalMask("a.txt") == "a.txt" && literalMask("%HOME%") == "[%]HOME[%]");
  assert(fileName("-delete") == "./-delete" && fileName("a-b") == "a-b" && writable("a b") && !writable("a\necho x") && !writable("a\rb"));
  const std::vector<std::string> commands = { "# remark", "open x", "", "put \"it's $(touch /tmp/never) `id` \\ %A\"", "exit" };
  auto run = [](const std::string & text) {
    std::string out; FILE * p = popen(text.c_str(), "r"); assert(p != nullptr);
    char b[256]; while (size_t n = fread(b, 1, sizeof(b), p)) out.append(b, n);
    pclose(p); return out; };
  const std::string expected = "<remark><open x><put \"it's $(touch /tmp/never) `id` \\ %A\"><exit>";
  for (Format f : { CommandLine, ShellScript })
  {
    const std::string text = make(f, commands, "print arguments", "how");
    const std::string shown = run("show() { for a; do case $a in -*) ;; *) printf '<%s>' \"$a\";; esac; done; }\n" + (f == CommandLine ? "show " + text : text.substr(text.find('\n')).replace(text.substr(text.find('\n')).find("'print arguments'"), 17, "show").substr(0, std::string::npos)));
    assert(shown.compare(0, expected.size(), expected) == 0);
  }
  const std::string file = make(ScriptFile, commands, "/a b/c", "Like this:");
  assert(file.find("open x\n\nput ") != std::string::npos && file.find("# Like this:\n# '/a b/c' -log=") != std::string::npos);
  std::printf("script code: ok\n");
}

// "Keep remote directory up to date": which directories a change between two snapshots touches.
static void testKeepLogic()
{
  using namespace keeplogic;
  {
    const std::vector<std::string> names = { "a.txt", "dir" };       // "Selected files only"
    assert(among(names, "a.txt") && among(names, "dir") && among(names, "dir/sub/x") && !among(names, "a.txt2") && !among(names, "other/a.txt") && !among(names, "di"));
  }
  auto file = [](std::int64_t size, std::int64_t t) { Stamp s; s.size = size; s.mtimeMs = t; return s; };
  auto dir = [](std::int64_t t = 0) { Stamp s; s.isDir = true; s.mtimeMs = t; return s; };
  typedef std::vector<std::string> V;
  assert(parentOf("a.txt") == "" && parentOf("sub/b.txt") == "sub" && parentOf("a/b/c") == "a/b");
  assert(covers("", "x") && covers("a", "a") && covers("a", "a/b") && !covers("a", "ab") && !covers("a/b", "a") && covers("a/b", "a/b/c/d"));

  Snapshot base;
  base["a.txt"] = file(3, 100); base["sub"] = dir(1); base["sub/b.txt"] = file(5, 100); base["sub/deep"] = dir(1); base["sub/deep/c.txt"] = file(7, 100);
  assert(changedRoots(base, base).empty());
  assert(changedRoots(Snapshot(), Snapshot()).empty());

  { Snapshot n = base; n["a.txt"] = file(4, 100); assert(changedRoots(base, n) == V{ "" }); }              // size
  { Snapshot n = base; n["a.txt"] = file(3, 200); assert(changedRoots(base, n) == V{ "" }); }              // time
  { Snapshot n = base; n["sub/b.txt"] = file(5, 200); assert(changedRoots(base, n) == V{ "sub" }); }
  { Snapshot n = base; n["sub/deep/c.txt"] = file(9, 300); assert(changedRoots(base, n) == V{ "sub/deep" }); }
  { Snapshot n = base; n["sub"] = dir(999); n["sub/deep"] = dir(999); assert(changedRoots(base, n).empty()); }   // a directory's own time is not a change
  { Snapshot n = base; n["new.txt"] = file(1, 1); assert(changedRoots(base, n) == V{ "" }); }              // new file
  { Snapshot n = base; n["sub/new.txt"] = file(1, 1); assert(changedRoots(base, n) == V{ "sub" }); }
  { Snapshot n = base; n.erase("sub/b.txt"); assert(changedRoots(base, n) == V{ "sub" }); }                // deleted file
  // two unrelated directories change: both, sorted
  { Snapshot n = base; n["x"] = dir(); n["x/y.txt"] = file(1, 1); n["sub/deep/c.txt"] = file(8, 1);
    assert(changedRoots(base, n) == V{ "" }); }                                                               // the new directory's parent is the root, which covers everything
  { Snapshot b2 = base; b2["other"] = dir(); b2["other/o.txt"] = file(1, 1);
    Snapshot n = b2; n["other/o.txt"] = file(2, 2); n["sub/deep/c.txt"] = file(8, 1);
    assert(changedRoots(b2, n) == (V{ "other", "sub/deep" })); }
  // a change in a directory and in one of its subdirectories: the outer one only
  { Snapshot n = base; n["sub/b.txt"] = file(6, 1); n["sub/deep/c.txt"] = file(8, 1); assert(changedRoots(base, n) == V{ "sub" }); }
  // a new directory tree: its parent
  { Snapshot n = base; n["sub/nd"] = dir(); n["sub/nd/e"] = dir(); n["sub/nd/e/f.txt"] = file(1, 1); assert(changedRoots(base, n) == V{ "sub" }); }
  // a deleted directory tree: the parent of the tree, never a directory that no longer exists
  { Snapshot n = base; n.erase("sub/deep"); n.erase("sub/deep/c.txt"); assert(changedRoots(base, n) == V{ "sub" }); }
  { Snapshot n = base; n.erase("sub"); n.erase("sub/b.txt"); n.erase("sub/deep"); n.erase("sub/deep/c.txt"); assert(changedRoots(base, n) == V{ "" }); }
  // a file replaced by a directory of the same name and back
  { Snapshot n = base; n["a.txt"] = dir(); assert(changedRoots(base, n) == V{ "" }); assert(changedRoots(n, base) == V{ "" }); }
  // everything new / everything gone
  assert(changedRoots(Snapshot(), base) == V{ "" });
  assert(changedRoots(base, Snapshot()) == V{ "" });
  // names that are prefixes of each other are not ancestors
  { Snapshot b2; b2["a"] = dir(); b2["a/f"] = file(1, 1); b2["ab"] = dir(); b2["ab/f"] = file(1, 1);
    Snapshot n = b2; n["a/f"] = file(2, 2); n["ab/f"] = file(2, 2); assert(changedRoots(b2, n) == (V{ "a", "ab" })); }
  // every root exists in the new snapshot (or is the root itself), and covers every changed entry
  { std::mt19937 rng(7);
    for (int round = 0; round < 300; ++round)
    {
      Snapshot a, b;
      const char * dirs[] = { "d1", "d1/e1", "d1/e2", "d2", "d2/e1/f1" };
      for (const char * d : { "d1", "d1/e1", "d1/e2", "d2", "d2/e1", "d2/e1/f1" }) { if (rng() % 4) a[d] = dir(); if (rng() % 4) b[d] = dir(); }
      auto valid = [](Snapshot & s) { for (auto it = s.begin(); it != s.end(); ) { const std::string p = parentOf(it->first); if (!p.empty() && s.find(p) == s.end()) it = s.erase(it); else ++it; } };
      valid(a); valid(a); valid(b); valid(b);
      for (const char * d : dirs) for (int k = 0; k < 2; ++k)
      {
        const std::string f = std::string(d) + "/file" + std::to_string(k);
        if (a.count(d) && rng() % 2) a[f] = file(rng() % 3, rng() % 3);
        if (b.count(d) && rng() % 2) b[f] = file(rng() % 3, rng() % 3);
      }
      const V roots = changedRoots(a, b);
      for (const std::string & r : roots) assert(r.empty() || (b.count(r) && b[r].isDir));
      for (size_t i = 0; i < roots.size(); ++i) for (size_t j = 0; j < roots.size(); ++j) if (i != j) assert(!covers(roots[i], roots[j]));
      auto coveredByRoots = [&](const std::string & path) { for (const std::string & r : roots) if (covers(r, parentOf(path))) return true; return false; };
      for (const auto & kv : b) { auto it = a.find(kv.first); const bool changed = (it == a.end()) || (it->second.isDir != kv.second.isDir) || (!kv.second.isDir && !(it->second == kv.second)); if (changed) assert(coveredByRoots(kv.first)); }
      for (const auto & kv : a) if (!b.count(kv.first)) assert(coveredByRoots(kv.first));
      if (a == b) assert(roots.empty());
    }
  }
  std::printf("keep up to date logic: ok\n");
}


// The internal editor: what kind of file a buffer is, so that saving gives the same kind back.
static void testEditorLogic()
{
  using namespace editorlogic;
  // --- UTF-8 validity ---
  assert(validUtf8("") && validUtf8("plain ascii") && validUtf8("\xC3\xB1") && validUtf8("\xE6\xB5\x8B") && validUtf8("\xF0\x9F\x98\x80"));
  assert(!validUtf8("\xF1"));                    // a Latin-1 n-tilde
  assert(!validUtf8("\xC3"));                    // truncated
  assert(!validUtf8("\xC3\x28"));                // bad continuation
  assert(!validUtf8("\x80"));                    // stray continuation
  assert(!validUtf8("\xC0\xAF"));                // overlong "/"
  assert(!validUtf8("\xE0\x80\xAF"));            // overlong
  assert(!validUtf8("\xED\xA0\x80"));            // a surrogate
  assert(!validUtf8("\xF4\x90\x80\x80"));        // above U+10FFFF
  assert(!validUtf8("\xF8\x88\x80\x80\x80"));    // five-byte form
  assert(validUtf8("a\xC2\xA0" "b"));            // no-break space

  // --- kinds ---
  { FileKind k = detect(""); assert(!k.binary && k.encoding == Encoding::Utf8 && k.eol == Eol::Lf && k.bomSize == 0); }
  { FileKind k = detect("one\ntwo\n"); assert(!k.binary && k.encoding == Encoding::Utf8 && k.eol == Eol::Lf); }
  { FileKind k = detect("one\r\ntwo\r\n"); assert(k.encoding == Encoding::Utf8 && k.eol == Eol::CrLf); }
  { FileKind k = detect("one\rtwo\rthree"); assert(k.eol == Eol::Cr); }
  { FileKind k = detect("a\r\nb\r\nc\nd"); assert(k.eol == Eol::CrLf); }           // mixed: the majority
  { FileKind k = detect("a\r\nb\nc\nd"); assert(k.eol == Eol::Lf); }
  { FileKind k = detect("a\nb\r\n"); assert(k.eol == Eol::Lf); }                    // a tie: LF
  { FileKind k = detect("se\xC3\xB1or\n"); assert(k.encoding == Encoding::Utf8); }
  { FileKind k = detect("se\xF1or\r\n"); assert(!k.binary && k.encoding == Encoding::Latin1 && k.eol == Eol::CrLf); }
  { FileKind k = detect("\xEF\xBB\xBFhello\n"); assert(k.encoding == Encoding::Utf8Bom && k.bomSize == 3 && !k.binary); }
  { FileKind k = detect("\xEF\xBB\xBF"); assert(k.encoding == Encoding::Utf8Bom && !k.binary); }
  { FileKind k = detect("\xEF\xBB\xBF\xF1"); assert(k.binary); }                    // a UTF-8 mark on something that is not UTF-8
  { FileKind k = detect(std::string("\xFF\xFEh\0i\0\r\0\n\0", 10)); assert(k.encoding == Encoding::Utf16LE && k.bomSize == 2 && !k.binary && k.eol == Eol::CrLf); }
  { FileKind k = detect(std::string("\xFE\xFF\0h\0i\0\n", 8)); assert(k.encoding == Encoding::Utf16BE && !k.binary && k.eol == Eol::Lf); }
  { FileKind k = detect(std::string("\xFF\xFEh\0i", 5)); assert(k.binary); }       // odd length
  { FileKind k = detect(std::string("ab\0cd", 5)); assert(k.binary); }             // a NUL
  // the Encoding button: read as what the user says
  { FileKind k; assert(readAs("se\xC3\xB1or\r\n", Encoding::Latin1, k) && k.encoding == Encoding::Latin1 && k.eol == Eol::CrLf && k.bomSize == 0); }
  { FileKind k; assert(readAs("\xEF\xBB\xBFx", Encoding::Latin1, k) && k.encoding == Encoding::Latin1 && k.bomSize == 0); }      // the mark is three characters then
  { FileKind k; assert(readAs("\xEF\xBB\xBFx", Encoding::Utf8, k) && k.encoding == Encoding::Utf8Bom && k.bomSize == 3); }
  { FileKind k; k.eol = Eol::Cr; assert(!readAs("se\xF1or", Encoding::Utf8, k) && k.eol == Eol::Cr); }                          // refused, nothing changed
  { FileKind k; assert(!readAs(std::string("\xFF\xFEh\0", 4), Encoding::Latin1, k) && !readAs("x", Encoding::Utf16LE, k)); }
  assert(sameChoice(Encoding::Utf8Bom, Encoding::Utf8) && !sameChoice(Encoding::Latin1, Encoding::Utf8));
  { FileKind k = detect(std::string("\x7F" "ELF\x02\x01\x01\0\0\0", 10)); assert(k.binary); }
  { std::string png = "\x89PNG\r\n\x1A\n"; png += std::string("\0\0\0\rIHDR", 8); assert(detect(png).binary); }
  { std::string ctl(100, 'a'); for (int i = 0; i < 10; ++i) ctl[static_cast<size_t>(i * 7)] = '\x01'; assert(detect(ctl).binary); }       // 10 % control characters
  { std::string ok(100, 'a'); ok[5] = '\x01'; ok[50] = '\x1B'; ok[60] = '\t'; ok[70] = '\f'; assert(!detect(ok).binary); }       // the odd one is fine
  { FileKind k = detect("tab\there\x1B[0m\n"); assert(!k.binary); }               // escape sequences of a log file

  // mixed line endings are flagged (saving rewrites them), a uniform file is not
  assert(detect("a\r\nb\r\nc\nd").mixedEol && detect("a\nb\rc").mixedEol && detect("a\r\nb\rc\r\n").mixedEol);
  assert(!detect("a\nb\n").mixedEol && !detect("a\r\nb\r\n").mixedEol && !detect("a\rb\r").mixedEol && !detect("no line end").mixedEol);
  // UTF-16: every surrogate paired, no NUL (UTF-32 starts with the same mark) - anything else is not text
  { FileKind k = detect(std::string("\xFF\xFE\x3D\xD8\x00\xDE", 6)); assert(!k.binary && k.encoding == Encoding::Utf16LE); }     // U+1F600
  assert(detect(std::string("\xFF\xFE\x00\xD8\x41\x00", 6)).binary);       // high surrogate + 'A'
  assert(detect(std::string("\xFF\xFE\x00\xD8", 4)).binary);                // high surrogate at the end
  assert(detect(std::string("\xFF\xFE\x00\xDC\x41\x00", 6)).binary);       // lone low surrogate
  assert(detect(std::string("\xFF\xFE\x00\x00\x41\x00\x00\x00", 8)).binary);   // UTF-32 LE
  assert(detect(std::string("\xFE\xFF\xD8\x3D\xDE\x00", 6)).binary == false);
  assert(detect(std::string("\xFF\xFE" "a\0\r\0\n\0b\0\n\0", 12)).mixedEol);

  // --- line endings ---
  assert(withEol("a\nb\n", Eol::Lf) == "a\nb\n");
  assert(withEol("a\nb\n", Eol::CrLf) == "a\r\nb\r\n");
  assert(withEol("a\nb", Eol::Cr) == "a\rb");
  assert(withEol("", Eol::CrLf) == "");
  assert(toLf("a\r\nb\rc\nd") == "a\nb\nc\nd");
  assert(toLf("\r\n\r\n") == "\n\n" && toLf("\r") == "\n" && toLf("") == "");
  for (Eol e : { Eol::Lf, Eol::CrLf, Eol::Cr })
    for (const char * t : { "", "x", "a\nb", "a\n\nb\n", "\n", "end\n" })
    {
      const std::string file = withEol(t, e);
      assert(toLf(file) == t);                                   // open, save: the same bytes
      if (std::string(t).find('\n') != std::string::npos) assert(detect(file).eol == e);
    }
  assert(std::string(encodingName(Encoding::Latin1)) == "ISO-8859-1" && std::string(eolName(Eol::CrLf)) == "CR/LF");
  // the default encoding: only for what does not tell
  assert(detect("abc\n", Encoding::Latin1).encoding == Encoding::Latin1 && detect("", Encoding::Latin1).encoding == Encoding::Latin1);
  assert(detect("ma\xC3\xB1", Encoding::Latin1).encoding == Encoding::Utf8 && detect("ma\xF1", Encoding::Utf8).encoding == Encoding::Latin1);
  assert(detect("\xEF\xBB\xBF" "abc", Encoding::Latin1).encoding == Encoding::Utf8Bom);
  std::printf("editor logic: ok\n");
  // file colors: what can be read stays as it is, anything else can be read afterwards - on light, dark and colored backgrounds
  {
    using namespace panellogic;
    assert(contrast(0x000000, 0xFFFFFF) > 20.9 && contrast(0x123456, 0x123456) == 1.0);
    assert(readableOn(0x1060D0, 0xFFFFFF, 4.5) == 0x1060D0 && readableOn(0x000000, 0x1E1E1E, 4.5) != 0x000000);
    for (int background : { 0xFFFFFF, 0x1E1E1E, 0x000000, 0xFFF3A6, 0x808080, 0xB5D6FF })
      for (int color = 0; color <= 0xFFFFFF; color += 0x0F0D0B)
      {
        assert(contrast(readableOn(color, background, 4.5), background) >= 4.5);
        assert(contrast(dimmedOn(color, background), background) >= 3.0);
      }
  }
}

// The words bash makes of `cmd` (the first one, "ssh", replaced by a printer): what ssh would get.
static std::vector<std::string> bashWords(const std::string & cmd)
{
  std::string script = "w() { for a in \"$@\"; do printf '%s\\0' \"$a\"; done; }; " + std::string("w") + cmd.substr(3);
  std::string full = "bash -c " + terminallogic::shellQuote(script);
  std::vector<std::string> out; std::string cur;
  FILE * f = popen(full.c_str(), "r");
  assert(f);
  int c;
  while ((c = fgetc(f)) != EOF) { if (c == 0) { out.push_back(cur); cur.clear(); } else cur += char(c); }
  pclose(f);
  return out;
}

static void testTerminalLogic()
{
  using namespace terminallogic;
  SshTarget t; t.host = "example.com"; t.user = "me"; t.port = 2222;
  assert(sshCommand(t) == "ssh -p 2222 -- 'me@example.com'");
  { SshTarget f = t; f.gssapiDelegate = true; assert(sshCommand(f) == "ssh -p 2222 -- 'me@example.com'"); f.gssapi = true;
    assert(sshCommand(f) == "ssh -o GSSAPIAuthentication=yes -o GSSAPIDelegateCredentials=yes -p 2222 -- 'me@example.com'"); }
  { SshTarget f = t; f.agentForward = true; assert(sshCommand(f) == "ssh -o ForwardAgent=yes -p 2222 -- 'me@example.com'"); }
  { SshTarget f = t; f.ipVersion = 6; f.compression = true; assert(sshCommand(f) == "ssh -6 -C -p 2222 -- 'me@example.com'"); }
  { SshTarget f = t; f.proxyCommand = "nc '100%' 10.0.0.1 22"; const std::vector<std::string> w = bashWords(sshCommand(f)); assert(w[0] == "-o" && w[1] == "ProxyCommand=nc '100%%' 10.0.0.1 22"); }
  { SshTarget f = t; f.tunnel = true; f.tunnelHost = "j"; f.ipVersion = 4; const std::vector<std::string> w = bashWords(sshCommand(f)); assert(w[0] == "-o" && w[1] == "ProxyCommand=ssh -4 -p 22 -W %h:%p -- 'j'"); }
  // names that would be ssh options or shell commands: refused
  for (const char * bad : { "-oProxyCommand=touch x", "a;touch x", "a$(touch x)", "a`x`", "a b", "a'b", "a\"b", "a|b", "a%h", "" })
  {
    SshTarget b = t; b.host = bad; assert(sshCommand(b).empty());
    b = t; b.user = bad; assert(sshCommand(b).empty());
    b = t; b.tunnel = true; b.tunnelHost = std::string(bad).empty() ? "-x" : bad; assert(sshCommand(b).empty());
    b = t; b.tunnel = true; b.tunnelHost = "jump"; b.tunnelUser = std::string(bad).empty() ? "-x" : bad; assert(sshCommand(b).empty());
  }
  // names that are fine
  for (const char * ok : { "10.0.0.1", "::1", "[fe80::1]", "host-1.example_x", "servidor-ñ" })
  { SshTarget g = t; g.host = ok; assert(!sshCommand(g).empty()); }
  for (const char * ok : { "user@domain.com", "DOMAIN\\user", "a+b", "josé" })
  { SshTarget g = t; g.user = ok; assert(!sshCommand(g).empty()); }

  // a key path with '%': refused (ssh would expand it; the app passes a link instead)
  { SshTarget p = t; p.key = "/a%h/k"; assert(sshCommand(p).empty()); p = t; p.tunnel = true; p.tunnelHost = "j"; p.tunnelKey = "/a%h/k"; assert(sshCommand(p).empty()); }
  // a key path with everything nasty in it reaches ssh as one argument
  const std::string nasty = "/tmp/evil $(touch /tmp/pwned) `id` 'q' \"d\" ;x";
  SshTarget k = t; k.key = nasty;
  std::vector<std::string> w = bashWords(sshCommand(k));
  assert(w.size() == 8);
  assert(w[0] == "-i" && w[1] == nasty);
  assert(w[2] == "-o" && w[3] == "IdentitiesOnly=yes" && w[4] == "-p" && w[5] == "2222" && w[6] == "--" && w[7] == "me@example.com");

  // jump host without a key: -J
  SshTarget j = t; j.tunnel = true; j.tunnelHost = "jump.example.com"; j.tunnelUser = "ju"; j.tunnelPort = 2200;
  w = bashWords(sshCommand(j));
  assert(w.size() == 6 && w[0] == "-J" && w[1] == "ju@jump.example.com:2200");
  // ... with a key: a ProxyCommand. ssh gives it to sh -c after expanding its %-tokens: expand them
  // as ssh would and check what sh makes of it.
  j.tunnelKey = nasty;
  w = bashWords(sshCommand(j));
  assert(w.size() == 6 && w[0] == "-o" && w[1].rfind("ProxyCommand=", 0) == 0);
  std::string pc = w[1].substr(13), expanded;
  for (size_t i = 0; i < pc.size(); ++i)
  {
    if (pc[i] != '%') { expanded += pc[i]; continue; }
    char n = pc[++i];
    expanded += (n == '%') ? std::string("%") : (n == 'h') ? std::string("example.com") : (n == 'p') ? std::string("2222") : std::string("?");
  }
  w = bashWords(expanded);
  assert(w.size() == 10);
  assert(w[0] == "-i" && w[1] == nasty);
  assert(w[4] == "-p" && w[5] == "2200" && w[6] == "-W" && w[7] == "example.com:2222" && w[8] == "--" && w[9] == "ju@jump.example.com");
  // tunnel switched off: its fields are ignored
  j.tunnel = false; assert(sshCommand(j) == "ssh -p 2222 -- 'me@example.com'");
}

static void testSystemProxy()
{
  auto p = [](const char * text) { const proxylogic::HttpProxy x = proxylogic::parseHttpProxy(text); return x.found() ? x.host + " " + std::to_string(x.port) : std::string("-"); };
  assert(p("proxy.example:3128") == "proxy.example 3128");
  assert(p(" http://proxy.example:3128/ ") == "proxy.example 3128");
  assert(p("proxy.example") == "proxy.example 80");                                       // (WinSCP's port)
  assert(p("http://user:p%40ss:w@proxy.example:8080") == "proxy.example 8080");           // without the login
  assert(p("http://[::1]:8080") == "::1 8080" && p("fe80::1") == "fe80::1 80");
  assert(p("ftp=a:1;HTTP=b:2;https=c:3") == "b 2" && p("https=c:3") == "-" && p("a:1;http=b:2") == "a 1");      // (as WinSCP reads Windows' setting)
  for (const char * no : { "", "  ", "socks5://p:1080", "socks5h://p:1080", "https://p:443", "http://", ":3128", "p:0", "p:65536", "p:99999999999", "p:12x", "[::1", "[::1]x", "a b:80", "http=" })
    assert(p(no) == "-");
}

int main()
{
  testSystemProxy();
  siteTests();
  testPanelLogic();
  testKeepLogic();
  testScriptCode();
  testStartLogic();
  testTileLayout();
  testEditorLogic();
  testTerminalLogic();
  if (versionTests() != 0) return 1;
  //--- externaleditor: WinSCP's editor list ---
  {
    using namespace exteditor;
    assert(maskMatches("*.*", "README") && maskMatches("*.*", "a.txt"));
    assert(maskMatches("*.txt; *.HTML", "index.html") && !maskMatches("*.txt;*.html", "a.php"));
    assert(maskMatches("Makefile, *.c", "makefile") && maskMatches("a?c", "abc") && !maskMatches("a?c", "ac"));
    assert(!maskMatches("", "a.txt") && !maskMatches(" ; ", "a.txt"));
    std::vector<Editor> list(2);
    list[0].kind = External; list[0].command = "bbedit"; list[0].mask = "*.php;*.html";
    list[1].kind = Internal; list[1].mask = "*.*";
    assert(forFile(list, "x.php") == &list[0] && forFile(list, "notes.txt") == &list[1]);
    list[1].mask = "*.txt"; assert(forFile(list, "img.png") == nullptr);
    assert(splitCommand("  \"/Applications/My Editor.app\"  -n  !.! ") == std::vector<std::string>({ "/Applications/My Editor.app", "-n", "!.!" }));
    assert(splitCommand("\"a \\\" b\"") == std::vector<std::string>({ "a \" b" }));
    assert(splitCommand("x \"\"") == std::vector<std::string>({ "x", "" }));
    std::string prog; std::vector<std::string> args;
    // file appended when the command has no !.!
    assert(commandFor("wine \"C:\\Program Files\\Notepad++\\notepad++.exe\"", "/tmp/a b.txt", false, prog, args));
    assert(prog == "wine" && args == std::vector<std::string>({ "C:\\Program Files\\Notepad++\\notepad++.exe", "/tmp/a b.txt" }));
    // !.! replaced, also inside a word
    assert(commandFor("code --goto !.!:1", "/tmp/x.c", false, prog, args) && prog == "code" && args == std::vector<std::string>({ "--goto", "/tmp/x.c:1" }));
    // a macOS application bundle: open -a, in the running application
    assert(commandFor(quoteIfNeeded("/Applications/BBEdit.app/"), "/tmp/f.php", true, prog, args));
    assert(prog == "open" && args == std::vector<std::string>({ "-a", "/Applications/BBEdit.app", "/tmp/f.php" }));
    assert(commandFor("/opt/My.app", "/tmp/f", false, prog, args) && prog == "/opt/My.app");   // not on Linux
    std::string err; assert(!commandFor("   ", "/tmp/f", true, prog, args, &err) && !err.empty());
    assert(quoteIfNeeded("/a b/\"c\"") == "\"/a b/\\\"c\\\"\"" && quoteIfNeeded("/usr/bin/vi") == "/usr/bin/vi");
    assert(splitCommand(quoteIfNeeded("/a b/\"c\"")) == std::vector<std::string>({ "/a b/\"c\"" }));
    assert(describe(Editor()) == "Internal editor");
  }

  //--- launcherenv: the AppImage's saved variables come back (and only those) ---
  {
    setenv("LD_LIBRARY_PATH", "/bundle/usr/lib:/opt/my lib", 1);
    setenv("FREESCP_SAVED_LD_LIBRARY_PATH", "1:/opt/my lib", 1);
    setenv("QT_PLUGIN_PATH", "/bundle/usr/plugins", 1);
    setenv("FREESCP_SAVED_QT_PLUGIN_PATH", "0:", 1);
    unsetenv("QT_QPA_PLATFORM_PLUGIN_PATH"); unsetenv("FREESCP_SAVED_QT_QPA_PLATFORM_PLUGIN_PATH");
    assert(launcherenv::restore() == 2);
    assert(std::string(getenv("LD_LIBRARY_PATH")) == "/opt/my lib");
    assert(getenv("QT_PLUGIN_PATH") == nullptr);
    assert(getenv("FREESCP_SAVED_LD_LIBRARY_PATH") == nullptr && getenv("FREESCP_SAVED_QT_PLUGIN_PATH") == nullptr);
    setenv("LD_LIBRARY_PATH", "/mine", 1);
    assert(launcherenv::restore() == 0);                  // not an AppImage: nothing changes
    assert(std::string(getenv("LD_LIBRARY_PATH")) == "/mine");
    setenv("FREESCP_SAVED_LD_LIBRARY_PATH", "1:", 1);     // was set, empty
    assert(launcherenv::restore() == 1 && std::string(getenv("LD_LIBRARY_PATH")).empty());
    unsetenv("LD_LIBRARY_PATH");
  }
  //--- splitLines ---
  {
    bool crlf = true;
    assert(textdiff::splitLines("", &crlf).empty() && !crlf);
    assert(textdiff::splitLines("a\nb\n") == L({ "a", "b" }));
    assert(textdiff::splitLines("a\nb") == L({ "a", "b" }));          // no final newline
    assert(textdiff::splitLines("a\n\nb\n") == L({ "a", "", "b" }));   // empty line kept
    assert(textdiff::splitLines("\n") == L({ "" }));
    assert(textdiff::splitLines("a\r\nb\r\n", &crlf) == L({ "a", "b" }) && crlf);
    assert(textdiff::splitLines("a\rb\n") == L({ "a\rb" }));           // a lone CR is not a line break
  }

  //--- diff shapes ---
  {
    auto a = L({ "one", "two", "three" });
    assert(shape(textdiff::diff(a, a)) == "===");
    assert(textdiff::countBlocks(textdiff::diff(a, a)) == 0);
    assert(shape(textdiff::diff({}, {})) == "");
    assert(shape(textdiff::diff(a, {})) == "<<<");
    assert(shape(textdiff::diff({}, a)) == ">>>");

    auto b = L({ "one", "TWO", "three" });
    auto r = textdiff::diff(a, b);
    assert(shape(r) == "=~=" && r[1].left == 1 && r[1].right == 1 && textdiff::countBlocks(r) == 1);

    assert(shape(textdiff::diff(L({ "a", "b", "c" }), L({ "a", "c" }))) == "=<=");            // line removed
    assert(shape(textdiff::diff(L({ "a", "c" }), L({ "a", "b", "c" }))) == "=>=");            // line added
    assert(shape(textdiff::diff(L({ "a", "b" }), L({ "x", "a", "b" }))) == ">==");            // added at the top
    assert(shape(textdiff::diff(L({ "a", "b" }), L({ "a", "b", "x", "y" }))) == "==>>");      // added at the end
    // a changed block with more lines on one side: pairs first, then the surplus
    assert(shape(textdiff::diff(L({ "a", "1", "2", "3", "z" }), L({ "a", "X", "z" }))) == "=~<<=");
    assert(shape(textdiff::diff(L({ "a", "X", "z" }), L({ "a", "1", "2", "3", "z" }))) == "=~>>=");
    // two separate blocks
    auto two = textdiff::diff(L({ "a", "b", "c", "d", "e" }), L({ "a", "B", "c", "d", "E" }));
    assert(shape(two) == "=~==~" && textdiff::countBlocks(two) == 2);
    // repeated lines (no unique anchors): still a minimal, consistent result
    auto rep = textdiff::diff(L({ "x", "x", "x" }), L({ "x", "x" }));
    assert(shape(rep).size() == 3 && textdiff::countBlocks(rep) == 1);
    checkConsistent(L({ "x", "x", "x" }), L({ "x", "x" }), rep);
    // a moved block shows as remove + add, never as "same" out of order
    auto mv = textdiff::diff(L({ "A", "B", "1", "2" }), L({ "1", "2", "A", "B" }));
    checkConsistent(L({ "A", "B", "1", "2" }), L({ "1", "2", "A", "B" }), mv);
  }

  //--- options ---
  {
    textdiff::Options o;
    assert(shape(textdiff::diff(L({ "a\r", "b" }), L({ "a", "b" }), o)) == "==");             // CR ignored by default
    o.ignoreLineEndings = false;
    assert(shape(textdiff::diff(L({ "a\r", "b" }), L({ "a", "b" }), o)) == "~=");
    textdiff::Options sp; sp.ignoreTrailingSpace = true;
    assert(shape(textdiff::diff(L({ "a  ", "b\t" }), L({ "a", "b" }), sp)) == "==");
    assert(shape(textdiff::diff(L({ "a  " }), L({ "a" }))) == "~");
    textdiff::Options ic; ic.ignoreCase = true;
    assert(shape(textdiff::diff(L({ "Hello" }), L({ "hELLO" }), ic)) == "=");
  }

  //--- randomized: consistency + applying the diff to the left side yields the right side ---
  {
    std::mt19937 gen(12345);
    for (int round = 0; round < 300; ++round)
    {
      std::vector<std::string> a, b;
      int n = (int)(gen() % 60);
      for (int i = 0; i < n; ++i) a.push_back("line" + std::to_string(gen() % 12));   // many duplicates on purpose
      b = a;
      int edits = (int)(gen() % 8);
      for (int e = 0; e < edits; ++e)
      {
        int kind = (int)(gen() % 3);
        size_t pos = b.empty() ? 0 : gen() % (b.size() + 1);
        if (kind == 0) b.insert(b.begin() + (long)pos, "new" + std::to_string(gen() % 5));
        else if (kind == 1 && !b.empty()) b.erase(b.begin() + (long)(pos % b.size()));
        else if (!b.empty()) b[pos % b.size()] = "chg" + std::to_string(gen() % 5);
      }
      auto rows = textdiff::diff(a, b);
      checkConsistent(a, b, rows);
      std::vector<std::string> rebuilt;
      for (const Row & r : rows) if (r.right >= 0) rebuilt.push_back(r.kind == Row::Same ? a[(size_t)r.left] : b[(size_t)r.right]);
      assert(rebuilt == b);
      if (a == b) assert(textdiff::countBlocks(rows) == 0); else assert(textdiff::countBlocks(rows) >= 1);
    }
  }

  //--- large inputs stay fast and bounded (anchors, then the "one block" fallback) ---
  {
    std::vector<std::string> a, b;
    for (int i = 0; i < 200000; ++i) a.push_back("row " + std::to_string(i));
    b = a; b[100000] = "changed"; b.insert(b.begin() + 50, "inserted");
    auto rows = textdiff::diff(a, b);
    checkConsistent(a, b, rows);
    assert(textdiff::countBlocks(rows) == 2);
    std::vector<std::string> x(3000, "same"), y(3001, "other");     // no anchors, 9M cells: fallback block
    auto big = textdiff::diff(x, y);
    checkConsistent(x, y, big);
    assert(textdiff::countBlocks(big) == 1);
  }

  //--- looksBinary ---
  assert(!textdiff::looksBinary("plain text\n"));
  assert(textdiff::looksBinary(std::string("ab\0cd", 5)));
  assert(!textdiff::looksBinary(""));

  //--- Compare Directories ---
  {
    std::vector<engine::DirEntry> left = { D(".."), D("docs"), F("same.txt", 10, 1000), F("newer-left.txt", 10, 2000),
                                           F("older-left.txt", 10, 500), F("only-left.txt", 1, 1), F("size.bin", 5, 1000) };
    left[0].isParent = true;
    std::vector<engine::DirEntry> right = { D("docs"), D("only-right-dir"), F("same.txt", 10, 1000), F("newer-left.txt", 10, 1500),
                                            F("older-left.txt", 10, 900), F("only-right.txt", 1, 1), F("size.bin", 7, 1000) };
    CompareCriteria byTime;                                   // the default: time only
    CompareResult r = compareDirectories(left, right, byTime);
    assert(J(r.left) == "newer-left.txt,only-left.txt,");     // missing on the right, or newer here
    assert(J(r.right) == "older-left.txt,only-right.txt,");   // never directories
    CompareCriteria bySize; bySize.byTime = false; bySize.bySize = true;
    r = compareDirectories(left, right, bySize);
    assert(J(r.left) == "only-left.txt,size.bin,");
    assert(J(r.right) == "only-right.txt,size.bin,");
    CompareCriteria both; both.bySize = true;
    r = compareDirectories(left, right, both);
    assert(J(r.left) == "newer-left.txt,only-left.txt,size.bin,");
    assert(J(r.right) == "older-left.txt,only-right.txt,size.bin,");
    CompareCriteria none; none.byTime = false;                // only existence
    r = compareDirectories(left, right, none);
    assert(J(r.left) == "only-left.txt," && J(r.right) == "only-right.txt,");
    // identical listings: nothing marked
    r = compareDirectories(left, left, both);
    assert(r.left.empty() && r.right.empty());
    // a directory with the same name as a file is not a counterpart
    r = compareDirectories({ F("x", 1, 1) }, { D("x") }, byTime);
    assert(J(r.left) == "x," && r.right.empty());
    // precision: one side only knows minutes -> 12:00:05 is not newer than 12:00
    r = compareDirectories({ F("a", 1, 43205) }, { F("a", 1, 43200, false) }, byTime);
    assert(r.left.empty() && r.right.empty());
    r = compareDirectories({ F("a", 1, 43265) }, { F("a", 1, 43200, false) }, byTime);   // a minute later: newer
    assert(J(r.left) == "a,");
    // unknown time on either side: not "newer"
    r = compareDirectories({ F("a", 1, 500) }, { F("a", 1, 0) }, byTime);
    assert(r.left.empty() && r.right.empty());
    // names are compared exactly (a remote file system is case sensitive)
    r = compareDirectories({ F("Readme", 1, 1) }, { F("readme", 1, 1) }, byTime);
    assert(J(r.left) == "Readme," && J(r.right) == "readme,");
  }

  // dragfiles: files get their place when they are complete, and never replace anything
  {
    namespace fs = std::filesystem;
    using namespace dragfiles;
    assert(numbered("a.txt", 1, false) == "a.txt" && numbered("a.txt", 2, false) == "a 2.txt" && numbered("a.b", 3, true) == "a.b 3");
    assert(numbered(".profile", 2, false) == ".profile 2" && numbered("plain", 2, false) == "plain 2");
    char t[] = "/tmp/fsc-logic-XXXXXX";
    const std::string base = ::mkdtemp(t);
    auto write = [](const std::string & p, const char * x) { std::ofstream(p) << x; };
    auto read = [](const std::string & p) { std::ifstream f(p); std::stringstream s; s << f.rdbuf(); return s.str(); };
    std::string e;
    write(base + "/x.txt", "old");
    std::string st = stagingIn(base, e);
    struct stat m; assert(!st.empty() && ::stat(st.c_str(), &m) == 0 && (m.st_mode & 077) == 0);
    assert(arrived(st).empty());
    write(st + "/x.txt", "new");
    assert(arrived(st) == st + "/x.txt");
    assert(place(st + "/x.txt", base, "x.txt", e) == "x 2.txt" && read(base + "/x.txt") == "old" && read(base + "/x 2.txt") == "new");
    // a link that leads nowhere takes the name as well; so does an empty directory
    fs::create_symlink("nowhere", base + "/l"); write(st + "/l", "new");
    assert(place(st + "/l", base, "l", e) == "l 2" && fs::is_symlink(base + "/l"));
    fs::create_directory(base + "/d"); fs::create_directories(st + "/d/sub");
    assert(!holdsFiles(st + "/d"));
    write(st + "/d/sub/f", "f");
    assert(holdsFiles(st + "/d"));
    assert(place(st + "/d", base, "d", e) == "d 2" && fs::is_empty(base + "/d") && read(base + "/d 2/sub/f") == "f");
    write(st + "/y", "y");
    assert(place(st + "/y", base + "/missing", "y", e).empty() && !e.empty() && read(st + "/y") == "y");
    discard(st); assert(!present(st)); discard(""); assert(stagingIn(base + "/missing", e).empty());
    fs::remove_all(base);
  }
  // queuerun: the Dock icon and the notification
  {
    QueueRun r;
    const auto english = [](const std::string & text, int n) { return std::string(text).replace(text.find("%1"), 2, std::to_string(n)); };
    assert(r.percent() == 0 && r.unfinished() == 0 && r.summary(english).empty());
    r.add(1, true); r.add(2, true); r.add(-1, false);
    r.progress(1, 50); r.progress(2, 400); r.progress(9, 10); r.state(9, QueueRun::Done);
    assert(r.unfinished() == 3 && r.percent() == 50);
    r.state(1, QueueRun::Done); r.state(-1, QueueRun::Failed); r.state(2, QueueRun::Cancelled);
    assert(r.unfinished() == 0 && r.percent() == 100 && r.summary(english) == "1 item transferred.");       // what an editor saves is not counted
    r.state(2, QueueRun::Failed);
    assert(r.summary(english) == "1 item transferred, 1 failed.");
    r.state(1, QueueRun::Failed);
    assert(r.summary(english) == "0 items transferred, 2 failed.");
    r.state(1, QueueRun::Skipped); r.state(2, QueueRun::Done);          // left out by the transfer settings: ended, too
    assert(r.unfinished() == 0 && r.summary(english) == "1 item transferred, 1 skipped.");
    r.state(1, QueueRun::Cancelled); r.state(2, QueueRun::Cancelled);
    assert(r.summary(english).empty());
  }

  // urllogic: session URLs from outside
  {
    using namespace urllogic;
    assert(withoutSettings("sftp://user;x-hostname=evil.test@bank.example/dir;x/") == "sftp://user@bank.example/dir;x/");
    assert(withoutSettings("sftp://u:p;fingerprint=a;x-b=c@h:22/") == "sftp://u:p@h:22/");
    assert(withoutSettings("sftp://h/a;b@c") == "sftp://h/a;b@c" && withoutSettings("sftp://u@h") == "sftp://u@h" && withoutSettings("sftp://;x-a=b@h/") == "sftp://@h/");
    assert(isSessionUrl("sftp://h") && isSessionUrl("SFTP://h") && isSessionUrl("winscp-s3://h/") && isSessionUrl("winscp-https://h/"));
    for (const char * no : { "", "sftp:h", "http://h/", "https://h/", "file:///etc/passwd", "javascript:alert(1)//", "ssh://h", "-platform", "x sftp://h", "sftps://h", "://h" }) assert(!isSessionUrl(no));
    for (const char * ok : { "sftp://u:p%40@h:22/dir/", "ftp://h", "sftp://u@[::1]:22/", "dav://ñ@h/a%20b/%F0%9F%91%A8%E2%80%8D%F0%9F%91%A9.txt", "sftp://u;x-name=1@h/;save", "sftp://dom%5Cu@h" }) assert(problem(ok).empty());
    // control characters, escaped or not; what is no UTF-8; invisible and right-to-left characters in the names; no host or a strange one
    for (const char * bad : { "sftp://u@h/a%0Ab", "sftp://u@h/a%00b", "sftp://h%00.example.com/", "sftp://u%1B[2J@h/", "sftp://u@h/\x01", "sftp://u@h/%7F", "sftp://u@h/%C2%85", "sftp://u@h/%FF", "sftp://u@h/%C0%AF",
                              "sftp://u@h/%E2%82", "sftp://u@h/%ED%A0%80", "sftp://u@h/%E2%80%A8", "sftp://u%E2%80%AE@h/", "sftp://exam%E2%80%8Bple.com/", "sftp://%EF%BB%BFh/", "sftp://", "sftp:///etc", "sftp://u@/x", "sftp://u@:22/",
                              "sftp://-oProxyCommand=x/", "sftp://a%20b/", "sftp://a%2Fb/", "sftp://a%24(x)/", "sftp://a%60x%60/", "http://h/", "" }) assert(!problem(bad).empty());
    assert(!problem("sftp://" + std::string(300, 'a') + "/").empty() && !problem("sftp://h/" + std::string(9000, 'a')).empty() && problem("sftp://h/" + std::string(8000, 'a')).empty());
    assert(problem("https://h/dav/", true).empty() && !problem("https://h%0A/", true).empty() && !problem("text", true).empty());
    assert(fromArguments({ "--x", "file", "sftp://a", "ftp://b" }) == "sftp://a" && fromArguments({ "a" }).empty() && fromArguments({}).empty());
    assert(decoded("%41%zz%4") == "A%zz%4");
    assert(desktopExec("/opt/My App/x") == "\"/opt/My App/x\"" && desktopExec("/a%b$c`d\"e\\f") == "\"/a%%b\\\\$c\\\\`d\\\\\"e\\\\\\\\f\"");
    assert(desktopMimeTypes().find("x-scheme-handler/sftp;") == 0 && desktopMimeTypes().find("x-scheme-handler/winscp-ftp;") != std::string::npos);
  }

  // agentkeys: the agent's answer
  {
    using namespace agentkeys;
    auto str = [](const std::string & s) { std::string r; for (int i = 3; i >= 0; --i) r += (char)((s.size() >> (8 * i)) & 0xFF); return r + s; };
    const std::string ed = str("ssh-ed25519") + str(std::string(32, 'k')), cert = str("ssh-ed25519-cert-v01@openssh.com") + str("x");
    auto answer = [&](char count, const std::string & rest) { return str(std::string("\x0C\0\0\0", 4) + count + rest); };
    std::vector<Key> k;
    assert(parse(answer(2, str(ed) + str("me@home\n") + str(cert) + str("c")), k) && k.size() == 1 && k[0].algorithm == "ssh-ed25519" && k[0].blob == ed && k[0].comment == "me@home ");
    assert(parse(answer(0, ""), k) && k.empty());
    for (const std::string & bad : { std::string(), str(std::string(1, 5)), answer(1, ""), answer(1, str(ed)), answer(2, str(ed) + str("a")), answer(1, std::string("\xFF\xFF\xFF\xFF", 4) + ed), std::string("HTTP/1.1 400 Bad"), answer(1, str(ed) + str("a")).substr(0, 20) })
      assert(!parse(bad, k) && k.empty());
    assert(parse(answer(1, str("abc") + str("a")), k) && k.empty() && parse(answer(1, str(str("a b\n") + "x") + str("a")), k) && k.empty());
    assert(fileName({ "", "", "/Users/me/.ssh/id_ed25519" }, "12ab") == "id_ed25519-12ab.pub" && fileName({ "", "", "../../x/" }, "1") == "key-1.pub" && fileName({ "", "", "-a b\\c%$" }, "1") == "a_b_c__-1.pub"
           && fileName({ "", "", ".." }, "1") == "key-1.pub" && fileName({ "", "", "me@home" }, "1") == "me@home-1.pub" && fileName({ "", "", std::string(300, 'a') }, "1").size() == 66);
  }

  // helppages: only the page is in the address
  {
    using helppages::url;
    assert(url("login") == "https://winscp.net/eng/docs/ui_login" && url("preferences", "Security") == "https://winscp.net/eng/docs/ui_pref_security" && url("preferences", "Languages") == "https://winscp.net/eng/docs/ui_preferences"
           && url("advanced", "Security") == "https://winscp.net/eng/docs/ui_login_advanced" && url("advanced", "TLS/SSL") == "https://winscp.net/eng/docs/ui_login_tls" && url("copy", "x") == "https://winscp.net/eng/docs/ui_copy");
    assert(url("cloudstorage").empty() && url("").empty());
    for (const helppages::Page & p : helppages::kPages) for (const char * c = p.keyword; *c; ++c) assert((*c >= 'a' && *c <= 'z') || (*c >= '0' && *c <= '9') || *c == '_');
  }

  // extensionlogic: reading an extension, and its command
  {
    using namespace extensionlogic;
    assert(idOf("Sum.WinSCPextension.sh") == "Sum" && idOf("a b.winscpEXTENSION") == "a b" && idOf("x.WinSCPextensions").empty() && idOf(".WinSCPextension").empty() && idOf("x.sh").empty());
    auto words = [](std::string s) { std::string r, w; while (cutToken(s, w)) r += "<" + w + ">"; return r; };
    assert(words("a \"b c\" \"\" \"say \"\"x\"\"\" d") == "<a><b c><><say \"x\"><d>" && words(" \t ").empty() && words("-x=\"a b\"c") == "<-x=a bc>");

    Extension e;
    const std::string text = "\xEF\xBB\xBF#!/bin/sh\r\n# @name &Compare ^\r\n#   Files...\r\n# @command sh \"%EXTENSION_PATH%\" %Mode% \"%Out%\" %Pause% !&\r\n# @side Local\r\n# @flag RemoteFiles\r\n# @flag ShowResultsInMsgBox\r\n"
      "# @description What it does\r\n# @require WinSCP 6.5\r\n# @shortcut Ctrl+Alt+S\r\n# @homepage https://example.com/\r\n# @unknown thing\r\n# @option - -config group \"Main\"\r\n"
      "# @option Mode -config dropdownlist \"&Mode:\" \"-fast\" \"-fast=Quick one\" -slow=Slow\r\n# @option Out -run -site textbox \"Out:\" \"!/\"\r\n# @option Pause -config -run pausecheckbox\r\n# @option Later -config slider \"x\"\r\n\r\n"
      "echo run\r\n# @name Not any more\r\n";
    assert(parse(text, e).kind == Problem::None);
    assert(e.name == "&Compare Files..." && e.command == "sh \"%EXTENSION_PATH%\" %Mode% \"%Out%\" %Pause% !&" && e.local && e.remoteFiles && e.messageResults && !e.copyResults && e.description == "What it does" && e.shortcut == "Ctrl+Alt+S");
    assert(e.require.size() == 1 && e.require[0].first == "winscp" && e.require[0].second == "6.5" && e.options.size() == 5 && e.any(Option::Run) && e.any(Option::Site));
    assert(e.options[0].kind == Option::Group && e.options[1].params.size() == 2 && entry(e.options[1].params[0]).second == "Quick one" && e.options[2].flags == (Option::Run | Option::Site) && e.options[3].pause && e.options[3].byDefault == "-pause" && e.options[4].kind == Option::Unknown);
    auto problem = [&](const std::string & s) { const Problem p = parse(s, e); return std::to_string((int)p.kind) + p.value + p.directive; };
    assert(problem("echo hello") == "1" && problem("# nothing here\n") == "1" && problem("# @command x") == "3@name" && problem("# @name x\n") == "3@command" && problem("") == "1");
    assert(problem("// @name x\n; @side Both") == "2Both@side" && problem("rem @flag Fast") == "2Fast@flag" && problem("@option X label \"a\"") == "2X label \"a\"@option" && problem("@option - textbox \"a\"") == "2- textbox \"a\"@option" && problem("@option X -fast textbox \"a\"")[0] == '2');
    assert(problem("@name x\n@command y ^\nz") == "0" && e.command == "y");

    assert(versionEnough("6.5.3", "6.5") && versionEnough("6.5", "6.5.0") && !versionEnough("6.5.3", "6.10") && !versionEnough("", "1") && versionEnough("7", ""));

    // the command: what the extension brings is its script; anything else is assigned to a variable before it
    parse(text, e);
    auto with = [&](std::map<std::string, std::string> m, bool foreign = false) { return expand(e, "/a b/$x!.sh", [m, foreign](const Option & o, Value & v) { const auto i = m.find(o.id); if (i == m.end()) return false; v = { i->second, foreign }; return true; }); };
    const std::string own = "FREESCP_OPTION_1='/a b/$x'\"$(printf '\\041')\"'.sh'; ";
    assert(with({}) == own + "sh \"${FREESCP_OPTION_1}\" -fast \"!/\" -pause !&");
    assert(with({ { "Mode", "-slow" }, { "Out", "a'b!" }, { "Pause", "" } }) == own + "FREESCP_OPTION_2='a'\\''b'\"$(printf '\\041')\"''; sh \"${FREESCP_OPTION_1}\" -slow \"${FREESCP_OPTION_2}\"  !&");
    assert(with({ { "Out", "%Mode%" } }).find("='%Mode%'; ") != std::string::npos);
    e.command = "%Out%"; e.options[2].byDefault = "$(x)"; assert(with({ { "Out", "$(x)" } }) == "$(x)" && with({ { "Out", "$(x)" } }, true) == "FREESCP_OPTION_1='$(x)'; \"${FREESCP_OPTION_1}\"");
    e.command = "!`a \"%EXTENSION_PATH%\"` !! !?What's %Nothing%?x! '%Out%'"; assert(with({ { "Out", "1" } }) == "FREESCP_OPTION_1='1'; !`a \"%EXTENSION_PATH%\"` !! !?What's %Nothing%?x! ''\"${FREESCP_OPTION_1}\"''");
    assert(expand(e, "/p/x.sh", [](const Option &, Value &) { return false; }).find("!`a \"/p/x.sh\"` ") == 0);
    assert(optionKey("Sum", e.options[2], "me@host:22") == "Sum/Out/me@host:22" && optionKey("Sum", e.options[3], "me@host") == "Sum/Pause");
    // ...read by a shell, wherever the option is: always the text, never run
    auto shell = [](std::string cmd) { std::string got; for (size_t i; (i = cmd.find("!!")) != std::string::npos;) cmd.erase(i, 1); FILE * p = popen(cmd.c_str(), "r"); assert(p != nullptr); for (int c; (c = fgetc(p)) != EOF;) got += (char)c; assert(pclose(p) == 0); return got; };
    e.options[2].byDefault.clear();
    for (const std::string & nasty : { std::string("$(echo no) `echo no` $HOME \"q\" 'r' \\ ;echo no & * ? [a] {a,b} ~ #c | < > (x) ! %Mode%"), std::string("a'&echo no&'"), std::string("a`&echo no&#"), std::string("a\"&echo no&\""), std::string("a)&echo no&(") })
    {
      for (const char * place : { "printf '%s' \"%Out%\"", "printf '%s' '%Out%'", "printf '%s' \"$(printf '%s' '%Out%')\"", "printf '%s' \"$(printf '%s' \"%Out%\")\"", "printf '%s' \"`printf '%s' '%Out%'`\"", "printf '%s' \"$(echo \"$(printf '%s' \"%Out%\")\")\"", "(printf '%s' \"%Out%\")", "echo \"it's\" > /dev/null; printf '%s' \"%Out%\"" })
      { e.command = place; assert(shell(with({ { "Out", nasty } })) == nasty); }
      e.command = "printf '%s|' %Out%"; assert(shell(with({ { "Out", nasty } }, true)) == nasty + "|" && shell(with({ { "Out", nasty } })).find("no") == (nasty.find("no")));
    }
    e.command = "printf '<%s>' %Out%"; assert(shell(with({ { "Out", "-a -b" } })) == "<-a><-b>" && shell(with({ { "Out", "a b" } }, true)) == "<a b>");
    for (const char * c : { "echo !`basename '%M%'`", "echo !?Which %M%?\?! x", "echo !?W?%M%!" }) { const std::string s = std::string("@name x\n@option M textbox \"m\"\n@command ") + c; assert(parse(s, e).kind == Problem::BadValue); }
    assert(parse("@name x\n@option M textbox \"m\"\n@command echo !!`basename \"%M%\"` !?a?b! !?Pattern! \"%M%\" !?Other?def!", e).kind == Problem::None);
    assert(keepsPatterns("!P") && keepsPatterns("x!s") && keepsPatterns("!e") && keepsPatterns("!?a?b!") && keepsPatterns("!`x`") && !keepsPatterns("!/") && !keepsPatterns("!!P") && !keepsPatterns("a!") && !keepsPatterns("!@!U"));
    assert(shortcutAllowed("Ctrl+Alt+Y") && shortcutAllowed("Ctrl+5") && shortcutAllowed("Shift+Alt+A") && !shortcutAllowed("F5") && !shortcutAllowed("Ctrl+C") && !shortcutAllowed("A") && !shortcutAllowed("") && !shortcutAllowed("Ctrl+Del") && !shortcutAllowed("Ctrl+Alt+Y, A"));
  }

  std::printf("ui logic: all assertions passed\n");
  return 0;
}
