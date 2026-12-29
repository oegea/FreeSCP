//---------------------------------------------------------------------------
// customcommands.h - WinSCP's custom commands: the list the user keeps (Preferences > Commands), the
// Add / Edit / ad hoc dialog (source/forms/CustomCommand.cpp), the questions a command asks before it
// runs ("!?prompt?default!"), its results, and running local ones. Which files a command gets and the
// remote ones are in main.cpp / the engine bridge.
//---------------------------------------------------------------------------
#ifndef WINSCP_UIQT_CUSTOMCOMMANDS_H
#define WINSCP_UIQT_CUSTOMCOMMANDS_H

#include "enginebridge.h"
#include <QString>
#include <QStringList>
#include <memory>
#include <vector>

class QDialog;
class QWidget;

namespace customcommands
{
struct Command
{
  QString name, command;
  bool local = false;
  bool directories = false;    // "Apply to directories"
  bool recursive = false;      // "Execute recursively"
  bool showResults = false;    // remote only
  bool copyResults = false;
  bool remoteFiles = false;    // local only: hand over the remote paths instead of downloading the files
  QString shortcut;            // QKeySequence::PortableText
  bool adHoc = false;          // typed for once (Enter...): it has no name of its own
};
typedef std::vector<Command> List;

List defaults();
List load();                   // the defaults until the list has been saved once
void save(const List & list);

enum class Mode { Add, Edit, AdHoc };
// `taken`: keyboard shortcuts in use elsewhere (portable text). False = cancelled.
bool editDialog(QWidget * parent, Command & c, Mode mode, const List & list, const QStringList & taken);
// The Preferences page; it edits `items`.
QWidget * preferencesPage(QDialog * dialog, const std::shared_ptr<List> & items, const QStringList & taken);

// Asks what the command wants to know and puts it in. False = cancelled, or `error`.
bool ask(QWidget * parent, const Command & c, const QString & localDir, QString & answered, QString & error);
// Starts a finished local command and does not wait for it.
bool startLocal(const engine::LocalCommandLine & line, const QString & dir);
// Runs a finished local command line with /bin/sh in `dir` and waits, with a window to stop it.
// False = stopped, or it could not be run (`error`). Its exit code is not judged, as in WinSCP.
bool runLocal(QWidget * parent, const QString & name, const engine::LocalCommandLine & line, const QString & dir, QString * output, QString & error);
void showResults(QWidget * parent, const QString & name, const QStringList & lines);
}

#endif
