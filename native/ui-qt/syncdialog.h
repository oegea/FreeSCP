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
};
// `timestamps` / `checksum`: what the server can do. `editTransfer` opens the transfer settings; `transferText`
// says them in a line. The options are kept for the next time if the user ticks it (loadSyncOptions).
bool showSynchronizeDialog(QWidget * parent, SyncRequest & rq, bool timestamps, bool checksum,
                           const std::function<void(QWidget *)> & editTransfer, const std::function<QString()> & transferText);
void loadSyncOptions(SyncRequest & rq);
// The changes found, to be checked, unchecked and reversed. True: apply what is checked.
bool showSynchronizeChecklist(QWidget * parent, std::vector<engine::SyncItem> items);

#endif
