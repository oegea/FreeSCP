//---------------------------------------------------------------------------
// syncdialog.cpp — see syncdialog.h. Layout and wording: source/forms/FullSynchronize.dfm and
// SynchronizeChecklist.dfm / .cpp.
//---------------------------------------------------------------------------
#include "syncdialog.h"
#include "history.h"
#include "filepanel.h"
#include "icons.h"
#include "transferdialog.h"
#include "uicommon.h"

#include <QDateTime>
#include <QDialogButtonBox>
#include <QFileDialog>
#include <QGridLayout>
#include <QGroupBox>
#include <QHBoxLayout>
#include <QHeaderView>
#include <QLabel>
#include <QLocale>
#include <QMenu>
#include <QSettings>
#include <QTimer>
#include <QTreeWidget>
#include <QVBoxLayout>

void loadSyncOptions(SyncRequest & rq)
{
  QSettings s; s.beginGroup("synchronize");
  if (!s.value("saved", false).toBool()) return;
  engine::SyncOptions & o = rq.options;
  o.mode = qBound(0, s.value("mode", 0).toInt(), 2);
  o.del = s.value("delete", false).toBool(); o.existingOnly = s.value("existingOnly", false).toBool();
  o.byTime = s.value("byTime", true).toBool(); o.bySize = s.value("bySize", false).toBool();
  o.byChecksum = s.value("byChecksum", false).toBool(); o.caseSensitive = s.value("caseSensitive", false).toBool();
  rq.preview = s.value("preview", true).toBool();
}
static void saveSyncOptions(const SyncRequest & rq)
{
  const engine::SyncOptions & o = rq.options;
  QSettings s; s.beginGroup("synchronize");
  s.setValue("saved", true); s.setValue("mode", o.mode); s.setValue("delete", o.del); s.setValue("existingOnly", o.existingOnly);
  s.setValue("byTime", o.byTime); s.setValue("bySize", o.bySize); s.setValue("byChecksum", o.byChecksum);
  s.setValue("caseSensitive", o.caseSensitive); s.setValue("preview", rq.preview);
}

