//---------------------------------------------------------------------------
// generateurl.h — WinSCP's Generate Session URL/Code, Generate File URL and Generate Transfer Code.
//---------------------------------------------------------------------------
#ifndef WINSCP_UIQT_GENERATEURL_H
#define WINSCP_UIQT_GENERATEURL_H

#include <QStringList>
namespace engine { struct CodeTransfer; }
class QWidget;
// `paths`: files of the active session (Generate File URL); empty: the session itself.
// `transfer`: this transfer as a script, and nothing else.
void showGenerateUrlDialog(QWidget * parent, const QStringList & paths, const engine::CodeTransfer * transfer = nullptr);

#endif
