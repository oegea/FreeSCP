//---------------------------------------------------------------------------
// minimizer.h - WinSCP's "Minimize" in the progress window and in Keep Remote Directory up to Date, and "Minimize main window to
// taskbar status area" (TCustomScpExplorerForm::ApplicationMinimize). A dialog cannot be minimized here: it is hidden together with the
// main window, and comes back with it.
//---------------------------------------------------------------------------
#ifndef WINSCP_UIQT_MINIMIZER_H
#define WINSCP_UIQT_MINIMIZER_H

#include <QString>

class QDialog;
class QWidget;

namespace minimizer
{
void install(QWidget * window);               // the main window; once
bool trayPossible();                          // the desktop shows icons of applications (GNOME does not, without an extension)
// `dialog` (may be null): hidden meanwhile. It must not be in its exec(), which ends when it is hidden: see run().
void minimize(QWidget * dialog, bool toTray);
bool minimized();
void show(QWidget * dialog);                  // at once, or with the main window if that is minimized
void restore();
void forget(QWidget * dialog);                // it is over
// QDialog::exec() for a dialog that may be minimized. Returns when it has been closed.
void run(QDialog & dialog);
}

#endif
