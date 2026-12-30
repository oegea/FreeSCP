//---------------------------------------------------------------------------
// fileclipboard.h — copying and pasting files with the clipboard (WinSCP's Copy to Clipboard, Paste from Clipboard).
//
// Local files are offered as file URLs, which Finder and the Linux file managers take and give. Remote files are not on this
// computer: what the clipboard holds is a mark of ours, for the panels, and on macOS WinSCP's trick for other applications: an
// empty directory of a unique name. Where a copy of it appears, the files are wanted: it is removed there and they are downloaded.
//---------------------------------------------------------------------------
#ifndef WINSCP_UIQT_FILECLIPBOARD_H
#define WINSCP_UIQT_FILECLIPBOARD_H

#include <QString>
#include <QStringList>
#include <functional>
#include <memory>

namespace fileclipboard
{
struct Remote
{
  std::shared_ptr<int> held;       // engine::dragPrepare: what the listing knew about them
  int session = 0;
  QString dir;                     // where they are
  QStringList names;
};
void copyLocal(const QStringList & paths);
// `pasted`: another application has pasted them into this directory (macOS)
void copyRemote(const Remote & files, const std::function<void(const QString & dir)> & pasted);

const Remote * remote();           // the remote files on the clipboard, if it still holds ours
QStringList local();               // the local files on the clipboard, ours or another application's
QString text();                    // a single line of text, else ""
void clear();                      // before leaving: ours cannot be pasted anymore
}

#endif
