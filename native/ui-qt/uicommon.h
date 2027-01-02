//---------------------------------------------------------------------------
// uicommon.h — small helpers shared by the Qt UI translation units.
//---------------------------------------------------------------------------
#ifndef WINSCP_UIQT_UICOMMON_H
#define WINSCP_UIQT_UICOMMON_H

#include <string>
#include <functional>
#include <QString>
#include <QStringList>
#include <QDialog>
#include <QGridLayout>
#include <QLabel>
#include <QMessageBox>
#include <QSpacerItem>
#include <QTimer>
#include <QTreeWidget>
#include <QListWidget>
#include <QAction>
#include <QLineEdit>
#include <QCheckBox>
#include <QRadioButton>
#include <QComboBox>
#include <QSpinBox>
#include <QAbstractButton>
#include <QListWidget>
#include <QPlainTextEdit>
#include <QPushButton>
#include <QPlainTextEdit>
#include <QCoreApplication>
#include <QLayout>
#include <QTabBar>

#include "helpbutton.h"
#include "messagetext.h"
#include "mnemonics.h"
#include "textcheck.h"
#include "translate.h"

inline QString u8(const std::string & s) { return QString::fromUtf8(s.c_str(), static_cast<qsizetype>(s.size())); }
inline std::string s8(const QString & s) { QByteArray b = s.toUtf8(); return std::string(b.constData(), static_cast<size_t>(b.size())); }

// True in headless/scripted runs (offscreen platform or one of the render/test hooks): no dialog may
// wait for a human there.
inline bool uiScripted()
{
  return qgetenv("QT_QPA_PLATFORM") == "offscreen" || !qEnvironmentVariableIsEmpty("WINSCP_SHOT")
      || !qEnvironmentVariableIsEmpty("WINSCP_DIALOG_SHOTS") || !qEnvironmentVariableIsEmpty("WINSCP_UITEST");
}

// WinSCP's message box, not the system's: macOS's alert does not repaint a button whose text changes ("Reconnect (5 s)"
// never counted down) and drops the warning sign.
inline void ownMessageBox(QMessageBox & box)
{
#if QT_VERSION >= QT_VERSION_CHECK(6, 6, 0)
  box.setOption(QMessageBox::Option::DontUseNativeDialog);
#else
  (void)box;
#endif
}

inline void setPlainInformativeText(QMessageBox & box, const QString & text);

