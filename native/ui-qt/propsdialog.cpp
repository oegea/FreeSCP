//---------------------------------------------------------------------------
// propsdialog.cpp — see propsdialog.h.
//---------------------------------------------------------------------------
#include "propsdialog.h"
#include "editmask.h"

#include <QCompleter>
#include <QComboBox>
#include <QApplication>
#include <QCheckBox>
#include <QClipboard>
#include <QDialog>
#include <QDialogButtonBox>
#include <QFormLayout>
#include <QFrame>
#include <QGridLayout>
#include <QGroupBox>
#include <QHBoxLayout>
#include <QLabel>
#include <QLineEdit>
#include <QListWidget>
#include <QPlainTextEdit>
#include <QPushButton>
#include <QSettings>
#include <QTabWidget>
#include <QTreeWidget>
#include <QHeaderView>
#include <QVBoxLayout>

#include "uicommon.h"
#include "icons.h"
#include "panellogic.h"

namespace {

QLabel * valueLabel(const QString & text)
{
  auto * l = new QLabel(text);
  l->setTextInteractionFlags(Qt::TextSelectableByMouse);
  l->setWordWrap(true);
  return l;
}

QFrame * hline()
{
  auto * f = new QFrame; f->setFrameShape(QFrame::HLine); f->setFrameShadow(QFrame::Sunken);
  return f;
}

QDialogButtonBox * okCancel(QDialog & d, const QString & okText = QString())
{
  auto * bb = new QDialogButtonBox(QDialogButtonBox::Ok | QDialogButtonBox::Cancel);
  if (!okText.isEmpty()) bb->button(QDialogButtonBox::Ok)->setText(okText);
  bb->button(QDialogButtonBox::Ok)->setObjectName("dialogOk");
  QObject::connect(bb, &QDialogButtonBox::rejected, &d, &QDialog::reject);
  return bb;
}

} // namespace

