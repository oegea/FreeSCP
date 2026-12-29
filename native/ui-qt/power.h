//---------------------------------------------------------------------------
// power.h — WinSCP's Queue > Once Empty > Sleep Computer / Shut Down Computer. Never carried out in a scripted run.
//---------------------------------------------------------------------------
#ifndef WINSCP_UIQT_POWER_H
#define WINSCP_UIQT_POWER_H

#include <QString>
namespace power
{
bool sleep(QString * error);
bool shutDown(QString * error);        // the other applications may still refuse (unsaved documents)
}

#endif