// WinSCP's message box. Returns the clicked button.
// `icon`: how serious it is. Not given, a choice is a question and what can only be confirmed an error (as WinSCP's qtConfirmation and
// SimpleErrorDialog); see appWarning and appInformation. `never`: with "Never ask me again", set if that was ticked and the answer was Yes or OK.
// `def`: what Enter presses. As in WinSCP's questions that is Yes or OK, unless something would be lost that cannot be got back.
// Escape and the window's close button are Cancel, or No where there is no Cancel (WinSCP's CancelAnswer).
// In scripted runs it does not block: the text goes to the diagnostics output and `scripted`, or the default
// button (or the first "positive" one) is returned.
inline QMessageBox::StandardButton appMessage(
    QWidget * parent, const QString & title, const QString & text,
    QMessageBox::StandardButtons buttons = QMessageBox::Ok,
    QMessageBox::StandardButton def = QMessageBox::NoButton,
    QMessageBox::StandardButton scripted = QMessageBox::NoButton,
    QMessageBox::Icon icon = QMessageBox::NoIcon, bool * never = nullptr)
{
  if (uiScripted())
  {
    fprintf(stderr, "[dialog] %s: %s\n", title.toUtf8().constData(), text.toUtf8().constData());
    if ((buttons & QMessageBox::Ok) && !qEnvironmentVariableIsEmpty("WINSCP_MESSAGE_OK")) return QMessageBox::Ok;
    if ((buttons & QMessageBox::Cancel) && !qEnvironmentVariableIsEmpty("WINSCP_MESSAGE_CANCEL")) return QMessageBox::Cancel;
    if (scripted != QMessageBox::NoButton) return scripted;
    if (def != QMessageBox::NoButton) return def;
    for (QMessageBox::StandardButton b : { QMessageBox::Ok, QMessageBox::Yes, QMessageBox::Save, QMessageBox::Close, QMessageBox::Cancel })
      if (buttons & b) return b;
    return QMessageBox::Ok;
  }
  QMessageBox box(parent); ownMessageBox(box);
  box.setWindowTitle(title);
  if (icon == QMessageBox::NoIcon) icon = (buttons & ~(QMessageBox::Ok | QMessageBox::Close)) != 0 ? QMessageBox::Question : QMessageBox::Critical;
  box.setIcon(icon);
  box.setTextFormat(Qt::PlainText);      // file names and server messages are never markup
  QString main, more; splitMessage(text, main, more);
  box.setText(main);
  if (!more.isEmpty()) setPlainInformativeText(box, more);
  box.setStandardButtons(buttons);
  auto * ask = never != nullptr ? new QCheckBox(T("&Never ask me again")) : nullptr; if (ask != nullptr) box.setCheckBox(ask);
  if (def != QMessageBox::NoButton) box.setDefaultButton(def);
  // (Qt finds no answer for Escape among Yes and No, and does nothing)
  for (QMessageBox::StandardButton b : { QMessageBox::Cancel, QMessageBox::No, QMessageBox::Abort, QMessageBox::Ok }) if (buttons & b) { box.setEscapeButton(b); break; }
  const auto answer = static_cast<QMessageBox::StandardButton>(box.exec());
  if (ask != nullptr) *never = ask->isChecked() && (answer == QMessageBox::Ok || answer == QMessageBox::Yes);
  return answer;
}
inline QMessageBox::StandardButton appWarning(QWidget * parent, const QString & title, const QString & text, QMessageBox::StandardButtons buttons = QMessageBox::Ok,
                                              QMessageBox::StandardButton def = QMessageBox::NoButton, QMessageBox::StandardButton scripted = QMessageBox::NoButton)
{ return appMessage(parent, title, text, buttons, def, scripted, QMessageBox::Warning); }
inline void appInformation(QWidget * parent, const QString & title, const QString & text)
{ appMessage(parent, title, text, QMessageBox::Ok, QMessageBox::Ok, QMessageBox::NoButton, QMessageBox::Information); }

// Scripted runs: is `label` the button called `wanted`? Tests name it in English, whatever the language is.
inline bool sameLabel(const QString & label, const QString & wanted)
{ return label.compare(wanted, Qt::CaseInsensitive) == 0 || label.compare(T(wanted), Qt::CaseInsensitive) == 0; }

// ... or the menu entry: without its mnemonic, dots and shortcut
inline bool isCalled(const QString & shown, const QString & wanted)
{
  auto plain = [](const QString & s) { return s.section('\t', 0, 0).remove('&').remove(QChar(0x2026)); };
  return plain(shown) == wanted || plain(shown) == plain(T(wanted));
}

