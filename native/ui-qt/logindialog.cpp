//---------------------------------------------------------------------------
// logindialog.cpp — see logindialog.h.
//
// Login dialog, faithful to WinSCP: a sites tree on the left, a "Session" form on the right (File
// protocol, Encryption, Host name + Port, User name, Password, Private key) and an "Advanced..."
// dialog for what WinSCP keeps under Advanced Site Settings: Connection (FTP passive mode),
// Proxy and SSH Tunnel.
//---------------------------------------------------------------------------
#include "logindialog.h"
#include "navpages.h"
#include "uicommon.h"
#include <QRadioButton>
#include "icons.h"
#include "secrets.h"

#include <QCheckBox>
#include <QColorDialog>
#include <QComboBox>
#include <QApplication>
#include <QDialog>
#include <QDialogButtonBox>
#include <QDesktopServices>
#include <QDir>
#include <QFileDialog>
#include <QFormLayout>
#include <QGridLayout>
#include <QGroupBox>
#include <QHBoxLayout>
#include <QInputDialog>
#include <QLabel>
#include <QLineEdit>
#include <QMenu>
#include <QPainter>
#include <QPainterPath>
#include <QPlainTextEdit>
#include <QPushButton>
#include <QSettings>
#include "sitelogic.h"
#include <QSpinBox>
#include <QStackedWidget>
#include <QDropEvent>
#include <QKeyEvent>
#include <QTabWidget>
#include <QToolButton>
#include <QUrl>
#include <QTreeWidget>
#include <QVBoxLayout>

