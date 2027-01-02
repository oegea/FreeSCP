//---------------------------------------------------------------------------
// filepanel.h — one file panel of the Commander, laid out like WinSCP's:
//
//   [ directory v ] [open] [filter] | [back] [forward] | [parent] [root] [home] [refresh] | [find] [tree]
//   [ Upload v ] [Edit] [X] [Properties] [New v] | [+] [-] [all]
//   /full/path/of/the/directory                      <- caption, highlighted in the active panel
//   Name | Size | Type | Changed                     (local)    Name | Size | Changed | Rights | Owner | Group   (remote)
//   ...
//   0 B of 12.3 KB in 0 of 7                                   3 hidden
//
// Local or remote, both through enginebridge. Header-only (no Q_OBJECT), included by main.cpp.
//---------------------------------------------------------------------------
#ifndef WINSCP_UIQT_FILEPANEL_H
#define WINSCP_UIQT_FILEPANEL_H

#include <QApplication>
#include <QScrollBar>
#include <QComboBox>
#include <QStylePainter>
#include <QDateTime>
#include <QDir>
#include <QDrag>
#include <QRubberBand>
#include <QTimer>
#include <QDragEnterEvent>
#include <QDropEvent>
#include <QFileIconProvider>
#include <QFileInfo>
#include <QHBoxLayout>
#include <QHash>
#include <QHeaderView>
#include <QKeyEvent>
#include <QLabel>
#include <QLineEdit>
#include <QLocale>
#include <QMenu>
#include <QMimeData>
#include <QMimeDatabase>
#include <QMouseEvent>
#include <QRegularExpression>
#include <QSettings>
#include <QSplitter>
#include <QSet>
#include <QStackedWidget>
#include <QStandardItemModel>
#include <QStyle>
#include <QTableView>
#include <QTimeZone>
#include <QToolButton>
#include <QTreeView>
#include <QUrl>
#include <QVBoxLayout>
#include <algorithm>
#include <atomic>
#include <functional>
#include <vector>

#include "enginebridge.h"
#include "uicommon.h"
#include "uioptions.h"
#include "icons.h"
#include "panellogic.h"
#include "nameorder.h"
#include "filelist.h"
#include "thumbnails.h"
#include "nameedit.h"
#include "localops.h"

// Flat toolbar buttons (WinSCP's toolbars are flat; the platform styles frame every button).
inline const char * const kFlatButtons =
  "QToolButton { border:1px solid transparent; border-radius:3px; padding:2px 3px; background:transparent; }"
  "QToolButton:hover { background:palette(midlight); border-color:palette(mid); }"
  "QToolButton:pressed, QToolButton:checked { background:palette(mid); border-color:palette(dark); }"
  "QToolButton::menu-indicator { image:none; width:0px; }";

// The window's toolbars, on macOS: a line between the buttons as in those of the panels (it draws dots, as high as the toolbar), and the arrows beside
// the buttons, not below them
#ifdef Q_OS_MACOS
inline const char * const kBarStyle = "QToolBar::separator { background:palette(mid); width:1px; margin:6px 3px; }"
  "QToolButton { border:1px solid transparent; border-radius:3px; padding:3px 4px; background:transparent; }"
  "QToolButton:hover { background:palette(midlight); border-color:palette(mid); }"
  "QToolButton:pressed, QToolButton:checked { background:palette(mid); border-color:palette(dark); }"
  "QToolButton[popupMode=\"1\"], QToolButton[popupMode=\"2\"] { padding-right:14px; } QToolButton::menu-button { border:none; width:12px; }"
  "QToolButton::menu-indicator { subcontrol-origin:padding; subcontrol-position:right center; right:3px; width:11px; }"
  // (Qt's own button at the end of a toolbar that is too narrow is 12 pixels wide: with the room for an arrow its icon got a size below 0, and AppKit ended the program)
  "QToolButton#qt_toolbar_ext_button { padding:0px; border:none; } QToolButton#qt_toolbar_ext_button::menu-indicator { image:none; width:0px; }";
#else
inline const char * const kBarStyle = "";
#endif

// The list of directories in a panel's toolbar. In a narrow window there is room for the icon or for the name: the name says more.
struct DirectoryList : QComboBox
{
  // (the entries are indented by their depth: not in the closed list)
  void initStyleOption(QStyleOptionComboBox * o) const override { QComboBox::initStyleOption(o); o->currentText = o->currentText.trimmed(); }
  void paintEvent(QPaintEvent * ev) override
  {
    if (isEditable() || width() >= 110) { QComboBox::paintEvent(ev); return; }
    QStylePainter p(this); QStyleOptionComboBox o; initStyleOption(&o);
    p.drawComplexControl(QStyle::CC_ComboBox, o);
    // (not the style's label: that of macOS leaves half of the little room empty)
    const QRect field = rect().adjusted(8, 0, -22, 0);
    p.drawItemText(field, Qt::AlignLeft | Qt::AlignVCenter, palette(), isEnabled(), fontMetrics().elidedText(o.currentText, Qt::ElideRight, field.width()), QPalette::ButtonText);
  }
};

// The font of the file lists and other dense views: a notch smaller than the platform's default on
// macOS (13 pt there; WinSCP's lists are compact).
// ... or the one chosen in Preferences > Panels.
inline QFont denseFont(const QFont & base)
{
  if (!gUi.panelFontName.isEmpty()) { QFont own(gUi.panelFontName); own.setPointSize(qBound(4, gUi.panelFontSize, 72)); return own; }
  QFont f = base;
#ifdef Q_OS_MACOS
  if (f.pointSizeF() > 12.0) f.setPointSizeF(12.0);
#endif
  return f;
}

inline bool gShowHidden = true;                         // WinSCP "Show hidden files" toggle (dotfiles)
inline std::atomic<bool> gTransferRunning{false};       // a background transfer batch is in flight

// A timestamp of a listing, the way WinSCP shows it: the system's short date (four-digit year) and
// time, the same in both panels. `engineSecs` = DirEntry::mtimeSecs; 0 = unknown -> empty.
inline QString formatPanelTime(std::int64_t engineSecs, bool hasSeconds)
{
  if (engineSecs <= 0) return QString();
  static const QString datePattern = u8(panellogic::fourDigitYear(s8(QLocale::system().dateFormat(QLocale::ShortFormat))));
  static const QString timeShort = QLocale::system().timeFormat(QLocale::ShortFormat);
  static const QString timeLong = u8(panellogic::withSeconds(s8(timeShort)));
  const QDateTime dt = QDateTime::fromSecsSinceEpoch(panellogic::wallSecondsSince1970(engineSecs), QTimeZone::utc());
  return QLocale::system().toString(dt.date(), datePattern) + " " + QLocale::system().toString(dt.time(), hasSeconds ? timeLong : timeShort);
}

// The width the Changed column needs to show a whole timestamp (with seconds) in the application's
// font and the system's date format: "10 Dec 2026 10:53:24" is wider than "10/12/2026 10:53:24".
inline int panelTimeWidth()
{
  const QString datePattern = u8(panellogic::fourDigitYear(s8(QLocale::system().dateFormat(QLocale::ShortFormat))));
  const QString timeLong = u8(panellogic::withSeconds(s8(QLocale::system().timeFormat(QLocale::ShortFormat))));
  const QDateTime dt(QDate(2028, 9, 28), QTime(20, 58, 58));
  const QString sample = QLocale::system().toString(dt.date(), datePattern) + " " + QLocale::system().toString(dt.time(), timeLong);
  return qMax(QFontMetrics(QApplication::font()).horizontalAdvance(sample), QFontMetrics(denseFont(QApplication::font())).horizontalAdvance(sample)) + 16;     // + the cell's margins
}

// The caption above the list: shows the path; a click turns it into an edit box.
class PathCaption : public QStackedWidget
{
public:
  std::function<void(const QString &)> onNavigate;
  std::function<void()> onClicked;

  explicit PathCaption(QWidget * parent = nullptr) : QStackedWidget(parent)
  {
    FLabel = new QLabel; FLabel->setTextFormat(Qt::PlainText);
    FHint = T("Click to type a path (Ctrl+O opens the Open Directory dialog)");
    FLabel->setCursor(Qt::IBeamCursor);
    FLabel->installEventFilter(this);
    FEdit = new QLineEdit; FEdit->setFrame(false);
    FEdit->installEventFilter(this);
    addWidget(FLabel); addWidget(FEdit);
    setSizePolicy(QSizePolicy::Ignored, QSizePolicy::Fixed);
    QObject::connect(FEdit, &QLineEdit::returnPressed, [this] {
      const QString p = FEdit->text().trimmed();
      setCurrentWidget(FLabel);
      if (!p.isEmpty() && onNavigate) onNavigate(p);
    });
    setActive(false);
  }
  void setPath(const QString & path) { FPath = path; elide(); if (currentWidget() == FLabel) FEdit->setText(path); }
  // The end of a long path is what tells directories apart (WinSCP)
  void elide()
  {
    const QString shown = FLabel->fontMetrics().elidedText(FPath, Qt::ElideLeft, qMax(40, width() - 12));
    FLabel->setText(shown); FLabel->setToolTip(shown == FPath ? FHint : plainTip(FPath + "\n\n" + FHint));
  }
  void setActive(bool a)
  {
    FLabel->setStyleSheet(QString("QLabel { padding:2px 5px; color:%1; background:%2; }")
                            .arg(a ? "palette(highlighted-text)" : "palette(window-text)", a ? "palette(highlight)" : "palette(mid)"));
  }
  void startEdit() { FEdit->setText(FPath); setCurrentWidget(FEdit); FEdit->setFocus(); FEdit->selectAll(); }
  bool editing() const { return currentWidget() == FEdit; }
  QSize sizeHint() const override { return QSize(100, FLabel->sizeHint().height()); }
  QSize minimumSizeHint() const override { return QSize(20, FLabel->sizeHint().height()); }

protected:
  void resizeEvent(QResizeEvent * ev) override { QStackedWidget::resizeEvent(ev); elide(); }
  bool eventFilter(QObject * obj, QEvent * ev) override
  {
    if (obj == FLabel && ev->type() == QEvent::MouseButtonRelease) { if (onClicked) onClicked(); startEdit(); return true; }
    if (obj == FEdit && ev->type() == QEvent::KeyPress && static_cast<QKeyEvent *>(ev)->key() == Qt::Key_Escape)
    { setCurrentWidget(FLabel); return true; }
    if (obj == FEdit && ev->type() == QEvent::FocusOut) setCurrentWidget(FLabel);
    return false;
  }

private:
  QLabel * FLabel; QLineEdit * FEdit; QString FPath, FHint;
};

class FilePanel : public QWidget
{
public:
  enum Column { ColName, ColSize, ColType, ColChanged, ColRights, ColOwner, ColGroup, ColExt, ColLinkTarget };   // (the numbers are in the settings)

  std::function<void()> onActivated;
  std::function<void()> onStatusChanged;
  std::function<void(int)> onUndecryptable;   // so many names in it could not be decrypted (file encryption)
  std::function<void()> onDirectoryLoaded;    // navigate() has shown a directory
  std::function<void()> onHome;
  std::function<void()> onFileOpen;   // file (not dir) activated
  std::function<void(const QString &)> onEnterDir;  // user entered a subdir (for sync browsing)
  std::function<void()> onLeaveDir;                 // user went up (for sync browsing)
  std::function<void()> onSwitchPanel;              // Tab pressed -> focus the other panel
  // Files dropped from a panel (this one: only on a folder of it), or local files dropped from Finder. `folder`:
  // the directory of this panel's listing they were dropped on (".." = the parent), empty = beside them.
  std::function<void(FilePanel *, const QStringList &, const QString & folder)> onDropFiles, onDropExternal;
  // Remote files are dragged. onDragRemote: true = the drag has been started, nothing left to do. Else onDragUrls gives
  // local copies of them, if there are any, and onDragUrlsEnd tells whether they were let go outside of the window.
  std::function<bool(const QStringList &)> onDragRemote;
  std::function<QList<QUrl>(const QStringList &)> onDragUrls;
  std::function<void(bool outside, bool taken)> onDragUrlsEnd;
  std::function<void(const QString &)> onListError;   // a remote directory could not be opened/read
  // A panel toolbar button: "transfer", "edit", "delete", "props", "newfile", "newdir", "newlink",
  // "selectmask", "unselectmask", "find", "filter", "opendir". The panel is active when it fires.
  std::function<void(const QString &)> onCommand;
  // The header or the empty part of the list was right-clicked: main.cpp shows WinSCP's menus.
  std::function<void(int column, const QPoint & global)> onHeaderMenu;
  std::function<void(bool)> onTreeVisible;
  std::function<void()> onStatusLine;         // the status line has changed (for who shows it elsewhere)
  std::function<void(const QPoint & global)> onToolbarMenu;      // one of the panel's toolbars was right-clicked
  static inline FilePanel * s_dragSource = nullptr;  // panel a drag originated from

  // Mirror operations (used by synchronized browsing; navigate directly, no callbacks -> no loop).
  void enterSubdir(const QString & name)
  {
    for (const auto & e : FEntries)
      if ((e.isDir || (FRemote && e.isLink && !engine::remoteResolvesLinks())) && !e.isParent && u8(e.name) == name) { navigate(u8(engine::joinPath(s8(FPath), e.name))); return; }
  }
  void upOne() { navigate(u8(engine::parentDir(s8(FPath)))); }

