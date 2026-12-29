// dragout.cpp — see dragout.h; everywhere but on macOS (dragout_mac.mm)
#include "dragout.h"
#include "dragfiles.h"
#include "uicommon.h"

namespace dragout {
bool start(QWidget *, const QList<Item> &, const Write &, const std::function<void()> &) { return false; }
bool collect(const QList<Item> &, const Write &, const QString &, const std::function<void(const QStringList &)> &) { return false; }
QString staging(const QString & dir, QString & error)
{
  std::string e; const std::string r = dragfiles::stagingIn(s8(dir), e);
  error = u8(e); return u8(r);
}
}
