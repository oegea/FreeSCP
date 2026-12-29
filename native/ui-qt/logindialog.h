//---------------------------------------------------------------------------
// logindialog.h — the Login dialog (sites + Session form + Advanced: proxy / SSH tunnel / FTP),
// folders, workspaces, and the authentication prompt (password, passphrase, keyboard-interactive / 2FA).
//---------------------------------------------------------------------------
#ifndef WINSCP_UIQT_LOGINDIALOG_H
#define WINSCP_UIQT_LOGINDIALOG_H

#include <QIcon>
#include <QString>
#include <QStringList>
#include <functional>
#include <vector>
#include <string>
#include "enginebridge.h"
#include "sites.h"

class QMenu;
class QWidget;

struct LoginParams
{
  bool ok = false;
  engine::ConnectOptions o;
  // Login pressed on a site folder or a workspace: open all of it (`o` is not used)
  QString folder, workspace;
};

// What the dialog's Tools menu offers of the rest of the program.
struct LoginTools { std::function<void(QWidget * parent)> checkForUpdates; std::function<void()> preferences, about; };
void setLoginTools(const LoginTools & t);

// Shows the Login dialog. `preset` (optional) pre-fills the form.
LoginParams showLoginDialog(QWidget * parent, const engine::ConnectOptions * preset = nullptr);

// A Login dialog that is open and in which nothing has been chosen or typed yet is closed: something else is to be opened.
void closeBlankLogin();

// Colors of sessions (0xRRGGBB, 0 = none): the icon of one, and WinSCP's menu to choose one.
QIcon sessionColorIcon(int color);
QIcon sessionIcon(int color);          // the computer of a site or a tab, its screen in that color
void fillColorMenu(QMenu * m, QWidget * parent, int current, const std::function<void(int)> & choose);

// "SFTP", "SCP", "FTP", "WebDAV", "S3".
QString protocolName(engine::Protocol p);
// One line describing the non-default connection route ("SSH tunnel via u@h · SOCKS5 proxy h:1080");
// empty when the connection is direct.
QString routeSummary(const engine::ConnectOptions & o);

// Asks the user the questions of an authentication prompt. Returns false if cancelled.
// Headless runs take the answers from WINSCP_PROMPT_ANSWERS ("a|b|c", consumed in order) and cancel
// when it runs out.
bool showAuthPrompt(QWidget * parent, const engine::PromptRequest & rq, std::vector<std::string> & answers);
// The engine's questions while a session opens (server identity first): see engine::ServerQuery.
int askServerQuery(QWidget * parent, const engine::ServerQuery & q);

#endif
