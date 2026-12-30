//---------------------------------------------------------------------------
// toolbars.h - which toolbars and which of their buttons are shown, how large their icons are and whether some of them have a text:
// WinSCP's View / Options > Toolbars, and the menu of a toolbar. Each interface (Commander, Explorer) remembers its own.
//
// A row of buttons on the screen (a QToolBar, or a row above a panel) may hold several of WinSCP's toolbars; each button knows its own.
//---------------------------------------------------------------------------
#ifndef WINSCP_UIQT_TOOLBARS_H
#define WINSCP_UIQT_TOOLBARS_H

#include <QHash>
#include <QList>
#include <QPointer>
#include <QString>
#include <functional>

class QAbstractButton;
class QAction;
class QMenu;
class QPoint;
class QToolBar;
class QWidget;

class Toolbars
{
public:
  // fits: a row that is too narrow for the texts of its buttons shows them without (else what does not fit is behind the arrow at its end)
  explicit Toolbars(const QString & interfaceName, bool fits) : FKey("toolbars/" + interfaceName + "/"), FFits(fits) {}

  // One of WinSCP's toolbars: `caption` is its entry in the menus. Before its buttons.
  void define(const QString & bar, const QString & caption, bool shownByDefault);
  // A row of buttons; its context menu becomes WinSCP's.
  void addRow(QToolBar * row);                   // (its parent is the main window; it is put there when it is shown)
  void addRow(QWidget * row);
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
  // How narrow this row can be, or any toolbar (null), with everything in it that is shown. Property "short" of a button: its text then, instead of none.
  int narrowest(const QWidget * row = nullptr) const;

  // The entries of these toolbars, "Show Selective Text Labels" and "Toolbar Icons Size"
  void fillMenu(QMenu * menu, const QStringList & bars, bool options = true);
  // "Customize Toolbar": the buttons of this row
  void fillButtons(QMenu * menu, QWidget * row);
  // What else belongs into the context menu of a row, below its own entries
  std::function<void(QMenu *, QWidget * row)> moreMenu;
  void fillContextMenu(QMenu * menu, QWidget * row);
  QString describe() const;                      // for scripted checks: what can be seen

private:
  struct Bar { QString key, caption; bool on; };
  struct Item { QString bar, name, caption; QPointer<QAction> action; QPointer<QWidget> widget; bool text = false; };
  struct Row { QPointer<QWidget> widget; QList<Item> items; };
  Bar * bar(const QString & key);
  const Bar * bar(const QString & key) const { return const_cast<Toolbars *>(this)->bar(key); }
  bool visible(const Item & item) const;
  void load();
  void addItem(Item item);
  void fit(const Row & row);                     // no texts where they would be cut off
  static int widthOf(const Row & row, int comboBox);
  static void setTexts(const Row & row, bool on);
  static void setTight(const Row & row, bool on);

  QString FKey; bool FFits;
  QList<Bar> FBars; QList<Row> FRows; QStringList FHidden; QList<QPointer<QAbstractButton>> FSized; bool FLoaded = false; QList<QToolBar *> FLines; bool FPlaced = false;
};

#endif
