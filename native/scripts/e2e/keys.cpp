//---------------------------------------------------------------------------
// keys.cpp - a user at the keyboard, for the tests. Loaded into the application (DYLD_INSERT_LIBRARIES / LD_PRELOAD), it runs the
// lines of the file $FREESCP_KEYS one after the other: real key presses and clicks, in whatever window is open. Different from the
// scripted commands of main.cpp (WINSCP_UITEST), nothing answers by itself: the dialogs and questions really open and wait.
//
//   key Ctrl+A | key Up*20       a key, to the widget with the focus (an open menu first); *n = n times
//   type <text>                  the text, one character after the other
//   keypad +                     a key of the numeric keypad
//   click <button>               the button with this object name, text or beginning of its hint
//   clickrow [^+!?]<name>        a click into the list with the focus: ^ Ctrl (Cmd on a Mac), + Shift, ! double, ? right
//   press <name> / dragto <name> the left button goes down there / the mouse moves there with it / release: it goes up
//   clickempty                   a click below the last entry of the list
//   panel left|right             the focus into the list of that panel
//   close | closemain            the close button of the window in front / of the main window
//   quit                         as Quit of the system's menu
//   until|gone <text>            until the window in front has (no longer) this in its title, its question or its class
//   untilrow|untilnorow <name>   until the list with the focus has (no longer) this entry
//   untilstatus <text>           until the status bar says it
//   untiltext <text>             until the text field of the window in front (the output of the console) has it
//   untilqueue <n>               until so many transfers have ended
//   wait <ms>
//   place                        the focused entry and the first one that can be seen in the list with the focus
//   lines                        the first lines of that text field
//   where, list, text, status, menu, tip <button>, queue, count, title   print what there is
//   box                          the message box in front: icon <main instruction> <the rest>
//   timed <key>, lag             how long a key takes / the longest time the interface did not answer since the last "lag"
//   mark <text>                  prints it
//   shot <file>, mainshot <file> a picture of the window in front / of the main window
//   resize <w>x<h>
//   openmenu Files[>New]         opens a menu of the main window's menu bar (or one in it)
//   allmenus                     every menu of the main window is about to be shown (macOS opens them also while a dialog waits)
//
// A line that waits gives up after 20 s in which the title, the status bar, the queue and the texts of a dialog did not change, and prints TIMEOUT; then, and when there is no such file or button, the run ends: nothing more is pressed. "[keys] end" is the last line of a run that has reached its end; a run in which
// the interface does not react for 20 s prints HANG.
//---------------------------------------------------------------------------
#include <QCloseEvent>
#include <QtTest/QtTest>
#include <QtWidgets>

#include <atomic>
#include <thread>
#ifndef _WIN32
#include <unistd.h>
#endif

