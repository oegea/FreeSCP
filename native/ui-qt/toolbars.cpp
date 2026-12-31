//---------------------------------------------------------------------------
// toolbars.cpp - see toolbars.h.
//---------------------------------------------------------------------------
#include "toolbars.h"

#include <QAbstractButton>
#include <QAction>
#include <QComboBox>
#include <QCoreApplication>
#include <QEvent>
#include <QHBoxLayout>
#include <QKeyEvent>
#include <QLabel>
#include <QMenu>
#include <QMouseEvent>
#include <QSettings>
#include <QStringList>
#include <QToolBar>
#include <QToolButton>
#include <QWidget>

#include "bardock.h"
#include "translate.h"
#include "uioptions.h"

int Toolbars::iconPixels() { return gUi.toolbarSize >= 2 ? 24 : gUi.toolbarSize == 1 ? 20 : 16; }      // WinSCP: the images of 100, 125 and 150 %

Toolbars::Bar * Toolbars::bar(const QString & key)
{
  for (Bar & b : FBars) if (b.key == key) return &b;
  return nullptr;
}

void Toolbars::load()
{
  if (!FLoaded) FHidden = QSettings().value(FKey + "hiddenButtons").toStringList();
  FLoaded = true;
}

void Toolbars::define(const QString & key, const QString & caption, bool shownByDefault)
{
  load();
  FBars << Bar { key, caption, QSettings().value(FKey + key, shownByDefault).toBool() };
}

namespace {
// The dock draws what is behind the toolbars, as one line
struct NoBackground : QObject
{
  using QObject::QObject;
  bool eventFilter(QObject *, QEvent * ev) override { return ev->type() == QEvent::Paint; }
};
const int kGrip = 9, kSeparator = 7;
}

void Toolbars::addDock(BarDock * dock)
{
  FDocks << dock;
  dock->setContextMenuPolicy(Qt::CustomContextMenu);
  QObject::connect(dock, &QWidget::customContextMenuRequested, dock, [this, dock](const QPoint & at) {
    const BarDock::Cell * c = dock->cellAt(at); const Row * r = c != nullptr ? row(c->key) : nullptr;
    if (r != nullptr) { QMenu m; fillContextMenu(&m, r->widget); m.exec(dock->mapToGlobal(at)); } });
  // (what is asked for while it is being done, and what does not change anything, is not done again)
  dock->onLayout = [this, dock] { if (!FPlacing && !FStandard.isEmpty() && FNeeds.value(dock) != needs(dock)) place(dock); };
  dock->onDrag = [this](const QString & key, const QPoint & at) { drag(key, at); };
  dock->onDragEnd = [this](const QString & key, const QPoint & at, bool take) { drop(key, at, take); };
}

void Toolbars::addRow(QWidget * widget)
{
  Row r; r.widget = widget; r.stretch = qobject_cast<QToolBar *>(widget) == nullptr;
  if (auto * bar = qobject_cast<QToolBar *>(widget)) { bar->setMovable(false); bar->installEventFilter(new NoBackground(bar)); }
  FRows << r;
  widget->setCursor(Qt::ArrowCursor);              // (not that of the grip beside it)
  widget->hide();
  widget->setContextMenuPolicy(Qt::CustomContextMenu);
  QObject::connect(widget, &QWidget::customContextMenuRequested, widget, [this, widget](const QPoint & at) { QMenu m; fillContextMenu(&m, widget); m.exec(widget->mapToGlobal(at)); });
}

void Toolbars::addGroups(const QString & styleSheet)
{
  FGroupStyle = styleSheet;
  auto * w = new QWidget; auto * lay = new QHBoxLayout(w);
  // (a button with a list below it: the arrow beside the icon, not on it)
  lay->setContentsMargins(2, 1, 2, 1); lay->setSpacing(1); w->setStyleSheet(styleSheet + "QToolButton[popupMode=\"1\"] { padding-right:13px; } QToolButton::menu-button { border:none; width:11px; }");
  addRow(w);
  FRows.last().group = true; FRows.last().stretch = false;
}

