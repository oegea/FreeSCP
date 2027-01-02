//---------------------------------------------------------------------------
// thumbnails.h - the pictures of WinSCP's view Thumbnails (TThumbnailDownloadQueueItem, source/windows/TerminalManager.cpp): made when a tile is
// painted for the first time, only of what can be seen, one remote file after the other, in the background. Nothing is read or downloaded for
// them in any other view.
//---------------------------------------------------------------------------
#ifndef WINSCP_UIQT_THUMBNAILS_H
#define WINSCP_UIQT_THUMBNAILS_H

#include <QCache>
#include <QImage>
#include <QList>
#include <QObject>
#include <QSet>
#include <QString>
#include <QThreadPool>
#include <QTimer>
#include <functional>

class Thumbnails : public QObject
{
public:
  struct File
  {
    bool remote = false; int session = 0;
    QString dir, name; qint64 size = 0, time = 0;
    QString key() const { return QString("%1|%2|%3|%4|%5").arg(remote ? session : 0).arg(dir, name).arg(size).arg(time); }
  };
  std::function<bool(const File &)> wanted;       // can it (still) be seen?
  std::function<void()> changed;                  // there is a new one: paint again
  static bool possible(const QString & name, qint64 size);      // a picture, and not too large (WinSCP's masks and limit)
  // `side`: in pixels of the screen. Null: there is none, or not yet
  QImage of(const File & file, int side);
  void again() { FNone.clear(); }                 // the directory has been read: what could not be had before may be there now
  ~Thumbnails() override;
  explicit Thumbnails(QObject * parent);
private:
  struct Job { File file; int side = 0; };
  void next();
  void fetched();
  void make(const Job & job, const QString & path, const QString & directory);
  QCache<QString, QImage> FMade{ 64 * 1024 };     // (by kilobytes)
  QSet<QString> FNone, FAsked; QList<Job> FWaiting;
  Job FFetching; int FId = 0; QString FInto;      // the remote file that is being downloaded, and its directory
  bool FStopped = false, FTooLarge = false;       // ...is not wanted for now; has more in it than the listing said
  QThreadPool FPool; QTimer FTimer;
};

#endif
