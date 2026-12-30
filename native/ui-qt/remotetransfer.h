//---------------------------------------------------------------------------
// remotetransfer.h — WinSCP's Duplicate dialog (source/forms/RemoteTransfer): copies remote files within their server, or to
// the server of another session.
//---------------------------------------------------------------------------
#ifndef WINSCP_UIQT_REMOTETRANSFER_H
#define WINSCP_UIQT_REMOTETRANSFER_H

#include <QList>
#include <QString>
#include <functional>

class QWidget;

// The target of a transfer as it is typed: a directory and the name or mask the files get there, "/dir/*.*" (WinSCP).
namespace targetpath
{
QString withSlash(const QString & dir);
// What does not begin with "/" is below `shown`, the directory of the panel.
void split(const QString & typed, const QString & shown, QString & dir, QString & mask);
// Several files and one name, not a mask: is that meant?
bool confirmOneName(QWidget * parent, const QString & dir, const QString & mask);
}

struct RemoteTransfer
{
  struct Session { int id = 0; QString name, dir; };
  // Can the server make the copy itself? The last two: over a separate shell session, for files / for directories
  enum Direct { Disallow, Allow, ConfirmShellFiles, ConfirmShellDirectories };
  QList<Session> sessions;             // the connected ones, with the directory each of them shows
  int source = 0;                      // where the files are
  Direct direct = Disallow;
  bool several = false;                // more than one file
  std::function<bool(int session, const QString & dir)> directoryExists;
  // in and out
  int target = 0;
  QString directory, mask;             // the names there: nameAsMask of the file, or "*.*"
  bool viaTemporaryCopy = false;       // out
};
// False if it was cancelled.
bool showRemoteTransferDialog(QWidget * parent, RemoteTransfer & t);

#endif
