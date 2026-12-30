//---------------------------------------------------------------------------
// updateinstall.cpp — see updateinstall.h.
//---------------------------------------------------------------------------
#include "updateinstall.h"
#include "updatesign.h"
#include "enginebridge.h"
#include "uicommon.h"
#include "versioncmp.h"

#include <QApplication>
#include <QCryptographicHash>
#include <QDialogButtonBox>
#include <QDir>
#include <QEventLoop>
#include <QFile>
#include <QFileInfo>
#include <QLabel>
#include <QLockFile>
#include <QMessageBox>
#include <QNetworkAccessManager>
#include <QNetworkReply>
#include <QProcess>
#include <QProcessEnvironment>
#include <QProgressBar>
#include <QSettings>
#include <QTemporaryDir>
#include <QTimer>
#include <QUrl>
#include <QVBoxLayout>
#include <cstdio>
#include <memory>
#include <fcntl.h>
#include <sys/stat.h>
#include <unistd.h>

namespace {

const char * const kBase = "https://github.com/oegea/FreeSCP/releases/download/";
const qint64 kMaxFile = 400ll * 1024 * 1024, kMaxSignature = 1024;
// Developer ID signature of the project's team, and Apple's notarization
const char * const kRequirement = "=anchor apple generic and identifier \"org.freescp.app\" and certificate leaf[subject.OU] = \"3GZ8VZ8D2Y\""
                                  " and certificate leaf[field.1.2.840.113635.100.6.1.13] exists and notarized";

// Test runs only (WINSCP_UITEST): another place to download from, another key, another signature to ask for.
QString hook(const char * name) { return qEnvironmentVariableIsEmpty("WINSCP_UITEST") ? QString() : qEnvironmentVariable(name); }
void note(const QString & s) { engine::logLine("[update] " + s8(s)); if (uiScripted()) fprintf(stderr, "[update] %s\n", s.toUtf8().constData()); }

const char * const kProblem = "updates/problem";
struct Pending
{
  std::unique_ptr<QLockFile> lock;            // one installation at a time, until it is finished (released last)
  std::unique_ptr<QTemporaryDir> stage;
  QString target, candidate, version;
  bool restart = false, unpack = false;       // unpack: an AppImage on a system without FUSE
};
std::unique_ptr<Pending> g_pending;
std::function<bool()> g_close;

// The application as the user sees it: FreeSCP.app, or the .AppImage file. "" if it runs as neither.
QString target()
{
#ifdef Q_OS_MACOS
  const QString app = QDir::cleanPath(QCoreApplication::applicationDirPath() + "/../..");
  return app.endsWith(".app") ? app : QString();
#else
  // APPIMAGE is inherited: started from a terminal that is an AppImage itself, it names the terminal. It is ours
  // only if this program runs from inside that image.
  const QString dir = QFileInfo(qEnvironmentVariable("APPDIR")).canonicalFilePath();
  if (dir.isEmpty() || dir == "/" || !QFileInfo(QCoreApplication::applicationFilePath()).canonicalFilePath().startsWith(dir + "/")) return QString();
  return qEnvironmentVariable("APPIMAGE");
#endif
}
QString fileName()
{
#ifdef Q_OS_MACOS
  return "FreeSCP-macOS-universal.zip";
#elif defined(__aarch64__)
  return "FreeSCP-Linux-aarch64.AppImage";
#else
  return "FreeSCP-Linux-x86_64.AppImage";
#endif
}

// Runs a program without freezing the window. Its exit code, or -1; `out` gets what it printed.
int run(const QString & program, const QStringList & args, int timeoutMs, QString * out = nullptr)
{
  QProcess p; p.setProcessChannelMode(QProcess::MergedChannels);
  QEventLoop loop; QTimer limit; limit.setSingleShot(true);
  QObject::connect(&p, &QProcess::finished, &loop, &QEventLoop::quit);
  QObject::connect(&p, &QProcess::errorOccurred, &loop, [&](QProcess::ProcessError e) { if (e == QProcess::FailedToStart) loop.quit(); });
  QObject::connect(&limit, &QTimer::timeout, &loop, [&] { p.kill(); });
  limit.start(timeoutMs);
  p.start(program, args);
  if (p.state() != QProcess::NotRunning) loop.exec();
  if (out) *out = QString::fromUtf8(p.readAll());
  return (p.error() == QProcess::FailedToStart || p.exitStatus() != QProcess::NormalExit || p.state() != QProcess::NotRunning) ? -1 : p.exitCode();
}

// Does it start here, and is it this version? (--version is answered before anything else: no window, no settings)
// `loop`: keep the window alive meanwhile; not at the end of the application.
bool answers(const QString & app, const QString & version, bool unpack, bool loop)
{
#ifdef Q_OS_MACOS
  const QString program = app + "/Contents/MacOS/winscp-qt";
#else
  const QString program = app;
#endif
  if (unpack) qputenv("APPIMAGE_EXTRACT_AND_RUN", "1");
  QString out; int rc = -1;
  if (loop) rc = run(program, { "--version" }, 30000, &out);
  else
  {
    QProcess p; p.setProcessChannelMode(QProcess::MergedChannels);
    p.start(program, { "--version" });
    if (p.waitForFinished(30000)) { if (p.exitStatus() == QProcess::NormalExit) rc = p.exitCode(); }
    else { p.kill(); p.waitForFinished(2000); }
    out = QString::fromUtf8(p.readAll());
  }
  if (unpack) qunsetenv("APPIMAGE_EXTRACT_AND_RUN");
  if (rc != 0 || !out.split('\n').contains("FreeSCP " + version)) { note(QString("%1 --version: exit code %2, \"%3\"").arg(app).arg(rc).arg(out.left(200).trimmed())); return false; }
  return true;
}

// Both paths change places in one step: at no moment, not even in a power cut, is there no application.
bool exchange(const QString & a, const QString & b)
{
  const QByteArray x = QFile::encodeName(a), y = QFile::encodeName(b);
#ifdef Q_OS_MACOS
  return renamex_np(x.constData(), y.constData(), RENAME_SWAP) == 0;
#else
  return renameat2(AT_FDCWD, x.constData(), AT_FDCWD, y.constData(), RENAME_EXCHANGE) == 0;
#endif
}

} // namespace

