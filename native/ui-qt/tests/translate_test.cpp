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
#include "../messagetext.h"
#include "../mnemonics.h"
#include "../translate.h"

extern const wchar_t * (*winscp_translate_resstr)(int id);
static QString engine(int id) { const wchar_t * t = winscp_translate_resstr ? winscp_translate_resstr(id) : nullptr; return t ? QString::fromUtf16(reinterpret_cast<const char16_t *>(t)) : QString(); }

int main(int c, char ** v)
{
  QCoreApplication app(c, v);
  using namespace translate;
  assert(key("&Find Files...") == "Find Files" && key("Search && &replace:") == "Search & replace" && key("a: b") == "a: b" && key("") == "");
  // the first sentence of a message, but not the end of a sentence in a file's name
  auto parts = [](const char * t) { QString m, r; splitMessage(QString::fromUtf8(t), m, r); return m + "|" + r; };
  assert(parts("Failed.") == "Failed.|" && parts("File 'a. B? C' exists. Overwrite?") == "File 'a. B? C' exists.|Overwrite?" && parts("It doesn't exist. Create?") == "It doesn't exist.|Create?");
  assert(parts("Cannot read \"it's. No\":\nWhy.\nMore.") == "Cannot read \"it's. No\":|Why.\nMore." && parts("«A. B» no existe. ¿Crear?") == "«A. B» no existe.|¿Crear?" && parts("Version 1.2 is out, e.g. here.") == "Version 1.2 is out, e.g. here.|");
  assert(parts("Failed.\nUsing x.\nDenied.\n\nFailed.") == "Failed.|Using x.\nDenied." && parts("a 'quote. Never ends\nNext") == "a 'quote. Never ends|Next");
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
  // other capitals, but not another first letter; "&" to be read; the tab of a table is not a shortcut's
  assert(T("WORD WRAP") == T("Word Wrap") && T("word wrap") == "word wrap" && T("queue") == "queue");
  assert(key("Privacy & &Security && more") == "Privacy & Security & more" && !T("Privacy & Security").contains("&&"));
  assert(T("%1: %2 bytes\n%3: %4 bytes", "a", 1, "b", 2) == "a: 1 bytes\nb: 2 bytes");
  assert(T("Destination directory already contains file '%1'.\nChoose, if you want to overwrite the file or skip this transfer and keep existing file.\n \nNew:\t%2\nExisting:\t%3", "x", "y", "z").endsWith("\ty\nExistente:\tz"));
  // filled in in one pass: what a file is called is never taken for a placeholder
  assert(T("Move '%1' to '%2'?", "%2", "100%1") == QString::fromUtf8("\xC2\xBFMover \xC2\xAB%2\xC2\xBB a \xC2\xAB" "100%1\xC2\xBB?"));
  assert(filled("%L1 %1 %3 %", 5, "b") == "5 5 %3 %" && filled("%2%1", "a", "b") == "ba");
  // a mnemonic where the English text has one, also if the translation has none; and none where it has none
  assert(T("&Stop") == "&Detener" && T("Stop") == "Detener");
  // Qt's own
  translate::installForQt();
  assert(QCoreApplication::translate("QPlatformTheme", "&Yes") == QString::fromUtf8("&S\xC3\xAD") && QCoreApplication::translate("QPlatformTheme", "Discard") == "Descartar" && QCoreApplication::translate("X", "Something else") == "Something else");
  // mnemonics.h: the first one keeps its letter, no letter twice, nothing lost
  {
    QString taken = "Z";
    const QStringList r = mnemonics::distinct({ "&Copiar", "&Cortar\tCtrl+X", "&Zeta", "Sin", "&A && B", "&A" }, taken);
    assert(r[0] == "&Copiar" && r[1] == "C&ortar\tCtrl+X" && r[2] == "Z&eta" && r[3] == "Sin");
    QString all; for (QString t : r) { t.remove("&&"); if (const qsizetype i = t.indexOf('&'); i >= 0) { assert(!all.contains(t[i + 1].toUpper())); all += t[i + 1].toUpper(); } }
    assert(all.size() == 5 && QString(r[4]).replace("&&", "+").remove('&') == "A + B");
    QString none; assert(mnemonics::distinct({ "&a", "&a" }, none) == QStringList({ "&a", "&a" }));       // no other letter: as it was
    QString more; assert(mnemonics::distinct({ "&ab", "&a" }, more) == QStringList({ "a&b", "&a" }));      // the first one can take another
  }
  // the names of the keys: in a sentence only those in brackets
  assert(keyNames("Ctrl+Shift+Del") == "Ctrl+Mayús+Supr" && keyNames("Ctrl++") == "Ctrl++" && keyNames("F5") == "F5");
  assert(keyNamesIn("Atrás (Alt+Left)") == "Atrás (Alt+Izquierda)" && keyNamesIn("Up (Ctrl++) Left (x y)") == "Up (Ctrl++) Left (x y)" && keyNamesIn("a (Backspace), b (Shift+F2)") == "a (Retroceso), b (Mayús+F2)");
  assert(engine(104).startsWith("La conexi") && engine(499) == "&Reanudar" && engine(999999).isNull());
  setup("XX"); setup("EN"); assert(keyNames("Shift+Del") == "Shift+Del"); assert(T("Synchronize") == "Synchronize" && engine(104).isNull());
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
