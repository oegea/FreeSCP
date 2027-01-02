//---------------------------------------------------------------------------
// transferdialog.h — WinSCP's "Transfer Settings": how files are transferred (text/binary, timestamps, permissions,
// file mask, speed limit), the named presets of them, and where they can be chosen: the toolbar, Preferences >
// Transfer, and for one transfer only the Upload / Download and Synchronize dialogs.
//---------------------------------------------------------------------------
#ifndef WINSCP_UIQT_TRANSFERDIALOG_H
#define WINSCP_UIQT_TRANSFERDIALOG_H

#include <QGroupBox>
#include <QObject>
#include <QString>
#include <QStringList>
#include <QList>
#include <QPushButton>
#include <functional>
#include <memory>
#include "enginebridge.h"

class QDialog;
class QLabel;
class QMenu;
class QWidget;

// Edit `settings` in a dialog; returns true if the user confirmed (settings then hold the result). `limits`
// (engine::TransferLimit) is what cannot be used there, and is gray.
bool showTransferSettingsDialog(QWidget * parent, engine::TransferSettings & settings, int limits = 0);

// "Transfer type: Text; File mask: *.txt", as WinSCP says it.
QString transferSummary(const engine::TransferSettings & settings, int limits = 0);

// Checks the masks and the permissions string; on failure returns false and a message for the user.
bool validateTransferSettings(const engine::TransferSettings & settings, QString * error);

namespace presets
{
// What Preferences > Transfer edits. The first set has no name: WinSCP's "Default".
struct Store
{
  engine::TransferSettings standard;
  std::vector<engine::TransferPreset> list = engine::defaultTransferPresets();
  bool announce = true;                          // say it when a preset is selected by its rule
};
QString plainName(QString name);                 // without the '&' of the menu's shortcut; "Default" for an empty one
bool same(const Store & a, const Store & b);
int indexOf(const Store & s, const QString & name);        // -1: "Default", or there is none of that name
// A preset as it is used. How transfers are resumed is no part of the presets (WinSCP: Preferences > Endurance).
engine::TransferSettings settingsOf(const Store & s, const QString & name);

// Before anything else reads the settings: only the first QSettings object is told that the file is damaged (INI, Linux), the
// later ones get what could be read of it - half a set, for example text mode for every file.
void noteSettingsFile();
// Reads the settings file. What cannot be understood (damaged, or written by a newer version) is not used, not even
// partly - text mode where it was not meant ruins files: the defaults apply, and `problems` says it to the user.
Store load(QStringList * problems);

// The presets of the application, and the one in use ("" = Default). `changed` is called after every change.
const Store & store();
void setStore(const Store & s, bool save = true);
QString current();
void onChanged(const std::function<void()> & f);
// As with the toolbar's list. Like in WinSCP: chosen while no rule applies, it is what is returned to later.
void choose(const QString & name);
// WinSCP's TransferPresetAutoSelect: another server or directory is shown. True if the preset in use has changed;
// `message` is then what to say about it.
struct Announcement { QString title, details; };
bool autoSelect(const engine::TransferRule & where, Announcement * message);

// Opens Preferences > Transfer (set by the main window)
void onConfigure(const std::function<void(QWidget *)> & f);
void configure(QWidget * parent);

// The page of Preferences. `here`: what a rule for the current session and directories would be, if there is one.
QWidget * preferencesPage(QDialog * dialog, std::shared_ptr<Store> s, const engine::TransferRule * here);
// The menu of the toolbar's list: the presets, what the one under the mouse does, Configure...
void fillToolbarMenu(QMenu * menu);
}

// The "Transfer settings" box and the button with its list in the dialogs that start something: a choice for that one
// transfer. The preset in use stays what it is, unless "Set as Default" is ticked.
class TransferChoice : public QObject
{
public:
  TransferChoice(QDialog * dialog, bool canSetDefault, const std::function<int()> & limits);
  QGroupBox * box() const { return FBox; }
  // "Transfer settings...", and the small one next to it with the list (macOS has no such button in one piece)
  QList<QPushButton *> buttons() const { return { FButton, FList }; }
  const engine::TransferSettings & settings() const { return FSettings; }
  void refresh();                    // the limits have changed
  void onGenerate(const std::function<void()> & f) { FGenerate = f; fillMenu(); }      // "Generate Code..." in the list
  void accepted();                   // the dialog was confirmed: keeps them as the default if that was wanted
private:
  void fillMenu();
  void custom();
  QDialog * FDialog; bool FCanSetDefault, FSetDefault = false; std::function<int()> FLimits; std::function<void()> FGenerate;
  engine::TransferSettings FSettings; QString FPreset;
  QGroupBox * FBox; QLabel * FText; QPushButton * FButton, * FList; QMenu * FMenu;
};

#endif
