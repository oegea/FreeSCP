//---------------------------------------------------------------------------
// navpages.cpp — see navpages.h.
//---------------------------------------------------------------------------
#include "navpages.h"

#include <QAbstractButton>
#include <QComboBox>
#include <QGroupBox>
#include <QHash>
#include <QHBoxLayout>
#include <QKeyEvent>
#include <QLabel>
#include <QLineEdit>
#include <QPainter>
#include <QPushButton>
#include <QScrollArea>
#include <QShortcut>
#include <QStackedWidget>
#include <QTextDocumentFragment>
#include <QTreeWidget>
#include <QVBoxLayout>
#include <algorithm>

#include "uicommon.h"

namespace {

// The text of a control as it is read: without markup and mnemonics.
QString plain(QString s)
{
  if (Qt::mightBeRichText(s)) s = QTextDocumentFragment::fromHtml(s).toPlainText();
  QString out;
  for (qsizetype i = 0; i < s.size(); ++i)
  {
    if (s[i] == '&' && i + 1 < s.size()) { out += s[++i]; continue; }     // "&Save" -> "Save", "&&" -> "&"
    out += s[i];
  }
  return out.simplified();
}

// Lies over a control that was found. Drawn over it because a style sheet would change the control's look and size.
class Mark : public QWidget
{
public:
  explicit Mark(QWidget * control) : QWidget(control)
  {
    setAttribute(Qt::WA_TransparentForMouseEvents); setFocusPolicy(Qt::NoFocus);
    control->installEventFilter(this);
    place(); show(); raise();
  }
protected:
  void place()
  {
    auto * c = parentWidget();
    QRect r = c->rect();
    if (qobject_cast<QGroupBox *>(c) != nullptr) r.setHeight(c->fontMetrics().height() + 4);      // its title, not all that is in it
    setGeometry(r);
  }
  bool eventFilter(QObject *, QEvent * ev) override { if (ev->type() == QEvent::Resize) place(); return false; }
  void paintEvent(QPaintEvent *) override
  {
    QPainter p(this);
    QColor c(255, 193, 7);                       // amber: readable under dark and light text
    c.setAlpha(80); p.setBrush(c); c.setAlpha(255); p.setPen(c);
    p.drawRoundedRect(rect().adjusted(0, 0, -1, -1), 3, 3);
  }
};

const QString kThen = QString(" ") + QChar(0x203A) + " ";      // between a page and what is on it
const int kName = Qt::UserRole + 1;                           // of an entry of the tree: the page as arrange() calls it

} // namespace

NavPages::NavPages()
{
  setObjectName("navPages");
  auto * l = new QHBoxLayout(this); l->setContentsMargins(0, 0, 0, 0);
  auto * side = new QVBoxLayout; side->setContentsMargins(0, 0, 0, 0);
  FSearch = new QLineEdit; FSearch->setObjectName("search"); FSearch->setPlaceholderText(T("Search")); FSearch->setClearButtonEnabled(true);
  FSearch->setFixedWidth(165); FSearch->installEventFilter(this);
  FTree = new QTreeWidget; FTree->setHeaderHidden(true); FTree->setRootIsDecorated(false); FTree->setItemsExpandable(false);
  FTree->setIndentation(14); FTree->setFixedWidth(165);
  FStack = new QStackedWidget;
  side->addWidget(FSearch); side->addWidget(FTree, 1);
  l->addLayout(side); l->addWidget(FStack, 1);
  FResults = new QScrollArea; FResults->setWidgetResizable(true); FResults->setFrameShape(QFrame::NoFrame); FResults->setFocusPolicy(Qt::NoFocus);
  FStack->addWidget(FResults);
  setTabOrder(FTree, FSearch);
  QObject::connect(FTree, &QTreeWidget::currentItemChanged, this, [this](QTreeWidgetItem * it, QTreeWidgetItem *) { if (it) showPage(it); });
  // (the current page can be chosen again: the results are shown instead of it)
  QObject::connect(FTree, &QTreeWidget::itemClicked, this, [this](QTreeWidgetItem * it, int) { showPage(it); });
  QObject::connect(FSearch, &QLineEdit::textChanged, this, [this](const QString & t) { search(t.trimmed()); });
  auto * find = new QShortcut(QKeySequence::Find, this);
  QObject::connect(find, &QShortcut::activated, this, [this] { FSearch->setFocus(); FSearch->selectAll(); });
}

// a dialog opens on its pages, not in the search box
void NavPages::showEvent(QShowEvent * ev)
{
  if (QWidget * f = window()->focusWidget(); f == nullptr || f == FSearch) FTree->setFocus();
  QWidget::showEvent(ev);
}