// A question of the engine (engine::ServerQuery, passed as a QueryView so this header does not
// need the bridge): WinSCP's message box with the engine's buttons. A button may press itself after
// a while (timeoutMs: its label counts down, "Reconnect (5 s)") and the question may answer itself
// (poll() true: returns -2). Returns the index of the button, -1 for none, -3 when the countdown
// ran out (the button timeoutIndex pressed itself: the caller decides what that means).
// Scripted runs: WINSCP_QUERY_ANSWER=<label> picks a button by its label (case-insensitive); else a
// question with a countdown runs for real (it ends by itself), any other gets its default button
// (the first one; Cancel for a changed host key). The question goes to the diagnostics output as
// "[query] <main instruction> [<buttons>] -> <answer>".
struct QueryView
{
  QString title;                 // "Warning", "Error", ... in the user's language
  QMessageBox::Icon icon = QMessageBox::Warning;
  bool changed = false;          // a changed host key: Cancel is the default button
  QString mainInstruction, message;
  QStringList buttons;
  int cancelIndex = -1;
  int defaultIndex = -1;         // the button Enter presses (-1: see askQuery)
  int timeoutMs = 0, timeoutIndex = -1;
  int pollMs = 0;
  std::function<bool()> poll;
  // Buttons that do something and leave the question open; >= 0: that one of `buttons` is the answer (engine::ServerQuery::extras)
  struct Extra { QString label; std::function<int(QString & said)> press; };
  QList<Extra> extras;
};
// Tooltips are drawn as rich text when they look like it: for names from a server, or from a file somebody sent
inline QString plainTip(const QString & text) { return Qt::mightBeRichText(text) ? "<span>" + text.toHtmlEscaped().replace('\n', "<br>") + "</span>" : text; }
// The second text of a message box, as it is. Its label does not take over the format of the first one in every version of Qt: with 6.2
// a "<!--" in a command hid the rest of it, in the very question whether it may be run.
inline void setPlainInformativeText(QMessageBox & box, const QString & text)
{
  box.setTextFormat(Qt::PlainText);
  box.setInformativeText(QString(" "));
  if (auto * l = box.findChild<QLabel *>("qt_msgbox_informativelabel")) { l->setTextFormat(Qt::PlainText); l->setOpenExternalLinks(false); }
  box.setInformativeText(text);
  if (auto * l = box.findChild<QLabel *>("qt_msgbox_informativelabel")) l->setTextFormat(Qt::PlainText);
}
inline int askQuery(QWidget * parent, const QueryView & q)
{
  QMessageBox box(parent); ownMessageBox(box);
  box.setWindowTitle(q.title);
  box.setIcon(q.icon);
  box.setTextFormat(Qt::PlainText);
  box.setText(q.mainInstruction.isEmpty() ? q.message : q.mainInstruction);
  if (!q.mainInstruction.isEmpty() && !q.message.isEmpty()) setPlainInformativeText(box, q.message);
  // the indented lines (fingerprints) are to be compared by eye: never broken in two
  if (auto * info = box.findChild<QLabel *>("qt_msgbox_informativelabel"))
  {
    int widest = 0;
    for (const QString & line : q.message.split('\n')) if (line.size() > 1 && line[0].isSpace()) widest = qMax(widest, info->fontMetrics().horizontalAdvance(line));
    // (a message box computes its own size from its layout: only something in the layout makes it wider)
    if (auto * grid = qobject_cast<QGridLayout *>(box.layout()); grid && widest > 0)
      grid->addItem(new QSpacerItem(qMin(widest + 130, 800), 0), grid->rowCount(), 0, 1, grid->columnCount());
  }
  QList<QPushButton *> pushed;
  for (int i = 0; i < q.buttons.size(); i++)
    pushed.append(box.addButton(q.buttons[i], i == q.cancelIndex ? QMessageBox::RejectRole : QMessageBox::AcceptRole));
  // a changed key is a possible attack: Cancel is the default there, so that Enter accepts nothing
  if (q.changed && q.cancelIndex >= 0) box.setDefaultButton(pushed[q.cancelIndex]);
  else if (q.defaultIndex >= 0 && q.defaultIndex < pushed.size()) box.setDefaultButton(pushed[q.defaultIndex]);
  else if (q.timeoutIndex >= 0) box.setDefaultButton(pushed[q.timeoutIndex]);
  else if (!pushed.isEmpty()) box.setDefaultButton(pushed[0]);
  if (q.cancelIndex >= 0) box.setEscapeButton(pushed[q.cancelIndex]); else if (pushed.size() == 1) box.setEscapeButton(pushed[0]);
  int result = -1;
  auto press = [&](int i) -> int {
    QString said; const int a = q.extras[i].press(said);
    if (a < 0 && !said.isEmpty())
    {
      if (uiScripted()) fprintf(stderr, "[query] %s\n", said.toUtf8().constData());
      else { QMessageBox why(QMessageBox::Critical, T("Error"), said, QMessageBox::Ok, &box); why.setTextFormat(Qt::PlainText); why.exec(); }
    }
    return a; };
  for (int i = 0; i < q.extras.size(); i++)
  {
    auto * b = box.addButton(q.extras[i].label, QMessageBox::ActionRole); b->setAutoDefault(false);
    b->disconnect();                       // (a message box closes with any of its buttons)
    QObject::connect(b, &QPushButton::clicked, &box, [&, i] { if (const int a = press(i); a >= 0) { result = a; box.done(0); } });
  }
  // the countdown on the button that presses itself, and the poll that can close the question
  QTimer countdown, poller;
  int left = q.timeoutMs;
  auto label = [&] {
    if (q.timeoutIndex >= 0) pushed[q.timeoutIndex]->setText(QString("%1 (%2 s)").arg(q.buttons[q.timeoutIndex]).arg((left + 999) / 1000));
  };
  if (q.timeoutMs > 0 && q.timeoutIndex >= 0)
  {
    label();
    QObject::connect(&countdown, &QTimer::timeout, &box, [&] {
      left -= 250;
      if (left <= 0) { result = -3; countdown.stop(); box.done(0); return; }   // -3: the time ran out
      label();
    });
    countdown.start(250);
  }
  if (q.pollMs > 0 && q.poll)
  {
    QObject::connect(&poller, &QTimer::timeout, &box, [&] { if (q.poll()) { result = -2; poller.stop(); box.done(0); } });
    poller.start(q.pollMs);
  }
  const QString want = qEnvironmentVariable("WINSCP_QUERY_ANSWER");
  int chosen;
  if (uiScripted() && (q.timeoutMs <= 0 || !want.isEmpty()))
  {
    const QString shots = qEnvironmentVariable("WINSCP_DIALOG_SHOTS");
    if (!shots.isEmpty())
    {
      box.show();
      box.grab().save(shots + (q.changed ? "/query-changed.png" : "/query.png"));
      box.hide();
    }
    chosen = static_cast<int>(pushed.indexOf(static_cast<QPushButton *>(box.defaultButton())));   // what Enter would press
    if (!want.isEmpty())
    {
      chosen = -1;
      for (int i = 0; i < q.buttons.size(); i++)
        if (sameLabel(q.buttons[i], want)) chosen = i;
      for (int i = 0; i < q.extras.size(); i++) if (sameLabel(q.extras[i].label, want)) chosen = press(i);
      if (chosen < 0) chosen = q.cancelIndex;
    }
  }
  else
  {
    if (uiScripted() && !qEnvironmentVariableIsEmpty("WINSCP_DIALOG_SHOTS"))
    {
      static int shot = 0;
      const QString name = QString("/query-timed-%1.png").arg(++shot);
      QTimer::singleShot(300, &box, [&box, name] { box.grab().save(qEnvironmentVariable("WINSCP_DIALOG_SHOTS") + name); });
    }
    box.exec();
    chosen = (result != -1) ? result : static_cast<int>(pushed.indexOf(static_cast<QPushButton *>(box.clickedButton())));
  }
  if (uiScripted() && !qEnvironmentVariableIsEmpty("FREESCP_LANG")) fprintf(stderr, "[icon] %d\n", static_cast<int>(q.icon));
  if (uiScripted())
    fprintf(stderr, "[query] %s [%s] -> %s\n", (q.mainInstruction.isEmpty() ? q.message.section('\n', 0, 0) : q.mainInstruction).toUtf8().constData(),
            q.buttons.join('|').toUtf8().constData(),
            chosen >= 0 ? q.buttons[chosen].toUtf8().constData() : chosen == -2 ? "(answered by itself)"
            : (chosen == -3 && q.timeoutIndex >= 0) ? q.buttons[q.timeoutIndex].toUtf8().constData() : "(none)");
  return chosen;
}

