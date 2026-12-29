//---------------------------------------------------------------------------
// desktopstatus.h — the transfers outside of the window: progress and number on the Dock icon (macOS) or the
// launcher entry (Linux), and a notification when the queue is empty (WinSCP's tray balloon).
//---------------------------------------------------------------------------
#ifndef WINSCP_UIQT_DESKTOPSTATUS_H
#define WINSCP_UIQT_DESKTOPSTATUS_H

#include <QImage>
#include <QString>
#include <functional>

namespace desktopstatus {

// `clicked`: the notification was clicked (UI thread)
void install(const std::function<void()> & clicked);
// unfinished = 0: nothing runs, the icon is as always
void progress(int unfinished, int percent);
// Asks the system for the permission if it was never asked; if it is refused, nothing happens.
void notify(const QString & title, const QString & text);
void withdraw();                              // the user is looking now
QImage picture(int percent, int size);        // the Dock icon with its progress, for the tests (null elsewhere)

} // namespace desktopstatus

#endif
