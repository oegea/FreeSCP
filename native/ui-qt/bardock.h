//---------------------------------------------------------------------------
// bardock.h - a place where toolbars are: lines of them, one below the other, each toolbar with a grip at its left end by which it is dragged to
// another place (WinSCP: TTBXDock). What is where is decided by toolbars.cpp; this draws it and follows the mouse.
//---------------------------------------------------------------------------
#ifndef WINSCP_UIQT_BARDOCK_H
#define WINSCP_UIQT_BARDOCK_H

#include <QList>
#include <QRect>
#include <QString>
#include <QWidget>
#include <functional>

class BarDock : public QWidget
{
public:
  struct Cell { QString key; QRect grip, rect; };              // the grip is empty when the toolbars are locked; rect: with the grip
  struct Line { QRect rect; QList<Cell> cells; };

  BarDock(const QString & name, bool framed, QWidget * parent = nullptr);          // framed: drawn as a toolbar of the window
  QString name() const { return FName; }
  void setLines(const QList<Line> & lines);                    // what it draws; its height
  const QList<Line> & lines() const { return FLines; }
  const Cell * cellAt(const QPoint & at) const;                // (between two: the one before)

  std::function<void()> onLayout;                              // its width, or what a toolbar needs, has changed
  std::function<void(const QString & key, const QPoint & global)> onDrag;
  std::function<void(const QString & key, const QPoint & global, bool drop)> onDragEnd;

  QSize sizeHint() const override { return QSize(100, FHeight); }
  QSize minimumSizeHint() const override { return QSize(0, FHeight); }

protected:
  bool event(QEvent * ev) override;
  bool eventFilter(QObject * o, QEvent * ev) override;
  void paintEvent(QPaintEvent *) override;
  void resizeEvent(QResizeEvent *) override;
  void mousePressEvent(QMouseEvent * ev) override;
  void mouseMoveEvent(QMouseEvent * ev) override;
  void mouseReleaseEvent(QMouseEvent * ev) override;

private:
  void endDrag(const QPoint & global, bool drop);
  QString FName; bool FFramed; int FHeight = 0;
  QList<Line> FLines;
  QString FPressed; QPoint FPressedAt; bool FDragging = false;
};

#endif