//===========================================================================
// Properties
//===========================================================================
PropsResult showPropertiesDialog(QWidget * parent, const PropsRequest & rq)
{
  PropsResult res;
  QDialog d(parent);
  const bool single = rq.names.size() == 1;
  d.setWindowTitle(single ? T("%1 Properties", rq.names.first()) : T("%1 files Properties", rq.names.size()));

  auto * outer = new QVBoxLayout(&d);
  auto * tabs = new QTabWidget; outer->addWidget(tabs);
  auto * page = new QWidget; tabs->addTab(page, T("Common"));
  auto * lay = new QVBoxLayout(page);

  // --- what it is ---
  auto * head = new QHBoxLayout;
  auto * icon = new QLabel; icon->setPixmap(appIcon(rq.anyDirectory && single ? "folder" : single ? "file" : "copy").pixmap(32, 32));
  head->addWidget(icon);
  auto * title = valueLabel(single ? rq.names.first() : QString("%1 files").arg(rq.names.size()));
  { QFont f = title->font(); f.setBold(true); title->setFont(f); }
  head->addWidget(title, 1);
  lay->addLayout(head);
  lay->addWidget(hline());

  auto * info = new QFormLayout;
  info->setLabelAlignment(Qt::AlignLeft);
  auto oneLine = [](const QString & t) { QLabel * l = valueLabel(t); l->setWordWrap(false); return l; };
  info->addRow(T("Location:"), valueLabel(rq.location));
  if (!rq.sizeText.isEmpty()) info->addRow(T("Size:"), oneLine(rq.sizeText));
  if (!rq.linkTarget.isEmpty()) info->addRow(T("Link to:"), valueLabel(rq.linkTarget));
  if (!rq.modified.isEmpty()) info->addRow(T("Changed:"), oneLine(rq.modified));
  d.setMinimumWidth(400);
  lay->addLayout(info);
  lay->addWidget(hline());

  // --- owner / group ---
  auto * og = new QFormLayout;
  // As in WinSCP: a drop-down list of the known users / groups that can also be typed into, when the
  // server lets them be changed; otherwise the value alone, read-only, and nothing when there is none.
  QComboBox * ownerBox = nullptr; QComboBox * groupBox = nullptr;
  auto tokenRow = [&](const QString & label, const QString & objName, const QString & value, const QStringList & known,
                      bool canChange, QComboBox *& box, const QString & tip) {
    if (canChange)
    {
      box = new QComboBox; box->setObjectName(objName); box->setEditable(true);
      box->setInsertPolicy(QComboBox::NoInsert);
      // account names are case sensitive: completing "Staff" to "staff" would name another group
      if (box->completer() != nullptr) box->completer()->setCaseSensitivity(Qt::CaseSensitive);
      box->addItems(known);
      box->setCurrentText(value);
      box->setToolTip(tip);
      og->addRow(label, box);
    }
    else if (!value.isEmpty())
    {
      auto * view = new QLineEdit(value); view->setObjectName(objName + "View"); view->setReadOnly(true); view->setFrame(false);
      { QPalette pal = view->palette(); pal.setColor(QPalette::Base, Qt::transparent); view->setPalette(pal); }
      og->addRow(label, view);
    }
  };
  tokenRow(T("&Owner:"), "owner", rq.owner, rq.owners, rq.canChangeOwner, ownerBox, T("A user from the list, a user name, or a numeric user id"));
  tokenRow(T("&Group:"), "group", rq.group, rq.groups, rq.canChangeGroup, groupBox, T("A group from the list, a group name, or a numeric group id"));
  if (og->rowCount() > 0) lay->addLayout(og); else delete og;

  // --- permissions grid (Owner/Group/Others x R/W/X) + octal, kept in sync ---
  auto * grp = new QGroupBox(T("Permissions"));
  auto * g = new QGridLayout(grp);
  const char * rowNames[3] = { TN("Owner"), TN("Group"), TN("Others") };
  const char * colNames[3] = { "&R", "&W", "&X" };
  QCheckBox * cb[9];
  for (int row = 0; row < 3; ++row)
  {
    g->addWidget(new QLabel(T(rowNames[row])), row, 0);
    for (int col = 0; col < 3; ++col)
    {
      cb[row * 3 + col] = new QCheckBox(QString(colNames[col]).remove(row == 0 ? "" : "&"));
      g->addWidget(cb[row * 3 + col], row, col + 1);
    }
  }
  const char * specialNames[3] = { TN("Set UID"), TN("Set GID"), TN("Sticky bit") };
  QCheckBox * special[3];
  for (int i = 0; i < 3; ++i) { special[i] = new QCheckBox(T(specialNames[i])); g->addWidget(special[i], i, 4); }
  g->setColumnMinimumWidth(4, 90);
  g->addWidget(new QLabel(T("O&ctal:")), 3, 0);
  auto * octEdit = new QLineEdit; octEdit->setObjectName("octal"); octEdit->setMaxLength(4); octEdit->setMaximumWidth(70);
  if (auto * buddy = qobject_cast<QLabel *>(g->itemAtPosition(3, 0)->widget())) buddy->setBuddy(octEdit);
  g->addWidget(octEdit, 3, 1, 1, 2);
  auto * cbAddX = new QCheckBox(T("Add &X to directories")); cbAddX->setObjectName("addx");
  cbAddX->setToolTip(T("Directories also get the X permission wherever R is set"));
  g->addWidget(cbAddX, 4, 0, 1, 5);
  grp->setEnabled(rq.canChangeRights);
  lay->addWidget(grp);

  const int initial = (rq.rights >= 0) ? rq.rights : 0644;
  bool guard = false;
  auto valueFromBoxes = [&]() -> int {
    int v = 0;
    for (int i = 0; i < 9; ++i) if (cb[i]->isChecked()) v |= (1 << (8 - i));
    if (special[0]->isChecked()) v |= 04000;
    if (special[1]->isChecked()) v |= 02000;
    if (special[2]->isChecked()) v |= 01000;
    return v;
  };
  auto setBoxes = [&](int v) {
    for (int i = 0; i < 9; ++i) cb[i]->setChecked((v >> (8 - i)) & 1);
    special[0]->setChecked(v & 04000); special[1]->setChecked(v & 02000); special[2]->setChecked(v & 01000);
  };
  auto syncOctalFromBoxes = [&] {
    if (guard) return;
    guard = true; octEdit->setText(u8(panellogic::octalString(valueFromBoxes()))); guard = false;
  };
  auto syncBoxesFromOctal = [&] {
    if (guard) return;
    if (!panellogic::validOctal(s8(octEdit->text()))) return;   // while typing: leave the boxes alone
    guard = true; setBoxes(octEdit->text().toInt(nullptr, 8)); guard = false;
  };
  for (int i = 0; i < 9; ++i) QObject::connect(cb[i], &QCheckBox::toggled, &d, syncOctalFromBoxes);
  for (int i = 0; i < 3; ++i) QObject::connect(special[i], &QCheckBox::toggled, &d, syncOctalFromBoxes);
  QObject::connect(octEdit, &QLineEdit::textChanged, &d, syncBoxesFromOctal);
  guard = true; setBoxes(initial); guard = false;
  syncOctalFromBoxes();
  const QString initialOctal = octEdit->text();

  auto * cbRec = new QCheckBox(T("Set owner, group and permissions &recursively")); cbRec->setObjectName("recursive");
  cbRec->setVisible(rq.anyDirectory && rq.remote);
  cbAddX->setVisible(rq.anyDirectory && rq.remote);
  lay->addWidget(cbRec);
  lay->addStretch(1);

  auto * bb = okCancel(d);
  outer->addWidget(bb);
  QObject::connect(bb, &QDialogButtonBox::accepted, &d, [&] {
    if (!panellogic::validOctal(s8(octEdit->text())))
    { appMessage(&d, T("Properties"), T("The permissions must be three or four octal digits, for example 644 or 0755.")); octEdit->setFocus(); return; }
    d.accept();
  });

  if (execDialog(d, "properties") != QDialog::Accepted) return res;
  res.accepted = true;
  res.octal = octEdit->text();
  res.recursive = cbRec->isVisibleTo(&d) ? cbRec->isChecked() : false;
  res.addXToDirs = cbAddX->isChecked() && rq.anyDirectory;
  // Several files, or a recursive change: the permissions shown are only the first file's, so an
  // untouched grid must not be applied to everything. They are sent when edited or when asked for
  // recursively with "add X".
  res.rightsChanged = rq.canChangeRights && (res.octal != initialOctal || (res.recursive && res.addXToDirs));
  // An empty field means "leave it as it is" (WinSCP: the token is not set), and so does the text shown.
  res.owner = (ownerBox != nullptr) ? ownerBox->currentText().trimmed() : QString();
  res.group = (groupBox != nullptr) ? groupBox->currentText().trimmed() : QString();
  res.ownerChanged = !res.owner.isEmpty() && res.owner != rq.owner;
  res.groupChanged = !res.group.isEmpty() && res.group != rq.group;
  // "recursively" with nothing edited re-applies what is shown, to the whole tree (WinSCP does the same)
  // - for one entry only: with several, the grid shows just the first one's permissions
  if (res.recursive && !res.anything() && rq.canChangeRights && single) res.rightsChanged = true;
  return res;
}

