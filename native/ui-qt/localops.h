//---------------------------------------------------------------------------
// localops.h — operations on local files the panels need beyond the engine bridge: permissions and
// ownership (Properties), links, copy/move within the local side (Duplicate / Move To). POSIX.
//---------------------------------------------------------------------------
#ifndef WINSCP_UIQT_LOCALOPS_H
#define WINSCP_UIQT_LOCALOPS_H

#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QRandomGenerator>
#include <cstdlib>
#include <QString>
#include <cerrno>
#include <cstring>
#include <filesystem>
#include <grp.h>
#include <pwd.h>
#include <functional>
#include <string>
#include <vector>
#include <sys/stat.h>
#include <unistd.h>

#include <QStandardPaths>
#include "enginebridge.h"
#include "uicommon.h"

// A directory only this user can read, for the copies of remote files the app works on (edit, open,
// compare, drag out): created once per run with mkdtemp (mode 0700, unpredictable name) - a fixed
// name under /tmp is shared with every other user of a Linux machine. Removed by removePrivateTemp().
inline QString & privateTempBaseRef() { static QString base; return base; }
inline QString privateTempDir(const QString & sub = QString())
{
  QString & base = privateTempBaseRef();
  if (base.isEmpty())
  {
    QByteArray tmpl = QFile::encodeName(QDir::tempPath() + "/freescp-XXXXXX");
    const char * made = ::mkdtemp(tmpl.data());
    // (never the shared directory itself: rather nowhere, and what needs it fails)
    if (made == nullptr) return "/dev/null/freescp" + (sub.isEmpty() ? QString() : "/" + sub);
    base = QFile::decodeName(made);
  }
  if (sub.isEmpty()) return base;
  QDir().mkpath(base + "/" + sub);
  return base + "/" + sub;
}
inline void removePrivateTemp()
{
  QString & base = privateTempBaseRef();
  if (!base.isEmpty() && base != QDir::tempPath() && base.contains("/freescp-")) QDir(base).removeRecursively();
  base.clear();
}

struct LocalFileInfo
{
  int mode = -1;          // permission bits, including setuid/setgid/sticky (07777)
  QString owner, group;   // names, or numeric ids when there is no name
};

inline bool localFileInfo(const QString & path, LocalFileInfo & out)
{
  struct stat st;
  if (::stat(QFile::encodeName(path).constData(), &st) != 0 && ::lstat(QFile::encodeName(path).constData(), &st) != 0) return false;
  out.mode = static_cast<int>(st.st_mode & 07777);
  const struct passwd * pw = ::getpwuid(st.st_uid);
  const struct group * gr = ::getgrgid(st.st_gid);
  out.owner = (pw != nullptr) ? QString::fromLocal8Bit(pw->pw_name) : QString::number(st.st_uid);
  out.group = (gr != nullptr) ? QString::fromLocal8Bit(gr->gr_name) : QString::number(st.st_gid);
  return true;
}

inline bool localChmod(const QString & path, int mode, QString * error)
{
  if (::chmod(QFile::encodeName(path).constData(), static_cast<mode_t>(mode & 07777)) == 0) return true;
  if (error) *error = QString::fromLocal8Bit(std::strerror(errno));
  return false;
}

// A link at `linkPath` pointing to `target`. A symbolic link stores `target` as typed (it may be
// relative to the link's directory); a hard link needs the real file: a relative `target` is taken
// from `baseDir`.
inline bool localCreateLink(const QString & linkPath, const QString & target, bool symbolic, const QString & baseDir, QString * error)
{
  int rc;
  if (symbolic) rc = ::symlink(QFile::encodeName(target).constData(), QFile::encodeName(linkPath).constData());
  else
  {
    const QString real = target.startsWith('/') ? target : baseDir + "/" + target;
    rc = ::link(QFile::encodeName(real).constData(), QFile::encodeName(linkPath).constData());
  }
  if (rc == 0) return true;
  if (error) *error = QString::fromLocal8Bit(std::strerror(errno));
  return false;
}

// Lets the symbolic link at `path` point to `target`: the new one takes its place in one step.
inline bool localEditLink(const QString & path, const QString & target, QString * error)
{
  struct stat st;
  if (::lstat(QFile::encodeName(path).constData(), &st) != 0 || !S_ISLNK(st.st_mode)) { if (error) *error = T("It is not a symbolic link."); return false; }
  const QFileInfo f(path);
  QString fresh;
  for (int i = 0; i < 100; ++i)
  {
    fresh = f.path() + "/." + f.fileName() + QString(".new-%1").arg(QRandomGenerator::global()->generate(), 8, 16, QChar('0'));
    if (::symlink(QFile::encodeName(target).constData(), QFile::encodeName(fresh).constData()) == 0) break;
    if (errno != EEXIST) { if (error) *error = QString::fromLocal8Bit(std::strerror(errno)); return false; }
  }
  if (::rename(QFile::encodeName(fresh).constData(), QFile::encodeName(path).constData()) == 0) return true;
  if (error) *error = QString::fromLocal8Bit(std::strerror(errno));
  ::unlink(QFile::encodeName(fresh).constData());
  return false;
}

