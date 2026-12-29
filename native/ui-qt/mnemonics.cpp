//---------------------------------------------------------------------------
// mnemonics.cpp - see mnemonics.h.
//---------------------------------------------------------------------------
#include "mnemonics.h"

#include <QAbstractButton>
#include <QAction>
#include <QApplication>
#include <QDialog>
#include <QEvent>
#include <QGroupBox>
#include <QHash>
#include <QLabel>
#include <QMenu>
#include <QMenuBar>
#include <QSet>
#include <QStackedWidget>
#include <QTabBar>
#include <functional>

#include "translate.h"

namespace {

// Where the '&' of a mnemonic is, -1: none ("&&" is a sign to be read)
qsizetype mark(const QString & s)
{
  for (qsizetype i = 0; i + 1 < s.size(); ++i)
    if (s[i] == '&') { if (s[i + 1] != '&') return i; ++i; }
  return -1;
}
QChar letter(const QString & s) { const qsizetype i = mark(s); return i < 0 ? QChar() : s[i + 1].toUpper(); }

// A text of a dialog, and how it is changed
struct Item { QString text; std::function<void(const QString &)> set; };

// What can be seen at the same time; pages of which one is shown at a time are not followed but returned
QList<Item> itemsOf(QWidget * w, QList<QWidget *> & pages)
{
  QList<Item> r;
  if (auto * stack = qobject_cast<QStackedWidget *>(w)) { for (int i = 0; i < stack->count(); ++i) pages << stack->widget(i); return r; }
  if (auto * b = qobject_cast<QAbstractButton *>(w)) r << Item{ b->text(), [b](const QString & t) { b->setText(t); } };
  else if (auto * g = qobject_cast<QGroupBox *>(w)) r << Item{ g->title(), [g](const QString & t) { g->setTitle(t); } };
  else if (auto * l = qobject_cast<QLabel *>(w)) { if (l->buddy() != nullptr) r << Item{ l->text(), [l](const QString & t) { l->setText(t); } }; }
  else if (auto * tabs = qobject_cast<QTabBar *>(w)) for (int i = 0; i < tabs->count(); ++i) r << Item{ tabs->tabText(i), [tabs, i](const QString & t) { tabs->setTabText(i, t); } };
  for (QObject * o : w->children())
    if (auto * c = qobject_cast<QWidget *>(o); c != nullptr && !c->isWindow()) r += itemsOf(c, pages);
  return r;
}

void resolveIn(QWidget * w, const QString & takenOutside)
{
  QList<QWidget *> pages; QString taken = takenOutside;
  const QList<Item> items = itemsOf(w, pages);
  QStringList texts; for (const Item & i : items) texts << i.text;
  const QStringList now = mnemonics::distinct(texts, taken);
  for (qsizetype i = 0; i < items.size(); ++i) if (now[i] != texts[i]) items[i].set(now[i]);
  for (QWidget * p : pages) resolveIn(p, taken);
}

void clashesIn(QWidget * w, const QString & takenOutside, QStringList & out)
{
  QList<QWidget *> pages; QString taken = takenOutside;
  for (const Item & i : itemsOf(w, pages))
    if (const QChar c = letter(i.text); !c.isNull()) { if (taken.contains(c)) out << i.text; else taken += c; }
  for (QWidget * p : pages) clashesIn(p, taken, out);
}

struct Watch : QObject
{
  using QObject::QObject;
  bool eventFilter(QObject * o, QEvent * ev) override
  {
    if (ev->type() != QEvent::Show || !o->isWidgetType()) return false;
    if (auto * m = qobject_cast<QMenu *>(o)) mnemonics::resolve(m->actions());
    else if (auto * b = qobject_cast<QMenuBar *>(o)) mnemonics::resolve(b->actions());
    else if (auto * d = qobject_cast<QDialog *>(o)) mnemonics::resolve(d);
    return false;
  }
};

} // namespace

namespace mnemonics {

QStringList distinct(const QStringList & texts, QString & taken)
{
  QStringList r = texts;
  QHash<QChar, qsizetype> owner;                               // letter -> which text has it
  QList<qsizetype> again;
  for (qsizetype i = 0; i < r.size(); ++i)
    if (const QChar c = letter(r[i]); !c.isNull()) { if (taken.contains(c) || owner.contains(c)) again << i; else owner[c] = i; }
  // The places of a text where its letter can be: the beginnings of words, then the others
  auto places = [&](const QString & s) {
    QList<qsizetype> first, other;
    const qsizetype end = s.contains('\t') ? s.indexOf('\t') : s.size();
    for (qsizetype k = 0; k < end; ++k)
      if (s[k].isLetterOrNumber() && s[k].script() < QChar::Script_Hangul && !taken.contains(s[k].toUpper())) (k == 0 || !s[k - 1].isLetterOrNumber() ? first : other) << k;
    return first + other;
  };
  // A letter that is free, or one whose owner can take another
  std::function<bool(qsizetype, QSet<QChar> &)> place = [&](qsizetype i, QSet<QChar> & seen) {
    QString s = r[i]; if (const qsizetype m = mark(s); m >= 0) s.remove(m, 1);
    const QList<qsizetype> at = places(s);
    auto take = [&](qsizetype k) { owner[s[k].toUpper()] = i; r[i] = QString(s).insert(k, '&'); return true; };
    for (const qsizetype k : at) if (!owner.contains(s[k].toUpper())) return take(k);
    for (const qsizetype k : at)
    {
      const QChar c = s[k].toUpper();
      if (seen.contains(c)) continue;
      seen << c;
      if (place(owner.value(c), seen)) return take(k);
    }
    return false;                                              // as it was: Qt steps through those with the same letter
  };
  for (const qsizetype i : again) { QSet<QChar> seen; place(i, seen); }
  for (auto i = owner.begin(); i != owner.end(); ++i) taken += i.key();
  return r;
}

void resolve(const QList<QAction *> & menu)
{
  if (translate::current() == "EN") return;
  QList<QAction *> shown; QStringList texts;
  for (QAction * a : menu) if (!a->isSeparator() && a->isVisible()) { shown << a; texts << a->text(); }
  QString taken; const QStringList now = distinct(texts, taken);
  for (qsizetype i = 0; i < shown.size(); ++i) if (now[i] != texts[i]) shown[i]->setText(now[i]);
}

void resolve(QWidget * dialog) { if (translate::current() != "EN") resolveIn(dialog, QString()); }

QStringList clashes(QWidget * dialog) { QStringList r; clashesIn(dialog, QString(), r); return r; }

void install() { if (translate::current() != "EN") qApp->installEventFilter(new Watch(qApp)); }

}