// exec() a dialog. Dev/test affordance: with WINSCP_DIALOG_SHOTS=<dir> the dialog is rendered to
// <dir>/<name>.png shortly after it opens and then closed - accepted if <name> is listed in
// WINSCP_DIALOG_ACCEPT (comma separated), rejected otherwise - so every dialog can be looked at and
// driven without a human.
//
// WINSCP_DIALOG_SET="<dialog>.<objectName>=<value>;..." fills in the dialog first (line edits, check
// boxes "1"/"0", combo boxes by text or index, spin boxes), so a scripted run goes through the real
// dialog - its validation included - instead of around it.
inline void applyDialogPresets(QDialog & d, const QString & name)
{
  const QStringList sets = qEnvironmentVariable("WINSCP_DIALOG_SET").split(';', Qt::SkipEmptyParts);
  for (const QString & kv : sets)
  {
    const QString key = kv.section('=', 0, 0), value = kv.section('=', 1);
    if (key.section('.', 0, 0) != name) continue;
    const QString obj = key.section('.', 1);
    if (auto * w = d.findChild<QWidget *>(obj); w != nullptr && w->property("color").isValid()) { w->setProperty("color", value); continue; }     // ColorButton
    if (auto * e = d.findChild<QLineEdit *>(obj)) { e->setText(value); continue; }
    if (auto * e = d.findChild<QPlainTextEdit *>(obj)) { e->setPlainText(QString(value).replace("\\n", "\n")); continue; }
    if (auto * c = d.findChild<QCheckBox *>(obj)) { c->setChecked(value != "0"); continue; }
    if (auto * b = d.findChild<QPushButton *>(obj)) { for (int i = 0; i < qMax(1, value.toInt()); ++i) b->click(); continue; }
    if (auto * l = d.findChild<QListWidget *>(obj)) { l->setCurrentRow(value.toInt()); continue; }
    if (auto * r = d.findChild<QRadioButton *>(obj)) { if (value != "0") r->setChecked(true); continue; }
    if (auto * c = d.findChild<QComboBox *>(obj))
    {
      // a combo box that is typed into takes the value as text ("1000" is a group id, not the 1000th item)
      bool isNum = false; const int ix = value.toInt(&isNum);
      if (isNum && !c->isEditable()) c->setCurrentIndex(ix); else c->setCurrentText(!c->isEditable() && c->findText(value) < 0 ? T(value) : value);          // (named in English)
      continue;
    }
    if (auto * t = d.findChild<QPlainTextEdit *>(obj)) { t->setPlainText(QString(value).replace("\\n", "\n")); continue; }
    if (auto * sp = d.findChild<QSpinBox *>(obj)) { sp->setValue(value.toInt()); continue; }
    if (auto * b = d.findChild<QAbstractButton *>(obj)) { b->click(); continue; }           // may open another dialog
    if (auto * a = d.findChild<QAction *>(obj)) { a->trigger(); continue; }                 // an entry of a button's menu
    if (auto * t = d.findChild<QTreeWidget *>(obj))        // "2", or "0.1" for the second entry in the first one
    {
      auto * it = t->topLevelItem(value.section('.', 0, 0).toInt());
      if (it != nullptr && value.contains('.')) it = it->child(value.section('.', 1).toInt());
      t->setCurrentItem(it); continue;
    }
    if (auto * l = d.findChild<QListWidget *>(obj)) { l->setCurrentRow(value.toInt()); continue; }
    fprintf(stderr, "[dialog] %s: no field named %s\n", name.toUtf8().constData(), obj.toUtf8().constData());
  }
}

