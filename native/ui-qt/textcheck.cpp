//---------------------------------------------------------------------------
// textcheck.cpp - see textcheck.h.
//---------------------------------------------------------------------------
#include "textcheck.h"

#include <QAbstractButton>
#include <QApplication>
#include <QComboBox>
#include <QGroupBox>
#include <QHeaderView>
#include <QLabel>
#include <QLineEdit>
#include <QStackedWidget>
#include <QStyle>
#include <QTabBar>
#include <QTreeWidget>
#include <algorithm>
#include <functional>

namespace {

void check(QWidget * w, QStringList & out, const QString & where)
{
  auto say = [&](const QString & text, int needs, int has) { if (needs > has && text.size() > 1) out << QString("%1%2 <%3> %4>%5").arg(where, w->metaObject()->className(), text.simplified().left(60)).arg(needs).arg(has); };
  auto words = [&](QString s) { return w->fontMetrics().size(Qt::TextShowMnemonic, s).width(); };
  if (auto * l = qobject_cast<QLabel *>(w))
  {
    if (l->text().isEmpty()) return;
    if (l->wordWrap()) say(l->text(), l->heightForWidth(l->width()), l->height() + 1); else say(l->text(), l->sizeHint().width(), l->width() + 1);
  }
  else if (auto * b = qobject_cast<QAbstractButton *>(w)) { if (!b->text().isEmpty() && b->objectName() != "qt_toolbar_ext_button") say(b->text(), b->minimumSizeHint().width(), b->width() + 1); }
  else if (auto * g = qobject_cast<QGroupBox *>(w)) say(g->title(), words(g->title()) + 8, g->width());
  else if (auto * c = qobject_cast<QComboBox *>(w))
  { if (!c->isEditable() && c->currentIndex() >= 0 && !c->property("mayBeCut").toBool()) say(c->currentText(), words(c->currentText()) + 24, c->width()); }
  else if (auto * t = qobject_cast<QTabBar *>(w)) say("tabs", t->sizeHint().width(), t->width() + 1);
  else if (auto * h = qobject_cast<QHeaderView *>(w))
  {
    if (h->orientation() == Qt::Horizontal && h->isVisible())
      for (int i = 0; i < h->count(); ++i)
        if (!h->isSectionHidden(i)) say(h->model()->headerData(i, Qt::Horizontal).toString(), words(h->model()->headerData(i, Qt::Horizontal).toString()) + 6, h->sectionSize(i));
  }
  else if (auto * tree = qobject_cast<QTreeWidget *>(w); tree != nullptr && tree->isHeaderHidden())
  {
    std::function<void(QTreeWidgetItem *, int)> walk = [&](QTreeWidgetItem * i, int depth) {
      say(i->text(0), words(i->text(0)) + depth * tree->indentation() + 8 + (i->icon(0).isNull() ? 0 : 20), tree->viewport()->width());
      for (int k = 0; k < i->childCount(); ++k) if (i->isExpanded()) walk(i->child(k), depth + 1); };
    for (int i = 0; i < tree->topLevelItemCount(); ++i) walk(tree->topLevelItem(i), 0);
  }
  if (auto * e = qobject_cast<QLineEdit *>(w); e != nullptr && e->text().isEmpty() && !e->placeholderText().isEmpty() && e->placeholderText().size() < 40) say(e->placeholderText(), words(e->placeholderText()) + 6, e->width());
  // beside the window, or over the one next to it
  if (w->parentWidget() != nullptr && w->parentWidget()->layout() != nullptr && !w->isWindow() && (qobject_cast<QLabel *>(w) || qobject_cast<QAbstractButton *>(w)) && w->geometry().right() > w->parentWidget()->width())
    out << QString("%1%2 <%3> outside").arg(where, w->metaObject()->className(), w->objectName());
}

void walk(QWidget * w, QStringList & out, const QString & where)
{
  if (!w->isVisible()) return;
  check(w, out, where);
  for (QObject * o : w->children()) if (auto * c = qobject_cast<QWidget *>(o); c != nullptr && !c->isWindow()) walk(c, out, where);
}

} // namespace

QStringList cutOffTexts(QWidget * window)
{
  QStringList out;
  auto * stack = window->findChild<QStackedWidget *>();
  if (stack == nullptr || stack->count() < 2) { walk(window, out, QString()); return out; }
  const int now = stack->currentIndex();
  for (int i = 0; i < stack->count(); ++i)
  {
    stack->setCurrentIndex(i); QApplication::processEvents(QEventLoop::ExcludeUserInputEvents);
    walk(stack->widget(i), out, QString("page %1: ").arg(i));
  }
  stack->setCurrentIndex(now); QApplication::processEvents(QEventLoop::ExcludeUserInputEvents);
  // (the pages themselves are not looked at again)
  QStringList rest; walk(window, rest, QString());
  for (const QString & r : rest) if (std::none_of(out.begin(), out.end(), [&](const QString & o) { return o.endsWith(r); })) out << r;
  return out;
}
