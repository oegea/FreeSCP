//---------------------------------------------------------------------------
// siteadvanced.cpp — see siteadvanced.h. Pages, wording and what applies to which protocol are those of
// source/forms/SiteAdvanced.{dfm,cpp} (UpdateControls).
//---------------------------------------------------------------------------
#include "siteadvanced.h"
#include "keytools.h"
#include "enginebridge.h"
#include "logindialog.h"
#include "navpages.h"
#include "systemproxy.h"
#include "uicommon.h"

#include <QApplication>
#include <QCheckBox>
#include <QClipboard>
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
#include <QRegularExpression>
#include <QSpinBox>
#include <QToolButton>
#include <QVBoxLayout>

namespace {

bool isSsh(engine::Protocol p) { return p == engine::Protocol::Sftp || p == engine::Protocol::Scp; }
int defaultProxyPort(int method) { return engine::isFtpProxy(method) ? 21 : (method == 3) ? 80 : (method == 4) ? 23 : 1080; }

// A small "file path + browse" row.
QWidget * keyRow(QWidget * dlg, QLineEdit * edit, const char * name)
{
  auto * row = new QWidget;
  auto * lay = new QHBoxLayout(row);
  lay->setContentsMargins(0, 0, 0, 0);
  auto * btn = new QToolButton; btn->setText("\xE2\x80\xA6");
  lay->addWidget(edit, 1); lay->addWidget(btn);
  QObject::connect(btn, &QToolButton::clicked, dlg, [dlg, edit] {
    QString f = QFileDialog::getOpenFileName(dlg, T("Select SSH private key"), QDir::homePath() + "/.ssh");
    if (!f.isEmpty()) edit->setText(f);
  });
  // instead of a file: a key that the agent has
  auto * agent = new QPushButton(T("Agent\xE2\x80\xA6")); agent->setAutoDefault(false); agent->setObjectName(name); lay->addWidget(agent);
  agent->setToolTip(T("Choose one of the keys of the SSH agent")); agent->setEnabled(engine::agentAvailable());
  QObject::connect(agent, &QPushButton::clicked, dlg, [dlg, edit] { const QString f = keytools::chooseAgentKey(dlg, edit->text().trimmed()); if (!f.isEmpty()) edit->setText(f); });
  return row;
}


// ... for any other file
QWidget * fileRow(QWidget * dlg, QLineEdit * edit, const QString & title, const QString & filter, const std::function<bool(const QString &)> & accept = nullptr)
{
  auto * row = new QWidget; auto * lay = new QHBoxLayout(row); lay->setContentsMargins(0, 0, 0, 0);
  auto * btn = new QToolButton; btn->setText("\xE2\x80\xA6");
  lay->addWidget(edit, 1); lay->addWidget(btn);
  QObject::connect(btn, &QToolButton::clicked, dlg, [=] {
    const QString f = QFileDialog::getOpenFileName(dlg, title, edit->text().isEmpty() ? QDir::homePath() : edit->text(), filter);
    if (!f.isEmpty() && (!accept || accept(f))) edit->setText(f);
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
    QComboBox * autoSwitch(const QString & text, const char * name, int & v) { return combo(text, name, { T("Auto"), T("On"), T("Off") }, v); }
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
// WinSCP's lists of ciphers and key exchange methods: in order of preference, Up and Down, or dragged. What is
// below the "warn" line is asked about before it is used.
struct Algorithm { const char * name; const char * text; };
const Algorithm kCiphers[] = {            // WinSCP's texts (CIPHER_NAME_..., KEX_NAME_...)
  { "aes", "AES" }, { "chacha20", "ChaCha20" }, { "aesgcm", "AES-GCM" }, { "3des", "3DES" }, { "WARN", TN("-- warn below here --") },
  { "des", "DES" }, { "blowfish", TN("Blowfish") }, { "arcfour", TN("Arcfour") } };
const Algorithm kKex[] = {
  { "ntru-curve25519", TN("NTRU Prime / Curve25519 hybrid kex") }, { "mlkem-curve25519", TN("ML-KEM / Curve25519 hybrid kex") },
  { "mlkem-nist", TN("ML-KEM / NIST ECDH hybrid kex") }, { "ecdh", TN("ECDH key exchange") }, { "dh-gex-sha1", TN("Diffie-Hellman group exchange") },
  { "dh-group18-sha512", TN("Diffie-Hellman group 18 (8192-bit)") }, { "dh-group17-sha512", TN("Diffie-Hellman group 17 (6144-bit)") },
  { "dh-group16-sha512", TN("Diffie-Hellman group 16 (4096-bit)") }, { "dh-group15-sha512", TN("Diffie-Hellman group 15 (3072-bit)") },
  { "dh-group14-sha1", TN("Diffie-Hellman group 14 (2048-bit)") }, { "rsa", TN("RSA-based key exchange") }, { "WARN", TN("-- warn below here --") },
  { "dh-group1-sha1", TN("Diffie-Hellman group 1 (1024-bit)") } };
template <size_t N> void algorithmList(Page::Group g, const QString & label, const char * name, const Algorithm (&all)[N], std::string & value)
{
  auto * list = new QListWidget; list->setDragDropMode(QAbstractItemView::InternalMove);
  const bool kex = (qstrcmp(name, "kexList") == 0);
  const std::string own = engine::fullAlgorithmList(kex, "");
  for (const QString & n : u8(engine::fullAlgorithmList(kex, value)).split(',', Qt::SkipEmptyParts))
  {
    Algorithm x = { nullptr, nullptr };
    for (const Algorithm & a : all) if (n == a.name) x = a;
    auto * i = new QListWidgetItem(x.text ? T(x.text) : n, list); i->setData(Qt::UserRole, n);
  }
  g.field(label, name, list, true);
  auto * up = new QPushButton(T("&Up")), * down = new QPushButton(T("&Down"));
  up->setObjectName(QString(name) + "Up"); down->setObjectName(QString(name) + "Down");
  auto * col = new QVBoxLayout; col->addWidget(up); col->addWidget(down); col->addStretch(1);
  auto * w = new QWidget; w->setLayout(col); col->setContentsMargins(0, 0, 0, 0);
  const int row = g.grid->rowCount() - 1;
  g.grid->removeWidget(list); g.grid->addWidget(list, row, 0); g.grid->addWidget(w, row, 1);
  auto sync = [=] { up->setEnabled(list->currentRow() > 0); down->setEnabled(list->currentRow() >= 0 && list->currentRow() < list->count() - 1); };
  auto move = [=](int by) { const int from = list->currentRow(); QListWidgetItem * i = list->takeItem(from); list->insertItem(from + by, i); list->setCurrentRow(from + by); };
  QObject::connect(up, &QPushButton::clicked, list, [=] { move(-1); }); QObject::connect(down, &QPushButton::clicked, list, [=] { move(1); });
  QObject::connect(list, &QListWidget::currentRowChanged, list, sync);
  QObject::connect(list->model(), &QAbstractItemModel::rowsMoved, list, sync); sync();
  for (QPushButton * b : { up, down }) b->setAutoDefault(false);
  g.page->onSave->append([list, own, &value] {
    QStringList now; for (int i = 0; i < list->count(); ++i) now << list->item(i)->data(Qt::UserRole).toString();
    value = s8(now.join(',')); if (value == own) value.clear();
  });
}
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
  d.setWindowTitle(T("Advanced Site Settings"));
  d.resize(680, 500);
  auto * outer = new QVBoxLayout(&d);
  auto * tabs = new NavPages;
  outer->addWidget(tabs, 1);

  //--- Connection ---
  auto * conTab = new QWidget; auto * conLay = new QVBoxLayout(conTab);
  auto * envTab = new QWidget; auto * envLay = new QVBoxLayout(envTab);
  auto * cbPassive = new QCheckBox(T("&Passive mode"));
  cbPassive->setChecked(o.ftpPassive);
  cbPassive->setEnabled(o.protocol == engine::Protocol::Ftp);
  auto * conHint = new QLabel(o.protocol == engine::Protocol::Ftp
    ? T("In passive mode the client opens the data connections. Turn it off only for servers that "
      "require active mode (the server then connects back to this computer).")
    : T("Passive mode applies to the FTP protocol only."));
  conHint->setWordWrap(true); conHint->setStyleSheet("color: gray;");
  auto * eolCombo = new QComboBox; eolCombo->setObjectName("eol"); eolCombo->addItems({ "LF", "CR/LF" });
  eolCombo->setCurrentIndex(o.serverCrLf ? 1 : 0); eolCombo->setEnabled(isSsh(o.protocol));
  auto * eolLabel = new QLabel(T("End-of-&line characters (if not indicated by server):")); eolLabel->setBuddy(eolCombo);
  auto * utfCombo = new QComboBox; utfCombo->addItems({ T("Auto"), T("On"), T("Off") });
  utfCombo->setCurrentIndex(qBound(0, o.utf8Names, 2));
  auto * utfLabel = new QLabel(T("&UTF-8 encoding for filenames:")); utfLabel->setBuddy(utfCombo);
  auto * utfHint = new QLabel(T("Choose On if file names with accents or non-Latin characters look wrong or cannot "
                              "be transferred (typically SCP, or FTP servers that do not announce UTF-8)."));
  utfHint->setWordWrap(true); utfHint->setStyleSheet("color: gray;");
  auto * conBox = new QGroupBox(T("Connection")); auto * conBoxLay = new QVBoxLayout(conBox);
  auto * cbBuffer = new QCheckBox(T("Optimize connection &buffer size")); cbBuffer->setObjectName("bufferOpt"); cbBuffer->setChecked(o.bufferOpt);
  cbBuffer->setEnabled(o.protocol != engine::Protocol::WebDav);
  conBoxLay->addWidget(cbPassive); conHint->hide(); cbPassive->setToolTip(conHint->text()); conHint->setParent(conBox);
  conBoxLay->addWidget(cbBuffer);
  conLay->addWidget(conBox);
  // WinSCP: these two on the page Environment
  auto * envBox = new QGroupBox(T("Server environment")); auto * envGrid = new QGridLayout(envBox);
  envGrid->addWidget(eolLabel, 0, 0); envGrid->addWidget(eolCombo, 0, 1);
  envGrid->addWidget(utfLabel, 1, 0); envGrid->addWidget(utfCombo, 1, 1);
  envGrid->addWidget(utfHint, 2, 0, 1, 2); envGrid->setColumnStretch(0, 1);
  // Time zone offset: hours and minutes (SCP; FTP only with MLSD off, whose times are UTC)
  auto * tzRow = new QWidget; auto * tzLay = new QHBoxLayout(tzRow); tzLay->setContentsMargins(0, 0, 0, 0);
  auto * tzHours = new QSpinBox; tzHours->setObjectName("timeOffsetHours"); tzHours->setRange(-25, 25); tzHours->setValue(o.timeOffset / 60);
  auto * tzMinutes = new QSpinBox; tzMinutes->setObjectName("timeOffsetMinutes"); tzMinutes->setRange(-45, 45); tzMinutes->setSingleStep(15); tzMinutes->setValue(o.timeOffset % 60);
  tzLay->addWidget(tzHours); tzLay->addWidget(new QLabel(T("hours"))); tzLay->addWidget(tzMinutes); tzLay->addWidget(new QLabel(T("minutes"))); tzLay->addStretch(1);
  auto * tzLabel = new QLabel(T("Time &zone offset:")); tzLabel->setBuddy(tzHours);
  auto * tzAuto = new QCheckBox(T("Detect &automatically")); tzAuto->setObjectName("timeOffsetAuto"); tzAuto->setChecked(o.timeOffsetAuto);
  envGrid->addWidget(tzLabel, 3, 0); envGrid->addWidget(tzRow, 3, 1); envGrid->addWidget(tzAuto, 4, 1);
  tzRow->setToolTip(T("SCP: used when the server's listing does not say its time zone (ls without --full-time).\n"
                    "FTP: used with the MLSD command turned off (page FTP) and without the detection."));
  auto * dstBox = new QGroupBox(T("Daylight saving time")); auto * dstLay = new QVBoxLayout(dstBox);
  auto * dstUnix = new QRadioButton(T("Adjust remote timestamp to local co&nventions")); dstUnix->setObjectName("dstUnix");
  auto * dstWin = new QRadioButton(T("Adjust remote timestamp with &DST")); dstWin->setObjectName("dstWin");
  (o.dstWin ? dstWin : dstUnix)->setChecked(true);
  dstLay->addWidget(dstUnix); dstLay->addWidget(dstWin); dstBox->setEnabled(sftp || scp);
  envLay->addWidget(envBox); envLay->addWidget(dstBox); envLay->addStretch(1);
  // Timeouts and keepalives, as on WinSCP's Connection page
  auto * toBox = new QGroupBox(T("Timeouts"));
  auto * toRow = new QHBoxLayout(toBox);
  auto * toSpin = new QSpinBox; toSpin->setObjectName("timeout"); toSpin->setRange(5, 6000); toSpin->setValue(qBound(5, o.timeout, 6000));
  auto * toLabel = new QLabel(T("Server &response timeout:")); toLabel->setBuddy(toSpin);
  toRow->addWidget(toLabel); toRow->addWidget(toSpin); toRow->addWidget(new QLabel(T("seconds"))); toRow->addStretch(1);
  const bool ftp = (o.protocol == engine::Protocol::Ftp);
  const bool keepalives = ftp || isSsh(o.protocol);   // WinSCP has none for WebDAV / S3
  auto * kaBox = new QGroupBox(T("Keepalives"));
  auto * kaLay = new QVBoxLayout(kaBox);
  auto * kaOff = new QRadioButton(T("&Off")); kaOff->setObjectName("pingOff");
  auto * kaOne = new QRadioButton(ftp ? T("Executing &dummy protocol commands") : T("Sending of &null SSH packets"));
  kaOne->setObjectName(ftp ? "pingDummy" : "pingNull");
  auto * kaTwo = new QRadioButton(ftp ? T("&And additionally reading the current directory") : T("Executing &dummy protocol commands"));
  kaTwo->setObjectName(ftp ? "pingList" : "pingDummy");
  const int kaType = ftp ? o.ftpPingType : o.pingType;
  (kaType == 1 ? kaOne : kaType == 2 ? kaTwo : kaOff)->setChecked(true);
  auto * kaSpin = new QSpinBox; kaSpin->setObjectName("pingInterval"); kaSpin->setRange(1, 3600);
  kaSpin->setValue(qBound(1, ftp ? o.ftpPingInterval : o.pingInterval, 3600));
  auto * kaRow = new QHBoxLayout;
  auto * kaLabel = new QLabel(T("Seconds &between keepalives:")); kaLabel->setBuddy(kaSpin);
  kaRow->addWidget(kaLabel); kaRow->addWidget(kaSpin); kaRow->addStretch(1);
  kaLay->addWidget(kaOff); kaLay->addWidget(kaOne); kaLay->addWidget(kaTwo); kaLay->addLayout(kaRow);
  auto syncKa = [=] { kaSpin->setEnabled(!kaOff->isChecked()); kaLabel->setEnabled(!kaOff->isChecked()); };
  syncKa();
  QObject::connect(kaOff, &QRadioButton::toggled, &d, syncKa);
  kaBox->setVisible(keepalives);
  auto * ipBox = new QGroupBox(T("Internet protocol version")); auto * ipRow = new QHBoxLayout(ipBox);
  static const struct { const char * text, * name; } kVersions[] = { { TN("A&uto"), "ipAuto" }, { "IPv&4", "ipv4" }, { "IPv&6", "ipv6" } };
  QRadioButton * ipBtn[3];
  for (int i = 0; i < 3; ++i) { ipBtn[i] = new QRadioButton(T(kVersions[i].text)); ipBtn[i]->setObjectName(kVersions[i].name); ipRow->addWidget(ipBtn[i]); }
  ipRow->addStretch(1);
  ipBtn[qBound(0, o.ipVersion, 2)]->setChecked(true);
  ipBox->setEnabled(isSsh(o.protocol) || o.protocol == engine::Protocol::Ftp);
  if (ftp)      // (WinSCP turns off Auto instead: the engine makes no difference between the two)
  { ipBtn[2]->setEnabled(false); ipBtn[2]->setToolTip(T("With FTP, Auto uses IPv6 where the server has it.")); }
  conLay->addSpacing(8); conLay->addWidget(toBox); conLay->addWidget(kaBox); conLay->addWidget(ipBox); conLay->addStretch(1);
  tabs->addPage(conTab, TN("Connection"));

  //--- Proxy ---
  // WinSCP's arrangement for a server: the name and the port, below them the user and the password
  auto serverGrid = [&d](QGridLayout * g, int row, const QString & hostText, QLineEdit * h, QSpinBox * p, QLineEdit * u, QLineEdit * pw) {
    auto cap = [](const QString & t, QWidget * w) { auto * l = new QLabel(t); l->setBuddy(w); return l; };
    g->addWidget(cap(hostText, h), row, 0, 1, 3); g->addWidget(cap(T("Po&rt number:"), p), row, 3);
    g->addWidget(h, row + 1, 0, 1, 3); g->addWidget(p, row + 1, 3);
    g->addWidget(cap(T("&Username:"), u), row + 2, 0, 1, 2); g->addWidget(cap(T("&Password:"), pw), row + 2, 2, 1, 2);
    g->addWidget(u, row + 3, 0, 1, 2); g->addWidget(pw, row + 3, 2, 1, 2);
    for (int c = 0; c < 4; ++c) g->setColumnStretch(c, 1);
  };
  auto * tnOn = new QCheckBox(T("&Connect through SSH tunnel")); tnOn->setObjectName("tunnel");
  tnOn->setChecked(o.tunnel);
  auto tnIsOn = [tnOn] { return tnOn->isChecked(); };
  auto * pxTab = new QWidget; auto * pxLay = new QVBoxLayout(pxTab);
  auto * pxBox = new QGroupBox(T("Proxy")); auto * pxGrid = new QGridLayout(pxBox); pxLay->addWidget(pxBox);
  auto * pxType = new QComboBox; pxType->setObjectName("proxyType");
  // Telnet and Local for SSH connections only: SFTP, SCP and the tunnel of any session
  // The data of an item is its ConnectOptions::proxyMethod
  { int m = 0; for (const QString & t : { T("None"), QString("SOCKS4"), QString("SOCKS5"), QString("HTTP") }) pxType->addItem(t, m++); }
  // those of FTP only for FTP (or if one is set: a session of another protocol does not start with it, instead of going past the proxy)
  if (o.protocol == engine::Protocol::Ftp || engine::isFtpProxy(o.proxyMethod))
    for (int i = 0; i < engine::kFtpProxyCount; ++i) pxType->addItem(engine::kFtpProxyTypes[i], engine::kFtpProxy + 1 + i);
  auto addSshProxies = [pxType] { if (pxType->findData(4) < 0) { pxType->addItem(T("Telnet"), 4); pxType->addItem(T("Local"), 5); } };
  if (isSsh(o.protocol) || o.tunnel || o.proxyMethod == 4 || o.proxyMethod == 5) addSshProxies();
  pxType->setCurrentIndex(qMax(0, pxType->findData(o.proxyMethod)));
  pxType->setMaxVisibleItems(12);
  auto method = [pxType] { return pxType->currentData().toInt(); };
  auto * pxHost = new QLineEdit(u8(o.proxyHost)); pxHost->setObjectName("proxyHost");
  auto * pxPort = new QSpinBox; pxPort->setObjectName("proxyPort"); pxPort->setRange(1, 65535);
  pxPort->setValue(o.proxyPort > 0 ? o.proxyPort : defaultProxyPort(o.proxyMethod));
  auto * pxUser = new QLineEdit(u8(o.proxyUser)); pxUser->setObjectName("proxyUser");
  auto * pxPass = new QLineEdit(u8(o.proxyPassword)); pxPass->setObjectName("proxyPassword"); pxPass->setEchoMode(QLineEdit::Password);
  auto * pxTypeLabel = new QLabel(T("Proxy &type:")); pxTypeLabel->setBuddy(pxType);
  pxGrid->addWidget(pxTypeLabel, 0, 0);
  if (pxType->findData(engine::kFtpProxy + 1) < 0) pxGrid->addWidget(pxType, 0, 1); else pxGrid->addWidget(pxType, 0, 1, 1, 3);
  serverGrid(pxGrid, 1, T("Proxy &hostname:"), pxHost, pxPort, pxUser, pxPass);
  auto * pxFind = new QPushButton(T("&Autodetect")); pxFind->setObjectName("proxyAutodetect"); pxFind->setAutoDefault(false);
  pxFind->setToolTip(T("Takes over the HTTP proxy of the system's settings"));
  pxGrid->addWidget(pxFind, 5, 0, Qt::AlignLeft);
  auto * psBox = new QGroupBox(T("Proxy settings")); auto * psGrid = new QGridLayout(psBox); psGrid->setColumnStretch(0, 1);
  const QString patterns = T("Patterns:\n\\n for new line\n\\r for carriage return\n\\t for tab\n\\xXX for any hex ascii code\n\\\\ for backslash\n%host expands to hostname\n"
                           "%port expands to port number\n%user expands to proxy username\n%pass expands to proxy password\n%% for percent sign");
  auto * psTelnetLabel = new QLabel(T("Telnet co&mmand:")); auto * psTelnet = new QLineEdit(u8(o.proxyTelnetCommand)); psTelnet->setObjectName("proxyTelnetCommand");
  auto * psLocalLabel = new QLabel(T("Local proxy co&mmand:")); auto * psLocal = new QLineEdit(u8(o.proxyLocalCommand)); psLocal->setObjectName("proxyLocalCommand");
  psTelnetLabel->setBuddy(psTelnet); psLocalLabel->setBuddy(psLocal);
  psTelnet->setToolTip(patterns); psLocal->setToolTip(patterns + "\n" + T("%proxyhost, %proxyport expand to the proxy's hostname and port\n\nRun by /bin/sh; its standard input and output are the connection."));
  psLocal->setPlaceholderText("nc -X 5 -x %proxyhost:%proxyport %host %port");
  auto * psLocalhost = new QCheckBox(T("Co&nsider proxying local host connections")); psLocalhost->setObjectName("proxyLocalhost"); psLocalhost->setChecked(o.proxyLocalhost);
  auto * psDns = new QComboBox; psDns->setObjectName("proxyDns"); psDns->addItems({ T("Auto"), T("No"), T("Yes") });
  psDns->setCurrentIndex(o.proxyDns == 1 ? 2 : o.proxyDns == 2 ? 1 : 0);
  auto * psDnsLabel = new QLabel(T("Do &DNS name lookup at proxy end:")); psDnsLabel->setBuddy(psDns);
  psGrid->addWidget(psTelnetLabel, 0, 0, 1, 2); psGrid->addWidget(psTelnet, 1, 0, 1, 2);
  psGrid->addWidget(psLocalLabel, 2, 0, 1, 2); psGrid->addWidget(psLocal, 3, 0, 1, 2);
  psGrid->addWidget(psLocalhost, 4, 0, 1, 2); psGrid->addWidget(psDnsLabel, 5, 0); psGrid->addWidget(psDns, 5, 1);
  pxLay->addWidget(psBox); pxLay->addStretch(1);
  auto syncProxy = [=] {
    const int m = method();
    const bool sshWay = isSsh(o.protocol) || tnIsOn();
    const QString cmd = (m == 5) ? psLocal->text() : psTelnet->text();
    const bool named = (m >= 1 && m <= 4) || engine::isFtpProxy(m);
    const int login = engine::isFtpProxy(m) ? m - engine::kFtpProxy : 0;        // (3 and 5 have no login of the proxy)
    const bool ftpUser = login != 0 && login != 3 && login != 5;
    auto uses = [&](const char * p) { return (m == 4 || m == 5) && cmd.contains(p, Qt::CaseInsensitive); };
    pxHost->setEnabled(named || uses("%proxyhost")); pxPort->setEnabled(named || uses("%proxyport"));
    pxUser->setEnabled((m == 1 && !ftp) || m == 2 || m == 3 || ftpUser || uses("%user")); pxPass->setEnabled(m == 2 || m == 3 || ftpUser || uses("%pass"));
    psBox->setVisible(sshWay); psBox->setEnabled(m != 0);
    psLocal->setVisible(m == 5); psLocalLabel->setVisible(m == 5); psTelnet->setVisible(m != 5); psTelnetLabel->setVisible(m != 5);
    psTelnet->setEnabled(m == 4); psTelnetLabel->setEnabled(m == 4);
  };
  QObject::connect(psLocal, &QLineEdit::textChanged, &d, [=] { syncProxy(); }); QObject::connect(psTelnet, &QLineEdit::textChanged, &d, [=] { syncProxy(); });
  QObject::connect(pxType, &QComboBox::currentIndexChanged, &d, [=] {
    // follow the type's usual port unless the user chose their own
    if (pxPort->value() == 1080 || pxPort->value() == 80 || pxPort->value() == 23 || pxPort->value() == 21) pxPort->setValue(defaultProxyPort(method()));
    syncProxy();
  });
  QObject::connect(pxFind, &QPushButton::clicked, &d, [=, &d] {
    QApplication::setOverrideCursor(Qt::WaitCursor);
    const proxylogic::HttpProxy found = systemproxy::detect();
    QApplication::restoreOverrideCursor();
    if (!found.found()) { appInformation(&d, T("Proxy"), T("No HTTP proxy was found in the settings of the system.")); return; }
    // (the login of the proxy that was here is not for another one)
    if (!pxHost->text().trimmed().isEmpty() && (pxHost->text().trimmed().compare(u8(found.host), Qt::CaseInsensitive) != 0 || pxPort->value() != found.port))
    { pxUser->clear(); pxPass->clear(); }
    pxType->setCurrentIndex(pxType->findData(3));
    pxHost->setText(u8(found.host)); pxPort->setValue(found.port);
  });
  syncProxy();
  tabs->addPage(pxTab, TN("Proxy"));

  //--- SSH tunnel ---
  auto * tnTab = new QWidget; auto * tnLay = new QVBoxLayout(tnTab);
  QObject::connect(tnOn, &QCheckBox::toggled, &d, [=](bool on) {
    if (on) addSshProxies();
    syncProxy();
  });
  auto * tnHost = new QLineEdit(u8(o.tunnelHost));
  auto * tnPort = new QSpinBox; tnPort->setRange(1, 65535); tnPort->setValue(o.tunnelPort > 0 ? o.tunnelPort : 22);
  auto * tnUser = new QLineEdit(u8(o.tunnelUser));
  auto * tnPass = new QLineEdit(u8(o.tunnelPassword)); tnPass->setEchoMode(QLineEdit::Password);
  tnPass->setToolTip(T("The password, or the passphrase of the private key"));
  auto * tnKey = new QLineEdit(u8(o.tunnelKeyFile));
  auto * tnKeyRow = keyRow(&d, tnKey, "tunnelAgentKey");
  auto * tnBox = new QGroupBox(T("Host to setup tunnel on")); auto * tnGrid = new QGridLayout(tnBox);
  serverGrid(tnGrid, 0, T("&Hostname:"), tnHost, tnPort, tnUser, tnPass);
  auto * tnAuth = new QGroupBox(T("Tunnel authentication parameters")); auto * tnAuthLay = new QVBoxLayout(tnAuth);
  auto * tnKeyLabel = new QLabel(T("Private &key file:")); tnKeyLabel->setBuddy(tnKey);
  tnAuthLay->addWidget(tnKeyLabel); tnAuthLay->addWidget(tnKeyRow);
  auto * tnHint = new QLabel(T("The session is opened from the tunnel's SSH server: the hostname on the Login "
                             "dialog is resolved and reached from there. FTP data connections cannot be tunnelled."));
  tnHint->setWordWrap(true); tnHint->setStyleSheet("color: gray;");
  auto * tnOptions = new QGroupBox(T("Tunnel options")); auto * tnOptLay = new QHBoxLayout(tnOptions);
  auto * tnLocal = new QSpinBox; tnLocal->setObjectName("tunnelLocalPort"); tnLocal->setRange(0, 65535); tnLocal->setSpecialValueText(T("Autoselect")); tnLocal->setValue(o.tunnelLocalPort);
  tnLocal->setMinimumWidth(tnLocal->fontMetrics().horizontalAdvance(tnLocal->specialValueText()) + 44);       // (macOS: the word is wider than the hint, its first letter was cut off)
  auto * tnLocalLabel = new QLabel(T("&Local tunnel port:")); tnLocalLabel->setBuddy(tnLocal);
  tnOptLay->addWidget(tnLocalLabel); tnOptLay->addWidget(tnLocal); tnOptLay->addStretch(1);
  onSave << [&o, tnLocal] { o.tunnelLocalPort = tnLocal->value(); };
  tnLay->addWidget(tnOn); tnLay->addWidget(tnBox); tnLay->addWidget(tnOptions); tnLay->addWidget(tnAuth); tnLay->addWidget(tnHint); tnLay->addStretch(1);
  auto syncTunnel = [=] {
    bool on = tnOn->isChecked();
    for (QWidget * w : { (QWidget *)tnHost, (QWidget *)tnPort, (QWidget *)tnUser, (QWidget *)tnPass, tnKeyRow, (QWidget *)tnOptions }) w->setEnabled(on);
  };
  QObject::connect(tnOn, &QCheckBox::toggled, &d, [=](bool) { syncTunnel(); });
  syncTunnel();
  tabs->addPage(tnTab, TN("Tunnel"));

  //--- Authentication (SSH) ---
  auto * auTab = new QWidget; auto * auLay = new QVBoxLayout(auTab);
  auto * cbAgent = new QCheckBox(T("Attempt authentication using &agent")); cbAgent->setObjectName("useAgent");
  cbAgent->setChecked(o.useAgent);
  // also for the other protocols when they go through an SSH tunnel: the jump host is an SSH login
  cbAgent->setEnabled(isSsh(o.protocol) || tnOn->isChecked());
  QObject::connect(tnOn, &QCheckBox::toggled, &d, [=](bool on) { cbAgent->setEnabled(isSsh(o.protocol) || on); });
  const QString agSock = u8(engine::agentSocket());
  auto * auState = new QLabel(engine::agentAvailable() ? T("An agent is running: %1", agSock)
    : agSock.isEmpty() ? T("No agent found: the SSH_AUTH_SOCK environment variable is not set. "
                                 "You can enter the agent's socket in Preferences > Security.")
    : T("No agent found at %1. You can enter the agent's socket in Preferences > Security.", agSock));
  auState->setObjectName("agentState"); auState->setWordWrap(true);
  auto * auHint = new QLabel(T("For SFTP and SCP sites, and for the SSH tunnel of any site. The keys held by the agent are "
                             "tried before the private key file and the password. If the agent holds many keys and the server gives up "
                             "(\"Too many authentication failures\"), enter the public key file (.pub) of the key "
                             "to use as the site's private key: only that key is then requested from the agent."));
  auHint->setWordWrap(true); auHint->setStyleSheet("color: gray;");
  // WinSCP: "Authentication parameters"
  auto * auBox = new QGroupBox(T("Authentication parameters")); auto * auBoxLay = new QVBoxLayout(auBox);
  auto * auKey = new QLineEdit(u8(o.keyFile)); auKey->setObjectName("keyFile"); auKey->setPlaceholderText(T("(none)"));
  auto * auKeyRow = keyRow(&d, auKey, "agentKey");
  auto * auKeyLabel = new QLabel(T("Private &key file:")); auKeyLabel->setBuddy(auKey);
  // WinSCP: "Allow agent forwarding", for whoever administers the server can use the agent's keys meanwhile
  auto * cbForward = new QCheckBox(T("Allow agent &forwarding")); cbForward->setObjectName("agentForward"); cbForward->setChecked(o.agentForward);
  cbForward->setToolTip(T("From the server you can log in to other servers with the keys of your agent (custom commands, Open Terminal).\n"
                        "Only for servers you trust: their administrator can use the keys as long as you are connected."));
  auto syncForward = [=] { cbForward->setEnabled(isSsh(o.protocol) && cbAgent->isChecked()); };
  QObject::connect(cbAgent, &QCheckBox::toggled, &d, syncForward); syncForward();
  auBoxLay->addWidget(cbForward);
  auBoxLay->addWidget(auKeyLabel); auBoxLay->addWidget(auKeyRow);
  auto * auView = new QPushButton(T("&Display Public Key")); auView->setObjectName("displayPublicKey"); auView->setAutoDefault(false);
  auto * auTools = new QPushButton(T("&Tools")); auTools->setObjectName("keyTools"); auTools->setAutoDefault(false);
  auto * auMenu = new QMenu(auTools); auTools->setMenu(auMenu);
  auto * auGenerate = auMenu->addAction(T("&Generate New Key Pair\xE2\x80\xA6")); auGenerate->setObjectName("generateKeyPair");
  auto * auInstall = auMenu->addAction(T("&Install Public Key into Server\xE2\x80\xA6")); auInstall->setObjectName("installPublicKey");
  auto * auButtons = new QHBoxLayout; auButtons->addWidget(auView); auButtons->addWidget(auTools); auButtons->addStretch(1); auBoxLay->addLayout(auButtons);
  auto syncKeyTools = [=] {
    auView->setEnabled(isSsh(o.protocol) && !auKey->text().trimmed().isEmpty()); auTools->setEnabled(isSsh(o.protocol));
    auGenerate->setEnabled(keytools::canGenerate()); auInstall->setEnabled(sftp && !o.host.empty()); };
  QObject::connect(auKey, &QLineEdit::textChanged, &d, syncKeyTools); syncKeyTools();
  QObject::connect(auView, &QPushButton::clicked, &d, [&d, auKey] { keytools::displayPublicKey(&d, auKey->text().trimmed()); });
  QObject::connect(auGenerate, &QAction::triggered, &d, [&d, auKey] { const QString f = keytools::generateKeyPair(&d); if (!f.isEmpty()) auKey->setText(f); });
  auKeyRow->setEnabled(isSsh(o.protocol)); auKeyLabel->setEnabled(isSsh(o.protocol));
  auto * opBox = new QGroupBox(T("Authentication options")); auto * opLay = new QVBoxLayout(opBox);
  opLay->addWidget(cbAgent); opLay->addWidget(auState); opBox->setToolTip(auHint->text());
  auHint->setParent(opBox); auHint->hide();
  auto * gsBox = new QGroupBox("GSSAPI"); auto * gsLay = new QVBoxLayout(gsBox);
  auto * cbGss = new QCheckBox(T("Attempt &GSSAPI authentication")); cbGss->setObjectName("gssapiAuth"); cbGss->setChecked(o.gssapiAuth);
  cbGss->setToolTip(T("Logs in with your Kerberos ticket, if you have one (kinit, or the login to your organization) and the server accepts it."));
  auto * cbGssFwd = new QCheckBox(T("Allow GSSAPI c&redential delegation")); cbGssFwd->setObjectName("gssapiDelegate"); cbGssFwd->setChecked(o.gssapiDelegate);
  cbGssFwd->setToolTip(T("The server gets your Kerberos ticket, to log in to other servers in your name.\n"
                       "Only for servers you trust: their administrator can use it until it expires."));
  auto * gsIndent = new QHBoxLayout; gsIndent->addSpacing(18); gsIndent->addWidget(cbGssFwd);
  gsLay->addWidget(cbGss); gsLay->addLayout(gsIndent);
  onSave << [&o, cbGss, cbGssFwd] { o.gssapiAuth = cbGss->isChecked(); o.gssapiDelegate = cbGssFwd->isChecked(); };
  auto syncGss = [=] { cbGss->setEnabled(isSsh(o.protocol) || tnOn->isChecked()); cbGssFwd->setEnabled(cbGss->isEnabled() && cbGss->isChecked()); };
  QObject::connect(tnOn, &QCheckBox::toggled, &d, syncGss); QObject::connect(cbGss, &QCheckBox::toggled, &d, syncGss); syncGss();
  // WinSCP says so when either is clicked
  auto gssMissing = [&d, cbGss] {
    if (cbGss->isChecked() && !engine::gssapiAvailable()) appWarning(&d, "GSSAPI", T("GSSAPI/SSPI with Kerberos is not supported on this system.")); };
  QObject::connect(cbGss, &QCheckBox::clicked, &d, gssMissing); QObject::connect(cbGssFwd, &QCheckBox::clicked, &d, gssMissing);
  // WinSCP's first line of the page: then nothing below it is used
  auto * cbBypass = new QCheckBox(T("&Bypass authentication entirely")); cbBypass->setObjectName("noUserAuth"); cbBypass->setChecked(o.noUserAuth);
  auto * cbKi = new QCheckBox(T("Attempt 'keyboard-&interactive' authentication")); cbKi->setObjectName("authKi"); cbKi->setChecked(o.authKi);
  auto * cbKiPass = new QCheckBox(T("Respond with a pass&word to the first prompt")); cbKiPass->setObjectName("authKiPassword"); cbKiPass->setChecked(o.authKiPassword);
  auto * kiIndent = new QHBoxLayout; kiIndent->addSpacing(18); kiIndent->addWidget(cbKiPass);
  opLay->addWidget(cbKi); opLay->addLayout(kiIndent);
  auto * auCert = new QLineEdit(u8(o.sshCert)); auCert->setObjectName("sshCert"); auCert->setPlaceholderText(T("(none)"));
  auto * auCertRow = fileRow(&d, auCert, T("Select certificate file"), T("Public key files (*.pub);;All files (*)"));
  auto * auCertLabel = new QLabel(T("Certificate to &use with the private key:")); auCertLabel->setBuddy(auCert);
  auBoxLay->insertWidget(auBoxLay->indexOf(auKeyRow) + 1, auCertLabel); auBoxLay->insertWidget(auBoxLay->indexOf(auCertLabel) + 1, auCertRow);
  auto syncAuth = [=] {
    const bool on = isSsh(o.protocol) && !cbBypass->isChecked(), any = isSsh(o.protocol) || tnOn->isChecked();
    cbBypass->setEnabled(any); opBox->setEnabled(!cbBypass->isChecked()); auBox->setEnabled(!cbBypass->isChecked()); gsBox->setEnabled(!cbBypass->isChecked());
    cbKi->setEnabled(any); cbKiPass->setEnabled(any && cbKi->isChecked());
    auCertRow->setEnabled(on && !auKey->text().trimmed().isEmpty()); auCertLabel->setEnabled(auCertRow->isEnabled()); };
  for (QCheckBox * c : { cbBypass, cbKi, tnOn }) QObject::connect(c, &QCheckBox::toggled, &d, syncAuth);
  QObject::connect(auKey, &QLineEdit::textChanged, &d, syncAuth); syncAuth();
  onSave << [&o, cbBypass, cbKi, cbKiPass, auCert] {
    o.noUserAuth = cbBypass->isChecked(); o.authKi = cbKi->isChecked(); o.authKiPassword = cbKiPass->isChecked(); o.sshCert = s8(auCert->text().trimmed()); };
  auLay->addWidget(cbBypass);
  auLay->addWidget(opBox); auLay->addWidget(auBox); auLay->addWidget(gsBox); auLay->addStretch(1);
  tabs->addPage(auTab, TN("Authentication"));

  //--- Directories (WinSCP: Environment > Directories) ---
  auto * drTab = new QWidget; auto * drLay = new QVBoxLayout(drTab);
  auto * drRemote = new QLineEdit(u8(o.remoteDir)); drRemote->setObjectName("remoteDir");
  drRemote->setPlaceholderText(T("(home directory)"));
  auto * drLocal = new QLineEdit(u8(o.localDir)); drLocal->setObjectName("localDir");
  drLocal->setPlaceholderText(T("(unchanged)"));
  auto * drLocalRow = new QWidget; auto * drLocalLay = new QHBoxLayout(drLocalRow);
  drLocalLay->setContentsMargins(0, 0, 0, 0);
  auto * drBrowse = new QToolButton; drBrowse->setText("\xE2\x80\xA6");
  drLocalLay->addWidget(drLocal, 1); drLocalLay->addWidget(drBrowse);
  QObject::connect(drBrowse, &QToolButton::clicked, &d, [&d, drLocal] {
    QString f = QFileDialog::getExistingDirectory(&d, T("Select local directory"),
                                                  drLocal->text().isEmpty() ? QDir::homePath() : drLocal->text());
    if (!f.isEmpty()) drLocal->setText(f);
  });
  auto * drBox = new QGroupBox(T("Directories")); auto * drBoxLay = new QVBoxLayout(drBox);
  auto * drRl = new QLabel(T("&Remote directory:")); drRl->setBuddy(drRemote); auto * drLl = new QLabel(T("&Local directory:")); drLl->setBuddy(drLocal);
  auto * drRemember = new QCheckBox(T("Re&member last used directory")); drRemember->setObjectName("rememberDir"); drRemember->setChecked(o.rememberDir);
  auto * drSync = new QCheckBox(T("&Synchronize browsing")); drSync->setObjectName("syncBrowsing"); drSync->setChecked(o.syncBrowsing);
  drBoxLay->addWidget(drSync);
  drBoxLay->addWidget(drRl); drBoxLay->addWidget(drRemote); drBoxLay->addWidget(drLl); drBoxLay->addWidget(drLocalRow);
  drBoxLay->addWidget(drRemember);
  auto * roBox = new QGroupBox(T("Directory reading options")); auto * roLay = new QVBoxLayout(roBox);
  auto option = [&](const QString & text, const char * name, bool & v, int indent = 0) {
    auto * c = new QCheckBox(text); c->setObjectName(name); c->setChecked(v);
    auto * r = new QHBoxLayout; r->addSpacing(indent); r->addWidget(c); roLay->addLayout(r);
    onSave << [c, &v] { v = c->isChecked(); };
    return c; };
  auto * roCache = option(T("Cache &visited remote directories"), "cacheDirs", o.cacheDirs);
  auto * roChanges = option(T("Cache &directory changes"), "cacheDirChanges", o.cacheDirChanges);
  auto * roPermanent = option(T("&Permanent cache"), "cachePermanent", o.cachePermanent, 18);
  auto * roResolve = option(T("Resolve symbolic li&nks"), "resolveLinks", o.resolveLinks);
  auto * roFollow = option(T("&Follow symbolic links to directories"), "followLinks", o.followLinks);
  roCache->setToolTip(T("A directory visited before is shown as it was read then. Refresh reads it again."));
  roFollow->setToolTip(T("Transfers of a directory go into the links to directories it contains. Deleting never does."));
  roResolve->setEnabled(sftp || scp); roFollow->setEnabled(sftp || scp || ftp);
  auto syncCache = [=] {
    roChanges->setEnabled(!scp || roCache->isChecked());
    roPermanent->setEnabled(roChanges->isEnabled() && roChanges->isChecked()); };
  QObject::connect(roCache, &QCheckBox::toggled, &d, syncCache); QObject::connect(roChanges, &QCheckBox::toggled, &d, syncCache); syncCache();
  auto * drHint = new QLabel(T("The directories the panels open when the session connects."));
  drHint->setWordWrap(true); drHint->setStyleSheet("color: gray;");
  drLay->addWidget(drBox); drLay->addWidget(drHint); drLay->addWidget(roBox); drLay->addStretch(1);
  tabs->addPage(drTab, TN("Directories"));

  //--- Note (with the color, which WinSCP has beside the buttons of this dialog) ---
  auto * ntTab = new QWidget; auto * ntLay = new QVBoxLayout(ntTab);
  auto * ntEdit = new QPlainTextEdit(u8(o.note)); ntEdit->setObjectName("note");
  int color = o.color;
  auto * coBtn = new QPushButton(T("C&olor")); coBtn->setObjectName("siteColor");
  auto * coMenu = new QMenu(coBtn); coBtn->setMenu(coMenu);
  coBtn->setIcon(sessionColorIcon(color));
  QObject::connect(coMenu, &QMenu::aboutToShow, &d, [&] { fillColorMenu(coMenu, &d, color, [&](int c) { color = c; coBtn->setIcon(sessionColorIcon(c)); }); });
  auto * ntBox = new QGroupBox(T("Note")); auto * ntBoxLay = new QVBoxLayout(ntBox); ntBoxLay->addWidget(ntEdit);
  ntLay->addWidget(ntBox, 1);
  tabs->addPage(ntTab, TN("Note"));
  if (uiScripted() && !qEnvironmentVariableIsEmpty("WINSCP_ADVANCED_NOTE")) ntEdit->setPlainText(qEnvironmentVariable("WINSCP_ADVANCED_NOTE"));
  if (uiScripted() && !qEnvironmentVariableIsEmpty("WINSCP_ADVANCED_COLOR")) color = qEnvironmentVariable("WINSCP_ADVANCED_COLOR").toInt(nullptr, 16);

  tabs->addPage(envTab, TN("Environment"));
  //--- SSH: also the tunnel's connection, of any protocol ---
  Page sh(&onSave);
  sh.group(T("Protocol options")).check(T("&Enable compression"), "compression", o.compression);
  auto shE = sh.group(T("Encryption options"));
  algorithmList(shE, T("Encryption cipher selection &policy:"), "cipherList", kCiphers, o.cipherList);
  shE.check(T("Enable legacy use of single-&DES"), "sshLegacyDes", o.sshLegacyDes);
  sh.lay->addStretch(1);
  tabs->addPage(sh.w, "SSH");

  //--- Recycle bin ---
  Page rb(&onSave);
  auto rbG = rb.group(T("Recycle bin"));
  auto * rbDel = rbG.check(T("&Preserve deleted remote files to recycle bin"), "recycleDeleted", o.recycleDeleted);
  auto * rbOver = rbG.check(T("Preserve &overwritten remote files to recycle bin (SFTP only)"), "recycleOverwritten", o.recycleOverwritten);
  if (o.recyclePath.empty()) o.recyclePath = engine::kDefaultRecyclePath;
  auto * rbPath = rbG.edit(T("&Remote recycle bin:"), "recyclePath", o.recyclePath);
  auto * rbHint = new QLabel(T("The directory must exist on the server, on the same file system for SFTP and FTP. A file that cannot be moved there is not deleted."));
  rbHint->setWordWrap(true); rbHint->setStyleSheet("color: gray;"); rb.lay->addWidget(rbHint); rb.lay->addStretch(1);
  rbOver->setEnabled(sftp);
  auto syncBin = [=] { enable(rbPath, rbDel->isChecked() || (rbOver->isEnabled() && rbOver->isChecked())); };
  QObject::connect(rbDel, &QCheckBox::toggled, &d, syncBin); QObject::connect(rbOver, &QCheckBox::toggled, &d, syncBin); syncBin();
  tabs->addPage(rb.w, TN("Recycle bin"));

  //--- FTP ---
  Page fp(&onSave);
  auto fpG = fp.group(T("Protocol options"));
  fpG.edit(T("&Account:"), "ftpAccount", o.ftpAccount, false)->setMinimumWidth(230);
  auto * fpPost = new QPlainTextEdit(u8(o.ftpPostLogin)); fpPost->setMaximumHeight(90); fpPost->setLineWrapMode(QPlainTextEdit::NoWrap);
  fpG.field(T("Post login &commands:"), "ftpPostLogin", fpPost, true);
  onSave << [&o, fpPost] { o.ftpPostLogin = s8(fpPost->toPlainText().trimmed()); };
  auto * fpList = fpG.autoSwitch(T("&Support for listing of hidden files:"), "ftpListAll", o.ftpListAll);
  auto * fpMlsd = fpG.autoSwitch(T("Use &MLSD command for directory listing"), "ftpMlsd", o.ftpMlsd);
  auto * fpPasv = fpG.autoSwitch(T("&Force IP address for passive mode connections:"), "ftpForcePasvIp", o.ftpForcePasvIp);
  fpG.autoSwitch(T("Use &HOST command to select host on the server"), "ftpHost", o.ftpHost);
  auto syncFtp = [=] {
    enable(fpList, fpMlsd->currentIndex() == 2);
    enable(fpPasv, cbPassive->isChecked() && !ipBtn[2]->isChecked()); };
  QObject::connect(fpMlsd, &QComboBox::currentIndexChanged, &d, syncFtp); QObject::connect(cbPassive, &QCheckBox::toggled, &d, syncFtp);
  QObject::connect(ipBtn[2], &QRadioButton::toggled, &d, syncFtp); syncFtp();
  fp.lay->addStretch(1);
  tabs->addPage(fp.w, "FTP");

  //--- SFTP ---
  auto textCombo = [](const QStringList & items, const std::string & v) {       // the first item stands for "nothing entered"
    auto * c = new QComboBox; c->setEditable(true); c->addItems(items); c->setCurrentText(v.empty() ? items[0] : u8(v)); c->setMinimumWidth(230); return c; };
  auto textOf = [](QComboBox * c) { const QString t = c->currentText().trimmed(); return t == c->itemText(0) ? std::string() : s8(t); };
  Page sp(&onSave);
  auto spG = sp.group(T("Protocol options"));
  auto * spServer = spG.field(T("SFTP ser&ver:"), "sftpServer", textCombo({ T("Default"), "/bin/sftp-server", "sudo su -c /bin/sftp-server" }, o.sftpServer));
  onSave << [&o, spServer, textOf] { o.sftpServer = textOf(spServer); };
  auto * spFallback = spG.check(T("Allow SCP &fallback"), "scpFallback", o.scpFallback);
  auto * spVersion = spG.field(T("&Preferred SFTP protocol version:"), "sftpMaxVersion", new QComboBox);
  spVersion->addItems({ T("Auto"), "0", "1", "2", "3", "4", "5", "6" }); spVersion->setCurrentIndex(qBound(0, o.sftpMaxVersion + 1, 7));
  onSave << [&o, spVersion] { o.sftpMaxVersion = spVersion->currentIndex() - 1; };
  spG.autoSwitch(T("Ca&nonicalize paths on the server"), "sftpRealPath", o.sftpRealPath);
  spG.check(T("&Use POSIX rename"), "posixRename", o.posixRename);
  auto spB = sp.group(T("Detection of known bugs in SFTP servers"));
  spB.autoSwitch(T("&Reverses order of link command arguments:"), "sftpBugSymlink", o.sftpBugSymlink);
  spB.autoSwitch(T("&Misinterprets file timestamps prior to 1970:"), "sftpBugSignedTs", o.sftpBugSignedTs);
  sp.lay->addStretch(1);
  auto syncServer = [=] { spFallback->setEnabled(textOf(spServer).empty()); };
  QObject::connect(spServer, &QComboBox::currentTextChanged, &d, syncServer); syncServer();
  tabs->addPage(sp.w, "SFTP");

  //--- SCP/Shell: with SFTP only the shell, for the session that runs custom commands ---
  Page sc(&onSave);
  auto scG = sc.group(T("Shell"));
  auto * scShell = scG.field(T("S&hell:"), "shell", textCombo({ T("Default"), "/bin/bash", "/bin/ksh", "/bin/sh", "sudo su -" }, o.shell));
  auto * scVar = scG.field(T("&Return code variable:"), "returnVar", textCombo({ T("Autodetect"), "?", "status" }, o.returnVar));
  onSave << [&o, scShell, scVar, textOf] { o.shell = textOf(scShell); o.returnVar = textOf(scVar); };
  auto scL = sc.group(T("Directory listing"));
  auto * scList = scL.field(T("Listing &command:"), "listingCommand", new QComboBox); scList->setMinimumWidth(230);
  scList->setEditable(true); scList->addItems({ "ls -la", "ls -gla" }); scList->setCurrentText(u8(o.listingCommand));
  onSave << [&o, scList] { const std::string t = s8(scList->currentText().trimmed()); o.listingCommand = t.empty() ? "ls -la" : t; };
  scL.check(T("Ignore LS &warnings"), "ignoreLsWarnings", o.ignoreLsWarnings);
  scL.check(T("Try to get &full timestamp"), "lsFullTime", o.lsFullTime);
  auto scO = sc.group(T("Other options"));
  auto * scGroups = new QCheckBox(T("Lookup &user groups")); scGroups->setObjectName("lookupGroups"); scGroups->setTristate(true);      // partly = automatic
  scGroups->setCheckState(o.lookupGroups == 1 ? Qt::Checked : o.lookupGroups == 2 ? Qt::Unchecked : Qt::PartiallyChecked);
  scO.grid->addWidget(scGroups, 0, 0, 1, 2);
  onSave << [&o, scGroups] { o.lookupGroups = scGroups->checkState() == Qt::Checked ? 1 : scGroups->checkState() == Qt::Unchecked ? 2 : 0; };
  scO.check(T("Clear a&liases"), "clearAliases", o.clearAliases);
  scO.check(T("Clear &national variables"), "clearNationalVars", o.clearNationalVars);
  scO.check(T("Use scp&2 with scp1 compatibility"), "scp1", o.scp1)->setToolTip(T("Calls scp with -1. Current OpenSSH servers refuse it."));
  sc.lay->addStretch(1);
  scL.box->setVisible(scp); scO.box->setVisible(scp);
  const QString shellPage = scp ? "SCP/Shell" : T("Shell");
  tabs->addPage(sc.w, shellPage);

  //--- SSH > Key exchange ---
  Page kx(&onSave);
  auto kxG = kx.group(T("Key exchange algorithm options"));
  algorithmList(kxG, T("Algorithm selection &policy:"), "kexList", kKex, o.kexList);
  kxG.check(T("Attempt &GSSAPI key exchange"), "gssapiKex", o.gssapiKex)
    ->setToolTip(T("The server proves who it is with Kerberos. An unknown host key is then not asked about; one that has changed is."));
  auto kxR = kx.group(T("Options controlling key re-exchange"));
  auto * kxMinutes = new QSpinBox; kxMinutes->setRange(0, 1440); kxMinutes->setValue(o.rekeyMinutes);
  kxR.field(T("Max &minutes before rekey (0 for no limit):"), "rekeyMinutes", kxMinutes);
  onSave << [&o, kxMinutes] { o.rekeyMinutes = kxMinutes->value(); };
  auto * kxData = kxR.edit(T("Ma&x data before rekey (0 for no limit):"), "rekeyData", o.rekeyData, false);
  kx.lay->addStretch(1);
  tabs->addPage(kx.w, TN("Key exchange"));

  //--- S3 ---
  Page s3(&onSave);
  auto s3G = s3.group(T("Protocol options"));
  auto * s3Region = s3G.field(T("&Default region:"), "s3Region", new QComboBox); s3Region->setEditable(true); s3Region->setMinimumWidth(230);
  s3Region->addItems({ "af-south-1", "ap-east-1", "ap-east-2", "ap-northeast-1", "ap-northeast-2", "ap-northeast-3", "ap-south-1", "ap-south-2", "ap-southeast-1",
    "ap-southeast-2", "ap-southeast-3", "ap-southeast-4", "ap-southeast-5", "ap-southeast-6", "ap-southeast-7", "ca-central-1", "ca-west-1", "cn-north-1",
    "cn-northwest-1", "eu-central-1", "eu-central-2", "eu-north-1", "eu-south-1", "eu-south-2", "eu-west-1", "eu-west-2", "eu-west-3", "il-central-1",
    "me-central-1", "me-south-1", "mx-central-1", "sa-east-1", "us-east-1", "us-east-2", "us-gov-east-1", "us-gov-west-1", "us-west-1", "us-west-2" });
  s3Region->setCurrentText(u8(o.s3Region)); s3Region->lineEdit()->setPlaceholderText("us-east-1");
  onSave << [&o, s3Region] { o.s3Region = s8(s3Region->currentText().trimmed()); };
  auto * s3Style = s3G.field(T("&URL style:"), "s3UrlStyle", new QComboBox); s3Style->addItems({ T("Virtual Host"), T("Path") }); s3Style->setCurrentIndex(o.s3VirtualHost ? 0 : 1);
  onSave << [&o, s3Style] { o.s3VirtualHost = (s3Style->currentIndex() == 0); };
  s3G.check(T("Requester &pays"), "s3RequesterPays", o.s3RequesterPays);
  auto s3A = s3.group(T("Authentication"));
  auto * s3Token = new QPlainTextEdit(u8(o.s3Token)); s3Token->setMaximumHeight(90);
  s3A.field(T("&Session token:"), "s3Token", s3Token, true);
  enable(s3Token, !o.s3Env);
  auto * s3Role = s3A.field(T("&Role ARN:"), "s3RoleArn", new QLineEdit(u8(o.s3Env && o.s3RoleArn.empty() ? engine::s3EnvRoleArn(o.s3Profile) : o.s3RoleArn)), true);
  enable(s3Role, !o.s3Env && engine::isAmazonS3(o.host));
  s3Role->setToolTip(T("The session continues with the temporary credentials of this role (AWS Security Token Service). For Amazon S3 only."));
  onSave << [&o, s3Role] { if (s3Role->isEnabledTo(s3Role->window())) o.s3RoleArn = s8(s3Role->text().trimmed()); };
  // (without a stray new line, that comes with copying)
  onSave << [&o, s3Token] { o.s3Token = o.s3Env ? std::string() : s8(s3Token->toPlainText().remove(QRegularExpression("\\s"))); };
  s3.lay->addStretch(1);
  tabs->addPage(s3.w, "S3");

  //--- Encryption (of files, SFTP) ---
  Page ec(&onSave);
  auto * ecOn = new QCheckBox(T("&Encrypt files")); ecOn->setObjectName("encryptFiles"); ecOn->setChecked(o.encryptFiles);
  ec.lay->addWidget(ecOn);
  auto ecG = ec.group(T("Encryption options"));
  auto * ecKey = ecG.field(T("Encryption &key:"), "encryptKey", new QLineEdit(u8(o.encryptKey)), true); ecKey->setEchoMode(QLineEdit::Password);
  auto * ecShow = new QCheckBox(T("&Show key")); ecShow->setObjectName("showEncryptKey"); ecG.grid->addWidget(ecShow, ecG.row(), 0, 1, 2);
  auto * ecNew = new QPushButton(T("&Generate Key")); ecNew->setObjectName("generateKey"); ecNew->setAutoDefault(false);
  ecG.grid->addWidget(ecNew, ecG.row(), 0, Qt::AlignLeft);
  auto * ecHint = new QLabel(T("Files and their names are encrypted before they leave this computer (AES-256). Files that are on the server already stay as they are, "
                             "also when they are overwritten.\n\nThe files cannot be read without the key: keep a copy of it in a safe place. Nobody can recover it."));
  ecHint->setWordWrap(true); ecHint->setStyleSheet("color: gray;"); ec.lay->addWidget(ecHint); ec.lay->addStretch(1);
  auto syncEncrypt = [=] { ecG.box->setEnabled(ecOn->isChecked()); };
  QObject::connect(ecOn, &QCheckBox::toggled, &d, syncEncrypt); syncEncrypt();
  QObject::connect(ecShow, &QCheckBox::toggled, &d, [=](bool on) { ecKey->setEchoMode(on ? QLineEdit::Normal : QLineEdit::Password); });
  QObject::connect(ecNew, &QPushButton::clicked, &d, [=, &d] {
    const QString key = u8(engine::generateEncryptKey());
    ecKey->setText(key);
    QueryView q; q.title = T("Information"); q.icon = QMessageBox::Information; q.mainInstruction = T("Encryption key was generated.");
    q.message = T("You should safely backup the generated encryption key. If you lose it, you won't be able to read your encrypted files.");
    q.buttons = QStringList{ T("OK"), T("Copy Key") }; q.defaultIndex = 0;
    if (askQuery(&d, q) == 1) QApplication::clipboard()->setText(key);
  });
  auto keyOf = [=] { return s8(ecKey->text().remove(QRegularExpression("\\s")).toUpper()); };
  onSave << [&o, ecOn, keyOf] { o.encryptFiles = ecOn->isChecked(); o.encryptKey = o.encryptFiles ? keyOf() : std::string(); };
  tabs->addPage(ec.w, TN("Encryption"));

  //--- SSH > Bugs ---
  Page bg(&onSave);
  auto bgG = bg.group(T("Detection of known bugs in SSH servers"));
  bgG.autoSwitch(T("Miscomputes SSH H&MAC keys:"), "bugHmac", o.bugHmac);
  bgG.autoSwitch(T("Miscomputes SSH &encryption keys:"), "bugDeriveKey", o.bugDeriveKey);
  bgG.autoSwitch(T("Requires &padding on SSH RSA signatures:"), "bugRsaPad", o.bugRsaPad);
  bgG.autoSwitch(T("Misuses the sessio&n ID in SSH PK auth:"), "bugPkSessId", o.bugPkSessId);
  auto * bgRekey = bgG.autoSwitch(T("Handles SSH &key re-exchange badly:"), "bugRekey", o.bugRekey);
  bgG.autoSwitch(T("Ignores SSH ma&ximum packet size:"), "bugMaxPkt", o.bugMaxPkt);
  bgG.autoSwitch(T("Chokes on SSH i&gnore messages:"), "bugIgnore", o.bugIgnore);
  bgG.autoSwitch(T("Chokes on WinSCP's SSH '&winadj' requests"), "bugWinAdj", o.bugWinAdj);
  bg.lay->addStretch(1);
  // (with "On" the keys are never exchanged again)
  auto syncRekey = [box = kxR.box, bgRekey] { box->setEnabled(bgRekey->currentIndex() != 1); };
  QObject::connect(bgRekey, &QComboBox::currentIndexChanged, &d, syncRekey); syncRekey();
  bgG.box->setEnabled(isSsh(o.protocol));       // (as in WinSCP: they do not count for the connection to the tunnel)
  tabs->addPage(bg.w, TN("Bugs"));

  //--- Connection > TLS/SSL ---
  const bool dav = o.protocol == engine::Protocol::WebDav, tlsUsed = o.tls && !isSsh(o.protocol), certUsed = tlsUsed && (ftp || dav);
  Page tl(&onSave);
  auto tlG = tl.group(T("TLS options"));
  const QStringList versions = { "TLS 1.0", "TLS 1.1", "TLS 1.2", "TLS 1.3" };
  auto * tlMin = tlG.combo(T("Mi&nimum TLS version:"), "tlsMin", versions, o.tlsMin), * tlMax = tlG.combo(T("Ma&ximum TLS version:"), "tlsMax", versions, o.tlsMax);
  QObject::connect(tlMin, &QComboBox::currentIndexChanged, &d, [=](int i) { if (tlMax->currentIndex() < i) tlMax->setCurrentIndex(i); });
  QObject::connect(tlMax, &QComboBox::currentIndexChanged, &d, [=](int i) { if (tlMin->currentIndex() > i) tlMin->setCurrentIndex(i); });
  tlG.check(T("&Reuse TLS session ID for data connections"), "tlsReuse", o.tlsReuse)->setEnabled(ftp);
  tlG.box->setEnabled(tlsUsed);
  auto tlA = tl.group(T("Authentication parameters"));
  auto * tlCert = new QLineEdit(u8(o.tlsCert)); tlCert->setObjectName("tlsCert"); tlCert->setPlaceholderText(T("(none)"));
  auto certificateOk = [&d](const QString & f) {       // (WinSCP: Ignore or Abort)
    std::string error;
    return engine::checkClientCertificate(s8(f), nullptr, &error)
      || appMessage(&d, T("TLS/SSL"), u8(error), QMessageBox::Ignore | QMessageBox::Abort, QMessageBox::Abort) == QMessageBox::Ignore; };
  auto * tlCertRow = fileRow(&d, tlCert, T("Select client certificate file"), T("Certificates and private key files (*.pfx *.p12 *.key *.pem);;All files (*)"), certificateOk);
  auto * tlCertLabel = new QLabel(T("&Client certificate file:")); tlCertLabel->setBuddy(tlCert);
  tlA.grid->addWidget(tlCertLabel, 0, 0, 1, 2); tlA.grid->addWidget(tlCertRow, 1, 0, 1, 2);
  auto * tlPass = new QLineEdit(u8(o.certPass)); tlPass->setEchoMode(QLineEdit::Password); tlPass->setPlaceholderText(T("(you are asked for it)")); tlPass->setMinimumWidth(230);
  tlA.field(T("Pass&phrase of its private key:"), "certPass", tlPass);
  auto syncCert = [=] { enable(tlPass, !tlCert->text().trimmed().isEmpty()); };
  QObject::connect(tlCert, &QLineEdit::textChanged, &d, syncCert); syncCert();
  // (of another file: not the one that was entered)
  QObject::connect(tlCert, &QLineEdit::textChanged, tlPass, [=] { if (!tlPass->isModified()) tlPass->clear(); });
  onSave << [&o, tlCert, tlPass] { o.tlsCert = s8(tlCert->text().trimmed()); o.certPass = o.tlsCert.empty() ? std::string() : s8(tlPass->text()); };
  tlA.box->setVisible(certUsed); tl.lay->addStretch(1);
  if (!tlsUsed)
  {
    auto * hint = new QLabel(T("Choose an encrypted connection on the Login dialog to use these."));
    hint->setWordWrap(true); hint->setStyleSheet("color: gray;"); tl.lay->insertWidget(0, hint);
  }
  tabs->addPage(tl.w, "TLS/SSL");

  //--- Environment > WebDAV ---
  Page wd(&onSave);
  auto wdG = wd.group(T("Protocol options"));
  wdG.check(T("&Tolerate non-encoded special characters in filenames"), "davLiberalEscaping", o.davLiberalEscaping);
  wdG.check(T("&Allow redirects to other hosts"), "davRedirects", o.davRedirects)->setToolTip(T("The other host gets your user name and password."));
  wd.lay->addStretch(1);
  tabs->addPage(wd.w, "WebDAV");

  auto syncTime = [=] {
    const bool ftpTimes = ftp && fpMlsd->currentIndex() == 2;
    tzAuto->setEnabled(ftpTimes);
    tzRow->setEnabled(scp || (ftpTimes && !tzAuto->isChecked())); tzLabel->setEnabled(tzRow->isEnabled() || tzAuto->isEnabled());
  };
  QObject::connect(tzAuto, &QCheckBox::toggled, &d, syncTime); QObject::connect(fpMlsd, &QComboBox::currentIndexChanged, &d, syncTime); syncTime();

  // in WinSCP's order; pages of another protocol are not there
  QStringList order = { "Environment", "Environment/Directories", "Environment/Recycle bin" };
  if (sftp) order << "Environment/Encryption" << "Environment/SFTP";
  if (sftp || scp) order << "Environment/" + shellPage;
  if (ftp) order << "Environment/FTP";
  if (dav) order << "Environment/WebDAV";
  if (o.protocol == engine::Protocol::S3) order << "Environment/S3";
  // (rclone has the connection in its own configuration)
  const bool cloud = o.protocol == engine::Protocol::Rclone;
  if (!cloud) order << "Connection" << "Connection/Proxy" << "Connection/Tunnel";
  if (!isSsh(o.protocol) && !cloud) order << "Connection/TLS/SSL";
  if (!cloud) order << "SSH" << "SSH/Key exchange" << "SSH/Authentication" << "SSH/Bugs";
  order << "Note";
  tabs->arrange(order);

  // open on the page that has something set
  tabs->setCurrentIndex(o.tunnel ? 2 : (o.proxyMethod != 0 ? 1 : 6));    // else Environment, the first in the tree
  {
    bool okIdx = false; int forced = qEnvironmentVariable("WINSCP_ADVANCED_TAB").toInt(&okIdx);   // dev: render a given page
    if (okIdx) tabs->setCurrentIndex(qBound(0, forced, tabs->count() - 1));
    if (auto * w = qEnvironmentVariableIsEmpty("WINSCP_ADVANCED_PAGE") ? nullptr : d.findChild<QWidget *>(qEnvironmentVariable("WINSCP_ADVANCED_PAGE"))) tabs->showPageOf(w);   // ...the one with this field
  }

  auto * bb = new QDialogButtonBox(QDialogButtonBox::Ok | QDialogButtonBox::Cancel);
  bb->button(QDialogButtonBox::Ok)->setObjectName("dialogOk");
  auto * bottom = new QHBoxLayout; bottom->addWidget(coBtn); bottom->addWidget(bb, 1);
  outer->addLayout(bottom);
  QObject::connect(bb, &QDialogButtonBox::rejected, &d, &QDialog::reject);
  QObject::connect(bb, &QDialogButtonBox::accepted, &d, [&] {
    if (engine::isFtpProxy(method()) && o.protocol != engine::Protocol::Ftp)
    { tabs->setCurrentIndex(1); appMessage(&d, T("Proxy"), T("FTP proxies are supported for FTP only.")); return; }
    if (engine::isFtpProxy(method()) && tnOn->isChecked())
    { tabs->setCurrentIndex(1); appMessage(&d, T("Proxy"), T("An FTP proxy cannot be reached through an SSH tunnel.")); return; }
    if ((method() == 4 || method() == 5) && !isSsh(o.protocol) && !tnOn->isChecked())
    { tabs->setCurrentIndex(1); appMessage(&d, T("Proxy"), T("Telnet and local proxies are supported for SFTP and SCP only.")); return; }
    if (method() == 5 && psLocal->text().trimmed().isEmpty())
    { tabs->setCurrentIndex(1); appMessage(&d, T("Proxy"), T("Please enter the local proxy command.")); return; }
    if (method() != 0 && pxHost->isEnabled() && pxHost->text().trimmed().isEmpty())
    { tabs->setCurrentIndex(1); appMessage(&d, T("Proxy"), T("Please enter the proxy host name.")); return; }
    if (tnOn->isChecked() && tnHost->text().trimmed().isEmpty())
    { tabs->setCurrentIndex(2); appMessage(&d, T("Tunnel"), T("Please enter the host name of the SSH server to tunnel through.")); return; }
    if (rbPath->isEnabled() && !rbPath->text().trimmed().startsWith('/'))
    { tabs->setCurrentIndex(8); appMessage(&d, T("Recycle bin"), T("Please enter the full path of the remote recycle bin.")); return; }
    if (!QRegularExpression("^[0-9]{1,9}[KMG]?$", QRegularExpression::CaseInsensitiveOption).match(kxData->text().trimmed()).hasMatch())
    { tabs->setCurrentIndex(12); appMessage(&d, T("Key exchange"), T("Please enter the data before rekey as a number, with K, M or G (0 for no limit).")); return; }
    if (sftp)
    {
      const std::string key = keyOf(); const QString had = u8(original.encryptKey);
      std::string error;
      // (a key that could not be read is not there: the rest of the site can be edited all the same)
      const bool unread = ecOn->isChecked() && original.encryptFiles && had.isEmpty() && key.empty();
      if (ecOn->isChecked() && !unread && !engine::validateEncryptKey(key, &error))
      { tabs->setCurrentIndex(14); ecKey->setFocus(); appMessage(&d, T("Encryption"), u8(error)); return; }
      if (original.encryptFiles && !unread && (!ecOn->isChecked() || had.compare(u8(key), Qt::CaseInsensitive) != 0)
          && appMessage(&d, T("Encryption"), ecOn->isChecked()
               ? T("The encryption key of this site will be replaced.\n\nWithout the former key you will not be able to read the files that are encrypted with it. Do you want to continue?")
               : T("The encryption key of this site will be removed.\n\nWithout the former key you will not be able to read the files that are encrypted with it. Do you want to continue?"),
                        QMessageBox::Ok | QMessageBox::Cancel, QMessageBox::Cancel) != QMessageBox::Ok) { tabs->setCurrentIndex(14); return; }
    }
    d.accept();
  });

  auto collect = [&] {       // what the pages say now -> o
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
    o.proxyMethod = method();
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
  };
  QObject::connect(auInstall, &QAction::triggered, &d, [&] {
    collect();
    QString key = auKey->text().trimmed();
    if (keytools::installPublicKey(&d, &o, key)) auKey->setText(key);
  });
  if (execDialog(d, "advanced") != QDialog::Accepted) return false;
  collect();
  original = o;
  return true;
}