bool showSynchronizeDialog(QWidget * parent, SyncRequest & rq, bool timestamps, bool checksum)
{
  QDialog d(parent);
  d.setWindowTitle(T("Synchronize"));
  auto * lay = new QVBoxLayout(&d);

  auto * dirBox = new QGroupBox(T("Directories")); auto * dirGrid = new QGridLayout(dirBox);
  auto * edLocal = new QLineEdit(rq.local); edLocal->setObjectName("localDir"); edLocal->setMinimumWidth(360);
  auto * edRemote = new QLineEdit(rq.remote); edRemote->setObjectName("remoteDir");
  auto * browse = new QPushButton(T("B&rowse\xE2\x80\xA6")); browse->setAutoDefault(false);
  const bool two = rq.options.localBoth;                  // both on this computer: the left and the right one (WinSCP: fsoLocalLocal)
  auto * lLocal = new QLabel(two ? T("Left dire&ctory:") : T("&Local directory:")); lLocal->setBuddy(edLocal);
  auto * lRemote = new QLabel(two ? T("Right director&y:") : T("&Remote directory:")); lRemote->setBuddy(edRemote);
  dirGrid->addWidget(lLocal, 0, 0); dirGrid->addWidget(history::dropDown(&d, edLocal, history::LocalDirectory), 1, 0); dirGrid->addWidget(browse, 1, 1);
  dirGrid->addWidget(lRemote, 2, 0); dirGrid->addWidget(history::dropDown(&d, edRemote, two ? history::LocalDirectory : history::RemoteDirectory), 3, 0, 1, two ? 1 : 2);
  if (two)
  {
    auto * other = new QPushButton(T("Bro&wse\xE2\x80\xA6")); other->setAutoDefault(false); dirGrid->addWidget(other, 3, 1);
    QObject::connect(other, &QPushButton::clicked, &d, [&] { const QString f = QFileDialog::getExistingDirectory(&d, T("Select local directory"), edRemote->text()); if (!f.isEmpty()) edRemote->setText(f); });
  }
  lay->addWidget(dirBox);
  QObject::connect(browse, &QPushButton::clicked, &d, [&] {
    const QString f = QFileDialog::getExistingDirectory(&d, T("Select local directory"), edLocal->text()); if (!f.isEmpty()) edLocal->setText(f); });

  auto radios = [&](const QString & title, std::initializer_list<QPair<QString, const char *>> choices) {
    auto * box = new QGroupBox(title); auto * row = new QHBoxLayout(box); QList<QRadioButton *> r;
    for (const auto & c : choices) { auto * b = new QRadioButton(c.first); b->setObjectName(c.second); row->addWidget(b, 1); r << b; }
    lay->addWidget(box);
    return r;
  };
  const QList<QRadioButton *> dir = radios(T("Direction/Target directory"), { { T("&Both"), "both" }, { two ? T("&Right") : T("Re&mote"), "remote" }, { two ? T("&Left") : T("Lo&cal"), "local" } });
  const QList<QRadioButton *> mode = radios(T("Mode"), { { T("Synchronize &files"), "files" }, { T("Mirror fil&es"), "mirror" }, { T("Synchronize &timestamps"), "timestamps" } });
  dir[rq.options.direction == 2 ? 0 : rq.options.direction == 1 ? 2 : 1]->setChecked(true);
  mode[(rq.options.mode == 2 && !timestamps) ? 0 : rq.options.mode]->setChecked(true);

  auto check = [](const QString & text, const char * name, bool on) { auto * c = new QCheckBox(text); c->setObjectName(name); c->setChecked(on); return c; };
  auto * optBox = new QGroupBox(T("Synchronize options")); auto * optLay = new QVBoxLayout(optBox);
  auto * cbDelete = check(T("&Delete files"), "delete", rq.options.del);
  auto * cbPreview = check(T("&Preview changes"), "preview", rq.preview);
  auto * cbExisting = check(T("E&xisting files only"), "existingOnly", rq.options.existingOnly);
  // (only for the directories it is selected in, and never kept for the next time: what is selected then is something else)
  auto * cbSelected = check(T("Selected files o&nly"), "selectedOnly", false);
  optLay->addWidget(cbDelete); optLay->addWidget(cbPreview); optLay->addWidget(cbExisting); optLay->addWidget(cbSelected); optLay->addStretch(1);
  auto * cmpBox = new QGroupBox(T("Comparison criteria")); auto * cmpLay = new QVBoxLayout(cmpBox);
  auto * cbTime = check(T("Modification t&ime"), "byTime", rq.options.byTime);
  auto * cbSize = check(T("File si&ze"), "bySize", rq.options.bySize);
  auto * cbSum = check(T("C&hecksum"), "byChecksum", rq.options.byChecksum && checksum);
  auto * cbCase = check(T("Case se&nsitive"), "caseSensitive", rq.options.caseSensitive);
  cmpLay->addWidget(cbTime); cmpLay->addWidget(cbSize); cmpLay->addWidget(cbSum); cmpLay->addWidget(cbCase); cmpLay->addStretch(1);
  if (!checksum) cbSum->setToolTip(T("The server cannot calculate checksums."));
  if (two) { cbCase->setEnabled(false); cbCase->setChecked(false); cbCase->setToolTip(T("Names are compared as the disks of the two directories do it.")); }
  auto * boxes = new QHBoxLayout; boxes->addWidget(optBox, 1); boxes->addWidget(cmpBox, 1); lay->addLayout(boxes);
  auto * cbSave = check(T("&Use same options next time"), "saveOptions", false);
  lay->addWidget(cbSave);
  // for this synchronization; what it cannot use depends on the direction (TFullSynchronizeDialog::ActualCopyParamAttrs)
  using Side = engine::TransferSide;
  const int limits[3] = { engine::transferLimits(Side::Any), engine::transferLimits(Side::Upload), engine::transferLimits(Side::Download) };
  auto * transfer = new TransferChoice(&d, false, [=] {
    return (mode[2]->isChecked() ? engine::tlMaskOnly : limits[dir[0]->isChecked() ? 0 : dir[1]->isChecked() ? 1 : 2])
           | (cbTime->isChecked() ? engine::tlNoTime : 0) | engine::tlNoNewerOnly; });
  lay->addWidget(transfer->box()); transfer->box()->setVisible(!two);

  auto * bb = new QDialogButtonBox(QDialogButtonBox::Ok | QDialogButtonBox::Cancel);
  bb->button(QDialogButtonBox::Ok)->setObjectName("dialogOk");
  if (!two) for (QPushButton * b : transfer->buttons()) bb->addButton(b, QDialogButtonBox::ResetRole);
  lay->addWidget(bb);

  // TFullSynchronizeDialog::UpdateControls
  auto sync = [&] {
    const bool both = dir[0]->isChecked();
    if (both && mode[1]->isChecked()) mode[0]->setChecked(true);
    const bool times = mode[2]->isChecked();
    if (times) { cbExisting->setChecked(true); cbDelete->setChecked(false); cbTime->setChecked(true); cbSum->setChecked(false); }
    if (both) { cbTime->setChecked(true); cbSize->setChecked(false); cbSum->setChecked(false); cbDelete->setChecked(false); }
    mode[1]->setEnabled(!both); mode[2]->setEnabled(timestamps);
    cbDelete->setEnabled(!both && !times); cbExisting->setEnabled(!times);
    cbTime->setEnabled(!both && !times); cbSize->setEnabled(!both); cbSum->setEnabled(checksum && !both && !times);
    cbSize->setText(times ? T("Same si&ze only") : T("File si&ze"));
    const bool here = !rq.options.selected.empty() && edLocal->text().trimmed() == rq.local && edRemote->text().trimmed() == rq.remote;
    cbSelected->setEnabled(here); if (!here) cbSelected->setChecked(false);
    transfer->refresh();
    bb->button(QDialogButtonBox::Ok)->setEnabled(!edLocal->text().trimmed().isEmpty() && !edRemote->text().trimmed().isEmpty());
  };
  for (QRadioButton * r : dir + mode) QObject::connect(r, &QRadioButton::toggled, &d, sync);
  QObject::connect(cbTime, &QCheckBox::toggled, &d, sync);
  for (QLineEdit * e : { edLocal, edRemote }) QObject::connect(e, &QLineEdit::textChanged, &d, sync);
  sync();
  const bool savedCase = rq.options.caseSensitive;
  auto criteria = [&] { return dir[0]->isChecked() || mode[2]->isChecked() || cbTime->isChecked() || cbSize->isChecked() || cbSum->isChecked(); };
  QObject::connect(bb, &QDialogButtonBox::rejected, &d, &QDialog::reject);
  QObject::connect(bb, &QDialogButtonBox::accepted, &d, [&] {
    // Without any criterion only missing files are found. Mirroring that way is what WinSCP does; say it.
    if (!criteria() && appMessage(&d, T("Synchronize"), T("No comparison criterion is selected: files that exist on both sides are not compared, only missing ones are "
                                  "synchronized.\n\nContinue?"), QMessageBox::Ok | QMessageBox::Cancel, QMessageBox::Cancel) != QMessageBox::Ok) return;
    d.accept();
  });
  if (execDialog(d, "synchronize") != QDialog::Accepted) return false;
  rq.local = edLocal->text().trimmed(); rq.remote = edRemote->text().trimmed();
  engine::SyncOptions & o = rq.options;
  o.direction = dir[0]->isChecked() ? 2 : dir[2]->isChecked() ? 1 : 0;
  o.mode = mode[2]->isChecked() ? 2 : mode[1]->isChecked() ? 1 : 0;
  o.del = cbDelete->isChecked(); o.existingOnly = cbExisting->isChecked();
  o.byTime = cbTime->isChecked(); o.bySize = cbSize->isChecked(); o.byChecksum = cbSum->isChecked(); o.caseSensitive = cbCase->isChecked();
  o.selectedOnly = cbSelected->isChecked();
  rq.preview = cbPreview->isChecked(); rq.transfer = two ? engine::TransferSettings() : transfer->settings();
  if (two) o.caseSensitive = savedCase;                   // (that of the synchronizations with a server)
  if (cbSave->isChecked()) saveSyncOptions(rq);
  return true;
}

