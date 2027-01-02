//---------------------------------------------------------------------------
// filelist.h - the list of a file panel: what is focused and what is marked, by keyboard and mouse, as in WinSCP
// (source/packages/my/NortonLikeListView.pas).
//
//   Commander (WinSCP's nlKeyboard, "Explorer-style selection: Mouse only"): the arrows, Home, End and the Page keys move the focus and
//   leave the marks alone; Insert and Space mark the focused file, Shift marks what it passes. A click marks one file, as in Explorer -
//   and that mark, made by the way, is taken back by the next arrow key.
//   Explorer (nlOff, "Mouse and Keyboard"): the marks follow the focus, as in Windows' Explorer.
//
// ".." is focused like the others and never marked. Marked = the row in the color of the selection (gray in the panel that is not
// active); focused = a frame around the row.
//---------------------------------------------------------------------------
#ifndef WINSCP_UIQT_FILELIST_H
#define WINSCP_UIQT_FILELIST_H

#include <QElapsedTimer>
#include <QFocusEvent>
#include <QGuiApplication>
#include <QItemSelectionModel>
#include <QKeyEvent>
#include <QMouseEvent>
#include <QPainter>
#include <QScrollBar>
#include <QStyleHints>
#include <QStyledItemDelegate>
#include <QHeaderView>
#include <QTableView>
#include <QTextLayout>
#include <QTimer>
#include <QWheelEvent>
#include <algorithm>
#include <functional>
#include <vector>
#include "tilelayout.h"

class FileList : public QTableView
{
public:
  std::function<void()> onMarks;             // the marks have changed
  std::function<bool(const QPoint &)> onName;         // is this the name of a file (in the viewport)?
  std::function<void(int row)> onNameClicked;         // a second click, not a double one, on the name of the only marked file (Windows: rename it)

  explicit FileList(QWidget * parent = nullptr) : QTableView(parent)
  {
    setSelectionBehavior(QAbstractItemView::SelectRows);
    setSelectionMode(QAbstractItemView::ExtendedSelection);
    setItemDelegate(new Cell(this));
    FScroller.setInterval(50);
    QObject::connect(&FScroller, &QTimer::timeout, this, [this] { band(viewport()->mapFromGlobal(QCursor::pos())); });
    FNameTimer.setSingleShot(true);
    QObject::connect(&FNameTimer, &QTimer::timeout, this, [this] { if (hasFocus() && FNameRow == currentIndex().row() && marked(FNameRow) && markedCount() == 1 && onNameClicked) onNameClicked(FNameRow); });
    FFocusedFor.start();
  }
  void setModel(QAbstractItemModel * m) override
  {
    QTableView::setModel(m);
    QObject::connect(selectionModel(), &QItemSelectionModel::selectionChanged, this, [this] { if (FHeld == 0 && onMarks) onMarks(); });
  }
  //--- the views of WinSCP's Explorer interface. All but the details show names only, in tiles (tilelayout.h); what is focused and marked stays the same ---
  enum Look { LargeIcons, SmallIcons, List, Details, Thumbnails };      // (the numbers are in the settings)
  std::function<QImage(int row, int side)> onPicture;      // Thumbnails: of this file, null if there is none (yet)
  Look look() const { return FLook; }
  bool nameBelow() const { return FLook == LargeIcons || FLook == Thumbnails; }
  void setLook(Look l)
  {
    if (l == FLook) return;
    FLook = l;
    horizontalHeader()->setVisible(l == Details);
    setVerticalScrollBarPolicy(l == List ? Qt::ScrollBarAlwaysOff : Qt::ScrollBarAsNeeded);
    setHorizontalScrollBarPolicy(l == LargeIcons || l == SmallIcons || l == Thumbnails ? Qt::ScrollBarAlwaysOff : Qt::ScrollBarAsNeeded);
    FWidest = -1; horizontalScrollBar()->setValue(0); verticalScrollBar()->setValue(0);
    scheduleDelayedItemsLayout(); viewport()->update();
    if (currentIndex().isValid()) QTimer::singleShot(0, this, [this] { scrollTo(currentIndex()); });
  }
  void contentsChanged() { if (FLook != Details) { FWidest = -1; updateGeometries(); viewport()->update(); } }       // other names
  void setNameColumn(int column) { FNameColumn = column; }
  // where the name stands in the tile or the cell of this index
  QRect nameRect(const QModelIndex & ix) const
  {
    const QRect r = visualRect(ix);
    return nameBelow() ? QRect(r.left() + 2, r.top() + picture() + 8, r.width() - 4, r.height() - picture() - 8) : r.adjusted(iconSize().width() + 5, 0, 0, 0);
  }
  int rowAtPoint(const QPoint & p) const
  {
    if (FLook == Details) return rowAt(p.y());
    return tiles().at(p.x() + horizontalScrollBar()->value(), p.y() + verticalScrollBar()->value());
  }
  QRect visualRect(const QModelIndex & ix) const override { return FLook == Details || !ix.isValid() ? QTableView::visualRect(ix) : tileRect(ix.row()); }
  QModelIndex indexAt(const QPoint & p) const override
  {
    if (FLook == Details) return QTableView::indexAt(p);
    const int row = rowAtPoint(p); return row < 0 ? QModelIndex() : model()->index(row, FNameColumn);
  }
  void scrollTo(const QModelIndex & ix, ScrollHint hint = EnsureVisible) override
  {
    if (FLook == Details) { QTableView::scrollTo(ix, hint); return; }
    if (!ix.isValid()) return;
    updateGeometries();
    const QRect r = tileRect(ix.row());
    const auto into = [hint](QScrollBar * bar, int from, int to, int seen) {
      if (hint == PositionAtCenter) bar->setValue(bar->value() + (from + to - seen) / 2);
      else if (from < 0 || to - from >= seen) bar->setValue(bar->value() + from);
      else if (to > seen) bar->setValue(bar->value() + to - seen); };
    if (FLook == List) into(horizontalScrollBar(), r.left(), r.right() + 1, viewport()->width()); else into(verticalScrollBar(), r.top(), r.bottom() + 1, viewport()->height());
  }

