//---------------------------------------------------------------------------
// tempdirs.cpp - see tempdirs.h.
//---------------------------------------------------------------------------
#include "tempdirs.h"

#include <QCoreApplication>
#include <QDesktopServices>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QList>
#include <QRegularExpression>
#include <QSettings>
#include <QStorageInfo>
#include <QTimer>
#include <QUrl>

#include <fcntl.h>
#include <stdlib.h>
#include <sys/file.h>
#include <sys/stat.h>
#include <unistd.h>

#include "uicommon.h"
#include "uioptions.h"

namespace {

const char * const kLock = "/.in-use";

// The directories of this run: more than one if another place was chosen meanwhile (files that are open stay where they are)
struct Own { QString root, path; int lock; };
QList<Own> gOwn;

int openLock(const QString & dir, int flags) { return ::open(QFile::encodeName(dir + kLock).constData(), flags | O_NOFOLLOW | O_CLOEXEC, 0600); }

} // namespace

QString tempdirs::root() { return gUi.tempDirectory.isEmpty() ? QDir::tempPath() : gUi.tempDirectory; }

QString privateTempDir(const QString & sub)
{
  const QString root = tempdirs::root();
  if (gOwn.isEmpty() || gOwn.last().root != root)
  {
    int known = -1; for (int i = 0; i < gOwn.size(); ++i) if (gOwn[i].root == root) known = i;
    if (known >= 0) gOwn.append(gOwn.takeAt(known));
    else
    {
      QByteArray tmpl = QFile::encodeName(root + "/freescp-XXXXXX");
      if (::mkdtemp(tmpl.data()) == nullptr)
      {
        // (never the shared directory itself, nor silently another one than was chosen: rather nowhere)
        static bool told = false;
        if (!told && qApp != nullptr)
        {
          told = true;
          QTimer::singleShot(0, qApp, [root] { appMessage(nullptr, T("Error"), T("Cannot create temporary directory '%1'. You may change root directory to store temporary files in Preferences.", root)); told = false; });
        }
        return "/dev/null/freescp" + (sub.isEmpty() ? QString() : "/" + sub);
      }
      Own own { root, QFile::decodeName(tmpl), -1 };
      own.lock = openLock(own.path, O_RDWR | O_CREAT | O_EXCL);
      if (own.lock >= 0) ::flock(own.lock, LOCK_EX | LOCK_NB);           // (until the process ends, however it ends)
      gOwn << own;
    }
  }
  const QString base = gOwn.last().path;
  if (sub.isEmpty()) return base;
  QDir().mkpath(base + "/" + sub);
  return base + "/" + sub;
}

void removePrivateTemp()
{
  for (const Own & o : gOwn)
  {
    if (o.path.contains("/freescp-")) QDir(o.path).removeRecursively();
    if (o.lock >= 0) ::close(o.lock);
  }
  gOwn.clear();
}

namespace tempdirs {

QString problem(const QString & dir)
{
  const QFileInfo i(dir);
  if (!dir.startsWith('/') || !i.isDir()) return T("The directory '%1' does not exist.", dir);
  return i.isWritable() && i.isExecutable() ? QString() : T("Nothing can be written into the directory '%1'.", dir);
}

QString forRemoteFile(const QString & sub, const QString & session, const QString & remoteDir)
{
  const QString dir = privateTempDir(sub);
  QStringList more;
  if (gUi.tempAppendSession && !session.isEmpty()) more << QString(session).replace('/', '_');
  if (gUi.tempAppendPath) more << remoteDir.split('/', Qt::SkipEmptyParts);
  // (nothing a server says leads out of the directory)
  more.removeAll("."); more.removeAll(".."); more.removeAll(QString());
  const QString full = dir + "/" + more.join('/');
  // a name that is too long here, or not possible: the file is more important than its path
  return !more.isEmpty() && QDir().mkpath(full) ? full : dir;
}

QStringList obsolete()
{
  static const QRegularExpression name("^freescp-[A-Za-z0-9]{6}$");
  QStringList out;
  for (const QFileInfo & i : QDir(root()).entryInfoList({ "freescp-*" }, QDir::Dirs | QDir::Hidden | QDir::NoSymLinks))
  {
    struct stat st;
    // of this user alone, and made by a version that locks it: of others it cannot be known whether they are in use
    if (!name.match(i.fileName()).hasMatch() || ::lstat(QFile::encodeName(i.filePath()).constData(), &st) != 0 || !S_ISDIR(st.st_mode) || st.st_uid != ::getuid() || (st.st_mode & 077) != 0) continue;
    const int fd = openLock(i.filePath(), O_RDWR); if (fd < 0) continue;
    // (locks belong to the opened file: also those of this very process are seen)
    if (::flock(fd, LOCK_EX | LOCK_NB) == 0) out << i.filePath();
    ::close(fd);
  }
  return out;
}

bool discard(const QString & dir)
{
  const int fd = openLock(dir, O_RDWR);
  if (fd < 0) return !QFileInfo::exists(dir);
  const bool gone = ::flock(fd, LOCK_EX | LOCK_NB) == 0 && QDir(dir).removeRecursively();
  ::close(fd);
  return gone;
}

void cleanup(QWidget * parent)
{
  // (scripted runs share the directory with each other, and are killed now and then: only if this is what is tested)
  const QString test = qEnvironmentVariable("FREESCP_TEMP_CLEANUP");
  if (!gUi.tempCleanup || (uiScripted() && test.isEmpty())) return;
  const QStringList dirs = obsolete();
  if (dirs.isEmpty()) return;
  if (gUi.confirmTempCleanup)
  {
    QStringList shown = dirs.mid(0, 10); if (shown.size() < dirs.size()) shown << QString(QChar(0x2026));
    bool never = false;
    // (No is what Enter presses: there may be changes in them that have not been uploaded)
    const auto answer = appMessage(parent, T("Confirm"),
      T("Do you want to delete past temporary folders?\n\nFreeSCP has found %1 temporary folders, which it has probably created in past. These folders may contain files previously edited or downloaded.\n\n"
        "You may also open the folders to review their content and to delete them yourself.", dirs.size()) + "\n\n" + shown.join('\n'),
      QMessageBox::Yes | QMessageBox::No | QMessageBox::Open, QMessageBox::No, test == "yes" ? QMessageBox::Yes : QMessageBox::No, QMessageBox::Question, &never);
    if (never) { gUi.confirmTempCleanup = false; QSettings().setValue("storage/confirmTempCleanup", false); }
    if (answer == QMessageBox::Open) for (const QString & d : dirs.mid(0, 10)) QDesktopServices::openUrl(QUrl::fromLocalFile(d));
    if (answer != QMessageBox::Yes) return;
  }
  QStringList left; for (const QString & d : dirs) if (!discard(d)) left << d;
  if (!left.isEmpty())
    appMessage(parent, T("Error"), T("Some of the temporary folders have not been deleted. If you have some files stored in them still opened, close them and try again.") + "\n\n" + left.join('\n'));
}

qint64 bytesFree()
{
  if (uiScripted() && !qEnvironmentVariableIsEmpty("FREESCP_TEMP_FREE")) return qEnvironmentVariable("FREESCP_TEMP_FREE").toLongLong();
  const QStorageInfo s(root());
  return s.isValid() ? s.bytesAvailable() : -1;
}

} // namespace tempdirs