namespace {

// Protocol <-> combo index (the index is also what saved sites store as "protocol").
const engine::Protocol kProtocols[] = { engine::Protocol::Sftp, engine::Protocol::Scp, engine::Protocol::Ftp,
                                        engine::Protocol::WebDav, engine::Protocol::S3 };
int protocolIndex(engine::Protocol p)
{
  for (int i = 0; i < 5; ++i) if (kProtocols[i] == p) return i;
  return 0;
}
bool isSsh(engine::Protocol p) { return p == engine::Protocol::Sftp || p == engine::Protocol::Scp; }

int defaultPort(engine::Protocol p, bool tls, bool ftpExplicit)
{
  switch (p)
  {
    case engine::Protocol::Ftp:    return (tls && !ftpExplicit) ? 990 : 21;
    case engine::Protocol::WebDav: return tls ? 443 : 80;
    case engine::Protocol::S3:     return tls ? 443 : 80;
    default:                       return 22;
  }
}
int defaultProxyPort(int method) { return (method == 3) ? 80 : 1080; }

// A small "file path + browse" row.
QWidget * keyRow(QWidget * dlg, QLineEdit * edit)
{
  auto * row = new QWidget;
  auto * lay = new QHBoxLayout(row);
  lay->setContentsMargins(0, 0, 0, 0);
  auto * btn = new QToolButton; btn->setText("\xE2\x80\xA6");
  lay->addWidget(edit, 1); lay->addWidget(btn);
  QObject::connect(btn, &QToolButton::clicked, dlg, [dlg, edit] {
    QString f = QFileDialog::getOpenFileName(dlg, "Select SSH private key", QDir::homePath() + "/.ssh");
    if (!f.isEmpty()) edit->setText(f);
  });
  return row;
}

// Advanced site settings. Edits the advanced members of `o` in place; returns true on OK.
bool showAdvancedDialog(QWidget * parent, engine::ConnectOptions & o)
{
  QDialog d(parent);
  d.setWindowTitle("Advanced Site Settings");
  d.resize(680, 500);
  auto * outer = new QVBoxLayout(&d);
  auto * tabs = new NavPages;
  outer->addWidget(tabs, 1);

  //--- Connection ---
  auto * conTab = new QWidget; auto * conLay = new QVBoxLayout(conTab);
  auto * envTab = new QWidget; auto * envLay = new QVBoxLayout(envTab);
  auto * cbPassive = new QCheckBox("&Passive mode");
  cbPassive->setChecked(o.ftpPassive);
  cbPassive->setEnabled(o.protocol == engine::Protocol::Ftp);
  auto * conHint = new QLabel(o.protocol == engine::Protocol::Ftp
    ? "In passive mode the client opens the data connections. Turn it off only for servers that "
      "require active mode (the server then connects back to this computer)."
    : "Passive mode applies to the FTP protocol only.");
  conHint->setWordWrap(true); conHint->setStyleSheet("color: gray;");
  auto * eolCombo = new QComboBox; eolCombo->setObjectName("eol"); eolCombo->addItems({ "LF", "CR/LF" });
  eolCombo->setCurrentIndex(o.serverCrLf ? 1 : 0); eolCombo->setEnabled(isSsh(o.protocol));
  auto * eolLabel = new QLabel("End-of-&line characters (if not indicated by server):"); eolLabel->setBuddy(eolCombo);
  auto * utfCombo = new QComboBox; utfCombo->addItems({ "Auto", "On", "Off" });
  utfCombo->setCurrentIndex(qBound(0, o.utf8Names, 2));
  auto * utfLabel = new QLabel("&UTF-8 encoding for filenames:"); utfLabel->setBuddy(utfCombo);
  auto * utfHint = new QLabel("Choose On if file names with accents or non-Latin characters look wrong or cannot "
                              "be transferred (typically SCP, or FTP servers that do not announce UTF-8).");
  utfHint->setWordWrap(true); utfHint->setStyleSheet("color: gray;");
  auto * conBox = new QGroupBox("Connection"); auto * conBoxLay = new QVBoxLayout(conBox);
  conBoxLay->addWidget(cbPassive); conHint->hide(); cbPassive->setToolTip(conHint->text()); conHint->setParent(conBox);
  conLay->addWidget(conBox);
  // WinSCP: these two on the page Environment
  auto * envBox = new QGroupBox("Server environment"); auto * envGrid = new QGridLayout(envBox);
  envGrid->addWidget(eolLabel, 0, 0); envGrid->addWidget(eolCombo, 0, 1);
  envGrid->addWidget(utfLabel, 1, 0); envGrid->addWidget(utfCombo, 1, 1);
  envGrid->addWidget(utfHint, 2, 0, 1, 2); envGrid->setColumnStretch(0, 1);
  envLay->addWidget(envBox); envLay->addStretch(1);
  // Timeouts and keepalives, as on WinSCP's Connection page
  auto * toBox = new QGroupBox("Timeouts");
  auto * toRow = new QHBoxLayout(toBox);
  auto * toSpin = new QSpinBox; toSpin->setObjectName("timeout"); toSpin->setRange(5, 6000); toSpin->setValue(qBound(5, o.timeout, 6000));
  auto * toLabel = new QLabel("Server &response timeout:"); toLabel->setBuddy(toSpin);
  toRow->addWidget(toLabel); toRow->addWidget(toSpin); toRow->addWidget(new QLabel("seconds")); toRow->addStretch(1);
  const bool ftp = (o.protocol == engine::Protocol::Ftp);
  const bool keepalives = ftp || isSsh(o.protocol);   // WinSCP has none for WebDAV / S3
  auto * kaBox = new QGroupBox("Keepalives");
  auto * kaLay = new QVBoxLayout(kaBox);
  auto * kaOff = new QRadioButton("&Off"); kaOff->setObjectName("pingOff");
  auto * kaOne = new QRadioButton(ftp ? "Executing &dummy protocol commands" : "Sending of &null SSH packets");
  kaOne->setObjectName(ftp ? "pingDummy" : "pingNull");
  auto * kaTwo = new QRadioButton(ftp ? "&And additionally reading the current directory" : "Executing &dummy protocol commands");
  kaTwo->setObjectName(ftp ? "pingList" : "pingDummy");
  const int kaType = ftp ? o.ftpPingType : o.pingType;
  (kaType == 1 ? kaOne : kaType == 2 ? kaTwo : kaOff)->setChecked(true);
  auto * kaSpin = new QSpinBox; kaSpin->setObjectName("pingInterval"); kaSpin->setRange(1, 3600);
  kaSpin->setValue(qBound(1, ftp ? o.ftpPingInterval : o.pingInterval, 3600));
  auto * kaRow = new QHBoxLayout;
  auto * kaLabel = new QLabel("Seconds &between keepalives:"); kaLabel->setBuddy(kaSpin);
  kaRow->addWidget(kaLabel); kaRow->addWidget(kaSpin); kaRow->addStretch(1);
  kaLay->addWidget(kaOff); kaLay->addWidget(kaOne); kaLay->addWidget(kaTwo); kaLay->addLayout(kaRow);
  auto syncKa = [=] { kaSpin->setEnabled(!kaOff->isChecked()); kaLabel->setEnabled(!kaOff->isChecked()); };
  syncKa();
  QObject::connect(kaOff, &QRadioButton::toggled, &d, syncKa);
  kaBox->setVisible(keepalives);
  conLay->addSpacing(8); conLay->addWidget(toBox); conLay->addWidget(kaBox); conLay->addStretch(1);
  tabs->addPage(conTab, "Connection");

  //--- Proxy ---
  // WinSCP's arrangement for a server: the name and the port, below them the user and the password
  auto serverGrid = [&d](QGridLayout * g, int row, const QString & hostText, QLineEdit * h, QSpinBox * p, QLineEdit * u, QLineEdit * pw) {
    auto cap = [](const QString & t, QWidget * w) { auto * l = new QLabel(t); l->setBuddy(w); return l; };
    g->addWidget(cap(hostText, h), row, 0, 1, 3); g->addWidget(cap("Po&rt number:", p), row, 3);
    g->addWidget(h, row + 1, 0, 1, 3); g->addWidget(p, row + 1, 3);
    g->addWidget(cap("&Username:", u), row + 2, 0, 1, 2); g->addWidget(cap("&Password:", pw), row + 2, 2, 1, 2);
    g->addWidget(u, row + 3, 0, 1, 2); g->addWidget(pw, row + 3, 2, 1, 2);
    for (int c = 0; c < 4; ++c) g->setColumnStretch(c, 1);
  };
  auto * pxTab = new QWidget; auto * pxLay = new QVBoxLayout(pxTab);
  auto * pxBox = new QGroupBox("Proxy"); auto * pxGrid = new QGridLayout(pxBox); pxLay->addWidget(pxBox);
  auto * pxType = new QComboBox; pxType->addItems({ "None", "SOCKS4", "SOCKS5", "HTTP" });
  pxType->setCurrentIndex(qBound(0, o.proxyMethod, 3));
  auto * pxHost = new QLineEdit(u8(o.proxyHost));
  auto * pxPort = new QSpinBox; pxPort->setRange(1, 65535);
  pxPort->setValue(o.proxyPort > 0 ? o.proxyPort : defaultProxyPort(o.proxyMethod));
  auto * pxUser = new QLineEdit(u8(o.proxyUser));
  auto * pxPass = new QLineEdit(u8(o.proxyPassword)); pxPass->setEchoMode(QLineEdit::Password);
  auto * pxTypeLabel = new QLabel("Proxy &type:"); pxTypeLabel->setBuddy(pxType);
  pxGrid->addWidget(pxTypeLabel, 0, 0); pxGrid->addWidget(pxType, 0, 1);
  serverGrid(pxGrid, 1, "Proxy &hostname:", pxHost, pxPort, pxUser, pxPass);
  auto * pxHint = new QLabel("SFTP and SCP connections to this computer (localhost) are never sent through the proxy.");
  pxHint->setWordWrap(true); pxHint->setStyleSheet("color: gray;");
  pxLay->addWidget(pxHint); pxLay->addStretch(1);
  auto syncProxy = [=] {
    bool on = pxType->currentIndex() != 0;
    for (QWidget * w : { (QWidget *)pxHost, (QWidget *)pxPort, (QWidget *)pxUser, (QWidget *)pxPass }) w->setEnabled(on);
  };
  QObject::connect(pxType, &QComboBox::currentIndexChanged, &d, [=](int i) {
    // follow the type's usual port unless the user chose their own
    if (pxPort->value() == 1080 || pxPort->value() == 80) pxPort->setValue(defaultProxyPort(i));
    syncProxy();
  });
  syncProxy();
  tabs->addPage(pxTab, "Proxy");

  //--- SSH tunnel ---
  auto * tnTab = new QWidget; auto * tnLay = new QVBoxLayout(tnTab);
  auto * tnOn = new QCheckBox("&Connect through SSH tunnel");
  tnOn->setChecked(o.tunnel);
  auto * tnHost = new QLineEdit(u8(o.tunnelHost));
  auto * tnPort = new QSpinBox; tnPort->setRange(1, 65535); tnPort->setValue(o.tunnelPort > 0 ? o.tunnelPort : 22);
  auto * tnUser = new QLineEdit(u8(o.tunnelUser));
  auto * tnPass = new QLineEdit(u8(o.tunnelPassword)); tnPass->setEchoMode(QLineEdit::Password);
  tnPass->setToolTip("The password, or the passphrase of the private key");
  auto * tnKey = new QLineEdit(u8(o.tunnelKeyFile));
  auto * tnKeyRow = keyRow(&d, tnKey);
  auto * tnBox = new QGroupBox("Host to setup tunnel on"); auto * tnGrid = new QGridLayout(tnBox);
  serverGrid(tnGrid, 0, "&Hostname:", tnHost, tnPort, tnUser, tnPass);
  auto * tnAuth = new QGroupBox("Tunnel authentication parameters"); auto * tnAuthLay = new QVBoxLayout(tnAuth);
  auto * tnKeyLabel = new QLabel("Private &key file:"); tnKeyLabel->setBuddy(tnKey);
  tnAuthLay->addWidget(tnKeyLabel); tnAuthLay->addWidget(tnKeyRow);
  auto * tnHint = new QLabel("The session is opened from the tunnel's SSH server: the hostname on the Login "
                             "dialog is resolved and reached from there. FTP data connections cannot be tunnelled.");
  tnHint->setWordWrap(true); tnHint->setStyleSheet("color: gray;");
  tnLay->addWidget(tnOn); tnLay->addWidget(tnBox); tnLay->addWidget(tnAuth); tnLay->addWidget(tnHint); tnLay->addStretch(1);
  auto syncTunnel = [=] {
    bool on = tnOn->isChecked();
    for (QWidget * w : { (QWidget *)tnHost, (QWidget *)tnPort, (QWidget *)tnUser, (QWidget *)tnPass, tnKeyRow }) w->setEnabled(on);
  };
  QObject::connect(tnOn, &QCheckBox::toggled, &d, [=](bool) { syncTunnel(); });
  syncTunnel();
  tabs->addPage(tnTab, "Tunnel");

  //--- Authentication (SSH) ---
  auto * auTab = new QWidget; auto * auLay = new QVBoxLayout(auTab);
  auto * cbAgent = new QCheckBox("Attempt authentication using &agent"); cbAgent->setObjectName("useAgent");
  cbAgent->setChecked(o.useAgent);
  // also for the other protocols when they go through an SSH tunnel: the jump host is an SSH login
  cbAgent->setEnabled(isSsh(o.protocol) || tnOn->isChecked());
  QObject::connect(tnOn, &QCheckBox::toggled, &d, [=](bool on) { cbAgent->setEnabled(isSsh(o.protocol) || on); });
  const QString agSock = u8(engine::agentSocket());
  auto * auState = new QLabel(engine::agentAvailable() ? "An agent is running: " + agSock
    : agSock.isEmpty() ? QString("No agent found: the SSH_AUTH_SOCK environment variable is not set. "
                                 "You can enter the agent's socket in Preferences > Security.")
    : "No agent found at " + agSock + ". You can enter the agent's socket in Preferences > Security.");
  auState->setObjectName("agentState"); auState->setWordWrap(true);
  auto * auHint = new QLabel("For SFTP and SCP sites, and for the SSH tunnel of any site. The keys held by the agent are "
                             "tried before the private key file and the password. If the agent holds many keys and the server gives up "
                             "(\"Too many authentication failures\"), enter the public key file (.pub) of the key "
                             "to use as the site's private key: only that key is then requested from the agent.");
  auHint->setWordWrap(true); auHint->setStyleSheet("color: gray;");
  // WinSCP: "Authentication parameters"
  auto * auBox = new QGroupBox("Authentication parameters"); auto * auBoxLay = new QVBoxLayout(auBox);
  auto * auKey = new QLineEdit(u8(o.keyFile)); auKey->setObjectName("keyFile"); auKey->setPlaceholderText("(none)");
  auto * auKeyRow = keyRow(&d, auKey);
  auto * auKeyLabel = new QLabel("Private &key file:"); auKeyLabel->setBuddy(auKey);
  // WinSCP: "Allow agent forwarding", for whoever administers the server can use the agent's keys meanwhile
  auto * cbForward = new QCheckBox("Allow agent &forwarding"); cbForward->setObjectName("agentForward"); cbForward->setChecked(o.agentForward);
  cbForward->setToolTip("From the server you can log in to other servers with the keys of your agent (custom commands, Open Terminal).\n"
                        "Only for servers you trust: their administrator can use the keys as long as you are connected.");
  auto syncForward = [=] { cbForward->setEnabled(isSsh(o.protocol) && cbAgent->isChecked()); };
  QObject::connect(cbAgent, &QCheckBox::toggled, &d, syncForward); syncForward();
  auBoxLay->addWidget(cbForward);
  auBoxLay->addWidget(auKeyLabel); auBoxLay->addWidget(auKeyRow);
  auKeyRow->setEnabled(isSsh(o.protocol)); auKeyLabel->setEnabled(isSsh(o.protocol));
  auto * opBox = new QGroupBox("Authentication options"); auto * opLay = new QVBoxLayout(opBox);
  opLay->addWidget(cbAgent); opLay->addWidget(auState); opBox->setToolTip(auHint->text());
  auHint->setParent(opBox); auHint->hide();
  auLay->addWidget(opBox); auLay->addWidget(auBox); auLay->addStretch(1);
  tabs->addPage(auTab, "Authentication");

  //--- Directories (WinSCP: Environment > Directories) ---
  auto * drTab = new QWidget; auto * drLay = new QVBoxLayout(drTab);
  auto * drForm = new QFormLayout;
  auto * drRemote = new QLineEdit(u8(o.remoteDir)); drRemote->setObjectName("remoteDir");
  drRemote->setPlaceholderText("(home directory)");
  auto * drLocal = new QLineEdit(u8(o.localDir)); drLocal->setObjectName("localDir");
  drLocal->setPlaceholderText("(unchanged)");
  auto * drLocalRow = new QWidget; auto * drLocalLay = new QHBoxLayout(drLocalRow);
  drLocalLay->setContentsMargins(0, 0, 0, 0);
  auto * drBrowse = new QToolButton; drBrowse->setText("\xE2\x80\xA6");
  drLocalLay->addWidget(drLocal, 1); drLocalLay->addWidget(drBrowse);
  QObject::connect(drBrowse, &QToolButton::clicked, &d, [&d, drLocal] {
    QString f = QFileDialog::getExistingDirectory(&d, "Select local directory",
                                                  drLocal->text().isEmpty() ? QDir::homePath() : drLocal->text());
    if (!f.isEmpty()) drLocal->setText(f);
  });
  auto * drBox = new QGroupBox("Directories"); auto * drBoxLay = new QVBoxLayout(drBox);
  auto * drRl = new QLabel("&Remote directory:"); drRl->setBuddy(drRemote); auto * drLl = new QLabel("&Local directory:"); drLl->setBuddy(drLocal);
  drBoxLay->addWidget(drRl); drBoxLay->addWidget(drRemote); drBoxLay->addWidget(drLl); drBoxLay->addWidget(drLocalRow);
  delete drForm;
  auto * drHint = new QLabel("The directories the panels open when the session connects.");
  drHint->setWordWrap(true); drHint->setStyleSheet("color: gray;");
  drLay->addWidget(drBox); drLay->addWidget(drHint); drLay->addStretch(1);
  tabs->addPage(drTab, "Directories");

  //--- Note (with the color, which WinSCP has beside the buttons of this dialog) ---
  auto * ntTab = new QWidget; auto * ntLay = new QVBoxLayout(ntTab);
  auto * ntEdit = new QPlainTextEdit(u8(o.note)); ntEdit->setObjectName("note");
  int color = o.color;
  auto * coBtn = new QPushButton("C&olor"); coBtn->setObjectName("siteColor");
  auto * coMenu = new QMenu(coBtn); coBtn->setMenu(coMenu);
  coBtn->setIcon(sessionColorIcon(color));
  QObject::connect(coMenu, &QMenu::aboutToShow, &d, [&] { fillColorMenu(coMenu, &d, color, [&](int c) { color = c; coBtn->setIcon(sessionColorIcon(c)); }); });
  auto * ntBox = new QGroupBox("Note"); auto * ntBoxLay = new QVBoxLayout(ntBox); ntBoxLay->addWidget(ntEdit);
  ntLay->addWidget(ntBox, 1);
  tabs->addPage(ntTab, "Note");
  if (uiScripted() && !qEnvironmentVariableIsEmpty("WINSCP_ADVANCED_NOTE")) ntEdit->setPlainText(qEnvironmentVariable("WINSCP_ADVANCED_NOTE"));
  if (uiScripted() && !qEnvironmentVariableIsEmpty("WINSCP_ADVANCED_COLOR")) color = qEnvironmentVariable("WINSCP_ADVANCED_COLOR").toInt(nullptr, 16);

  tabs->addPage(envTab, "Environment");
  auto * sshTab = new QWidget; auto * sshLay = new QVBoxLayout(sshTab);
  auto * sshHint = new QLabel("Private key file, SSH agent: see Authentication."); sshHint->setStyleSheet("color: gray;");
  sshLay->addWidget(sshHint); sshLay->addStretch(1);
  tabs->addPage(sshTab, "SSH");
  tabs->arrange({ "Environment", "Environment/Directories", "Connection", "Connection/Proxy", "Connection/Tunnel", "SSH", "SSH/Authentication", "Note" });

  // open on the page that has something set
  tabs->setCurrentIndex(o.tunnel ? 2 : (o.proxyMethod != 0 ? 1 : 6));    // else Environment, the first in the tree
  {
    bool okIdx = false; int forced = qEnvironmentVariable("WINSCP_ADVANCED_TAB").toInt(&okIdx);   // dev: render a given page
    if (okIdx) tabs->setCurrentIndex(qBound(0, forced, tabs->count() - 1));
  }

  auto * bb = new QDialogButtonBox(QDialogButtonBox::Ok | QDialogButtonBox::Cancel);
  auto * bottom = new QHBoxLayout; bottom->addWidget(coBtn); bottom->addWidget(bb, 1);
  outer->addLayout(bottom);
  QObject::connect(bb, &QDialogButtonBox::rejected, &d, &QDialog::reject);
  QObject::connect(bb, &QDialogButtonBox::accepted, &d, [&] {
    if (pxType->currentIndex() != 0 && pxHost->text().trimmed().isEmpty())
    { tabs->setCurrentIndex(1); appMessage(&d, "Proxy", "Please enter the proxy host name."); return; }
    if (tnOn->isChecked() && tnHost->text().trimmed().isEmpty())
    { tabs->setCurrentIndex(2); appMessage(&d, "Tunnel", "Please enter the host name of the SSH server to tunnel through."); return; }
    d.accept();
  });

  if (execDialog(d, "advanced") != QDialog::Accepted) return false;
  o.ftpPassive = cbPassive->isChecked();
  o.serverCrLf = eolCombo->currentIndex() == 1;
  o.utf8Names = utfCombo->currentIndex();
  o.timeout = toSpin->value();
  if (keepalives)
  {
    const int t = kaOne->isChecked() ? 1 : kaTwo->isChecked() ? 2 : 0;
    if (ftp) { o.ftpPingType = t; o.ftpPingInterval = kaSpin->value(); }
    else { o.pingType = t; o.pingInterval = kaSpin->value(); }
  }
  o.proxyMethod = pxType->currentIndex();
  o.proxyHost = s8(pxHost->text().trimmed());
  o.proxyPort = pxPort->value();
  o.proxyUser = s8(pxUser->text());
  o.proxyPassword = s8(pxPass->text());
  o.tunnel = tnOn->isChecked();
  o.tunnelHost = s8(tnHost->text().trimmed());
  o.tunnelPort = tnPort->value();
  o.tunnelUser = s8(tnUser->text());
  o.tunnelPassword = s8(tnPass->text());
  o.tunnelKeyFile = s8(tnKey->text().trimmed());
  o.useAgent = cbAgent->isChecked();
  o.agentForward = cbForward->isChecked();
  if (isSsh(o.protocol)) o.keyFile = s8(auKey->text().trimmed());
  o.remoteDir = s8(drRemote->text().trimmed());
  o.localDir = s8(drLocal->text().trimmed());
  o.note = s8(ntEdit->toPlainText().trimmed());
  o.color = color;
  return true;
}

// The sites tree: a site can be dragged into another folder (WinSCP).
class SiteTree : public QTreeWidget
{
public:
  std::function<void(QTreeWidgetItem * target)> onDrop;   // the current item was dropped on it (null = no item)
  std::function<bool(QKeyEvent *)> onKey;
  std::function<bool()> mayChange;                        // asked before another item is chosen
protected:
  void mousePressEvent(QMouseEvent * ev) override
  {
    if (itemAt(ev->position().toPoint()) != currentItem() && mayChange && !mayChange()) return;
    QTreeWidget::mousePressEvent(ev);
  }
  void dropEvent(QDropEvent * ev) override
  {
    ev->setDropAction(Qt::IgnoreAction); ev->accept();    // the tree is filled again from what is stored
    QTreeWidgetItem * target = itemAt(ev->position().toPoint());
    if (onDrop) QTimer::singleShot(0, this, [this, target] { onDrop(target); });
  }
  void keyPressEvent(QKeyEvent * ev) override { const int k = ev->key();
    if ((k == Qt::Key_Up || k == Qt::Key_Down || k == Qt::Key_Home || k == Qt::Key_End || k == Qt::Key_PageUp || k == Qt::Key_PageDown || k == Qt::Key_Left)
        && mayChange && !mayChange()) return;
    if (!onKey || !onKey(ev)) QTreeWidget::keyPressEvent(ev); }
};

enum NodeKind { NodeNewSite = 0, NodeSite, NodeFolder, NodeWorkspace };
const int kKindRole = Qt::UserRole + 1, kPathRole = Qt::UserRole + 2;   // (Qt::UserRole: a site's name, else empty)

} // namespace

