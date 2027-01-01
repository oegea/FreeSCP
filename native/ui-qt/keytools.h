//---------------------------------------------------------------------------
// keytools.h — the tools for private keys of WinSCP's Advanced > SSH > Authentication (and its command
// "Install Public Key into Server"): make a key pair, show the public key, add it to an account.
//---------------------------------------------------------------------------
#ifndef WINSCP_UIQT_KEYTOOLS_H
#define WINSCP_UIQT_KEYTOOLS_H

#include <QString>
#include <functional>
#include "enginebridge.h"

class QWidget;

namespace keytools {

// Opens a session with the Connecting window (the main window's); it becomes the active one.
void setConnect(const std::function<engine::ConnectResult(const engine::ConnectOptions &)> & connect);

// A key pair made by the system's ssh-keygen (WinSCP: PuTTYgen). Never writes over a file that is there.
bool canGenerate();
QString generateKeyPair(QWidget * parent);      // the private key's file, or "" (cancelled, failed: reported)

// Lets the user choose one of the keys of the running agent. Returns the file with its public part, which stands for it as the private key of a
// site - kept beside the engine's settings; "" = cancelled, or reported. `current`: the file the site has now.
QString chooseAgentKey(QWidget * parent, const QString & current);

void displayPublicKey(QWidget * parent, const QString & keyFile);

// Asks which key (`keyFile`: the proposal and the answer) and adds it to ~/.ssh/authorized_keys of the active session's
// account - or of `site`'s, over a connection of its own. True: a key was installed, or was there already.
bool installPublicKey(QWidget * parent, const engine::ConnectOptions * site, QString & keyFile);

} // namespace keytools

#endif
