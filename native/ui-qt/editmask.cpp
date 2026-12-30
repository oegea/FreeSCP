//---------------------------------------------------------------------------
// editmask.cpp — see editmask.h (WinSCP's EditMask form)
//---------------------------------------------------------------------------
#include "editmask.h"

#include <QCheckBox>
#include <QDialog>
#include <QDialogButtonBox>
#include <QGridLayout>
#include <QGroupBox>
#include <QLabel>
#include <QLineEdit>
#include <QPlainTextEdit>
#include <QPushButton>
#include <QSignalBlocker>
#include <QVBoxLayout>

#include "enginebridge.h"
#include "uicommon.h"

bool showEditMaskDialog(QWidget * parent, QString & mask)
{
  engine::FileMaskParts parts;
  std::string err;
  if (!engine::splitFileMask(s8(mask), parts, &err)) { appMessage(parent, T("Edit file mask"), T("The file mask is not valid:\n%1", u8(err))); return false; }

  QDialog d(parent); d.setWindowTitle(T("Edit file mask")); d.resize(560, 520);
  auto * lay = new QVBoxLayout(&d);
  auto list = [](const char * name, const std::vector<std::string> & lines) {
    auto * e = new QPlainTextEdit; e->setObjectName(name); e->setTabChangesFocus(true); e->setMinimumHeight(70);
    QStringList l; for (const std::string & x : lines) l << u8(x);
    e->setPlainText(l.join('\n'));
    return e;
  };
  auto group = [&](const QString & title, const QString & include, const QString & exclude, QPlainTextEdit * in, QPlainTextEdit * out) {
    auto * box = new QGroupBox(title); auto * g = new QGridLayout(box);
    auto * a = new QLabel(include), * b = new QLabel(exclude); a->setBuddy(in); b->setBuddy(out);
    g->addWidget(a, 0, 0); g->addWidget(b, 0, 1); g->addWidget(in, 1, 0); g->addWidget(out, 1, 1);
    lay->addWidget(box, 1);
    return g;
  };
  auto * inFiles = list("includeFiles", parts.includeFiles), * outFiles = list("excludeFiles", parts.excludeFiles);
  auto * inDirs = list("includeDirectories", parts.includeDirectories), * outDirs = list("excludeDirectories", parts.excludeDirectories);
  group(T("Files masks"), T("&Include files:"), T("&Exclude files:"), inFiles, outFiles);
  auto * dirs = group(T("Directories masks"), T("I&nclude directories:"), T("E&xclude directories:"), inDirs, outDirs);
  auto * all = new QCheckBox(T("&All (do not recurse)")); all->setObjectName("excludeAll"); dirs->addWidget(all, 2, 1);
  auto * maskBox = new QGroupBox(T("Mask")); auto * ml = new QVBoxLayout(maskBox);
  auto * shown = new QLabel; shown->setObjectName("mask"); shown->setTextFormat(Qt::PlainText); shown->setWordWrap(true); shown->setTextInteractionFlags(Qt::TextSelectableByMouse);
  shown->setMinimumHeight(shown->fontMetrics().lineSpacing() * 2);
  ml->addWidget(shown); lay->addWidget(maskBox);
  auto * bb = new QDialogButtonBox(QDialogButtonBox::Ok | QDialogButtonBox::Cancel);
  bb->button(QDialogButtonBox::Ok)->setObjectName("dialogOk");
  auto * clear = bb->addButton(T("&Clear"), QDialogButtonBox::ResetRole); clear->setObjectName("clear"); clear->setAutoDefault(false);
  auto * hint = new QLabel(T("Mask hints")); hint->setStyleSheet("color: gray;");
  hint->setToolTip(T("* matches any number of characters.\n? matches exactly one character.\n[abc] matches one character from the set.\n[a-z] matches one character from the range.\nExample: *.html; photo??.png\n \n"
                   ">size matches file larger than size\n<size matches file smaller than size\n>yyyy-mm-dd matches file modified after the date\n<yyyy-mm-dd matches file modified before the date\nExample: *.zip>1G; <2012-01-21\n \n"
                   "Mask can be extended with path mask.\nExample: */public_html/*.html"));
  lay->addWidget(hint); lay->addWidget(bb);

  QString result; bool valid = true;
  auto read = [&] {
    auto lines = [](QPlainTextEdit * e) { std::vector<std::string> v; for (const QString & l : e->toPlainText().split('\n')) if (!l.trimmed().isEmpty()) v.push_back(s8(l.trimmed())); return v; };
    engine::FileMaskParts p;
    p.includeFiles = lines(inFiles); p.excludeFiles = lines(outFiles); p.includeDirectories = lines(inDirs); p.excludeDirectories = lines(outDirs);
    std::string text, why;
    valid = engine::composeFileMask(p, text, &why);
    result = u8(text); shown->setText(valid ? result : u8(why));
    // (WinSCP) the box follows what is typed
    const QString x = outDirs->toPlainText().trimmed();
    const QSignalBlocker block(all); all->setChecked(x == "*" || x == "*/");
  };
  QString kept;                                    // what was there before "All"
  for (QPlainTextEdit * e : { inFiles, outFiles, inDirs, outDirs }) QObject::connect(e, &QPlainTextEdit::textChanged, &d, read);
  QObject::connect(all, &QCheckBox::toggled, &d, [&](bool on) { if (on) { kept = outDirs->toPlainText(); outDirs->setPlainText("*"); } else outDirs->setPlainText(kept); });
  QObject::connect(clear, &QPushButton::clicked, &d, [&] { kept.clear(); for (QPlainTextEdit * e : { inFiles, outFiles, inDirs, outDirs }) e->clear(); });
  read();
  QObject::connect(bb, &QDialogButtonBox::rejected, &d, &QDialog::reject);
  QObject::connect(bb, &QDialogButtonBox::accepted, &d, [&] { if (valid) d.accept(); else appMessage(&d, T("Edit file mask"), T("The file mask is not valid:\n%1", shown->text())); });
  if (execDialog(d, "editmask") != QDialog::Accepted) return false;
  mask = result;
  return true;
}

QPushButton * editMaskButton(QLineEdit * field)
{
  auto * b = new QPushButton(T("&Edit\xE2\x80\xA6")); b->setObjectName(field->objectName() + "Edit"); b->setAutoDefault(false);
  QObject::connect(b, &QPushButton::clicked, field, [field] { QString m = field->text().trimmed(); if (showEditMaskDialog(field->window(), m)) { field->setText(m); field->setFocus(); } });
  return b;
}