  //--- directory tree (lazy, click-to-navigate) ---
  // Test hook: a double click on that entry.
  void testActivate(const QString & name) { for (int i = 0; i < (int)FEntries.size(); ++i) if (u8(FEntries[i].name) == name) { activate(i); return; } }
  // Test hook: what dropping these files on `folder` does.
  void testMark(const QString & folder) { markDropFolder(folder); }
  void testDrop(FilePanel * src, const QString & folder) { if (onDropFiles) onDropFiles(src, src->selectedItems(), folder); }
  // Shown: it follows the directory of the panel (WinSCP). Only what is opened in it is read, and the directory shown needs no reading.
  void setTreeVisible(bool v) { FTree->setVisible(v); FTreeBtn->setChecked(v); if (v) syncTree(); if (onTreeVisible) onTreeVisible(v); }
  bool treeVisible() const { return !FTree->isHidden(); }
  void resetTree() { FTreePopulating = true; FTreeModel->clear(); FTreePopulating = false; }      // another server
  void syncTree()
  {
    if (FTree->isHidden() || FStandIn) return;
    if (FPath.isEmpty() || !FListed) { resetTree(); return; }
    FTreePopulating = true;
    if (FTreeModel->rowCount() == 0) FTreeModel->appendRow(makeTreeNode(FExplorer ? "/ <root>" : "/", "/"));
    QStandardItem * node = FTreeModel->item(0);
    QString at = "/";
    for (const QString & name : FPath.split('/', Qt::SkipEmptyParts))
    {
      at = u8(engine::joinPath(s8(at), s8(name)));
      QStandardItem * child = nullptr;
      for (int i = 0; i < node->rowCount() && child == nullptr; ++i) if (node->child(i)->data(TreePath).toString() == at) child = node->child(i);
      if (child == nullptr)
      {
        if (!node->data(TreeRead).toBool()) dropPlaceholder(node);
        child = makeTreeNode(name, at);
        int row = 0; while (row < node->rowCount() && nameorder::compare(node->child(row)->text(), name, gUi.naturalOrder) < 0) ++row;
        node->insertRow(row, child);
      }
      FTree->expand(node->index());
      node = child;
    }
    fillTreeNode(node, directoriesOf(FAll));
    FTree->setCurrentIndex(node->index()); FTree->scrollTo(node->index());
    FTreePopulating = false;
  }
  QStringList dumpTree() const        // "/ <root>+", " config-", ... : + open, - closed with more in it, * the current one
  {
    QStringList out;
    std::function<void(QStandardItem *, int)> walk = [&](QStandardItem * it, int depth) {
      const bool open = FTree->isExpanded(it->index());
      out << QString(depth, ' ') + it->text() + (open ? "+" : it->rowCount() > 0 ? "-" : "") + (FTree->currentIndex() == it->index() ? "*" : "");
      if (open) for (int i = 0; i < it->rowCount(); ++i) walk(it->child(i), depth + 1);
    };
    if (FTreeModel->rowCount() > 0) walk(FTreeModel->item(0), 0);
    return out;
  }
  // Test hooks: a click on that directory, its arrow, files dropped on it
  bool testTree(const QString & what, const QString & path)
  {
    if (what == "type" || what == "escape")                 // into the field of a name
    {
      if (FTreeEdit == nullptr) return false;
      FTreeEdit->setText(path); QKeyEvent k(QEvent::KeyPress, what == "type" ? Qt::Key_Return : Qt::Key_Escape, Qt::NoModifier); QApplication::sendEvent(FTreeEdit, &k);
      for (int i = 0; i < 5; ++i) QApplication::processEvents();
      return true;
    }
    QStandardItem * it = treeNode(path);
    if (it == nullptr) return false;
    if (what == "click") { FTree->setFocus(); FTree->setCurrentIndex(it->index()); emit FTree->clicked(it->index()); }
    else if (what == "open") { FTree->collapse(it->index()); FTree->expand(it->index()); }
    else if (what == "close") FTree->collapse(it->index());
    else if (what == "slowclick" || what == "doubleclick")        // on the name, long after the tree got the keyboard
    {
      FTree->setFocus(); QElapsedTimer t; t.start(); while (FTreeFocusedFor.elapsed() <= 750 && t.elapsed() < 2000) QApplication::processEvents(QEventLoop::AllEvents, 50);
      const QPointF at(treeNameLeft(it->index()) + 4, FTree->visualRect(it->index()).center().y());
      const QPointF global(FTree->viewport()->mapToGlobal(at.toPoint()));
      auto mouse = [&](QEvent::Type type, Qt::MouseButtons down) { QMouseEvent e(type, at, global, Qt::LeftButton, down, Qt::NoModifier); QApplication::sendEvent(FTree->viewport(), &e); };
      mouse(QEvent::MouseButtonPress, Qt::LeftButton); mouse(QEvent::MouseButtonRelease, Qt::NoButton);
      if (what == "doubleclick") { mouse(QEvent::MouseButtonDblClick, Qt::LeftButton); mouse(QEvent::MouseButtonRelease, Qt::NoButton); }
      const int wait = QGuiApplication::styleHints()->mouseDoubleClickInterval() + 200;
      for (t.restart(); t.elapsed() < wait && FTreeEdit == nullptr; ) QApplication::processEvents(QEventLoop::AllEvents, 50);
      return FTreeEdit != nullptr;
    }
    else if (what == "drop") { s_dragSource = this; const QString to = treeDropTarget(it->index()); s_dragSource = nullptr; if (to.isEmpty()) return false; if (onDropFiles) onDropFiles(this, selectedItems(), to); }
    return true;
  }
  QTreeView * tree() const { return FTree; }

  //--- renaming in the tree ---
  // As in WinSCP, that of local directories: a second click on the name (its remote tree is read-only). Or F2.
  std::function<void(const QString & path, const QString & newName)> onTreeRename;
  bool canRenameInTree() const { return !FRemote && !FStandIn && !FOff && FTree->isVisible() && FTree->currentIndex().parent().isValid(); }
  bool treeHasKeyboard() const { return window()->focusWidget() == FTree; }
  // `text`: what is in the field, if not the name.
  bool startTreeRename(const QString & path, const QString & text = QString())
  {
    QStandardItem * node = treeNode(path);
    if (node == nullptr || node->parent() == nullptr || FRemote || !FTree->isVisible()) return false;
    if (FTreeEdit != nullptr) FTreeEdit->end(false, false);
    FTreeEditing = node->index(); FTreeEditPath = path;
    FTree->scrollTo(FTreeEditing);
    auto * edit = FTreeEdit = new NameEdit(FTree->viewport());
    edit->setObjectName("treerename"); edit->setFont(FTree->font()); edit->setFrame(false); edit->setPalette(FTree->palette());
    edit->setStyleSheet("QLineEdit { border: 1px solid palette(highlight); padding: 0px; }");
    edit->setText(text.isEmpty() ? node->text() : text);
    QObject::connect(edit, &QLineEdit::textChanged, this, [this] { placeTreeRename(); });
    edit->onEnd = [this, edit, path, name = node->text()](bool take, bool) {
      const QString typed = edit->text();
      if (FTreeEdit == edit) FTreeEdit = nullptr;
      const bool had = edit->hasFocus();
      edit->hide(); edit->deleteLater();
      if (had) FTree->setFocus();
      if (take && !typed.isEmpty() && typed != name) QTimer::singleShot(0, this, [this, path, typed] { if (onTreeRename && !FRemote) onTreeRename(path, typed); });
    };
    placeTreeRename();
    if (FTreeEdit == nullptr) return true;
    edit->show(); edit->setFocus(); edit->selectAll();
    QTimer::singleShot(0, edit, [edit] { if (!edit->hasFocus()) edit->setFocus(); });
    return true;
  }
  // That local directory has another name now: whatever of it, or in it, this panel shows or remembers.
  void directoryRenamed(const QString & from, const QString & to)
  {
    if (FRemote || FStandIn) return;
    auto now = [&](const QString & p) { return p == from || p.startsWith(from + "/") ? to + p.mid(from.size()) : p; };
    for (QString & h : FHistory) h = now(h);
    if (QStandardItem * node = treeNode(from); node != nullptr && node->parent() != nullptr)
    {
      FTreePopulating = true;
      QStringList open;
      std::function<void(QStandardItem *)> walk = [&](QStandardItem * it) {
        if (FTree->isExpanded(it->index())) open << now(it->data(TreePath).toString());
        if (const QString p = it->data(TreePath).toString(); !p.isEmpty()) it->setData(now(p), TreePath);
        for (int i = 0; i < it->rowCount(); ++i) walk(it->child(i));
      };
      walk(node);
      QStandardItem * parent = node->parent();
      const QList<QStandardItem *> taken = parent->takeRow(node->row());
      node->setText(to.section('/', -1));
      int row = 0; while (row < parent->rowCount() && nameorder::compare(parent->child(row)->text(), node->text(), gUi.naturalOrder) < 0) ++row;
      parent->insertRow(row, taken);
      for (const QString & p : open) if (QStandardItem * it = treeNode(p)) FTree->expand(it->index());
      FTreePopulating = false;
    }
    if (const QString p = now(FPath); p != FPath) { FNav = true; navigate(p); FNav = false; }
    else if (FPath == u8(engine::parentDir(s8(from)))) refresh();
  }
  QStandardItem * treeNode(const QString & path) const
  {
    QStandardItem * node = FTreeModel->rowCount() > 0 ? FTreeModel->item(0) : nullptr;
    while (node != nullptr && node->data(TreePath).toString() != path)
    {
      QStandardItem * next = nullptr;
      for (int i = 0; i < node->rowCount() && next == nullptr; ++i)
        if (const QString p = node->child(i)->data(TreePath).toString(); !p.isEmpty() && (path == p || path.startsWith(p + "/"))) next = node->child(i);
      node = next;
    }
    return node;
  }
  enum { TreePath = Qt::UserRole + 1, TreeRead };          // the full path; have its subdirectories been read?
  QStandardItem * makeTreeNode(const QString & label, const QString & path) {
    auto * it = new QStandardItem(folderIcon(), label);
    it->setData(path, TreePath);
    it->setData(false, TreeRead);
    it->appendRow(new QStandardItem());      // placeholder -> shows the expand arrow
    return it;
  }
  static void dropPlaceholder(QStandardItem * node) { for (int i = node->rowCount() - 1; i >= 0; --i) if (node->child(i)->data(TreePath).toString().isEmpty()) node->removeRow(i); }
  // These are its subdirectories: those known already stay as they are, with what is open in them.
  void fillTreeNode(QStandardItem * node, QStringList names)
  {
    dropPlaceholder(node);
    nameorder::sort(names, gUi.naturalOrder);
    const QString path = node->data(TreePath).toString();
    const QSet<QString> wanted(names.begin(), names.end());
    QSet<QString> there;
    for (int i = node->rowCount() - 1; i >= 0; --i) if (wanted.contains(node->child(i)->text())) there.insert(node->child(i)->text()); else node->removeRow(i);
    for (int i = 0; i < names.size(); ++i)
      if (!there.contains(names[i])) node->insertRow(qMin(i, node->rowCount()), makeTreeNode(names[i], u8(engine::joinPath(s8(path), s8(names[i])))));
    node->setData(true, TreeRead);
  }
  void treeExpand(const QModelIndex & ix)
  {
    QStandardItem * node = FTreeModel->itemFromIndex(ix);
    if (FTreePopulating || node == nullptr || node->data(TreeRead).toBool()) return;
    if (FRemote && (gTransferRunning.load() || !engine::engineFree())) { FTree->collapse(ix); return; }     // not now; the next click asks again
    std::string error;
    const QStringList dirs = subdirsOf(node->data(TreePath).toString(), &error);
    // (not as if there were nothing in it)
    if (!error.empty()) { FTree->collapse(ix); if (onListError) onListError(u8(error)); return; }
    fillTreeNode(node, dirs);
  }
  static QStringList directoriesOf(const std::vector<engine::DirEntry> & entries)
  {
    QStringList dirs;
    for (const auto & e : entries) if (e.isDir && !e.isParent && (gShowHidden || e.name.empty() || e.name[0] != '.')) dirs << u8(e.name);
    return dirs;
  }
  QStringList subdirsOf(const QString & path, std::string * error) {
    const QStringList dirs = directoriesOf(FRemote ? engine::listRemoteDir(s8(path), error, true) : engine::listLocalDir(s8(path)));
    if (FRemote && path != FPath) engine::listRemoteDir(s8(FPath));  // restore session CWD + the panel's listing
    return dirs;
  }