// A dialog cannot be made so small that its texts or tabs are cut off (Qt forgets how high texts of several lines get when it is narrower).
inline void keepTextsVisible(QDialog & d)
{
  for (QTabBar * t : d.findChildren<QTabBar *>()) t->setUsesScrollButtons(false);
  QLayout * l = d.layout(); if (l == nullptr || !l->hasHeightForWidth()) return;
  l->activate();
  const int w = qMax(d.minimumWidth(), d.testAttribute(Qt::WA_Resized) ? qMin(d.width(), d.sizeHint().width()) : d.sizeHint().width());
  d.setMinimumSize(w, qMax(d.minimumHeight(), l->totalMinimumHeightForWidth(w)));
}
// The width of a column: `width` for the English title, more if a translated one needs it
inline int columnFor(const QWidget * view, const QString & title, int width)
{ return translate::current() == "EN" ? width : qMax(width, view->fontMetrics().horizontalAdvance(title) + 18); }

// What is selected, for a filter that compares names byte by byte. macOS takes "é" in one character and in two for the same name, and its programs
// write either: both, or the file on the other side would not be recognized as the same one.
inline std::vector<std::string> selectedNames(const QStringList & names)
{
  std::vector<std::string> r;
  for (const QString & n : names)
  {
    r.push_back(s8(n));
#ifdef Q_OS_MACOS
    for (const QString & x : { n.normalized(QString::NormalizationForm_C), n.normalized(QString::NormalizationForm_D) }) if (x != n) r.push_back(s8(x));
#endif
  }
  return r;
}

