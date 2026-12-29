//---------------------------------------------------------------------------
// siteadvanced.h — WinSCP's "Advanced Site Settings" (source/forms/SiteAdvanced.dfm).
//---------------------------------------------------------------------------
#ifndef WINSCP_UIQT_SITEADVANCED_H
#define WINSCP_UIQT_SITEADVANCED_H

#include "enginebridge.h"

class QWidget;

// Edits the advanced members of `o`; its protocol decides which pages and options there are. True on OK.
bool showSiteAdvanced(QWidget * parent, engine::ConnectOptions & o);

#endif