  explicit FilePanel(QWidget * parent = nullptr) : QWidget(parent)
  {
    auto * layout = new QVBoxLayout(this);
    layout->setContentsMargins(0, 0, 0, 0);
    layout->setSpacing(0);

    auto toolBtn = [this](const QString & icon, const QString & tip, const QString & text = QString()) {
      auto * b = new QToolButton;
      b->setIcon(appIcon(icon)); b->setToolTip(tip); b->setAutoRaise(true); b->setFocusPolicy(Qt::NoFocus);
      b->setIconSize(QSize(16, 16));
      if (!text.isEmpty()) { b->setText(text); b->setToolButtonStyle(Qt::ToolButtonTextBesideIcon); }
      return b;
    };
    auto sep = [this] { auto * f = new QFrame; f->setFrameShape(QFrame::VLine); f->setFrameShadow(QFrame::Sunken); f->setFixedHeight(18); FSeparators << f; return f; };
    auto command = [this](QToolButton * b, const QString & cmd) {
      QObject::connect(b, &QToolButton::clicked, [this, cmd] { activateSelf(); if (onCommand) onCommand(cmd); });
    };

    // --- navigation bar: directory drop-down + the navigation buttons ---
    auto * nav = FNav1 = new QWidget;
    auto * navLay = new QHBoxLayout(nav);
    navLay->setContentsMargins(2, 2, 2, 1); navLay->setSpacing(1);
    nav->setStyleSheet(kFlatButtons);
    FDirCombo = new DirectoryList;
    FDirCombo->setFocusPolicy(Qt::NoFocus);
    FDirCombo->setSizeAdjustPolicy(QComboBox::AdjustToMinimumContentsLengthWithIcon);
    FDirCombo->setMinimumContentsLength(14);
    FDirCombo->setProperty("mayBeCut", true);        // (a directory can have any length; the whole path is above the list)
    FDirCombo->setMinimumWidth(60); FDirCombo->setMaximumWidth(230);
    FDirCombo->setToolTip(T("Current directory: its parent directories and the directories visited recently"));
    auto * openBtn = toolBtn("opendir", T("Open directory / bookmark (Ctrl+O)"));
    FFilterBtn = toolBtn("filter", T("Filter: show only the files matching a mask (Ctrl+Alt+F)")); FFilterBtn->setCheckable(true);
    FBackBtn = toolBtn("back", T("Back (Alt+Left)"));
    FFwdBtn = toolBtn("forward", T("Forward (Alt+Right)"));
    auto * upBtn = toolBtn("parent", T("Parent directory (Backspace)"));
    auto * rootBtn = toolBtn("root", T("Root directory (Ctrl+\\)"));
    auto * homeBtn = toolBtn("home", T("Home directory"));
    auto * rfBtn = toolBtn("refresh", T("Refresh (Ctrl+R)"));
    FFindBtn = toolBtn("find", T("Find files (Alt+F7)"), T("Find Files"));
    FTreeBtn = toolBtn("tree", T("Directory tree")); FTreeBtn->setCheckable(true);
    navLay->addWidget(FDirCombo, 1); navLay->addWidget(openBtn); navLay->addWidget(FFilterBtn); navLay->addWidget(sep());
    navLay->addWidget(FBackBtn); navLay->addWidget(FFwdBtn); navLay->addWidget(sep());
    navLay->addWidget(upBtn); navLay->addWidget(rootBtn); navLay->addWidget(homeBtn); navLay->addWidget(rfBtn); navLay->addWidget(sep());
    navLay->addWidget(FFindBtn); navLay->addWidget(FTreeBtn); navLay->addStretch(1);

    // --- operations bar ---
    auto * ops = FNav2 = new QWidget;
    auto * opsLay = new QHBoxLayout(ops);
    opsLay->setContentsMargins(2, 0, 2, 2); opsLay->setSpacing(1);
    ops->setStyleSheet(kFlatButtons);
    FTransferBtn = toolBtn("upload", T("Copy the selected files to the other panel (F5)"), T("Upload"));
    auto * editBtn = toolBtn("edit", T("Edit the selected file (F4)"), T("Edit"));
    auto * delBtn = toolBtn("delete", T("Delete the selected files (F8)"));
    auto * renBtn = toolBtn("rename", T("Rename the selected file (F2)"));
    auto * propsBtn = toolBtn("properties", T("Properties of the selected files (F9)"), T("Properties"));
    auto * newBtn = toolBtn("newfile", T("Create a file, a directory or a link"), T("New \xE2\x96\xBE"));
    newBtn->setPopupMode(QToolButton::InstantPopup);
    auto * newMenu = new QMenu(newBtn);
    newMenu->addAction(appIcon("newfile"), T("File\xE2\x80\xA6\tShift+F4"), [this] { activateSelf(); if (onCommand) onCommand("newfile"); });
    newMenu->addAction(appIcon("newdir"), T("Directory\xE2\x80\xA6\tF7"), [this] { activateSelf(); if (onCommand) onCommand("newdir"); });
    FNewLinkAct = newMenu->addAction(appIcon("link"), T("Link\xE2\x80\xA6\tCtrl+Alt+F6"), [this] { activateSelf(); if (onCommand) onCommand("newlink"); });
    newBtn->setMenu(newMenu);
    auto * selBtn = toolBtn("select", T("Select files by mask (Ctrl++)"));
    auto * unselBtn = toolBtn("unselect", T("Unselect files by mask (Ctrl+-)"));
    auto * allBtn = toolBtn("selectall", T("Select all (Ctrl+A)"));
    opsLay->addWidget(FTransferBtn); opsLay->addWidget(editBtn); opsLay->addWidget(delBtn); opsLay->addWidget(renBtn); opsLay->addWidget(propsBtn);
    command(renBtn, "rename");
    opsLay->addWidget(newBtn); opsLay->addWidget(sep());
    opsLay->addWidget(selBtn); opsLay->addWidget(unselBtn); opsLay->addWidget(allBtn); opsLay->addStretch(1);
    FTools = { { "path", "OpenDirectory", T("Open Directory/Bookmark"), openBtn }, { "path", "Filter", T("Filter"), FFilterBtn }, { "", "", "", FSeparators[0] },
               { "history", "Back", T("Back"), FBackBtn }, { "history", "Forward", T("Forward"), FFwdBtn }, { "", "", "", FSeparators[1] },
               { "navigation", "ParentDirectory", T("Parent Directory"), upBtn }, { "navigation", "RootDirectory", T("Root Directory"), rootBtn }, { "navigation", "HomeDirectory", T("Home Directory"), homeBtn }, { "navigation", "Refresh", T("Refresh"), rfBtn },
               { "", "", "", FSeparators[2] }, { "navigation", "FindFiles", T("Find Files"), FFindBtn }, { "navigation", "Tree", T("Tree"), FTreeBtn } };
    FFileTools = { { "file", "Transfer", "", FTransferBtn }, { "file", "Edit", T("Edit"), editBtn }, { "file", "Delete", T("Delete"), delBtn }, { "file", "Rename", T("Rename"), renBtn }, { "file", "Properties", T("Properties"), propsBtn }, { "file", "New", T("New"), newBtn },
                   { "", "", "", FSeparators[3] }, { "selection", "Select", T("Select Files"), selBtn }, { "selection", "Unselect", T("Unselect Files"), unselBtn }, { "selection", "SelectAll", T("Select All"), allBtn } };
    for (QWidget * w : { nav, ops })
    {
      w->setContextMenuPolicy(Qt::CustomContextMenu);
      QObject::connect(w, &QWidget::customContextMenuRequested, [this, w](const QPoint & at) { activateSelf(); if (onToolbarMenu) onToolbarMenu(w->mapToGlobal(at)); });
    }

    // --- path caption ---
    FCaption = new PathCaption;
    FCaption->onNavigate = [this](const QString & p) { navigate(p); FView->setFocus(); };
    FCaption->onClicked = [this] { activateSelf(); };

    FView = new FileList;
    FModel = new QStandardItemModel(this);
    FView->setModel(FModel);
    FView->setEditTriggers(QAbstractItemView::NoEditTriggers);
    FView->setSortingEnabled(false);
    FView->setShowGrid(false);
    FView->setWordWrap(false);
    FView->setAlternatingRowColors(false);
    FView->setFrameShape(QFrame::NoFrame);
    FView->setHorizontalScrollMode(QAbstractItemView::ScrollPerPixel);
    FView->verticalHeader()->setVisible(false);
    FView->verticalHeader()->setMinimumSectionSize(1);
    FView->setIconSize(QSize(16, 16));
    FView->installEventFilter(this);
    FView->viewport()->installEventFilter(this);     // drag start + drop target
    FView->viewport()->setAcceptDrops(true);

    // --- status line: "0 B of 12.3 KB in 0 of 7" on the left, hidden/filtered counts on the right ---
    auto * status = FStatusRow = new QWidget;
    auto * stLay = new QHBoxLayout(status);
    stLay->setContentsMargins(6, 2, 6, 2); stLay->setSpacing(10);
    FStatus = new QLabel; FStatusRight = new QLabel;
    FStatus->setSizePolicy(QSizePolicy::Ignored, QSizePolicy::Preferred);
    stLay->addWidget(FStatus, 1); stLay->addWidget(FStatusRight);
    status->setStyleSheet("QWidget { border-top:1px solid palette(mid); } QLabel { border:none; }");

    // Optional directory tree (WinSCP-style), hidden by default; lazy-loaded, click navigates.
    FTree = new QTreeView; FTreeModel = new QStandardItemModel(this);
    FTree->setModel(FTreeModel); FTree->setHeaderHidden(true); FTree->setEditTriggers(QAbstractItemView::NoEditTriggers);
    FTree->setFrameShape(QFrame::NoFrame);
    FTree->hide();
    FTree->installEventFilter(this); FTree->viewport()->installEventFilter(this); FTree->viewport()->setAcceptDrops(true);
    QObject::connect(FTree, &QTreeView::expanded, this, [this](const QModelIndex & ix){ treeExpand(ix); });
    QObject::connect(FTree, &QTreeView::clicked, this, [this](const QModelIndex & ix){
      if (FTreePopulating) return;
      QString p = ix.data(TreePath).toString();
      activateSelf();
      if (!p.isEmpty() && p != FPath) { navigate(p); if (FPath != p) syncTree(); }
    });
    FTreeNameTimer.setSingleShot(true);
    QObject::connect(&FTreeNameTimer, &QTimer::timeout, this, [this] {
      if (FTree->hasFocus() && canRenameInTree() && FTree->currentIndex() == FTreePressed && FTreePressed.data(TreePath).toString() == FPath) startTreeRename(FPath); });
    for (QScrollBar * b : { FTree->verticalScrollBar(), FTree->horizontalScrollBar() }) QObject::connect(b, &QScrollBar::valueChanged, this, [this] { placeTreeRename(); });
    // (the tree has changed under the field: once it is as it will be)
    for (auto signal : { &QTreeView::expanded, &QTreeView::collapsed }) QObject::connect(FTree, signal, this, [this] { QTimer::singleShot(0, this, [this] { placeTreeRename(); }); });
    QObject::connect(FTreeModel, &QAbstractItemModel::rowsInserted, this, [this] { if (FTreeEdit != nullptr) QTimer::singleShot(0, this, [this] { placeTreeRename(); }); });
    QObject::connect(FTreeModel, &QAbstractItemModel::rowsRemoved, this, [this] { if (FTreeEdit != nullptr) QTimer::singleShot(0, this, [this] { placeTreeRename(); }); });
    QObject::connect(FTreeModel, &QAbstractItemModel::modelReset, this, [this] { if (FTreeEdit != nullptr) QTimer::singleShot(0, this, [this] { placeTreeRename(); }); });
    auto * split = FSplit = new QSplitter(Qt::Horizontal);
    split->addWidget(FTree); split->addWidget(FView);
    split->setStretchFactor(0, 0); split->setStretchFactor(1, 1);
    split->setSizes({ 200, 600 });

    layout->addWidget(nav);
    layout->addWidget(ops);
    layout->addWidget(FCaption);
    layout->addWidget(split, 1);
    layout->addWidget(status);

    QObject::connect(FView, &QTableView::doubleClicked,
                     [this](const QModelIndex & ix) { activate(ix.row()); });
    QObject::connect(upBtn, &QToolButton::clicked, [this] { activateSelf(); goUp(); });
    QObject::connect(rootBtn, &QToolButton::clicked, [this] { activateSelf(); navigate("/"); });
    QObject::connect(rfBtn, &QToolButton::clicked, [this] { activateSelf(); refresh(); });
    QObject::connect(FBackBtn, &QToolButton::clicked, [this] { activateSelf(); goBack(); });
    QObject::connect(FFwdBtn, &QToolButton::clicked, [this] { activateSelf(); goForward(); });
    QObject::connect(homeBtn, &QToolButton::clicked, [this] { activateSelf(); if (onHome) onHome(); });
    QObject::connect(FTreeBtn, &QToolButton::clicked, [this](bool on) { activateSelf(); setTreeVisible(on); });
    QObject::connect(allBtn, &QToolButton::clicked, [this] { activateSelf(); selectAll(); });
    // the filter button: asks for a mask; a click while a filter is on clears it
    QObject::connect(FFilterBtn, &QToolButton::clicked, [this] {
      activateSelf();
      FFilterBtn->setChecked(!FFilter.isEmpty());
      if (!FFilter.isEmpty()) setFilter(QString());
      else if (onCommand) onCommand("filter");
    });
    command(openBtn, "opendir"); command(FFindBtn, "find");
    command(FTransferBtn, "transfer"); command(editBtn, "edit"); command(delBtn, "delete"); command(propsBtn, "props");
    command(selBtn, "selectmask"); command(unselBtn, "unselectmask");
    QObject::connect(FDirCombo, QOverload<int>::of(&QComboBox::activated), [this](int i) {
      const QString p = FDirCombo->itemData(i).toString();
      activateSelf();
      if (!p.isEmpty() && p != FPath) navigate(p); else fillDirCombo();
    });
    FView->onMarks = [this] { updateStatus(); if (onStatusChanged) onStatusChanged(); };
    FView->onName = [this](const QPoint & at) {
      const QModelIndex ix = FView->indexAt(at); const int column = columnIndex(ColName);
      if (!ix.isValid() || column < 0 || ix.column() != column) return false;
      const QRect name = FView->nameRect(ix);
      return name.contains(at) && (FView->nameBelow() || at.x() <= name.left() + FView->fontMetrics().horizontalAdvance(ix.data().toString()) + 4); };
    FView->onNameClicked = [this](int) { if (onRenameWanted) onRenameWanted(); };
    for (QScrollBar * b : { FView->verticalScrollBar(), FView->horizontalScrollBar() }) QObject::connect(b, &QScrollBar::valueChanged, this, [this] { placeRename(); });
    QObject::connect(FView->horizontalHeader(), &QHeaderView::geometriesChanged, this, [this] { placeRename(); });
    QObject::connect(FView->horizontalHeader(), &QHeaderView::sectionResized, this, [this] { placeRename(); });
    // (what a command works on without marks is the focused file)
    QObject::connect(FView->selectionModel(), &QItemSelectionModel::currentChanged, [this] { if (FSearchMoves == 0) endSearch(); if (onStatusChanged && FView->markedCount() == 0) onStatusChanged(); });

    auto * hh = FView->horizontalHeader();
    hh->setSectionsClickable(true);
    hh->setSectionsMovable(true);                    // WinSCP: columns are dragged to another place
    hh->setStretchLastSection(true);                 // last column fills leftover space
    hh->setHighlightSections(false);
    hh->setDefaultAlignment(Qt::AlignLeft | Qt::AlignVCenter);   // WinSCP: plain, left-aligned captions
    hh->setMinimumSectionSize(30);
    applyOptions();
    QObject::connect(hh, &QHeaderView::sectionClicked, [this](int col) { sortByColumn(col); });
    QObject::connect(hh, &QHeaderView::sectionResized, [this](int col, int, int w) {
      if (FConfiguring || col < 0 || col >= (int)FColumns.size() || FView->horizontalHeader()->visualIndex(col) == (int)FColumns.size() - 1) return;
      QSettings().setValue(widthKey(FColumns[col]), w);
    });
    QObject::connect(hh, &QHeaderView::sectionMoved, [this](int, int, int) { if (!FConfiguring) storeColumns(); });
    hh->setContextMenuPolicy(Qt::CustomContextMenu);
    QObject::connect(hh, &QWidget::customContextMenuRequested, [this, hh](const QPoint & at) {
      activateSelf();
      if (onHeaderMenu) onHeaderMenu(hh->logicalIndexAt(at), hh->mapToGlobal(at)); });
    FRemote = true;      // force the first configuration
    setLocal();
    updateNavButtons();
  }

