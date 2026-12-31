//---------------------------------------------------------------------------
// keepuptodate.cpp — see keepuptodate.h.
//
// The local tree is polled (path, size, time of every entry): portable, and it also sees a file
// rewritten in place, which directory-change notifications do not report on every platform. Each
// difference is synchronized through the engine's own Synchronize (local -> remote), restricted to
// the directories that changed (keeplogic.h), on a worker thread so Stop stays responsive.
//---------------------------------------------------------------------------
#include "keepuptodate.h"
#include "history.h"

#include <QCheckBox>
#include <QCloseEvent>
#include <QDateTime>
#include <QDialog>
#include <QDir>
#include <QDirIterator>
#include <QElapsedTimer>
#include <QFileDialog>
#include <QFileInfo>
#include <QGroupBox>
#include <QHBoxLayout>
#include <QLabel>
#include <QLineEdit>
#include <QListWidget>
#include <QPushButton>
#include <QSettings>
#include <QTimer>
#include <QVBoxLayout>
#include <algorithm>
#include <memory>
#include <thread>

#include "enginebridge.h"
#include "keeplogic.h"
#include "uicommon.h"
#include "transferdialog.h"

namespace {

keeplogic::Snapshot takeSnapshot(const QString & root, bool subdirs, int * entries)
{
  keeplogic::Snapshot snap;
  const QDir base(root);
  QDirIterator it(root, QDir::AllEntries | QDir::Hidden | QDir::System | QDir::NoDotAndDotDot,
                  subdirs ? QDirIterator::Subdirectories : QDirIterator::NoIteratorFlags);
  while (it.hasNext())
  {
    it.next();
    const QFileInfo fi = it.fileInfo();
    keeplogic::Stamp st;
    st.isDir = fi.isDir() && !fi.isSymLink();
    st.size = st.isDir ? 0 : fi.size();
    st.mtimeMs = fi.lastModified().toMSecsSinceEpoch();
    snap[s8(base.relativeFilePath(fi.filePath()))] = st;
  }
  if (entries) *entries = static_cast<int>(snap.size());
  return snap;
}

class KeepDialog : public QDialog
{
public:
  KeepDialog(QWidget * parent, const KeepUpToDateContext & ctx) : QDialog(parent), FCtx(ctx)
  {
    setWindowTitle(T("Keep remote directory up to date"));
    resize(620, 460);
    auto * all = new QVBoxLayout(this);
    auto * dirs = new QGroupBox(T("Directories")); auto * lay = new QVBoxLayout(dirs); all->addWidget(dirs);

    auto * watchLabel = new QLabel(T("&Watch for changes in the local directory:"));
    lay->addWidget(watchLabel);
    auto * localRow = new QHBoxLayout;
    FLocal = new QLineEdit(ctx.localDir); FLocal->setObjectName("local"); watchLabel->setBuddy(FLocal);
    auto * browse = new QPushButton(T("B&rowse\xE2\x80\xA6"));
    localRow->addWidget(history::dropDown(nullptr, FLocal, history::LocalDirectory), 1); localRow->addWidget(browse);
    lay->addLayout(localRow);
    auto * remoteLabel = new QLabel(T("\xE2\x80\xA6" "and automatically reflect them on the &remote directory:"));
    FRemote = new QLineEdit(ctx.remoteDir); FRemote->setObjectName("remote");
    remoteLabel->setBuddy(FRemote);
    lay->addWidget(remoteLabel); lay->addWidget(history::dropDown(nullptr, FRemote, history::RemoteDirectory));
    lay = all;

    auto * opts = new QGroupBox(T("Synchronize options"));
    auto * ol = new QGridLayout(opts);
    QSettings s;
    FDelete = new QCheckBox(T("&Delete files")); FDelete->setObjectName("delete"); FDelete->setToolTip(T("Delete files (a file removed locally is removed on the server)"));
    FDelete->setChecked(s.value("keepuptodate/delete", false).toBool());
    FExisting = new QCheckBox(T("&Existing files only")); FExisting->setObjectName("existing");
    FExisting->setChecked(s.value("keepuptodate/existingOnly", false).toBool());
    FSubdirs = new QCheckBox(T("Update &subdirectories")); FSubdirs->setObjectName("subdirs");
    FSubdirs->setChecked(s.value("keepuptodate/subdirs", true).toBool());
    FInitial = new QCheckBox(T("Synchronize the whole directory when &starting")); FInitial->setObjectName("initial");
    FInitial->setChecked(s.value("keepuptodate/initial", false).toBool());
    ol->addWidget(FDelete, 0, 0); ol->addWidget(FSubdirs, 1, 0); ol->addWidget(FExisting, 0, 1); ol->addWidget(FInitial, 1, 1);        // (WinSCP's places)
    lay->addWidget(opts);
    // TSynchronizeDialog::ActualCopyParamAttrs
    const int limits = engine::transferLimits(engine::TransferSide::Upload) | engine::tlNoTime | engine::tlNoNewerOnly;
    FTransfer = new TransferChoice(this, false, [limits] { return limits; });
    lay->addWidget(FTransfer->box());

    FLog = new QListWidget; FLog->setObjectName("log");
    FLog->setAlternatingRowColors(true);
    lay->addWidget(FLog, 1);
    FStatus = new QLabel(T("Not watching.")); FStatus->setStyleSheet("color: gray;");
    lay->addWidget(FStatus);

    auto * btns = new QHBoxLayout;
    FStart = new QPushButton(T("&Start")); FStart->setDefault(true);
    FStop = new QPushButton(T("S&top")); FStop->setEnabled(false);
    FClose = new QPushButton(T("&Close"));
    for (QPushButton * b : FTransfer->buttons()) btns->addWidget(b);
    btns->addStretch(1); btns->addWidget(FStart); btns->addWidget(FStop); btns->addWidget(FClose);
    auto * help = new QPushButton; btns->addWidget(help); helpbutton::attach(*this, "keepuptodate", help);
    lay->addLayout(btns);

    FTimer = new QTimer(this);
    connect(FTimer, &QTimer::timeout, this, [this] { poll(); });
    connect(FStart, &QPushButton::clicked, this, [this] { start(); });
    connect(FStop, &QPushButton::clicked, this, [this] { stop(); });
    connect(FClose, &QPushButton::clicked, this, [this] { close(); });
    connect(browse, &QPushButton::clicked, this, [this] {
      const QString d = QFileDialog::getExistingDirectory(this, T("Local directory to watch"), FLocal->text());
      if (!d.isEmpty()) FLocal->setText(d);
    });
  }

