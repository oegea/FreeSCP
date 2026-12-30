//---------------------------------------------------------------------------
// textcheck.h - for scripted runs in another language: texts that do not fit where they are. A translation is a third longer than the
// English text, and what does not fit is the layout's fault.
//---------------------------------------------------------------------------
#ifndef WINSCP_UIQT_TEXTCHECK_H
#define WINSCP_UIQT_TEXTCHECK_H

#include <QStringList>

class QWidget;

// "<class> <text>" of what is cut off in what can be seen; in a dialog of pages, on every page
QStringList cutOffTexts(QWidget * window);

#endif
