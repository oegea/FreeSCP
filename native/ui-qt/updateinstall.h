//---------------------------------------------------------------------------
// updateinstall.h — installs a newer version over the running one. Only when the user asks for it.
//
//   1. download into a private directory beside the application
//   2. verify: macOS - signed by the maintainer's Apple certificate and notarized; Linux - updatesign.h
//   3. start it once with --version: it runs here and is the version announced
//   4. when the application ends: exchange the two in one step, start the new one once more, put the old one back
//      if that fails, else the old one goes to the trash
// Whatever fails before step 4 changes nothing.
//---------------------------------------------------------------------------
#ifndef WINSCP_UIQT_UPDATEINSTALL_H
#define WINSCP_UIQT_UPDATEINSTALL_H

#include <QString>
#include <functional>

class QWidget;

namespace updates {

// Can the running copy be replaced? "" = yes, else why not (then the download page is the way).
QString cannotInstall();
// Steps 1 to 3 with a progress window, then "Restart now?". False: nothing was prepared (the user has been told).
bool install(QWidget * parent, const QString & version);
// Called by install() for "Restart Now": closes the application, asking about transfers and unsaved text. False: it stays.
void setCloseForUpdate(const std::function<bool()> & close);
// Step 4: at the end of main(), when the windows and the sessions are closed.
void finishInstall();
// Says at the start that the last step 4 failed.
void reportLast(QWidget * parent);

}

#endif