static LoginTools gLoginTools;
void setLoginTools(const LoginTools & t) { gLoginTools = t; }

QIcon sessionColorIcon(int color)
{
  if (color == 0) return QIcon();
  QPixmap pm(32, 32); pm.setDevicePixelRatio(2); pm.fill(Qt::transparent);
  QPainter p(&pm); p.setRenderHint(QPainter::Antialiasing);
  p.setPen(QColor(QRgb(color)).darker(150)); p.setBrush(QColor(QRgb(color)));
  p.drawRoundedRect(QRectF(2, 2, 12, 12), 3, 3);
  return QIcon(pm);
}

QIcon sessionIcon(int color) { return color == 0 ? appIcon("login") : tintedIcon("login", QColor(QRgb(color))); }

void fillColorMenu(QMenu * m, QWidget * parent, int current, const std::function<void(int)> & choose)
{
  static const struct { const char * name; int rgb; } kColors[] = {
    { "Red", 0xFFB3B3 }, { "Orange", 0xFFD6A5 }, { "Yellow", 0xFFF3A6 }, { "Green", 0xC2EBB5 },
    { "Turquoise", 0xAEE9E2 }, { "Blue", 0xB5D6FF }, { "Purple", 0xD9C6FA }, { "Gray", 0xD5D8DC } };
  m->clear();
  auto add = [&](const QString & text, const QIcon & icon, int rgb) {
    auto * a = m->addAction(icon, text, [choose, rgb] { choose(rgb); });
    a->setCheckable(true); a->setChecked(rgb == current);
  };
  add("&Default", QIcon(), 0);
  m->addSeparator();
  for (const auto & c : kColors) add(c.name, sessionColorIcon(c.rgb), c.rgb);
  m->addSeparator();
  m->addAction("&More Colors\xE2\x80\xA6", [parent, current, choose] {
    const QColor c = QColorDialog::getColor(current != 0 ? QColor(QRgb(current)) : QColor(Qt::white), parent, "Session color");
    if (c.isValid()) choose(qMax(1, int(c.rgb() & 0xFFFFFF)));       // 0 stands for "no color"
  });
}