//--- the checklist ---------------------------------------------------------------
namespace {
typedef engine::SyncItem I;
const char * const kKindIcon[] = { "", "syncupnew", "syncdownnew", "syncup", "syncdown", "syncdelremote", "syncdellocal" };
const char * const kKindText[] = { "", TN("Upload new local file"), TN("Download new remote file"), TN("Upload updated local file"),
                                   TN("Download updated remote file"), TN("Delete obsolete remote file"), TN("Delete obsolete local file") };
const char * const kKindTwoLocal[] = { "", TN("Copy new file to the right"), TN("Copy new file to the left"), TN("Copy updated file to the right"),
                                       TN("Copy updated file to the left"), TN("Delete obsolete file on the right"), TN("Delete obsolete file on the left") };
// What a file that was only moved looks like: new in one place, and to be deleted, on the same side, in another
I::Kind oppositeMove(I::Kind k)
{ return k == I::UploadNew ? I::DeleteRemote : k == I::DeleteRemote ? I::UploadNew : k == I::DownloadNew ? I::DeleteLocal : k == I::DeleteLocal ? I::DownloadNew : I::None; }
bool isNew(I::Kind k) { return k == I::UploadNew || k == I::DownloadNew; }
// WinSCP's rule: directories with the same name; files of the same size with the same name, or in the same directory
bool moveCandidates(const I & a, const I & b)
{
  if (b.kind == I::None || b.kind != oppositeMove(a.kind) || a.isDir != b.isDir) return false;
  auto split = [](const I & i) { const QString n = u8(i.name); const int at = n.lastIndexOf('/'); return std::pair<QString, QString>(at < 0 ? QString() : n.left(at), n.mid(at + 1)); };
  auto size = [](const I & i) { return (i.kind == I::UploadNew || i.kind == I::DeleteLocal ? i.local : i.remote).size; };
  const auto x = split(a), y = split(b); const bool sameName = x.second.compare(y.second, Qt::CaseInsensitive) == 0;
  return a.isDir ? sameName : size(a) == size(b) && (sameName || x.first == y.first);
}
QString when(const I::Side & s) { return formatPanelTime(s.mtimeSecs, s.secondsKnown); }
} // namespace

