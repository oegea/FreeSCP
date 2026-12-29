//---------------------------------------------------------------------------
// navpages.h — pages chosen in a tree on the left.
//---------------------------------------------------------------------------
#ifndef WINSCP_UIQT_NAVPAGES_H
#define WINSCP_UIQT_NAVPAGES_H

#include <QHash>
#include <QHBoxLayout>
#include <QStackedWidget>
#include <QTreeWidget>

// The pages of the dialog, chosen in a tree on the left (WinSCP's Advanced Site Settings and
// Preferences).
class NavPages : public QWidget
{
public:
  NavPages()
  {
    auto * l = new QHBoxLayout(this); l->setContentsMargins(0, 0, 0, 0);
    FTree = new QTreeWidget; FTree->setHeaderHidden(true); FTree->setRootIsDecorated(false); FTree->setItemsExpandable(false);
    FTree->setIndentation(14); FTree->setFixedWidth(165);
    FStack = new QStackedWidget;
    l->addWidget(FTree); l->addWidget(FStack, 1);
    QObject::connect(FTree, &QTreeWidget::currentItemChanged, this, [this](QTreeWidgetItem * it, QTreeWidgetItem *) {
      if (it) FStack->setCurrentIndex(it->data(0, Qt::UserRole).toInt()); });
  }
  void addPage(QWidget * w, const QString & name)
  { FItems.append(new QTreeWidgetItem(QStringList(name))); FItems.last()->setData(0, Qt::UserRole, FStack->addWidget(w)); }
  // the tree: top level pages, "Parent/Child" below another page
  void arrange(const QStringList & order)
  {
    QHash<QString, QTreeWidgetItem *> by; for (QTreeWidgetItem * it : FItems) by[it->text(0)] = it;
    for (const QString & path : order)
    {
      QTreeWidgetItem * it = by.value(path.section('/', 1)), * up = nullptr;        // (a page may have a '/' in its name: "SCP/Shell")
      if (it != nullptr) up = by.value(path.section('/', 0, 0)); else it = by.value(path);
      if (up) up->addChild(it); else FTree->addTopLevelItem(it);
    }
    FTree->expandAll();
  }
  void setCurrentIndex(int i) { if (FItems[i]->treeWidget() != nullptr) FTree->setCurrentItem(FItems[i]); }
  int count() const { return FItems.size(); }
private:
  QTreeWidget * FTree; QStackedWidget * FStack; QList<QTreeWidgetItem *> FItems;
};

#endif
