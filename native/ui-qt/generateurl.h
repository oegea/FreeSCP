//---------------------------------------------------------------------------
// generateurl.h — WinSCP's Generate Session URL/Code and Generate File URL.
//---------------------------------------------------------------------------
#ifndef WINSCP_UIQT_GENERATEURL_H
#define WINSCP_UIQT_GENERATEURL_H

#include <QStringList>
class QWidget;
// `paths`: files of the active session (Generate File URL); empty: the session itself.
void showGenerateUrlDialog(QWidget * parent, const QStringList & paths);

#endif