  void start()
  {
    if (FWatching) return;
    FRoot = QDir::cleanPath(FLocal->text().trimmed());
    FRemoteRoot = FRemote->text().trimmed();
    while (FRemoteRoot.size() > 1 && FRemoteRoot.endsWith('/')) FRemoteRoot.chop(1);
    if (FRoot.isEmpty() || !QFileInfo(FRoot).isDir())
    { appMessage(this, windowTitle(), T("The local directory \"%1\" does not exist.", FLocal->text())); return; }
    if (FRemoteRoot.isEmpty()) { appMessage(this, windowTitle(), T("Enter the remote directory.")); return; }
    // the remote directory must exist and be readable before anything is deleted or uploaded on its account
    if (!FCtx.acquire || !FCtx.acquire()) { appMessage(this, windowTitle(), T("Another operation is running. Try again when it has finished.")); return; }
    std::string err;
    for (const engine::DirEntry & e : engine::listRemoteDir(s8(FRemoteRoot), &err))
      if (e.undecryptable && err.empty()) err = s8(T("There are names in it that cannot be decrypted with the encryption key of this session."));
    if (FCtx.release) FCtx.release();
    if (!err.empty()) { appMessage(this, windowTitle(), T("The remote directory \"%1\" cannot be opened:\n\n%2", FRemoteRoot, u8(err))); return; }

    QSettings s;
    s.setValue("keepuptodate/delete", FDelete->isChecked()); s.setValue("keepuptodate/subdirs", FSubdirs->isChecked());
    s.setValue("keepuptodate/initial", FInitial->isChecked()); s.setValue("keepuptodate/existingOnly", FExisting->isChecked());
    FWatching = true; FStopping = false;
    if (FCtx.started) FCtx.started(FRoot);
    history::remember(history::LocalDirectory, FLocal->text()); history::remember(history::RemoteDirectory, FRemote->text());
    for (QWidget * w : std::initializer_list<QWidget *>{ FLocal, FRemote, FDelete, FExisting, FSubdirs, FInitial, FStart, FTransfer->box(), FTransfer->buttons()[0], FTransfer->buttons()[1] }) w->setEnabled(false);
    FStop->setEnabled(true);
    int n = 0;
    FSnapshot = takeSnapshot(FRoot, FSubdirs->isChecked(), &n);
    line(said("Watching %1 (%2 entries) -> %3", FRoot, n, FRemoteRoot));
    setStatus();
    FTimer->start(1000);
    if (FInitial->isChecked()) synchronize(std::vector<std::string>{ std::string() });
  }

