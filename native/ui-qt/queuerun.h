//---------------------------------------------------------------------------
// queuerun.h — the transfers from the moment the queue gets its first one until it is empty again: how far
// they are (Dock icon, launcher) and how they ended (notification). No Qt, no engine (unit-tested).
//---------------------------------------------------------------------------
#ifndef WINSCP_UIQT_QUEUERUN_H
#define WINSCP_UIQT_QUEUERUN_H

#include <map>
#include <string>

#include "textmark.h"

struct QueueRun
{
  enum State { Unfinished, Done, Failed, Cancelled, Skipped };     // Skipped: left out by the transfer settings
  // `counted`: the user started it as a transfer (not e.g. what an editor saves)
  struct Item { State state = Unfinished; int percent = 0; bool counted = true; };
  std::map<int, Item> items;

  void add(int id, bool counted) { Item i; i.counted = counted; items[id] = i; }
  void progress(int id, int percent) { auto i = items.find(id); if (i != items.end()) i->second.percent = percent < 0 ? 0 : percent > 100 ? 100 : percent; }
  void state(int id, State s) { auto i = items.find(id); if (i != items.end()) i->second.state = s; }
  int count(State s, bool all = false) const { int n = 0; for (const auto & i : items) if (i.second.state == s && (all || i.second.counted)) ++n; return n; }
  int unfinished() const { return count(Unfinished, true); }
  // Each item counts the same: the size of a directory is not known before it has been read.
  int percent() const
  {
    if (items.empty()) return 0;
    long sum = 0;
    for (const auto & i : items) sum += i.second.state == Unfinished ? i.second.percent : 100;
    return (int)(sum / (long)items.size());
  }
  // "" = nothing worth telling (everything was cancelled). `text`: the English text and its number, in the user's language
  template <class Text> std::string summary(const Text & text) const
  {
    const int ok = count(Done), failed = count(Failed), skipped = count(Skipped);
    if (ok + failed + skipped == 0) return std::string();
    std::string s = text(ok == 1 ? TN("%1 item transferred") : TN("%1 items transferred"), ok);
    if (failed > 0) s += ", " + text(TN("%1 failed"), failed);
    if (skipped > 0) s += ", " + text(TN("%1 skipped"), skipped);
    return s + ".";
  }
};

#endif