//===========================================================================
// Create Link
//===========================================================================
bool showLinkDialog(QWidget * parent, QString & name, QString & target, bool & symbolic, bool canSymbolic, bool canHard, bool edit)
{
  QDialog d(parent); const QString title = edit ? T("Edit Link") : T("Add Link"); d.setWindowTitle(title);
  auto * lay = new QVBoxLayout(&d);
  auto * form = new QFormLayout; form->setFieldGrowthPolicy(QFormLayout::AllNonFixedFieldsGrow);     // macOS keeps them short otherwise
  auto * nameEdit = new QLineEdit(name); nameEdit->setObjectName("name"); nameEdit->setMinimumWidth(340);
  auto * targetEdit = new QLineEdit(target); targetEdit->setObjectName("target");
  form->addRow(T("&Link file:"), nameEdit);
  form->addRow(T("&Point link to:"), targetEdit);
  lay->addLayout(form);
  auto * cbHard = new QCheckBox(T("&Hard link")); cbHard->setObjectName("hard");
  cbHard->setChecked(!symbolic || !canSymbolic);
  cbHard->setEnabled(canSymbolic && canHard);
  lay->addWidget(cbHard);
  if (edit) { nameEdit->setEnabled(false); cbHard->hide(); }
  auto * bb = okCancel(d);
  lay->addWidget(bb);
  QObject::connect(bb, &QDialogButtonBox::accepted, &d, [&] {
    if (nameEdit->text().trimmed().isEmpty() || targetEdit->text().trimmed().isEmpty())
    { appMessage(&d, title, T("Enter the name of the link and what it points to.")); return; }
    if (nameEdit->text().contains('/')) { appMessage(&d, title, T("The link name cannot contain \"/\": it is created in the current directory.")); return; }
    d.accept();
  });
  if (edit) { targetEdit->setFocus(); targetEdit->selectAll(); } else nameEdit->setFocus();
  if (execDialog(d, edit ? "editlink" : "link") != QDialog::Accepted) return false;
  name = nameEdit->text().trimmed(); target = targetEdit->text().trimmed(); symbolic = !cbHard->isChecked();
  return true;
}

