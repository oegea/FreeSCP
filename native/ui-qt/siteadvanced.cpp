//---------------------------------------------------------------------------
// siteadvanced.cpp — see siteadvanced.h. Pages, wording and what applies to which protocol are those of
// source/forms/SiteAdvanced.{dfm,cpp} (UpdateControls).
//---------------------------------------------------------------------------
#include "siteadvanced.h"
#include "logindialog.h"
#include "navpages.h"
#include "uicommon.h"

#include <QCheckBox>
#include <QComboBox>
#include <QDialog>
#include <QDialogButtonBox>
#include <QDir>
#include <QFileDialog>
#include <QGridLayout>
#include <QGroupBox>
#include <QHBoxLayout>
#include <QLabel>
#include <QLineEdit>
#include <QListWidget>
#include <QMenu>
#include <QPlainTextEdit>
#include <QPushButton>
#include <QRadioButton>
#include <QSpinBox>
#include <QToolButton>
#include <QVBoxLayout>

namespace {

bool isSsh(engine::Protocol p) { return p == engine::Protocol::Sftp || p == engine::Protocol::Scp; }
int defaultProxyPort(int method) { return (method == 3) ? 80 : (method == 4) ? 23 : 1080; }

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


// A page of group boxes, one below the other, each a grid of fields. A field is written back by save(),
// so that what a page shows and what it stores cannot come apart.
struct Page
{
  QWidget * w = new QWidget;
  QVBoxLayout * lay = new QVBoxLayout(w);
  QList<std::function<void()>> * onSave;
  explicit Page(QList<std::function<void()>> * s) : onSave(s) {}

  struct Group
  {
    QGroupBox * box; QGridLayout * grid; Page * page;
    int row() const { return grid->rowCount(); }
    QCheckBox * check(const QString & text, const char * name, bool & v, bool inverted = false)
    {
      auto * c = new QCheckBox(text); c->setObjectName(name); c->setChecked(v != inverted);
      grid->addWidget(c, row(), 0, 1, 2);
      page->onSave->append([c, &v, inverted] { v = (c->isChecked() != inverted); });
      return c;
    }
    QLabel * label(const QString & text, QWidget * buddy) { auto * l = new QLabel(text); l->setBuddy(buddy); l->setEnabled(buddy->isEnabled()); return l; }
    // the field beside its label (or below it)
    template <class W> W * field(const QString & text, const char * name, W * f, bool below = false)
    {
      f->setObjectName(name);
      const int r = row();
      auto * l = label(text, f); l->setObjectName(QString(name) + "Label");
      if (below) { grid->addWidget(l, r, 0, 1, 2); grid->addWidget(f, r + 1, 0, 1, 2); }
      else { grid->addWidget(l, r, 0); grid->addWidget(f, r, 1); }
      return f;
    }
    QComboBox * combo(const QString & text, const char * name, const QStringList & items, int & v)
    {
      auto * c = new QComboBox; c->addItems(items); c->setCurrentIndex(qBound(0, v, items.size() - 1));
      page->onSave->append([c, &v] { v = c->currentIndex(); });
      return field(text, name, c);
    }
    QComboBox * autoSwitch(const QString & text, const char * name, int & v) { return combo(text, name, { "Auto", "On", "Off" }, v); }
    QLineEdit * edit(const QString & text, const char * name, std::string & v, bool below = true)
    {
      auto * e = new QLineEdit(u8(v));
      page->onSave->append([e, &v] { v = s8(e->text().trimmed()); });
      return field(text, name, e, below);
    }
  };
  Group group(const QString & title)
  {
    auto * b = new QGroupBox(title); auto * g = new QGridLayout(b); g->setColumnStretch(0, 1);
    lay->addWidget(b);
    return { b, g, this };
  }
};
// (a label is found by the name of its field)
void enable(QWidget * f, bool on)
{
  f->setEnabled(on);
  if (QWidget * l = f->parentWidget() ? f->parentWidget()->findChild<QWidget *>(f->objectName() + "Label") : nullptr) l->setEnabled(on);
}

} // namespace

