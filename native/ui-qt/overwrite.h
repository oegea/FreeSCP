//---------------------------------------------------------------------------
// overwrite.h — the question when a file exists already, with WinSCP's answers (engine::TransferQuestion).
//---------------------------------------------------------------------------
#ifndef WINSCP_UIQT_OVERWRITE_H
#define WINSCP_UIQT_OVERWRITE_H

#include <functional>
#include <QString>
#include "enginebridge.h"

class QWidget;
// `taken`: does a file of this name exist at the target (for "New name")? Closing the window is Cancel.
engine::TransferAnswer askTransferQuestion(QWidget * parent, const engine::TransferQuestion & question, const std::function<bool(const QString &)> & taken);

// The same question for what the engine cannot check: copies on this computer, uploads over SCP.
struct ExistingFile { QString name; bool folder = false; qint64 newSize = 0, oldSize = 0; std::int64_t newTime = 0, oldTime = 0; bool newSeconds = true, oldSeconds = true; };
engine::TransferQuestion overwriteQuestion(const ExistingFile & f, bool remote);
bool isNewer(const ExistingFile & f);              // "Newer only": is the file to be copied newer?

#endif