QString protocolName(engine::Protocol p)
{
  switch (p)
  {
    case engine::Protocol::Scp:    return "SCP";
    case engine::Protocol::Ftp:    return "FTP";
    case engine::Protocol::WebDav: return "WebDAV";
    case engine::Protocol::S3:     return "S3";
    default:                       return "SFTP";
  }
}

QString routeSummary(const engine::ConnectOptions & o)
{
  QStringList parts;
  if (o.tunnel && !o.tunnelHost.empty())
    parts << QString("SSH tunnel via %1%2").arg(o.tunnelUser.empty() ? QString() : u8(o.tunnelUser) + "@", u8(o.tunnelHost));
  if (o.proxyMethod != 0 && !o.proxyHost.empty())
  {
    static const char * names[] = { "", "SOCKS4", "SOCKS5", "HTTP" };
    parts << QString("%1 proxy %2:%3").arg(names[qBound(0, o.proxyMethod, 3)], u8(o.proxyHost)).arg(o.proxyPort);
  }
  if (o.protocol == engine::Protocol::Ftp && !o.ftpPassive) parts << "active mode";
  if (o.utf8Names == 1) parts << "UTF-8 names";
  else if (o.utf8Names == 2) parts << "non-UTF-8 names";
  if (o.serverCrLf && (o.protocol == engine::Protocol::Sftp || o.protocol == engine::Protocol::Scp)) parts << "CR/LF server";
  if (!o.useAgent && (o.protocol == engine::Protocol::Sftp || o.protocol == engine::Protocol::Scp)) parts << "no SSH agent";
  return parts.join(" \xC2\xB7 ");
}