//===========================================================================
// Duplicate / Move (server side)
//===========================================================================
bool showRemoteCopyDialog(QWidget * parent, bool move, const QStringList & names, QString & targetDir, QString & newName)
{
  QDialog d(parent); d.setWindowTitle(move ? T("Move") : T("Duplicate"));
  auto * lay = new QVBoxLayout(&d);
  lay->addWidget(new QLabel(names.size() == 1 ? (move ? T("Move file \"%1\" to remote directory:", names.first()) : T("Duplicate file \"%1\" to remote directory:", names.first()))
                                              : move ? T("Move %1 files to remote directory:", names.size()) : T("Duplicate %1 files to remote directory:", names.size())));
  auto * dirEdit = new QLineEdit(targetDir); dirEdit->setObjectName("target"); dirEdit->setMinimumWidth(400);
  lay->addWidget(dirEdit);
  auto * nameEdit = new QLineEdit(newName); nameEdit->setObjectName("name");
  auto * nameLabel = new QLabel(T("&New name:")); nameLabel->setBuddy(nameEdit);
  lay->addWidget(nameLabel); lay->addWidget(nameEdit);
  nameLabel->setVisible(names.size() == 1); nameEdit->setVisible(names.size() == 1);
  auto * hint = new QLabel(move ? T("The files are moved on the server.")
                                : T("The files are copied on the server; nothing is downloaded."));
  hint->setStyleSheet("color: gray;");
  lay->addWidget(hint);
  auto * bb = okCancel(d, move ? T("Move") : T("Duplicate"));
  lay->addWidget(bb);
  QObject::connect(bb, &QDialogButtonBox::accepted, &d, [&] {
    if (dirEdit->text().trimmed().isEmpty()) { appMessage(&d, d.windowTitle(), T("Enter the target directory.")); return; }
    if (nameEdit->isVisibleTo(&d) && (nameEdit->text().trimmed().isEmpty() || nameEdit->text().contains('/')))
    { appMessage(&d, d.windowTitle(), T("Enter a file name (without \"/\").")); return; }
    d.accept();
  });
  (names.size() == 1 ? nameEdit : dirEdit)->setFocus();
  if (execDialog(d, move ? "moveto" : "duplicate") != QDialog::Accepted) return false;
  targetDir = dirEdit->text().trimmed();
  newName = names.size() == 1 ? nameEdit->text().trimmed() : QString();
  return true;
}