  // Font and the format of the sizes (Preferences > Panels); the listing is drawn again as it is.
  void applyOptions()
  {
    const QFont f = denseFont(QApplication::font("QTableView"));
    FView->setFont(f); FTree->setFont(f);
    FView->setExplorerStyle(FExplorer || gUi.explorerSelection);
    FView->verticalHeader()->setDefaultSectionSize(qMax(18, QFontMetrics(f).height() + 4));   // compact rows, like WinSCP
    auto * hh = FView->horizontalHeader();
    QFont h = denseFont(QApplication::font("QHeaderView")); h.setBold(false); hh->setFont(h);
    hh->setFixedHeight(qMax(20, QFontMetrics(h).height() + 6));
    // a size in bytes is longer
    for (int i = 0; i < (int)FColumns.size(); ++i)
      if (const int w = defaultWidth(FColumns[i]); (FColumns[i] == ColSize || FColumns[i] == ColChanged) && FView->columnWidth(i) < w && i + 1 < (int)FColumns.size()) FView->setColumnWidth(i, w);
    redraw();
  }
  // Renders the listing again, with the selection and the focused entry as they are.
  void redraw()
  {
    if (FEntries.empty()) return;
    const std::vector<char> marks = FView->marks(); const int row = FView->currentIndex().row(), top = FView->verticalScrollBar()->value(), side = FView->horizontalScrollBar()->value();
    renderEntries();
    FView->restore(marks, row);
    FView->verticalScrollBar()->setValue(top); if (FView->look() == FileList::List) FView->horizontalScrollBar()->setValue(side);
    updateStatus();
  }

  QString path() const { return FPath; }
  // The panel's toolbars, for whoever shows, hides and resizes them (toolbars.h): the buttons with the toolbar each belongs to in WinSCP,
  // the separators without one.
  struct Tool { QString bar, name, caption; QWidget * widget; };
  const QList<Tool> & navigationTools() const { return FTools; }
  const QList<Tool> & fileTools() const { return FFileTools; }
  QWidget * navigationRow() const { return FNav1; }
  QWidget * fileRow() const { return FNav2; }
  QWidget * statusRow() const { return FStatusRow; }

