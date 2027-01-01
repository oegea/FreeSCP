//---------------------------------------------------------------------------
// toolbars.h - which toolbars and which of their buttons are shown, how large their icons are and whether some of them have a text:
// WinSCP's View / Options > Toolbars, and the menu of a toolbar. Each interface (Commander, Explorer) remembers its own.
//
// Each of them is a widget of its own (a QToolBar, or a group of a panel's buttons) in one of the docks (bardock.h), from where it can be dragged to
// another place; barlayout.h says what is where. A line that is too long for the window goes on in the next one, so that everything can be reached.
//---------------------------------------------------------------------------
#ifndef WINSCP_UIQT_TOOLBARS_H
#define WINSCP_UIQT_TOOLBARS_H

#include <QHash>
#include <QList>
#include <QPointer>
#include <QString>
#include <functional>

#include "barlayout.h"

class BarDock;
class QAbstractButton;
class QAction;
class QMenu;
class QPoint;
class QToolBar;
class QWidget;

// A button with a list below it: the arrow beside the icon, not on it
inline const char * const kArrowBeside = "QToolButton[popupMode=\"1\"] { padding-right:13px; } QToolButton::menu-button { border:none; width:11px; }";

class Toolbars
{
public:
  // fits: a row that is too narrow for the texts of its buttons shows them without (else what does not fit is behind the arrow at its end)
  explicit Toolbars(const QString & interfaceName, bool fits) : FKey("toolbars/" + interfaceName + "/"), FFits(fits) {}

  // One of WinSCP's toolbars: `caption` is its entry in the menus. Before its buttons.
  void define(const QString & bar, const QString & caption, bool shownByDefault);
  // The places for toolbars, before arrange().
  void addDock(BarDock * dock);
  // A toolbar: a QToolBar, a widget with its buttons in it already (as wide as its line), or none: a widget is made for the buttons added next, and
  // another one whenever they are of another of WinSCP's toolbars.
  void addRow(QWidget * row);
  void addGroups(const QString & styleSheet);
  // Where they are when nobody has moved them (barlayout.h), and then where they were left. After all of them have been added.
  void arrange(const QString & standard);
  // The next button of the last row. `caption` "" = always there. bar "" = a separator.
  void add(const QString & bar, const QString & name, const QString & caption, QAction * action);
  void add(const QString & bar, const QString & name, const QString & caption, QWidget * widget);
  // Buttons that have only their size from here (the queue's, New Tab).
  void addSized(QAbstractButton * button) { FSized << button; }

  bool shown(const QString & bar) const;
  void setShown(const QString & bar, bool on);
  bool buttonShown(const QString & bar, const QString & name) const { return !FHidden.contains(bar + "." + name); }
  void setButtonShown(const QString & bar, const QString & name, bool on);
  static int iconPixels();                       // of gUi.toolbarSize
  void apply();                                  // what is shown, the sizes and the texts, as they are set now
  std::function<void()> onChanged;               // ...after it: the sizes of the rows may have changed
  // How narrow this dock can be before a line that is together from the beginning would be broken. Property "short" of a button: its text then, instead of none.
  int narrowest(const QString & dock);
  bool locked() const;                           // WinSCP's "Lock Toolbars"
  void setLocked(bool on);
  QWidget * widgetOf(const QString & bar) const;
  QString dockOf(const QWidget * row) const;     // the name of the dock it is in

  // The entries of these toolbars, "Show Selective Text Labels" and "Toolbar Icons Size"
  void fillMenu(QMenu * menu, const QStringList & bars, bool options = true);
  // "Customize Toolbar": the buttons of this row
  void fillButtons(QMenu * menu, QWidget * row);
  // What else belongs into the context menu of a row, below its own entries
  std::function<void(QMenu *, QWidget * row)> moreMenu;
  void fillContextMenu(QMenu * menu, QWidget * row);
  QString describe() const;                      // for scripted checks: what can be seen
  QString describeLayout() const;                // ... and where
  // ... with the mouse: to = "before", "after", "above", "below" (that toolbar), "dock" (named so), "away", "escape"; "hold-..." does not let go (for a picture)
  bool dragScripted(const QString & bar, const QString & how, const QString & where);

private:
  struct Bar { QString key, caption; bool on; };
  struct Item { QString bar, name, caption; QPointer<QAction> action; QPointer<QWidget> widget; bool text = false; };
  struct Row { QPointer<QWidget> widget; QString key; QList<Item> items; bool group = false, stretch = false, on = false; };
  Bar * bar(const QString & key);
  const Bar * bar(const QString & key) const { return const_cast<Toolbars *>(this)->bar(key); }
  bool visible(const Item & item) const;
  void load();
  void addItem(Item item);
  Row * row(const QString & key);
  const Row * row(const QString & key) const { return const_cast<Toolbars *>(this)->row(key); }
  BarDock * dock(const QString & name) const;
  void place(BarDock * dock);                    // the toolbars of this dock, in lines as wide as it is
  QList<int> needs(const BarDock * dock) const;
  bool fit(const QList<Row *> & line, int width);              // no texts where they would be cut off; false: without them
  void store();
  barlayout::Target targetAt(const QString & key, const QPoint & global, QRect * mark) const;
  void drag(const QString & key, const QPoint & global);
  void drop(const QString & key, const QPoint & global, bool take);
  static int widthOf(const Row & row, int comboBox);
  static int barWidth(const Row & row, int comboBox);
  static void setTexts(const Row & row, bool on);
  static void setTight(const Row & row, bool on);

  QString FKey; bool FFits;
  QList<Bar> FBars; QList<Row> FRows; QStringList FHidden; QList<QPointer<QAbstractButton>> FSized; bool FLoaded = false;
  QList<BarDock *> FDocks; barlayout::Layout FLayout, FStandard; QHash<const BarDock *, QList<int>> FNeeds; QString FGroupStyle; QPointer<QWidget> FMark; bool FPlacing = false;
};

#endif