inline int execDialog(QDialog & d, const QString & name)
{
  helpbutton::attach(d, name);
  keepTextsVisible(d);
  const QString dir = qEnvironmentVariable("WINSCP_DIALOG_SHOTS");
  if (!dir.isEmpty() || uiScripted())      // scripted without a shots directory: just do not wait for a human
  {
    const bool accept = qEnvironmentVariable("WINSCP_DIALOG_ACCEPT").split(',').contains(name);
    // (what is pressed in it may open another dialog, which has to be over first)
    QTimer::singleShot(60, &d, [&d, dir, name, accept] { applyDialogPresets(d, name); QTimer::singleShot(190, &d, [&d, dir, name, accept] {
      // WINSCP_DIALOG_SIZE=min: as small as it can be made; <w>x<h>: that size
      if (const QString size = qEnvironmentVariable("WINSCP_DIALOG_SIZE"); !size.isEmpty())
      { if (size == "min") d.resize(d.minimumSizeHint().expandedTo(d.minimumSize())); else d.resize(size.section('x', 0, 0).toInt(), size.section('x', 1).toInt()); QCoreApplication::processEvents(); }
      if (!dir.isEmpty()) d.grab().save(dir + "/" + name + ".png");
      // WINSCP_DIALOG_DUMP=1: what the named fields hold (and a drop-down's choices), for scripted checks
      if (!qEnvironmentVariableIsEmpty("WINSCP_DIALOG_DUMP"))
      {
        for (QComboBox * c : d.findChildren<QComboBox *>())
          if (!c->objectName().isEmpty())
          {
            QStringList items; for (int i = 0; i < c->count(); ++i) items << c->itemText(i);
            fprintf(stdout, "[field] %s.%s=<%s> items=<%s>\n", name.toUtf8().constData(), c->objectName().toUtf8().constData(),
                    c->currentText().toUtf8().constData(), items.join("|").toUtf8().constData());
          }
        for (QLineEdit * e : d.findChildren<QLineEdit *>())
          if (!e->objectName().isEmpty() && !e->objectName().startsWith("qt_"))
            fprintf(stdout, "[field] %s.%s=<%s>%s\n", name.toUtf8().constData(), e->objectName().toUtf8().constData(), e->text().toUtf8().constData(), e->echoMode() == QLineEdit::Password ? " dots" : "");
        for (QPlainTextEdit * e : d.findChildren<QPlainTextEdit *>())
          if (!e->objectName().isEmpty())
            fprintf(stdout, "[field] %s.%s=<%s>\n", name.toUtf8().constData(), e->objectName().toUtf8().constData(), e->toPlainText().replace('\n', "\\n").toUtf8().constData());
        for (QTreeWidget * t : d.findChildren<QTreeWidget *>())
          if (t->objectName() == "checksums" || t->objectName() == "tags")
          {
            QStringList l; for (int i = 0; i < t->topLevelItemCount(); ++i) l << t->topLevelItem(i)->text(0) + " " + t->topLevelItem(i)->text(1);
            fprintf(stdout, "[field] %s.%s=<%s>\n", name.toUtf8().constData(), t->objectName().toUtf8().constData(), l.join("|").toUtf8().constData());
          }
        for (QCheckBox * c : d.findChildren<QCheckBox *>())
          if (!c->objectName().isEmpty())
            fprintf(stdout, "[field] %s.%s=<%d>%s\n", name.toUtf8().constData(), c->objectName().toUtf8().constData(), c->isChecked() ? 1 : 0, c->isEnabled() ? "" : " disabled");
        fflush(stdout);
      }
      if (!qEnvironmentVariableIsEmpty("FREESCP_LANG")) { fprintf(stdout, "[mnemonics] %s twice=<%s>\n", name.toUtf8().constData(), mnemonics::clashes(&d).join(" ; ").toUtf8().constData());
        fprintf(stdout, "[cutoff] %s <%s>\n", name.toUtf8().constData(), cutOffTexts(&d).join(" ; ").toUtf8().constData()); fflush(stdout); }
      if (!accept) { d.reject(); return; }
      // A dialog that checks its input on OK names that button "dialogOk": click it, so the checks
      // run as they do for a user; if it refuses (the message went to the diagnostics output), cancel.
      if (auto * ok = d.findChild<QPushButton *>("dialogOk")) { ok->click(); if (d.isVisible()) d.reject(); }
      else d.done(QDialog::Accepted);
    }); });
  }
  return d.exec();
}

// The name of a tab with two local panels (WinSCP: GetLocalBrowserSessionTitle)
inline QString localTabName(const QString & left, const QString & right)
{
  auto last = [](QString d) { while (d.size() > 1 && d.endsWith('/')) d.chop(1); return d == "/" || d.isEmpty() ? QString("/") : d.section('/', -1); };
  return last(left) + " \xE2\x80\x93 " + last(right);
}

#endif
