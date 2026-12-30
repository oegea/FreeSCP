//---------------------------------------------------------------------------
// queuespeed.h - the speed limit of transfers in the queue, also while they run (WinSCP's QueueItemSpeedAction).
//---------------------------------------------------------------------------
#ifndef WINSCP_UIQT_QUEUESPEED_H
#define WINSCP_UIQT_QUEUESPEED_H

#include <QList>

class QMenu;

namespace queuespeed
{
// The entry "Speed" with WinSCP's choices, for those of these items that have not ended
void fillMenu(QMenu & menu, const QList<int> & ids);
}

#endif