void Toolbars::addItem(Item item)
{
  if (const auto * b = qobject_cast<QToolButton *>(item.widget.data())) item.text = b->toolButtonStyle() != Qt::ToolButtonIconOnly;
  if (FRows.last().group)
  {
    if (!item.bar.isEmpty() && !FRows.last().key.isEmpty() && FRows.last().key != item.bar) addGroups(FGroupStyle);
    if (item.widget) FRows.last().widget->layout()->addWidget(item.widget);
    // the list of directories takes the room there is
    if (qobject_cast<QComboBox *>(item.widget.data()) != nullptr) FRows.last().stretch = true;
  }
  if (FRows.last().key.isEmpty()) FRows.last().key = item.bar;
  FRows.last().items << item;
}

Toolbars::Row * Toolbars::row(const QString & key)
{
  for (Row & r : FRows) if (r.key == key) return &r;
  return nullptr;
}

BarDock * Toolbars::dock(const QString & name) const
{
  for (BarDock * d : FDocks) if (d->name() == name) return d;
  return nullptr;
}

QWidget * Toolbars::widgetOf(const QString & bar) const { const Row * r = row(bar); return r != nullptr ? r->widget.data() : nullptr; }

QString Toolbars::dockOf(const QWidget * widget) const
{
  for (const Row & r : FRows) if (r.widget == widget) if (const auto at = barlayout::find(FLayout, r.key); at.first >= 0) return FLayout[at.first].name;
  return QString();
}

void Toolbars::add(const QString & bar, const QString & name, const QString & caption, QAction * action)
{
  auto * row = qobject_cast<QToolBar *>(FRows.last().widget.data());
  if (row != nullptr && qobject_cast<QComboBox *>(row->widgetForAction(action)) != nullptr && row->widgetForAction(action)->sizePolicy().horizontalPolicy() == QSizePolicy::Expanding) FRows.last().stretch = true;      // (the address bar)
  addItem(Item { bar, name, caption, action, row != nullptr ? row->widgetForAction(action) : nullptr });
}

void Toolbars::add(const QString & bar, const QString & name, const QString & caption, QWidget * widget) { addItem(Item { bar, name, caption, nullptr, widget }); }

bool Toolbars::shown(const QString & key) const { const Bar * b = bar(key); return b == nullptr || b->on; }

void Toolbars::setShown(const QString & key, bool on)
{
  if (Bar * b = bar(key)) { b->on = on; QSettings().setValue(FKey + key, on); }
  apply();
}

void Toolbars::setButtonShown(const QString & bar, const QString & name, bool on)
{
  FHidden.removeAll(bar + "." + name); if (!on) FHidden << bar + "." + name;
  if (FHidden.isEmpty()) QSettings().remove(FKey + "hiddenButtons"); else QSettings().setValue(FKey + "hiddenButtons", FHidden);
  apply();
}

bool Toolbars::visible(const Item & i) const { return shown(i.bar) && buttonShown(i.bar, i.name); }

void Toolbars::setTexts(const Row & row, bool on)
{
  for (const Item & i : row.items)
    if (auto * b = qobject_cast<QToolButton *>(i.widget.data()); b != nullptr && i.text)
    {
      const QString brief = b->property("short").toString();
      if (brief.isEmpty()) { b->setToolButtonStyle(on ? Qt::ToolButtonTextBesideIcon : Qt::ToolButtonIconOnly); continue; }
      if (b->property("long").isNull()) b->setProperty("long", b->text());
      b->setText(on ? b->property("long").toString() : brief);
    }
}

