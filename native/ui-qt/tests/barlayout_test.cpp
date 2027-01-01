// Where the toolbars are (barlayout.h).
#undef NDEBUG
#include "../barlayout.h"
#include <cassert>
#include <cstdio>
#include <random>

using namespace barlayout;

static const Layout kStandard = parse("top=commands,preferences,transfer;session;sort|bottom=hotkeys|left=left/path,left/history;left/file");
static QString after(const QString & from, const QString & bar, const QString & dock, const QString & neighbour, Target::Where where)
{
  Layout l = parse(from); Target t; t.dock = dock; t.neighbour = neighbour; t.where = where;
  return move(l, bar, t) ? text(l) : QString("no");
}
static QString merge(const QString & stored) { return text(merged(parse(stored), kStandard)); }

int main()
{
  const QString S = text(kStandard);
  assert(S == "top=commands,preferences,transfer;session;sort|bottom=hotkeys|left=left/path,left/history;left/file");
  // stored text of any kind: every toolbar once, in a dock where it can be
  assert(merge("") == S && merge(S) == S && merge("|||;;,=") == S && merge("nonsense") == S);
  assert(merge("top=sort;commands,preferences,transfer;session|bottom=hotkeys|left=left/file;left/path,left/history") == "top=sort;commands,preferences,transfer;session|bottom=hotkeys|left=left/file;left/path,left/history");
  assert(merge("top=sort,sort,unknown;sort|elsewhere=commands") == "top=commands,preferences,transfer;session;sort|bottom=hotkeys|left=left/path,left/history;left/file");
  // a toolbar that was not known when it was stored: beside those it stands beside
  assert(merge("top=session;commands,transfer;sort|bottom=hotkeys|left=left/file;left/path") == "top=session;commands,preferences,transfer;sort|bottom=hotkeys|left=left/file;left/path,left/history");
  assert(merge("top=transfer;session;sort|bottom=commands,hotkeys") == "top=transfer;session;sort|bottom=commands,preferences,hotkeys|left=left/path,left/history;left/file");
  assert(merge("top=preferences,transfer|bottom=session") == "top=commands,preferences,transfer;sort|bottom=hotkeys;session|left=left/path,left/history;left/file");
  // a panel's toolbar outside that panel, and the other way round
  assert(merge("top=left/path,commands,preferences,transfer|left=sort,left/file") == "top=commands,preferences,transfer;session;sort|bottom=hotkeys|left=left/path,left/history;left/file");
  // moving
  assert(after(S, "transfer", "top", "commands", Target::Before) == "top=transfer,commands,preferences;session;sort|bottom=hotkeys|left=left/path,left/history;left/file");
  assert(after(S, "sort", "top", "transfer", Target::After) == "top=commands,preferences,transfer,sort;session|bottom=hotkeys|left=left/path,left/history;left/file");
  assert(after(S, "preferences", "top", "commands", Target::Above) == "top=preferences;commands,transfer;session;sort|bottom=hotkeys|left=left/path,left/history;left/file");
  assert(after(S, "commands", "top", "commands", Target::Below) == "top=preferences,transfer;commands;session;sort|bottom=hotkeys|left=left/path,left/history;left/file");
  assert(after(S, "session", "bottom", "hotkeys", Target::Below) == "top=commands,preferences,transfer;sort|bottom=hotkeys;session|left=left/path,left/history;left/file");
  assert(after(S, "hotkeys", "top", "sort", Target::After) == "top=commands,preferences,transfer;session;sort,hotkeys|bottom=|left=left/path,left/history;left/file");
  assert(after("top=a|bottom=", "a", "bottom", "", Target::Before) == "top=|bottom=a");
  assert(text(parse("top=|bottom=a")) == "top=|bottom=a");
  // where nothing would change, or where it cannot be
  assert(after(S, "commands", "top", "preferences", Target::Before) == "no" && after(S, "commands", "top", "commands", Target::After) == "no" && after(S, "sort", "top", "session", Target::Below) == "no");
  assert(after(S, "left/file", "top", "sort", Target::After) == "no" && after(S, "sort", "left", "left/file", Target::After) == "no" && after(S, "sort", "right", "", Target::Before) == "no" && after(S, "nothing", "top", "sort", Target::After) == "no");
  // whatever is done, none is lost and none is there twice; and what is stored is read again as it was
  std::mt19937 rnd(3); Layout l = kStandard;
  QStringList all; for (const Dock & d : kStandard) for (const QStringList & x : d.lines) all << x; all.sort();
  int moved = 0;
  for (int i = 0; i < 20000; ++i)
  {
    Target t; const Dock & d = l[int(rnd() % unsigned(l.size()))]; t.dock = d.name; t.where = static_cast<Target::Where>(rnd() % 4);
    if (!d.lines.isEmpty()) { const QStringList & x = d.lines[int(rnd() % unsigned(d.lines.size()))]; t.neighbour = x[int(rnd() % unsigned(x.size()))]; }
    if (move(l, all[int(rnd() % unsigned(all.size()))], t)) ++moved;
    QStringList now; for (const Dock & k : l) for (const QStringList & x : k.lines) { assert(!x.isEmpty()); now << x; } now.sort();
    assert(now == all && merged(parse(text(l)), kStandard) == l);
  }
  assert(moved > 5000);
  printf("toolbar layout: all assertions passed, %d random moves\n", moved);
  return 0;
}
