//---------------------------------------------------------------------------
// toolbars.cpp - see toolbars.h.
//---------------------------------------------------------------------------
#include "toolbars.h"

#include <QAbstractButton>
#include <QAction>
#include <QComboBox>
#include <QEvent>
#include <QLabel>
#include <QMainWindow>
#include <QMenu>
#include <QSettings>
#include <QSizePolicy>
#include <QStringList>
#include <QToolBar>
#include <QToolButton>
#include <QWidget>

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

void Toolbars::addRow(QToolBar * row)
{
  row->toggleViewAction()->setVisible(false);      // (not in the menu Qt makes for the docks)
  addRow(static_cast<QWidget *>(row));
}

namespace {
struct OnResize : QObject
{
  OnResize(QWidget * w, const std::function<void()> & f) : QObject(w), run(f) { w->installEventFilter(this); }
  bool eventFilter(QObject *, QEvent * ev) override { if (ev->type() == QEvent::Resize) run(); return false; }
  std::function<void()> run;
};
}

void Toolbars::addRow(QWidget * row)
{
  FRows << Row { row, {} };
  if (qobject_cast<QToolBar *>(row) == nullptr) row->setSizePolicy(QSizePolicy::Ignored, row->sizePolicy().verticalPolicy());      // (the window decides how wide: narrowest())
  if (qobject_cast<QToolBar *>(row) == nullptr || FFits)
    new OnResize(row, [this, row] { for (const Row & r : FRows) if (r.widget == row) fit(r); });
  row->setContextMenuPolicy(Qt::CustomContextMenu);
  QObject::connect(row, &QWidget::customContextMenuRequested, row, [this, row](const QPoint & at) { QMenu m; fillContextMenu(&m, row); m.exec(row->mapToGlobal(at)); });
}

void Toolbars::addItem(Item item)
{
  if (const auto * b = qobject_cast<QToolButton *>(item.widget.data())) item.text = b->toolButtonStyle() != Qt::ToolButtonIconOnly;
  FRows.last().items << item;
}

void Toolbars::add(const QString & bar, const QString & name, const QString & caption, QAction * action)
{
  auto * row = qobject_cast<QToolBar *>(FRows.last().widget.data());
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

int Toolbars::narrowest(const QWidget * wanted) const
{
  int width = 0;
  for (const Row & row : FRows)
  {
    const bool bar = qobject_cast<QToolBar *>(row.widget.data()) != nullptr;
    if (row.widget.isNull() || (wanted != nullptr ? row.widget != wanted : !bar)) continue;
    if (row.widget->isHidden() && !(bar && FLines.contains(qobject_cast<QToolBar *>(row.widget.data())))) continue;
    setTexts(row, false); setTight(row, true);
    width = qMax(width, widthOf(row, 60) + (bar ? 12 : 0));
    const_cast<Toolbars *>(this)->fit(row);
  }
  return width;
}

void Toolbars::fit(const Row & row)
{
  if (row.widget.isNull()) return;
  const int width = row.widget->width() - (qobject_cast<QToolBar *>(row.widget.data()) != nullptr ? 12 : 0);
  setTight(row, false);
  if (gUi.toolbarText) { setTexts(row, true); if (widthOf(row, 110) <= width) return; }
  setTexts(row, false);
  if (widthOf(row, 60) > width) setTight(row, true);
}

void Toolbars::apply()
{
  const QSize size(iconPixels(), iconPixels());
  QList<QToolBar *> lines;
  for (const Row & row : FRows)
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
    if (bar == nullptr || FFits) fit(row);
    if (bar == nullptr) row.widget->setVisible(any); else if (any) lines << bar;
  }
  // The rows of the main window, one below the other. Only those shown are in it: a hidden one still counts as a line for the style.
  if (lines != FLines || !FPlaced)
  {
    FLines = lines; FPlaced = true;
    for (const Row & row : FRows)
      if (auto * bar = qobject_cast<QToolBar *>(row.widget.data()))
        if (auto * window = qobject_cast<QMainWindow *>(bar->parentWidget())) { window->removeToolBarBreak(bar); window->removeToolBar(bar); }
    for (QToolBar * bar : lines)
      if (auto * window = qobject_cast<QMainWindow *>(bar->parentWidget()))
      { if (bar != lines.first()) window->addToolBarBreak(); window->addToolBar(bar); bar->show(); }
  }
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
  for (const Row & r : FRows)
  {
    QStringList row;
    for (const Item & i : r.items)
    {
      const bool on = i.action ? i.action->isVisible() : i.widget && !i.widget->isHidden();
      const auto * b = qobject_cast<QToolButton *>(i.widget.data());
      if (on) row << (i.bar.isEmpty() ? QString("|") : i.name + (b != nullptr && b->toolButtonStyle() != Qt::ToolButtonIconOnly ? "+text" : "") + (b != nullptr && !b->isEnabled() ? "-" : ""));
    }
    out << QString("%1: %2").arg(r.widget && !r.widget->isHidden() ? "shown" : "hidden", row.join(" "));
  }
  return QString("size=%1 text=%2\n  ").arg(iconPixels()).arg(gUi.toolbarText ? 1 : 0) + out.join("\n  ");
}