bool showSiteAdvanced(QWidget * parent, engine::ConnectOptions & original)
{
  engine::ConnectOptions o = original;
  QList<std::function<void()>> onSave;
  const bool sftp = (o.protocol == engine::Protocol::Sftp), scp = (o.protocol == engine::Protocol::Scp);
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
  auto * cbBuffer = new QCheckBox("Optimize connection &buffer size"); cbBuffer->setObjectName("bufferOpt"); cbBuffer->setChecked(o.bufferOpt);
  cbBuffer->setEnabled(o.protocol != engine::Protocol::WebDav);
  conBoxLay->addWidget(cbPassive); conHint->hide(); cbPassive->setToolTip(conHint->text()); conHint->setParent(conBox);
  conBoxLay->addWidget(cbBuffer);
  conLay->addWidget(conBox);
  // WinSCP: these two on the page Environment
  auto * envBox = new QGroupBox("Server environment"); auto * envGrid = new QGridLayout(envBox);
  envGrid->addWidget(eolLabel, 0, 0); envGrid->addWidget(eolCombo, 0, 1);
  envGrid->addWidget(utfLabel, 1, 0); envGrid->addWidget(utfCombo, 1, 1);
  envGrid->addWidget(utfHint, 2, 0, 1, 2); envGrid->setColumnStretch(0, 1);
  // Time zone offset: hours and minutes (SCP; FTP only with MLSD off, whose times are UTC)
  auto * tzRow = new QWidget; auto * tzLay = new QHBoxLayout(tzRow); tzLay->setContentsMargins(0, 0, 0, 0);
  auto * tzHours = new QSpinBox; tzHours->setObjectName("timeOffsetHours"); tzHours->setRange(-25, 25); tzHours->setValue(o.timeOffset / 60);
  auto * tzMinutes = new QSpinBox; tzMinutes->setObjectName("timeOffsetMinutes"); tzMinutes->setRange(-45, 45); tzMinutes->setSingleStep(15); tzMinutes->setValue(o.timeOffset % 60);
  tzLay->addWidget(tzHours); tzLay->addWidget(new QLabel("hours")); tzLay->addWidget(tzMinutes); tzLay->addWidget(new QLabel("minutes")); tzLay->addStretch(1);
  auto * tzLabel = new QLabel("Time &zone offset:"); tzLabel->setBuddy(tzHours);
  auto * tzAuto = new QCheckBox("Detect &automatically"); tzAuto->setObjectName("timeOffsetAuto"); tzAuto->setChecked(o.timeOffsetAuto);
  envGrid->addWidget(tzLabel, 3, 0); envGrid->addWidget(tzRow, 3, 1); envGrid->addWidget(tzAuto, 4, 1);
  tzRow->setToolTip("SCP: used when the server's listing does not say its time zone (ls without --full-time).\n"
                    "FTP: used with the MLSD command turned off (page FTP) and without the detection.");
  auto * dstBox = new QGroupBox("Daylight saving time"); auto * dstLay = new QVBoxLayout(dstBox);
  auto * dstUnix = new QRadioButton("Adjust remote timestamp to local co&nventions"); dstUnix->setObjectName("dstUnix");
  auto * dstWin = new QRadioButton("Adjust remote timestamp with &DST"); dstWin->setObjectName("dstWin");
  (o.dstWin ? dstWin : dstUnix)->setChecked(true);
  dstLay->addWidget(dstUnix); dstLay->addWidget(dstWin); dstBox->setEnabled(sftp || scp);
  envLay->addWidget(envBox); envLay->addWidget(dstBox); envLay->addStretch(1);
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
  auto * ipBox = new QGroupBox("Internet protocol version"); auto * ipRow = new QHBoxLayout(ipBox);
  static const struct { const char * text, * name; } kVersions[] = { { "A&uto", "ipAuto" }, { "IPv&4", "ipv4" }, { "IPv&6", "ipv6" } };
  QRadioButton * ipBtn[3];
  for (int i = 0; i < 3; ++i) { ipBtn[i] = new QRadioButton(kVersions[i].text); ipBtn[i]->setObjectName(kVersions[i].name); ipRow->addWidget(ipBtn[i]); }
  ipRow->addStretch(1);
  ipBtn[qBound(0, o.ipVersion, 2)]->setChecked(true);
  ipBox->setEnabled(isSsh(o.protocol) || o.protocol == engine::Protocol::Ftp);
  if (ftp)      // (WinSCP turns off Auto instead: the engine makes no difference between the two)
  { ipBtn[2]->setEnabled(false); ipBtn[2]->setToolTip("With FTP, Auto uses IPv6 where the server has it."); }
  conLay->addSpacing(8); conLay->addWidget(toBox); conLay->addWidget(kaBox); conLay->addWidget(ipBox); conLay->addStretch(1);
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
  auto * tnOn = new QCheckBox("&Connect through SSH tunnel"); tnOn->setObjectName("tunnel");
  tnOn->setChecked(o.tunnel);
  auto tnIsOn = [tnOn] { return tnOn->isChecked(); };
  auto * pxTab = new QWidget; auto * pxLay = new QVBoxLayout(pxTab);
  auto * pxBox = new QGroupBox("Proxy"); auto * pxGrid = new QGridLayout(pxBox); pxLay->addWidget(pxBox);
  auto * pxType = new QComboBox; pxType->setObjectName("proxyType");
  // Telnet and Local for SSH connections only: SFTP, SCP and the tunnel of any session
  pxType->addItems({ "None", "SOCKS4", "SOCKS5", "HTTP" });
  if (isSsh(o.protocol) || o.tunnel || o.proxyMethod > 3) pxType->addItems({ "Telnet", "Local" });
  pxType->setCurrentIndex(qBound(0, o.proxyMethod, pxType->count() - 1));
  auto * pxHost = new QLineEdit(u8(o.proxyHost)); pxHost->setObjectName("proxyHost");
  auto * pxPort = new QSpinBox; pxPort->setObjectName("proxyPort"); pxPort->setRange(1, 65535);
  pxPort->setValue(o.proxyPort > 0 ? o.proxyPort : defaultProxyPort(o.proxyMethod));
  auto * pxUser = new QLineEdit(u8(o.proxyUser)); pxUser->setObjectName("proxyUser");
  auto * pxPass = new QLineEdit(u8(o.proxyPassword)); pxPass->setEchoMode(QLineEdit::Password);
  auto * pxTypeLabel = new QLabel("Proxy &type:"); pxTypeLabel->setBuddy(pxType);
  pxGrid->addWidget(pxTypeLabel, 0, 0); pxGrid->addWidget(pxType, 0, 1);
  serverGrid(pxGrid, 1, "Proxy &hostname:", pxHost, pxPort, pxUser, pxPass);
  auto * psBox = new QGroupBox("Proxy settings"); auto * psGrid = new QGridLayout(psBox); psGrid->setColumnStretch(0, 1);
  const QString patterns = "Patterns:\n\\n for new line\n\\r for carriage return\n\\t for tab\n\\xXX for any hex ascii code\n\\\\ for backslash\n%host expands to hostname\n"
                           "%port expands to port number\n%user expands to proxy username\n%pass expands to proxy password\n%% for percent sign";
  auto * psTelnetLabel = new QLabel("Telnet co&mmand:"); auto * psTelnet = new QLineEdit(u8(o.proxyTelnetCommand)); psTelnet->setObjectName("proxyTelnetCommand");
  auto * psLocalLabel = new QLabel("Local proxy co&mmand:"); auto * psLocal = new QLineEdit(u8(o.proxyLocalCommand)); psLocal->setObjectName("proxyLocalCommand");
  psTelnetLabel->setBuddy(psTelnet); psLocalLabel->setBuddy(psLocal);
  psTelnet->setToolTip(patterns); psLocal->setToolTip(patterns + "\n%proxyhost, %proxyport expand to the proxy's hostname and port\n\nRun by /bin/sh; its standard input and output are the connection.");
  psLocal->setPlaceholderText("nc -X 5 -x %proxyhost:%proxyport %host %port");
  auto * psLocalhost = new QCheckBox("Co&nsider proxying local host connections"); psLocalhost->setObjectName("proxyLocalhost"); psLocalhost->setChecked(o.proxyLocalhost);
  auto * psDns = new QComboBox; psDns->setObjectName("proxyDns"); psDns->addItems({ "Auto", "No", "Yes" });
  psDns->setCurrentIndex(o.proxyDns == 1 ? 2 : o.proxyDns == 2 ? 1 : 0);
  auto * psDnsLabel = new QLabel("Do &DNS name lookup at proxy end:"); psDnsLabel->setBuddy(psDns);
  psGrid->addWidget(psTelnetLabel, 0, 0, 1, 2); psGrid->addWidget(psTelnet, 1, 0, 1, 2);
  psGrid->addWidget(psLocalLabel, 2, 0, 1, 2); psGrid->addWidget(psLocal, 3, 0, 1, 2);
  psGrid->addWidget(psLocalhost, 4, 0, 1, 2); psGrid->addWidget(psDnsLabel, 5, 0); psGrid->addWidget(psDns, 5, 1);
  pxLay->addWidget(psBox); pxLay->addStretch(1);
  auto syncProxy = [=] {
    const int m = pxType->currentIndex();
    const bool sshWay = isSsh(o.protocol) || tnIsOn();
    const QString cmd = (m == 5) ? psLocal->text() : psTelnet->text();
    auto uses = [&](const char * p) { return m > 3 && cmd.contains(p, Qt::CaseInsensitive); };
    pxHost->setEnabled((m >= 1 && m <= 4) || uses("%proxyhost")); pxPort->setEnabled((m >= 1 && m <= 4) || uses("%proxyport"));
    pxUser->setEnabled((m == 1 && !ftp) || m == 2 || m == 3 || uses("%user")); pxPass->setEnabled(m == 2 || m == 3 || uses("%pass"));
    psBox->setVisible(sshWay); psBox->setEnabled(m != 0);
    psLocal->setVisible(m == 5); psLocalLabel->setVisible(m == 5); psTelnet->setVisible(m != 5); psTelnetLabel->setVisible(m != 5);
    psTelnet->setEnabled(m == 4); psTelnetLabel->setEnabled(m == 4);
  };
  QObject::connect(psLocal, &QLineEdit::textChanged, &d, [=] { syncProxy(); }); QObject::connect(psTelnet, &QLineEdit::textChanged, &d, [=] { syncProxy(); });
  QObject::connect(pxType, &QComboBox::currentIndexChanged, &d, [=](int i) {
    // follow the type's usual port unless the user chose their own
    if (pxPort->value() == 1080 || pxPort->value() == 80 || pxPort->value() == 23) pxPort->setValue(defaultProxyPort(i));
    syncProxy();
  });
  syncProxy();
  tabs->addPage(pxTab, "Proxy");

  //--- SSH tunnel ---
  auto * tnTab = new QWidget; auto * tnLay = new QVBoxLayout(tnTab);
  QObject::connect(tnOn, &QCheckBox::toggled, &d, [=](bool on) {
    if (on && pxType->count() == 4) pxType->addItems({ "Telnet", "Local" });
    syncProxy();
  });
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
  auto * drRemember = new QCheckBox("Re&member last used directory"); drRemember->setObjectName("rememberDir"); drRemember->setChecked(o.rememberDir);
  auto * drSync = new QCheckBox("&Synchronize browsing"); drSync->setObjectName("syncBrowsing"); drSync->setChecked(o.syncBrowsing);
  drBoxLay->addWidget(drSync);
  drBoxLay->addWidget(drRl); drBoxLay->addWidget(drRemote); drBoxLay->addWidget(drLl); drBoxLay->addWidget(drLocalRow);
  drBoxLay->addWidget(drRemember);
  auto * roBox = new QGroupBox("Directory reading options"); auto * roLay = new QVBoxLayout(roBox);
  auto option = [&](const char * text, const char * name, bool & v, int indent = 0) {
    auto * c = new QCheckBox(text); c->setObjectName(name); c->setChecked(v);
    auto * r = new QHBoxLayout; r->addSpacing(indent); r->addWidget(c); roLay->addLayout(r);
    onSave << [c, &v] { v = c->isChecked(); };
    return c; };
  auto * roCache = option("Cache &visited remote directories", "cacheDirs", o.cacheDirs);
  auto * roChanges = option("Cache &directory changes", "cacheDirChanges", o.cacheDirChanges);
  auto * roPermanent = option("&Permanent cache", "cachePermanent", o.cachePermanent, 18);
  auto * roResolve = option("Resolve symbolic li&nks", "resolveLinks", o.resolveLinks);
  auto * roFollow = option("&Follow symbolic links to directories", "followLinks", o.followLinks);
  roCache->setToolTip("A directory visited before is shown as it was read then. Refresh reads it again.");
  roFollow->setToolTip("Transfers of a directory go into the links to directories it contains. Deleting never does.");
  roResolve->setEnabled(sftp || scp); roFollow->setEnabled(sftp || scp || ftp);
  auto syncCache = [=] {
    roChanges->setEnabled(!scp || roCache->isChecked());
    roPermanent->setEnabled(roChanges->isEnabled() && roChanges->isChecked()); };
  QObject::connect(roCache, &QCheckBox::toggled, &d, syncCache); QObject::connect(roChanges, &QCheckBox::toggled, &d, syncCache); syncCache();
  auto * drHint = new QLabel("The directories the panels open when the session connects.");
  drHint->setWordWrap(true); drHint->setStyleSheet("color: gray;");
  drLay->addWidget(drBox); drLay->addWidget(drHint); drLay->addWidget(roBox); drLay->addStretch(1);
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

  //--- Recycle bin ---
  Page rb(&onSave);
  auto rbG = rb.group("Recycle bin");
  auto * rbDel = rbG.check("&Preserve deleted remote files to recycle bin", "recycleDeleted", o.recycleDeleted);
  auto * rbOver = rbG.check("Preserve &overwritten remote files to recycle bin (SFTP only)", "recycleOverwritten", o.recycleOverwritten);
  if (o.recyclePath.empty()) o.recyclePath = engine::kDefaultRecyclePath;
  auto * rbPath = rbG.edit("&Remote recycle bin:", "recyclePath", o.recyclePath);
  auto * rbHint = new QLabel("The directory must exist on the server, on the same file system for SFTP and FTP. A file that cannot be moved there is not deleted.");
  rbHint->setWordWrap(true); rbHint->setStyleSheet("color: gray;"); rb.lay->addWidget(rbHint); rb.lay->addStretch(1);
  rbOver->setEnabled(sftp);
  auto syncBin = [=] { enable(rbPath, rbDel->isChecked() || (rbOver->isEnabled() && rbOver->isChecked())); };
  QObject::connect(rbDel, &QCheckBox::toggled, &d, syncBin); QObject::connect(rbOver, &QCheckBox::toggled, &d, syncBin); syncBin();
  tabs->addPage(rb.w, "Recycle bin");

  //--- FTP ---
  Page fp(&onSave);
  auto fpG = fp.group("Protocol options");
  fpG.edit("&Account:", "ftpAccount", o.ftpAccount, false)->setMinimumWidth(230);
  auto * fpPost = new QPlainTextEdit(u8(o.ftpPostLogin)); fpPost->setMaximumHeight(90); fpPost->setLineWrapMode(QPlainTextEdit::NoWrap);
  fpG.field("Post login &commands:", "ftpPostLogin", fpPost, true);
  onSave << [&o, fpPost] { o.ftpPostLogin = s8(fpPost->toPlainText().trimmed()); };
  auto * fpList = fpG.autoSwitch("&Support for listing of hidden files:", "ftpListAll", o.ftpListAll);
  auto * fpMlsd = fpG.autoSwitch("Use &MLSD command for directory listing", "ftpMlsd", o.ftpMlsd);
  auto * fpPasv = fpG.autoSwitch("&Force IP address for passive mode connections:", "ftpForcePasvIp", o.ftpForcePasvIp);
  fpG.autoSwitch("Use &HOST command to select host on the server", "ftpHost", o.ftpHost);
  auto syncFtp = [=] {
    enable(fpList, fpMlsd->currentIndex() == 2);
    enable(fpPasv, cbPassive->isChecked() && !ipBtn[2]->isChecked()); };
  QObject::connect(fpMlsd, &QComboBox::currentIndexChanged, &d, syncFtp); QObject::connect(cbPassive, &QCheckBox::toggled, &d, syncFtp);
  QObject::connect(ipBtn[2], &QRadioButton::toggled, &d, syncFtp); syncFtp();
  fp.lay->addStretch(1);
  tabs->addPage(fp.w, "FTP");

  auto syncTime = [=] {
    const bool ftpTimes = ftp && fpMlsd->currentIndex() == 2;
    tzAuto->setEnabled(ftpTimes);
    tzRow->setEnabled(scp || (ftpTimes && !tzAuto->isChecked())); tzLabel->setEnabled(tzRow->isEnabled() || tzAuto->isEnabled());
  };
  QObject::connect(tzAuto, &QCheckBox::toggled, &d, syncTime); QObject::connect(fpMlsd, &QComboBox::currentIndexChanged, &d, syncTime); syncTime();

  // in WinSCP's order; pages of another protocol are not there
  QStringList order = { "Environment", "Environment/Directories", "Environment/Recycle bin" };
  if (ftp) order << "Environment/FTP";
  order << "Connection" << "Connection/Proxy" << "Connection/Tunnel" << "SSH" << "SSH/Authentication" << "Note";
  tabs->arrange(order);

  // open on the page that has something set
  tabs->setCurrentIndex(o.tunnel ? 2 : (o.proxyMethod != 0 ? 1 : 6));    // else Environment, the first in the tree
  {
    bool okIdx = false; int forced = qEnvironmentVariable("WINSCP_ADVANCED_TAB").toInt(&okIdx);   // dev: render a given page
    if (okIdx) tabs->setCurrentIndex(qBound(0, forced, tabs->count() - 1));
  }

  auto * bb = new QDialogButtonBox(QDialogButtonBox::Ok | QDialogButtonBox::Cancel);
  bb->button(QDialogButtonBox::Ok)->setObjectName("dialogOk");
  auto * bottom = new QHBoxLayout; bottom->addWidget(coBtn); bottom->addWidget(bb, 1);
  outer->addLayout(bottom);
  QObject::connect(bb, &QDialogButtonBox::rejected, &d, &QDialog::reject);
  QObject::connect(bb, &QDialogButtonBox::accepted, &d, [&] {
    if (pxType->currentIndex() > 3 && !isSsh(o.protocol) && !tnOn->isChecked())
    { tabs->setCurrentIndex(1); appMessage(&d, "Proxy", "Telnet and local proxies are supported for SFTP and SCP only."); return; }
    if (pxType->currentIndex() == 5 && psLocal->text().trimmed().isEmpty())
    { tabs->setCurrentIndex(1); appMessage(&d, "Proxy", "Please enter the local proxy command."); return; }
    if (pxType->currentIndex() != 0 && pxHost->isEnabled() && pxHost->text().trimmed().isEmpty())
    { tabs->setCurrentIndex(1); appMessage(&d, "Proxy", "Please enter the proxy host name."); return; }
    if (tnOn->isChecked() && tnHost->text().trimmed().isEmpty())
    { tabs->setCurrentIndex(2); appMessage(&d, "Tunnel", "Please enter the host name of the SSH server to tunnel through."); return; }
    if (rbPath->isEnabled() && !rbPath->text().trimmed().startsWith('/'))
    { tabs->setCurrentIndex(8); appMessage(&d, "Recycle bin", "Please enter the full path of the remote recycle bin."); return; }
    d.accept();
  });

  if (execDialog(d, "advanced") != QDialog::Accepted) return false;
  for (const auto & save : onSave) save();
  o.timeOffset = tzHours->value() * 60 + tzMinutes->value();
  o.timeOffsetAuto = tzAuto->isChecked();
  o.dstWin = dstWin->isChecked();
  o.bufferOpt = cbBuffer->isChecked();
  o.ipVersion = ipBtn[1]->isChecked() ? 1 : ipBtn[2]->isChecked() ? 2 : 0;
  o.proxyTelnetCommand = s8(psTelnet->text()); o.proxyLocalCommand = s8(psLocal->text().trimmed());
  o.proxyLocalhost = psLocalhost->isChecked();
  o.proxyDns = psDns->currentIndex() == 2 ? 1 : psDns->currentIndex() == 1 ? 2 : 0;
  o.rememberDir = drRemember->isChecked();
  o.syncBrowsing = drSync->isChecked();
  if (o.recyclePath == engine::kDefaultRecyclePath) o.recyclePath.clear();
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
  original = o;
  return true;
}
