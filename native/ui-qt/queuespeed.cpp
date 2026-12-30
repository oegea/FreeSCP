//---------------------------------------------------------------------------
// queuespeed.cpp - see queuespeed.h
//---------------------------------------------------------------------------
#include "queuespeed.h"

#include <QActionGroup>
#include <QApplication>
#include <QInputDialog>
#include <QMenu>
#include <QSettings>
#include <QString>

#include "enginebridge.h"
#include "uicommon.h"

void queuespeed::fillMenu(QMenu & menu, const QList<int> & ids)
{
  QList<int> open; int now = -1;             // -1: they differ
  for (int id : ids)
  {
    int limit = 0;
    if (!engine::queueSpeed(id, limit)) continue;
    now = open.isEmpty() || now == limit ? limit : -1;
    open << id;
  }
  auto * speed = menu.addMenu(T("&Speed")); speed->setObjectName("queueSpeed"); speed->setEnabled(!open.isEmpty());
  speed->setToolTip(T("Change speed limit of selected queue item"));
  const auto set = [open](int limit) { for (int id : open) engine::queueSetSpeed(id, limit); };      // (one that has ended meanwhile is none of them)
  // TCustomWinConfiguration: from MaxSpeed down to MinSpeed, and what was entered last
  QList<int> choices = { 0, 1024, 512, 256, 128, 64, 32, 16, 8 };
  const int own = QSettings().value("queue/ownSpeed", 0).toInt();
  for (int more : { own, now }) if (more > 0 && !choices.contains(more)) choices.insert(1, more);
  auto * group = new QActionGroup(speed);
  for (int limit : choices)
  {
    QAction * a = speed->addAction(limit == 0 ? T("Unlimited") : T("%1 KB/s", limit), speed, [set, limit] { set(limit); });
    a->setCheckable(true); a->setChecked(limit == now); group->addAction(a);
  }
  speed->addSeparator();
  speed->addAction(T("&Other\xE2\x80\xA6"), speed, [set, now, parent = QApplication::activeWindow()] {
    bool ok = false;
    const int limit = QInputDialog::getInt(parent, T("Speed"), T("Speed limit in KB/s (0 = unlimited):"), qMax(0, now), 0, 2000000, 64, &ok);
    if (!ok) return;
    if (limit > 0) QSettings().setValue("queue/ownSpeed", limit);
    set(limit);
  });
}
