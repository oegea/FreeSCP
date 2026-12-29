//---------------------------------------------------------------------------
// overwrite.cpp — see overwrite.h
//---------------------------------------------------------------------------
#include "overwrite.h"

#include <QCheckBox>
#include <QDialog>
#include <QDialogButtonBox>
#include <QElapsedTimer>
#include <QGridLayout>
#include <QHBoxLayout>
#include <QLabel>
#include <QLineEdit>
#include <QLocale>
#include <QPushButton>
#include <QStyle>
#include <QTimer>
#include <QVBoxLayout>

#include "filepanel.h"
#include "uicommon.h"

namespace
{
typedef engine::TransferAnswer A;

// "New name": another name for the file, which must not be taken. "" = back to the question.
QString askNewName(QWidget * parent, const QString & name, const std::function<bool(const QString &)> & taken)
{
  QDialog d(parent); d.setWindowTitle(T("Transfer under different name")); d.setMinimumWidth(380);
  auto * lay = new QVBoxLayout(&d);
  auto * edit = new QLineEdit(name); edit->setObjectName("name");
  auto * label = new QLabel(T("&New name:")); label->setBuddy(edit);
  auto * bb = new QDialogButtonBox(QDialogButtonBox::Ok | QDialogButtonBox::Cancel);
  bb->button(QDialogButtonBox::Ok)->setObjectName("dialogOk");
  lay->addWidget(label); lay->addWidget(edit); lay->addWidget(bb);
  QObject::connect(bb, &QDialogButtonBox::rejected, &d, &QDialog::reject);
  QObject::connect(bb, &QDialogButtonBox::accepted, &d, [&] {
    const QString n = edit->text().trimmed();
    if (n.isEmpty() || n.contains('/') || n == "." || n == "..") { appMessage(&d, d.windowTitle(), T("Enter a file name (without \"/\").")); return; }
    if (n == name || (taken && taken(n))) { appMessage(&d, d.windowTitle(), QString("\"%1\" already exists, or it cannot be found out.").arg(n)); return; }
    d.accept();
  });
  edit->setFocus(); edit->selectAll();
  return execDialog(d, "newname") == QDialog::Accepted ? edit->text().trimmed() : QString();
}

// FREESCP_ASK="No;Yes to All;New name=x.txt": the answers of a scripted run, one after the other (in English, in every language); then Yes
bool scriptedAnswer(const engine::TransferQuestion & q, const std::function<bool(const QString &)> & taken, A & a)
{
  static QStringList answers = qEnvironmentVariable("FREESCP_ASK").split(';', Qt::SkipEmptyParts);
  const QString want = answers.isEmpty() ? QString("Yes") : answers.takeFirst();
  const QString label = want.section('=', 0, 0).remove('!');
  QStringList labels;
  a.answer = A::Cancel;
  for (const auto & b : q.buttons) { labels << u8(b.label); if (sameLabel(u8(b.label), label)) a.answer = b.answer; }
  a.neverAgain = want.endsWith('!');
  if (a.answer == A::Rename)
  {
    const QString n = want.section('=', 1);
    if (n == u8(q.file) || (taken && taken(n))) { fprintf(stdout, "[ask] the name %s is taken\n", n.toUtf8().constData()); a.answer = A::Cancel; }
    a.newName = s8(n);
  }
  fprintf(stdout, "[ask] %s | %s [%s] -> %s\n", q.mainInstruction.c_str(), u8(q.message).replace('\n', "\\n").replace('\t', ' ').toUtf8().constData(), labels.join('|').toUtf8().constData(),
          want.toUtf8().constData());
  fflush(stdout);
  return true;
}
}

