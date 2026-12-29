//---------------------------------------------------------------------------
// The lookup of translated texts (translate.h), and every language file: complete enough, and safe to format.
//---------------------------------------------------------------------------
#undef NDEBUG
#include <QCoreApplication>
#include <QFile>
#include <QJsonDocument>
#include <QJsonObject>
#include <QRegularExpression>
#include <cassert>
#include <cstdio>
#include "../translate.h"

extern const wchar_t * (*winscp_translate_resstr)(int id);
static QString engine(int id) { const wchar_t * t = winscp_translate_resstr ? winscp_translate_resstr(id) : nullptr; return t ? QString::fromUtf16(reinterpret_cast<const char16_t *>(t)) : QString(); }

int main(int c, char ** v)
{
  QCoreApplication app(c, v);
  using namespace translate;
  assert(key("&Find Files...") == "Find Files" && key("Search && &replace:") == "Search & replace" && key("a: b") == "a: b" && key("") == "");
  // English: everything as it is
  setup("EN"); assert(current() == "EN" && T("&Queue") == "&Queue" && winscp_translate_resstr == nullptr);
  setup("ES"); assert(current() == "ES");
  assert(T("Synchronize") == "Sincronizar" && T("New Site") == "Sitio nuevo");
  // the dots, colon, shortcut and mnemonic are those of the English text
  assert(!T("Find Files").contains('&') && !T("Find Files").endsWith("..."));
  assert(T("&Find Files\xE2\x80\xA6\tCtrl+Alt+F").endsWith(QString::fromUtf8("\xE2\x80\xA6\tCtrl+Alt+F")) && T("&Find Files\xE2\x80\xA6\tCtrl+Alt+F").count('&') == 1);
  assert(T("Hostname:").endsWith(':') && T("Hostname").endsWith(':') == false);
  assert(T("A text nobody has translated") == "A text nobody has translated" && T("") == "");
  assert(T("Import Sites") == "Importar sitios");            // own_ES.json
  assert(engine(104).startsWith("La conexi") && engine(999999).isNull());
  setup("XX"); setup("EN"); assert(T("Synchronize") == "Synchronize" && engine(104).isNull());
  // the system's language
  assert(choose({ "es-ES", "en" }) == "ES" && choose({ "ca_ES" }) == "CA" && choose({ "pt-BR" }) == "PT" && choose({ "pt-PT" }) == "PTG" && choose({ "pt-AO" }) == "PTG");
  assert(choose({ "zh-Hans-CN" }) == "CHS" && choose({ "zh-TW" }) == "CH" && choose({ "nn-NO" }) == "NO" && choose({ "ja" }) == "JP" && choose({ "gl-ES", "es-ES" }) == "ES");
  assert(choose({ "xx" }) == "EN" && choose({}) == "EN" && choose({ "en-GB", "es" }) == "EN");
  const QRegularExpression arg("%(?:\\d+:)?[-+ 0-9.]*[a-zA-Z]");
  setup("ES"); int n = 0;
  for (const auto & l : languages())
  {
    if (l.first == "EN") continue;
    setup(l.first); assert(current() == l.first);
    for (const char * t : { "Synchronize", "Preferences", "Queue", "Password:", "Cancel" }) if (T(t).isEmpty()) { printf("%s: %s is empty\n", qPrintable(l.first), t); return 1; }
    assert(engine(106).count("%s") == 1 && engine(106).count("%d") == 1);       // "Command '%s' failed with return code %d..."
    n++;
  }
  printf("translations: %d languages, all assertions passed\n", n);
  return 0;
}