  void setExplorerStyle(bool on) { FExplorer = on; }
  bool explorerStyle() const { return FExplorer; }
  void setParentRow(bool on) { FFirst = on ? 1 : 0; }          // row 0 is ".."
  void setActive(bool on) { if (on == FActive) return; FActive = on; viewport()->update(); }

  //--- marks ---
  bool marked(int row) const { return selectionModel()->isRowSelected(row, QModelIndex()); }
  int markedCount() const { int n = 0; for (const QItemSelectionRange & r : selectionModel()->selection()) if (r.left() == 0) n += r.height(); return n; }
  std::vector<char> marks() const
  {
    std::vector<char> m((size_t)model()->rowCount(), 0);
    for (const QItemSelectionRange & r : selectionModel()->selection()) for (int i = r.top(); i <= r.bottom(); ++i) m[(size_t)i] = 1;
    return m;
  }
  // Exactly these. In one go: marking 20,000 rows one after the other took half a minute.
  void setMarks(const std::vector<char> & m) { setMarks(selectionOf(m), false); }
  void clearMarks() { if (selectionModel()->hasSelection()) setMarks(QItemSelection(), false); }
  void markOnly(int row) { setMarks(rows(row, row), false); }
  void toggle(int row)
  {
    if (row < FFirst || row >= model()->rowCount()) return;
    FImplicit = false;
    selectionModel()->select(rows(row, row), QItemSelectionModel::Toggle);
  }
  // Insert, "Select/Unselect"
  void toggleFocused(bool advance) { const int row = currentIndex().row(); toggle(row); if (advance && row + 1 < model()->rowCount()) moveTo(row + 1, Qt::NoModifier); }

