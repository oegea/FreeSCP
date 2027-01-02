//---------------------------------------------------------------------------
// sessionurl.cpp — see sessionurl.h
//---------------------------------------------------------------------------
#include "sessionurl.h"

#include <QCoreApplication>
#include <QDir>
#include <QEvent>
#include <QFile>
#include <QFileInfo>
#include <QFileOpenEvent>
#include <QGroupBox>
#include <QLabel>
#include <QMenu>
#include <QPushButton>
#include <QSettings>
#include <QVBoxLayout>
#include <QLocalServer>
#include <QLocalSocket>
#include <QProcess>
#include <QSaveFile>
#include <QStandardPaths>
#include <QTimer>
#include <QUrl>
#include <sys/stat.h>
#include <unistd.h>

#include "prefpages.h"
#include "uicommon.h"
#include "urllogic.h"

#ifdef Q_OS_MACOS
bool macMakeDefaultUrlHandler(const QStringList & schemes, QString * error);      // sessionurl_mac.mm
#endif

namespace
{
std::function<void(const QString &)> gHandler;
QString gWaiting;                          // arrived before there was a handler: the last one

std::function<void(const QString &, const QString &)> gRefresh;
const QString kRefresh = QStringLiteral("refresh ");      // (no address begins like that)
void arrived(const QString & url)
{
  if (url.startsWith(kRefresh))
  {
    const QStringList p = url.mid(kRefresh.size()).split('|');
    if (gRefresh && p.size() == 2) gRefresh(QUrl::fromPercentEncoding(p[0].toUtf8()), QUrl::fromPercentEncoding(p[1].toUtf8()));
    return;
  }
  if (gHandler) gHandler(url); else gWaiting = url;
}

struct UrlEvents : QObject
{
  using QObject::QObject;
  bool eventFilter(QObject * o, QEvent * ev) override
  {
    if (ev->type() != QEvent::FileOpen) return QObject::eventFilter(o, ev);
    const QUrl url = static_cast<QFileOpenEvent *>(ev)->url();
    const QString text = QString::fromUtf8(url.toEncoded());
    if (!url.isLocalFile() && !text.isEmpty()) arrived(text);
    return true;
  }
};

// Where the running application listens: in a directory that belongs to this user alone, or nowhere - a URL may have a password in it.
QString socketPath()
{
  if (uiScripted() && qEnvironmentVariableIsEmpty("FREESCP_URL_SOCKET")) return QString();       // (the tests' own)
  QString dir = qEnvironmentVariable("FREESCP_URL_SOCKET");
  if (dir.isEmpty())
#ifdef Q_OS_MACOS
    dir = QDir::tempPath();
#else
    dir = QStandardPaths::writableLocation(QStandardPaths::RuntimeLocation);
#endif
  struct stat st;
  if (dir.isEmpty() || ::lstat(QFile::encodeName(dir).constData(), &st) != 0 || !S_ISDIR(st.st_mode) || st.st_uid != ::getuid() || (st.st_mode & 077) != 0) return QString();
  const QString path = dir + "/freescp-url-" + QCoreApplication::organizationName().toLower();
  return QFile::encodeName(path).size() < 100 ? path : QString();         // (the length of a socket's address is limited)
}
const int kWait = 3000;

#ifndef Q_OS_MACOS
const char * const kDesktopFile = "freescp-url-handler.desktop";
QString applicationsDir() { return QStandardPaths::writableLocation(QStandardPaths::ApplicationsLocation); }
bool run(const QString & program, const QStringList & arguments, QString * error)
{
  if (QStandardPaths::findExecutable(program).isEmpty()) { if (error) *error = T("The program \"%1\" is not installed.", program); return false; }
  QProcess p; p.start(program, arguments);
  if (p.waitForFinished(15000) && p.exitStatus() == QProcess::NormalExit && p.exitCode() == 0) return true;
  if (error) *error = QString("%1: %2").arg(program, QString::fromLocal8Bit(p.readAllStandardError()).trimmed());
  return false;
}
#endif
}

