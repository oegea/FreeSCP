//---------------------------------------------------------------------------
// extensions.h - WinSCP's extensions: scripts that describe themselves (extensionlogic.h), in a directory of the user. They are custom
// commands that cannot be edited here, but have options (TCustomCommandOptionsDialog, source/forms/Custom.cpp).
//---------------------------------------------------------------------------
#ifndef WINSCP_UIQT_EXTENSIONS_H
#define WINSCP_UIQT_EXTENSIONS_H

#include <QString>
#include <QStringList>
#include <QVariantMap>
#include <functional>

#include "customcommands.h"
#include "extensionlogic.h"

namespace extensions
{
QString directory();                              // where they are; it may not exist yet
customcommands::List load();                      // those that can be used, in the order of Preferences. Of the others the log says why.
void saveOrder(const customcommands::List & list);        // ...and their keyboard shortcuts
// Its command, with the values of its options: `values` (by extensionlogic::optionKey), or the stored ones
// `foreign`: the keys of values that are not the extension's own, though they may look like it
QString commandOf(const customcommands::Command & c, const QVariantMap & values, const QString & site, const QStringList & foreign = QStringList());
QVariantMap storedValues();
// Asks for the options that are to be asked about before each run, and returns the command. False: cancelled.
// `complete` fills in the patterns of a default ("!/").
bool askOptions(QWidget * parent, const customcommands::Command & c, const QString & site, const std::function<QString(const QString &)> & complete, QString & command);

// What is done in Preferences, until it is accepted
class Changes
{
public:
  ~Changes();                                     // not accepted: a file that was added is gone again
  // "Add Extension": asks for the path or the address. The new one, or false
  bool add(QWidget * parent, const customcommands::List & list, customcommands::Command & added);
  bool configure(QWidget * parent, customcommands::Command & c, const QString & site, const customcommands::List & list, const QStringList & taken);
  void remove(const customcommands::Command & c);
  void accept(QWidget * parent, const customcommands::List & list);
private:
  QVariantMap FValues = storedValues(); QStringList FAdded, FRemoved;
};
}

#endif
