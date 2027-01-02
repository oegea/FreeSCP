//---------------------------------------------------------------------------
// history.h - fields that remember what was entered in them, in a drop-down list (WinSCP's THistoryComboBox): file masks and directories.
//---------------------------------------------------------------------------
#ifndef WINSCP_UIQT_HISTORY_H
#define WINSCP_UIQT_HISTORY_H

#include <QComboBox>
#include <QCompleter>
#include <QDialog>
#include <QLineEdit>
#include <QSettings>
#include <QStringList>

#include "consoletext.h"

namespace history
{
// The lists are WinSCP's: one of the masks for all dialogs, and the directories by what they are for
inline const char * const Mask = "Mask", * const LocalTarget = "LocalTarget", * const RemoteTarget = "RemoteTarget", * const LocalDirectory = "LocalDirectory", * const RemoteDirectory = "RemoteDirectory";

inline QStringList list(const QString & key) { return QSettings().value("history/" + key).toStringList(); }
inline void remember(const QString & key, const QString & text)
{
  if (text.trimmed().isEmpty()) return;
  // (commands, and what is entered for them: not with a password in it, as in the console)
  if ((key == "CustomCommand" || key == "ExternalEditor" || key.startsWith("extension/")) && !console::forHistory(text)) return;
  QStringList l = list(key); l.removeAll(text); l.prepend(text);
  while (l.size() > 30) l.removeLast();
  QSettings().setValue("history/" + key, l);
}
// Puts the field into a drop-down with its history; it stays the same field (its name, its signals). What is in it when the dialog is accepted is
// remembered - or when remember() is called.
inline QComboBox * dropDown(QDialog * dialog, QLineEdit * edit, const QString & key)
{
  const QString text = edit->text();
  auto * box = new QComboBox; box->setEditable(true); box->setInsertPolicy(QComboBox::NoInsert);
  box->setMinimumWidth(edit->minimumWidth()); box->setMaximumWidth(edit->maximumWidth()); box->setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Fixed); box->setSizeAdjustPolicy(QComboBox::AdjustToMinimumContentsLengthWithIcon);
  edit->setMinimumWidth(0); edit->setMaximumWidth(QWIDGETSIZE_MAX);       // (it would lie over the arrow)
  box->setLineEdit(edit); box->setCompleter(nullptr);
  if (!edit->objectName().isEmpty()) box->setObjectName(edit->objectName() + "History");       // (for the tests)
  box->addItems(list(key)); box->setCurrentIndex(-1); box->setEditText(text);
  if (dialog != nullptr) QObject::connect(dialog, &QDialog::accepted, box, [edit, key] { if (edit->isEnabled() && !edit->isReadOnly()) remember(key, edit->text()); });
  return box;
}
}

#endif