  //--- WinSCP's Explorer interface: one panel, without toolbars of its own ---
  void setExplorer()
  {
    FExplorer = true; FView->setExplorerStyle(true);
    FNav1->hide(); FNav2->hide(); FCaption->hide(); FStatusRow->hide();
    FNav1->layout()->removeWidget(FDirCombo);        // it is the address bar's
    FDirCombo->setEditable(true); FDirCombo->setInsertPolicy(QComboBox::NoInsert); FDirCombo->setCompleter(nullptr);
    FDirCombo->setMaximumWidth(QWIDGETSIZE_MAX); FDirCombo->setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Fixed); FDirCombo->setFocusPolicy(Qt::ClickFocus);
    FDirCombo->setToolTip(T("Current directory: type another one, or choose one of its parent directories or of those visited recently"));
    FDirCombo->installEventFilter(this);
    QObject::connect(FDirCombo->lineEdit(), &QLineEdit::returnPressed, [this] {
      const QString p = FDirCombo->lineEdit()->text().trimmed();
      FView->setFocus();
      if (p.isEmpty() || p == addressText()) { fillDirCombo(); return; }
      navigate(QDir::cleanPath(p.startsWith('/') ? p : u8(engine::joinPath(s8(FPath), s8(p))))); });       // ("..", too)
    FSplit->setSizes({ 180, 700 });
    const bool was = FRemote; FRemote = !was; if (was) setRemote(FLabel); else setLocal();      // the columns of this interface
  }
  // The Explorer's views: as icons, as a list, or the details (WinSCP: View > Large Icons ...)
  FileList::Look look() const { return FView->look(); }
  void setLook(FileList::Look l)
  {
    endRename(false);
    if (l == FileList::Thumbnails && FThumbnails == nullptr)
    {
      FThumbnails = new Thumbnails(this);
      FThumbnails->changed = [this] { FView->viewport()->update(); };
      FThumbnails->wanted = [this](const Thumbnails::File & f) {
        if (FView->look() != FileList::Thumbnails || !isVisible() || f.remote != FRemote || f.dir != FPath || (FRemote && f.session != engine::shownSessionId())) return false;
        const int r = rowOf(f.name);
        return r >= 0 && FView->visualRect(FModel->index(r, 0)).intersects(FView->viewport()->rect()); };
      FView->onPicture = [this](int row, int side) {
        if (row < 0 || row >= (int)FEntries.size() || FEntries[(size_t)row].isDir || FEntries[(size_t)row].undecryptable) return QImage();
        const engine::DirEntry & e = FEntries[(size_t)row]; Thumbnails::File f;
        if (FRemote && e.isLink) return QImage();      // (its size is not that of what it points to, which may be a device without an end)
        f.remote = FRemote; f.session = FRemote ? engine::shownSessionId() : 0; f.dir = FPath; f.name = u8(e.name); f.size = e.size; f.time = e.mtimeSecs;
        return FThumbnails->of(f, side); };
    }
    FView->setLook(l);
  }
  QComboBox * addressBox() const { return FDirCombo; }
  QStringList pictures() const      // (for the tests)
  {
    QStringList l; if (!FView->onPicture) return l;
    for (int r = 0; r < (int)FEntries.size(); ++r) if (const QImage i = FView->onPicture(r, 96); !i.isNull()) l << QString("%1=%2x%3").arg(u8(FEntries[(size_t)r].name)).arg(i.width()).arg(i.height());
    return l;
  }
  QSplitter * splitter() const { return FSplit; }
  QString addressText() const { return gUi.explorerFullPath || FPath == "/" ? FPath : FPath.section('/', -1); }
  void refreshAddress() { fillDirCombo(); }
  void focusAddress() { if (FExplorer && !FOff) { FDirCombo->setFocus(); FDirCombo->lineEdit()->selectAll(); } }
  // No panel at all, but where files are downloaded to when nothing else is said (WinSCP's LastLocalTargetDirectory): it is never read nor
  // shown, and nothing is ever selected in it.
  void setStandIn() { FStandIn = true; hide(); }
  bool isStandIn() const { return FStandIn; }
  // Without a session the one panel is empty and does nothing.
  void setOff(bool off) { FOff = off; setEnabled(!off); FDirCombo->setEnabled(!off); }
  bool isOff() const { return FOff; }
  bool canGoBack() const { return FHistIdx > 0; }
  bool canGoForward() const { return FHistIdx + 1 < FHistory.size(); }
  void clearHistory() { FHistory.clear(); FHistIdx = -1; updateNavButtons(); }
  QTableView * view() const { return FView; }
  bool isRemote() const { return FRemote; }
  // Size (bytes) of a listed entry by name, for the transfer queue; 0 if unknown/dir.
  qint64 sizeOf(const QString & name) const {
    const engine::DirEntry * e = entryNamed(name);
    return e == nullptr ? 0 : bytesOf(*e);
  }
  const std::vector<engine::DirEntry> & allEntries() const { return FAll; }      // also those hidden or filtered out
  // The current listing (for Compare Directories).
  const std::vector<engine::DirEntry> & entries() const { return FEntries; }
  // A calculated directory size ("Calculate Directory Sizes"): shown in the Size column until the
  // panel moves to another directory. Ignored if the panel is no longer showing `forPath`.
  void setDirSize(const QString & forPath, const QString & name, qint64 bytes) {
    if (forPath != FPath) return;
    FDirSizes.insert(name, bytes);
    if (const int r = rowOf(name), c = columnIndex(ColSize); r >= 0 && c >= 0 && FEntries[(size_t)r].isDir && !FEntries[(size_t)r].isParent && FModel->item(r, c))
      FModel->item(r, c)->setText(u8(engine::formatPanelSize(bytes)));
    updateStatus();
    if (onStatusChanged) onStatusChanged();
  }
  // Permissions that the listing did not have (S3, asked for file by file): shown until the directory is read again.
  void setRights(const QString & forPath, const QString & name, const QString & text) {
    if (forPath != FPath) return;
    const int r = rowOf(name), c = columnIndex(ColRights);
    if (r < 0 || FEntries[(size_t)r].isParent) return;
    FEntries[(size_t)r].rights = s8(text);
    if (c >= 0 && FModel->item(r, c)) FModel->item(r, c)->setText(text);
  }
  bool hasDirSize(const QString & name) const { return FDirSizes.contains(name); }
  // Mark exactly these entries; the first one gets the focus.
  void selectNames(const QStringList & names) {
    std::vector<char> m(FEntries.size(), 0); int first = -1;
    for (const QString & n : names) if (const int r = rowOf(n); r >= 0 && !FEntries[(size_t)r].isParent) { m[(size_t)r] = 1; if (first < 0 || r < first) first = r; }
    FView->setMarks(m);
    if (first >= 0) { FView->startAt(first); FView->scrollTo(FModel->index(first, 0)); }
    updateStatus();
    if (onStatusChanged) onStatusChanged();
  }
  // The focus goes to this entry; what is marked stays marked (Explorer: it is what is marked then). False: there is none.
  bool focusName(const QString & name)
  {
    const int r = rowOf(name);
    if (r >= 0) FView->focusRow(r);
    return r >= 0;
  }
  QString focusedName() const { const int r = FView->currentIndex().row(); return r >= 0 && r < (int)FEntries.size() && !FEntries[(size_t)r].isParent ? u8(FEntries[(size_t)r].name) : QString(); }
  // What was selected when an operation began: Mark > Restore Selection (WinSCP's SaveSelectedNames). Of this directory only.
  void saveSelection() { FSavedNames = selectedItems(); }
  bool selectionSaved() const { return !FSavedNames.isEmpty(); }
  void restoreSelection() { if (selectionSaved()) selectNames(QStringList(FSavedNames)); }
  // The files with the extension of the focused one (WinSCP: never directories)
  bool focusedIsFile() const { const int r = FView->currentIndex().row(); return r >= 0 && r < (int)FEntries.size() && !FEntries[(size_t)r].isDir; }
  void selectSameExtension(bool on)
  {
    if (!focusedIsFile()) return;
    const QString ext = extensionOf(u8(FEntries[(size_t)FView->currentIndex().row()].name));
    std::vector<char> m = FView->marks();
    for (size_t r = 0; r < FEntries.size(); ++r)
      if (!FEntries[r].isDir && extensionOf(u8(FEntries[r].name)).compare(ext, Qt::CaseInsensitive) == 0) m[r] = on;
    FView->setMarks(m);
  }
  // An operation on this entry of `dir` has succeeded: WinSCP takes it out of the selection at once
  // (VisualiseOperationFinished), so what stays selected is what has not been done. Nothing happens
  // if the panel shows another directory by now.
  // (Many come at once when many small files are transferred: they are taken together, a moment later.)
  void operationDone(const QString & dir, const QString & name) {
    if (dir != FPath) return;
    if (FDone.isEmpty()) QTimer::singleShot(100, this, [this] { takeDone(); });
    FDone << name;
  }
  void takeDone()
  {
    if (FDone.isEmpty()) return;
    const QStringList done = FDone; FDone.clear();
    std::vector<char> m = FView->marks(); bool any = false;
    for (const QString & n : done) if (const int r = rowOf(n); r >= 0 && m[(size_t)r]) { m[(size_t)r] = 0; any = true; }
    if (any) FView->setMarks(m);
  }
  // Entry metadata by name (nullptr if not in the current listing).
  const engine::DirEntry * entryNamed(const QString & name) const {
    const int r = rowOf(name);
    return r >= 0 ? &FEntries[(size_t)r] : nullptr;
  }
  // Does the current listing already contain this name (for overwrite confirmation)?
  bool contains(const QString & name) const {
    if (!FNamesKnown) { FNames.clear(); for (const auto & e : FAll) if (!e.isParent) FNames.insert(u8(e.name)); FNamesKnown = true; }      // (also the hidden ones)
    return FNames.contains(name);
  }
  void setLocal()
  {
    const bool changed = FRemote;
    FRemote = false; FLabel.clear();
    FTransferBtn->setText(T("Upload")); FTransferBtn->setIcon(appIcon("upload"));
    FTransferBtn->setToolTip(T("Upload / copy the selected files to the other panel (F5)"));
    if (changed) { configureColumns(); loadRecent(); resetTree(); }
  }
  void setRemote(const QString & label)
  {
    const bool changed = !FRemote || FLabel != label;
    FRemote = true; FLabel = label;
    FTransferBtn->setText(T("Download")); FTransferBtn->setIcon(appIcon("download"));
    FTransferBtn->setToolTip(T("Download the selected files to the other panel (F5)"));
    if (changed) { configureColumns(); loadRecent(); resetTree(); }
  }
  // A session that is not connected: nothing to show, `path` is where it will open.
  void showNothing(const QString & path)
  {
    FPath = path; FCaption->setPath(FPath); FListedPath = FPath; FDirSizes.clear(); FSavedNames.clear();
    FListed = false; FAll.clear(); FNamesKnown = false; applyFilters(); updateNavButtons(); updateStatus(); resetTree();
    if (FExplorer) fillDirCombo();
    if (onStatusChanged) onStatusChanged();
  }
  // The session's color behind the files (WinSCP), 0 = the system's.
  void setTint(int rgb)
  {
    if (rgb == FTint) return;
    FTint = rgb;
    QPalette p;
    if (rgb != 0)
    {
      const QColor base = QColor(QRgb(rgb));
      const QColor text = base.lightness() < 128 ? Qt::white : Qt::black;
      p.setColor(QPalette::Base, base); p.setColor(QPalette::AlternateBase, base.darker(104));
      p.setColor(QPalette::Text, text);
    }
    view()->setPalette(p); if (FExplorer) FTree->setPalette(p);
    redraw();                                // the colors of the files are made for the background
  }
  int tint() const { return FTint; }
  void setFindButton(bool on) { FFindBtn->setVisible(on); }     // WinSCP has it on the remote panel only
  // "user@host - SFTP" of a remote panel, empty for a local one.
  QString label() const { return FLabel; }
  // The other panel is remote: this (local) panel's transfer button uploads; otherwise it copies.
  void setTransferCaption(const QString & text, const QString & icon) { FTransferBtn->setText(text); FTransferBtn->setIcon(appIcon(icon)); }
  void setLinkEnabled(bool on) { FNewLinkAct->setEnabled(on); }

  void setActive(bool a) { FActive = a; FCaption->setActive(a); FView->setActive(a || FExplorer); }
  bool isActive() const { return FActive; }
  void editPath() { FCaption->startEdit(); }

  void goBack()    { if (FHistIdx > 0) historyGo(FHistIdx - 1); }
  void goForward() { if (FHistIdx + 1 < FHistory.size()) historyGo(FHistIdx + 1); }
  // Move to another entry of the history; the position only changes if the directory really opened.
  void historyGo(int index)
  {
    const int was = FHistIdx; const QString target = FHistory[index];
    FHistIdx = index; FNav = true; navigate(target); FNav = false;
    if (FPath != target) FHistIdx = was;
    updateNavButtons();
  }

  void navigate(const QString & pathIn)
  {
    if (FStandIn) { if (QFileInfo(pathIn).isDir()) FPath = pathIn; return; }
    if (FOff) return;
    if (FRemote && gTransferRunning.load()) return;   // engine busy with a transfer batch
    const QString path = (pathIn.size() > 1 && pathIn.startsWith('/')) ? u8(panellogic::normalizePath(s8(pathIn))) : pathIn;
    if (!FNav)   // record history (truncate any forward entries)
    {
      while (FHistory.size() > FHistIdx + 1) FHistory.removeLast();
      if (FHistory.isEmpty() || FHistory.last() != path) { FHistory.append(path); FHistIdx = FHistory.size() - 1; }
    }
    const QString before = FPath;
    std::string listError;
    std::vector<engine::DirEntry> entries = FRemote ? engine::listRemoteDir(s8(path), &listError, path != FPath) : engine::listLocalDir(s8(path));
    if (!FRemote && !QFileInfo(path).isDir()) listError = s8(T("Directory \"%1\" does not exist or cannot be read.", path));
    if (!listError.empty())
    {
      // WinSCP reports the error and stays where it was; it never shows an unreadable directory as
      // an empty one. Go back to the directory the panel was showing (the session may already have
      // changed into the unreadable one).
      QString prev = FPath;
      if (!FHistory.isEmpty() && FHistory.last() == path && !FNav)
      { FHistory.removeLast(); FHistIdx = FHistory.size() - 1; }
      if (!prev.isEmpty() && prev != path)
      {
        std::string again;
        std::vector<engine::DirEntry> back = FRemote ? engine::listRemoteDir(s8(prev), &again) : engine::listLocalDir(s8(prev));
        if (again.empty()) entries = back; else { entries.clear(); }
      }
      else if (FRemote) entries.clear();
      if (onListError) onListError(u8(listError));
      if (prev.isEmpty()) FPath = path;      // first listing of the session failed: nothing to go back to
    }
    else FPath = path;
    FCaption->setPath(FPath);
    if (FPath != FListedPath) FDirSizes.clear();   // calculated sizes belong to the directory they were made for
    if (FPath != FListedPath) FSavedNames.clear();
    FListedPath = FPath;
    FListed = listError.empty() || !entries.empty();
    FAll = std::move(entries); FNamesKnown = false; FDone.clear();
    applyFilters();
    // One of the directories above: the one we came from is focused (WinSCP)
    if (const QString below = FPath.endsWith('/') ? FPath : FPath + "/"; !before.isEmpty() && before != FPath && before.startsWith(below))
      if (const int r = rowOf(before.mid(below.size()).section('/', 0, 0)); r >= 0) FView->focusRow(r, QAbstractItemView::PositionAtCenter);
    if (listError.empty()) addRecent(FPath);
    fillDirCombo();
    updateNavButtons();
    updateStatus();
    syncTree();
    if (onStatusChanged) onStatusChanged();
    if (onUndecryptable && FRemote)
      if (const int n = (int)std::count_if(FAll.begin(), FAll.end(), [](const engine::DirEntry & e) { return e.undecryptable; }); n > 0) onUndecryptable(n);
    if (onDirectoryLoaded) onDirectoryLoaded();
  }

  //--- filter (file mask) ---
  QString filter() const { return FFilter; }
  // Show only the entries matching `mask` (empty = everything). Returns false + message for a bad mask.
  bool setFilter(const QString & mask, QString * error = nullptr)
  {
    std::string err;
    if (!mask.isEmpty() && !engine::validateFileMask(s8(mask), &err)) { if (error) *error = u8(err); FFilterBtn->setChecked(!FFilter.isEmpty()); return false; }
    FFilter = mask.trimmed();
    FFilterBtn->setChecked(!FFilter.isEmpty());
    FFilterBtn->setToolTip(FFilter.isEmpty() ? T("Filter: show only the files matching a mask")
                                             : T("Filter: %1 (click to show all files)", FFilter));
    applyFilters();
    updateStatus();
    if (onStatusChanged) onStatusChanged();
    return true;
  }
  int hiddenCount() const { return FHiddenCount; }
  int filteredCount() const { return FFilteredCount; }

  // Sort FEntries by the active column (".." always first), then dirs-first within the
  // chosen key (WinSCP groups folders), respecting ascending/descending.
  void sortEntries()
  {
    FRowsKnown = false;
    const Column key = FSortKey;                                        // (may be a column that is not shown)
    const bool natural = gUi.naturalOrder;
    struct Item { QString name, key; size_t at; };                      // (made once: a comparison is made many times)
    std::vector<Item> order; order.reserve(FEntries.size());
    for (size_t i = 0; i < FEntries.size(); ++i) { const QString n = u8(FEntries[i].name); order.push_back({ n, nameorder::key(n), i }); }
    auto texts = [natural](const QString & a, const QString & b) { return nameorder::compareKeys(nameorder::key(a), nameorder::key(b), natural); };
    std::stable_sort(order.begin(), order.end(), [&, this](const Item & x, const Item & y) {
      const engine::DirEntry & a = FEntries[x.at], & b = FEntries[y.at];
      if (a.isParent != b.isParent) return a.isParent > b.isParent;     // ".." first
      if (a.isDir != b.isDir) return a.isDir > b.isDir;                 // dirs before files
      int c = 0;
      switch (a.isDir && gUi.dirsByName ? ColName : key)
      {
        case ColSize: { qint64 sa = a.isDir ? FDirSizes.value(x.name, 0) : (qint64)a.size,       // Size (calculated, for directories)
                               sb = b.isDir ? FDirSizes.value(y.name, 0) : (qint64)b.size;
                        c = (sa < sb) ? -1 : (sa > sb) ? 1 : 0; break; }
        case ColChanged: c = (a.mtimeSecs < b.mtimeSecs) ? -1 : (a.mtimeSecs > b.mtimeSecs) ? 1 : 0; break;
        case ColRights: c = QString::compare(u8(a.rights), u8(b.rights)); break;
        case ColOwner: c = QString::compare(ownerOf(a), ownerOf(b)); break;
        case ColGroup: c = QString::compare(u8(a.groupName), u8(b.groupName)); break;
        case ColExt: c = a.isDir ? 0 : texts(extensionOf(x.name), extensionOf(y.name)); break;
        case ColLinkTarget: c = texts(u8(a.linkTarget), u8(b.linkTarget)); break;
        case ColType: c = texts(typeOf(a), typeOf(b));
                      if (c == 0 && !a.isDir) c = texts(extensionOf(x.name), extensionOf(y.name));
                      break;
        default: break;
      }
      if (c == 0) c = nameorder::compare(x.name, x.key, y.name, y.key, natural);                 // Name, and the tie-break
      return FSortAsc ? (c < 0) : (c > 0);
    });
    std::vector<engine::DirEntry> sorted; sorted.reserve(FEntries.size());
    for (const Item & x : order) sorted.push_back(std::move(FEntries[x.at]));
    if (FThumbnails != nullptr) FThumbnails->again();
    FEntries = std::move(sorted);
  }

  void renderEntries()
  {
    // Remove only the rows (NOT clear()) so the columns, header sections and the user's column
    // widths survive a navigation. Sort arrow goes on the header text via setHeaderData.
    if (FModel->rowCount() > 0) FModel->removeRows(0, FModel->rowCount());
    for (int i = 0; i < (int)FColumns.size(); ++i) {
      QString h = columnTitle(FColumns[i]); if (FColumns[i] == FSortKey) h += FSortAsc ? "  \xE2\x96\xB4" : "  \xE2\x96\xBE";
      FModel->setHeaderData(i, Qt::Horizontal, h);
      FModel->setHeaderData(i, Qt::Horizontal, QVariant(int((FColumns[i] == ColSize ? Qt::AlignRight : Qt::AlignLeft) | Qt::AlignVCenter)), Qt::TextAlignmentRole);
    }
    std::vector<std::string> masks; for (const FileColor & c : gUi.fileColors) masks.push_back(s8(c.mask));
    const std::vector<int> colorOf = engine::firstMatchingMasks(masks, s8(FPath), FEntries);
    const int background = int(FView->palette().color(QPalette::Base).rgb() & 0xFFFFFF);
    for (size_t index = 0; index < FEntries.size(); ++index)
    {
      const auto & e = FEntries[index];
      QList<QStandardItem *> row;
      for (Column c : FColumns)
      {
        QStandardItem * it = nullptr;
        switch (c)
        {
          case ColName:
            it = new QStandardItem(u8(e.name)); it->setIcon(e.encrypted ? lockedIconFor(e) : iconFor(e));
            if (e.encrypted) it->setToolTip(plainTip(T("%1\nEncrypted on the server", u8(e.name))));
            else if (e.undecryptable) it->setToolTip(plainTip(T("%1\nThis name cannot be decrypted with the encryption key of this session", u8(e.name))));
            if (e.isLink && !e.linkTarget.empty()) it->setToolTip(plainTip(u8(e.name) + " \xE2\x86\x92 " + u8(e.linkTarget)));
            break;
          case ColSize:
            it = new QStandardItem(e.isDir ? (FDirSizes.contains(u8(e.name)) ? u8(engine::formatPanelSize(FDirSizes.value(u8(e.name)))) : QString())
                                           : u8(engine::formatPanelSize(e.size)));
            it->setTextAlignment(Qt::AlignRight | Qt::AlignVCenter);
            break;
          case ColType: it = new QStandardItem(typeOf(e)); break;
          case ColChanged: it = new QStandardItem(e.isParent ? QString() : formatPanelTime(e.mtimeSecs, e.mtimeHasSeconds)); break;
          case ColRights: it = new QStandardItem(u8(e.rights)); break;
          case ColOwner: it = new QStandardItem(ownerOf(e)); break;
          case ColGroup: it = new QStandardItem(u8(e.groupName)); break;
          case ColExt: it = new QStandardItem(e.isDir ? QString() : extensionOf(u8(e.name))); break;
          case ColLinkTarget: it = new QStandardItem(e.isParent ? QString() : u8(e.linkTarget)); break;
        }
        row << it;
      }
      const bool hiddenFile = !e.isParent && !e.name.empty() && e.name[0] == '.';
      if (colorOf[index] >= 0)
      {
        const int own = gUi.fileColors[colorOf[index]].color;
        const QColor c = QColor(QRgb(hiddenFile ? panellogic::dimmedOn(own, background) : panellogic::readableOn(own, background, 4.5)));
        for (QStandardItem * it : row) it->setForeground(c);
      }
      // hidden files are dimmed (WinSCP)
      else if (hiddenFile)
      {
        QColor dim = FView->palette().color(QPalette::Text); dim.setAlpha(130);
        for (QStandardItem * it : row) it->setForeground(dim);
      }
      FModel->appendRow(row);
    }
    FView->setParentRow(!FEntries.empty() && FEntries[0].isParent);
    FView->contentsChanged();
    if (FModel->rowCount() > 0) FView->startAt(0);
    if (FNameEdit != nullptr) QTimer::singleShot(0, this, [this] { placeRename(); });      // (first the place in the list is taken up again)
  }

  //--- sorting ---
  void sortByColumn(int col) { if (col >= 0 && col < (int)FColumns.size()) sortBy(FColumns[(size_t)col]); }
  // As WinSCP: the newest and the largest first; the same column again turns the order round.
  void sortBy(Column key) { if (key == FSortKey) setSort(key, !FSortAsc); else setSort(key, key != ColSize && key != ColChanged); }
  void setSort(Column key, bool ascending)
  {
    FSortKey = key; FSortAsc = ascending;
    QSettings().setValue(settingsKey() + "sort", QString("%1,%2").arg((int)key).arg(ascending ? 1 : 0));
    keepingSelection([this] { sortEntries(); renderEntries(); });
    updateStatus();
    if (onStatusChanged) onStatusChanged();
  }
  Column sortKey() const { return FSortKey; }
  bool sortAscending() const { return FSortAsc; }
  static QString extensionOf(const QString & name) { const int dot = name.lastIndexOf('.'); return dot >= 0 ? name.mid(dot) : QString(); }

  //--- columns ---
  // What this panel can show, in WinSCP's order
  QList<Column> availableColumns() const
  {
    return FRemote ? QList<Column>{ ColName, ColExt, ColSize, ColType, ColChanged, ColRights, ColOwner, ColGroup, ColLinkTarget }
                   : QList<Column>{ ColName, ColExt, ColSize, ColType, ColChanged, ColRights, ColLinkTarget };
  }
  Column columnAt(int col) const { return col >= 0 && col < (int)FColumns.size() ? FColumns[(size_t)col] : ColName; }
  int columnIndex(Column c) const { for (int i = 0; i < (int)FColumns.size(); ++i) if (FColumns[(size_t)i] == c) return i; return -1; }
  bool columnShown(Column c) const { return columnIndex(c) >= 0; }
  int columnCount() const { return (int)FColumns.size(); }
  void showColumn(Column c, bool on)
  {
    if (on == columnShown(c) || (!on && FColumns.size() < 2)) return;      // (one has to be left)
    std::vector<Column> v = columnOrder();
    if (!on) v.erase(std::remove(v.begin(), v.end(), c), v.end());
    else
    {
      // behind the column that comes before it by default
      const QList<Column> all = availableColumns();
      size_t at = 0;
      for (int i = (int)all.indexOf(c) - 1; i >= 0 && at == 0; --i)
        for (size_t k = 0; k < v.size(); ++k) if (v[k] == all[i]) { at = k + 1; break; }
      v.insert(v.begin() + (long)at, c);
    }
    QStringList out; for (Column x : v) out << QString::number((int)x);
    QSettings().setValue(settingsKey() + "columns", out.join(","));
    keepingSelection([this] { configureColumns(); renderEntries(); });
    updateStatus();
  }
  void autoSizeColumns()
  {
    QHeaderView * hh = FView->horizontalHeader();
    for (int i = 0; i < (int)FColumns.size(); ++i) if (hh->visualIndex(i) + 1 < (int)FColumns.size()) FView->resizeColumnToContents(i);     // (stored by sectionResized)
  }
  // Which columns, their order and widths, and the sorting as at first
  void resetColumns()
  {
    QSettings s;
    s.remove(settingsKey() + "columns"); s.remove(settingsKey() + "sort");
    for (int c = ColName; c <= ColLinkTarget; ++c) { s.remove(widthKey((Column)c)); s.remove(oldWidthKey((Column)c)); }
    keepingSelection([this] { configureColumns(); sortEntries(); renderEntries(); });
    updateStatus();
  }
  void setRightSide() { FRight = true; const bool was = FRemote; FRemote = !was; if (was) setRemote(FLabel); else setLocal(); }   // two local panels: each its own columns

  // Per-panel status, as WinSCP words it: "<selected size> of <total size> in <selected> of <total>".
  QString statusText() const
  {
    qint64 total = 0, selBytes = 0; int count = 0;
    for (const auto & e : FEntries) { if (e.isParent) continue; ++count; total += e.isDir ? FDirSizes.value(u8(e.name), 0) : (qint64)e.size; }
    int marked = 0;
    for (const QItemSelectionRange & r : FView->selectionModel()->selection())
      for (int i = r.top(); i <= r.bottom() && i < (int)FEntries.size(); ++i) if (!FEntries[(size_t)i].isParent) { ++marked; selBytes += bytesOf(FEntries[(size_t)i]); }
    return T("%1 of %2 in %3 of %4", u8(engine::formatSize(selBytes)), u8(engine::formatSize(total)), translate::number(marked), translate::number(count));
  }
  QString statusRightText() const
  {
    QStringList parts;
    if (!FFilter.isEmpty()) parts << T("%1 filtered (%2)", translate::number(FFilteredCount), FFilter);
    if (FHiddenCount > 0) parts << T("%1 hidden", translate::number(FHiddenCount));
    return parts.join("   ");
  }
  void updateStatus() { FStatus->setText(FSearching ? searchText() : statusText()); FStatusRight->setText(statusRightText()); if (onStatusLine) onStatusLine(); }

  //--- WinSCP's incremental search: typing goes to the next file, the status line says what is searched ---
  // Settings "panel/search" (WinSCP's PanelSearch): 0 = beginning of name only, 1 = any part of name, 2 = all columns, 3 = off.
  bool searching() const { return FSearching; }
  QString searchText() const
  { return FSearch.isEmpty() ? T("Search: %1", T("(start typing)")) : FSearchNext ? T("Search: %1 (press Tab for next)", FSearch) : T("Search: %1", FSearch); }
  void startSearch() { FView->setFocus(); if (!FSearching) { FSearching = true; FSearchNext = false; updateStatus(); } }
  void endSearch() { if (!FSearching) return; FSearching = FSearchNext = false; FSearch.clear(); updateStatus(); }
  void search(const QString & text, bool skipCurrent, bool backwards)
  {
    const int row = searchRow(text, skipCurrent, backwards);
    if (row < 0) { QApplication::beep(); return; }
    ++FSearchMoves;
    FView->focusRow(row);
    --FSearchMoves;
    FSearching = true; FSearch = text;
    const int next = searchRow(text, true, backwards);
    FSearchNext = next >= 0 && next != row;
    updateStatus();
  }
  // A key pressed in the list; true = it belongs to the search
  bool searchKey(int key, const QString & text, Qt::KeyboardModifiers mods)
  {
    if (FSearching && key == Qt::Key_Escape) { endSearch(); return true; }
    if (FSearching && key == Qt::Key_Backspace) { if (FSearch.size() <= 1) endSearch(); else search(FSearch.chopped(1), false, false); return true; }
    if (!FSearch.isEmpty() && (key == Qt::Key_Tab || key == Qt::Key_Backtab)) { search(FSearch, true, key == Qt::Key_Backtab || (mods & Qt::ShiftModifier)); return true; }
    if ((mods & (Qt::ControlModifier | Qt::MetaModifier)) || text.isEmpty() || !text[0].isPrint()) return false;
    // AltGr / Option type characters, Alt alone is for the menus
#ifndef Q_OS_MACOS
    if (mods & Qt::AltModifier) return false;
#endif
    if (text[0] == ' ' && !FSearching) return false;       // (selects)
    if (QSettings().value("panel/search", 0).toInt() == 3) return true;     // off: nor the list's own search
    search(FSearch + text, false, false);
    return true;
  }

  //--- renaming in the list (nameedit.h) ---
  // The name was entered: `valid` tells, whenever it is asked, whether the panel still shows that file. byKey: with Enter.
  struct Renamed { QString name, newName; bool byKey = false; std::function<bool()> valid; };
  std::function<void(const Renamed &)> onRename;
  std::function<void()> onRenameWanted;                    // a second click on the name
  bool renaming() const { return FNameEdit != nullptr; }
  // False: not possible here (the names are not shown). `text`: what is in the field, if not the name.
  bool startRename(const QString & name, const QString & text = QString())
  {
    const int row = rowOf(name), column = columnIndex(ColName);
    if (FStandIn || FOff || !FView->isVisible() || row < 0 || column < 0 || FEntries[(size_t)row].isParent) return false;
    endRename(false);
    endSearch();
    FView->focusRow(row);
    FView->scrollTo(FModel->index(row, column));
    FView->setFocus();
    FNameOf = name; FNameDir = FPath; FNameLabel = FLabel; FNameRemote = FRemote; FNameSession = FRemote ? engine::shownSessionId() : 0;
    auto * edit = FNameEdit = new NameEdit(FView->viewport());
    edit->setObjectName("rename"); edit->setFont(FView->font()); edit->setFrame(false); edit->setPalette(FView->palette());
    edit->setStyleSheet("QLineEdit { border: 1px solid palette(highlight); padding: 0px; }");
    edit->setText(text.isEmpty() ? name : text);
    QObject::connect(edit, &QLineEdit::textChanged, this, [this] { placeRename(); });
    edit->onEnd = [this, edit, name](bool take, bool byKey) {
      const QString typed = edit->text();
      if (FNameEdit == edit) FNameEdit = nullptr;
      const bool had = edit->hasFocus();
      edit->hide(); edit->deleteLater();
      if (had) FView->setFocus();
      if (!take || typed.isEmpty() || typed == name || !onRename) return;
      Renamed r; r.name = name; r.newName = typed; r.byKey = byKey;
      r.valid = [this, name, dir = FNameDir, label = FNameLabel, remote = FNameRemote, session = FNameSession] { return sameListing(dir, label, remote, session) && rowOf(name) >= 0; };
      // (not from inside the event: a question may come up, and the panel be read again)
      QTimer::singleShot(0, this, [this, r] { if (onRename) onRename(r); });
    };
    placeRename();
    if (FNameEdit == nullptr) return true;
    edit->show(); edit->setFocus();
    QTimer::singleShot(0, edit, [edit] { if (!edit->hasFocus()) edit->setFocus(); });      // (a menu gives the focus back when it has closed)
    const int dot = edit->text().lastIndexOf('.');
    if (gUi.renameWholeName || FEntries[(size_t)row].isDir || dot <= 0) edit->selectAll(); else edit->setSelection(0, dot);      // (WinSCP: without the extension, unless Preferences > Panels say otherwise)
    return true;
  }
  void endRename(bool take) { if (FNameEdit != nullptr) FNameEdit->end(take, false); }

  // Selected real files only (excludes dirs + "..").
  QStringList selectedFiles() const { return selected(false); }
  QIcon iconOf(const QString & name) const { for (const auto & e : FEntries) if (u8(e.name) == name) return iconFor(e); return QIcon(); }
  // Selected items including directories (excludes ".."); used by copy/move/delete which the
  // engine handles recursively for folders.
  QStringList selectedItems() const { return selected(true); }
  // What a command works on: the selection or, when nothing is selected, the focused entry (WinSCP's
  // TCustomDirView::OperateOnFocusedFile). Never "..".
  QStringList operandItems() const { return operands(true); }
  QStringList operandFiles() const { return operands(false); }
  // Rename is about one file: the marked one; of several the focused one (WinSCP: always the focused one). "" = none
  QString itemToRename() const { const QStringList l = operandItems(); return l.size() == 1 ? l.first() : l.isEmpty() ? QString() : focusedName(); }
  QStringList operands(bool includeDirs) const
  {
    if (FView->markedCount() > 0) return selected(includeDirs);
    if (window()->focusWidget() == FTree) return QStringList();         // (as in WinSCP: the focused entry counts only while the list has the keyboard)
    const int r = FView->currentIndex().row();
    if (r < 0 || r >= (int)FEntries.size() || FEntries[r].isParent || (FEntries[r].isDir && !includeDirs)) return QStringList();
    return QStringList{ u8(FEntries[r].name) };
  }

  QStringList selected(bool includeDirs) const
  {
    QStringList out;
    const std::vector<char> m = FView->marks();
    for (size_t r = 0; r < m.size() && r < FEntries.size(); ++r)
      if (m[r] && !FEntries[r].isParent && (includeDirs || !FEntries[r].isDir)) out << u8(FEntries[r].name);
    return out;
  }

  // Select (or deselect) the entries matching a WinSCP file mask (e.g. "*.txt; *.log") — Ctrl+Num+/-.
  // Directories are matched by name too when `applyToDirs` (the dialog's "Apply to directories").
  // An invalid mask selects nothing and returns false.
  bool selectByMask(const QString & mask, bool sel, bool applyToDirs = true) {
    std::vector<engine::DirEntry> asFiles = FEntries;     // a directory matches by its name, like a file
    for (auto & e : asFiles) e.isDir = false;
    std::vector<bool> match;
    if (!engine::matchFileMask(s8(mask), asFiles, match)) return false;
    std::vector<char> m = FView->marks();
    for (size_t r = 0; r < FEntries.size(); ++r) if (match[r] && (applyToDirs || !FEntries[r].isDir)) m[r] = sel;
    FView->setMarks(m);
    updateStatus();
    if (onStatusChanged) onStatusChanged();
    return true;
  }
  // (".." is never marked, see FileList)
  void selectAll() { FView->setMarks(std::vector<char>(FEntries.size(), 1)); }
  void clearSelection() { FView->clearMarks(); }
  void invertSelection() { std::vector<char> m = FView->marks(); for (char & c : m) c = !c; FView->setMarks(m); }
  void setStatusLine(const QString & s) { FStatus->setText(s); }
  // The listing as text (name, size column, selected mark) - for scripted UI checks.
  QStringList dump() const {
    QStringList out;
    const std::vector<char> marks = FView->marks();
    for (int r = 0; r < (int)FEntries.size(); ++r) {
      if (FEntries[r].isParent) continue;
      out << QString("%1 %2%3 | %4 | %5").arg(marks[(size_t)r] ? "*" : " ")
               .arg(u8(FEntries[r].name), FEntries[r].isDir ? "/" : "")
               .arg(columnIndex(ColSize) >= 0 && FModel->item(r, columnIndex(ColSize)) ? FModel->item(r, columnIndex(ColSize))->text() : QString())
               .arg(u8(FEntries[r].modified));
    }
    return out;
  }
  // Do the columns fit in the panel? (the last one stretches, so it counts with its default width)
  int columnsWidth() const { int w = 0; for (int i = 0; i < (int)FColumns.size(); ++i) w += (FView->horizontalHeader()->visualIndex(i) + 1 < (int)FColumns.size()) ? FView->columnWidth(i) : defaultWidth(FColumns[i]); return w; }
  int viewportWidth() const { return FView->viewport()->width(); }
  int horizontalOverflow() const { return FView->horizontalScrollBar()->maximum(); }
  // Column captions and every cell as shown (for scripted UI checks of the layout).
  QStringList dumpColumns() const {
    QStringList out;
    QStringList heads; for (Column c : FColumns) heads << columnTitle(c);
    out << heads.join(" | ");
    for (int r = 0; r < FModel->rowCount(); ++r) {
      QStringList cells; for (int c = 0; c < FModel->columnCount(); ++c) cells << (FModel->item(r, c) ? FModel->item(r, c)->text() : QString());
      out << cells.join(" | ");
    }
    return out;
  }
  QStringList recentDirs() const { return FRecent; }
  QStringList dirComboItems() const { QStringList out; for (int i = 0; i < FDirCombo->count(); ++i) out << FDirCombo->itemData(i).toString(); return out; }

  static QIcon folderIcon() { return entryIcon(QString(), true); }
  static QIcon iconFor(const engine::DirEntry & e) { static QIcon upIcon = appIcon("folderup"); return e.isParent ? upIcon : entryIcon(u8(e.name), e.isDir, e.isLink); }
  QIcon lockedIconFor(const engine::DirEntry & e) const
  {
    static QHash<QString, QIcon> byKind;
    const QString n = u8(e.name), kind = e.isDir ? QString("/") : n.contains('.') ? n.section('.', -1).toLower() : QString();
    auto it = byKind.find(kind);
    return it != byKind.end() ? it.value() : *byKind.insert(kind, lockOverlayIcon(iconFor(e)));
  }
  // The "Type" column: what kind of file this is, from its name.
  static QString typeOf(const engine::DirEntry & e) {
    if (e.isParent) return T("Parent directory");
    if (e.isLink) return e.isDir ? T("Link to folder") : T("Symbolic link");
    if (e.isDir) return T("File folder");
    static QMimeDatabase db;
    static QHash<QString, QString> byExt;
    const QString n = u8(e.name); const int dot = n.lastIndexOf('.');
    const QString ext = (dot > 0) ? n.mid(dot + 1).toLower() : QString();
    if (ext.isEmpty()) return T("File");
    auto it = byExt.find(ext);
    if (it != byExt.end()) return it.value();
    const QMimeType mt = db.mimeTypeForFile("x." + ext, QMimeDatabase::MatchExtension);
    QString t = (mt.isValid() && !mt.isDefault()) ? mt.comment() : QString();
    // no description on this system (the comment is then just the MIME name): "TXT File", as Windows
    // shows a type it has no name for
    if (t.isEmpty() || t.contains('/')) t = (ext == "txt") ? T("Text Document") : T("%1 File", ext.toUpper());
    else t[0] = t[0].toUpper();
    byExt.insert(ext, t);
    return t;
  }
  // Read the directory again; the marks, the focused entry and the place in the list stay (WinSCP's TCustomDirView.Reload).
  void refresh() { keepingSelection([this] { FNav = true; navigate(FPath); FNav = false; }); }
  void keepingSelection(const std::function<void()> & change) {
    takeDone();
    const QString dir = FPath;
    QSet<QString> marked; QStringList names;                                 // (in the order they were shown)
    const std::vector<char> was = FView->marks();
    for (size_t r = 0; r < FEntries.size(); ++r) { names << u8(FEntries[r].name); if (r < was.size() && was[r]) marked.insert(names.last()); }
    const int row = FView->currentIndex().row(), top = FView->verticalScrollBar()->value(), side = FView->horizontalScrollBar()->value();
    const bool seen = row >= 0 && FView->visualRect(FModel->index(row, 0)).intersects(FView->viewport()->rect());
    change();
    if (FPath != dir || FEntries.empty()) return;
    std::vector<char> m(FEntries.size(), 0);
    if (!marked.isEmpty()) for (size_t r = 0; r < FEntries.size(); ++r) m[r] = marked.contains(u8(FEntries[r].name));
    // The focused one is gone (deleted, moved): the next one that is still there, else the one before (ClosestUnselected)
    int focus = -1;
    for (int r = qMax(0, row); r < names.size() && focus < 0; ++r) focus = rowOf(names[r]);
    for (int r = qMin(row, (int)names.size()) - 1; r >= 0 && focus < 0; --r) focus = rowOf(names[r]);
    FView->restore(m, qMax(0, focus));
    FView->verticalScrollBar()->setValue(top); if (FView->look() == FileList::List) FView->horizontalScrollBar()->setValue(side);
    if (seen) FView->scrollTo(FModel->index(qMax(0, focus), 0));
  }
  // Insert, "Select/Unselect": the focused entry is marked, or no longer, and the next one focused (Explorer: it stays)
  void toggleSelectAndAdvance() { FView->toggleFocused(!FView->explorerStyle()); }
  // (the other panel follows - synchronized browsing - only if this one really moved)
  void goUp() { if (FPath == "/") return; const QString before = FPath; navigate(u8(engine::parentDir(s8(FPath)))); if (FPath != before && onLeaveDir) onLeaveDir(); }