namespace
{
QStringList lines;
std::atomic<int> beat{0};
qint64 worst = 0;

void out(const QString & s) { fprintf(stdout, "%s\n", s.toUtf8().constData()); fflush(stdout); }

QMainWindow * mainWindow()
{
  for (QWidget * w : QApplication::topLevelWidgets()) if (auto * m = qobject_cast<QMainWindow *>(w); m != nullptr && m->isVisible() && m->findChild<QSplitter *>() != nullptr) return m;
  return nullptr;
}
QPointer<QWidget> lastWindow;
QWidget * top()
{
  if (auto * p = QApplication::activePopupWidget()) return p;
  if (auto * m = QApplication::activeModalWidget()) return m;
  if (auto * a = QApplication::activeWindow()) { lastWindow = a; return a; }
  return lastWindow != nullptr && lastWindow->isVisible() ? lastWindow.data() : mainWindow();       // (the window a dialog belonged to gets the focus back)
}
QString plain(QString s) { return s.remove('&'); }
bool isPanel(QTableView * v) { for (QWidget * p = v; p != nullptr; p = p->parentWidget()) if (qobject_cast<QDockWidget *>(p) != nullptr) return false; return true; }
QList<QTableView *> panels()
{
  QList<QTableView *> r;
  if (QMainWindow * m = mainWindow()) for (QTableView * v : m->findChildren<QTableView *>()) if (v->isVisible() && v->window() == m && isPanel(v)) r << v;
  std::sort(r.begin(), r.end(), [](QWidget * a, QWidget * b) { return a->mapToGlobal(QPoint()).x() < b->mapToGlobal(QPoint()).x(); });
  return r;
}
QString described(QWidget * w)
{
  if (w == nullptr) return "nothing";
  QString t;
  if (auto * b = qobject_cast<QAbstractButton *>(w)) t = plain(b->text());
  if (auto * e = qobject_cast<QLineEdit *>(w)) t = e->text() + (e->hasSelectedText() ? " [sel:" + e->selectedText() + "]" : QString());
  if (auto * v = qobject_cast<QAbstractItemView *>(w)) t = v->currentIndex().sibling(v->currentIndex().row(), 0).data().toString();
  if (auto * c = qobject_cast<QComboBox *>(w)) t = c->currentText() + (c->lineEdit() != nullptr && c->lineEdit()->hasSelectedText() ? " [sel:" + c->lineEdit()->selectedText() + "]" : QString());
  if (auto * v = qobject_cast<QTableView *>(w)) if (const int i = (int)panels().indexOf(v); i >= 0) return QString("%1 panel <%2>").arg(i == 0 ? "left" : "right", t);
  return QString("%1#%2 <%3>").arg(w->metaObject()->className(), w->objectName(), t);
}
QWidget * find(const QString & n)
{
  QWidget * t = top(); if (t == nullptr) return nullptr;
  const QList<QWidget *> all = t->findChildren<QWidget *>();
  for (QWidget * w : all) if (w->objectName() == n && w->isVisible()) return w;
  for (QWidget * w : all) if (auto * b = qobject_cast<QAbstractButton *>(w)) if (b->isVisible() && plain(b->text()) == n) return w;
  for (QWidget * w : all) if (auto * b = qobject_cast<QAbstractButton *>(w)) if (b->isVisible() && b->toolTip().startsWith(n)) return w;
  return nullptr;
}
int rowOf(QAbstractItemView * v, const QString & name)
{
  if (v == nullptr || v->model() == nullptr) return -1;
  for (int i = 0; i < v->model()->rowCount(); ++i) if (v->model()->index(i, 0).data().toString() == name) return i;
  return -1;
}
QString statusBar() { QMainWindow * m = mainWindow(); QStatusBar * b = m == nullptr ? nullptr : m->findChild<QStatusBar *>(); return b == nullptr ? QString() : b->currentMessage(); }
QHash<QString, int> queueStates()
{
  QHash<QString, int> n;
  if (QMainWindow * m = mainWindow())
    for (auto * v : m->findChildren<QTableView *>())
      if (v->model() != nullptr && !isPanel(v) && v->model()->columnCount() == 7)
        for (int i = 0; i < v->model()->rowCount(); ++i) ++n[v->model()->index(i, 6).data().toString().section(':', 0, 0)];
  return n;
}
// everything the queue shows: while its numbers move, a transfer is slow, not stuck
QString queueText()
{
  QString s;
  if (QMainWindow * m = mainWindow())
    for (auto * v : m->findChildren<QTableView *>())
      if (v->model() != nullptr && !isPanel(v) && v->model()->columnCount() == 7)
        for (int i = 0; i < v->model()->rowCount(); ++i) for (int c = 0; c < 7; ++c) s += v->model()->index(i, c).data().toString() + "|";
  return s;
}
// ... and what the window in front says (that of an operation: the file it is at)
QString labels(QWidget * w)
{
  QString s;
  if (w != nullptr && qobject_cast<QMainWindow *>(w) == nullptr) for (auto * l : w->findChildren<QLabel *>()) s += l->text() + "|";
  return s;
}
QPoint at(QAbstractItemView * v, int row) { v->scrollTo(v->model()->index(row, 0)); return v->visualRect(v->model()->index(row, 0)).topLeft() + QPoint(30, 5); }
QPoint pressedAt; QPointer<QWidget> pressedOn;
void mouse(QEvent::Type type, QWidget * w, const QPoint & p, Qt::MouseButton b, Qt::MouseButtons down)
{ QMouseEvent e(type, QPointF(p), QPointF(w->mapToGlobal(p)), b, down, Qt::NoModifier); QApplication::sendEvent(w, &e); }

// Something is not as the script expects: it ends here. Going on would press the next keys in whatever is in front - Select All and Delete in the
// home directory of the server, when the directory of the test had not been opened.
[[noreturn]] void giveUp(const QString & why) { out(why); out("[keys] stopped"); fflush(nullptr); _exit(1); }

void step();
void next(int ms) { QTimer::singleShot(ms, qApp, [] { step(); }); }

// Lines that wait: true = it is so
bool arrived(const QString & c, const QString & a, QWidget * w, QAbstractItemView * list)
{
  if (c == "until" || c == "gone")
  {
    auto * box = qobject_cast<QMessageBox *>(w);                    // (has no title on macOS)
    return (w != nullptr && (w->windowTitle() + " " + w->metaObject()->className() + (box != nullptr ? " " + box->text() + " " + box->informativeText() : QString())).contains(a)) == (c == "until");
  }
  if (c == "untilrow") return rowOf(list, a) >= 0;
  if (c == "untilnorow") return list != nullptr && rowOf(list, a) < 0;
  if (c == "untillabel") return w != nullptr && labels(w).contains(a);
  if (c == "untilstatus") return statusBar().contains(a);
  if (c == "untiltext") { auto * t = w == nullptr ? nullptr : w->findChild<QPlainTextEdit *>(); return t != nullptr && t->toPlainText().contains(a); }
  int ended = 0; const QHash<QString, int> q = queueStates();
  for (const char * s : { "Completed", "Error", "Cancelled", "Skipped" }) ended += q.value(s);
  return ended >= a.toInt();
}

void step()
{
  ++beat;
  if (lines.isEmpty()) { out("[keys] end"); fflush(nullptr); _exit(0); }
  const QString line = lines.first(), c = line.section(' ', 0, 0), a = line.section(' ', 1);
  // the engine works: what a user types waits, too (but not in a question that comes up meanwhile)
  if (qApp->property("inputHeld").toBool() && QApplication::activeModalWidget() == nullptr) { next(20); return; }
  QWidget * w = top(), * f = QApplication::focusWidget();
  // The offscreen platform has no window manager: whoever is in front gets the focus, a moment later. (Nothing here may process events by
  // itself: a question that opened in there kept this script waiting for ever, which looked like a hang of the application.)
  if (w != nullptr && QApplication::activeWindow() == nullptr && QApplication::activePopupWidget() == nullptr)
  {
    static int tries = 0;
    w->activateWindow(); if (++tries % 5 == 0) QApplication::setActiveWindow(w);
    next(20); return;
  }
  auto * list = qobject_cast<QAbstractItemView *>(f);
  // (while a file is renamed in the list, the field with its name has the focus)
  if (list == nullptr && f != nullptr && f->objectName() == "rename" && f->parentWidget() != nullptr) list = qobject_cast<QAbstractItemView *>(f->parentWidget()->parentWidget());
  if (c.startsWith("until") || c == "gone")
  {
    // (as long as something goes on - "35% Deleting" - it is slow, not stuck: a busy machine deletes 18 files a second)
    static QElapsedTimer t; static bool on = false; static QString shown;
    if (const QString now = (w != nullptr ? w->windowTitle() : QString()) + "|" + statusBar() + "|" + queueText() + labels(w); !on || now != shown) { t.start(); on = true; shown = now; }
    if (!arrived(c, a, w, list) && t.elapsed() < 20000) { next(30); return; }
    if (t.elapsed() >= 20000) giveUp(QString("[keys] TIMEOUT %1 | in front: %2 | focus: %3 | status: %4").arg(line, w != nullptr ? w->windowTitle() : "-", described(f), statusBar()));
    on = false; lines.removeFirst(); next(60); return;
  }
  if (c == "timed")
  {
    lines.removeFirst(); if (f == nullptr) giveUp("[timed] no focus");
    static QElapsedTimer t; t.start();
    const QKeySequence k(a); QTest::keyClick(f, k[0].key(), k[0].keyboardModifiers());
    // (twice: what the key has queued, too)
    QTimer::singleShot(0, qApp, [a] { QTimer::singleShot(0, qApp, [a] { out(QString("[timed %1] %2 ms").arg(a).arg(t.elapsed())); next(120); }); });
    return;
  }
  lines.removeFirst();
  next(c == "wait" ? a.toInt() : c.isEmpty() || c.startsWith('#') ? 0 : 90);       // (first: what comes now may open a dialog and stay in it)
  if (c == "wait" || c.isEmpty() || c.startsWith('#')) return;
  if (c == "mark") { out("[mark] " + a); return; }
  if (c == "key" || c == "keypad")
  {
    const bool many = a.section('*', 1).toInt() > 0; const QKeySequence k(many ? a.section('*', 0, 0) : a);
    if (k.isEmpty() || k[0].key() == Qt::Key_unknown || k[0].key() == 0) giveUp("[key] unknown: " + a);       // (Qt 6.2's QTest aborts the program)
    for (int i = many ? a.section('*', 1).toInt() : 1; i > 0; --i)
    {
      QWidget * to = QApplication::activePopupWidget() != nullptr ? QApplication::activePopupWidget() : QApplication::focusWidget() != nullptr ? QApplication::focusWidget() : top();
      if (to == nullptr) giveUp("[key] nobody");
      QTest::keyClick(to, k[0].key(), k[0].keyboardModifiers() | (c == "keypad" ? Qt::KeypadModifier : Qt::NoModifier));
    }
    return;
  }
  if (c == "type") { if (f != nullptr) QTest::keyClicks(f, a); else giveUp("[type] no focus"); return; }
  if (c == "panel") { const QList<QTableView *> p = panels(); if (!p.isEmpty()) (a == "left" ? p.first() : p.last())->setFocus(); return; }
  if (c == "close") { if (w != nullptr) w->close(); return; }
  if (c == "quit") { QTimer::singleShot(0, qApp, [] { QCoreApplication::quit(); }); return; }
  if (c == "closemain") { 
    // (with a window in front, Qt 6.2 does not let close() through to the main window at all; newer ones do, and so does Quit of macOS's menu)
    if (QMainWindow * m = mainWindow()) { if (QApplication::activeModalWidget() == nullptr) m->close(); else { QCloseEvent e; QApplication::sendEvent(m, &e); } }
    return;
  }
  if (c == "click")
  {
    QWidget * b = find(a);
    if (b == nullptr) giveUp("[click] no " + a);
    if (!b->isEnabled()) out("[click] gray " + a);
    // (a check box is only as wide as its text)
    const bool box = qobject_cast<QCheckBox *>(b) != nullptr || qobject_cast<QRadioButton *>(b) != nullptr;
    QTest::mouseClick(b, Qt::LeftButton, Qt::NoModifier, box ? QPoint(8, b->height() / 2) : QPoint()); return;
  }
  if (c == "clickrow" || c == "press" || c == "dragto")
  {
    const bool with = c == "clickrow" && !a.isEmpty() && QString("^+!?").contains(a[0]); const QChar how = with ? a[0] : QChar(' ');
    const int row = rowOf(list, with ? a.mid(1) : a);
    if (row < 0) giveUp(QString("[%1] no %2").arg(c, a));
    const QPoint p = at(list, row);
    if (c == "press") { pressedOn = list->viewport(); pressedAt = p; mouse(QEvent::MouseButtonPress, pressedOn, p, Qt::LeftButton, Qt::LeftButton); return; }
    if (c == "dragto") { for (int i = 1; i <= 8 && pressedOn != nullptr; ++i) mouse(QEvent::MouseMove, pressedOn, pressedAt + (p - pressedAt) * i / 8, Qt::NoButton, Qt::LeftButton); return; }
    if (how == '?')
    {
      QTest::mouseClick(list->viewport(), Qt::RightButton, Qt::NoModifier, p);
      QContextMenuEvent e(QContextMenuEvent::Mouse, p, list->viewport()->mapToGlobal(p)); QApplication::sendEvent(list->viewport(), &e); return;
    }
    if (how == '!') { QTest::mouseClick(list->viewport(), Qt::LeftButton, Qt::NoModifier, p); QTest::mouseDClick(list->viewport(), Qt::LeftButton, Qt::NoModifier, p); return; }
    QTest::mouseClick(list->viewport(), Qt::LeftButton, how == '^' ? Qt::ControlModifier : how == '+' ? Qt::ShiftModifier : Qt::NoModifier, p); return;
  }
  if (c == "release") { if (pressedOn != nullptr) mouse(QEvent::MouseButtonRelease, pressedOn, pressedAt, Qt::LeftButton, Qt::NoButton); return; }
  if (c == "clickempty") { if (list != nullptr) QTest::mouseClick(list->viewport(), Qt::LeftButton, Qt::NoModifier, QPoint(30, list->viewport()->height() - 3)); return; }
  if (c == "where")
  {
    QPushButton * def = nullptr;
    if (w != nullptr) for (auto * b : w->findChildren<QPushButton *>()) if (b->isDefault() && b->isVisible()) def = b;
    out(QString("[where] window=<%1> focus=%2%3").arg(w != nullptr ? w->windowTitle() : "-", described(f), def != nullptr ? " default=<" + plain(def->text()) + (def->isEnabled() ? "" : " (gray)") + ">" : QString())); return;
  }
  if (c == "title") { if (QMainWindow * m = mainWindow()) out("[title] " + m->windowTitle()); return; }
  if (c == "text")
  {
    QStringList s;
    if (w != nullptr)
    {
      auto * box = qobject_cast<QMessageBox *>(w);              // (its two texts belong together)
      if (box != nullptr) s << (box->text() + " " + box->informativeText()).trimmed();
      for (auto * x : w->findChildren<QLabel *>()) if (box == nullptr && x->isVisible() && !x->text().isEmpty()) s << x->text();
      for (auto * x : w->findChildren<QLineEdit *>()) if (x->isVisible()) s << "{" + x->text() + "}";
      for (auto * x : w->findChildren<QPlainTextEdit *>()) if (x->isVisible()) s << "{" + x->toPlainText() + "}";
      for (auto * b : w->findChildren<QAbstractButton *>()) if (b->isVisible() && !b->text().isEmpty()) s << "[" + plain(b->text()) + (b->isEnabled() ? "" : " -") + (b->isChecked() ? " *" : "") + "]";
    }
    out("[text] " + s.join(" | ").replace('\n', "\\n")); return;
  }
  if (c == "box")
  {
    auto * b = qobject_cast<QMessageBox *>(w); if (b == nullptr) { out("[box] none"); return; }
    static const char * const icons[] = { "none", "information", "warning", "error", "question" };
    out(QString("[box] %1 <%2> <%3>").arg(icons[b->icon()], b->text(), b->informativeText()).replace('\n', "\\n")); return;
  }
  if (c == "status") { out("[status] " + statusBar()); return; }
  if (c == "list" || c == "count")
  {
    if (list == nullptr) { out(QString("[%1] the focus is on %2").arg(c, described(f))); return; }
    auto * sm = list->selectionModel(); int marked = 0; for (const QItemSelectionRange & r : sm->selection()) if (r.left() == 0) marked += r.height();
    if (c == "count") { out(QString("[count] %1 of %2 marked").arg(marked).arg(list->model()->rowCount())); return; }
    // "*" = marked, ">" = focused
    QStringList s;
    for (int i = 0; i < qMin(60, list->model()->rowCount()); ++i) s << QString(sm->isRowSelected(i, QModelIndex()) ? "*" : "") + (i == list->currentIndex().row() ? ">" : "") + list->model()->index(i, 0).data().toString();
    out("[list] " + s.join(", ")); return;
  }
  if (c == "place")
  {
    auto * t = qobject_cast<QTableView *>(f); if (t == nullptr) { out("[place] the focus is on " + described(f)); return; }
    const int now = t->currentIndex().row(), first = t->rowAt(0);
    out(QString("[place] <%1> %2, first <%3>").arg(t->currentIndex().sibling(now, 0).data().toString(), t->viewport()->rect().intersects(t->visualRect(t->currentIndex())) ? "seen" : "not seen", t->model()->index(first, 0).data().toString())); return;
  }
  if (c == "menu")
  {
    auto * m = qobject_cast<QMenu *>(QApplication::activePopupWidget());
    if (m == nullptr) { out("[menu] none"); return; }
    QStringList s; for (QAction * x : m->actions()) if (!x->isSeparator()) s << (x->isEnabled() ? "" : "-") + plain(x->text()).section('\t', 0, 0);
    out("[menu] " + s.join(" | ")); return;
  }
  if (c == "openmenu")
  {
    QMainWindow * m = mainWindow(); QList<QAction *> in = m != nullptr ? m->menuBar()->actions() : QList<QAction *>(); QMenu * found = nullptr;
    for (const QString & part : a.split('>'))
    {
      found = nullptr; for (QAction * x : in) if (x->menu() != nullptr && plain(x->text()).section('\t', 0, 0) == part) found = x->menu();
      if (found == nullptr) giveUp("[openmenu] no " + part);
      emit found->aboutToShow(); in = found->actions();
    }
    found->popup(m->mapToGlobal(QPoint(20, 40))); return;
  }
  if (c == "allmenus")
  {
    int n = 0;
    if (QMainWindow * m = mainWindow()) for (QMenu * x : m->findChildren<QMenu *>()) { ++n; emit x->aboutToShow(); }
    out(QString("[allmenus] %1").arg(n)); return;
  }
  if (c == "tip") { QWidget * b = find(a); out("[tip] " + (b != nullptr ? b->toolTip() : "no " + a)); return; }
  if (c == "queue")
  { const QHash<QString, int> q = queueStates(); QStringList s; for (auto i = q.begin(); i != q.end(); ++i) s << QString("%1=%2").arg(i.key()).arg(i.value()); s.sort(); out("[queue] " + s.join(" ")); return; }
  if (c == "lines")
  {
    if (auto * t = w == nullptr ? nullptr : w->findChild<QPlainTextEdit *>()) for (const QString & l : t->toPlainText().split('\n').mid(0, 60)) out("[lines] " + l.left(200));
    return;
  }
  if (c == "lag") { out(QString("[lag] %1 ms").arg(worst)); worst = 0; return; }
  if (c == "shot" || c == "mainshot") { if (QWidget * x = c == "shot" ? w : mainWindow()) x->grab().save(a); return; }
  if (c == "resize") { if (w != nullptr) w->resize(a.section('x', 0, 0).toInt(), a.section('x', 1).toInt()); return; }
  giveUp("[keys] unknown: " + line);
}

void started()
{
  static QElapsedTimer gap; gap.start();
  auto * pulse = new QTimer(qApp);
  QObject::connect(pulse, &QTimer::timeout, qApp, [] { ++beat; worst = qMax(worst, gap.restart()); });
  pulse->start(20);
  std::thread([] {
    int last = -1, still = 0;
    for (;;) { sleep(1); const int b = beat; still = b == last ? still + 1 : 0; last = b; if (still == 20) { fprintf(stdout, "[keys] HANG %d\n", (int)getpid()); fflush(stdout); } }
  }).detach();
  // From here on the application is one with a user: it asks, and waits for the answers.
  auto * ready = new QTimer(qApp);
  QObject::connect(ready, &QTimer::timeout, qApp, [ready] { if (mainWindow() == nullptr) return; ready->stop(); ready->deleteLater(); qunsetenv("QT_QPA_PLATFORM"); next(300); });
  ready->start(50);
}

__attribute__((constructor)) void load()
{
  if (getenv("FREESCP_KEYS") == nullptr) return;
  QFile f(QString::fromLocal8Bit(getenv("FREESCP_KEYS")));
  if (!f.open(QIODevice::ReadOnly)) { fprintf(stdout, "[keys] cannot read the script\n"); return; }
  lines = QString::fromUtf8(f.readAll()).split('\n'); while (!lines.isEmpty() && lines.last().isEmpty()) lines.removeLast();
  // (not in the programs FreeSCP starts)
  unsetenv("DYLD_INSERT_LIBRARIES"); unsetenv("LD_PRELOAD"); unsetenv("FREESCP_KEYS");
  qAddPreRoutine(started);
}
}