// (comboBox: how narrow a drop-down list may get)
int Toolbars::widthOf(const Row & row, int comboBox)
{
  int needs = 0;
  for (const Item & i : row.items)
  {
    QWidget * w = i.widget.data();
    // (what a toolbar has no room for is hidden, too: it counts)
    if (w == nullptr || (i.action ? !i.action->isVisible() : w->isHidden())) continue;
    const int hint = qBound(w->minimumWidth(), w->sizeHint().width(), w->maximumWidth());
    needs += (qobject_cast<QComboBox *>(w) != nullptr && w->minimumWidth() <= comboBox ? qMin(comboBox, hint) : hint) + 1;
  }
  return needs + 4;
}

// The last resort in a narrow window: the buttons of a row above a panel stand closer together
namespace {
const char * const kTight = "\nQToolButton { padding: 2px 1px; }";
bool tight(const QWidget * row) { return row->styleSheet().endsWith(kTight); }
}
void Toolbars::setTight(const Row & row, bool on)
{
  if (row.widget->styleSheet().isEmpty() || tight(row.widget) == on) return;
  row.widget->setStyleSheet(on ? row.widget->styleSheet() + kTight : row.widget->styleSheet().chopped(qstrlen(kTight)));
}

// (a QToolBar knows itself what it needs, also with buttons that are not listed here)
int Toolbars::barWidth(const Row & row, int comboBox)
{
  return qobject_cast<QToolBar *>(row.widget.data()) != nullptr ? row.widget->sizeHint().width() : widthOf(row, comboBox);
}

QList<int> Toolbars::needs(const BarDock * dock) const
{
  QList<int> out { dock->width() };
  for (const barlayout::Dock & d : FLayout)
    if (d.name == dock->name())
      for (const QStringList & line : d.lines) for (const QString & key : line) if (const Row * r = row(key); r != nullptr && r->on && r->widget) out << barWidth(*r, 110);
  return out;
}

int Toolbars::narrowest(const QString & name)
{
  BarDock * of = dock(name);
  if (of == nullptr) return 0;
  int width = 0;
  const bool was = FPlacing; FPlacing = true;
  for (const barlayout::Dock & d : FLayout)
  {
    if (d.name != name) continue;
    for (const QStringList & line : d.lines)
    {
      int sum = 0, most = 0; bool together = true; std::pair<int, int> first { -1, -1 };
      for (const QString & key : line)
      {
        const Row * r = row(key); if (r == nullptr || !r->on || r->widget.isNull()) continue;
        setTexts(*r, false); setTight(*r, true);
        const int w = widthOf(*r, 60) + (qobject_cast<QToolBar *>(r->widget.data()) != nullptr ? 8 : 0) + kGrip;
        const auto at = barlayout::find(FStandard, key);
        if (first.first >= 0 && at != first) together = false;
        first = at; sum += w; most = qMax(most, w);
      }
      width = qMax(width, together ? sum : most);
    }
  }
  FPlacing = was;
  place(of);
  return width;
}

bool Toolbars::fit(const QList<Row *> & line, int width)
{
  auto sum = [&](int comboBox) { int n = 0; for (const Row * r : line) n += barWidth(*r, comboBox); return n; };
  for (const Row * r : line) setTight(*r, false);
  if (!FFits) return true;
  if (gUi.toolbarText) { for (const Row * r : line) setTexts(*r, true); if (sum(110) <= width) return true; }
  for (const Row * r : line) setTexts(*r, false);
  if (sum(60) > width) for (const Row * r : line) setTight(*r, true);
  return false;
}