// Deletes for good: a file, a link (not what it points to), a directory with everything in it. `step` is told each file, false stops.
inline bool localDelete(const QString & path, const std::function<bool(const QString &)> & step, QString * error)
{
  if (!step(path)) return false;
  const QByteArray name = QFile::encodeName(path);
  auto fail = [&] { if (error) *error = path + ": " + QString::fromLocal8Bit(std::strerror(errno)); return false; };
  struct stat st;
  if (::lstat(name.constData(), &st) != 0) return errno == ENOENT || fail();
  if (!S_ISDIR(st.st_mode)) return ::unlink(name.constData()) == 0 || fail();
  bool all = true;
  // (std::filesystem gives the names as they are; QDir leaves out those it cannot decode)
  std::error_code ec; std::vector<std::string> inside;
  for (std::filesystem::directory_iterator i(name.constData(), ec), end; !ec && i != end; i.increment(ec)) inside.push_back(i->path().string());
  if (ec) { errno = ec.value(); return fail(); }
  for (const std::string & p : inside)
  {
    bool stopped = false;
    if (!localDelete(QFile::decodeName(p.c_str()), [&](const QString & at) { stopped = stopped || !step(at); return !stopped; }, error)) all = false;
    if (stopped) return false;
  }
  if (!all) return false;                       // (the error is that of the file that could not be deleted)
  return ::rmdir(name.constData()) == 0 || fail();
}

// To the system's Trash (WinSCP: the recycle bin). False: there is none for this file - it is where it was.
// The tests must not fill the Trash of whoever runs them: FREESCP_TRASH=<directory> takes its place, "none" = a disk without one, "system" =
// the real one all the same. Scripted runs have one in the temporary directory.
inline bool localTrash(const QString & path, QString * error)
{
  const QString hook = qEnvironmentVariable("FREESCP_TRASH");
  if (hook == "none") { if (error) *error = T("There is no recycle bin on this disk."); return false; }
  if ((hook.isEmpty() && uiScripted()) || (!hook.isEmpty() && hook != "system"))
  {
    const QString to = hook.isEmpty() ? privateTempDir("trash") : hook; QDir().mkpath(to);
    fprintf(stdout, "[trash] %s\n", path.toUtf8().constData()); fflush(stdout);
    QString as = to + "/" + QFileInfo(path).fileName(); for (int i = 2; QFileInfo(as).exists() || QFileInfo(as).isSymLink(); ++i) as = to + "/" + QFileInfo(path).fileName() + QString(" %1").arg(i);
    if (::rename(QFile::encodeName(path).constData(), QFile::encodeName(as).constData()) == 0) return true;
    if (error) *error = QString::fromLocal8Bit(std::strerror(errno));
    return false;
  }
#ifndef Q_OS_MACOS
  // The desktop's Trash is in there. Where the directory does not exist (a new account, a server), Qt 6.2 only prints a warning, goes on with an empty
  // path and says that it worked: the file went to "files" in whatever the current directory was.
  const QString share = QStandardPaths::writableLocation(QStandardPaths::GenericDataLocation);
  if (share.isEmpty() || !QDir().mkpath(share) || !QFileInfo(share).isWritable()) { if (error) *error = T("There is no recycle bin on this disk."); return false; }
#endif
  QFile f(path);
  if (f.moveToTrash()) return true;
  if (error) *error = f.errorString();
  return false;
}

// Copy or move `src` to the full path `dst` (files, links and whole directories). Never overwrites.
inline bool localCopyOrMove(const QString & src, const QString & dst, bool move, QString * error)
{
  namespace fs = std::filesystem;
  const fs::path from(QFile::encodeName(src).constData()), to(QFile::encodeName(dst).constData());
  std::error_code ec;
  auto fail = [&](const QString & m) { if (error) *error = m; return false; };
  if (!fs::exists(fs::symlink_status(from, ec))) return fail(T("The source does not exist."));
  const fs::path fromN = from.lexically_normal(), toN = to.lexically_normal();
  if (fromN == toN) return fail(T("The source and the target are the same file."));
  // (on a case-insensitive volume "File.txt" exists when "file.txt" does: renaming to another case is fine)
  const bool sameEntry = move && engine::sameLocalEntry(from.string(), to.string());        // (not by what links point to)
  ec.clear();
  if (!sameEntry && fs::exists(fs::symlink_status(to, ec))) return fail(T("\"%1\" already exists.", dst));
  if (!fs::is_directory(to.parent_path(), ec)) return fail(T("The directory \"%1\" does not exist.", QFile::decodeName(to.parent_path().c_str())));
  const bool isDir = fs::is_directory(fs::symlink_status(from, ec));
  if (isDir)
  {
    const std::string a = fromN.string() + "/", b = toN.string() + "/";
    if (b.compare(0, a.size(), a) == 0) return fail(T("A directory cannot be copied or moved into itself."));
  }
  if (isDir && engine::ontoItself(from.string(), to.parent_path().string()) && !(fromN.parent_path() == toN.parent_path() || fs::equivalent(from.parent_path(), to.parent_path(), ec)))
    return fail(T("A directory cannot be copied or moved into itself."));             // (through a link)
  ec.clear();
  if (move)
  {
    if (const int e = engine::renameToNew(from.string(), to.string()); e == 0) return true; else ec = std::error_code(e, std::generic_category());
    if (ec != std::errc::cross_device_link) return fail(QString::fromLocal8Bit(ec.message().c_str()));
    ec.clear();       // another file system: copy, then remove the original
  }
  fs::copy(from, to, fs::copy_options::recursive | fs::copy_options::copy_symlinks, ec);
  if (ec) return fail(QString::fromLocal8Bit(ec.message().c_str()));
  if (move) { fs::remove_all(from, ec); if (ec) return fail(QString::fromLocal8Bit(ec.message().c_str())); }
  return true;
}

#endif
