//---------------------------------------------------------------------------
// navpages.h — pages chosen in a tree on the left, with the search box of WinSCP's Preferences.
//---------------------------------------------------------------------------
#ifndef WINSCP_UIQT_NAVPAGES_H
#define WINSCP_UIQT_NAVPAGES_H

#include <QList>
#include <QPointer>
#include <QStringList>
#include <QWidget>

class QLineEdit;
class QScrollArea;
class QStackedWidget;
class QTreeWidget;
class QTreeWidgetItem;

// The pages of the dialog, chosen in a tree on the left (WinSCP's Advanced Site Settings and
// Preferences). What is typed into the search box is looked for in the texts of all pages: the results are listed with
// where they are (WinSCP), the tree shows the pages that have some, and there they are marked.
class NavPages : public QWidget
{
public:
  NavPages();
  // `name`: its English text; that is also its name for arrange(), in every language
  void addPage(QWidget * w, const QString & name);
  // the tree: top level pages, "Parent/Child" below another page
  void arrange(const QStringList & order);
  void setCurrentIndex(int i);
  void showPageOf(QWidget * control);
  int count() const { return FItems.size(); }

  struct Found { QWidget * control; QString text, where; int page; };
  static bool matches(const QString & text, const QString & what);

protected:
  bool eventFilter(QObject * obj, QEvent * ev) override;
  void showEvent(QShowEvent * ev) override;

private:
  void search(const QString & what);
  void showPage(QTreeWidgetItem * item, QWidget * focus = nullptr);
  void collect(QWidget * parent, const QString & where, int page, const QString & what, QList<Found> & out) const;
  void mark(int page);

  QTreeWidget * FTree; QStackedWidget * FStack; QLineEdit * FSearch; QScrollArea * FResults;
  QList<QTreeWidgetItem *> FItems;
  QList<Found> FFound;
  QList<QPointer<QWidget>> FMarks;
};

#endif