  //--- focus ---
  // Without the user: the marks stay (Explorer: they go with the focus)
  void focusRow(int row, ScrollHint hint = EnsureVisible)
  {
    if (row < 0 || row >= model()->rowCount()) return;
    FAnchor = row;
    selectionModel()->setCurrentIndex(model()->index(row, 0), QItemSelectionModel::NoUpdate);
    if (FExplorer) markOnly(row);
    scrollTo(model()->index(row, 0), hint);
  }
  // The rows were made anew: these marks and this focus belong to them
  void restore(const std::vector<char> & m, int row)
  {
    const bool implicit = FImplicit;
    setMarks(selectionOf(m), implicit);
    if (row >= 0 && row < model()->rowCount()) { FAnchor = row; selectionModel()->setCurrentIndex(model()->index(row, 0), QItemSelectionModel::NoUpdate); }
  }
  void startAt(int row) { FImplicit = false; FAnchor = row; selectionModel()->setCurrentIndex(model()->index(row, 0), QItemSelectionModel::NoUpdate); }
  // Can what the mouse has pressed on be dragged? (Else the mouse marks what it passes.)
  bool pressedFile() const { return FPressed >= FFirst && !FBanding; }
  void dragStarted() { FPending = Nothing; forgetName(); }          // no click anymore
  void forgetName() { FNameRow = -1; FNameTimer.stop(); }

protected:
  void currentChanged(const QModelIndex & now, const QModelIndex & before) override
  { QTableView::currentChanged(now, before); updateRow(before.row()); updateRow(now.row()); forgetName(); }
  void focusInEvent(QFocusEvent * ev) override { FFocusedFor.start(); QTableView::focusInEvent(ev); }
  void focusOutEvent(QFocusEvent * ev) override { forgetName(); QTableView::focusOutEvent(ev); }
  void wheelEvent(QWheelEvent * ev) override
  {
    forgetName();
    // (the list has nothing above or below: the wheel goes sideways)
    if (FLook == List && ev->angleDelta().x() == 0) { horizontalScrollBar()->setValue(horizontalScrollBar()->value() - (ev->pixelDelta().isNull() ? ev->angleDelta().y() : ev->pixelDelta().y())); ev->accept(); return; }
    QTableView::wheelEvent(ev);
  }
  void updateGeometries() override
  {
    if (FLook == Details) { QTableView::updateGeometries(); return; }
    // (not the table's own: it sets the scroll bars for its rows first, and cut the position off - the list jumped at every click)
    QAbstractItemView::updateGeometries();
    if (!viewportMargins().isNull()) setViewportMargins(0, 0, 0, 0);       // where the header was
    const TileLayout t = tiles();
    const auto range = [](QScrollBar * bar, int whole, int seen, int step) { bar->setRange(0, qMax(0, whole - seen)); bar->setPageStep(seen); bar->setSingleStep(step); };
    range(verticalScrollBar(), t.contentHeight(), viewport()->height(), t.height); range(horizontalScrollBar(), t.contentWidth(), viewport()->width(), t.width);
  }
  void scrollContentsBy(int dx, int dy) override { if (FLook == Details) QTableView::scrollContentsBy(dx, dy); else viewport()->update(); }
  // What is painted again when the marks change: the table would think of its rows
  QRegion visualRegionForSelection(const QItemSelection & s) const override
  {
    if (FLook == Details) return QTableView::visualRegionForSelection(s);
    const TileLayout t = tiles(); const int n = t.perLine(), first = (t.downwards ? horizontalScrollBar()->value() / t.width : verticalScrollBar()->value() / t.height) * n, last = first + t.page() + 2 * n;
    QRegion region;
    for (const QItemSelectionRange & x : s) for (int i = qMax(first, x.top()); i <= qMin(last, x.bottom()); ++i) region += tileRect(i);
    return region;
  }
  void rowsInserted(const QModelIndex & parent, int first, int last) override { FWidest = -1; QTableView::rowsInserted(parent, first, last); }