protected:
  // light <-> dark: the colors of the entries were made for the other one
  void changeEvent(QEvent * ev) override
  {
    if (ev->type() == QEvent::PaletteChange) QTimer::singleShot(0, this, [this] { redraw(); });
    QWidget::changeEvent(ev);
  }
  bool eventFilter(QObject * obj, QEvent * ev) override
  {
    // (the combo box has the focus and hands the keys on to its field past the event filters)
    if (FExplorer && obj == FDirCombo)
    {
      if (ev->type() == QEvent::FocusOut && static_cast<QFocusEvent *>(ev)->reason() != Qt::PopupFocusReason) FDirCombo->setEditText(addressText());      // what was typed and not entered
      if (ev->type() == QEvent::FocusIn && !gUi.explorerFullPath) FDirCombo->lineEdit()->setText(FPath);
      if (ev->type() == QEvent::KeyPress && static_cast<QKeyEvent *>(ev)->key() == Qt::Key_Escape) { FView->setFocus(); return true; }
      return false;
    }
    if (ev->type() == QEvent::FocusIn && onActivated) onActivated();
    if (FTree != nullptr && obj == FTree)
    {
      if (ev->type() == QEvent::FocusIn) FTreeFocusedFor.start();
      else if (ev->type() == QEvent::FocusOut || ev->type() == QEvent::KeyPress) FTreeNameTimer.stop();
      if (ev->type() == QEvent::KeyPress)
        if (const int k = static_cast<QKeyEvent *>(ev)->key(); (k == Qt::Key_Return || k == Qt::Key_Enter) && FTree->currentIndex().isValid()) { emit FTree->clicked(FTree->currentIndex()); return true; }
      return false;
    }
    if (FTree != nullptr && obj == FTree->viewport()) { treeClick(ev); return treeDrag(ev); }
    if (ev->type() == QEvent::FocusOut) endSearch();
    // Escape and Tab are the search's while it goes on, and the numeric keypad selects (WinSCP's Num +, Num -, Num *)
    if (ev->type() == QEvent::ShortcutOverride && FSearching)
      if (const int k = static_cast<QKeyEvent *>(ev)->key(); k == Qt::Key_Escape || k == Qt::Key_Tab || k == Qt::Key_Backtab) { ev->accept(); return true; }
    if (ev->type() == QEvent::KeyPress && obj == FView)
    {
      auto * ke = static_cast<QKeyEvent *>(ev);
      if ((ke->modifiers() & Qt::KeypadModifier) && !(ke->modifiers() & (Qt::ControlModifier | Qt::MetaModifier | Qt::ShiftModifier)) &&
          (ke->key() == Qt::Key_Plus || ke->key() == Qt::Key_Minus || ke->key() == Qt::Key_Asterisk))
      {
        endSearch();
        const bool alt = ke->modifiers() & Qt::AltModifier;
        if (ke->key() == Qt::Key_Asterisk) invertSelection();
        else if (alt) selectSameExtension(ke->key() == Qt::Key_Plus);
        else if (onCommand) onCommand(ke->key() == Qt::Key_Plus ? "selectmask" : "unselectmask");
        return true;
      }
      if (searchKey(ke->key(), ke->text(), ke->modifiers())) return true;
      if (ke->key() == Qt::Key_Backspace) { goUp(); return true; }
      if (ke->key() == Qt::Key_Tab) { if (onSwitchPanel) onSwitchPanel(); return true; }
      if (ke->key() == Qt::Key_Return || ke->key() == Qt::Key_Enter)
      { activate(FView->currentIndex().row()); return true; }
      if (ke->matches(QKeySequence::SelectAll)) { selectAll(); return true; }   // never the ".." row
    }
    // --- drag & drop between panels ---
    if (obj == FView->viewport())
    {
      static const char * kFmt = "application/x-winscp-files";
      if (ev->type() == QEvent::MouseButtonPress)
      { endRename(true); auto * me = static_cast<QMouseEvent *>(ev); if (me->button() == Qt::LeftButton) { FDragStart = me->pos(); s_dragSource = nullptr; } }
      else if (ev->type() == QEvent::MouseMove)
      {
        auto * me = static_cast<QMouseEvent *>(ev);
        if ((me->buttons() & Qt::LeftButton) && s_dragSource == nullptr && FView->pressedFile() &&
            (me->pos() - FDragStart).manhattanLength() >= QApplication::startDragDistance() &&
            !selectedItems().isEmpty())
        {
          s_dragSource = this; FView->dragStarted();
          const QStringList names = selectedItems();
          if (FRemote && onDragRemote && onDragRemote(names)) return true;   // goes on by itself; clears s_dragSource at its end
          auto * mime = new QMimeData; mime->setData(kFmt, "1");   // inter-panel marker
          // Also as URLs, for Finder and other applications.
          QList<QUrl> urls;
          if (!FRemote) for (const QString & f : names) urls << QUrl::fromLocalFile(FPath + "/" + f);
          else if (onDragUrls) urls = onDragUrls(names);
          if (!urls.isEmpty()) mime->setUrls(urls);
          auto * drag = new QDrag(this); drag->setMimeData(mime);
          const bool taken = drag->exec(Qt::CopyAction) != Qt::IgnoreAction;
          if (FRemote && onDragUrlsEnd) onDragUrlsEnd(!window()->frameGeometry().contains(QCursor::pos()), taken);
          s_dragSource = nullptr;
          return true;
        }
      }
      else if (ev->type() == QEvent::DragEnter || ev->type() == QEvent::DragMove)
      {
        auto * de = static_cast<QDragMoveEvent *>(ev);
        const bool panels = s_dragSource != nullptr;      // (one drag at a time; a promise has no format of ours)
        const QString folder = dropFolder(de->position().toPoint());
        markDropFolder(folder);
        // within the panel only onto a folder (its own files used to be "imported" over themselves)
        if (panels ? (s_dragSource != this || !folder.isEmpty()) : de->mimeData()->hasUrls()) { de->acceptProposedAction(); return true; }
        de->ignore();
        return true;
      }
      else if (ev->type() == QEvent::DragLeave) markDropFolder(QString());
      else if (ev->type() == QEvent::Drop)
      {
        auto * de = static_cast<QDropEvent *>(ev);
        const QString folder = dropFolder(de->position().toPoint());
        markDropFolder(QString());
        if (s_dragSource != nullptr)
        {
          FilePanel * src = s_dragSource;
          if (src == this && folder.isEmpty()) { de->ignore(); return true; }
          // after the drag has ended: what follows may ask, and move the files the drag still shows
          const QStringList names = src->selectedItems();
          QTimer::singleShot(0, this, [this, src, names, folder] { if (onDropFiles) onDropFiles(src, names, folder); });
          de->acceptProposedAction(); return true;
        }
        if (de->mimeData()->hasUrls())   // external (Finder) -> import the local files into this panel
        {
          QStringList paths;
          for (const QUrl & u : de->mimeData()->urls()) if (u.isLocalFile()) paths << u.toLocalFile();
          if (!paths.isEmpty() && onDropExternal) { onDropExternal(this, paths, folder); de->acceptProposedAction(); return true; }
        }
      }
    }
    return false;
  }