  void stop()
  {
    if (!FWatching) return;
    FTimer->stop();
    if (FBusy) { FStopping = true; FStatus->setText(T("Stopping after the current synchronization\xE2\x80\xA6")); FStop->setEnabled(false); return; }
    FWatching = false; FStopping = false;
    for (QWidget * w : std::initializer_list<QWidget *>{ FLocal, FRemote, FDelete, FExisting, FSubdirs, FInitial, FStart, FTransfer->box(), FTransfer->buttons()[0], FTransfer->buttons()[1] }) w->setEnabled(true);
    FStop->setEnabled(false);
    line(said("Stopped."));
    setStatus();
    if (FCloseWhenStopped) accept();
  }

  // scripted runs
  void startSoonAndStopAfter(int ms)
  {
    QTimer::singleShot(50, this, [this] { start(); if (!FWatching) { reject(); } });
    QTimer::singleShot(ms, this, [this] { stopAndClose(); });
  }
  void stopAndClose() { FCloseWhenStopped = true; if (FWatching) stop(); else accept(); }
  QStringList logLines() const { QStringList out; for (int i = 0; i < FLog->count(); ++i) out << FLog->item(i)->text(); return out; }

protected:
  void closeEvent(QCloseEvent * e) override
  {
    if (FWatching) { FCloseWhenStopped = true; stop(); if (FWatching) { e->ignore(); return; } }
    e->accept();
  }
  void reject() override { close(); }      // Escape: stop first

private:
  // in the window in the user's language, in the log in English
  struct Line { QString shown, logged; };
  template <class... A> static Line said(const char * english, const A &... args)
  { return { T(english, args...), filled(english, args...) }; }
  void line(const Line & text)
  {
    const QString l = QDateTime::currentDateTime().toString("HH:mm:ss") + "  " + text.shown;
    FLog->addItem(l); FLog->scrollToBottom();
    while (FLog->count() > 2000) delete FLog->takeItem(0);
    if (FCtx.log) FCtx.log("[keep up to date] " + text.logged);
  }
  void setStatus()
  {
    FStatus->setText(!FWatching ? T("Not watching.")
                     : T("Watching for changes\xE2\x80\xA6  %1 change(s) synchronized, %2 error(s).", FDone, FErrors));
  }

  void poll()
  {
    if (!FWatching || FBusy) return;
    if (!QFileInfo(FRoot).isDir()) { line(said("The local directory is gone.")); ++FErrors; stop(); return; }
    QElapsedTimer t; t.start();
    keeplogic::Snapshot now = takeSnapshot(FRoot, FSubdirs->isChecked(), nullptr);
    FTimer->setInterval(qBound(1000, int(t.elapsed()) * 20, 30000));     // a big tree is scanned less often
    std::vector<std::string> roots = keeplogic::changedRoots(FSnapshot, now);
    if (!roots.empty())
    {
      // A file still being written changes again at the next poll: wait until two polls agree.
      if (!(now == FPending)) { FPending = now; return; }
      FPending.clear();
      FSnapshot = now;
    }
    // Directories whose synchronization failed are tried again - those only, never "everything"
    // (with "Delete files" that would remove remote files in directories that never changed) -
    // and not more often than every ten seconds.
    if (!FRetry.empty() && (!roots.empty() || FRetryTimer.elapsed() >= 10000))
    {
      for (const std::string & r : FRetry)
      {
        std::string d = r;      // a directory that is gone meanwhile: its nearest ancestor that exists
        while (!d.empty() && !QFileInfo(FRoot + "/" + u8(d)).isDir()) d = keeplogic::parentOf(d);
        roots.push_back(d);
      }
      FRetry.clear();
      std::sort(roots.begin(), roots.end());
      roots.erase(std::unique(roots.begin(), roots.end()), roots.end());
      std::vector<std::string> minimal;
      for (const std::string & d : roots)
      {
        bool covered = false;
        for (const std::string & o : roots) if (o != d && keeplogic::covers(o, d)) { covered = true; break; }
        if (!covered) minimal.push_back(d);
      }
      roots = minimal;
    }
    if (roots.empty()) return;
    synchronize(roots);
  }

