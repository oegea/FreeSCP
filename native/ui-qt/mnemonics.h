//---------------------------------------------------------------------------
// mnemonics.h - no letter twice in a menu or a dialog, in a translated interface.
//
// The translations come from many hands, and what is together in a menu or a dialog here is not what was together in WinSCP. Delphi's
// menus deal with that by themselves (AutoHotkeys); Qt only steps through those with the same letter. When a menu or a dialog opens, the
// first one with a letter keeps it, and the others get another letter of theirs. English is as it is written.
//---------------------------------------------------------------------------
#ifndef WINSCP_UIQT_MNEMONICS_H
#define WINSCP_UIQT_MNEMONICS_H

#include <QStringList>

class QAction;
class QWidget;

namespace mnemonics {

void install();                                  // after translate::setup(); nothing in English
QStringList distinct(const QStringList & texts, QString & taken);     // `taken`: letters in use before and after
void resolve(const QList<QAction *> & menu);
void resolve(QWidget * dialog);
QStringList clashes(QWidget * dialog);           // for scripted checks: letters that are there twice

}

#endif
