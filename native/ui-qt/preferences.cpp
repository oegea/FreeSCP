//---------------------------------------------------------------------------
// preferences.cpp - see preferences.h.
//---------------------------------------------------------------------------
#include "preferences.h"
#include "extensions.h"
#include "history.h"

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
#include "uioptions.h"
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
    e.text = e.kind == exteditor::External && s.value("text", false).toBool();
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
    if (list[i].text) s.setValue("text", true);
  }
  s.endArray();
  s.sync();
}
// WinSCP's Add / Edit Editor dialog: which editor, and for which files.
bool editEditorDialog(QWidget * parent, exteditor::Editor & e, bool adding)
{
  QDialog d(parent);
  d.setWindowTitle(adding ? T("Add Editor") : T("Edit Editor"));
  auto * lay = new QVBoxLayout(&d);
  auto * edBox = new QGroupBox(T("Editor"));
  auto * edGrid = new QGridLayout(edBox);
  auto * rbInternal = new QRadioButton(T("&Internal editor")); rbInternal->setObjectName("editorInternal");
  auto * rbExternal = new QRadioButton(T("&External editor:")); rbExternal->setObjectName("editorExternal");
  auto * rbAssoc = new QRadioButton(T("&Associated application")); rbAssoc->setObjectName("editorAssociated");
  auto * cmd = new QLineEdit(QString::fromStdString(e.command)); cmd->setObjectName("editorCommand");
#ifdef __APPLE__
  cmd->setPlaceholderText("/Applications/BBEdit.app");
#else
  cmd->setPlaceholderText("gedit !.!");
#endif
  auto * browse = new QPushButton(T("B&rowse\xE2\x80\xA6"));
  edGrid->addWidget(rbInternal, 0, 0, 1, 3);
  edGrid->addWidget(rbExternal, 1, 0, 1, 3);
  auto * cmdRow = new QHBoxLayout; cmdRow->addSpacing(20); auto * cmdBox = history::dropDown(&d, cmd, "ExternalEditor"); cmdRow->addWidget(cmdBox, 1); cmdRow->addWidget(browse);
  edGrid->addLayout(cmdRow, 2, 0, 1, 3);
  auto * cmdHint = new QLabel(T("The file is passed at the end of the command, or where !.! is written.")
#ifdef __APPLE__
                              + " " + T("An application (.app) opens the file in its running window.")
#endif
                              );
  cmdHint->setWordWrap(true); cmdHint->setStyleSheet("color: gray;");
  edGrid->addWidget(cmdHint, 3, 0, 1, 3);
  edGrid->addWidget(rbAssoc, 4, 0, 1, 3);
  edGrid->setColumnStretch(2, 1);
  (e.kind == exteditor::External ? rbExternal : e.kind == exteditor::Associated ? rbAssoc : rbInternal)->setChecked(true);
  auto * maskBox = new QGroupBox(T("Editor autoselection"));
  auto * maskLay = new QVBoxLayout(maskBox);
  auto * mask = new QLineEdit(QString::fromStdString(e.mask)); mask->setObjectName("editorMask");
  auto * maskLabel = new QLabel(T("Use this editor for &following files:")); maskLabel->setBuddy(mask);
  auto * maskHint = new QLabel(T("For example *.php; *.html. *.* is every file. The first editor of the list whose mask matches is used."));
  maskHint->setWordWrap(true); maskHint->setStyleSheet("color: gray;");
  maskLay->addWidget(maskLabel); maskLay->addWidget(mask); maskLay->addWidget(maskHint);
  auto * outBox = new QGroupBox(T("External editor options (affects editing remote files only)"));
  auto * asText = new QCheckBox(T("Force &text transfer mode for files edited in external editor")); asText->setObjectName("editorText"); asText->setChecked(e.text);
  auto * outLay = new QVBoxLayout(outBox); outLay->addWidget(asText);
  lay->addWidget(edBox); lay->addWidget(maskBox); lay->addWidget(outBox);
  auto * bb = new QDialogButtonBox(QDialogButtonBox::Ok | QDialogButtonBox::Cancel);
  lay->addWidget(bb);
  auto sync = [=] { cmdBox->setEnabled(rbExternal->isChecked()); cmd->setEnabled(rbExternal->isChecked()); browse->setEnabled(rbExternal->isChecked()); outBox->setEnabled(rbExternal->isChecked()); };
  sync();
  for (QRadioButton * r : { rbInternal, rbExternal, rbAssoc }) QObject::connect(r, &QRadioButton::toggled, &d, sync);
  QObject::connect(browse, &QPushButton::clicked, &d, [&d, cmd] {
#ifdef __APPLE__
    const QString start = "/Applications";
#else
    const QString start = "/usr/bin";
#endif
    const QString f = QFileDialog::getOpenFileName(&d, T("Select editor"), start);
    if (!f.isEmpty()) cmd->setText(QString::fromStdString(exteditor::quoteIfNeeded(f.toStdString())));
  });
  QObject::connect(bb, &QDialogButtonBox::accepted, &d, [&] {
    if (rbExternal->isChecked() && exteditor::splitCommand(cmd->text().toStdString()).empty())
    { appMessage(&d, T("Editor"), T("Enter the external editor's command, or select it with Browse.")); return; }
    if (mask->text().trimmed().isEmpty()) { appMessage(&d, T("Editor"), T("Enter the files this editor is used for (*.* for every file).")); return; }
    d.accept();
  });
  QObject::connect(bb, &QDialogButtonBox::rejected, &d, &QDialog::reject);
  d.resize(500, d.sizeHint().height());
  if (execDialog(d, "editorpref") != QDialog::Accepted) return false;
  e.kind = rbExternal->isChecked() ? exteditor::External : rbAssoc->isChecked() ? exteditor::Associated : exteditor::Internal;
  e.command = (e.kind == exteditor::External) ? cmd->text().trimmed().toStdString() : std::string();
  e.mask = mask->text().trimmed().toStdString();
  e.text = e.kind == exteditor::External && asText->isChecked();
  return true;
}