  void keyPressEvent(QKeyEvent * ev) override
  {
    forgetName();
    const int n = model()->rowCount(), row = qBound(0, currentIndex().row(), qMax(0, n - 1));
    const Qt::KeyboardModifiers mods = ev->modifiers() & (Qt::ShiftModifier | Qt::ControlModifier);
    if (n == 0 || (ev->modifiers() & (Qt::AltModifier | Qt::MetaModifier))) { ev->ignore(); return; }
    int to = -1;
    switch (ev->key())
    {
      case Qt::Key_Up: to = FLook == Details ? row - 1 : tiles().moved(row, 0, -1); break;
      case Qt::Key_Down: to = FLook == Details ? row + 1 : tiles().moved(row, 0, 1); break;
      case Qt::Key_Home: to = 0; break;
      case Qt::Key_End: to = n - 1; break;
      case Qt::Key_PageUp: case Qt::Key_PageDown:
      {
        if (FLook != Details) { to = row + (ev->key() == Qt::Key_PageDown ? 1 : -1) * tiles().page(); break; }
        // to the edge of what is seen first, then a page further (as Windows' lists)
        const int height = viewport()->height();
        int top = qMax(0, rowAt(0)), bottom = rowAt(height - 1); if (bottom < 0) bottom = n - 1;
        if (bottom > top && rowViewportPosition(bottom) + rowHeight(bottom) > height) --bottom;
        const int page = qMax(1, bottom - top);
        to = ev->key() == Qt::Key_PageDown ? (row < bottom ? bottom : row + page) : (row > top ? top : row - page);
        break;
      }
      case Qt::Key_Left: case Qt::Key_Right:
        if (FLook != Details) { to = tiles().moved(row, ev->key() == Qt::Key_Left ? -1 : 1, 0); break; }
        if (horizontalScrollBar()->maximum() > 0)
        { horizontalScrollBar()->setValue(horizontalScrollBar()->value() + (ev->key() == Qt::Key_Left ? -40 : 40)); return; }
        if (FExplorer) return;
        to = ev->key() == Qt::Key_Left ? 0 : n - 1; break;
      case Qt::Key_Space:
        if (!FExplorer || (mods & Qt::ControlModifier)) toggle(row);
        else if (!marked(row) && row >= FFirst) markOnly(row);
        return;
      default: ev->ignore(); return;
    }
    moveTo(qBound(0, to, n - 1), mods);
  }

  void mousePressEvent(QMouseEvent * ev) override
  {
    if (ev->button() != Qt::LeftButton && ev->button() != Qt::RightButton) { ev->ignore(); return; }
    const bool left = ev->button() == Qt::LeftButton, ctrl = left && (ev->modifiers() & Qt::ControlModifier), shift = left && (ev->modifiers() & Qt::ShiftModifier);
    const int row = rowAtPoint(ev->position().toPoint());
    // (not the click that brings the keyboard to the list: WinSCP waits 750 ms, too)
    const bool again = left && !ctrl && !shift && !(ev->modifiers() & (Qt::AltModifier | Qt::MetaModifier)) && row >= FFirst && row == currentIndex().row() && marked(row) && markedCount() == 1 && FFocusedFor.elapsed() > 750
                       && onName && onName(ev->position().toPoint());
    forgetName(); if (again) FNameRow = row;
    FPressed = row; FPending = Nothing; FBanding = false;
    if (row >= 0) selectionModel()->setCurrentIndex(model()->index(row, 0), QItemSelectionModel::NoUpdate);
    if (shift && row >= 0)
    {
      if (ctrl) selectionModel()->select(rows(FAnchor, row), QItemSelectionModel::Select); else setMarks(rows(FAnchor, row), false);
      FImplicit = false; return;
    }
    if (row >= 0) FAnchor = row;
    if (row < FFirst)                           // beside the files: what the mouse passes now is marked
    {
      if (!ctrl && !shift) setMarks(QItemSelection(), true);
      if (left) { FBanding = true; FBandFrom = row < 0 ? bandRow(ev->position().toPoint()) : row; FBandKept = marks(); }
      return;
    }
    // (on a marked file nothing changes before the button is up again: it may be the beginning of a drag)
    if (ctrl) { if (marked(row)) FPending = Unmark; else toggle(row); return; }
    if (marked(row)) { if (left) FPending = OnlyThis; return; }
    setMarks(rows(row, row), true);
  }
  void mouseMoveEvent(QMouseEvent * ev) override { if (FBanding && (ev->buttons() & Qt::LeftButton)) band(ev->position().toPoint()); }
  void mouseReleaseEvent(QMouseEvent * ev) override
  {
    if (ev->button() != Qt::LeftButton) return;
    FScroller.stop(); FBanding = false;
    if (FNameRow >= 0 && FNameRow == rowAtPoint(ev->position().toPoint())) FNameTimer.start(QGuiApplication::styleHints()->mouseDoubleClickInterval()); else forgetName();
    const Pending what = FPending; FPending = Nothing;
    if (what == OnlyThis) setMarks(rows(FPressed, FPressed), true); else if (what == Unmark) toggle(FPressed);
  }
  void mouseDoubleClickEvent(QMouseEvent * ev) override
  {
    forgetName();
    const QModelIndex at = indexAt(ev->position().toPoint());
    if (ev->button() != Qt::LeftButton || !at.isValid() || at.row() != FPressed || (ev->modifiers() & (Qt::ControlModifier | Qt::ShiftModifier))) { mousePressEvent(ev); return; }
    emit doubleClicked(at);
  }