//--- the dialog ---------------------------------------------------------------
LoginParams showLoginDialog(QWidget * parent, const engine::ConnectOptions * preset)
{
  LoginParams p;
  engine::ConnectOptions adv;   // advanced settings of the site being edited (proxy / tunnel / FTP mode)
  if (preset != nullptr) adv = *preset;

  secrets::askAgain();
  QDialog dlg(parent);
  dlg.setWindowTitle("Login");
  dlg.resize(760, 440);

  auto * outer = new QVBoxLayout(&dlg);
  auto * top = new QHBoxLayout;
  outer->addLayout(top, 1);

  // Left: the sites - "New Site", workspaces, folders and saved sites, in this order as in WinSCP.
  auto * leftCol = new QVBoxLayout;
  auto * sites = new SiteTree;
  sites->setHeaderHidden(true);
  sites->setIconSize(QSize(16, 16));
  sites->setMinimumWidth(230);
  sites->setIndentation(16);
  sites->setDragDropMode(QAbstractItemView::InternalMove);
  auto * newSite = new QTreeWidgetItem(sites, QStringList("New Site"));
  newSite->setIcon(0, appIcon("newtab"));
  newSite->setFlags(Qt::ItemIsEnabled | Qt::ItemIsSelectable);
  auto * searchLabel = new QLabel; searchLabel->setVisible(false); searchLabel->setTextFormat(Qt::PlainText);
  leftCol->addWidget(sites, 1); leftCol->addWidget(searchLabel);
  top->addLayout(leftCol, 4);

  auto kindOf = [](const QTreeWidgetItem * it) { return it ? it->data(0, kKindRole).toInt() : int(NodeNewSite); };
  auto pathOf = [](const QTreeWidgetItem * it) { return it ? it->data(0, kPathRole).toString() : QString(); };
  auto eachItem = [&](const std::function<void(QTreeWidgetItem *)> & f) {
    for (QTreeWidgetItemIterator i(sites); *i; ++i) if (*i != newSite) f(*i);
  };
  auto findNode = [&](int kind, const QString & path) {
    QTreeWidgetItem * r = nullptr;
    eachItem([&](QTreeWidgetItem * it) { if (r == nullptr && kindOf(it) == kind && pathOf(it) == path) r = it; });
    return r;
  };
  // the folder `path`, made with those above it if the tree does not have it
  std::function<QTreeWidgetItem *(const QString &)> folderNode = [&](const QString & path) -> QTreeWidgetItem * {
    if (path.isEmpty()) return nullptr;
    if (QTreeWidgetItem * f = findNode(NodeFolder, path)) return f;
    QTreeWidgetItem * parentNode = folderNode(siteFolder(path));
    auto * it = new QTreeWidgetItem(QStringList(siteBaseName(path)));
    it->setIcon(0, appIcon("folder")); it->setData(0, kKindRole, NodeFolder); it->setData(0, kPathRole, path);
    it->setFlags(Qt::ItemIsEnabled | Qt::ItemIsSelectable | Qt::ItemIsDropEnabled);
    if (parentNode != nullptr)
    {
      int at = 0; while (at < parentNode->childCount() && kindOf(parentNode->child(at)) == NodeFolder) ++at;
      parentNode->insertChild(at, it);
    }
    else
    {
      int at = 1; while (at < sites->topLevelItemCount() && kindOf(sites->topLevelItem(at)) != NodeSite) ++at;
      sites->insertTopLevelItem(at, it);
    }
    return it;
  };
  // Folders are known by their sites; one just created is there until the dialog closes (WinSCP).
  QStringList emptyFolders;
  auto openFolders = [&] { QStringList r; eachItem([&](QTreeWidgetItem * it) { if (it->isExpanded()) r << pathOf(it); }); return r; };
  auto reloadSites = [&](const QStringList & open) {
    const QSignalBlocker block(sites);
    while (sites->topLevelItemCount() > 1) delete sites->takeTopLevelItem(1);
    for (const QString & w : workspaceNames())
    {
      auto * it = new QTreeWidgetItem(sites, QStringList(w));
      it->setIcon(0, appIcon("workspace")); it->setData(0, kKindRole, NodeWorkspace); it->setData(0, kPathRole, w);
      it->setFlags(Qt::ItemIsEnabled | Qt::ItemIsSelectable);
    }
    for (const QString & f : siteFolders() + emptyFolders) folderNode(f);
    QSettings st;
    for (const QString & name : savedSiteNames())
    {
      auto * it = new QTreeWidgetItem(QStringList(siteBaseName(name)));
      it->setIcon(0, sessionIcon(siteColor(name)));
      it->setData(0, Qt::UserRole, name); it->setData(0, kKindRole, NodeSite); it->setData(0, kPathRole, name);
      it->setFlags(Qt::ItemIsEnabled | Qt::ItemIsSelectable | Qt::ItemIsDragEnabled);
      if (QTreeWidgetItem * f = folderNode(siteFolder(name))) f->addChild(it); else sites->addTopLevelItem(it);
    }
    eachItem([&](QTreeWidgetItem * it) { if (open.contains(pathOf(it))) it->setExpanded(true); });
  };
  reloadSites(QSettings().value("login/openFolders").toStringList());

  // Right: Session group.
  auto * sitePage = new QWidget; auto * sitePageLay = new QVBoxLayout(sitePage); sitePageLay->setContentsMargins(0, 0, 0, 0);
  auto * session = new QGroupBox("Session");
  sitePageLay->addWidget(session);
  auto * grid = new QGridLayout(session);
  auto * proto = new QComboBox;
  proto->addItem("SFTP"); proto->addItem("SCP"); proto->addItem("FTP");
  proto->addItem("WebDAV"); proto->addItem("Amazon S3");
  auto * enc = new QComboBox;
  auto * encLabel = new QLabel("Encryption:");
  auto * host = new QLineEdit; host->setObjectName("host");
  auto * port = new QSpinBox; port->setRange(1, 65535); port->setValue(22);
  auto * user = new QLineEdit; user->setObjectName("user");
  auto * pass = new QLineEdit; pass->setEchoMode(QLineEdit::Password); pass->setObjectName("password");
  auto * cbAnonymous = new QCheckBox("A&nonymous login"); cbAnonymous->setObjectName("anonymous");

  // WinSCP's Session box: captions above the fields - protocol (and encryption), host + port,
  // user + password - then Save on the left and Advanced on the right.
  auto caption = [](const QString & text, QWidget * buddy) { auto * l = new QLabel(text); l->setBuddy(buddy); return l; };
  grid->setVerticalSpacing(3); grid->setHorizontalSpacing(10);
  grid->addWidget(caption("&File protocol:", proto), 0, 0);
  encLabel->setText("&Encryption:"); encLabel->setBuddy(enc);
  grid->addWidget(encLabel, 0, 1, 1, 2);
  grid->addWidget(proto, 1, 0);
  grid->addWidget(enc, 1, 1, 1, 2);
  grid->setRowMinimumHeight(2, 8);
  grid->addWidget(caption("&Hostname:", host), 3, 0, 1, 2);
  grid->addWidget(caption("Po&rt number:", port), 3, 2);
  grid->addWidget(host, 4, 0, 1, 2);
  grid->addWidget(port, 4, 2);
  grid->setRowMinimumHeight(5, 8);
  auto * userLabel = caption("&Username:", user); auto * passLabel = caption("&Password:", pass);
  grid->addWidget(userLabel, 6, 0);
  grid->addWidget(passLabel, 6, 1, 1, 2);
  grid->addWidget(user, 7, 0);
  grid->addWidget(pass, 7, 1, 1, 2);
  grid->setRowMinimumHeight(8, 8);
  grid->addWidget(cbAnonymous, 9, 0, 1, 3);
  grid->setRowMinimumHeight(11, 10);
  // Advanced settings: a button + a line saying what is configured, so a tunnel or proxy is never
  // an invisible property of the site.
  // A saved site is shown read-only until Edit is pressed; then Save and Cancel take its place (WinSCP).
  auto * saveBtn = new QPushButton("&Save"); saveBtn->setObjectName("saveSite"); saveBtn->setAutoDefault(false);
  auto * saveMore = new QPushButton; saveMore->setFixedWidth(30); saveMore->setAutoDefault(false); saveMore->setToolTip("Save As\xE2\x80\xA6");
  auto * editBtn = new QPushButton("&Edit"); auto * cancelBtn = new QPushButton("Cancel");
  auto * advBtn = new QPushButton("A&dvanced\xE2\x80\xA6");
  auto * sessionBtns = new QHBoxLayout;
  auto * savePair = new QHBoxLayout; savePair->setSpacing(1); savePair->addWidget(saveBtn); savePair->addWidget(saveMore); sessionBtns->addLayout(savePair); sessionBtns->addWidget(editBtn); sessionBtns->addWidget(cancelBtn); sessionBtns->addStretch(1); sessionBtns->addWidget(advBtn);
  grid->addLayout(sessionBtns, 12, 0, 1, 3);
  auto * advSummary = new QLabel; advSummary->setStyleSheet("color: gray;"); advSummary->setWordWrap(true);
  grid->addWidget(advSummary, 13, 0, 1, 3);
  grid->setRowStretch(14, 1);
  grid->setColumnStretch(0, 3); grid->setColumnStretch(1, 2); grid->setColumnStretch(2, 1);
  auto * noteBox = new QGroupBox("Note"); auto * noteLay = new QVBoxLayout(noteBox);
  auto * noteText = new QPlainTextEdit; noteText->setReadOnly(true); noteText->setObjectName("noteText"); noteText->setMaximumHeight(70);
  noteLay->addWidget(noteText); sitePageLay->addWidget(noteBox); sitePageLay->addStretch(1);
  // For a folder or a workspace: what is in it, instead of the form
  auto * contents = new QGroupBox("Site Folder");
  auto * contentsLay = new QVBoxLayout(contents);
  auto * contentsName = new QLineEdit; contentsName->setReadOnly(true); contentsName->setObjectName("contentsName");
  auto * contentsRow = new QHBoxLayout; contentsRow->addWidget(new QLabel("Name:")); contentsRow->addWidget(contentsName);
  contentsLay->addLayout(contentsRow);
  auto * contentsText = new QPlainTextEdit; contentsText->setReadOnly(true); contentsText->setObjectName("contents");
  contentsLay->addWidget(contentsText);
  auto * stack = new QStackedWidget; stack->addWidget(sitePage); stack->addWidget(contents);
  auto * rightCol = new QVBoxLayout; rightCol->addWidget(stack, 1);
  top->addLayout(rightCol, 7);

  auto currentProtocol = [&]() { return kProtocols[qBound(0, proto->currentIndex(), 4)]; };
  // The form's encryption choice as (tls, ftpExplicit).
  auto currentTls = [&]() { return enc->currentIndex() > 0; };
  auto currentFtpExplicit = [&]() { return enc->currentIndex() != 2; };
  auto refreshSummary = [&] {
    engine::ConnectOptions tmp = adv; tmp.protocol = currentProtocol();
    QString sum = routeSummary(tmp);
    if (isSsh(tmp.protocol) && !tmp.keyFile.empty())
      sum = "Private key " + u8(tmp.keyFile).section('/', -1) + (sum.isEmpty() ? QString() : " \xC2\xB7 " + sum);
    advSummary->setText(sum); advSummary->setVisible(!sum.isEmpty());
  };

  bool loading = false;   // true while the form is being filled programmatically: no default-port side effects
  // Rebuild the Encryption choices for a protocol; key file applies to SSH protocols only.
  auto applyProtocol = [&](engine::Protocol pr, bool tls, bool ftpExplicit) {
    enc->blockSignals(true);
    enc->clear();
    enc->addItem("No encryption");
    if (pr == engine::Protocol::Ftp) { enc->addItem("TLS/SSL Explicit encryption"); enc->addItem("TLS/SSL Implicit encryption"); }
    else if (!isSsh(pr)) enc->addItem("TLS/SSL");
    enc->setCurrentIndex(!tls ? 0 : (pr == engine::Protocol::Ftp && !ftpExplicit) ? 2 : 1);
    enc->blockSignals(false);
    encLabel->setVisible(!isSsh(pr)); enc->setVisible(!isSsh(pr));
    cbAnonymous->setVisible(pr == engine::Protocol::Ftp);
    userLabel->setText(pr == engine::Protocol::S3 ? "A&ccess key ID:" : "&Username:");
    passLabel->setText(pr == engine::Protocol::S3 ? "Secret access &key:" : "&Password:");
  };
  QObject::connect(proto, &QComboBox::currentIndexChanged, &dlg, [&](int) {
    engine::Protocol pr = currentProtocol();
    const bool tls = (pr == engine::Protocol::S3);        // S3 is HTTPS unless told otherwise (as in WinSCP)
    applyProtocol(pr, tls, true);
    if (!loading) port->setValue(defaultPort(pr, tls, true));
    refreshSummary();
  });
  QObject::connect(enc, &QComboBox::currentIndexChanged, &dlg, [&](int) {
    if (loading) return;
    // move between the protocol's standard ports, but leave a custom port alone
    engine::Protocol pr = currentProtocol();
    const int ports[] = { defaultPort(pr, false, true), defaultPort(pr, true, true), defaultPort(pr, true, false) };
    if (port->value() == ports[0] || port->value() == ports[1] || port->value() == ports[2])
      port->setValue(defaultPort(pr, currentTls(), currentFtpExplicit()));
  });

  // form <-> options
  engine::ConnectOptions loadedFrom;
  auto setForm = [&](const engine::ConnectOptions & o) {
    loading = true;
    proto->setCurrentIndex(protocolIndex(o.protocol));
    applyProtocol(o.protocol, o.tls, o.ftpExplicitTls);
    host->setText(u8(o.host));
    port->setValue(o.port > 0 ? o.port : defaultPort(o.protocol, o.tls, o.ftpExplicitTls));
    user->setText(u8(o.user));
    pass->setText(u8(o.password));
    adv = o; loadedFrom = o;
    noteText->setPlainText(u8(o.note)); noteBox->setVisible(!noteText->toPlainText().trimmed().isEmpty());
    loading = false;
    refreshSummary();
  };
  auto getForm = [&]() {
    engine::ConnectOptions o = adv;          // advanced members
    o.protocol = currentProtocol();
    o.host = s8(host->text().trimmed());
    o.port = port->value();
    o.user = s8(user->text());
    o.password = s8(pass->text());
    if (!isSsh(o.protocol)) o.keyFile.clear();
    o.tls = !isSsh(o.protocol) && currentTls();
    o.ftpExplicitTls = currentFtpExplicit();
    // changed into another account or server: no longer the saved site it was filled from
    if (o.host != loadedFrom.host || o.user != loadedFrom.user || o.protocol != loadedFrom.protocol) o.siteName.clear();
    return o;
  };

  QObject::connect(advBtn, &QPushButton::clicked, &dlg, [&] {
    engine::ConnectOptions tmp = getForm();
    if (showAdvancedDialog(&dlg, tmp))
    { adv = tmp; refreshSummary(); noteText->setPlainText(u8(adv.note)); noteBox->setVisible(!noteText->toPlainText().trimmed().isEmpty()); }
  });
  QObject::connect(cbAnonymous, &QCheckBox::clicked, &dlg, [&](bool on) {
    user->setText(on ? "anonymous" : ""); pass->setText(on ? "anonymous@example.com" : ""); });
  QObject::connect(user, &QLineEdit::textChanged, &dlg, [&](const QString & t) { cbAnonymous->setChecked(t == "anonymous"); });
  // "user@host" typed or pasted as the host (WinSCP)
  QObject::connect(host, &QLineEdit::editingFinished, &dlg, [&] {
    const QString t = host->text().trimmed(); const int at = t.lastIndexOf('@');
    if (at > 0 && !host->isReadOnly()) { user->setText(t.left(at)); host->setText(t.mid(at + 1)); }
  });

  {
    engine::ConnectOptions initial;
    if (preset != nullptr) initial = *preset;
    setForm(initial);
  }
  sites->setCurrentItem(newSite);

  auto currentSiteName = [&]() { return sites->currentItem() ? sites->currentItem()->data(0, Qt::UserRole).toString() : QString(); };
  // the folder new things go to: the selected one, or the one the selected site is in
  auto currentFolder = [&]() -> QString {
    const QTreeWidgetItem * it = sites->currentItem();
    return kindOf(it) == NodeFolder ? pathOf(it) : kindOf(it) == NodeSite ? siteFolder(pathOf(it)) : QString();
  };
  auto selectNode = [&](int kind, const QString & path) {
    QTreeWidgetItem * it = findNode(kind, path);
    if (it == nullptr) { sites->setCurrentItem(newSite); return false; }
    for (QTreeWidgetItem * f = it->parent(); f != nullptr; f = f->parent()) f->setExpanded(true);
    sites->setCurrentItem(it); sites->scrollToItem(it);
    return true;
  };

  // Below the tree Tools and Manage (the selected site), below the form Login / Close / Help, as in WinSCP.
  auto * treeRow = new QHBoxLayout;
  auto * btnRow = new QHBoxLayout;
  auto * toolsBtn = new QPushButton("&Tools"); auto * toolsMenu = new QMenu(toolsBtn); toolsBtn->setMenu(toolsMenu);
  auto * closeBtn = new QPushButton("Close");
  auto * helpBtn = new QPushButton("Help");
  auto * loginBtn = new QPushButton("Login"); loginBtn->setDefault(true);
  auto * manageBtn = new QPushButton("&Manage");
  auto * manageMenu = new QMenu(manageBtn);

  // What the selection and Edit allow
  bool editing = false;
  auto syncForm = [&] {
    const int kind = kindOf(sites->currentItem());
    const bool site = (kind == NodeSite), editable = editing || kind == NodeNewSite;
    for (QLineEdit * e : { host, user, pass }) e->setReadOnly(!editable);
    port->setReadOnly(!editable); port->setButtonSymbols(editable ? QAbstractSpinBox::UpDownArrows : QAbstractSpinBox::NoButtons);
    proto->setEnabled(editable); enc->setEnabled(editable); cbAnonymous->setEnabled(editable);
    cbAnonymous->setVisible(editable && currentProtocol() == engine::Protocol::Ftp);
    QPalette ro = dlg.palette(); if (!editable) ro.setColor(QPalette::Base, ro.color(QPalette::Window));
    for (QWidget * w : { (QWidget *)host, (QWidget *)user, (QWidget *)pass, (QWidget *)port }) w->setPalette(ro);
    saveBtn->setVisible(editable); saveMore->setVisible(editable); editBtn->setVisible(site && !editing); cancelBtn->setVisible(editing);
    advBtn->setEnabled(editable);
    manageBtn->setEnabled(!editing); toolsBtn->setEnabled(!editing); closeBtn->setEnabled(!editing);
    const bool set = (kind == NodeFolder || kind == NodeWorkspace);
    loginBtn->setText(set ? "Open" : "Login");
    loginBtn->setIcon(appIcon(kind == NodeFolder ? "folder" : set ? "workspace" : "loginarrow"));
    loginBtn->setEnabled(!editing && (set ? !contentsText->toPlainText().isEmpty() : !host->text().trimmed().isEmpty()));
    loginBtn->setDefault(!editing);
  };
  QObject::connect(host, &QLineEdit::textChanged, &dlg, [&] { syncForm(); });
  QObject::connect(proto, &QComboBox::currentIndexChanged, &dlg, [&](int) { syncForm(); });
  auto startEditing = [&] {
    if (kindOf(sites->currentItem()) != NodeSite || editing) return;
    editing = true; syncForm(); host->setFocus();
  };
  auto cancelEditing = [&] {
    if (!editing) return;
    editing = false;
    engine::ConnectOptions o; if (loadSite(currentSiteName(), o)) setForm(o);
    syncForm();
  };

  QObject::connect(sites, &QTreeWidget::currentItemChanged, &dlg, [&](QTreeWidgetItem * cur, QTreeWidgetItem *) {
    if (cur == nullptr) return;
    editing = false;
    const int kind = kindOf(cur);
    const bool set = (kind == NodeFolder || kind == NodeWorkspace);
    stack->setCurrentIndex(set ? 1 : 0);
    if (set)
    {
      QStringList lines;
      if (kind == NodeFolder)
        for (const QString & n : sitesIn(pathOf(cur))) lines << n.mid(pathOf(cur).size() + 1);
      else
        for (const WorkspaceTab & t : loadWorkspace(pathOf(cur))) lines << (!t.title.isEmpty() ? t.title : !t.o.siteName.empty() ? u8(t.o.siteName) : u8(t.o.user) + "@" + u8(t.o.host));
      contents->setTitle(kind == NodeFolder ? "Site Folder" : "Workspace");
      contentsName->setText(pathOf(cur));
      contentsText->setPlainText(lines.join("\n"));
      syncForm();
      return;
    }
    QString n = cur->data(0, Qt::UserRole).toString();
    engine::ConnectOptions o;
    if (n.isEmpty()) setForm(engine::ConnectOptions());          // "New Site": a clean form
    else if (loadSite(n, o)) setForm(o);
    syncForm();
  });
  QObject::connect(sites, &QTreeWidget::itemDoubleClicked, &dlg, [&](QTreeWidgetItem * it, int) {
    if ((kindOf(it) == NodeSite || kindOf(it) == NodeWorkspace) && loginBtn->isEnabled()) dlg.accept();
  });

  //--- what can be done with sites and folders ---
  auto refused = [&](const QString & title, const QString & text) { appMessage(&dlg, title, text); return false; };
  auto folderNameFree = [&](const QString & path) {
    return findNode(NodeFolder, path) == nullptr && !workspaceNames().contains(path)
           ? true : refused("Site folder", QString("Site folder or workspace with name '%1' already exists.").arg(path));
  };
  auto newFolder = [&](const QString & typed) {
    const QString path = cleanSiteName(typed);
    if (path.isEmpty() || !folderNameFree(path)) return;
    if (workspaceNames().contains(path.section('/', 0, 0))) { refused("Site folder", QString("'%1' is workspace, not site folder.").arg(path.section('/', 0, 0))); return; }
    emptyFolders << path;
    reloadSites(openFolders());
    selectNode(NodeFolder, path);
  };
  auto moveSite = [&](const QString & from, const QString & to) {
    if (from == to) return;
    const bool exists = savedSiteNames().contains(to);
    if (exists && appMessage(&dlg, "Sites", QString("Site with name '%1' already exists. Overwrite?").arg(to),
                             QMessageBox::Ok | QMessageBox::Cancel, QMessageBox::Cancel) != QMessageBox::Ok) return;
    const QString left = siteFolder(from);
    const QStringList open = openFolders();
    if (!renameSite(from, to)) { refused("Sites", "The site was not renamed: its password could not be read or stored (master password / keychain)."); return; }
    if (!left.isEmpty() && !siteFolders().contains(left)) emptyFolders << left;      // an emptied folder stays until the dialog closes
    reloadSites(open); selectNode(NodeSite, to);
  };
  auto renameCurrent = [&](const QString & typed) {
    QTreeWidgetItem * it = sites->currentItem();
    const int kind = kindOf(it); const QString old = pathOf(it), base = typed.trimmed();
    if (kind == NodeNewSite || base.isEmpty() || base == siteBaseName(old)) return;
    if (base.contains('/')) { refused("Rename", "A name cannot contain '/'."); return; }
    const QString to = u8(sitelogic::join(kind == NodeWorkspace ? std::string() : s8(siteFolder(old)), s8(base)));
    if (kind == NodeSite) { moveSite(old, to); return; }
    if (!folderNameFree(to)) return;
    QStringList open = openFolders();
    if (kind == NodeWorkspace) { const QList<WorkspaceTab> tabs = loadWorkspace(old); saveWorkspace(to, tabs); deleteWorkspace(old); }
    else
    {
      QString error;
      if (!moveSiteFolder(old, to, &error)) appMessage(&dlg, "Rename", error);
      auto inNew = [&](QStringList & l) { for (QString & f : l) if (f == old) f = to; else if (sitelogic::isIn(s8(f), s8(old))) f = u8(sitelogic::moved(s8(f), s8(old), s8(to))); };
      inNew(emptyFolders); inNew(open);
    }
    reloadSites(open); selectNode(kind, to);
  };
  auto deleteCurrent = [&] {
    QTreeWidgetItem * it = sites->currentItem();
    const int kind = kindOf(it); const QString path = pathOf(it);
    if (kind == NodeNewSite) return;
    const QStringList in = (kind == NodeFolder) ? sitesIn(path) : QStringList();
    const QString question = (kind == NodeSite) ? QString("Are you sure you want to delete site '%1'?").arg(path)
      : (kind == NodeFolder) ? QString("Are you sure you want to delete site folder '%1' with %2 site(s)?").arg(path).arg(in.size())
      : QString("Are you sure you want to delete workspace '%1' with %2 session(s)?").arg(path).arg(loadWorkspace(path).size());
    if (!(kind == NodeFolder && in.isEmpty())
        && appMessage(&dlg, "Confirm", question, QMessageBox::Ok | QMessageBox::Cancel, uiScripted() ? QMessageBox::Ok : QMessageBox::Cancel) != QMessageBox::Ok) return;
    secrets::askAgain();
    if (kind == NodeSite) deleteSite(path);
    else if (kind == NodeWorkspace) deleteWorkspace(path);
    else
    {
      for (const QString & n : in) deleteSite(n);
      QStringList keep; for (const QString & f : emptyFolders) if (f != path && !sitelogic::isIn(s8(f), s8(path))) keep << f;
      emptyFolders = keep;
    }
    reloadSites(openFolders());
    sites->setCurrentItem(newSite); setForm(engine::ConnectOptions()); stack->setCurrentIndex(0); syncForm();
  };
  auto cloneCurrent = [&] {
    engine::ConnectOptions o;
    if (!loadSite(currentSiteName(), o)) return;
    sites->setCurrentItem(newSite);
    o.siteName.clear();
    setForm(o);
  };
  auto importInto = [&] {
    const QStringList added = showImportSites(&dlg);
    if (added.isEmpty()) return;
    reloadSites(openFolders()); selectNode(NodeSite, added.first());
  };
  sites->onDrop = [&](QTreeWidgetItem * target) {
    const QString site = currentSiteName();
    if (site.isEmpty() || kindOf(target) == NodeWorkspace) return;
    const QString folder = kindOf(target) == NodeFolder ? pathOf(target) : kindOf(target) == NodeSite ? siteFolder(pathOf(target)) : QString();
    moveSite(site, u8(sitelogic::join(s8(folder), s8(siteBaseName(site)))));
  };
  // Typing in the tree finds a site by any part of its name (WinSCP's incremental search); Down / Up go
  // to the next / previous match, Esc ends the search.
  // Manage > Options: the beginning of the name, any part of it, or also host, user and note.
  QString search;
  int searchIn = qBound(0, QSettings().value("login/siteSearch", 1).toInt(), 2);
  auto matches = [&](QTreeWidgetItem * it) {
    if (searchIn == 0) return it->text(0).startsWith(search, Qt::CaseInsensitive);
    if (it->text(0).contains(search, Qt::CaseInsensitive)) return true;
    if (searchIn == 1 || kindOf(it) != NodeSite) return false;
    return siteSearchText(pathOf(it)).contains(search, Qt::CaseInsensitive);
  };
  auto searchSite = [&](int step) {
    QList<QTreeWidgetItem *> hits; int at = -1;
    eachItem([&](QTreeWidgetItem * it) { if (matches(it)) { if (it == sites->currentItem()) at = hits.size(); hits << it; } });
    if (!hits.isEmpty()) { QTreeWidgetItem * h = hits[at < 0 ? 0 : (at + step + hits.size()) % hits.size()]; selectNode(kindOf(h), pathOf(h)); }
    searchLabel->setText(hits.isEmpty() ? QString("Not found: %1").arg(search) : QString("Search: %1").arg(search));
    searchLabel->setVisible(!search.isEmpty());
  };
  sites->onKey = [&](QKeyEvent * ev) -> bool {
    const QString t = ev->text();
    if (editing) return false;
    if (ev->key() == Qt::Key_Escape && !search.isEmpty()) { search.clear(); searchLabel->hide(); return true; }
    if (ev->key() == Qt::Key_Backspace && !search.isEmpty()) { search.chop(1); if (search.isEmpty()) searchLabel->hide(); else searchSite(0); return true; }
    if ((ev->key() == Qt::Key_Down || ev->key() == Qt::Key_Up) && !search.isEmpty()) { searchSite(ev->key() == Qt::Key_Down ? 1 : -1); return true; }
    if (ev->key() == Qt::Key_Delete && search.isEmpty()) { deleteCurrent(); return true; }
    if (t.isEmpty() || !t[0].isPrint() || (ev->modifiers() & (Qt::ControlModifier | Qt::AltModifier | Qt::MetaModifier)) || (search.isEmpty() && t == " ")) return false;
    search += t; searchSite(0);
    return true;
  };

  auto saveAs = [&] {
    engine::ConnectOptions o = getForm();
    const QString from = currentSiteName();
    QString name = !from.isEmpty() ? from
      : u8(sitelogic::join(s8(currentFolder()), s8(QString(u8(o.user) + "@" + u8(o.host)).replace('/', '_'))));
    if (!askSiteName(&dlg, from, name, nullptr)) return;
    if (!saveSite(name, o, from)) { refused("Save session", "The site was not saved: its password could not be stored (master password / keychain)."); return; }
    editing = false;
    reloadSites(openFolders());
    sites->setCurrentItem(nullptr); selectNode(NodeSite, name);
  };
  auto saveEdited = [&] {      // the site being edited, under its name; a new one asks for it
    if (!editing) { saveAs(); return; }
    const QString name = currentSiteName();
    if (!saveSite(name, getForm(), name)) { refused("Save session", "The site was not saved: its password could not be stored (master password / keychain)."); return; }
    editing = false;
    reloadSites(openFolders());
    sites->setCurrentItem(nullptr); selectNode(NodeSite, name);
  };
  auto * saveMenu = new QMenu(saveMore); saveMore->setMenu(saveMenu);
  QObject::connect(saveMenu, &QMenu::aboutToShow, &dlg, [&] {
    saveMenu->clear(); saveMenu->addAction("&Save", [&] { saveEdited(); }); saveMenu->addAction("Save &As\xE2\x80\xA6", [&] { saveAs(); }); });
  QObject::connect(saveBtn, &QPushButton::clicked, &dlg, [&] { saveEdited(); });
  QObject::connect(editBtn, &QPushButton::clicked, &dlg, [&] { startEditing(); });
  QObject::connect(cancelBtn, &QPushButton::clicked, &dlg, [&] { cancelEditing(); });

  // WinSCP's menus: one for each kind of node
  auto fillManage = [&](QMenu * m) {
    m->clear();
    const int kind = kindOf(sites->currentItem());
    const QString path = pathOf(sites->currentItem());
    m->addAction(loginBtn->icon(), kind == NodeFolder || kind == NodeWorkspace ? "&Open" : "&Login", [&] { loginBtn->click(); })->setEnabled(loginBtn->isEnabled());
    m->addSeparator();
    if (kind == NodeNewSite)
    {
      m->addAction("Save &As\xE2\x80\xA6", [&] { saveAs(); });
      m->addAction("&Reset", [&] { setForm(engine::ConnectOptions()); syncForm(); });
    }
    else
    {
      if (kind == NodeSite) m->addAction(appIcon("edit"), "&Edit", [&] { startEditing(); });
      m->addAction(appIcon("delete"), "&Delete", [&] { deleteCurrent(); });
      m->addAction(appIcon("rename"), "&Rename", [&, path] {
        bool okIn = false;
        const QString name = QInputDialog::getText(&dlg, "Rename", "New name:", QLineEdit::Normal, siteBaseName(path), &okIn);
        if (okIn) renameCurrent(name);
      });
      if (kind == NodeSite) m->addAction("&Clone to New Site", [&] { cloneCurrent(); });
    }
    if (kind != NodeWorkspace)
    {
      m->addSeparator();
      m->addAction(appIcon("folder"), "Ne&w Folder\xE2\x80\xA6", [&] {
        bool okIn = false;
        const QString name = QInputDialog::getText(&dlg, "Create Site Folder", "New folder name:", QLineEdit::Normal,
                                                   u8(sitelogic::join(s8(currentFolder()), "New folder")), &okIn);
        if (okIn) newFolder(name);
      });
    }
    m->addSection("Search");
    m->addAction(appIcon("find"), "&Find Site", [&] { sites->setFocus(); searchLabel->setText("Search: "); searchLabel->show(); });
    auto * op = m->addMenu("&Options");
    static const char * const kinds[] = { "&Beginning of Site Name Only", "&Any Part of Site Name", "All &Major Site Fields" };
    for (int i = 0; i < 3; ++i)
    {
      auto * a = op->addAction(kinds[i], [&, i] { searchIn = i; QSettings().setValue("login/siteSearch", i); });
      a->setCheckable(true); a->setChecked(i == searchIn);
    }
  };
  auto fillTools = [&](QMenu * m) {
    m->clear();
    m->addAction("&Import Sites\xE2\x80\xA6", [&] { importInto(); });
    m->addSeparator();
    if (gLoginTools.checkForUpdates) { m->addAction("Check for &Updates", [&] { gLoginTools.checkForUpdates(&dlg); }); m->addSeparator(); }
    if (gLoginTools.preferences) m->addAction(appIcon("settings"), "&Preferences\xE2\x80\xA6", [] { gLoginTools.preferences(); });
    if (gLoginTools.about) m->addAction("A&bout\xE2\x80\xA6", [] { gLoginTools.about(); });
  };
  QObject::connect(toolsMenu, &QMenu::aboutToShow, &dlg, [&] { fillTools(toolsMenu); });
  manageBtn->setMenu(manageMenu);
  QObject::connect(manageMenu, &QMenu::aboutToShow, &dlg, [&] { fillManage(manageMenu); });
  sites->setContextMenuPolicy(Qt::CustomContextMenu);
  QObject::connect(sites, &QWidget::customContextMenuRequested, &dlg, [&](const QPoint & at) {
    if (QTreeWidgetItem * it = sites->itemAt(at)) sites->setCurrentItem(it);
    QMenu m; fillManage(&m); m.exec(sites->viewport()->mapToGlobal(at));
  });
  treeRow->addWidget(toolsBtn, 1); treeRow->addWidget(manageBtn, 1);
  leftCol->addLayout(treeRow);
  btnRow->addStretch(1);
  btnRow->addWidget(loginBtn); btnRow->addWidget(closeBtn); btnRow->addWidget(helpBtn);
  rightCol->addLayout(btnRow);
  for (QPushButton * b : { toolsBtn, manageBtn, editBtn, cancelBtn, closeBtn, helpBtn }) b->setAutoDefault(false);

  QObject::connect(loginBtn, &QPushButton::clicked, &dlg, &QDialog::accept);
  QObject::connect(closeBtn, &QPushButton::clicked, &dlg, &QDialog::reject);
  QObject::connect(helpBtn, &QPushButton::clicked, &dlg, [] { QDesktopServices::openUrl(QUrl("https://winscp.net/eng/docs/ui_login")); });
  auto * findKey = new QAction(&dlg); findKey->setShortcut(QKeySequence::Find); dlg.addAction(findKey);
  QObject::connect(findKey, &QAction::triggered, &dlg, [&] { if (!editing) { sites->setFocus(); searchLabel->setText("Search: "); searchLabel->show(); } });
  // Another node while a site is being edited: save it? (WinSCP). The tree changes only after the answer.
  sites->mayChange = [&]() -> bool {
    if (!editing) return true;
    const auto answer = appMessage(&dlg, "Login", "You are editing a site. Do you want to save your changes?",
                                   QMessageBox::Yes | QMessageBox::No | QMessageBox::Cancel, QMessageBox::Yes);
    if (answer == QMessageBox::Yes) saveEdited(); else if (answer == QMessageBox::No) cancelEditing();
    return !editing;
  };
  syncForm();

  // where the dialog was left the last time (WinSCP), unless it was opened for something else
  if (preset == nullptr)
  {
    const QString last = QSettings().value("login/last").toString();
    if (!last.isEmpty()) selectNode(last.section(':', 0, 0).toInt(), last.section(':', 1));
  }
  // Dev/test affordances (scripted runs only): select a saved site, or save the form as one.
  if (!qEnvironmentVariableIsEmpty("WINSCP_LOGIN_SELECT_SITE")) selectNode(NodeSite, qEnvironmentVariable("WINSCP_LOGIN_SELECT_SITE"));
  // WINSCP_LOGIN_ACTIONS="select|<site>;folder|<path>;rename|<name>;..." : the tree's actions, then what it shows
  for (const QString & step : qEnvironmentVariable("WINSCP_LOGIN_ACTIONS").split(';', Qt::SkipEmptyParts))
  {
    const QString what = step.section('|', 0, 0), a = step.section('|', 1, 1);
    if (what == "select") selectNode(NodeSite, a); else if (what == "folder") selectNode(NodeFolder, a);
    else if (what == "workspace") selectNode(NodeWorkspace, a);
    else if (what == "newfolder") newFolder(a); else if (what == "rename") renameCurrent(a);
    else if (what == "delete") deleteCurrent(); else if (what == "clone") cloneCurrent();
    else if (what == "import") importInto(); else if (what == "save") saveBtn->click();
    else if (what == "edit") startEditing(); else if (what == "cancel") cancelEditing(); else if (what == "leave") sites->mayChange();
    else if (what == "advanced") advBtn->click(); else if (what == "host") host->setText(a); else if (what == "searchin") searchIn = a.toInt();
    else if (what == "menu") { QMenu m; fillManage(&m); QStringList o; for (QAction * x : m.actions()) if (!x->isSeparator()) o << QString(x->text()).remove('&'); fprintf(stdout, "[manage] %s\n", o.join(",").toUtf8().constData()); fflush(stdout); }
    else if (what == "form") { fprintf(stdout, "[form] readonly=%d save=%d edit=%d cancel=%d advanced=%d login=%d/%s note=<%s>\n", host->isReadOnly(), !saveBtn->isHidden(), !editBtn->isHidden(), !cancelBtn->isHidden(), advBtn->isEnabled(), loginBtn->isEnabled(), loginBtn->text().toUtf8().constData(), noteBox->isHidden() ? "" : noteText->toPlainText().toUtf8().constData()); fflush(stdout); }
    else if (what == "dropon") sites->onDrop(a.isEmpty() ? nullptr : findNode(NodeFolder, a));
    else if (what == "type") for (const QChar & c : a) { QKeyEvent k(QEvent::KeyPress, 0, Qt::NoModifier, QString(c)); QApplication::sendEvent(sites, &k); }
    else if (what == "key") { QKeyEvent k(QEvent::KeyPress, a == "down" ? Qt::Key_Down : Qt::Key_Escape, Qt::NoModifier); QApplication::sendEvent(sites, &k); }
    else if (what == "tree")
    {
      QStringList out;
      eachItem([&](QTreeWidgetItem * it) { out << QString(kindOf(it) == NodeFolder ? "[%1]" : kindOf(it) == NodeWorkspace ? "{%1}" : "%1").arg(pathOf(it)); });
      const QTreeWidgetItem * c = sites->currentItem();
      fprintf(stdout, "[tree] %s current=<%s> host=<%s> contents=<%s> search=<%s>\n", out.join(" , ").toUtf8().constData(), pathOf(c).toUtf8().constData(),
              host->text().toUtf8().constData(), stack->currentIndex() == 1 ? contentsText->toPlainText().replace('\n', '+').toUtf8().constData() : "", searchLabel->text().toUtf8().constData());
      fflush(stdout);
    }
  }
  if (!qEnvironmentVariableIsEmpty("WINSCP_LOGIN_OPEN_ADVANCED"))
    QTimer::singleShot(50, &dlg, [&] { startEditing(); advBtn->click(); });

  const int rc = execDialog(dlg, "login");
  if (!qEnvironmentVariableIsEmpty("WINSCP_LOGIN_SAVE_AS"))
  { saveSite(qEnvironmentVariable("WINSCP_LOGIN_SAVE_AS"), getForm()); }
  {
    QSettings st;
    st.setValue("login/openFolders", openFolders());
    const QTreeWidgetItem * c = sites->currentItem();
    st.setValue("login/last", kindOf(c) == NodeNewSite ? QString() : QString("%1:%2").arg(kindOf(c)).arg(pathOf(c)));
  }
  if (rc != QDialog::Accepted) return p;

  p.ok = true;
  if (kindOf(sites->currentItem()) == NodeFolder) { p.folder = pathOf(sites->currentItem()); return p; }
  if (kindOf(sites->currentItem()) == NodeWorkspace) { p.workspace = pathOf(sites->currentItem()); return p; }
  p.o = getForm();
  return p;
}

