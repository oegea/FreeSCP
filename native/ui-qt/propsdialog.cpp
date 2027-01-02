//---------------------------------------------------------------------------
// propsdialog.cpp — see propsdialog.h.
//---------------------------------------------------------------------------
#include "history.h"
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
  auto * l = new QLabel; l->setTextFormat(Qt::PlainText); l->setText(text);      // (names and link targets come from the server)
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
// Properties > Tags: one of them (WinSCP: TTagDialog)
//===========================================================================
static bool showTagDialog(QWidget * parent, bool add, const QStringList & others, QString & key, QString & value)
{
  QDialog d(parent); d.setWindowTitle(add ? T("Add tag") : T("Edit tag")); d.setMinimumWidth(340);
  auto * lay = new QVBoxLayout(&d); auto * f = new QFormLayout; lay->addLayout(f);
  auto * k = new QLineEdit(key), * v = new QLineEdit(value); k->setObjectName("key"); v->setObjectName("value");
  k->setMaxLength(qMax(128, (int)key.size())); v->setMaxLength(qMax(256, (int)value.size()));
  f->addRow(T("&Key:"), k); f->addRow(T("&Value:"), v);
  auto * bb = okCancel(d); lay->addWidget(bb);
  auto sync = [=] { bb->button(QDialogButtonBox::Ok)->setEnabled(!k->text().isEmpty()); };
  QObject::connect(k, &QLineEdit::textChanged, &d, sync); sync();
  QObject::connect(bb, &QDialogButtonBox::accepted, &d, [&] {
    if (others.contains(k->text())) { appMessage(&d, d.windowTitle(), T("Keys must be unique.")); k->setFocus(); return; }
    for (QLineEdit * e : { k, v })
      for (const QChar c : e->text())
        if (c.category() == QChar::Other_Control || QString::fromUtf8("!\"#$%&'()*,;<>?[\\]^`{|}~").contains(c))
        {
          // (S3 itself refuses them; another server may not)
          if (appMessage(&d, d.windowTitle(), T("Character \"%1\" is not allowed in tags.", QString(c)), QMessageBox::Ignore | QMessageBox::Abort, QMessageBox::Abort) != QMessageBox::Ignore) { e->setFocus(); return; }
          break;
        }
    d.accept();
  });
  if (execDialog(d, "tag") != QDialog::Accepted) return false;
  key = k->text(); value = v->text();
  return true;
}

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
  auto * title = valueLabel(single ? rq.names.first() : T("%1 files", rq.names.size()));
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
      auto * view = new QLineEdit(value); view->setObjectName(objName + "View"); view->setReadOnly(true); view->setFrame(false); view->setCursorPosition(0);      // (S3: a long one)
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
  // S3: the ACL (source/forms/Rights.cpp, DisplayAsAcl)
  QCheckBox * acl[9] = {}; int aclBit[9] = {}; Qt::CheckState aclWas[9] = {};
  if (rq.acl)
  {
    auto * box = new QGroupBox(T("ACL")); auto * ag = new QGridLayout(box); ag->setColumnStretch(4, 1);
    static const char * const who[3] = { TN("Owner"), TN("Users"), TN("Everyone") }, * const names[3] = { "aclOwner", "aclUsers", "aclEveryone" };
    static const char * const what[3] = { "R", TN("R ACL"), TN("W ACL") };
    const QString hints[3] = { T("Read"), T("Read ACL"), T("Write ACL") };
    for (int row = 0; row < 3; ++row)
    {
      ag->addWidget(new QLabel(T(who[row])), row, 0);
      for (int col = 0; col < 3; ++col)
      {
        const int i = row * 3 + col;
        aclBit[i] = col == 0 ? 0400 >> (3 * row) : col == 1 ? 0100 >> (3 * row) : 04000 >> row;
        acl[i] = new QCheckBox(T(what[col])); acl[i]->setObjectName(QString(names[row]) + (col == 0 ? "Read" : col == 1 ? "ReadAcl" : "WriteAcl")); acl[i]->setToolTip(hints[col]);
        aclWas[i] = (rq.aclMixed & aclBit[i]) ? Qt::PartiallyChecked : (rq.rights & aclBit[i]) ? Qt::Checked : Qt::Unchecked;
        acl[i]->setTristate(!single); acl[i]->setCheckState(aclWas[i]);        // (partly = each file keeps what it has)
        ag->addWidget(acl[i], row, col + 1);
      }
    }
    lay->addWidget(box);
  }
  // (not permissions that nobody knows, as if they were these)
  grp->setVisible(!rq.acl && (rq.canChangeRights || rq.rights >= 0));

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

  // --- Checksum ---
  if (rq.checksum && !rq.algorithms.isEmpty())
  {
    auto * sums = new QWidget; tabs->addTab(sums, T("Checksum"));
    auto * v = new QGridLayout(sums); v->setColumnStretch(1, 1);
    auto * alg = new QComboBox; alg->setObjectName("algorithm"); alg->addItems(rq.algorithms); alg->setCurrentText(QSettings().value("props/checksumAlgorithm", "sha-256").toString());
    auto * label = new QLabel(T("&Algorithm:")); label->setBuddy(alg);
    auto * run = new QPushButton(T("&Calculate checksum")); run->setObjectName("calculate"); run->setAutoDefault(false);
    const bool one = single && !rq.anyDirectory;
    auto * value = new QLineEdit; value->setObjectName("checksum"); value->setReadOnly(true); value->setPlaceholderText(T("Unknown")); value->setVisible(one);
    auto * list = new QTreeWidget; list->setObjectName("checksums"); list->setHeaderLabels({ T("File"), T("Checksum") }); list->setRootIsDecorated(false); list->setUniformRowHeights(true); list->setVisible(!one);
    v->addWidget(label, 0, 0); v->addWidget(alg, 0, 1); v->addWidget(run, 0, 2); v->addWidget(value, 1, 0, 1, 3); v->addWidget(list, 2, 0, 1, 3); if (one) v->setRowStretch(3, 1);
    auto clear = [=] { value->clear(); list->clear(); };
    QObject::connect(alg, &QComboBox::currentIndexChanged, &d, clear);
    QObject::connect(run, &QPushButton::clicked, &d, [=, &d, &rq] {
      clear();
      QList<QPair<QString, QString>> found;
      const QString problem = rq.checksum(alg->currentText(), found);
      QSettings().setValue("props/checksumAlgorithm", alg->currentText());
      if (one) { value->setText(found.isEmpty() ? QString() : found.first().second); value->setCursorPosition(0); }
      else for (const auto & f : found) new QTreeWidgetItem(list, { f.first, f.second });
      list->resizeColumnToContents(0);
      if (!problem.isEmpty()) appMessage(&d, T("Properties"), problem);
    });
  }

  // --- Tags ---
  QTreeWidget * tags = nullptr;
  auto tagsNow = [&] { QList<QPair<QString, QString>> l; for (int i = 0; tags != nullptr && i < tags->topLevelItemCount(); ++i) l << qMakePair(tags->topLevelItem(i)->text(0), tags->topLevelItem(i)->text(1)); return l; };
  if (rq.hasTags)
  {
    auto * page = new QWidget; tabs->addTab(page, T("Tags"));
    auto * v = new QVBoxLayout(page);
    tags = new QTreeWidget; tags->setObjectName("tags"); tags->setHeaderLabels({ T("Key"), T("Value") }); tags->setRootIsDecorated(false); tags->setUniformRowHeights(true); v->addWidget(tags, 1);
    for (const auto & t : rq.tags) new QTreeWidgetItem(tags, { t.first, t.second });
    tags->resizeColumnToContents(0);
    auto * row = new QHBoxLayout; v->addLayout(row); row->addStretch(1);
    auto button = [&](const QString & text, const char * name) { auto * b = new QPushButton(text); b->setObjectName(name); b->setAutoDefault(false); row->addWidget(b); return b; };
    auto * add = button(T("&Add\xE2\x80\xA6"), "addTag"), * change = button(T("&Edit\xE2\x80\xA6"), "editTag"), * gone = button(T("&Remove"), "removeTag");
    auto sync = [=] { const bool any = tags->currentItem() != nullptr; change->setEnabled(any); gone->setEnabled(any); };
    auto ask = [&d, tags](QTreeWidgetItem * it) {
      QStringList others; for (int i = 0; i < tags->topLevelItemCount(); ++i) if (tags->topLevelItem(i) != it) others << tags->topLevelItem(i)->text(0);
      QString key = it ? it->text(0) : QString(), value = it ? it->text(1) : QString();
      if (!showTagDialog(&d, it == nullptr, others, key, value)) return;
      if (it == nullptr) it = new QTreeWidgetItem(tags);
      it->setText(0, key); it->setText(1, value); tags->setCurrentItem(it); tags->resizeColumnToContents(0); };
    QObject::connect(add, &QPushButton::clicked, &d, [ask] { ask(nullptr); });
    QObject::connect(change, &QPushButton::clicked, &d, [ask, tags] { if (tags->currentItem() != nullptr) ask(tags->currentItem()); });
    QObject::connect(tags, &QTreeWidget::itemDoubleClicked, &d, [ask](QTreeWidgetItem * it) { ask(it); });
    QObject::connect(gone, &QPushButton::clicked, &d, [tags] { delete tags->currentItem(); });
    QObject::connect(tags, &QTreeWidget::currentItemChanged, &d, sync); sync();
  }

  auto * bb = okCancel(d);
  outer->addWidget(bb);
  QObject::connect(bb, &QDialogButtonBox::accepted, &d, [&] {
    if (!panellogic::validOctal(s8(octEdit->text())))
    { appMessage(&d, T("Properties"), T("The permissions must be three or four octal digits, for example 644 or 0755.")); octEdit->setFocus(); return; }
    d.accept();
  });

  if (execDialog(d, "properties") != QDialog::Accepted) return res;
  res.accepted = true;
  if (rq.hasTags) { res.tags = tagsNow(); res.tagsChanged = res.tags != rq.tags; }
  res.octal = octEdit->text();
  res.recursive = cbRec->isVisibleTo(&d) ? cbRec->isChecked() : false;
  res.addXToDirs = cbAddX->isChecked() && rq.anyDirectory;
  // Several files, or a recursive change: the permissions shown are only the first file's, so an
  // untouched grid must not be applied to everything. They are sent when edited or when asked for
  // recursively with "add X".
  if (rq.acl)
  {
    for (int i = 0; i < 9; ++i)
      if (acl[i]->checkState() != aclWas[i] && acl[i]->checkState() != Qt::PartiallyChecked) (acl[i]->isChecked() ? res.aclSet : res.aclUnset) |= aclBit[i];
    res.rightsChanged = res.aclSet != 0 || res.aclUnset != 0;
    return res;
  }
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
bool showRemoteCopyDialog(QWidget * parent, bool move, const QStringList & names, QString & targetDir, QString & newName, bool remote)
{
  QDialog d(parent); d.setWindowTitle(move ? T("Move") : T("Duplicate"));
  auto * lay = new QVBoxLayout(&d);
  const QString one = names.first(); const auto n = names.size();
  auto * what = new QLabel; what->setTextFormat(Qt::PlainText); lay->addWidget(what);
  what->setText(remote ? (n == 1 ? (move ? T("Move file \"%1\" to remote directory:", one) : T("Duplicate file \"%1\" to remote directory:", one))
                                             : (move ? T("Move %1 files to remote directory:", n) : T("Duplicate %1 files to remote directory:", n)))
                                   : (n == 1 ? (move ? T("Move file \"%1\" to local directory:", one) : T("Duplicate file \"%1\" to local directory:", one))
                                             : (move ? T("Move %1 files to local directory:", n) : T("Duplicate %1 files to local directory:", n))));
  auto * dirEdit = new QLineEdit(targetDir); dirEdit->setObjectName("target"); dirEdit->setMinimumWidth(400);
  lay->addWidget(history::dropDown(&d, dirEdit, remote ? history::RemoteTarget : history::LocalTarget));
  auto * nameEdit = new QLineEdit(newName); nameEdit->setObjectName("name");
  auto * nameLabel = new QLabel(T("&New name:")); nameLabel->setBuddy(nameEdit);
  lay->addWidget(nameLabel); lay->addWidget(nameEdit);
  nameLabel->setVisible(names.size() == 1); nameEdit->setVisible(names.size() == 1);
  auto * hint = new QLabel(move ? T("The files are moved on the server.")
                                : T("The files are copied on the server; nothing is downloaded."));
  hint->setStyleSheet("color: gray;"); hint->setVisible(remote);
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
// Create folder (source/forms/CreateDirectory.cpp)
//===========================================================================
bool showCreateFolderDialog(QWidget * parent, bool remote, bool canSetRights, QString & name, QString & octal)
{
  QDialog d(parent); d.setWindowTitle(T("Create folder")); d.setMinimumWidth(380);
  auto * lay = new QVBoxLayout(&d);
  auto * label = new QLabel(T("New &folder name:")); auto * edit = new QLineEdit(name); edit->setObjectName("name"); label->setBuddy(edit);
  lay->addWidget(label); lay->addWidget(edit);
  QSettings s;
  auto * box = new QGroupBox(T("Attributes")); auto * g = new QGridLayout(box); g->setColumnStretch(5, 1);
  auto * set = new QCheckBox(T("Set pe&rmissions")); set->setObjectName("setRights"); set->setChecked(canSetRights && s.value("newFolder/setRights", false).toBool()); set->setEnabled(canSetRights);
  g->addWidget(set, 0, 0, 1, 6);
  static const char * const rows[3] = { TN("Owner"), TN("Group"), TN("Others") }, * const columns[3] = { "R", "W", "X" };
  QList<QCheckBox *> bits; QList<QWidget *> rest;
  for (int r = 0; r < 3; ++r)
  {
    auto * l = new QLabel(T(rows[r])); g->addWidget(l, r + 1, 0); rest << l;
    for (int c = 0; c < 3; ++c) { auto * b = new QCheckBox(columns[c]); g->addWidget(b, r + 1, c + 1); bits << b; rest << b; }
  }
  auto * octalLabel = new QLabel(T("O&ctal:")); auto * octalEdit = new QLineEdit; octalEdit->setObjectName("octal"); octalEdit->setMaxLength(4); octalEdit->setMaximumWidth(70); octalLabel->setBuddy(octalEdit);
  g->addWidget(octalLabel, 4, 0); g->addWidget(octalEdit, 4, 1, 1, 3); rest << octalLabel << octalEdit;
  auto * same = new QCheckBox(T("Use &same settings next time")); same->setObjectName("same"); same->setEnabled(canSetRights);
  lay->addWidget(box); lay->addWidget(same); box->setVisible(remote); same->setVisible(remote);
  bool guard = false;
  auto fromOctal = [&] {
    if (guard || !panellogic::validOctal(s8(octalEdit->text()))) return;
    guard = true; const int v = octalEdit->text().toInt(nullptr, 8); for (int i = 0; i < 9; ++i) bits[i]->setChecked((v >> (8 - i)) & 1); guard = false;
  };
  auto fromBits = [&] {
    if (guard) return;
    guard = true; int v = octalEdit->text().toInt(nullptr, 8) & 07000; for (int i = 0; i < 9; ++i) if (bits[i]->isChecked()) v |= 1 << (8 - i); octalEdit->setText(u8(panellogic::octalString(v))); guard = false;
  };
  QObject::connect(octalEdit, &QLineEdit::textChanged, &d, fromOctal);
  for (QCheckBox * b : bits) QObject::connect(b, &QCheckBox::toggled, &d, fromBits);
  octalEdit->setText(s.value("newFolder/octal", "0755").toString());
  auto sync = [&] { for (QWidget * w : rest) w->setEnabled(set->isChecked()); };
  sync(); QObject::connect(set, &QCheckBox::toggled, &d, sync);
  lay->addStretch(1);
  auto * bb = okCancel(d); lay->addWidget(bb);
  auto * ok = bb->button(QDialogButtonBox::Ok);
  auto syncOk = [=] { ok->setEnabled(!edit->text().trimmed().isEmpty()); }; syncOk(); QObject::connect(edit, &QLineEdit::textChanged, &d, syncOk);
  QObject::connect(bb, &QDialogButtonBox::accepted, &d, [&] {
    if (set->isChecked() && !panellogic::validOctal(s8(octalEdit->text())))
    { appMessage(&d, T("Create folder"), "The permissions must be three or four octal digits, for example 644 or 0755."); octalEdit->setFocus(); return; }
    d.accept();
  });
  edit->setFocus();
  if (execDialog(d, "createfolder") != QDialog::Accepted) return false;
  name = edit->text(); octal = remote && set->isChecked() ? octalEdit->text() : QString();
  if (remote && same->isChecked()) { s.setValue("newFolder/setRights", set->isChecked()); s.setValue("newFolder/octal", octalEdit->text()); }
  return !name.isEmpty();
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
  auto * row = new QHBoxLayout; row->addWidget(history::dropDown(&d, edit, history::Mask), 1); row->addWidget(editMaskButton(edit));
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