  void initViewItemOption(QStyleOptionViewItem * o) const override
  {
    QTableView::initViewItemOption(o);
    if (FActive) return;
    const QColor base = palette().color(QPalette::Base), text = palette().color(QPalette::Text);
    o->palette.setColor(QPalette::Highlight, blend(base, text, 0.24)); o->palette.setColor(QPalette::HighlightedText, text);
  }
  void paintEvent(QPaintEvent * ev) override
  {
    if (FLook == Details) QTableView::paintEvent(ev); else paintTiles(ev);
    const int row = currentIndex().row(); if (row < 0) return;
    QPainter p(viewport());
    const QColor base = palette().color(QPalette::Base), text = palette().color(QPalette::Text), mark = palette().color(QPalette::Active, QPalette::Highlight);
    const bool on = marked(row);
    // on a marked row the frame has to be told from the color of the row
    p.setPen(FActive ? (on ? palette().color(QPalette::Active, QPalette::HighlightedText) : blend(mark, text, 0.3)) : blend(base, text, on ? 0.8 : 0.45));
    const QRect r = rowRect(row);
    p.drawRect(on ? r.adjusted(1, 1, -2, -2) : r.adjusted(0, 0, -1, -1));
  }

private:
  // Qt's own frame is around one cell only
  struct Cell : QStyledItemDelegate
  {
    using QStyledItemDelegate::QStyledItemDelegate;
    void initStyleOption(QStyleOptionViewItem * o, const QModelIndex & ix) const override { QStyledItemDelegate::initStyleOption(o, ix); o->state &= ~QStyle::State_HasFocus; }
  };
  static QColor blend(const QColor & a, const QColor & b, double part)
  { return QColor::fromRgbF(float(a.redF() * (1 - part) + b.redF() * part), float(a.greenF() * (1 - part) + b.greenF() * part), float(a.blueF() * (1 - part) + b.blueF() * part)); }
  QRect rowRect(int row) const { return FLook != Details ? tileRect(row) : QRect(0, rowViewportPosition(row), viewport()->width(), rowHeight(row)); }
  void updateRow(int row) { if (row >= 0 && row < model()->rowCount()) viewport()->update(rowRect(row)); }
  static constexpr int kLargeIcon = 32, kThumbnail = 96;
  int picture() const { return FLook == Thumbnails ? kThumbnail : kLargeIcon; }
  TileLayout tiles() const
  {
    const QFontMetrics fm = fontMetrics(); const int line = verticalHeader()->defaultSectionSize();
    TileLayout t; t.viewWidth = viewport()->width(); t.viewHeight = viewport()->height(); t.count = model() ? model()->rowCount() : 0;
    if (nameBelow()) { t.width = qMax(picture() + (FLook == Thumbnails ? 24 : 64), fm.averageCharWidth() * 15); t.height = picture() + 2 * fm.height() + 14; return t; }
    t.downwards = FLook == List; t.height = line;
    // as wide as the longest name, within reason: a longer one is shortened in the middle, as the details do it
    if (FWidest < 0) { FWidest = 0; for (int i = 0; i < t.count; ++i) FWidest = qMax(FWidest, fm.horizontalAdvance(model()->index(i, FNameColumn).data().toString())); }
    t.width = qBound(fm.averageCharWidth() * 14, FWidest, fm.averageCharWidth() * (FLook == SmallIcons ? 26 : 45)) + iconSize().width() + 18;
    return t;
  }
  QRect tileRect(int row) const
  { const TileLayout t = tiles(); const TileLayout::Point p = t.place(row); return QRect(p.x - horizontalScrollBar()->value(), p.y - verticalScrollBar()->value(), t.width, t.height); }
  void paintTiles(QPaintEvent * ev)
  {
    QPainter p(viewport());
    const TileLayout t = tiles(); const int dx = horizontalScrollBar()->value(), dy = verticalScrollBar()->value(), n = t.perLine();
    const int from = t.downwards ? dx / t.width * n : dy / t.height * n, to = qMin(t.count, from + t.page() + 2 * n);
    for (int row = from; row < to; ++row)
    {
      const TileLayout::Point at = t.place(row);
      QStyleOptionViewItem o; initViewItemOption(&o);
      o.rect = QRect(at.x - dx, at.y - dy, t.width, t.height);
      if (!o.rect.intersects(ev->rect())) continue;
      if (marked(row)) o.state |= QStyle::State_Selected;
      const QModelIndex ix = model()->index(row, FNameColumn);
      if (nameBelow()) paintLarge(p, o, ix); else itemDelegateForIndex(ix)->paint(&p, o, ix);
    }
  }
  // The icon, and the name below it in two lines at the most (Qt's delegate writes as many as there are, into the next tile)
  void paintLarge(QPainter & p, const QStyleOptionViewItem & o, const QModelIndex & ix) const
  {
    const bool on = o.state & QStyle::State_Selected;
    if (on) p.fillRect(o.rect, o.palette.brush(QPalette::Active, QPalette::Highlight));
    const QRect at(o.rect.center().x() - picture() / 2, o.rect.top() + 5, picture(), picture());
    QImage seen; if (FLook == Thumbnails && onPicture) seen = onPicture(ix.row(), qRound(picture() * devicePixelRatioF()));
    if (!seen.isNull())
    {
      const QSize size = (QSizeF(seen.size()) / devicePixelRatioF()).toSize().expandedTo(QSize(1, 1));
      p.drawImage(QRect(at.center() - QPoint(size.width() / 2, size.height() / 2), size), seen);
    }
    else
    {
      const int icon = qMin(picture(), 48); const QRect in(at.center().x() - icon / 2, at.center().y() - icon / 2, icon, icon);
      ix.data(Qt::DecorationRole).value<QIcon>().paint(&p, FLook == Thumbnails ? in : at, Qt::AlignCenter, on ? QIcon::Selected : QIcon::Normal);
    }
    const QRect r = nameRect(ix); const QString text = ix.data().toString();
    const QVariant own = ix.data(Qt::ForegroundRole);
    p.setPen(on ? o.palette.color(QPalette::Active, QPalette::HighlightedText) : own.canConvert<QBrush>() ? own.value<QBrush>().color() : o.palette.color(QPalette::Text));
    p.setFont(o.font);
    QTextLayout l(text, o.font); QTextOption how(Qt::AlignHCenter); how.setWrapMode(QTextOption::WrapAtWordBoundaryOrAnywhere); l.setTextOption(how);
    l.beginLayout(); QTextLine first = l.createLine(); if (first.isValid()) first.setLineWidth(r.width()); l.endLayout();
    const int split = first.isValid() ? first.textLength() : (int)text.size(), line = fontMetrics().height();
    p.drawText(QRect(r.left(), r.top(), r.width(), line), Qt::AlignHCenter | Qt::AlignTop | Qt::TextSingleLine, text.left(split));
    if (split < text.size()) p.drawText(QRect(r.left(), r.top() + line, r.width(), line), Qt::AlignHCenter | Qt::AlignTop | Qt::TextSingleLine, fontMetrics().elidedText(text.mid(split), Qt::ElideMiddle, r.width()));
  }
  // For marking with the mouse from or to a place beside the files. In the details that is below the last one.
  int bandRow(const QPoint & at) const
  { return FLook == Details ? model()->rowCount() : tiles().upTo(at.x() + horizontalScrollBar()->value(), at.y() + verticalScrollBar()->value()); }
  QItemSelection rows(int a, int b) const
  {
    if (a > b) std::swap(a, b);
    a = qMax(a, FFirst); b = qMin(b, model()->rowCount() - 1);
    return a > b ? QItemSelection() : QItemSelection(model()->index(a, 0), model()->index(b, model()->columnCount() - 1));
  }
  QItemSelection selectionOf(const std::vector<char> & m) const
  {
    QItemSelection s; const int n = qMin((int)m.size(), model()->rowCount()), last = model()->columnCount() - 1;
    for (int i = FFirst; i < n; ++i)
    {
      if (!m[(size_t)i]) continue;
      int to = i; while (to + 1 < n && m[(size_t)to + 1]) ++to;
      s.append(QItemSelectionRange(model()->index(i, 0), model()->index(to, last)));
      i = to;
    }
    return s;
  }
  // implicit: made by a click, not one by one
  void setMarks(const QItemSelection & s, bool implicit)
  {
    FImplicit = implicit;
    if (s.isEmpty() && !selectionModel()->hasSelection()) return;
    // (first without any: Qt compares every range with every other one to find out what has changed)
    ++FHeld; selectionModel()->clearSelection(); if (!s.isEmpty()) selectionModel()->select(s, QItemSelectionModel::Select); --FHeld;
    if (onMarks) onMarks();
  }
  void moveTo(int row, Qt::KeyboardModifiers mods)
  {
    if (mods & Qt::ShiftModifier)
    {
      const int from = qBound(0, FAnchor, model()->rowCount() - 1);
      if (FExplorer || FImplicit) setMarks(rows(from, row), false); else selectionModel()->select(rows(from, row), QItemSelectionModel::Select);
    }
    else if (!(mods & Qt::ControlModifier))
    {
      FAnchor = row;
      if (FExplorer) markOnly(row); else if (FImplicit) clearMarks();
    }
    selectionModel()->setCurrentIndex(model()->index(row, 0), QItemSelectionModel::NoUpdate);
    scrollTo(model()->index(row, 0));
  }
  void band(const QPoint & at)
  {
    const int n = model()->rowCount(), height = viewport()->height();
    if (!FBanding || n == 0) { FScroller.stop(); return; }
    int row = FLook != Details ? bandRow(at) : at.y() < 0 ? qMax(0, rowAt(0) - 1) : rowAt(qMin(at.y(), height - 1)); if (row < 0) row = FLook != Details ? 0 : n;
    if (FLook == List && (at.x() < 0 || at.x() >= viewport()->width())) { horizontalScrollBar()->setValue(horizontalScrollBar()->value() + (at.x() < 0 ? -24 : 24)); if (!FScroller.isActive()) FScroller.start(); }
    else if (at.y() < 0 || at.y() >= height) { verticalScrollBar()->setValue(verticalScrollBar()->value() + (at.y() < 0 ? -1 : 1) * (FLook == Details ? 1 : 12)); if (!FScroller.isActive()) FScroller.start(); } else FScroller.stop();
    std::vector<char> m = FBandKept; m.resize((size_t)n, 0);
    for (int i = qMax(FFirst, qMin(FBandFrom, row)); i <= qMin(n - 1, qMax(FBandFrom, row)); ++i) m[(size_t)i] = 1;
    if (m != marks()) setMarks(selectionOf(m), false);
  }

  Look FLook = Details; int FNameColumn = 0; mutable int FWidest = -1;
  bool FExplorer = false, FActive = true, FImplicit = false;
  int FFirst = 0, FAnchor = 0, FHeld = 0;
  enum Pending { Nothing, OnlyThis, Unmark } FPending = Nothing;
  int FPressed = -1, FBandFrom = 0; bool FBanding = false;
  std::vector<char> FBandKept;
  QTimer FScroller, FNameTimer;
  QElapsedTimer FFocusedFor;
  int FNameRow = -1;
};

#endif