namespace sessionurl
{
void install(QCoreApplication * app) { app->installEventFilter(new UrlEvents(app)); }
void setHandler(const std::function<void(const QString &)> & handler)
{
  gHandler = handler;
  const QString url = gWaiting; gWaiting.clear();
  if (!url.isEmpty()) gHandler(url);
}

bool handOver(const QString & url)
{
  const QString path = socketPath();
  if (path.isEmpty() || !QFileInfo::exists(path)) return false;
  QLocalSocket s;
  s.connectToServer(path);
  if (!s.waitForConnected(kWait)) return false;
  s.write(url.toUtf8() + "\n");
  // "ok" when it has been taken: one that hangs is as good as none
  while (!s.canReadLine()) if (!s.waitForReadyRead(kWait)) return false;
  return s.readLine().trimmed() == "ok";
}

bool handOverRefresh(const QString & session, const QString & path)
{ return handOver(kRefresh + QString::fromLatin1(QUrl::toPercentEncoding(session)) + "|" + QString::fromLatin1(QUrl::toPercentEncoding(path))); }
void setRefresh(const std::function<void(const QString &, const QString &)> & handler) { gRefresh = handler; }

void listen()
{
  const QString path = socketPath();
  if (path.isEmpty()) return;
  { QLocalSocket other; other.connectToServer(path); if (other.waitForConnected(500)) return; }
  auto * server = new QLocalServer(qApp);
  server->setSocketOptions(QLocalServer::UserAccessOption);
  QLocalServer::removeServer(path);        // nobody answers there: left behind by a crash
  if (!server->listen(path)) { delete server; return; }
  QObject::connect(qApp, &QCoreApplication::aboutToQuit, server, [server] { server->close(); });
  QObject::connect(server, &QLocalServer::newConnection, server, [server] {
    while (QLocalSocket * s = server->nextPendingConnection())
    {
      QObject::connect(s, &QLocalSocket::disconnected, s, &QObject::deleteLater);
      QTimer::singleShot(kWait, s, [s] { s->abort(); s->deleteLater(); });
      auto read = [s] {
        if (!s->canReadLine()) { if (s->bytesAvailable() > (qint64)urllogic::kMaxUrl + 1) s->abort(); return; }
        const QString url = QString::fromUtf8(s->readLine((qint64)urllogic::kMaxUrl + 2)).trimmed();
        s->write("ok\n"); s->flush(); s->disconnectFromServer();
        QTimer::singleShot(0, qApp, [url] { arrived(url); });
      };
      QObject::connect(s, &QLocalSocket::readyRead, s, read);
      if (s->bytesAvailable() > 0) read();
    }
  });
}

#ifdef Q_OS_MACOS
bool canRegister() { return false; }
bool registered() { return true; }
bool registerHandler(QString *) { return false; }
bool unregisterHandler(QString *) { return false; }
bool makeDefault(QString * error)
{
  QStringList all; for (const std::string & s : urllogic::schemes()) all << u8(s);
  if (uiScripted()) { fprintf(stdout, "[urlhandler] default for %s\n", all.join(",").toUtf8().constData()); fflush(stdout); return true; }
  return macMakeDefaultUrlHandler(all, error);
}
#else
bool canRegister() { return true; }
bool registered() { return QFileInfo::exists(applicationsDir() + "/" + kDesktopFile); }
bool registerHandler(QString * error)
{
  // the AppImage itself, not the program in it: that one is only there while it runs
  const QString program = !qEnvironmentVariableIsEmpty("APPIMAGE") ? qEnvironmentVariable("APPIMAGE") : QCoreApplication::applicationFilePath();
  if (!urllogic::harmlessText(s8(program), false)) { if (error) *error = T("The path of the application contains characters that cannot be used."); return false; }
  QDir().mkpath(applicationsDir());
  QSaveFile f(applicationsDir() + "/" + kDesktopFile);
  const std::string text = "[Desktop Entry]\nType=Application\nName=FreeSCP\nComment=SFTP, FTP, SCP, WebDAV and S3 file manager\nExec=" + urllogic::desktopExec(s8(program)) +
                           " %u\nIcon=freescp\nTerminal=false\nNoDisplay=true\nCategories=Network;FileTransfer;\nMimeType=" + urllogic::desktopMimeTypes() + "\n";
  if (!f.open(QIODevice::WriteOnly) || f.write(text.c_str(), (qint64)text.size()) != (qint64)text.size() || !f.commit()) { if (error) *error = f.errorString(); return false; }
  run("update-desktop-database", { applicationsDir() }, nullptr);         // (not every desktop needs it)
  return true;
}
bool unregisterHandler(QString * error)
{
  QFile f(applicationsDir() + "/" + kDesktopFile);
  if (f.exists() && !f.remove()) { if (error) *error = f.errorString(); return false; }
  run("update-desktop-database", { applicationsDir() }, nullptr);
  return true;
}
bool makeDefault(QString * error)
{
  if (!registerHandler(error)) return false;
  QStringList a{ "default", kDesktopFile };
  for (const std::string & s : urllogic::schemes()) a << "x-scheme-handler/" + u8(s);
  return run("xdg-mime", a, error);
}
#endif
}

