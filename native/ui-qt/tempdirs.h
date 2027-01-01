//---------------------------------------------------------------------------
// tempdirs.h - the directory for the copies of remote files the application works on (edit, open, compare, drag out): Preferences > Storage.
//
// One per run, made by mkdtemp in the system's directory for temporary files or in the chosen one (mode 0700, a name nobody can foresee): a fixed
// name under /tmp is shared with every other user of a Linux machine. It is removed when the application is closed. What a crash has left behind
// is offered for deletion at the next start (WinSCP: TemporaryDirectoryCleanup); a lock tells it from the directory of another FreeSCP that runs.
//---------------------------------------------------------------------------
#ifndef WINSCP_UIQT_TEMPDIRS_H
#define WINSCP_UIQT_TEMPDIRS_H

#include <QString>
#include <QStringList>

class QWidget;

// That directory, or one in it (made if it is not there). If it cannot be made, a path where nothing can be written: what needs it fails.
QString privateTempDir(const QString & sub = QString());
void removePrivateTemp();

namespace tempdirs {
QString root();                                  // where the directories are made
QString problem(const QString & dir);            // why this one cannot be used for them, "" = it can
// For the copy of a file of `remoteDir`: privateTempDir(sub), with the session's name and the path in it if that is wanted
QString forRemoteFile(const QString & sub, const QString & session, const QString & remoteDir);
QStringList obsolete();                          // left behind by a FreeSCP that is not running any more
bool discard(const QString & dir);               // one of them; false: it is still there
void cleanup(QWidget * parent);                  // at the start: as Preferences say
qint64 bytesFree();                              // where they are; -1 = not known
}

#endif
