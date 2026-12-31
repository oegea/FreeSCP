//---------------------------------------------------------------------------
// prefpages.cpp - see prefpages.h.
//---------------------------------------------------------------------------
#include "prefpages.h"

#include <QButtonGroup>
#include <QCheckBox>
#include <QComboBox>
#include <QCoreApplication>
#include <QDialog>
#include <QDialogButtonBox>
#include <QFileDialog>
#include <QFontComboBox>
#include <QFontInfo>
#include <QGridLayout>
#include <QGroupBox>
#include <QHBoxLayout>
#include <QKeySequence>
#include <QLabel>
#include <QLineEdit>
#include <QListWidget>
#include <QPushButton>
#include <QRadioButton>
#include <QSettings>
#include <QShortcut>
#include <QSpinBox>
#include <QTimer>
#include <QTreeWidget>
#include <QVBoxLayout>
#include <memory>

#include "colorbutton.h"
#include "editor.h"
#include "filepanel.h"
#include "keys.h"
#include "preferences.h"
#include "uicommon.h"
#include "uioptions.h"

namespace preferences {

qint64 parseSize(const QString & text)
{
  QString t = text.trimmed().toUpper();
  qint64 unit = 1;
  if (t.endsWith('B')) t.chop(1);
  if (t.endsWith('K')) unit = 1024; else if (t.endsWith('M')) unit = 1024 * 1024; else if (t.endsWith('G')) unit = 1024 * 1024 * 1024;
  if (unit > 1) t.chop(1);
  bool ok = false; const qint64 n = t.trimmed().toLongLong(&ok);
  return (ok && n > 0 && n <= (Q_INT64_C(1) << 50) / unit) ? n * unit : -1;
}

QString sizeText(qint64 bytes)
{
  for (const auto & u : { std::make_pair(30, "G"), std::make_pair(20, "M"), std::make_pair(10, "K") })
    if (bytes > 0 && bytes % (Q_INT64_C(1) << u.first) == 0) return QString::number(bytes >> u.first) + u.second;
  return QString::number(bytes);
}

//--- Interface, Panels, Internal editor ---------------------------------------
void loadInterface(QSettings & s)
{
  UiOptions u;
  u.theme = qBound(0, s.value("interface/theme", u.theme).toInt(), 2);
  u.explorer = s.value("interface/explorer", u.explorer).toBool(); u.explorerFullPath = s.value("explorer/fullPath", u.explorerFullPath).toBool();
  u.toolbarSize = qBound(0, s.value("toolbars/size", u.toolbarSize).toInt(), 2); u.toolbarText = s.value("toolbars/text", u.toolbarText).toBool();
  u.sizeFormat = qBound(0, s.value("panels/sizeFormat", u.sizeFormat).toInt(), 2);
  u.naturalOrder = s.value("panels/naturalOrder", u.naturalOrder).toBool(); u.dirsByName = s.value("panels/dirsByName", u.dirsByName).toBool();
  u.panelFontName = s.value("panels/fontName").toString(); u.panelFontSize = qBound(4, s.value("panels/fontSize", 12).toInt(), 72);
  u.editorFontName = s.value("editor/fontName").toString(); u.editorFontSize = qBound(4, s.value("editor/fontSize", 12).toInt(), 96);
  u.editorTextColor = qBound(-1, s.value("editor/textColor", -1).toInt(), 0xFFFFFF); u.editorBackground = qBound(-1, s.value("editor/background", -1).toInt(), 0xFFFFFF);
  u.editorTabSize = qBound(1, s.value("editor/tabSize", u.editorTabSize).toInt(), 99);
  u.editorWordWrap = s.value("editor/wordWrap", u.editorWordWrap).toBool();
  u.editorEncoding = qBound(0, s.value("editor/encoding", u.editorEncoding).toInt(), 1);
  u.doubleClick = qBound(0, s.value("panels/doubleClick", u.doubleClick).toInt(), 2);
  u.deleteToTrash = s.value("panels/deleteToTrash", u.deleteToTrash).toBool();
  u.explorerSelection = s.value("panels/explorerSelection", u.explorerSelection).toBool();
  u.confirmDoubleClickCopy = s.value("panels/confirmDoubleClickCopy", u.confirmDoubleClickCopy).toBool();
  u.showInaccessible = s.value("panels/showInaccessible", u.showInaccessible).toBool();
  const int colors = qBound(0, s.beginReadArray("fileColors"), 1000);
  for (int i = 0; i < colors; ++i)
  {
    s.setArrayIndex(i); FileColor c; c.mask = s.value("mask").toString(); bool ok = false; c.color = s.value("color").toString().toInt(&ok, 16);
    if (ok && c.color >= 0 && c.color <= 0xFFFFFF && !c.mask.isEmpty()) u.fileColors << c;
  }
  s.endArray();
  u.confirmClosing = s.value("prefs/confirmClosing", u.confirmClosing).toBool();
  u.confirmDrop = s.value("prefs/confirmDrop", u.confirmDrop).toBool();
  u.syncSummary = s.value("prefs/syncSummary", u.syncSummary).toBool();
  u.beep = s.value("prefs/beep", u.beep).toBool(); u.beepAfter = qBound(0, s.value("prefs/beepAfter", u.beepAfter).toInt(), 999);
  u.queueView = qBound(0, s.value("queue/view", u.queueView).toInt(), 2);
  // (scripted runs look at the queue at their end, however long they take)
  u.queueKeep = qBound(-1, s.value("queue/keepDone", qEnvironmentVariableIsEmpty("WINSCP_UITEST") ? u.queueKeep : -1).toInt(), 86400);
  gUi = u;
  engine::setPanelSizeFormat(gUi.sizeFormat);
}

namespace {
// "Use custom font": which one and how large, with an example of it.
struct FontChoice
{
  QGroupBox * box; QCheckBox * own; QFontComboBox * name; QSpinBox * size;
  FontChoice(const QString & title, const QString & object, const QString & current, int currentSize, const QFont & standard)
  {
    box = new QGroupBox(title); auto * v = new QVBoxLayout(box);
    own = new QCheckBox(T("&Use custom font")); own->setObjectName(object + "Own"); own->setChecked(!current.isEmpty());
    name = new QFontComboBox; name->setObjectName(object); name->setEditable(false); name->setMaximumWidth(280);
    size = new QSpinBox; size->setObjectName(object + "Size"); size->setRange(4, 72); size->setSuffix(" pt");
    const QFont f = current.isEmpty() ? standard : QFont(current);
    // (the system's own font is not in the list on macOS: one that looks like it)
    const bool fixed = QFontInfo(standard).fixedPitch();
    for (const QString & n : { QFontInfo(f).family(), QString(fixed ? "Menlo" : "Helvetica Neue"), QString(fixed ? "DejaVu Sans Mono" : "DejaVu Sans"), QString(fixed ? "Courier New" : "Arial") })
      if (const int i = name->findText(n, Qt::MatchFixedString); i >= 0) { name->setCurrentIndex(i); break; }
    size->setValue(current.isEmpty() ? QFontInfo(standard).pointSize() : currentSize);
    auto * example = new QLabel("AaBbCc 123  index.html"); example->setMargin(6); example->setAutoFillBackground(true); example->setBackgroundRole(QPalette::Base); example->setForegroundRole(QPalette::Text);
    auto * row = new QHBoxLayout; row->addWidget(name, 1); row->addWidget(size); row->addStretch(1);
    v->addWidget(own); v->addLayout(row); v->addWidget(example);
    // (not through `this`: the controls live longer than this structure)
    auto show = [o = own, n = name, z = size, standard, example] {
      n->setEnabled(o->isChecked()); z->setEnabled(o->isChecked());
      QFont e = standard; if (o->isChecked()) { e = QFont(n->currentFont().family()); e.setPointSize(z->value()); }
      example->setFont(e);
    };
    show();
    QObject::connect(own, &QCheckBox::toggled, box, show); QObject::connect(name, &QFontComboBox::currentFontChanged, box, show); QObject::connect(size, &QSpinBox::valueChanged, box, show);
  }
  QString family() const { return own->isChecked() ? name->currentFont().family() : QString(); }
};
} // namespace

PrefPage interfacePage()
{
  auto * page = new QWidget; auto * lay = new QVBoxLayout(page);
  auto * box = new QGroupBox(T("Theme")); auto * row = new QHBoxLayout(box);
  auto * combo = new QComboBox; combo->setObjectName("theme"); combo->addItems({ T("Automatic"), T("Light"), T("Dark") }); combo->setCurrentIndex(gUi.theme);
  auto * label = new QLabel(T("Interface &theme:")); label->setBuddy(combo);
  row->addWidget(label); row->addStretch(1); row->addWidget(combo);
  lay->addWidget(box);
  // WinSCP's two interfaces
  auto * ui = new QGroupBox(T("User Interface")); auto * g = new QGridLayout(ui);
  auto * commander = new QRadioButton(T("&Commander")), * explorer = new QRadioButton(T("&Explorer"));
  commander->setObjectName("commander"); explorer->setObjectName("explorer"); (gUi.explorer ? explorer : commander)->setChecked(true);
  auto * about = new QLabel(T("\xE2\x80\xA2 two panels (left for local directory, right for remote directory)\n\xE2\x80\xA2 keyboard shortcuts like in Norton Commander (and other similar programs as Total Commander, Midnight Commander...)\n\xE2\x80\xA2 drag & drop to/from both panels"));
  auto * aboutExplorer = new QLabel(T("\xE2\x80\xA2 only remote directory\n\xE2\x80\xA2 keyboard shortcuts like in Windows File Explorer\n\xE2\x80\xA2 drag & drop"));
  auto * full = new QCheckBox(T("&Show full path on address bar")); full->setObjectName("explorerFullPath"); full->setChecked(gUi.explorerFullPath);      // (WinSCP: on a page of its own)
  for (QLabel * l : { about, aboutExplorer }) { l->setTextFormat(Qt::PlainText); l->setWordWrap(true); }
  g->addWidget(commander, 0, 0, Qt::AlignTop); g->addWidget(about, 0, 1); g->addWidget(explorer, 1, 0, Qt::AlignTop); g->addWidget(aboutExplorer, 1, 1); g->addWidget(full, 2, 1);
  g->setColumnStretch(1, 1); g->setHorizontalSpacing(24); g->setVerticalSpacing(14);
  static const bool running = gUi.explorer;               // the one of this start
  auto * later = new QLabel(T("Changes will apply on the next start.")); later->setObjectName("interfaceLater");
  auto sync = [=] { full->setEnabled(explorer->isChecked()); later->setVisible(explorer->isChecked() != running); };
  sync(); QObject::connect(explorer, &QRadioButton::toggled, page, sync);
  lay->addWidget(ui); lay->addWidget(later); lay->addStretch(1);
  PrefPage p; p.name = TN("Interface"); p.widget = page;
  p.apply = [=](QSettings & s) {
    s.setValue("interface/theme", combo->currentIndex());
    gUi.explorer = explorer->isChecked(); s.setValue("interface/explorer", gUi.explorer);
    gUi.explorerFullPath = full->isChecked(); s.setValue("explorer/fullPath", gUi.explorerFullPath);
    if (combo->currentIndex() == gUi.theme) return;
    gUi.theme = combo->currentIndex(); theme::apply(gUi.theme);
  };
  return p;
}

// WinSCP's Environment > Languages. The first one, which WinSCP does not need (its setup asks): what the system says.
PrefPage languagesPage()
{
  auto * page = new QWidget; auto * lay = new QVBoxLayout(page);
  auto * box = new QGroupBox(T("Languages")); auto * v = new QVBoxLayout(box); lay->addWidget(box, 1);
  auto * list = new QListWidget; list->setObjectName("language"); v->addWidget(list, 1);
  const QString chosen = QSettings().value("interface/language").toString();
  auto add = [&](const QString & text, const QString & code) { auto * i = new QListWidgetItem(text, list); i->setData(Qt::UserRole, code); if (code == chosen) list->setCurrentItem(i); };
  add(T("Automatic (%1)", translate::name(translate::automatic())), QString());
  for (const auto & l : translate::languages()) add(l.second, l.first);
  if (list->currentRow() < 0) list->setCurrentRow(0);
  auto * hint = new QLabel(T("What has not been translated is shown in English.")); hint->setWordWrap(true); hint->setForegroundRole(QPalette::PlaceholderText); v->addWidget(hint);
  auto * later = new QLabel(T("Changes will apply on the next start.")); later->setObjectName("languageLater"); v->addWidget(later);
  auto code = [list] { return list->currentItem() ? list->currentItem()->data(Qt::UserRole).toString() : QString(); };
  auto sync = [=] { later->setVisible(code() != chosen); };
  sync(); QObject::connect(list, &QListWidget::currentRowChanged, page, sync);
  PrefPage p; p.name = TN("Languages"); p.widget = page;
  p.apply = [=](QSettings & s) { if (code().isEmpty()) s.remove("interface/language"); else s.setValue("interface/language", code()); };
  return p;
}

PrefPage panelsPage(QDialog *)
{
  auto * page = new QWidget; auto * lay = new QVBoxLayout(page);
  auto * common = new QGroupBox(T("Common")); auto * cl = new QVBoxLayout(common);
  auto * hidden = new QCheckBox(T("&Show hidden files (%1)", QKeySequence(keys::hiddenFiles()).toString(QKeySequence::NativeText))); hidden->setObjectName("showHidden"); hidden->setChecked(gShowHidden);
  auto * alt = new QCheckBox(T("Alternating row colors")); alt->setObjectName("altColors"); alt->setChecked(gAltColors);
  auto * size = new QComboBox; size->setObjectName("sizeFormat"); size->addItems({ T("Bytes"), T("Kilobytes"), T("Short format") }); size->setCurrentIndex(gUi.sizeFormat);
  auto * sizeLabel = new QLabel(T("Show file si&zes in:")); sizeLabel->setBuddy(size);
  auto * sizeRow = new QHBoxLayout; sizeRow->addWidget(sizeLabel); sizeRow->addStretch(1); sizeRow->addWidget(size);
  auto * natural = new QCheckBox(T("Use &natural order numerical sorting")); natural->setObjectName("naturalOrder"); natural->setChecked(gUi.naturalOrder);
  auto * dirsByName = new QCheckBox(T("Always sort &directories by name")); dirsByName->setObjectName("dirsByName"); dirsByName->setChecked(gUi.dirsByName);
  auto * whole = new QCheckBox(T("Select &whole name when renaming file")); whole->setObjectName("renameWholeName"); whole->setChecked(gUi.renameWholeName);
  cl->addWidget(hidden); cl->addWidget(alt); cl->addWidget(whole); cl->addWidget(natural); cl->addWidget(dirsByName); cl->addLayout(sizeRow);
  auto * search = new QComboBox; search->setObjectName("panelSearch"); search->addItems({ T("Beginning of name only"), T("Any part of name"), T("All columns") });
  search->setCurrentIndex(qBound(0, QSettings().value("panel/search", 0).toInt(), 2));
  auto * searchLabel = new QLabel(T("&Incremental search:")); searchLabel->setBuddy(search);
  auto * searchRow = new QHBoxLayout; searchRow->addWidget(searchLabel); searchRow->addStretch(1); searchRow->addWidget(search); cl->addLayout(searchRow);
  // (WinSCP's third choice, "Never", is not here: a click marks as everywhere else)
  auto * marks = new QComboBox; marks->setObjectName("explorerSelection"); marks->addItems({ T("Mouse only"), T("Mouse and Keyboard") }); marks->setCurrentIndex(gUi.explorerSelection ? 1 : 0);
  auto * marksLabel = new QLabel(T("&Explorer-style selection:")); marksLabel->setBuddy(marks);
  auto * marksRow = new QHBoxLayout; marksRow->addWidget(marksLabel); marksRow->addStretch(1); marksRow->addWidget(marks);
  if (!gUi.explorer) cl->addLayout(marksRow); else { marks->setParent(page); marks->hide(); marksLabel->setParent(page); marksLabel->hide(); }        // (Explorer's own interface marks like that anyway)
  auto standard = [] { const QString own = gUi.panelFontName; gUi.panelFontName.clear(); const QFont f = denseFont(QApplication::font("QTableView")); gUi.panelFontName = own; return f; };
  const FontChoice font(T("Panel font"), "panelFont", gUi.panelFontName, gUi.panelFontSize, standard());
  auto * cmp = new QGroupBox(T("Compare directory criteria")); auto * cmpLay = new QVBoxLayout(cmp);
  auto * byTime = new QCheckBox(T("Compare by &time (mark the newer file)")); byTime->setChecked(gCompareByTime);
  auto * bySize = new QCheckBox(T("Compare by &size (mark files whose sizes differ)")); bySize->setChecked(gCompareBySize);
  auto * hint = new QLabel(T("Files that exist in one panel only are always marked.")); hint->setForegroundRole(QPalette::PlaceholderText);
  cmpLay->addWidget(byTime); cmpLay->addWidget(bySize); cmpLay->addWidget(hint);
  auto * dbl = new QGroupBox(T("Double-click")); auto * dl = new QGridLayout(dbl);
  auto * action = new QComboBox; action->setObjectName("doubleClick"); action->addItems({ T("Open"), T("Copy"), T("Edit") }); action->setCurrentIndex(gUi.doubleClick);
  auto * actionLabel = new QLabel(T("&Operation to perform on double-click:")); actionLabel->setBuddy(action);
  auto * ask = new QCheckBox(T("&Confirm copy on double-click operation")); ask->setObjectName("confirmDoubleClickCopy"); ask->setChecked(gUi.confirmDoubleClickCopy);
  dl->addWidget(actionLabel, 0, 0); dl->addWidget(action, 0, 1); dl->addWidget(ask, 1, 0, 1, 2); dl->setColumnStretch(0, 1);
  auto sync = [=] { ask->setEnabled(action->currentIndex() == UiOptions::DoubleClickCopy); };
  sync(); QObject::connect(action, &QComboBox::currentIndexChanged, page, sync);
  lay->addWidget(common); lay->addWidget(dbl); lay->addWidget(font.box); lay->addWidget(cmp); lay->addStretch(1);
  PrefPage p; p.name = TN("Panels"); p.widget = page;
  p.apply = [=](QSettings & s) {
    gShowHidden = hidden->isChecked(); gAltColors = alt->isChecked(); gCompareByTime = byTime->isChecked(); gCompareBySize = bySize->isChecked();
    s.setValue("panel/search", search->currentIndex());
    s.setValue("prefs/showHidden", gShowHidden); s.setValue("prefs/altColors", gAltColors);
    s.setValue("prefs/compareByTime", gCompareByTime); s.setValue("prefs/compareBySize", gCompareBySize);
    gUi.sizeFormat = size->currentIndex(); gUi.panelFontName = font.family(); gUi.panelFontSize = font.size->value();
    s.setValue("panels/sizeFormat", gUi.sizeFormat); s.setValue("panels/fontName", gUi.panelFontName); s.setValue("panels/fontSize", gUi.panelFontSize);
    engine::setPanelSizeFormat(gUi.sizeFormat);
    gUi.naturalOrder = natural->isChecked(); s.setValue("panels/naturalOrder", gUi.naturalOrder);
    gUi.renameWholeName = whole->isChecked(); s.setValue("panels/renameWholeName", gUi.renameWholeName);
    gUi.dirsByName = dirsByName->isChecked(); s.setValue("panels/dirsByName", gUi.dirsByName);
    gUi.explorerSelection = marks->currentIndex() == 1; s.setValue("panels/explorerSelection", gUi.explorerSelection);
    gUi.doubleClick = action->currentIndex(); gUi.confirmDoubleClickCopy = ask->isChecked();
    s.setValue("panels/doubleClick", gUi.doubleClick); s.setValue("panels/confirmDoubleClickCopy", gUi.confirmDoubleClickCopy);
  };
  return p;
}

// WinSCP's "File color" dialog: a mask and a color, with an example.
static bool editFileColor(QWidget * parent, FileColor & c)
{
  QDialog d(parent); d.setWindowTitle(T("File color")); d.setMinimumWidth(430);
  auto * lay = new QVBoxLayout(&d);
  auto * mask = new QLineEdit(c.mask); mask->setObjectName("mask"); mask->selectAll();
  auto * label = new QLabel(T("File &mask:")); label->setBuddy(mask);
  auto * hint = new QLabel(T("*.txt     *.jpg; *.png     *.php | config.php   (all but)     *>1M   (larger)     *<7D   (changed within a week)     node_modules/   (directory)     /var/log/*.log"));
  hint->setWordWrap(true); hint->setForegroundRole(QPalette::PlaceholderText);
  auto * color = new ColorButton(T("&Color"), c.color, false, &d); color->setObjectName("color");
  auto * example = new QLabel("index.html          11 KB\nphoto.jpg            270 KB"); example->setMargin(8); example->setAutoFillBackground(true); example->setBackgroundRole(QPalette::Base); example->setForegroundRole(QPalette::Text); example->setObjectName("example");
  auto * bb = new QDialogButtonBox(QDialogButtonBox::Ok | QDialogButtonBox::Cancel); auto * ok = bb->button(QDialogButtonBox::Ok); ok->setObjectName("dialogOk");
  auto * row = new QHBoxLayout; row->addWidget(color); row->addWidget(example, 1);
  lay->addWidget(label); lay->addWidget(mask); lay->addWidget(hint); lay->addLayout(row); lay->addWidget(bb);
  auto sync = [&] {
    ok->setEnabled(!mask->text().trimmed().isEmpty());
    QPalette p = example->palette(); const int base = int(p.color(QPalette::Base).rgb() & 0xFFFFFF);
    p.setColor(QPalette::Text, QColor(QRgb(panellogic::readableOn(color->color(), base, 4.5)))); example->setPalette(p);
  };
  sync(); color->onChange = sync; QObject::connect(mask, &QLineEdit::textChanged, &d, sync);
  QObject::connect(bb, &QDialogButtonBox::rejected, &d, &QDialog::reject);
  QObject::connect(bb, &QDialogButtonBox::accepted, &d, [&] {
    std::string why;
    if (!engine::validateFileMask(s8(mask->text().trimmed()), &why)) { appMessage(&d, T("File color"), u8(why)); mask->setFocus(); return; }
    d.accept();
  });
  if (execDialog(d, "filecolor") != QDialog::Accepted) return false;
  c.mask = mask->text().trimmed(); c.color = color->color();
  return true;
}

PrefPage fileColorsPage(QDialog * dialog)
{
  auto * page = new QWidget; auto * lay = new QVBoxLayout(page);
  auto * box = new QGroupBox(T("File colors")); auto * v = new QVBoxLayout(box);
  auto items = std::make_shared<QList<FileColor>>(gUi.fileColors);
  auto * list = new QTreeWidget; list->setObjectName("fileColorList"); list->setHeaderHidden(true); list->setRootIsDecorated(false);
  auto * hint = new QLabel(T("The first mask that matches decides.")); hint->setForegroundRole(QPalette::PlaceholderText);
  auto button = [](const QString & text, const char * name) { auto * b = new QPushButton(text); b->setObjectName(name); b->setAutoDefault(false); return b; };
  auto * add = button(T("&Add\xE2\x80\xA6"), "fileColorAdd"); auto * edit = button(T("&Edit\xE2\x80\xA6"), "fileColorEdit"); auto * remove = button(T("&Remove"), "fileColorRemove");
  auto * up = button(T("&Up"), "fileColorUp"); auto * down = button(T("&Down"), "fileColorDown");
  auto * g = new QGridLayout; g->addWidget(add, 0, 0); g->addWidget(edit, 0, 1); g->addWidget(up, 0, 3); g->addWidget(remove, 1, 0); g->addWidget(down, 1, 3); g->setColumnStretch(2, 1);
  v->addWidget(list, 1); v->addWidget(hint); v->addLayout(g); lay->addWidget(box, 1);
  auto current = [list] { return list->indexOfTopLevelItem(list->currentItem()); };
  auto sync = [=] {
    const int i = current(), n = (int)items->size();
    edit->setEnabled(i >= 0); remove->setEnabled(i >= 0); up->setEnabled(i > 0); down->setEnabled(i >= 0 && i < n - 1);
  };
  auto fill = [=](int select) {
    list->clear();
    const int base = int(list->palette().color(QPalette::Base).rgb() & 0xFFFFFF);
    for (const FileColor & c : *items)
    { auto * it = new QTreeWidgetItem(QStringList(c.mask)); it->setForeground(0, QColor(QRgb(panellogic::readableOn(c.color, base, 4.5)))); list->addTopLevelItem(it); }
    if (select >= 0 && select < list->topLevelItemCount()) list->setCurrentItem(list->topLevelItem(select));
    sync();
  };
  fill(0);
  auto doAdd = [=] {
    FileColor c { "*.*", 0x1060D0 };
    if (!editFileColor(dialog, c)) return;
    const int i = current() < 0 ? (int)items->size() : current();        // WinSCP: before the selected one
    items->insert(i, c); fill(i);
  };
  auto doEdit = [=] { const int i = current(); if (i < 0) return; FileColor c = items->at(i); if (editFileColor(dialog, c)) { (*items)[i] = c; fill(i); } };
  auto doRemove = [=] { const int i = current(); if (i < 0) return; items->removeAt(i); fill(qMin(i, (int)items->size() - 1)); };
  QObject::connect(list, &QTreeWidget::currentItemChanged, page, sync);
  QObject::connect(list, &QTreeWidget::itemDoubleClicked, page, doEdit);
  QObject::connect(add, &QPushButton::clicked, page, doAdd); QObject::connect(edit, &QPushButton::clicked, page, doEdit); QObject::connect(remove, &QPushButton::clicked, page, doRemove);
  QObject::connect(up, &QPushButton::clicked, page, [=] { const int i = current(); if (i > 0) { items->swapItemsAt(i, i - 1); fill(i - 1); } });
  QObject::connect(down, &QPushButton::clicked, page, [=] { const int i = current(); if (i >= 0 && i + 1 < items->size()) { items->swapItemsAt(i, i + 1); fill(i + 1); } });
  for (const auto & k : { std::make_pair(Qt::Key_Delete, 0), std::make_pair(Qt::Key_Insert, 1) })
  { auto * s = new QShortcut(QKeySequence(k.first), list); s->setContext(Qt::WidgetShortcut); if (k.second == 0) QObject::connect(s, &QShortcut::activated, page, doRemove); else QObject::connect(s, &QShortcut::activated, page, doAdd); }
  PrefPage p; p.name = TN("File colors"); p.widget = page;
  p.apply = [=](QSettings & s) {
    gUi.fileColors = *items;
    s.remove("fileColors"); s.beginWriteArray("fileColors", (int)items->size());
    for (int i = 0; i < items->size(); ++i) { s.setArrayIndex(i); s.setValue("mask", items->at(i).mask); s.setValue("color", QString::number(items->at(i).color, 16).rightJustified(6, '0')); }
    s.endArray();
  };
  return p;
}

PrefPage localPanelPage()
{
  auto * page = new QWidget; auto * lay = new QVBoxLayout(page);
  auto * box = new QGroupBox(T("Local panel")); auto * v = new QVBoxLayout(box);
  auto * trash = new QCheckBox(T("&Delete files to recycle bin")); trash->setObjectName("deleteToTrash"); trash->setChecked(gUi.deleteToTrash);
  trash->setToolTip(T("Shift+Delete does the opposite: with this option it deletes the files permanently."));
  v->addWidget(trash); lay->addWidget(box); lay->addStretch(1);
  PrefPage p; p.name = TN("Local"); p.widget = page;
  p.apply = [=](QSettings & s) { gUi.deleteToTrash = trash->isChecked(); s.setValue("panels/deleteToTrash", gUi.deleteToTrash); };
  return p;
}

PrefPage remotePanelPage()
{
  auto * page = new QWidget; auto * lay = new QVBoxLayout(page);
  auto * box = new QGroupBox(T("Remote panel")); auto * v = new QVBoxLayout(box);
  auto * show = new QCheckBox(T("Show in&accessible directories")); show->setObjectName("showInaccessible"); show->setChecked(gUi.showInaccessible);
  v->addWidget(show); lay->addWidget(box); lay->addStretch(1);
  PrefPage p; p.name = TN("Remote"); p.widget = page;
  p.apply = [=](QSettings & s) { gUi.showInaccessible = show->isChecked(); s.setValue("panels/showInaccessible", gUi.showInaccessible); };
  return p;
}

PrefPage backgroundPage()
{
  auto * page = new QWidget; auto * lay = new QVBoxLayout(page);
  auto * box = new QGroupBox(T("Background transfers")); auto * g = new QGridLayout(box);
  auto * limit = new QSpinBox; limit->setObjectName("transferLimit"); limit->setRange(1, 9); limit->setValue(gParallelMax);
  auto * limitLabel = new QLabel(T("&Maximal number of transfers at the same time:")); limitLabel->setBuddy(limit);
  static const int kKeep[] = { 0, 15, 60, 15 * 60, 60 * 60, -1 };
  auto * keep = new QComboBox; keep->setObjectName("queueKeep"); keep->addItems({ T("Never"), T("15 seconds"), T("1 minute"), T("15 minutes"), T("1 hour"), T("Forever") });
  keep->setCurrentIndex(5); for (int i = 0; i < 6; ++i) if (kKeep[i] == gUi.queueKeep) keep->setCurrentIndex(i);
  auto * keepLabel = new QLabel(T("Display &completed transfers in queue for:")); keepLabel->setBuddy(keep);
  auto * keepHint = new QLabel(T("Failed ones stay until they are deleted from the queue.")); keepHint->setForegroundRole(QPalette::PlaceholderText);
  g->addWidget(limitLabel, 0, 0); g->addWidget(limit, 0, 1); g->addWidget(keepLabel, 1, 0); g->addWidget(keep, 1, 1); g->addWidget(keepHint, 2, 0, 1, 2); g->setColumnStretch(0, 1);
  auto * view = new QGroupBox(T("Queue list")); auto * v = new QVBoxLayout(view);
  QRadioButton * r[] = { new QRadioButton(T("&Show")), new QRadioButton(T("Hide &when empty")), new QRadioButton(T("&Hide")) };
  const char * const names[] = { "queueShow", "queueHideWhenEmpty", "queueHide" };
  for (int i = 0; i < 3; ++i) { r[i]->setObjectName(names[i]); r[i]->setChecked(i == gUi.queueView); v->addWidget(r[i]); }
  auto * popup = new QCheckBox(T("&Automatically popup prompts of background transfers when idle")); popup->setObjectName("queueAutoPopup"); popup->setChecked(QSettings().value("queue/autoPopup", true).toBool());
  g->addWidget(popup, 3, 0, 1, 2);
  lay->addWidget(box); lay->addWidget(view); lay->addStretch(1);
  PrefPage p; p.name = TN("Background"); p.widget = page;
  p.apply = [=, show = r[0], hide = r[2]](QSettings & s) {
    gParallelMax = limit->value(); s.setValue("prefs/parallelMax", gParallelMax); engine::setQueueLimit(gParallelMax);
    s.setValue("queue/autoPopup", popup->isChecked());
    gUi.queueKeep = kKeep[keep->currentIndex()]; s.setValue("queue/keepDone", gUi.queueKeep);
    gUi.queueView = show->isChecked() ? UiOptions::QueueShow : hide->isChecked() ? UiOptions::QueueHide : UiOptions::QueueHideWhenEmpty; s.setValue("queue/view", gUi.queueView);
  };
  return p;
}

PrefPage internalEditorPage(QDialog * dialog)
{
  auto * page = new QWidget; auto * lay = new QVBoxLayout(page);
  auto * box = new QGroupBox(T("Display")); auto * g = new QGridLayout(box);
  auto * wrap = new QCheckBox(T("&Wrap long lines")); wrap->setObjectName("editorWrap"); wrap->setChecked(gUi.editorWordWrap);
  auto * tab = new QSpinBox; tab->setObjectName("editorTabSize"); tab->setRange(1, 99); tab->setValue(gUi.editorTabSize);
  auto * tabLabel = new QLabel(T("&Tabulator size:")); tabLabel->setBuddy(tab);
  auto * enc = new QComboBox; enc->setObjectName("editorEncoding"); enc->addItems({ "UTF-8", "ISO-8859-1" }); enc->setCurrentIndex(gUi.editorEncoding);
  auto * encLabel = new QLabel(T("Default en&coding:")); encLabel->setBuddy(enc);
  auto * encHint = new QLabel(T("The encoding of a file is recognized. This one is for files that have nothing but ASCII characters, or are new.")); encHint->setWordWrap(true); encHint->setForegroundRole(QPalette::PlaceholderText);
  g->addWidget(wrap, 0, 0, 1, 2); g->addWidget(tabLabel, 1, 0); g->addWidget(tab, 1, 1); g->addWidget(encLabel, 2, 0); g->addWidget(enc, 2, 1); g->addWidget(encHint, 3, 0, 1, 2); g->setColumnStretch(0, 1);
  const FontChoice font(T("Font"), "editorFont", gUi.editorFontName, gUi.editorFontSize, defaultEditorFont());
  auto * text = new ColorButton(T("Text color"), gUi.editorTextColor, true, dialog); text->setObjectName("editorTextColor");
  auto * back = new ColorButton(T("Background color"), gUi.editorBackground, true, dialog); back->setObjectName("editorBackground");
  auto * colors = new QHBoxLayout; colors->addWidget(text); colors->addWidget(back); colors->addStretch(1);
  static_cast<QVBoxLayout *>(font.box->layout())->addLayout(colors);
  lay->addWidget(box); lay->addWidget(font.box); lay->addStretch(1);
  PrefPage p; p.name = TN("Internal editor"); p.widget = page;
  p.apply = [=](QSettings & s) {
    gUi.editorWordWrap = wrap->isChecked(); gUi.editorTabSize = tab->value(); gUi.editorEncoding = enc->currentIndex();
    gUi.editorFontName = font.family(); gUi.editorFontSize = font.size->value(); gUi.editorTextColor = text->color(); gUi.editorBackground = back->color();
    s.setValue("editor/wordWrap", gUi.editorWordWrap); s.setValue("editor/tabSize", gUi.editorTabSize); s.setValue("editor/encoding", gUi.editorEncoding);
    s.setValue("editor/fontName", gUi.editorFontName); s.setValue("editor/fontSize", gUi.editorFontSize); s.setValue("editor/textColor", gUi.editorTextColor); s.setValue("editor/background", gUi.editorBackground);
    for (QWidget * w : QApplication::topLevelWidgets()) if (auto * e = dynamic_cast<EditorWindow *>(w)) e->applyOptions();
  };
  return p;
}

//--- Logging ---------------------------------------------------------------
void loadLogging(QSettings & s)
{
  engine::LogSettings l;
  l.enabled = s.value("logging/enabled", false).toBool();
  l.level = qBound(-1, s.value("logging/level", 0).toInt(), 2);
  l.file = s8(s.value("logging/file", u8(engine::defaultLogFile(false))).toString());
  l.append = s.value("logging/append", true).toBool();
  l.sensitive = s.value("logging/sensitive", false).toBool();
  l.maxSize = qMax(Q_INT64_C(0), s.value("logging/maxSize", 0).toLongLong());
  l.maxCount = qBound(0, s.value("logging/maxCount", 0).toInt(), 999);
  l.xml = s.value("logging/xml", false).toBool();
  l.xmlFile = s8(s.value("logging/xmlFile", u8(engine::defaultLogFile(true))).toString());
  gLogging = l;
}

void applyLogging()
{
  if (!engine::setLogging(gLogging)) QTimer::singleShot(200, QCoreApplication::instance(), [] { applyLogging(); });
}

PrefPage loggingPage(QDialog * dialog)
{
  auto * page = new QWidget; auto * lay = new QVBoxLayout(page);
  const engine::LogSettings & l = gLogging;
  const QString patterns = T("Patterns:\n!Y !M !D \xE2\x80\x94 year, month and day\n!T \xE2\x80\x94 time\n!P \xE2\x80\x94 process ID\n"
                           "!@ \xE2\x80\x94 host name\n!S \xE2\x80\x94 session name\n!! \xE2\x80\x94 an exclamation mark\n%NAME% \xE2\x80\x94 an environment variable");
  auto pathRow = [=](QLineEdit * edit, const QString & what) {
    auto * row = new QHBoxLayout; auto * browse = new QPushButton(T("B&rowse\xE2\x80\xA6")); browse->setAutoDefault(false);
    edit->setToolTip(patterns);
    row->addWidget(edit, 1); row->addWidget(browse);
    QObject::connect(browse, &QPushButton::clicked, dialog, [=] {
      const QString now = edit->text().contains('/') ? edit->text().section('/', 0, -2) : u8(engine::logDirectory());
      const QString f = QFileDialog::getSaveFileName(dialog, what, now, QString(), nullptr, QFileDialog::DontConfirmOverwrite);
      if (!f.isEmpty()) edit->setText(f);
    });
    QObject::connect(edit, &QLineEdit::textChanged, browse, [=] { browse->setEnabled(edit->isEnabled()); });
    return std::make_pair(row, browse);
  };
  auto hint = [=] { auto * h = new QLabel(T("Patterns such as !S (session), !Y !M !D (date) and !T (time) can be used.")); h->setToolTip(patterns); h->setWordWrap(true); h->setForegroundRole(QPalette::PlaceholderText); return h; };

  auto * box = new QGroupBox(T("Session log")); auto * g = new QGridLayout(box);
  auto * on = new QCheckBox(T("Enable &session logging on level:")); on->setObjectName("logEnabled"); on->setChecked(l.enabled);
  auto * level = new QComboBox; level->setObjectName("logLevel"); level->addItems({ T("Reduced"), T("Normal"), T("Debug 1"), T("Debug 2") }); level->setCurrentIndex(l.level + 1);
  auto * file = new QLineEdit(u8(l.file)); file->setObjectName("logFile");
  auto * fileLabel = new QLabel(T("&Log path:")); fileLabel->setBuddy(file);
  const auto fileRow = pathRow(file, T("Select file for session log."));
  auto * append = new QRadioButton(T("Appe&nd")); append->setObjectName("logAppend");
  auto * overwrite = new QRadioButton(T("&Overwrite")); overwrite->setObjectName("logOverwrite");
  auto * group = new QButtonGroup(box); group->addButton(append); group->addButton(overwrite);
  (l.append ? append : overwrite)->setChecked(true);
  auto * rotate = new QCheckBox(T("&Rotate log files after reaching")); rotate->setObjectName("logRotate"); rotate->setChecked(l.maxSize > 0);
  auto * size = new QComboBox; size->setObjectName("logMaxSize"); size->setEditable(true); size->addItems({ "1M", "10M", "100M", "1G" });
  size->setCurrentText(sizeText(l.maxSize > 0 ? l.maxSize : 1024 * 1024));
  auto * drop = new QCheckBox(T("&Delete old log files, keep")); drop->setObjectName("logDeleteOld"); drop->setChecked(l.maxCount > 0);
  auto * count = new QSpinBox; count->setObjectName("logMaxCount"); count->setRange(1, 999); count->setValue(l.maxCount > 0 ? l.maxCount : 5); count->setSuffix(" " + T("files"));
  auto * sensitive = new QCheckBox(T("Log pass&words and other sensitive information")); sensitive->setObjectName("logSensitive"); sensitive->setChecked(l.sensitive);
  auto * fileHint = hint();
  g->addWidget(on, 0, 0, 1, 2); g->addWidget(level, 0, 2);
  g->setColumnMinimumWidth(0, 16); g->setColumnStretch(1, 1);
  g->addWidget(fileLabel, 1, 1, 1, 2); g->addLayout(fileRow.first, 2, 1, 1, 2); g->addWidget(fileHint, 3, 1, 1, 2);
  auto * modes = new QHBoxLayout; modes->addWidget(append); modes->addWidget(overwrite); modes->addStretch(1); g->addLayout(modes, 4, 1, 1, 2);
  g->addWidget(rotate, 5, 1); g->addWidget(size, 5, 2);
  auto * dropRow = new QHBoxLayout; dropRow->addSpacing(16); dropRow->addWidget(drop); dropRow->addStretch(1); g->addLayout(dropRow, 6, 1); g->addWidget(count, 6, 2);
  g->addWidget(sensitive, 7, 1, 1, 2);

  auto * xmlBox = new QGroupBox(T("XML log")); auto * xg = new QGridLayout(xmlBox);
  auto * xml = new QCheckBox(T("Enable &XML logging to file:")); xml->setObjectName("logXml"); xml->setChecked(l.xml);
  auto * xmlFile = new QLineEdit(u8(l.xmlFile)); xmlFile->setObjectName("logXmlFile");
  const auto xmlRow = pathRow(xmlFile, T("Select file for XML log."));
  auto * xmlHint = new QLabel(T("What is changed on the servers: files deleted, renamed, directories created and so on. Transfers in the queue are not in it."));
  xmlHint->setWordWrap(true); xmlHint->setForegroundRole(QPalette::PlaceholderText);
  xg->setColumnMinimumWidth(0, 16); xg->setColumnStretch(1, 1);
  xg->addWidget(xml, 0, 0, 1, 2); xg->addLayout(xmlRow.first, 1, 1); xg->addWidget(xmlHint, 2, 1);

  auto * slow = new QLabel(T("The selected logging level severely degrades performance. Use it when troubleshooting only.")); slow->setWordWrap(true);
  lay->addWidget(box); lay->addWidget(xmlBox); lay->addWidget(slow); lay->addStretch(1);
  auto sync = [=] {
    const bool o = on->isChecked();
    for (QWidget * w : std::initializer_list<QWidget *>{ level, fileLabel, file, fileRow.second, fileHint, append, overwrite, rotate, sensitive }) w->setEnabled(o);
    size->setEnabled(o && rotate->isChecked()); drop->setEnabled(size->isEnabled()); count->setEnabled(drop->isEnabled() && drop->isChecked());
    for (QWidget * w : std::initializer_list<QWidget *>{ xmlFile, xmlRow.second }) w->setEnabled(xml->isChecked());
    slow->setVisible(o && level->currentIndex() >= 2);
  };
  sync();
  for (QCheckBox * c : { on, rotate, drop, xml }) QObject::connect(c, &QCheckBox::toggled, page, sync);
  QObject::connect(level, &QComboBox::currentIndexChanged, page, sync);

  PrefPage p; p.name = TN("Logging"); p.widget = page;
  p.check = [=] {
    if (on->isChecked() && rotate->isChecked() && parseSize(size->currentText()) < 0)
      return T("'%1' is not a valid size. Enter for example 500K, 10M or 1G.", size->currentText());
    return QString();
  };
  p.apply = [=](QSettings & s) {
    engine::LogSettings n;
    n.enabled = on->isChecked(); n.level = level->currentIndex() - 1; n.append = append->isChecked(); n.sensitive = sensitive->isChecked();
    n.file = file->text().trimmed().isEmpty() ? engine::defaultLogFile(false) : s8(file->text().trimmed());
    n.maxSize = rotate->isChecked() ? qMax(Q_INT64_C(0), parseSize(size->currentText())) : 0;
    n.maxCount = drop->isChecked() ? count->value() : 0;
    n.xml = xml->isChecked(); n.xmlFile = xmlFile->text().trimmed().isEmpty() ? engine::defaultLogFile(true) : s8(xmlFile->text().trimmed());
    s.setValue("logging/enabled", n.enabled); s.setValue("logging/level", n.level); s.setValue("logging/file", u8(n.file)); s.setValue("logging/append", n.append);
    s.setValue("logging/sensitive", n.sensitive); s.setValue("logging/maxSize", (qlonglong)n.maxSize); s.setValue("logging/maxCount", n.maxCount);
    s.setValue("logging/xml", n.xml); s.setValue("logging/xmlFile", u8(n.xmlFile));
    gLogging = n;
    applyLogging();
  };
  return p;
}

} // namespace preferences
