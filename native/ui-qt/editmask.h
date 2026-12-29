//---------------------------------------------------------------------------
// editmask.h — WinSCP's "Edit file mask": the four lists a file mask is made of, and the "Edit..." button of a mask field.
//---------------------------------------------------------------------------
#ifndef WINSCP_UIQT_EDITMASK_H
#define WINSCP_UIQT_EDITMASK_H

#include <QString>

class QLineEdit;
class QPushButton;
class QWidget;

bool showEditMaskDialog(QWidget * parent, QString & mask);
QPushButton * editMaskButton(QLineEdit * field);       // to be placed next to the field

#endif
