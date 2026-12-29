//---------------------------------------------------------------------------
// power.cpp — see power.h
//---------------------------------------------------------------------------
#include "power.h"

#include <QProcess>
#include <cstdio>

#include "uicommon.h"

namespace
{
bool run(const char * what, const QString & program, const QStringList & arguments, QString * error)
{
  if (uiScripted()) { fprintf(stdout, "[power] %s: %s %s\n", what, program.toUtf8().constData(), arguments.join(' ').toUtf8().constData()); fflush(stdout); return true; }
  QProcess p; p.setProcessChannelMode(QProcess::MergedChannels);
  p.start(program, arguments);
  const bool done = p.waitForFinished(30000);
  if (done && p.exitStatus() == QProcess::NormalExit && p.exitCode() == 0) return true;
  if (error) { *error = QString::fromLocal8Bit(p.readAll()).trimmed(); if (error->isEmpty()) *error = p.errorString(); }
  return false;
}
}

namespace power
{
#ifdef Q_OS_MACOS
bool sleep(QString * error) { return run("sleep", "/usr/bin/pmset", { "sleepnow" }, error); }
// by way of the system's own dialogue with the applications, not "shutdown", which needs an administrator and asks nobody
bool shutDown(QString * error) { return run("shut down", "/usr/bin/osascript", { "-e", "tell application \"System Events\" to shut down" }, error); }
#else
bool sleep(QString * error) { return run("sleep", "systemctl", { "suspend" }, error); }
bool shutDown(QString * error) { return run("shut down", "systemctl", { "poweroff" }, error); }
#endif
}