//===========================================================================
// Select / Filter
//===========================================================================
namespace {
const char * const kMaskHint =
  TN("Examples:  *.txt     *.jpg; *.png     * | *.bak   (all but)     *>1M   (larger than 1 MB)");

bool maskDialog(QWidget * parent, const QString & title, const QString & prompt, const QString & shotName, bool allowEmpty,
                QString & mask, bool * applyToDirs)
{
  QDialog d(parent); d.setWindowTitle(title);
  auto * lay = new QVBoxLayout(&d);
  auto * label = new QLabel(prompt);
  auto * edit = new QLineEdit(mask); edit->setObjectName("mask"); edit->setMinimumWidth(360);
  label->setBuddy(edit);
  auto * row = new QHBoxLayout; row->addWidget(edit, 1); row->addWidget(editMaskButton(edit));
  lay->addWidget(label); lay->addLayout(row);
  auto * hint = new QLabel(T(kMaskHint)); hint->setStyleSheet("color: gray;");
  lay->addWidget(hint);
  QCheckBox * cbDirs = nullptr;
  if (applyToDirs != nullptr)
  {
    cbDirs = new QCheckBox(T("Apply to &directories")); cbDirs->setObjectName("dirs"); cbDirs->setChecked(*applyToDirs);
    lay->addWidget(cbDirs);
  }
  auto * bb = okCancel(d);
  lay->addWidget(bb);
  QObject::connect(bb, &QDialogButtonBox::accepted, &d, [&] {
    const QString m = edit->text().trimmed();
    std::string err;
    if (m.isEmpty() && !allowEmpty) { appMessage(&d, title, T("Enter a file mask.")); return; }
    if (!m.isEmpty() && !engine::validateFileMask(s8(m), &err))
    { appMessage(&d, title, T("The file mask is not valid:\n%1", u8(err))); edit->setFocus(); return; }
    d.accept();
  });
  edit->setFocus(); edit->selectAll();
  if (execDialog(d, shotName) != QDialog::Accepted) return false;
  mask = edit->text().trimmed();
  if (cbDirs != nullptr) *applyToDirs = cbDirs->isChecked();
  return true;
}
} // namespace

bool showSelectDialog(QWidget * parent, bool select, QString & mask, bool & applyToDirectories)
{
  return maskDialog(parent, select ? T("Select files") : T("Unselect files"), T("File &mask:"), select ? "select" : "unselect", false, mask, &applyToDirectories);
}

bool showFilterDialog(QWidget * parent, QString & mask)
{
  return maskDialog(parent, T("Filter"), T("Show only the files matching this &mask (empty shows all):"), "filter", true, mask, nullptr);
}

//===========================================================================
// Server and Protocol Information
//===========================================================================
QString sessionInfoText(const engine::SessionInformation & info)
{
  QStringList out;
  for (const auto & r : info.session) out << u8(r.label) + ": " + u8(r.value);
  out << QString();
  for (const auto & r : info.capabilities) out << u8(r.label) + ": " + u8(r.value);
  if (!info.additional.empty()) { out << QString(); out << u8(info.additional); }
  return out.join("\n");
}