//--- authentication prompt ---------------------------------------------------
int askServerQuery(QWidget * parent, const engine::ServerQuery & q)
{
  QueryView v;
  v.title = q.identity ? (q.changed ? "Warning - Potential Security Breach!" : "Warning")
          : q.kind == engine::ServerQuery::Error ? "Error" : q.kind == engine::ServerQuery::Information ? "Information"
          : q.kind == engine::ServerQuery::Confirmation ? "Confirm" : "Warning";
  v.changed = q.changed;
  v.mainInstruction = u8(q.mainInstruction);
  v.message = u8(q.message);
  for (const std::string & b : q.buttons) v.buttons << u8(b);
  v.cancelIndex = q.cancelIndex;
  v.timeoutMs = q.timeoutMs; v.timeoutIndex = q.timeoutIndex;
  v.pollMs = q.pollMs; v.poll = q.poll;
  return askQuery(parent, v);
}

bool showAuthPrompt(QWidget * parent, const engine::PromptRequest & rq, std::vector<std::string> & answers)
{
  answers.assign(rq.prompts.size(), std::string());

  // '&' marks a keyboard accelerator in the engine's texts ("&Password:"); show plain labels.
  auto plain = [](const std::string & s) { QString t = u8(s); t.replace("&&", "\x01"); t.remove('&'); t.replace("\x01", "&"); return t.trimmed(); };

  if (uiScripted() && qEnvironmentVariableIsEmpty("WINSCP_DIALOG_SHOTS"))
  {
    // Headless: answers come from WINSCP_PROMPT_ANSWERS, consumed across prompts.
    static QStringList queue = qEnvironmentVariable("WINSCP_PROMPT_ANSWERS").split('|', Qt::SkipEmptyParts);
    for (size_t i = 0; i < rq.prompts.size(); ++i)
    {
      fprintf(stderr, "[prompt] %s%s / %s\n", rq.forTunnel ? "(tunnel) " : "", plain(rq.name).toUtf8().constData(),
              plain(rq.prompts[i]).toUtf8().constData());
      if (queue.isEmpty()) return false;
      answers[i] = s8(queue.takeFirst());
    }
    return true;
  }

  QDialog d(parent);
  QString title = plain(rq.name);
  d.setWindowTitle(title.isEmpty() ? QStringLiteral("Authentication") : title);
  d.setMinimumWidth(420);
  auto * lay = new QVBoxLayout(&d);
  if (rq.forTunnel)
  {
    auto * tl = new QLabel("<b>SSH tunnel</b>"); lay->addWidget(tl);
  }
  if (!rq.instructions.empty())
  {
    auto * il = new QLabel(u8(rq.instructions));
    il->setWordWrap(true); il->setTextFormat(Qt::PlainText);
    lay->addWidget(il);
  }
  auto * form = new QFormLayout;
  std::vector<QLineEdit *> edits;
  for (size_t i = 0; i < rq.prompts.size(); ++i)
  {
    auto * e = new QLineEdit;
    if (!rq.echo[i]) e->setEchoMode(QLineEdit::Password);
    QString label = plain(rq.prompts[i]);
    auto * l = new QLabel(label.isEmpty() ? QStringLiteral("Response:") : label);
    l->setTextFormat(Qt::PlainText);       // server-supplied text is never interpreted as markup
    form->addRow(l, e);
    edits.push_back(e);
  }
  lay->addLayout(form);
  auto * bb = new QDialogButtonBox(QDialogButtonBox::Ok | QDialogButtonBox::Cancel);
  lay->addWidget(bb);
  QObject::connect(bb, &QDialogButtonBox::accepted, &d, &QDialog::accept);
  QObject::connect(bb, &QDialogButtonBox::rejected, &d, &QDialog::reject);
  if (!edits.empty()) edits[0]->setFocus();

  if (execDialog(d, "authprompt") != QDialog::Accepted) return false;
  for (size_t i = 0; i < edits.size(); ++i) answers[i] = s8(edits[i]->text());
  return true;
}