bool showSynchronizeChecklist(QWidget * parent, std::vector<I> items, const SyncMove & move, const SyncTools & tools, bool localBoth)
{
  const char * const * const kinds = localBoth ? kKindTwoLocal : kKindText;
  QDialog d(parent);
  d.setWindowTitle(T("Synchronization checklist"));
  d.resize(1060, 520);
  auto * outer = new QVBoxLayout(&d);
  auto * row = new QHBoxLayout; outer->addLayout(row, 1);
  auto * list = new QTreeWidget; list->setObjectName("checklist");
  list->setRootIsDecorated(false); list->setUniformRowHeights(true); list->setSelectionMode(QAbstractItemView::ExtendedSelection);
  list->setHeaderLabels({ T("Name"), localBoth ? T("Left directory") : T("Local directory"), T("Size"), T("Date modified"), "", localBoth ? T("Right directory") : T("Remote directory"), T("Size"), T("Date modified") });
  { const int w[] = { 170, 110, 75, 150, 34, 120, 75, 150 }; for (int i = 0; i < 8; ++i) list->setColumnWidth(i, columnFor(list, list->headerItem()->text(i), w[i])); }
  list->headerItem()->setTextAlignment(2, Qt::AlignRight); list->headerItem()->setTextAlignment(6, Qt::AlignRight);
  row->addWidget(list, 1);

  bool filling = false;
  auto show = [&](QTreeWidgetItem * it, const I & i) {
    filling = true;
    const bool noLocal = i.kind == I::DeleteRemote, noRemote = i.kind == I::DeleteLocal;
    const QString base = u8(i.name).section('/', -1);
    it->setText(0, base + (i.isDir ? "/" : "")); it->setIcon(0, entryIcon(base, i.isDir));
    it->setCheckState(0, i.checked ? Qt::Checked : Qt::Unchecked);
    auto side = [&](int c, const I::Side & s, bool nothing, bool isNew) {
      it->setText(c, nothing ? QString() : s.dir.empty() ? QString("./") : "./" + u8(s.dir) + "/");
      it->setText(c + 1, (nothing || isNew || (i.isDir && !i.sizeKnown)) ? QString() : u8(engine::formatPanelSize(s.size)));
      it->setText(c + 2, (nothing || isNew) ? QString() : when(s));
      it->setTextAlignment(c + 1, Qt::AlignRight | Qt::AlignVCenter);
    };
    side(1, i.local, noLocal, i.kind == I::DownloadNew); side(5, i.remote, noRemote, i.kind == I::UploadNew);
    it->setIcon(4, appIcon(kKindIcon[i.kind])); it->setToolTip(4, T(kinds[i.kind]));
    filling = false;
  };
  for (size_t n = 0; n < items.size(); ++n)
  { auto * it = new QTreeWidgetItem(list); it->setData(0, Qt::UserRole, (int)n); show(it, items[n]); }
  auto itemOf = [&](QTreeWidgetItem * it) -> I & { return items[(size_t)it->data(0, Qt::UserRole).toInt()]; };

  auto * side = new QVBoxLayout; row->addLayout(side);
  auto button = [&](const QString & text) { auto * b = new QPushButton(text); b->setAutoDefault(false); b->setMinimumWidth(110); side->addWidget(b); return b; };
  auto * ok = button(T("OK")); ok->setDefault(true); ok->setObjectName("dialogOk");
  auto * cancel = button(T("Cancel")); helpbutton::attach(d, "checklist", button(T("Help"))); side->addSpacing(24);
  auto * bCheck = button(T("Chec&k")); auto * bUncheck = button(T("&Uncheck"));
  auto * bAll = button(T("Check &All")); auto * bNone = button(T("U&ncheck All")); side->addSpacing(24);
  auto * bReverse = button(T("&Reverse"));
  auto * bMove = button(T("&Move")); bMove->setShortcut(QKeySequence("F6"));
  auto * bCommands = button(T("Co&mmands")); auto * commandMenu = new QMenu(bCommands); bCommands->setMenu(commandMenu); side->addSpacing(24);
  auto * bTools = button(T("&Tools")); auto * toolMenu = new QMenu(bTools); bTools->setMenu(toolMenu); side->addStretch(1);
  auto action = [&](const QString & text, const char * keys) { auto * a = toolMenu->addAction(text); a->setShortcut(QKeySequence(keys)); d.addAction(a); return a; };
  auto * aSize = action(T("C&alculate"), "Alt+Shift+Return"); auto * aSizeAll = action(T("Calc&ulate All"), "Ctrl+Alt+Shift+Return");
  toolMenu->addSeparator();
  auto * aFind = action(T("&Find Move Candidate"), "Ctrl+Alt+F6");
  toolMenu->setToolTipsVisible(true); commandMenu->setToolTipsVisible(true);
  aFind->setToolTip(T("Go to the next file that seems to have been only moved: new in one place, and to be deleted in another"));
  bMove->setToolTip(T("Move it on that side now, instead of deleting it and transferring it again"));

  // The status bar: all, then each kind of change - what is checked of what there is
  auto * status = new QHBoxLayout; QList<QLabel *> icons, texts;
  for (int k = 0; k <= 6; ++k)
  {
    auto * ic = new QLabel; ic->setPixmap(appIcon(k == 0 ? "sync" : kKindIcon[k]).pixmap(16, 16)); ic->setToolTip(k == 0 ? T("All") : T(kinds[k]));
    auto * tx = new QLabel; tx->setToolTip(ic->toolTip());
    status->addWidget(ic); status->addWidget(tx, 1); icons << ic; texts << tx;
  }
  outer->addLayout(status);
  // What "Move" would do with the selected ones: one new item, and those it can take the place of (WinSCP)
  auto movable = [&](std::vector<int> & from, int & to) {
    from.clear(); to = -1; const auto sel = list->selectedItems();
    for (QTreeWidgetItem * it : sel) if (const I & i = itemOf(it); isNew(i.kind)) { if (to >= 0) return false; to = i.index; } else from.push_back(i.index);
    if (to < 0 || from.empty()) return false;
    const I & target = items[(size_t)to]; bool sameType = true;
    for (int f : from) { const I & i = items[(size_t)f]; if (i.kind != oppositeMove(target.kind)) return false; sameType = sameType && i.isDir == target.isDir; }
    return target.isDir || (from.size() == 1 && sameType);
  };
  auto update = [&] {
    int n[7] = {}, c[7] = {}; qint64 bytes[7] = {};
    for (const I & i : items)
    {
      if (i.kind == I::None) continue;                 // (moved)
      const bool del = i.kind == I::DeleteLocal || i.kind == I::DeleteRemote;
      const qint64 size = del ? 0 : (i.kind == I::UploadNew || i.kind == I::UploadUpdate) ? i.local.size : i.remote.size;
      for (int k : { 0, (int)i.kind }) { ++n[k]; if (i.checked) { ++c[k]; bytes[k] += size; } }
    }
    for (int k = 0; k <= 6; ++k)
      texts[k]->setText(n[k] == 0 ? T("N/A") : bytes[k] > 0 ? T("%L1 of %L2 (%3)", c[k], n[k], u8(engine::formatSize(bytes[k]))) : T("%L1 of %L2", c[k], n[k]));
    ok->setEnabled(c[0] > 0);
    bAll->setEnabled(c[0] < n[0]); bNone->setEnabled(c[0] > 0);
    bool anyOn = false, anyOff = false; const auto sel = list->selectedItems();
    for (QTreeWidgetItem * it : sel) (itemOf(it).checked ? anyOn : anyOff) = true;
    bCheck->setEnabled(anyOff); bUncheck->setEnabled(anyOn); bReverse->setEnabled(!sel.isEmpty());
    std::vector<int> from; int to = -1;
    bMove->setEnabled(movable(from, to)); aFind->setEnabled(n[0] > 0);
    // (custom commands are for what is on both sides)
    bool anyDir = false, pairs = !sel.isEmpty(), dirs = false;
    for (QTreeWidgetItem * it : sel) { const I & i = itemOf(it); anyDir = anyDir || i.isDir; pairs = pairs && !i.isDir && (i.kind == I::UploadUpdate || i.kind == I::DownloadUpdate); }
    for (const I & i : items) dirs = dirs || (i.kind != I::None && i.isDir);
    aSize->setEnabled(tools.calculateSize && anyDir); aSizeAll->setEnabled(tools.calculateSize && dirs);
    bCommands->setEnabled(tools.run && pairs);
  };
  auto set = [&](const QList<QTreeWidgetItem *> & which, bool on) {
    for (QTreeWidgetItem * it : which) { I & i = itemOf(it); i = engine::synchronizeSet(i.index, on); show(it, i); }
    update();
  };
  auto everything = [&] { QList<QTreeWidgetItem *> r; for (int i = 0; i < list->topLevelItemCount(); ++i) r << list->topLevelItem(i); return r; };
  auto reverse = [&](const QList<QTreeWidgetItem *> & which) {
    for (QTreeWidgetItem * it : which) { I & i = itemOf(it); i = engine::synchronizeSet(i.index, i.checked, true); show(it, i); }
    update();
  };
  QObject::connect(list, &QTreeWidget::itemChanged, &d, [&](QTreeWidgetItem * it, int c) {
    if (filling || c != 0) return;
    I & i = itemOf(it); i = engine::synchronizeSet(i.index, it->checkState(0) == Qt::Checked); update(); });
  QObject::connect(list, &QTreeWidget::itemClicked, &d, [&](QTreeWidgetItem * it, int c) { if (c == 4) reverse({ it }); });      // "Click to reverse"
  QObject::connect(list, &QTreeWidget::itemSelectionChanged, &d, update);
  QObject::connect(bCheck, &QPushButton::clicked, &d, [&] { set(list->selectedItems(), true); });
  QObject::connect(bUncheck, &QPushButton::clicked, &d, [&] { set(list->selectedItems(), false); });
  QObject::connect(bAll, &QPushButton::clicked, &d, [&] { set(everything(), true); });
  QObject::connect(bNone, &QPushButton::clicked, &d, [&] { set(everything(), false); });
  QObject::connect(bReverse, &QPushButton::clicked, &d, [&] { reverse(list->selectedItems()); });
  QObject::connect(ok, &QPushButton::clicked, &d, &QDialog::accept);
  QObject::connect(cancel, &QPushButton::clicked, &d, &QDialog::reject);
  // From the focused item on, round the list; the one that is shown already is followed by its next candidate
  auto find = [&]() -> bool {
    const int n = list->topLevelItemCount(); if (n == 0) return false;
    QTreeWidgetItem * focused = list->currentItem() != nullptr ? list->currentItem() : list->topLevelItem(0);
    const auto sel = list->selectedItems(); const int start = list->indexOfTopLevelItem(focused);
    for (int k = 0; k <= n; ++k)
    {
      QTreeWidgetItem * it = list->topLevelItem((start + k) % n); const I & a = itemOf(it);
      if (a.kind == I::None || (it != focused && !isNew(a.kind))) continue;
      QList<QTreeWidgetItem *> found; for (int r = 0; r < n; ++r) if (moveCandidates(a, itemOf(list->topLevelItem(r)))) found << list->topLevelItem(r);
      int next = 0;
      if (k == 0 && sel.size() == 2 && it->isSelected()) next = found.indexOf(sel[0] == it ? sel[1] : sel[0]) + 1;
      if (next >= found.size()) continue;
      list->setCurrentItem(it, 0, QItemSelectionModel::ClearAndSelect | QItemSelectionModel::Rows); found[next]->setSelected(true);
      list->scrollToItem(found[next]); list->scrollToItem(it);
      return true;
    }
    return false;
  };
  auto moveNow = [&] {
    std::vector<int> from, moved; int to = -1;
    if (!movable(from, to)) return;
    const bool into = items[(size_t)to].isDir && (from.size() > 1 || !items[(size_t)from[0]].isDir);
    const bool ok = move(from, to, moved);
    if (ok && !into) moved.push_back(to);              // (a directory they went into still has the rest to be transferred)
    for (int m : moved) for (int r = list->topLevelItemCount() - 1; r >= 0; --r) if (QTreeWidgetItem * it = list->topLevelItem(r); itemOf(it).index == m) delete it;
    for (int m : moved) { items[(size_t)m].kind = I::None; items[(size_t)m].checked = false; }
    update();
  };
  QObject::connect(aFind, &QAction::triggered, &d, [&] { if (!find()) QApplication::beep(); });
  auto indexesOf = [&](const QList<QTreeWidgetItem *> & which, bool dirs) { std::vector<int> r; for (QTreeWidgetItem * it : which) if (itemOf(it).isDir == dirs) r.push_back(itemOf(it).index); return r; };
  auto calculate = [&](const QList<QTreeWidgetItem *> & which) {
    const std::vector<int> dirs = indexesOf(which, true);
    if (dirs.empty() || !tools.calculateSize) return;
    tools.calculateSize(dirs);
    for (QTreeWidgetItem * it : which) if (I & i = itemOf(it); i.isDir) { i = engine::synchronizeItem(i.index); show(it, i); }
    update();
  };
  QObject::connect(aSize, &QAction::triggered, &d, [&] { calculate(list->selectedItems()); });
  QObject::connect(aSizeAll, &QAction::triggered, &d, [&] { calculate(everything()); });
  // The commands have their keys here, too. They can be changed from this menu.
  QList<QAction *> commandActions;
  std::function<void()> fillCommands = [&] {
    commandMenu->clear(); for (QAction * a : commandActions) { d.removeAction(a); a->deleteLater(); }
    commandActions.clear();
    if (tools.commands) for (const customcommands::Command & c : tools.commands())
    {
      auto * a = new QAction(c.name, &d); a->setToolTip(plainTip(c.command)); a->setShortcut(QKeySequence::fromString(c.shortcut, QKeySequence::PortableText));
      QObject::connect(a, &QAction::triggered, &d, [&, c] { if (bCommands->isEnabled()) tools.run(c, indexesOf(list->selectedItems(), false)); });
      commandActions << a; commandMenu->addAction(a); d.addAction(a);
    }
    commandMenu->addSeparator();
    QAction * customize = commandMenu->addAction(appIcon("settings"), T("&Customize\xE2\x80\xA6"), &d, [&] { if (tools.customize) tools.customize(); QTimer::singleShot(0, &d, fillCommands); });
    customize->setEnabled(static_cast<bool>(tools.customize));
  };
  fillCommands();
  QObject::connect(bMove, &QPushButton::clicked, &d, moveNow);
  list->setContextMenuPolicy(Qt::CustomContextMenu);
  QObject::connect(list, &QWidget::customContextMenuRequested, &d, [&](const QPoint & at) {
    QMenu m;
    for (QPushButton * b : { bCheck, bUncheck, bReverse, bMove })
    { if (b == bReverse) m.addSeparator(); QAction * a = m.addAction(b->text(), b, [b] { b->click(); }); a->setEnabled(b->isEnabled()); a->setShortcut(b->shortcut()); }
    m.addAction(aSize); m.addAction(aSizeAll);
    QMenu * commands = m.addMenu(T("Custom Co&mmands")); commands->addActions(commandMenu->actions()); commands->setEnabled(bCommands->isEnabled());
    m.addAction(aFind);
    m.exec(list->viewport()->mapToGlobal(at)); });
  update();

  // Scripted runs: WINSCP_CHECKLIST="uncheck|<name>;reverse|<name>;none;all;find;select|<name>|<name>...;move;run|<command>;size;sizeall;command|<name>;commands", then what the list shows
  if (uiScripted())
  {
    for (const QString & step : qEnvironmentVariable("WINSCP_CHECKLIST").split(';', Qt::SkipEmptyParts))
    {
      const QString what = step.section('|', 0, 0), name = step.section('|', 1); QList<QTreeWidgetItem *> which;
      for (QTreeWidgetItem * it : everything()) if (u8(itemOf(it).name) == name) which << it;
      if (what == "all") set(everything(), true); else if (what == "none") set(everything(), false);
      else if (what == "check") set(which, true); else if (what == "uncheck") set(which, false); else if (what == "reverse") reverse(which);
      else if (what == "find")
      {
        const bool there = find(); QStringList names; for (QTreeWidgetItem * it : everything()) if (there && it->isSelected()) names << u8(itemOf(it).name);
        fprintf(stdout, "[checklist] candidates <%s> move=%d\n", names.join(" , ").toUtf8().constData(), there && bMove->isEnabled()); }
      else if (what == "select") { list->clearSelection(); const QStringList names = step.split('|').mid(1); for (QTreeWidgetItem * it : everything()) if (names.contains(u8(itemOf(it).name))) it->setSelected(true);
                                   fprintf(stdout, "[checklist] move=%d\n", bMove->isEnabled()); }
      else if (what == "move") bMove->click();
      else if (what == "size" || what == "sizeall")
      {
        (what == "size" ? aSize : aSizeAll)->trigger();
        for (QTreeWidgetItem * it : everything()) if (itemOf(it).isDir) fprintf(stdout, "[checklist] size %s local=<%s> remote=<%s>\n", itemOf(it).name.c_str(), it->text(2).toUtf8().constData(), it->text(6).toUtf8().constData());
      }
      else if (what == "command") { for (QAction * a : commandActions) if (a->text() == name) a->trigger(); }
      else if (what == "commands") { QStringList names; for (QAction * a : commandActions) names << a->text(); fprintf(stdout, "[checklist] commands=%s <%s>\n", bCommands->isEnabled() ? "on" : "off", names.join(" , ").toUtf8().constData()); fflush(stdout); }
      else if (what == "run") std::system(step.section('|', 1).toUtf8().constData());      // (what somebody else does meanwhile)
    }
    for (const I & i : items) if (i.kind != I::None) fprintf(stdout, "[checklist] %s %s: %s\n", i.checked ? "x" : "-", kinds[i.kind], i.name.c_str());
    fprintf(stdout, "[checklist] total %s\n", texts[0]->text().toUtf8().constData()); fflush(stdout);
  }
  return execDialog(d, "checklist") == QDialog::Accepted;
}
