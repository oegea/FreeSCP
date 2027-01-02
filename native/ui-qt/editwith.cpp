//---------------------------------------------------------------------------
// editwith.cpp — see editwith.h (WinSCP's Editor Preferences dialog in its "ad hoc" mode)
//---------------------------------------------------------------------------
#include "editwith.h"

#include <QCheckBox>
#include <QDialog>
#include <QDialogButtonBox>
#include <QFileDialog>
#include <QGroupBox>
#include <QHBoxLayout>
#include <QLabel>
#include <QLineEdit>
#include <QPushButton>
#include <QVBoxLayout>

#include "history.h"
#include "uicommon.h"

bool showEditWithDialog(QWidget * parent, exteditor::Editor & editor, bool & remember)
{
  QDialog d(parent); d.setWindowTitle(T("Editor")); d.setMinimumWidth(460);
  auto * lay = new QVBoxLayout(&d);
  auto * box = new QGroupBox(T("Editor")); auto * v = new QVBoxLayout(box);
  auto * command = new QLineEdit(u8(editor.command)); command->setObjectName("command");
#ifdef Q_OS_MACOS
  command->setPlaceholderText("/Applications/BBEdit.app");
  const QString start = "/Applications";
#else
  command->setPlaceholderText("gedit !.!");
  const QString start = "/usr/bin";
#endif
  auto * label = new QLabel(T("&External editor:")); label->setBuddy(command);
  auto * browse = new QPushButton(T("B&rowse\xE2\x80\xA6")); browse->setAutoDefault(false);
  auto * row = new QHBoxLayout; row->addWidget(history::dropDown(&d, command, "ExternalEditor"), 1); row->addWidget(browse);
  v->addWidget(label); v->addLayout(row);
  auto * keep = new QCheckBox(T("&Remember this editor")); keep->setObjectName("remember"); keep->setChecked(remember);
  auto * bb = new QDialogButtonBox(QDialogButtonBox::Ok | QDialogButtonBox::Cancel);
  bb->button(QDialogButtonBox::Ok)->setObjectName("dialogOk");
  lay->addWidget(box); lay->addWidget(keep); lay->addWidget(bb);
  QObject::connect(browse, &QPushButton::clicked, &d, [&d, command, start] {
    const QString f = QFileDialog::getOpenFileName(&d, T("Select editor"), start);
    if (!f.isEmpty()) command->setText(u8(exteditor::quoteIfNeeded(s8(f))));
  });
  QObject::connect(bb, &QDialogButtonBox::rejected, &d, &QDialog::reject);
  QObject::connect(bb, &QDialogButtonBox::accepted, &d, [&d, command] {
    if (exteditor::splitCommand(s8(command->text())).empty()) { appMessage(&d, T("Editor"), T("Enter the external editor's command, or select it with Browse.")); return; }
    d.accept();
  });
  if (execDialog(d, "editwith") != QDialog::Accepted) return false;
  editor.kind = exteditor::External; editor.command = s8(command->text().trimmed()); editor.mask = "*.*";
  remember = keep->isChecked();
  return true;
}
