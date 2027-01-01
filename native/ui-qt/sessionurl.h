//---------------------------------------------------------------------------
// sessionurl.h — session URLs from outside (sftp://user@host/dir/): the command line, macOS's URL events, a second start of the
// application; and registering FreeSCP for them (WinSCP: Preferences > Integration). What to do with a URL is main.cpp's.
//---------------------------------------------------------------------------
#ifndef WINSCP_UIQT_SESSIONURL_H
#define WINSCP_UIQT_SESSIONURL_H

#include <QString>
#include <QStringList>
#include <functional>

class QCoreApplication;
class QWidget;

namespace sessionurl
{
// To be called as soon as there is an application: the first event may be a URL. Kept until `handler` is set.
void install(QCoreApplication * app);
void setHandler(const std::function<void(const QString & url)> & handler);

// Is FreeSCP running already? Then it gets the URL, and true is returned: this process has nothing left to do.
bool handOver(const QString & url);
// The same for "-refresh": the window reads a directory again. Empty: of every session, whatever it shows. False: there is no window.
bool handOverRefresh(const QString & session, const QString & path);
void setRefresh(const std::function<void(const QString & session, const QString & path)> & handler);
// From now on this process takes the URLs of later ones (unless another one does).
void listen();

//--- registration: only when the user asks for it ---
bool canRegister();                        // Linux: a .desktop file of the user's. On macOS the application bundle says what it opens
bool registered();
bool registerHandler(QString * error);
bool unregisterHandler(QString * error);
bool makeDefault(QString * error);         // the system's default for all of the protocols
}

#endif