void NavPages::addPage(QWidget * w, const QString & name)
{
  FItems.append(new QTreeWidgetItem(QStringList(T(name))));
  FItems.last()->setData(0, Qt::UserRole, FStack->addWidget(w)); FItems.last()->setData(0, kName, name);
}

void NavPages::arrange(const QStringList & order)
{
  QHash<QString, QTreeWidgetItem *> by; for (QTreeWidgetItem * it : FItems) by[it->data(0, kName).toString()] = it;
  for (const QString & path : order)
  {
    QTreeWidgetItem * it = by.value(path.section('/', 1)), * up = nullptr;        // (a page may have a '/' in its name: "SCP/Shell")
    if (it != nullptr) up = by.value(path.section('/', 0, 0)); else it = by.value(path);
    if (it == nullptr) continue;               // a page that there is on another platform only
    if (up) up->addChild(it); else FTree->addTopLevelItem(it);
  }
  FTree->expandAll();
}

void NavPages::setCurrentIndex(int i) { if (FItems[i]->treeWidget() != nullptr) { FTree->setCurrentItem(FItems[i]); showPage(FItems[i]); } }

void NavPages::showPageOf(QWidget * control)
{
  for (int i = 0; i < FItems.size(); ++i)
    if (QWidget * page = FStack->widget(i + 1); page != nullptr && page->isAncestorOf(control)) { setCurrentIndex(i); return; }
}

// WinSCP's ContainsTextSemiCaseSensitive: the case counts as soon as a capital is typed.
bool NavPages::matches(const QString & text, const QString & what)
{ return !what.isEmpty() && text.contains(what, what == what.toLower() ? Qt::CaseInsensitive : Qt::CaseSensitive); }

void NavPages::collect(QWidget * parent, const QString & where, int page, const QString & what, QList<Found> & out) const
{
  QList<QWidget *> children;
  for (QObject * o : parent->children())
    if (auto * w = qobject_cast<QWidget *>(o); w != nullptr && !w->isWindow() && !w->isHidden()) children << w;
  // as they are read, from top to bottom
  std::stable_sort(children.begin(), children.end(), [](QWidget * a, QWidget * b) { return a->y() != b->y() ? a->y() < b->y() : a->x() < b->x(); });
  for (QWidget * w : children)
  {
    QString context = where;
    auto add = [&](const QString & text) { if (matches(text, what)) out << Found{ w, text, where, page }; };
    if (auto * c = qobject_cast<QComboBox *>(w))
    {
      if (!c->isEditable()) for (int i = 0; i < c->count(); ++i) add(c->itemText(i));
      continue;
    }
    QString text;
    if (auto * g = qobject_cast<QGroupBox *>(w)) text = plain(g->title());
    else if (auto * b = qobject_cast<QAbstractButton *>(w)) text = plain(b->text());
    else if (auto * t = qobject_cast<QLabel *>(w)) text = plain(t->text());
    if (text.size() >= 4) add(text);             // not the units ("s", "KB")
    if (qobject_cast<QGroupBox *>(w) != nullptr && !text.isEmpty()) context += kThen + text;
    // what is inside of lists, edit boxes and spin boxes is not a text of the dialog
    if (qobject_cast<QAbstractButton *>(w) == nullptr && qobject_cast<QLabel *>(w) == nullptr && !w->inherits("QAbstractItemView")
        && !w->inherits("QAbstractSpinBox") && !w->inherits("QLineEdit"))
      collect(w, context, page, what, out);
  }
}