void Toolbars::place(BarDock * dock)
{
  if (FPlacing) return;
  FPlacing = true;
  const int width = dock->width();
  const bool grips = !locked();
  auto between = [&](int bars) { return grips ? bars * kGrip : (bars - 1) * kSeparator; };
  QList<BarDock::Line> lines; int top = 0;
  for (const barlayout::Dock & d : FLayout)
  {
    if (d.name != dock->name()) continue;
    for (const QStringList & keys : d.lines)
    {
      QList<Row *> rest;
      for (const QString & key : keys)
        if (Row * r = row(key); r != nullptr && r->widget)
        {
          if (r->widget->parentWidget() != dock) r->widget->setParent(dock);
          r->widget->setVisible(r->on);
          if (r->on) rest << r;
        }
      while (!rest.isEmpty())
      {
        // as many as there is room for, if it has to be without their texts
        QList<Row *> line; int used = 0;
        while (!rest.isEmpty())
        {
          Row * r = rest.first();
          if (FFits) { setTexts(*r, false); setTight(*r, true); }
          used += barWidth(*r, 60);
          if (!line.isEmpty() && used + between((int)line.size() + 1) > width) break;
          line << r; rest.removeFirst();
        }
        const int room = width - between((int)line.size());
        const bool texts = fit(line, room);
        QList<int> widths; int extra = room, height = 0;
        int comboBox = 110; { int n = 0; for (const Row * r : line) n += barWidth(*r, 110); if (!texts && n > room) comboBox = 60; }
        for (const Row * r : line) { widths << barWidth(*r, comboBox); extra -= widths.last(); height = qMax(height, r->widget->sizeHint().height()); }
        if (line.size() == 1 && extra < 0) { widths[0] = room; extra = 0; }
        for (int i = 0; i < line.size() && extra > 0; ++i)
        {
          if (!line[i]->stretch) continue;
          // the list of directories of a panel has a largest width, and leaves some room beside it
          int most = extra;
          if (line[i]->group)
            for (const Item & it : line[i]->items)
              if (const auto * c = qobject_cast<QComboBox *>(it.widget.data())) most = qBound(0, c->maximumWidth() - qMin(comboBox, c->sizeHint().width()), line.size() > 1 ? extra / 2 : extra);
          widths[i] += most; extra -= most;
        }
        BarDock::Line l; int x = 0;
        for (int i = 0; i < line.size(); ++i)
        {
          BarDock::Cell c; c.key = line[i]->key;
          const int before = grips ? kGrip : i > 0 ? kSeparator : 0;
          c.rect = QRect(x, top, before + widths[i], height); if (grips) c.grip = QRect(x, top, kGrip, height);
          line[i]->widget->setGeometry(x + before, top, widths[i], height);
          x += before + widths[i]; l.cells << c;
        }
        l.rect = QRect(0, top, width, height); top += height; lines << l;
      }
    }
  }
  dock->setLines(lines);
  FNeeds[dock] = needs(dock);
  FPlacing = false;
}

void Toolbars::arrange(const QString & standard)
{
  FStandard = barlayout::parse(standard);
  FLayout = barlayout::merged(barlayout::parse(QSettings().value(FKey + "layout").toString()), FStandard);
}

void Toolbars::store()
{
  // (only what somebody has moved: else a better arrangement of a later version would never be seen)
  if (FLayout == FStandard) QSettings().remove(FKey + "layout"); else QSettings().setValue(FKey + "layout", barlayout::text(FLayout));
}

bool Toolbars::locked() const { return gUi.toolbarsLocked; }
void Toolbars::setLocked(bool on) { gUi.toolbarsLocked = on; QSettings().setValue("toolbars/locked", on); apply(); }

