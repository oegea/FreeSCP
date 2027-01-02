//---------------------------------------------------------------------------
// WinSCP native port — Qt 6 GUI, faithful to WinSCP's Commander interface.
//
// Skeleton mirrors WinSCP: an iconic Login dialog (sites tree + Session form) on startup, then
// the dual-pane Commander (local | remote) with per-panel address bars, the Name/Size/Changed/
// Rights/Owner columns, and the classic bottom function-key bar (F5 Copy / F6 Move / F7 Create
// Directory / F8 Delete / ...). Both panels talk to the ported engine through enginebridge.
//---------------------------------------------------------------------------
#include <cstdlib>
#include <cstdio>
#include <QScreen>
#include <QGuiApplication>
#include <QApplication>
#include <QMainWindow>
#include <QSplitter>
#include <QTableView>
#include <QStandardItemModel>
#include <QHeaderView>
#include <QLineEdit>
#include <QLocale>
#include <QVBoxLayout>
#include <QHBoxLayout>
#include <QWidget>
#include <QLabel>
#include <QStatusBar>
#include <QMenuBar>
#include <QToolBar>
#include <QToolButton>
#include <QAction>
#include <QKeyEvent>
#include <QMouseEvent>
#include <QDrag>
#include <QMimeData>
#include <QFileOpenEvent>
#include <QDragEnterEvent>
#include <QDropEvent>
#include <QMessageBox>
#include <QInputDialog>
#include <QFileDialog>
#include <QClipboard>
#include <QTreeView>
#include <QPainter>
#include <QProgressBar>
#include <QProxyStyle>
#include <QSet>
#include <QStyleOption>
#include <QStyleHints>
#include <QTabBar>
#include <QSplitter>
#include <QRegularExpression>
#include <QActionGroup>
#include <QFileSystemWatcher>
#include <QProcess>
#include <QStandardPaths>
#include <QComboBox>
#include <QWheelEvent>
#include <QTabWidget>
#include <QString>
#include <QDialog>
#include <QFormLayout>
#include <QGridLayout>
#include <QGroupBox>
#include <QPushButton>
#include <QTreeWidget>
#include <QSpinBox>
#include <QDialogButtonBox>
#include <QFrame>
#include <QPlainTextEdit>
#include <QTextDocument>
#include <QTextCursor>
#include <QCloseEvent>
#include <QDockWidget>
#include <QCheckBox>
#include <QRadioButton>
#include <QMenu>
#include <QTimer>
#include <QElapsedTimer>
#include <QSettings>
#include <QPainter>
#include <QPointer>
#include <QSaveFile>
#include "updatecheck.h"
#include "updateinstall.h"
#include <QProgressDialog>
#include <QDesktopServices>
#include <QUrl>
#include <QDir>
#include <QFile>
#include <QTemporaryFile>
#include <QTemporaryDir>
#include <QDirIterator>
#include <QDateTime>
#include <QFileInfo>
#include <fcntl.h>
#include <sys/stat.h>
#include <unistd.h>
#include <QFileIconProvider>
#include <QHash>
#include <QIcon>
#include <QFont>
#include <QStyle>
#include <algorithm>
#include <map>
#include <QEventLoop>
#include <QThread>
#include <functional>
#include <thread>
#include <atomic>

#include "enginebridge.h"
#include "preferences.h"
#include "uioptions.h"
#include "bardock.h"
#include "toolbars.h"
#include "syncdialog.h"
#include "uicommon.h"
#include "logindialog.h"
#include "cloudstorage.h"
#include "terminallogic.h"
#include "transferdialog.h"
#include "finddialog.h"
#include "diffview.h"
#include "panelcompare.h"
#include "filepanel.h"
#include "dragout.h"
#include "dragfiles.h"
#include "desktopstatus.h"
#include "queuerun.h"
#include "icons.h"
#include "propsdialog.h"
#include "localops.h"
#include "minimizer.h"
#include "opwindow.h"
#include "keys.h"
#include "history.h"
#include "keepuptodate.h"
#include "keytools.h"
#include "connectwindow.h"
#include "localnetwork.h"
#include "customcommands.h"
#include "extensions.h"
#include "console.h"
#include "queuespeed.h"
#include "launcherenv.h"
#include <cstring>
#include "externaleditor.h"
#include "editwith.h"
#include "locations.h"
#include "power.h"
#include "generateurl.h"
#include "overwrite.h"
#include "fileclipboard.h"
#include "remotetransfer.h"
#include "scriptmain.h"
#include "sessionurl.h"
#include "startlogic.h"
#include "urllogic.h"
#include "editor.h"
#include "secrets.h"
#include "mnemonics.h"

#ifndef FREESCP_VERSION
#define FREESCP_VERSION "dev"
#endif

static ConnectWindow * gConnectWindow = nullptr;   // up while a session opens (see the GUI pump)
#ifdef Q_OS_MACOS
std::string winscp_local_key(const std::string & name, bool foldCase);       // rtlcompat, LocalKey.cpp: names that are one file
#endif

// Runs fn now - or, when called while the engine is busy on this thread (inside its GUI pump: a
// timer, a finished worker, a file watcher), as soon as the engine is free. Work that calls the
// engine must never run inside the pump.
static void afterEngine(QObject * context, std::function<void()> fn)
{
  if (!engine::insideEngine()) { fn(); return; }
  QTimer::singleShot(50, context, [context, fn] { afterEngine(context, fn); });
}

//===========================================================================

int main(int argc, char ** argv)
{
  // before anything else: an update tries a new version with it (updateinstall.h)
  if (argc == 2 && strcmp(argv[1], "--version") == 0) { printf("FreeSCP %s\n", FREESCP_VERSION); return 0; }
  engine::installCrashHandler();   // dump a backtrace to the log on a hard crash (BEFORE anything else)
  if (scriptmain::wanted(argc, argv)) return scriptmain::run(argc, argv);      // WinSCP's scripting: no window, and no screen needed
  QApplication app(argc, argv);
  // Names from servers and files are shown in many places, also in labels Qt makes itself (forms, input boxes, progress windows). A label that
  // guesses reads "<img src=...>" in them as markup: it showed local pictures, and with /dev/zero never came back. So none guesses: it is
  // text, unless it says Qt::RichText.
  struct PlainLabels : QObject
  {
    bool eventFilter(QObject * o, QEvent * ev) override
    {
      if (ev->type() == QEvent::Polish || ev->type() == QEvent::ParentChange)
        if (auto * l = qobject_cast<QLabel *>(o)) if (l->textFormat() == Qt::AutoText) l->setTextFormat(Qt::PlainText);
      return false;
    }
  };
#ifdef Q_OS_MACOS
  // Tests: without a screen Qt asks for "Sans Serif", which a Mac does not have, and looks through all fonts for it - half of the work of a short
  // run. What it finds in the end is this one.
  if (QGuiApplication::platformName() == "offscreen") { QFont f = QApplication::font(); f.setFamily(".AppleSystemUIFont"); QApplication::setFont(f); }
#endif
  auto * plainLabels = new PlainLabels; plainLabels->setParent(&app); app.installEventFilter(plainLabels);
  // The hints name the keys as they are on the keyboard of a Mac, or of the language
  struct Hints : QObject
  {
    bool eventFilter(QObject * o, QEvent * ev) override
    {
      if (ev->type() == QEvent::ToolTipChange) if (auto * w = qobject_cast<QWidget *>(o)) if (const QString t = keys::shown(w->toolTip()); t != w->toolTip()) w->setToolTip(t);
      return false;
    }
  };
  auto * hints = new Hints; hints->setParent(&app); app.installEventFilter(hints);
  // QSettings scope. Headless/offscreen test runs use an ISOLATED org so they never read or wipe the
  // user's real saved sites/prefs. Every QSettings() default-ctor below inherits this org + app name.
  // WINSCP_SETTINGS_ORG names another store (e.g. to render screenshots with the real platform
  // plugin without touching the user's settings).
  QCoreApplication::setOrganizationName(!qEnvironmentVariableIsEmpty("WINSCP_SETTINGS_ORG") ? qEnvironmentVariable("WINSCP_SETTINGS_ORG")
                                        : qgetenv("QT_QPA_PLATFORM") == "offscreen" ? QString("WinSCP-native-port-test")
                                                                                    : QString("WinSCP-native-port"));
  app.setApplicationName("WinSCP");
  // A session URL (sftp://user@host/dir/): for the window that is open, if there is one
  sessionurl::install(&app);
  std::vector<std::string> arguments; for (const QString & a : QCoreApplication::arguments().mid(1)) arguments.push_back(s8(a));
  const QString startUrl = u8(urllogic::fromArguments(arguments));
  const startlogic::Start start = startlogic::parse(arguments);
  if (!startUrl.isEmpty() && start.command == startlogic::None && !start.newInstance && urllogic::problem(s8(startUrl)).empty() && QSettings().value("window/urlInExistingWindow", true).toBool() && sessionurl::handOver(startUrl)) return 0;
  if (start.command == startlogic::Refresh) { sessionurl::handOverRefresh(u8(start.session), start.parameters.empty() ? QString() : u8(start.parameters[0])); return 0; }      // (WinSCP: without a window there is nothing to do)
  presets::noteSettingsFile();                // before anything else reads the settings
  cloudstorage::setup();
  // The language (Preferences > Environment > Languages), before the first text. Scripted runs: English, whatever this computer or the
  // user's settings say. FREESCP_LANG=<code> is for them: that one; "setting": as without a script.
  {
    const QString wanted = qEnvironmentVariable("FREESCP_LANG");
    translate::setup(!wanted.isEmpty() && wanted != "setting" ? wanted : uiScripted() && wanted.isEmpty() ? QString("EN") : QSettings().value("interface/language").toString());
    translate::installForQt(); mnemonics::install();
    translate::setupNumbers(uiScripted() && wanted != "setting");
    engine::setNumberFormat([](std::int64_t n) { return s8(translate::number(n)); }, s8(QString(QLocale().decimalPoint())));
    engine::setTranslator([](const std::string & english) { return s8(translate::text(u8(english))); });
  }
  app.setApplicationVersion(FREESCP_VERSION);
  app.setApplicationDisplayName("FreeSCP");   // stable app-menu name (avoids LaunchServices "FreeSCP 2")
#ifndef Q_OS_MACOS
  // The settings file holds the saved sites - with their passwords, unless a master password is set.
  // Qt creates it with the umask's permissions (0644: readable by every local user). Make the file
  // and its directory the user's alone before anything is written; Qt keeps an existing file's
  // permissions when it rewrites it. (macOS: the preferences system already writes 0600.)
  {
    const QString file = QSettings().fileName();
    const QString dir = QFileInfo(file).absolutePath();
    QDir().mkpath(dir);
    ::chmod(QFile::encodeName(dir).constData(), 0700);
    const int fd = ::open(QFile::encodeName(file).constData(), O_WRONLY | O_CREAT | O_NOFOLLOW | O_CLOEXEC, 0600);
    if (fd >= 0) { ::fchmod(fd, 0600); ::close(fd); }
  }
#endif
  app.setWindowIcon(QIcon(":/winscp.png"));
  // AppImage: Qt has its plugin paths now (read once, kept); the programs this process opens get
  // the user's environment back (launcherenv.h)
  (void)QCoreApplication::libraryPaths();
  launcherenv::restore();
  preferences::decideDefaults();              // (the file is there now, and the user's alone)
  preferences::load();
  theme::apply(gUi.theme);
  QStringList presetProblems;            // said when the window is there
  presets::setStore(presets::load(&presetProblems), false);

  // WinSCP's other interface: the remote panel alone, with its tree. What says `explorer` below follows ScpExplorer.cpp; `right` is
  // that one panel, and `left` is never shown, never read and never active: it stands for the last local target directory.
  const bool explorer = gUi.explorer;
  Toolbars bars(explorer ? "explorer" : "commander", !explorer);
  const QString winKey = explorer ? "win/explorer/" : "win/";

  QMainWindow window;
  // Scripted-UI commands (WINSCP_UITEST); each feature registers the ones that exercise it.
  std::map<QString, std::function<void(const QStringList &)>> uiCmd;
  window.setWindowTitle("FreeSCP");
  // Wide enough for the six columns of a remote panel (Name ... Owner, Group) without a horizontal
  // scroll bar; never larger than the screen it opens on. A saved geometry wins.
  { QSize sz = explorer ? QSize(960, 720) : QSize(1280, 760);
    const QScreen * scr = QGuiApplication::primaryScreen();
    if ((scr != nullptr) && (QGuiApplication::platformName() != "offscreen"))
      sz = sz.boundedTo(scr->availableGeometry().size() - QSize(40, 60));
    window.resize(sz); }
  { QSettings s;
    if (s.contains(winKey + "geometry")) window.restoreGeometry(s.value(winKey + "geometry").toByteArray()); }

  // Main toolbar, in the order of WinSCP's Commander: session, synchronization, tools, queue,
  // transfer settings. File operations live on each panel's own toolbar (see filepanel.h).
  auto * tb = new QToolBar(T("Main"), &window); tb->hide();       // (divided into WinSCP's three below; the Explorer's are made there, too, from the same actions)
  tb->setMovable(false);
  // WinSCP's default: icons, with a text on a few of them only ("selective text labels")
  tb->setToolButtonStyle(Qt::ToolButtonIconOnly);
  tb->setIconSize(QSize(16, 16));   // WinSCP-style small toolbar icons
  auto withText = [tb](QAction * a) { if (auto * b = qobject_cast<QToolButton *>(tb->widgetForAction(a))) b->setToolButtonStyle(Qt::ToolButtonTextBesideIcon); };
  auto * actDisconnect = new QAction(appIcon("disconnect"), T("Disconnect"), &window); actDisconnect->setEnabled(false);
  auto * tbCompare = tb->addAction(appIcon("compare"), T("Compare")); tbCompare->setToolTip(T("Compare directories: mark the files that differ (Shift+F2)"));
  auto * tbKeep = tb->addAction(appIcon("upload"), T("Keep Remote Directory up to Date")); tbKeep->setToolTip(T("Keep remote directory up to date (Ctrl+U)"));
  auto * tbSyncDirs = tb->addAction(appIcon("sync"), T("Synchronize")); tbSyncDirs->setToolTip(T("Synchronize the local directory with the remote one (Ctrl+S)"));
  withText(tbSyncDirs);
  tb->addSeparator();
  auto * tbTerminal = tb->addAction(appIcon("terminal"), T("Terminal")); tbTerminal->setToolTip(T("Open the server in a terminal (Ctrl+Shift+T)"));
  tb->addSeparator();
  auto * actSync = new QAction(appIcon("syncbrowse"), T("Sync browsing"), &window); actSync->setCheckable(true);
  auto * tbSync = tb->addAction(appIcon("syncbrowse"), T("Synchronize Browsing")); tbSync->setCheckable(true);       // (hidden with its toolbar, not in the menu)
  tbSync->setToolTip(T("Synchronized browsing: changing directory in one panel does the same in the other"));
  QObject::connect(tbSync, &QAction::toggled, actSync, &QAction::setChecked); QObject::connect(actSync, &QAction::toggled, tbSync, &QAction::setChecked);
  tb->addSeparator();
  auto * tbPrefs  = tb->addAction(appIcon("settings"), T("Preferences")); tbPrefs->setToolTip(T("Preferences"));
  auto * tbQueue  = tb->addAction(appIcon("queue"), T("Queue")); tbQueue->setCheckable(true); tbQueue->setToolTip(T("Transfer queue (%1)", keys::queue()));
  withText(tbQueue);
  tb->addSeparator();
  // the presets, as WinSCP's drop-down list: the one in use, and what it does under the list
  auto * xferLabel = new QLabel(T(" Transfer Settings ")); if (!explorer) tb->addWidget(xferLabel);
  struct PresetList : QComboBox
  {
    QMenu * menu = nullptr;
    void showPopup() override { menu->popup(mapToGlobal(QPoint(0, height()))); }
    void wheelEvent(QWheelEvent * ev) override { ev->ignore(); }
  };
  auto * xferList = new PresetList; xferList->setObjectName("transferList"); xferList->setFixedWidth(170); xferList->setFocusPolicy(Qt::NoFocus);
  auto * xferMenu = new QMenu(xferList); xferList->menu = xferMenu; if (!explorer) tb->addWidget(xferList);
  QObject::connect(xferMenu, &QMenu::aboutToShow, xferMenu, [xferMenu] { presets::fillToolbarMenu(xferMenu); });
  auto * tbLog    = new QAction(appIcon("log"), T("Log"), &window); tbLog->setCheckable(true);
  auto * actTree = new QAction(appIcon("tree"), T("Directory &tree"), &window); actTree->setCheckable(true);
  // (the Commander: at least what its toolbars need without texts, see bars.onChanged)
  window.setMinimumWidth(explorer ? 640 : 700);

  // Panels.
  auto * splitter = new QSplitter(Qt::Horizontal);
  auto * left = new FilePanel;
  auto * right = new FilePanel;
  left->setLocal();
  right->setLocal(); right->setRightSide();
  left->setFindButton(false);
  left->view()->setAlternatingRowColors(gAltColors); right->view()->setAlternatingRowColors(gAltColors);
  if (explorer) { left->setParent(&window); left->setStandIn(); right->setExplorer(); }
  if (explorer) right->setLook(static_cast<FileList::Look>(qBound(0, QSettings().value("explorer/look", 3).toInt(), 4)));
  else
  {
    splitter->addWidget(left);
    for (FilePanel * p : { left, right }) if (QSettings().value(p == left ? "view/commander/lookLeft" : "view/commander/lookRight", 3).toInt() == FileList::Thumbnails) p->setLook(FileList::Thumbnails);
  }
  splitter->addWidget(right);
  if (explorer)
  {
    QSettings s;
    if (s.contains(winKey + "tree")) right->splitter()->restoreState(s.value(winKey + "tree").toByteArray());
    right->setTreeVisible(s.value("explorer/tree", true).toBool());
    right->onTreeVisible = [](bool on) { QSettings().setValue("explorer/tree", on); };
  }
  else
  { QSettings s;
    if (s.contains("win/splitter")) splitter->restoreState(s.value("win/splitter").toByteArray());
    else splitter->setSizes({ 550, 550 }); }

  auto * central = new QWidget;
  auto * centralLay = new QVBoxLayout(central);
  centralLay->setContentsMargins(0, 0, 0, 0);
  centralLay->setSpacing(0);
  // Session tab bar (one tab per open connection); hidden until the first connect.
  // Without tabs it takes no room: an empty tab bar keeps a minimum width, and "New Tab" stood in the middle of nowhere.
  struct SessionTabs : QTabBar
  {
    void tabInserted(int i) override { QTabBar::tabInserted(i); setVisible(true); }
    void tabRemoved(int i) override { QTabBar::tabRemoved(i); setVisible(count() > 0); }
  };
  QTabBar * tabBar = new SessionTabs;
  tabBar->hide();
  tabBar->setTabsClosable(true);
  tabBar->setExpanding(false);
  tabBar->setDrawBase(false);
  tabBar->setDocumentMode(true);          // left-aligns tabs (macOS centers them otherwise)
  auto applyTabs = [tabBar] { tabBar->setElideMode(gUi.truncateTabs ? Qt::ElideRight : Qt::ElideNone); }; applyTabs();
  tabBar->setUsesScrollButtons(true); tabBar->setIconSize(QSize(16, 16));
  // icon, name, close button in this order, as in WinSCP: the macOS style centers the name, cuts it off
  // and shows the button under the mouse only
  struct TabStyle : QProxyStyle
  {
    TabStyle() : QProxyStyle("Fusion") {}
    void drawPrimitive(PrimitiveElement e, const QStyleOption * o, QPainter * p, const QWidget * w) const override
    {
      if (e != PE_IndicatorTabClose) { QProxyStyle::drawPrimitive(e, o, p, w); return; }
      p->save(); p->setRenderHint(QPainter::Antialiasing);
      const QRectF r = QRectF(o->rect.center().x() - 3.5, o->rect.center().y() - 3.5, 8, 8);
      if (o->state & State_MouseOver) { p->setPen(Qt::NoPen); p->setBrush(QColor(128, 128, 128, 70)); p->drawRoundedRect(r.adjusted(-3, -3, 3, 3), 3, 3); }
      p->setPen(QPen(o->palette.color(QPalette::WindowText), 1.3)); p->drawLine(r.topLeft(), r.bottomRight()); p->drawLine(r.topRight(), r.bottomLeft());
      p->restore();
    }
  };
  { auto * st = new TabStyle; st->setParent(tabBar); tabBar->setStyle(st); }

  auto * tabRow = new QWidget;
  auto * tabRowLay = new QHBoxLayout(tabRow);
  tabRowLay->setContentsMargins(0, 0, 0, 0); tabRowLay->setSpacing(0);
  auto * newTabBtn = new QToolButton; newTabBtn->setText(T("New Tab")); newTabBtn->setIcon(appIcon("newtab"));
  newTabBtn->setToolButtonStyle(Qt::ToolButtonTextBesideIcon); newTabBtn->setIconSize(QSize(16, 16));
  newTabBtn->setToolTip(T("New session (%1)", keys::newTab(explorer))); newTabBtn->setFocusPolicy(Qt::NoFocus);
  newTabBtn->setAutoRaise(true);
  tabRow->setStyleSheet(kFlatButtons);
  tabRowLay->addWidget(tabBar); tabRowLay->addWidget(newTabBtn); tabRowLay->addStretch(1);   // tabs + "+" to the left
  centralLay->addWidget(tabRow);
  centralLay->addWidget(splitter, 1);

  auto * commandLine = new CommandLine;       // (Commander only, off by default: Options > Command Line)
  commandLine->hide();
  centralLay->addWidget(commandLine);
  // Bottom function-key bar (the iconic WinSCP/Norton-Commander row).
  auto * fkeys = new QWidget;
  auto * fkLay = new QHBoxLayout(fkeys);
  fkLay->setContentsMargins(2, 1, 2, 1);
  fkLay->setSpacing(0);
  fkeys->setObjectName("fkeys");
  fkeys->setStyleSheet(kFlatButtons);
  central->setLayout(centralLay);
  auto * bottomDock = new BarDock("bottom", true); centralLay->addWidget(bottomDock);
  fkeys->hide();                              // WinSCP's "Hot Keys Toolbar", off by default there too (Options > Toolbars)
  window.setCentralWidget(central);

  FilePanel * active = explorer ? right : left;

  // Main status bar, like WinSCP's: messages on the left; on the right the protocol, a lock
  // when the session is encrypted and the time the session has been open.
  auto * sbLock = new QLabel; auto * sbProto = new QLabel; auto * sbTime = new QLabel;
  sbLock->setFixedSize(18, 16); sbProto->setMinimumWidth(52); sbTime->setMinimumWidth(52);
  sbProto->setAlignment(Qt::AlignCenter); sbTime->setAlignment(Qt::AlignCenter);
  // the Explorer has one status bar: the panel's line is in it
  auto * sbFiles = new QLabel(&window), * sbHidden = new QLabel(&window); sbFiles->hide(); sbHidden->hide(); sbFiles->setTextFormat(Qt::PlainText); sbHidden->setTextFormat(Qt::PlainText);
  if (explorer) { sbFiles->show(); sbHidden->show(); window.statusBar()->addWidget(sbFiles, 1); window.statusBar()->addPermanentWidget(sbHidden); }
  for (QLabel * l : { sbProto, sbLock, sbTime }) window.statusBar()->addPermanentWidget(l);
  static QString sessProtocol; static bool sessEncrypted = false; static qint64 sessLoginWall = 0;
  auto wallNow = [] { const QDateTime n = QDateTime::currentDateTime(); return n.toSecsSinceEpoch() + n.offsetFromUtc(); };
  auto showSessionStatus = [&] {
    const bool on = !sessProtocol.isEmpty();
    sbLock->setPixmap(on ? appIcon(sessEncrypted ? "lock" : "unlock").pixmap(16, 16) : QPixmap());
    sbLock->setToolTip(!on ? QString() : sessEncrypted ? T("The connection is encrypted") : T("The connection is NOT encrypted"));
    sbProto->setText(sessProtocol);
    sbTime->setText(on ? u8(panellogic::elapsedText(wallNow() - sessLoginWall)) : QString());
  };
  // Ask the engine about the active session (not while a transfer holds it).
  auto readSessionStatus = [&] {
    if (gTransferRunning.load()) return;
    if (!engine::remoteConnected()) { sessProtocol.clear(); sessEncrypted = false; sessLoginWall = 0; }
    else
    {
      const engine::SessionInformation in = engine::sessionInformation();
      sessProtocol = u8(in.protocol); sessEncrypted = in.encrypted;
      sessLoginWall = panellogic::wallSecondsSince1970(in.loginSecs);
    }
    showSessionStatus();
  };
  auto * sessTimer = new QTimer(&window);
  QObject::connect(sessTimer, &QTimer::timeout, [&] { if (!sessProtocol.isEmpty() && !engine::insideEngine()) showSessionStatus(); });
  sessTimer->start(1000);

  std::function<void()> updateTabs;            // names, colors and marks of the session tabs (set below)
  std::function<void()> updateButtons;         // which buttons of the toolbars can be used (set below)
  auto updateStatuses = [&] {
    left->updateStatus(); right->updateStatus(); if (updateTabs) updateTabs();
    if (updateButtons) updateButtons();
  };
  if (explorer)
  {
    right->onStatusLine = [&] { sbFiles->setText(right->isOff() ? QString() : right->searching() ? right->searchText() : right->statusText()); sbHidden->setText(right->statusRightText()); };
    // a message stands in front of that line: not for ever (WinSCP's notes)
    auto * note = new QTimer(&window); note->setSingleShot(true); note->setInterval(5000);
    QObject::connect(note, &QTimer::timeout, window.statusBar(), &QStatusBar::clearMessage);
    QObject::connect(window.statusBar(), &QStatusBar::messageChanged, note, [note](const QString & m) { if (m.isEmpty() || m.endsWith(QChar(0x2026))) note->stop(); else note->start(); });
  }
  // What each panel's transfer button does, and whether links can be created there.
  auto refreshPanelRoles = [&] {
    for (FilePanel * p : { left, right })
    {
      FilePanel * other = (p == left) ? right : left;
      if (!p->isRemote()) p->setTransferCaption(other->isRemote() ? T("Upload") : T("Copy"), other->isRemote() ? "upload" : "copy");
      p->setLinkEnabled(!p->isRemote() || (!gTransferRunning.load() && engine::remoteCapable(engine::Capability::SymbolicLink)));
    }
  };
  left->onStatusChanged = updateStatuses;
  right->onStatusChanged = updateStatuses;
  // The keyboard goes with the active panel: after connecting, the arrow keys still moved in the local list while Delete
  // and Copy worked on the remote one.
  auto activated = [&](FilePanel * now, FilePanel * other) {
    if (now->isStandIn()) return;               // there is only one in the Explorer
    if (explorer && (window.focusWidget() == nullptr || !window.focusWidget()->isEnabled())) now->view()->setFocus();
    active = now; now->setActive(true); other->setActive(false); updateStatuses();
    if (window.focusWidget() == other->view()) now->view()->setFocus();
  };
  left->onActivated = [&, activated] { activated(left, right); };
  right->onActivated = [&, activated] { activated(right, left); };
  static QString remoteHome = "/";
  static QString connHost, connUser; static int connPort = 22; static bool connSsh = false;  // for Open Terminal
  left->onHome  = [&] { left->navigate(u8(engine::homeDir())); };
  right->onHome = [&] { right->navigate(right->isRemote() ? remoteHome : u8(engine::homeDir())); };
  // Whether it is on belongs to the tab when its site says so (Advanced > Directories), else to the window.
  // Synchronized browsing: entering/leaving a dir in one panel mirrors to the other.
  if (!explorer)
  {
    left->onEnterDir  = [&](const QString & n) { if (actSync->isChecked()) right->enterSubdir(n); };
    left->onLeaveDir  = [&] { if (actSync->isChecked()) right->upOne(); };
    right->onEnterDir = [&](const QString & n) { if (actSync->isChecked()) left->enterSubdir(n); };
    right->onLeaveDir = [&] { if (actSync->isChecked()) left->upOne(); };
  }
  QObject::connect(actTree, &QAction::toggled, [&](bool v){ left->setTreeVisible(v); right->setTreeVisible(v); });
  left->onSwitchPanel  = [&] { right->view()->setFocus(); };
  right->onSwitchPanel = [&] { if (!explorer) left->view()->setFocus(); else if (right->treeVisible()) right->tree()->setFocus(); };

  // Session log dock (see what the engine does — invaluable for testing).
  auto * logDock = new QDockWidget(T("Session log"), &window);
  auto * logView = new QPlainTextEdit; logView->setReadOnly(true);
  logView->setMaximumBlockCount(2000);
  logDock->setWidget(logView);
  window.addDockWidget(Qt::BottomDockWidgetArea, logDock);
  logDock->hide();
  auto log = [&](const QString & s) { logView->appendPlainText(s); engine::logLine("[ui] " + s8(s)); };

  // Transfer queue dock (WinSCP-style): a list of transfers with live progress. Processed
  // sequentially on the UI thread (processEvents keeps it responsive) — visible like WinSCP's queue.
  auto * queueDock = new QDockWidget(T("Queue"), &window);
  auto * queueWidget = new QWidget;
  auto * queueLay = new QVBoxLayout(queueWidget);
  queueLay->setContentsMargins(0, 0, 0, 0); queueLay->setSpacing(2);
  auto * queueBar = new QWidget; auto * queueBtns = new QHBoxLayout(queueBar); queueBtns->setContentsMargins(3, 2, 3, 0); queueBtns->setSpacing(2);
  // icons only, in WinSCP's order
  auto queueButton = [&](const char * icon, const QString & text) {
    auto * b = new QToolButton; b->setIcon(appIcon(icon)); b->setIconSize(QSize(16, 16)); b->setText(text); b->setToolTip(text);
    b->setAutoRaise(true); b->setFocusPolicy(Qt::NoFocus); queueBtns->addWidget(b); return b;
  };
  auto queueSep = [&] { auto * f = new QFrame; f->setFrameShape(QFrame::VLine); f->setFrameShadow(QFrame::Sunken); f->setFixedHeight(18); queueBtns->addWidget(f); };
  auto * cbProcess = queueButton("queueon", T("Process Queue: start waiting transfers automatically")); cbProcess->setCheckable(true); cbProcess->setChecked(true);
  queueSep();
  auto * btnExecute = queueButton("play", T("Execute Now")); auto * btnSuspend = queueButton("pause", T("Suspend")); auto * btnResume = queueButton("goto", T("Resume"));
  auto * btnCancel = queueButton("delete", T("Cancel")); btnCancel->setEnabled(false);
  queueSep();
  auto * btnUp = queueButton("up", T("Move Up")); auto * btnDown = queueButton("down", T("Move Down"));
  queueSep();
  auto * btnClear = queueButton("queueclear", T("Delete All Completed"));
  queueBtns->addStretch(1);
  queueWidget->setStyleSheet(kFlatButtons);
  auto * queueView = new QTableView;
  queueView->setSelectionBehavior(QAbstractItemView::SelectRows);
  queueView->setSelectionMode(QAbstractItemView::ExtendedSelection);
  auto * queueModel = new QStandardItemModel(0, 7, &window);
  queueModel->setHorizontalHeaderLabels({ T("Operation"), T("Source"), T("Destination"), T("Transferred"), T("Time"), T("Speed"), T("Progress") });
  queueView->setModel(queueModel);
  queueView->verticalHeader()->setVisible(false);
  queueView->verticalHeader()->setDefaultSectionSize(20);   // compact rows (match the panels)
  queueView->setShowGrid(false); queueView->setTextElideMode(Qt::ElideMiddle); queueView->setWordWrap(false);    // the file name stays visible
  queueView->horizontalHeader()->setDefaultAlignment(Qt::AlignLeft | Qt::AlignVCenter);
  queueView->setEditTriggers(QAbstractItemView::NoEditTriggers);
  queueView->horizontalHeader()->setStretchLastSection(true);
  // (the first column is as wide as its longest word, with the icon)
  auto resetQueueColumns = [queueView] { const int w[] = { 80, 250, 250, 90, 80, 80 }; for (int i = 0; i < 6; ++i) queueView->setColumnWidth(i, columnFor(queueView, queueView->model()->headerData(i, Qt::Horizontal).toString(), w[i]));
    for (const char * op : { TN("Upload"), TN("Download"), TN("Move"), TN("Copy"), TN("Edit-upload") }) queueView->setColumnWidth(0, qMax(queueView->columnWidth(0), queueView->fontMetrics().horizontalAdvance(T(op)) + 44)); };
  resetQueueColumns();
  // WinSCP's File List: the files of the item in focus
  auto * queueFiles = new QTreeWidget; queueFiles->setHeaderHidden(true); queueFiles->setRootIsDecorated(false); queueFiles->setUniformRowHeights(true); queueFiles->setFont(denseFont(queueFiles->font()));
  auto * queueSplit = new QSplitter(Qt::Vertical); queueSplit->addWidget(queueView); queueSplit->addWidget(queueFiles); queueSplit->setSizes({ 160, 90 });
  queueFiles->setVisible(QSettings().value("queue/fileList", false).toBool());
  queueLay->addWidget(queueBar); queueBar->setVisible(QSettings().value("queue/toolbar", true).toBool()); queueLay->addWidget(queueSplit);
  queueDock->setWidget(queueWidget);
  window.addDockWidget(Qt::BottomDockWidgetArea, queueDock);
  queueDock->setVisible(gUi.queueView == UiOptions::QueueShow);
  auto showQueue = [queueDock] { if (gUi.queueView != UiOptions::QueueHide) queueDock->show(); };     // when transfers start (Preferences > Transfer > Background)
  // WinSCP's "Beep when work finishes, if it lasted more than"
  auto operationComplete = [](qint64 ms) {
    if (!gUi.beep || ms <= gUi.beepAfter * Q_INT64_C(1000)) return;
    if (uiScripted()) { fprintf(stdout, "[beep]\n"); fflush(stdout); } else QApplication::beep();
  };

  auto fmtSpeed = [](qint64 cps) -> QString { return cps > 0 ? u8(engine::formatSize(cps)) + "/s" : QString(); };
  auto fmtEta = [](qint64 secs) -> QString {
    if (secs <= 0) return QString();
    return QString::asprintf("%lld:%02lld:%02lld", (long long)(secs / 3600), (long long)(secs / 60 % 60), (long long)(secs % 60));
  };
  // A row is known by its id: positive ids are the engine's queue items (engine::QueueItem), negative
  // ones what else shows here (local copies, uploads of the editor, size calculations).
  static QHash<int, QStandardItem *> queueRows;
  static int nextOtherRow = -1;
  static QElapsedTimer queueAge; queueAge.start();
  static QueueRun queueRun;                              // for the Dock icon and the notification
  // What the row stands for is kept beside the texts: its id, status, size, percent (first item), file name.
  enum { QIdRole = Qt::UserRole, QStatusRole, QSizeRole, QPercentRole, QNameRole, QEndedRole };     // QEndedRole: when it completed
  auto showProgress = [&](QStandardItem * first) {
    const int row = first->row(), pct = first->data(QPercentRole).toInt();
    const QString st = first->data(QStatusRole).toString();
    const qint64 size = first->data(QSizeRole).toLongLong();
    // WinSCP's words
    const QString text = st == "queued" ? T("Waiting\xE2\x80\xA6") : st == "connecting" ? T("Connecting\xE2\x80\xA6") : st == "suspended" ? T("Suspended") : st == "question" ? T("Query") : st == "done" ? T("Completed")
                       : st.startsWith("failed") ? T("Error") + st.mid(6) : st == "cancelled" ? T("Cancelled") : st.startsWith("skipped") ? T("Skipped") + st.mid(7) : QString("%1%").arg(pct);
    auto put = [&](int c, const QString & t) { if (QStandardItem * it = queueModel->item(row, c); it->text() != t) it->setText(t); };
    put(6, text); queueModel->item(row, 6)->setToolTip(st.startsWith("failed") || st.startsWith("skipped") ? plainTip(text) : QString());
    if (st == "done" || st.startsWith("failed") || st == "cancelled" || st.startsWith("skipped")) { put(4, QString()); put(5, QString()); }
    if (size > 0) put(3, u8(engine::formatPanelSize(st == "done" ? size : size * pct / 100)));
    // (no value for "the normal color": an empty brush is black, unreadable in dark mode)
    const QVariant dim = st == "done" ? QVariant(QBrush(QApplication::palette().color(QPalette::Disabled, QPalette::Text))) : QVariant();
    for (int c = 0; c < queueModel->columnCount(); ++c)
      if (QStandardItem * it = queueModel->item(row, c); it->data(Qt::ForegroundRole) != dim) it->setData(dim, Qt::ForegroundRole);
  };
  auto queueCaption = [&] {                   // "Queue (2)": what is not finished
    int n = 0;
    for (int r = 0; r < queueModel->rowCount(); ++r)
      if (const QString st = queueModel->item(r, 0)->data(QStatusRole).toString(); st != "done" && st != "cancelled" && !st.startsWith("failed") && !st.startsWith("skipped")) ++n;
    const QString t = n > 0 ? T("Queue (%1)", n) : T("Queue");
    if (queueDock->windowTitle() != t) queueDock->setWindowTitle(t);
  };
  auto queueAdd = [&](const QString & op, const QString & source, const QString & destination, qint64 size, int id = 0) -> int {
    QList<QStandardItem *> row;
    row << new QStandardItem(appIcon(op == "Upload" ? "upload" : op == "Download" ? "download" : op == "Move" ? "move" : op == "Delete" ? "delete" : "copy"), T(op))
        << new QStandardItem(source) << new QStandardItem(destination)
        << new QStandardItem() << new QStandardItem() << new QStandardItem() << new QStandardItem();
    for (int c = 3; c <= 5; ++c) row[c]->setTextAlignment(Qt::AlignRight | Qt::AlignVCenter);
    row[1]->setToolTip(plainTip(source)); row[2]->setToolTip(plainTip(destination));
    if (id == 0) id = nextOtherRow--;
    row[0]->setData(id, QIdRole); row[0]->setData("queued", QStatusRole); row[0]->setData(size, QSizeRole); row[0]->setData(0, QPercentRole);
    row[0]->setData(source.section('/', -1), QNameRole);
    queueRows.insert(id, row[0]);
    // (what an editor saves is not a transfer to be told of)
    queueRun.add(id, op == "Upload" || op == "Download" || op == "Move" || op == "Copy");
    queueModel->appendRow(row);
    showProgress(row[0]); queueCaption();
    return id;
  };
  auto queueCell = [&](int id, int c, const QString & v) {
    QStandardItem * first = queueRows.value(id);
    if (QStandardItem * it = first ? queueModel->item(first->row(), c) : nullptr; it != nullptr && it->text() != v) it->setText(v);
  };
  auto queuePercent = [&](int id, int percent) { queueRun.progress(id, percent); if (QStandardItem * f = queueRows.value(id)) { f->setData(percent, QPercentRole); showProgress(f); } };
  auto queueStatus = [&](int id, const QString & s) {
    queueRun.state(id, s == "done" ? QueueRun::Done : s.startsWith("failed") ? QueueRun::Failed : s == "cancelled" ? QueueRun::Cancelled : s.startsWith("skipped") ? QueueRun::Skipped : QueueRun::Unfinished);
    if (QStandardItem * f = queueRows.value(id)) { f->setData(s, QStatusRole); f->setData(s == "done" || s == "cancelled" || s.startsWith("skipped") ? QVariant(queueAge.elapsed()) : QVariant(), QEndedRole); if (s == "done") f->setData(100, QPercentRole); showProgress(f); queueCaption(); } };

  // The Dock icon or launcher entry while transfers run, and WinSCP's "Transfer queue is empty." when they have
  // ended - unless the user is looking.
  static int testActive = -1;                            // scripted runs: is FreeSCP the active application?
  static QString desktopShown = "nothing";
  if (!uiScripted() || !qEnvironmentVariableIsEmpty("FREESCP_TEST_DBUS"))
    desktopstatus::install([&] {
      if (window.isMinimized()) window.showNormal();
      window.raise(); window.activateWindow();
      queueDock->show();
      if (uiScripted()) { fprintf(stdout, "[notification] clicked\n"); fflush(stdout); }
    });
  QObject::connect(&app, &QGuiApplication::applicationStateChanged, &window, [](Qt::ApplicationState st) { if (st == Qt::ApplicationActive && !uiScripted()) desktopstatus::withdraw(); });
  auto updateDesktop = [&] {
    static QElapsedTimer running, empty;                 // since when
    auto show = [](int n, int percent) {
      desktopShown = n > 0 ? QString("%1 at %2%").arg(n).arg(percent) : QString("nothing");
      if (!uiScripted() || !qEnvironmentVariableIsEmpty("FREESCP_TEST_DBUS")) desktopstatus::progress(n, percent);
    };
    if (queueRun.items.empty()) { running.invalidate(); return; }
    if (!running.isValid()) running.start();
    if (const int n = queueRun.unfinished(); n > 0)
    {
      empty.invalidate();
      if (running.elapsed() > 1000) show(n, queueRun.percent());    // not for a moment
      return;
    }
    show(0, 100);
    if (!empty.isValid()) empty.start();
    if (empty.elapsed() < 1000) return;                  // files dropped one after the other
    const QString text = u8(queueRun.summary([](const char * english, int n) { return s8(T(english, n)); }));
    if (!text.isEmpty()) operationComplete(running.elapsed() - empty.elapsed());
    queueRun.items.clear(); running.invalidate(); empty.invalidate();
    const bool looking = testActive >= 0 ? testActive == 1 : uiScripted() || QGuiApplication::applicationState() == Qt::ApplicationActive;
    if (text.isEmpty() || looking || !gNotifications) return;
    if (uiScripted()) { fprintf(stdout, "[notification] Transfer queue is empty. | %s\n", text.toUtf8().constData()); fflush(stdout); }
    if (!uiScripted() || !qEnvironmentVariableIsEmpty("FREESCP_TEST_DBUS")) desktopstatus::notify(T("Transfer queue is empty."), text);
  };

  // Single-file upload that shows in the transfer queue (used by editor save + edit-and-watch).
  // Runs on a worker so the UI stays responsive; refreshes the remote panel on success.
  auto enqueueUpload = [&](const QString & localPath, const QString & remoteDir, const QString & opName, const std::function<void(bool, const QString &)> & ended = nullptr, bool text = false) {
    showQueue();
    int row = queueAdd(opName, localPath, remoteDir, QFileInfo(localPath).size());
    queueStatus(row, "active");
    std::string lp = s8(localPath), rd = s8(remoteDir);
    std::thread([&, row, lp, rd, ended, text]{
      engine::TransferSettings how; how.mode = text ? 1 : 0;
      std::string err; bool ok = engine::uploadToRemote(lp, rd, &err, true, &how);   // editor save: this exact file, as is
      QMetaObject::invokeMethod(&window, [&, row, ok, err, lp, ended]{ afterEngine(&window, [&, row, ok, err, lp, ended]{
        queueStatus(row, ok ? "done" : ("failed: " + u8(err)));
        if (ok) { queuePercent(row, 100); window.statusBar()->showMessage(T("Uploaded %1", QFileInfo(u8(lp)).fileName())); if (right->isRemote()) right->refresh(); }
        else window.statusBar()->showMessage(T("Upload failed: %1", u8(err)));
        if (ended) ended(ok, u8(err));
      }); }, Qt::QueuedConnection);
    }).detach();
  };

  // Cancel flag of a job that runs outside the queue (Cancel button -> sink returns true -> engine aborts).
  auto currentCancel = std::make_shared<std::shared_ptr<std::atomic<bool>>>();
  static QHash<int, engine::QueueItem> queueState;       // the engine's items as last seen
  auto queueSelection = [&]() {
    QList<int> ids;
    for (const QModelIndex & ix : queueView->selectionModel()->selectedRows()) ids << queueModel->item(ix.row(), 0)->data(Qt::UserRole).toInt();
    return ids;
  };
  auto anySelected = [&](std::initializer_list<engine::QueueItem::State> states) {
    for (int id : queueSelection())
      if (queueState.contains(id)) for (auto s : states) if (queueState[id].state == s) return true;
    return false;
  };
  // Local files being deleted in the background ("Proceed in Background"): the id of the row, and what stops it
  struct Erasing { std::shared_ptr<std::atomic<bool>> stop; std::thread thread; };
  static std::map<int, Erasing> erasing;
  auto syncQueueButtons = [&] {
    typedef engine::QueueItem Q;
    btnExecute->setEnabled(anySelected({ Q::Waiting }));
    btnUp->setEnabled(anySelected({ Q::Waiting })); btnDown->setEnabled(btnUp->isEnabled());
    btnSuspend->setEnabled(anySelected({ Q::Active })); btnResume->setEnabled(anySelected({ Q::Suspended }));
    // nothing selected: Cancel is for everything that runs or waits, as it was before the queue had single items
    btnCancel->setEnabled(gTransferRunning.load() || (!erasing.empty() && (queueSelection().isEmpty() || erasing.count(queueSelection().first()) != 0)) || (queueSelection().isEmpty() ? engine::queueBusy() : anySelected({ Q::Waiting, Q::Connecting, Q::Active, Q::Suspended, Q::Question })));
  };
  QObject::connect(queueView->selectionModel(), &QItemSelectionModel::selectionChanged, &window, syncQueueButtons);
  auto cancelTransfers = [&, currentCancel] {
    QList<int> ids = queueSelection();
    const bool all = ids.isEmpty();
    if (all) ids = queueState.keys();
    for (int id : ids) engine::queueCancel(id);
    for (auto & e : erasing) if (all || ids.contains(e.first)) *e.second.stop = true;
    bool other = all; for (int id : ids) other = other || (id < 0 && erasing.count(id) == 0);
    if (other && *currentCancel) (*currentCancel)->store(true);
    window.statusBar()->showMessage(T("Cancelling\xE2\x80\xA6"));
  };
  QObject::connect(btnCancel, &QToolButton::clicked, &window, cancelTransfers);
  QObject::connect(btnSuspend, &QToolButton::clicked, &window, [&] { for (int id : queueSelection()) engine::queueSuspend(id); });
  QObject::connect(btnResume, &QToolButton::clicked, &window, [&] { for (int id : queueSelection()) engine::queueResume(id); });
  QObject::connect(btnExecute, &QToolButton::clicked, &window, [&] { for (int id : queueSelection()) engine::queueExecute(id); });
  auto moveInQueue = [&](bool up) {
    QList<int> ids = queueSelection();
    std::sort(ids.begin(), ids.end(), [&](int a, int b) { return (queueRows[a]->row() < queueRows[b]->row()) == up; });   // the first one leads
    for (int id : ids) if (!engine::queueMove(id, up)) break;
  };
  QObject::connect(btnUp, &QToolButton::clicked, &window, [&, moveInQueue] { moveInQueue(true); });
  QObject::connect(btnDown, &QToolButton::clicked, &window, [&, moveInQueue] { moveInQueue(false); });
  QObject::connect(cbProcess, &QToolButton::toggled, &window, [](bool on) { engine::setQueueEnabled(on); });
  engine::setQueueLimit(gParallelMax);
  auto dropQueueRow = [&](int r) {
    const int id = queueModel->item(r, 0)->data(Qt::UserRole).toInt();
    if (id > 0) engine::queueRemove(id);
    queueState.remove(id); queueRows.remove(id); queueModel->removeRow(r);
    if (queueModel->rowCount() == 0 && gUi.queueView == UiOptions::QueueHideWhenEmpty) queueDock->hide();
  };
  QObject::connect(btnClear, &QToolButton::clicked, [&, dropQueueRow]{
    for (int r = queueModel->rowCount() - 1; r >= 0; --r) {
      const QString st = queueModel->item(r, 0)->data(QStatusRole).toString();
      if (st == "done" || st.startsWith("failed") || st.startsWith("cancelled") || st.startsWith("skipped")) dropQueueRow(r);
    }
  });
  // "Display completed transfers in queue for". Not the failed ones (WinSCP drops them, too): the message about them says to look here.
  auto dropOldRows = [&, dropQueueRow] {
    if (gUi.queueKeep < 0) return;
    for (int r = queueModel->rowCount() - 1; r >= 0; --r)
      if (const QVariant ended = queueModel->item(r, 0)->data(QEndedRole); ended.isValid() && queueAge.elapsed() - ended.toLongLong() >= gUi.queueKeep * Q_INT64_C(1000)) dropQueueRow(r);
  };
  static std::function<void(QMenu *)> fillQueueMenu;     // Once Empty and Options (set below)
  static std::function<void(int)> showQuery;             // the question an item waits for (set below)
  queueView->setContextMenuPolicy(Qt::CustomContextMenu);
  auto fillQueueCommands = [&, cancelTransfers](QMenu & menu) {
    typedef engine::QueueItem Q;
    syncQueueButtons();
    auto add = [&](const QString & text, QToolButton * b) { menu.addAction(text, [b] { b->click(); })->setEnabled(b->isEnabled()); };
    for (int id : queueSelection()) if (queueState.value(id).state == Q::Question)
    { menu.addAction(T("&Show Query"), [id] { if (showQuery) showQuery(id); }); menu.addSeparator(); break; }
    add(T("&Execute Now"), btnExecute); add(T("&Suspend"), btnSuspend); add(T("&Resume"), btnResume);
    menu.addAction(T("&Cancel"), cancelTransfers)->setEnabled((!queueSelection().isEmpty() && erasing.count(queueSelection().first()) != 0) || anySelected({ Q::Waiting, Q::Connecting, Q::Active, Q::Suspended, Q::Question }));
    queuespeed::fillMenu(menu, queueSelection());
    menu.addSeparator(); add(T("Move &Up"), btnUp); add(T("Move &Down"), btnDown); menu.addSeparator();
    auto * process = menu.addAction(T("&Process Queue")); process->setCheckable(true); process->setChecked(cbProcess->isChecked());
    QObject::connect(process, &QAction::toggled, cbProcess, &QToolButton::setChecked);
    auto each = [](Q::State s, bool (*f)(int)) { for (const Q & q : queueState) if (q.state == s) f(q.id); };
    auto any = [](Q::State s) { return std::any_of(queueState.cbegin(), queueState.cend(), [s](const Q & q) { return q.state == s; }); };
    menu.addAction(T("Suspend &All"), [each] { each(Q::Active, engine::queueSuspend); })->setEnabled(any(Q::Active));
    menu.addAction(T("Resume A&ll"), [each] { each(Q::Suspended, engine::queueResume); })->setEnabled(any(Q::Suspended));
    bool ended = false;
    for (int i = 0; i < queueModel->rowCount(); ++i)
    { const QString st = queueModel->item(i, 0)->data(QStatusRole).toString(); ended = ended || st == "done" || st.startsWith("failed") || st.startsWith("cancelled") || st.startsWith("skipped"); }
    menu.addAction(T("Delete All C&ompleted"), [&] { btnClear->click(); })->setEnabled(ended);
  };
  QObject::connect(queueView, &QWidget::customContextMenuRequested, &window, [&, fillQueueCommands](const QPoint & pos) {
    QMenu menu; fillQueueCommands(menu);
    menu.addSeparator(); if (fillQueueMenu) fillQueueMenu(&menu);
    menu.exec(queueView->viewport()->mapToGlobal(pos));
  });

  static engine::ConnectOptions connOpts;   // the active session's options (Open Terminal, copy URL)
  static QHash<int, QString> lostTabs;      // sessions found lost while in the background: id -> why
  // Opens (or reopens) a session with the Connecting window up - WinSCP's Authenticate form: the
  // steps of the login, the time taken, Cancel. Test hooks: WINSCP_CONNECT_CANCEL_MS=<ms> presses
  // Cancel after that long; with WINSCP_DIALOG_SHOTS the window is saved as connecting.png when the
  // login ends.
  // The account has a new password on the server: what is stored with the site follows. Returns what the user has to know.
  auto passwordChanged = [&](const engine::ConnectOptions & o, const std::string & password) -> QString {
    const PasswordUpdate u = updateSitePassword(o, password);
    log(QString("The password of %1@%2 has been changed%3").arg(u8(o.user), u8(o.host), u == PasswordUpdate::Stored ? ", also in the site \"" + u8(o.siteName) + "\"." : "."));
    if (u != PasswordUpdate::Failed) return QString();
    return T("The password was changed on the server, but the new one could not be stored with the site \"%1\" (master password / keychain). "
                   "The site still has the former one: enter the new one there (Login > Edit).", u8(o.siteName));
  };
  auto connectShowing = [&](const engine::ConnectOptions & o, bool reopen) -> engine::ConnectResult {
    ConnectWindow cw(&window, QString("%1@%2").arg(u8(o.user), u8(o.host)), [] { engine::cancelConnect(); });
    engine::setInformationCallback([&cw](const std::string & step) { cw.addStep(u8(step)); });
    gConnectWindow = &cw;
    cw.show();
    const int cancelMs = qEnvironmentVariableIntValue("WINSCP_CONNECT_CANCEL_MS");
    if (cancelMs > 0) QTimer::singleShot(cancelMs, &cw, [&cw] { cw.cancel(); });
    QApplication::processEvents();
    // FREESCP_LOCALNET (scripted runs, see localnetwork.cpp): the first attempt fails as macOS makes it fail
    static const bool localNetTest = uiScripted() && !qEnvironmentVariableIsEmpty("FREESCP_LOCALNET");
    engine::ConnectResult r;
    if (localNetTest) r.error = "Network error: No route to host.";
    else r = reopen ? engine::reconnect() : engine::connect(o);
    if (!r.ok && !r.cancelled && localnetwork::applies())
    {
      // Did macOS refuse the local network, or is it still asking? Wait for the answer and connect
      // then. The way out of this Mac is the proxy, the jump host or the server itself.
      const bool viaProxy = o.proxyMethod != 0 && !o.proxyHost.empty(), viaTunnel = !o.tunnelHost.empty();
      const localnetwork::Probe probe(viaProxy ? o.proxyHost : viaTunnel ? o.tunnelHost : o.host,
                                      viaProxy ? o.proxyPort : viaTunnel ? o.tunnelPort : o.port);
      auto waitWhile = [&](localnetwork::Access a, int ms) {
        QElapsedTimer t; t.start();
        while (probe.access() == a && !cw.cancelled() && t.elapsed() < ms)
        { QEventLoop l; QTimer::singleShot(50, &l, &QEventLoop::quit); l.exec(); }
      };
      waitWhile(localnetwork::Access::Unknown, 1000);
      if (probe.access() == localnetwork::Access::Denied)
      {
        cw.addStep(T("Waiting for macOS to allow access to the local network\xE2\x80\xA6"));
        waitWhile(localnetwork::Access::Denied, qEnvironmentVariableIsEmpty("FREESCP_LOCALNET_WAIT") ? 30000 : qEnvironmentVariableIntValue("FREESCP_LOCALNET_WAIT"));
        if (!cw.cancelled() && probe.access() == localnetwork::Access::Allowed) r = reopen ? engine::reconnect() : engine::connect(o);
        else if (!cw.cancelled()) r.error += s8("\n\n" + T("macOS does not let FreeSCP access the local network. Turn it on in System Settings > "
                                             "Privacy & Security > Local Network, then connect again."));
      }
      if (!r.ok && cw.cancelled()) r.cancelled = true;
    }
    if (r.ok && o.commandsUnseen && !o.siteName.empty()) confirmSiteCommands(u8(o.siteName), o);     // the user has said yes to them
    if (!r.newPassword.empty())                  // it had expired
    {
      const QString note = passwordChanged(o, r.newPassword);
      if (!note.isEmpty()) appWarning(&cw, T("New password"), note);
    }
    const QString shots = qEnvironmentVariable("WINSCP_DIALOG_SHOTS");
    if (!shots.isEmpty()) cw.grab().save(shots + "/connecting.png");
    gConnectWindow = nullptr;
    engine::setInformationCallback(nullptr);
    cw.hide();
    return r;
  };
  // A lost connection (dropped by the server or the network, a laptop that slept): WinSCP's error
  // with "Reconnect", which presses itself after a few seconds (Preferences > Endurance, "if it breaks
  // while idle") and is offered again while reconnecting fails (for "Keep reconnecting for", or
  // until OK). The session reopens in the same tab, back in the directory the panel was showing.
  static bool reconnecting = false;
  auto offerReconnect = [&](const QString & reason, const QString & dir = QString()) -> bool {
    if (reconnecting || gTransferRunning.load() || !engine::sessionLost()) return false;
    reconnecting = true;
    engine::acknowledgeLost();                 // offered once: the upkeep timer does not offer it again
    bool ok = false;
    QString why = !reason.isEmpty() ? reason : u8(engine::sessionLostReason());
    log("The connection to the server was lost." + (why.isEmpty() ? QString() : " " + why));
    QElapsedTimer since; since.start();
    const QString where = dir.isEmpty() ? right->path() : dir;   // dir: a tab's own directory
    for (;;)
    {
      QueryView q;
      q.title = T("Error"); q.icon = QMessageBox::Critical;
      q.mainInstruction = T("The connection to the server was lost.");
      q.message = why;
      q.buttons = QStringList{ T("Reconnect"), T("OK") };
      q.cancelIndex = 1;
      const bool keepTrying = (gReopenTimeoutMs == 0) || (since.elapsed() < gReopenTimeoutMs);
      if (gReopenAutoIdleMs > 0 && keepTrying) { q.timeoutMs = gReopenAutoIdleMs; q.timeoutIndex = 0; }
      else q.defaultIndex = 1;   // no countdown: Enter leaves the session disconnected
      const int answer = askQuery(&window, q);   // -3: the countdown ran out = "Reconnect" pressed by itself
      if ((answer != 0) && !(answer == -3 && q.timeoutIndex == 0)) { window.statusBar()->showMessage(T("Disconnected")); break; }
      window.statusBar()->showMessage(T("Reconnecting\xE2\x80\xA6"));
      const engine::ConnectResult cr = connectShowing(connOpts, true);
      if (cr.ok)
      {
        log("Reconnected. Remote directory: " + u8(cr.currentDir));
        lostTabs.remove(engine::shownSessionId()); updateTabs();
        readSessionStatus(); refreshPanelRoles();
        if (dir.isEmpty() && !where.isEmpty()) right->refresh();      // the same listing: what is selected stays selected
        else right->navigate(where.isEmpty() ? u8(cr.currentDir) : where);
        window.statusBar()->showMessage(T("Reconnected"));
        ok = true;
        break;
      }
      log("Reconnect FAILED: " + u8(cr.error));
      if (cr.cancelled) { window.statusBar()->showMessage(T("Disconnected")); break; }
      why = u8(cr.error);
    }
    reconnecting = false;
    return ok;
  };

  // The engine's upkeep of the sessions while the application is idle (WinSCP runs TTerminal::Idle
  // from its idle handler): keepalives, and noticing a connection that was closed meanwhile. A lost
  // active session gets the Reconnect error at once; a lost session in another tab is marked and
  // offered again when its tab is opened. WINSCP_IDLE_MS changes the period (tests).
  auto * idleTimer = new QTimer(&window);
  QObject::connect(idleTimer, &QTimer::timeout, &window, [&] {
    if (engine::insideEngine() || gTransferRunning.load() || reconnecting || QApplication::activeModalWidget() != nullptr) return;
    for (const engine::LostSession & l : engine::idle())
    {
      if (l.active && gUi.silentDisconnect)
      {
        // Preferences > Window: no message. The tab says it; Reconnect Session is in its menu, and what needs the server offers it, too.
        engine::acknowledgeLost();
        lostTabs[engine::shownSessionId()] = T("The connection to the server was lost.") + (l.reason.empty() ? QString() : "\n" + u8(l.reason));
        updateTabs(); readSessionStatus();
        window.statusBar()->showMessage(T("The connection to the server was lost.")); log("The connection to the server was lost. " + u8(l.reason));
        continue;
      }
      if (l.active) { QTimer::singleShot(0, &window, [&, l] { afterEngine(&window, [&, l] { offerReconnect(u8(l.reason)); }); }); continue; }
      if (l.index >= 0 && l.index < tabBar->count())
      {
        lostTabs[engine::sessionIdAt(l.index)] = T("The connection to the server was lost.") + (l.reason.empty() ? QString() : "\n" + u8(l.reason));
        updateTabs();
        log(QString("Session %1: the connection to the server was lost.").arg(tabBar->tabText(l.index)));
      }
    }
  });
  idleTimer->start(qEnvironmentVariableIsEmpty("WINSCP_IDLE_MS") ? 1000 : qMax(50, qEnvironmentVariableIntValue("WINSCP_IDLE_MS")));

  auto busy = [&]() -> bool {
    if (gTransferRunning.load()) { window.statusBar()->showMessage(T("Transfer in progress\xE2\x80\xA6 please wait")); return true; }
    return false;
  };

  // Background transfer: runs the batch on a worker thread (UI never freezes); the queue dock updates
  // live with %/speed/time-left (marshaled to the UI thread). Cancel aborts via the engine progress
  // sink. Single-connection/non-thread-safe engine -> serialized by the bridge mutex + gTransferRunning
  // gating remote UI actions for the batch (local browsing stays responsive).
  // Overwrite confirmation: returns the names to transfer (all, or non-existing on Skip) or empty on
  // Cancel. Honors the Preferences "Confirm overwrites" toggle.
  // `dir`: the directory they go to, if it is not the one the panel shows (files dropped on a folder).
  auto confirmOverwrite = [&](FilePanel * dest, QStringList files, const QString & dir = QString()) -> QStringList {
    if (!gConfirmOverwrite) return files;
    const bool elsewhere = !dir.isEmpty() && dir != dest->path();
    QSet<QString> there;
    if (elsewhere)
    {
      std::string err;
      const std::vector<engine::DirEntry> l = dest->isRemote() ? engine::listRemoteDir(s8(dir), &err) : engine::listLocalDir(s8(dir));
      if (dest->isRemote()) { std::string back; engine::listRemoteDir(s8(dest->path()), &back); }     // the session's directory stays the panel's
      if (!err.empty()) { appMessage(&window, T("Transfer"), T("The folder cannot be read, nothing was transferred.\n\n%1", u8(err))); return QStringList(); }
      for (const engine::DirEntry & e : l) there.insert(u8(e.name));
    }
    auto contains = [&](const QString & f) { return elsewhere ? there.contains(f) : dest->contains(f); };
    QStringList existing; for (const QString & f : files) if (contains(f)) existing << f;
    if (existing.isEmpty()) return files;
    QMessageBox box(&window); box.setIcon(QMessageBox::Question); box.setWindowTitle(T("Confirm overwrite"));
    box.setText(T("%1 of %2 item(s) already exist in %3.", existing.size(), files.size(), elsewhere ? dir : dest->path()));
    box.setTextFormat(Qt::PlainText); if (existing.size() <= 10) setPlainInformativeText(box, existing.join("\n"));
    auto * over = box.addButton(T("Overwrite"), QMessageBox::AcceptRole);
    auto * skip = box.addButton(T("Skip existing"), QMessageBox::ActionRole);
    box.addButton(QMessageBox::Cancel);
    box.exec();
    if (box.clickedButton() == over) return files;
    if (box.clickedButton() == skip) { QStringList keep; for (const QString & f : files) if (!contains(f)) keep << f; return keep; }
    return QStringList();
  };

  // Transfers in the engine's queue (engine::queueAdd): they run over connections of their own, so the
  // panels, the tabs and everything else stay usable meanwhile. What was started together:
  struct TransferBatch
  {
    FilePanel * from = nullptr, * to = nullptr;      // `from` is null for files dropped from outside
    QString fromDir, toDir;
    int session = 0, total = 0, ok = 0, ended = 0, skipped = 0, drag = 0;
    bool upload = false, move = false, changed = false, remove = false, cancelled = false;
    qint64 refreshed = 0;
    QString error;
  };
  static QHash<int, std::shared_ptr<TransferBatch>> batchOf;   // by queue id, until the item has ended
  static QList<std::shared_ptr<TransferBatch>> batches;
  static QElapsedTimer queueClock; queueClock.start();
  static std::function<void()> savesPolled;                    // the uploads of files edited outside (set below)
  // Remote files dragged to another application. Each is downloaded into a directory of its own (`staging`) and moved to
  // where it was dropped when it is complete.
  struct DragExport
  {
    std::shared_ptr<int> drag;                       // engine::dragPrepare
    QString name, remoteDir, dir, as, staging;       // to be `as` in `dir`
    int session = 0;
    bool directory = false, handover = false;        // handover: a copy for a drag to come (below)
    dragout::Done done;
  };
  static QHash<int, std::shared_ptr<DragExport>> exports;      // by queue id
  static QList<std::shared_ptr<DragExport>> exportsWaiting;    // for the session itself (no queue: one-time codes)
  static QSet<QString> stagings;                               // removed for good when leaving
  auto dropStaging = [&window](const QString & dir) {
    dragfiles::discard(s8(dir));
    // a transfer that was cut off may still write there for a moment
    QTimer::singleShot(5000, &window, [dir] { dragfiles::discard(s8(dir)); stagings.remove(dir); });
  };
  // The download has ended. Returns what went wrong, "" = it is in its place (or was cancelled).
  auto endExport = [&, dropStaging](const DragExport & x, bool ok, bool cancelled, QString error) -> QString {
    const std::string got = dragfiles::arrived(s8(x.staging)), dir = s8(x.dir);
    std::string why;
    bool placed = false;
    if (ok && got.empty()) error = T("Nothing was transferred: it is a link to a directory, or the transfer settings exclude it.");
    else if (ok)
    {
      const QString as = u8(dragfiles::place(got, dir, s8(x.as), why));
      if (as.isEmpty()) error = T("Cannot write to %1: %2", x.dir, u8(why));
      else
      {
        error.clear();
        placed = as == x.as;                         // something else took the name meanwhile: whoever waits must not read that
        log(QString("Dragged out: %1/%2").arg(x.dir, as));
      }
    }
    else if (!cancelled && x.directory && dragfiles::holdsFiles(got))
    {
      // what there is of a directory is worth keeping, but must not look like all of it
      const QString as = u8(dragfiles::place(got, dir, s8(x.as) + " (incomplete)", why));
      if (!as.isEmpty()) error = T("%1 What was transferred is in \"%2\".", error, as);
    }
    dropStaging(x.staging);
    if (x.done) x.done(placed);
    return cancelled ? QString() : error;
  };
  auto showsStill = [&](FilePanel * p, const QString & dir, bool remote, int session) {
    return p != nullptr && p->path() == dir && p->isRemote() == remote && (!remote || engine::shownSessionId() == session);
  };
  // Transfers just added to the queue: their rows, and what to do when they end
  auto showQueued = [&](const std::vector<int> & ids, FilePanel * from, FilePanel * to, const QStringList & names, const std::vector<std::string> & sources, const QString & fromDir, bool upload, bool move,
                        const QString & toDir, int session, const engine::TransferSettings & xfer) {
    auto b = std::make_shared<TransferBatch>();
    b->from = from; b->to = to; b->fromDir = fromDir; b->toDir = toDir; b->upload = upload; b->move = move;
    b->session = session; b->total = (int)ids.size();
    batches << b;
    showQueue();
    for (size_t i = 0; i < ids.size(); ++i)
    {
      const qint64 size = from != nullptr && from->path() == fromDir ? from->sizeOf(names[(int)i]) : (QFileInfo(u8(sources[i])).isDir() ? 0 : QFileInfo(u8(sources[i])).size());
      queueAdd(move ? TN("Move") : upload ? TN("Upload") : TN("Download"),
               u8(upload ? sources[i] : s8(fromDir) + (fromDir.endsWith('/') ? "" : "/") + sources[i]), xfer.newNames.empty() ? b->toDir : u8(engine::joinPath(s8(b->toDir), engine::nameThere(s8(names[(int)i]), xfer, upload))), size, ids[i]);
      batchOf.insert(ids[i], b);
    }
    window.statusBar()->showMessage(T("%1 item(s) added to the transfer queue", translate::number(ids.size())));
  };
  std::function<bool(FilePanel *, FilePanel *, const QStringList &, const std::vector<std::string> &, const QString &, bool, bool, const QString &, const engine::TransferSettings &)> queueTransfer;
  // (uploads over SCP have been asked about before)
  auto confirmHere = [](bool upload) { return gConfirmOverwrite && !(upload && connOpts.protocol == engine::Protocol::Scp); };
  queueTransfer = [&, showQueued, confirmHere](FilePanel * from, FilePanel * to, const QStringList & names, const std::vector<std::string> & sources, const QString & fromDir, bool upload, bool move, const QString & toDir,
                      const engine::TransferSettings & xfer) -> bool {
    const std::vector<size_t> conflicts = engine::queueConflicts(upload, sources, s8(toDir), &xfer);
    if (!conflicts.empty())
    {
      QStringList busyNames, freeNames; std::vector<std::string> freeSources;
      for (size_t i = 0; i < sources.size(); ++i)
        if (std::find(conflicts.begin(), conflicts.end(), i) != conflicts.end()) busyNames << names[(int)i];
        else { freeNames << names[(int)i]; freeSources.push_back(sources[i]); }
      appWarning(&window, T("Transfer"), T("Not added to the queue, because an unfinished transfer is using the same file or folder:\n\n%1\n\nTry again when it has finished.", busyNames.mid(0, 10).join("\n") + (busyNames.size() > 10 ? "\n\xE2\x80\xA6" : "")));
      return freeNames.isEmpty() ? false : queueTransfer(from, to, freeNames, freeSources, fromDir, upload, move, toDir, xfer);
    }
    std::string err;
    const std::vector<int> ids = engine::queueAdd(upload, sources, s8(toDir), move, &err, &xfer, 0, confirmHere(upload));
    if (ids.empty()) { appMessage(&window, T("Transfer"), T("The transfer could not be started.\n\n%1", u8(err))); return false; }
    showQueued(ids, from, to, names, sources, fromDir, upload, move, toDir, engine::shownSessionId(), xfer);
    return true;
  };
  // the files from the clipboard: of `session`, which may not be the one shown
  auto queueHeld = [&, showQueued](const fileclipboard::Remote & r, const QStringList & names, FilePanel * to, const QString & toDir, const engine::TransferSettings & xfer) -> bool {
    std::vector<std::string> sources; for (const QString & n : names) sources.push_back(s8(n));
    std::string err;
    const std::vector<int> ids = engine::queueAdd(false, sources, s8(toDir), false, &err, &xfer, *r.held, gConfirmOverwrite);
    if (ids.empty()) { appMessage(&window, T("Transfer"), T("The transfer could not be started.\n\n%1", u8(err))); return false; }
    showQueued(ids, right, to, names, sources, r.dir, false, false, toDir, r.session, xfer);
    return true;
  };
  // what the transfer settings left out: no error, but it was not transferred (or not moved) and stays selected
  auto leftOutText = [](bool folder, bool kept = false) { return QString("skipped: ") + (kept ? (folder ? T("some of the existing files were kept") : T("the existing file was kept")) : folder ? T("all or some of it is left out by the transfer settings") : T("left out by the transfer settings")); };
  auto transferred = [](int ok, int total, int left) {
    return left > 0 ? T("Transferred %1/%2 item(s), %3 left out by the transfer settings", translate::number(ok), translate::number(total), translate::number(left)) : T("Transferred %1/%2 item(s)", translate::number(ok), translate::number(total)); };
  auto pollQueue = [&, leftOutText, transferred] {
    typedef engine::QueueItem Q;
    if (batches.isEmpty() && !engine::queueBusy()) return;
    std::vector<Q> items = engine::queueItems();
    QList<int> order;
    for (Q & q : items)
    {
      if (!queueRows.contains(q.id)) continue;
      order << q.id;
      const bool known = queueState.contains(q.id);
      const Q was = queueState.value(q.id);
      if (known && was.state >= Q::Done) continue;       // final (a file dragged out may have failed after its download)
      queueState.insert(q.id, q);
      if (known && was.state == q.state && was.percent == q.percent && was.cps == q.cps && was.secondsLeft == q.secondsLeft && was.error == q.error) continue;
      static const char * const names[] = { "queued", "connecting", "active", "suspended", "question", "done", "failed", "cancelled", "skipped" };
      if (q.state >= Q::Done)
        if (const std::shared_ptr<DragExport> x = exports.take(q.id))
        {
          const QString e = endExport(*x, q.state == Q::Done || q.state == Q::Skipped, q.state == Q::Cancelled, u8(q.error).section('\n', 0, 0));
          if (!e.isEmpty()) { q.state = Q::Failed; q.error = s8(e); queueState.insert(q.id, q); }
        }
      queueStatus(q.id, (q.state == Q::Failed && !q.error.empty()) ? "failed: " + u8(q.error).section('\n', 0, 0) : q.state == Q::Skipped ? leftOutText(q.folder, q.kept) : QString(names[q.state]));
      queuePercent(q.id, q.percent); queueCell(q.id, 5, fmtSpeed(q.cps)); queueCell(q.id, 4, fmtEta(q.secondsLeft));
      if (q.state < Q::Done) continue;
      const std::shared_ptr<TransferBatch> b = batchOf.take(q.id);       // it has just ended
      if (!b) continue;
      ++b->ended;
      b->changed = true;        // also a failed or cancelled one: part of a directory may have been transferred
      if (q.state != Q::Done) { if (q.state == Q::Failed) b->error = u8(q.error); if (q.state == Q::Skipped) ++b->skipped; if (q.state == Q::Cancelled) b->cancelled = true; continue; }
      ++b->ok;
      // done: no longer selected; what failed or was cancelled stays selected
      if (b->from != nullptr && (b->upload || engine::shownSessionId() == b->session) && b->from->isRemote() != b->upload)
        b->from->operationDone(b->fromDir, QFileInfo(u8(q.source)).fileName());
    }
    // the rows of the queue in its order (Move Up / Down)
    QList<int> shown;
    for (int r = 0; r < queueModel->rowCount(); ++r) { const int id = queueModel->item(r, 0)->data(Qt::UserRole).toInt(); if (id > 0) shown << id; }
    if (shown.size() == order.size() && shown != order)
    {
      const QList<int> selected = queueSelection();
      QList<QList<QStandardItem *>> rows; QList<int> places;
      for (int r = 0; r < queueModel->rowCount(); ++r) if (queueModel->item(r, 0)->data(Qt::UserRole).toInt() > 0) places << r;
      QHash<int, QList<QStandardItem *>> taken;
      for (int k = places.size() - 1; k >= 0; --k) { const int id = queueModel->item(places[k], 0)->data(Qt::UserRole).toInt(); taken.insert(id, queueModel->takeRow(places[k])); }
      for (int k = 0; k < places.size(); ++k) queueModel->insertRow(places[k], taken[order[k]]);
      for (int id : selected) if (queueRows.contains(id)) queueView->selectionModel()->select(queueModel->index(queueRows[id]->row(), 0), QItemSelectionModel::Select | QItemSelectionModel::Rows);
    }
    syncQueueButtons();
    if (batches.isEmpty() || engine::insideEngine() || QApplication::mouseButtons() != Qt::NoButton) return;
    // The panel of a session that is lost is not read again: its error, and the offer to reconnect, have been shown.
    const bool canRead = engine::engineFree() && !gTransferRunning.load() && !reconnecting && QApplication::activeModalWidget() == nullptr;
    const bool lost = canRead && engine::sessionLost();
    // show what has arrived: at the end, and now and then before it
    for (const std::shared_ptr<TransferBatch> & b : QList<std::shared_ptr<TransferBatch>>(batches))
    {
      const bool over = b->ended >= b->total;
      if (b->changed && (over || queueClock.elapsed() - b->refreshed > (b->upload ? 5000 : 1500)))
      {
        FilePanel * source = b->move ? b->from : nullptr;
        auto wants = [&](FilePanel * p, const QString & dir, bool remote) { return showsStill(p, dir, remote, b->session) && !(remote && lost); };
        if (!canRead) continue;                    // the batch stays until its files can be shown
        b->changed = false; b->refreshed = queueClock.elapsed();
        if (wants(b->to, b->toDir, b->upload)) b->to->refresh();
        if (source != nullptr && wants(source, b->fromDir, !b->upload)) source->refresh();
      }
      if (!over) continue;
      batches.removeAll(b);
      if (b->remove) window.statusBar()->showMessage(b->cancelled ? T("Cancelled") : b->ok > 0 ? T("The files were deleted in the background.") : T("Not all files were deleted in the background."));
      else window.statusBar()->showMessage(transferred(b->ok, b->total, b->skipped));
      if (b->remove) log(QString("Deleted in the background in %1: %2").arg(b->toDir, b->ok > 0 ? "done" : "not all"));
      else log(QString("Transferred %1/%2 item(s) to %3").arg(b->ok).arg(b->total).arg(b->toDir) + (b->skipped > 0 ? QString(", %1 left out by the transfer settings").arg(b->skipped) : QString()));
      if (!b->error.isEmpty())
        QTimer::singleShot(0, &window, [&, b] { appMessage(&window, b->remove ? T("Delete") : T("Transfer"),
          b->remove ? T("Not all files were deleted in the background.\n\n%1", b->error) : T("%1 of %2 item(s) failed. See the Transfer queue for the error.", b->total - b->ok - b->skipped, b->total)); });
    }
  };
  //--- "Overwrite remote file 'x'?" ---
  // Does the directory (local, or of the session shown) have an entry of this name? Without the engine what the panel shows has to do.
  auto nameTaken = [&](const QString & dir, bool remote, const QString & name) -> bool {
    if (!remote) { const QFileInfo f(dir + "/" + name); return f.exists() || f.isSymLink(); }
    // (what cannot be looked up counts as taken: the engine overwrites without asking again)
    if (!engine::engineFree() || gTransferRunning.load() || !engine::remoteConnected()) return right->path() != dir || right->contains(name);
    std::string err, back; bool taken = false;
    for (const engine::DirEntry & e : engine::listRemoteDir(s8(dir), &err)) taken = taken || u8(e.name) == name;
    engine::listRemoteDir(s8(right->path()), &back);             // the session's directory stays the panel's
    return taken || !err.empty();
  };
  auto rememberNever = [&](const engine::TransferQuestion & q, const engine::TransferAnswer & a) {
    if (!q.neverAsk || !a.neverAgain || a.answer != engine::TransferAnswer::Yes) return;
    (q.overwrite ? gConfirmOverwrite : gConfirmResume) = false;
    QSettings().setValue(q.overwrite ? "prefs/confirmOverwrite" : "prefs/confirmResume", false);
  };
  // The question of a transfer in the queue
  static int askingFor = 0;
  auto askQueued = [&, nameTaken, rememberNever](int id) {
    engine::TransferQuestion q;
    if (askingFor != 0 || !engine::queueQuestion(id, q)) return;
    askingFor = id;
    const QString dir = u8(queueState.value(id).target); const bool upload = queueState.value(id).upload;
    const engine::TransferAnswer a = askTransferQuestion(&window, q, [&](const QString & n) { return (upload && queueState.value(id).session != engine::shownSessionId()) || nameTaken(dir, upload, n); });
    rememberNever(q, a);
    engine::queueAnswer(id, a);
    askingFor = 0;
  };
  showQuery = askQueued;
  // Questions come up by themselves (WinSCP's QueueAutoPopup), or with Show Query
  auto popQuestions = [&, askQueued] {
    if (askingFor != 0 || engine::insideEngine() || QApplication::activeModalWidget() != nullptr || QApplication::activePopupWidget() != nullptr || !QSettings().value("queue/autoPopup", true).toBool()) return;
    for (const engine::QueueItem & q : queueState)
      if (q.state == engine::QueueItem::Question)
      {
        engine::TransferQuestion t;
        if (!engine::queueQuestion(q.id, t)) continue;           // answered a moment ago
        QTimer::singleShot(0, &window, [&, askQueued, id = q.id] { afterEngine(&window, [askQueued, id] { if (QApplication::activeModalWidget() == nullptr) askQueued(id); }); });
        return;
      }
  };
  // The questions of transfers on the session itself: they come from their thread, which waits
  auto directQuestions = [&, rememberNever](std::shared_ptr<std::atomic<bool>> cancel, const QString & toDir, bool upload) {
    if (!gConfirmOverwrite) { engine::setTransferQuestions(nullptr); return; }
    engine::setTransferQuestions([&, rememberNever, cancel, toDir, upload](const engine::TransferQuestion & q) {
      engine::TransferAnswer a;
      QMetaObject::invokeMethod(&window, [&] {
        a = askTransferQuestion(&window, q, [&](const QString & n) {
          return upload ? right->path() != toDir || right->contains(n) : QFileInfo(toDir + "/" + n).exists() || QFileInfo(toDir + "/" + n).isSymLink(); });       // (not known counts as taken)
        rememberNever(q, a);
        engine::questionAnswered();
      }, Qt::BlockingQueuedConnection);
      if (a.answer == engine::TransferAnswer::Cancel) cancel->store(true);
      return a;
    });
  };
  // Before the start, for what the engine cannot check: copies on this computer, uploads over SCP. Returns what is to be copied.
  // `list`: what the target directory has; `named`: the name a file gets there
  auto askExisting = [&, rememberNever](const std::vector<engine::DirEntry> & list, bool remote, const QStringList & names, const std::function<ExistingFile(const QString &)> & source,
                                        const std::function<QString(const QString &)> & named = nullptr) -> QStringList {
    QHash<QString, const engine::DirEntry *> there; for (const engine::DirEntry & e : list) if (!e.isParent) there.insert(u8(e.name), &e);
    QStringList go; unsigned all = 0;
    typedef engine::TransferAnswer A;
    for (const QString & n : names)
    {
      const engine::DirEntry * e = there.value(named ? named(n) : n);
      if (e == nullptr) { go << n; continue; }
      ExistingFile f = source(n);
      f.name = u8(e->name); f.oldSize = e->size; f.oldTime = e->mtimeSecs; f.oldSeconds = e->mtimeHasSeconds;
      unsigned answer = all;
      if (answer == 0)
      {
        const engine::TransferQuestion q = overwriteQuestion(f, remote);
        const engine::TransferAnswer a = askTransferQuestion(&window, q, nullptr);
        rememberNever(q, a); answer = a.answer;
        if (answer == A::Cancel) return QStringList();
        if (answer == A::YesToAll || answer == A::NoToAll || answer == A::Newer) all = answer;
        if (a.neverAgain) all = A::YesToAll;
      }
      if (answer == A::Yes || answer == A::YesToAll || (answer == A::Newer && (f.folder || isNewer(f)))) go << n;
    }
    return go;
  };
  // `over`: those that are to replace something. What comes to the others' names afterwards is not to be replaced.
  auto askUpfront = [&, askExisting](FilePanel * dest, const QString & toDir, const QStringList & names, const std::function<ExistingFile(const QString &)> & source, QSet<QString> * over = nullptr,
                                       const std::function<QString(const QString &)> & named = nullptr) -> QStringList {      // named: the name a file gets there
    if (!gConfirmOverwrite) { if (over != nullptr) *over = QSet<QString>(names.cbegin(), names.cend()); return names; }
    if (!dest->isRemote())
    {
      // Each is looked up now, on the disk: the panel does not know what has come since it was read, nor that "File.txt" is "file.txt" there
      std::vector<engine::DirEntry> there;
      for (const QString & n : names)
      {
        struct stat st; const QString as = named ? named(n) : n; const QByteArray path = QFile::encodeName(toDir + "/" + as);
        if (::lstat(path.constData(), &st) != 0) continue;
        engine::DirEntry e; e.name = s8(as); e.isDir = QFileInfo(toDir + "/" + as).isDir(); e.size = st.st_size; e.mtimeSecs = engine::localSeconds(st.st_mtime);
        there.push_back(e); if (over != nullptr) over->insert(n);
      }
      return askExisting(there, false, names, source, named);
    }
    std::string err, back;
    const bool shown = toDir == dest->path() && !dest->isStandIn();
    const std::vector<engine::DirEntry> list = engine::listRemoteDir(s8(toDir), &err);           // (read again, for the same reason)
    if (!shown) engine::listRemoteDir(s8(dest->path()), &back);
    if (!err.empty()) { appMessage(&window, T("Transfer"), T("The folder cannot be read, nothing was transferred.\n\n%1", u8(err))); return QStringList(); }
    return askExisting(list, true, names, source, named);
  };
  // Many files can fail for one reason at the same moment: one message
  static QList<std::pair<QString, QString>> exportFailures;
  auto exportFailed = [&](const QString & name, const QString & why) {
    exportFailures << std::make_pair(name, why);
    if (exportFailures.size() > 1) return;
    QTimer::singleShot(100, &window, [&] {
      const QList<std::pair<QString, QString>> all = exportFailures;
      exportFailures.clear();
      QStringList names, reasons;
      for (const auto & f : all) { if (names.size() < 10) names << f.first; if (!reasons.contains(f.second) && reasons.size() < 3) reasons << f.second; }
      if (all.size() > names.size()) names << "\xE2\x80\xA6";
      appMessage(&window, T("Transfer"), T("%1 item(s) could not be transferred:\n\n%2\n\n%3", all.size(), names.join("\n"), reasons.join("\n")));
    });
  };
  // On the session itself, one after the other
  auto pumpExports = [&, endExport, exportFailed, leftOutText] {
    if (exportsWaiting.isEmpty() || gTransferRunning.load() || engine::insideEngine() || reconnecting) return;
    const std::shared_ptr<DragExport> x = exportsWaiting.takeFirst();
    const int row = queueAdd(TN("Download"), x->remoteDir + (x->remoteDir.endsWith('/') ? "" : "/") + x->name, x->dir, right->path() == x->remoteDir ? right->sizeOf(x->name) : 0);
    showQueue();
    if (engine::shownSessionId() != x->session || right->path() != x->remoteDir)
    {
      const QString e = endExport(*x, false, false, T("The panel does not show this directory anymore."));
      queueStatus(row, "failed: " + e); exportFailed(x->name, e);
      return;
    }
    queueStatus(row, "active");
    gTransferRunning = true; btnCancel->setEnabled(true);
    auto cancel = std::make_shared<std::atomic<bool>>(false); *currentCancel = cancel;
    std::thread([&, x, row, cancel, endExport, exportFailed, leftOutText] {
      engine::setProgressSink([&, row, cancel](const engine::TransferProgress & tp) -> bool {
        const int pct = tp.total > 0 ? (int)(tp.transferred * 100 / tp.total) : 0; const qint64 cps = tp.cps;
        QMetaObject::invokeMethod(&window, [&, row, pct, cps] { queuePercent(row, pct); queueCell(row, 5, fmtSpeed(cps)); }, Qt::QueuedConnection);
        return cancel->load();
      });
      std::string err;
      engine::LeftOut out;
      const bool ok = engine::downloadFromRemote(engine::joinPath(s8(x->remoteDir), s8(x->name)), s8(x->staging), &err, false, nullptr, false, &out);
      QMetaObject::invokeMethod(&window, [&, x, row, cancel, ok, err, out, endExport, exportFailed, leftOutText] { afterEngine(&window, [&, x, row, cancel, ok, err, out, endExport, exportFailed, leftOutText] {
        engine::setProgressSink(nullptr);
        gTransferRunning = false; btnCancel->setEnabled(false);
        const bool cancelled = cancel->load();
        const QString e = endExport(*x, ok && !cancelled, cancelled, u8(err).section('\n', 0, 0));
        queueStatus(row, cancelled ? "cancelled" : !e.isEmpty() ? "failed: " + e : out.any ? leftOutText(out.folder) : QString("done"));
        if (left->path() == x->dir) left->refresh();
        if (!e.isEmpty()) exportFailed(x->name, e);
      }); }, Qt::QueuedConnection);
    }).detach();
  };
  // Starts the download of one dragged file or directory; its queue id (0: failed, or not in the queue)
  auto exportFile = [&, dropStaging, exportFailed](const std::shared_ptr<DragExport> & x) -> int {
    QString error;
    if (::access(QFile::encodeName(x->dir).constData(), W_OK | X_OK) != 0) error = QString::fromLocal8Bit(std::strerror(errno));
    else x->staging = dragout::staging(x->dir, error);
    auto failed = [&] {
      exportFailed(x->name, error);
      if (x->done) x->done(false);
      return 0;
    };
    if (x->staging.isEmpty()) return failed();
    stagings.insert(x->staging);
    if (engine::shownSessionId() == x->session && engine::remoteConnected() && !engine::queueSupported()) { exportsWaiting << x; return 0; }
    std::string err;
    const int id = engine::dragDownload(*x->drag, s8(x->name), s8(x->staging), &err);
    if (id == 0) { error = u8(err); dropStaging(x->staging); return failed(); }
    exports.insert(id, x);
    // the files of one drag are one batch, as long as it lasts
    std::shared_ptr<TransferBatch> b;
    for (const std::shared_ptr<TransferBatch> & k : batches) if (k->drag == *x->drag && k->toDir == x->dir) b = k;
    if (!b)
    {
      b = std::make_shared<TransferBatch>();
      b->drag = *x->drag; b->from = x->handover ? nullptr : right;     // (what is to be dragged again stays selected)
      b->to = left; b->fromDir = x->remoteDir; b->toDir = x->dir; b->session = x->session;
      batches << b;
    }
    ++b->total;
    batchOf.insert(id, b);
    showQueue();
    queueAdd(TN("Download"), x->remoteDir + (x->remoteDir.endsWith('/') ? "" : "/") + x->name, x->dir,
             engine::shownSessionId() == x->session && right->path() == x->remoteDir ? right->sizeOf(x->name) : 0, id);
    return id;
  };
  // What a drag of these entries of the remote panel would download, "" = nothing can be dragged out now
  struct Dragged { std::shared_ptr<int> drag; QList<dragout::Item> items; dragout::Write write; };
  auto draggedFiles = [&, exportFile](const QStringList & names) -> Dragged {
    Dragged d;
    if (gTransferRunning.load() || !right->isRemote()) return d;       // the session is in use
    std::vector<std::string> n; for (const QString & f : names) n.push_back(s8(f));
    const int id = engine::dragPrepare(n);
    if (id == 0) return d;
    d.drag = std::shared_ptr<int>(new int(id), [](int * p) { engine::dragRelease(*p); delete p; });
    const int nameCase = engine::transferSettings().fileNameCase;
    QHash<QString, std::pair<QString, bool>> real;                       // the name at the destination -> the remote one, directory?
    for (const QString & f : names)
    {
      const engine::DirEntry * e = right->entryNamed(f);
      dragout::Item i;
      i.name = nameCase == 1 ? f.toUpper() : nameCase == 2 ? f.toLower() : f;
      if (real.contains(i.name)) i.name = f;         // "A" and "a", both to become "a"
      i.directory = e != nullptr && e->isDir;
      if (d.items.size() < 20) i.icon = right->iconOf(f).pixmap(32, 32).toImage();
      real.insert(i.name, { f, i.directory });
      d.items << i;
    }
    d.write = [&, drag = d.drag, real, exportFile, remoteDir = right->path(), session = engine::shownSessionId()]
              (const QString & name, const QString & path, const dragout::Done & done) {
      auto x = std::make_shared<DragExport>();
      x->drag = drag; x->name = real.value(name).first; x->directory = real.value(name).second; x->remoteDir = remoteDir; x->session = session;
      x->dir = QFileInfo(path).path(); x->as = QFileInfo(path).fileName(); x->done = done;
      afterEngine(&window, [exportFile, x] { exportFile(x); });
    };
    return d;
  };
  right->onDragRemote = [&, draggedFiles](const QStringList & names) -> bool {
#ifdef Q_OS_MACOS
    const Dragged d = draggedFiles(names);
    return d.drag && dragout::start(right, d.items, d.write, [] { FilePanel::s_dragSource = nullptr; });
#else
    (void)names; return false;
#endif
  };

  // Handover: where a drag cannot promise files, there have to be local copies before it begins. They are
  // downloaded in the background; the drag waits for them a moment, and for more than that they are there when
  // the files are dragged again.
  struct Handover
  {
    QString key, dir;
    int total = 0, ended = 0;
    QStringList files;
    bool given = false, wanted = false;              // another application has taken them; dropped outside before they were ready
    QList<int> ids;
    bool ready() const { return ended == total && files.size() == total; }
  };
  static std::shared_ptr<Handover> handover;
  auto dropHandover = [&] {
    const std::shared_ptr<Handover> h = handover;
    handover.reset();
    if (!h) return;
    for (int id : h->ids) engine::queueCancel(id);
    exportsWaiting.erase(std::remove_if(exportsWaiting.begin(), exportsWaiting.end(), [&](const std::shared_ptr<DragExport> & x) { return x->dir == h->dir; }), exportsWaiting.end());
    if (!h->given) dragfiles::discard(s8(h->dir));   // (else it may still be copying them)
  };
  static int dragWait = 1200;            // ms that the start of a drag may take (scripted runs: "dragwait")
  right->onDragUrls = [&, draggedFiles, exportFile, dropHandover, pollQueue, pumpExports](const QStringList & names) -> QList<QUrl> {
    if (names.isEmpty()) return {};
    QString key = QString::number(engine::shownSessionId()) + "|" + right->path();
    qint64 size = 0;
    for (const QString & f : names)
      if (const engine::DirEntry * e = right->entryNamed(f)) { key += filled("|%1/%2/%3", f, e->size, e->mtimeSecs); size += e->size; }
    if (!handover || handover->key != key)
    {
      dropHandover();
      // WinSCP: with a tenth more than the files need. (How large a folder is, is not known here.)
      bool asked = false;
      if (const qint64 left = gUi.warnTempSpace ? tempdirs::bytesFree() : -1; left >= 0 && left < size + size / 10)
      {
        asked = true; bool never = false;
        const auto answer = appMessage(&window, T("Confirm"), T("Too little space on temporary drive!\n\nWhen dragging files from remote directory, files are downloaded first to temporary directory '%1'. There are %2 free on the drive. "
          "Total size of dragged files is %3.\n\nNote: Temporary directory can be changed from Preferences window.\n\nDo you still want to download files?", tempdirs::root(), u8(engine::formatSize(left)), u8(engine::formatSize(size))),
          QMessageBox::Yes | QMessageBox::No, QMessageBox::Yes, qEnvironmentVariableIsEmpty("WINSCP_MESSAGE_CANCEL") ? QMessageBox::Yes : QMessageBox::No, QMessageBox::Warning, &never);
        if (never) { gUi.warnTempSpace = false; QSettings().setValue("dragdrop/warnTempSpace", false); }
        if (answer != QMessageBox::Yes) return {};
      }
      const Dragged d = draggedFiles(names);
      if (!d.drag) return {};
      static int number = 0;
      const std::shared_ptr<Handover> h = handover = std::make_shared<Handover>();
      h->key = key; h->dir = privateTempDir(QString("dragout/%1").arg(++number)); h->total = (int)names.size();
      for (const QString & f : names)
      {
        auto x = std::make_shared<DragExport>();
        x->drag = d.drag; x->name = x->as = f; x->remoteDir = right->path(); x->session = engine::shownSessionId(); x->dir = h->dir; x->handover = true;
        if (const engine::DirEntry * e = right->entryNamed(f)) x->directory = e->isDir;
        x->done = [&, h, f](bool ok) {
          ++h->ended; if (ok) h->files << h->dir + "/" + f;
          if (h->ended < h->total || handover != h) return;
          if (!h->ready()) { handover.reset(); dragfiles::discard(s8(h->dir)); }        // the error has its own message
          else if (h->wanted) QTimer::singleShot(0, &window, [&] { window.statusBar()->showMessage(T("The files are ready: drag them again to drop them.")); });
        };
        if (const int id = exportFile(x)) h->ids << id;
      }
      // (the mouse button was let go for the answer: there is no drag any more)
      if (asked) { h->wanted = true; window.statusBar()->showMessage(T("The files are being downloaded. When that is finished, drag them again to drop them.")); return {}; }
    }
    QElapsedTimer t; t.start();
    while (handover && !handover->ready() && size < 50 * 1024 * 1024 && t.elapsed() < dragWait)
    {
      // (what the mouse does meanwhile is for the drag)
      QEventLoop l; QTimer::singleShot(40, &l, &QEventLoop::quit); l.exec(QEventLoop::ExcludeUserInputEvents);
      pollQueue(); pumpExports();
    }
    QList<QUrl> urls;
    if (handover && handover->ready()) for (const QString & f : handover->files) urls << QUrl::fromLocalFile(f);
    return urls;
  };
  right->onDragUrlsEnd = [&, dropHandover](bool outside, bool taken) {
    if (!handover) return;
    if (handover->ready()) { if (outside && taken) handover->given = true; }
    else if (!outside) dropHandover();               // it was for the other panel
    else
    {
      handover->wanted = true;
      window.statusBar()->showMessage(T("The files are being downloaded. When that is finished, drag them again to drop them."));
    }
  };

  static std::function<void()> queuePolled;      // the file list, Once Empty (set below)
  auto * queueTimer = new QTimer(&window);
  QObject::connect(queueTimer, &QTimer::timeout, &window, [&, pollQueue, pumpExports, updateDesktop, popQuestions, dropOldRows] { pollQueue(); if (savesPolled) savesPolled(); popQuestions(); pumpExports(); updateDesktop(); dropOldRows(); if (queuePolled) queuePolled(); });
  queueTimer->start(200);

  // `own`: the transfer settings chosen for this transfer. Whichever they are, they are fixed here: a preset chosen
  // later, by the user or by a rule, is for what is started later.
  auto startTransfer = [&](FilePanel * from, FilePanel * to, QStringList files, bool isMove, const QString & dir = QString(), const engine::TransferSettings * own = nullptr) {
    from->saveSelection();
    const engine::TransferSettings xfer = own != nullptr ? *own : engine::transferSettings();
    const QString toDir = dir.isEmpty() ? to->path() : dir;
    if (files.isEmpty()) { window.statusBar()->showMessage(T("No files selected")); return; }
    if (from->isRemote() && to->isRemote())
    { appMessage(&window, T("Transfer"), T("Remote-to-remote is not supported yet.")); return; }
    if (busy()) return;
    const bool srcRemote = from->isRemote(), dstRemote = to->isRemote();
    // the name it gets there
    const auto named = [xfer, srcRemote, dstRemote](const QString & n) { return u8(srcRemote || dstRemote ? engine::nameThere(s8(n), xfer, dstRemote) : engine::maskedName(s8(n), xfer.newNames)); };
    if (!srcRemote && !dstRemote)
    {
      QStringList can; for (const QString & f : files) if (!engine::ontoItself(engine::joinPath(s8(from->path()), s8(f)), s8(toDir), s8(named(f)))) can << f;
      if (can.isEmpty()) { appMessage(&window, isMove ? T("Move") : T("Copy"), T("The source and the target are the same.")); return; }
      files = can;
    }
    QSet<QString> over;
    if ((!srcRemote && !dstRemote) || (dstRemote && connOpts.protocol == engine::Protocol::Scp))
      files = askUpfront(to, toDir, files, [from](const QString & n) {
        ExistingFile f; if (const engine::DirEntry * e = from->entryNamed(n)) { f.folder = e->isDir; f.newSize = e->size; f.newTime = e->mtimeSecs; f.newSeconds = e->mtimeHasSeconds; } return f; }, &over, named);
    if (files.isEmpty()) { window.statusBar()->showMessage(T("Transfer cancelled")); return; }
    const std::string srcDir = s8(from->path()), dstDir = s8(toDir);
    // (several files that get one name, which the user has confirmed: one after the other, not at the same time)
    if (srcRemote != dstRemote && engine::queueSupported() && (files.size() == 1 || xfer.newNames.empty() || engine::isNameMask(xfer.newNames)))
    {
      std::vector<std::string> sources;
      for (const QString & f : files) sources.push_back(srcRemote ? s8(f) : engine::joinPath(srcDir, s8(f)));
      queueTransfer(from, to, files, sources, from->path(), dstRemote, isMove, toDir, xfer);
      return;
    }
    if (srcRemote != dstRemote && engine::queueSupported())
    {
      std::vector<std::string> sources; for (const QString & f : files) sources.push_back(srcRemote ? s8(f) : engine::joinPath(srcDir, s8(f)));
      if (!engine::queueConflicts(dstRemote, sources, dstDir, &xfer).empty())
      { appWarning(&window, T("Transfer"), T("An unfinished transfer is using the same file or folder.")); return; }
    }
    // A copy on this computer, or a session whose login cannot be repeated for a second connection
    // (one-time codes): one after the other, on the session itself.
    const QString op = srcRemote ? TN("Download") : (dstRemote ? TN("Upload") : TN("Copy"));
    showQueue();
    std::vector<int> rows; std::vector<std::string> names;
    for (const QString & f : files) { rows.push_back(queueAdd(isMove ? TN("Move") : op, u8(engine::joinPath(s8(from->path()), s8(f))), xfer.newNames.empty() ? toDir : u8(engine::joinPath(dstDir, s8(named(f)))), from->sizeOf(f))); names.push_back(s8(f)); }
    gTransferRunning = true;
    btnCancel->setEnabled(true);
    auto cancel = std::make_shared<std::atomic<bool>>(false);
    *currentCancel = cancel;
    if (srcRemote != dstRemote && !(dstRemote && connOpts.protocol == engine::Protocol::Scp)) directQuestions(cancel, toDir, dstRemote);

    auto markActive = [&, rows](int rowVal) { QMetaObject::invokeMethod(&window, [&, rowVal]{ queueStatus(rowVal, "active"); }, Qt::QueuedConnection); };
    auto markDone = [&](int rowVal, const QString & status, bool okRow) {
      QMetaObject::invokeMethod(&window, [&, rowVal, status, okRow]{
        queueStatus(rowVal, status); if (okRow) { queuePercent(rowVal, 100); queueCell(rowVal, 5, QString()); queueCell(rowVal, 4, QString()); }
      }, Qt::QueuedConnection);
    };
    auto progressFor = [&, cancel](int rowVal, const engine::TransferProgress & tp) -> bool {
      int pct = tp.total > 0 ? (int)(tp.transferred * 100 / tp.total) : 0;
      qint64 cps = tp.cps; qint64 eta = (cps > 0 && tp.total > tp.transferred) ? (tp.total - tp.transferred) / cps : 0;
      QMetaObject::invokeMethod(&window, [&, rowVal, pct, cps, eta]{
        queuePercent(rowVal, pct); queueCell(rowVal, 5, fmtSpeed(cps)); queueCell(rowVal, 4, fmtEta(eta));
      }, Qt::QueuedConnection);
      return cancel->load();
    };

    auto nextIdx = std::make_shared<std::atomic<size_t>>(0);
    auto okCount = std::make_shared<std::atomic<int>>(0), leftCount = std::make_shared<std::atomic<int>>(0);

    // On a worker thread, then the completion is marshaled to the UI thread.
    std::thread([&, over, rows, names, srcDir, dstDir, srcRemote, dstRemote, isMove, from, to, xfer, cancel, nextIdx, okCount, leftCount, leftOutText, transferred, markActive, markDone, progressFor]{
      {
        auto curRow = std::make_shared<std::atomic<int>>(-1);
        engine::setProgressSink([&, curRow](const engine::TransferProgress & tp){ return progressFor(curRow->load(), tp); });
        QSet<QString> made;
        for (;;)
        {
          size_t i = nextIdx->fetch_add(1);
          if (i >= names.size()) break;
          int rowVal = rows[i];
          if (cancel->load()) { markDone(rowVal, "cancelled", false); continue; }
          curRow->store(rowVal); markActive(rowVal);
          std::string src = engine::joinPath(srcDir, names[i]);
          std::string err; bool r; engine::LeftOut left;
          // (what this transfer has made may be replaced by it: several files with one name, which has been confirmed)
          if (!srcRemote && !dstRemote)
          {
            const std::string as = engine::maskedName(names[i], xfer.newNames);
            r = engine::copyFile(src, engine::joinPath(dstDir, as), isMove, over.contains(u8(names[i])) || made.contains(u8(as)), &err);
            if (r) made.insert(u8(as));
          }
          else r = srcRemote ? engine::downloadFromRemote(src, dstDir, &err, false, &xfer, isMove, &left) : engine::uploadToRemote(src, dstDir, &err, false, &xfer, isMove, &left);
          bool cancelled = cancel->load();
          if (r && !cancelled && left.any) { markDone(rowVal, leftOutText(left.folder, left.kept), false); leftCount->fetch_add(1); continue; }
          if (r && !cancelled)      // done: no longer selected; what failed or was cancelled stays selected
            QMetaObject::invokeMethod(&window, [from, srcDir, name = names[i]]{ from->operationDone(u8(srcDir), u8(name)); }, Qt::QueuedConnection);
          markDone(rowVal, cancelled ? "cancelled" : (r ? "done" : ("failed" + (err.empty() ? QString() : (": " + u8(err).section('\n', 0, 0))))), r && !cancelled);
          if (r && !cancelled) okCount->fetch_add(1);
        }
      }

      int ok = okCount->load(), left = leftCount->load(), total = (int)names.size();
      QMetaObject::invokeMethod(&window, [&, ok, left, transferred, total, isMove, from, to, cancel]{ afterEngine(&window, [&, ok, left, transferred, total, isMove, from, to, cancel]{
        engine::setProgressSink(nullptr); engine::setTransferQuestions(nullptr);
        gTransferRunning = false;
        btnCancel->setEnabled(false);
        to->refresh(); if (isMove) from->refresh();
        window.statusBar()->showMessage(transferred(ok, total, left));
        if (ok + left < total && engine::sessionLost()) offerReconnect(QString());     // the reason they failed
        else if (ok + left < total && !cancel->load()) appMessage(&window, T("Transfer"),
          T("%1 of %2 item(s) failed. See the Transfer queue for the error.", total - ok - left, total));
      }); }, Qt::QueuedConnection);
    }).detach();
  };

  // Drag files from one panel, drop on the other -> transfer (copy).
  // Onto a folder of the list: into that folder (WinSCP); within one panel it moves them there.
  std::function<void(FilePanel *, const QStringList &, const QString &)> moveIntoFolder;     // set below
  std::function<void(FilePanel *, FilePanel *, const QStringList &, const QString &)> dropConfirmed;     // asks first; set below
  auto folderPath = [](FilePanel * p, const QString & folder) {
    return folder.isEmpty() ? p->path() : folder.startsWith('/') ? folder : folder == ".." ? u8(engine::parentDir(s8(p->path()))) : u8(engine::joinPath(s8(p->path()), s8(folder))); };
  auto dropped = [&, folderPath](FilePanel * src, FilePanel * dest, const QStringList & f, const QString & folder) {
    if (f.isEmpty()) return;
    if (src == dest) { if (!folder.isEmpty() && moveIntoFolder) moveIntoFolder(dest, f, folderPath(dest, folder)); return; }
    if (gUi.confirmDrop && dropConfirmed) dropConfirmed(src, dest, f, folderPath(dest, folder));
    else startTransfer(src, dest, f, false, folderPath(dest, folder));
  };
  left->onDropFiles  = [&, dropped](FilePanel * src, const QStringList & f, const QString & folder) { dropped(src, left, f, folder); };
  right->onDropFiles = [&, dropped](FilePanel * src, const QStringList & f, const QString & folder) { dropped(src, right, f, folder); };

  // External drop (Finder/Nautilus) of local files -> upload (remote panel) or copy (local panel).
  auto importFiles = [&, folderPath](FilePanel * dest, const QStringList & absPathsIn, const QString & folder, const engine::TransferSettings * settings = nullptr) {
    if (busy()) return;
    const bool toRemote = dest->isRemote();
    const QString toDir = folderPath(dest, folder);
    const std::string destDir = s8(toDir);
    const engine::TransferSettings xfer = settings != nullptr ? *settings : engine::transferSettings();
    // a file is not copied over itself, nor a directory into itself
    QStringList absPathsFrom;
    const QString here = toRemote ? QString() : QFileInfo(toDir).canonicalFilePath();
    for (const QString & p : absPathsIn)
    {
      const QFileInfo f(p);
      const QString real = f.isDir() ? f.canonicalFilePath() : QString();
      if (toRemote || (QFileInfo(f.absolutePath()).canonicalFilePath() != here && (real.isEmpty() || (here != real && !here.startsWith(real + "/"))) && !engine::ontoItself(s8(p), s8(toDir)))) absPathsFrom << p;
    }
    if (absPathsFrom.isEmpty()) { if (!absPathsIn.isEmpty()) appMessage(&window, T("Copy"), T("The source and the target are the same.")); return; }
    // Files of one name from several directories (a search in Finder): they would become one file. The first one is taken.
    {
      QHash<QString, QString> first; QStringList kept, others;
      for (const QString & p : absPathsFrom)
      {
        QString n = QFileInfo(p).fileName().normalized(QString::NormalizationForm_C);
#ifdef Q_OS_MACOS
        if (!toRemote) n = n.toCaseFolded();
#endif
        if (first.contains(n)) others << p; else { first.insert(n, p); kept << p; }
      }
      absPathsFrom = kept;
      if (!others.isEmpty())
        appWarning(&window, T("Copy"), T("There are several files with the same name. Only the first one of each is copied, these are not:\n\n%1%2\n\nCopy them to another directory, or rename them.", others.mid(0, 10).join("\n"), others.size() > 10 ? QString("\n\xE2\x80\xA6") : QString()));
    }
    // overwrite confirmation by basename
    QStringList baseNames; for (const QString & p : absPathsFrom) baseNames << QFileInfo(p).fileName();
    QStringList keepNames = baseNames; QSet<QString> over;
    if (!toRemote || connOpts.protocol == engine::Protocol::Scp)
      keepNames = askUpfront(dest, toDir, baseNames, [&](const QString & n) {
        ExistingFile f;
        for (const QString & p : absPathsFrom) if (QFileInfo(p).fileName() == n)
          for (const engine::DirEntry & e : engine::listLocalDir(s8(QFileInfo(p).absolutePath()))) if (u8(e.name) == n) { f.folder = e.isDir; f.newSize = e.size; f.newTime = e.mtimeSecs; f.newSeconds = e.mtimeHasSeconds; }
        return f; }, &over, xfer.newNames.empty() ? std::function<QString(const QString &)>() : [&](const QString & n) { return u8(engine::nameThere(s8(n), xfer, true)); });
    if (keepNames.isEmpty()) { window.statusBar()->showMessage(T("Import cancelled")); return; }
    QStringList absPaths; for (const QString & p : absPathsFrom) if (keepNames.contains(QFileInfo(p).fileName())) absPaths << p;
    if (toRemote && engine::queueSupported() && !absPaths.isEmpty())
    {
      QStringList names; std::vector<std::string> sources;
      for (const QString & p : absPaths) { names << QFileInfo(p).fileName(); sources.push_back(s8(p)); }
      queueTransfer(nullptr, dest, names, sources, QString(), true, false, toDir, xfer);
      return;
    }
    showQueue();
    std::vector<int> rows; std::vector<std::string> srcs, nm;
    for (const QString & p : absPaths) {
      QFileInfo fi(p);                                    // files AND folders (engine recurses dirs)
      rows.push_back(queueAdd(toRemote ? TN("Upload") : TN("Copy"), fi.absoluteFilePath(), toDir, fi.isDir() ? 0 : fi.size()));
      srcs.push_back(s8(p)); nm.push_back(s8(fi.fileName()));
    }
    if (rows.empty()) return;
    gTransferRunning = true; btnCancel->setEnabled(true);
    auto cancel = std::make_shared<std::atomic<bool>>(false); *currentCancel = cancel;
    if (toRemote && connOpts.protocol != engine::Protocol::Scp) directQuestions(cancel, toDir, true);
    auto curRow = std::make_shared<std::atomic<int>>(rows[0]);
    engine::setProgressSink([&, cancel, curRow](const engine::TransferProgress & tp) -> bool {
      int rowVal = curRow->load(), pct = tp.total > 0 ? (int)(tp.transferred * 100 / tp.total) : 0;
      qint64 cps = tp.cps, eta = (cps > 0 && tp.total > tp.transferred) ? (tp.total - tp.transferred) / cps : 0;
      QMetaObject::invokeMethod(&window, [&, rowVal, pct, cps, eta]{ queuePercent(rowVal, pct); queueCell(rowVal, 5, fmtSpeed(cps)); queueCell(rowVal, 4, fmtEta(eta)); }, Qt::QueuedConnection);
      return cancel->load();
    });
    std::thread([&, over, rows, srcs, nm, destDir, toRemote, dest, xfer, cancel, curRow, leftOutText]{
      int ok = 0, leftOut = 0;
      for (size_t i = 0; i < srcs.size(); ++i) {
        if (cancel->load()) { QMetaObject::invokeMethod(&window, [&, r = rows[i]]{ queueStatus(r, "cancelled"); }, Qt::QueuedConnection); continue; }
        int rowVal = rows[i]; curRow->store(rowVal);
        QMetaObject::invokeMethod(&window, [&, rowVal]{ queueStatus(rowVal, "active"); }, Qt::QueuedConnection);
        engine::LeftOut left;
        std::string err; bool r = toRemote ? engine::uploadToRemote(srcs[i], destDir, &err, false, &xfer, false, &left)
                                            : engine::copyFile(srcs[i], engine::joinPath(destDir, nm[i]), false, over.contains(u8(nm[i])), &err);
        QString status = !r && cancel->load() ? QString("cancelled") : r && left.any ? leftOutText(left.folder, left.kept) : r ? "done" : ("failed" + (err.empty() ? QString() : (": " + u8(err).section('\n', 0, 0))));
        QMetaObject::invokeMethod(&window, [&, rowVal, status, r]{ queueStatus(rowVal, status); if (status == "done") queuePercent(rowVal, 100); }, Qt::QueuedConnection);
        if (r && left.any) ++leftOut; else if (r) ++ok;
      }
      int total = (int)srcs.size();
      QMetaObject::invokeMethod(&window, [&, ok, leftOut, transferred, total, dest, cancel]{ afterEngine(&window, [&, ok, leftOut, transferred, total, dest, cancel]{
        engine::setProgressSink(nullptr); engine::setTransferQuestions(nullptr); gTransferRunning = false; btnCancel->setEnabled(false);
        dest->refresh(); window.statusBar()->showMessage(leftOut > 0 ? T("Imported %1/%2 item(s), %3 left out by the transfer settings", ok, total, leftOut) : T("Imported %1/%2 item(s)", ok, total));
        if (ok + leftOut < total && engine::sessionLost()) offerReconnect(QString());
        else if (ok + leftOut < total && !cancel->load()) appMessage(&window, T("Import"),
          T("%1 of %2 item(s) failed. See the Transfer queue for the error.", total - ok - leftOut, total));
      }); }, Qt::QueuedConnection);
    }).detach();
  };
  left->onDropExternal = right->onDropExternal = [importFiles](FilePanel * to, const QStringList & paths, const QString & folder) { importFiles(to, paths, folder); };

  std::function<void(bool)> dormantDone;       // ...and then, true: it did not go wrong by the user's wish ("Connect all sessions", set below)
  std::function<void()> openDormant;         // connects the tab shown, which is not connected (set below)
  // A remote directory that cannot be opened is an error the user sees (WinSCP does the same),
  // not an empty panel.
  auto listError = [&](const QString & msg) {
    window.statusBar()->showMessage(T("Error listing directory"));
    log("Error listing directory: " + msg);
    // not from inside the panel's own navigation: it would overwrite the listing we come back with
    if (engine::sessionLost() && !reconnecting) { QTimer::singleShot(0, &window, [&, msg]{ afterEngine(&window, [&, msg]{ offerReconnect(msg); }); }); return; }
    if (engine::sessionDormant() && right->isRemote()) { if (openDormant) openDormant(); return; }   // refresh connects it
    appMessage(&window, T("Error"), msg);
  };
  left->onListError = listError; right->onListError = listError;
  // File encryption has no check of its own: names that make no sense are all there is to tell a wrong key by.
  // Said once for a session.
  right->onUndecryptable = [&](int n) {
    static QSet<int> told;
    const int session = engine::shownSessionId();
    log(QString("%1 name(s) in %2 cannot be decrypted with the encryption key of this session.").arg(n).arg(right->path()));
    if (told.contains(session)) return;
    told.insert(session);
    QTimer::singleShot(0, &window, [&, n] { afterEngine(&window, [&, n] {
      appWarning(&window, T("Encryption"), T("The names of %1 file(s) or directories here cannot be decrypted with the encryption key of this site.\n\n"
        "Either the key is not the right one, or they were encrypted with another key. They are shown with the names they have on the server, and "
        "they are downloaded as they are there: still encrypted.\n\nIf the key is wrong, do not upload anything: it would be encrypted with the wrong key.", n));
    }); });
  };

  // Edit-and-watch: a remote file opened in an (external) editor is downloaded to temp and watched; every save uploads it again, over its
  // own session, whichever tab is shown. The copy here is the only one with the user's work until that has succeeded: what fails
  // is said in a window (this one is behind the editor), kept, and asked about before leaving.
  auto * watcher = new QFileSystemWatcher(&window);
  struct OutsideEdit { QString dir; int session = 0, upload = 0; bool again = false; QString problem; bool text = false; };
  static const int kSaveWaits = -2;                      // OutsideEdit::upload: saved, and to be uploaded when the session is free (-1: on the session itself)
  static QHash<QString, OutsideEdit> outside;            // by the path of the copy
  static std::function<void(const QString &)> sendSave;
  static auto saveEnded = [&](const QString & localPath, bool ok, const QString & why) {
    if (!outside.contains(localPath)) return;
    OutsideEdit & e = outside[localPath];
    const QString name = QFileInfo(localPath).fileName();
    e.upload = 0; e.problem = ok ? QString() : why;
    if (e.again) { e.again = false; sendSave(localPath); return; }       // saved once more meanwhile
    if (ok)
    {
      window.statusBar()->showMessage(T("Uploaded %1", name));
      if (right->isRemote() && engine::shownSessionId() == e.session && right->path() == e.dir && engine::engineFree() && !gTransferRunning.load() && !engine::insideEngine()) right->refresh();
      return;
    }
    window.statusBar()->showMessage(T("Upload failed: %1", why));
    log("Not uploaded: " + name + ": " + why);
    QTimer::singleShot(0, &window, [&, localPath, name, why] { afterEngine(&window, [&, localPath, name, why] {
      appWarning(&window, T("Edit"), T("\"%1\" was saved in the editor, but it is not on the server.\n\n%2\n\nYour changes are in\n%3\nuntil FreeSCP is closed. Save it again to try once more.", name, why.trimmed(), localPath)); }); });
  };
  sendSave = [&, enqueueUpload](const QString & localPath) {
    if (!outside.contains(localPath)) return;
    OutsideEdit & e = outside[localPath];
    if (e.upload > 0 || e.upload == -1) { e.again = true; return; }
    // The session works for something else (a long delete, a move): asked now, the engine would answer at its end, and the window would stop until then
    if (!engine::engineFree())
    {
      if (e.upload == kSaveWaits) return;
      e.upload = kSaveWaits; window.statusBar()->showMessage(T("\"%1\" is uploaded when the session is free.", QFileInfo(localPath).fileName()));
      auto * t = new QTimer(&window);
      QObject::connect(t, &QTimer::timeout, &window, [localPath, t] {
        if (outside.contains(localPath) && (!engine::engineFree() || engine::insideEngine())) return;
        t->deleteLater(); t->stop(); if (outside.contains(localPath)) { outside[localPath].upload = 0; sendSave(localPath); } });
      t->start(300); return;
    }
    if (engine::sessionQueues(e.session))
    {
      std::string err; engine::TransferSettings how; how.mode = e.text ? 1 : 0;
      const std::vector<int> ids = engine::queueAdd(true, { s8(localPath) }, s8(e.dir), false, &err, &how, 0, false, e.session, true);
      if (ids.empty()) { saveEnded(localPath, false, u8(err)); return; }
      e.upload = ids[0];
      showQueue();
      queueAdd(TN("Edit-upload"), localPath, e.dir, QFileInfo(localPath).size(), ids[0]);
    }
    else if (e.session == engine::shownSessionId() && engine::sessionReady(e.session))        // a login that cannot be repeated
    {
      e.upload = -1;
      enqueueUpload(localPath, e.dir, TN("Edit-upload"), [localPath](bool ok, const QString & why) { saveEnded(localPath, ok, why); }, e.text);
    }
    else
    {
      bool open = false; for (int i = 0; i < engine::sessionCount(); ++i) open = open || engine::sessionIdAt(i) == e.session;
      saveEnded(localPath, false, !open ? T("Its session has been closed.") : e.session != engine::shownSessionId() ? T("It belongs to another tab, which has a single connection: open that tab and save again.") : T("The session is not connected."));
    }
  };
  savesPolled = [&] {
    for (const QString & path : outside.keys())
      if (const int id = outside.value(path).upload; id > 0 && !(queueState.contains(id) && queueState.value(id).state < engine::QueueItem::Done))
      {
        const engine::QueueItem q = queueState.value(id);
        const bool ok = !queueState.contains(id) || q.state == engine::QueueItem::Done;
        saveEnded(path, ok, q.state == engine::QueueItem::Cancelled ? T("The transfer was cancelled.") : q.error.empty() ? T("It was not transferred.") : u8(q.error));
      }
  };
  static QSet<QString> gone;
  static std::function<void(const QString &)> reupload; reupload = [&, watcher](const QString & localPath) {
    if (!outside.contains(localPath)) return;
    // Some editors delete the file and write a new one. There is nothing to upload in between, and nothing to watch: looked at again until it is there
    if (!QFileInfo::exists(localPath))
    {
      if (gone.contains(localPath)) return;
      gone.insert(localPath); auto * t = new QTimer(&window);
      QObject::connect(t, &QTimer::timeout, &window, [localPath, t] {
        if (outside.contains(localPath) && !QFileInfo::exists(localPath)) return;
        t->stop(); t->deleteLater(); gone.remove(localPath);
        QTimer::singleShot(200, t->parent(), [localPath] { reupload(localPath); }); });        // (a moment for its content)
      t->start(300); return;
    }
    if (QFileInfo::exists(localPath) && !watcher->files().contains(localPath)) watcher->addPath(localPath);  // editors that save-by-rename drop the watch
    sendSave(localPath);
  };
  QObject::connect(watcher, &QFileSystemWatcher::fileChanged, &window, [&window](const QString & p) { afterEngine(&window, [p] { reupload(p); }); });

  // Host-key verification: show the engine's message (fingerprint) + Yes/No instead of auto-accepting.
  // Questions of a login: above all the server's identity (an SSH host key that is not cached or
  // has changed, an untrusted TLS certificate), with WinSCP's buttons. Nothing is trusted unasked.
  engine::setQueryCallback([&](const engine::ServerQuery & q) -> int {
    if (QThread::currentThread() == window.thread()) return askServerQuery(&window, q);
    int answer = -1;                         // an operation with a progress window: its thread waits
    QMetaObject::invokeMethod(&window, [&] { QWidget * front = QApplication::activeModalWidget(); answer = askServerQuery(front != nullptr ? front : &window, q); engine::questionAnswered(); }, Qt::BlockingQueuedConnection);
    return answer;
  });

  engine::setClipboard([](const std::string & t) { QApplication::clipboard()->setText(u8(t)); }, [] { return s8(QApplication::clipboard()->text()); });

  engine::setLocalDeleter([](const std::string & path, std::string * error) {
    QString why;
    const bool ok = gUi.deleteToTrash ? localTrash(u8(path), &why) : localDelete(u8(path), [](const QString &) { return true; }, &why);
    if (!ok && error != nullptr) *error = s8(why);
    return ok;
  });

  // Authentication prompts the stored credentials could not answer: a missing or rejected password,
  // a key passphrase, keyboard-interactive / two-factor challenges, proxy credentials.
  engine::setPromptCallback([&](const engine::PromptRequest & rq, std::vector<std::string> & answers) -> bool {
    return showAuthPrompt(&window, rq, answers);
  });

  // While the engine works on this thread (connecting, listing a directory, ...) it calls this
  // about every 100 ms: the windows repaint instead of freezing. Input is held back - except while
  // the Connecting window is up: it is application-modal, so only it (its Cancel) and the prompts
  // opened on top of it take input. Nothing that runs here may call the engine (see afterEngine).
  engine::setGuiPump([] {
    const bool input = gConnectWindow != nullptr;
    qApp->setProperty("inputHeld", !input);             // (for scripts/e2e/keys.cpp, whose keys do not come from the system)
    QCoreApplication::processEvents(input ? QEventLoop::AllEvents : QEventLoop::ExcludeUserInputEvents);
    qApp->setProperty("inputHeld", false);
  });

  //--- session tabs -------------------------------------------------------
  static int curTab = -1;        // previously-active tab (for save-on-switch)
  static bool tabSwitching = false;
  static QHash<int, QString> tabLook, homes;   // by session: the icon set, the home directory on the server
  // What a tab is besides its session (engine::sessionIdAt): the panels' directories while another tab is
  // shown, the name it was given ("" = the site's name or user@host) and its color.
  struct TabInfo { QString remote, local, name; int color = 0; bool ownSync = false, sync = false; };
  static QHash<int, TabInfo> tabInfo;
  static int curId = 0;                       // the session of the tab shown (tabs can be moved)
  auto tabId = [&](int i) { return tabBar->tabData(i).toInt(); };
  // Synchronize Browsing: of the tab, if its site has it set; else of the window, as it was switched by hand
  static bool windowSync = false, showingSync = false;
  QObject::connect(actSync, &QAction::toggled, [&](bool on) {
    if (showingSync) return;
    if (tabInfo.contains(curId) && tabInfo[curId].ownSync) tabInfo[curId].sync = on; else windowSync = on; });
  auto showSync = [&] {
    const TabInfo t = tabInfo.value(curId);
    showingSync = true; actSync->setChecked(t.ownSync ? t.sync : windowSync); showingSync = false; };
  // "Remember last used directory" (WinSCP: when the session is closed): the directories of tab `i` go to its site
  auto rememberDirs = [&](int i) {
    if (i < 0 || i >= tabBar->count() || engine::sessionDormant(i)) return;
    const engine::ConnectOptions o = engine::sessionOptions(i);
    if (!o.rememberDir || o.siteName.empty()) return;
    const TabInfo t = tabInfo.value(tabId(i));
    rememberSiteDirectories(u8(o.siteName), t.remote, t.local, t.ownSync ? t.sync : windowSync);
  };
  auto keepPaths = [&] {                      // the panels are about to show another tab
    if (curTab >= 0 && curTab < tabBar->count() && (right->isRemote() || engine::sessionLocal(curTab))) { TabInfo & t = tabInfo[tabId(curTab)]; t.remote = right->path(); if (!explorer) t.local = left->path(); }      // (the Explorer leaves the local directory of a site as it is)
  };
  auto tabName = [&](int i) {
    const TabInfo t = tabInfo.value(tabId(i));
    if (t.name.isEmpty() && engine::sessionLocal(i)) { const bool shown = i == curTab && !tabSwitching && !right->isRemote(); return localTabName(shown ? left->path() : t.local, shown ? right->path() : t.remote); }
    return !t.name.isEmpty() ? t.name : u8(engine::sessionLabel(i));
  };
  // WinSCP's tab captions: the session's name; with the directory when another tab has the same one.
  updateTabs = [&] {
    if (!engine::engineFree()) return;        // called again with the next change
    if (tabBar->count() != engine::sessionCount()) return;     // in the middle of opening or closing one
    QStringList names, connected;
    for (int i = 0; i < tabBar->count(); ++i)
    { names << tabName(i); if (!engine::sessionDormant(i) && !engine::sessionLocal(i) && !lostTabs.contains(tabId(i))) connected << names.last(); }
    for (int i = 0; i < tabBar->count(); ++i)
    {
      const int id = tabId(i); const TabInfo t = tabInfo.value(id);
      const bool dormant = engine::sessionDormant(i), lost = lostTabs.contains(id), local = engine::sessionLocal(i);
      QString text = names[i];
      const QString dir = (i == curTab && right->isRemote()) ? right->path() : t.remote;
      if (!dormant && !lost && !local && connected.count(names[i]) > 1 && !dir.isEmpty()) text += " (" + (dir == "/" ? dir : dir.section('/', -1)) + ")";
      text.replace("&", "&&");
      if (tabBar->tabText(i) != text) tabBar->setTabText(i, text);
      // set only when it changes: this runs with every change of a selection
      const QString look = QString("%1/%2").arg(lost ? 1 : 0).arg(t.color);
      if (tabLook.value(id) != look)
      { tabLook[id] = look; tabBar->setTabIcon(i, lost ? window.style()->standardIcon(QStyle::SP_MessageBoxWarning) : local && t.color == 0 ? appIcon("folder") : sessionIcon(t.color)); }
      const QString tip = local ? (i == curTab && !tabSwitching && !right->isRemote() ? left->path() + "\n" + right->path() : t.local + "\n" + t.remote) : lost ? lostTabs.value(id) : dormant ? T("%1\nNot connected", u8(engine::sessionLabel(i))) : u8(engine::sessionLabel(i));
      if (tabBar->tabToolTip(i) != tip) tabBar->setTabToolTip(i, tip);
      const QColor color = dormant ? QApplication::palette().color(QPalette::Disabled, QPalette::Text) : QColor();
      if (tabBar->tabTextColor(i) != color) tabBar->setTabTextColor(i, color);
    }
    const int tint = (curTab >= 0 && (right->isRemote() || engine::sessionLocal(curTab))) ? tabInfo.value(tabId(curTab)).color : 0;
    left->setTint(tint); right->setTint(tint);
    if (curTab >= 0 && curTab < names.size())     {
      // WinSCP: directory - session - program
      const QString dir = right->isRemote() && gUi.pathInTitle != UiOptions::PathNone ? right->path() : QString();
      window.setWindowTitle((dir.isEmpty() ? QString() : (dir == "/" || gUi.pathInTitle == UiOptions::PathFull ? dir : dir.section('/', -1)) + " \xE2\x80\x93 ") + names[curTab] + " \xE2\x80\x93 FreeSCP");
    }
  };
  // Adds the tab of a session just opened (or of one not connected yet), the engine's last one.
  auto addTab = [&](const engine::ConnectOptions & o, const QString & name) {
    const int id = engine::sessionIdAt(engine::sessionCount() - 1);
    TabInfo t; t.name = !name.isEmpty() ? name : u8(o.siteName); t.color = o.color;
    t.remote = u8(o.remoteDir); t.local = u8(o.localDir);
    t.ownSync = t.sync = o.syncBrowsing;
    tabInfo[id] = t;
    const bool was = tabSwitching; tabSwitching = true;
    const int i = tabBar->addTab(o.protocol == engine::Protocol::Rclone ? u8(o.host) : u8(o.user) + "@" + u8(o.host));
    tabBar->setTabData(i, id);
    tabSwitching = was;
    return i;
  };
  // After a successful connect: add a tab for the new (already-active) bridge session.
  auto addSessionTab = [&](const engine::ConnectOptions & o) {
    const int i = addTab(o, QString());
    tabSwitching = true; tabBar->setCurrentIndex(i); tabSwitching = false;
    curTab = i; curId = tabId(i);
    keepPaths(); showSync(); updateTabs();
  };
  // What the window knows of the active session's server (Open Terminal, Home Directory...)
  auto takeSession = [&] {
    right->setOff(false); right->resetTree();          // (two servers can have the same name)
    connOpts = engine::sessionOptions();
    connHost = u8(connOpts.host); connUser = u8(connOpts.user); connPort = connOpts.port;
    connSsh = (connOpts.protocol == engine::Protocol::Sftp || connOpts.protocol == engine::Protocol::Scp);
    remoteHome = homes.value(engine::shownSessionId(), "/");
  };
  // The transfer settings preset whose rule is for what the panels show (WinSCP's TransferPresetAutoSelect): after
  // every change of directory, and of the session - then once, when both panels show the new one's.
  static int presetHold = 0;
  static QString presetNote;
  auto autoSelectPreset = [&] {
    if (presetHold > 0 || curTab < 0 || !right->isRemote()) return;
    engine::TransferRule here; here.hostName = s8(connHost); here.userName = s8(connUser); here.remoteDir = s8(right->path()); here.localDir = explorer ? std::string() : s8(left->path());      // (WinSCP's Explorer has none to go by)
    presets::Announcement a;
    if (!presets::autoSelect(here, &a)) return;
    log(a.title);
    if (!presets::store().announce) { window.statusBar()->showMessage(a.title); return; }
    const bool waiting = !presetNote.isEmpty();
    presetNote = a.title + "\n\n" + a.details;
    if (!waiting) QTimer::singleShot(0, &window, [&] { afterEngine(&window, [&] {
      const QString text = presetNote; presetNote.clear();
      if (uiScripted()) { appInformation(&window, T("Information"), text); return; }
      QMessageBox box(&window); ownMessageBox(box); box.setWindowTitle(T("Information")); box.setIcon(QMessageBox::Information); box.setTextFormat(Qt::PlainText);
      box.setText(text.section("\n\n", 0, 0)); setPlainInformativeText(box, text.section("\n\n", 1));
      auto * never = new QCheckBox(T("Never show this message a&gain")); box.setCheckBox(never);
      box.setEscapeButton(box.addButton(QMessageBox::Ok)); auto * conf = box.addButton(T("&Configure\xE2\x80\xA6"), QMessageBox::ActionRole);
      box.exec();
      if (never->isChecked()) { presets::Store s = presets::store(); s.announce = false; presets::setStore(s); }
      if (box.clickedButton() == conf) presets::configure(&window);
    }); });
  };
  left->onDirectoryLoaded = [&, autoSelectPreset] { autoSelectPreset(); };
  right->onDirectoryLoaded = [&, autoSelectPreset] { autoSelectPreset(); };
  // while the panels are changed to another session
  struct PresetHold { std::function<void()> then; explicit PresetHold(const std::function<void()> & f) : then(f) { ++presetHold; } ~PresetHold() { if (--presetHold == 0) then(); } };
  bool leaveDormant = false;                   // the tab shown next is not to be connected
  QList<int> connectAll;                       // ids of the tabs still to be connected, and the one to go back to
  openDormant = [&] {
    static bool opening = false;
    if (opening) return;
    opening = true;
    QTimer::singleShot(0, &window, [&] { afterEngine(&window, [&] {
      opening = false;
      if (!engine::sessionDormant() || gTransferRunning.load() || reconnecting) { if (dormantDone) dormantDone(false); return; }
      const QString remote = tabInfo.value(curId).remote;
      window.statusBar()->showMessage(T("Connecting\xE2\x80\xA6"));
      log("Connecting to " + u8(engine::sessionLabel(engine::activeSession())) + " \xE2\x80\xA6");
      reconnecting = true;
      const engine::ConnectResult r = connectShowing(engine::sessionOptions(), true);
      reconnecting = false;
      if (!r.ok)
      {
        log(r.cancelled ? QString("Connection cancelled.") : "FAILED: " + u8(r.error));
        window.statusBar()->showMessage(r.cancelled ? T("Not connected") : T("Connection failed"));
        if (!r.cancelled) appMessage(&window, T("Login"), u8(r.error));
        updateTabs();
        if (dormantDone) dormantDone(!r.cancelled);
        return;
      }
      homes[engine::shownSessionId()] = u8(r.currentDir);
      takeSession();
      log("Connected. Remote directory: " + u8(r.currentDir));
      right->navigate(u8(r.currentDir));
      if (!remote.isEmpty() && remote != right->path()) right->navigate(remote);
      window.statusBar()->clearMessage();
      readSessionStatus(); refreshPanelRoles(); updateTabs();
      if (dormantDone) dormantDone(true);
    }); });
  };
  // the local directory of a session: of the local panel, if there is one
  auto openLocal = [&](const QString & dir) { if (!explorer && !dir.isEmpty()) left->navigate(dir); };
  // no session: two local panels; in the Explorer an empty one (it shows the server only)
  auto showNoSession = [&] {
    if (!explorer) { right->setLocal(); right->navigate(u8(engine::homeDir())); return; }
    right->setRemote(QString()); right->showNothing(QString()); right->clearHistory(); right->setOff(true);
    updateStatuses();
  };
  // Two local panels (WinSCP's local tab); a directory that is gone leaves the panel where it is, or at home
  auto showLocalTab = [&](const QString & leftDir, const QString & rightDir) {
    connOpts = engine::ConnectOptions(); connHost.clear(); connUser.clear(); connPort = 22; connSsh = false;
    right->setOff(false); right->setLocal(); right->clearHistory();
    openLocal(leftDir);
    right->navigate(!rightDir.isEmpty() && QDir(rightDir).exists() ? rightDir : u8(engine::homeDir()));
    actDisconnect->setEnabled(true);
    readSessionStatus(); refreshPanelRoles(); updateTabs();
  };
  // Switch panels to reflect tab i (assumes engine session i is/should be active).
  auto activateTab = [&](int i) {
    PresetHold hold(autoSelectPreset);
    engine::switchSession(i);
    curTab = i; curId = tabId(i);
    showSync();
    const TabInfo st = tabInfo.value(curId);
    if (engine::sessionLocal(i))
    {
      showLocalTab(st.local, st.remote);
      return;
    }
    takeSession();
    right->setRemote(u8(engine::sessionLabel(i)));
    actDisconnect->setEnabled(true);
    if (engine::sessionDormant())
    {
      right->showNothing(st.remote.isEmpty() ? QString("/") : st.remote);
      openLocal(st.local);
      readSessionStatus(); refreshPanelRoles(); updateTabs();
      if (!leaveDormant) openDormant();
      return;
    }
    if (engine::sessionLost())
    {
      // lost while in the background (marked by the upkeep timer): Reconnect first, back into the
      // tab's own directory - listing it now would only fail
      right->showNothing(st.remote);
      openLocal(st.local);
      readSessionStatus(); refreshPanelRoles(); updateTabs();
      const QString dir = st.remote;
      QTimer::singleShot(0, &window, [&, dir] { afterEngine(&window, [&, dir] { offerReconnect(QString(), dir); }); });
      return;
    }
    if (!st.remote.isEmpty()) right->navigate(st.remote);
    openLocal(st.local);
    readSessionStatus(); refreshPanelRoles(); updateTabs();
  };
  QObject::connect(tabBar, &QTabBar::currentChanged, [&](int i) {
    if (tabSwitching || i < 0) return;
    if (tabId(i) == curId) return;                                       // the tab shown was moved
    // not while a batch runs: its remaining files (and a move's deletes) would go to the other server
    if (gTransferRunning.load() && curTab >= 0 && curTab < tabBar->count() && i != curTab)
    {
      tabSwitching = true; tabBar->setCurrentIndex(curTab); tabSwitching = false;
      window.statusBar()->showMessage(T("Transfer in progress\xE2\x80\xA6 the tab can be changed when it has finished"));
      return;
    }
    connectAll.clear();                       // the user wants to see this one
    keepPaths();
    tabSwitching = true; activateTab(i); tabSwitching = false;
  });
  // Preferences > Window > "Connect all sessions of opened workspace or site folder": one after the other, each shown while it connects - it may have
  // something to ask - and the first one again in the end. Who cancels one, or goes to another tab, stops it.
  dormantDone = [&](bool goOn) {
    if (!goOn) connectAll.clear();
    if (connectAll.isEmpty()) return;
    QTimer::singleShot(0, &window, [&] { afterEngine(&window, [&] {
      while (!connectAll.isEmpty())
      {
        const int id = connectAll.takeFirst(); int at = -1;
        for (int i = 0; i < tabBar->count(); ++i) if (tabId(i) == id) at = i;
        if (at < 0 || at == curTab) continue;
        if (!connectAll.isEmpty() && !engine::sessionDormant(at)) continue;
        // (back to the first one: if it could not be connected, once is enough)
        leaveDormant = connectAll.isEmpty();
        if (gTransferRunning.load() || reconnecting) { connectAll.clear(); return; }
        keepPaths();
        tabSwitching = true; tabBar->setCurrentIndex(at); activateTab(at); tabSwitching = false; leaveDormant = false;
        return;
      }
    }); });
  };
  // Dragging a tab to another place (WinSCP): the engine's sessions are kept in the order of the tabs.
  // Not while a batch runs - it holds the engine.
  struct TabMouse : QObject
  {
    QTabBar * bar = nullptr;
    bool eventFilter(QObject *, QEvent * ev) override
    { if (ev->type() == QEvent::MouseButtonPress) bar->setMovable(!gTransferRunning.load() && !engine::insideEngine()); return false; }
  };
  auto * tabMouse = new TabMouse; tabMouse->setParent(&window); tabMouse->bar = tabBar; tabBar->installEventFilter(tabMouse);
  QObject::connect(tabBar, &QTabBar::tabMoved, [&](int from, int to) {
    engine::moveSession(from, to);
    for (int i = 0; i < tabBar->count(); ++i) if (tabId(i) == curId) curTab = i;
    updateTabs();
  });
  // WinSCP asks before it ends the transfers of a session (0 = of all of them)
  auto mayEndTransfers = [&](int session) -> bool {
    if (session == 0 && gTransferRunning.load())
    {
      if (appWarning(&window, T("Confirm"), T("A transfer is running. Do you want to close FreeSCP anyway?\n\nWarning: Pressing 'OK' will terminate it immediately."),
                     QMessageBox::Ok | QMessageBox::Cancel, QMessageBox::Ok, QMessageBox::Cancel) != QMessageBox::Ok) return false;
    }
    if (!engine::queueBusy(session) && !(session == 0 && !erasing.empty())) return true;
    return appWarning(&window, T("Confirm"), T("There are still some background transfers in queue. Do you want to disconnect anyway?\n\n"
                      "Warning: Pressing 'OK' will terminate all transfers immediately."), QMessageBox::Ok | QMessageBox::Cancel, QMessageBox::Ok, QMessageBox::Cancel) == QMessageBox::Ok;
  };
  std::function<void()> noSessionLeft;         // the last tab has been closed (set below)
  auto closeTab = [&](int i) {
    if (busy() || i < 0 || i >= tabBar->count()) return;
    const int id = engine::sessionIdAt(i);
    if (!mayEndTransfers(id)) return;
    keepPaths();                              // of the tab shown, which may be another one
    rememberDirs(i);
    tabSwitching = true;
    engine::closeSession(i);
    tabBar->removeTab(i);
    tabInfo.remove(id); lostTabs.remove(id); tabLook.remove(id); homes.remove(id);
    if (id != curId && tabBar->count() > 0)   // a tab in the background: the panels stay as they are
    {
      for (int k = 0; k < tabBar->count(); ++k) if (tabId(k) == curId) curTab = k;
      tabBar->setCurrentIndex(curTab);
      tabSwitching = false; updateTabs();
      return;
    }
    if (tabBar->count() == 0) {
      curTab = -1; curId = 0; showSync(); left->setTint(0); right->setTint(0);
      showNoSession();
      actDisconnect->setEnabled(false); window.setWindowTitle("FreeSCP");
      readSessionStatus(); refreshPanelRoles();
      if (noSessionLeft) QTimer::singleShot(0, &window, noSessionLeft);
    } else {
      int ni = qMin(i, tabBar->count() - 1);
      tabBar->setCurrentIndex(ni); activateTab(ni);
    }
    tabSwitching = false;
  };
  QObject::connect(tabBar, &QTabBar::tabCloseRequested, [&](int i) { closeTab(i); });

  //--- operations ---------------------------------------------------------
  // After a successful connect (interactive or scripted): show the session in the remote panel.
  auto sessionOpened = [&](const engine::ConnectOptions & o, const engine::ConnectResult & r) {
    PresetHold hold(autoSelectPreset);
    right->setRemote(QString("%1@%2").arg(u8(o.user), u8(o.host)));
    homes[engine::shownSessionId()] = u8(r.currentDir);
    takeSession();
    right->navigate(u8(r.currentDir));
    // The site's directories (Advanced > Directories). Like WinSCP, a remote directory that cannot
    // be opened is reported and the session stays in the home directory.
    if (!o.remoteDir.empty() && u8(o.remoteDir) != right->path()) right->navigate(u8(o.remoteDir));
    openLocal(u8(o.localDir));
    right->onActivated();
    actDisconnect->setEnabled(true);
    QString route = routeSummary(o);
    log("Connected" + (route.isEmpty() ? QString() : " (" + route + ")") + ". Remote directory: " + u8(r.currentDir));
    addSessionTab(o);                         // open a tab for this session
    readSessionStatus(); refreshPanelRoles();
  };
  auto connectWith = [&](const engine::ConnectOptions & o) -> bool {
    window.statusBar()->showMessage(T("Connecting\xE2\x80\xA6"));
    QString route = routeSummary(o);
    log(QString("Connecting to %1:%2%3 \xE2\x80\xA6").arg(u8(o.host)).arg(o.port).arg(route.isEmpty() ? QString() : " via " + route));
    QApplication::processEvents();
    // Remember where the current tab is before another session takes over the panels (it used to
    // come back at the directory it was opened in, not the one the user had navigated to).
    keepPaths();
    engine::ConnectResult r = connectShowing(o, false);
    if (r.cancelled)
    {
      log("Connection cancelled.");
      window.statusBar()->showMessage(T("Connection cancelled"));
      return false;
    }
    if (!r.ok)
    {
      log("FAILED: " + u8(r.error));
      appMessage(&window, T("Login"), u8(r.error));
      window.statusBar()->showMessage(T("Connection failed"));
      return false;
    }
    sessionOpened(o, r);
    window.statusBar()->clearMessage();      // not "Connecting..." left behind
    return true;
  };
  // A new tab with two local panels. As in WinSCP the left one stays where it is, and the right one is there, too, if it showed a server
  auto addLocalTab = [&](const QString & leftDir, const QString & rightDir, const QString & name = QString()) {
    if (explorer || busy()) return;
    keepPaths();
    const int i = engine::addLocalSession();
    engine::ConnectOptions o; o.localDir = s8(leftDir); o.remoteDir = s8(rightDir);
    addTab(o, name);
    tabSwitching = true; tabBar->setCurrentIndex(i); activateTab(i); tabSwitching = false;
    updateTabs(); left->onActivated();
  };
  auto newLocalTab = [&, addLocalTab] { addLocalTab(left->path(), right->isRemote() ? left->path() : right->path()); };
  //--- several sessions at once: a site folder or a workspace -----------------
  // A tab each; the first one connects, the others when they are shown (as WinSCP).
  auto openTabs = [&](const QList<WorkspaceTab> & tabs) {
    if (tabs.isEmpty() || busy()) return;
    keepPaths();
    int first = -1; QList<int> rest;
    for (const WorkspaceTab & t : tabs)
    {
      if (t.local && explorer) continue;                    // (it has one panel)
      if (t.local) engine::addLocalSession(); else engine::addDormantSession(t.o);
      const int i = addTab(t.o, t.title);
      if (first < 0) first = i; else if (!t.local) rest << tabId(i);
    }
    if (first < 0) return;
    connectAll.clear();
    if (!rest.isEmpty() && QSettings().value("workspace/connectAll", false).toBool()) connectAll = rest << tabId(first);
    const bool waits = !connectAll.isEmpty() && engine::sessionLocal(first);
    tabSwitching = true; tabBar->setCurrentIndex(first); activateTab(first); tabSwitching = false;
    updateTabs(); right->onActivated();
    if (waits) dormantDone(true);              // (nothing to connect in the first one)
  };
  auto openSiteFolder = [&](const QString & folder) {
    secrets::askAgain();
    QList<WorkspaceTab> tabs;
    for (const QString & n : sitesIn(folder)) { WorkspaceTab t; if (loadSite(n, t.o)) tabs << t; }
    openTabs(tabs);
  };
  auto openWorkspace = [&](const QString & name) {
    secrets::askAgain();
    const QList<WorkspaceTab> tabs = loadWorkspace(name);
    if (tabs.isEmpty()) { appMessage(&window, T("Workspace"), T("There is nothing to open in the workspace '%1': its sites do not exist anymore.", name)); return; }
    QSettings().setValue("workspace/last", name);
    openTabs(tabs);
  };
  auto storeWorkspace = [&](const QString & name, bool passwords) {
    keepPaths();
    QList<WorkspaceTab> tabs;
    for (int i = 0; i < tabBar->count(); ++i)
    {
      const TabInfo t = tabInfo.value(tabId(i));
      WorkspaceTab w; w.o = engine::sessionOptions(i); w.local = engine::sessionLocal(i);
      w.title = (t.name == u8(w.o.siteName)) ? QString() : t.name;
      w.o.color = t.color; w.o.remoteDir = s8(t.remote); w.o.localDir = s8(t.local);
      tabs << w;
    }
    saveWorkspace(name, tabs, passwords);
    QSettings().setValue("workspace/last", name);
  };
  auto workspaceName = [] {                   // WinSCP: the last one, the automatic one, "My Workspace"
    QSettings st;
    const QString last = st.value("workspace/last").toString(), automatic = st.value("workspace/autoName").toString();
    return !last.isEmpty() ? last : !automatic.isEmpty() ? automatic : T("My Workspace");
  };
  auto saveWorkspaceAs = [&](bool enableAutomatic) -> bool {
    if (busy() || tabBar->count() == 0) return false;
    QDialog d(&window); d.setWindowTitle(T("Save workspace as")); d.setMinimumWidth(360);
    auto * lay = new QVBoxLayout(&d);
    auto * name = new QComboBox; name->setObjectName("workspaceName"); name->setEditable(true);
    name->addItems(workspaceNames()); name->setCurrentText(workspaceName());
    auto * l = new QLabel(T("&Save workspace as:")); l->setBuddy(name);
    auto * automatic = new QCheckBox(T("Enable &automatic saving of this workspace")); automatic->setObjectName("workspaceAuto");
    automatic->setChecked(enableAutomatic || QSettings().value("workspace/auto", false).toBool());
    // of the sessions that are no saved sites; suggested if they are protected
    bool any = false;
    for (int i = 0; i < tabBar->count(); ++i)
    { const engine::ConnectOptions o = engine::sessionOptions(i); any = any || (!engine::sessionLocal(i) && o.siteName.empty() && !(o.password + o.proxyPassword + o.tunnelPassword + o.s3Token + o.ftpAccount + o.certPass + o.encryptKey).empty()); }
    const bool isProtected = secrets::masterEnabled() || secrets::keychainEnabled();
    auto * passwords = new QCheckBox(secrets::masterEnabled() ? T("Save &passwords (protected by master password)") : isProtected ? T("Save &passwords") : T("Save &passwords (not recommended)"));
    passwords->setObjectName("workspacePasswords"); passwords->setEnabled(any); passwords->setChecked(any && isProtected);
    auto * hint = new QLabel(T("Sessions that are not saved sites ask for their passwords if these are not saved."));
    hint->setWordWrap(true); hint->setStyleSheet("color: gray;");
    auto * bb = new QDialogButtonBox(QDialogButtonBox::Ok | QDialogButtonBox::Cancel);
    bb->button(QDialogButtonBox::Ok)->setObjectName("dialogOk");
    lay->addWidget(l); lay->addWidget(name); lay->addWidget(passwords); lay->addWidget(hint); lay->addWidget(automatic); lay->addWidget(bb);
    QObject::connect(bb, &QDialogButtonBox::rejected, &d, &QDialog::reject);
    QObject::connect(bb, &QDialogButtonBox::accepted, &d, [&] {
      const QString n = name->currentText().trimmed();
      if (n.isEmpty()) return;
      if (n.contains('/')) { appMessage(&d, T("Workspace"), T("A workspace name cannot contain '/'.")); return; }
      if (siteFolders().contains(n)) { appMessage(&d, T("Workspace"), T("'%1' is site folder, not workspace.", n)); return; }
      if (passwords->isChecked()) { secrets::askAgain(); if (!secrets::unlock(&d)) return; }
      d.accept();
    });
    if (execDialog(d, "workspace") != QDialog::Accepted) return false;
    const QString n = name->currentText().trimmed();
    storeWorkspace(n, passwords->isChecked());
    QSettings st; st.setValue("workspace/auto", automatic->isChecked());
    if (automatic->isChecked() && any) st.setValue("workspace/autoPasswords", passwords->isChecked());
    if (automatic->isChecked()) st.setValue("workspace/autoName", n);
    window.statusBar()->showMessage(T("Workspace saved: %1", n));
    return true;
  };
  auto doSaveWorkspace = [&] { saveWorkspaceAs(false); };

  //--- the file list below the queue ---
  auto showQueueFiles = [&, queueFiles] {
    static int shownId = 0; static size_t shownCount = 0; static bool shownRunning = false; static std::string shownLast;
    if (queueFiles->isHidden()) return;
    const QModelIndex ix = queueView->currentIndex();
    const int id = ix.isValid() ? queueModel->item(ix.row(), 0)->data(QIdRole).toInt() : queueModel->rowCount() > 0 ? queueModel->item(0, 0)->data(QIdRole).toInt() : 0;
    const std::vector<std::string> files = id > 0 ? engine::queueFiles(id) : std::vector<std::string>();
    const bool running = queueState.contains(id) && queueState.value(id).state < engine::QueueItem::Done;
    const std::string last = files.empty() ? std::string() : files.back();
    if (id == shownId && files.size() == shownCount && running == shownRunning && last == shownLast) return;
    if (id != shownId || files.size() < shownCount) { queueFiles->clear(); shownCount = 0; }
    // the last one shown turned out to be a directory: the files in it take its place
    if (shownCount > 0 && files[shownCount - 1] != shownLast) delete queueFiles->takeTopLevelItem((int)--shownCount);
    QString base = u8(queueState.value(id).source); base = base.left(base.lastIndexOf('/') + 1);
    const QBrush dim = QApplication::palette().brush(QPalette::Disabled, QPalette::Text), normal = QApplication::palette().brush(QPalette::Active, QPalette::Text);
    if (queueFiles->topLevelItemCount() > 0) queueFiles->topLevelItem(queueFiles->topLevelItemCount() - 1)->setForeground(0, dim);
    QList<QTreeWidgetItem *> more;
    for (size_t i = shownCount; i < files.size(); ++i)
    { const QString n = u8(files[i]); auto * it = new QTreeWidgetItem({ n.startsWith(base) ? n.mid(base.size()) : n }); it->setForeground(0, dim); more << it; }
    queueFiles->addTopLevelItems(more);
    // the one being transferred is at the end
    if (running && queueFiles->topLevelItemCount() > 0) { auto * last = queueFiles->topLevelItem(queueFiles->topLevelItemCount() - 1); last->setForeground(0, normal); queueFiles->scrollToItem(last); }
    shownId = id; shownCount = files.size(); shownRunning = running; shownLast = last;
  };
  QObject::connect(queueView->selectionModel(), &QItemSelectionModel::currentChanged, &window, showQueueFiles);
  auto setQueueFiles = [&, queueFiles, showQueueFiles](bool on) { queueFiles->setVisible(on); QSettings().setValue("queue/fileList", on); showQueueFiles(); };

  //--- Once Empty: what happens when the last transfer has ended (for this time only, as in WinSCP) ---
  enum { OnceIdle = opwindow::Idle, OnceDisconnect = opwindow::Disconnect, OnceSleep = opwindow::Sleep, OnceShutDown = opwindow::ShutDown };
  static int onceEmpty = OnceIdle;
  static int onceSession = 0;                    // ...the session it was done in
  static bool onceOperation = false;             // chosen in the progress window of an operation ("Once Finished"), which has ended
  auto anythingQueued = [] { return engine::queueBusy() || !erasing.empty() || gTransferRunning.load() || !exportsWaiting.isEmpty() || !batches.isEmpty(); };
  std::function<void()> disconnectNow;           // set below
  std::function<void(int)> disconnectOther;      // a session that is not the one shown, by its id
  auto checkOnceEmpty = [&, anythingQueued] {
    static bool deciding = false;
    if (onceEmpty == OnceIdle || deciding || engine::insideEngine() || QApplication::activeModalWidget() != nullptr) return;
    // After an operation it is its session that is to be disconnected: not the one that is shown by now, and no other one's transfers matter
    if (onceOperation && onceEmpty == OnceDisconnect)
    {
      if (gTransferRunning.load() || engine::queueBusy(onceSession)) return;
      if (!engine::sessionReady(onceSession)) { onceEmpty = OnceIdle; onceOperation = false; return; }
      if (engine::shownSessionId() != onceSession)
      {
        if (!engine::engineFree()) return;
        onceEmpty = OnceIdle; onceOperation = false; if (disconnectOther) disconnectOther(onceSession);
        return;
      }
    }
    else if (anythingQueued()) return;
    deciding = true;
    const int what = onceEmpty; onceEmpty = OnceIdle;
    const bool operation = onceOperation; onceOperation = false;
    QTimer::singleShot(0, &window, [&, what, operation, anythingQueued] { afterEngine(&window, [&, what, operation, anythingQueued] {
      struct Done { ~Done() { deciding = false; } } done;
      if (what == OnceSleep || what == OnceShutDown)
      {
        QueryView q; q.title = T("Confirm"); q.icon = QMessageBox::Question;
        q.mainInstruction = what == OnceSleep ? T("The computer is going to sleep.") : T("The computer is going to be shut down.");
        q.message = operation ? T("Operation was completed") : T("All background transfers were finished.");
        q.buttons = QStringList{ what == OnceSleep ? T("Sleep") : T("Shut Down"), T("Cancel") }; q.cancelIndex = 1;
        q.timeoutMs = uiScripted() && !qEnvironmentVariableIsEmpty("FREESCP_COUNTDOWN_MS") ? qEnvironmentVariableIntValue("FREESCP_COUNTDOWN_MS") : 60000; q.timeoutIndex = 0;
        q.poll = anythingQueued; q.pollMs = 500;             // something was dragged out or saved in an editor meanwhile
        const int answer = askQuery(&window, q);
        if (answer == -2) { onceEmpty = what; onceOperation = operation; return; }      // ...then once that has ended
        if (answer != 0 && answer != -3) { window.statusBar()->showMessage(T("Cancelled")); return; }
      }
      if (disconnectNow) disconnectNow();
      log(operation ? "Operation was successfully completed. Connection was closed." : "All background transfers were finished. Connection was closed.");
      window.statusBar()->showMessage(operation ? T("Operation was successfully completed. Connection was closed.") : T("All background transfers were finished. Connection was closed."));
      QString error;
      if (what == OnceSleep && !power::sleep(&error)) appMessage(&window, T("Sleep Computer"), T("The computer could not be put to sleep.\n\n%1", error));
      if (what == OnceShutDown)
      {
        if (uiScripted()) { power::shutDown(&error); return; }
        if (!window.close()) return;                          // an editor with changes, for example
        if (!power::shutDown(&error)) appMessage(nullptr, T("Shut Down Computer"), T("The computer could not be shut down.\n\n%1", error));
      }
    }); });
  };
  auto fillOnceEmpty = [anythingQueued](QMenu * m) {
    m->clear();
    for (int i = OnceIdle; i <= OnceShutDown; ++i)
    { QAction * a = m->addAction(T(opwindow::kOnceNames[i]), [i] { onceEmpty = i; onceOperation = false; }); a->setCheckable(true); a->setChecked(onceEmpty == i); a->setEnabled(anythingQueued()); }
  };
  auto fillQueueOptions = [&, resetQueueColumns, queueBar, queueFiles, setQueueFiles, fillOnceEmpty](QMenu * m, bool once) {
    m->clear();
    static const char * const modes[] = { TN("&Show"), TN("Hide when &Empty"), TN("&Hide") };
    for (int i = 0; i < 3; ++i)
    {
      QAction * a = m->addAction(T(modes[i]), [&, i] {
        gUi.queueView = i; QSettings().setValue("queue/view", i);
        queueDock->setVisible(i == UiOptions::QueueShow || (i == UiOptions::QueueHideWhenEmpty && queueModel->rowCount() > 0)); });
      a->setCheckable(true); a->setChecked(gUi.queueView == i);
    }
    m->addSeparator();
    QAction * t = m->addAction(T("&Toolbar"), [queueBar] { const bool on = queueBar->isHidden(); queueBar->setVisible(on); QSettings().setValue("queue/toolbar", on); }); t->setCheckable(true); t->setChecked(!queueBar->isHidden());
    QAction * f = m->addAction(T("&File List"), [setQueueFiles, queueFiles] { setQueueFiles(queueFiles->isHidden()); }); f->setCheckable(true); f->setChecked(!queueFiles->isHidden());
    m->addSeparator(); m->addAction(T("&Reset Columns Layout"), resetQueueColumns);
    if (!once) return;
    m->addSeparator();
    QMenu * o = m->addMenu(T("Once &Empty")); fillOnceEmpty(o); o->setEnabled(o->actions().value(0)->isEnabled());
  };
  queuePolled = [showQueueFiles, checkOnceEmpty] { showQueueFiles(); checkOnceEmpty(); };
  fillQueueMenu = [&, fillOnceEmpty, fillQueueOptions](QMenu * m) {
    QMenu * o = m->addMenu(T("Once &Empty")); fillOnceEmpty(o); o->setEnabled(o->actions().value(0)->isEnabled());
    fillQueueOptions(m->addMenu(T("&Options")), false);
  };

  //--- what can be done with the current tab (WinSCP's tab menu) ----------------
  auto doRenameTab = [&](const QString & typed) {
    if (curTab < 0) return;
    if (typed.contains('/')) { appMessage(&window, T("Rename tab"), T("A tab name cannot contain '/'.")); return; }
    TabInfo & t = tabInfo[curId];
    t.name = typed.trimmed().isEmpty() ? u8(engine::sessionOptions().siteName) : typed.trimmed();
    updateTabs();
  };
  auto askRenameTab = [&] {
    if (busy() || curTab < 0) return;
    bool okIn = false;
    const QString name = QInputDialog::getText(&window, T("Rename tab"), T("&New tab name:"), QLineEdit::Normal, tabName(curTab), &okIn);
    if (okIn && name != tabName(curTab)) doRenameTab(name);
  };
  auto setTabColor = [&](int color) { if (curTab < 0) return; tabInfo[curId].color = color; updateTabs(); };
  // the active session as a site: where the panels are now, the tab's color
  auto currentAsSite = [&] {
    engine::ConnectOptions o = engine::sessionOptions();
    const TabInfo t = tabInfo.value(curId);
    o.color = t.color; o.remoteDir = s8(right->path()); o.localDir = s8(explorer ? t.local : left->path());
    return o;
  };
  auto doDuplicateTab = [&] {
    if (busy() || curTab < 0) return;
    const QString name = tabInfo.value(curId).name;
    if (engine::sessionLocal()) { const int color = tabInfo.value(curId).color; addLocalTab(left->path(), right->path(), name); setTabColor(color); return; }
    const engine::ConnectOptions o = currentAsSite();
    if (engine::sessionDormant()) { WorkspaceTab t; t.o = o; t.title = name; openTabs({ t }); return; }
    if (connectWith(o)) doRenameTab(name.contains('/') ? QString() : name);
  };
  auto doDisconnectSession = [&] {
    if (busy() || curTab < 0 || engine::sessionDormant() || engine::sessionLocal() || !mayEndTransfers(curId)) return;
    keepPaths(); rememberDirs(curTab);
    engine::disconnectSession();
    lostTabs.remove(curId);
    right->showNothing(tabInfo.value(curId).remote);
    readSessionStatus(); refreshPanelRoles(); updateTabs();
    window.statusBar()->showMessage(T("Disconnected")); log("Disconnected.");
  };
  disconnectOther = [&](int id) {
    for (int i = 0; i < tabBar->count(); ++i) if (engine::sessionIdAt(i) == id) { engine::disconnectSession(i); lostTabs.remove(id); updateTabs(); }
    log("Operation was successfully completed. Connection was closed."); window.statusBar()->showMessage(T("Operation was successfully completed. Connection was closed.")); };
  disconnectNow = [&, doDisconnectSession] { if (engine::remoteConnected()) doDisconnectSession(); };
  auto doReconnectSession = [&] {
    if (busy() || curTab < 0) return;
    if (engine::sessionLost()) { keepPaths(); engine::disconnectSession(); lostTabs.remove(curId); }
    if (engine::sessionDormant()) openDormant();
  };
  auto doSaveAsSite = [&] {
    if (busy() || curTab < 0 || engine::sessionLocal()) return;
    engine::ConnectOptions o = currentAsSite();
    const QString from = savedSiteNames().contains(u8(o.siteName)) ? u8(o.siteName) : QString();
    QString name = !from.isEmpty() ? from : tabName(curTab).replace('/', '_');
    const bool any = !o.password.empty() || !o.proxyPassword.empty() || !o.tunnelPassword.empty() || !o.s3Token.empty() || !o.ftpAccount.empty() || !o.certPass.empty();
    bool savePassword = true;
    if (!askSiteName(&window, from, name, any ? &savePassword : nullptr)) return;
    if (!savePassword) { o.password.clear(); o.proxyPassword.clear(); o.tunnelPassword.clear(); o.s3Token.clear(); o.ftpAccount.clear(); o.certPass.clear(); }
    if (!saveSite(name, o)) { appMessage(&window, T("Save session as site"), siteNotSaved()); return; }
    engine::setSiteName(s8(name));
    tabInfo[curId].name = name; updateTabs();
    window.statusBar()->showMessage(T("Site saved: %1", name));
  };
  auto doChangePassword = [&] {
    if (busy() || curTab < 0 || !engine::remoteCapable(engine::Capability::ChangePassword)) return;
    std::string now, error;
    window.statusBar()->showMessage(T("Changing password\xE2\x80\xA6"));
    const engine::ConnectOptions before = engine::sessionOptions();
    const bool ok = engine::changePassword(now, &error);
    window.statusBar()->clearMessage();
    if (!ok) { if (!error.empty()) appMessage(&window, T("Change password"), u8(error)); return; }       // (cancelled: nothing to say)
    takeSession();
    const QString note = passwordChanged(before, now);
    appInformation(&window, T("Change password"), T("Password has been changed.") + (note.isEmpty() ? QString() : "\n\n" + note));
  };
  auto doInstallKey = [&] {
    if (busy() || curTab < 0 || !engine::remoteConnected()) return;
    // a session that encrypts files would encrypt this one, too: the key goes over a connection of its own
    const engine::ConnectOptions o = engine::sessionOptions();
    QString key = u8(o.keyFile);
    keytools::installPublicKey(&window, engine::encryptingFiles() ? &o : nullptr, key);
    if (right->isRemote()) right->refresh();
  };
  keytools::setConnect([&](const engine::ConnectOptions & o) { return connectShowing(o, false); });
  auto cycleTab = [&](int step) { if (tabBar->count() > 1) tabBar->setCurrentIndex((tabBar->currentIndex() + step + tabBar->count()) % tabBar->count()); };

  auto doConnect = [&] {
    if (busy()) return;
    // After a login that failed or was cancelled the dialog is there again, with what was typed (WinSCP). A saved site is selected again by itself.
    std::unique_ptr<engine::ConnectOptions> typed;
    for (;;)
    {
      LoginParams lp = showLoginDialog(&window, typed.get());
      if (!lp.ok) return;
      if (!lp.folder.isEmpty()) { openSiteFolder(lp.folder); return; }
      if (!lp.workspace.isEmpty()) { openWorkspace(lp.workspace); return; }
      if (lp.o.host.empty()) { appMessage(&window, T("Login"), T("Please enter a host name.")); return; }
      if (connectWith(lp.o) || uiScripted()) return;
      typed.reset(lp.o.siteName.empty() ? new engine::ConnectOptions(lp.o) : nullptr);
    }
  };
  // "New Tab" (WinSCP's "Default to Remote Tab", on by default)
  auto remoteTabs = [explorer] { return explorer || QSettings().value("tabs/defaultRemote", true).toBool(); };
  auto doNewTab = [&, doConnect, newLocalTab, remoteTabs] { if (remoteTabs()) doConnect(); else newLocalTab(); };
  auto fillNewTab = [&, doConnect, newLocalTab, remoteTabs](QMenu * m) {
    m->addAction(appIcon("login"), T("&Remote Tab") + (remoteTabs() ? keys::inMenu(keys::newTab(explorer)) : QString()), doConnect)->setToolTip(T("Open new tab with one local panel and one remote session panel"));
    m->addAction(appIcon("folder"), T("&Local Tab") + keys::inMenu(keys::newLocalTab()), newLocalTab)->setToolTip(T("Open new tab with two local panels"));
    m->addSeparator();
    QAction * a = m->addAction(T("&Default to Remote Tab"), [remoteTabs] { QSettings().setValue("tabs/defaultRemote", !remoteTabs()); }); a->setCheckable(true); a->setChecked(remoteTabs());
  };
  // WinSCP's NeedSession: the Login dialog; and without a session after it, the end (Preferences > Window)
  auto needSession = [&, doConnect, remoteTabs](bool startup) {
    const bool login = gUi.loginWhenNoSession && remoteTabs();       // (who has chosen local tabs is not asked for a server)
    if (login) doConnect();
    if ((login || !startup) && !gUi.keepOpen && tabBar->count() == 0) window.close();
    if (uiScripted()) { fprintf(stderr, "[needsession] %s\n", window.isVisible() ? "stays" : "closed"); fflush(stderr); }
  };
  // (scripted runs: only those that are about it)
  if (!uiScripted() || !qEnvironmentVariableIsEmpty("FREESCP_NEED_SESSION"))
    noSessionLeft = [&, needSession] { if (tabBar->count() == 0) afterEngine(&window, [&, needSession] { if (tabBar->count() == 0 && window.isVisible()) needSession(false); }); };
  auto doDisconnect = [&] {
    if (busy()) return;
    if (tabBar->count() > 0) { closeTab(tabBar->currentIndex()); window.statusBar()->showMessage(T("Disconnected")); log("Disconnected."); return; }
    engine::disconnectSftp();
    showNoSession();
    actDisconnect->setEnabled(false);
    window.setWindowTitle("FreeSCP");
    window.statusBar()->showMessage(T("Disconnected"));
    log("Disconnected.");
    readSessionStatus(); refreshPanelRoles();
  };

  // Open a system terminal with an ssh command to the current server (the "open in PuTTY" of Windows),
  // logging in the way the session did: same host, port, user, private key and jump host.
  auto doOpenTerminal = [&] {
    if (!engine::remoteConnected() || !connSsh)
    { window.statusBar()->showMessage(T("Open Terminal needs an active SFTP/SCP session")); return; }
    auto sq = [](const QString & v) { return u8(terminallogic::shellQuote(s8(v))); };
    QStringList temps;          // converted .ppk keys, removed when the terminal's ssh ends
    // OpenSSH cannot read .ppk keys: convert them (asking for the passphrase if the session's is not known).
    auto keyFor = [&](const std::string & keyFile, const std::string & pass, bool tunnel, QString & out) -> bool {
      out.clear();
      if (keyFile.empty()) return true;
      engine::TerminalKey k = engine::terminalKeyFile(keyFile, pass);
      if (k.wrongPassphrase)
      {
        bool ok = false;
        QString p = QInputDialog::getText(&window, T("Open Terminal"),
          tunnel ? T("Passphrase for the tunnel key \"%1\":", u8(keyFile)) : T("Passphrase for the session key \"%1\":", u8(keyFile)), QLineEdit::Password, QString(), &ok);
        if (!ok) return false;
        k = engine::terminalKeyFile(keyFile, s8(p));
      }
      if (!k.error.empty()) { appMessage(&window, T("Open Terminal"), u8(k.error)); return false; }
      out = u8(k.path);
      if (k.temporary) temps << out;
      return true;
    };
    QString key, tunnelKey;
    if (!keyFor(connOpts.keyFile, connOpts.password, false, key) ||
        (connOpts.tunnel && !keyFor(connOpts.tunnelKeyFile, connOpts.tunnelPassword, true, tunnelKey)))
    { for (const QString & t : temps) QFile::remove(t); return; }
    terminallogic::SshTarget tg;
    tg.host = s8(connHost); tg.user = s8(connUser); tg.port = connPort; tg.key = s8(key);
    tg.tunnel = connOpts.tunnel; tg.tunnelHost = connOpts.tunnelHost; tg.tunnelUser = connOpts.tunnelUser;
    tg.agentForward = connOpts.useAgent && connOpts.agentForward; tg.tunnelPort = connOpts.tunnelPort; tg.tunnelKey = s8(tunnelKey);
    tg.compression = connOpts.compression;
    // only with a ticket: an ssh built without GSSAPI (Homebrew's) complains about the option
    tg.gssapi = connOpts.gssapiAuth && engine::gssapiTicket(); tg.gssapiDelegate = connOpts.gssapiDelegate;
    tg.ipVersion = connOpts.ipVersion == 1 ? 4 : connOpts.ipVersion == 2 ? 6 : 0;
    // (WinSCP opens PuTTY, which has the proxies built in)
    if (connOpts.proxyMethod == 5 && !connOpts.tunnel) tg.proxyCommand = engine::localProxyCommand(connOpts, false);
    else if (connOpts.proxyMethod != 0) log("Open Terminal: the site's proxy is not used by ssh.");
    const QString sshCmd = u8(terminallogic::sshCommand(tg));
    if (sshCmd.isEmpty())   // a name that would be an ssh option or a shell command (the site may not be the user's own)
    {
      for (const QString & t : temps) QFile::remove(t);
      appMessage(&window, T("Open Terminal"), T("The host or user name of this session contains characters that "
                 "cannot be passed safely to ssh, so no terminal was opened."));
      return;
    }
    // A throwaway script: it removes itself and, once ssh ends (or the window closes), any converted key.
    QTemporaryFile script(QDir::tempPath() + "/freescp-ssh-XXXXXX.command");
    script.setAutoRemove(false);
    if (!script.open()) { for (const QString & t : temps) QFile::remove(t); appMessage(&window, T("Open Terminal"), T("Cannot create the terminal script.")); return; }
    QString body = "#!/bin/bash\nrm -f \"$0\"\n";
    if (!temps.isEmpty())
    {
      QStringList q; for (const QString & t : temps) q << sq(t);
      body += "trap 'rm -f " + q.join(' ').replace("'", "'\\''") + "' EXIT HUP INT TERM\n";
    }
    body += "clear\n" + sshCmd + "\n";
    script.write(body.toUtf8());
    script.close();
    QFile::setPermissions(script.fileName(), QFileDevice::ReadOwner | QFileDevice::WriteOwner | QFileDevice::ExeOwner);
    const QStringList terminals{ QString("x-terminal-emulator"), QString("gnome-terminal"), QString("konsole"), QString("xterm") };
    const bool noTerminal = qgetenv("FREESCP_TERMINAL") == "none";      // (tests: a system without one)
    if (qgetenv("QT_QPA_PLATFORM") == "offscreen" && !noTerminal)   // headless tests: leave the script to be checked and run
    { fprintf(stdout, "[terminal] %s\n", script.fileName().toUtf8().constData()); fflush(stdout); return; }
#ifdef Q_OS_MACOS
    // Opening the .command file runs it in exactly one new Terminal window (a "do script" sent to a
    // Terminal that was not running opened two: its default window and the ssh one).
    const bool started = !noTerminal && QProcess::startDetached("open", { "-a", QString("Terminal"), script.fileName() });       // (its name, not a text)
#else
    // Linux: try the common terminal emulators.
    bool started = false;
    for (const QString & term : terminals)
      if (!noTerminal && QStandardPaths::findExecutable(term).size())
      { started = QProcess::startDetached(term, term == "gnome-terminal" ? QStringList{ "--", "bash", script.fileName() } : QStringList{ "-e", "bash", script.fileName() }); if (started) break; }
#endif
    if (!started)          // the script and the converted keys, which it would have removed, must not stay behind
    {
      QFile::remove(script.fileName()); for (const QString & t : temps) QFile::remove(t);
      appMessage(&window, T("Open Terminal"), T("No terminal could be opened. Install one of these: %1.", terminals.join(", ")));
      return;
    }
    if (!tg.proxyCommand.empty()) tg.proxyCommand = engine::localProxyCommand(connOpts, true);   // no password in the log
    const QString shown = u8(terminallogic::sshCommand(tg));
    log("Opened terminal: " + shown);
    window.statusBar()->showMessage(T("Opened terminal: %1", shown));
  };

  // Deleting, moving, properties: with WinSCP's progress window (opwindow.h). Closing FreeSCP meanwhile asks, and waits for the end.
  static bool closeWhenStopped = false, closeAsked = false;        // closeAsked: the user has just said that it is to be closed
  auto closeStopped = [&] { closeWhenStopped = false; QTimer::singleShot(0, &window, [&] { closeAsked = true; window.close(); closeAsked = false; }); };
  auto fileOperation = [&](const QString & title, const QString & icon, int total, const std::function<void(const opwindow::Step &)> & work, const opwindow::Options & options = opwindow::Options()) -> opwindow::Outcome {
    const bool was = gTransferRunning.exchange(true);        // (local files can be moved while a transfer runs on the session itself)
    const opwindow::Outcome o = opwindow::run(&window, title, icon, total, work, options);
    if (!was) gTransferRunning = false;                      // (else it is that transfer's: it may have ended meanwhile)
    if (closeWhenStopped) closeStopped();
    return o;
  };
  // What was chosen under "Once Finished", if all of it has been done: an error or an answer "Cancel" is for somebody who is there
  auto onceFinished = [&](const opwindow::Outcome & o, bool allDone) {
    if (o.once == opwindow::Idle) return;
    if (!allDone || engine::sessionLost()) { log("Once Finished: not done, because the operation was not completed"); return; }
    onceEmpty = o.once; onceOperation = true; onceSession = engine::shownSessionId();      // (checkOnceEmpty)
  };
  // (not from a session that is lost: the empty listing would take the marks with it, which are what has not been done. It is read after reconnecting.)
  auto refreshAfter = [&](FilePanel * p) { if (!p->isRemote() || !engine::sessionLost()) p->refresh(); };
  // What became of it, as far as there is something to say. `cancelled`, `failed`: whole sentences marked with TN(), %1 of %2 item(s)
  auto reportOperation = [&](const QString & title, const char * cancelled, const char * failed, const engine::ManyResult & r, int total, const QString & more = QString()) {
    const QString why = u8(r.error).trimmed();
    if (r.cancelled) appInformation(&window, title, T("The operation was cancelled.") + "\n\n" + T(cancelled, r.done, total) + (why.isEmpty() ? QString() : "\n\n" + why));
    else if (r.done < total && engine::sessionLost()) offerReconnect(QString());
    else if (r.done < total)
    {
      QStringList names; for (const std::string & n : r.failed) if (names.size() < 10) names << u8(n);
      if (r.failed.size() > 10) names << "\xE2\x80\xA6";
      appMessage(&window, title, T(failed, total - r.done, total) + "\n\n" + names.join("\n") + (more.isEmpty() ? QString() : "\n\n" + more) + (why.isEmpty() ? QString() : "\n\n" + why));
    }
  };
  auto namesOf = [](const QStringList & l) { std::vector<std::string> v; for (const QString & n : l) v.push_back(s8(n)); return v; };

  // The Explorer without a session has no panel to work on (WinSCP: the commands are disabled)
  auto noPanel = [&]() -> bool {
    if (!right->isOff() || !explorer) return false;
    window.statusBar()->showMessage(T("Connect a remote session first."));
    return true;
  };
  // Explorer: where files were downloaded to or synchronized with last (the local panel, which is not to be seen, stands there)
  auto rememberLocal = [&](const QString & dir) {
    if (!explorer) return;
    left->navigate(dir);
    if (left->path() == dir) QSettings().setValue("explorer/lastLocal", dir);
  };
  // The local directory typed in a dialog, made if the user wants it (WinSCP's CopyDialogValidateLocalDirectory)
  auto localTarget = [&](QWidget * dialog, const QString & dir) -> bool {
    if (QFileInfo(dir).isDir()) return true;
    if (appMessage(dialog, T("Confirm"), T("Directory '%1' doesn't exist. Create?", dir), QMessageBox::Ok | QMessageBox::Cancel, QMessageBox::Ok, QMessageBox::Cancel) != QMessageBox::Ok) return false;
    if (QDir().mkpath(dir)) return true;
    appMessage(dialog, T("Error"), T("Can't create folder '%1'.", dir)); return false;
  };

  // the default transfer settings (scripted runs; users have Preferences > Transfer)
  auto setDefaultTransferSettings = [&](const engine::TransferSettings & x) { presets::Store s = presets::store(); s.standard = x; presets::setStore(s); };

  // WinSCP's Upload / Download dialog. Returns the target directory (empty = cancelled), which is there. `xfer`: the transfer settings of
  // this transfer only, with the names the files get in it. What cannot be used is said, and the dialog stays.
  auto showCopyDialog = [&](bool move, const QStringList & files, FilePanel * from, FilePanel * to, engine::TransferSettings & xfer, const QString & dropDir = QString(), bool always = false, const QString & sourceDir = QString()) -> QString {
    // dropDir: dropped there (Preferences > Environment > Confirmations has a box of its own for that)
    const bool drop = !dropDir.isEmpty();
    xfer = engine::transferSettings();
    // (not into a directory the user has not chosen: the last one is gone)
    const bool lostTarget = to->isStandIn() && QSettings().value("explorer/lastLocal").toString() != to->path();
    // always: what is to be transferred was not chosen by the user (a URL)
    if (!drop && !always && !lostTarget && !QSettings().value("prefs/confirmTransfer", true).toBool()) return to->path();
    const char * const op = to->isRemote() ? TN("Upload") : from->isRemote() ? TN("Download") : move ? TN("Move") : TN("Copy");
    const bool deletes = move && (to->isRemote() || from->isRemote());
    QDialog d(&window); d.setWindowTitle(!deletes ? T(op) : to->isRemote() ? T("Upload and Delete") : T("Download and Delete")); d.setMinimumWidth(520);
    auto * lay = new QVBoxLayout(&d);
    // one that is surely a file, one that may be a directory, several
    static const char * const texts[6][3] = {
      { TN("Upload file '%1' to remote directory:"), TN("Upload '%1' to remote directory:"), TN("Upload %1 files to remote directory:") },
      { TN("Upload and delete file '%1' to remote directory:"), TN("Upload and delete '%1' to remote directory:"), TN("Upload and delete %1 files to remote directory:") },
      { TN("Download file '%1' to local directory:"), TN("Download '%1' to local directory:"), TN("Download %1 files to local directory:") },
      { TN("Download and delete file '%1' to local directory:"), TN("Download and delete '%1' to local directory:"), TN("Download and delete %1 files to local directory:") },
      { TN("Copy file '%1' to local directory:"), TN("Copy '%1' to local directory:"), TN("Copy %1 files to local directory:") },
      { TN("Move file '%1' to local directory:"), TN("Move '%1' to local directory:"), TN("Move %1 files to local directory:") } };
    const bool one = files.size() == 1;
    auto * label = new QLabel(T(texts[(to->isRemote() ? 0 : from->isRemote() ? 2 : 4) + (move ? 1 : 0)][!one ? 2 : from->sizeOf(files.first()) > 0 ? 0 : 1], one ? files.first() : QString::number(files.size()))); label->setTextFormat(Qt::PlainText);
    auto * edit = new QLineEdit(targetpath::withSlash(drop ? dropDir : to->path()) + "*.*"); edit->setObjectName("target"); edit->selectAll();
    lay->addWidget(label);
    QWidget * field = history::dropDown(&d, edit, to->isRemote() ? history::RemoteTarget : history::LocalTarget);
    if (!to->isStandIn()) lay->addWidget(field);
    else
    {
      label->setBuddy(edit);
      auto * browse = new QPushButton(T("B&rowse\xE2\x80\xA6")); browse->setAutoDefault(false);
      QObject::connect(browse, &QPushButton::clicked, &d, [&d, edit] {
        const int at = (int)edit->text().lastIndexOf('/');
        const QString f = QFileDialog::getExistingDirectory(&d, T("Select local directory"), edit->text().left(at + 1)); if (!f.isEmpty()) edit->setText(targetpath::withSlash(f) + edit->text().mid(at + 1)); });
      auto * row = new QHBoxLayout; row->addWidget(field, 1); row->addWidget(browse); lay->addLayout(row);
    }
    // How the files will be transferred, and a way to change it right here (as in WinSCP).
    const bool remote = to->isRemote() || from->isRemote();
    const int limits = !remote ? 0 : engine::transferLimits(to->isRemote() ? engine::TransferSide::Upload : engine::TransferSide::Download);
    auto * choice = remote ? new TransferChoice(&d, true, [limits] { return limits; }) : nullptr;
    auto * bb = new QDialogButtonBox(QDialogButtonBox::Ok | QDialogButtonBox::Cancel);
    if (choice != nullptr) { lay->addWidget(choice->box()); for (QPushButton * b : choice->buttons()) bb->addButton(b, QDialogButtonBox::ResetRole); }
    lay->addWidget(bb);
    auto * never = new QCheckBox(T("Do not &show this dialog box again")); never->setToolTip(T("Preferences > Environment > Confirmations shows it again"));
    lay->addWidget(never); never->setVisible(!always);
    auto * ok = bb->button(QDialogButtonBox::Ok); ok->setObjectName("dialogOk");
    QObject::connect(edit, &QLineEdit::textChanged, &d, [ok, edit] { ok->setEnabled(!edit->text().trimmed().isEmpty()); });
    QString dir, mask;
    // The names it comes to, or why it cannot be used
    auto problem = [&]() -> QString {
      const QString shown = drop ? dropDir : to->path(), typed = edit->text().trimmed();
      targetpath::split(typed, shown, dir, mask);
      // A directory named without the slash at its end is meant as one, as in WinSCP's Duplicate
      const QString whole = targetpath::withSlash(dir) + mask;
      if (!mask.isEmpty() && mask != "*" && mask != "*.*" && (mask == "." || mask == ".." || (to->isRemote() ? engine::sessionDirectoryExists(engine::shownSessionId(), s8(whole)) : QFileInfo(whole).isDir())))
        targetpath::split(targetpath::withSlash(typed), shown, dir, mask);
      if (mask.isEmpty() || mask == "*") mask = "*.*";
      if (mask == "*.*") return QString();
      engine::TransferSettings x; if (choice != nullptr) x = choice->settings();
      x.newNames = s8(mask);
      QHash<QString, QString> first; const bool several = engine::isNameMask(s8(mask));
      for (const QString & f : files)
      {
        const QString as = u8(remote ? engine::nameThere(s8(f), x, to->isRemote()) : engine::maskedName(s8(f), x.newNames));
        if (as.isEmpty() || as == "." || as == ".." || as.contains('/')) return T("'%1' is not a valid name.", !as.isEmpty() ? as : several ? f : mask);
        if (!several) continue;
        // (WinSCP would write one over the other)
        QString key = as;
#ifdef Q_OS_MACOS
        if (!to->isRemote()) key = u8(winscp_local_key(s8(as), true));
#endif
        if (first.contains(key)) return T("\"%1\" and \"%2\" would become the same file. Transfer them one after the other, or rename one of them.", first.value(key), f);
        first.insert(key, f);
      }
      return QString();
    };
    if (choice != nullptr && connOpts.protocol != engine::Protocol::Rclone) choice->onGenerate([&] {
      if (const QString why = problem(); !why.isEmpty()) { appMessage(&d, d.windowTitle(), why, QMessageBox::Ok, QMessageBox::Ok); return; }
      engine::CodeTransfer t; t.upload = to->isRemote(); t.move = move; for (const QString & f : files) t.files.push_back(s8(f));
      t.localDir = s8(!t.upload ? dir : sourceDir.isEmpty() ? from->path() : sourceDir); t.remoteDir = s8(t.upload ? dir : from->path());
      if (mask != "*.*") t.newName = s8(mask);
      t.settings = choice->settings();
      showGenerateUrlDialog(&d, QStringList(), &t);
    });
    QObject::connect(bb, &QDialogButtonBox::accepted, &d, [&] {
      auto stay = [edit] { edit->setFocus(); edit->selectAll(); };
      const QString why = problem();
      if (!why.isEmpty()) { appMessage(&d, d.windowTitle(), why, QMessageBox::Ok, QMessageBox::Ok); stay(); return; }
      if (!remote) for (const QString & f : files) if (engine::ontoItself(engine::joinPath(s8(from->path()), s8(f)), s8(dir), engine::maskedName(s8(f), s8(mask))))
        { appMessage(&d, d.windowTitle(), T("The source and the target are the same.")); stay(); return; }
      if (!to->isRemote()) { if (!localTarget(&d, dir)) { stay(); return; } }
      else if (dir != to->path() && !engine::sessionDirectoryExists(engine::shownSessionId(), s8(dir)))
      {
        // (what the server says; a directory that can be listed is one)
        std::string err; engine::sessionListDir(engine::shownSessionId(), s8(dir), &err);
        if (!err.empty()) { appMessage(&d, d.windowTitle(), T("Directory '%1' does not exist.", dir) + "\n\n" + u8(err).trimmed()); stay(); return; }
      }
      if (files.size() > 1 && !engine::isNameMask(s8(mask)) && !targetpath::confirmOneName(&d, dir, mask)) { stay(); return; }
      d.accept();
    });
    QObject::connect(bb, &QDialogButtonBox::rejected, &d, &QDialog::reject);
    edit->setFocus(); edit->selectAll();
    if (!qEnvironmentVariableIsEmpty("WINSCP_COPY_TARGET")) edit->setText(qEnvironmentVariable("WINSCP_COPY_TARGET"));   // scripted runs
    if (execDialog(d, "copy") != QDialog::Accepted) return QString();
    if (choice != nullptr) { xfer = choice->settings(); choice->accepted(); }
    if (never->isChecked()) { if (drop) gUi.confirmDrop = false; QSettings().setValue(drop ? "prefs/confirmDrop" : "prefs/confirmTransfer", false); }
    if (mask != "*.*") xfer.newNames = s8(mask);
    if (to->isStandIn()) rememberLocal(dir);
    return dir;
  };
  // A directory as typed in a dialog -> the path the panel will show for it: relative to the panel's
  // directory if it does not start with "/", without repeated or trailing slashes.
  auto resolveTarget = [&](FilePanel * panel, const QString & typed) -> QString {
    QString t = typed.trimmed();
    if (t.isEmpty()) return panel->path();
    if (!t.startsWith('/')) t = panel->path() + (panel->path().endsWith('/') ? "" : "/") + t;
    return u8(panellogic::normalizePath(s8(t)));
  };
  //--- WinSCP's Duplicate: remote files copied within their server or to another session's (remotetransfer.h) ---
  // Where the temporary copies are made; removed with the application's other temporary files, and once more at the very end.
  static QString copiesDir;
  auto copyRemoteFiles = [&, fileOperation, reportOperation, namesOf, askExisting, showQueued, leftOutText, transferred, rememberNever](const std::shared_ptr<int> & held, const QStringList & names, int source, const QString & sourceDir, int target, const QString & title) {
    if (busy() || !held || names.isEmpty()) return;
    RemoteTransfer t; t.source = source; t.target = target; t.several = names.size() > 1;
    for (int i = 0; i < tabBar->count(); ++i)
      if (const int id = tabId(i); engine::sessionReady(id))
      {
        const QString dir = id == curId ? right->path() : tabInfo.value(id).remote;
        t.sessions << RemoteTransfer::Session{ id, tabBar->tabText(i).replace("&&", "&"), dir.isEmpty() ? QString("/") : dir };
        if (id == target) t.directory = t.sessions.last().dir;
      }
    if (t.directory.isEmpty()) { appMessage(&window, title, T("The target session is not connected.")); return; }
    t.mask = names.size() == 1 ? u8(engine::nameAsMask(s8(names.first()))) : QString("*.*");
    bool anyDirectory = false;
    for (const QString & n : names) if (engine::DirEntry e; engine::heldEntry(*held, s8(n), e)) anyDirectory = anyDirectory || e.isDir;
    // The server can only be asked about when its session is the one shown
    if (source == engine::shownSessionId())
    {
      const bool can = engine::remoteCapable(engine::Capability::RemoteCopy), ssh = connOpts.protocol == engine::Protocol::Sftp;
      if (connOpts.protocol == engine::Protocol::S3 && anyDirectory) t.direct = RemoteTransfer::Disallow;       // it copies objects only
      else if (can && !(ssh && anyDirectory && !engine::shellAvailable())) t.direct = RemoteTransfer::Allow;
      else if (ssh && engine::shellPossible()) t.direct = engine::shellAvailable() ? RemoteTransfer::Allow : can ? RemoteTransfer::ConfirmShellDirectories : RemoteTransfer::ConfirmShellFiles;
    }
    t.directoryExists = [](int session, const QString & dir) { return engine::sessionDirectoryExists(session, s8(dir)); };
    if (!showRemoteTransferDialog(&window, t)) { window.statusBar()->showMessage(T("Transfer cancelled")); return; }

    if (!t.viaTemporaryCopy)
    {
      std::string err;
      if (t.direct != RemoteTransfer::Allow)
      {
        window.statusBar()->showMessage(T("Opening a separate shell session\xE2\x80\xA6"));
        const bool open = engine::openShellSession(&err);
        window.statusBar()->clearMessage();
        if (!open) { appMessage(&window, title, T("The shell session could not be opened.\n\n%1", u8(err))); return; }
      }
      right->saveSelection();
      const std::string mask = s8(t.mask), to = s8(t.directory); engine::ManyResult r;
      fileOperation(T("Copying"), "duplicate", (int)names.size(), [&](const opwindow::Step & step) {
        r = engine::remoteCopyOrMoveMany(false, namesOf(names), to, std::string(), [&](const std::string & f, int n) { return step(u8(f), n); }, *held, &mask); });
      right->refresh();
      window.statusBar()->showMessage(T("Duplicated %1 of %2 item(s)", r.done, names.size()));
      reportOperation(title, TN("%1 of %2 item(s) were duplicated."), TN("%1 of %2 item(s) could not be duplicated:"), r, (int)names.size());
      return;
    }

    int targetTab = -1; for (int i = 0; i < tabBar->count(); ++i) if (tabId(i) == t.target) targetTab = i;
    const engine::ConnectOptions to = engine::sessionOptions(targetTab);
    const engine::TransferSettings xfer = engine::transferSettings();
    const bool scp = to.protocol == engine::Protocol::Scp;           // (the engine does not look what is there)
    QStringList files = names;
    if (scp && gConfirmOverwrite)
    {
      std::string err;
      const std::vector<engine::DirEntry> list = engine::sessionListDir(t.target, s8(t.directory), &err);
      if (!err.empty()) { appMessage(&window, title, T("The folder cannot be read, nothing was transferred.\n\n%1", u8(err))); return; }
      files = askExisting(list, true, names, [&](const QString & n) {
        ExistingFile f; if (engine::DirEntry e; engine::heldEntry(*held, s8(n), e)) { f.folder = e.isDir; f.newSize = e.size; f.newTime = e.mtimeSecs; f.newSeconds = e.mtimeHasSeconds; } return f; },
        [&](const QString & n) { const QString as = u8(engine::maskedName(s8(n), s8(t.mask))); return xfer.fileNameCase == 1 ? as.toUpper() : xfer.fileNameCase == 2 ? as.toLower() : as; });
      if (files.isEmpty()) { window.statusBar()->showMessage(T("Transfer cancelled")); return; }
    }
    QString fromName; for (const RemoteTransfer::Session & s : t.sessions) if (s.id == source) fromName = s.name;
    QString toName; for (const RemoteTransfer::Session & s : t.sessions) if (s.id == t.target) toName = s.name;
    std::vector<std::string> list; QStringList shownAs; std::vector<qint64> sizes;
    for (const QString & n : files) { engine::DirEntry e; engine::heldEntry(*held, s8(n), e); list.push_back(s8(n)); shownAs << fromName + ":" + sourceDir + (sourceDir.endsWith('/') ? "" : "/") + n; sizes.push_back(e.isDir ? 0 : e.size); }
    copiesDir = privateTempDir("copies");
    const QString destination = toName + ":" + t.directory;
    if (engine::sessionQueues(source) && engine::sessionQueues(t.target))
    {
      std::string err;
      const std::vector<int> ids = engine::queueCopy(*held, list, t.target, s8(t.directory), s8(t.mask), xfer, gConfirmOverwrite && !scp, s8(copiesDir), &err);
      if (ids.empty()) { appMessage(&window, title, T("The transfer could not be started.\n\n%1", u8(err))); return; }
      auto b = std::make_shared<TransferBatch>();
      b->to = right; b->toDir = t.directory; b->upload = true; b->session = t.target; b->total = (int)ids.size();
      batches << b;
      showQueue();
      for (size_t i = 0; i < ids.size(); ++i) { queueAdd(TN("Copy"), shownAs[(int)i], destination, sizes[i], ids[i]); batchOf.insert(ids[i], b); }
      window.statusBar()->showMessage(T("%1 item(s) added to the transfer queue", translate::number(ids.size())));
      return;
    }
    // A login that cannot be repeated (one-time codes): one after the other, on the sessions themselves
    showQueue();
    std::vector<int> rows; for (size_t i = 0; i < list.size(); ++i) rows.push_back(queueAdd(TN("Copy"), shownAs[(int)i], destination, sizes[i]));
    gTransferRunning = true; btnCancel->setEnabled(true);
    auto cancel = std::make_shared<std::atomic<bool>>(false); *currentCancel = cancel;
    if (!scp) directQuestions(cancel, t.target == engine::shownSessionId() ? t.directory : QString(), true);
    std::thread([&, held, rows, list, t, xfer, cancel, title, leftOutText, transferred, dir = s8(copiesDir)] {
      int ok = 0, leftOut = 0;
      for (size_t i = 0; i < list.size(); ++i)
      {
        const int row = rows[i];
        if (cancel->load()) { QMetaObject::invokeMethod(&window, [&, row] { queueStatus(row, "cancelled"); }, Qt::QueuedConnection); continue; }
        QMetaObject::invokeMethod(&window, [&, row] { queueStatus(row, "active"); }, Qt::QueuedConnection);
        engine::setProgressSink([&, row, cancel](const engine::TransferProgress & tp) -> bool {
          const int pct = tp.total > 0 ? (int)(tp.transferred * 100 / tp.total) : 0; const qint64 cps = tp.cps;
          QMetaObject::invokeMethod(&window, [&, row, pct, cps] { queuePercent(row, pct); queueCell(row, 5, fmtSpeed(cps)); }, Qt::QueuedConnection);
          return cancel->load();
        });
        std::string err; engine::LeftOut left;
        const bool r = engine::copyBetween(*held, list[i], t.target, s8(t.directory), s8(t.mask), xfer, dir, &err, &left);
        const QString status = cancel->load() ? QString("cancelled") : !r ? "failed" + (err.empty() ? QString() : ": " + u8(err)) : left.any ? leftOutText(left.folder, left.kept) : QString("done");
        QMetaObject::invokeMethod(&window, [&, row, status] { queueStatus(row, status); if (status == "done") queuePercent(row, 100); }, Qt::QueuedConnection);
        if (r && !cancel->load()) { if (left.any) ++leftOut; else ++ok; }
      }
      const int total = (int)list.size(), session = t.target;
      QMetaObject::invokeMethod(&window, [&, ok, leftOut, total, session, cancel, title, transferred] { afterEngine(&window, [&, ok, leftOut, total, session, cancel, title, transferred] {
        engine::setProgressSink(nullptr); engine::setTransferQuestions(nullptr); gTransferRunning = false; btnCancel->setEnabled(false);
        if (engine::shownSessionId() == session && right->isRemote()) right->refresh();
        window.statusBar()->showMessage(transferred(ok, total, leftOut));
        if (ok + leftOut < total && engine::sessionLost()) offerReconnect(QString());
        else if (ok + leftOut < total && !cancel->load()) appMessage(&window, title, T("%1 of %2 item(s) failed. See the Transfer queue for the error.", total - ok - leftOut, total));
      }); }, Qt::QueuedConnection);
    }).detach();
  };
  // Remote files dropped on the tab of a session (WinSCP: they are always copied to another session, never moved there)
  auto droppedOnTab = [&, draggedFiles, copyRemoteFiles](const QStringList & names, int session) {
    if (busy()) return;
    const Dragged d = draggedFiles(names);
    if (d.drag) copyRemoteFiles(d.drag, names, engine::shownSessionId(), right->path(), session, T("Duplicate"));
  };
  // Local files, of the panel or of another application: that session is shown and they are uploaded to its directory (WinSCP's SessionsDDProcessDropped)
  enum class Ask { Setting, Always, Never };
  auto localOnTab = [&, importFiles](const QStringList & paths, int session, Ask ask = Ask::Setting) {
    if (busy() || paths.isEmpty()) return;
    for (int i = 0; i < tabBar->count() && engine::shownSessionId() != session; ++i) if (tabId(i) == session) tabBar->setCurrentIndex(i);
    // (never to another server than the one of that tab)
    if (engine::shownSessionId() != session || curId != session || !engine::sessionReady(session) || !right->isRemote()) return;
    QString target = right->path();
    // (without the dialog nobody sees a preset that was selected by its rule: "Default", as WinSCP's Upload)
    engine::TransferSettings xfer = ask == Ask::Never ? presets::settingsOf(presets::store(), QString()) : engine::transferSettings();
    if (ask == Ask::Always || (ask == Ask::Setting && gUi.confirmDrop))
    {
      QStringList names; for (const QString & p : paths) names << QFileInfo(p).fileName();
      target = showCopyDialog(false, names, left, right, xfer, target, ask == Ask::Always, QFileInfo(paths.first()).absolutePath());
      if (target.isEmpty()) { window.statusBar()->showMessage(T("Transfer cancelled")); return; }
    }
    importFiles(right, paths, target, &xfer);
  };
  struct TabDrop : QObject
  {
    QTabBar * bar = nullptr;
    std::function<void(const QStringList &, int)> dropped, droppedLocal;
    // What is dragged, if it is local files: their paths
    static QStringList localFiles(const QMimeData * m)
    {
      QStringList paths;
      if (FilePanel * src = FilePanel::s_dragSource) { if (!src->isRemote()) for (const QString & n : src->selectedItems()) paths << u8(engine::joinPath(s8(src->path()), s8(n))); }
      else if (m != nullptr) for (const QUrl & u : m->urls()) if (u.isLocalFile()) { const QString p = u.toLocalFile(); paths << (p.size() > 1 && p.endsWith('/') ? p.chopped(1) : p); }
      return paths;
    }
    static bool takes(const QMimeData * m) { return (FilePanel::s_dragSource != nullptr && FilePanel::s_dragSource->isRemote()) || !localFiles(m).isEmpty(); }
    int sessionAt(const QPoint & p, const QMimeData * m) const
    {
      const int i = bar->tabAt(p), id = i < 0 ? 0 : bar->tabData(i).toInt();
      return id != 0 && takes(m) && !gTransferRunning.load() && engine::engineFree() && engine::sessionReady(id) ? id : 0;
    }
    bool eventFilter(QObject *, QEvent * ev) override
    {
      if (ev->type() == QEvent::DragEnter || ev->type() == QEvent::DragMove)
      {
        auto * de = static_cast<QDragMoveEvent *>(ev);
        // (without an accepted "enter" there is no "move")
        if (sessionAt(de->position().toPoint(), de->mimeData()) != 0 || (ev->type() == QEvent::DragEnter && takes(de->mimeData()))) de->acceptProposedAction();
        else de->ignore();
        return true;
      }
      if (ev->type() != QEvent::Drop) return false;
      auto * de = static_cast<QDropEvent *>(ev);
      const int id = sessionAt(de->position().toPoint(), de->mimeData());
      if (id == 0) { de->ignore(); return true; }
      if (const QStringList paths = localFiles(de->mimeData()); !paths.isEmpty())
      {
        QTimer::singleShot(0, this, [this, paths, id] { droppedLocal(paths, id); });
        de->setDropAction(Qt::CopyAction); de->accept();      // (never moved: the other application would delete them)
        return true;
      }
      const QStringList names = FilePanel::s_dragSource->selectedItems();
      QTimer::singleShot(0, this, [this, names, id] { dropped(names, id); });       // after the drag has ended
      de->acceptProposedAction();
      return true;
    }
  };
  auto * tabDrop = new TabDrop; tabDrop->setParent(&window); tabDrop->bar = tabBar; tabDrop->dropped = [&, droppedOnTab](const QStringList & n, int id) { afterEngine(&window, [droppedOnTab, n, id] { droppedOnTab(n, id); }); };
  tabDrop->droppedLocal = [&, localOnTab](const QStringList & paths, int id) { afterEngine(&window, [localOnTab, paths, id] { localOnTab(paths, id); }); };
  tabBar->setAcceptDrops(true); tabBar->installEventFilter(tabDrop);
  dropConfirmed = [&](FilePanel * src, FilePanel * dest, const QStringList & files, const QString & dir) {
    if (busy()) return;
    if (src->isRemote() && dest->isRemote()) { startTransfer(src, dest, files, false, dir); return; }      // says that it cannot
    engine::TransferSettings xfer;
    const QString target = showCopyDialog(false, files, src, dest, xfer, dir);
    if (target.isEmpty()) { window.statusBar()->showMessage(T("Transfer cancelled")); return; }
    startTransfer(src, dest, files, false, target, &xfer);
  };
  auto transferActive = [&](bool move, bool always) {
    FilePanel * dst = (active == left) ? right : left;
    QStringList files = active->operandItems();
    if (files.isEmpty()) { window.statusBar()->showMessage(T("No files selected")); return; }
    if (active->isRemote() && dst->isRemote())
    { appMessage(&window, move ? T("Move") : T("Copy"), move ? T("Remote-to-remote move is not supported yet.") : T("Remote-to-remote copy is not supported yet.")); return; }
    if (busy()) return;
    engine::TransferSettings xfer;
    const QString target = showCopyDialog(move, files, active, dst, xfer, QString(), always);
    if (!target.isEmpty()) startTransfer(active, dst, files, move, target, &xfer);
  };
  auto doCopy = [&] { transferActive(false, false); };
  auto doMove = [&] { transferActive(true, false); };
  //--- session URLs (sessionurl.h) ---
  // From a web page, a mail, another program: nothing in it is trusted. It fills in the Login dialog, where host and user are seen before
  // anything is connected; the settings of saved sites, their passwords and the keys of known hosts are not touched by it.
  auto openSessionUrl = [&](const QString & url, bool pasted) {
    const std::string why = urllogic::problem(s8(url), pasted);
    engine::ConnectOptions o; std::string file;
    if (!why.empty() || !engine::parseSessionUrl(s8(url), o, &file))
    { appMessage(&window, T("Login"), T("The address cannot be opened. %1", why.empty() ? T("It cannot be understood.") : T(u8(why)))); return; }
    const LoginParams lp = showLoginDialog(&window, &o);
    if (!lp.ok) return;
    if (!lp.folder.isEmpty()) { openSiteFolder(lp.folder); return; }
    if (!lp.workspace.isEmpty()) { openWorkspace(lp.workspace); return; }
    if (lp.o.host.empty() || !connectWith(lp.o) || file.empty() || lp.o.host != o.host || lp.o.remoteDir != o.remoteDir) return;
    // The path does not end with "/". WinSCP downloads what it names. Here a directory is opened; a file is selected, and its download offered.
    if (!right->isRemote() || right->path() != u8(panellogic::normalizePath(o.remoteDir.empty() ? s8(remoteHome) : o.remoteDir))) return;    // (the error has been shown)
    const QString name = u8(file);
    const engine::DirEntry * e = right->entryNamed(name);
    if (e == nullptr) { appMessage(&window, T("Login"), T("File or folder '%1' does not exist.", name)); return; }
    if (e->isDir) { right->navigate(u8(engine::joinPath(s8(right->path()), file))); return; }
    right->selectNames({ name }); right->onActivated();
    transferActive(false, true);
  };
  // One that comes while something else is being done waits for it; of several the last one counts.
  static QString waitingUrl;
  static std::function<void()> takeUrl;
  takeUrl = [&, openSessionUrl] {
    static bool later = false;
    if (waitingUrl.isEmpty() || later) return;
    if (QApplication::activeModalWidget() != nullptr || QApplication::activePopupWidget() != nullptr || engine::insideEngine() || gTransferRunning.load() || reconnecting)
    { later = true; QTimer::singleShot(200, &window, [] { later = false; takeUrl(); }); return; }
    const QString url = waitingUrl; waitingUrl.clear();
    openSessionUrl(url, false);
  };
  auto urlArrived = [&](const QString & url) {
    waitingUrl = url;
    if (window.isMinimized()) window.showNormal();
    window.raise(); window.activateWindow();
    closeBlankLogin();
    QTimer::singleShot(0, &window, [] { takeUrl(); });
  };

  auto doMkdir = [&] {
    if (noPanel()) return;
    if (busy()) return;
    QString name, octal;
    if (!showCreateFolderDialog(&window, active->isRemote(), active->isRemote() && engine::remoteCapable(engine::Capability::ChangeMode), name, octal)) return;
    std::string err;
    bool ok = active->isRemote() ? engine::remoteMakeDir(s8(name), &err, s8(octal))
                                 : engine::localMakeDir(s8(active->path()), s8(name), &err);
    active->refresh();
    if (ok) { active->focusName(name.section('/', 0, 0)); window.statusBar()->showMessage(T("Created %1", name)); return; }
    // WinSCP surfaces a failed folder creation as an error dialog (e.g. permission denied),
    // not a silent status-bar line.
    QString detail = u8(err).trimmed();
    window.statusBar()->showMessage(T("Create folder failed"));
    appMessage(&window, T("Create folder"),
               T("Error creating folder \"%1\".\n\n%2", name, detail.isEmpty() ? T("The operation failed.") : detail),
               QMessageBox::Ok);
  };

  // Select files by mask (Ctrl+Num+) / unselect (Ctrl+Num-), as WinSCP's Select dialog.
  auto doSelectMask = [&](bool sel) {
    if (noPanel()) return;
    static QString lastMask = "*"; static bool applyToDirs = false;
    QString mask = lastMask; bool dirs = applyToDirs;
    if (!showSelectDialog(&window, sel, mask, dirs)) return;
    lastMask = mask; applyToDirs = dirs;
    if (!active->selectByMask(mask, sel, dirs)) appMessage(&window, sel ? T("Select files") : T("Unselect files"), T("The file mask is not valid."));
  };

  // Show only the files matching a mask in the active panel (empty mask = everything).
  auto doFilter = [&] {
    if (noPanel()) return;
    QString mask = active->filter();
    if (!showFilterDialog(&window, mask)) return;
    QString err;
    if (!active->setFilter(mask, &err)) appMessage(&window, T("Filter"), T("The file mask is not valid:\n%1", err));
    else window.statusBar()->showMessage(mask.isEmpty() ? T("Filter removed") : T("Filter: %1", mask));
  };

  // Open Directory (Ctrl+O): type a path or pick a bookmark / recent directory, or a location profile, which opens both panels.
  auto siteKey = [&]() -> QString { return right->isRemote() && curTab >= 0 ? QString("%1@%2:%3").arg(connUser, connHost).arg(connPort) : QString(); };
  auto openPlaces = [&](const locations::Choice & c) {
    if (!c.local.isEmpty() && c.local != left->path()) left->navigate(resolveTarget(left, c.local));
    if (!c.remote.isEmpty() && right->isRemote() && c.remote != right->path()) right->navigate(resolveTarget(right, c.remote));
  };
  static std::function<void()> bookmarksChanged;       // the keyboard shortcuts of the shared ones; set below
  auto doOpenDir = [&, siteKey, openPlaces] {
    if (noPanel()) return;
    locations::Choice now, chosen;
    const bool other = active == right && !right->isRemote();          // the second of two local panels
    now.local = other ? right->path() : left->path(); if (right->isRemote()) now.remote = right->path();
    const bool ok = locations::open(&window, siteKey(), !active->isRemote(), now, active->recentDirs(), chosen, !explorer);     // (the profiles are pairs of directories)
    if (bookmarksChanged) bookmarksChanged();                         // (kept also when the dialog is cancelled, as the bookmarks)
    if (!ok) return;
    if (other) { if (!chosen.local.isEmpty()) right->navigate(resolveTarget(right, chosen.local)); }
    else openPlaces(chosen);
  };

  // Create a new empty file (Shift+F4) — WinSCP's "New > File".
  auto createFile = [&](const QString & name) {
    if (name.contains('/')) { appMessage(&window, T("Create file"), T("The file name cannot contain \"/\".")); return; }
    // creating it would empty the existing file
    // (asked of the server: the panel shows what was there when it was read)
    if (active->contains(name) || (active->isRemote() && nameTaken(active->path(), true, name)))
    { appMessage(&window, T("Create file"), T("\"%1\" already exists, or it cannot be found out.", name)); return; }
    bool ok; std::string err;
    if (active->isRemote()) {
      QString tmp = privateTempDir("new") + "/" + name;
      { QFile f(tmp); f.open(QIODevice::WriteOnly); f.close(); }
      ok = engine::uploadToRemote(s8(tmp), s8(active->path()), &err, true);
    } else {
      QFile f(active->path() + "/" + name); ok = !f.exists() && f.open(QIODevice::WriteOnly | QIODevice::NewOnly); if (ok) f.close(); else err = s8(T("The file cannot be created."));
    }
    active->refresh();
    if (ok) { active->focusName(name); window.statusBar()->showMessage(T("Created %1", name)); return; }
    window.statusBar()->showMessage(T("Create file failed"));
    appMessage(&window, T("Create file"), T("Can't create file '%1'.", name) + "\n\n" + (err.empty() ? T("The operation failed.") : u8(err).trimmed()));
  };
  auto doNewFile = [&] {
    if (noPanel()) return;
    if (active->isRemote() && busy()) return;
    QDialog d(&window); d.setWindowTitle(T("Create file")); d.setMinimumWidth(380);
    auto * lay = new QVBoxLayout(&d);
    auto * edit = new QLineEdit; edit->setObjectName("name");
    auto * label = new QLabel(T("&New file name:")); label->setBuddy(edit);
    auto * bb = new QDialogButtonBox(QDialogButtonBox::Ok | QDialogButtonBox::Cancel);
    auto * ok = bb->button(QDialogButtonBox::Ok); ok->setObjectName("dialogOk"); ok->setEnabled(false);
    lay->addWidget(label); lay->addWidget(edit); lay->addStretch(1); lay->addWidget(bb);
    QObject::connect(edit, &QLineEdit::textChanged, &d, [ok, edit] { ok->setEnabled(!edit->text().trimmed().isEmpty()); });
    QObject::connect(bb, &QDialogButtonBox::accepted, &d, &QDialog::accept); QObject::connect(bb, &QDialogButtonBox::rejected, &d, &QDialog::reject);
    edit->setFocus();
    if (execDialog(d, "createfile") == QDialog::Accepted) createFile(edit->text());
  };

  // File Names > Copy to Clipboard (Include Paths): one per line, in quotes when there is a blank in it (WinSCP)
  auto doCopyNames = [&](bool paths) {
    QStringList out;
    for (const QString & f : active->operandItems())
    {
      const QString n = paths ? active->path() + (active->path().endsWith('/') ? "" : "/") + f : f;
      out << (n.contains(' ') ? "\"" + n + "\"" : n);
    }
    if (out.isEmpty()) return;
    QApplication::clipboard()->setText(out.join("\n"));
    window.statusBar()->showMessage(T("Copied %1 name(s) to clipboard", out.size()));
  };
  auto doFileUrl = [&] {
    if (!active->isRemote() || busy()) return;
    QStringList paths; for (const QString & n : active->operandItems()) paths << active->path() + (active->path().endsWith('/') ? "" : "/") + n;
    if (!paths.isEmpty()) showGenerateUrlDialog(&window, paths);
  };
  auto doSessionUrl = [&] { if (engine::remoteConnected() && !busy()) showGenerateUrlDialog(&window, QStringList()); };
  //--- files on the clipboard (fileclipboard.h) ---
  auto doCopyFiles = [&, draggedFiles] {
    const QStringList names = active->operandItems();
    if (names.isEmpty()) { window.statusBar()->showMessage(T("No files selected")); return; }
    active->saveSelection();
    QString copied = T("Copied %1 item(s) to clipboard", names.size());
    if (!active->isRemote())
    {
      QStringList paths; for (const QString & n : names) paths << active->path() + (active->path().endsWith('/') ? "" : "/") + n;
      fileclipboard::copyLocal(paths);
    }
    else
    {
      const Dragged d = draggedFiles(names);
      if (!d.drag) { busy(); return; }
      fileclipboard::Remote r; r.held = d.drag; r.session = engine::shownSessionId(); r.dir = active->path(); r.names = names;
      fileclipboard::copyRemote(r, [&, d](const QString & dir) {       // pasted in Finder: as if they had been dropped there
        for (const dragout::Item & i : d.items) d.write(i.name, dir + "/" + i.name, [](bool) {}); });
#ifndef Q_OS_MACOS
      copied = T("Copied %1 item(s) to clipboard. Paste them in a panel; drag them to copy them to another application", names.size());
#endif
    }
    window.statusBar()->showMessage(copied);
  };
  auto pastesUrl = [] { engine::ConnectOptions o; return fileclipboard::remote() == nullptr && fileclipboard::local().isEmpty() && engine::parseSessionUrl(s8(fileclipboard::text()), o); };
  auto doPaste = [&, queueHeld, copyRemoteFiles, pastesUrl] {
    if (!pastesUrl() && noPanel()) return;            // (a URL opens a session)
    FilePanel * panel = active;
    if (busy()) return;
    if (const fileclipboard::Remote * on = fileclipboard::remote())
    {
      const fileclipboard::Remote r = *on;
      bool open = false; for (int i = 0; i < engine::sessionCount(); ++i) open = open || engine::sessionIdAt(i) == r.session;
      if (!open) { appMessage(&window, T("Paste"), T("The session the files were copied from has been closed.")); return; }
      if (panel->isRemote())
      {
        copyRemoteFiles(r.held, r.names, r.session, r.dir, engine::shownSessionId(), T("Paste"));
        return;
      }
      engine::TransferSettings xfer;
      const QString target = showCopyDialog(false, r.names, right, panel, xfer);
      if (target.isEmpty()) return;
      const QStringList names = r.names;
      // a login that cannot be repeated has no queue: on the session itself, which has to show them
      if (r.session == engine::shownSessionId() && !engine::queueSupported())
      {
        if (right->path() == r.dir) startTransfer(right, panel, names, false, target, &xfer);
        else appMessage(&window, T("Paste"), T("Open the directory %1 again first: this session has a single connection.", r.dir));
        return;
      }
      queueHeld(r, names, panel, target, xfer);
      return;
    }
    if (const QStringList files = fileclipboard::local(); !files.isEmpty())
    {
      QStringList there, gone; for (const QString & f : files) (QFileInfo(f).exists() || QFileInfo(f).isSymLink() ? there : gone) << f;
      if (!gone.isEmpty()) appWarning(&window, T("Paste"), T("These files do not exist anymore:\n\n%1", gone.mid(0, 10).join("\n")));
      if (!there.isEmpty() && panel->onDropExternal) panel->onDropExternal(panel, there, QString());
      return;
    }
    // WinSCP: a URL opens a session (here: in the Login dialog, to be looked at), anything else is a path
    const QString text = fileclipboard::text();
    if (text.isEmpty()) return;
    if (engine::ConnectOptions o; engine::parseSessionUrl(s8(text), o)) { openSessionUrl(text, true); return; }
    panel->navigate(resolveTarget(panel, text));
  };
  static QString scriptedRename;   // WINSCP_UITEST "rename|<side>|<new name>": the name typed
  // focus: on the renamed file (not if the user has clicked on another one meanwhile). False: not that name, it can be typed again.
  auto renameFile = [&](FilePanel * panel, const QString & name, const QString & nn, bool focus) -> bool {
    if (nn.contains('/') || nn == "." || nn == "..") { appMessage(&window, T("Rename"), T("The file name cannot contain \"/\".")); return false; }
    std::string err;
    bool ok = panel->isRemote() ? engine::remoteRename(s8(name), s8(nn), &err)
                                : engine::localRename(s8(panel->path()), s8(name), s8(nn), &err);
    panel->refresh();
    if (ok) { if (focus) panel->focusName(nn); window.statusBar()->showMessage(T("Renamed to %1", nn)); return true; }
    if (panel->isRemote() && engine::userDeclined()) { window.statusBar()->clearMessage(); return true; }      // (that was the answer to the question, no failure)
    window.statusBar()->showMessage(T("Rename failed"));
    const QString why = err.empty() ? T("The operation failed.") : u8(err).trimmed();
    appMessage(&window, T("Rename"), panel->isRemote() ? why : T("Error renaming file '%1' to '%2'.", name, nn) + "\n\n" + why);
    return true;
  };
  auto doRename = [&, renameFile] {
    if (busy()) return;
    if (active->treeHasKeyboard() && active->canRenameInTree()) { active->startTreeRename(active->tree()->currentIndex().data(FilePanel::TreePath).toString()); return; }
    const QString name = active->itemToRename();
    if (name.isEmpty()) { window.statusBar()->showMessage(T("Select exactly one item to rename")); return; }
    if (scriptedRename.isEmpty() && active->startRename(name)) return;
    bool okIn = !scriptedRename.isEmpty();
    // (the column with the names is not shown)
    const QString nn = okIn ? scriptedRename : QInputDialog::getText(&window, T("Rename"), T("New name:"), QLineEdit::Normal, name, &okIn);
    scriptedRename.clear();
    if (okIn && !nn.isEmpty() && nn != name) renameFile(active, name, nn, true);
  };
  for (FilePanel * p : { left, right })
  {
    p->onRenameWanted = [&, doRename, p] { if (active == p && !p->itemToRename().isEmpty() && !gTransferRunning.load() && engine::engineFree()) doRename(); };
    p->onRename = [&, renameFile, p](const FilePanel::Renamed & r) {
      afterEngine(&window, [&, renameFile, p, r] {
        // (another tab, another directory, the file gone meanwhile)
        if (!r.valid() || busy()) return;
        if (!renameFile(p, r.name, r.newName, r.byKey) && r.valid()) p->startRename(r.name, r.newName);
      });
    };
  }
  // In the tree of local directories: both panels may be in it, and so may the tabs in the background. As in WinSCP, a name that is
  // refused can be corrected.
  for (FilePanel * p : { left, right }) p->onTreeRename = [&, p](const QString & path, const QString & nn) {
    if (busy()) return;
    const QString dir = u8(engine::parentDir(s8(path))), name = path.section('/', -1), now = u8(engine::joinPath(s8(dir), s8(nn)));
    std::string err;
    if (nn.contains('/') || nn == "." || nn == "..") appMessage(&window, T("Rename"), T("The file name cannot contain \"/\"."));
    else if (engine::localRename(s8(dir), s8(name), s8(nn), &err))
    {
      for (FilePanel * q : { left, right }) q->directoryRenamed(path, now);
      for (TabInfo & t : tabInfo) if (t.local == path || t.local.startsWith(path + "/")) t.local = now + t.local.mid(path.size());
      window.statusBar()->showMessage(T("Renamed to %1", nn));
      return;
    }
    else appMessage(&window, T("Rename"), T("Error renaming file '%1' to '%2'.", name, nn) + "\n\n" + u8(err));
    p->startTreeRename(path, nn);
  };
  // `alternative` (Shift+Delete, WinSCP): past the remote recycle bin when the site uses it
  // "Proceed in Background": the queue goes on with what is left
  auto deleteRemoteInBackground = [&](const QStringList & names, bool alternative, const QString & dir) -> bool {
    std::string err;
    const int id = engine::queueDelete(namesOf(names), alternative, &err);
    if (id == 0) { appMessage(&window, T("Delete"), u8(err)); return false; }
    auto b = std::make_shared<TransferBatch>();
    b->to = right; b->toDir = dir; b->upload = b->remove = true; b->session = engine::shownSessionId(); b->total = 1;
    batches << b; showQueue();
    queueAdd(TN("Delete"), names.size() == 1 ? dir + (dir.endsWith('/') ? "" : "/") + names.first() : dir, QString(), 0, id);
    batchOf.insert(id, b);
    window.statusBar()->showMessage(T("%1 item(s) are being deleted in the background", translate::number(names.size())));
    return true;
  };
  auto deleteLocalInBackground = [&](const QStringList & names, bool toTrash, const QString & dir) -> bool {
    showQueue();
    const int id = queueAdd(TN("Delete"), names.size() == 1 ? dir + (dir.endsWith('/') ? "" : "/") + names.first() : dir, QString(), 0);
    queueStatus(id, "active");
    auto stop = std::make_shared<std::atomic<bool>>(false);
    Erasing & e = erasing[id]; e.stop = stop;
    e.thread = std::thread([&, names, toTrash, dir, id, stop] {
      QStringList failed; QString why; int n = 0;
      for (const QString & name : names)
      {
        if (*stop) break;
        if (const int slow = uiScripted() ? qEnvironmentVariableIntValue("FREESCP_OPERATION_MS") : 0; slow > 0) std::this_thread::sleep_for(std::chrono::milliseconds(slow));
        const QString path = dir + (dir.endsWith('/') ? "" : "/") + name; QString error;
        // (without a recycle bin it is not deleted for good: there is nobody to ask)
        if (!(toTrash ? localTrash(path, &error) : localDelete(path, [&](const QString &) { return !*stop; }, &error)) && !*stop) { failed << name; why = error; }
        ++n; const int percent = 100 * n / (int)names.size();
        QMetaObject::invokeMethod(&window, [&, id, percent] { queuePercent(id, percent); }, Qt::QueuedConnection);
      }
      QMetaObject::invokeMethod(&window, [&, id, dir, stop, failed, why] {
        if (const auto x = erasing.find(id); x != erasing.end()) { x->second.thread.join(); erasing.erase(x); }
        syncQueueButtons();
        queueStatus(id, *stop ? "cancelled" : failed.isEmpty() ? "done" : "failed: " + why.section('\n', 0, 0));
        for (FilePanel * p : { left, right }) if (!p->isRemote() && p->path() == dir) p->refresh();
        window.statusBar()->showMessage(*stop ? T("Cancelled") : failed.isEmpty() ? T("The files were deleted in the background.") : T("Not all files were deleted in the background."));
        if (!failed.isEmpty() && !*stop) appMessage(&window, T("Delete"), T("%1 item(s) could not be deleted:\n\n%2\n\n%3", failed.size(), failed.mid(0, 10).join("\n") + (failed.size() > 10 ? "\n\xE2\x80\xA6" : ""), why));
      }, Qt::QueuedConnection);
    });
    syncQueueButtons();
    window.statusBar()->showMessage(T("%1 item(s) are being deleted in the background", translate::number(names.size())));
    return true;
  };
  auto deleteFiles = [&, fileOperation, reportOperation, namesOf](bool alternative) {
    if (busy()) return;
    QStringList sel = active->operandItems();
    if (sel.isEmpty()) { window.statusBar()->showMessage(T("No files selected")); return; }
    const bool remote = active->isRemote();
    const bool recycle = remote ? engine::deleteRecycles(alternative) : gUi.deleteToTrash != alternative;
    const QString question = sel.size() == 1
      ? (recycle ? T("Are you sure you want to move file '%1' to recycle bin?", sel.first()) : T("Are you sure you want to delete file '%1'?", sel.first()))
      : (recycle ? T("Are you sure you want to move %1 selected files to recycle bin?", sel.size()) : T("Are you sure you want to delete %1 selected files?", sel.size()));
    if (gConfirmDelete && appMessage(&window, T("Delete"), question,
                                     QMessageBox::Yes | QMessageBox::No, QMessageBox::No) != QMessageBox::Yes) return;
    FilePanel * panel = active;
    panel->saveSelection();
    const QString dir = panel->path(); const int total = (int)sel.size();
    engine::logLine("[ui] doDelete: " + std::to_string(sel.size()) + " item(s) remote=" + (remote ? "1" : "0") + " in '" + s8(dir) + "'");
    engine::ManyResult r; QStringList noTrash; bool behind = false;      // behind: the rest goes on in the background
    auto local = [&](const QStringList & names, bool toTrash, const opwindow::Step & step) {
      for (const QString & n : names)
      {
        const QString path = dir + (dir.endsWith('/') ? "" : "/") + n; const int finished = r.done + (int)r.failed.size();
        if (!step(path, finished)) { r.cancelled = true; return; }
        QString error; bool stopped = false;
        if (toTrash ? localTrash(path, &error) : localDelete(path, [&](const QString & at) { stopped = stopped || !step(at, finished); return !stopped; }, &error)) { ++r.done; r.finished.push_back(s8(n)); }
        else if (stopped) { r.cancelled = true; return; }
        else if (toTrash) noTrash << n;
        else r.failed.push_back(s8(n));
        if (!error.isEmpty()) r.error = s8(error);
      }
    };
    opwindow::Outcome o = fileOperation(T("Deleting"), "delete", total, [&](const opwindow::Step & step) {
      if (remote) r = engine::remoteDeleteMany(namesOf(sel), alternative, [&](const std::string & f, int n) { return step(u8(f), n); });
      else local(sel, recycle, step);
    }, opwindow::Options{ remote ? engine::queueSupported() : true, remote });
    if (o.background && r.cancelled)
    {
      QStringList rest;
      for (const QString & n : sel) if (!noTrash.contains(n) && std::find(r.finished.begin(), r.finished.end(), s8(n)) == r.finished.end() && std::find(r.failed.begin(), r.failed.end(), s8(n)) == r.failed.end()) rest << n;
      engine::logLine("[ui] doDelete: " + std::to_string(r.done) + " done, " + std::to_string(rest.size()) + " go on in the background");
      if (rest.isEmpty() || (remote ? deleteRemoteInBackground(rest, alternative, dir) : deleteLocalInBackground(rest, recycle, dir))) behind = true, r.cancelled = false, r.done = total - (int)r.failed.size();
    }
    // Without a recycle bin (another disk, a network volume) nothing is deleted for good unasked
    if (!noTrash.isEmpty() && !r.cancelled)
    {
      const std::string why = r.error; r.error.clear();
      if (appMessage(&window, T("Delete"), T("%1 item(s) could not be moved to the recycle bin:\n\n%2\n\n%3\n\nDo you want to delete them permanently?", noTrash.size(),
                                        noTrash.mid(0, 10).join("\n") + (noTrash.size() > 10 ? "\n\xE2\x80\xA6" : ""), u8(why)), QMessageBox::Yes | QMessageBox::No, QMessageBox::No) == QMessageBox::Yes)
        o.ms += fileOperation(T("Deleting"), "delete", total, [&](const opwindow::Step & step) { local(noTrash, false, step); }).ms;
      else noTrash.clear(), r.cancelled = false, sel.clear();              // (it has been said)
    }
    engine::logLine("[ui] doDelete done: " + std::to_string(r.done) + "/" + std::to_string(total) + (r.error.empty() ? "" : (" lastErr=" + r.error)));
    refreshAfter(panel);
    if (!behind) window.statusBar()->showMessage(recycle ? T("Moved %1/%2 item(s) to recycle bin", translate::number(r.done), translate::number(total)) : T("Deleted %1/%2 item(s)", translate::number(r.done), translate::number(total)));
    operationComplete(o.ms);
    onceFinished(o, !r.cancelled && r.done == total);
    if (sel.isEmpty()) return;
    if (recycle && noTrash.isEmpty()) reportOperation(T("Delete"), TN("%1 of %2 item(s) were moved to the recycle bin. The others are still marked."), TN("%1 of %2 item(s) could not be moved to the recycle bin:"), r, total, T("They were not deleted."));
    else reportOperation(T("Delete"), TN("%1 of %2 item(s) were deleted. The others are still marked."), TN("%1 of %2 item(s) could not be deleted:"), r, total);
  };
  auto doDelete = [&] { deleteFiles(false); };
  // Properties (F9) of the selected entries: permissions, and on servers that allow it owner and group.
  auto doProps = [&, fileOperation, reportOperation, namesOf] {
    if (active->isRemote() && busy()) return;
    FilePanel * panel = active;
    const QStringList sel = panel->operandItems();
    if (sel.isEmpty()) { window.statusBar()->showMessage(T("No files selected")); return; }
    PropsRequest rq;
    rq.names = sel; rq.location = panel->path(); rq.remote = panel->isRemote();
    qint64 bytes = 0; bool sizeKnown = true;
    for (const QString & n : sel)
    {
      const engine::DirEntry * x = panel->entryNamed(n);
      if (x != nullptr && x->isDir) { rq.anyDirectory = true; if (!panel->hasDirSize(n)) sizeKnown = false; }
      bytes += panel->sizeOf(n);
    }
    if (sizeKnown) rq.sizeText = sel.size() > 1 ? T("%1 in %2 items", u8(engine::formatSize(bytes)), translate::number(sel.size())) : u8(engine::formatSize(bytes));
    else if (sel.size() > 1) rq.sizeText = T("%1 items", translate::number(sel.size()));
    const engine::DirEntry * e = panel->entryNamed(sel.first());
    if (e != nullptr && sel.size() == 1)
    {
      rq.linkTarget = u8(e->linkTarget);
      rq.modified = formatPanelTime(e->mtimeSecs, e->mtimeHasSeconds);
    }
    if (panel->isRemote())
    {
      using C = engine::Capability;
      rq.canChangeRights = engine::remoteCapable(C::ChangeMode);
      rq.canChangeOwner = engine::remoteCapable(C::ChangeOwner);
      rq.canChangeGroup = engine::remoteCapable(C::ChangeGroup);
      if (e != nullptr)
      {
        // owner / group as WinSCP shows them: the value the selection shares, and the known ones to choose from
        std::vector<std::string> names; for (const QString & n : sel) names.push_back(s8(n));
        const engine::OwnershipInfo own = engine::remoteOwnership(names);
        rq.owner = u8(own.owner); rq.group = u8(own.group);
        for (const std::string & x : own.owners) rq.owners << u8(x);
        for (const std::string & x : own.groups) rq.groups << u8(x);
        rq.rights = panellogic::octalFromRights(e->rights);
        if (rq.rights < 0 && rq.canChangeRights) { const std::string oct = engine::remoteFileOctal(e->name); if (!oct.empty()) rq.rights = QString(u8(oct)).toInt(nullptr, 8); }
      }
    }
    else
    {
      LocalFileInfo li;
      if (localFileInfo(panel->path() + "/" + sel.first(), li)) { rq.rights = li.mode; rq.owner = li.owner; rq.group = li.group; }
      rq.canChangeRights = true;
    }
    if (panel->isRemote())
    {
      for (const std::string & a : engine::checksumAlgorithms()) rq.algorithms << u8(a);
      rq.checksum = [&, fileOperation, namesOf, sel](const QString & algorithm, QList<QPair<QString, QString>> & result) -> QString {
        QWidget * front = QApplication::activeModalWidget();
        if (!engine::remoteCapable(engine::Capability::Checksum) && !engine::shellAvailable())
        {
          if (QSettings().value("prefs/confirmCommandSession", true).toBool() &&
              appMessage(front, T("Confirm"), T("The checksum has to be calculated in a separate shell session. Do you want to open one?"), QMessageBox::Ok | QMessageBox::Cancel, QMessageBox::Ok) != QMessageBox::Ok) return QString();
          std::string why;
          if (!engine::openShellSession(&why)) return T("The shell session could not be opened.\n\n%1", u8(why));
        }
        std::vector<std::pair<std::string, std::string>> found; std::string error; bool ok = false;
        fileOperation(T("Calculating file checksum"), "properties", 0, [&](const opwindow::Step & step) {
          ok = engine::remoteChecksums(namesOf(sel), s8(algorithm), found, [&](const std::string & f, int n) { return step(u8(f), n); }, &error); });
        for (const auto & f : found) result << qMakePair(u8(f.first), u8(f.second));
        return ok ? QString() : u8(error).trimmed();
      };
    }
    // S3: the listing does not have the permissions (ACL); of files only, as in WinSCP
    auto loadAcl = [&, fileOperation, namesOf](std::vector<engine::FileAcl> & acls) {
      engine::ManyResult got;
      fileOperation(T("Reading permissions"), "properties", (int)sel.size(), [&](const opwindow::Step & step) {
        got = engine::remoteAclMany(namesOf(sel), acls, [&](const std::string & f, int n) { return step(u8(f), n); }); });
      for (const auto & a : acls) if (a.known) panel->setRights(rq.location, u8(a.name), u8(a.text));
      return got;
    };
    if (panel->isRemote() && !rq.anyDirectory && engine::remoteCapable(engine::Capability::ChangeAcl))
    {
      std::vector<engine::FileAcl> acls;
      const engine::ManyResult got = loadAcl(acls);
      if (got.cancelled) return;
      if (!got.failed.empty())
      {
        if (engine::sessionLost()) { offerReconnect(QString()); return; }
        appMessage(&window, T("Properties"), T("The permissions of %1 of %2 item(s) could not be read. They cannot be changed.", (int)got.failed.size(), (int)sel.size()) + "\n\n" + u8(got.error).trimmed());
      }
      else
      {
        int all = 07777, any = 0; for (const auto & a : acls) { all &= a.bits; any |= a.bits; }
        rq.acl = rq.canChangeRights = true; rq.rights = all; rq.aclMixed = any & ~all;
      }
    }
    // ...and the tags, of one file (a server that has none says so: then there is no page for them)
    if (panel->isRemote() && sel.size() == 1 && !rq.anyDirectory && engine::remoteCapable(engine::Capability::Tags))
    {
      std::vector<std::pair<std::string, std::string>> tags; std::string why;
      fileOperation(T("Reading tags"), "properties", 0, [&](const opwindow::Step &) { rq.hasTags = engine::remoteTags(s8(sel.first()), tags, &why); });
      for (const auto & t : tags) rq.tags << qMakePair(u8(t.first), u8(t.second));
      if (!rq.hasTags) log("Tags: " + u8(why));
    }
    const PropsResult r = showPropertiesDialog(&window, rq);
    if (!r.accepted || !r.anything()) return;
    panel->saveSelection();
    if (panel->isRemote())
    {
        engine::RemoteProps p;
        p.setRights = r.rightsChanged && !rq.acl; p.octal = s8(r.octal); p.addXToDirs = r.addXToDirs;
        p.setAcl = r.rightsChanged && rq.acl; p.aclSet = r.aclSet; p.aclUnset = r.aclUnset;
        p.setTags = r.tagsChanged; for (const auto & t : r.tags) p.tags.emplace_back(s8(t.first), s8(t.second));
        p.setOwner = r.ownerChanged; p.owner = s8(r.owner);
        p.setGroup = r.groupChanged; p.group = s8(r.group);
        p.recursive = r.recursive;
        engine::ManyResult result;
        const opwindow::Outcome o = fileOperation(T("Setting properties"), "properties", (int)sel.size(), [&](const opwindow::Step & step) {
          result = engine::remoteSetPropertiesMany(namesOf(sel), p, [&](const std::string & f, int n) { return step(u8(f), n); }); }, opwindow::Options{ false, true });
        refreshAfter(panel); onceFinished(o, !result.cancelled && result.done == (int)sel.size());
        if (p.setAcl && result.done > 0 && !engine::sessionLost()) { std::vector<engine::FileAcl> now; loadAcl(now); }      // (for the column)
        window.statusBar()->showMessage(T("Properties changed for %1 of %2 item(s)", result.done, sel.size()));
        reportOperation(T("Properties"), TN("The properties of %1 of %2 item(s) were changed."), TN("The properties of %1 of %2 item(s) could not be changed:"), result, (int)sel.size());
        return;
    }
    int ok = 0; QString lastErr;
    for (const QString & n : sel)
    {
      QString err;
      if (!r.rightsChanged || localChmod(panel->path() + "/" + n, r.octal.toInt(nullptr, 8), &err)) ++ok; else lastErr = err;
    }
    panel->refresh();
    window.statusBar()->showMessage(T("Properties changed for %1 of %2 item(s)", ok, sel.size()));
    if (ok < sel.size())
      appMessage(&window, T("Properties"), T("The properties of %1 of %2 item(s) could not be changed.\n\n%3", sel.size() - ok, sel.size(), lastErr.trimmed()));
  };

  // New > Link (Ctrl+Alt+F6): a symbolic (or hard) link in the active panel's directory.
  auto createLink = [&](FilePanel * panel, const QString & name, const QString & target, bool symbolic) -> bool {
    QString error;
    bool ok;
    if (panel->isRemote()) { std::string err; ok = engine::remoteCreateLink(s8(name), s8(target), symbolic, &err); error = u8(err); }
    else ok = localCreateLink(panel->path() + "/" + name, target, symbolic, panel->path(), &error);
    panel->refresh();
    if (ok) { panel->focusName(name); window.statusBar()->showMessage(T("Created link %1", name)); }
    else
    {
      window.statusBar()->showMessage(T("Create link failed"));
      appMessage(&window, T("Add Link"), T("Error creating link \"%1\".\n\n%2", name, error.trimmed().isEmpty() ? T("The operation failed.") : error.trimmed()));
    }
    return ok;
  };
  auto doNewLink = [&] {
    if (noPanel()) return;
    if (active->isRemote() && busy()) return;
    FilePanel * panel = active;
    using C = engine::Capability;
    const bool canSym = !panel->isRemote() || engine::remoteCapable(C::SymbolicLink);
    const bool canHard = !panel->isRemote() || engine::remoteCapable(C::HardLink);
    if (!canSym && !canHard) { appMessage(&window, T("Add Link"), T("The server does not support links.")); return; }
    QString name, target; bool symbolic = canSym;
    const QStringList sel = panel->operandItems();
    if (sel.size() == 1) target = sel.first();     // WinSCP: the link points to the selected file
    if (!showLinkDialog(&window, name, target, symbolic, canSym, canHard)) return;
    createLink(panel, name, target, symbolic);
  };
  // Edit Link (Alt+F6): where the symbolic link points to
  auto oneLink = [&](FilePanel * panel) -> const engine::DirEntry * {
    const QStringList sel = panel->operandItems();
    const engine::DirEntry * e = sel.size() == 1 ? panel->entryNamed(sel.first()) : nullptr;
    return e != nullptr && e->isLink ? e : nullptr;
  };
  auto doEditLink = [&, oneLink] {
    if (active->isRemote() && busy()) return;
    FilePanel * panel = active;
    const engine::DirEntry * e = oneLink(panel);
    if (e == nullptr) { window.statusBar()->showMessage(T("Select one symbolic link")); return; }
    QString name = u8(e->name), target = u8(e->linkTarget); bool symbolic = true;
    if (!showLinkDialog(&window, name, target, symbolic, true, false, true) || target == u8(e->linkTarget)) return;
    QString error; bool ok;
    if (panel->isRemote()) { std::string err; ok = engine::remoteEditLink(s8(name), s8(target), &err); error = u8(err).trimmed(); }
    else ok = localEditLink(panel->path() + "/" + name, target, &error);
    panel->refresh(); panel->focusName(name);
    window.statusBar()->showMessage(ok ? T("Changed link %1", name) : T("The link was not changed"));
    if (!ok) appMessage(&window, T("Edit Link"), T("Error changing link \"%1\".\n\n%2", name, error.isEmpty() ? QString(T("The operation failed.")) : error));
    else if (!error.isEmpty()) appWarning(&window, T("Edit Link"), error);
  };

  // Duplicate (Shift+F5) / Move To (Shift+F6): copy or move within the same side - on the server for
  // a remote panel (nothing is downloaded), on this machine for a local one.
  auto copyOrMoveWithin = [&, fileOperation, reportOperation, namesOf](FilePanel * panel, bool move, const QStringList & names, const QString & targetDir, const QString & newName) -> bool {
    panel->saveSelection();
    const QString tdir = resolveTarget(panel, targetDir), from = panel->path();      // "archive" = a directory below this one, never "/"
    engine::ManyResult r;
    const opwindow::Outcome o = fileOperation(move ? T("Moving") : T("Copying"), move ? "move" : "duplicate", (int)names.size(), [&](const opwindow::Step & step) {
      if (panel->isRemote())
      { r = engine::remoteCopyOrMoveMany(move, namesOf(names), s8(tdir), names.size() == 1 ? s8(newName) : std::string(), [&](const std::string & f, int n) { return step(u8(f), n); }); return; }
      for (const QString & n : names)
      {
        const QString nn = (names.size() == 1 && !newName.isEmpty()) ? newName : n;
        if (!step(from + "/" + n, r.done + (int)r.failed.size())) { r.cancelled = true; return; }
        QString err;
        if (localCopyOrMove(from + "/" + n, tdir + (tdir.endsWith('/') ? "" : "/") + nn, move, &err)) ++r.done; else { r.failed.push_back(s8(n)); r.error = s8(err); }
      }
    }, opwindow::Options{ false, panel->isRemote() });
    refreshAfter(left); refreshAfter(right); onceFinished(o, !r.cancelled && r.done == names.size());
    window.statusBar()->showMessage(move ? T("Moved %1 of %2 item(s)", r.done, names.size()) : T("Duplicated %1 of %2 item(s)", r.done, names.size()));
    if (move) reportOperation(T("Move"), TN("%1 of %2 item(s) were moved. The others are still marked."), TN("%1 of %2 item(s) could not be moved:"), r, (int)names.size());
    else reportOperation(T("Duplicate"), TN("%1 of %2 item(s) were duplicated."), TN("%1 of %2 item(s) could not be duplicated:"), r, (int)names.size());
    return r.done == names.size();
  };
  moveIntoFolder = [&](FilePanel * panel, const QStringList & names, const QString & dir) {
    if (panel->isRemote() && busy()) return;
    if (panel->isRemote() && !engine::remoteCapable(engine::Capability::RemoteMove)) { appMessage(&window, T("Move"), T("The server does not support moving files.")); return; }
    if (appMessage(&window, T("Move"), names.size() == 1 ? T("Move '%1' to '%2'?", names.first(), dir) : T("Move %1 items to '%2'?", names.size(), dir),
                   QMessageBox::Ok | QMessageBox::Cancel, QMessageBox::Ok) != QMessageBox::Ok) return;
    const QStringList free = confirmOverwrite(panel, names, dir);
    if (!free.isEmpty()) copyOrMoveWithin(panel, true, free, dir, QString());
  };
  auto doCopyOrMoveWithin = [&, draggedFiles, copyRemoteFiles](bool move) {
    if (busy()) return;
    FilePanel * panel = active;
    const QStringList sel = panel->operandItems();
    if (sel.isEmpty()) { window.statusBar()->showMessage(T("No files selected")); return; }
    if (panel->isRemote() && !move)
    {
      if (const Dragged d = draggedFiles(sel); d.drag) copyRemoteFiles(d.drag, sel, engine::shownSessionId(), panel->path(), engine::shownSessionId(), T("Duplicate"));
      return;
    }
    if (panel->isRemote() && !engine::remoteCapable(engine::Capability::RemoteMove)) { appMessage(&window, T("Move"), T("The server does not support moving files.")); return; }
    QString targetDir = panel->path(), newName = sel.size() == 1 ? sel.first() : QString();
    if (!showRemoteCopyDialog(&window, move, sel, targetDir, newName, panel->isRemote())) return;
    copyOrMoveWithin(panel, move, sel, targetDir, newName);
  };

  // Server and Protocol Information (the session's protocol, encryption, capabilities, free space).
  auto doSessionInfo = [&] {
    if (!engine::remoteConnected()) { appMessage(&window, T("Server and Protocol Information"), T("Connect a remote session first.")); return; }
    if (busy()) return;
    FilePanel * rp = right->isRemote() ? right : left;
    showSessionInfoDialog(&window, engine::sessionInformation(), rp->path(),
      [&](const QString & path, engine::SpaceInfo & si, QString * error) -> bool {
        std::string err; const bool ok = engine::remoteSpaceAvailable(s8(path), si, &err);
        if (!ok && error) *error = u8(err);
        return ok;
      });
  };

  // The file to hand to another application: a remote file is downloaded to its own temporary
  // directory and watched - every save uploads it again. "" when the download failed (reported).
  auto fileForOutside = [&](const QString & f, const QString & what, bool text = false) -> QString {
    if (!active->isRemote()) return active->path() + "/" + f;
    static int openSeq = 0;      // one directory per opened file: same-named files of two directories stay apart
    QString tmp = tempdirs::forRemoteFile(QString("open/%1").arg(++openSeq), tabName(curTab), active->path());
    std::string err; engine::TransferSettings how; how.mode = text ? 1 : 0;
    window.statusBar()->showMessage(T("Opening %1…", f));
    QApplication::processEvents();
    if (!engine::downloadFromRemote(engine::joinPath(s8(active->path()), s8(f)), s8(tmp), &err, true, &how))
    { appMessage(&window, what, T("Could not download: %1", u8(err))); return QString(); }
    const QString localPath = tmp + "/" + f;
    // watch the temp copy: any save (this app's editor or an external one) re-uploads it
    outside[localPath] = OutsideEdit{ active->path(), engine::shownSessionId() }; outside[localPath].text = text;
    if (!watcher->files().contains(localPath)) watcher->addPath(localPath);
    return localPath;
  };
  auto doOpen = [&] {
    if (active->isRemote() && busy()) return;
    QStringList sel = active->operandFiles();
    if (sel.size() != 1) { window.statusBar()->showMessage(T("Select one file to open")); return; }
    QString f = sel.first();
    const QString localPath = fileForOutside(f, T("Open"));
    if (localPath.isEmpty()) return;
    if (uiScripted()) { fprintf(stdout, "[open] %s\n", localPath.toUtf8().constData()); fflush(stdout); }
    else QDesktopServices::openUrl(QUrl::fromLocalFile(localPath));
    window.statusBar()->showMessage(active->isRemote() ? T("Opened %1 (auto-uploads on save)", f) : T("Opened %1", f));
  };
  // F4 with an external editor or the associated application (Preferences > Editors).
  auto editOutside = [&](const QString & f, const exteditor::Editor & e) {
    const QString localPath = fileForOutside(f, T("Edit"), e.kind == exteditor::External && e.text);
    if (localPath.isEmpty()) return;
    if (e.kind == exteditor::Associated)
    {
      if (uiScripted()) { fprintf(stderr, "[exteditor] associated %s\n", localPath.toUtf8().constData()); fflush(stderr); }
      else QDesktopServices::openUrl(QUrl::fromLocalFile(localPath));
      window.statusBar()->showMessage(active->isRemote() ? T("Opened %1 (uploaded again on every save)", f) : T("Opened %1", f));
      return;
    }
#ifdef __APPLE__
    const bool mac = true;
#else
    const bool mac = false;
#endif
    std::string program, err; std::vector<std::string> args;
    if (!exteditor::commandFor(e.command, s8(localPath), mac, program, args, &err)) { appMessage(&window, T("Edit"), T(u8(err))); return; }
    QStringList qargs; for (const std::string & a : args) qargs << u8(a);
    if (uiScripted()) { fprintf(stderr, "[exteditor] external %s [%s]\n", program.c_str(), qargs.join("|").toUtf8().constData()); fflush(stderr); }
    if (!QProcess::startDetached(u8(program), qargs))
    {
      appMessage(&window, T("Edit"), T("The editor could not be started:\n\n%1\n\nCheck it in Preferences > Editors.", u8(e.command)));
      return;
    }
    log("Editing " + f + " in " + u8(e.command) + (active->isRemote() ? " (uploaded again on every save)" : ""));
    window.statusBar()->showMessage(active->isRemote() ? T("Opened %1 in the external editor (uploaded again on every save)", f) : T("Opened %1 in the external editor", f));
  };
  // Internal editor (F4): download a remote file to temp, edit it in the built-in text editor; Save
  // writes it back (and uploads it for a remote file). The file's encoding and line endings are kept.
  static QList<QPointer<EditorWindow>> editors;      // open editor windows (the scripted checks address the last one)
  auto editFile = [&](const exteditor::Editor * own) {       // null: Preferences > Editors decides
    if (active->isRemote() && busy()) return;
    QStringList sel = active->operandFiles();
    if (sel.size() != 1) { window.statusBar()->showMessage(T("Select one file to edit")); return; }
    QString f = sel.first();
    // Preferences > Editors: the first editor whose mask matches (none: the internal one)
    if (const exteditor::Editor * e = own != nullptr ? own : exteditor::forFile(gEditors, s8(f)); e != nullptr && e->kind != exteditor::Internal)
    { editOutside(f, *e); return; }
    bool remote = active->isRemote();
    QString remoteDir = active->path();
    QString localPath;
    if (remote)
    {
      // one directory per editor: two files of the same name from different directories must not share a copy
      static int editSeq = 0;
      QString tmp = tempdirs::forRemoteFile(QString("edit/%1").arg(++editSeq), tabName(curTab), remoteDir);
      std::string err;
      if (!engine::downloadFromRemote(engine::joinPath(s8(remoteDir), s8(f)), s8(tmp), &err, true))
      { appMessage(&window, T("Edit"), T("Could not download: %1", u8(err))); return; }
      localPath = tmp + "/" + f;
    }
    else localPath = active->path() + "/" + f;

    QFile file(localPath);
    if (!file.open(QIODevice::ReadOnly)) { appMessage(&window, T("Edit"), T("Cannot open the file:\n%1", file.errorString())); return; }
    if (file.size() > 64 * 1024 * 1024) { appMessage(&window, T("Edit"), T("The file is too large for the internal editor (over 64 MB). Open it with F3 instead.")); return; }
    const QByteArray bytes = file.readAll(); file.close();

    QString refusal;
    auto * ed = EditorWindow::create(&window, f + (remote ? "  \xE2\x80\x94  " + T("%1 (remote)", remoteDir) : "  \xE2\x80\x94  " + active->path()), bytes, &refusal);
    if (ed == nullptr) { appMessage(&window, T("Edit"), f + "\n\n" + refusal); return; }
    const int sessionId = remote ? engine::activeSessionId() : 0;      // the tab the file came from
    auto sameSession = [sessionId, &window](const QString & what) -> bool {
      if (engine::activeSessionId() == sessionId) return true;
      appMessage(&window, what, T("This file belongs to another session. Switch to its tab first:\nthe same path may exist on the server of the tab that is open now."));
      return false;
    };
    ed->onSave = [=, &window, &left, &right](const QByteArray & out) -> bool {
      if (remote && gTransferRunning.load()) { appMessage(&window, T("Save"), T("A transfer is running. Save again when it has finished.")); return false; }
      if (remote && !sameSession(T("Save"))) return false;
      // a local file is replaced in one step (a full disk must not leave half a file); the copy of a
      // remote file is ours alone
      QSaveFile o(localPath);
      o.setDirectWriteFallback(true);       // a file in a directory we cannot create files in
      if (!o.open(QIODevice::WriteOnly) || o.write(out) != out.size() || !o.commit())
      { appMessage(&window, T("Save"), T("Cannot write the file:\n%1", o.errorString())); return false; }
      if (!remote)
      {
        window.statusBar()->showMessage(T("Saved %1", f));
        for (FilePanel * p : { left, right }) if (!p->isRemote()) p->refresh();
        return true;
      }
      // Upload now and report the result: the editor only marks the text as saved when it is on the server.
      window.statusBar()->showMessage(T("Uploading %1…", f));
      QApplication::setOverrideCursor(Qt::BusyCursor);
      std::string err;
      const bool ok = engine::uploadToRemote(s8(localPath), s8(remoteDir), &err, true);
      QApplication::restoreOverrideCursor();
      if (!ok)
      {
        window.statusBar()->showMessage(T("Upload failed: %1", f));
        appMessage(&window, T("Save"), T("The file was not uploaded:\n\n%1", u8(err).trimmed()));
        if (engine::sessionLost()) offerReconnect(u8(err));
        return false;
      }
      window.statusBar()->showMessage(T("Uploaded %1", f));
      for (FilePanel * p : { left, right }) if (p->isRemote()) p->refresh();
      return true;
    };
    ed->onReload = [=, &right, &left](QByteArray & out, QString * error) -> bool {
      if (remote)
      {
        if (gTransferRunning.load()) { if (error) *error = T("A transfer is running; try again when it has finished."); return false; }
        if (engine::activeSessionId() != sessionId) { if (error) *error = T("This file belongs to another session. Switch to its tab first."); return false; }
        std::string err;
        // the session may be showing another directory by now: list the file's own directory first...
        engine::listRemoteDir(s8(remoteDir), &err);
        const bool ok = err.empty() && engine::downloadFromRemote(engine::joinPath(s8(remoteDir), s8(f)), s8(QFileInfo(localPath).absolutePath()), &err, true);
        // ...and give the session back to the panel: every panel operation works on the directory
        // the session lists (a Delete in the panel must never act on the editor's directory)
        for (FilePanel * p : { left, right }) if (p->isRemote()) p->refresh();
        if (!ok) { if (error) *error = u8(err); return false; }
      }
      QFile in(localPath);
      if (!in.open(QIODevice::ReadOnly)) { if (error) *error = in.errorString(); return false; }
      out = in.readAll();
      return true;
    };
    editors.append(ed);
    ed->show();
  };
  auto doEdit = [&] { editFile(nullptr); };
  auto doEditInternal = [&] { const exteditor::Editor e; editFile(&e); };
  auto doEditWith = [&] {
    if (active->operandFiles().size() != 1) { window.statusBar()->showMessage(T("Select one file to edit")); return; }
    exteditor::Editor e; bool remember = false;
    if (!showEditWithDialog(&window, e, remember)) return;
    if (remember && std::none_of(gEditors.begin(), gEditors.end(), [&](const exteditor::Editor & x) { return x.kind == exteditor::External && x.command == e.command; }))
    { gEditors.push_back(e); saveEditors(gEditors); }
    editFile(&e);
  };
  static std::function<void()> configureEditors;        // set below
  // WinSCP's list below its Edit command
  auto fillEditWith = [&, doEditInternal, doEditWith](QMenu * m) {
    m->clear();
    m->addAction(explorer ? T("&Internal editor") : T("&Internal editor\tCtrl+Alt+F4"), doEditInternal);
    m->addSeparator();
    QStringList seen;
    for (const exteditor::Editor & e : gEditors)
    {
      if (e.kind != exteditor::External || seen.contains(u8(e.command))) continue;
      seen << u8(e.command);
      m->addAction(QString(u8(e.command)).replace("&", "&&"), [&, e] { editFile(&e); });
    }
    m->addAction(T("Edit &With\xE2\x80\xA6"), doEditWith);
    m->addSeparator();
    m->addAction(T("&Configure\xE2\x80\xA6"), [] { if (configureEditors) configureEditors(); });
  };
  auto doQuit = [&] { window.close(); };
  static std::function<void()> syncNow, keepNow;         // (set below)
  // FreeSCP "Work/web" -synchronize <local> <remote>: WinSCP's command line (startlogic.h)
  auto runStart = [&, openSessionUrl] {
    const QString name = u8(start.session);
    if (name.isEmpty()) doConnect();
    else if (urllogic::isSessionUrl(start.session)) openSessionUrl(name, false);
    else if (savedSiteNames().contains(name)) { engine::ConnectOptions o; if (!loadSite(name, o) || !connectWith(o)) return; }
    else if (start.command == startlogic::None && siteFolders().contains(name)) { openSiteFolder(name); return; }
    else if (start.command == startlogic::None && workspaceNames().contains(name)) { openWorkspace(name); return; }
    else { appMessage(&window, "FreeSCP", T("There is no saved site '%1'.", name)); needSession(true); return; }
    if (start.command == startlogic::None || !right->isRemote() || curTab < 0 || engine::sessionDormant() || engine::sessionLost()) return;
    if (start.command == startlogic::Edit)
    {
      const QString path = u8(panellogic::normalizePath(engine::joinPath(s8(right->path()), start.parameters[0]))), file = path.section('/', -1);
      right->onActivated(); right->navigate(path.section('/', 0, -2).isEmpty() ? QString("/") : path.section('/', 0, -2)); right->clearSelection();
      if (!right->focusName(file)) { appMessage(&window, T("Edit"), T("The file \"%1\" does not exist.", path)); return; }
      editFile(nullptr);
      return;
    }
    if (start.command == startlogic::Upload)
    {
      QStringList paths, none;
      for (const std::string & f : start.parameters)
      { const QString p = QDir::cleanPath(QDir::current().absoluteFilePath(u8(f))); const QFileInfo i(p); (i.exists() || i.isSymLink() ? paths : none) << p; }
      // (all of them or nothing: who sees the window open takes it for done)
      if (!none.isEmpty()) { appMessage(&window, T("Upload"), T("Nothing was uploaded. These files do not exist:\n\n%1", none.mid(0, 10).join("\n") + (none.size() > 10 ? "\n\xE2\x80\xA6" : ""))); return; }
      // Without a question only to where the command line says: the directory may be gone, and in the Login dialog another site can be chosen
      engine::ConnectOptions asked; std::string last; bool there = true;
      if (urllogic::isSessionUrl(start.session))
        there = engine::parseSessionUrl(start.session, asked, &last) && QString::compare(u8(asked.host), u8(connOpts.host), Qt::CaseInsensitive) == 0 && asked.port == connOpts.port && asked.protocol == connOpts.protocol
                && (asked.user.empty() || asked.user == connOpts.user);
      else there = loadSite(name, asked, false);
      const std::string dir = last.empty() ? asked.remoteDir : engine::joinPath(asked.remoteDir, last);
      if (!dir.empty() && right->path() != resolveTarget(right, u8(dir))) there = false;
      localOnTab(paths, engine::shownSessionId(), start.defaults && there ? Ask::Never : Ask::Always);
      return;
    }
    if (start.parameters.size() > 0)
    {
      const QString local = QDir::cleanPath(QDir::current().absoluteFilePath(u8(start.parameters[0])));
      if (!QFileInfo(local).isDir()) { appMessage(&window, T("Synchronize"), T("The local directory \"%1\" does not exist.", local)); return; }
      left->navigate(local);
    }
    if (start.parameters.size() > 1)
    {
      const QString remote = resolveTarget(right, u8(start.parameters[1]));
      right->navigate(remote);
      if (right->path() != remote) return;           // (it has been said)
    }
    left->onActivated();                       // from here to there
    (start.command == startlogic::Synchronize ? syncNow : keepNow)();
  };

  // Custom commands for the pairs of files in the synchronization checklist; set below, where the others are.
  static std::function<customcommands::List()> pairCommands; static std::function<void(const customcommands::Command &, const std::vector<int> &)> runPairCommand; static std::function<void()> customizePairCommands;
  // Synchronize directories (local panel <-> remote panel) via the engine's TSynchronizeChecklist.
  auto doSync = [&, fileOperation] {
    if (noPanel()) return;
    FilePanel * lp = left->isRemote() ? right : left;
    FilePanel * rp = left->isRemote() ? left : right;
    const bool two = !rp->isRemote();                       // two local panels: the left and the right one
    if (two && explorer) { appMessage(&window, T("Synchronize"), T("Connect a remote session first.")); return; }
    if (two) { lp = left; rp = right; }
    if (busy()) return;
    SyncRequest rq; rq.local = lp->path(); rq.remote = rp->path(); rq.options.localBoth = two;
    loadSyncOptions(rq);
    for (FilePanel * p : { lp, rp }) for (const std::string & n : selectedNames(p->selectedItems())) rq.options.selected.push_back(n);      // (of both panels, WinSCP)
    rq.options.direction = explorer ? qBound(0, QSettings().value("explorer/syncDirection", 0).toInt(), 2)      // WinSCP: the last one
                                    : active == rp ? 1 : 0;       // WinSCP: from the panel in use to the other one
    if (!showSynchronizeDialog(&window, rq, !two && engine::remoteCapable(engine::Capability::TimestampChanging), two || engine::remoteCapable(engine::Capability::Checksum))) return;
    if (explorer) { rememberLocal(rq.local); QSettings().setValue("explorer/syncDirection", rq.options.direction); }

    qint64 took = 0;                         // without the time the user takes to answer
    // On a worker thread, with a window that says where it is and can stop it (the engine asks nothing here).
    auto work = [&](const QString & title, const std::function<void(const std::function<bool(const QString &)> & step)> & job) -> bool {
      const opwindow::Outcome o = fileOperation(title, "sync", 0, [&](const opwindow::Step & step) { job([&](const QString & at) { return step(at, 0); }); });
      took += o.ms;
      return !o.cancelled;
    };
    std::string err; std::vector<engine::SyncItem> items;
    const bool compared = work(T("Comparing"), [&](const std::function<bool(const QString &)> & step) {
      items = engine::synchronizeCompare(s8(rq.local), s8(rq.remote), rq.options, [&](const std::string & dir) { return step(u8(dir)); }, &err, &rq.transfer); });
    struct Release { ~Release() { engine::synchronizeRelease(); } } release;
    auto shown = [&] { lp->refresh(); rp->refresh(); };      // (the comparison may have moved the session to another directory)
    if (!compared) { shown(); window.statusBar()->showMessage(T("Synchronize cancelled")); return; }
    if (!err.empty()) { shown(); if (engine::sessionLost()) offerReconnect(u8(err)); else appMessage(&window, T("Synchronize"), u8(err)); return; }
    // (they are not what the user thinks if it is not said)
    QString links;
    if (const std::vector<std::string> l = engine::synchronizeLeftOut(); two && !l.empty())
    {
      QStringList names; for (const std::string & n : l) { names << u8(n); log("Synchronize: left out: " + u8(n)); }
      links = "\n\n" + T("These were left out, because it is not clear which files belong together (links, names that differ only in upper and lower case):") + "\n" + names.mid(0, 5).join("\n") + (names.size() > 5 ? "\n\xE2\x80\xA6" : "");
    }
    if (items.empty() || (!rq.preview && std::none_of(items.begin(), items.end(), [](const engine::SyncItem & i) { return i.checked; })))
    { shown(); appInformation(&window, T("Synchronize"), T("The directories are already synchronized. No differences were found.") + links); return; }
    auto move = [&](const std::vector<int> & from, int to, std::vector<int> & moved) {
      std::string why; bool ok = false;
      work(T("Move"), [&](const std::function<bool(const QString &)> &) { ok = engine::synchronizeMove(from, to, moved, &why); });
      for (int m : moved) log("Synchronize: moved " + u8(items[(size_t)m].name) + " to " + u8(items[(size_t)to].name));
      if (!ok) appMessage(QApplication::activeModalWidget(), T("Synchronize"), u8(why));
      return ok; };
    SyncTools tools;
    if (!two) { tools.commands = pairCommands; tools.run = runPairCommand; tools.customize = customizePairCommands; }      // (WinSCP: none for two local directories)
    tools.calculateSize = [&](const std::vector<int> & which) {
      std::string why; bool ok = false;
      const bool all = work(T("Calculating directory size"), [&](const std::function<bool(const QString &)> & step) { ok = engine::synchronizeCalculateSize(which, [&](const std::string & at) { return step(u8(at)); }, &why); });
      if (all && !ok) appMessage(QApplication::activeModalWidget(), T("Synchronize"), u8(why)); };
    if (rq.preview && !showSynchronizeChecklist(&window, items, move, tools, two)) { shown(); window.statusBar()->showMessage(T("Synchronize cancelled")); return; }
    engine::SyncStatistics st; bool ok = false; err.clear();
    const bool finished = work(T("Synchronizing"), [&](const std::function<bool(const QString &)> & step) {
      engine::setProgressSink([&](const engine::TransferProgress & tp) { return !step(u8(tp.file) + (tp.total > 0 ? QString("   %1%").arg(tp.transferred * 100 / tp.total) : QString())); });
      ok = engine::synchronizeApply(&err, &st);
      engine::setProgressSink(nullptr);
    });
    shown();
    const char * const kDone = TN("Files uploaded: %L1 (%2)\nFiles downloaded: %L3 (%4)\nLocal files deleted: %L5\nRemote files deleted: %L6");
    const char * const kDoneTwo = TN("Files copied to the right: %L1 (%2)\nFiles copied to the left: %L3 (%4)\nDeleted on the left: %L5\nDeleted on the right: %L6");
    auto summary = [&](const QString & text) { return translate::format(text, { st.uploaded, u8(engine::formatSize(st.uploadedBytes)), st.downloaded, u8(engine::formatSize(st.downloadedBytes)), st.deletedLocal, st.deletedRemote }); };
    const QString done = summary(T(two ? kDoneTwo : kDone)) + links;
    log("Synchronize: " + summary(two ? kDoneTwo : kDone).replace('\n', ", "));
    if (!finished) appInformation(&window, T("Synchronize"), T("Synchronization was cancelled.\n\n%1", done));
    else if (!ok) { if (engine::sessionLost()) offerReconnect(u8(err)); else appMessage(&window, T("Synchronize"), T("Not everything was synchronized.\n\n%1\n\n%2", u8(err), done)); }
    else if (gUi.syncSummary) { operationComplete(took); appInformation(&window, T("Synchronize"), T("Synchronization was completed.\n\n%1", done)); }
    else { operationComplete(took); window.statusBar()->showMessage(T("Synchronization was completed.")); }
  };

  //--- Keep Remote Directory up to Date -------------------------------------------
  // Watch the local panel's directory and reflect every change on the remote panel's directory.
  auto doKeepUpToDate = [&] {
    if (noPanel()) return;
    FilePanel * lp = left->isRemote() ? right : left;
    FilePanel * rp = left->isRemote() ? left : right;
    if (!rp->isRemote()) { appMessage(&window, T("Keep remote directory up to date"), T("Connect a remote session first.")); return; }
    if (busy()) return;
    KeepUpToDateContext ctx;
    ctx.localDir = lp->path(); ctx.remoteDir = rp->path();
    for (FilePanel * p : { lp, rp }) for (const std::string & n : selectedNames(p->selectedItems())) ctx.selected.push_back(n);      // (of both panels, WinSCP)
    ctx.acquire = [&]() -> bool { if (gTransferRunning.load()) return false; gTransferRunning = true; return true; };
    ctx.release = [&] { gTransferRunning = false; };
    ctx.log = [&](const QString & l) { log(l); };
    ctx.started = [&](const QString & local) { rememberLocal(local); };
    showKeepUpToDateDialog(&window, ctx);
    lp->refresh(); rp->refresh();
  };

  syncNow = doSync; keepNow = doKeepUpToDate;

  //--- Find Files --------------------------------------------------------------
  auto doFind = [&](const QString & autoMask) {
    if (noPanel()) return;
    FilePanel * panel = active;
    FindContext ctx;
    ctx.remote = panel->isRemote();
    ctx.startDir = panel->path();
    ctx.acquire = [&]() -> bool { if (busy()) return false; gTransferRunning = true; return true; };
    ctx.release = [&] { gTransferRunning = false; };
    ctx.focus = [&, panel](const QString & dir, const QString & name) {
      panel->navigate(dir);
      panel->clearSelection();                 // (what is marked is what a command works on: not something else)
      panel->focusName(name);
      panel->view()->setFocus();
    };
    ctx.canDownload = panel->isRemote();
    ctx.act = [&, panel](FindContext::Action what, const QString & dir, const QString & name) {
      panel->navigate(dir);
      if (panel->path() != dir) return;
      panel->onActivated();
      panel->selectNames(QStringList(name));
      if (!panel->selectedItems().contains(name)) return;       // hidden, or gone meanwhile
      if (what == FindContext::Edit) doEdit(); else if (what == FindContext::Download) doCopy();
      else if (uiScripted() && qEnvironmentVariable("WINSCP_FIND_ACT") == "delete!") { const bool c = gConfirmDelete; gConfirmDelete = false; doDelete(); gConfirmDelete = c; }
      else doDelete();
    };
    showFindDialog(&window, ctx, autoMask);
  };

  //--- Calculate Directory Sizes ---------------------------------------------
  // The selected directories (or every directory of the panel when none is selected); the totals
  // appear in the Size column. Runs in the background; the queue's Cancel button stops it.
  auto doCalcSizes = [&] {
    if (noPanel()) return;
    FilePanel * panel = active;
    QStringList dirs;
    for (const QString & n : panel->selectedItems()) { const engine::DirEntry * e = panel->entryNamed(n); if (e && e->isDir) dirs << n; }
    if (dirs.isEmpty())
      for (const engine::DirEntry & e : panel->entries()) if (e.isDir && !e.isParent) dirs << u8(e.name);
    if (dirs.isEmpty()) { window.statusBar()->showMessage(T("No directories here")); return; }
    if (busy()) return;
    gTransferRunning = true;
    btnCancel->setEnabled(true);
    auto cancel = std::make_shared<std::atomic<bool>>(false);
    *currentCancel = cancel;
    const bool remote = panel->isRemote();
    const QString path = panel->path();
    window.statusBar()->showMessage(dirs.size() == 1 ? T("Calculating the size of %1 directory\xE2\x80\xA6", 1) : T("Calculating the size of %1 directories\xE2\x80\xA6", dirs.size()));
    std::thread([&, panel, dirs, remote, path, cancel] {
      qint64 total = 0; int files = 0, done = 0; std::string lastErr;
      for (const QString & name : dirs)
      {
        if (cancel->load()) break;
        engine::SizeResult r; std::string err;
        auto cancelled = [cancel]() { return cancel->load(); };
        bool ok = remote ? engine::remoteCalculateSize(s8(name), r, cancelled, &err)
                         : engine::localCalculateSize(engine::joinPath(s8(path), s8(name)), r, cancelled, &err);
        if (cancel->load()) break;
        if (!ok && !err.empty()) lastErr = err;
        total += r.bytes; files += r.files; ++done;
        const qint64 bytes = r.bytes; const int n = done, of = (int)dirs.size();
        QMetaObject::invokeMethod(&window, [&, panel, path, name, bytes, n, of] {
          panel->setDirSize(path, name, bytes);
          window.statusBar()->showMessage(T("Calculating sizes\xE2\x80\xA6 %1/%2", n, of));
        }, Qt::QueuedConnection);
      }
      const bool wasCancelled = cancel->load();
      QMetaObject::invokeMethod(&window, [&, total, files, done, wasCancelled, lastErr] { afterEngine(&window, [&, total, files, done, wasCancelled, lastErr] {
        gTransferRunning = false;
        btnCancel->setEnabled(false);
        const char * const text = done == 1 ? (wasCancelled ? TN("%1 directory: %2 in %3 file(s) (cancelled)") : TN("%1 directory: %2 in %3 file(s)"))
                                            : wasCancelled ? TN("%1 directories: %2 in %3 file(s) (cancelled)") : TN("%1 directories: %2 in %3 file(s)");
        window.statusBar()->showMessage(T(text, done, u8(engine::formatSize(total)), translate::number(files)));
        if (!lastErr.empty()) appWarning(&window, T("Calculate Directory Sizes"), T("Some directories could not be read:\n%1", u8(lastErr)));
      }); }, Qt::QueuedConnection);
    }).detach();
  };

  //--- Compare Directories ------------------------------------------------------
  // Marks, in both panels, the files that are missing or (by the chosen criteria) different on
  // the other side - WinSCP's Commands > Compare Directories.
  auto doCompareDirs = [&] {
    CompareCriteria c; c.byTime = gCompareByTime; c.bySize = gCompareBySize;
    CompareResult r = compareDirectories(left->entries(), right->entries(), c);
    QStringList l, rr;
    for (const std::string & n : r.left) l << u8(n);
    for (const std::string & n : r.right) rr << u8(n);
    left->selectNames(l); right->selectNames(rr);
    const QString how = c.byTime && c.bySize ? T("time and size") : c.byTime ? T("time") : c.bySize ? T("size") : T("existence only");
    if (l.isEmpty() && rr.isEmpty())
    {
      window.statusBar()->showMessage(T("Compare directories: no differences (by %1)", how));
      appInformation(&window, T("Compare Directories"), T("No differences found (compared by %1).", how));
    }
    else
      window.statusBar()->showMessage(T("Compare directories (by %1): %2 file(s) marked on the left, %3 on the right", how, l.size(), rr.size()));
  };

  //--- Compare Files (side by side) --------------------------------------------
  // The selected file against the file of the same name in the other panel; or, when the other
  // panel has no such file, against the single file selected there.
  static int compareSeq = 0;
  auto doCompareFiles = [&]() -> QString {
    FilePanel * other = (active == left) ? right : left;
    QStringList sel = active->operandFiles();
    if (sel.size() != 1) { QString m = T("Select one file to compare."); window.statusBar()->showMessage(m); return m; }
    QString mine = sel.first(), theirs;
    const engine::DirEntry * same = other->entryNamed(mine);
    if (same != nullptr && !same->isDir) theirs = mine;
    else if (other->selectedFiles().size() == 1) theirs = other->selectedFiles().first();
    else
    {
      QString m = T("\"%1\" has no counterpart in the other panel. Open the directory that holds the other copy, "
                          "or select the file to compare it with there.", mine);
      appMessage(&window, T("Compare Files"), m);
      return m;
    }
    if ((active->isRemote() || other->isRemote()) && busy()) return QString();
    // the file of the LEFT panel goes on the left
    FilePanel * lpn = left, * rpn = right;
    const QString lname = (active == left) ? mine : theirs, rname = (active == left) ? theirs : mine;
    auto materialize = [&](FilePanel * pn, const QString & name, const char * sideTag, DiffSide & side) -> bool {
      side.title = pn->isRemote() ? T("%1 \xE2\x80\x94 %2 (remote)", name, pn->path()) : T("%1 \xE2\x80\x94 %2 (local)", name, pn->path());
      if (!pn->isRemote()) { side.path = pn->path() + (pn->path().endsWith('/') ? "" : "/") + name; return true; }
      const QString tmp = privateTempDir(QString("compare/%1-%2").arg(++compareSeq).arg(sideTag));
      window.statusBar()->showMessage(T("Downloading %1 to compare…", name));
      QApplication::processEvents();
      // downloadFromRemote looks the file up in the session's current listing = this panel's
      std::string err;
      if (!engine::downloadFromRemote(engine::joinPath(s8(pn->path()), s8(name)), s8(tmp), &err, true))
      { appMessage(&window, T("Compare Files"), T("Could not download %1:\n%2", name, u8(err))); return false; }
      side.path = tmp + "/" + name;
      return true;
    };
    DiffSide ls, rs;
    if (!materialize(lpn, lname, "l", ls) || !materialize(rpn, rname, "r", rs)) return QString();
    QString result = showFileComparison(&window, ls, rs);
    window.statusBar()->showMessage(result);
    for (const DiffSide * sd : { &ls, &rs })       // remove the temporary copies
      if (sd->path.startsWith(privateTempDir() + "/compare/")) QDir(QFileInfo(sd->path).absolutePath()).removeRecursively();
    return result;
  };

  // Right-click context menu on each panel (WinSCP-style).
  //--- custom commands (customcommands.h) ---
  static customcommands::List gCommands = customcommands::load();
  static customcommands::Command lastCommand;    // Enter... / Last
  static std::function<void()> commandsChanged;  // renews the keyboard shortcuts
  // A remote command over SFTP needs a shell session of its own: ask first, as WinSCP does.
  auto ensureShell = [&](const QString & title = T("Custom Command"), bool ask = true) -> bool {
    if (engine::shellAvailable()) return true;
    if (!engine::shellPossible()) { appMessage(&window, title, T("The server does not support this operation.")); return false; }
    if (ask && QSettings().value("prefs/confirmCommandSession", true).toBool())
    {
      const QString proto = sessProtocol.section('-', 0, 0);
      const QString main = T("Do you want to open a separate shell session?");
      const QString text = T("Current %1 session does not support command you request. A separate shell session may be opened to process the command.\n\n"
                                   "Note: The server must provide Unix-like shell and the shell must use same path syntax as current %2 session.", proto, proto);
      if (uiScripted()) fprintf(stderr, "[dialog] %s\n", main.toUtf8().constData());
      else
      {
        QMessageBox box(QMessageBox::Question, T("Confirm"), main, QMessageBox::Ok | QMessageBox::Cancel, &window);
        setPlainInformativeText(box, text);
        auto * never = new QCheckBox(T("&Never ask me again")); box.setCheckBox(never);
        if (box.exec() != QMessageBox::Ok) return false;
        if (never->isChecked()) QSettings().setValue("prefs/confirmCommandSession", false);
      }
    }
    window.statusBar()->showMessage(T("Opening a separate shell session\xE2\x80\xA6"));
    std::string err;
    if (engine::openShellSession(&err)) { window.statusBar()->clearMessage(); return true; }
    window.statusBar()->clearMessage();
    appMessage(&window, title, T("The shell session could not be opened.\n\n%1", u8(err)));
    return false;
  };
  // WinSCP's console and command line (console.h). False: the command was not run.
  auto openConsole = [&](const QString & command) -> bool {
    if (busy() || !right->isRemote() || !engine::remoteConnected()) return false;
    if (!engine::consolePossible()) { appMessage(&window, T("Console"), T("The server does not support this operation.")); return false; }
    if (!engine::consoleReady() && !ensureShell(T("Console"))) return false;
    console::Host host; host.directory = right->path();
    host.ready = [&] { return engine::consoleReady() || ensureShell(T("Console"), false); };
    host.busy = [](bool on) { gTransferRunning = on; };
    const console::Outcome o = console::show(&window, command, host);
    if (closeWhenStopped) { closeStopped(); return true; }
    if (engine::sessionLost()) offerReconnect(QString(), o.directory);
    else if (o.ran && !o.directory.isEmpty() && o.directory != right->path()) right->navigate(o.directory);
    else if (o.ran) right->refresh();
    return true;
  };
  auto syncCommandLine = [&] {
    if (gTransferRunning.load() || !engine::engineFree()) return;
    const bool remote = active->isRemote();
    commandLine->setSide(remote, !active->isOff() && (!remote || engine::consolePossible())); };
  commandLine->onLeave = [&] { active->view()->setFocus(); };
  commandLine->onExecute = [&](const QString & command, bool remote) -> bool {
    if (remote) return openConsole(command);
    // As WinSCP: started, and that is all. (What it prints is for a terminal; a program that is not there is told of.)
    const QString first = command.trimmed().section(' ', 0, 0);
    static const QRegularExpression name("^[\\w./+-]+$");
    if (name.match(first).hasMatch())
    {
      QProcess look; look.setWorkingDirectory(active->path()); look.start("/bin/sh", { "-c", "command -v -- \"$1\"", "sh", first });
      if (look.waitForFinished(3000) && look.exitCode() != 0) { appMessage(&window, T("Command"), T("The command could not be run: %1", first)); return false; }
    }
    engine::LocalCommandLine line; line.command = s8(command);
    if (customcommands::startLocal(line, active->path()))
    {
      window.statusBar()->showMessage(T("Started: %1", first));
      // (it may well have made a file)
      QTimer::singleShot(1000, &window, [panel = active, dir = active->path()] { if (!panel->isRemote() && !panel->isOff() && panel->path() == dir) panel->refresh(); });
      return true;
    }
    appMessage(&window, T("Command"), T("The command could not be run: %1", first));
    return false; };
  auto * actCommandLine = new QAction(T("Comma&nd Line"), &window); actCommandLine->setCheckable(true);
  if (!explorer)
  {
    actCommandLine->setChecked(QSettings().value("view/commander/commandLine", false).toBool()); commandLine->setVisible(actCommandLine->isChecked());
    QObject::connect(actCommandLine, &QAction::toggled, commandLine, [&, commandLine](bool on) { commandLine->setVisible(on); QSettings().setValue("view/commander/commandLine", on); if (on) syncCommandLine(); });
    auto * follow = new QTimer(&window);
    QObject::connect(follow, &QTimer::timeout, &window, [&, commandLine] { if (commandLine->isVisible() && QApplication::activeModalWidget() == nullptr) syncCommandLine(); });
    follow->start(300);
  }
  auto goToCommandLine = [&, commandLine] { actCommandLine->setChecked(true); syncCommandLine(); commandLine->enter(); };
  auto doInsertNames = [&, commandLine] {
    const QStringList names = active->operandItems();
    if (names.isEmpty()) return;
    actCommandLine->setChecked(true); syncCommandLine(); commandLine->insert(names); };
  // TCustomScpExplorerForm::CustomCommandState: -1 = not in this menu, 0 = disabled, 1 = enabled.
  // `files`: the menu of the commands that work on files, else the one of those that do not.
  auto commandState = [&](const customcommands::Command & c, bool files) -> int {
    const engine::CommandTraits t = engine::commandTraits(s8(c.command), c.local);
    if (!t.error.empty()) return files ? 0 : -1;
    if (t.file != files) return -1;
    // (a transfer on the session itself holds the engine: a menu that asked it would open when the transfer has ended)
    if (gTransferRunning.load() && (!c.local || t.session || t.localFile)) return c.local || !t.file || active->isRemote() ? 0 : -1;
    const bool session = !gTransferRunning.load() && right->isRemote() && engine::remoteConnected();
    if (!c.local)
    {
      if (t.file && !active->isRemote()) return -1;
      return (session && engine::shellPossible() && (!t.file || !active->operandItems().isEmpty())) ? 1 : 0;
    }
    if (t.session && !session) return 0;
    if (t.localFile) return (session && !left->operandItems().isEmpty() && !right->operandItems().isEmpty()) ? 1 : 0;
    if (t.file && c.remoteFiles && !active->isRemote()) return -1;
    return (!t.file || !active->operandItems().isEmpty()) ? 1 : 0;
  };
  // (of the session shown: an extension may keep some of its options for each)
  auto sessionSite = [&]() -> QString { return right->isRemote() ? QString("%1@%2:%3").arg(u8(connOpts.user), u8(connOpts.host)).arg(connOpts.port) : QString(); };
  auto extensionOptions = [&, sessionSite](QWidget * parent, customcommands::Command & c) -> bool {
    return c.details == nullptr || extensions::askOptions(parent, c, sessionSite(), [&](const QString & text) { return u8(engine::completeForShow(s8(text), s8(left->path()))); }, c.command); };
  auto runCustomCommand = [&, extensionOptions](customcommands::Command c) {
    const QString title = QString(c.name).remove('&');
    engine::CommandTraits t = engine::commandTraits(s8(c.command), c.local);
    if (!t.error.empty()) { appMessage(&window, T("Custom Command"), u8(t.error)); return; }
    if (qMax(commandState(c, true), commandState(c, false)) <= 0)
    {
      appMessage(&window, T("Custom Command"), T("Custom command '%1' cannot be executed right now.\n\nYou may need to select files for the "
                                                    "command or open a session first.", title));
      return;
    }
    if (!extensionOptions(&window, c)) return;
    if (c.details) { t = engine::commandTraits(s8(c.command), c.local); if (!t.error.empty()) { appMessage(&window, title, u8(t.error)); return; } }
    // a local command is given the paths of remote files, or copies of them
    const bool remoteOperands = t.file && (!c.local || t.localFile || active->isRemote());
    const bool download = c.local && remoteOperands && !c.remoteFiles;
    if ((!c.local || remoteOperands) && busy()) return;
    FilePanel * panel = t.localFile ? right : active;
    const QStringList names = t.file ? panel->operandItems() : QStringList();
    if (t.file) panel->saveSelection();
    const QString localDir = left->path();
    QString error, command;
    auto failed = [&](const QString & e) { if (!e.isEmpty()) appMessage(&window, title.isEmpty() ? T("Custom Command") : title, e); };

    if (!c.local)
    {
      if (!ensureShell()) return;
      if (!customcommands::ask(&window, c, localDir, command, error)) { failed(error); return; }
      std::vector<std::string> list, output; for (const QString & n : names) list.push_back(s8(n));
      engine::CommandScope scope; scope.directories = c.directories; scope.recursive = c.recursive;
      window.statusBar()->showMessage(T("Executing %1…", title));
      std::string err; bool ok = false, stopped = false;
      const opwindow::Outcome o = fileOperation(T("Executing custom command"), "terminal", 0, [&](const opwindow::Step & step) {
        ok = engine::runRemoteCommand(s8(command), list, scope, output, &err, [&] { return !step(title, 0); }, &stopped); }, opwindow::Options{ false, true });
      onceFinished(o, ok && !stopped);
      log(QString("Custom command '%1': %2").arg(title, ok ? QString("done") : u8(err)));
      window.statusBar()->showMessage(ok ? T("%1: done", title) : stopped ? T("The operation was cancelled.") : T("%1: failed", title));
      QStringList lines; for (const std::string & l : output) lines << u8(l);
      refreshAfter(right);
      if (!lines.isEmpty())
      {
        if (c.copyResults) QApplication::clipboard()->setText(lines.join('\n'));
        if (c.showResults) customcommands::showResults(&window, title, lines); else if (c.messageResults) appInformation(&window, title, lines.join('\n'));
      }
      if (!ok && engine::sessionLost()) offerReconnect(u8(err));      // (SCP: its shell was the session)
      else if (!ok && !stopped) failed(u8(err));
      return;
    }

    if (!customcommands::ask(&window, c, localDir, command, error)) { failed(error); return; }
    // (of a local command only an extension can ask for its results to be shown)
    QString output; const bool capture = c.copyResults || c.showResults || c.messageResults;
    auto results = [&] {
      const QString text = output.endsWith('\n') ? output.chopped(1) : output;
      if (c.copyResults) QApplication::clipboard()->setText(text);
      if (c.showResults) customcommands::showResults(&window, title, text.split('\n'));
      else if (c.messageResults && !text.isEmpty()) appInformation(&window, title, text); };
    auto run = [&](const QString & file, const QString & localFile, const QStringList & files) -> bool {
      std::vector<std::string> list; for (const QString & f : files) list.push_back(s8(f));
      std::string err;
      const engine::LocalCommandLine line = engine::completeLocalCommand(s8(command), s8(file), s8(localFile), list, s8(localDir), &err);
      QString out, e = u8(err);
      if (!err.empty() || !customcommands::runLocal(&window, title, line, localDir, &out, e)) { failed(e); return false; }
      output += out;
      return true;
    };
    if (!t.file)
    {
      // nothing to wait for: it may well be an application that stays open
      std::string err;
      const engine::LocalCommandLine line = engine::completeLocalCommand(s8(command), "", "", {}, s8(localDir), &err);
      if (!err.empty()) { failed(u8(err)); return; }
      if (capture) { if (!run(QString(), QString(), QStringList())) return; }
      else if (!customcommands::startLocal(line, localDir)) failed(T("The command could not be run: %1", u8(line.command)));
      if (capture) results();
      return;
    }

    QTemporaryDir temp;                                   // the copies of the remote files (0700, removed at the end)
    auto join = [](const QString & dir, const QString & n) { return dir.endsWith('/') ? dir + n : dir + "/" + n; };
    QStringList top;                                      // what was selected, as the command will see it
    for (const QString & n : names) top << join(download ? temp.path() : panel->path(), n);
    if (download)
    {
      if (!temp.isValid()) { failed(T("The files could not be downloaded: %1", temp.errorString())); return; }
      window.statusBar()->showMessage(T("Downloading\xE2\x80\xA6"));
      for (const QString & n : names)
      {
        std::string err;
        if (!engine::downloadFromRemote(s8(join(panel->path(), n)), s8(temp.path()), &err, true)) { failed(u8(err)); return; }
      }
      window.statusBar()->clearMessage();
    }
    // the files a directory stands for ("Execute recursively"), as TCustomScpExplorerForm collects them
    auto expand = [&](const QStringList & from, bool dirs, bool recursive) {
      QStringList all;
      for (const QString & p : from)
      {
        if (!QFileInfo(p).isDir()) { all << p; continue; }
        if (dirs) all << p;
        if (!recursive) continue;
        QDirIterator it(p, QDir::Files | QDir::Hidden | QDir::System | QDir::NoDotAndDotDot | (dirs ? QDir::Dirs : QDir::Filters()), QDirIterator::Subdirectories);
        while (it.hasNext()) all << it.next();
      }
      return all;
    };
    const QStringList files = (c.remoteFiles && remoteOperands) ? top : expand(top, c.directories, c.recursive && !t.fileList);
    QHash<QString, QPair<qint64, QDateTime>> before;
    if (download) for (const QString & f : expand(top, false, true)) before.insert(f, { QFileInfo(f).size(), QFileInfo(f).lastModified() });
    if (files.isEmpty()) return;                          // only directories, and the command is not for them

    QStringList locals;
    if (t.localFile) for (const QString & n : left->operandItems()) locals << join(left->path(), n);
    bool ok = true;
    if (t.fileList)
    {
      if (t.localFile && locals.size() != 1) { failed(T("To use selected custom command only one file must be selected in local panel.")); return; }
      ok = run(QString(), locals.value(0), files);
    }
    else if (t.localFile)
    {
      if (locals.size() != 1 && files.size() != 1 && locals.size() != files.size())
      {
        failed(T("To use selected custom command only one file must be selected in one panel to execute the command with the file for each selected "
               "file in an opposite panel. Alternatively same number of files can be selected in both panels to execute the command for file pairs."));
        return;
      }
      for (int i = 0; ok && i < qMax(locals.size(), files.size()); ++i)
        ok = run(files.value(files.size() == 1 ? 0 : i), locals.value(locals.size() == 1 ? 0 : i), QStringList());
    }
    else for (const QString & f : files) if (!(ok = run(f, QString(), QStringList()))) break;

    // copies the command has changed go back to the server
    if (download)
    {
      bool changed = false;
      for (auto it = before.constBegin(); it != before.constEnd(); ++it)
      {
        const QFileInfo f(it.key());
        if (!f.exists() || (f.size() == it->first && f.lastModified() == it->second)) continue;
        const QString rel = QDir(temp.path()).relativeFilePath(f.absolutePath());
        std::string err;
        if (!engine::uploadToRemote(s8(it.key()), s8(rel == "." ? panel->path() : join(panel->path(), rel)), &err, true)) failed(u8(err));
        changed = true;
      }
      if (changed) right->refresh();
    }
    else if (!remoteOperands) panel->refresh();
    if (ok) window.statusBar()->showMessage(T("%1: done", title));
    if (ok && capture) results();
  };
  auto shortcutsInUse = [&]() {
    QStringList r;
    for (QAction * a : window.findChildren<QAction *>())
      if (a->property("customCommand").isNull()) for (const QKeySequence & k : a->shortcuts()) if (!k.isEmpty()) r << k.toString(QKeySequence::PortableText);
    return r;
  };
  auto enterCommand = [&] {
    customcommands::Command c = lastCommand;
    if (!customcommands::editDialog(&window, c, customcommands::Mode::AdHoc, gCommands, QStringList())) return;
    c.name = T("Ad Hoc"); c.adHoc = true; c.extension.clear(); c.file.clear(); c.details.reset(); c.messageResults = false; lastCommand = c;      // (the last one may have been an extension)
    runCustomCommand(c);
  };
  static std::function<void()> customizeCommands;       // Preferences on the Commands page; set below
  auto fillCommandMenu = [&](QMenu * m, bool files) {
    m->clear();
    auto list = [&](QMenu * to, bool f) {
      int n = 0; bool extension = false;
      for (const customcommands::Command & c : gCommands)
      {
        const int state = commandState(c, f);
        if (state < 0) continue;
        if (!c.extension.isEmpty() && !extension && n > 0) to->addSeparator();
        extension = !c.extension.isEmpty();
        const QString keys = QKeySequence::fromString(c.shortcut, QKeySequence::PortableText).toString(QKeySequence::NativeText);
        QAction * a = to->addAction(keys.isEmpty() ? c.name : c.name + "\t" + keys, [&, c] { lastCommand = c; runCustomCommand(c); });
        a->setEnabled(state > 0); a->setToolTip(plainTip(c.command)); ++n;
      }
      return n;
    };
    list(m, files);
    m->addAction(T("&Enter\xE2\x80\xA6"), enterCommand);
    QAction * last = m->addAction(lastCommand.command.isEmpty() ? T("&Last") : T("&Last") + ": " + QString(lastCommand.adHoc ? lastCommand.command : lastCommand.name).remove('&'),
                                  [&] { runCustomCommand(customcommands::Command(lastCommand)); });
    last->setEnabled(!lastCommand.command.isEmpty() && qMax(commandState(lastCommand, true), commandState(lastCommand, false)) > 0);
    m->addSeparator();
    QMenu * other = m->addMenu(files ? T("Static &Custom Commands") : T("File &Custom Commands"));
    other->setEnabled(list(other, !files) > 0);
    m->addSeparator();
    m->addAction(appIcon("settings"), T("&Customize\xE2\x80\xA6"), [&] { if (customizeCommands) customizeCommands(); });
  };

  // TCustomScpExplorerForm::BothCustomCommand: once for each pair, with a copy of the remote file (or its path only)
  pairCommands = [] { customcommands::List r; for (const customcommands::Command & c : gCommands) if (const engine::CommandTraits t = engine::commandTraits(s8(c.command), c.local); c.local && t.error.empty() && t.localFile) r.push_back(c); return r; };
  customizePairCommands = [] { if (customizeCommands) customizeCommands(); };
  runPairCommand = [&, extensionOptions](const customcommands::Command & given, const std::vector<int> & items) {
    if (busy()) return;
    customcommands::Command c = given; if (!extensionOptions(QApplication::activeModalWidget(), c)) return;
    const QString title = QString(c.name).remove('&'), localDir = left->path();
    auto failed = [&](const QString & e) { if (!e.isEmpty()) appMessage(QApplication::activeModalWidget(), title, e); };
    const bool list = engine::commandTraits(s8(c.command), c.local).fileList;
    QString output;
    for (int item : items)
    {
      std::string local, remote, err; QString command, error, out;
      if (!engine::synchronizePaths(item, local, remote)) return;
      if (!customcommands::ask(QApplication::activeModalWidget(), c, localDir, command, error)) { failed(error); return; }
      QTemporaryDir temp;                                   // the copy (0700, removed at the end)
      if (!temp.isValid()) { failed(T("The files could not be downloaded: %1", temp.errorString())); return; }
      QString file = u8(remote); QFileInfo before;
      if (!c.remoteFiles)
      {
        if (!engine::synchronizeFetch(item, s8(temp.path()), &err)) { failed(u8(err)); return; }
        const QStringList there = QDir(temp.path()).entryList(QDir::AllEntries | QDir::Hidden | QDir::System | QDir::NoDotAndDotDot);
        if (there.size() != 1) { failed(T("The files could not be downloaded: %1", file)); return; }
        file = temp.path() + "/" + there[0]; before = QFileInfo(file); before.stat();
      }
      const engine::LocalCommandLine line = engine::completeLocalCommand(s8(command), list ? std::string() : s8(file), local, list ? std::vector<std::string>{ s8(file) } : std::vector<std::string>(), s8(localDir), &err);
      if (error = u8(err); !err.empty() || !customcommands::runLocal(QApplication::activeModalWidget(), title, line, localDir, &out, error)) { failed(error); return; }
      output += out;
      // a copy the command has changed goes back to the server
      if (const QFileInfo now(file); !c.remoteFiles && now.exists() && (now.size() != before.size() || now.lastModified() != before.lastModified())
          && !engine::uploadToRemote(s8(file), engine::parentDir(remote), &err, true)) { failed(u8(err)); return; }
    }
    if (output.endsWith('\n')) output.chop(1);
    if (c.copyResults) QApplication::clipboard()->setText(output);
    if (c.showResults) customcommands::showResults(QApplication::activeModalWidget(), title, output.split('\n')); else if (c.messageResults && !output.isEmpty()) appInformation(QApplication::activeModalWidget(), title, output);
  };

  //--- panels: sorting, columns, directories (WinSCP's Local / Remote menus) ---
  auto doOtherPath = [&](FilePanel * panel) {
    FilePanel * other = (panel == left) ? right : left;
    if (!panel->isRemote() && !other->isRemote() && panel->path() != other->path()) panel->navigate(other->path());
  };
  // Explore Directory: the panel's directory in Finder / the file manager
  auto doExplore = [&](FilePanel * panel) {
    if (panel->isRemote()) return;
    if (uiScripted()) { fprintf(stdout, "[explore] %s\n", panel->path().toUtf8().constData()); fflush(stdout); return; }
    if (!QDesktopServices::openUrl(QUrl::fromLocalFile(panel->path()))) appMessage(&window, T("Explore Directory"), T("The directory could not be opened."));
  };
  auto doClearCaches = [&] { if (busy() || !engine::remoteConnected()) return; engine::clearCaches(); window.statusBar()->showMessage(T("Caches cleared")); };
  auto columnText = [](FilePanel::Column c, bool sorting) -> QString {
    switch (c)
    {
      case FilePanel::ColName: return sorting ? T("By &Name") : T("&Name");
      case FilePanel::ColExt: return sorting ? T("By &Extension") : T("&Extension");
      case FilePanel::ColSize: return sorting ? T("By &Size") : T("&Size");
      case FilePanel::ColType: return sorting ? T("By &Type") : T("&Type");
      case FilePanel::ColChanged: return sorting ? T("By Date &modified") : T("&Date modified");
      case FilePanel::ColRights: return sorting ? T("By &Permissions") : T("&Permissions");
      case FilePanel::ColOwner: return sorting ? T("By &Owner") : T("&Owner");
      case FilePanel::ColGroup: return sorting ? T("By &Group") : T("&Group");
      case FilePanel::ColLinkTarget: return T("&Link Target");
    }
    return QString();
  };
  // WinSCP's Ctrl+F3...F9
  static const QHash<int, int> sortKeys { { FilePanel::ColName, Qt::Key_F3 }, { FilePanel::ColExt, Qt::Key_F4 }, { FilePanel::ColChanged, Qt::Key_F5 }, { FilePanel::ColSize, Qt::Key_F6 },
                                          { FilePanel::ColRights, Qt::Key_F7 }, { FilePanel::ColOwner, Qt::Key_F8 }, { FilePanel::ColGroup, Qt::Key_F9 } };
  auto fillSortMenu = [&, columnText](QMenu * m, FilePanel * panel) {
    m->clear();
    QAction * up = m->addAction(T("&Ascending"), [panel] { panel->setSort(panel->sortKey(), !panel->sortAscending()); }); up->setCheckable(true); up->setChecked(panel->sortAscending());
    m->addSeparator();
    for (FilePanel::Column c : panel->availableColumns())
    {
      if (c == FilePanel::ColLinkTarget) continue;
      const QString key = sortKeys.contains(c) ? "\t" + QKeySequence(QKeyCombination(Qt::CTRL, (Qt::Key)sortKeys.value(c))).toString(QKeySequence::NativeText) : QString();
      QAction * a = m->addAction(columnText(c, true) + key, [panel, c] { panel->sortBy(c); }); a->setCheckable(true); a->setChecked(panel->sortKey() == c);
    }
  };
  auto fillColumnsMenu = [&, columnText](QMenu * m, FilePanel * panel) {
    m->clear();
    for (FilePanel::Column c : panel->availableColumns())
    { QAction * a = m->addAction(columnText(c, false), [panel, c] { panel->showColumn(c, !panel->columnShown(c)); }); a->setCheckable(true); a->setChecked(panel->columnShown(c)); }
    m->addSeparator();
    m->addAction(T("Size &Automatically"), [panel] { panel->autoSizeColumns(); });
    m->addAction(T("&Reset Layout"), [panel] { panel->resetColumns(); });
  };
  // The menu of a column's header
  auto fillHeaderMenu = [&, columnText, fillColumnsMenu](QMenu * m, FilePanel * panel, int column) {
    if (column >= 0)
    {
      const FilePanel::Column c = panel->columnAt(column);
      QAction * a = m->addAction(T("Sort &Ascending"), [panel, c] { panel->setSort(c, true); }); a->setCheckable(true); a->setChecked(panel->sortKey() == c && panel->sortAscending());
      a = m->addAction(T("Sort &Descending"), [panel, c] { panel->setSort(c, false); }); a->setCheckable(true); a->setChecked(panel->sortKey() == c && !panel->sortAscending());
      if (c == FilePanel::ColName) { a = m->addAction(T("By &Extension"), [panel] { panel->sortBy(FilePanel::ColExt); }); a->setCheckable(true); a->setChecked(panel->sortKey() == FilePanel::ColExt); }
      m->addAction(T("&Hide Column"), [panel, c] { panel->showColumn(c, false); })->setEnabled(panel->columnCount() > 1);
      m->addSeparator();
      if (c == FilePanel::ColSize) m->addAction(T("&Calculate Directory Sizes"), doCalcSizes);
    }
    fillColumnsMenu(m->addMenu(T("&Columns")), panel);
  };
  for (FilePanel * p : { left, right })
    p->onHeaderMenu = [&, p, fillHeaderMenu](int column, const QPoint & at) { QMenu m; fillHeaderMenu(&m, p, column); m.exec(at); };

  // The keys of the two interfaces differ (WinSCP's CommanderShortcuts and ExplorerShortcuts): what a menu shows beside a command
  auto K = [explorer](const char * commander, const char * inExplorer) { const QString k = explorer ? inExplorer : commander; return k.isEmpty() ? k : keys::inMenu(k); };
#ifdef Q_OS_MACOS
  const char * const kMoveKey = "", * const kHomeKey = "";       // (Cmd+M minimizes, Cmd+H hides)
#else
  const char * const kMoveKey = "Ctrl+M", * const kHomeKey = "Ctrl+H";
#endif
  std::function<void()> ctxOpen, ctxEdit, ctxMove, ctxNewFile;   // set below, once those operations exist
  auto fillFileNames = [&, doCopyNames, doInsertNames](QMenu * m) {
    m->addAction(T("Copy to &Clipboard\tCtrl+Shift+C"), [doCopyNames]{ doCopyNames(false); });
    m->addAction(T("Copy to Clipboard (Include &Paths)\tCtrl+Alt+C"), [doCopyNames]{ doCopyNames(true); });
    m->addAction(T("Generate File &URL\xE2\x80\xA6"), doFileUrl)->setEnabled(active->isRemote() && connOpts.protocol != engine::Protocol::Rclone);
    if (!explorer) m->addAction(T("Insert to Command &Line\tCtrl+Enter"), doInsertNames);
  };
  std::function<void(QMenu *, FilePanel *)> fillPlaceMenu;       // the empty part of a list
  auto installContextMenu = [&](FilePanel * panel) {
    panel->view()->setContextMenuPolicy(Qt::CustomContextMenu);
    QObject::connect(panel->view(), &QWidget::customContextMenuRequested, [&, panel, K, kMoveKey](const QPoint & pos) {
      active = panel; panel->onActivated();
      if (!panel->view()->indexAt(pos).isValid() && fillPlaceMenu) { QMenu m; fillPlaceMenu(&m, panel); m.exec(panel->view()->viewport()->mapToGlobal(pos)); return; }
      FilePanel * other = (panel == left) ? right : left;
      const bool any = !panel->operandItems().isEmpty();
      QMenu menu;
      auto add = [&](const QString & icon, const QString & text, const std::function<void()> & fn, bool enabled = true) {
        QAction * a = menu.addAction(appIcon(icon), text, fn); a->setEnabled(enabled); return a;
      };
      if (oneLink(panel) != nullptr) { add("link", T("Edit &Link\xE2\x80\xA6") + K("Alt+F6", "Ctrl+Alt+L"), doEditLink, !panel->isRemote() || engine::remoteCapable(engine::Capability::SymbolicLink)); menu.addSeparator(); }
      add("open", T("&Open") + K("F3", ""), ctxOpen, panel->operandFiles().size() == 1);
      add("edit", T("&Edit") + K("F4", "Ctrl+E"), ctxEdit, panel->operandFiles().size() == 1);
      QMenu * mWith = menu.addMenu(T("Edit &With")); fillEditWith(mWith); mWith->setEnabled(panel->operandFiles().size() == 1);
      menu.addSeparator();
      add(panel->isRemote() ? "download" : (other->isRemote() ? "upload" : "copy"),
          panel->isRemote() ? T("Download\xE2\x80\xA6") + K("F5", keys::download()) : QString(other->isRemote() ? T("Upload\xE2\x80\xA6\tF5") : T("Copy\xE2\x80\xA6\tF5")), doCopy, any);
      if (panel->isRemote() || other->isRemote()) add("move", panel->isRemote() ? T("Download and Dele&te\xE2\x80\xA6") + K("F6", kMoveKey) : T("Upload and Dele&te\xE2\x80\xA6\tF6"), ctxMove, any);
      add("duplicate", T("Duplicate\xE2\x80\xA6") + K("Shift+F5", ""), [&]{ doCopyOrMoveWithin(false); }, any);
      add("move", T("Move To\xE2\x80\xA6") + K("Shift+F6", "Ctrl+Alt+M"), [&]{ doCopyOrMoveWithin(true); }, any);
      add("delete", T("Delete") + K("F8", "Del"), doDelete, any);
      add("rename", T("Rename\tF2"), doRename, !panel->itemToRename().isEmpty());
      menu.addSeparator();
      QMenu * mNew = menu.addMenu(appIcon("newfile"), T("New"));
      mNew->addAction(appIcon("newfile"), T("File\xE2\x80\xA6") + K("Shift+F4", "Ctrl+Shift+E"), ctxNewFile);
      mNew->addAction(appIcon("newdir"), T("Directory\xE2\x80\xA6") + K("F7", "Ctrl+D"), doMkdir);
      mNew->addAction(appIcon("link"), T("Link\xE2\x80\xA6") + K("Ctrl+Alt+F6", ""), doNewLink);
      menu.addSeparator();
      add("copy", T("&Copy to Clipboard\tCtrl+C"), doCopyFiles, any);
      QMenu * mNames = menu.addMenu(T("&File Names")); mNames->setEnabled(any); fillFileNames(mNames);
      if (!explorer) add("compare", T("Compare Files"), [&]{ doCompareFiles(); }, panel->operandFiles().size() == 1);
      add("find", T("Calculate Directory Sizes"), doCalcSizes);
      fillCommandMenu(menu.addMenu(T("File &Custom Commands")), any);
      menu.addSeparator();
      add("properties", T("Properties") + K("F9", "Alt+Enter"), doProps, any);
      menu.exec(panel->view()->viewport()->mapToGlobal(pos));
    });
  };
  installContextMenu(left);
  installContextMenu(right);
  ctxOpen = doOpen; ctxEdit = doEdit; ctxMove = doMove; ctxNewFile = doNewFile;

  // About dialog: icon on top, GPLv3, repo link, credit to WinSCP.
  // "What is this and who pays for it" - shown once on first launch and from Help > Support FreeSCP.
  // FreeSCP sends no usage data. The only request it makes on its own is the optional check for a
  // newer version (updatecheck.h); everything else is traffic to the servers the user connects to.
  // The Ko-fi page opens in the browser, on click.
  static const char * const kKofiUrl = "https://ko-fi.com/oriolegea";
  auto showWelcome = [&](bool firstRun){
    QDialog d(&window); d.setWindowTitle(firstRun ? T("Welcome to FreeSCP") : T("Support FreeSCP"));
    auto * lay = new QVBoxLayout(&d); lay->setContentsMargins(26, 22, 26, 18); lay->setSpacing(12);
    auto * icon = new QLabel; icon->setAlignment(Qt::AlignHCenter);
    icon->setPixmap(QPixmap(":/winscp.png").scaled(84, 84, Qt::KeepAspectRatio, Qt::SmoothTransformation));
    lay->addWidget(icon);
    auto * body = new QLabel(filled("<div align='center'><h2 style='margin:4px'>%1</h2><p style='margin:2px;color:gray'>%2</p></div>"
      "<table cellspacing='8' style='margin-top:6px'><tr><td><b>%3</b></td><td>%4</td></tr><tr><td><b>%5</b></td><td>%6</td></tr><tr><td><b>%7</b></td><td>%8</td></tr></table>"
      "<p style='margin:10px 2px 0'>%9</p>", T("FreeSCP is 100% free"), T("No paid tier, no ads, no account."), T("Free forever").replace(' ', "&nbsp;"), T("Every feature, for everyone. There is nothing to unlock."), T("Open source").replace(' ', "&nbsp;"), T("GPLv3 — the code is at <a href='https://github.com/oegea/FreeSCP'>github.com/oegea/FreeSCP</a>."), T("No telemetry").replace(' ', "&nbsp;"), T("No tracking, no usage data, no account. FreeSCP only talks to the servers you connect to, plus a check for a newer version "
             "(it sends nothing about you, and Preferences can turn it off)."), T("FreeSCP is built in spare time. If it is useful to you and you would like to help its development, you can buy me a coffee — entirely optional.")));
    body->setTextFormat(Qt::RichText); body->setOpenExternalLinks(true); body->setWordWrap(true);
    body->setMinimumWidth(430); body->setMaximumWidth(470);
    lay->addWidget(body);
    auto * bb = new QDialogButtonBox;
    auto * coffee = bb->addButton(T("\xE2\x98\x95  Buy me a coffee (Ko-fi)"), QDialogButtonBox::ActionRole);
    auto * go = bb->addButton(firstRun ? T("Start using FreeSCP") : T("Close"), QDialogButtonBox::AcceptRole);
    go->setDefault(true);
    lay->addWidget(bb);
    QObject::connect(coffee, &QPushButton::clicked, [&]{ QDesktopServices::openUrl(QUrl(kKofiUrl)); });
    QObject::connect(bb, &QDialogButtonBox::accepted, &d, &QDialog::accept);
    if (!qEnvironmentVariableIsEmpty("WINSCP_WELCOME_SHOT"))   // dev affordance: render the dialog and return
      QTimer::singleShot(150, &d, [&]{ d.grab().save(qEnvironmentVariable("WINSCP_WELCOME_SHOT")); d.accept(); });
    d.exec();
  };

  auto showAbout = [&]{
    QDialog d(&window); d.setWindowTitle(T("About FreeSCP"));
    auto * lay = new QVBoxLayout(&d);
    auto * icon = new QLabel; icon->setAlignment(Qt::AlignHCenter);
    icon->setPixmap(QPixmap(":/winscp.png").scaled(96, 96, Qt::KeepAspectRatio, Qt::SmoothTransformation));
    lay->addWidget(icon);
    auto * body = new QLabel(filled("<div align='center'><h2 style='margin:4px'>FreeSCP</h2><p style='margin:2px;color:gray'>%1</p><p style='margin:2px'>%2</p>"
      "<p style='margin:2px'>SFTP · SCP · FTP · WebDAV · S3</p>"
      "<p style='margin:8px 2px 2px'><a href='https://github.com/oegea/FreeSCP'>github.com/oegea/FreeSCP</a></p>"
      "<p style='margin:2px;color:gray'>%3</p><p style='margin:8px 2px 2px'><b>%4</b><br>%5</p><p style='margin:10px 8px 2px;color:gray'>%6</p></div>", T("Version %1", FREESCP_VERSION), T("A native macOS & Linux port of WinSCP.").toHtmlEscaped(), T("Free software under the GPLv3 — project started by Oriol Egea."), T("100% free · open source · no telemetry."), T("Want to support development? <a href='https://ko-fi.com/oriolegea'>Buy me a coffee on Ko-fi</a>."), T("With gratitude to Martin Přikryl and the WinSCP contributors. WinSCP has been a fantastic tool on Windows for many years; FreeSCP simply "
             "brings it to other platforms, using AI to help with the port. No ownership of their work is claimed.")));
    body->setTextFormat(Qt::RichText); body->setOpenExternalLinks(true); body->setWordWrap(true);
    body->setMaximumWidth(420);
    lay->addWidget(body);
    auto * bb = new QDialogButtonBox(QDialogButtonBox::Ok); lay->addWidget(bb);
    QObject::connect(bb, &QDialogButtonBox::accepted, &d, &QDialog::accept);
    d.exec();
  };

  // The Options > "Show hidden files" toggle (also in Preferences).
  auto * actHidden = new QAction(T("Show &hidden files"), &window); actHidden->setCheckable(true); actHidden->setChecked(gShowHidden);
  actHidden->setShortcut(QKeySequence(keys::hiddenFiles()));
  QObject::connect(actHidden, &QAction::toggled, [&](bool on){ gShowHidden = on; left->refresh(); right->refresh();
    QSettings().setValue("prefs/showHidden", on); });

  static preferences::Page prefsPage = preferences::Page::First;     // Custom Commands > Customize..., the presets' Configure...
  static QWidget * prefsParent = nullptr;
  auto showPreferences = [&]{
    engine::TransferRule here; here.hostName = s8(connHost); here.userName = s8(connUser); here.remoteDir = s8(right->path()); here.localDir = explorer ? std::string() : s8(left->path());
    preferences::Context c;
    c.parent = prefsParent != nullptr ? prefsParent : &window; c.page = prefsPage; c.commands = &gCommands; c.site = sessionSite(); c.shortcutsInUse = shortcutsInUse();
    if (curTab >= 0 && right->isRemote()) c.here = &here;
    const UiOptions was = gUi;
    if (!preferences::show(c)) return;
    actHidden->setChecked(gShowHidden);
    if (commandsChanged) commandsChanged();
    if (c.presetsChanged) autoSelectPreset();
    left->view()->setAlternatingRowColors(gAltColors); right->view()->setAlternatingRowColors(gAltColors);
    if (gUi.sizeFormat != was.sizeFormat || gUi.panelFontName != was.panelFontName || gUi.panelFontSize != was.panelFontSize)
    {
      left->applyOptions(); right->applyOptions();
      for (int r = 0; r < queueModel->rowCount(); ++r) showProgress(queueModel->item(r, 0));
    }
    applyTabs(); updateTabs();
    if (gUi.queueView != was.queueView)
      queueDock->setVisible(gUi.queueView == UiOptions::QueueShow || (gUi.queueView == UiOptions::QueueHideWhenEmpty && queueModel->rowCount() > 0));
    left->refresh(); right->refresh();
  };

  // A log that cannot be written is no reason to stop; the engine has turned it off. Many sessions can find out at the same time.
  engine::setLoggingFailedCallback([&](const std::string & why) {
    QMetaObject::invokeMethod(&window, [&, why] {
      static bool told = false;
      if (told) return;
      told = true;
      log(u8(why));
      afterEngine(&window, [&, why] { appWarning(&window, T("Logging"), T("%1\n\nThe session goes on without it. The log is set up in Preferences > Logging.", u8(why))); told = false; });
    }, Qt::QueuedConnection);
  });
  preferences::applyLogging();

  setLoginTools({ [](QWidget * w) { updates::check(w, true); }, showPreferences, showAbout });
  configureEditors = [&]{ prefsPage = preferences::Page::Editors; showPreferences(); prefsPage = preferences::Page::First; };
  customizeCommands = [&]{ prefsPage = preferences::Page::Commands; showPreferences(); prefsPage = preferences::Page::First; };
  presets::onConfigure([&](QWidget * parent) { prefsPage = preferences::Page::Transfer; prefsParent = parent; showPreferences(); prefsPage = preferences::Page::First; prefsParent = nullptr; });

  // Ctrl+B. With a session WinSCP asks for which list
  auto addBookmark = [&, siteKey]{
    if (noPanel()) return;
    const QString p = active->path();
    QString site = siteKey();
    if (!site.isEmpty())
    {
      QDialog d(&window); d.setWindowTitle(T("Confirm")); d.setMinimumWidth(360); auto * lay = new QVBoxLayout(&d);
      auto * l = new QLabel(T("Add directory '%1' to bookmarks?", p)); l->setTextFormat(Qt::PlainText); l->setWordWrap(true);
      auto * shared = new QCheckBox(T("Add to &shared bookmarks")); shared->setObjectName("shared"); shared->setChecked(locations::sharedFirst());
      auto * bb = new QDialogButtonBox(QDialogButtonBox::Ok | QDialogButtonBox::Cancel);
      QObject::connect(bb, &QDialogButtonBox::accepted, &d, &QDialog::accept); QObject::connect(bb, &QDialogButtonBox::rejected, &d, &QDialog::reject);
      lay->addWidget(l); lay->addWidget(shared); lay->addWidget(bb);
      if (execDialog(d, "addbookmark") != QDialog::Accepted) return;
      locations::setSharedFirst(shared->isChecked());
      if (shared->isChecked()) site.clear();
    }
    QStringList bm = locations::bookmarks(site);
    if (!bm.contains(p)) { bm << p; locations::setBookmarks(site, bm); }
    window.statusBar()->showMessage(T("Bookmarked %1", p));
  };
  auto showXferCaption = [xferList] {
    const QString name = presets::plainName(presets::current());
    xferList->clear(); xferList->addItem(name);
    xferList->setToolTip(T("Select transfer settings preset\n%1:\n%2", name, transferSummary(engine::transferSettings())));
  };
  showXferCaption(); presets::onChanged(showXferCaption);

  // the saved sites with their folders as submenus
  std::function<void(QMenu *, const QString &)> fillSitesMenu = [&](QMenu * m, const QString & folder) {
    for (const QString & f : siteFolders())
      if (siteFolder(f) == folder) { auto * sub = m->addMenu(appIcon("folder"), siteBaseName(f).replace("&", "&&")); fillSitesMenu(sub, f); }
    for (const QString & n : savedSiteNames())
      if (siteFolder(n) == folder)
      {
        m->addAction(sessionIcon(siteColor(n)), siteBaseName(n).replace("&", "&&"),
                     [&, n]{ if (busy()) return; secrets::askAgain(); engine::ConnectOptions o; if (loadSite(n, o)) connectWith(o); });
      }
    if (!folder.isEmpty()) { m->addSeparator(); m->addAction(T("&Open All in This Folder"), [&, folder]{ openSiteFolder(folder); }); }
  };

  // WinSCP's tab menu: on a tab (right click), and in the Tabs menu.
  auto fillTabMenu = [&](QMenu * m, bool menuBar) {
    const bool any = curTab >= 0, dormant = any && engine::sessionDormant(), server = any && !engine::sessionLocal();
    auto add = [&](const QString & icon, const QString & text, const std::function<void()> & f, bool on) {
      auto * a = icon.isEmpty() ? m->addAction(text) : m->addAction(appIcon(icon), text);
      QObject::connect(a, &QAction::triggered, f); a->setEnabled(on);
    };
    add("disconnect", T("&Close Tab") + keys::inMenu(keys::closeTab()), doDisconnect, any);
    add("duplicate", T("Du&plicate Tab"), doDuplicateTab, any);
    add("rename", T("&Rename Tab"), askRenameTab, any);
    m->addSeparator();
    auto * co = m->addMenu(T("C&olor")); co->setEnabled(any);
    fillColorMenu(co, &window, any ? tabInfo.value(curId).color : 0, setTabColor);
    m->addSeparator();
    if (!any || (!dormant && !engine::sessionLost())) add("", T("&Disconnect Session"), doDisconnectSession, server && !dormant && !engine::sessionLost());
    else add("", T("&Reconnect Session\tCtrl+Shift+R"), doReconnectSession, true);
    add("", T("&Save Session as Site\xE2\x80\xA6"), doSaveAsSite, server);
    m->addSeparator();
    add("info", T("Server/Protocol &Information\tCtrl+I"), doSessionInfo, server);
    add("", T("Generate Session &URL/Code\xE2\x80\xA6"), doSessionUrl, server && !dormant && !engine::sessionLost() && connOpts.protocol != engine::Protocol::Rclone);
    if (!menuBar) return;                       // (WinSCP has the rest in its Tabs menu only)
    const bool open = server && !dormant && engine::engineFree() && engine::remoteConnected();
    add("", T("Chan&ge Password\xE2\x80\xA6"), doChangePassword, open && engine::remoteCapable(engine::Capability::ChangePassword));
    add("", T("Install Public Key into Ser&ver\xE2\x80\xA6"), doInstallKey, open && connOpts.protocol == engine::Protocol::Sftp);
  };
  // WinSCP's Options / View > Tabs and Status Bar
  auto * actTabs = new QAction(T("T&abs"), &window), * actStatusBar = new QAction(T("Status &Bar"), &window);
  for (const auto & x : { std::make_pair(actTabs, static_cast<QWidget *>(tabRow)), std::make_pair(actStatusBar, static_cast<QWidget *>(window.statusBar())) })
  {
    const QString key = QString(explorer ? "view/explorer/" : "view/commander/") + (x.first == actTabs ? "tabs" : "statusBar");
    x.first->setCheckable(true); x.first->setChecked(QSettings().value(key, true).toBool()); x.second->setVisible(x.first->isChecked());
    QObject::connect(x.first, &QAction::toggled, x.second, [w = x.second, key](bool on) { w->setVisible(on); QSettings().setValue(key, on); });
  }
  // ...and those of one panel (Options > Left Panel)
  auto fillPanelBars = [&](QMenu * m, FilePanel * pn) {
    const QString side = pn == left ? "left/" : "right/";
    bars.fillMenu(m, { side + "history", side + "navigation", side + "file", side + "selection" }, false);
    m->addSeparator();
    QAction * a = m->addAction(T("&Tree"), [pn] { pn->setTreeVisible(!pn->treeVisible()); }); a->setCheckable(true); a->setChecked(pn->treeVisible());
    m->addSeparator();
    a = m->addAction(T("Status &Bar"), [pn, side] { const bool on = pn->statusRow()->isHidden(); pn->statusRow()->setVisible(on); QSettings().setValue("view/commander/" + side + "statusBar", on); });
    a->setCheckable(true); a->setChecked(!pn->statusRow()->isHidden());
  };
  // WinSCP's SessionsPopup: the menu of a tab
  auto fillTabPopup = [&](QMenu * m) {
    fillTabMenu(m, false);
    m->addSeparator();
    m->addAction(appIcon("newtab"), T("&New Tab\xE2\x80\xA6") + keys::inMenu(keys::newTab(explorer)), doNewTab);
    if (!explorer) fillNewTab(m->addMenu(T("Ne&w Local or Remote Tab")));
    auto * sites = m->addMenu(appIcon("folder"), T("Si&tes")); fillSitesMenu(sites, QString()); sites->setEnabled(!sites->isEmpty());
    m->addSeparator(); m->addAction(actTabs);
  };
  tabBar->setContextMenuPolicy(Qt::CustomContextMenu);
  QObject::connect(tabBar, &QWidget::customContextMenuRequested, &window, [&](const QPoint & at) {
    const int i = tabBar->tabAt(at);
    if (i < 0 || busy()) return;
    if (i != tabBar->currentIndex()) tabBar->setCurrentIndex(i);
    if (tabBar->currentIndex() != i || QApplication::activeModalWidget() != nullptr) return;
    QMenu m; fillTabPopup(&m);
    m.exec(tabBar->mapToGlobal(at));
  });
  QAction * actPrefs = nullptr;
  std::function<void(QMenu *, FilePanel *)> fillBookmarks;       // the bookmarks, to go to
  std::function<void(QMenu *, FilePanel *)> fillOpenDirectory;   // what is below the button "Open Directory/Bookmark" (WinSCP: CreateOpenDirMenu)
  QList<std::pair<QKeySequence, std::function<void()>>> shortcutLater;     // of what the menus define
  // Menu bar in WinSCP's Commander order: Local, Mark, Files, Commands, Tabs, Options, Remote, Help.
  // "Local" acts on the left panel and "Remote" on the right one, as in WinSCP.
  {
    auto * mb = window.menuBar();
    auto on = [&](FilePanel * pn, const std::function<void()> & f) -> std::function<void()> { return [&, pn, f]{ pn->onActivated(); f(); }; };
    auto fillGoTo = [&, on, K, kHomeKey](QMenu * go, FilePanel * pn) {
      go->clear();
      const bool local = !pn->isRemote(), off = pn->isOff();
      FilePanel * other = (pn == left) ? right : left;
      go->addAction(appIcon("opendir"), T("&Open Directory/Bookmark\xE2\x80\xA6\tCtrl+O"), on(pn, doOpenDir))->setEnabled(!off);
      if (!explorer) go->addAction(T("&Explore Directory\tCtrl+Alt+E"), on(pn, [&, pn]{ doExplore(pn); }))->setEnabled(local);
      go->addSeparator();
      go->addAction(appIcon("parent"), T("&Parent Directory\tBackspace"), on(pn, [&]{ active->goUp(); }))->setEnabled(!off && pn->path() != "/");
      go->addAction(appIcon("root"), T("&Root Directory\tCtrl+\\"), on(pn, [&]{ active->navigate("/"); }))->setEnabled(!off && pn->path() != "/");
      go->addAction(appIcon("home"), T("&Home Directory") + K(kHomeKey, kHomeKey), on(pn, [&]{ if (active->onHome) active->onHome(); }))->setEnabled(!off);
      if (!explorer) go->addAction(T("Path fro&m Other Panel\tCtrl+."), on(pn, [&, pn]{ doOtherPath(pn); }))->setEnabled(local && !other->isRemote() && pn->path() != other->path());
      go->addSeparator();
      auto * back = go->addAction(appIcon("back"), T("&Back\tAlt+Left"), on(pn, [&]{ active->goBack(); }));
      auto * forward = go->addAction(appIcon("forward"), T("&Forward\tAlt+Right"), on(pn, [&]{ active->goForward(); }));
      if (explorer) { back->setEnabled(pn->canGoBack()); forward->setEnabled(pn->canGoForward()); }
    };
    auto copyPanelPath = [&](FilePanel * pn) { QApplication::clipboard()->setText(pn->path()); window.statusBar()->showMessage(T("Copied %1", pn->path())); };
    // (WinSCP: Ctrl+[ and Ctrl+], the left and the right panel)
    if (explorer) shortcutLater << std::make_pair(QKeySequence(Qt::CTRL | Qt::SHIFT | Qt::Key_P), std::function<void()>([&, copyPanelPath]{ if (!right->isOff()) copyPanelPath(right); }));
    else shortcutLater << std::make_pair(QKeySequence(Qt::CTRL | Qt::Key_BracketLeft), std::function<void()>([&, copyPanelPath]{ copyPanelPath(left); }))
                  << std::make_pair(QKeySequence(Qt::CTRL | Qt::Key_BracketRight), std::function<void()>([&, copyPanelPath]{ copyPanelPath(right); }));
    fillBookmarks = [&](QMenu * bm, FilePanel * pn) {
      bm->clear();
      const QString site = siteKey();
      if (!site.isEmpty() && !explorer && locations::useProfiles())
      {
        for (const QString & of : { site, QString() })
        {
          QHash<QString, QMenu *> folders;
          for (const locations::Profile & p : locations::profiles(of))
          {
            if (!p.folder.isEmpty() && !folders.contains(p.folder)) folders.insert(p.folder, bm->addMenu(appIcon("folder"), QString(p.folder).replace("&", "&&")));
            QAction * a = (p.folder.isEmpty() ? bm : folders.value(p.folder))->addAction(appIcon("bookmark"), QString(p.name).replace("&", "&&"), [&, p] { locations::Choice c; c.local = p.local; c.remote = p.remote; openPlaces(c); });
            a->setToolTip(plainTip(T("Local: %1\nRemote: %2", p.local, p.remote)));
          }
          if (!of.isEmpty()) bm->addSeparator();
        }
        if (bm->actions().size() < 2) bm->addAction(T("(no location profiles)"))->setEnabled(false);
        return;
      }
      const QStringList own = site.isEmpty() ? QStringList() : locations::bookmarks(site), shared = locations::bookmarks();
      for (const QString & p : own) bm->addAction(appIcon("bookmark"), QString(p).replace("&", "&&"), [&, pn, p]{ pn->onActivated(); pn->navigate(p); });
      if (!own.isEmpty() && !shared.isEmpty()) bm->addSeparator();
      for (const QString & p : shared) bm->addAction(appIcon("bookmark"), QString(p).replace("&", "&&"), [&, pn, p]{ pn->onActivated(); pn->navigate(p); });
      if (own.isEmpty() && shared.isEmpty()) { bm->addAction(T("(no bookmarks)"))->setEnabled(false); return; }
      bm->addSeparator();
      bm->addAction(T("&Remove current directory"), [&, pn, site]{
        for (const QString & of : { site, QString() }) { QStringList b = locations::bookmarks(of); if (b.removeAll(pn->path()) > 0) locations::setBookmarks(of, b); } })
        ->setEnabled(own.contains(pn->path()) || shared.contains(pn->path()));
    };
    fillOpenDirectory = [&, on](QMenu * m, FilePanel * pn) {
      fillBookmarks(m, pn);
      if (m->actions().size() == 1 && !m->actions().first()->isEnabled()) m->clear();         // "(no bookmarks)"
      QAction * before = m->isEmpty() ? nullptr : m->actions().first();
      auto * open = new QAction(appIcon("opendir"), T("&Open Directory/Bookmark\xE2\x80\xA6\tCtrl+O"), m); QObject::connect(open, &QAction::triggered, on(pn, doOpenDir));
      m->insertAction(before, open); m->setDefaultAction(open); if (before != nullptr) m->insertSeparator(before);
      m->addSeparator();
      m->addAction(appIcon("bookmark"), T("&Add Path to Bookmarks\tCtrl+B"), on(pn, addBookmark));
    };
    auto sideMenu = [&, on, fillGoTo, copyPanelPath, fillSortMenu, fillColumnsMenu, fillBookmarks](const QString & title, FilePanel * pn) {
      auto * m = mb->addMenu(title);
      auto * go = m->addMenu(T("&Go To"));
      fillGoTo(go, pn); QObject::connect(go, &QMenu::aboutToShow, [go, pn, fillGoTo]{ fillGoTo(go, pn); });
      m->addAction(appIcon("refresh"), T("&Refresh\tCtrl+R"), on(pn, [&]{ active->refresh(); }));
      m->addAction(appIcon("bookmark"), T("&Add Path to Bookmarks\tCtrl+B"), on(pn, addBookmark));
      m->addAction(T("Copy &Path to Clipboard\tCtrl+%1", pn == left ? "[" : "]"), [&, pn, copyPanelPath]{ copyPanelPath(pn); });
      auto * bm = m->addMenu(T("Boo&kmarks"));
      QObject::connect(bm, &QMenu::aboutToShow, [bm, pn, fillBookmarks]{ fillBookmarks(bm, pn); });
      m->addSeparator();
      auto * sort = m->addMenu(T("&Sort"));
      // (WinSCP's Commander has these two)
      auto * style = new QMenu(T("&View"), m); m->insertMenu(sort->menuAction(), style);
      auto fillStyle = [style, pn, left] {
        style->clear();
        for (const FileList::Look l : { FileList::Details, FileList::Thumbnails })
        { QAction * a = style->addAction(l == FileList::Details ? T("&Details") : T("&Thumbnails"), [pn, left, l] { pn->setLook(l); QSettings().setValue(pn == left ? "view/commander/lookLeft" : "view/commander/lookRight", (int)l); }); a->setCheckable(true); a->setChecked(pn->look() == l); } };
      fillStyle(); QObject::connect(style, &QMenu::aboutToShow, fillStyle);
      fillSortMenu(sort, pn); QObject::connect(sort, &QMenu::aboutToShow, [sort, pn, fillSortMenu]{ fillSortMenu(sort, pn); });
      auto * cols = m->addMenu(T("&Columns"));
      fillColumnsMenu(cols, pn); QObject::connect(cols, &QMenu::aboutToShow, [cols, pn, fillColumnsMenu]{ fillColumnsMenu(cols, pn); });
      auto * filter = m->addAction(appIcon("filter"), T("&Filter\xE2\x80\xA6\tCtrl+Alt+F"), on(pn, doFilter)); filter->setCheckable(true);
      auto * tree = m->addAction(appIcon("tree"), T("&Tree"));
      tree->setCheckable(true);
      QObject::connect(tree, &QAction::triggered, [pn](bool v){ pn->setTreeVisible(v); });
      QObject::connect(m, &QMenu::aboutToShow, [tree, filter, pn]{ tree->setChecked(pn->treeVisible()); filter->setChecked(!pn->filter().isEmpty()); });
    };
    // the menu of the empty part of a list
    fillPlaceMenu = [&, on, fillGoTo, copyPanelPath, K](QMenu * m, FilePanel * pn) {
      fillGoTo(m->addMenu(T("&Go To")), pn);
      m->addAction(appIcon("refresh"), T("&Refresh") + K("Ctrl+R", "F5"), on(pn, [&]{ active->refresh(); }));
      m->addAction(appIcon("bookmark"), T("&Add Path to Bookmarks\tCtrl+B"), on(pn, addBookmark));
      m->addAction(appIcon("filter"), T("&Filter\xE2\x80\xA6\tCtrl+Alt+F"), on(pn, doFilter));
      m->addAction(T("Copy &Path to Clipboard") + K(pn == left ? "Ctrl+[" : "Ctrl+]", "Ctrl+Shift+P"), [&, pn, copyPanelPath]{ copyPanelPath(pn); });
      m->addSeparator();
      QMenu * n = m->addMenu(appIcon("newfile"), T("&New"));
      n->addAction(appIcon("newfile"), T("&File\xE2\x80\xA6") + K("Shift+F4", "Ctrl+Shift+E"), on(pn, doNewFile));
      n->addAction(appIcon("newdir"), T("&Directory\xE2\x80\xA6") + K("F7", "Ctrl+D"), on(pn, doMkdir));
      n->addAction(appIcon("link"), T("&Link\xE2\x80\xA6") + K("Ctrl+Alt+F6", ""), on(pn, doNewLink));
      m->addAction(T("&Paste from Clipboard\tCtrl+V"), on(pn, doPaste))->setEnabled(fileclipboard::remote() != nullptr || !fileclipboard::local().isEmpty() || !fileclipboard::text().isEmpty());
      m->addSeparator();
      fillCommandMenu(m->addMenu(T("Static &Custom Commands")), false);
    };

    auto markMenu = [&] {
      auto * mMark = mb->addMenu(T("&Mark"));
      mMark->addAction(explorer ? T("&Select/Unselect") : T("&Select/Unselect\tIns"), [&]{ active->toggleSelectAndAdvance(); });
      mMark->addAction(appIcon("select"), T("Sele&ct Files\xE2\x80\xA6\tCtrl++"), [&]{ doSelectMask(true); });
      mMark->addAction(appIcon("unselect"), T("&Unselect Files\xE2\x80\xA6\tCtrl+-"), [&]{ doSelectMask(false); });
      mMark->addAction(appIcon("selectall"), T("Select &All\tCtrl+A"), [&]{ active->selectAll(); });
      mMark->addSeparator();
      mMark->addAction(T("&Invert Selection\tCtrl+*"), [&]{ active->invertSelection(); });
      mMark->addAction(T("C&lear Selection\tCtrl+Shift+L"), [&]{ active->clearSelection(); });
      auto * mRestore = mMark->addAction(T("&Restore Selection\tCtrl+Shift+S"), [&]{ active->restoreSelection(); active->view()->setFocus(); });
      mMark->addSeparator();
      auto * mSameOn = mMark->addAction(T("Select Files with Same &Extension\tAlt++"), [&]{ active->selectSameExtension(true); });
      auto * mSameOff = mMark->addAction(T("Unselect Files with Same E&xtension\tAlt+-"), [&]{ active->selectSameExtension(false); });
      QObject::connect(mMark, &QMenu::aboutToShow, [&, mRestore, mSameOn, mSameOff] {
        mRestore->setEnabled(active->selectionSaved()); mSameOn->setEnabled(active->focusedIsFile()); mSameOff->setEnabled(active->focusedIsFile()); });
    };
    // What a command of the Commander's menus needs: it is gray without it, as in WinSCP
    auto needs = [](QMenu * m, const QList<std::pair<QAction *, std::function<bool()>>> & what) {
      auto sync = [what] { for (const auto & x : what) x.first->setEnabled(x.second()); };
      sync(); QObject::connect(m, &QMenu::aboutToShow, sync);
    };
    const std::function<bool()> withSession = [&] { return right->isRemote() && curTab >= 0 && !engine::sessionDormant() && !engine::sessionLost(); },
      withFiles = [&] { return !active->operandItems().isEmpty(); }, withFile = [&] { return active->operandFiles().size() == 1; };
    auto filesMenu = [&, needs, withFiles, withFile] {
      auto * mFiles = mb->addMenu(T("&Files"));
      auto * mNew = mFiles->addMenu(appIcon("newfile"), T("&New"));
      mNew->addAction(appIcon("newfile"), T("&File\xE2\x80\xA6\tShift+F4"), doNewFile);
      mNew->addAction(appIcon("newdir"), T("&Directory\xE2\x80\xA6\tF7"), doMkdir);
      mNew->addAction(appIcon("link"), T("&Link\xE2\x80\xA6\tCtrl+Alt+F6"), doNewLink);
      mFiles->addSeparator();
      auto * mOpen = mFiles->addAction(appIcon("open"), T("&Open\tF3"), doOpen);
      auto * mEdit = mFiles->addAction(appIcon("edit"), T("&Edit\tF4"), doEdit);
      auto * mWith = mFiles->addMenu(T("Edit &With")); fillEditWith(mWith); QObject::connect(mWith, &QMenu::aboutToShow, [mWith, fillEditWith]{ fillEditWith(mWith); });
      auto * mEditLink = mFiles->addAction(appIcon("link"), T("Edit &Link\xE2\x80\xA6\tAlt+F6"), doEditLink);
      mFiles->addSeparator();
      auto * mCopy = mFiles->addAction(appIcon("copy"), T("&Copy\xE2\x80\xA6\tF5"), doCopy);
      auto * mMove = mFiles->addAction(appIcon("move"), T("&Move\xE2\x80\xA6\tF6"), doMove);
      auto * mDuplicate = mFiles->addAction(appIcon("duplicate"), T("Du&plicate\xE2\x80\xA6\tShift+F5"), [&]{ doCopyOrMoveWithin(false); });
      auto * mMoveTo = mFiles->addAction(appIcon("move"), T("Mo&ve To\xE2\x80\xA6\tShift+F6"), [&]{ doCopyOrMoveWithin(true); });
      auto * mDelete = mFiles->addAction(appIcon("delete"), T("&Delete\tF8"), doDelete);
      auto * mRename = mFiles->addAction(appIcon("rename"), T("&Rename\tF2"), doRename);
      mFiles->addSeparator();
      auto * mToClip = mFiles->addAction(T("&Copy to Clipboard\tCtrl+C"), doCopyFiles);
      auto * mPaste = mFiles->addAction(T("&Paste from Clipboard\tCtrl+V"), doPaste);
      mFiles->addSeparator();
      auto * mCustom = mFiles->addMenu(T("File &Custom Commands"));
      QObject::connect(mCustom, &QMenu::aboutToShow, [&, mCustom]{ fillCommandMenu(mCustom, true); });
      auto * mNames = mFiles->addMenu(T("&File Names")); fillFileNames(mNames); QObject::connect(mNames, &QMenu::aboutToShow, [mNames, fillFileNames]{ mNames->clear(); fillFileNames(mNames); });
      auto * mCompare = mFiles->addAction(appIcon("compare"), T("Compare F&iles\tCtrl+Shift+F"), [&]{ doCompareFiles(); });
      mFiles->addSeparator();
      auto * mProps = mFiles->addAction(appIcon("properties"), T("&Properties\tF9"), doProps);
      needs(mFiles, { { mOpen, withFile }, { mEdit, withFile }, { mCopy, withFiles }, { mMove, withFiles }, { mDuplicate, withFiles }, { mDelete, withFiles }, { mProps, withFiles }, { mCompare, withFile },
                      { mRename, [&] { return !active->itemToRename().isEmpty(); } },
                      { mMoveTo, [&, withFiles] { return withFiles() && (!active->isRemote() || !engine::engineFree() || engine::remoteCapable(engine::Capability::RemoteMove)); } } });
      mFiles->addAction(T("&Calculate Directory Sizes\tShift+Alt+Enter"), doCalcSizes);
      // what F5 and F6 are depends on the panels
      QObject::connect(mFiles, &QMenu::aboutToShow, [&, oneLink, mWith, mEditLink, mCopy, mMove, mNames, mToClip, mPaste] {
        FilePanel * other = (active == left) ? right : left;
        const bool any = !active->operandItems().isEmpty();
        mCopy->setText(active->isRemote() ? T("Down&load\xE2\x80\xA6\tF5") : other->isRemote() ? T("Up&load\xE2\x80\xA6\tF5") : T("&Copy\xE2\x80\xA6\tF5"));
        mCopy->setIcon(appIcon(active->isRemote() ? "download" : other->isRemote() ? "upload" : "copy"));
        mMove->setText(active->isRemote() ? T("Download and Dele&te\xE2\x80\xA6\tF6") : other->isRemote() ? T("Upload and Dele&te\xE2\x80\xA6\tF6") : T("&Move\xE2\x80\xA6\tF6"));
        mWith->setEnabled(active->operandFiles().size() == 1);
        mEditLink->setEnabled(oneLink(active) != nullptr && (!active->isRemote() || (engine::engineFree() && engine::remoteCapable(engine::Capability::SymbolicLink))));
        mNames->setEnabled(any); mToClip->setEnabled(any);
        mPaste->setEnabled(fileclipboard::remote() != nullptr || !fileclipboard::local().isEmpty() || !fileclipboard::text().isEmpty());
      });
    };
    auto commandsMenu = [&, needs, withSession, fillQueueCommands] {
      auto * mCommands = mb->addMenu(T("&Commands"));
      mCommands->addAction(appIcon("compare"), T("&Compare Directories\tShift+F2"), doCompareDirs);
      auto * mSync = mCommands->addAction(appIcon("sync"), T("&Synchronize\xE2\x80\xA6\tCtrl+S"), doSync);
      auto * mKeep = mCommands->addAction(appIcon("upload"), T("&Keep Remote Directory up to Date\xE2\x80\xA6\tCtrl+U"), doKeepUpToDate);
      actSync->setText(T("Synchronize &Browsing\tCtrl+Alt+B")); actSync->setIconText(T("Sync browsing"));
      mCommands->addAction(actSync);
      mCommands->addAction(appIcon("find"), T("&Find Files\xE2\x80\xA6\tAlt+F7"), [&]{ doFind(QString()); });
      // WinSCP's "Queue list commands"
      auto * mList = mCommands->addMenu(appIcon("queue"), T("&Queue"));
      auto fillList = [&, mList, fillQueueCommands] {
        mList->clear(); fillQueueCommands(*mList); mList->addSeparator();
        mList->addAction(T("&Go To") + keys::inMenu(keys::queue()), [&]{ queueDock->show(); queueView->setFocus(); });
      };
      fillList(); QObject::connect(mList, &QMenu::aboutToShow, fillList);
      mCommands->addSeparator();
      auto * mConsole = mCommands->addAction(appIcon("terminal"), T("Open C&onsole"), [&] { openConsole(QString()); }); mConsole->setObjectName("console");
      auto * mTerminal = mCommands->addAction(appIcon("terminal"), T("Open &Terminal\tCtrl+Shift+T"), doOpenTerminal);
      needs(mCommands, { { mSync, [&, withSession] { return !right->isRemote() || withSession(); } }, { mKeep, withSession }, { mConsole, [withSession] { return withSession() && engine::engineFree() && engine::consolePossible(); } }, { mTerminal, [withSession] { return withSession() && connSsh; } } });
      auto * mStatic = mCommands->addMenu(T("Static &Custom Commands"));
      QObject::connect(mStatic, &QMenu::aboutToShow, [&, mStatic]{ fillCommandMenu(mStatic, false); });
      mCommands->addSeparator();
      auto * mCaches = mCommands->addAction(T("Clea&r Caches"), doClearCaches);
      QObject::connect(mCommands, &QMenu::aboutToShow, [mCaches]{ mCaches->setEnabled(engine::engineFree() && !engine::cachesEmpty()); });
      mCommands->addSeparator();
      mCommands->addAction(appIcon("quit"), T("Qu&it\tF10"), doQuit);
    };
    auto tabsMenu = [&] {
      auto * mTabs = mb->addMenu(T("&Tabs"));
      // in WinSCP's order
      auto fillTabs = [&, mTabs] {
        mTabs->clear();
        mTabs->addAction(appIcon("newtab"), T("&New Tab\xE2\x80\xA6") + keys::inMenu(keys::newTab(explorer)), doNewTab);
        if (!explorer) fillNewTab(mTabs->addMenu(T("Ne&w Local or Remote Tab")));
        mTabs->addSeparator();
        fillTabMenu(mTabs, true);
        mTabs->addSeparator();
        auto * opened = mTabs->addMenu(T("&Opened Tabs")); opened->setEnabled(tabBar->count() > 0);
        for (int i = 0; i < tabBar->count(); ++i)
        {
          auto * t = opened->addAction(tabBar->tabIcon(i), tabBar->tabText(i), [&, i]{ tabBar->setCurrentIndex(i); });
          t->setCheckable(true); t->setChecked(i == tabBar->currentIndex());
        }
        auto * work = mTabs->addMenu(appIcon("workspace"), T("&Workspaces"));
        const QStringList names = workspaceNames(); work->setEnabled(!names.isEmpty());
        for (const QString & n : names) work->addAction(appIcon("workspace"), QString(n).replace("&", "&&"), [&, n]{ openWorkspace(n); });
        mTabs->addAction(T("Save Wor&kspace\xE2\x80\xA6"), doSaveWorkspace)->setEnabled(tabBar->count() > 0);
        mTabs->addSeparator();
        auto * sites = mTabs->addMenu(appIcon("folder"), T("Si&tes"));
        fillSitesMenu(sites, QString());
        if (sites->isEmpty()) sites->addAction(T("(no saved sites)"))->setEnabled(false);
        sites->addSeparator();
        sites->addAction(T("Site &Manager\xE2\x80\xA6"), doConnect);
      };
      fillTabs();
      QObject::connect(mTabs, &QMenu::aboutToShow, fillTabs);
    };
    auto queueMenu = [&, fillQueueOptions](QMenu * in) {
      auto * mQueue = in->addMenu(appIcon("queue"), T("&Queue"));
      auto fillQueue = [&, mQueue, fillQueueOptions] {
        fillQueueOptions(mQueue, true); mQueue->addSeparator();
        if (explorer) queuespeed::fillMenu(*mQueue, queueSelection());       // (Commander has it in the menu of the item only, as WinSCP)
        mQueue->addAction(T("&Go To") + keys::inMenu(keys::queue()), [&]{ queueDock->setVisible(!queueDock->isVisible()); if (queueDock->isVisible()) queueView->setFocus(); });
      };
      fillQueue(); QObject::connect(mQueue, &QMenu::aboutToShow, fillQueue);
    };
    auto logMenu = [&](QMenu * in) {
      in->addAction(appIcon("log"), T("Session L&og") + K("Ctrl+L", ""), [&]{ logDock->setVisible(!logDock->isVisible()); });
      in->addAction(T("Open &Diagnostics Log File"), [&]{
        const QString p = u8(engine::logPath());
        window.statusBar()->showMessage(T("Diagnostics log: %1", p));
#ifdef Q_OS_MACOS
        QProcess::startDetached("open", { "-R", p });   // reveal in Finder
#else
        QDesktopServices::openUrl(QUrl::fromLocalFile(QFileInfo(p).absolutePath()));
#endif
      });
    };
    auto optionsMenu = [&] {
      auto * mOptions = mb->addMenu(T("&Options"));
      // (WinSCP's Toolbars, Left Panel, Right Panel)
      auto * mBars = mOptions->addMenu(T("&Toolbars"));
      auto fillBars = [&, mBars] { mBars->clear(); bars.fillMenu(mBars, { "commands", "session", "preferences", "sort", "updates", "transfer", "custom", "", "hotkeys" }); };
      fillBars(); QObject::connect(mBars, &QMenu::aboutToShow, fillBars);
      for (FilePanel * pn : { left, right })
      {
        auto * m = mOptions->addMenu(pn == left ? T("&Left Panel") : T("&Right Panel"));
        auto fill = [&, m, pn] { m->clear(); fillPanelBars(m, pn); };
        fill(); QObject::connect(m, &QMenu::aboutToShow, fill);
      }
      mOptions->addSeparator();
      mOptions->addAction(actTabs); mOptions->addAction(actCommandLine); mOptions->addAction(actStatusBar);
      actCommandLine->setText(T("Comma&nd Line\tCtrl+Shift+M"));
      mOptions->addAction(actHidden);
      actTree->setText(T("Directory Tre&e in Both Panels\tCtrl+Alt+T"));
      mOptions->addAction(actTree);
      mOptions->addSeparator();
      queueMenu(mOptions);
      logMenu(mOptions);
      mOptions->addSeparator();
      auto * mXfer = mOptions->addMenu(appIcon("transfer"), T("Transfer &Settings"));
      QObject::connect(mXfer, &QMenu::aboutToShow, mXfer, [mXfer] { presets::fillToolbarMenu(mXfer); });
      actPrefs = mOptions->addAction(appIcon("settings"), T("&Preferences\xE2\x80\xA6") + keys::inMenu(keys::preferences()), showPreferences);
    };
    auto helpMenu = [&] {
      auto * mHelp = mb->addMenu(T("&Help"));
      mHelp->addAction(T("&Support FreeSCP (free, open source, no telemetry)\xE2\x80\xA6"), [&]{ showWelcome(false); });
      mHelp->addAction(T("Check for &Updates\xE2\x80\xA6"), [&]{ updates::check(&window, true); });
      mHelp->addAction(T("&About FreeSCP"), showAbout);
    };

    //--- the menus of the Explorer, in the order of ScpExplorer.dfm ---
    auto explorerMenus = [&, on, fillGoTo, copyPanelPath, fillSortMenu, fillColumnsMenu, fillFileNames, fillEditWith, fillQueueCommands, oneLink, pastesUrl, K, kMoveKey] {
      auto each = [](QMenu * m, const std::function<bool(QAction *)> & can) { for (QAction * a : m->actions()) if (!a->isSeparator()) a->setEnabled(can(a)); };
      auto * f = mb->addMenu(T("&Files"));
      auto * mNew = f->addMenu(appIcon("newfile"), T("&New"));
      mNew->addAction(appIcon("newfile"), T("&File\xE2\x80\xA6") + K("", "Ctrl+Shift+E"), doNewFile);
      mNew->addAction(appIcon("newdir"), T("&Directory\xE2\x80\xA6") + K("", "Ctrl+D"), doMkdir);
      mNew->addAction(appIcon("link"), T("&Link\xE2\x80\xA6"), doNewLink);
      f->addSeparator();
      auto * open = f->addAction(appIcon("open"), T("&Open"), doOpen);
      auto * edit = f->addAction(appIcon("edit"), T("&Edit\tCtrl+E"), doEdit);
      auto * with = f->addMenu(T("Edit &With")); fillEditWith(with); QObject::connect(with, &QMenu::aboutToShow, [with, fillEditWith]{ fillEditWith(with); });
      auto * link = f->addAction(appIcon("link"), T("Edit L&ink\xE2\x80\xA6\tCtrl+Alt+L"), doEditLink);
      f->addSeparator();
      auto * del = f->addAction(appIcon("delete"), T("&Delete\tDel"), doDelete);
      auto * ren = f->addAction(appIcon("rename"), T("&Rename\tF2"), doRename);
      auto * props = f->addAction(appIcon("properties"), T("&Properties\tAlt+Enter"), doProps);
      f->addAction(T("C&alculate Directory Sizes\tShift+Alt+Enter"), doCalcSizes);
      f->addSeparator();
      auto * down = f->addAction(appIcon("download"), T("Down&load\xE2\x80\xA6\tCtrl+T"), doCopy);
      auto * move = f->addAction(appIcon("move"), T("Download and Dele&te\xE2\x80\xA6") + K("", kMoveKey), doMove);
      auto * dup = f->addAction(appIcon("duplicate"), T("D&uplicate\xE2\x80\xA6"), [&]{ doCopyOrMoveWithin(false); });
      auto * to = f->addAction(appIcon("move"), T("Mo&ve To\xE2\x80\xA6\tCtrl+Alt+M"), [&]{ doCopyOrMoveWithin(true); });
      f->addSeparator();
      auto * clip = f->addAction(T("&Copy to Clipboard\tCtrl+C"), doCopyFiles);
      auto * paste = f->addAction(T("Pa&ste from Clipboard\tCtrl+V"), doPaste);
      f->addSeparator();
      auto * custom = f->addMenu(T("File Custom Co&mmands"));
      QObject::connect(custom, &QMenu::aboutToShow, [&, custom]{ fillCommandMenu(custom, true); });
      auto * names = f->addMenu(T("&File Names")); fillFileNames(names); QObject::connect(names, &QMenu::aboutToShow, [names, fillFileNames]{ names->clear(); fillFileNames(names); });
      f->addSeparator();
      auto * close = f->addAction(appIcon("disconnect"), T("Close Ta&b") + keys::inMenu(keys::closeTab()), doDisconnect);
      auto * quit = f->addAction(appIcon("quit"), T("&Quit"), doQuit);
      auto showFiles = [&, each, oneLink, pastesUrl, f, open, edit, with, link, del, ren, props, down, move, dup, to, clip, paste, custom, names, close, quit] {
        const bool panel = !right->isOff(), any = panel && !right->operandItems().isEmpty(), one = right->operandItems().size() == 1, file = panel && right->operandFiles().size() == 1;
        each(f, [&](QAction * a) {
          if (a == quit) return true;
          if (a == close) return tabBar->count() > 0;
          if (a == open || a == edit || a == with->menuAction()) return file;
          if (a == link) return panel && oneLink(right) != nullptr && engine::engineFree() && engine::remoteCapable(engine::Capability::SymbolicLink);
          if (a == ren) return panel && one;
          if (a == del || a == props || a == down || a == move || a == dup || a == to || a == clip || a == custom->menuAction() || a == names->menuAction()) return any;
          if (a == paste) return pastesUrl() ? true : panel && (fileclipboard::remote() != nullptr || !fileclipboard::local().isEmpty() || !fileclipboard::text().isEmpty());
          return panel; });
      };
      showFiles(); QObject::connect(f, &QMenu::aboutToShow, showFiles);

      auto * c = mb->addMenu(T("&Commands"));
      c->addAction(appIcon("upload"), T("&Keep Remote Directory up to Date\xE2\x80\xA6\tCtrl+U"), doKeepUpToDate);
      c->addAction(appIcon("sync"), T("&Synchronize\xE2\x80\xA6\tCtrl+S"), doSync);
      c->addAction(appIcon("find"), T("&Find Files\xE2\x80\xA6\tF3"), [&]{ doFind(QString()); });
      auto * queue = c->addMenu(appIcon("queue"), T("Q&ueue"));
      auto showQueueMenu = [queue, fillQueueCommands]{ queue->clear(); fillQueueCommands(*queue); };
      showQueueMenu(); QObject::connect(queue, &QMenu::aboutToShow, showQueueMenu);
      auto * fixed = c->addMenu(T("Static &Custom Commands"));
      QObject::connect(fixed, &QMenu::aboutToShow, [&, fixed]{ fillCommandMenu(fixed, false); });
      c->addSeparator();
      c->addAction(appIcon("bookmark"), T("&Add Path to Bookmarks\tCtrl+B"), addBookmark);
      c->addAction(T("Copy &Path to Clipboard\tCtrl+Shift+P"), [&, copyPanelPath]{ copyPanelPath(right); });
      c->addSeparator();
      auto * console = c->addAction(appIcon("terminal"), T("Open C&onsole"), [&] { openConsole(QString()); });
      auto * term = c->addAction(appIcon("terminal"), T("Open &Terminal\tCtrl+Shift+T"), doOpenTerminal);
      c->addSeparator();
      auto * caches = c->addAction(T("Clea&r Caches"), doClearCaches);
      auto showCommands = [&, each, c, queue, fixed, term, caches, console] {
        each(c, [&](QAction * a) { return a == queue->menuAction() || a == fixed->menuAction() || (a == caches ? engine::engineFree() && !engine::cachesEmpty() : a == term ? connSsh && !right->isOff() : a == console ? !right->isOff() && engine::engineFree() && engine::consolePossible() : !right->isOff()); }); };
      showCommands(); QObject::connect(c, &QMenu::aboutToShow, showCommands);

      markMenu(); tabsMenu();

      auto * v = mb->addMenu(T("&View"));
      auto * mBars = v->addMenu(T("&Toolbars"));
      auto fillBars = [&, mBars] { mBars->clear(); bars.fillMenu(mBars, { "address", "standard", "selection", "session", "preferences", "sort", "updates", "transfer", "custom" }); };
      fillBars(); QObject::connect(mBars, &QMenu::aboutToShow, fillBars);
      v->addAction(actTabs); v->addAction(actStatusBar);
      queueMenu(v);
      auto * tree = v->addAction(appIcon("tree"), T("Tr&ee\tCtrl+Alt+T"), [&]{ right->setTreeVisible(!right->treeVisible()); }); tree->setCheckable(true);
      v->addSeparator();
      auto * go = v->addMenu(T("&Go To")); fillGoTo(go, right); QObject::connect(go, &QMenu::aboutToShow, [&, go, fillGoTo]{ fillGoTo(go, right); });
      auto * refresh = v->addAction(appIcon("refresh"), T("&Refresh\tF5"), [&]{ right->refresh(); });
      auto * sort = v->addMenu(T("&Sort")); fillSortMenu(sort, right); QObject::connect(sort, &QMenu::aboutToShow, [&, sort, fillSortMenu]{ fillSortMenu(sort, right); });
      auto * cols = v->addMenu(T("&Columns")); fillColumnsMenu(cols, right); QObject::connect(cols, &QMenu::aboutToShow, [&, cols, fillColumnsMenu]{ fillColumnsMenu(cols, right); });
      auto * filter = v->addAction(appIcon("filter"), T("&Filter\xE2\x80\xA6\tCtrl+Alt+F"), doFilter); filter->setCheckable(true);
      v->addAction(actHidden);
      v->addSeparator();
      static const char * const looks[] = { TN("&Large Icons"), TN("&Small Icons"), TN("Lis&t"), TN("&Details"), TN("&Thumbnails") };
      auto * lookGroup = new QActionGroup(v); QList<QAction *> lookActions;
      for (int i = 0; i < 5; ++i)
      { auto * a = v->addAction(T(looks[i]), [&, i] { right->setLook(static_cast<FileList::Look>(i)); QSettings().setValue("explorer/look", i); }); a->setCheckable(true); lookGroup->addAction(a); lookActions << a; }
      v->addSeparator();
      logMenu(v);
      v->addSeparator();
      actPrefs = v->addAction(appIcon("settings"), T("&Preferences\xE2\x80\xA6\tCtrl+Alt+P"), showPreferences);
      auto showView = [&, tree, refresh, filter, lookActions] { lookActions[(int)right->look()]->setChecked(true); tree->setChecked(right->treeVisible()); refresh->setEnabled(!right->isOff()); filter->setEnabled(!right->isOff()); filter->setChecked(!right->filter().isEmpty()); };
      showView(); QObject::connect(v, &QMenu::aboutToShow, showView);
      helpMenu();
    };

    if (explorer) explorerMenus();
    else
    {
      sideMenu(T("&Local"), left);
      markMenu(); filesMenu(); commandsMenu(); tabsMenu(); optionsMenu();
      sideMenu(T("&Remote"), right);
      helpMenu();
    }
  }

  // The panels' own toolbar buttons.
  auto panelCommand = [&](const QString & c) {
    if (c == "transfer") doCopy();
    else if (c == "edit") doEdit();
    else if (c == "delete") doDelete();
    else if (c == "rename") doRename();
    else if (c == "props") doProps();
    else if (c == "newfile") doNewFile();
    else if (c == "newdir") doMkdir();
    else if (c == "newlink") doNewLink();
    else if (c == "selectmask") doSelectMask(true);
    else if (c == "unselectmask") doSelectMask(false);
    else if (c == "find") doFind(QString());
    else if (c == "filter") doFilter();
    else if (c == "opendir") doOpenDir();
  };
  left->onCommand = panelCommand; right->onCommand = panelCommand;

  //--- function-key bar buttons ------------------------------------------
  auto addFKey = [&](const QString & icon, const QString & key, const char * text, const std::function<void()> & fn) {
    auto * b = new QToolButton;                      // flat, like WinSCP's bottom toolbar
    b->setText(key + " " + T(text)); b->setProperty("short", key); b->setToolTip(T(text)); b->setIcon(appIcon(icon)); b->setIconSize(QSize(16, 16));
    b->setObjectName(QString(text).remove(' '));   // what the toolbars' settings call it
    b->setToolButtonStyle(Qt::ToolButtonTextBesideIcon); b->setAutoRaise(true);
    b->setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Preferred);
    b->setFocusPolicy(Qt::NoFocus);
    QObject::connect(b, &QToolButton::clicked, fn);
    fkLay->addWidget(b, 1);
    return b;
  };
  addFKey("rename", "F2", TN("Rename"), doRename);
  addFKey("edit", "F4", TN("Edit"), doEdit);
  addFKey("copy", "F5", TN("Copy"), doCopy);
  addFKey("move", "F6", TN("Move"), doMove);
  addFKey("newdir", "F7", TN("Create Directory"), doMkdir);
  addFKey("delete", "F8", TN("Delete"), doDelete);
  addFKey("properties", "F9", TN("Properties"), doProps);
  addFKey("quit", "F10", TN("Quit"), doQuit);

  //--- toolbars (toolbars.h) ----------------------------------------------
  auto caption = [](const QAction * a) { return a->text().remove('&'); };
  // the ones both interfaces have, each in a row of its own
  auto newRow = [&](const QString & title) { auto * t = new QToolBar(title, &window); t->hide(); t->setMovable(false); t->setToolButtonStyle(Qt::ToolButtonIconOnly); bars.addRow(t); return t; };
  auto button = [&](QToolBar * t, const QString & bar, const QString & name, const QString & icon, const QString & text, const QString & tip, const std::function<void()> & fn, bool withWord = false) {
    QAction * a = t->addAction(appIcon(icon), text); a->setToolTip(tip); QObject::connect(a, &QAction::triggered, fn);
    if (withWord) qobject_cast<QToolButton *>(t->widgetForAction(a))->setToolButtonStyle(Qt::ToolButtonTextBesideIcon);
    bars.add(bar, name, text, a);
    return a;
  };
  auto separator = [&](QToolBar * t) { bars.add(QString(), QString(), QString(), t->addSeparator()); };
  auto menuButton = [](QToolBar * t, QAction * a, const std::function<void(QMenu *)> & fill, bool only = false) {        // a list below the button (only: nothing else)
    auto * b = qobject_cast<QToolButton *>(t->widgetForAction(a)); auto * m = new QMenu(b);
    QObject::connect(m, &QMenu::aboutToShow, m, [m, fill] { m->clear(); fill(m); });
    // (the style sheets here hide the arrow of a button)
    b->setMenu(m); b->setPopupMode(only ? QToolButton::InstantPopup : QToolButton::MenuButtonPopup);
    return m;
  };
  QList<std::pair<QAction *, std::function<bool()>>> usable;       // the buttons that cannot always be used
  QList<std::pair<QAction *, FilePanel::Column>> sortButtons; QAction * sortUp = nullptr;
  QToolBar * customBar = nullptr;
  auto hasTab = [&] { return tabBar->count() > 0; };
  auto sessionBar = [&] {
    auto * t = newRow(T("Sessions and Tabs"));
    QAction * newTab = button(t, "session", "NewTab", "newtab", T("New Tab"), T("New session (%1)", keys::newTab(explorer)), doNewTab, true);
    if (!explorer) menuButton(t, newTab, [&, fillNewTab](QMenu * m) { fillNewTab(m); });
    usable << std::make_pair(button(t, "session", "SaveCurrentSession", "save", T("Save Session as Site"), T("Save current session as site"), doSaveAsSite), [&] { return tabBar->count() > 0 && !engine::sessionLocal(); });
    separator(t);
    usable << std::make_pair(button(t, "session", "DuplicateTab", "duplicate", T("Duplicate Tab"), T("Duplicate current tab"), doDuplicateTab), hasTab);
    usable << std::make_pair(button(t, "session", "CloseTab", "disconnect", T("Close Tab"), T("Close current tab (%1)", keys::closeTab()), doDisconnect), hasTab);
    separator(t);
    menuButton(t, button(t, "session", "SavedSessions", "folder", T("Sites"), T("Open site"), [] {}, true), [&](QMenu * m) { fillSitesMenu(m, QString()); if (m->isEmpty()) m->addAction(T("(no saved sites)"))->setEnabled(false); }, true);
  };
  auto sortBar = [&] {
    auto * t = newRow(T("Sort"));
    sortUp = button(t, "sort", "SortAscending", "up", T("Ascending"), T("Ascending/Descending"), [&] { active->setSort(active->sortKey(), !active->sortAscending()); }); sortUp->setCheckable(true);
    separator(t);
    static const struct { FilePanel::Column c; const char * name, * text; } by[] = { { FilePanel::ColName, "SortByName", TN("By Name") }, { FilePanel::ColExt, "SortByExt", TN("By Extension") }, { FilePanel::ColSize, "SortBySize", TN("By Size") },
      { FilePanel::ColType, "SortByType", TN("By Type") }, { FilePanel::ColChanged, "SortByChanged", TN("By Date modified") }, { FilePanel::ColRights, "SortByRights", TN("By Permissions") }, { FilePanel::ColOwner, "SortByOwner", TN("By Owner") }, { FilePanel::ColGroup, "SortByGroup", TN("By Group") } };
    for (const auto & x : by)
    {
      QAction * a = button(t, "sort", x.name, QString(), T(x.text), T(x.text), [&, c = x.c] { active->sortBy(c); }, true);
      a->setCheckable(true); sortButtons << std::make_pair(a, x.c);
    }
  };
  auto updateButton = [&](QToolBar * t) {
    menuButton(t, button(t, "updates", "CheckForUpdates", "update", T("Check for Updates"), T("Check for application updates"), [&] { updates::check(&window, true); }), [&](QMenu * m) {
      m->addAction(T("Check for &Updates\xE2\x80\xA6"), [&] { updates::check(&window, true); }); m->addSeparator();
      m->addAction(T("&About FreeSCP"), showAbout); });
  };
  auto customCommandsBar = [&] {
    customBar = newRow(T("Custom Commands")); customBar->setToolButtonStyle(Qt::ToolButtonTextOnly);
    bars.add("custom", QString(), QString(), static_cast<QWidget *>(nullptr));          // (its buttons are the list of the commands)
  };
  auto fillCustomBar = [&] {
    if (customBar == nullptr) return;
    customBar->clear();
    for (const customcommands::Command & c : gCommands)
    { QAction * a = customBar->addAction(QString(c.name).remove('&').remove(QChar(0x2026)), [&, c] { lastCommand = c; runCustomCommand(c); }); a->setToolTip(plainTip(c.command)); }
  };
  bars.define(explorer ? "address" : "commands", explorer ? T("&Address") : T("&Commands Buttons"), true);
  if (explorer) { bars.define("standard", T("&Standard Buttons"), true); bars.define("selection", T("Se&lection Buttons"), false); }
  bars.define("session", T("Sessio&ns and Tabs Buttons"), false);
  bars.define("preferences", T("&Preferences Buttons"), true);
  bars.define("sort", T("So&rt Buttons"), false);
  bars.define("updates", T("&Update Button"), explorer);          // (WinSCP's Commander has it, too: here it is off, as it has always been)
  bars.define("transfer", T("&Transfer Settings"), true);
  bars.define("custom", T("Custom Co&mmand Buttons"), false);
  if (!explorer)
  {
    // three of WinSCP's toolbars
    bars.addRow(tb); QToolBar * t = tb; QString of = "commands";
    const QList<QAction *> a = tb->actions();
    static const char * const what[] = { "commands.CompareDirectories", "commands.Synchronize", "commands.FullSynchronize", "", "commands.Console", "", "commands.SynchronizeBrowsing", "",
                                         "preferences.Preferences", "preferences.Queue", "", "transfer.Label", "transfer.List" };
    Q_ASSERT(a.size() == (qsizetype)(sizeof(what) / sizeof(*what)));
    for (int i = 0; i < a.size(); ++i)
    {
      const QString w(what[i]), bar = w.section('.', 0, 0);
      if (!bar.isEmpty() && bar != of) { t = newRow(bar == "transfer" ? T("Transfer Settings") : T("Preferences")); of = bar; }
      if (t != tb)
      {
        const auto * was = qobject_cast<QToolButton *>(tb->widgetForAction(a[i])); const auto style = was != nullptr ? was->toolButtonStyle() : Qt::ToolButtonIconOnly;
        tb->removeAction(a[i]); t->addAction(a[i]);
        if (auto * b = qobject_cast<QToolButton *>(t->widgetForAction(a[i]))) b->setToolButtonStyle(style);
      }
      bars.add(bar, w.section('.', 1), caption(a[i]), a[i]);
    }
    sessionBar(); sortBar();
    updateButton(newRow(T("Updates"))); customCommandsBar();
    bars.define("hotkeys", T("&Hot Keys Toolbar"), QSettings().value("view/hotKeys", false).toBool());
    bars.addRow(fkeys);
    for (QToolButton * b : fkeys->findChildren<QToolButton *>()) bars.add("hotkeys", b->objectName(), b->text().section(' ', 1), b);
    for (FilePanel * pn : { left, right })
    {
      const QString side = pn == left ? "left/" : "right/";
      bars.define(side + "history", T("&History Buttons"), true); bars.define(side + "navigation", T("&Navigation Buttons"), true);
      bars.define(side + "file", T("&File Buttons"), true); bars.define(side + "selection", T("Se&lection Buttons"), true);
      bars.addGroups(kFlatButtons);
      bars.add(side + "path", "Directory", QString(), pn->addressBox());
      for (const FilePanel::Tool & t : pn->navigationTools() + pn->fileTools())
      {
        if (t.name == "FindFiles" && pn == left) { t.widget->hide(); continue; }         // WinSCP has it on the remote panel only
        bars.add(t.bar.isEmpty() ? QString() : side + t.bar, t.name, t.caption, t.widget);
        // WinSCP: the bookmarks below its button, as in the menus Local and Remote
        if (t.name == "OpenDirectory") { auto * b = static_cast<QToolButton *>(t.widget); auto * m = new QMenu(b); QObject::connect(m, &QMenu::aboutToShow, m, [&, m, pn] { fillOpenDirectory(m, pn); }); b->setMenu(m); b->setPopupMode(QToolButton::MenuButtonPopup); }
      }
      pn->statusRow()->setVisible(QSettings().value("view/commander/" + side + "statusBar", true).toBool());
    }
  }
  else
  {
    // ScpExplorer.dfm, in its order: Address; the buttons; Preferences, Transfer Settings and Updates in one row
    auto * t = newRow(T("Address"));
    auto * word = new QLabel(T(" Address ")); QAction * wa = t->addWidget(word); bars.add("address", "Label", QString(), wa);
    bars.add("address", "Path", QString(), t->addWidget(right->addressBox())); word->setBuddy(right->addressBox());
    auto panel = [&] { return !right->isOff(); };
    auto any = [&] { return !right->isOff() && !right->operandItems().isEmpty(); };
    auto file = [&] { return !right->isOff() && right->operandFiles().size() == 1; };
    auto need = [&](QAction * a, const std::function<bool()> & f) { usable << std::make_pair(a, f); return a; };
    menuButton(t, need(button(t, "address", "RemoteOpenDir", "opendir", T("Open Directory/Bookmark"), T("Open directory / bookmark (Ctrl+O)"), doOpenDir), panel), [&](QMenu * m) { fillOpenDirectory(m, right); });
    QAction * filter = need(button(t, "address", "RemoteFilter", "filter", T("Filter"), T("Filter: show only the files matching a mask"), [&] { if (right->filter().isEmpty()) doFilter(); else right->setFilter(QString()); }), panel);
    filter->setCheckable(true); filter->setObjectName("filterButton");

    t = newRow(T("Commands"));
    need(button(t, "standard", "RemoteBack", "back", T("Back"), T("Back (Alt+Left)"), [&] { right->goBack(); }), [&] { return !right->isOff() && right->canGoBack(); });
    need(button(t, "standard", "RemoteForward", "forward", T("Forward"), T("Forward (Alt+Right)"), [&] { right->goForward(); }), [&] { return !right->isOff() && right->canGoForward(); });
    separator(t);
    auto below = [&] { return !right->isOff() && right->path() != "/"; };
    need(button(t, "standard", "RemoteParentDir", "parent", T("Parent Directory"), T("Parent directory (Backspace)"), [&] { right->goUp(); }), below);
    need(button(t, "standard", "RemoteRootDir", "root", T("Root Directory"), T("Root directory (Ctrl+\\)"), [&] { right->navigate("/"); }), below);
    need(button(t, "standard", "RemoteHomeDir", "home", T("Home Directory"), T("Home directory"), [&] { right->onHome(); }), panel);
    need(button(t, "standard", "RemoteRefresh", "refresh", T("Refresh"), T("Refresh (F5)"), [&] { right->refresh(); }), panel);
    separator(t);
    need(button(t, "standard", "RemoteFindFiles", "find", T("Find Files"), T("Find files (F3)"), [&] { doFind(QString()); }, true), panel);
    separator(t);
    menuButton(t, need(button(t, "standard", "RemoteCopy", "download", T("Download"), T("Download the selected files (%1)", keys::download()), doCopy, true), any), [&](QMenu * m) {
      m->addAction(appIcon("download"), T("Down&load\xE2\x80\xA6"), doCopy); m->addSeparator(); m->addAction(appIcon("move"), T("Download and Dele&te\xE2\x80\xA6"), doMove); });
    separator(t);
    menuButton(t, need(button(t, "standard", "RemoteEdit", "edit", T("Edit"), T("Edit the selected file (Ctrl+E)"), doEdit, true), file), [fillEditWith](QMenu * m) { fillEditWith(m); });
    need(button(t, "standard", "CurrentOpen", "open", T("Open"), T("Open the selected file"), doOpen), file);
    need(button(t, "standard", "RemoteDelete", "delete", T("Delete"), T("Delete the selected files (Del)"), doDelete), any);
    menuButton(t, need(button(t, "standard", "RemoteProperties", "properties", T("Properties"), T("Properties of the selected files (Alt+Enter)"), doProps, true), any), [&](QMenu * m) {
      m->addAction(appIcon("properties"), T("&Properties"), doProps); m->addSeparator(); m->addAction(T("&Calculate Directory Sizes"), doCalcSizes); });
    need(button(t, "standard", "RemoteRename", "rename", T("Rename"), T("Rename the selected file (F2)"), doRename), [&] { return !right->isOff() && !right->itemToRename().isEmpty(); });
    separator(t);
    menuButton(t, need(button(t, "standard", "New", "newfile", T("New"), T("Create a file, a directory or a link"), [] {}, true), panel), [&](QMenu * m) {
      m->addAction(appIcon("newfile"), T("&File\xE2\x80\xA6"), doNewFile); m->addAction(appIcon("newdir"), T("&Directory\xE2\x80\xA6"), doMkdir);
      m->addAction(appIcon("link"), T("&Link\xE2\x80\xA6"), doNewLink)->setEnabled(engine::engineFree() && engine::remoteCapable(engine::Capability::SymbolicLink)); }, true);
    need(button(t, "standard", "Console", "terminal", T("Open Terminal"), T("Open the server in a terminal (Ctrl+Shift+T)"), doOpenTerminal), [&] { return !right->isOff() && connSsh; });
    separator(t);
    need(button(t, "standard", "Synchronize", "upload", T("Keep Remote Directory up to Date"), T("Keep remote directory up to date (Ctrl+U)"), doKeepUpToDate), panel);
    need(button(t, "standard", "FullSynchronize", "sync", T("Synchronize"), T("Synchronize a local directory with the remote one (Ctrl+S)"), doSync, true), panel);

    t = newRow(T("Selection"));
    need(button(t, "selection", "Select", "select", T("Select Files"), T("Select files by mask (Ctrl++)"), [&] { doSelectMask(true); }), panel);
    need(button(t, "selection", "Unselect", "unselect", T("Unselect Files"), T("Unselect files by mask (Ctrl+-)"), [&] { doSelectMask(false); }), panel);
    separator(t);
    need(button(t, "selection", "SelectAll", "selectall", T("Select All"), T("Select all (Ctrl+A)"), [&] { right->selectAll(); }), panel);
    need(button(t, "selection", "InvertSelection", "selectinvert", T("Invert Selection"), T("Invert selection (Ctrl+*)"), [&] { right->invertSelection(); }), panel);
    need(button(t, "selection", "ClearSelection", "selectnone", T("Clear Selection"), T("Clear selection (Ctrl+Shift+L)"), [&] { right->clearSelection(); }), panel);
    need(button(t, "selection", "RestoreSelection", "undo", T("Restore Selection"), T("Restore previous selection (Ctrl+Shift+S)"), [&] { right->restoreSelection(); }), [&] { return !right->isOff() && right->selectionSaved(); });

    t = newRow(T("Preferences"));
    t->addAction(tbPrefs); bars.add("preferences", "Preferences", T("Preferences"), tbPrefs);
    separator(t);
    t->addAction(tbQueue); qobject_cast<QToolButton *>(t->widgetForAction(tbQueue))->setToolButtonStyle(Qt::ToolButtonTextBesideIcon); bars.add("preferences", "QueueToggleShow", T("Queue"), tbQueue);
    auto * treeButton = button(t, "preferences", "RemoteTree", "tree", T("Tree"), T("Directory tree (Ctrl+Alt+T)"), [&] { right->setTreeVisible(!right->treeVisible()); }); treeButton->setCheckable(true); treeButton->setChecked(right->treeVisible());
    const auto stored = right->onTreeVisible;
    right->onTreeVisible = [stored, treeButton](bool on) { stored(on); treeButton->setChecked(on); };
    t = newRow(T("Transfer Settings"));
    bars.add("transfer", "Label", QString(), t->addWidget(xferLabel)); bars.add("transfer", "List", QString(), t->addWidget(xferList));
    updateButton(newRow(T("Updates")));
    sortBar(); sessionBar(); customCommandsBar();
  }
  fillCustomBar();
  bars.addSized(newTabBtn);
  for (QToolButton * b : queueWidget->findChildren<QToolButton *>()) bars.addSized(b);
  // The docks: at the top and the bottom of the window, and above each panel. The one at the top is in a toolbar of Qt's, so that it is above the queue and the log, too.
  auto * topDock = new BarDock("top", true);
  auto * host = new QToolBar(&window); host->setMovable(false); host->toggleViewAction()->setVisible(false); host->setObjectName("toolbarHost");
  host->setStyleSheet("QToolBar#toolbarHost { border:none; padding:0px; margin:0px; spacing:0px; }" + QString(kBarStyle)); host->addWidget(topDock); window.addToolBar(host); bottomDock->setStyleSheet(kBarStyle);
  bars.addDock(topDock); bars.addDock(bottomDock);
  if (!explorer) for (FilePanel * pn : { left, right })
  {
    auto * d = new BarDock(pn == left ? "left" : "right", false);
    static_cast<QBoxLayout *>(pn->layout())->insertWidget(0, d); pn->navigationRow()->hide(); pn->fileRow()->hide(); bars.addDock(d);
  }
  bars.arrange(explorer ? QString("top=address;standard;selection;preferences,transfer,updates;sort;session;custom|bottom=")
                        : QString("top=commands,preferences,transfer;session;sort;updates;custom|bottom=hotkeys|left=left/path,left/history,left/navigation;left/file,left/selection|right=right/path,right/history,right/navigation;right/file,right/selection"));
  bars.moreMenu = [&](QMenu * m, QWidget * row) {
    for (FilePanel * pn : { left, right }) if (!explorer && bars.dockOf(row) == (pn == left ? "left" : "right")) { m->clear(); fillPanelBars(m, pn); m->addSeparator(); bars.fillMenu(m, {}); bars.fillButtons(m->addMenu(T("&Customize Toolbar")), row); return; }
    m->addAction(actTabs); m->addAction(actStatusBar);
  };
  bars.onChanged = [&] {
    if (explorer) return;                       // (what does not fit is behind the arrow at the end of a toolbar)
    // every button stays reachable: not in Qt's popup at the end of a toolbar, which is hard to hover
    int panels = 0; for (FilePanel * pn : { left, right }) panels = qMax(panels, bars.narrowest(pn == left ? "left" : "right"));
    window.setMinimumWidth(qMax(700, qMax(2 * panels + splitter->handleWidth(), qMax(bars.narrowest("top"), bars.narrowest("bottom")))));
  };
  bars.apply();
  auto refreshButtons = [&] {
    for (const auto & u : usable) u.first->setEnabled(u.second());
    if (sortUp != nullptr) sortUp->setChecked(active->sortAscending());
    for (const auto & b : sortButtons) { b.first->setChecked(active->sortKey() == b.second); b.first->setEnabled(!active->isOff() && active->availableColumns().contains(b.second)); }
    if (sortUp != nullptr) sortUp->setEnabled(!active->isOff());
    if (explorer) if (auto * f = window.findChild<QAction *>("filterButton")) f->setChecked(!right->filter().isEmpty());
    if (customBar != nullptr && !customBar->isHidden())
      for (int i = 0; i < customBar->actions().size() && i < (int)gCommands.size(); ++i) customBar->actions()[i]->setEnabled(qMax(commandState(gCommands[(size_t)i], true), commandState(gCommands[(size_t)i], false)) > 0);
  };
  auto * buttonsTimer = new QTimer(&window); buttonsTimer->setSingleShot(true);
  // (what they ask the engine has to wait until it is free)
  QObject::connect(buttonsTimer, &QTimer::timeout, &window, [refreshButtons, buttonsTimer] { if (engine::insideEngine() || !engine::engineFree()) buttonsTimer->start(100); else refreshButtons(); });
  updateButtons = [buttonsTimer] { if (!buttonsTimer->isActive()) buttonsTimer->start(0); };
  updateButtons();

  //--- toolbar / shortcuts ------------------------------------------------
  QObject::connect(tbKeep, &QAction::triggered, doKeepUpToDate);
  QObject::connect(newTabBtn, &QToolButton::clicked, doNewTab);   // "+" tab = open another session
  if (!explorer)
  {
    // WinSCP: the arrow of "New Tab", with the two kinds of tabs
    auto * kinds = new QMenu(newTabBtn); QObject::connect(kinds, &QMenu::aboutToShow, kinds, [kinds, fillNewTab] { kinds->clear(); fillNewTab(kinds); });
    newTabBtn->setMenu(kinds); newTabBtn->setPopupMode(QToolButton::MenuButtonPopup); tabRow->setStyleSheet(kFlatButtons + QString(kArrowBeside));
    newTabBtn->setContextMenuPolicy(Qt::CustomContextMenu);
    QObject::connect(newTabBtn, &QWidget::customContextMenuRequested, &window, [&, fillNewTab](const QPoint & at) { QMenu m; fillNewTab(&m); m.exec(newTabBtn->mapToGlobal(at)); });
  }
  QObject::connect(tbSyncDirs, &QAction::triggered, doSync);
  QObject::connect(tbCompare, &QAction::triggered, doCompareDirs);
  QObject::connect(tbTerminal, &QAction::triggered, doOpenTerminal);
  QObject::connect(tbPrefs, &QAction::triggered, showPreferences);
  QObject::connect(tbQueue, &QAction::toggled, [&](bool v){ queueDock->setVisible(v); });
  QObject::connect(tbLog,   &QAction::toggled, [&](bool v){ logDock->setVisible(v); });
  QObject::connect(queueDock, &QDockWidget::visibilityChanged, [tbQueue](bool v){ tbQueue->setChecked(v); });
  QObject::connect(logDock,   &QDockWidget::visibilityChanged, [tbLog](bool v){ tbLog->setChecked(v); });
  QObject::connect(actDisconnect, &QAction::triggered, doDisconnect);

  auto shortcut = [&](QKeySequence k, const std::function<void()> & fn) {
    auto * a = new QAction(&window); a->setShortcut(k);
    QObject::connect(a, &QAction::triggered, fn); window.addAction(a);
  };
  // the custom commands' own shortcuts, renewed when the list changes
  commandsChanged = [&] {
    for (QAction * a : window.findChildren<QAction *>()) if (!a->property("customCommand").isNull()) { window.removeAction(a); a->deleteLater(); }
    for (const customcommands::Command & c : gCommands)
    {
      const QKeySequence k = QKeySequence::fromString(c.shortcut, QKeySequence::PortableText);
      if (k.isEmpty()) continue;
      // (what an extension asks for it does not get from another one: of two with the same key Qt runs neither)
      if (const QList<QAction *> all = window.findChildren<QAction *>(); !c.extension.isEmpty() && std::any_of(all.begin(), all.end(), [&](QAction * a) { return window.actions().contains(a) && a->shortcuts().contains(k); }))
      { engine::logLine(s8("[extensions] " + c.extension + ": the keyboard shortcut " + c.shortcut + " is in use")); continue; }
      auto * a = new QAction(&window); a->setShortcut(k); a->setProperty("customCommand", c.name);
      QObject::connect(a, &QAction::triggered, [&, c] { lastCommand = c; runCustomCommand(c); });
      window.addAction(a);
    }
    fillCustomBar(); updateButtons();
  };
  commandsChanged();
  bookmarksChanged = [&] {
    for (QAction * a : window.findChildren<QAction *>()) if (!a->property("bookmark").isNull()) { window.removeAction(a); a->setProperty("bookmark", QVariant()); a->setShortcut(QKeySequence()); a->deleteLater(); }
    const QMap<QString, QString> keys = locations::shortcuts();
    for (auto i = keys.constBegin(); i != keys.constEnd(); ++i)
    {
      auto * a = new QAction(&window); a->setShortcut(QKeySequence::fromString(i.value(), QKeySequence::PortableText)); a->setProperty("bookmark", i.key());
      QObject::connect(a, &QAction::triggered, [&, path = i.key()] { if (!noPanel()) active->navigate(path); });
      window.addAction(a);
    }
  };
  bookmarksChanged();
  locations::shortcutsTaken = [&, shortcutsInUse] {
    QStringList r = shortcutsInUse(); for (QAction * a : window.findChildren<QAction *>()) if (!a->property("bookmark").isNull()) r.removeAll(a->shortcut().toString(QKeySequence::PortableText));
    for (const customcommands::Command & c : gCommands) if (!c.shortcut.isEmpty()) r << c.shortcut;
    return r; };
  for (const auto & k : shortcutLater) shortcut(k.first, k.second);
  shortcut(Qt::CTRL | Qt::SHIFT | Qt::Key_L, [&]{ active->clearSelection(); });
  shortcut(Qt::CTRL | Qt::SHIFT | Qt::Key_S, [&]{ active->restoreSelection(); });
  shortcut(Qt::ALT | Qt::Key_Plus, [&]{ active->selectSameExtension(true); });
  shortcut(Qt::ALT | Qt::Key_Minus, [&]{ active->selectSameExtension(false); });
  for (auto it = sortKeys.constBegin(); it != sortKeys.constEnd(); ++it)
#ifdef Q_OS_MACOS
    if (it.value() != Qt::Key_F5)                                          // (Cmd+F5 is VoiceOver's)
#endif
    shortcut(QKeyCombination(Qt::CTRL, (Qt::Key)it.value()), [&, c = (FilePanel::Column)it.key()]{ if (active->availableColumns().contains(c)) active->sortBy(c); });
  shortcut(Qt::Key_F2, doRename);
  // The keys of one interface only (WinSCP's CommanderShortcuts and ExplorerShortcuts)
  if (!explorer)
  {
    shortcut(Qt::CTRL | Qt::Key_Period, [&]{ doOtherPath(active); });
    shortcut(Qt::CTRL | Qt::ALT | Qt::Key_E, [&]{ doExplore(active); });
    shortcut(Qt::CTRL | Qt::Key_F, [&]{ active->startSearch(); });
    shortcut(Qt::Key_F3, doOpen);
    shortcut(Qt::Key_F4, doEdit);
    shortcut(Qt::Key_F5, doCopy);
    shortcut(Qt::Key_F6, doMove);
    shortcut(Qt::Key_F7, doMkdir);
    shortcut(Qt::Key_F8, doDelete);
    shortcut(Qt::Key_F9, doProps);
    shortcut(Qt::Key_F10, doQuit);
    shortcut(Qt::CTRL | Qt::Key_R, [&]{ active->refresh(); });               // refresh
    shortcut(QKeySequence(keys::newTab(false)), doNewTab);
    shortcut(QKeySequence(keys::newLocalTab()), newLocalTab);
    // the path of the left and of the right panel (WinSCP's Change Drive / Change Directory)
    for (const auto & k : { std::make_pair(Qt::Key_F1, left), std::make_pair(Qt::Key_F2, right) })
      shortcut(QKeyCombination(Qt::ALT, k.first), [pn = k.second] { pn->onActivated(); pn->view()->setFocus(); pn->addressBox()->showPopup(); });
    shortcut(Qt::SHIFT | Qt::Key_F4, doNewFile);                             // new empty file
    shortcut(Qt::ALT | Qt::Key_F6, doEditLink);
    shortcut(Qt::CTRL | Qt::ALT | Qt::Key_F4, doEditInternal);
    shortcut(Qt::Key_Insert, [&]{ active->toggleSelectAndAdvance(); });      // Norton select + advance
    shortcut(Qt::ALT | Qt::Key_F7, [&]{ doFind(QString()); });                 // find files
    shortcut(Qt::SHIFT | Qt::Key_F2, doCompareDirs);                           // compare directories
    shortcut(Qt::CTRL | Qt::SHIFT | Qt::Key_F, [&]{ doCompareFiles(); });       // compare files (diff). WinSCP has no such command
    shortcut(Qt::SHIFT | Qt::Key_F5, [&]{ doCopyOrMoveWithin(false); });       // duplicate
    shortcut(Qt::SHIFT | Qt::Key_F6, [&]{ doCopyOrMoveWithin(true); });        // move to
    shortcut(Qt::CTRL | Qt::ALT | Qt::Key_B, [&]{ actSync->toggle(); });       // synchronize browsing
    shortcut(Qt::CTRL | Qt::ALT | Qt::Key_F6, doNewLink);                      // new link
    shortcut(Qt::CTRL | Qt::ALT | Qt::Key_T, [&]{ actTree->toggle(); });       // directory tree
  }
  else
  {
    shortcut(Qt::Key_F3, [&]{ doFind(QString()); });
    shortcut(Qt::Key_F5, [&]{ right->refresh(); });
#ifdef Q_OS_MACOS
    shortcut(Qt::CTRL | Qt::Key_R, [&]{ right->refresh(); });
#else      // (macOS: Cmd+M minimizes the window. A download that deletes the files must not be what comes instead)
    shortcut(Qt::CTRL | Qt::Key_M, doMove);
#endif
    shortcut(QKeySequence(keys::download()), doCopy);
#ifdef Q_OS_MACOS
    shortcut(QKeySequence(keys::newTab(true)), doConnect);
#else
    shortcut(Qt::ALT | Qt::Key_D, [&]{ right->focusAddress(); });
#endif
    shortcut(Qt::CTRL | Qt::Key_L, [&]{ right->focusAddress(); });
    shortcut(Qt::CTRL | Qt::ALT | Qt::Key_M, [&]{ doCopyOrMoveWithin(true); });
    shortcut(Qt::CTRL | Qt::Key_D, doMkdir);
    shortcut(Qt::CTRL | Qt::Key_E, doEdit);
    shortcut(Qt::CTRL | Qt::SHIFT | Qt::Key_E, doNewFile);
    shortcut(Qt::CTRL | Qt::ALT | Qt::Key_L, doEditLink);
    shortcut(Qt::ALT | Qt::Key_Return, doProps); shortcut(Qt::ALT | Qt::Key_Enter, doProps);
    shortcut(Qt::CTRL | Qt::ALT | Qt::Key_T, [&]{ right->setTreeVisible(!right->treeVisible()); });
  }
  shortcut(Qt::CTRL | Qt::SHIFT | Qt::Key_T, doOpenTerminal);
  if (!explorer)
  {
    shortcut(Qt::CTRL | Qt::SHIFT | Qt::Key_M, goToCommandLine);
    shortcut(Qt::CTRL | Qt::Key_Return, doInsertNames); shortcut(Qt::CTRL | Qt::Key_Enter, doInsertNames);
  }
  shortcut(Qt::CTRL | Qt::ALT | Qt::Key_P, showPreferences);
#ifdef Q_OS_MACOS
  shortcut(QKeySequence(keys::preferences()), showPreferences);
#endif
  // Double-click (or Enter) on a file: Preferences > Panels
  auto fileDoubleClicked = [&] {
    if (gUi.doubleClick == UiOptions::DoubleClickOpen) doOpen();
    else if (gUi.doubleClick == UiOptions::DoubleClickEdit) doEdit();
    // (Explorer: the directory they went to last may be gone, or there is none yet)
    else if (gUi.confirmDoubleClickCopy || (explorer && (QSettings().value("explorer/lastLocal").toString() != left->path() || !QFileInfo(left->path()).isDir()))) doCopy();
    else startTransfer(active, active == left ? right : left, active->operandItems(), false);
  };
  left->onFileOpen = fileDoubleClicked; right->onFileOpen = fileDoubleClicked;
  shortcut(QKeySequence::Delete, doDelete);
  for (int k : { int(Qt::Key_F8), int(Qt::Key_Delete) }) if (!explorer || k == int(Qt::Key_Delete)) shortcut(QKeySequence(Qt::SHIFT | k), [&] { deleteFiles(true); });
  // toggle the session log
  if (!explorer) shortcut(Qt::CTRL | Qt::Key_L, [&]{ logDock->setVisible(!logDock->isVisible()); });
  shortcut(QKeySequence(keys::queue()), [&]{ queueDock->setVisible(!queueDock->isVisible()); });
  shortcut(QKeySequence(keys::processQueue()), [&]{ cbProcess->toggle(); });
  // WinSCP keyboard set. Qt::CTRL auto-maps to Command on macOS and Ctrl on Linux/Windows, so these
  // are faithful on Linux and native on mac with no per-OS code. F-keys are identical everywhere.
  shortcut(Qt::ALT | Qt::Key_Left,  [&]{ active->goBack(); });             // history back
  shortcut(Qt::ALT | Qt::Key_Right, [&]{ active->goForward(); });          // history forward
  shortcut(Qt::ALT | Qt::Key_Up,    [&]{ active->goUp(); });               // parent dir
  shortcut(Qt::CTRL | Qt::Key_N, [&]{ doConnect(); });                     // new session
  shortcut(Qt::CTRL | Qt::Key_Plus,  [&]{ doSelectMask(true); });          // select by mask
  shortcut(Qt::CTRL | Qt::Key_Equal, [&]{ doSelectMask(true); });          // (same key without shift)
  shortcut(Qt::CTRL | Qt::Key_Minus, [&]{ doSelectMask(false); });         // unselect by mask
  shortcut(Qt::CTRL | Qt::SHIFT | Qt::Key_C, [&]{ doCopyNames(false); });    // the files' names
  shortcut(Qt::CTRL | Qt::ALT | Qt::Key_C, [&]{ doCopyNames(true); });       // ...with their paths
  shortcut(QKeySequence::Copy, doCopyFiles);
  shortcut(QKeySequence::Paste, doPaste);
  shortcut(Qt::Key_F1, showAbout);
  shortcut(Qt::SHIFT | Qt::ALT | Qt::Key_Return, doCalcSizes);               // calculate directory sizes
  shortcut(Qt::SHIFT | Qt::ALT | Qt::Key_Enter, doCalcSizes);
  shortcut(Qt::CTRL | Qt::Key_S, doSync);                                    // synchronize
  shortcut(Qt::CTRL | Qt::Key_B, addBookmark);                               // bookmark the current directory
  shortcut(Qt::CTRL | Qt::Key_U, doKeepUpToDate);                            // keep remote directory up to date
  shortcut(Qt::CTRL | Qt::Key_O, doOpenDir);                                 // open directory / bookmark
  shortcut(Qt::CTRL | Qt::Key_Backslash, [&]{ active->navigate("/"); });     // root directory
#ifndef Q_OS_MACOS      // Cmd+H hides the application there
  shortcut(Qt::CTRL | Qt::Key_H, [&]{ if (active->onHome) active->onHome(); });   // home directory
#endif
  shortcut(Qt::CTRL | Qt::ALT | Qt::Key_F, doFilter);                        // filter
  shortcut(Qt::CTRL | Qt::ALT | Qt::Key_I, doFilter);                        // (as in former versions)
  shortcut(Qt::CTRL | Qt::Key_Asterisk, [&]{ active->invertSelection(); });  // invert selection
  shortcut(Qt::CTRL | Qt::Key_I, doSessionInfo);                             // server/protocol information
  // close tab. (Without one there is nothing to close: "Disconnected" would only puzzle)
  for (const QKeyCombination k : { Qt::CTRL | Qt::SHIFT | Qt::Key_D, Qt::CTRL | Qt::Key_W, Qt::CTRL | Qt::SHIFT | Qt::Key_W }) shortcut(QKeySequence(k), [&]{ if (tabBar->count() > 0) doDisconnect(); });
  shortcut(Qt::CTRL | Qt::SHIFT | Qt::Key_R, doReconnectSession);
#ifdef Q_OS_MACOS      // Cmd+Tab changes the application there: the Control key itself
  const auto tabKey = Qt::META;
#else
  const auto tabKey = Qt::CTRL;
#endif
  shortcut(tabKey | Qt::Key_Tab, [&]{ cycleTab(1); });                       // next / previous tab
  shortcut(tabKey | Qt::SHIFT | Qt::Key_Backtab, [&]{ cycleTab(-1); });

  if (!explorer) left->setActive(true);
  if (explorer)
  {
    left->navigate(u8(engine::homeDir()));
    left->navigate(QSettings().value("explorer/lastLocal").toString());       // (stays there if it is gone)
    showNoSession(); right->setActive(true);
  }
  else { left->navigate(u8(engine::homeDir())); right->navigate(u8(engine::homeDir())); }
  updateStatuses();
  refreshPanelRoles();      // two local panels: the transfer buttons say "Copy"

  // Closing the main window closes the editors first: each asks about unsaved changes, and a
  // "Cancel" there keeps the application open (they are children of this window and would
  // otherwise be destroyed with it, changes and all).
  struct CloseGuard : QObject
  {
    std::function<bool()> canClose;
    bool eventFilter(QObject *, QEvent * ev) override
    {
      if (ev->type() == QEvent::Close && canClose && !canClose()) { ev->ignore(); return true; }
      return false;
    }
  };
  static bool leaving = false;      // the end of a scripted run: nobody to ask
  auto * closeGuard = new CloseGuard; closeGuard->setParent(&window);
  closeGuard->canClose = [&]() -> bool {
    if (leaving) return true;             // (nobody would answer for a changed file in an editor either: the run hung until it was killed)
    left->endRename(false); right->endRename(false);
    const QList<QPointer<EditorWindow>> open = editors;
    for (const QPointer<EditorWindow> & e : open)
      if (e) { e->close(); QApplication::processEvents(); if (e && e->isVisible()) { e->raise(); return false; } }
    if (opwindow::running())
    {
      if (appWarning(&window, T("Confirm"), T("An operation on files is still running. Do you want to stop it and close FreeSCP?"), QMessageBox::Ok | QMessageBox::Cancel, QMessageBox::Ok, QMessageBox::Cancel) == QMessageBox::Ok)
      { closeWhenStopped = true; opwindow::stop(); }
      return false;                            // (closed when it has stopped)
    }
    if (console::running())
    {
      if (appWarning(&window, T("Confirm"), T("A command is still running on the server. Do you want to stop it and close FreeSCP?"), QMessageBox::Ok | QMessageBox::Cancel, QMessageBox::Ok, QMessageBox::Cancel) == QMessageBox::Ok)
      { closeWhenStopped = true; console::stop(); }
      return false;
    }
    const bool transfers = gTransferRunning.load() || engine::queueBusy(0) || !erasing.empty();
    if (!mayEndTransfers(0)) return false;
    QStringList unsent; for (auto i = outside.constBegin(); i != outside.constEnd(); ++i) if (!i->problem.isEmpty() || i->upload == kSaveWaits) unsent << i.key();
    if (!unsent.isEmpty() && appWarning(&window, T("Confirm"), T("These files were changed in another application, and could not be uploaded:\n\n%1\n\nThe changes are lost when FreeSCP is closed. "
                                        "Do you want to close it anyway?", unsent.mid(0, 10).join("\n")), QMessageBox::Ok | QMessageBox::Cancel, QMessageBox::Cancel) != QMessageBox::Ok) return false;
    // (what has just been asked about the transfers says it already)
    if (gUi.confirmClosing && !transfers && !closeAsked)
    {
      int open = 0; QString name;
      for (int i = 0; i < tabBar->count(); ++i) if (!engine::sessionDormant(i) && !engine::sessionLocal(i)) { ++open; name = tabName(i); }
      const bool saves = QSettings().value("workspace/auto", false).toBool();
      QString question = open == 1 ? (saves ? T("Terminate session '%1' and close application?", name) : T("Terminate session '%1' and close application without saving a workspace?", name))
                                         : saves ? T("Terminate all sessions and close application?") : T("Terminate all sessions and close application without saving a workspace?");
      question += "\n\n" + (saves ? T("Workspace '%1' will be automatically saved.", workspaceName()) : T("Press 'No' to enable automatic saving of the workspace."));
      if (open > 0)
      {
        bool never = false;
        const auto answer = appMessage(&window, T("Confirm"), question, saves ? QMessageBox::Ok | QMessageBox::Cancel : QMessageBox::Yes | QMessageBox::No | QMessageBox::Cancel,
                                       saves ? QMessageBox::Ok : QMessageBox::Yes, QMessageBox::NoButton, QMessageBox::Question, &never);
        if (answer == QMessageBox::Cancel || (answer == QMessageBox::No && !saveWorkspaceAs(true))) return false;
        if (never) { gUi.confirmClosing = false; QSettings().setValue("prefs/confirmClosing", false); }
      }
    }
    // WinSCP: the automatic workspace, unless no tab is open
    QSettings st;
    const bool automatic = st.value("workspace/auto", false).toBool() && tabBar->count() > 0 && !gTransferRunning.load();
    if (automatic) { st.setValue("workspace/autoName", workspaceName()); storeWorkspace(workspaceName(), st.value("workspace/autoPasswords", false).toBool()); }
    st.setValue("workspace/openAtStart", automatic);
    keepPaths();
    for (int i = 0; i < tabBar->count(); ++i) rememberDirs(i);
    return true;
  };
  // Quit of the application (Cmd+Q, the Dock) closes the window in front first: the one of a running command or operation would take that as
  // its Cancel, and nobody would be asked.
  struct QuitGuard : QObject
  {
    std::function<bool()> canClose; bool asking = false;
    bool eventFilter(QObject * o, QEvent * ev) override
    {
      if (ev->type() != QEvent::Quit || o != QCoreApplication::instance() || leaving || !(console::running() || opwindow::running())) return false;
      ev->ignore();
      if (!asking) { asking = true; QTimer::singleShot(0, this, [this] { if (console::running() || opwindow::running()) canClose(); asking = false; }); }
      return true;
    }
  };
  auto * quitGuard = new QuitGuard; quitGuard->setParent(&window); quitGuard->canClose = closeGuard->canClose; app.installEventFilter(quitGuard);
  window.installEventFilter(closeGuard);
  // The system changes between light and dark while the application runs, or Preferences do
  struct ColorGuard : QObject
  {
    std::function<void()> changed;
    bool eventFilter(QObject *, QEvent * ev) override
    { if (ev->type() == QEvent::ApplicationPaletteChange) QTimer::singleShot(0, this, [this] { changed(); }); return false; }
  };
  auto * colorGuard = new ColorGuard; colorGuard->setParent(&window);
  colorGuard->changed = [&] { theme::renew(); for (int r = 0; r < queueModel->rowCount(); ++r) showProgress(queueModel->item(r, 0)); };
  window.installEventFilter(colorGuard);
  QObject::connect(&app, &QApplication::aboutToQuit, [] { fileclipboard::clear(); removePrivateTemp(); });

  // Persist window geometry + splitter on quit.
  QObject::connect(&app, &QApplication::aboutToQuit, [&]{
    QSettings s;
    s.setValue(winKey + "geometry", window.saveGeometry());
    if (explorer) s.setValue(winKey + "tree", right->splitter()->saveState()); else s.setValue("win/splitter", splitter->saveState());
  });

  engine::logLine("[ui] " + engine::banner());
  if (!explorer) window.statusBar()->showMessage(T("Ready"));
  commandsChanged();              // (again: now every key of the window is known, and an extension does not take one)
  minimizer::install(&window);
  window.show();
  secrets::startup(&window);   // passwords saved as typed -> into the keychain
  if (!presetProblems.isEmpty())
  {
    for (const QString & p : presetProblems) log(p);
    appWarning(&window, T("Transfer settings"), T("%1\n\nCheck Preferences > Transfer before you transfer files.", presetProblems.join("\n\n")));
  }

  // Dev affordances (scripted runs).
  auto optionsFromEnv = [&](engine::ConnectOptions & o) {
    QStringList p = qEnvironmentVariable("WINSCP_AUTOCONNECT").split(':');
    o.host = s8(p.value(0)); o.port = p.value(1).toInt(); o.user = s8(p.value(2)); o.password = s8(p.value(3));
    QString pr = p.value(4);
    o.protocol = pr=="scp"?engine::Protocol::Scp : pr=="dav"?engine::Protocol::WebDav
               : pr=="s3"?engine::Protocol::S3 : pr=="rclone"?engine::Protocol::Rclone : pr=="ftp"?engine::Protocol::Ftp : engine::Protocol::Sftp;
    o.keyFile = s8(p.value(5));
    QStringList t = qEnvironmentVariable("WINSCP_AC_TUNNEL").split(':', Qt::SkipEmptyParts);
    if (t.size() >= 3) { o.tunnel = true; o.tunnelHost = s8(t[0]); o.tunnelPort = t[1].toInt(); o.tunnelUser = s8(t[2]);
                         o.tunnelPassword = s8(t.value(3)); o.tunnelKeyFile = s8(t.value(4)); }
    QStringList x = qEnvironmentVariable("WINSCP_AC_PROXY").split(':', Qt::SkipEmptyParts);
    if (x.size() >= 3) { o.proxyMethod = x[0].startsWith("ftp") ? engine::kFtpProxy + x[0].mid(3).toInt() : x[0]=="socks4" ? 1 : x[0]=="socks5" ? 2 : x[0]=="telnet" ? 4 : 3; o.proxyHost = s8(x[1]); o.proxyPort = x[2].toInt();
                         o.proxyUser = s8(x.value(3)); o.proxyPassword = s8(x.value(4)); }
    if (!qEnvironmentVariableIsEmpty("WINSCP_AC_TLS")) { o.tls = true; o.ftpExplicitTls = qEnvironmentVariable("WINSCP_AC_TLS") != "implicit"; }
    if (qEnvironmentVariable("WINSCP_AC_PASSIVE") == "0") o.ftpPassive = false;
    if (qEnvironmentVariable("WINSCP_AC_CRLF") == "1") o.serverCrLf = true;
    if (!qEnvironmentVariableIsEmpty("WINSCP_AC_UTF8")) o.utf8Names = qEnvironmentVariable("WINSCP_AC_UTF8") == "on" ? 1 : 2;
    // WINSCP_AC_OPTIONS=<key>=<value>;...: options of Advanced Site Settings; s3Token besides them
    for (const QString & kv : qEnvironmentVariable("WINSCP_AC_OPTIONS").split(';', Qt::SkipEmptyParts))
    {
      const QString k = kv.section('=', 0, 0), v = kv.section('=', 1);
      if (k == "s3Token") o.s3Token = s8(v);
      else if (k == "certPass") o.certPass = s8(v);
      else if (!engine::setSiteOption(o, s8(k), s8(v))) fprintf(stderr, "no site option %s\n", k.toUtf8().constData());
    }
    // WINSCP_AC_TIMEOUT=<s>, WINSCP_AC_PING=<type>:<interval> (SSH 0 off / 1 null packets / 2 dummy commands; FTP 0/1/2)
    if (!qEnvironmentVariableIsEmpty("WINSCP_AC_TIMEOUT")) o.timeout = qEnvironmentVariableIntValue("WINSCP_AC_TIMEOUT");
    if (!qEnvironmentVariableIsEmpty("WINSCP_AC_PING"))
    {
      const QStringList p = qEnvironmentVariable("WINSCP_AC_PING").split(':');
      o.pingType = o.ftpPingType = p.value(0).toInt();
      o.pingInterval = o.ftpPingInterval = p.value(1, "30").toInt();
    }
  };
  auto autoConnectFromEnv = [&] {
      // WINSCP_AUTOCONNECT=host:port:user:pass:proto[:keyfile]; optional WINSCP_AC_TUNNEL=host:port:user:pass[:keyfile]
      // and WINSCP_AC_PROXY=socks4|socks5|http:host:port[:user:pass]. WINSCP_AUTOCONNECT_SITE=<name>
      // connects with a saved site instead (exercises the Login dialog's stored settings).
      QString ac = qEnvironmentVariable("WINSCP_AUTOCONNECT");
      QString acSite = qEnvironmentVariable("WINSCP_AUTOCONNECT_SITE");
      if (!ac.isEmpty() || !acSite.isEmpty()) {
        engine::ConnectOptions o;
        bool have = true;
        if (!acSite.isEmpty()) {
          have = loadSite(acSite, o);
          if (!have) { window.statusBar()->showMessage(T("Connect failed: no saved site named %1", acSite));
                       fprintf(stderr, "[autoconnect] no saved site named %s\n", acSite.toUtf8().constData()); }
        } else optionsFromEnv(o);
        engine::ConnectResult r;
        if (have) r = connectShowing(o, false);
        if (have && r.ok) { sessionOpened(o, r);
          if (!qEnvironmentVariable("WINSCP_DEMO").isEmpty()) {   // marketing screenshot: generic dirs
            left->navigate("/tmp/freescp-demo");
            right->navigate("/config/demo");
          }
          // exercise the BACKGROUND transfer queue end-to-end (multi-file, on the worker thread)
          QString xf = qEnvironmentVariable("WINSCP_AUTOXFER");
          if (!xf.isEmpty()) {
            QDir().mkpath("/tmp/dlq"); left->navigate("/tmp/dlq");
            startTransfer(right, left, xf.split(','), false);
          }
        }
        else if (have)   // make a failed auto-connect visible in the render (verifies the error text the user would see)
        { window.statusBar()->showMessage(T("Connect failed: %1", QString::fromUtf8(r.error.c_str())));
          fprintf(stderr, "[autoconnect] failed: %s\n", r.error.c_str()); }
      }
  };

  // WINSCP_UITEST="cmd;cmd;..." drives the UI without a human, after the optional auto-connect.
  // Commands are registered in uiCmd by the features they exercise; the generic ones are below.
  // Arguments are separated by '|'. Each command runs to completion before the next starts.
  static bool uiStop = false;              // see "go"
  uiCmd["wait"] = [&](const QStringList & a) { QEventLoop l; QTimer::singleShot(a.value(0).toInt(), &l, &QEventLoop::quit); l.exec(); };
  // until|<ms>|<text>[|<text>...] : until the output of this run (a file) contains one of them, however long ago it was said, or the status bar
  // has said it (each message counts once); <ms> at the most.
  // Instead of a "wait" that has to be long enough for the slowest computer.
  auto barSaid = std::make_shared<QStringList>();
  QObject::connect(window.statusBar(), &QStatusBar::messageChanged, &window, [barSaid](const QString & s) { if (!s.isEmpty()) *barSaid << s; });
  uiCmd["until"] = [&, barSaid](const QStringList & a) {
    char path[1024] = "";
#ifdef __APPLE__
    if (fcntl(2, F_GETPATH, path) != 0) *path = 0;
#else
    if (const ssize_t n = readlink("/proc/self/fd/2", path, sizeof(path) - 1); n > 0) path[n] = 0;
#endif
    const auto said = [&] {
      for (int i = 0; i < barSaid->size(); ++i) for (const QString & x : a.mid(1)) if (barSaid->at(i).contains(x)) { barSaid->erase(barSaid->begin(), barSaid->begin() + i + 1); return true; }
      QFile f(QString::fromUtf8(path)); if (!f.open(QIODevice::ReadOnly)) return false;
      for (const QByteArray & line : f.readAll().split('\n')) if (!line.startsWith("[uitest]"))
        for (const QString & x : a.mid(1)) if (line.contains(x.toUtf8())) return true;
      return false; };
    QElapsedTimer t; t.start(); bool there = false;
    fflush(stdout);
    while (!(there = said()) && t.elapsed() < a.value(0).toInt()) { QEventLoop l; QTimer::singleShot(30, &l, &QEventLoop::quit); l.exec(); }
    if (!there) fprintf(stderr, "[until] not said in %s ms\n", a.value(0).toUtf8().constData());
  };
  uiCmd["waitidle"] = [&](const QStringList &) {   // until the background transfer batch has finished
    QEventLoop l; QTimer tm; QObject::connect(&tm, &QTimer::timeout, [&]{ if (!gTransferRunning.load() && !engine::queueBusy() && erasing.empty() && batches.isEmpty() && exportsWaiting.isEmpty()) l.quit(); });
    tm.start(50); l.exec();
    QEventLoop l2; QTimer::singleShot(150, &l2, &QEventLoop::quit); l2.exec();   // let the queued completion handlers run
  };
  uiCmd["shot"] = [&](const QStringList & a) { window.grab().save(a.value(0)); };
  std::function<QString(QMenu *)> menuText = [&](QMenu * m) {      // "*" = marked, "-" = disabled
    emit m->aboutToShow();
    QStringList out;
    for (QAction * x : m->actions()) if (!x->isSeparator())
      out << (x->isEnabled() ? "" : "-") + QString(x->isChecked() ? "*" : "") + QString(x->text()).section('\t', 0, 0).remove('&').remove(QChar(0x2026)) + (x->menu() ? "(" + menuText(x->menu()) + ")" : QString());
    return out.join(", ");
  };
  // bars : the toolbars, their buttons as they can be seen ("-" = disabled)   bar|<toolbar>|0 / 1   barbutton|<toolbar>|<button>|0 / 1   barmenu|left / right : the menu of a panel's toolbar
  uiCmd["bars"] = [&, refreshButtons](const QStringList &) { refreshButtons(); fprintf(stdout, "[bars] %s\n[barsend]\n", bars.describe().toUtf8().constData()); fflush(stdout); };
  uiCmd["bar"] = [&](const QStringList & a) { bars.setShown(a.value(0), a.value(1) != "0"); };
  uiCmd["barbutton"] = [&](const QStringList & a) { bars.setButtonShown(a.value(0), a.value(1), a.value(2) != "0"); };
  // bardrag|<toolbar>|before / after / above / below|<toolbar>, |dock|top / bottom, |away, |escape|<toolbar> : with the mouse   barlayout : where they are   barlock|0 / 1
  uiCmd["bardrag"] = [&](const QStringList & a) { if (!bars.dragScripted(a.value(0), a.value(1), a.value(2))) fprintf(stdout, "[bardrag] %s: no\n", a.join("|").toUtf8().constData()); fflush(stdout); QApplication::processEvents(); };
  uiCmd["barlayout"] = [&](const QStringList &) { QApplication::processEvents(); fprintf(stdout, "[barlayout] %s\n", bars.describeLayout().toUtf8().constData()); fflush(stdout); };
  // opendirmenu|left / right[|<entry>] : what is below the button "Open Directory/Bookmark" of that panel   renamefield|<side>|<name> : what is selected in it
  uiCmd["opendirmenu"] = [&](const QStringList & a) {
    for (const FilePanel::Tool & t : (a.value(0) == "left" ? left : right)->navigationTools())
      if (auto * b = qobject_cast<QToolButton *>(t.widget); t.name == "OpenDirectory" && b != nullptr && b->menu() != nullptr)
      {
        fprintf(stdout, "[opendirmenu] %s\n", menuText(b->menu()).toUtf8().constData()); fflush(stdout);
        for (QAction * x : b->menu()->actions()) if (a.size() > 1 && isCalled(x->text(), a[1])) { x->trigger(); return; }
      }
  };
  uiCmd["renamefield"] = [&](const QStringList & a) {
    FilePanel * p = a.value(0) == "left" ? left : right; p->startRename(a.value(1)); const auto fields = p->findChildren<QLineEdit *>("rename"); const auto * e = fields.isEmpty() ? nullptr : fields.last();
    fprintf(stdout, "[renamefield] <%s>\n", e != nullptr ? e->selectedText().toUtf8().constData() : "none"); fflush(stdout); p->endRename(false); };
  uiCmd["tempobsolete"] = [&](const QStringList &) { fprintf(stdout, "[tempobsolete] <%s>\n", tempdirs::obsolete().join(" , ").toUtf8().constData()); fflush(stdout); };
  uiCmd["barlock"] = [&](const QStringList & a) { bars.setLocked(a.value(0) != "0"); };
  // barmenu|<text of a button> : the context menu of the toolbar it is in
  uiCmd["barmenu"] = [&](const QStringList & a) {
    QWidget * row = nullptr;
    for (QToolBar * t : window.findChildren<QToolBar *>()) for (QAction * x : t->actions()) if (!t->isHidden() && isCalled(x->text(), a.value(0))) row = t;
    if (a.value(0) == "left" || a.value(0) == "right") row = bars.widgetOf(a[0] + "/file");
    if (row == nullptr) { fprintf(stdout, "[barmenu] no\n"); fflush(stdout); return; }
    QMenu m; bars.fillContextMenu(&m, row); fprintf(stdout, "[barmenu] %s\n", menuText(&m).toUtf8().constData()); fflush(stdout);
  };
  // barpress|<text of the button> : one of the toolbars' (not of the panels')
  uiCmd["barpress"] = [&, refreshButtons](const QStringList & a) {
    refreshButtons();
    for (QToolBar * t : window.findChildren<QToolBar *>()) for (QAction * x : t->actions())
      if (!t->isHidden() && x->isVisible() && isCalled(x->text(), a.value(0)))
      { fprintf(stdout, "[barpress] %s %s\n", a.value(0).toUtf8().constData(), x->isEnabled() ? "pressed" : "disabled"); fflush(stdout); if (x->isEnabled()) x->trigger(); return; }
    fprintf(stdout, "[barpress] %s not there\n", a.value(0).toUtf8().constData()); fflush(stdout);
  };
  // tree|<side>[|click / open / close / drop / slowclick / doubleclick|<directory>][|type / escape|<name>]   address[|<typed, with Enter>]
  uiCmd["tree"] = [&](const QStringList & a) {
    FilePanel * pn = a.value(0) == "left" ? left : right;
    if (a.size() > 1 && !pn->testTree(a.value(1), a.value(2))) fprintf(stdout, "[tree] %s %s: no\n", a.value(1).toUtf8().constData(), a.value(2).toUtf8().constData());
    QApplication::processEvents();
    fprintf(stdout, "[tree %s] %s\n", a.value(0).toUtf8().constData(), pn->treeVisible() ? pn->dumpTree().join(";").toUtf8().constData() : "hidden"); fflush(stdout);
  };
  uiCmd["address"] = [&](const QStringList & a) {
    QLineEdit * e = right->addressBox()->lineEdit();
    if (e != nullptr && !a.isEmpty()) { e->setFocus(); e->setText(a[0]); QKeyEvent k(QEvent::KeyPress, Qt::Key_Return, Qt::NoModifier); QApplication::sendEvent(e, &k); }
    fprintf(stdout, "[address] <%s> panel=<%s>\n", e != nullptr ? e->text().toUtf8().constData() : "", right->path().toUtf8().constData()); fflush(stdout);
  };
  // press|<keys> : as on the keyboard, through the shortcuts   clashes : keys and mnemonics used twice
  uiCmd["press"] = [&](const QStringList & a) {
    const QKeySequence k(a.value(0)); int hits = 0;
    QAction * last = nullptr;
    for (QAction * x : window.findChildren<QAction *>()) if (x->isEnabled() && x->shortcuts().contains(k)) { ++hits; last = x; }
    fprintf(stdout, "[press] %s %d\n", a.value(0).toUtf8().constData(), hits); fflush(stdout);
    if (hits == 1) last->trigger();             // (two: Qt runs neither)
  };
  uiCmd["clashes"] = [&](const QStringList &) {
    QHash<QString, int> keys; QStringList twice;
    for (QAction * x : window.findChildren<QAction *>()) for (const QKeySequence & k : x->shortcuts()) if (!k.isEmpty() && ++keys[k.toString(QKeySequence::PortableText)] == 2) twice << k.toString(QKeySequence::PortableText);
    QStringList same;
    std::function<void(const QString &, const QList<QAction *> &)> walk = [&](const QString & where, const QList<QAction *> & list) {
      QHash<QChar, QString> seen;
      for (QAction * x : list)
      {
        const QString t = x->text(); const int at = QString(t).replace("&&", "  ").indexOf('&');
        if (at >= 0) { const QChar c = t[at + 1].toUpper(); if (seen.contains(c)) same << where + ": " + seen[c] + " / " + t.section('\t', 0, 0); else seen.insert(c, t.section('\t', 0, 0)); }
        if (x->menu() != nullptr && where.count('>') < 2) { emit x->menu()->aboutToShow(); mnemonics::resolve(x->menu()->actions()); walk(where + ">" + QString(t).remove('&'), x->menu()->actions()); }
      }
    };
    mnemonics::resolve(window.menuBar()->actions()); walk("", window.menuBar()->actions());
    fprintf(stdout, "[clashes] keys=<%s>\n[clashes] mnemonics=<%s>\n", twice.join(" ").toUtf8().constData(), same.join(" ; ").toUtf8().constData()); fflush(stdout);
  };
  uiCmd["cutoff"] = [&](const QStringList &) { fprintf(stdout, "[cutoff] window <%s>\n", cutOffTexts(&window).join(" ; ").toUtf8().constData()); fflush(stdout); };       // texts that do not fit
  // resize|<width>|<height> : the main window (0|0 = as small as it goes)
  uiCmd["resize"] = [&](const QStringList & a) { window.resize(a.value(0).toInt(), a.value(1).toInt()); QApplication::processEvents(); fprintf(stdout, "[resize] %dx%d\n", window.width(), window.height()); fflush(stdout); };
  // endurance|<transfer ms>|<idle ms>|<stall ms>|<keep reconnecting ms> : Preferences > Endurance (not saved); without arguments: prints it
  uiCmd["endurance"] = [&](const QStringList & a) {
    if (a.isEmpty())
    {
      fprintf(stdout, "[endurance] transfer=%d idle=%d stall=%d keep=%d\n", gEndurance.reopenAuto, gReopenAutoIdleMs, gEndurance.reopenAutoStall, gReopenTimeoutMs);
      fflush(stdout); return;
    }
    gEndurance.reopenAuto = a.value(0).toInt(); gReopenAutoIdleMs = a.value(1).toInt();
    gEndurance.reopenAutoStall = a.value(2).toInt(); gReopenTimeoutMs = a.value(3).toInt();
    gEndurance.reopenTimeout = gReopenTimeoutMs; engine::setEndurance(gEndurance);
  };
  // editors : prints the editor list; editoradd : the Add Editor dialog (inserted at the top, as with
  // the first editor selected), saved
  uiCmd["editors"] = [&](const QStringList &) {
    for (const exteditor::Editor & e : gEditors)
      fprintf(stdout, "[editors] kind=%d command=<%s> mask=<%s>%s\n", e.kind, e.command.c_str(), e.mask.c_str(), e.text ? " text" : "");
    fflush(stdout);
  };
  uiCmd["editoradd"] = [&](const QStringList &) {
    exteditor::Editor e; e.kind = exteditor::External;
    if (editEditorDialog(&window, e, true)) { gEditors.insert(gEditors.begin(), e); saveEditors(gEditors); }
  };
  uiCmd["pumpcount"] = [&](const QStringList &) { fprintf(stdout, "[pump] %ld\n", engine::pumpCount()); fflush(stdout); };
  // tiles|key|<key>|... : pressed in the list
  // tiles : how the files stand, the focused one and the marks; tiles|click|<name>[|<name>] : with the mouse, one or from one to the other
  uiCmd["pictures"] = [&](const QStringList & a) {   // pictures|<side>|<n>|<ms> : until so many files have their thumbnail; which ones, and their sizes
    FilePanel * p = a.value(0) == "left" ? left : right; QElapsedTimer t; t.start(); QStringList l;
    while ((l = p->pictures()).size() < a.value(1).toInt() && t.elapsed() < a.value(2).toInt()) QApplication::processEvents(QEventLoop::WaitForMoreEvents, 50);
    fprintf(stdout, "[pictures] %s\n", l.join(" ").toUtf8().constData()); fflush(stdout); };
  uiCmd["chmodfile"] = [&](const QStringList & a) { QFile::setPermissions(a.value(0), QFile::Permissions(0x6644)); };      // chmodfile|<file of the test server> : 644 while the application runs
  uiCmd["viewas"] = [&](const QStringList & a) { (a.value(0) == "left" ? left : right)->setLook(static_cast<FileList::Look>(a.value(1).toInt())); };
  uiCmd["tiles"] = [&](const QStringList & a) {
    auto * v = static_cast<FileList *>(right->view());
    QCoreApplication::sendPostedEvents(); QApplication::processEvents();        // (the layout, and the way to the focused one, come a moment later)
    const auto rectOf = [&](const QString & n) { for (int i = 0; i < v->model()->rowCount(); ++i) if (v->model()->index(i, 0).data().toString() == n) return v->visualRect(v->model()->index(i, 0)); return QRect(); };
    if (a.value(0) == "click")
    {
      const QPoint from = a.size() > 2 ? QPoint(v->viewport()->width() - 2, rectOf(a[1]).center().y()) : rectOf(a[1]).center(), to = rectOf(a.last()).center();
      const auto send = [&](QEvent::Type t, const QPoint & at, Qt::MouseButton b, Qt::MouseButtons bs) { QMouseEvent e(t, at, v->viewport()->mapToGlobal(at), b, bs, Qt::NoModifier); QApplication::sendEvent(v->viewport(), &e); };
      send(QEvent::MouseButtonPress, from, Qt::LeftButton, Qt::LeftButton); if (a.size() > 2) send(QEvent::MouseMove, to, Qt::NoButton, Qt::LeftButton); send(QEvent::MouseButtonRelease, to, Qt::LeftButton, Qt::NoButton);
    }
    if (a.value(0) == "key") for (const QString & k : a.mid(1)) { QKeyEvent e(QEvent::KeyPress, QKeySequence(k)[0].key(), QKeySequence(k)[0].keyboardModifiers()); QApplication::sendEvent(v, &e); }
    QSet<int> xs, ys; for (int i = 0; i < v->model()->rowCount(); ++i) { const QRect r = v->visualRect(v->model()->index(i, 0)); xs << r.left(); ys << r.top(); }
    fprintf(stdout, "[tiles] %d columns=%d lines=%d focused=<%s> marked=<%s> scroll=%d,%d at=%d,%d\n", (int)right->look(), (int)xs.size(), (int)ys.size(), right->focusedName().toUtf8().constData(), right->selectedItems().join(",").toUtf8().constData(),
            v->horizontalScrollBar()->maximum(), v->verticalScrollBar()->maximum(), v->horizontalScrollBar()->value(), v->verticalScrollBar()->value()); fflush(stdout);
  };
  uiCmd["startargs"] = [&](const QStringList &) { runStart(); };      // what the command line says
  // openurl[|<url>] : the URL of the command line, or one from the system (macOS's event); waits until it has been dealt with
  uiCmd["openurl"] = [&](const QStringList & a) {
    if (a.isEmpty()) takeUrl();
    else { QFileOpenEvent ev{ QUrl(a.join("|")) }; QApplication::sendEvent(&app, &ev); }
    QElapsedTimer t; t.start();
    do { QEventLoop l; QTimer::singleShot(50, &l, &QEventLoop::quit); l.exec(); } while (!waitingUrl.isEmpty() && t.elapsed() < 20000);
  };
  // loginurl|<url> : one that comes while the Login dialog is open, as at the start of the application
  uiCmd["loginurl"] = [&](const QStringList & a) {
    QTimer::singleShot(120, &window, [&, a] { QFileOpenEvent ev{ QUrl(a.join("|")) }; QApplication::sendEvent(&app, &ev); });
    doConnect(); uiCmd["openurl"]({});
  };
  uiCmd["login"] = [&](const QStringList &) { doConnect(); };
  uiCmd["changepassword"] = [&](const QStringList &) { doChangePassword(); };
  uiCmd["installkey"] = [&](const QStringList &) { doInstallKey(); };       // (which key: see keytools.cpp)
  uiCmd["tabmenu"] = [&](const QStringList &) {          // what the Tabs menu has for the tab ("-" = disabled)
    QMenu m; fillTabMenu(&m, true); QStringList l; for (QAction * a : m.actions()) if (!a->isSeparator()) l << QString(a->isEnabled() ? "" : "-") + QString(a->text()).remove('&').section('\t', 0, 0);
    fprintf(stdout, "[tabmenu] %s\n", l.join(" , ").toUtf8().constData()); fflush(stdout); };
  uiCmd["labels"] = [&](const QStringList &) {      // labels that would guess whether their text is markup (PlainLabels)
    int n = 0; for (QWidget * w : QApplication::allWidgets()) if (auto * l = qobject_cast<QLabel *>(w); l != nullptr && l->isVisible() && l->textFormat() == Qt::AutoText) ++n;
    fprintf(stdout, "[labels] guessing=%d\n", n); fflush(stdout);
  };
  uiCmd["console"] = [&](const QStringList & a) { openConsole(a.join('|')); };      // console[|command]
  uiCmd["commandline"] = [&](const QStringList & a) { goToCommandLine(); if (a.isEmpty()) return; const bool ok = commandLine->onExecute(a.join('|'), active->isRemote()); fprintf(stdout, "[commandline] ok=%d\n", ok ? 1 : 0); fflush(stdout); };
  uiCmd["terminal"] = [&](const QStringList &) { doOpenTerminal(); };   // offscreen: writes the script, opens nothing
  // connect|host:port:user:pass:proto[|utf8|encrypt=<key>] : open ANOTHER session (a new tab);  tab|<index> : switch;  closetab|<index>
  uiCmd["connect"] = [&](const QStringList & a) {
    QStringList p = a.value(0).split(':');
    engine::ConnectOptions o;
    o.host = s8(p.value(0)); o.port = p.value(1).toInt(); o.user = s8(p.value(2)); o.password = s8(p.value(3));
    QString pr = p.value(4);
    o.protocol = pr=="scp"?engine::Protocol::Scp : pr=="dav"?engine::Protocol::WebDav
               : pr=="s3"?engine::Protocol::S3 : pr=="rclone"?engine::Protocol::Rclone : pr=="ftp"?engine::Protocol::Ftp : engine::Protocol::Sftp;
    if (a.value(1) == "utf8") o.utf8Names = 1;
    if (!qEnvironmentVariableIsEmpty("WINSCP_AC_TIMEOUT")) o.timeout = qEnvironmentVariableIntValue("WINSCP_AC_TIMEOUT");
    if (a.value(1).startsWith("encrypt=")) { o.encryptFiles = true; o.encryptKey = s8(a.value(1).mid(8)); }
    connectWith(o);
  };
  uiCmd["tab"] = [&](const QStringList & a) { tabBar->setCurrentIndex(a.value(0).toInt()); };
  uiCmd["closetab"] = [&](const QStringList & a) { closeTab(a.value(0).toInt()); };
  uiCmd["tabs"] = [&](const QStringList &) {
    QString lost;
    for (int i = 0; i < tabBar->count(); ++i) if (lostTabs.contains(tabId(i))) lost += QString(lost.isEmpty() ? "%1" : ",%1").arg(i);
    fprintf(stdout, "[tabs] count=%d current=%d engine-active=%d lost=<%s>\n", tabBar->count(), tabBar->currentIndex(), engine::activeSession(), lost.toUtf8().constData()); fflush(stdout);
  };
  uiCmd["find"] = [&](const QStringList & a) {          // find|left|*.txt
    (a.value(0) == "right" ? right : left)->onActivated(); doFind(a.value(1, "*"));
  };
  uiCmd["dirsizes"] = [&](const QStringList & a) { (a.value(0) == "right" ? right : left)->onActivated(); doCalcSizes(); };
  uiCmd["comparedirs"] = [&](const QStringList & a) {   // comparedirs[|time|size]
    if (a.size() >= 1 && !a.value(0).isEmpty()) { gCompareByTime = a.contains("time"); gCompareBySize = a.contains("size"); }
    doCompareDirs();
  };
  uiCmd["comparefiles"] = [&](const QStringList & a) {  // comparefiles|left  (uses that panel's selection)
    (a.value(0) == "right" ? right : left)->onActivated();
    QString r = doCompareFiles();
    fprintf(stdout, "[compare] %s\n", r.toUtf8().constData()); fflush(stdout);
  };
  uiCmd["checkupdate"] = [&](const QStringList &) { updates::check(&window, true); };   // Help > Check for Updates
  uiCmd["prefs"] = [&](const QStringList &) { if (actPrefs) actPrefs->trigger(); };
  // the dialog, on the default settings (render / accept)
  // searchpage|<text> : Preferences: the search box with real keys - Enter opens the first result, Escape ends the search
  uiCmd["searchpage"] = [&](const QStringList & a) {
    QTimer::singleShot(80, &window, [&, a] {
      QWidget * d = QApplication::activeModalWidget();
      auto * box = d ? d->findChild<QLineEdit *>("search") : nullptr;
      if (box == nullptr) return;
      auto press = [&](int key) { QPointer<QWidget> alive = d; QKeyEvent o(QEvent::ShortcutOverride, key, Qt::NoModifier), e(QEvent::KeyPress, key, Qt::NoModifier);
                                  QApplication::sendEvent(box, &o); QApplication::sendEvent(box, &e); return alive && alive->isVisible() ? "open" : "closed"; };
      box->setText(a.value(0));
      const char * enter = press(Qt::Key_Return), * escape = press(Qt::Key_Escape);
      fprintf(stdout, "[searchpage] enter: %s escape: %s text=<%s>\n", enter, escape, box->text().toUtf8().constData()); fflush(stdout);
    });
    showPreferences();
  };
  uiCmd["xfersettings"] = [&](const QStringList &) { engine::TransferSettings x = presets::store().standard; if (showTransferSettingsDialog(&window, x)) setDefaultTransferSettings(x); };
  // preset|<name> : chosen in the toolbar's list ("Default", names without '&')
  uiCmd["preset"] = [&](const QStringList & a) {
    presets::fillToolbarMenu(xferMenu);
    if (auto * x = xferMenu->findChild<QAction *>("preset:" + a.value(0))) x->trigger();
    else { fprintf(stdout, "[preset] no preset %s\n", a.value(0).toUtf8().constData()); fflush(stdout); }
  };
  // presets : the one in use, what the list offers ("*" = marked), the rules, how things are transferred now
  uiCmd["presets"] = [&](const QStringList &) {
    presets::fillToolbarMenu(xferMenu);
    QStringList menu, rules;
    for (QAction * x : xferMenu->actions()) if (!x->text().isEmpty()) menu << (x->isChecked() ? "*" : "") + QString(x->text()).remove('&').remove(QChar(0x2026));
    for (const engine::TransferPreset & p : presets::store().list) if (p.hasRule) rules << presets::plainName(u8(p.name)) + "(" + u8(engine::transferRuleInfo(p.rule, "; ")) + ")";
    fprintf(stdout, "[presets] current=<%s> shown=<%s> menu=%s rules=%s settings=<%s>\n", presets::plainName(presets::current()).toUtf8().constData(), xferList->currentText().toUtf8().constData(),
            menu.join(" , ").toUtf8().constData(), rules.join(" , ").toUtf8().constData(), transferSummary(engine::transferSettings()).toUtf8().constData());
    fflush(stdout);
  };
  uiCmd["presetshot"] = [&](const QStringList & a) { xferList->showPopup(); QApplication::processEvents(); xferMenu->grab().save(a.value(0)); xferMenu->close(); };
  uiCmd["configurepresets"] = [&](const QStringList &) { presets::configure(&window); };
  uiCmd["printxfer"] = [&](const QStringList &) {
    fprintf(stdout, "[xfer] %s\n", transferSummary(engine::transferSettings()).toUtf8().constData()); fflush(stdout);
  };
  uiCmd["setxfer"] = [&](const QStringList & a) {   // setxfer|mode=text|speed=300|... (persisted, like the dialog)
    engine::TransferSettings x = presets::store().standard;
    for (const QString & kv : a) {
      const QString k = kv.section('=', 0, 0), v = kv.section('=', 1);
      if (k == "mode") x.mode = v == "text" ? 1 : v == "auto" ? 2 : 0;
      else if (k == "textmask") x.textMask = s8(v);
      else if (k == "time") x.preserveTime = v != "0";
      else if (k == "rights") { x.setRights = !v.isEmpty(); if (!v.isEmpty()) x.rightsOctal = s8(v); }
      else if (k == "case") x.fileNameCase = v == "upper" ? 1 : v == "lower" ? 2 : 0;
      else if (k == "resume") x.resume = v == "on" ? 0 : v == "off" ? 2 : 1;
      else if (k == "threshold") x.resumeThresholdKB = v.toLongLong();
      else if (k == "speed") x.speedLimitKB = v.toInt();
      else if (k == "mask") x.fileMask = s8(QString(v).replace('^', '|'));
      else if (k == "newer") x.newerOnly = v != "0";
      else if (k == "hidden") x.excludeHidden = v == "exclude";
      else if (k == "encrypt") x.encryptNewFiles = v != "0";
      else if (k == "emptydirs") x.excludeEmptyDirs = v == "exclude";
      else if (k == "defaults") x = engine::TransferSettings();
    }
    QString err;
    if (!validateTransferSettings(x, &err)) { fprintf(stderr, "[uitest] invalid transfer settings: %s\n", err.toUtf8().constData()); return; }
    setDefaultTransferSettings(x);
  };
  // xfer|right|left : transfer the source panel's selection to the other panel (no dialog)
  uiCmd["xfer"] = [&](const QStringList & a) {
    FilePanel * from = (a.value(0) == "right" ? right : left), * to = (from == right ? left : right);
    startTransfer(from, to, from->selectedItems(), false);
  };
  uiCmd["localtab"] = [&, newLocalTab](const QStringList &) { newLocalTab(); };
  uiCmd["sync"] = [&](const QStringList & a) { (a.value(0) == "right" ? right : left)->onActivated(); doSync(); };
  uiCmd["drop"] = [&](const QStringList & a) {     // drop|<from>|<to>|<folder> : the selection dropped on a folder of the list ("" = beside)
    FilePanel * to = (a.value(1) == "right" ? right : left);
    to->testDrop(a.value(0) == "right" ? right : left, a.value(2));
  };
  uiCmd["stopwindow"] = [&](const QStringList & a) {  // stopwindow[|<ms>] : after that time, Cancel in the progress window of the next operation, as soon as it is there
    auto * t = new QTimer(&window);
    QObject::connect(t, &QTimer::timeout, &window, [t] {
      for (QWidget * w : QApplication::topLevelWidgets())
        if (auto * b = w->findChild<QPushButton *>("operationCancel"); b != nullptr && b->isVisible())
        { t->stop(); t->deleteLater(); fprintf(stdout, "[stopwindow] %s\n", w->windowTitle().toUtf8().constData()); fflush(stdout); b->click(); return; }
    });
    QTimer::singleShot(a.value(0).toInt(), t, [t] { t->start(50); });
  };
  uiCmd["opbutton"] = [&](const QStringList & a) {   // opbutton|<Minimize, Background>[|<which of Once Finished>] : pressed in the progress window of the next operation, as soon as it is there
    auto * t = new QTimer(&window);
    QObject::connect(t, &QTimer::timeout, &window, [t, a] {
      for (QWidget * w : QApplication::topLevelWidgets())
        if (auto * c = w->findChild<QPushButton *>("operationCancel"); c != nullptr && c->isVisible())
        {
          t->stop(); t->deleteLater(); w = c->window();          // (the main window has it among its children, too)
          QStringList there; for (const char * n : { "operationMinimize", "operationBackground", "operationOnce" }) if (w->findChild<QPushButton *>(n)) there << QString(n).mid(9);
          fprintf(stdout, "[opbutton] %s: %s\n", w->windowTitle().toUtf8().constData(), there.join(",").toUtf8().constData()); fflush(stdout);
          if (const QString shots = qEnvironmentVariable("WINSCP_DIALOG_SHOTS"); !shots.isEmpty()) w->grab().save(shots + "/operation.png");
          if (auto * once = w->findChild<QPushButton *>("operationOnce"); once && !a.value(1).isEmpty()) once->menu()->actions().value(a.value(1).toInt())->trigger();
          if (auto * b = w->findChild<QPushButton *>("operation" + a.value(0)); b && !a.value(0).isEmpty()) b->click();
          return;
        }
    });
    t->start(20);
  };
  uiCmd["quitevent"] = [&](const QStringList &) { QEvent e(QEvent::Quit); e.setAccepted(true); QCoreApplication::sendEvent(&app, &e); fprintf(stdout, "[quitevent] accepted=%d visible=%d\n", e.isAccepted() ? 1 : 0, window.isVisible() ? 1 : 0); fflush(stdout); };   // Quit of the system's menu
  uiCmd["restore"] = [&](const QStringList &) { minimizer::restore(); fprintf(stdout, "[restore] visible=%d minimized=%d\n", window.isVisible() ? 1 : 0, window.isMinimized() ? 1 : 0); fflush(stdout); };
  uiCmd["minimize"] = [&](const QStringList &) { window.showMinimized(); QElapsedTimer t; t.start(); while (t.elapsed() < 2000 && (gUi.minimizeToTray ? window.isVisible() : !minimizer::minimized())) QApplication::processEvents(QEventLoop::WaitForMoreEvents, 20);
    fprintf(stdout, "[minimize] visible=%d minimized=%d\n", window.isVisible() ? 1 : 0, minimizer::minimized() ? 1 : 0); fflush(stdout); };
  uiCmd["untilsaid"] = [&](const QStringList & a) {   // untilsaid|<text>|<ms> : until the status bar says it
    QElapsedTimer t; t.start(); bool there = false;
    while (!(there = window.statusBar()->currentMessage().contains(a.value(0))) && t.elapsed() < a.value(1).toInt()) QApplication::processEvents(QEventLoop::WaitForMoreEvents, 50);
    fprintf(stdout, "[untilsaid] %s\n", there ? "said" : "not said"); fflush(stdout); };
  uiCmd["keepminimize"] = [&](const QStringList & a) {   // keepminimize[|tray] : Minimize in Keep Remote Directory up to Date, as soon as it watches
    auto * t = new QTimer(&window);
    QObject::connect(t, &QTimer::timeout, &window, [&, t, a] {
      for (QPushButton * b : window.findChildren<QPushButton *>("minimize"))
        if (b->isVisible())
        {
          t->stop(); t->deleteLater(); fprintf(stdout, "[keepminimize] menu=%d\n", b->menu() ? (int)b->menu()->actions().size() : 0); fflush(stdout);
          if (b->menu()) b->menu()->actions().value(a.value(0) == "tray" ? 1 : 0)->trigger(); else b->click();
          return;
        }
    });
    t->start(20);
  };
  uiCmd["untilname"] = [&](const QStringList & a) {   // untilname|<side>|<name>|<ms> : until the panel shows it by itself
    QElapsedTimer t; t.start(); FilePanel * p = a.value(0) == "right" ? right : left; bool there = false;
    while (!(there = p->contains(a.value(1))) && t.elapsed() < a.value(2).toInt()) QApplication::processEvents(QEventLoop::WaitForMoreEvents, 50);
    fprintf(stdout, "[untilname] %s\n", there ? "found" : "not there"); fflush(stdout); };
  uiCmd["droptab"] = [&](const QStringList & a) {  // droptab|<index>[|left | |<path>...] : the remote (left: local) panel's selection, or files of another application, dropped on a tab, with the events of a real drag
    const int tab = a.value(0).toInt(); const QPoint at = tab < tabBar->count() ? tabBar->tabRect(tab).center() : QPoint(-5, -5);
    QMimeData m; FilePanel::s_dragSource = a.size() > 2 ? nullptr : a.value(1) == "left" ? left : right;
    QList<QUrl> urls; for (const QString & f : a.mid(2)) urls << QUrl::fromLocalFile(f); if (!urls.isEmpty()) m.setUrls(urls);
    QDragEnterEvent enter(at, Qt::CopyAction, &m, Qt::LeftButton, Qt::NoModifier); QApplication::sendEvent(tabBar, &enter);
    QDragMoveEvent over(at, Qt::CopyAction, &m, Qt::LeftButton, Qt::NoModifier); QApplication::sendEvent(tabBar, &over);
    fprintf(stdout, "[droptab] %s\n", over.isAccepted() ? "accepted" : "refused"); fflush(stdout);
    if (over.isAccepted()) { QDropEvent drop(at, Qt::CopyAction, &m, Qt::LeftButton, Qt::NoModifier); QApplication::sendEvent(tabBar, &drop); }
    FilePanel::s_dragSource = nullptr;
    QApplication::processEvents();
  };
  uiCmd["dropmark"] = [&](const QStringList & a) { (a.value(0) == "right" ? right : left)->testMark(a.value(1)); };
  uiCmd["dropurl"] = [&](const QStringList & a) { importFiles(a.value(0) == "right" ? right : left, { a.value(1) }, a.value(2)); };
  uiCmd["copy"] = [&](const QStringList & a) { (a.value(0) == "right" ? right : left)->onActivated(); doCopy(); };   // F5 with its dialog
  uiCmd["move"] = [&](const QStringList & a) { (a.value(0) == "right" ? right : left)->onActivated(); doMove(); };   // F6 with its dialog
  uiCmd["cancelxfer"] = [&](const QStringList &) { btnCancel->click(); };   // the queue's Cancel button
  // The Login dialog pre-filled from the WINSCP_AUTOCONNECT / WINSCP_AC_* variables; connects if accepted.
  uiCmd["loginpreset"] = [&](const QStringList &) {
    engine::ConnectOptions o; optionsFromEnv(o);
    LoginParams lp = showLoginDialog(&window, &o);
    if (lp.ok) connectWith(lp.o);
  };
  // --- panels: layout, status, filter, selection ---
  auto side = [&](const QString & n) -> FilePanel * { return n == "right" ? right : left; };
  uiCmd["columns"] = [&](const QStringList & a) {     // columns|left : captions + every cell as shown
    fprintf(stdout, "[columns %s]\n", a.value(0).toUtf8().constData());
    for (const QString & line : side(a.value(0))->dumpColumns()) fprintf(stdout, "  %s\n", line.toUtf8().constData());
    fflush(stdout);
  };
  uiCmd["fit"] = [&](const QStringList & a) {         // fit|left : do the columns fit in the panel (no horizontal scrolling)?
    FilePanel * pn = side(a.value(0));
    fprintf(stdout, "[fit %s] window=%d columns=%d viewport=%d overflow=%d\n", a.value(0).toUtf8().constData(),
            window.width(), pn->columnsWidth(), pn->viewportWidth(), pn->horizontalOverflow());
    fflush(stdout);
  };
  uiCmd["status"] = [&](const QStringList & a) {      // status|left : the panel's status line
    FilePanel * pn = side(a.value(0));
    fprintf(stdout, "[status %s] %s || %s\n", a.value(0).toUtf8().constData(), pn->statusText().toUtf8().constData(), pn->statusRightText().toUtf8().constData());
    fflush(stdout);
  };
  uiCmd["mainstatus"] = [&](const QStringList &) {    // the main status bar's session part
    fprintf(stdout, "[mainstatus] protocol='%s' encrypted=%d time='%s'\n", sbProto->text().toUtf8().constData(), sessEncrypted ? 1 : 0, sbTime->text().toUtf8().constData());
    fflush(stdout);
  };
  uiCmd["filter"] = [&](const QStringList & a) {      // filter|left|*.txt  (no mask = remove; "dialog" = through the dialog)
    FilePanel * pn = side(a.value(0)); pn->onActivated();
    if (a.value(1) == "dialog") { doFilter(); return; }
    QString err;
    if (!pn->setFilter(QString(a.value(1)).replace('^', '|'), &err)) { fprintf(stdout, "[filter] invalid: %s\n", err.toUtf8().constData()); fflush(stdout); }
  };
  uiCmd["hidden"] = [&](const QStringList & a) { actHidden->setChecked(a.value(0) != "0"); };   // hidden|0  /  hidden|1
  uiCmd["selectall"] = [&](const QStringList & a) { side(a.value(0))->selectAll(); };
  uiCmd["invert"] = [&](const QStringList & a) { side(a.value(0))->invertSelection(); };
  uiCmd["clearsel"] = [&](const QStringList & a) { side(a.value(0))->clearSelection(); };
  uiCmd["selectmask"] = [&](const QStringList & a) {  // selectmask|left|*.txt|dirs   (mask semantics of the Select dialog)
    FilePanel * pn = side(a.value(0));
    const bool ok = pn->selectByMask(QString(a.value(1)).replace('^', '|'), true, a.value(2) == "dirs");
    if (!ok) { fprintf(stdout, "[selectmask] invalid mask\n"); fflush(stdout); }
  };
  uiCmd["selectdialog"] = [&](const QStringList & a) { side(a.value(0))->onActivated(); doSelectMask(a.value(1) != "unselect"); };
  // --- commands of the panels' menus ---   sortby|left|size[|asc / desc]   columnset|left|ext|1   columnmenu|left|<column>  : what the menus offer
  static const QHash<QString, FilePanel::Column> columnNames { { "name", FilePanel::ColName }, { "ext", FilePanel::ColExt }, { "size", FilePanel::ColSize }, { "type", FilePanel::ColType }, { "changed", FilePanel::ColChanged },
    { "rights", FilePanel::ColRights }, { "owner", FilePanel::ColOwner }, { "group", FilePanel::ColGroup }, { "link", FilePanel::ColLinkTarget } };
  uiCmd["sortby"] = [&](const QStringList & a) {
    const FilePanel::Column c = columnNames.value(a.value(1));
    if (a.size() > 2) side(a.value(0))->setSort(c, a.value(2) != "desc"); else side(a.value(0))->sortBy(c);
  };
  uiCmd["columnset"] = [&](const QStringList & a) { side(a.value(0))->showColumn(columnNames.value(a.value(1)), a.value(2) != "0"); };
  uiCmd["columnmove"] = [&](const QStringList & a) { side(a.value(0))->view()->horizontalHeader()->moveSection(a.value(1).toInt(), a.value(2).toInt()); };   // columnmove|left|<from>|<to>
  uiCmd["columnauto"] = [&](const QStringList & a) { side(a.value(0))->autoSizeColumns(); };
  uiCmd["columnreset"] = [&](const QStringList & a) { side(a.value(0))->resetColumns(); };
  uiCmd["columnwidth"] = [&](const QStringList & a) {     // columnwidth|left|name[|<new>]
    FilePanel * pn = side(a.value(0)); const int i = pn->columnIndex(columnNames.value(a.value(1)));
    if (a.size() > 2) pn->view()->setColumnWidth(i, a.value(2).toInt());
    fprintf(stdout, "[columnwidth %s] %s=%d\n", a.value(0).toUtf8().constData(), a.value(1).toUtf8().constData(), i < 0 ? -1 : pn->view()->columnWidth(i)); fflush(stdout);
  };
  uiCmd["headermenu"] = [&, fillHeaderMenu](const QStringList & a) {
    QMenu m; fillHeaderMenu(&m, side(a.value(0)), a.value(1).toInt()); fprintf(stdout, "[headermenu] %s\n", menuText(&m).toUtf8().constData()); fflush(stdout); };
  // menu|<title, without &>[|<entry>[|<entry of its submenu>]] : what a menu of the menu bar offers; with an entry: chooses it
  uiCmd["menu"] = [&](const QStringList & a) {
    QMenu * m = nullptr;
    for (QAction * x : window.menuBar()->actions()) if (isCalled(x->text(), a.value(0))) m = x->menu();
    if (m != nullptr && a.size() < 2) { fprintf(stdout, "[menu %s] %s\n", a.value(0).toUtf8().constData(), menuText(m).toUtf8().constData()); fflush(stdout); return; }
    QAction * hit = nullptr;
    for (int i = 1; m != nullptr && i < a.size(); ++i)
    {
      emit m->aboutToShow(); hit = nullptr;
      for (QAction * x : m->actions()) if (isCalled(x->text(), a[i])) hit = x;
      m = hit != nullptr ? hit->menu() : nullptr;
    }
    const bool can = hit != nullptr && hit->isEnabled();
    fprintf(stdout, "[menu] %s %s\n", a.join(" > ").toUtf8().constData(), can ? "chosen" : hit ? "disabled" : "not there"); fflush(stdout);
    if (can) hit->trigger();
  };
  uiCmd["menushot"] = [&](const QStringList & a) {        // menushot|<file>|<title>[|<submenu>]
    QMenu * m = nullptr; const QStringList path = a.mid(1);
    QList<QAction *> list = window.menuBar()->actions();
    for (const QString & p : path) { for (QAction * x : list) if (isCalled(x->text(), p)) m = x->menu(); if (m != nullptr) { emit m->aboutToShow(); list = m->actions(); } }
    if (m != nullptr) { m->popup(QPoint(0, 0)); QApplication::processEvents(); m->grab().save(a.value(0)); m->close(); }
  };
  uiCmd["placemenu"] = [&](const QStringList & a) { QMenu m; fillPlaceMenu(&m, side(a.value(0))); fprintf(stdout, "[placemenu] %s\n", menuText(&m).toUtf8().constData()); fflush(stdout); };
  // keys|<side>|<text> : typed in the list ("<tab>", "<backtab>", "<esc>", "<back>"), as real key events
  uiCmd["keys"] = [&](const QStringList & a) {
    FilePanel * pn = side(a.value(0)); pn->view()->setFocus();
    static const QHash<QString, int> special { { "<tab>", Qt::Key_Tab }, { "<backtab>", Qt::Key_Backtab }, { "<esc>", Qt::Key_Escape }, { "<back>", Qt::Key_Backspace }, { "<down>", Qt::Key_Down } };
    QString t = a.value(1);
    while (!t.isEmpty())
    {
      int key = 0; QString text;
      for (auto it = special.constBegin(); it != special.constEnd(); ++it) if (t.startsWith(it.key())) { key = it.value(); t.remove(0, it.key().size()); break; }
      if (key == 0) { text = t.left(1); key = text[0].toUpper().unicode(); t.remove(0, 1); }
      QKeyEvent press(QEvent::KeyPress, key, key == Qt::Key_Backtab ? Qt::ShiftModifier : Qt::NoModifier, text), release(QEvent::KeyRelease, key, Qt::NoModifier, text);
      QApplication::sendEvent(pn->view(), &press); QApplication::sendEvent(pn->view(), &release);
    }
    fprintf(stdout, "[keys] focused=<%s> status=<%s>\n", pn->operandItems().join(",").toUtf8().constData(), pn->searching() ? pn->searchText().toUtf8().constData() : ""); fflush(stdout);
  };
  // --- files and the clipboard ---   clipurls|<path>... : as another application puts files there   cliptext|<text>   clipfiles : what another one is offered
  uiCmd["clipurls"] = [&](const QStringList & a) { auto * m = new QMimeData; QList<QUrl> u; for (const QString & p : a) u << QUrl::fromLocalFile(p); m->setUrls(u); QApplication::clipboard()->setMimeData(m); };
  uiCmd["cliptext"] = [&](const QStringList & a) { QApplication::clipboard()->setText(a.join("|")); };
  uiCmd["clipfiles"] = [&](const QStringList &) {
    QStringList out; const QMimeData * m = QApplication::clipboard()->mimeData();
    if (m != nullptr) for (const QUrl & u : m->urls()) out << u.toLocalFile();
    fprintf(stdout, "[clipfiles] <%s> ours=%d\n", out.join(" , ").toUtf8().constData(), fileclipboard::remote() != nullptr ? 1 : 0); fflush(stdout);
  };
  // go|left|<dir>  go|right|<dir>[|local] : like nav, but the run ends there if the panel does not get to that directory. The right
  // panel has to be the server's unless "local" is said. Without it, a login that failed left both panels in the user's home
  // directory, and the copies and moves that followed were made there.
  uiCmd["go"] = [&](const QStringList & a) {
    FilePanel * pn = side(a.value(0));
    const bool remote = a.value(0) == "right" && a.value(2) != "local";
    if (pn->isRemote() == remote) pn->navigate(a.value(1));
    if (pn->isRemote() == remote && pn->path() == a.value(1)) return;
    fprintf(stdout, "[go] FAILED: the %s panel is not in %s\n", a.value(0).toUtf8().constData(), a.value(1).toUtf8().constData()); fflush(stdout);
    uiStop = true;
  };
  // queuemenu : what the queue's own menu offers at its end   queuefiles : the file list as shown   queueshown   onceempty|<n> : as chosen in the menu
  uiCmd["queuemenu"] = [&](const QStringList &) { QMenu m; fillQueueMenu(&m); fprintf(stdout, "[queuemenu] %s\n", menuText(&m).toUtf8().constData()); fflush(stdout); };
  uiCmd["queuefiles"] = [&, queueFiles, showQueueFiles](const QStringList & a) {
    for (int i = 0; i < queueModel->rowCount(); ++i) if (queueModel->item(i, 0)->data(QNameRole).toString() == a.value(0)) queueView->setCurrentIndex(queueModel->index(i, 0));
    showQueueFiles();
    QStringList out; for (int i = 0; i < queueFiles->topLevelItemCount(); ++i) out << queueFiles->topLevelItem(i)->text(0);
    fprintf(stdout, "[queuefiles] visible=%d <%s>\n", queueFiles->isHidden() ? 0 : 1, out.join(" , ").toUtf8().constData()); fflush(stdout); };
  // queuecolumns[|<column>|<width>]
  uiCmd["queuecolumns"] = [&, queueBar](const QStringList & a) {
    if (a.size() > 1) queueView->setColumnWidth(a[0].toInt(), a[1].toInt());
    QStringList w; for (int i = 0; i < 6; ++i) w << QString::number(queueView->columnWidth(i));
    fprintf(stdout, "[queuecolumns] %s toolbar=%d\n", w.join(",").toUtf8().constData(), queueBar->isHidden() ? 0 : 1); fflush(stdout); };
  uiCmd["queueshown"] = [&](const QStringList &) { fprintf(stdout, "[queueshown] %d\n", queueDock->isHidden() ? 0 : 1); fflush(stdout); };
  uiCmd["profiles"] = [&](const QStringList & a) {    // profiles[|site] : folder/name=local,remote
    QStringList out; for (const locations::Profile & p : locations::profiles(a.value(0) == "site" ? siteKey() : QString())) out << p.folder + "/" + p.name + "=" + p.local + "," + p.remote;
    fprintf(stdout, "[profiles] %s\n", out.join(" ; ").toUtf8().constData()); fflush(stdout); };
  uiCmd["setting"] = [&](const QStringList & a) { QSettings().setValue(a.value(0), a.value(1) == "true" ? QVariant(true) : a.value(1) == "false" ? QVariant(false) : QVariant(a.value(1))); };
  uiCmd["showquery"] = [&](const QStringList & a) { for (const engine::QueueItem & q : QHash<int, engine::QueueItem>(queueState)) if (u8(q.source).section('/', -1) == a.value(0) && showQuery) showQuery(q.id); };   // showquery|<file name>
  uiCmd["say"] = [&](const QStringList &) { fprintf(stdout, "[say] %s\n", window.statusBar()->currentMessage().toUtf8().constData()); fflush(stdout); };
  uiCmd["sameext"] = [&](const QStringList & a) { side(a.value(0))->selectSameExtension(a.value(1) != "0"); };
  uiCmd["sort"] = [&](const QStringList & a) { side(a.value(0))->sortByColumn(a.value(1).toInt()); };   // sort|left|<column index>
  uiCmd["recent"] = [&](const QStringList & a) {      // recent|left : recent directories + the drop-down's paths
    FilePanel * pn = side(a.value(0));
    fprintf(stdout, "[recent %s] %s\n[dircombo %s] %s\n", a.value(0).toUtf8().constData(), pn->recentDirs().join(" , ").toUtf8().constData(),
            a.value(0).toUtf8().constData(), pn->dirComboItems().join(" , ").toUtf8().constData());
    fflush(stdout);
  };
  uiCmd["up"] = [&](const QStringList & a) { side(a.value(0))->goUp(); };
  uiCmd["back"] = [&](const QStringList & a) { side(a.value(0))->goBack(); };
  uiCmd["forward"] = [&](const QStringList & a) { side(a.value(0))->goForward(); };
  uiCmd["opendir"] = [&](const QStringList & a) { side(a.value(0))->onActivated(); doOpenDir(); };
  uiCmd["bookmark"] = [&](const QStringList & a) { side(a.value(0))->onActivated(); addBookmark(); };
  uiCmd["bookmarkkey"] = [&](const QStringList & a) {       // bookmarkkey|<keys> : that shortcut is pressed
    int n = 0; for (QAction * x : window.actions()) if (!x->property("bookmark").isNull() && x->shortcut().toString(QKeySequence::PortableText) == a.value(0)) { ++n; x->trigger(); }
    fprintf(stdout, "[bookmarkkey] %d\n", n); fflush(stdout); };
  uiCmd["bookmarks"] = [&](const QStringList & a) { fprintf(stdout, "[bookmarks] %s\n", locations::bookmarks(a.value(0) == "site" ? siteKey() : QString()).join(" , ").toUtf8().constData()); fflush(stdout); };
  // --- operations ---
  uiCmd["props"] = [&](const QStringList & a) { side(a.value(0))->onActivated(); doProps(); };          // the Properties dialog
  uiCmd["newlink"] = [&](const QStringList & a) { side(a.value(0))->onActivated(); doNewLink(); };      // the Add Link dialog
  uiCmd["mklink"] = [&](const QStringList & a) {      // mklink|right|name|target[|hard]
    createLink(side(a.value(0)), a.value(1), a.value(2), a.value(3) != "hard");
  };
  uiCmd["duplicate"] = [&](const QStringList & a) { side(a.value(0))->onActivated(); doCopyOrMoveWithin(false); };   // the dialogs
  uiCmd["rename"] = [&](const QStringList & a) { side(a.value(0))->onActivated(); scriptedRename = a.value(1); doRename();
                                                  std::fprintf(stderr, "[rename] %s\n", qPrintable(window.statusBar()->currentMessage())); };
  uiCmd["moveto"] = [&](const QStringList & a) { side(a.value(0))->onActivated(); doCopyOrMoveWithin(true); };
  uiCmd["sessioninfo"] = [&](const QStringList & a) {  // sessioninfo[|dialog]
    if (a.value(0) == "dialog") { doSessionInfo(); return; }
    fprintf(stdout, "[sessioninfo]\n%s\n", sessionInfoText(engine::sessionInformation()).toUtf8().constData()); fflush(stdout);
  };
  uiCmd["mkdir"] = [&](const QStringList & a) {       // mkdir|right|name   (no dialog)
    FilePanel * pn = side(a.value(0)); std::string err;
    const bool ok = pn->isRemote() ? engine::remoteMakeDir(s8(a.value(1)), &err) : engine::localMakeDir(s8(pn->path()), s8(a.value(1)), &err);
    pn->refresh();
    fprintf(stdout, "[mkdir] %s %s\n", ok ? "ok" : "FAILED", err.c_str()); fflush(stdout);
  };
  uiCmd["delete"] = [&](const QStringList & a) {      // delete|right[|alt][|ask] : F8 (alt: Shift+F8) on the selection, confirmed (ask: only the question)
    side(a.value(0))->onActivated();
    const bool confirm = gConfirmDelete; gConfirmDelete = a.contains("ask"); deleteFiles(a.contains("alt")); gConfirmDelete = confirm;
  };
  uiCmd["icons"] = [&](const QStringList & a) {       // icons|file.png : every own icon on one sheet, for review
    const QStringList names = appIconNames();
    const int cols = 8, cell = 112;
    QPixmap sheet(cols * cell, ((names.size() + cols - 1) / cols) * 64); sheet.fill(Qt::white);
    QPainter p(&sheet);
    for (int i = 0; i < names.size(); ++i)
    {
      const int x = (i % cols) * cell, y = (i / cols) * 64;
      appIcon(names[i]).paint(&p, QRect(x + 8, y + 6, 32, 32));
      appIcon(names[i]).paint(&p, QRect(x + 48, y + 14, 16, 16));
      p.setPen(Qt::black); p.drawText(QRect(x + 2, y + 42, cell - 4, 16), Qt::AlignLeft, names[i]);
    }
    p.end(); sheet.save(a.value(0));
    int blank = 0;      // an icon that draws nothing at toolbar size
    for (const QString & n : names)
    {
      const QImage im = appIcon(n).pixmap(16, 16).toImage().convertToFormat(QImage::Format_ARGB32);
      bool any = false;
      for (int y = 0; y < im.height() && !any; ++y) for (int x = 0; x < im.width(); ++x) if (qAlpha(im.pixel(x, y)) > 40) { any = true; break; }
      if (!any) ++blank;
    }
    fprintf(stdout, "[icons] %d blank=%d\n", (int)names.size(), blank); fflush(stdout);
  };
  // --- internal editor: edit|left opens the selected file; the others act on the last editor opened ---
  auto lastEditor = [&]() -> EditorWindow * { for (int i = editors.size() - 1; i >= 0; --i) if (editors[i]) return editors[i]; return nullptr; };
  uiCmd["edit"] = [&](const QStringList & a) { side(a.value(0))->onActivated(); doEdit(); };
  uiCmd["editinfo"] = [&](const QStringList &) {
    EditorWindow * e = lastEditor();
    fprintf(stdout, "[editor] %s\n", e ? e->info().toUtf8().constData() : "none"); fflush(stdout);
  };
  uiCmd["editappend"] = [&](const QStringList & a) {   // editappend|text   ("\n" = a new line, "\t" = a tab)
    if (EditorWindow * e = lastEditor()) e->setText(e->text() + QString(a.join("|")).replace("\\n", "\n").replace("\\t", "\t"));
  };
  uiCmd["editreplace"] = [&](const QStringList & a) {  // editreplace|what|with[|case]
    EditorWindow * e = lastEditor();
    const int n = e ? e->replaceAll(a.value(0), a.value(1), a.value(2) == "case") : -1;
    fprintf(stdout, "[editor] replaced=%d\n", n); fflush(stdout);
  };
  uiCmd["editfind"] = [&](const QStringList & a) {     // editfind|what[|case]
    EditorWindow * e = lastEditor();
    const bool found = e && e->findNext(a.value(0), a.value(1) == "case");
    fprintf(stdout, "[editor] found=%d %s\n", found ? 1 : 0, e ? e->info().toUtf8().constData() : ""); fflush(stdout);
  };
  uiCmd["editgoto"] = [&](const QStringList & a) { if (EditorWindow * e = lastEditor()) e->goToLine(a.value(0).toInt()); };
  uiCmd["editsave"] = [&](const QStringList &) {
    EditorWindow * e = lastEditor();
    fprintf(stdout, "[editor] saved=%d\n", (e && e->save()) ? 1 : 0); fflush(stdout);
  };
  uiCmd["editreload"] = [&](const QStringList &) {
    EditorWindow * e = lastEditor();
    fprintf(stdout, "[editor] reloaded=%d\n", (e && e->reload()) ? 1 : 0); fflush(stdout);
  };
  // editencoding[|utf8 / latin1] : the Encoding button's menu, and one of its entries
  uiCmd["editencoding"] = [&](const QStringList & a) {
    EditorWindow * e = lastEditor(); if (e == nullptr) return;
    int ok = -1; if (!a.isEmpty()) ok = e->changeEncoding(a[0] == "utf8" ? editorlogic::Encoding::Utf8 : editorlogic::Encoding::Latin1) ? 1 : 0;
    fprintf(stdout, "[editencoding] ok=%d menu=<%s> text=<%s>\n", ok, e->encodingMenu().toUtf8().constData(), e->text().replace('\n', "\\n").toUtf8().constData()); fflush(stdout); };
  uiCmd["editlook"] = [&](const QStringList &) { EditorWindow * e = lastEditor(); fprintf(stdout, "[editlook] %s\n", e ? e->look().toUtf8().constData() : "no editor"); fflush(stdout); };
  // dblclick|<side>|<name> : with the mouse     queueview : is the queue list shown?
  uiCmd["dblclick"] = [&](const QStringList & a) {
    FilePanel * p = side(a.value(0)); QTableView * v = p->view();
    for (int r = 0; r < v->model()->rowCount(); ++r)
    {
      const QModelIndex ix = v->model()->index(r, 0);
      if (ix.data().toString() != a.value(1)) continue;
      v->scrollTo(ix); const QPointF at = v->visualRect(ix).center();
      for (QEvent::Type t : { QEvent::MouseButtonPress, QEvent::MouseButtonRelease, QEvent::MouseButtonDblClick, QEvent::MouseButtonRelease })
      { QMouseEvent e(t, at, v->viewport()->mapToGlobal(at), Qt::LeftButton, t == QEvent::MouseButtonRelease ? Qt::NoButton : Qt::LeftButton, Qt::NoModifier); QApplication::sendEvent(v->viewport(), &e); }
      return;
    }
    fprintf(stdout, "[dblclick] no %s\n", a.value(1).toUtf8().constData()); fflush(stdout);
  };
  uiCmd["queueview"] = [&](const QStringList &) { fprintf(stdout, "[queueview] %s rows=%d\n", queueDock->isHidden() ? "hidden" : "shown", queueModel->rowCount()); fflush(stdout); };
  // colors|<side> : the entries with a color of their own, and how well it can be read on what is behind it
  uiCmd["colors"] = [&](const QStringList & a) {
    const QTableView * v = side(a.value(0))->view(); QStringList out; double least = 99;
    const int base = int(v->palette().color(QPalette::Base).rgb() & 0xFFFFFF);
    for (int r = 0; r < v->model()->rowCount(); ++r)
      if (const QVariant f = v->model()->index(r, 0).data(Qt::ForegroundRole); f.isValid() && f.value<QBrush>().color().alpha() == 255)
      {
        const QColor c = f.value<QBrush>().color(); least = qMin(least, panellogic::contrast(int(c.rgb() & 0xFFFFFF), base));
        out << v->model()->index(r, 0).data().toString() + "=" + c.name();
      }
    fprintf(stdout, "[colors] %s | least contrast %.1f\n", out.join(" ").toUtf8().constData(), out.isEmpty() ? 0.0 : least); fflush(stdout);
  };
  // look : theme, panel font and row height as they are drawn; "mixed": widgets whose text cannot be read on their background
  uiCmd["look"] = [&](const QStringList &) {
    QApplication::processEvents();
    const QPalette p = window.palette(); const QTableView * v = right->view();
    QStringList mixed; const bool dark = p.color(QPalette::Window).lightness() < 128;
    for (QWidget * w : window.findChildren<QWidget *>())
      if ((w->palette().color(QPalette::Window).lightness() < 128) != dark || (w->palette().color(QPalette::Base).lightness() < 128) != dark || (w->palette().color(QPalette::WindowText).lightness() < 128) == dark)
        mixed << QString(w->metaObject()->className()) + ":" + w->objectName();
    mixed.removeDuplicates();
    fprintf(stdout, "[look] mixed=<%s>\n", mixed.join(",").toUtf8().constData());
    fprintf(stdout, "[look] window=%s text=%s font=%s %d row=%d\n", p.color(QPalette::Window).lightness() < 128 ? "dark" : "light", p.color(QPalette::WindowText).lightness() < 128 ? "dark" : "light",
            v->font().family().toUtf8().constData(), v->font().pointSize(), v->verticalHeader()->defaultSectionSize()); fflush(stdout);
  };
  uiCmd["editshot"] = [&](const QStringList & a) { if (EditorWindow * e = lastEditor()) { e->showFindBar(true); QApplication::processEvents(); e->grab().save(a.value(0)); } };
  uiCmd["closewindow"] = [&](const QStringList &) { window.close(); QApplication::processEvents(); };   // as the window's close button / F10
  uiCmd["editclose"] = [&](const QStringList &) { if (EditorWindow * e = lastEditor()) { e->close(); QApplication::processEvents(); } };
  // --- master password ---
  uiCmd["querybox"] = [&](const QStringList & a) {       // is the second text of a message box shown as it is, with this version of Qt?
    QMessageBox box; ownMessageBox(box); setPlainInformativeText(box, a.join("|"));
    auto * l = box.findChild<QLabel *>("qt_msgbox_informativelabel");
    fprintf(stdout, "[querybox] plain=%d links=%d\n", l != nullptr && l->textFormat() == Qt::PlainText && l->text() == a.join("|"), l == nullptr || l->openExternalLinks()); fflush(stdout); };
  uiCmd["newfile"] = [&](const QStringList & a) { createFile(a.value(0)); };
  uiCmd["showsetting"] = [&](const QStringList & a) { fprintf(stdout, "[showsetting] %s=<%s>\n", a.value(0).toUtf8().constData(), QSettings().value(a.value(0)).toString().toUtf8().constData()); fflush(stdout); };
  uiCmd["master"] = [&](const QStringList & a) {      // master|set|<new>[|<current>]  master|remove|<current>  master|dialog  master|lock  master|state  master|remember|0 / 1
    QString err; bool ok = true;
    if (a.value(0) == "set") ok = secrets::setMaster(a.value(2), a.value(1), &err);
    else if (a.value(0) == "remove") ok = secrets::removeMaster(a.value(1), &err);
    else if (a.value(0) == "dialog") ok = secrets::showMasterPasswordDialog(&window);
    else if (a.value(0) == "lock") secrets::lock();
    else if (a.value(0) == "remember") ok = secrets::setMasterRemembered(a.value(1) == "1", &window, &err);
    fprintf(stdout, "[master] %s ok=%d enabled=%d unlocked=%d remembered=%d %s\n", a.value(0).toUtf8().constData(), ok ? 1 : 0,
            secrets::masterEnabled() ? 1 : 0, secrets::unlocked() ? 1 : 0, secrets::masterRemembered() ? 1 : 0, err.toUtf8().constData());
    fflush(stdout);
  };
  uiCmd["keychain"] = [&](const QStringList & a) {    // keychain|on  keychain|off[|leave]  keychain|state  keychain|text  keychain|again
    QString err; bool ok = true;
    if (a.value(0) == "on" || a.value(0) == "off") ok = secrets::setUseKeychain(a.value(0) == "on", &err, a.value(1) == "leave");
    else if (a.value(0) == "text") err = secrets::stateText();
    else if (a.value(0) == "again") secrets::askAgain();
    fprintf(stdout, "[keychain] %s ok=%d available=%d wanted=%d enabled=%d master=%d unlocked=%d %s\n", a.value(0).toUtf8().constData(), ok ? 1 : 0,
            secrets::keychainAvailable() ? 1 : 0, secrets::keychainWanted() ? 1 : 0, secrets::keychainEnabled() ? 1 : 0,
            secrets::masterEnabled() ? 1 : 0, secrets::unlocked() ? 1 : 0, err.toUtf8().constData());
    fflush(stdout);
  };
  uiCmd["savesite"] = [&](const QStringList & a) {    // savesite|<name>|host:port:user:pass[|proxypass|tunnelpass|keyfile|remotedir|localdir|scp]
    const QStringList p = a.value(1).split(':');
    engine::ConnectOptions o; o.host = s8(p.value(0)); o.port = p.value(1).toInt(); o.user = s8(p.value(2)); o.password = s8(p.mid(3).join(':'));
    o.proxyPassword = s8(a.value(2)); o.tunnelPassword = s8(a.value(3));
    o.keyFile = s8(a.value(4)); o.remoteDir = s8(a.value(5)); o.localDir = s8(a.value(6));
    if (a.value(7) == "scp") o.protocol = engine::Protocol::Scp; else if (a.value(7) == "ftp") o.protocol = engine::Protocol::Ftp;
    else if (a.value(7) == "dav") o.protocol = engine::Protocol::WebDav; else if (a.value(7) == "s3") o.protocol = engine::Protocol::S3; else if (a.value(7) == "rclone") o.protocol = engine::Protocol::Rclone;
    const bool ok = saveSite(a.value(0), o);
    fprintf(stdout, "[savesite] %s ok=%d\n", a.value(0).toUtf8().constData(), ok ? 1 : 0); fflush(stdout);
  };
  uiCmd["siteplaces"] = [&](const QStringList & a) {    // siteplaces|<name> : its stored proxy and tunnel, also when they are switched off
    engine::ConnectOptions o; loadSite(a.value(0), o, false);
    fprintf(stdout, "[sitetls] %d port=%d\n", o.tls ? 1 : 0, o.port);
    fprintf(stdout, "[siteplaces] proxy=%d %s:%d tunnel=%d %s@%s:%d\n", o.proxyMethod, o.proxyHost.c_str(), o.proxyPort, o.tunnel ? 1 : 0, o.tunnelUser.c_str(), o.tunnelHost.c_str(), o.tunnelPort); fflush(stdout); };
  uiCmd["siteopts"] = [&](const QStringList & a) {    // siteopts|<name>[|key=value...] : what of Advanced Site Settings differs from the defaults (first set some)
    engine::ConnectOptions o; bool ok = loadSite(a.value(0), o);
    if (ok && a.size() > 1)
    {
      QMap<QString, QString> set; for (const QString & kv : a.mid(1)) set[kv.section('=', 0, 0)] = kv.section('=', 1);
      std::string bad; for (auto i = set.constBegin(); i != set.constEnd(); ++i)
        if (i.key() == "certPass") o.certPass = s8(i.value());
        else if (i.key() == "tunnelHost") { o.tunnel = !i.value().isEmpty(); o.tunnelHost = s8(i.value()); }
        else if (i.key() == "encryptKey") { o.encryptFiles = !i.value().isEmpty(); o.encryptKey = s8(i.value()); }
        else if (!engine::setSiteOption(o, s8(i.key()), s8(i.value()))) bad += s8(i.key()) + " ";
      if (!bad.empty()) fprintf(stdout, "[siteopts] unknown: %s\n", bad.c_str());
      ok = saveSite(a.value(0), o) && loadSite(a.value(0), o);
    }
    QStringList l; const QMap<QString, QVariant> m = changedSiteOptions(o);
    if (!o.s3Token.empty()) l << "s3Token=" + u8(o.s3Token);
    if (!o.ftpAccount.empty()) l << "ftpAccount=" + u8(o.ftpAccount);
    if (!o.certPass.empty()) l << "certPass=" + u8(o.certPass);
    if (!o.encryptKey.empty()) l << "encryptKey=" + u8(o.encryptKey);        // (test data only)
    for (auto i = m.constBegin(); i != m.constEnd(); ++i) l << i.key() + "=" + i.value().toString().replace('\n', "\\n");
    fprintf(stdout, "[siteopts] %s ok=%d %s\n", a.value(0).toUtf8().constData(), ok ? 1 : 0, l.join(" ").toUtf8().constData()); fflush(stdout);
  };
  uiCmd["renamesite"] = [&](const QStringList & a) {  // renamesite|<old>|<new> : as Login > Manage > Rename
    const bool ok = renameSite(a.value(0), a.value(1));
    fprintf(stdout, "[renamesite] %s -> %s ok=%d\n", a.value(0).toUtf8().constData(), a.value(1).toUtf8().constData(), ok ? 1 : 0); fflush(stdout);
  };
  uiCmd["deletesite"] = [&](const QStringList & a) {  // deletesite|<name> : as Login > Manage > Delete
    deleteSite(a.value(0));
    fprintf(stdout, "[deletesite] %s\n", a.value(0).toUtf8().constData()); fflush(stdout);
  };
  uiCmd["siteinfo"] = [&](const QStringList & a) {    // siteinfo|<name> : what loading the site gives (test data only)
    engine::ConnectOptions o; const bool ok = loadSite(a.value(0), o);
    fprintf(stdout, "[site] %s ok=%d user=%s pass=<%s> proxypass=<%s> tunnelpass=<%s> remotedir=<%s> localdir=<%s> timeout=%d ping=%d/%d ftpping=%d/%d agent=%d forward=%d color=%x note=<%s> key=<%s> proto=%d tls=%d host=%s:%d proxy=%d tunnel=<%s>\n", a.value(0).toUtf8().constData(), ok ? 1 : 0,
            o.user.c_str(), o.password.c_str(), o.proxyPassword.c_str(), o.tunnelPassword.c_str(), o.remoteDir.c_str(), o.localDir.c_str(),
            o.timeout, o.pingType, o.pingInterval, o.ftpPingType, o.ftpPingInterval, o.useAgent ? 1 : 0, o.agentForward ? 1 : 0,
            o.color, u8(o.note).replace('\n', "\\n").toUtf8().constData(), o.keyFile.c_str(), (int)o.protocol, o.tls ? 1 : 0, o.host.c_str(), o.port, o.proxyMethod, o.tunnelHost.c_str());
    fflush(stdout);
  };
  uiCmd["agentinfo"] = [&](const QStringList &) {     // agentinfo : the SSH agent socket in effect
    fprintf(stdout, "[agent] socket=<%s> available=%d\n", engine::agentSocket().c_str(), engine::agentAvailable() ? 1 : 0); fflush(stdout);
  };
  // --- tabs, workspaces ---
  uiCmd["tabpopup"] = [&](const QStringList & a) {     // tabpopup[|<file>] : the menu of the tab shown (right click)
    QMenu m; fillTabPopup(&m); fprintf(stdout, "[tabpopup] %s\n", menuText(&m).toUtf8().constData()); fflush(stdout);
    if (!a.isEmpty()) { m.popup(QPoint(0, 0)); QApplication::processEvents(); m.grab().save(a[0]); m.close(); }
  };
  uiCmd["tabnames"] = [&](const QStringList &) {
    QStringList out;
    for (int i = 0; i < tabBar->count(); ++i)
      out << QString("%1%2%3#%4").arg(i == tabBar->currentIndex() ? "*" : "", tabBar->tabText(i), engine::sessionDormant(i) ? "~" : "", QString::number(tabInfo.value(tabId(i)).color, 16));
    fprintf(stdout, "[tabnames] %s | engine=%d tint=%x title=<%s> terminal=%s@%s:%d\n", out.join(" , ").toUtf8().constData(), engine::activeSession(), right->tint(),
            window.windowTitle().toUtf8().constData(), connUser.toUtf8().constData(), connHost.toUtf8().constData(), connPort); fflush(stdout);
  };
  uiCmd["tabdo"] = [&](const QStringList & a) {       // tabdo|<what>[|<argument>]
    const QString w = a.value(0), x = a.value(1);
    if (w == "rename") doRenameTab(x); else if (w == "color") setTabColor(x.toInt(nullptr, 16)); else if (w == "duplicate") doDuplicateTab();
    else if (w == "disconnect") doDisconnectSession(); else if (w == "reconnect") doReconnectSession(); else if (w == "saveas") doSaveAsSite();
    else if (w == "close") closeTab(x.toInt()); else if (w == "move") { tabBar->setMovable(true); tabBar->moveTab(x.toInt(), a.value(2).toInt()); }
    else if (w == "next") cycleTab(1); else if (w == "previous") cycleTab(-1);
  };
  uiCmd["workspace"] = [&](const QStringList & a) {   // workspace|save  workspace|open|<name>  workspace|folder|<site folder>
    if (a.value(0) == "save") doSaveWorkspace(); else if (a.value(0) == "open") openWorkspace(a.value(1)); else openSiteFolder(a.value(1));
  };
  uiCmd["tabsdone"] = [&](const QStringList & a) {    // tabsdone|<ms> : until no tab is being connected, nor waits for it
    QElapsedTimer t, calm; t.start(); calm.start();
    while (t.elapsed() < a.value(0).toInt() && calm.elapsed() < 250)
    {
      QEventLoop l; QTimer::singleShot(20, &l, &QEventLoop::quit); l.exec();
      if (!connectAll.isEmpty() || reconnecting || engine::insideEngine()) calm.start();
    }
  };
  uiCmd["sitesmenu"] = [&](const QStringList &) {
    QMenu m; fillSitesMenu(&m, QString());
    std::function<QString(QMenu *)> show = [&](QMenu * x) { QStringList o; for (QAction * i : x->actions()) if (!i->isSeparator()) o << (i->menu() ? i->text() + "(" + show(i->menu()) + ")" : i->text()); return o.join(","); };
    fprintf(stdout, "[sitesmenu] %s\n", show(&m).toUtf8().constData()); fflush(stdout);
  };
  uiCmd["connectsite"] = [&](const QStringList & a) { // connectsite|<name> : as Tabs > Sites
    engine::ConnectOptions o; if (loadSite(a.value(0), o)) connectWith(o);
  };
  uiCmd["keepuptodate"] = [&](const QStringList &) { doKeepUpToDate(); };   // with WINSCP_KEEP_MS: watch for that long
  uiCmd["dropsession"] = [&](const QStringList &) { engine::debugDropConnection(); };   // the connection is gone, the tab stays
  uiCmd["nav"] = [&](const QStringList & a) { (a.value(0) == "right" ? right : left)->navigate(a.value(1)); };
  uiCmd["activate"] = [&](const QStringList & a) { (a.value(0) == "right" ? right : left)->onActivated(); };
  uiCmd["select"] = [&](const QStringList & a) {   // select|left|*.txt  (replaces the selection)
    FilePanel * pn = (a.value(0) == "right" ? right : left);
    pn->view()->clearSelection(); pn->selectByMask(a.value(1, "*"), true);
  };
  // --- the transfer queue ---   queue|<button>[|<file name>...] : select these rows (none = nothing selected) and press it
  uiCmd["queue"] = [&](const QStringList & a) {
    pollQueue();
    queueView->clearSelection();
    for (int r = 0; r < queueModel->rowCount(); ++r)
      if (a.mid(1).contains(queueModel->item(r, 0)->data(QNameRole).toString())) queueView->selectionModel()->select(queueModel->index(r, 0), QItemSelectionModel::Select | QItemSelectionModel::Rows);
    syncQueueButtons();
    if (a.value(0) == "speed")                          // (after it: menu|Commands|Queue|Speed|<choice>)
    { for (int id : queueSelection()) { int limit = 0; const bool known = engine::queueSpeed(id, limit); fprintf(stdout, "[queue] speed limit %d%s\n", limit, known ? "" : " (ended)"); } fflush(stdout); return; }
    const QHash<QString, QAbstractButton *> b { { "suspend", btnSuspend }, { "resume", btnResume }, { "execute", btnExecute }, { "cancel", btnCancel },
                                                { "up", btnUp }, { "down", btnDown }, { "clear", btnClear }, { "process", cbProcess } };
    QAbstractButton * x = b.value(a.value(0));
    fprintf(stdout, "[queue] %s %s\n", a.value(0).toUtf8().constData(), x && x->isEnabled() ? "pressed" : "disabled"); fflush(stdout);
    if (x && x->isEnabled()) x->click();
  };
  uiCmd["enter"] = [&](const QStringList & a) { side(a.value(0))->onActivated(); side(a.value(0))->testActivate(a.value(1)); };   // enter|right|<name>
  uiCmd["paths"] = [&](const QStringList & a) {         // paths[|0|1] : where the panels are (first switch Synchronize Browsing)
    if (!a.isEmpty()) actSync->setChecked(a[0] == "1");
    fprintf(stdout, "[paths] left=<%s> right=<%s> sync=%d\n", left->path().toUtf8().constData(), right->path().toUtf8().constData(), actSync->isChecked() ? 1 : 0); fflush(stdout); };
  uiCmd["panels"] = [&](const QStringList &) { fprintf(stdout, "[panels] left=%s right=%s status=<%s | %s> note=<%s> last local=<%s>\n", left->isVisible() ? "shown" : "hidden", right->isOff() ? "off" : right->isVisible() ? "shown" : "hidden",
    sbFiles->text().toUtf8().constData(), sbHidden->text().toUtf8().constData(), window.statusBar()->currentMessage().toUtf8().constData(), explorer ? left->path().toUtf8().constData() : ""); fflush(stdout); };
  uiCmd["whichpanel"] = [&](const QStringList &) {      // the active one, and the one with the keyboard
    QWidget * f = window.focusWidget();
    fprintf(stdout, "[whichpanel] active=%s keyboard=%s\n", active == left ? "left" : "right", f == left->view() ? "left" : f == right->view() ? "right" : "none"); fflush(stdout); };
  // outlines : how well the outline of each control can be told from what is around it (theme.cpp)
  uiCmd["outlines"] = [&](const QStringList &) { fprintf(stdout, "%s", theme::outlines().toUtf8().constData()); fflush(stdout); };
  uiCmd["dark"] = [&](const QStringList &) {            // the system's dark mode, for screenshots
    theme::apply(UiOptions::ThemeDark);
  };
  // appactive|0 / 1 : another application is in front / FreeSCP is   desktop : what the Dock icon shows   dockshot|<file>
  uiCmd["appactive"] = [&](const QStringList & a) { testActive = a.value(0).toInt(); };
  uiCmd["desktop"] = [&](const QStringList &) { fprintf(stdout, "[desktop] %s\n", desktopShown.toUtf8().constData()); fflush(stdout); };
  uiCmd["dockshot"] = [&](const QStringList & a) { desktopstatus::picture(a.value(1, "40").toInt(), 256).save(a.value(0)); };
  // --- dragging out ---   what is selected in the remote panel is dropped on a local directory, without a mouse
  // draghold : the drag begins; the next dragto drops that one, whatever the panel shows by then
  // dragto|<dir> : what the drop does   promise|<dir> : the same through the system's promises (macOS)
  static Dragged held;
  uiCmd["draghold"] = [&, draggedFiles](const QStringList &) { held = draggedFiles(right->selectedItems()); };
  uiCmd["dragto"] = [&, draggedFiles](const QStringList & a) {
    const Dragged d = held.drag ? held : draggedFiles(right->selectedItems());
    held = Dragged();
    if (!d.drag) { fprintf(stdout, "[dragto] nothing to drag\n"); fflush(stdout); }
    for (const dragout::Item & i : d.items)
      d.write(i.name, a.value(0) + "/" + i.name, [n = i.name](bool ok) { fprintf(stdout, "[dragto] %s %s\n", n.toUtf8().constData(), ok ? "written" : "not written"); fflush(stdout); });
  };
  uiCmd["promise"] = [&, draggedFiles](const QStringList & a) {
    const Dragged d = draggedFiles(right->selectedItems());
    QEventLoop l; QTimer::singleShot(60000, &l, &QEventLoop::quit);
    const bool ok = dragout::collect(d.items, d.write, a.value(0), [&](const QStringList & r) {
      for (const QString & x : r) fprintf(stdout, "[promise] %s\n", x.toUtf8().constData());
      l.quit(); });
    if (ok) l.exec(); else fprintf(stdout, "[promise] none\n");
    fflush(stdout);
  };
  uiCmd["dragstaging"] = [&](const QStringList &) { for (const QString & d : stagings) fprintf(stdout, "[dragstaging] %s\n", d.toUtf8().constData()); fflush(stdout); };
  // dragurls : the local copies a drag would offer now   dragend|inside / outside[|taken] : where it ended
  uiCmd["dragwait"] = [&](const QStringList & a) { dragWait = a.value(0).toInt(); };
  uiCmd["dragurls"] = [&](const QStringList &) {
    QStringList out; for (const QUrl & u : right->onDragUrls(right->selectedItems())) out << u.toLocalFile();
    fprintf(stdout, "[dragurls] <%s>\n", out.join(" , ").toUtf8().constData()); fflush(stdout);
  };
  uiCmd["dragend"] = [&](const QStringList & a) { right->onDragUrlsEnd(a.value(0) == "outside", a.value(1) == "taken");
    fprintf(stdout, "[dragend] %s\n", window.statusBar()->currentMessage().toUtf8().constData()); fflush(stdout); };
  uiCmd["queuecolors"] = [&](const QStringList &) {     // which rows have a color of their own
    QStringList out; for (int r = 0; r < queueModel->rowCount(); ++r) out << queueModel->item(r, 0)->data(QNameRole).toString() + "=" + (queueModel->item(r, 0)->data(Qt::ForegroundRole).isValid() ? "own" : "normal");
    fprintf(stdout, "[queuecolors] %s\n", out.join(" ").toUtf8().constData()); fflush(stdout); };
  // newtabmenu[|<file>] : what is below the arrow of "New Tab"
  uiCmd["newtabmenu"] = [&, menuText](const QStringList & a) {
    QMenu * m = newTabBtn->popupMode() == QToolButton::MenuButtonPopup ? newTabBtn->menu() : nullptr; if (m == nullptr) { fprintf(stdout, "[newtabmenu] none\n"); fflush(stdout); return; }
    emit m->aboutToShow(); fprintf(stdout, "[newtabmenu] %s\n", menuText(m).toUtf8().constData()); fflush(stdout);
    if (!a.isEmpty()) { m->popup(QPoint(0, 0)); QApplication::processEvents(); m->grab().save(a[0]); m->close(); } };
  uiCmd["newtabpos"] = [&](const QStringList &) { fprintf(stdout, "[newtabpos] %d tabs=%d\n", newTabBtn->mapTo(&window, QPoint(0, 0)).x(), tabBar->count()); fflush(stdout); };
  uiCmd["queuetext"] = [&](const QStringList &) {          // as it can be read: the title, the columns, operation and progress of each row
    pollQueue();
    QStringList head, out;
    for (int c = 0; c < queueModel->columnCount(); ++c) head << queueModel->headerData(c, Qt::Horizontal).toString();
    for (int r = 0; r < queueModel->rowCount(); ++r) out << queueModel->item(r, 0)->text() + "/" + queueModel->item(r, 6)->text();
    fprintf(stdout, "[queuetext] <%s> %s | %s\n", queueDock->windowTitle().toUtf8().constData(), head.join(",").toUtf8().constData(), out.join(" , ").toUtf8().constData()); fflush(stdout);
  };
  const auto queueText = [&] {
    pollQueue();
    QStringList out;
    for (int r = 0; r < queueModel->rowCount(); ++r) out << queueModel->item(r, 0)->data(QNameRole).toString() + "=" + queueModel->item(r, 0)->data(QStatusRole).toString();
    return out; };
  // untilqueue|<ms>|<name>=<status> : until an item is so far (at the most <ms>)
  uiCmd["untilqueue"] = [&, queueText](const QStringList & a) {
    QElapsedTimer t; t.start();
    while (queueText().filter(a.value(1)).isEmpty() && t.elapsed() < a.value(0).toInt()) { QEventLoop l; QTimer::singleShot(20, &l, &QEventLoop::quit); l.exec(); } };
  // untilpercent|<ms>|<name>|<percent> : until so much of an item has been transferred (from one server to another: half of it is the download)
  uiCmd["untilpercent"] = [&](const QStringList & a) {
    QElapsedTimer t; t.start(); int at = -1;
    for (;;)
    {
      for (const engine::QueueItem & i : engine::queueItems()) if (u8(i.source).endsWith("/" + a.value(1))) at = i.percent;
      if (at >= a.value(2).toInt() || t.elapsed() >= a.value(0).toInt()) break;
      QEventLoop l; QTimer::singleShot(20, &l, &QEventLoop::quit); l.exec();
    }
    fprintf(stdout, "[untilpercent] %d\n", at); fflush(stdout); };
  uiCmd["queueprint"] = [&, queueText](const QStringList &) {
    const QStringList out = queueText();
    fprintf(stdout, "[queuelist] %s\n", out.join(" , ").toUtf8().constData()); fflush(stdout);
  };
  uiCmd["closewindow"] = [&](const QStringList &) { const bool closed = window.close(); fprintf(stdout, "[closewindow] %s\n", closed ? "closed" : "stays"); fflush(stdout); };
  // --- custom commands ---
  // custom|<side>|<name> : as from the menu   customadd|<name>|<flags: local,dirs,recursive,show,copy,remotefiles,key=...>|<command>
  auto plainName = [](QString n) { return n.remove('&').remove(QChar(0x2026)); };
  uiCmd["custom"] = [&](const QStringList & a) {
    side(a.value(0))->onActivated();
    for (const customcommands::Command & c : customcommands::List(gCommands)) if (isCalled(c.name, a.value(1))) { lastCommand = c; runCustomCommand(c); return; }
    fprintf(stdout, "[custom] no command %s\n", a.value(1).toUtf8().constData()); fflush(stdout);
  };
  uiCmd["customadd"] = [&](const QStringList & a) {
    customcommands::Command c; c.name = a.value(0); c.command = QStringList(a.mid(2)).join("|");
    for (const QString & f : a.value(1).split(','))
    {
      if (f == "local") c.local = true; else if (f == "dirs") c.directories = true; else if (f == "recursive") c.recursive = true;
      else if (f == "show") c.showResults = true; else if (f == "copy") c.copyResults = true; else if (f == "remotefiles") c.remoteFiles = true;
      else if (f.startsWith("key=")) c.shortcut = f.mid(4);
    }
    gCommands.push_back(c); customcommands::save(gCommands); commandsChanged();
  };
  uiCmd["customenter"] = [&](const QStringList & a) { side(a.value(0))->onActivated(); enterCommand(); };
  uiCmd["custommenu"] = [&](const QStringList & a) {   // custommenu|<side>[|static] : what the menu offers ("-" = disabled)
    side(a.value(0))->onActivated();
    QMenu m; fillCommandMenu(&m, a.value(1) != "static");
    QStringList out;
    for (QAction * x : m.actions()) if (!x->isSeparator()) out << (x->isEnabled() ? "" : "-") + plainName(x->text());
    fprintf(stdout, "[custommenu] %s\n", out.join(" , ").toUtf8().constData()); fflush(stdout);
  };
  uiCmd["customize"] = [&](const QStringList &) { customizeCommands(); };
  uiCmd["clipboard"] = [&](const QStringList &) { fprintf(stdout, "[clipboard] <%s>\n", QApplication::clipboard()->text().replace('\n', "\\n").toUtf8().constData()); fflush(stdout); };
  uiCmd["focus"] = [&](const QStringList & a) {    // focus|left|a.txt : the focused entry, nothing selected
    FilePanel * pn = side(a.value(0));
    pn->selectNames({ a.value(1) }); pn->clearSelection();
  };
  uiCmd["refresh"] = [&](const QStringList & a) { side(a.value(0))->refresh(); };
  uiCmd["print"] = [&](const QStringList & a) {    // print|left : the panel's listing, for assertions
    FilePanel * pn = (a.value(0) == "right" ? right : left);
    fprintf(stdout, "[panel %s] %s\n", a.value(0).toUtf8().constData(), pn->path().toUtf8().constData());
    for (const QString & line : pn->dump()) fprintf(stdout, "  %s\n", line.toUtf8().constData());
    fflush(stdout);
  };
  const QStringList uiTest = qEnvironmentVariable("WINSCP_UITEST").split(';', Qt::SkipEmptyParts);
  if (!uiTest.isEmpty())
    QMetaObject::invokeMethod(&window, [&, uiTest]{
      autoConnectFromEnv();
      for (const QString & step : uiTest)
      {
        QStringList parts = step.split('|');
        const QString name = parts.takeFirst().trimmed();
        if (name == "quit") break;
        auto it = uiCmd.find(name);
        if (it == uiCmd.end()) { fprintf(stderr, "[uitest] unknown command: %s\n", name.toUtf8().constData()); continue; }
        fprintf(stderr, "[uitest] %s\n", name == "until" ? "until" : step.toUtf8().constData());      // (what it waits for would be found by the test itself)
        it->second(parts);
        QApplication::processEvents();
        if (uiStop) break;
      }
      leaving = true; app.exit(0);           // (quit() asks every window, and an editor with changes says no)
    }, Qt::QueuedConnection);
  // WINSCP_SHOT=path renders the main window to a PNG and quits (UI verification).
  else if (!qEnvironmentVariableIsEmpty("WINSCP_SHOT"))
    QMetaObject::invokeMethod(&window, [&]{
      autoConnectFromEnv();
      // Grab after a delay so background transfers (detached worker) complete first.
      QTimer::singleShot(qEnvironmentVariableIsEmpty("WINSCP_AUTOXFER") ? 100 : 3000, [&]{
        window.grab().save(qEnvironmentVariable("WINSCP_SHOT"));
        leaving = true; app.exit(0);           // (quit() asks every window, and an editor with changes says no)
      });
    }, Qt::QueuedConnection);

  // First launch: say once that the app is free / open source / telemetry-free and how to support it.
  // Never in headless or scripted runs (offscreen platform, render hooks, smoke tests).
  const bool scripted = uiScripted() || !qEnvironmentVariableIsEmpty("WINSCP_NO_AUTOLOGIN");
  const bool welcomeDue = !qEnvironmentVariableIsEmpty("WINSCP_WELCOME_SHOT")
                          || (!scripted && !QSettings().value("ui/welcomeShown", false).toBool());

  if (!startUrl.isEmpty() && start.command == startlogic::None) waitingUrl = startUrl;
  sessionurl::setHandler(urlArrived);
  // (kept until the engine is free: asked for now, it would answer at the end of what it does, and the window with its Cancel would stop until then)
  static QList<QPair<QString, QString>> refreshes;
  auto refreshNow = [&](const QString & session, const QString & path) {
    engine::ConnectOptions wanted; const std::string spec = s8(session);
    if (!session.isEmpty() && !(urllogic::isSessionUrl(spec) ? engine::parseSessionUrl(spec, wanted) : savedSiteNames().contains(session) && loadSite(session, wanted, false))) return;
    // (the path is the switch's, not one of the address)
    bool shown = false;
    for (int i = 0; i < tabBar->count(); ++i)
    {
      if (engine::sessionLocal(i)) continue;
      const engine::ConnectOptions o = engine::sessionOptions(i);
      if (!session.isEmpty() && (QString::compare(u8(o.host), u8(wanted.host), Qt::CaseInsensitive) != 0 || o.port != wanted.port || o.protocol != wanted.protocol || (!wanted.user.empty() && o.user != wanted.user))) continue;
      engine::clearCachesOf(i); shown = shown || i == curTab;           // (the other tabs are read when they are shown)
    }
    if (!shown || !right->isRemote() || engine::sessionDormant() || engine::sessionLost()) return;
    const QString of = QString(path).remove(QRegularExpression("/+$"));
    if (path.isEmpty() || right->path() == (of.isEmpty() ? QString("/") : of) || right->path().startsWith(of + "/")) right->refresh();
  };
  auto * refreshTimer = new QTimer(&window); refreshTimer->setInterval(200);
  QObject::connect(refreshTimer, &QTimer::timeout, &window, [&, refreshNow, refreshTimer] {
    if (gTransferRunning.load() || reconnecting || engine::insideEngine() || !engine::engineFree() || QApplication::activeModalWidget() != nullptr || QApplication::activePopupWidget() != nullptr) return;
    refreshTimer->stop();
    const auto todo = refreshes; refreshes.clear();
    for (const auto & r : todo) refreshNow(r.first, r.second); });
  sessionurl::setRefresh([refreshTimer](const QString & session, const QString & path) { if (!refreshes.contains(qMakePair(session, path))) refreshes << qMakePair(session, path); refreshTimer->start(); });
  sessionurl::listen();
  // Offer the Login dialog on startup (like WinSCP), unless launched headless for a smoke test.
  QMetaObject::invokeMethod(&window, [&, welcomeDue]{
    if (welcomeDue)
    {
      showWelcome(true);
      if (!qEnvironmentVariableIsEmpty("WINSCP_WELCOME_SHOT")) { app.quit(); return; }
      QSettings().setValue("ui/welcomeShown", true);
    }
    tempdirs::cleanup(&window);
    if (qEnvironmentVariableIsEmpty("WINSCP_NO_AUTOLOGIN") && qEnvironmentVariableIsEmpty("WINSCP_UITEST"))
    {
      // the workspace saved when the application was closed the last time, else the Login dialog
      QSettings st;
      const QString w = st.value("workspace/autoName").toString();
      if (!start.session.empty() && waitingUrl.isEmpty() || start.command != startlogic::None) runStart();
      else if (!waitingUrl.isEmpty()) takeUrl();          // it was started to open a URL
      else if (st.value("workspace/auto", false).toBool() && st.value("workspace/openAtStart", false).toBool() && !loadWorkspace(w, false).isEmpty()) openWorkspace(w);
      else needSession(true);
    }
  }, Qt::QueuedConnection);

  // A newer version? (at most once a day, optional - see updatecheck.h). After the first-launch note.
  if (!welcomeDue) QTimer::singleShot(1200, &window, [&]{ updates::reportLast(&window); updates::check(&window, false); });

  updates::setCloseForUpdate([&] { return window.close(); });
  int rc = app.exec();
  // Close sessions while the engine is alive (see engine::shutdown). If a transfer is still running
  // on the worker thread, skip all destructors rather than pull the engine from under it.
  // A background job (transfer, size calculation, search) still running holds references to the
  // window: leave without running destructors rather than let it touch freed objects.
  for (auto & e : erasing) { *e.second.stop = true; if (e.second.thread.joinable()) e.second.thread.join(); }
  const bool ended = !gTransferRunning.load() && engine::shutdown(3000);
  for (const QString & d : stagings) dragfiles::discard(s8(d));
  if (!copiesDir.isEmpty()) QDir(copiesDir).removeRecursively();
  updates::finishInstall();        // after the transfers have been stopped
  if (!ended) { fflush(nullptr); std::_Exit(rc); }
  return rc;
}