private:
  bool sameListing(const QString & dir, const QString & label, bool remote, int session) const
  { return FPath == dir && FLabel == label && FRemote == remote && (!remote || engine::shownSessionId() == session); }
  // Over the name, wherever that is now: the list may have been read or sorted again, or scrolled. Another directory, or the file gone: given up.
  void placeRename()
  {
    if (FNameEdit == nullptr) return;
    const int row = rowOf(FNameOf), column = columnIndex(ColName);
    if (!sameListing(FNameDir, FNameLabel, FNameRemote, FNameSession) || row < 0 || column < 0 || row >= FModel->rowCount()) { endRename(false); return; }
    QRect r = FView->nameRect(FModel->index(row, column));
    if (FView->nameBelow()) r.setHeight(FView->fontMetrics().height() + 4);
    const int left = r.left(), wanted = FNameEdit->fontMetrics().horizontalAdvance(FNameEdit->text()) + 24;
    // as wide as the name, but within what is seen
    const int right = qMin(FView->viewport()->width(), qMax(r.right(), left + wanted));
    FNameEdit->setGeometry(left, r.top(), qMax(60, right - left), r.height());
  }
  NameEdit * FNameEdit = nullptr;
  QString FNameOf, FNameDir, FNameLabel; bool FNameRemote = false; int FNameSession = 0;

  // A second click, not a double one, on the name of the directory shown (as filelist.h does it in the list)
  void treeClick(QEvent * ev)
  {
    if (ev->type() == QEvent::Resize) QTimer::singleShot(0, this, [this] { placeTreeRename(); });
    if (ev->type() == QEvent::MouseButtonPress || ev->type() == QEvent::MouseButtonDblClick || ev->type() == QEvent::Wheel) { FTreeNameTimer.stop(); if (FTreeEdit != nullptr) FTreeEdit->end(true, false); }
    if (ev->type() == QEvent::MouseButtonPress || ev->type() == QEvent::MouseButtonDblClick) FTreePressed = QPersistentModelIndex();
    if (ev->type() != QEvent::MouseButtonPress && ev->type() != QEvent::MouseButtonRelease) return;
    auto * me = static_cast<QMouseEvent *>(ev);
    const QModelIndex ix = FTree->indexAt(me->position().toPoint());
    if (me->button() != Qt::LeftButton || me->modifiers() != Qt::NoModifier || !ix.isValid()) return;
    const int left = treeNameLeft(ix), x = (int)me->position().x();
    if (ev->type() == QEvent::MouseButtonPress)
    {
      if (canRenameInTree() && FTree->hasFocus() && FTreeFocusedFor.elapsed() > 750 && ix == FTree->currentIndex() && ix.data(TreePath).toString() == FPath
          && x >= left && x <= left + FTree->fontMetrics().horizontalAdvance(ix.data().toString()) + 4) FTreePressed = ix;
    }
    else if (FTreePressed.isValid() && FTreePressed == ix) FTreeNameTimer.start(QGuiApplication::styleHints()->mouseDoubleClickInterval());
  }
  int treeNameLeft(const QModelIndex & ix) const { return FTree->visualRect(ix).left() + (FTree->iconSize().isValid() ? FTree->iconSize().width() : FTree->style()->pixelMetric(QStyle::PM_SmallIconSize, nullptr, FTree)) + 5; }
  void placeTreeRename()
  {
    if (FTreeEdit == nullptr) return;
    const QRect r = FTreeEditing.isValid() && FTreeEditing.data(TreePath).toString() == FTreeEditPath ? FTree->visualRect(FTreeEditing) : QRect();
    if (r.isEmpty()) { FTreeEdit->end(false, false); return; }        // another directory, or it is not seen anymore
    // as wide as the name, within what is seen; deep in the tree its name is beyond that, and the field begins before it
    const int width = FTree->viewport()->width(), wanted = qMin(width, FTreeEdit->fontMetrics().horizontalAdvance(FTreeEdit->text()) + 24);
    FTreeEdit->setGeometry(qMax(0, qMin(treeNameLeft(FTreeEditing), width - qMin(wanted, 120))), r.top(), 0, 0);
    FTreeEdit->resize(qMin(qMax(60, wanted), width - FTreeEdit->x()), r.height());
  }
  NameEdit * FTreeEdit = nullptr;
  QPersistentModelIndex FTreeEditing, FTreePressed; QString FTreeEditPath;
  QTimer FTreeNameTimer; QElapsedTimer FTreeFocusedFor;

  // Files dropped on a directory of the tree: they are moved (from this panel) or transferred (from elsewhere) into it.
  QString treeDropTarget(const QModelIndex & ix) const
  {
    const QString to = ix.isValid() ? ix.data(TreePath).toString() : QString();
    if (to.isEmpty()) return QString();
    if (s_dragSource != this) return to;
    if (to == FPath) return QString();
    // not into one of the directories being dragged
    for (const QString & n : selectedItems()) if (const QString p = u8(engine::joinPath(s8(FPath), s8(n))); to == p || to.startsWith(p + "/")) return QString();
    return to;
  }
  bool treeDrag(QEvent * ev)
  {
    if (ev->type() != QEvent::DragEnter && ev->type() != QEvent::DragMove && ev->type() != QEvent::Drop) return false;
    auto * de = static_cast<QDropEvent *>(ev);
    const QString to = treeDropTarget(FTree->indexAt(de->position().toPoint()));
    if (to.isEmpty() || (s_dragSource == nullptr && !de->mimeData()->hasUrls())) { de->ignore(); return true; }
    if (ev->type() == QEvent::Drop)
    {
      if (FilePanel * src = s_dragSource)
      {
        const QStringList names = src->selectedItems();
        QTimer::singleShot(0, this, [this, src, names, to] { if (onDropFiles) onDropFiles(src, names, to); });
      }
      else
      {
        QStringList paths;
        for (const QUrl & u : de->mimeData()->urls()) if (u.isLocalFile()) paths << u.toLocalFile();
        if (paths.isEmpty()) { de->ignore(); return true; }
        if (onDropExternal) onDropExternal(this, paths, to);
      }
    }
    de->acceptProposedAction();
    return true;
  }
  int searchRow(const QString & text, bool skipCurrent, bool backwards) const
  {
    const int n = (int)FEntries.size();
    if (n == 0) return -1;
    const int mode = QSettings().value("panel/search", 0).toInt();
    const Qt::CaseSensitivity cs = text.toLower() == text ? Qt::CaseInsensitive : Qt::CaseSensitive;      // WinSCP: capitals are meant
    const int current = qBound(0, FView->currentIndex().row(), n - 1);
    auto next = [&](int r) { return (r + (backwards ? n - 1 : 1)) % n; };
    int row = skipCurrent ? next(current) : current;
    do
    {
      const QString name = nameAt(row);
      bool hit = mode == 0 ? name.startsWith(text, cs) : name.contains(text, cs);
      if (mode == 2) for (int c = 0; c < FModel->columnCount() && !hit; ++c) hit = FModel->item(row, c) != nullptr && FModel->item(row, c)->text().contains(text, cs);
      if (hit) return row;
      row = next(row);
    }
    while (row != current);
    return -1;
  }
  bool FSearching = false, FSearchNext = false;
  int FSearchMoves = 0;
  QString FSearch;
  void activateSelf() { if (onActivated) onActivated(); }

  // The folder at this place of the list, "" for none - nor for one of those being dragged.
  QString nameAt(int row) const { return FEntries[(size_t)row].isParent ? QString("..") : u8(FEntries[(size_t)row].name); }
  QString dropFolder(const QPoint & at) const
  {
    const int row = FView->rowAtPoint(at);
    if (row < 0 || row >= (int)FEntries.size() || !FEntries[(size_t)row].isDir) return QString();
    const QString n = nameAt(row);
    return (s_dragSource == this && selectedItems().contains(n)) ? QString() : n;
  }
  // A frame around the folder the files would go to.
  void markDropFolder(const QString & name)
  {
    if (name == FDropFolder) return;
    FDropFolder = name;
    if (FDropMark == nullptr) FDropMark = new QRubberBand(QRubberBand::Rectangle, FView->viewport());
    FDropMark->hide();
    for (int r = 0; !name.isEmpty() && r < (int)FEntries.size(); ++r)
      if (nameAt(r) == name)
      { QRect rc = FView->visualRect(FModel->index(r, 0)); if (FView->look() == FileList::Details) { rc.setLeft(0); rc.setRight(FView->viewport()->width() - 1); } FDropMark->setGeometry(rc); FDropMark->show(); }
  }
  QRubberBand * FDropMark = nullptr;
  QString FDropFolder;

  void activate(int row)
  {
    if (row < 0 || row >= static_cast<int>(FEntries.size())) return;
    const auto & e = FEntries[static_cast<size_t>(row)];
    // a link of a session that does not resolve links may be a directory: try, as WinSCP
    if (!e.isDir && !(FRemote && e.isLink && !engine::remoteResolvesLinks())) { if (onFileOpen) onFileOpen(); return; }
    if (e.isParent) { goUp(); }
    else { QString nm = u8(e.name); const QString before = FPath; navigate(u8(engine::joinPath(s8(FPath), e.name))); if (FPath != before && onEnterDir) onEnterDir(nm); }
  }

  // The Owner column: the owner alone (the group has its own column, as in WinSCP's uvOwner / uvGroup).
  static QString ownerOf(const engine::DirEntry & e) { return u8(e.ownerName.empty() ? e.owner : e.ownerName); }

  static QString columnTitle(Column c)
  {
    switch (c) { case ColName: return T("Name"); case ColSize: return T("Size"); case ColType: return T("Type");
                 case ColChanged: return T("Date modified"); case ColRights: return T("Rights"); case ColOwner: return T("Owner"); case ColGroup: return T("Group");
                 case ColExt: return T("Ext"); case ColLinkTarget: return T("Link target"); }
    return QString();
  }
  static int defaultWidth(Column c)
  {
    const int width = englishWidth(c);
    if (translate::current() == "EN") return width;
    // room for the title with its arrow, and for what WinSCP calls the kinds of files
    const QFontMetrics fm(denseFont(QApplication::font()));
    int needs = fm.horizontalAdvance(columnTitle(c)) + 26;
    if (c == ColType) for (const char * t : { TN("Parent directory"), TN("File folder"), TN("Symbolic link"), TN("Text Document") }) needs = qMax(needs, fm.horizontalAdvance(T(t)) + 14);
    return qMax(width, qMin(needs, 220));
  }
  static int englishWidth(Column c)
  {
    switch (c) { case ColName: return 180; case ColSize: return gUi.sizeFormat == UiOptions::SizeBytes ? 104 : 72; case ColType: return 118;
                 case ColChanged: return qMax(132, panelTimeWidth()); case ColRights: return 80; case ColOwner: return 66; case ColGroup: return 60;
                 case ColExt: return 50; case ColLinkTarget: return 150; }
    return 80;
  }
  // Where this panel's columns are kept: per side, as in WinSCP
  QString settingsKey() const { return QString("panel/%1/").arg(FExplorer ? "explorer" : FRemote ? "remote" : FRight ? "otherlocal" : "local"); }
  QString widthKey(Column c) const { return settingsKey() + QString("width%1").arg((int)c); }
  QString oldWidthKey(Column c) const { return QString("panel/%1/width%2").arg(FRemote ? "remote" : "local").arg((int)c); }
  std::vector<Column> columnOrder() const { std::vector<Column> v; for (int i = 0; i < (int)FColumns.size(); ++i) v.push_back(FColumns[(size_t)FView->horizontalHeader()->logicalIndex(i)]); return v; }
  void storeColumns() { QStringList out; for (Column c : columnOrder()) out << QString::number((int)c); QSettings().setValue(settingsKey() + "columns", out.join(",")); }
  // WinSCP's default columns: local = Name, Size, Type, Changed; remote = Name, Size, Changed, Rights, Owner, Group.
  void configureColumns()
  {
    FConfiguring = true;
    QSettings s;
    FColumns.clear();
    const QList<Column> all = availableColumns();
    for (const QString & x : s.value(settingsKey() + "columns").toString().split(',', Qt::SkipEmptyParts))
    { const Column c = (Column)x.toInt(); if (all.contains(c) && columnIndex(c) < 0) FColumns.push_back(c); }
    if (FColumns.empty())
      FColumns = FRemote ? std::vector<Column>{ ColName, ColSize, ColChanged, ColRights, ColOwner, ColGroup }
                         : std::vector<Column>{ ColName, ColSize, ColType, ColChanged };
    const QStringList sorted = s.value(settingsKey() + "sort").toString().split(',');
    bool number = false; const Column key = (Column)sorted.value(0).toInt(&number);
    FSortKey = number && all.contains(key) ? key : ColName;
    FSortAsc = !(number && all.contains(key)) || sorted.value(1) != "0";
    FModel->removeRows(0, FModel->rowCount());
    FModel->setColumnCount(0);                       // (the places columns were dragged to)
    FModel->setColumnCount((int)FColumns.size());
    for (int i = 0; i < (int)FColumns.size(); ++i)
    {
      FModel->setHeaderData(i, Qt::Horizontal, columnTitle(FColumns[i]));
      FView->horizontalHeader()->setSectionResizeMode(i, QHeaderView::Interactive);
      int w = s.value(widthKey(FColumns[i]), s.value(oldWidthKey(FColumns[i]), defaultWidth(FColumns[i]))).toInt();
      if (w == englishWidth(FColumns[i])) w = defaultWidth(FColumns[i]);        // never touched, and stored in English
      FView->setColumnWidth(i, qBound(30, w, 1200));
    }
    FView->setNameColumn(qMax(0, columnIndex(ColName)));
    FConfiguring = false;
  }

  // FAll -> FEntries: drop hidden files (when not shown) and the entries the filter excludes.
  void applyFilters()
  {
    FRowsKnown = false;
    FEntries.clear(); FHiddenCount = 0; FFilteredCount = 0;
    std::vector<bool> match;
    engine::matchFileMask(s8(FFilter), FAll, match);
    for (size_t i = 0; i < FAll.size(); ++i)
    {
      const engine::DirEntry & e = FAll[i];
      if (!e.isParent && !e.name.empty() && e.name[0] == '.' && !gShowHidden) { ++FHiddenCount; continue; }
      if (e.inaccessible && !gUi.showInaccessible) { ++FHiddenCount; continue; }
      if (!e.isParent && !match[i]) { ++FFilteredCount; continue; }
      FEntries.push_back(e);
    }
    FDirs = 0; FFiles = 0;
    for (const auto & e : FEntries) { if (e.isParent) continue; if (e.isDir) ++FDirs; else ++FFiles; }
    sortEntries();
    renderEntries();
  }

  //--- recent directories (per local side / per remote session label; persisted) ---
  QString recentKey() const { return FRemote ? "recent/remote/" + QString(FLabel).replace('/', '_') : QString("recent/local"); }
  void loadRecent() { FRecent = QSettings().value(recentKey()).toStringList(); }
  void addRecent(const QString & p)
  {
    std::vector<std::string> v; for (const QString & r : FRecent) v.push_back(s8(r));
    panellogic::pushRecent(v, s8(p), 15);
    QStringList out; for (const std::string & r : v) out << u8(r);
    if (out == FRecent) return;
    FRecent = out;
    QSettings().setValue(recentKey(), FRecent);
  }
  // The drop-down: the path from the root down to the current directory, then the recent directories.
  void fillDirCombo()
  {
    FDirCombo->blockSignals(true);
    FDirCombo->clear();
    if (FPath.isEmpty()) { if (FExplorer) FDirCombo->setEditText(QString()); FDirCombo->blockSignals(false); return; }
    const std::vector<panellogic::PathStep> steps = panellogic::pathHierarchy(s8(FPath));
    for (size_t i = 0; i < steps.size(); ++i)
      FDirCombo->addItem(i + 1 == steps.size() ? appIcon("opendir") : folderIcon(), QString(int(i) * 2, ' ') + u8(steps[i].label), u8(steps[i].path));
    const int current = FDirCombo->count() - 1;
    bool first = true;
    for (const QString & r : FRecent)
    {
      if (r == FPath) continue;
      if (first) { FDirCombo->insertSeparator(FDirCombo->count()); first = false; }
      FDirCombo->addItem(appIcon("back"), r, r);
    }
    FDirCombo->setCurrentIndex(current);
    if (FExplorer) FDirCombo->setEditText(addressText());
    FDirCombo->blockSignals(false);
  }
  void updateNavButtons()
  { FBackBtn->setEnabled(FHistIdx > 0); FFwdBtn->setEnabled(FHistIdx + 1 < FHistory.size()); }

  // The rows by name: looked for with every file that is transferred, among 20,000 others
  int rowOf(const QString & name) const
  {
    if (!FRowsKnown) { FRows.clear(); FRows.reserve((qsizetype)FEntries.size()); for (int r = (int)FEntries.size() - 1; r >= 0; --r) FRows.insert(u8(FEntries[(size_t)r].name), r); FRowsKnown = true; }      // (S3 can have two of a name: the first one)
    return FRows.value(name, -1);
  }
  qint64 bytesOf(const engine::DirEntry & e) const
  { return e.isDir ? FDirSizes.value(u8(e.name), 0) : (qint64)e.size; }
  mutable QHash<QString, int> FRows; mutable bool FRowsKnown = false;        // of FEntries
  mutable QSet<QString> FNames; mutable bool FNamesKnown = false;            // of FAll
  QStringList FDone;                                                         // see operationDone

  PathCaption * FCaption;
  QComboBox * FDirCombo;
  QToolButton * FBackBtn, * FFwdBtn, * FFilterBtn, * FTreeBtn, * FTransferBtn;
  QAction * FNewLinkAct = nullptr;
  FileList * FView;
  QStandardItemModel * FModel;
  QLabel * FStatus, * FStatusRight;
  QTreeView * FTree = nullptr;
  QStandardItemModel * FTreeModel = nullptr;
  bool FTreePopulating = false;
  QSplitter * FSplit = nullptr;
  QWidget * FNav1 = nullptr, * FNav2 = nullptr, * FStatusRow = nullptr;
  QList<QWidget *> FSeparators; QList<Tool> FTools, FFileTools;
  bool FExplorer = false, FStandIn = false, FOff = false, FListed = false;
  QString FPath, FLabel, FFilter;
  bool FRemote = false;
  int FTint = 0;
  QToolButton * FFindBtn = nullptr;
  bool FActive = false;
  bool FNav = false;
  bool FConfiguring = false;
  int FDirs = 0, FFiles = 0, FHiddenCount = 0, FFilteredCount = 0;
  Column FSortKey = ColName; bool FSortAsc = true;
  bool FRight = false;
  QStringList FSavedNames;
  QPoint FDragStart;
  QStringList FHistory, FRecent;
  int FHistIdx = -1;
  std::vector<Column> FColumns;
  std::vector<engine::DirEntry> FAll;       // the directory as listed
  Thumbnails * FThumbnails = nullptr;        // made when that view is chosen
  std::vector<engine::DirEntry> FEntries;   // what the panel shows (after hidden files + filter), sorted
  QHash<QString, qint64> FDirSizes;   // name -> calculated total size, for FListedPath
  QString FListedPath;
};

#endif
