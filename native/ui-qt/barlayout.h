//---------------------------------------------------------------------------
// barlayout.h - where the toolbars are: in which dock (the top or the bottom of the window, the top of a panel), in which line of it and in
// what order. Also of those that are hidden: they come back where they were. (No widgets here: toolbars.cpp puts them there.)
//
// As text, in the settings (WinSCP: ToolbarsLayout):  top=commands,preferences,transfer;session;sort|bottom=hotkeys|left=left/path,left/history
//---------------------------------------------------------------------------
#ifndef WINSCP_UIQT_BARLAYOUT_H
#define WINSCP_UIQT_BARLAYOUT_H

#include <QList>
#include <QString>
#include <QStringList>

namespace barlayout {

struct Dock { QString name; QList<QStringList> lines; bool operator==(const Dock & o) const { return name == o.name && lines == o.lines; } };
using Layout = QList<Dock>;

// Beside another toolbar, or in a line of its own above or below that one's. No neighbour: a line of its own in a dock where nothing is.
struct Target { enum Where { Before, After, Above, Below }; QString dock, neighbour; Where where = Before; };

// A panel's toolbars ("left/file") stay in the docks of that panel, the window's in the window's.
inline QString sideOf(const QString & bar) { return bar.contains('/') ? bar.section('/', 0, 0) : QString(); }
inline bool allowed(const QString & bar, const QString & dock) { const QString s = sideOf(bar); return s.isEmpty() ? dock == "top" || dock == "bottom" : dock == s; }

inline Layout parse(const QString & text)
{
  Layout l;
  for (const QString & d : text.split('|', Qt::SkipEmptyParts))
  {
    Dock dock; dock.name = d.section('=', 0, 0);
    for (const QString & line : d.section('=', 1).split(';', Qt::SkipEmptyParts)) if (const QStringList bars = line.split(',', Qt::SkipEmptyParts); !bars.isEmpty()) dock.lines << bars;
    l << dock;
  }
  return l;
}

inline QString text(const Layout & l)
{
  QStringList docks;
  for (const Dock & d : l) { QStringList lines; for (const QStringList & x : d.lines) lines << x.join(','); docks << d.name + "=" + lines.join(';'); }
  return docks.join('|');
}

// {dock, line} of a toolbar, {-1, -1} if it is nowhere
inline std::pair<int, int> find(const Layout & l, const QString & bar)
{
  for (int d = 0; d < l.size(); ++d) for (int i = 0; i < l[d].lines.size(); ++i) if (l[d].lines[i].contains(bar)) return { d, i };
  return { -1, -1 };
}

// What has been stored, made to fit what there is: `standard` has every toolbar once. What it does not know, or what is in a dock where it cannot
// be, or twice, is left out; what is missing (a toolbar of a newer version) is put beside those it stands beside there.
inline Layout merged(const Layout & stored, const Layout & standard)
{
  Layout l; QStringList known, placed;
  for (const Dock & d : standard) { l << Dock { d.name, {} }; for (const QStringList & line : d.lines) known << line; }
  for (const Dock & s : stored)
    for (Dock & d : l)
      if (d.name == s.name)
        for (const QStringList & line : s.lines)
        {
          QStringList kept;
          for (const QString & b : line) if (known.contains(b) && !placed.contains(b) && allowed(b, d.name)) { kept << b; placed << b; }
          if (!kept.isEmpty()) d.lines << kept;
        }
  for (int d = 0; d < standard.size(); ++d)
    for (int i = 0; i < standard[d].lines.size(); ++i)
    {
      const QStringList & line = standard[d].lines[i];
      for (int k = 0; k < line.size(); ++k)
      {
        if (placed.contains(line[k])) continue;
        placed << line[k];
        // (those before it in this line have been placed by now)
        if (const auto at = k > 0 ? find(l, line[k - 1]) : std::make_pair(-1, -1); at.first >= 0) { QStringList & x = l[at.first].lines[at.second]; x.insert(x.indexOf(line[k - 1]) + 1, line[k]); }
        else if (const auto next = k + 1 < line.size() ? find(l, line[k + 1]) : std::make_pair(-1, -1); next.first >= 0) { QStringList & x = l[next.first].lines[next.second]; x.insert(x.indexOf(line[k + 1]), line[k]); }
        else l[d].lines.insert(qMin(i, (int)l[d].lines.size()), QStringList(line[k]));
      }
    }
  return l;
}

// Moves a toolbar; false if it cannot be there, or if it is there already.
inline bool move(Layout & l, const QString & bar, const Target & to)
{
  if (!allowed(bar, to.dock)) return false;
  Layout n = l;
  const auto from = find(n, bar);
  if (from.first < 0) return false;
  // (emptied lines stay until the end: the numbers of the others are used)
  if (to.neighbour.isEmpty())
  {
    n[from.first].lines[from.second].removeAll(bar);
    bool there = false;
    for (Dock & d : n) if (d.name == to.dock) { d.lines << QStringList(bar); there = true; }
    if (!there) return false;
  }
  else
  {
    const auto at = find(n, to.neighbour);
    if (at.first < 0 || n[at.first].name != to.dock) return false;
    const bool beside = to.where == Target::Before || to.where == Target::After;
    if (beside && to.neighbour == bar) return false;
    n[from.first].lines[from.second].removeAll(bar);
    QList<QStringList> & lines = n[at.first].lines;
    if (beside) { QStringList & x = lines[at.second]; x.insert(x.indexOf(to.neighbour) + (to.where == Target::After ? 1 : 0), bar); }
    else lines.insert(at.second + (to.where == Target::Below ? 1 : 0), QStringList(bar));
  }
  for (Dock & d : n) d.lines.removeAll(QStringList());
  if (n == l) return false;
  l = n; return true;
}

} // namespace barlayout

#endif
