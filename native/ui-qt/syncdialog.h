//---------------------------------------------------------------------------
// syncdialog.h — WinSCP's Synchronize and Synchronization checklist dialogs.
//---------------------------------------------------------------------------
#ifndef WINSCP_UIQT_SYNCDIALOG_H
#define WINSCP_UIQT_SYNCDIALOG_H

#include <functional>
#include <vector>
#include <QString>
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
bool showSynchronizeChecklist(QWidget * parent, std::vector<engine::SyncItem> items, const SyncMove & move, bool localBoth = false);

#endif