void showSessionInfoDialog(QWidget * parent, const engine::SessionInformation & info, const QString & path,
                           const std::function<bool(const QString &, engine::SpaceInfo &, QString *)> & space)
{
  QDialog d(parent); d.setWindowTitle(T("Server and Protocol Information")); d.resize(560, 460);
  auto * lay = new QVBoxLayout(&d);
  auto * tabs = new QTabWidget; lay->addWidget(tabs, 1);

  auto makeTable = [](const std::vector<engine::InfoRow> & rows) {
    auto * t = new QTreeWidget; t->setRootIsDecorated(false); t->setHeaderLabels({ T("Item"), T("Value") });
    t->setAlternatingRowColors(true); t->setUniformRowHeights(true);
    for (const auto & r : rows) new QTreeWidgetItem(t, QStringList{ u8(r.label), u8(r.value) });
    t->header()->setStretchLastSection(true);
    t->setColumnWidth(0, 250);
    return t;
  };
  auto * protoPage = new QWidget; auto * protoLay = new QVBoxLayout(protoPage);
  protoLay->addWidget(makeTable(info.session), 1);
  if (!info.additional.empty())
  {
    protoLay->addWidget(new QLabel(T("Additional information:")));
    auto * extra = new QPlainTextEdit(u8(info.additional)); extra->setReadOnly(true); extra->setFixedHeight(120);
    protoLay->addWidget(extra);
  }
  tabs->addTab(protoPage, T("Protocol"));
  tabs->addTab(makeTable(info.capabilities), T("Capabilities"));

  auto * spacePage = new QWidget; auto * spLay = new QVBoxLayout(spacePage);
  auto * pathRow = new QHBoxLayout;
  auto * pathEdit = new QLineEdit(path); pathEdit->setObjectName("spacepath");
  auto * check = new QPushButton(T("&Check space"));
  auto * pathLabel = new QLabel(T("&Path:")); pathLabel->setBuddy(pathEdit);
  pathRow->addWidget(pathLabel); pathRow->addWidget(pathEdit, 1); pathRow->addWidget(check);
  spLay->addLayout(pathRow);
  auto * spaceTable = new QTreeWidget; spaceTable->setRootIsDecorated(false); spaceTable->setHeaderLabels({ T("Item"), T("Value") });
  spaceTable->setColumnWidth(0, 250);
  spLay->addWidget(spaceTable, 1);
  auto fill = [&] {
    spaceTable->clear();
    engine::SpaceInfo si; QString err;
    if (!space || !space(pathEdit->text().trimmed(), si, &err))
    { new QTreeWidgetItem(spaceTable, QStringList{ T("Not available"), err }); return; }
    auto row = [&](const QString & label, std::int64_t v) {
      new QTreeWidgetItem(spaceTable, QStringList{ label, v > 0 ? T("%1  (%L2 bytes)", u8(engine::formatSize(v)), v) : T("Unknown") });
    };
    row(T("Bytes on device"), si.total); row(T("Free bytes on device"), si.unused);
    row(T("Total bytes for user"), si.totalForUser); row(T("Free bytes for user"), si.unusedForUser);
  };
  QObject::connect(check, &QPushButton::clicked, &d, fill);
  QObject::connect(pathEdit, &QLineEdit::returnPressed, &d, fill);
  int spaceTab = tabs->addTab(spacePage, T("Space available"));
  QObject::connect(tabs, &QTabWidget::currentChanged, &d, [&, spaceTab](int i) { if (i == spaceTab && spaceTable->topLevelItemCount() == 0) fill(); });

  auto * bb = new QDialogButtonBox(QDialogButtonBox::Close);
  auto * copy = bb->addButton(T("Copy to Clip&board"), QDialogButtonBox::ActionRole);
  lay->addWidget(bb);
  QObject::connect(bb, &QDialogButtonBox::rejected, &d, &QDialog::reject);
  QObject::connect(copy, &QPushButton::clicked, &d, [&] { QApplication::clipboard()->setText(sessionInfoText(info)); });
  { bool okIdx = false; int forced = qEnvironmentVariable("WINSCP_INFO_TAB").toInt(&okIdx);   // dev: render a given page
    if (okIdx && forced >= 0 && forced < tabs->count()) tabs->setCurrentIndex(forced); }
  execDialog(d, "sessioninfo");
}