namespace preferences {

void decideDefaults()
{
  QSettings s; s.setFallbacksEnabled(false);          // (macOS: not what all applications have in common)
  // (a file that is damaged or cannot be read says nothing about who is new; load() takes the old default then)
  if (s.status() != QSettings::NoError || s.contains("prefs/showHidden")) return;
  s.setValue("prefs/showHidden", !s.allKeys().isEmpty());
}

void load()
{
  QSettings s;
  gShowHidden = s.value("prefs/showHidden", true).toBool();
  gConfirmDelete = s.value("prefs/confirmDelete", true).toBool();
  gConfirmOverwrite = s.value("prefs/confirmOverwrite", true).toBool();
  gConfirmResume = s.value("prefs/confirmResume", true).toBool();
  engine::setConfirmations(gConfirmOverwrite, gConfirmResume);
  gParallelMax = qBound(1, s.value("prefs/parallelMax", 2).toInt(), 9);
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
  loadLogging(s); loadInterface(s); loadWindow(s);
}

bool show(Context & context)
{
  QDialog d(context.parent); d.setWindowTitle(T("Preferences")); d.resize(760, 520);
  auto * outer = new QVBoxLayout(&d);
  auto * tabs = new NavPages; outer->addWidget(tabs, 1);

  // the pages of prefpages.cpp, and their places
  QList<PrefPage> pages; QList<int> places;
  auto addPage = [&](const PrefPage & p) { places << tabs->count(); pages << p; tabs->addPage(p.widget, p.name); };

  // --- Environment ---
  auto * envTab = new QWidget; auto * envLay = new QVBoxLayout(envTab);
  auto * cbTrf = new QCheckBox(T("&Transferring of files")); cbTrf->setObjectName("confirmTransfer"); cbTrf->setChecked(QSettings().value("prefs/confirmTransfer", true).toBool());
  auto * cbOvr = new QCheckBox(T("&Overwriting of files")); cbOvr->setObjectName("confirmOverwrite"); cbOvr->setChecked(gConfirmOverwrite);
  auto * cbDel = new QCheckBox(T("&Deleting of files (recommended)")); cbDel->setChecked(gConfirmDelete);
  auto * cbUpd = new QCheckBox(T("Check for new &versions at startup")); cbUpd->setChecked(updates::enabled());
  auto * updHint = new QLabel(T("Asks GitHub for the latest version number, at most once a day. Nothing about you "
                              "or this computer is sent. A new version is only downloaded and installed when you say so."));
  updHint->setWordWrap(true); updHint->setStyleSheet("color: gray; margin-left: 22px;");
  auto * confBox = new QGroupBox(T("Confirmations")); auto * confLay = new QVBoxLayout(confBox);
  confLay->addWidget(cbTrf); confLay->addWidget(cbOvr); confLay->addWidget(cbDel);
  auto confirm = [&](const QString & text, const char * name, bool on) { auto * c = new QCheckBox(text); c->setObjectName(name); c->setChecked(on); confLay->addWidget(c); return c; };
  auto * cbResume = confirm(T("Trans&fer resuming"), "confirmResume", gConfirmResume);
  auto * cbDrop = confirm(T("D&rag && drop operations"), "confirmDrop", gUi.confirmDrop);
  auto * cbClose = confirm(T("Closing sessions when exiting appli&cation"), "confirmClosing", gUi.confirmClosing);
  auto * cbShell = confirm(T("Opening separate &shell session"), "confirmShell", QSettings().value("prefs/confirmCommandSession", true).toBool());
  auto * cbSync = confirm(T("Sync&hronization summary"), "syncSummary", gUi.syncSummary);
  envLay->addWidget(confBox);
  auto * noteBox = new QGroupBox(T("Notifications")); auto * noteLay = new QVBoxLayout(noteBox);
  auto * cbNote = new QCheckBox(T("Show &notifications when background transfers finish")); cbNote->setObjectName("notifications"); cbNote->setChecked(gNotifications);
  auto * cbBeep = new QCheckBox(T("&Beep when work finishes, if it lasted more than")); cbBeep->setObjectName("beep"); cbBeep->setChecked(gUi.beep);
  auto * spBeep = new QSpinBox; spBeep->setObjectName("beepAfter"); spBeep->setRange(0, 999); spBeep->setValue(gUi.beepAfter); spBeep->setSuffix(" s"); spBeep->setEnabled(gUi.beep);
  QObject::connect(cbBeep, &QCheckBox::toggled, spBeep, &QWidget::setEnabled);
  auto * beepRow = new QHBoxLayout; beepRow->addWidget(cbBeep); beepRow->addWidget(spBeep); beepRow->addStretch(1); noteLay->addLayout(beepRow);
  noteLay->addWidget(cbNote); envLay->addWidget(noteBox);
  envLay->addStretch(1);
  tabs->addPage(envTab, TN("Environment"));

  // --- Transfer ---
  auto xferStore = std::make_shared<presets::Store>(presets::store());
  tabs->addPage(presets::preferencesPage(&d, xferStore, context.here), TN("Transfer"));
  const int transferPage = tabs->count() - 1;

  // --- Endurance: WinSCP's "Automatic reconnect" ---
  auto * enTab = new QWidget; auto * enLay = new QVBoxLayout(enTab);
  // how transfers are resumed: one setting for all presets
  auto * resumeBox = new QGroupBox(T("Enable transfer resume/transfer to temporary filename for")); auto * resumeLay = new QHBoxLayout(resumeBox);
  auto * resumeOn = new QRadioButton(T("A&ll files")); auto * resumeSmart = new QRadioButton(T("Files abo&ve:")); auto * resumeOff = new QRadioButton(T("Di&sable"));
  resumeOn->setObjectName("resumeOn"); resumeSmart->setObjectName("resumeSmart"); resumeOff->setObjectName("resumeOff");
  auto * resumeAbove = new QSpinBox; resumeAbove->setObjectName("resumeThreshold"); resumeAbove->setRange(0, 100000000); resumeAbove->setSuffix(" KB");
  resumeAbove->setValue((int)xferStore->standard.resumeThresholdKB);
  (xferStore->standard.resume == 0 ? resumeOn : xferStore->standard.resume == 2 ? resumeOff : resumeSmart)->setChecked(true);
  resumeAbove->setEnabled(resumeSmart->isChecked()); QObject::connect(resumeSmart, &QRadioButton::toggled, resumeAbove, &QWidget::setEnabled);
  resumeLay->addWidget(resumeOn); resumeLay->addWidget(resumeSmart); resumeLay->addWidget(resumeAbove); resumeLay->addWidget(resumeOff); resumeLay->addStretch(1);
  enLay->addWidget(resumeBox);
  auto * enBox = new QGroupBox(T("Automatic reconnect"));
  auto * enGrid = new QGridLayout(enBox);
  auto secs = [](const char * name, int ms, int fallback) {
    auto * sp = new QSpinBox; sp->setObjectName(name); sp->setRange(1, 300); sp->setValue(ms > 0 ? ms / 1000 : fallback); return sp; };
  auto * cbXfer = new QCheckBox(T("&Automatically reconnect session, if it breaks during transfer")); cbXfer->setObjectName("reopenAutoCheck");
  cbXfer->setChecked(gEndurance.reopenAuto > 0);
  auto * spXfer = secs("reopenAuto", gEndurance.reopenAuto, 5);
  auto * cbIdle = new QCheckBox(T("Automatically reconnect session, if it breaks &while idle")); cbIdle->setObjectName("reopenAutoIdleCheck");
  cbIdle->setChecked(gReopenAutoIdleMs > 0);
  auto * spIdle = secs("reopenAutoIdle", gReopenAutoIdleMs, 9);
  auto * cbStall = new QCheckBox(T("Automatically reconnect session, if it &stalls")); cbStall->setObjectName("reopenAutoStallCheck");
  cbStall->setChecked(gEndurance.reopenAutoStall > 0);
  auto * spStall = secs("reopenAutoStall", gEndurance.reopenAutoStall, 60);
  auto * spKeep = new QSpinBox; spKeep->setObjectName("reopenTimeout"); spKeep->setRange(0, 86400);
  spKeep->setSpecialValueText(T("Unlimited")); spKeep->setValue(gReopenTimeoutMs / 1000);
  int row = 0;
  auto addPair = [&](QCheckBox * cb, QSpinBox * sp, const QString & label) {
    enGrid->addWidget(cb, row++, 0, 1, 3);
    auto * l = new QLabel(label); l->setBuddy(sp);
    enGrid->addWidget(l, row, 0, Qt::AlignRight); enGrid->addWidget(sp, row, 1); enGrid->addWidget(new QLabel(T("seconds")), row++, 2);
    auto sync = [cb, sp, l] { sp->setEnabled(cb->isChecked()); l->setEnabled(cb->isChecked()); };
    sync(); QObject::connect(cb, &QCheckBox::toggled, sp, sync);
  };
  addPair(cbXfer, spXfer, T("&Reconnect after:"));
  addPair(cbIdle, spIdle, T("Reco&nnect after:"));
  addPair(cbStall, spStall, T("Re&connect after:"));
  { auto * l = new QLabel(T("&Keep reconnecting for:")); l->setBuddy(spKeep);
    enGrid->addWidget(l, row, 0, Qt::AlignRight); enGrid->addWidget(spKeep, row, 1); enGrid->addWidget(new QLabel(T("seconds")), row++, 2); }
  enGrid->setColumnStretch(3, 1);
  enLay->addWidget(enBox); enLay->addStretch(1);
  tabs->addPage(enTab, TN("Endurance"));

  addPage(panelsPage(&d));

  // --- Editors: WinSCP's editor list ---
  auto * edTab = new QWidget; auto * edLay = new QVBoxLayout(edTab);
  auto * edBox = new QGroupBox(T("Editor preference"));
  auto * edBoxLay = new QVBoxLayout(edBox);
  auto * edList = new QTreeWidget; edList->setObjectName("editorList");
  edList->setRootIsDecorated(false); edList->setHeaderLabels({ T("Editor"), T("Mask") });
  edList->setColumnWidth(0, 260);
  auto edItems = std::make_shared<std::vector<exteditor::Editor>>(gEditors);
  auto fillEd = [edList, edItems](int select) {
    edList->clear();
    for (const exteditor::Editor & e : *edItems)
      edList->addTopLevelItem(new QTreeWidgetItem({ e.kind == exteditor::External ? QString::fromStdString(e.command) : T(exteditor::describe(e).c_str()), QString::fromStdString(e.mask) }));
    if (select >= 0 && select < edList->topLevelItemCount()) edList->setCurrentItem(edList->topLevelItem(select));
  };
  fillEd(0);
  auto * edBtns = new QGridLayout;
  auto * edAdd = new QPushButton(T("&Add\xE2\x80\xA6")); auto * edEdit = new QPushButton(T("&Edit\xE2\x80\xA6"));
  auto * edUp = new QPushButton(T("&Up")); auto * edDown = new QPushButton(T("&Down")); auto * edRemove = new QPushButton(T("&Remove"));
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
  auto * edHint = new QLabel(T("F4 (Edit) opens a file in the first editor whose mask matches its name. A remote file opened "
                             "in an external editor is uploaded again each time it is saved."));
  edHint->setWordWrap(true); edHint->setStyleSheet("color: gray;");
  edLay->addWidget(edBox, 1); edLay->addWidget(edHint);
  tabs->addPage(edTab, TN("Editors"));
  const int editorsPage = tabs->count() - 1;

  // --- Security: the master password protecting the saved sites' passwords ---
  auto * secTab = new QWidget; auto * secLay = new QVBoxLayout(secTab);
  auto * secState = new QLabel; secState->setWordWrap(true);
  auto * secBtn = new QPushButton; secBtn->setObjectName("masterButton");
  secrets::askAgain();      // what the page says is how it is now
#ifdef Q_OS_MACOS
  const QString secWhere = T("Without a master password, the passwords of saved sites (also tunnel and proxy passwords) are kept "
                             "in the macOS Keychain, one item per site (\"FreeSCP: <site>\" in Keychain Access): nothing to type.");
#else
  const QString secWhere = T("Without a master password, the passwords of saved sites (also tunnel and proxy passwords) are kept "
                             "in the desktop's keyring (GNOME Keyring, KWallet, KeePassXC), one item per site (\"FreeSCP: <site>\").");
#endif
  auto * secHint = new QLabel((secrets::keychainSupported() ? secWhere + " " : QString())
                              + T("With a master password they are stored encrypted (AES-256) with a key made from it instead; you are "
                                  "asked for it once per start, when a saved password is first needed."));
  secHint->setWordWrap(true); secHint->setStyleSheet("color: gray;");
  auto * secKeychain = new QCheckBox(
#ifdef Q_OS_MACOS
    T("Keep saved passwords in the macOS &Keychain")
#else
    T("&Keep saved passwords in the desktop's keyring")
#endif
    ); secKeychain->setObjectName("useKeychain");
  secKeychain->setVisible(secrets::keychainSupported());
  // the master password itself, if the user does not want to type it at every start
  auto * secRemember = new QCheckBox(secrets::keychainSupported() ? T("&Remember the master password in %1", secrets::keychainName()) : T("&Remember the master password")); secRemember->setObjectName("rememberMaster");
  secRemember->setToolTip(T("It is then not asked for anymore. Your saved passwords are protected as well as the keychain is, not better."));
  auto * secNoKeychain = new QLabel; secNoKeychain->setWordWrap(true); secNoKeychain->setStyleSheet("color: gray;");
  auto refreshSec = [=] {
    const bool on = secrets::masterEnabled();
    secState->setText(secrets::stateText());
    secBtn->setText(on ? T("Change or remove the &master password\xE2\x80\xA6") : T("Set a &master password\xE2\x80\xA6"));
    const QSignalBlocker block(secKeychain);
    secKeychain->setChecked(secrets::keychainWanted());
    const QSignalBlocker blockToo(secRemember); QString why; const bool can = secrets::canRememberMaster(&why);
    secRemember->setVisible(on); secRemember->setChecked(secrets::masterRemembered()); secRemember->setEnabled(can || secrets::masterRemembered());
    secNoKeychain->setVisible(on && !can); secNoKeychain->setText(T("It would have to be kept in a keychain. %1", why));
    secKeychain->setEnabled(!on && (secrets::keychainAvailable() || secrets::keychainWanted()));
  };
  refreshSec();
  QObject::connect(secBtn, &QPushButton::clicked, &d, [&d, refreshSec] { secrets::showMasterPasswordDialog(&d); refreshSec(); });
  QObject::connect(secKeychain, &QCheckBox::toggled, &d, [&d, refreshSec](bool on) {
    QString error;
    if (!secrets::setUseKeychain(on, &error))
    {
      if (on) appMessage(&d, T("Preferences"), error);
      // a keyring that is gone for good must not keep the user from saving sites without it
      else if (appMessage(&d, T("Preferences"), T("%1\n\nTurn it off all the same? The passwords that are in it stay there; new ones are stored unprotected, as typed.", error), QMessageBox::Yes | QMessageBox::No, QMessageBox::No) == QMessageBox::Yes)
        secrets::setUseKeychain(false, &error, true);
    }
    refreshSec();
  });
  QObject::connect(secRemember, &QCheckBox::toggled, &d, [&d, refreshSec](bool on) {
    QString error;
    if (!secrets::setMasterRemembered(on, &d, &error) && !error.isEmpty())
      appMessage(&d, T("Preferences"), T("The master password could not be stored. It is not remembered: you will be asked for it again at the next start.\n\n%1", error));
    refreshSec();
  });
  auto * secBtnRow = new QHBoxLayout; secBtnRow->addWidget(secBtn); secBtnRow->addStretch(1);
  secLay->addWidget(secState); secLay->addWidget(secKeychain); secLay->addLayout(secBtnRow); secLay->addWidget(secRemember); secLay->addWidget(secNoKeychain); secLay->addSpacing(8); secLay->addWidget(secHint);
  // SSH agent: which socket. Empty = the environment's SSH_AUTH_SOCK, which is right almost always.
  auto * agBox = new QGroupBox(T("SSH agent"));
  auto * agLay = new QVBoxLayout(agBox);
  auto * agRow = new QHBoxLayout;
  auto * agEdit = new QLineEdit(QSettings().value("ssh/agentSocket").toString()); agEdit->setObjectName("agentSocket");
  const QString envSock = qEnvironmentVariable("SSH_AUTH_SOCK");
  agEdit->setPlaceholderText(envSock.isEmpty() ? T("SSH_AUTH_SOCK is not set") : envSock);
  agEdit->setClearButtonEnabled(true);
  auto * agLabel = new QLabel(T("Agent &socket:")); agLabel->setBuddy(agEdit);
  agRow->addWidget(agLabel); agRow->addWidget(agEdit, 1);
  auto * agHint = new QLabel(T("FreeSCP uses the keys of the SSH agent you already run (ssh-agent, KeePassXC, 1Password, "
                             "Secretive, gpg-agent\xE2\x80\xA6) and never starts one. Leave this empty to use the "
                             "SSH_AUTH_SOCK environment variable; enter the socket's path if your agent uses another "
                             "one, or if applications started from the desktop do not get the variable."));
  agHint->setWordWrap(true); agHint->setStyleSheet("color: gray;");
  agLay->addLayout(agRow); agLay->addWidget(agHint);
  secLay->addSpacing(10); secLay->addWidget(agBox); secLay->addStretch(1);
  tabs->addPage(secTab, TN("Security"));

  // --- Commands: WinSCP's custom commands ---
  auto ccItems = std::make_shared<customcommands::List>(*context.commands);
  const auto extensionChanges = std::make_shared<extensions::Changes>();
  tabs->addPage(customcommands::preferencesPage(&d, ccItems, extensionChanges, context.site, context.shortcutsInUse), TN("Commands"));
  const int commandsPage = tabs->count() - 1;
  auto * upTab = new QWidget; auto * upLay = new QVBoxLayout(upTab);
  upLay->addWidget(cbUpd); upLay->addWidget(updHint); upLay->addStretch(1);
  tabs->addPage(upTab, TN("Updates"));
  addPage(backgroundPage());
  addPage(loggingPage(&d)); addPage(interfacePage()); addPage(internalEditorPage(&d)); addPage(remotePanelPage()); addPage(fileColorsPage(&d)); addPage(integrationPage());
  addPage(languagesPage()); addPage(localPanelPage());        // (new ones last: the numbers of the others are used by scripts)
  addPage(windowPage()); addPage(networkPage()); addPage(storagePage(&d));
#ifdef Q_OS_MACOS
  const bool dragCopies = uiScripted() && !qEnvironmentVariableIsEmpty("FREESCP_DRAG_COPIES");        // (there is nothing on it for macOS: the Finder says where the files go)
#else
  const bool dragCopies = true;
#endif
  if (dragCopies) addPage(dragDropPage());
  tabs->arrange({ "Environment", "Environment/Interface", "Environment/Window", "Environment/Languages", "Panels", "Panels/File colors", "Panels/Remote", "Panels/Local", "Editors", "Editors/Internal editor", "Transfer", "Transfer/Drag & Drop", "Transfer/Background", "Transfer/Endurance", "Network", "Security", "Logging", "Integration", "Commands", "Storage", "Updates" });
  tabs->setCurrentIndex(context.page == Page::Commands ? commandsPage : context.page == Page::Transfer ? transferPage : context.page == Page::Editors ? editorsPage : 0);
  { bool okIdx = false; const int forced = qEnvironmentVariable("WINSCP_PREFS_TAB").toInt(&okIdx);   // dev: render a given page
    if (okIdx && forced >= 0 && forced < tabs->count()) tabs->setCurrentIndex(forced); }

  auto * bb = new QDialogButtonBox(QDialogButtonBox::Ok | QDialogButtonBox::Cancel);
  outer->addWidget(bb);
  bb->button(QDialogButtonBox::Ok)->setObjectName("dialogOk");
  QObject::connect(bb, &QDialogButtonBox::accepted, &d, [&] {
    for (int i = 0; i < pages.size(); ++i)
      if (const QString problem = pages[i].check ? pages[i].check() : QString(); !problem.isEmpty())
      { tabs->setCurrentIndex(places[i]); appMessage(&d, T("Preferences"), problem); return; }
    d.accept();
  });
  QObject::connect(bb, &QDialogButtonBox::rejected, &d, &QDialog::reject);
  if (execDialog(d, "preferences") != QDialog::Accepted) return false;
  gConfirmDelete = cbDel->isChecked();
  gConfirmOverwrite = cbOvr->isChecked();
  updates::setEnabled(cbUpd->isChecked());
  QSettings s;
  s.setValue("ssh/agentSocket", agEdit->text().trimmed());
  engine::setAgentSocket(s8(agEdit->text().trimmed()));
  s.setValue("prefs/confirmTransfer", cbTrf->isChecked()); s.setValue("prefs/confirmCommandSession", cbShell->isChecked());
  gUi.confirmDrop = cbDrop->isChecked(); gUi.confirmClosing = cbClose->isChecked(); gUi.syncSummary = cbSync->isChecked(); gUi.beep = cbBeep->isChecked(); gUi.beepAfter = spBeep->value();
  s.setValue("prefs/confirmDrop", gUi.confirmDrop); s.setValue("prefs/confirmClosing", gUi.confirmClosing); s.setValue("prefs/syncSummary", gUi.syncSummary);
  s.setValue("prefs/beep", gUi.beep); s.setValue("prefs/beepAfter", gUi.beepAfter);
  s.setValue("prefs/confirmDelete", gConfirmDelete);
  s.setValue("prefs/confirmOverwrite", gConfirmOverwrite);
  gConfirmResume = cbResume->isChecked(); s.setValue("prefs/confirmResume", gConfirmResume);
  engine::setConfirmations(gConfirmOverwrite, gConfirmResume);
  gNotifications = cbNote->isChecked(); s.setValue("prefs/notifications", gNotifications);
  gEditors = *edItems; saveEditors(gEditors);
  *context.commands = *ccItems; customcommands::save(*context.commands); extensionChanges->accept(context.parent, *context.commands);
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