//--- dragging ---------------------------------------------------------------
// Where a toolbar would go that is let go here, and what shows it (in global coordinates). No dock: nowhere.
barlayout::Target Toolbars::targetAt(const QString & key, const QPoint & global, QRect * mark) const
{
  using barlayout::Target;
  Target t;
  for (const BarDock * d : FDocks)
  {
    if (!barlayout::allowed(key, d->name()) || !d->isVisible()) continue;
    // (somewhat more than the dock: one in which nothing is has no height)
    const QRect all(d->mapToGlobal(QPoint(0, 0)), d->size());
    if (!all.adjusted(0, -16, 0, 16 + (d->height() == 0 ? 8 : 0)).contains(global)) continue;
    t.dock = d->name();
    if (d->lines().isEmpty()) { if (mark) *mark = QRect(all.left(), all.top() - 2, all.width(), 4); return t; }
    const QPoint at = global - all.topLeft();
    const BarDock::Line * line = &d->lines().last();
    for (const BarDock::Line & l : d->lines()) if (at.y() <= l.rect.bottom()) { line = &l; break; }
    const QRect r = line->rect.translated(all.topLeft());
    const BarDock::Cell * cell = &line->cells.first();
    for (const BarDock::Cell & c : line->cells) if (at.x() >= c.rect.left()) cell = &c;
    t.neighbour = cell->key;
    if (at.y() < line->rect.top() + 5) { t.where = Target::Above; if (mark) *mark = QRect(r.left(), r.top() - 2, r.width(), 4); return t; }
    if (at.y() > line->rect.bottom() - 5) { t.where = Target::Below; if (mark) *mark = QRect(r.left(), r.bottom() - 1, r.width(), 4); return t; }
    const QRect c = cell->rect.translated(all.topLeft());
    t.where = global.x() < c.center().x() ? Target::Before : Target::After;
    if (mark) *mark = QRect((t.where == Target::Before ? c.left() : c.right()) - 1, c.top(), 4, c.height());
    return t;
  }
  return t;
}

void Toolbars::drag(const QString & key, const QPoint & global)
{
  QRect where; const barlayout::Target t = targetAt(key, global, &where);
  barlayout::Layout l = FLayout;
  // nothing is shown where nothing would change
  if (t.dock.isEmpty() || !barlayout::move(l, key, t)) { if (FMark) FMark->hide(); return; }
  if (FMark.isNull())
  {
    FMark = new QWidget(FDocks.first()->window()); FMark->setAttribute(Qt::WA_TransparentForMouseEvents); FMark->setObjectName("toolbarMark");
    FMark->setAutoFillBackground(true); FMark->setBackgroundRole(QPalette::Highlight);
  }
  FMark->setGeometry(QRect(FMark->parentWidget()->mapFromGlobal(where.topLeft()), where.size()));
  FMark->show(); FMark->raise();
}

void Toolbars::drop(const QString & key, const QPoint & global, bool take)
{
  if (FMark) FMark->hide();
  if (!take) return;
  const barlayout::Target t = targetAt(key, global, nullptr);
  if (t.dock.isEmpty() || !barlayout::move(FLayout, key, t)) return;
  store(); apply();
}

bool Toolbars::dragScripted(const QString & bar, const QString & how, const QString & where)
{
  const bool hold = how.startsWith("hold-"); const QString to = hold ? how.mid(5) : how;
  BarDock * from = nullptr; QRect grip, place;
  for (BarDock * d : FDocks)
  {
    if (to == "dock" && d->name() == where) place = QRect(d->mapToGlobal(QPoint(0, 0)), QSize(d->width(), 1));
    for (const BarDock::Line & l : d->lines())
      for (const BarDock::Cell & c : l.cells)
      {
        if (c.key == bar) { from = d; grip = c.grip.isEmpty() ? QRect(c.rect.topLeft(), QSize(3, c.rect.height())) : c.grip; }
        if (to != "dock" && c.key == where) place = c.rect.translated(d->mapToGlobal(QPoint(0, 0)));
      }
  }
  if (from == nullptr) return false;
  const QPoint start = from->mapToGlobal(grip.center());
  if (to == "away") place = QRect(start + QPoint(300, 400), QSize(1, 1)); else if (place.isNull()) return false;
  const QPoint end = to == "before" ? QPoint(place.left() + 1, place.center().y()) : to == "after" ? QPoint(place.right() - 1, place.center().y())
                     : to == "above" ? QPoint(place.center().x(), place.top() + 1) : to == "below" ? QPoint(place.center().x(), place.bottom() - 1) : place.center();
  auto mouse = [from](QEvent::Type type, const QPoint & at, Qt::MouseButton b, Qt::MouseButtons down) { QMouseEvent e(type, from->mapFromGlobal(at), at, b, down, Qt::NoModifier); QCoreApplication::sendEvent(from, &e); };
  mouse(QEvent::MouseButtonPress, start, Qt::LeftButton, Qt::LeftButton);
  for (int i = 1; i <= 4; ++i) mouse(QEvent::MouseMove, start + (end - start) * i / 4, Qt::NoButton, Qt::LeftButton);
  if (hold) return true;
  if (to == "escape") { QKeyEvent k(QEvent::KeyPress, Qt::Key_Escape, Qt::NoModifier); QCoreApplication::sendEvent(from->window(), &k); }
  mouse(QEvent::MouseButtonRelease, end, Qt::LeftButton, Qt::NoButton);
  return true;
}

