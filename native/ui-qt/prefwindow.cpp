//---------------------------------------------------------------------------
// prefwindow.cpp - Preferences: the pages Window, Drag & Drop, Network and Storage, as far as WinSCP's options mean something here.
// See prefpages.h. What was left out, and why: docs/porting/ROADMAP.md.
//---------------------------------------------------------------------------
#include "prefpages.h"

#include <QCheckBox>
#include <QComboBox>
#include <QDialog>
#include <QDir>
#include <QFileDialog>
#include <QGridLayout>
#include <QGroupBox>
#include <QHostAddress>
#include <QHBoxLayout>
#include <QLabel>
#include <QLineEdit>
#include <QPushButton>
#include <QRadioButton>
#include <QRegularExpression>
#include <QSettings>
#include <QSpinBox>
#include <QVBoxLayout>

#include "minimizer.h"
#include "secrets.h"
#include "sites.h"
#include "tempdirs.h"
#include "uicommon.h"
#include "uioptions.h"

namespace preferences {

namespace {
const int kPortMin = 1024, kPrivatePortMin = 49152, kPortMax = 65535;       // (below 1024 only root may listen)

engine::NetworkOptions readNetwork(QSettings & s)
{
  engine::NetworkOptions n;
  n.externalIp = s8(s.value("network/externalIp").toString());
  n.portMin = s.value("network/portMin", 0).toInt(); n.portMax = s.value("network/portMax", 0).toInt();
  if (n.portMin < kPortMin || n.portMax < n.portMin || n.portMax > kPortMax) n.portMin = n.portMax = 0;
  n.knockFtp = s.value("network/knockFtp", true).toBool();
  return n;
}

QCheckBox * box(const QString & text, const char * name, bool on) { auto * c = new QCheckBox(text); c->setObjectName(name); c->setChecked(on); return c; }
QRadioButton * radio(const QString & text, const char * name, bool on) { auto * r = new QRadioButton(text); r->setObjectName(name); r->setChecked(on); return r; }
QLabel * hintLabel(const QString & text) { auto * l = new QLabel(text); l->setWordWrap(true); l->setForegroundRole(QPalette::PlaceholderText); return l; }
} // namespace

void loadWindow(QSettings & s)
{
  const UiOptions u;
  gUi.toolbarsLocked = s.value("toolbars/locked", u.toolbarsLocked).toBool();
  gUi.pathInTitle = qBound(0, s.value("window/pathInTitle", u.pathInTitle).toInt(), 2);
  gUi.urlInExistingWindow = s.value("window/urlInExistingWindow", u.urlInExistingWindow).toBool();
  gUi.minimizeToTray = s.value("window/minimizeToTray", u.minimizeToTray).toBool();
  gUi.keepOpen = s.value("window/keepOpen", u.keepOpen).toBool();
  gUi.loginWhenNoSession = s.value("window/loginWhenNoSession", u.loginWhenNoSession).toBool();
  gUi.truncateTabs = s.value("window/truncateTabs", u.truncateTabs).toBool();
  gUi.silentDisconnect = s.value("window/silentDisconnect", u.silentDisconnect).toBool();
  gUi.warnTempSpace = s.value("dragdrop/warnTempSpace", u.warnTempSpace).toBool();
  gUi.tempDirectory = s.value("storage/tempDirectory").toString();
  gUi.tempCleanup = s.value("storage/tempCleanup", u.tempCleanup).toBool(); gUi.confirmTempCleanup = s.value("storage/confirmTempCleanup", u.confirmTempCleanup).toBool();
  gUi.tempAppendSession = s.value("storage/tempAppendSession", u.tempAppendSession).toBool(); gUi.tempAppendPath = s.value("storage/tempAppendPath", u.tempAppendPath).toBool();
  gUi.renameWholeName = s.value("panels/renameWholeName", u.renameWholeName).toBool();
  engine::setNetworkOptions(readNetwork(s));
}

PrefPage windowPage()
{
  auto * page = new QWidget; auto * lay = new QVBoxLayout(page);
  auto * path = new QGroupBox(T("Path in window title")); auto * pl = new QVBoxLayout(path);
  auto * full = radio(T("Show &full path"), "pathFull", gUi.pathInTitle == UiOptions::PathFull);
  auto * brief = radio(T("Sho&w short path"), "pathShort", gUi.pathInTitle == UiOptions::PathShort);
  auto * none = radio(T("Do &not show"), "pathNone", gUi.pathInTitle == UiOptions::PathNone);
  pl->addWidget(full); pl->addWidget(brief); pl->addWidget(none);
  auto * misc = new QGroupBox(T("Miscellaneous")); auto * ml = new QVBoxLayout(misc);
  auto * existing = box(T("Open new externally initiated sessions in &existing window"), "urlInExistingWindow", gUi.urlInExistingWindow);
#ifndef Q_OS_MACOS
  ml->addWidget(existing);
#else
  existing->setParent(page); existing->hide();            // (macOS gives an address to the application that is running, always)
#endif
  auto * tray = box(T("&Minimize main window to taskbar status area (system tray)"), "minimizeToTray", gUi.minimizeToTray);
  if (!minimizer::trayPossible()) { tray->setEnabled(false); tray->setToolTip(T("This desktop does not show icons of applications.")); }
  auto * keep = box(T("&Keep main window open when the last session is closed"), "keepOpen", gUi.keepOpen);
  auto * login = box(T("&Show Login dialog on startup and when the last session is closed"), "loginWhenNoSession", gUi.loginWhenNoSession);
  auto * truncate = box(T("&Truncate tab titles when they do not fit to window"), "truncateTabs", gUi.truncateTabs);
  auto * silent = box(T("Do not p&opup error message when idle session is disconnected"), "silentDisconnect", gUi.silentDisconnect);
  for (QCheckBox * c : { tray, login, keep, silent, truncate }) ml->addWidget(c);
  auto * work = new QGroupBox(T("Workspaces")); auto * wl = new QGridLayout(work);
  QSettings st;
  auto * automatic = box(T("&Automatically save workspace when closing, and open it at startup"), "workspaceAuto", st.value("workspace/auto", false).toBool());
  auto * name = new QComboBox; name->setObjectName("workspaceDefault"); name->setEditable(true); name->addItems(workspaceNames()); name->setMinimumContentsLength(18);
  // (the name it would be saved as now: WinSCP's WorkspaceName)
  const QString last = st.value("workspace/last").toString(), stored = st.value("workspace/autoName").toString(), now = !last.isEmpty() ? last : !stored.isEmpty() ? stored : T("My Workspace");
  name->setCurrentText(now);
  auto * nameLabel = new QLabel(T("&Default workspace name:")); nameLabel->setBuddy(name);
  auto * passwords = box(secrets::masterEnabled() ? T("Save &passwords (protected by master password)") : secrets::keychainEnabled() ? T("Save &passwords") : T("Save &passwords (not recommended)"), "workspacePasswords", st.value("workspace/autoPasswords", false).toBool());
  auto * all = box(T("&Connect all sessions of opened workspace or site folder"), "workspaceConnectAll", st.value("workspace/connectAll", false).toBool());
  wl->addWidget(passwords, 2, 0, 1, 2); wl->addWidget(all, 3, 0, 1, 2);
  wl->addWidget(automatic, 0, 0, 1, 2); wl->addWidget(nameLabel, 1, 0); wl->addWidget(name, 1, 1); wl->setColumnStretch(1, 1);
  auto sync = [=] { name->setEnabled(automatic->isChecked()); nameLabel->setEnabled(automatic->isChecked()); passwords->setEnabled(automatic->isChecked()); };
  sync(); QObject::connect(automatic, &QCheckBox::toggled, page, sync);
  lay->addWidget(work); lay->addWidget(path); lay->addWidget(misc); lay->addStretch(1);
  PrefPage p; p.name = TN("Window"); p.widget = page;
  p.check = [=]() -> QString {
    const QString n = name->currentText().trimmed();
    if (!automatic->isChecked() || n == now) return QString();
    if (n.isEmpty()) return T("Enter a name for the workspace.");
    if (n.contains('/')) return T("A workspace name cannot contain '/'.");
    return siteFolders().contains(n) ? T("'%1' is site folder, not workspace.", n) : QString();
  };
  p.apply = [=](QSettings & s) {
    gUi.pathInTitle = full->isChecked() ? UiOptions::PathFull : none->isChecked() ? UiOptions::PathNone : UiOptions::PathShort; s.setValue("window/pathInTitle", gUi.pathInTitle);
    gUi.urlInExistingWindow = existing->isChecked(); s.setValue("window/urlInExistingWindow", gUi.urlInExistingWindow);
    gUi.minimizeToTray = tray->isChecked(); s.setValue("window/minimizeToTray", gUi.minimizeToTray);
    gUi.keepOpen = keep->isChecked(); s.setValue("window/keepOpen", gUi.keepOpen);
    gUi.loginWhenNoSession = login->isChecked(); s.setValue("window/loginWhenNoSession", gUi.loginWhenNoSession);
    gUi.truncateTabs = truncate->isChecked(); s.setValue("window/truncateTabs", gUi.truncateTabs);
    gUi.silentDisconnect = silent->isChecked(); s.setValue("window/silentDisconnect", gUi.silentDisconnect);
    s.setValue("workspace/auto", automatic->isChecked()); s.setValue("workspace/autoPasswords", passwords->isChecked()); s.setValue("workspace/connectAll", all->isChecked());
    if (const QString n = name->currentText().trimmed(); automatic->isChecked() && n != now) { s.setValue("workspace/autoName", n); s.setValue("workspace/last", n); }
  };
  return p;
}

// WinSCP's page is about how Windows can be told where to download to. Of that only this is a question here, and only where files are downloaded
// before they are dropped: not on macOS.
PrefPage dragDropPage()
{
  auto * page = new QWidget; auto * lay = new QVBoxLayout(page);
  auto * group = new QGroupBox(T("Drag && Drop downloads")); auto * v = new QVBoxLayout(group);
  v->addWidget(hintLabel(T("Files dragged to another application are downloaded to a temporary directory first, from where they are delivered to the destination.")));
  auto * warn = box(T("&Warn when there is not enough free space"), "warnTempSpace", gUi.warnTempSpace); v->addWidget(warn);
  lay->addWidget(group); lay->addStretch(1);
  PrefPage p; p.name = TN("Drag & Drop"); p.widget = page;
  p.apply = [=](QSettings & s) { gUi.warnTempSpace = warn->isChecked(); s.setValue("dragdrop/warnTempSpace", gUi.warnTempSpace); };
  return p;
}

PrefPage networkPage()
{
  QSettings st; const engine::NetworkOptions n = readNetwork(st);
  auto * page = new QWidget; auto * lay = new QVBoxLayout(page);
  auto * ftp = new QGroupBox(T("Incoming FTP connections (active mode)")); auto * g = new QGridLayout(ftp);
  auto * system = radio(T("Retrieve the external IP address from &operating system"), "ipSystem", n.externalIp.empty());
  auto * own = radio(T("Use the &following external IP address:"), "ipOwn", !n.externalIp.empty());
  auto * ip = new QLineEdit(u8(n.externalIp)); ip->setObjectName("externalIp");
  auto * limit = box(T("Limit listening &ports to:"), "portLimit", n.portMin > 0);
  auto port = [](const char * name, int value) { auto * s = new QSpinBox; s->setObjectName(name); s->setRange(kPortMin, kPortMax); s->setValue(value); return s; };
  auto * from = port("portMin", n.portMin > 0 ? n.portMin : kPrivatePortMin), * to = port("portMax", n.portMin > 0 ? n.portMax : kPortMax);
  auto * dash = new QLabel(QString(QChar(0x2013)));
  auto * ipRow = new QHBoxLayout; ipRow->addSpacing(20); ipRow->addWidget(ip, 1);
  auto * ports = new QHBoxLayout; ports->addWidget(limit); ports->addWidget(from); ports->addWidget(dash); ports->addWidget(to); ports->addStretch(1);
  g->addWidget(system, 0, 0); g->addWidget(own, 1, 0); g->addLayout(ipRow, 2, 0); g->addLayout(ports, 3, 0);
  auto * connections = new QGroupBox(T("Connections")); auto * c = new QVBoxLayout(connections);
  auto * knock = box(T("When SFTP connection is &rejected, knock FTP port"), "knockFtp", n.knockFtp);
  knock->setToolTip(T("If there is an FTP server on that computer, the message about the failed connection says so.")); c->addWidget(knock);
  auto sync = [=] { ip->setEnabled(own->isChecked()); for (QWidget * w : std::initializer_list<QWidget *> { from, dash, to }) w->setEnabled(limit->isChecked()); };
  sync(); QObject::connect(own, &QRadioButton::toggled, page, sync); QObject::connect(limit, &QCheckBox::toggled, page, sync);
  lay->addWidget(ftp); lay->addWidget(connections); lay->addStretch(1);
  PrefPage p; p.name = TN("Network"); p.widget = page;
  p.check = [=]() -> QString {
    if (own->isChecked())
    {
      // (a computer's name is possible, too; the FTP command has room for IPv4 only)
      static const QRegularExpression host("^[A-Za-z0-9]([A-Za-z0-9.-]*[A-Za-z0-9])?$"), digits("^[0-9.]+$");
      const QString a = ip->text().trimmed(); QHostAddress address;
      const bool number = digits.match(a).hasMatch();
      if (!host.match(a).hasMatch() || (number && (a.count('.') != 3 || !address.setAddress(a)))) return T("'%1' is not an IP address.", a);
    }
    return limit->isChecked() && from->value() > to->value() ? T("The first port of the range is larger than the last one.") : QString();
  };
  p.apply = [=](QSettings & s) {
    s.setValue("network/externalIp", own->isChecked() ? ip->text().trimmed() : QString());
    s.setValue("network/portMin", limit->isChecked() ? from->value() : 0); s.setValue("network/portMax", limit->isChecked() ? to->value() : 0);
    s.setValue("network/knockFtp", knock->isChecked());
    engine::setNetworkOptions(readNetwork(s));
  };
  return p;
}

PrefPage storagePage(QDialog * dialog)
{
  auto * page = new QWidget; auto * lay = new QVBoxLayout(page);
  auto * group = new QGroupBox(T("Temporary directory")); auto * v = new QVBoxLayout(group);
  auto * about = new QLabel(T("Specify where to temporarily store edited and downloaded files.")); about->setWordWrap(true);
  auto * system = radio(T("&Use temporary directory of system"), "tempSystem", gUi.tempDirectory.isEmpty());
  auto * own = radio(T("Use this &directory:"), "tempOwn", !gUi.tempDirectory.isEmpty());
  auto * dir = new QLineEdit(gUi.tempDirectory.isEmpty() ? QDir::tempPath() : gUi.tempDirectory); dir->setObjectName("tempDirectory");
  auto * browse = new QPushButton(T("B&rowse\xE2\x80\xA6")); browse->setAutoDefault(false);
  QObject::connect(browse, &QPushButton::clicked, dialog, [=] { const QString d = QFileDialog::getExistingDirectory(dialog, T("Select directory"), dir->text()); if (!d.isEmpty()) dir->setText(d); });
  auto * row = new QHBoxLayout; row->addSpacing(20); row->addWidget(dir, 1); row->addWidget(browse);
  auto * session = box(T("Append &session name to temporary path"), "tempAppendSession", gUi.tempAppendSession);
  auto * path = box(T("Append remote &path to temporary path"), "tempAppendPath", gUi.tempAppendPath);
  auto * clean = box(T("&Cleanup obsolete temporary directories on startup"), "tempCleanup", gUi.tempCleanup);
  auto * ask = box(T("&Ask before cleanup"), "confirmTempCleanup", gUi.confirmTempCleanup);
  auto * askRow = new QHBoxLayout; askRow->addSpacing(20); askRow->addWidget(ask); askRow->addStretch(1);
  v->addWidget(about); v->addWidget(system); v->addWidget(own); v->addLayout(row); v->addWidget(session); v->addWidget(path); v->addWidget(clean); v->addLayout(askRow);
  auto sync = [=] { dir->setEnabled(own->isChecked()); browse->setEnabled(own->isChecked()); ask->setEnabled(clean->isChecked()); };
  sync(); QObject::connect(own, &QRadioButton::toggled, page, sync); QObject::connect(clean, &QCheckBox::toggled, page, sync);
  lay->addWidget(group); lay->addStretch(1);
  auto chosen = [=]() -> QString {
    QString d = dir->text().trimmed(); if (d == "~" || d.startsWith("~/")) d = QDir::homePath() + d.mid(1);
    return d.isEmpty() ? d : QDir::cleanPath(d); };
  PrefPage p; p.name = TN("Storage"); p.widget = page;
  // (one that is not there now - a disk that is not connected - does not keep anybody from changing other preferences)
  p.check = [=]() -> QString { return own->isChecked() && chosen() != gUi.tempDirectory ? tempdirs::problem(chosen()) : QString(); };
  p.apply = [=](QSettings & s) {
    gUi.tempDirectory = own->isChecked() ? chosen() : QString(); s.setValue("storage/tempDirectory", gUi.tempDirectory);
    gUi.tempAppendSession = session->isChecked(); s.setValue("storage/tempAppendSession", gUi.tempAppendSession);
    gUi.tempAppendPath = path->isChecked(); s.setValue("storage/tempAppendPath", gUi.tempAppendPath);
    gUi.tempCleanup = clean->isChecked(); s.setValue("storage/tempCleanup", gUi.tempCleanup);
    gUi.confirmTempCleanup = ask->isChecked(); s.setValue("storage/confirmTempCleanup", gUi.confirmTempCleanup);
  };
  return p;
}

} // namespace preferences