// WinSCP's Integration page, as far as it means something here
preferences::PrefPage preferences::integrationPage()
{
  auto * page = new QWidget; auto * lay = new QVBoxLayout(page);
  auto * box = new QGroupBox(T("URL addresses")); auto * v = new QVBoxLayout(box); lay->addWidget(box); lay->addStretch(1);
  auto * button = new QPushButton(T("Register to handle &URL addresses")); button->setObjectName("registerUrls"); button->setAutoDefault(false);
  auto * menu = new QMenu(button); button->setMenu(menu);
  auto * hint = new QLabel(T("Links like sftp://user@example.com/ in other applications open FreeSCP: sftp, scp, ftp, ftps, ftpes, dav, davs, s3, and the same with \"winscp-\" before them. "
                                   "Host and user name are always shown before anything is connected.") +
                           (sessionurl::canRegister() ? QString() : " " + T("macOS knows this from the application; what is chosen here is which application opens them if there are several.")));
  hint->setWordWrap(true); hint->setStyleSheet("color: gray;");
  auto * state = new QLabel; state->setObjectName("urlState"); state->setVisible(sessionurl::canRegister());
  v->addWidget(button); v->addWidget(hint); v->addWidget(state);
  auto show = [state] { state->setText(sessionurl::registered() ? T("FreeSCP is registered to handle URL addresses.") : T("FreeSCP is not registered to handle URL addresses.")); };
  show();
  auto act = [page, show](const QString & question, bool (*what)(QString *)) {
    if (!question.isEmpty() && appMessage(page, T("Confirm"), question, QMessageBox::Yes | QMessageBox::No, QMessageBox::Yes) != QMessageBox::Yes) return;
    QString error;
    if (!what(&error)) appMessage(page, T("Preferences"), T("Cannot register application to handle URL addresses.\n\n%1", error));
    show();
  };
  auto add = [menu](const QString & text, const char * name, const std::function<void()> & f) { auto * a = menu->addAction(text); a->setObjectName(name); QObject::connect(a, &QAction::triggered, menu, f); };
  if (sessionurl::canRegister()) add(T("&Register"), "urlRegister", [act] { act(T("Do you want to register FreeSCP to handle URL addresses?"), sessionurl::registerHandler); });
  add(T("Make FreeSCP &default handler\xE2\x80\xA6"), "urlDefault", [act] { act(T("Do you want FreeSCP to open all URL addresses of these protocols, instead of the application that opens them now?"), sessionurl::makeDefault); });
  if (sessionurl::canRegister()) add(T("&Unregister"), "urlUnregister", [act] { act(T("Do you want to unregister FreeSCP from handling all URL addresses?"), sessionurl::unregisterHandler); });
  PrefPage p; p.name = TN("Integration"); p.widget = page; p.apply = [](QSettings &) {};
  return p;
}
