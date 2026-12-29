//---------------------------------------------------------------------------
// preferences.cpp - see preferences.h.
//---------------------------------------------------------------------------
#include "preferences.h"

#include <QCheckBox>
#include <QDialog>
#include <QDialogButtonBox>
#include <QFileDialog>
#include <QGridLayout>
#include <QGroupBox>
#include <QHBoxLayout>
#include <QLabel>
#include <QLineEdit>
#include <QPushButton>
#include <QRadioButton>
#include <QSettings>
#include <QSignalBlocker>
#include <QSpinBox>
#include <QTreeWidget>
#include <QVBoxLayout>
#include <memory>

#include "filepanel.h"
#include "navpages.h"
#include "prefpages.h"
#include "secrets.h"
#include "transferdialog.h"
#include "uicommon.h"
#include "updatecheck.h"

//--- Preferences > Editors (WinSCP's editor list; externaleditor.h) ---------
std::vector<exteditor::Editor> loadEditors()
{
  QSettings s;
  std::vector<exteditor::Editor> list;
  const int n = s.beginReadArray("editors");
  for (int i = 0; i < n; ++i)
  {
    s.setArrayIndex(i);
    exteditor::Editor e;
    e.kind = qBound(0, s.value("kind", 0).toInt(), 2);
    e.command = s.value("command").toString().toStdString();
    e.mask = s.value("mask", "*.*").toString().toStdString();
    list.push_back(e);
  }
  s.endArray();
  return list.empty() ? exteditor::defaults() : list;
}
void saveEditors(const std::vector<exteditor::Editor> & list)
{
  QSettings s;
  s.remove("editors");
  s.beginWriteArray("editors", (int)list.size());
  for (int i = 0; i < (int)list.size(); ++i)
  {
    s.setArrayIndex(i);
    s.setValue("kind", list[i].kind);
    s.setValue("command", QString::fromStdString(list[i].command));
    s.setValue("mask", QString::fromStdString(list[i].mask));
  }
  s.endArray();
  s.sync();
}
// WinSCP's Add / Edit Editor dialog: which editor, and for which files.
bool editEditorDialog(QWidget * parent, exteditor::Editor & e, bool adding)
{
  QDialog d(parent);
  d.setWindowTitle(adding ? "Add Editor" : "Edit Editor");
  auto * lay = new QVBoxLayout(&d);
  auto * edBox = new QGroupBox("Editor");
  auto * edGrid = new QGridLayout(edBox);
  auto * rbInternal = new QRadioButton("&Internal editor"); rbInternal->setObjectName("editorInternal");
  auto * rbExternal = new QRadioButton("&External editor:"); rbExternal->setObjectName("editorExternal");
  auto * rbAssoc = new QRadioButton("&Associated application"); rbAssoc->setObjectName("editorAssociated");
  auto * cmd = new QLineEdit(QString::fromStdString(e.command)); cmd->setObjectName("editorCommand");
#ifdef __APPLE__
  cmd->setPlaceholderText("/Applications/BBEdit.app");
#else
  cmd->setPlaceholderText("gedit !.!");
#endif
  auto * browse = new QPushButton("B&rowse\xE2\x80\xA6");
  edGrid->addWidget(rbInternal, 0, 0, 1, 3);
  edGrid->addWidget(rbExternal, 1, 0, 1, 3);
  auto * cmdRow = new QHBoxLayout; cmdRow->addSpacing(20); cmdRow->addWidget(cmd, 1); cmdRow->addWidget(browse);
  edGrid->addLayout(cmdRow, 2, 0, 1, 3);
  auto * cmdHint = new QLabel("The file is passed at the end of the command, or where !.! is written."
#ifdef __APPLE__
                              " An application (.app) opens the file in its running window."
#endif
                              );
  cmdHint->setWordWrap(true); cmdHint->setStyleSheet("color: gray;");
  edGrid->addWidget(cmdHint, 3, 0, 1, 3);
  edGrid->addWidget(rbAssoc, 4, 0, 1, 3);
  edGrid->setColumnStretch(2, 1);
  (e.kind == exteditor::External ? rbExternal : e.kind == exteditor::Associated ? rbAssoc : rbInternal)->setChecked(true);
  auto * maskBox = new QGroupBox("Editor autoselection");
  auto * maskLay = new QVBoxLayout(maskBox);
  auto * mask = new QLineEdit(QString::fromStdString(e.mask)); mask->setObjectName("editorMask");
  auto * maskLabel = new QLabel("Use this editor for &following files:"); maskLabel->setBuddy(mask);
  auto * maskHint = new QLabel("For example *.php; *.html. *.* is every file. The first editor of the list whose mask matches is used.");
  maskHint->setWordWrap(true); maskHint->setStyleSheet("color: gray;");
  maskLay->addWidget(maskLabel); maskLay->addWidget(mask); maskLay->addWidget(maskHint);
  lay->addWidget(edBox); lay->addWidget(maskBox);
  auto * bb = new QDialogButtonBox(QDialogButtonBox::Ok | QDialogButtonBox::Cancel);
  lay->addWidget(bb);
  auto sync = [=] { cmd->setEnabled(rbExternal->isChecked()); browse->setEnabled(rbExternal->isChecked()); };
  sync();
  for (QRadioButton * r : { rbInternal, rbExternal, rbAssoc }) QObject::connect(r, &QRadioButton::toggled, &d, sync);
  QObject::connect(browse, &QPushButton::clicked, &d, [&d, cmd] {
#ifdef __APPLE__
    const QString start = "/Applications";
#else
    const QString start = "/usr/bin";
#endif
    const QString f = QFileDialog::getOpenFileName(&d, "Select editor", start);
    if (!f.isEmpty()) cmd->setText(QString::fromStdString(exteditor::quoteIfNeeded(f.toStdString())));
  });
  QObject::connect(bb, &QDialogButtonBox::accepted, &d, [&] {
    if (rbExternal->isChecked() && exteditor::splitCommand(cmd->text().toStdString()).empty())
    { appMessage(&d, "Editor", "Enter the external editor's command, or select it with Browse."); return; }
    if (mask->text().trimmed().isEmpty()) { appMessage(&d, "Editor", "Enter the files this editor is used for (*.* for every file)."); return; }
    d.accept();
  });
  QObject::connect(bb, &QDialogButtonBox::rejected, &d, &QDialog::reject);
  d.resize(500, d.sizeHint().height());
  if (execDialog(d, "editorpref") != QDialog::Accepted) return false;
  e.kind = rbExternal->isChecked() ? exteditor::External : rbAssoc->isChecked() ? exteditor::Associated : exteditor::Internal;
  e.command = (e.kind == exteditor::External) ? cmd->text().trimmed().toStdString() : std::string();
  e.mask = mask->text().trimmed().toStdString();
  return true;
}

