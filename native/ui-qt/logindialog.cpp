//---------------------------------------------------------------------------
// logindialog.cpp — see logindialog.h.
//
// Login dialog, faithful to WinSCP: a sites tree on the left, a "Session" form on the right (File
// protocol, Encryption, Host name + Port, User name, Password, Private key) and an "Advanced..."
// dialog for what WinSCP keeps under Advanced Site Settings: Connection (FTP passive mode),
// Proxy and SSH Tunnel.
//---------------------------------------------------------------------------
#include "logindialog.h"
#include "keytools.h"
#include "cloudstorage.h"
#include "siteadvanced.h"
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
#include <QCloseEvent>
#include <QKeyEvent>
#include <QTabWidget>
#include <QToolButton>
#include <QUrl>
#include <QTreeWidget>
#include <QVBoxLayout>

namespace {

// Protocol <-> combo index (the index is also what saved sites store as "protocol").
const engine::Protocol kProtocols[] = { engine::Protocol::Sftp, engine::Protocol::Scp, engine::Protocol::Ftp,
                                        engine::Protocol::WebDav, engine::Protocol::S3, engine::Protocol::Rclone };
int protocolIndex(engine::Protocol p)
{
  for (int i = 0; i < 6; ++i) if (kProtocols[i] == p) return i;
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

// While a site is edited, Escape gives up only the edit, and closing the window asks (WinSCP: EditCancelButton->Cancel, FormCloseQuery).
class LoginWindow : public QDialog
{
public:
  using QDialog::QDialog;
  std::function<bool()> onEscape, mayClose;
protected:
  void keyPressEvent(QKeyEvent * ev) override { if (ev->matches(QKeySequence::Cancel) && onEscape && onEscape()) ev->accept(); else QDialog::keyPressEvent(ev); }
  void closeEvent(QCloseEvent * ev) override { if (mayClose && !mayClose()) ev->ignore(); else QDialog::closeEvent(ev); }
};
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
    { TN("Red"), 0xFFB3B3 }, { TN("Orange"), 0xFFD6A5 }, { TN("Yellow"), 0xFFF3A6 }, { TN("Green"), 0xC2EBB5 },
    { TN("Turquoise"), 0xAEE9E2 }, { TN("Blue"), 0xB5D6FF }, { TN("Purple"), 0xD9C6FA }, { TN("Gray"), 0xD5D8DC } };
  m->clear();
  auto add = [&](const QString & text, const QIcon & icon, int rgb) {
    auto * a = m->addAction(icon, text, [choose, rgb] { choose(rgb); });
    a->setCheckable(true); a->setChecked(rgb == current);
  };
  add(T("&Default"), QIcon(), 0);
  m->addSeparator();
  for (const auto & c : kColors) add(T(c.name), sessionColorIcon(c.rgb), c.rgb);
  m->addSeparator();
  m->addAction(T("&More Colors\xE2\x80\xA6"), [parent, current, choose] {
    const QColor c = QColorDialog::getColor(current != 0 ? QColor(QRgb(current)) : QColor(Qt::white), parent, T("Session color"));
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
    case engine::Protocol::Rclone: return "rclone";
    default:                       return "SFTP";
  }
}

QString routeSummary(const engine::ConnectOptions & o)
{
  QStringList parts;
  if (o.tunnel && !o.tunnelHost.empty())
    parts << T("SSH tunnel via %1", (o.tunnelUser.empty() ? QString() : u8(o.tunnelUser) + "@") + u8(o.tunnelHost));
  if (o.proxyMethod == 5) parts << T("local proxy command");
  else if (o.proxyMethod != 0 && !o.proxyHost.empty())
  {
    static const char * names[] = { "", "SOCKS4", "SOCKS5", "HTTP", TN("Telnet") };
    parts << T("%1 proxy %2:%3", engine::isFtpProxy(o.proxyMethod) ? "FTP" : names[qBound(0, o.proxyMethod, 4)], u8(o.proxyHost), o.proxyPort);
  }
  if (o.protocol == engine::Protocol::Ftp && !o.ftpPassive) parts << T("active mode");
  if (o.utf8Names == 1) parts << T("UTF-8 names");
  else if (o.utf8Names == 2) parts << T("non-UTF-8 names");
  if (o.serverCrLf && (o.protocol == engine::Protocol::Sftp || o.protocol == engine::Protocol::Scp)) parts << T("CR/LF server");
  if (o.encryptFiles && o.protocol == engine::Protocol::Sftp) parts << T("encrypts files");
  if (!o.useAgent && (o.protocol == engine::Protocol::Sftp || o.protocol == engine::Protocol::Scp)) parts << T("no SSH agent");
  return parts.join(" \xC2\xB7 ");
}

//--- the dialog ---------------------------------------------------------------
static std::function<void()> gCloseBlank;
void closeBlankLogin() { if (gCloseBlank) gCloseBlank(); }

LoginParams showLoginDialog(QWidget * parent, const engine::ConnectOptions * preset)
{
  LoginParams p;
  engine::ConnectOptions adv;   // advanced settings of the site being edited (proxy / tunnel / FTP mode)
  if (preset != nullptr) adv = *preset;

  secrets::askAgain();
  LoginWindow dlg(parent);
  dlg.setWindowTitle(T("Login"));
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
  auto * newSite = new QTreeWidgetItem(sites, QStringList(T("New Site")));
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
  auto * session = new QGroupBox(T("Session"));
  sitePageLay->addWidget(session);
  auto * grid = new QGridLayout(session);
  auto * proto = new QComboBox; proto->setObjectName("protocol");
  proto->addItem("SFTP"); proto->addItem("SCP"); proto->addItem("FTP");
  proto->addItem("WebDAV"); proto->addItem(T("Amazon S3")); proto->addItem(T("Cloud storage (rclone)"));
  auto * enc = new QComboBox; enc->setObjectName("encryption");
  auto * encLabel = new QLabel(T("Encryption:"));
  auto * host = new QLineEdit; host->setObjectName("host");
  auto * port = new QSpinBox; port->setRange(1, 65535); port->setValue(22);
  auto * user = new QLineEdit; user->setObjectName("user");
  auto * pass = new QLineEdit; pass->setEchoMode(QLineEdit::Password); pass->setObjectName("password");
  auto * cbAnonymous = new QCheckBox(T("A&nonymous login")); cbAnonymous->setObjectName("anonymous");

  // WinSCP's Session box: captions above the fields - protocol (and encryption), host + port,
  // user + password - then Save on the left and Advanced on the right.
  auto caption = [](const QString & text, QWidget * buddy) { auto * l = new QLabel(text); l->setBuddy(buddy); return l; };
  grid->setVerticalSpacing(3); grid->setHorizontalSpacing(10);
  grid->addWidget(caption(T("&File protocol:"), proto), 0, 0);
  encLabel->setText(T("&Encryption:")); encLabel->setBuddy(enc);
  grid->addWidget(encLabel, 0, 1, 1, 2);
  grid->addWidget(proto, 1, 0);
  grid->addWidget(enc, 1, 1, 1, 2);
  grid->setRowMinimumHeight(2, 8);
  auto * hostLabel = caption(T("&Hostname:"), host); auto * portLabel = caption(T("Po&rt number:"), port);
  grid->addWidget(hostLabel, 3, 0, 1, 2);
  grid->addWidget(portLabel, 3, 2);
  // Cloud storage: one of those in rclone's configuration, in place of host and port (`host` has its name)
  auto * cloudLabel = new QLabel(T("St&orage:")); auto * cloud = new QComboBox; cloud->setObjectName("cloud"); cloudLabel->setBuddy(cloud);
  cloud->setSizeAdjustPolicy(QComboBox::AdjustToMinimumContentsLengthWithIcon);
  auto * cloudRow = new QWidget; auto * cloudLay = new QHBoxLayout(cloudRow); cloudLay->setContentsMargins(0, 0, 0, 0);
  auto * cloudAdd = new QPushButton(T("Ne&w\xE2\x80\xA6")); cloudAdd->setObjectName("cloudNew"); cloudAdd->setAutoDefault(false);
  auto * cloudMore = new QPushButton; cloudMore->setObjectName("cloudMore"); cloudMore->setFixedWidth(30); cloudMore->setAutoDefault(false); cloudMore->setToolTip(T("Change or remove the storage"));
  auto * cloudMenu = new QMenu(cloudMore); cloudMore->setMenu(cloudMenu);
  auto * cloudNote = new QLabel; cloudNote->setWordWrap(true); cloudNote->setTextFormat(Qt::PlainText); cloudNote->setStyleSheet("color: gray;"); cloudNote->setObjectName("cloudNote");
  cloudLay->addWidget(cloud, 1); cloudLay->addWidget(cloudAdd); cloudLay->addWidget(cloudMore);
  grid->addWidget(cloudLabel, 3, 0, 1, 3); grid->addWidget(cloudRow, 4, 0, 1, 3); grid->addWidget(cloudNote, 6, 0, 2, 3);
  grid->addWidget(host, 4, 0, 1, 2);
  grid->addWidget(port, 4, 2);
  grid->setRowMinimumHeight(5, 8);
  auto * userLabel = caption(T("&Username:"), user); auto * passLabel = caption(T("&Password:"), pass);
  grid->addWidget(userLabel, 6, 0);
  grid->addWidget(passLabel, 6, 1, 1, 2);
  grid->addWidget(user, 7, 0);
  grid->addWidget(pass, 7, 1, 1, 2);
  grid->setRowMinimumHeight(8, 8);
  // S3: the access key from the environment instead of the two fields
  auto * awsRow = new QWidget; auto * awsLay = new QHBoxLayout(awsRow); awsLay->setContentsMargins(0, 0, 0, 0);
  auto * cbAws = new QCheckBox(T("&Credentials from AWS environment:")); cbAws->setObjectName("s3Env");
  auto * awsProfile = new QComboBox; awsProfile->setObjectName("s3Profile"); awsProfile->setSizeAdjustPolicy(QComboBox::AdjustToMinimumContentsLengthWithIcon);
  awsLay->addWidget(cbAws); awsLay->addWidget(awsProfile, 1);
  grid->addWidget(awsRow, 9, 0, 1, 3);
  grid->addWidget(cbAnonymous, 9, 0, 1, 3);
  grid->setRowMinimumHeight(11, 10);
  // Advanced settings: a button + a line saying what is configured, so a tunnel or proxy is never
  // an invisible property of the site.
  // A saved site is shown read-only until Edit is pressed; then Save and Cancel take its place (WinSCP).
  auto * saveBtn = new QPushButton(T("&Save")); saveBtn->setObjectName("saveSite"); saveBtn->setAutoDefault(false);
  auto * saveMore = new QPushButton; saveMore->setFixedWidth(30); saveMore->setAutoDefault(false); saveMore->setToolTip(T("Save As\xE2\x80\xA6"));
  auto * editBtn = new QPushButton(T("&Edit")); auto * cancelBtn = new QPushButton(T("Cancel"));
  auto * advBtn = new QPushButton(T("A&dvanced\xE2\x80\xA6"));
  auto * sessionBtns = new QHBoxLayout;
  auto * savePair = new QHBoxLayout; savePair->setSpacing(1); savePair->addWidget(saveBtn); savePair->addWidget(saveMore); sessionBtns->addLayout(savePair); sessionBtns->addWidget(editBtn); sessionBtns->addWidget(cancelBtn); sessionBtns->addStretch(1); sessionBtns->addWidget(advBtn);
  grid->addLayout(sessionBtns, 12, 0, 1, 3);
  auto * advSummary = new QLabel; advSummary->setStyleSheet("color: gray;"); advSummary->setWordWrap(true);
  grid->addWidget(advSummary, 13, 0, 1, 3);
  grid->setRowStretch(14, 1);
  grid->setColumnStretch(0, 3); grid->setColumnStretch(1, 2); grid->setColumnStretch(2, 1);
  auto * noteBox = new QGroupBox(T("Note")); auto * noteLay = new QVBoxLayout(noteBox);
  auto * noteText = new QPlainTextEdit; noteText->setReadOnly(true); noteText->setObjectName("noteText"); noteText->setMaximumHeight(70);
  noteLay->addWidget(noteText); sitePageLay->addWidget(noteBox); sitePageLay->addStretch(1);
  // For a folder or a workspace: what is in it, instead of the form
  auto * contents = new QGroupBox(T("Site Folder"));
  auto * contentsLay = new QVBoxLayout(contents);
  auto * contentsName = new QLineEdit; contentsName->setReadOnly(true); contentsName->setObjectName("contentsName");
  auto * contentsRow = new QHBoxLayout; contentsRow->addWidget(new QLabel(T("Name:"))); contentsRow->addWidget(contentsName);
  contentsLay->addLayout(contentsRow);
  auto * contentsText = new QPlainTextEdit; contentsText->setReadOnly(true); contentsText->setObjectName("contents");
  contentsLay->addWidget(contentsText);
  auto * stack = new QStackedWidget; stack->addWidget(sitePage); stack->addWidget(contents);
  auto * rightCol = new QVBoxLayout; rightCol->addWidget(stack, 1);
  top->addLayout(rightCol, 7);

  auto currentProtocol = [&]() { return kProtocols[qBound(0, proto->currentIndex(), 5)]; };
  // The form's encryption choice as (tls, ftpExplicit).
  auto currentTls = [&]() { return enc->currentIndex() > 0; };
  auto currentFtpExplicit = [&]() { return enc->currentIndex() != 2; };
  auto refreshSummary = [&] {
    engine::ConnectOptions tmp = adv; tmp.protocol = currentProtocol();
    QString sum = routeSummary(tmp);
    if (isSsh(tmp.protocol) && !tmp.keyFile.empty())
      sum = T("Private key %1", u8(tmp.keyFile).section('/', -1)) + (sum.isEmpty() ? QString() : " \xC2\xB7 " + sum);
    advSummary->setText(sum); advSummary->setVisible(!sum.isEmpty());
  };

  // The storages, read once rclone is wanted; the one of the form stays, also when it is not there (any more)
  bool cloudRead = false;
  auto showCloud = [&] {
    const bool there = cloudstorage::available();
    const QSignalBlocker block(cloud);
    const QString now = host->text();
    if (!cloudRead)
    {
      cloud->clear();
      QList<cloudstorage::Storage> all; QString error;
      if (there && (dlg.isVisible() || uiScripted()) && cloudstorage::list(&dlg, all, &error)) cloudRead = true;
      for (const cloudstorage::Storage & s : all) cloud->addItem(s.name + " (" + s.type + ")", s.name);
      cloudNote->setText(!there ? T("The program rclone is not there. It comes with the FreeSCP that is offered for download; for a version of your own, install it.") : !error.isEmpty() ? error
                         : cloudRead && all.isEmpty() ? T("No storage has been set up yet. Google Drive, OneDrive, Dropbox and many more can be.") : QString());
    }
    int at = cloud->findData(now);
    if (now.isEmpty() && cloud->count() > 0) { host->setText(cloud->itemData(0).toString()); at = 0; }
    if (at < 0 && !now.isEmpty() && !host->text().isEmpty()) { cloud->addItem(now, now); at = cloud->count() - 1; }
    cloud->setCurrentIndex(at);
    cloudAdd->setEnabled(there);
  };
  bool loading = false;   // true while the form is being filled programmatically: no default-port side effects
  // Rebuild the Encryption choices for a protocol; key file applies to SSH protocols only.
  auto syncAws = [&] {
    const bool env = cbAws->isChecked() && currentProtocol() == engine::Protocol::S3;
    awsProfile->setEnabled(env && cbAws->isEnabled());
    user->setEnabled(!env); pass->setEnabled(!env);
    if (env) { user->clear(); pass->clear(); }
    user->setPlaceholderText(env ? u8(engine::s3EnvAccessKey(awsProfile->currentIndex() > 0 ? s8(awsProfile->currentText()) : std::string())) : QString());
  };
  auto fillProfiles = [&](const std::string & chosen) {
    awsProfile->clear(); awsProfile->addItem(T("General"));            // the variables, or the default profile
    for (const std::string & x : engine::s3Profiles()) awsProfile->addItem(u8(x));
    if (!chosen.empty() && awsProfile->findText(u8(chosen)) < 0) awsProfile->addItem(u8(chosen));
    if (!chosen.empty()) awsProfile->setCurrentText(u8(chosen));
  };
  QObject::connect(cbAws, &QCheckBox::toggled, &dlg, [&] { if (cbAws->isChecked() && awsProfile->count() <= 1) fillProfiles(std::string()); syncAws(); });
  QObject::connect(awsProfile, &QComboBox::activated, &dlg, [&](int) { syncAws(); });
  auto applyProtocol = [&](engine::Protocol pr, bool tls, bool ftpExplicit) {
    enc->blockSignals(true);
    enc->clear();
    enc->addItem(T("No encryption"));
    if (pr == engine::Protocol::Ftp) { enc->addItem(T("TLS/SSL Explicit encryption")); enc->addItem(T("TLS/SSL Implicit encryption")); }
    else if (!isSsh(pr)) enc->addItem("TLS/SSL");
    enc->setCurrentIndex(!tls ? 0 : (pr == engine::Protocol::Ftp && !ftpExplicit) ? 2 : 1);
    enc->blockSignals(false);
    encLabel->setVisible(!isSsh(pr)); enc->setVisible(!isSsh(pr));
    cbAnonymous->setVisible(pr == engine::Protocol::Ftp);
    awsRow->setVisible(pr == engine::Protocol::S3);
    syncAws();
    userLabel->setText(pr == engine::Protocol::S3 ? T("A&ccess key ID:") : T("&Username:"));
    passLabel->setText(pr == engine::Protocol::S3 ? T("Secret access &key:") : T("&Password:"));
    const bool rc = pr == engine::Protocol::Rclone;
    for (QWidget * w : { (QWidget *)hostLabel, (QWidget *)host, (QWidget *)portLabel, (QWidget *)port, (QWidget *)userLabel, (QWidget *)user, (QWidget *)passLabel, (QWidget *)pass }) w->setVisible(!rc);
    for (QWidget * w : { (QWidget *)cloudLabel, (QWidget *)cloudRow, (QWidget *)cloudNote }) w->setVisible(rc);
    if (rc) { encLabel->hide(); enc->hide(); }
    if (dlg.isVisible()) mnemonics::resolve(&dlg);          // (when it opens: by itself)
  };
  bool wasCloud = false;
  QObject::connect(proto, &QComboBox::currentIndexChanged, &dlg, [&](int) {
    engine::Protocol pr = currentProtocol();
    const bool tls = (pr == engine::Protocol::S3);        // S3 is HTTPS unless told otherwise (as in WinSCP)
    applyProtocol(pr, tls, true);
    if (!loading)
    {
      port->setValue(defaultPort(pr, tls, true));
      // (the name of a server is not one of a storage, nor the reverse)
      if ((pr == engine::Protocol::Rclone) != wasCloud) { host->clear(); user->clear(); pass->clear(); }
      if (pr == engine::Protocol::Rclone) showCloud();
    }
    wasCloud = pr == engine::Protocol::Rclone;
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
    if (o.s3Env) fillProfiles(o.s3Profile); else awsProfile->clear();
    cbAws->setChecked(o.s3Env);
    syncAws();
    adv = o; loadedFrom = o;
    if (o.protocol == engine::Protocol::Rclone) showCloud();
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
    o.s3Env = o.protocol == engine::Protocol::S3 && cbAws->isChecked();
    o.s3Profile = (o.s3Env && awsProfile->currentIndex() > 0) ? s8(awsProfile->currentText()) : std::string();
    if (o.s3Env) { o.user.clear(); o.password.clear(); }
    if (!isSsh(o.protocol)) o.keyFile.clear();
    if (o.protocol == engine::Protocol::Rclone)       // nothing of a server
    { o.port = 0; o.user.clear(); o.proxyMethod = 0; o.tunnel = false; o.encryptFiles = false; }
    o.tls = !isSsh(o.protocol) && o.protocol != engine::Protocol::Rclone && currentTls();
    o.ftpExplicitTls = currentFtpExplicit();
    // changed into another account or server: no longer the saved site it was filled from
    if (o.host != loadedFrom.host || o.user != loadedFrom.user || o.protocol != loadedFrom.protocol) o.siteName.clear();
    return o;
  };

  QObject::connect(advBtn, &QPushButton::clicked, &dlg, [&] {
    engine::ConnectOptions tmp = getForm();
    if (showSiteAdvanced(&dlg, tmp))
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
  auto * toolsBtn = new QPushButton(T("&Tools")); auto * toolsMenu = new QMenu(toolsBtn); toolsBtn->setMenu(toolsMenu);
  auto * closeBtn = new QPushButton(T("Close"));
  auto * helpBtn = new QPushButton(T("Help"));
  auto * loginBtn = new QPushButton(T("Login")); loginBtn->setDefault(true);
  auto * manageBtn = new QPushButton(T("&Manage"));
  auto * manageMenu = new QMenu(manageBtn);

  // What the selection and Edit allow
  bool editing = false;
  auto syncForm = [&] {
    const int kind = kindOf(sites->currentItem());
    const bool site = (kind == NodeSite), editable = editing || kind == NodeNewSite;
    for (QLineEdit * e : { host, user, pass }) e->setReadOnly(!editable);
    port->setReadOnly(!editable); port->setButtonSymbols(editable ? QAbstractSpinBox::UpDownArrows : QAbstractSpinBox::NoButtons);
    cloudRow->setEnabled(editable); proto->setEnabled(editable); enc->setEnabled(editable); cbAws->setEnabled(editable); syncAws(); cbAnonymous->setEnabled(editable);
    cbAnonymous->setVisible(editable && currentProtocol() == engine::Protocol::Ftp);
    QPalette ro = dlg.palette(); if (!editable) ro.setColor(QPalette::Base, ro.color(QPalette::Window));
    for (QWidget * w : { (QWidget *)host, (QWidget *)user, (QWidget *)pass, (QWidget *)port }) w->setPalette(ro);
    saveBtn->setVisible(editable); saveMore->setVisible(editable); editBtn->setVisible(site && !editing); cancelBtn->setVisible(editing);
    advBtn->setEnabled(editable);
    manageBtn->setEnabled(!editing); toolsBtn->setEnabled(!editing); closeBtn->setEnabled(!editing);
    const bool set = (kind == NodeFolder || kind == NodeWorkspace);
    loginBtn->setText(set ? T("Open") : T("Login"));
    loginBtn->setIcon(appIcon(kind == NodeFolder ? "folder" : set ? "workspace" : "loginarrow"));
    loginBtn->setEnabled(!editing && (set ? !contentsText->toPlainText().isEmpty() : !host->text().trimmed().isEmpty()));
    loginBtn->setDefault(!editing); saveBtn->setDefault(editing);
  };
  QObject::connect(host, &QLineEdit::textChanged, &dlg, [&] { syncForm(); });
  QObject::connect(cloud, &QComboBox::currentIndexChanged, &dlg, [&](int i) { if (i >= 0) host->setText(cloud->itemData(i).toString()); });
  auto reloadCloud = [&](const QString & name) { cloudRead = false; if (!name.isNull()) host->setText(name); showCloud(); syncForm(); };
  std::function<void()> newCloud;                 // (below: it saves a site, too)
  // Nothing there yet: whoever chooses this wants to add one
  QObject::connect(proto, &QComboBox::activated, &dlg, [&](int) { if (currentProtocol() == engine::Protocol::Rclone && cloudRead && cloud->count() == 0) newCloud(); });
  QObject::connect(cloudAdd, &QPushButton::clicked, &dlg, [&] {
    newCloud();
  });
  QObject::connect(cloudMenu, &QMenu::aboutToShow, &dlg, [&] {
    cloudMenu->clear();
    const bool one = !host->text().isEmpty() && cloudstorage::available();
    cloudMenu->addAction(T("&Change\xE2\x80\xA6"), [&] { if (cloudstorage::change(&dlg, host->text())) reloadCloud(host->text()); })->setEnabled(one);
    cloudMenu->addAction(T("&Remove\xE2\x80\xA6"), [&] { if (cloudstorage::remove(&dlg, host->text())) reloadCloud(QString("")); })->setEnabled(one);
    cloudMenu->addSeparator();
    cloudMenu->addAction(T("Use Another &rclone\xE2\x80\xA6"), [&] { if (cloudstorage::choose(&dlg)) reloadCloud(QString()); });
  });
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
        for (const WorkspaceTab & t : loadWorkspace(pathOf(cur), false)) lines << (!t.title.isEmpty() ? t.title : t.local ? localTabName(u8(t.o.localDir), u8(t.o.remoteDir)) : !t.o.siteName.empty() ? u8(t.o.siteName) : u8(t.o.user) + "@" + u8(t.o.host));
      contents->setTitle(kind == NodeFolder ? T("Site Folder") : T("Workspace"));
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
           ? true : refused(T("Site folder"), T("Site folder or workspace with name '%1' already exists.", path));
  };
  auto newFolder = [&](const QString & typed) {
    const QString path = cleanSiteName(typed);
    if (path.isEmpty() || !folderNameFree(path)) return;
    if (workspaceNames().contains(path.section('/', 0, 0))) { refused(T("Site folder"), T("'%1' is workspace, not site folder.", path.section('/', 0, 0))); return; }
    emptyFolders << path;
    reloadSites(openFolders());
    selectNode(NodeFolder, path);
  };
  auto moveSite = [&](const QString & from, const QString & to) {
    if (from == to) return;
    const bool exists = savedSiteNames().contains(to);
    if (exists && appMessage(&dlg, T("Sites"), T("Site with name '%1' already exists. Overwrite?", to),
                             QMessageBox::Ok | QMessageBox::Cancel, QMessageBox::Ok, QMessageBox::Cancel) != QMessageBox::Ok) return;
    const QString left = siteFolder(from);
    const QStringList open = openFolders();
    if (!renameSite(from, to)) { refused(T("Sites"), T("The site was not renamed: its password could not be read or stored (master password / keychain).")); return; }
    if (!left.isEmpty() && !siteFolders().contains(left)) emptyFolders << left;      // an emptied folder stays until the dialog closes
    reloadSites(open); selectNode(NodeSite, to);
  };
  auto renameCurrent = [&](const QString & typed) {
    QTreeWidgetItem * it = sites->currentItem();
    const int kind = kindOf(it); const QString old = pathOf(it), base = typed.trimmed();
    if (kind == NodeNewSite || base.isEmpty() || base == siteBaseName(old)) return;
    if (base.contains('/')) { refused(T("Rename"), T("A name cannot contain '/'.")); return; }
    const QString to = u8(sitelogic::join(kind == NodeWorkspace ? std::string() : s8(siteFolder(old)), s8(base)));
    if (kind == NodeSite) { moveSite(old, to); return; }
    if (!folderNameFree(to)) return;
    QStringList open = openFolders();
    if (kind == NodeWorkspace) { if (!renameWorkspace(old, to)) { refused(T("Rename"), T("The workspace was not renamed: its passwords could not be moved in the keychain.")); return; } }
    else
    {
      QString error;
      if (!moveSiteFolder(old, to, &error)) appMessage(&dlg, T("Rename"), error);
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
    QString question = (kind == NodeSite) ? T("Are you sure you want to delete site '%1'?", path)
      : (kind == NodeFolder) ? T("Are you sure you want to delete site folder '%1' with %2 site(s)?", path, in.size())
      : T("Are you sure you want to delete workspace '%1' with %2 session(s)?", path, loadWorkspace(path, false).size());
    // The key is nowhere else, unless the user has kept it
    int keys = 0; for (const QString & n : kind == NodeSite ? QStringList(path) : in) keys += siteEncrypts(n) ? 1 : 0;
    if (keys > 0)
      question += "\n\n" + (kind == NodeSite ? T("The site has an encryption key, which is deleted, too. Without the key you will not be able to read your encrypted files.")
                                         : T("%1 of them have an encryption key, which is deleted, too. Without the key you will not be able to read your encrypted files.", keys));
    if (!(kind == NodeFolder && in.isEmpty())
        && appMessage(&dlg, T("Confirm"), question, QMessageBox::Ok | QMessageBox::Cancel, keys > 0 ? QMessageBox::Cancel : QMessageBox::Ok, QMessageBox::Ok) != QMessageBox::Ok) return;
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
    searchLabel->setText(hits.isEmpty() ? T("Not found: %1", search) : T("Search: %1", search));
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
      : u8(sitelogic::join(s8(currentFolder()), s8(QString(o.protocol == engine::Protocol::Rclone ? u8(o.host) : u8(o.user) + "@" + u8(o.host)).replace('/', '_'))));
    if (!askSiteName(&dlg, from, name, nullptr)) return;
    if (!saveSite(name, o, from)) { refused(T("Save session"), siteNotSaved()); return; }
    editing = false;
    reloadSites(openFolders());
    sites->setCurrentItem(nullptr); selectNode(NodeSite, name);
  };
  auto saveEdited = [&] {      // the site being edited, under its name; a new one asks for it
    if (!editing) { saveAs(); return; }
    const QString name = currentSiteName();
    if (!saveSite(name, getForm(), name)) { refused(T("Save session"), siteNotSaved()); return; }
    editing = false;
    reloadSites(openFolders());
    sites->setCurrentItem(nullptr); selectNode(NodeSite, name);
  };
  newCloud = [&] {
    const cloudstorage::Added made = cloudstorage::add(&dlg);
    if (made.name.isEmpty()) return;
    reloadCloud(made.name);
    if (editing) return;                                      // it is for the site that is being edited
    if (made.save)
    {
      QString name = u8(sitelogic::join(s8(currentFolder()), s8(made.name)));
      const QStringList there = savedSiteNames();
      const QString base = name; for (int i = 2; there.contains(name); ++i) name = base + " " + QString::number(i);
      if (!saveSite(name, getForm())) { refused(T("Save session"), siteNotSaved()); return; }
      reloadSites(openFolders()); selectNode(NodeSite, name);
    }
    if (made.open) dlg.accept();
  };
  auto * saveMenu = new QMenu(saveMore); saveMore->setMenu(saveMenu);
  QObject::connect(saveMenu, &QMenu::aboutToShow, &dlg, [&] {
    saveMenu->clear(); saveMenu->addAction(T("&Save"), [&] { saveEdited(); }); saveMenu->addAction(T("Save &As\xE2\x80\xA6"), [&] { saveAs(); }); });
  QObject::connect(saveBtn, &QPushButton::clicked, &dlg, [&] { saveEdited(); });
  QObject::connect(editBtn, &QPushButton::clicked, &dlg, [&] { startEditing(); });
  QObject::connect(cancelBtn, &QPushButton::clicked, &dlg, [&] { cancelEditing(); });

  // WinSCP's menus: one for each kind of node
  auto fillManage = [&](QMenu * m) {
    m->clear();
    const int kind = kindOf(sites->currentItem());
    const QString path = pathOf(sites->currentItem());
    m->addAction(loginBtn->icon(), kind == NodeFolder || kind == NodeWorkspace ? T("&Open") : T("&Login"), [&] { loginBtn->click(); })->setEnabled(loginBtn->isEnabled());
    m->addSeparator();
    if (kind == NodeNewSite)
    {
      m->addAction(T("Save &As\xE2\x80\xA6"), [&] { saveAs(); });
      m->addAction(T("&Reset"), [&] { setForm(engine::ConnectOptions()); syncForm(); });
    }
    else
    {
      if (kind == NodeSite) m->addAction(appIcon("edit"), T("&Edit"), [&] { startEditing(); });
      m->addAction(appIcon("delete"), T("&Delete"), [&] { deleteCurrent(); });
      m->addAction(appIcon("rename"), T("&Rename"), [&, path] {
        bool okIn = false;
        const QString name = QInputDialog::getText(&dlg, T("Rename"), T("New name:"), QLineEdit::Normal, siteBaseName(path), &okIn);
        if (okIn) renameCurrent(name);
      });
      if (kind == NodeSite) m->addAction(T("&Clone to New Site"), [&] { cloneCurrent(); });
    }
    if (kind != NodeWorkspace)
    {
      m->addSeparator();
      m->addAction(appIcon("folder"), T("Ne&w Folder\xE2\x80\xA6"), [&] {
        bool okIn = false;
        const QString name = QInputDialog::getText(&dlg, T("Create Site Folder"), T("New folder name:"), QLineEdit::Normal,
                                                   u8(sitelogic::join(s8(currentFolder()), s8(T("New folder")))), &okIn);
        if (okIn) newFolder(name);
      });
    }
    m->addSection(T("Search"));
    m->addAction(appIcon("find"), T("&Find Site"), [&] { sites->setFocus(); searchLabel->setText(T("Search:") + " "); searchLabel->show(); });
    auto * op = m->addMenu(T("&Options"));
    static const char * const kinds[] = { TN("&Beginning of Site Name Only"), TN("&Any Part of Site Name"), TN("All &Major Site Fields") };
    for (int i = 0; i < 3; ++i)
    {
      auto * a = op->addAction(T(kinds[i]), [&, i] { searchIn = i; QSettings().setValue("login/siteSearch", i); });
      a->setCheckable(true); a->setChecked(i == searchIn);
    }
  };
  auto fillTools = [&](QMenu * m) {
    m->clear();
    m->addAction(T("&Import Sites\xE2\x80\xA6"), [&] { importInto(); });
    m->addSeparator();
    const int kind = kindOf(sites->currentItem());
    m->addAction(T("Insta&ll Public Key into Server\xE2\x80\xA6"), [&] {
      const engine::ConnectOptions o = getForm(); QString key = u8(o.keyFile);
      keytools::installPublicKey(&dlg, &o, key); })
      ->setEnabled((kind == NodeNewSite || kind == NodeSite) && currentProtocol() == engine::Protocol::Sftp && !host->text().trimmed().isEmpty());
    m->addSeparator();
    if (gLoginTools.checkForUpdates) { m->addAction(T("Check for &Updates"), [&] { gLoginTools.checkForUpdates(&dlg); }); m->addSeparator(); }
    if (gLoginTools.preferences) m->addAction(appIcon("settings"), T("&Preferences\xE2\x80\xA6"), [] { gLoginTools.preferences(); });
    if (gLoginTools.about) m->addAction(T("A&bout\xE2\x80\xA6"), [] { gLoginTools.about(); });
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
  // (Cancel stays one Enter presses when it has the focus: else that would save)
  for (QPushButton * b : { toolsBtn, manageBtn, editBtn, closeBtn, helpBtn }) b->setAutoDefault(false);

  QObject::connect(loginBtn, &QPushButton::clicked, &dlg, &QDialog::accept);
  QObject::connect(closeBtn, &QPushButton::clicked, &dlg, &QDialog::reject);
  helpbutton::attach(dlg, "login", helpBtn);
  auto * findKey = new QAction(&dlg); findKey->setShortcut(QKeySequence::Find); dlg.addAction(findKey);
  QObject::connect(findKey, &QAction::triggered, &dlg, [&] { if (!editing) { sites->setFocus(); searchLabel->setText(T("Search:") + " "); searchLabel->show(); } });
  // Another node while a site is being edited: save it? (WinSCP). The tree changes only after the answer.
  sites->mayChange = [&]() -> bool {
    if (!editing) return true;
    const auto answer = appMessage(&dlg, T("Login"), T("You are editing a site. Do you want to save your changes?"),
                                   QMessageBox::Yes | QMessageBox::No | QMessageBox::Cancel, QMessageBox::Yes);
    if (answer == QMessageBox::Yes) saveEdited(); else if (answer == QMessageBox::No) cancelEditing();
    return !editing;
  };
  dlg.onEscape = [&] { if (!editing) return false; cancelEditing(); sites->setFocus(); return true; };
  dlg.mayClose = [&] { return sites->mayChange(); };
  syncForm();

  // where the dialog was left the last time (WinSCP), unless it was opened for something else
  if (preset == nullptr)
  {
    const QString last = QSettings().value("login/last").toString();
    if (!last.isEmpty()) selectNode(last.section(':', 0, 0).toInt(), last.section(':', 1));
  }
  // Nothing to choose from: straight to the name of the server
  if (kindOf(sites->currentItem()) == NodeNewSite && host->text().isEmpty() && sites->topLevelItemCount() < 2) host->setFocus();
  else if (preset != nullptr) { if (pass->text().isEmpty() && !user->text().isEmpty()) pass->setFocus(); else host->setFocus(); }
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
    else if (what == "installkey") { QMenu m; fillTools(&m); for (QAction * x : m.actions()) if (isCalled(x->text(), TN("Install Public Key into Server")) && x->isEnabled()) { x->trigger(); break; } }
    else if (what == "advanced") advBtn->click(); else if (what == "host") host->setText(a); else if (what == "newsite") sites->setCurrentItem(newSite); else if (what == "protocol") proto->setCurrentIndex(a.toInt()); else if (what == "cloudnew") cloudAdd->click(); else if (what == "cloudprint") { showCloud(); QStringList l; for (int i = 0; i < cloud->count(); ++i) l << cloud->itemText(i); fprintf(stdout, "[cloud] <%s> chosen=<%s> button=<%s> note=<%s>\n", l.join(",").toUtf8().constData(), host->text().toUtf8().constData(), cloudAdd->text().toUtf8().constData(), cloudNote->text().toUtf8().constData()); fflush(stdout); }
    else if (what == "quitafter") QTimer::singleShot(a.toInt(), qApp, [] { QCoreApplication::quit(); });
    else if (what == "cloudchange") { if (cloudstorage::change(&dlg, host->text())) reloadCloud(host->text()); } else if (what == "cloudprogram") fprintf(stdout, "[cloudprogram] %d\n", cloudstorage::use(&dlg, a) ? 1 : 0); else if (what == "cloudremove") { if (cloudstorage::remove(&dlg, host->text())) reloadCloud(QString("")); } else if (what == "searchin") searchIn = a.toInt();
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

  struct Blank { std::function<void()> was = gCloseBlank; ~Blank() { gCloseBlank = was; } } blank;
  gCloseBlank = [&] {
    if (kindOf(sites->currentItem()) == NodeNewSite && host->text().isEmpty() && user->text().isEmpty() && pass->text().isEmpty() && QApplication::activeModalWidget() == &dlg &&
        QApplication::activePopupWidget() == nullptr) dlg.reject();
  };
  if (currentProtocol() == engine::Protocol::Rclone) QTimer::singleShot(0, &dlg, [&] { showCloud(); syncForm(); });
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
  v.title = q.identity ? (q.changed ? T("Warning - Potential Security Breach!") : T("Warning"))
          : q.kind == engine::ServerQuery::Error ? T("Error") : q.kind == engine::ServerQuery::Information ? T("Information")
          : q.kind == engine::ServerQuery::Confirmation ? T("Confirm") : T("Warning");
  v.icon = q.identity ? QMessageBox::Warning : q.kind == engine::ServerQuery::Error ? QMessageBox::Critical : q.kind == engine::ServerQuery::Information ? QMessageBox::Information
         : q.kind == engine::ServerQuery::Confirmation ? QMessageBox::Question : QMessageBox::Warning;
  v.changed = q.changed;
  // (the engine's texts are WinSCP's: the keys are in the cache of this program)
  // The name alone, in every language - not in "winscp.example.com" or "WinSCP@host".
  static const QRegularExpression name("(?<![\\w.@:/-])WinSCP(?![\\w@:/-]|\\.\\w)");
  auto ours = [&q](const std::string & s) { return q.identity ? u8(s).replace(name, "FreeSCP") : u8(s); };
  v.mainInstruction = ours(q.mainInstruction);
  v.message = ours(q.message);
  for (const std::string & b : q.buttons) v.buttons << u8(b);
  v.cancelIndex = q.cancelIndex;
  if (q.careful) v.defaultIndex = q.cancelIndex;
  v.timeoutMs = q.timeoutMs; v.timeoutIndex = q.timeoutIndex;
  v.pollMs = q.pollMs; v.poll = q.poll;
  for (const engine::ServerQuery::Extra & e : q.extras) v.extras << QueryView::Extra{ u8(e.label), [&e](QString & said) { std::string s; const int a = e.press(s); said = u8(s); return a; } };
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
  d.setWindowTitle(title.isEmpty() ? T("Authentication") : title);
  d.setMinimumWidth(420);
  auto * lay = new QVBoxLayout(&d);
  if (rq.forTunnel)
  {
    auto * tl = new QLabel("<b>" + T("SSH tunnel") + "</b>"); tl->setTextFormat(Qt::RichText); lay->addWidget(tl);
  }
  // Whose password, and that the one before was wrong: the engine writes that to its log only
  if (rq.prompts.size() == 1 && !rq.echo[0] && !rq.account.empty())
  {
    const QString who = u8(rq.account);
    auto * wl = new QLabel(rq.passphrase ? (rq.rejected ? T("Wrong passphrase. Enter the passphrase of the key for %1 again.", who) : T("Enter the passphrase of the key for %1.", who))
                                         : rq.rejected ? T("Access denied. The server did not accept the password of %1. Enter it again.", who) : T("Enter the password of %1.", who));
    wl->setObjectName("account"); wl->setWordWrap(true); wl->setTextFormat(Qt::PlainText);
    lay->addWidget(wl);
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
    auto * l = new QLabel(label.isEmpty() ? T("Response:") : label);
    l->setTextFormat(Qt::PlainText);       // server-supplied text is never interpreted as markup
    form->addRow(l, e);
    edits.push_back(e);
  }
  lay->addLayout(form);
  auto * bb = new QDialogButtonBox(QDialogButtonBox::Ok | QDialogButtonBox::Cancel);
  lay->addWidget(bb);
  if (rq.newPassword && edits.size() == 3) edits[0]->setPlaceholderText(T("(blank for previously entered password)"));
  QObject::connect(bb, &QDialogButtonBox::accepted, &d, [&] {
    if (rq.newPassword && edits.size() == 3)
    {
      const QString problem = edits[1]->text().isEmpty() ? T("Enter the new password.")
                              : edits[1]->text() != edits[2]->text() ? T("The two passwords are not the same.") : QString();
      if (!problem.isEmpty()) { appMessage(&d, d.windowTitle(), problem); edits[1]->setFocus(); return; }
    }
    d.accept(); });
  QObject::connect(bb, &QDialogButtonBox::rejected, &d, &QDialog::reject);
  if (!edits.empty()) edits[0]->setFocus();

  if (execDialog(d, "authprompt") != QDialog::Accepted) return false;
  for (size_t i = 0; i < edits.size(); ++i) answers[i] = s8(edits[i]->text());
  return true;
}