void NavPages::search(const QString & what)
{
  mark(-1);
  FFound.clear();
  if (what.isEmpty())
  {
    for (QTreeWidgetItem * it : FItems) it->setHidden(false);
    if (FTree->currentItem() != nullptr) showPage(FTree->currentItem());
    return;
  }
  // in the order of the tree
  QList<QTreeWidgetItem *> order; QHash<QTreeWidgetItem *, bool> has;
  for (int i = 0; i < FTree->topLevelItemCount(); ++i)
  {
    order << FTree->topLevelItem(i);
    for (int k = 0; k < FTree->topLevelItem(i)->childCount(); ++k) order << FTree->topLevelItem(i)->child(k);
  }
  for (QTreeWidgetItem * it : order)
  {
    const int page = it->data(0, Qt::UserRole).toInt(); const qsizetype before = FFound.size();
    const QString up = it->parent() != nullptr ? it->parent()->text(0) : QString();
    QWidget * w = FStack->widget(page);
    if (w->layout() != nullptr) w->layout()->activate();       // a page never shown has no order yet
    if (matches(it->text(0), what)) FFound << Found{ w, it->text(0), up, page };
    collect(w, up.isEmpty() ? it->text(0) : up + kThen + it->text(0), page, what, FFound);
    has[it] = FFound.size() > before;
    if (has[it] && it->parent() != nullptr) has[it->parent()] = true;
  }
  for (QTreeWidgetItem * it : order) it->setHidden(!has[it]);

  auto * list = new QWidget; auto * lay = new QVBoxLayout(list);
  auto * box = new QGroupBox(T("Search")); auto * bl = new QVBoxLayout(box); bl->setSpacing(1);
  if (FFound.isEmpty()) bl->addWidget(new QLabel(T("No results found.")));
  for (int i = 0; i < FFound.size(); ++i)
  {
    const Found & f = FFound[i];
    auto * where = new QLabel(f.where.isEmpty() ? QString(QChar(0x203A)) : f.where); where->setTextFormat(Qt::PlainText); where->setForegroundRole(QPalette::PlaceholderText);
    auto * link = new QLabel(QString("<a href='%1'>%2</a>").arg(i).arg(f.text.toHtmlEscaped()));
    link->setObjectName("searchResult"); link->setTextFormat(Qt::RichText); link->setWordWrap(true);
    link->setTextInteractionFlags(Qt::LinksAccessibleByMouse | Qt::LinksAccessibleByKeyboard);
    QObject::connect(link, &QLabel::linkActivated, this, [this](const QString & n) {
      const Found x = FFound.value(n.toInt());
      for (QTreeWidgetItem * it : FItems) if (it->data(0, Qt::UserRole).toInt() == x.page) showPage(it, x.control);
    }, Qt::QueuedConnection);
    bl->addWidget(where); bl->addWidget(link); bl->addSpacing(7);
  }
  lay->addWidget(box); lay->addStretch(1);
  FResults->setWidget(list);                     // (deletes the previous results)
  FStack->setCurrentWidget(FResults);
  if (uiScripted())
  {
    QStringList pages, results;
    for (QTreeWidgetItem * it : order) if (!it->isHidden()) pages << it->text(0);
    for (const Found & f : FFound) results << f.where + "/" + f.text;
    fprintf(stdout, "[search] <%s> pages=<%s> results=<%s>\n", what.toUtf8().constData(), pages.join(",").toUtf8().constData(), results.join("|").toUtf8().constData());
    fflush(stdout);
  }
}

void NavPages::showPage(QTreeWidgetItem * item, QWidget * focus)
{
  const int page = item->data(0, Qt::UserRole).toInt();
  if (FTree->currentItem() != item) { const QSignalBlocker block(FTree); FTree->setCurrentItem(item); }
  FStack->setCurrentIndex(page); setProperty("pageName", item->data(0, kName));       // (for the Help button)
  mark(page);
  if (focus != nullptr && focus->focusPolicy() != Qt::NoFocus) focus->setFocus();
  else if (auto * t = qobject_cast<QLabel *>(focus); t != nullptr && t->buddy() != nullptr) t->buddy()->setFocus();
}

void NavPages::mark(int page)
{
  for (const QPointer<QWidget> & m : FMarks) delete m.data();
  FMarks.clear();
  for (const Found & f : FFound)
    if (f.page == page && f.control != FStack->widget(page))
    {
      bool there = false; for (const QPointer<QWidget> & m : FMarks) there = there || m->parentWidget() == f.control;
      if (!there) FMarks << new Mark(f.control);
    }
  if (uiScripted() && !FFound.isEmpty() && page >= 0)
  { fprintf(stdout, "[search] page %s marks=%d\n", FTree->currentItem() ? FTree->currentItem()->text(0).toUtf8().constData() : "", (int)FMarks.size()); fflush(stdout); }
}

bool NavPages::eventFilter(QObject * obj, QEvent * ev)
{
  if (obj == FSearch && (ev->type() == QEvent::KeyPress || ev->type() == QEvent::ShortcutOverride))
  {
    const int key = static_cast<QKeyEvent *>(ev)->key();
    // Escape ends the search, not the dialog; Enter goes to the first result instead of pressing OK.
    if (key == Qt::Key_Escape && !FSearch->text().isEmpty())
    { if (ev->type() == QEvent::KeyPress) FSearch->clear(); else ev->accept(); return true; }
    if ((key == Qt::Key_Return || key == Qt::Key_Enter) && ev->type() == QEvent::KeyPress)
    {
      if (!FFound.isEmpty())
        for (QTreeWidgetItem * it : FItems) if (it->data(0, Qt::UserRole).toInt() == FFound.first().page) { showPage(it, FFound.first().control); break; }
      return true;
    }
    if (key == Qt::Key_Down && ev->type() == QEvent::KeyPress) { FTree->setFocus(); return true; }
  }
  return QWidget::eventFilter(obj, ev);
}