namespace preferences {

void load()
{
  QSettings s;
  gShowHidden = s.value("prefs/showHidden", true).toBool();
  gConfirmDelete = s.value("prefs/confirmDelete", true).toBool();
  gConfirmOverwrite = s.value("prefs/confirmOverwrite", true).toBool();
  gParallelMax = s.value("prefs/parallelMax", 2).toInt();
  gAltColors = s.value("prefs/altColors", false).toBool();
  gNotifications = s.value("prefs/notifications", true).toBool();
  gCompareByTime = s.value("prefs/compareByTime", true).toBool();
  gCompareBySize = s.value("prefs/compareBySize", false).toBool();
  engine::setAgentSocket(s8(s.value("ssh/agentSocket").toString()));     // "" = $SSH_AUTH_SOCK
  gReopenAutoIdleMs = qBound(0, s.value("endurance/reopenAutoIdle", 9000).toInt(), 300000);
  gReopenTimeoutMs = qBound(0, s.value("endurance/reopenTimeout", 0).toInt(), 86400000);
  gEndurance.reopenAuto = qBound(0, s.value("endurance/reopenAuto", 5000).toInt(), 300000);
  gEndurance.reopenAutoStall = qBound(0, s.value("endurance/reopenAutoStall", 60000).toInt(), 300000);
  gEndurance.reopenTimeout = gReopenTimeoutMs;
  engine::setEndurance(gEndurance);
  gEditors = loadEditors();
  loadLogging(s);
}

bool show(Context & context)
{
  QDialog d(context.parent); d.setWindowTitle("Preferences"); d.resize(760, 520);
  auto * outer = new QVBoxLayout(&d);
  auto * tabs = new NavPages; outer->addWidget(tabs, 1);

  // --- Environment ---
  auto * envTab = new QWidget; auto * envLay = new QVBoxLayout(envTab);
  auto * cbHidden = new QCheckBox("Show hidden files"); cbHidden->setChecked(gShowHidden);
  auto * cbTrf = new QCheckBox("&Transferring of files"); cbTrf->setObjectName("confirmTransfer"); cbTrf->setChecked(QSettings().value("prefs/confirmTransfer", true).toBool());
  auto * cbOvr = new QCheckBox("&Overwriting of files"); cbOvr->setChecked(gConfirmOverwrite);
  auto * cbDel = new QCheckBox("&Deleting of files (recommended)"); cbDel->setChecked(gConfirmDelete);
  auto * cbUpd = new QCheckBox("Check for new &versions at startup"); cbUpd->setChecked(updates::enabled());
  auto * updHint = new QLabel("Asks GitHub for the latest version number, at most once a day. Nothing about you "
                              "or this computer is sent. A new version is only downloaded and installed when you say so.");
  updHint->setWordWrap(true); updHint->setStyleSheet("color: gray; margin-left: 22px;");
  auto * cbWork = new QCheckBox("Automatically save &workspace when closing, and open it at startup"); cbWork->setObjectName("workspaceAuto");
  cbWork->setChecked(QSettings().value("workspace/auto", false).toBool());
  auto * confBox = new QGroupBox("Confirmations"); auto * confLay = new QVBoxLayout(confBox);
  confLay->addWidget(cbTrf); confLay->addWidget(cbOvr); confLay->addWidget(cbDel); envLay->addWidget(confBox);
  auto * noteBox = new QGroupBox("Notifications"); auto * noteLay = new QVBoxLayout(noteBox);
  auto * cbNote = new QCheckBox("Show &notifications when background transfers finish"); cbNote->setObjectName("notifications"); cbNote->setChecked(gNotifications);
  noteLay->addWidget(cbNote); envLay->addWidget(noteBox);
  auto * workBox = new QGroupBox("Workspace"); auto * workLay = new QVBoxLayout(workBox); workLay->addWidget(cbWork); envLay->addWidget(workBox);
  envLay->addStretch(1);
  tabs->addPage(envTab, "Environment");

  // --- Transfer ---
  auto * spinPar = new QSpinBox; spinPar->setRange(1, 9); spinPar->setValue(gParallelMax);
  auto xferStore = std::make_shared<presets::Store>(presets::store());
  tabs->addPage(presets::preferencesPage(&d, xferStore, context.here), "Transfer");
  const int transferPage = tabs->count() - 1;

  // --- Endurance: WinSCP's "Automatic reconnect" ---
  auto * enTab = new QWidget; auto * enLay = new QVBoxLayout(enTab);
  // how transfers are resumed: one setting for all presets
  auto * resumeBox = new QGroupBox("Enable transfer resume/transfer to temporary filename for"); auto * resumeLay = new QHBoxLayout(resumeBox);
  auto * resumeOn = new QRadioButton("A&ll files"); auto * resumeSmart = new QRadioButton("Files abo&ve:"); auto * resumeOff = new QRadioButton("Di&sable");
  resumeOn->setObjectName("resumeOn"); resumeSmart->setObjectName("resumeSmart"); resumeOff->setObjectName("resumeOff");
  auto * resumeAbove = new QSpinBox; resumeAbove->setObjectName("resumeThreshold"); resumeAbove->setRange(0, 100000000); resumeAbove->setSuffix(" KB");
  resumeAbove->setValue((int)xferStore->standard.resumeThresholdKB);
  (xferStore->standard.resume == 0 ? resumeOn : xferStore->standard.resume == 2 ? resumeOff : resumeSmart)->setChecked(true);
  resumeAbove->setEnabled(resumeSmart->isChecked()); QObject::connect(resumeSmart, &QRadioButton::toggled, resumeAbove, &QWidget::setEnabled);
  resumeLay->addWidget(resumeOn); resumeLay->addWidget(resumeSmart); resumeLay->addWidget(resumeAbove); resumeLay->addWidget(resumeOff); resumeLay->addStretch(1);
  enLay->addWidget(resumeBox);
  auto * enBox = new QGroupBox("Automatic reconnect");
  auto * enGrid = new QGridLayout(enBox);
  auto secs = [](const char * name, int ms, int fallback) {
    auto * sp = new QSpinBox; sp->setObjectName(name); sp->setRange(1, 300); sp->setValue(ms > 0 ? ms / 1000 : fallback); return sp; };
  auto * cbXfer = new QCheckBox("&Automatically reconnect session, if it breaks during transfer"); cbXfer->setObjectName("reopenAutoCheck");
  cbXfer->setChecked(gEndurance.reopenAuto > 0);
  auto * spXfer = secs("reopenAuto", gEndurance.reopenAuto, 5);
  auto * cbIdle = new QCheckBox("Automatically reconnect session, if it breaks &while idle"); cbIdle->setObjectName("reopenAutoIdleCheck");
  cbIdle->setChecked(gReopenAutoIdleMs > 0);
  auto * spIdle = secs("reopenAutoIdle", gReopenAutoIdleMs, 9);
  auto * cbStall = new QCheckBox("Automatically reconnect session, if it &stalls"); cbStall->setObjectName("reopenAutoStallCheck");
  cbStall->setChecked(gEndurance.reopenAutoStall > 0);
  auto * spStall = secs("reopenAutoStall", gEndurance.reopenAutoStall, 60);
  auto * spKeep = new QSpinBox; spKeep->setObjectName("reopenTimeout"); spKeep->setRange(0, 86400);
  spKeep->setSpecialValueText("Unlimited"); spKeep->setValue(gReopenTimeoutMs / 1000);
  int row = 0;
  auto addPair = [&](QCheckBox * cb, QSpinBox * sp, const char * label) {
    enGrid->addWidget(cb, row++, 0, 1, 3);
    auto * l = new QLabel(label); l->setBuddy(sp);
    enGrid->addWidget(l, row, 0, Qt::AlignRight); enGrid->addWidget(sp, row, 1); enGrid->addWidget(new QLabel("seconds"), row++, 2);
    auto sync = [cb, sp, l] { sp->setEnabled(cb->isChecked()); l->setEnabled(cb->isChecked()); };
    sync(); QObject::connect(cb, &QCheckBox::toggled, sp, sync);
  };
  addPair(cbXfer, spXfer, "&Reconnect after:");
  addPair(cbIdle, spIdle, "Reco&nnect after:");
  addPair(cbStall, spStall, "Re&connect after:");
  { auto * l = new QLabel("&Keep reconnecting for:"); l->setBuddy(spKeep);
    enGrid->addWidget(l, row, 0, Qt::AlignRight); enGrid->addWidget(spKeep, row, 1); enGrid->addWidget(new QLabel("seconds"), row++, 2); }
  enGrid->setColumnStretch(3, 1);
  enLay->addWidget(enBox); enLay->addStretch(1);
  tabs->addPage(enTab, "Endurance");

  // --- Panels ---
  auto * pnTab = new QWidget; auto * pnLay = new QVBoxLayout(pnTab);
  auto * cbAlt = new QCheckBox("Alternating row colors"); cbAlt->setChecked(gAltColors);
  auto * cmpBox = new QGroupBox("Compare directories");
  auto * cmpLay = new QVBoxLayout(cmpBox);
  auto * cbCmpTime = new QCheckBox("Compare by &time (mark the newer file)"); cbCmpTime->setChecked(gCompareByTime);
  auto * cbCmpSize = new QCheckBox("Compare by &size (mark files whose sizes differ)"); cbCmpSize->setChecked(gCompareBySize);
  auto * cmpHint = new QLabel("Files that exist in one panel only are always marked.");
  cmpHint->setStyleSheet("color: gray;");
  cmpLay->addWidget(cbCmpTime); cmpLay->addWidget(cbCmpSize); cmpLay->addWidget(cmpHint);
  auto * comBox = new QGroupBox("Common"); auto * comLay = new QVBoxLayout(comBox);
  comLay->addWidget(cbHidden); comLay->addWidget(cbAlt);
  pnLay->addWidget(comBox); pnLay->addWidget(cmpBox); pnLay->addStretch(1);
  tabs->addPage(pnTab, "Panels");

  // --- Editors: WinSCP's editor list ---
  auto * edTab = new QWidget; auto * edLay = new QVBoxLayout(edTab);
  auto * edBox = new QGroupBox("Editor preference");
  auto * edBoxLay = new QVBoxLayout(edBox);
  auto * edList = new QTreeWidget; edList->setObjectName("editorList");
  edList->setRootIsDecorated(false); edList->setHeaderLabels({ "Editor", "Mask" });
  edList->setColumnWidth(0, 260);
  auto edItems = std::make_shared<std::vector<exteditor::Editor>>(gEditors);
  auto fillEd = [edList, edItems](int select) {
    edList->clear();
    for (const exteditor::Editor & e : *edItems)
      edList->addTopLevelItem(new QTreeWidgetItem({ QString::fromStdString(exteditor::describe(e)), QString::fromStdString(e.mask) }));
    if (select >= 0 && select < edList->topLevelItemCount()) edList->setCurrentItem(edList->topLevelItem(select));
  };
  fillEd(0);
  auto * edBtns = new QGridLayout;
  auto * edAdd = new QPushButton("&Add\xE2\x80\xA6"); auto * edEdit = new QPushButton("&Edit\xE2\x80\xA6");
  auto * edUp = new QPushButton("&Up"); auto * edDown = new QPushButton("&Down"); auto * edRemove = new QPushButton("&Remove");
  edBtns->addWidget(edAdd, 0, 0); edBtns->addWidget(edEdit, 0, 1); edBtns->addWidget(edUp, 0, 3); edBtns->addWidget(edRemove, 1, 0); edBtns->addWidget(edDown, 1, 3);
  edBtns->setColumnStretch(2, 1);
  edBoxLay->addWidget(edList, 1); edBoxLay->addLayout(edBtns);
  auto edCur = [edList] { return edList->indexOfTopLevelItem(edList->currentItem()); };
  auto syncEd = [=] {
    const int i = edCur(), n = (int)edItems->size();
    edEdit->setEnabled(i >= 0); edUp->setEnabled(i > 0); edDown->setEnabled(i >= 0 && i < n - 1);
    edRemove->setEnabled(i >= 0 && n > 1);    // the list is never empty
  };
  syncEd();
  QObject::connect(edList, &QTreeWidget::currentItemChanged, &d, syncEd);
  QObject::connect(edAdd, &QPushButton::clicked, &d, [=, &d] {
    exteditor::Editor e; e.kind = exteditor::External;
    if (!editEditorDialog(&d, e, true)) return;
    int i = edCur(); if (i < 0) i = (int)edItems->size();       // WinSCP: before the selected editor
    edItems->insert(edItems->begin() + i, e); fillEd(i); syncEd();
  });
  auto editCur = [=, &d] {
    const int i = edCur(); if (i < 0) return;
    exteditor::Editor e = (*edItems)[i];
    if (editEditorDialog(&d, e, false)) { (*edItems)[i] = e; fillEd(i); syncEd(); }
  };
  QObject::connect(edEdit, &QPushButton::clicked, &d, editCur);
  QObject::connect(edList, &QTreeWidget::itemDoubleClicked, &d, editCur);
  QObject::connect(edUp, &QPushButton::clicked, &d, [=] { const int i = edCur(); if (i > 0) { std::swap((*edItems)[i], (*edItems)[i - 1]); fillEd(i - 1); syncEd(); } });
  QObject::connect(edDown, &QPushButton::clicked, &d, [=] { const int i = edCur(); if (i >= 0 && i + 1 < (int)edItems->size()) { std::swap((*edItems)[i], (*edItems)[i + 1]); fillEd(i + 1); syncEd(); } });
  QObject::connect(edRemove, &QPushButton::clicked, &d, [=] { const int i = edCur(); if (i >= 0 && edItems->size() > 1) { edItems->erase(edItems->begin() + i); fillEd(qMin(i, (int)edItems->size() - 1)); syncEd(); } });
  auto * edHint = new QLabel("F4 (Edit) opens a file in the first editor whose mask matches its name. A remote file opened "
                             "in an external editor is uploaded again each time it is saved.");
  edHint->setWordWrap(true); edHint->setStyleSheet("color: gray;");
  edLay->addWidget(edBox, 1); edLay->addWidget(edHint);
  tabs->addPage(edTab, "Editors");

  // --- Security: the master password protecting the saved sites' passwords ---
  auto * secTab = new QWidget; auto * secLay = new QVBoxLayout(secTab);
  auto * secState = new QLabel; secState->setWordWrap(true);
  auto * secBtn = new QPushButton; secBtn->setObjectName("masterButton");
  secrets::askAgain();      // what the page says is how it is now
  auto * secHint = new QLabel(QString(secrets::keychainSupported()
                              ? "Without a master password, the passwords of saved sites (also tunnel and proxy passwords) are kept "
#ifdef Q_OS_MACOS
                                "in the macOS Keychain, one item per site (\"FreeSCP: <site>\" in Keychain Access): nothing to type. "
#else
                                "in the desktop's keyring (GNOME Keyring, KWallet, KeePassXC), one item per site (\"FreeSCP: <site>\"). "
#endif
                              : "")
                              + "With a master password they are stored encrypted (AES-256) with a key made from it instead; you are "
                                "asked for it once per start, when a saved password is first needed.");
  secHint->setWordWrap(true); secHint->setStyleSheet("color: gray;");
  auto * secKeychain = new QCheckBox(
#ifdef Q_OS_MACOS
    "Keep saved passwords in the macOS &Keychain"
#else
    "&Keep saved passwords in the desktop's keyring"
#endif
    ); secKeychain->setObjectName("useKeychain");
  secKeychain->setVisible(secrets::keychainSupported());
  auto refreshSec = [secState, secBtn, secKeychain] {
    const bool on = secrets::masterEnabled();
    secState->setText(secrets::stateText());
    secBtn->setText(on ? "Change or remove the &master password\xE2\x80\xA6" : "Set a &master password\xE2\x80\xA6");
    const QSignalBlocker block(secKeychain);
    secKeychain->setChecked(secrets::keychainWanted());
    secKeychain->setEnabled(!on && (secrets::keychainAvailable() || secrets::keychainWanted()));
  };
  refreshSec();
  QObject::connect(secBtn, &QPushButton::clicked, &d, [&d, refreshSec] { secrets::showMasterPasswordDialog(&d); refreshSec(); });
  QObject::connect(secKeychain, &QCheckBox::toggled, &d, [&d, refreshSec](bool on) {
    QString error;
    if (!secrets::setUseKeychain(on, &error))
    {
      if (on) appMessage(&d, "Preferences", error);
      // a keyring that is gone for good must not keep the user from saving sites without it
      else if (appMessage(&d, "Preferences", error + "\n\nTurn it off all the same? The passwords that are in it stay there; "
                          "new ones are stored unprotected, as typed.", QMessageBox::Yes | QMessageBox::No, QMessageBox::No) == QMessageBox::Yes)
        secrets::setUseKeychain(false, &error, true);
    }
    refreshSec();
  });
  auto * secBtnRow = new QHBoxLayout; secBtnRow->addWidget(secBtn); secBtnRow->addStretch(1);
  secLay->addWidget(secState); secLay->addWidget(secKeychain); secLay->addLayout(secBtnRow); secLay->addSpacing(8); secLay->addWidget(secHint);
  // SSH agent: which socket. Empty = the environment's SSH_AUTH_SOCK, which is right almost always.
  auto * agBox = new QGroupBox("SSH agent");
  auto * agLay = new QVBoxLayout(agBox);
  auto * agRow = new QHBoxLayout;
  auto * agEdit = new QLineEdit(QSettings().value("ssh/agentSocket").toString()); agEdit->setObjectName("agentSocket");
  const QString envSock = qEnvironmentVariable("SSH_AUTH_SOCK");
  agEdit->setPlaceholderText(envSock.isEmpty() ? "SSH_AUTH_SOCK is not set" : envSock);
  agEdit->setClearButtonEnabled(true);
  auto * agLabel = new QLabel("Agent &socket:"); agLabel->setBuddy(agEdit);
  agRow->addWidget(agLabel); agRow->addWidget(agEdit, 1);
  auto * agHint = new QLabel("FreeSCP uses the keys of the SSH agent you already run (ssh-agent, KeePassXC, 1Password, "
                             "Secretive, gpg-agent\xE2\x80\xA6) and never starts one. Leave this empty to use the "
                             "SSH_AUTH_SOCK environment variable; enter the socket's path if your agent uses another "
                             "one, or if applications started from the desktop do not get the variable.");
  agHint->setWordWrap(true); agHint->setStyleSheet("color: gray;");
  agLay->addLayout(agRow); agLay->addWidget(agHint);
  secLay->addSpacing(10); secLay->addWidget(agBox); secLay->addStretch(1);
  tabs->addPage(secTab, "Security");

  // --- Commands: WinSCP's custom commands ---
  auto ccItems = std::make_shared<customcommands::List>(*context.commands);
  tabs->addPage(customcommands::preferencesPage(&d, ccItems, context.shortcutsInUse), "Commands");
  const int commandsPage = tabs->count() - 1;
  auto * upTab = new QWidget; auto * upLay = new QVBoxLayout(upTab);
  upLay->addWidget(cbUpd); upLay->addWidget(updHint); upLay->addStretch(1);
  tabs->addPage(upTab, "Updates");
  auto * bgTab = new QWidget; auto * bgLay = new QVBoxLayout(bgTab);
  auto * bgBox = new QGroupBox("Background transfers"); auto * bgRow = new QHBoxLayout(bgBox);
  auto * bgLabel = new QLabel("&Maximal number of transfers at the same time:"); bgLabel->setBuddy(spinPar);
  spinPar->setFixedWidth(70); bgRow->addWidget(bgLabel); bgRow->addStretch(1); bgRow->addWidget(spinPar); bgLay->addWidget(bgBox); bgLay->addStretch(1);
  tabs->addPage(bgTab, "Background");
  // the pages of prefpages.cpp
  QList<PrefPage> pages { loggingPage(&d) };
  for (const PrefPage & p : pages) tabs->addPage(p.widget, p.name);
  tabs->arrange({ "Environment", "Panels", "Editors", "Transfer", "Transfer/Background", "Transfer/Endurance", "Security", "Logging", "Commands", "Updates" });
  tabs->setCurrentIndex(context.page == Page::Commands ? commandsPage : context.page == Page::Transfer ? transferPage : 0);
  { bool okIdx = false; const int forced = qEnvironmentVariable("WINSCP_PREFS_TAB").toInt(&okIdx);   // dev: render a given page
    if (okIdx && forced >= 0 && forced < tabs->count()) tabs->setCurrentIndex(forced); }

  auto * bb = new QDialogButtonBox(QDialogButtonBox::Ok | QDialogButtonBox::Cancel);
  outer->addWidget(bb);
  bb->button(QDialogButtonBox::Ok)->setObjectName("dialogOk");
  QObject::connect(bb, &QDialogButtonBox::accepted, &d, [&] {
    for (int i = 0; i < pages.size(); ++i)
      if (const QString problem = pages[i].check ? pages[i].check() : QString(); !problem.isEmpty())
      { tabs->setCurrentIndex(tabs->count() - (int)pages.size() + i); appMessage(&d, "Preferences", problem); return; }
    d.accept();
  });
  QObject::connect(bb, &QDialogButtonBox::rejected, &d, &QDialog::reject);
  if (execDialog(d, "preferences") != QDialog::Accepted) return false;
  gShowHidden = cbHidden->isChecked(); gConfirmDelete = cbDel->isChecked();
  gConfirmOverwrite = cbOvr->isChecked(); gParallelMax = spinPar->value(); engine::setQueueLimit(gParallelMax); gAltColors = cbAlt->isChecked();
  gCompareByTime = cbCmpTime->isChecked(); gCompareBySize = cbCmpSize->isChecked();
  updates::setEnabled(cbUpd->isChecked());
  QSettings s;
  s.setValue("ssh/agentSocket", agEdit->text().trimmed());
  engine::setAgentSocket(s8(agEdit->text().trimmed()));
  s.setValue("prefs/confirmTransfer", cbTrf->isChecked());
  s.setValue("prefs/showHidden", gShowHidden); s.setValue("prefs/confirmDelete", gConfirmDelete);
  s.setValue("prefs/confirmOverwrite", gConfirmOverwrite); s.setValue("prefs/parallelMax", gParallelMax);
  gNotifications = cbNote->isChecked(); s.setValue("prefs/notifications", gNotifications);
  s.setValue("prefs/altColors", gAltColors); s.setValue("workspace/auto", cbWork->isChecked());
  s.setValue("prefs/compareByTime", gCompareByTime); s.setValue("prefs/compareBySize", gCompareBySize);
  gEditors = *edItems; saveEditors(gEditors);
  *context.commands = *ccItems; customcommands::save(*context.commands);
  gEndurance.reopenAuto = cbXfer->isChecked() ? spXfer->value() * 1000 : 0;
  gEndurance.reopenAutoStall = cbStall->isChecked() ? spStall->value() * 1000 : 0;
  gReopenAutoIdleMs = cbIdle->isChecked() ? spIdle->value() * 1000 : 0;
  gReopenTimeoutMs = spKeep->value() * 1000;
  gEndurance.reopenTimeout = gReopenTimeoutMs;
  engine::setEndurance(gEndurance);
  s.setValue("endurance/reopenAuto", gEndurance.reopenAuto); s.setValue("endurance/reopenAutoStall", gEndurance.reopenAutoStall);
  s.setValue("endurance/reopenAutoIdle", gReopenAutoIdleMs); s.setValue("endurance/reopenTimeout", gReopenTimeoutMs);
  xferStore->standard.resume = resumeOn->isChecked() ? 0 : resumeOff->isChecked() ? 2 : 1;
  xferStore->standard.resumeThresholdKB = resumeAbove->value();
  context.presetsChanged = !presets::same(*xferStore, presets::store());
  if (context.presetsChanged) presets::setStore(*xferStore);
  for (const PrefPage & p : pages) p.apply(s);
  return true;
}

} // namespace preferences