  void synchronize(const std::vector<std::string> & roots)
  {
    if (!FCtx.acquire || !FCtx.acquire()) { line(said("Another operation is running: will retry.")); FRetry = roots; FRetryTimer.start(); return; }
    FBusy = true;
    FStatus->setText(T("Synchronizing\xE2\x80\xA6"));
    const std::string local = s8(FRoot), remote = s8(FRemoteRoot);
    const bool del = FDelete->isChecked(), subdirs = FSubdirs->isChecked(), existing = FExisting->isChecked();
    // TSynchronizeDialog::GetCopyParams: files that do not keep their time would look changed for ever
    engine::TransferSettings xfer = FTransfer->settings(); xfer.preserveTime = true; xfer.newerOnly = false;
    struct Result { QList<Line> lines; int done = 0, errors = 0; std::vector<std::string> failed; };
    auto result = std::make_shared<Result>();
    std::thread([this, roots, local, remote, del, subdirs, existing, xfer, result] {
      for (const std::string & rel : roots)
      {
        const std::string l = rel.empty() ? local : local + "/" + rel;
        const std::string r = rel.empty() ? remote : (remote == "/" ? "/" + rel : remote + "/" + rel);
        const QString where = rel.empty() ? QString() : u8(rel) + "/";
        std::string err;
        // A local directory that is not on the server yet (it was there before watching started, or
        // its upload failed): there is nothing to compare with - upload it, from the highest
        // directory that is missing. Never fall back to synchronizing a parent: with "Delete
        // files" that would remove remote files in directories nothing changed in.
        if (!rel.empty())
        {
          std::string probe;
          engine::listRemoteDir(r, &probe);
          if (!probe.empty())
          {
            std::string child = rel, anc = keeplogic::parentOf(rel), ancRemote;
            bool found = false, there = false;      // there: listed, and cannot be opened
            for (;;)
            {
              ancRemote = anc.empty() ? remote : (remote == "/" ? "/" + anc : remote + "/" + anc);
              std::string e2; const std::vector<engine::DirEntry> in = engine::listRemoteDir(ancRemote, &e2);
              if (e2.empty())
              {
                found = true;
                const std::string name = child.substr(child.rfind('/') + 1);
                for (const engine::DirEntry & e : in) there = there || (!e.isParent && e.name == name);
                break;
              }
              if (anc.empty()) break;
              child = anc; anc = keeplogic::parentOf(anc);
            }
            // ("Existing files only": what is not on the server stays away from it, with all that is in it)
            if (existing && found && !there) continue;
            if (existing) { result->lines << said("Error in %1: %2", where, u8(probe).section('\n', 0, 0)); ++result->errors; result->failed.push_back(rel); continue; }
            std::string upErr;
            if (found && engine::uploadToRemote(local + "/" + child, ancRemote, &upErr, false, &xfer)) { result->lines << said("Upload  %1/", u8(child)); ++result->done; }
            else { result->lines << said("Error in %1: %2", where, u8(found ? upErr : probe).section('\n', 0, 0)); ++result->errors; result->failed.push_back(rel); }
            continue;
          }
        }
        const std::vector<engine::SyncItem> items = engine::synchronizeCollect(l, r, 0, del, &err, subdirs, &xfer, existing);
        if (!err.empty()) { result->lines << said(where.isEmpty() ? TN("Error in the directory: %2") : TN("Error in %1: %2"), where, u8(err).section('\n', 0, 0)); ++result->errors; result->failed.push_back(rel); engine::synchronizeRelease(); continue; }
        if (!items.empty())
        {
          std::string applyErr;
          const bool ok = engine::synchronizeApply(&applyErr);
          for (const engine::SyncItem & it : items)
            
            {
              const QString at = "  " + where + u8(it.name) + (it.isDir ? "/" : "");
              result->lines << Line{ T(u8(it.action)) + at, u8(it.action) + at };
            }
          if (ok) result->done += static_cast<int>(items.size());
          else { result->lines << said("Error: %1", u8(applyErr).section('\n', 0, 0)); ++result->errors; result->failed.push_back(rel); }
        }
        engine::synchronizeRelease();
      }
      QMetaObject::invokeMethod(this, [this, result] {
        if (FCtx.release) FCtx.release();
        for (const Line & l : result->lines) line(l);
        FDone += result->done; FErrors += result->errors;
        FBusy = false;
        if (!result->failed.empty()) { FRetry = result->failed; FRetryTimer.start(); }
        setStatus();
        if (FStopping) stop();
      }, Qt::QueuedConnection);
    }).detach();
  }

