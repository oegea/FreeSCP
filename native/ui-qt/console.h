//---------------------------------------------------------------------------
// console.h - WinSCP's console (source/forms/Console.cpp): a command in the shell of the server, or one of the FTP protocol, and what it
// prints; and the command line below the panels of the Commander (CommandLineToolbar in ScpCommander.dfm).
//
// What is typed stays private: it is in no log, and what looks like a password (or begins with a blank) is not in the history either.
// What the server prints is text: control characters are shown, never obeyed.
//---------------------------------------------------------------------------
#ifndef WINSCP_UIQT_CONSOLE_H
#define WINSCP_UIQT_CONSOLE_H

#include <QString>
#include <QStringList>
#include <QWidget>
#include <functional>

#include "consoletext.h"

class QComboBox;
class QLabel;
class QLineEdit;

namespace console
{
struct Host
{
  QString directory;                        // the current one of the session
  std::function<bool()> ready;              // opens the shell session again if the last command has ended it; tells why it cannot
  std::function<void(bool)> busy;           // a command begins to run / has ended
};
struct Outcome
{
  bool ran = false;                         // a command has run: files and directories may be different ones
  QString directory;                        // the current one afterwards
};
// `command`: run at once. Comes back when the window is closed.
Outcome show(QWidget * parent, const QString & command, const Host & host);

bool running();                             // a command runs
void stop();                                // cancels it, and closes the window
}

class CommandLine : public QWidget
{
public:
  explicit CommandLine(QWidget * parent = nullptr);
  // Whose command line it is: the server's or this computer's (each has its own history), and whether it can be used
  void setSide(bool remote, bool enabled);
  void insert(const QStringList & names);   // "Insert to Command Line"
  void enter();                             // the focus goes into it
  std::function<bool(const QString & command, bool remote)> onExecute;      // false: it was not run, and stays there
  std::function<void()> onLeave;            // the focus goes back to the panel

protected:
  bool eventFilter(QObject * o, QEvent * ev) override;

private:
  void fill();
  QLabel * FPrompt; QComboBox * FCombo; QLineEdit * FEdit;
  bool FRemote = false;
};

#endif
