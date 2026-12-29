//---------------------------------------------------------------------------
// fileclipboard.cpp — see fileclipboard.h
//---------------------------------------------------------------------------
#include "fileclipboard.h"

#include <QApplication>
#include <QClipboard>
#include <QDir>
#include <QFileInfo>
#include <QMimeData>
#include <QPointer>
#include <QTimer>
#include <QUrl>
#include <QUuid>
#ifdef Q_OS_MACOS
#include <CoreServices/CoreServices.h>
#include <cstring>
#endif

#include "localops.h"

namespace
{
const char * const kMark = "application/x-freescp-remote-files";
struct State
{
  fileclipboard::Remote files;
  QByteArray mark;
  QString fake;                    // the empty directory (macOS)
  std::function<void(const QString &)> pasted;
};
State & state() { static State s; return s; }

#ifdef Q_OS_MACOS
FSEventStreamRef g_stream = nullptr;
void stopWatching()
{
  if (g_stream == nullptr) return;
  FSEventStreamStop(g_stream); FSEventStreamInvalidate(g_stream); FSEventStreamRelease(g_stream); g_stream = nullptr;
}
void look(const QStringList & directories)
{
  const State s = state();
  if (s.fake.isEmpty()) return;
  const QString name = QFileInfo(s.fake).fileName();
  for (const QString & p : directories)
  {
    const QFileInfo f(p);
    if (f.fileName() != name || !f.isDir() || f.canonicalFilePath() == QFileInfo(s.fake).canonicalFilePath()) continue;
    // only an empty one: whatever it is by now, nothing in it is deleted. (Gone = this paste has been seen already.)
    if (!QDir().rmdir(f.filePath())) continue;
    if (s.pasted) s.pasted(f.absolutePath());
  }
}
// On a queue of its own: everything that happens to files on this computer passes here, only the name we look for goes further
void appeared(ConstFSEventStreamRef, void *, size_t n, void * paths, const FSEventStreamEventFlags flags[], const FSEventStreamEventId *)
{
  QStringList found;
  for (size_t i = 0; i < n; ++i)
  {
    const char * p = static_cast<char **>(paths)[i];
    if (!(flags[i] & kFSEventStreamEventFlagItemIsDir) || std::strstr(p, "/FreeSCP-") == nullptr) continue;
    const QString path = QFile::decodeName(p);
    found << (path.endsWith('/') ? path.chopped(1) : path);
  }
  if (!found.isEmpty()) QMetaObject::invokeMethod(qApp, [found] { look(found); }, Qt::QueuedConnection);
}
bool watch()
{
  stopWatching();
  const CFStringRef root = CFSTR("/");
  const CFArrayRef where = CFArrayCreate(nullptr, reinterpret_cast<const void **>(const_cast<CFStringRef *>(&root)), 1, &kCFTypeArrayCallBacks);
  g_stream = FSEventStreamCreate(nullptr, appeared, nullptr, where, kFSEventStreamEventIdSinceNow, 0.3, kFSEventStreamCreateFlagFileEvents);
  CFRelease(where);
  if (g_stream == nullptr) return false;
  static const dispatch_queue_t queue = dispatch_queue_create("org.freescp.clipboard", DISPATCH_QUEUE_SERIAL);
  FSEventStreamSetDispatchQueue(g_stream, queue);
  if (FSEventStreamStart(g_stream)) return true;
  FSEventStreamInvalidate(g_stream); FSEventStreamRelease(g_stream); g_stream = nullptr;
  return false;
}
#endif

void forget()
{
#ifdef Q_OS_MACOS
  stopWatching();
#endif
  if (!state().fake.isEmpty()) QDir().rmdir(state().fake);
  state() = State();
}
bool stillOurs()
{
  const QMimeData * m = QApplication::clipboard()->mimeData();
  return !state().mark.isEmpty() && m != nullptr && m->data(kMark) == state().mark;
}
// Something else has been copied: the remote files need not be remembered any longer
void watchClipboard()
{
  static bool done = false;
  if (done) return;
  done = true;
  QObject::connect(QApplication::clipboard(), &QClipboard::dataChanged, qApp, [] { if (!state().mark.isEmpty() && !stillOurs()) forget(); });
}
}

namespace fileclipboard
{
void copyLocal(const QStringList & paths)
{
  forget();
  QList<QUrl> urls;
  for (const QString & p : paths) urls << QUrl::fromLocalFile(p);
  auto * m = new QMimeData;
  m->setUrls(urls);
#ifndef Q_OS_MACOS
  QByteArray gnome = "copy";                       // (GNOME Files and its relatives ask for this one)
  for (const QUrl & u : urls) gnome += "\n" + u.toEncoded();
  m->setData("x-special/gnome-copied-files", gnome);
#endif
  QApplication::clipboard()->setMimeData(m);
}

void copyRemote(const Remote & files, const std::function<void(const QString &)> & pasted)
{
  forget();
  watchClipboard();
  State s;
  s.files = files; s.pasted = pasted; s.mark = QUuid::createUuid().toByteArray(QUuid::WithoutBraces);
  auto * m = new QMimeData;
  m->setData(kMark, s.mark);
#ifdef Q_OS_MACOS
  s.fake = privateTempDir("clipboard") + "/FreeSCP-" + QString::fromLatin1(s.mark);
  if (!QDir().mkdir(s.fake) || !watch()) { QDir().rmdir(s.fake); s.fake.clear(); }
  else m->setUrls({ QUrl::fromLocalFile(s.fake) });
#endif
  state() = s;
  QApplication::clipboard()->setMimeData(m);
}

const Remote * remote() { return stillOurs() ? &state().files : nullptr; }

QStringList local()
{
  QStringList out;
  if (stillOurs()) return out;
  const QMimeData * m = QApplication::clipboard()->mimeData();
  if (m == nullptr || !m->hasUrls()) return out;
  for (const QUrl & u : m->urls()) if (u.isLocalFile() && QFileInfo(u.toLocalFile()).fileName() != "") out << QDir::cleanPath(u.toLocalFile());
  return out;
}

QString text()
{
  if (stillOurs()) return QString();
  const QString t = QApplication::clipboard()->text().trimmed();
  return t.contains('\n') ? QString() : t;
}

void clear() { if (stillOurs()) QApplication::clipboard()->clear(); forget(); }
}
