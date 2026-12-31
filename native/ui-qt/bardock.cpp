//---------------------------------------------------------------------------
// bardock.cpp - see bardock.h.
//---------------------------------------------------------------------------
#include "bardock.h"

#include <QApplication>
#include <QKeyEvent>
#include <QMouseEvent>
#include <QPainter>
#include <QStyle>
#include <QStyleOptionToolBar>

BarDock::BarDock(const QString & name, bool framed, QWidget * parent) : QWidget(parent), FName(name), FFramed(framed)
{
  setObjectName("dock-" + name);
  setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Fixed);
  setMouseTracking(true);
  setFixedHeight(0);
}

void BarDock::setLines(const QList<Line> & lines)
{
  FLines = lines;
  FHeight = lines.isEmpty() ? 0 : lines.last().rect.bottom() + 1;
  if (height() != FHeight || minimumHeight() != FHeight) { setFixedHeight(FHeight); updateGeometry(); }
  update();
}

const BarDock::Cell * BarDock::cellAt(const QPoint & at) const
{
  for (const Line & l : FLines)
  {
    if (at.y() > l.rect.bottom() && &l != &FLines.last()) continue;
    const Cell * found = nullptr;
    for (const Cell & c : l.cells) if (found == nullptr || at.x() >= c.rect.left()) found = &c;
    return found;
  }
  return nullptr;
}

bool BarDock::event(QEvent * ev)
{
  if (ev->type() == QEvent::LayoutRequest && onLayout) onLayout();
  return QWidget::event(ev);
}

void BarDock::resizeEvent(QResizeEvent * ev) { QWidget::resizeEvent(ev); if (ev->size().width() != ev->oldSize().width() && onLayout) onLayout(); }

void BarDock::paintEvent(QPaintEvent *)
{
  QPainter p(this);
  if (FFramed)
    for (int i = 0; i < FLines.size(); ++i)
    {
      QStyleOptionToolBar o; o.initFrom(this); o.rect = FLines[i].rect; o.state |= QStyle::State_Horizontal; o.toolBarArea = Qt::TopToolBarArea;
      o.positionWithinLine = QStyleOptionToolBar::OnlyOne;
      o.positionOfLine = FLines.size() == 1 ? QStyleOptionToolBar::OnlyOne : i == 0 ? QStyleOptionToolBar::Beginning : i + 1 == FLines.size() ? QStyleOptionToolBar::End : QStyleOptionToolBar::Middle;
      style()->drawControl(QStyle::CE_ToolBar, &o, &p, this);
    }
  const QColor dark = palette().color(QPalette::Mid), dots = palette().color(QPalette::Disabled, QPalette::WindowText);
  for (const Line & l : FLines)
    for (const Cell & c : l.cells)
    {
      const int middle = l.rect.center().y();
      if (!c.grip.isEmpty()) { for (int y = -6; y <= 6; y += 3) for (int x = 0; x <= 2; x += 2) p.fillRect(QRect(c.grip.left() + 3 + x, middle + y, 1, 1), dots); }
      else if (c.rect.left() > l.cells.first().rect.left()) { p.setPen(dark); p.drawLine(c.rect.left() + 3, middle - 8, c.rect.left() + 3, middle + 8); }
    }
}

void BarDock::mousePressEvent(QMouseEvent * ev)
{
  FPressed.clear();
  if (ev->button() != Qt::LeftButton) { QWidget::mousePressEvent(ev); return; }
  if (const Cell * c = cellAt(ev->position().toPoint()); c != nullptr && c->grip.contains(ev->position().toPoint())) { FPressed = c->key; FPressedAt = ev->globalPosition().toPoint(); }
}

void BarDock::mouseMoveEvent(QMouseEvent * ev)
{
  const QPoint at = ev->position().toPoint(), global = ev->globalPosition().toPoint();
  if (FPressed.isEmpty())
  {
    const Cell * c = cellAt(at);
    if (c != nullptr && c->grip.contains(at)) setCursor(Qt::SizeAllCursor); else unsetCursor();
    return;
  }
  // (the button was let go where this window did not hear of it)
  if (!(ev->buttons() & Qt::LeftButton)) { endDrag(global, false); return; }
  if (!FDragging && (global - FPressedAt).manhattanLength() < QApplication::startDragDistance()) return;
  if (!FDragging) { FDragging = true; setCursor(Qt::SizeAllCursor); qApp->installEventFilter(this); }
  if (onDrag) onDrag(FPressed, global);
}

void BarDock::mouseReleaseEvent(QMouseEvent * ev) { if (ev->button() == Qt::LeftButton) endDrag(ev->globalPosition().toPoint(), true); }

void BarDock::endDrag(const QPoint & global, bool drop)
{
  const QString key = FPressed; const bool was = FDragging;
  FPressed.clear(); FDragging = false; unsetCursor();
  if (!was) return;
  qApp->removeEventFilter(this);
  if (onDragEnd) onDragEnd(key, global, drop);
}

// While a toolbar is dragged Escape leaves it where it was, and does nothing else.
bool BarDock::eventFilter(QObject *, QEvent * ev)
{
  if (ev->type() != QEvent::ShortcutOverride && ev->type() != QEvent::KeyPress) return false;
  if (static_cast<QKeyEvent *>(ev)->key() != Qt::Key_Escape) return false;
  // (the key itself comes after the question whether it is a shortcut)
  ev->accept();
  if (ev->type() == QEvent::KeyPress) endDrag(QCursor::pos(), false);
  return true;
}
