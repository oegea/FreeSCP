//---------------------------------------------------------------------------
// opwindow.h - an operation on files with WinSCP's progress window (source/forms/Progress.cpp): which file it is at, how many are
// done, Cancel. The work is done on a thread of its own, so the windows stay alive.
//---------------------------------------------------------------------------
#ifndef WINSCP_UIQT_OPWINDOW_H
#define WINSCP_UIQT_OPWINDOW_H

#include <functional>
#include <QString>

class QWidget;

namespace opwindow
{
// Called by the work, from its thread: the file, and how many of all are finished. False: it is to stop.
typedef std::function<bool(const QString & file, int finished)> Step;
struct Outcome { bool cancelled = false; qint64 ms = 0; };
// Runs `work` and returns when it has ended. `title` as in WinSCP: "Deleting", "Moving". The window appears after half a second; until then
// what is typed waits. `total` 0: not known.
Outcome run(QWidget * parent, const QString & title, const QString & icon, int total, const std::function<void(const Step &)> & work);
bool running();
void stop();            // as its Cancel
}

#endif
