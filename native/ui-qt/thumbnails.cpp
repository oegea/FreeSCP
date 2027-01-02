//---------------------------------------------------------------------------
// thumbnails.cpp - see thumbnails.h
//---------------------------------------------------------------------------
#include "thumbnails.h"

#include <QDir>
#include <QFileInfo>
#include <QImageReader>
#include <QTemporaryDir>

#include "enginebridge.h"
#include "tempdirs.h"
#include "uicommon.h"

namespace
{
const qint64 kMaxSize = 50 * 1024 * 1024;         // (WinSCP's RemoteThumbnailSizeLimit)
const qint64 kMaxPixels = 120 * 1000 * 1000;      // of the picture: a small file can claim to be huge
// Not "svg", which WinSCP has, too: such a file can name others, and is a program more than a picture
const char * const kFormats[] = { "jpeg", "png", "gif", "bmp", "ico", "webp", "heic", "heif" };

// A transfer of the user that waits for its turn: a picture does not take its place
bool waiting(const engine::QueueItem & q, int session) { return !q.hidden && q.session == session && q.state == engine::QueueItem::Waiting; }
bool busy(int session) { for (const engine::QueueItem & q : engine::queueItems()) if (waiting(q, session)) return true; return false; }

QImage decoded(const QString & path, int side)
{
  const QFileInfo f(path);
  if (!f.isFile() || f.size() > kMaxSize) return QImage();        // (not a pipe, which would be waited for)
  QImageReader r(path); r.setDecideFormatFromContent(true); r.setAutoTransform(true);
  const QByteArray format = r.format().toLower();
  if (std::none_of(std::begin(kFormats), std::end(kFormats), [&](const char * k) { return format == k; })) return QImage();
  const QSize size = r.size();
  if (size.isValid())
  {
    if (qint64(size.width()) * size.height() > kMaxPixels) return QImage();
    if (size.width() > side || size.height() > side) r.setScaledSize(size.scaled(side, side, Qt::KeepAspectRatio).expandedTo(QSize(1, 1)));
  }
  QImage i = r.read();
  if (!i.isNull() && (i.width() > side || i.height() > side)) i = i.scaled(side, side, Qt::KeepAspectRatio, Qt::SmoothTransformation);
  return i.isNull() ? i : i.convertToFormat(QImage::Format_ARGB32_Premultiplied);
}
}

bool Thumbnails::possible(const QString & name, qint64 size)
{
  static const QSet<QString> known { "jpg", "jpeg", "gif", "png", "bmp", "ico", "heic", "webp" };
  return size > 0 && size <= kMaxSize && known.contains(name.section('.', -1).toLower()) && name.contains('.');
}

Thumbnails::Thumbnails(QObject * parent) : QObject(parent)
{
  FPool.setMaxThreadCount(2); FTimer.setInterval(60);
  QObject::connect(&FTimer, &QTimer::timeout, this, [this] { fetched(); next(); });
}
Thumbnails::~Thumbnails() { FPool.clear(); FPool.waitForDone(); if (!FInto.isEmpty()) QDir(FInto).removeRecursively(); }

QImage Thumbnails::of(const File & file, int side)
{
  if (!possible(file.name, file.size)) return QImage();
  const QString key = file.key() + "|" + QString::number(side);
  if (const QImage * i = FMade.object(key)) return *i;
  if (FNone.contains(key) || FAsked.contains(key)) return QImage();
  FAsked.insert(key); FWaiting << Job{ file, side };
  if (!FTimer.isActive()) FTimer.start();
  return QImage();
}

void Thumbnails::next()
{
  for (int i = 0; i < FWaiting.size();)
  {
    const Job job = FWaiting[i]; const QString key = job.file.key() + "|" + QString::number(job.side);
    if (!wanted || !wanted(job.file)) { FAsked.remove(key); FWaiting.removeAt(i); continue; }      // (asked for again when it is painted)
    if (!job.file.remote) { FWaiting.removeAt(i); make(job, job.file.dir + "/" + job.file.name, QString()); continue; }
    if (FId != 0 || !engine::engineFree() || busy(job.file.session)) { ++i; continue; }
    FWaiting.removeAt(i);
    QTemporaryDir into(privateTempDir("thumbnails") + "/p"); into.setAutoRemove(false); std::string why;
    FInto = into.path(); FFetching = job;
    FId = into.isValid() ? engine::thumbnailFetch(s8(job.file.dir), s8(job.file.name), s8(FInto), &why) : 0;
    if (FId == 0) { engine::logLine("[thumbnails] " + s8(job.file.name) + ": " + why); QDir(FInto).removeRecursively(); FInto.clear(); FAsked.remove(key); }      // (asked for again when it is painted again)
  }
  if (FWaiting.isEmpty() && FId == 0) FTimer.stop();
}

void Thumbnails::fetched()
{
  if (FId == 0) return;
  engine::QueueItem::State state = engine::QueueItem::Cancelled; std::string why;
  bool waits = false; qint64 got = 0;
  for (const engine::QueueItem & q : engine::queueItems())
    if (q.id == FId) { state = q.state; why = q.error; got = q.transferred; }      // (none: its session has been closed)
    else waits = waits || waiting(q, FFetching.file.session);
  if (state < engine::QueueItem::Done)
  {
    FTooLarge = FTooLarge || got > kMaxSize;
    if (!FTooLarge && !FStopped) FStopped = waits || !wanted || !wanted(FFetching.file);
    if (FTooLarge || FStopped) engine::queueCancel(FId);
    return;
  }
  const bool stopped = FStopped && !FTooLarge; FStopped = FTooLarge = false;
  engine::queueRemove(FId); FId = 0;
  const QString key = FFetching.file.key() + "|" + QString::number(FFetching.side), into = FInto; FInto.clear();
  if (state == engine::QueueItem::Done) { make(FFetching, into + "/" + FFetching.file.name, into); return; }
  QDir(into).removeRecursively(); FAsked.remove(key);
  // (it may be in view again by now: painted, it is asked for again)
  if (stopped) { if (changed) changed(); return; }
  FNone.insert(key); engine::logLine("[thumbnails] " + s8(FFetching.file.name) + ": " + why);
}

// `directory`: a temporary one, to be removed
void Thumbnails::make(const Job & job, const QString & path, const QString & directory)
{
  const QString key = job.file.key() + "|" + QString::number(job.side); const int side = job.side;
  FPool.start([this, key, path, directory, side] {
    const QImage i = decoded(path, side);
    if (!directory.isEmpty()) QDir(directory).removeRecursively();
    // (the destructor waits for this thread, so `this` is there; what is queued for an object that has gone is dropped)
    QMetaObject::invokeMethod(this, [this, key, i] {
      FAsked.remove(key);
      if (i.isNull()) FNone.insert(key); else FMade.insert(key, new QImage(i), qMax(1, int(i.sizeInBytes() / 1024)));
      if (changed) changed();
    }, Qt::QueuedConnection);
  });
}
