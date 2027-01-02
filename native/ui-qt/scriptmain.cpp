//---------------------------------------------------------------------------
// scriptmain.cpp — see scriptmain.h.
//---------------------------------------------------------------------------
#include "scriptmain.h"
#include "scriptrunner.h"
#include "cloudstorage.h"
#include "launcherenv.h"
#include "secrets.h"
#include "sites.h"
#include "transferdialog.h"
#include "translate.h"
#include "uicommon.h"

#include <QCoreApplication>
#include <QFileInfo>
#include <QSettings>

namespace scriptmain
{
static std::vector<std::string> argumentsOf(int argc, char ** argv) { return argc > 1 ? std::vector<std::string>(argv + 1, argv + argc) : std::vector<std::string>(); }

bool wanted(int argc, char ** argv) { return scriptrunner::wanted(argumentsOf(argc, argv)); }

int run(int argc, char ** argv)
{
  const std::vector<std::string> arguments = argumentsOf(argc, argv);       // (Qt takes out what it knows)
  int one = 1;
  QCoreApplication app(one, argv);
  // the same settings as the interface, see main()
  QCoreApplication::setOrganizationName(!qEnvironmentVariableIsEmpty("WINSCP_SETTINGS_ORG") ? qEnvironmentVariable("WINSCP_SETTINGS_ORG")
                                        : qgetenv("QT_QPA_PLATFORM") == "offscreen" ? QString("WinSCP-native-port-test") : QString("WinSCP-native-port"));
  app.setApplicationName("WinSCP");
  app.setApplicationVersion(FREESCP_VERSION);
  presets::noteSettingsFile();
  launcherenv::restore();
  cloudstorage::setup();
  // English, unless FREESCP_LANG says something else: what a script prints is read by other programs
  translate::setup(qEnvironmentVariableIsEmpty("FREESCP_LANG") ? QString("EN") : qEnvironmentVariable("FREESCP_LANG"));
  engine::setTranslator([](const std::string & english) { return s8(translate::text(u8(english))); });
  secrets::setConsole([](const QString & prompt, QString & given) {
    std::string answer;
    if (!scriptrunner::askHidden(s8(prompt), answer)) return false;
    given = u8(answer);
    return true;
  });

  scriptrunner::Host host;
  host.version = FREESCP_VERSION;
  // (the AppImage is known by its own name, not by that of what is in it)
  host.program = s8(QFileInfo(qEnvironmentVariableIsEmpty("APPIMAGE") ? QString::fromLocal8Bit(argv[0]) : qEnvironmentVariable("APPIMAGE")).fileName());
  for (const QString & name : savedSiteNames()) host.sites.push_back(s8(name));
  host.site = [](const std::string & name, bool withSecrets, engine::ConnectOptions & o) { return loadSite(u8(name), o, withSecrets); };
  host.transfer = [] {
    QStringList problems; const presets::Store s = presets::load(&problems);
    for (const QString & p : problems) fprintf(stderr, "%s\n", s8(p).c_str());
    return presets::settingsOf(s, QString()); };
  host.change = [](const std::string & name, const engine::ConnectOptions & before, const engine::ConnectOptions & after) {
    const SiteUpdate u = updateSite(u8(name), before, after);
    return u == SiteUpdate::Same ? 0 : u == SiteUpdate::Changed ? 1 : u == SiteUpdate::WouldMix ? -2 : -1; };
  return scriptrunner::run(arguments, host);
}
}