  KeepUpToDateContext FCtx;
  TransferChoice * FTransfer;
  QLineEdit * FLocal, * FRemote;
  QCheckBox * FDelete, * FExisting, * FSubdirs, * FInitial;
  QListWidget * FLog;
  QLabel * FStatus;
  QPushButton * FStart, * FStop, * FClose;
  QTimer * FTimer;
  QString FRoot, FRemoteRoot;
  keeplogic::Snapshot FSnapshot, FPending;
  std::vector<std::string> FRetry;      // directories to synchronize again after an error
  QElapsedTimer FRetryTimer;
  bool FWatching = false, FBusy = false, FStopping = false, FCloseWhenStopped = false;
  int FDone = 0, FErrors = 0;
};

} // namespace

void showKeepUpToDateDialog(QWidget * parent, const KeepUpToDateContext & context)
{
  KeepDialog d(parent, context);
  const QString dir = qEnvironmentVariable("WINSCP_DIALOG_SHOTS");
  bool okMs = false; const int ms = qEnvironmentVariable("WINSCP_KEEP_MS").toInt(&okMs);
  if (okMs && ms > 0)
  {
    QTimer::singleShot(30, &d, [&d] { applyDialogPresets(d, "keepuptodate"); });
    d.startSoonAndStopAfter(ms);
    if (!dir.isEmpty()) QTimer::singleShot(qMax(300, ms - 300), &d, [&d, dir] { d.grab().save(dir + "/keepuptodate.png"); });
    // The log is printed as it grows. WINSCP_KEEP_UNTIL="text|text": when all of it has been said, a moment more, and not the whole WINSCP_KEEP_MS
    int printed = 0; QStringList awaited = qEnvironmentVariable("WINSCP_KEEP_UNTIL").split('|', Qt::SkipEmptyParts); bool ending = awaited.isEmpty();
    const auto print = [&] {
      const QStringList lines = d.logLines();
      for (; printed < lines.size(); ++printed)
      {
        fprintf(stdout, "[keep] %s\n", lines[printed].toUtf8().constData());
        for (int i = awaited.size() - 1; i >= 0; --i) if (lines[printed].contains(awaited[i])) awaited.removeAt(i);
      }
      fflush(stdout);
      if (!ending && awaited.isEmpty())
      {
        ending = true;
        if (!dir.isEmpty()) d.grab().save(dir + "/keepuptodate.png");
        QTimer::singleShot(1500, &d, [&d] { d.stopAndClose(); });
      } };
    QTimer look; QObject::connect(&look, &QTimer::timeout, &d, print); look.start(50);
    d.exec();
    look.stop(); print();
    return;
  }
  if (!dir.isEmpty() || uiScripted())      // a scripted run without WINSCP_KEEP_MS: render and close
  {
    QTimer::singleShot(250, &d, [&d, dir] { if (!dir.isEmpty()) d.grab().save(dir + "/keepuptodate.png"); d.close(); });
  }
  d.exec();
}