void Toolbars::apply()
{
  const QSize size(iconPixels(), iconPixels());
  const bool placing = FPlacing; FPlacing = true;
  for (Row & row : FRows)
  {
    if (row.widget.isNull()) continue;
    auto * bar = qobject_cast<QToolBar *>(row.widget.data());
    if (bar != nullptr) bar->setIconSize(size);
    // a separator only between buttons that can be seen
    bool before = false, any = false;
    const Item * pending = nullptr;
    auto show = [](const Item & i, bool on) { if (i.action) i.action->setVisible(on); else if (i.widget) i.widget->setVisible(on); };
    for (const Item & i : row.items)
    {
      if (i.bar.isEmpty()) { show(i, false); if (before) pending = &i; continue; }
      bool on = visible(i);
      if (qobject_cast<QLabel *>(i.widget.data()) != nullptr && !gUi.toolbarText) on = false;     // WinSCP hides the labels, too
      show(i, on);
      if (auto * b = qobject_cast<QToolButton *>(i.widget.data()))
      {
        if (bar == nullptr) b->setIconSize(size);
        if (i.text && b->property("short").isNull()) b->setToolButtonStyle(gUi.toolbarText ? Qt::ToolButtonTextBesideIcon : Qt::ToolButtonIconOnly);
      }
      if (!on) continue;
      if (pending != nullptr) { show(*pending, true); pending = nullptr; }
      before = any = true;
    }
    row.on = any;
  }
  FPlacing = placing;
  if (!FStandard.isEmpty()) for (BarDock * d : FDocks) place(d);
  for (const QPointer<QAbstractButton> & b : FSized) if (b) b->setIconSize(size);
  if (onChanged) onChanged();
}

void Toolbars::fillMenu(QMenu * menu, const QStringList & bars, bool options)
{
  for (const QString & key : bars)
  {
    if (key.isEmpty()) { menu->addSeparator(); continue; }
    const Bar * b = bar(key); if (b == nullptr) continue;
    QAction * a = menu->addAction(b->caption, [this, key] { setShown(key, !shown(key)); });
    a->setCheckable(true); a->setChecked(b->on);
  }
  if (!options) return;
  menu->addSeparator();
  QAction * l = menu->addAction(T("&Lock Toolbars"), [this] { setLocked(!locked()); });
  l->setCheckable(true); l->setChecked(locked()); l->setToolTip(T("Prevents moving and (un)docking of all toolbars"));
  QAction * t = menu->addAction(T("Sho&w Selective Text Labels"), [this] { gUi.toolbarText = !gUi.toolbarText; QSettings().setValue("toolbars/text", gUi.toolbarText); apply(); });
  t->setCheckable(true); t->setChecked(gUi.toolbarText);
  QMenu * s = menu->addMenu(T("T&oolbar Icons Size"));
  static const char * const sizes[] = { TN("&Normal"), TN("&Large"), TN("&Very Large") };
  for (int i = 0; i < 3; ++i)
  {
    QAction * a = s->addAction(T(sizes[i]), [this, i] { gUi.toolbarSize = i; QSettings().setValue("toolbars/size", i); apply(); });
    a->setCheckable(true); a->setChecked(gUi.toolbarSize == i);
  }
}