engine::TransferAnswer askTransferQuestion(QWidget * parent, const engine::TransferQuestion & q, const std::function<bool(const QString &)> & taken)
{
  A result;
  QDialog d(parent); d.setWindowTitle(T("Confirm"));
  auto * lay = new QVBoxLayout(&d); lay->setContentsMargins(18, 16, 18, 14); lay->setSpacing(12);
  auto * top = new QHBoxLayout; lay->addLayout(top);
  auto * icon = new QLabel; icon->setPixmap(d.style()->standardIcon(QStyle::SP_MessageBoxQuestion).pixmap(48, 48)); icon->setAlignment(Qt::AlignTop); top->addWidget(icon); top->addSpacing(8);
  auto * text = new QVBoxLayout; top->addLayout(text, 1);
  auto * main = new QLabel(u8(q.mainInstruction)); main->setTextFormat(Qt::PlainText); main->setWordWrap(true); main->setMinimumWidth(440);
  { QFont f = main->font(); f.setBold(true); main->setFont(f); }
  text->addWidget(main);
  // "New:      \t12 bytes, 2026-02-01 10:11:12": the lines with tabs are a table, the times written as in the panels
  auto localTime = [](QString s) {
    static const QRegularExpression iso("(\\d{4})-(\\d\\d)-(\\d\\d)(?: (\\d\\d):(\\d\\d)(?::(\\d\\d))?)?$");
    const QRegularExpressionMatch m = iso.match(s);
    if (!m.hasMatch()) return s;
    const QDate day(m.captured(1).toInt(), m.captured(2).toInt(), m.captured(3).toInt());
    QString t = QLocale::system().toString(day, u8(panellogic::fourDigitYear(s8(QLocale::system().dateFormat(QLocale::ShortFormat)))));
    const QString shortTime = QLocale::system().timeFormat(QLocale::ShortFormat);
    if (!m.captured(4).isEmpty())
      t += " " + QLocale::system().toString(QTime(m.captured(4).toInt(), m.captured(5).toInt(), m.captured(6).toInt()), m.captured(6).isEmpty() ? shortTime : u8(panellogic::withSeconds(s8(shortTime))));
    return s.left(m.capturedStart()) + t;
  };
  QString plain; auto * table = new QGridLayout; table->setHorizontalSpacing(12); int rows = 0;
  for (const QString & line : u8(q.message).split('\n'))
  {
    if (!line.contains('\t')) { plain += (plain.isEmpty() ? "" : "\n") + line.trimmed(); continue; }
    auto * a = new QLabel(line.section('\t', 0, 0).trimmed()), * b = new QLabel(localTime(line.section('\t', 1).trimmed()));
    a->setTextFormat(Qt::PlainText); b->setTextFormat(Qt::PlainText);
    table->addWidget(a, rows, 0); table->addWidget(b, rows++, 1);
  }
  table->setColumnStretch(1, 1);
  auto * more = new QLabel(plain.trimmed()); more->setTextFormat(Qt::PlainText); more->setWordWrap(true); text->addWidget(more); text->addLayout(table);
  // Yes and its variants in the first row, No and its own below them
  auto * buttons = new QGridLayout; lay->addLayout(buttons); int column[2] = { 0, 0 };
  auto * never = new QCheckBox(T("&Never ask me again")); never->setObjectName("neverAgain");
  static const QHash<unsigned, QString> captions { { A::Yes, T("&Yes") }, { A::YesToAll, T("Yes to A&ll") }, { A::Newer, T("Ne&wer only") }, { A::No, T("&No") }, { A::NoToAll, T("N&o to All") }, { A::Rename, T("New na&me") }, { A::Cancel, T("&Cancel") } };
  bool more2 = false; for (const auto & b : q.buttons) more2 = more2 || b.answer == A::YesToAll;
  for (const auto & b : q.buttons)
  {
    // what comes with a text of its own (Append / Resume), or by itself (Yes / No / Cancel), is written as the engine has it
    const QString caption = captions.contains(b.answer) ? captions.value(b.answer) : u8(b.label) == "Append" ? T("A&ppend") : u8(b.label) == "Resume" ? T("&Resume") : u8(b.label);
    auto * p = new QPushButton(caption); p->setAutoDefault(b.answer == A::Yes); p->setDefault(b.answer == A::Yes);
    const int row = more2 && (b.answer == A::No || b.answer == A::NoToAll || b.answer == A::Rename || b.answer == A::Cancel) ? 1 : 0;
    buttons->addWidget(p, row, column[row]++);
    QObject::connect(p, &QPushButton::clicked, &d, [&, answer = b.answer] {
      if (answer == A::Rename) { const QString n = askNewName(&d, u8(q.file), taken); if (n.isEmpty()) return; result.newName = s8(n); }
      result.answer = answer; result.neverAgain = never->isChecked() && answer == A::Yes;
      d.accept();
    });
  }
  lay->addWidget(never);
  never->setVisible(q.neverAsk);
  never->setToolTip(T("With Yes: files are overwritten without asking. Preferences > Environment > Confirmations turns the question on again."));
  if (uiScripted())
  {
    if (const QString dir = qEnvironmentVariable("WINSCP_DIALOG_SHOTS"); !dir.isEmpty()) { d.show(); d.grab().save(dir + (q.overwrite ? "/overwrite.png" : "/appendorresume.png")); d.hide(); }
    // FREESCP_ASK_OPEN_MS: the window is really open for so long before the answer, with everything else going on behind it
    if (const int ms = qEnvironmentVariableIntValue("FREESCP_ASK_OPEN_MS"); ms > 0)
    {
      QElapsedTimer open; open.start();
      QTimer::singleShot(ms, &d, &QDialog::reject); d.exec(); result = A();
      fprintf(stdout, "[ask] was open for %s\n", open.elapsed() < ms + 1500 ? "as long as it should" : "too long");
    }
    scriptedAnswer(q, taken, result);
    return result;
  }
  d.exec();
  return result;                     // (closed: Cancel)
}

engine::TransferQuestion overwriteQuestion(const ExistingFile & f, bool remote)
{
  engine::TransferQuestion q;
  q.overwrite = q.neverAsk = true; q.file = s8(f.name); q.upload = remote;
  if (f.folder) q.mainInstruction = s8(QString("Directory '%1' already exists. Overwrite?").arg(f.name));
  else
  {
    q.mainInstruction = s8(QString(remote ? T("Overwrite remote file '%1'?") : T("Overwrite local file '%1'?")).arg(f.name));
    const auto line = [](qint64 size, std::int64_t time, bool seconds) { return QString("%L1 bytes, %2").arg(size).arg(formatPanelTime(time, seconds)); };
    q.message = s8(QString("Destination directory already contains file '%1'.\nChoose, if you want to overwrite the file or skip this transfer and keep existing file.\n \nNew:\t%2\nExisting:\t%3")
                   .arg(f.name, line(f.newSize, f.newTime, f.newSeconds), line(f.oldSize, f.oldTime, f.oldSeconds)));
  }
  q.buttons = { { A::Yes, s8(T("Yes")) }, { A::YesToAll, s8(T("Yes to All")) } };
  if (!f.folder) q.buttons.push_back({ A::Newer, s8(T("Newer only")) });
  for (const auto & b : std::vector<engine::TransferQuestion::Button>{ { A::No, s8(T("No")) }, { A::NoToAll, s8(T("No to All")) }, { A::Cancel, s8(T("Cancel")) } }) q.buttons.push_back(b);
  return q;
}

bool isNewer(const ExistingFile & f)
{
  if (f.newTime == 0 || f.oldTime == 0) return false;                     // not known: the existing one stays
  if (f.newSeconds && f.oldSeconds) return f.newTime > f.oldTime;
  return f.newTime / 60 > f.oldTime / 60;                                 // only as exact as both are
}
