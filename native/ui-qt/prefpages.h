//---------------------------------------------------------------------------
// prefpages.h - pages of the Preferences dialog, each with what belongs to it.
//---------------------------------------------------------------------------
#ifndef WINSCP_UIQT_PREFPAGES_H
#define WINSCP_UIQT_PREFPAGES_H

#include <QString>
#include <functional>

class QDialog;
class QSettings;
class QWidget;

namespace preferences {

struct PrefPage
{
  QString name;                              // in the tree
  QWidget * widget = nullptr;
  std::function<QString()> check;            // what is wrong with the input, "" = nothing (optional)
  std::function<void(QSettings &)> apply;    // OK: takes effect and is stored
};

PrefPage panelsPage(QDialog * dialog);
PrefPage interfacePage();
PrefPage languagesPage();
PrefPage localPanelPage();
PrefPage remotePanelPage();
PrefPage fileColorsPage(QDialog * dialog);
PrefPage backgroundPage();
PrefPage internalEditorPage(QDialog * dialog);
void loadInterface(QSettings & s);           // gUi
PrefPage loggingPage(QDialog * dialog);
PrefPage integrationPage();                  // sessionurl.cpp
void loadLogging(QSettings & s);
// prefwindow.cpp
PrefPage windowPage();
PrefPage dragDropPage();                     // (Linux: see there)
PrefPage networkPage();
PrefPage storagePage(QDialog * dialog);
void loadWindow(QSettings & s);              // after loadInterface()

// "10M", "500K", "1G", "1048576" -> bytes (WinSCP's TryStrToSize); -1 if it is none
qint64 parseSize(const QString & text);
QString sizeText(qint64 bytes);              // ... and back

} // namespace preferences

#endif
