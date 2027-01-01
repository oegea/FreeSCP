//---------------------------------------------------------------------------
// syncdialog.h — WinSCP's Synchronize and Synchronization checklist dialogs.
//---------------------------------------------------------------------------
#ifndef WINSCP_UIQT_SYNCDIALOG_H
#define WINSCP_UIQT_SYNCDIALOG_H

#include <functional>
#include <vector>
#include <QString>
#include "customcommands.h"
#include "enginebridge.h"

class QWidget;

struct SyncRequest
{
  QString local, remote;
  engine::SyncOptions options;
  bool preview = true;
  engine::TransferSettings transfer;       // of this synchronization (set by the dialog)
};
// `timestamps` / `checksum`: what the server can do. The options are kept for the next time if the user ticks it (loadSyncOptions).
bool showSynchronizeDialog(QWidget * parent, SyncRequest & rq, bool timestamps, bool checksum);
void loadSyncOptions(SyncRequest & rq);
// The changes found, to be checked, unchecked and reversed. True: apply what is checked.
// `move`: engine::synchronizeMove() with a window that shows it, and what went wrong; true if all was moved.
typedef std::function<bool(const std::vector<int> & from, int to, std::vector<int> & moved)> SyncMove;
// What else can be done with the items. Each may be missing: then it is gray.
struct SyncTools
{
  std::function<void(const std::vector<int> & indexes)> calculateSize;       // engine::synchronizeCalculateSize(), with its window and what went wrong
  // Custom commands for a pair of files, local and remote ("!^!"): which there are, and running one on these items
  std::function<customcommands::List()> commands;
  std::function<void(const customcommands::Command & command, const std::vector<int> & indexes)> run;
  std::function<void()> customize;
};
bool showSynchronizeChecklist(QWidget * parent, std::vector<engine::SyncItem> items, const SyncMove & move, const SyncTools & tools = SyncTools(), bool localBoth = false);

#endif