void Toolbars::fillButtons(QMenu * menu, QWidget * row)
{
  for (const Row & r : FRows)
  {
    if (r.widget != row) continue;
    for (const Item & i : r.items)
    {
      if (i.bar.isEmpty()) { menu->addSeparator(); continue; }
      const auto * button = qobject_cast<QToolButton *>(i.widget.data());
      const QString caption = i.caption.isEmpty() && button != nullptr ? QString(button->text()).remove('&').remove(QChar(0x2026)) : i.caption;      // (Upload or Download, as it is now)
      if (!shown(i.bar) || caption.isEmpty()) continue;
      QAction * a = menu->addAction(QString(caption).replace("&", "&&"), [this, i] { setButtonShown(i.bar, i.name, !buttonShown(i.bar, i.name)); });
      if (button != nullptr) a->setIcon(button->icon());
      a->setCheckable(true); a->setChecked(buttonShown(i.bar, i.name));
    }
  }
}

void Toolbars::fillContextMenu(QMenu * menu, QWidget * row)
{
  QStringList bars;
  for (const Row & r : FRows) if (r.widget == row) for (const Item & i : r.items) if (!i.bar.isEmpty() && !bars.contains(i.bar)) bars << i.bar;
  // WinSCP: all the toolbars of the window, or those of the panel
  const bool panel = !bars.isEmpty() && bars.first().contains('/');
  const QString prefix = panel ? bars.first().section('/', 0, 0) + "/" : QString();
  QStringList all;
  for (const Bar & b : FBars) if (panel ? b.key.startsWith(prefix) : !b.key.contains('/')) all << b.key;
  fillMenu(menu, all);
  fillButtons(menu->addMenu(T("&Customize Toolbar")), row);
  if (moreMenu) { menu->addSeparator(); moreMenu(menu, row); }
}

QString Toolbars::describe() const
{
  QStringList out;
  for (const barlayout::Dock & d : FLayout)
    for (const QStringList & line : d.lines)
    {
      QStringList bars; bool any = false;
      for (const QString & key : line)
      {
        const Row * r = row(key); if (r == nullptr) continue;
        QStringList items;
        for (const Item & i : r->items)
        {
          const bool on = i.action ? i.action->isVisible() : i.widget && !i.widget->isHidden();
          const auto * b = qobject_cast<QToolButton *>(i.widget.data());
          if (on) items << (i.bar.isEmpty() ? QString("|") : i.name + (b != nullptr && b->toolButtonStyle() != Qt::ToolButtonIconOnly ? "+text" : "") + (b != nullptr && !b->isEnabled() ? "-" : ""));
        }
        if (r->widget && !r->widget->isHidden()) any = true;
        if (!items.isEmpty()) bars << items.join(" ");
      }
      out << QString("%1: %2").arg(any ? "shown" : "hidden", bars.join(" | "));
    }
  return QString("size=%1 text=%2\n  ").arg(iconPixels()).arg(gUi.toolbarText ? 1 : 0) + out.join("\n  ");
}

QString Toolbars::describeLayout() const
{
  QStringList seen;
  for (const BarDock * d : FDocks)
  {
    QStringList lines;
    for (const BarDock::Line & l : d->lines())
    {
      QStringList bars;
      // (cut off: not all of it is in the window)
      for (const BarDock::Cell & c : l.cells) bars << c.key + (c.rect.right() >= d->width() || widgetOf(c.key)->width() < (qobject_cast<QToolBar *>(widgetOf(c.key)) ? widgetOf(c.key)->sizeHint().width() : widthOf(*row(c.key), 60)) ? "!" : "");
      lines << bars.join(',');
    }
    seen << d->name() + "=" + lines.join(';');
  }
  return QString("%1 seen=%2 locked=%3").arg(barlayout::text(FLayout), seen.join('|')).arg(locked() ? 1 : 0);
}