namespace updates {

void setCloseForUpdate(const std::function<bool()> & close) { g_close = close; }

QString cannotInstall()
{
  const QString t = target();
  if (t.isEmpty()) return T("This copy was not installed from a FreeSCP download.");
  if (t.endsWith("/winscp-qt.app")) return T("This is a development build.");
  if (t.contains("/AppTranslocation/")) return T("macOS runs this copy from a temporary place. Move FreeSCP to the Applications folder first.");
  const QFileInfo i(t);
  if (!i.exists() || i.isSymLink()) return T("The application was not found where it was started from.");
  if (!QFileInfo(i.absolutePath()).isWritable() || !i.isWritable() || (i.ownerId() != getuid()))
    return T("You are not allowed to change the folder FreeSCP is in (%1).", i.absolutePath());
  return QString();
}

bool install(QWidget * parent, const QString & version)
{
  static bool installing = false;
  if (installing) return false;
  installing = true; struct Done { ~Done() { installing = false; } } done;
  g_pending.reset();
  auto fail = [&](const QString & text) {
    note("not installed: " + text);
    appMessage(parent, T("Update"), T("FreeSCP was not updated. Nothing has been changed.\n\n%1", text));
    return false;
  };
  if (const QString why = cannotInstall(); !why.isEmpty()) return fail(why);
  if (uiScripted() && hook("FREESCP_UPDATE_BASE").isEmpty()) return fail(T("Test runs do not use the network."));
  if (!versionIsNewer(s8(version), hook("FREESCP_UPDATE_CURRENT").isEmpty() ? std::string(FREESCP_VERSION) : s8(hook("FREESCP_UPDATE_CURRENT"))))
    return fail(T("The version offered is not newer than this one."));
  auto p = std::make_unique<Pending>();
  p->target = target(); p->version = version;
  const QString dir = QFileInfo(p->target).absolutePath(), prefix = ".freescp-update-";
  p->lock = std::make_unique<QLockFile>(dir + "/.freescp-update.lock"); p->lock->setStaleLockTime(0);     // stale = its process is gone
  if (!p->lock->tryLock(0)) return fail(T("Another FreeSCP window is installing an update already."));
  // Left by a crash. Only real directories of this user: a link of that name could point to anything.
  for (const QString & old : QDir(dir).entryList({ prefix + "*" }, QDir::Dirs | QDir::Hidden | QDir::NoDotAndDotDot | QDir::NoSymLinks))
  {
    struct stat st;
    if (lstat(QFile::encodeName(dir + "/" + old).constData(), &st) == 0 && S_ISDIR(st.st_mode) && st.st_uid == getuid()) QDir(dir + "/" + old).removeRecursively();
  }
  p->stage = std::make_unique<QTemporaryDir>(dir + "/" + prefix + "XXXXXX");       // on the same volume; only the user can enter it
  if (!p->stage->isValid()) return fail(T("There is no place to download to: %1", p->stage->errorString()));

  QDialog d(parent); d.setWindowTitle(T("Update")); d.setMinimumWidth(420); d.setModal(true);
  auto * lay = new QVBoxLayout(&d); auto * text = new QLabel(T("Downloading FreeSCP %1…", version)); auto * bar = new QProgressBar;
  auto * bb = new QDialogButtonBox(QDialogButtonBox::Cancel);
  lay->addWidget(text); lay->addWidget(bar); lay->addWidget(bb);
  bool cancelled = false; QNetworkReply * current = nullptr;
  auto cancel = [&] { cancelled = true; if (current) current->abort(); };
  QObject::connect(bb, &QDialogButtonBox::rejected, &d, cancel); QObject::connect(&d, &QDialog::rejected, &d, cancel);
  d.show();
  if (const int ms = hook("FREESCP_UPDATE_CANCEL").toInt(); ms > 0) QTimer::singleShot(ms, &d, &QDialog::reject);

  QNetworkAccessManager nam;
  QString problem;
  // The address is made here from the version (digits and dots only); nothing in the server's answer chooses it.
  auto download = [&](const QString & name, const QString & to, qint64 limit) -> bool {
    const QString base = hook("FREESCP_UPDATE_BASE").isEmpty() ? QString(kBase) + "v" + version + "/" : hook("FREESCP_UPDATE_BASE");
    QNetworkRequest rq{ QUrl(base + name) };
    rq.setRawHeader("User-Agent", "FreeSCP");
    rq.setAttribute(QNetworkRequest::RedirectPolicyAttribute, QNetworkRequest::NoLessSafeRedirectPolicy);
    rq.setMaximumRedirectsAllowed(5); rq.setTransferTimeout(30000);
    QFile f(to);
    if (!f.open(QIODevice::WriteOnly | QIODevice::NewOnly)) { problem = f.errorString(); return false; }
    QNetworkReply * r = nam.get(rq); current = r;
    qint64 got = 0; bool bad = false;
    QObject::connect(r, &QNetworkReply::readyRead, r, [&] {
      const QByteArray b = r->readAll(); got += b.size();
      if (got > limit || f.write(b) != b.size()) { problem = got > limit ? T("The file is larger than it can be.") : f.errorString(); bad = true; r->abort(); }
    });
    QObject::connect(r, &QNetworkReply::downloadProgress, r, [&](qint64 have, qint64 total) { bar->setRange(0, total > 0 ? 1000 : 0); if (total > 0) bar->setValue(int(have * 1000 / total)); });
    QEventLoop loop; QObject::connect(r, &QNetworkReply::finished, &loop, &QEventLoop::quit); loop.exec();
    current = nullptr;
    const QByteArray rest = bad || cancelled ? QByteArray() : r->readAll(); got += rest.size();
    const bool ok = !bad && !cancelled && r->error() == QNetworkReply::NoError && got <= limit && f.write(rest) == rest.size() && f.flush();
    if (!ok && problem.isEmpty()) problem = T("Download failed: %1", r->errorString());
    r->deleteLater();
    return ok && got > 0;
  };
  const QString file = p->stage->filePath(fileName());
  if (!download(fileName(), file, kMaxFile)) { d.hide(); if (cancelled) { note("cancelled"); return false; } return fail(problem); }

  text->setText(T("Checking the download\xE2\x80\xA6")); bar->setRange(0, 0);
#ifdef Q_OS_MACOS
  const QString out = p->stage->filePath("new"); QDir().mkpath(out);
  p->candidate = out + "/FreeSCP.app";
  QString said;
  const QString requirement = hook("FREESCP_UPDATE_REQUIREMENT").isEmpty() ? QString(kRequirement) + " and info[CFBundleShortVersionString] = \"" + version + "\"" : hook("FREESCP_UPDATE_REQUIREMENT");
  if (run("/usr/bin/ditto", { "-x", "-k", file, out }, 180000) != 0 || !QFileInfo(p->candidate).isDir() || QFileInfo(p->candidate).isSymLink())
  { d.hide(); return fail(T("The download is damaged.")); }
  if (run("/usr/bin/codesign", { "--verify", "--deep", "--strict", "-R", requirement, p->candidate }, 180000, &said) != 0)
  { d.hide(); note(said.trimmed()); return fail(T("The download is not signed by the FreeSCP project. Please do not install it by hand either, and tell us.")); }
#else
  const QString sigFile = file + ".sig";
  if (!download(fileName() + ".sig", sigFile, kMaxSignature)) { d.hide(); if (cancelled) { note("cancelled"); return false; } return fail(T("Its signature could not be downloaded. %1", problem)); }
  QFile f(file), sf(sigFile); QCryptographicHash hash(QCryptographicHash::Sha256);
  if (!f.open(QIODevice::ReadOnly) || !sf.open(QIODevice::ReadOnly) || !hash.addData(&f)) { d.hide(); return fail(T("The download cannot be read.")); }
  const auto sig = QByteArray::fromBase64Encoding(sf.readAll().trimmed(), QByteArray::Base64Encoding | QByteArray::AbortOnBase64DecodingErrors);
  const std::string key = hook("FREESCP_UPDATE_KEY").isEmpty() ? std::string(updatesign::kPublicKey) : s8(hook("FREESCP_UPDATE_KEY"));
  if (sig.decodingStatus != QByteArray::Base64DecodingStatus::Ok
      || !updatesign::verify(key, updatesign::message(s8(version), s8(fileName()), hash.result().toHex().toStdString()), sig.decoded.toStdString()))
  { d.hide(); return fail(T("The download is not signed by the FreeSCP project. Please do not install it by hand either, and tell us.")); }
  f.close();
  QFile::setPermissions(file, QFile::ReadOwner | QFile::WriteOwner | QFile::ExeOwner | QFile::ReadGroup | QFile::ExeGroup | QFile::ReadOther | QFile::ExeOther);
  p->candidate = file;
#endif
  if (cancelled) { note("cancelled"); return false; }
  text->setText(T("Trying the new version\xE2\x80\xA6"));
  bool starts = answers(p->candidate, version, false, true);
#ifndef Q_OS_MACOS
  if (!starts && !cancelled) starts = p->unpack = answers(p->candidate, version, true, true);
#endif
  if (cancelled) { note("cancelled"); return false; }
  if (!starts) { d.hide(); return fail(T("The new version does not start on this system.")); }
  d.hide();

  note("ready: " + version);
  g_pending = std::move(p);
  QMessageBox box(parent); ownMessageBox(box); box.setWindowTitle(T("Update")); box.setIcon(QMessageBox::Information);
  box.setText(T("FreeSCP %1 is ready to be installed.", version));
  box.setInformativeText(T("It replaces this version when FreeSCP closes. The present version goes to the trash, if there is one."));
  auto * now = box.addButton(T("&Restart Now"), QMessageBox::AcceptRole); auto * later = box.addButton(T("When I &Quit"), QMessageBox::RejectRole);
  auto * no = box.addButton(T("&Do Not Install"), QMessageBox::DestructiveRole);
  box.setDefaultButton(now); box.setEscapeButton(later);
  QAbstractButton * answer = now;
  if (uiScripted()) { const QString a = hook("FREESCP_UPDATE_ANSWER"); answer = a == "later" ? later : a == "no" ? no : now; }
  else { box.exec(); answer = box.clickedButton(); }
  if (answer == no) { g_pending.reset(); note("not wanted"); return false; }
  if (answer == now) { g_pending->restart = true; if (!g_close || !g_close()) g_pending->restart = false; }    // closing refused: installed when it is quit
  return true;
}

void finishInstall()
{
  if (!g_pending) return;
  const std::unique_ptr<Pending> p = std::move(g_pending);
  // No event loop from here on: the windows are closed, and whatever they still have to say must not start anything.
  ::sync();
  QString problem, former = p->candidate;     // after the exchange the former version is where the new one was
  bool exchanged = exchange(p->target, p->candidate);
  if (!exchanged)
  {
    // a file system that cannot exchange: two steps
    former = p->stage->filePath("former");
    if (QDir().rename(p->target, former))
    {
      exchanged = QDir().rename(p->candidate, p->target);
      if (!exchanged && !QDir().rename(former, p->target)) problem = "lost";
    }
    if (!exchanged && problem.isEmpty()) problem = T("The application could not be replaced.");
  }
  if (exchanged && !answers(p->target, p->version, p->unpack, false))
  {
    problem = T("The new version did not start, so the former one was put back.");
    if (!exchange(p->target, former) && !(QDir().rename(p->target, p->stage->filePath("rejected")) && QDir().rename(former, p->target))) problem = "lost";
    exchanged = false;
  }
  if (problem == "lost")
  {
    // cannot happen in a folder that could be written a moment ago; the one case that has to be said now
    p->stage->setAutoRemove(false);
    note("the former version could not be put back; it is " + former);
    QMessageBox::critical(nullptr, T("Update"), T("FreeSCP could not be updated, and the former version could not be put back. It is here:\n\n%1", former));
    return;
  }
  if (exchanged)
  {
    note("installed " + p->version);
    // under its own name in the trash, so that it can be put back by hand
    const QString named = p->stage->filePath(T("%1 (previous version).%2", QFileInfo(p->target).completeBaseName(), QFileInfo(p->target).suffix()));
    if (uiScripted() || !QDir().rename(former, named) || !QFile::moveToTrash(named)) note("the former version is deleted");
  }
  else
  {
    note("not installed: " + problem);
    QSettings st; st.setValue(kProblem, problem); st.sync();      // said at the next start
  }
  if (!p->restart) return;
  note("restart");
  QProcess next;
#ifdef Q_OS_MACOS
  if (uiScripted()) return;
  next.setProgram("/usr/bin/open"); next.setArguments({ "-n", p->target });
#else
  QProcessEnvironment env = QProcessEnvironment::systemEnvironment();
  if (p->unpack) env.insert("APPIMAGE_EXTRACT_AND_RUN", "1");
  if (uiScripted())
  {
    const QString log = hook("FREESCP_UPDATE_RELAUNCH");           // a test that wants to see it start again
    if (log.isEmpty()) return;
    env.remove("WINSCP_UPDATE_URL"); env.insert("WINSCP_UITEST", "wait|300");
    next.setStandardErrorFile(log);
  }
  next.setProcessEnvironment(env); next.setProgram(p->target);
#endif
  next.startDetached();
}

void reportLast(QWidget * parent)
{
  const QString problem = QSettings().value(kProblem).toString();
  if (problem.isEmpty()) return;
  QSettings().remove(kProblem);
  appMessage(parent, T("Update"), T("FreeSCP was not updated.\n\n%1", problem));
}

} // namespace updates
