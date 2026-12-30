//---------------------------------------------------------------------------
// editwith.h — WinSCP's Edit With...: an external editor for this one time, or to be remembered.
//---------------------------------------------------------------------------
#ifndef WINSCP_UIQT_EDITWITH_H
#define WINSCP_UIQT_EDITWITH_H

#include "externaleditor.h"

class QWidget;
bool showEditWithDialog(QWidget * parent, exteditor::Editor & editor, bool & remember);

#endif
