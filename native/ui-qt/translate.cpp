//---------------------------------------------------------------------------
// translate.cpp - see translate.h.
//---------------------------------------------------------------------------
#include "translate.h"

#include <QCoreApplication>
#include <QFile>
#include <QHash>
#include <QJsonDocument>
#include <QJsonObject>
#include <QLocale>
#include <QRegularExpression>
#include <QSet>
#include <QTranslator>
#include <unordered_map>

// rtlcompat: LoadStr() asks here first. Set once, before the engine's threads exist; read only afterwards.
extern const wchar_t * (*winscp_translate_resstr)(int id);

namespace {

struct Language { const char * code; const char * locale; const char * name; };
// WinSCP's code, the locale it is for, the name in that language. Only those gentranslations.py keeps.
const Language kLanguages[] = {
  { "EN", "en", "English" }, { "BE", "be", "Беларуская" }, { "BG", "bg", "Български" }, { "CA", "ca", "Català" }, { "CS", "cs", "Čeština" },
  { "DA", "da", "Dansk" }, { "DE", "de", "Deutsch" }, { "ES", "es", "Español" }, { "FI", "fi", "Suomi" }, { "FR", "fr", "Français" },
  { "HR", "hr", "Hrvatski" }, { "HU", "hu", "Magyar" }, { "IS", "is", "Íslenska" }, { "IT", "it", "Italiano" }, { "JP", "ja", "日本語" },
  { "KO", "ko", "한국어" }, { "LT", "lt", "Lietuvių" }, { "MK", "mk", "Македонски" }, { "NL", "nl", "Nederlands" }, { "NO", "nb", "Norsk" },
  { "PL", "pl", "Polski" }, { "PT", "pt-BR", "Português (Brasil)" }, { "PTG", "pt-PT", "Português (Portugal)" }, { "RO", "ro", "Română" },
  { "RU", "ru", "Русский" }, { "SK", "sk", "Slovenčina" }, { "SL", "sl", "Slovenščina" }, { "SRL", "sr", "Srpski (latinica)" },
  { "SV", "sv", "Svenska" }, { "TA", "ta", "தமிழ்" }, { "TR", "tr", "Türkçe" }, { "CHS", "zh-Hans", "简体中文" }, { "CH", "zh-Hant", "繁體中文" },
};

QString g_code = "EN";
QHash<QString, QString> g_ui, g_loose;          // g_loose: by loose()
std::unordered_map<int, std::u16string> g_engine;

const wchar_t * engineText(int id)
{
  const auto i = g_engine.find(id);
  return i == g_engine.end() ? nullptr : reinterpret_cast<const wchar_t *>(i->second.c_str());      // wchar_t has 2 bytes here
}

// Capitals do not matter, but for the first: "file" in a sentence is not "File" alone
QString loose(const QString & key) { return key.left(1) + key.mid(1).toLower(); }

void load(const QString & path)
{
  QFile f(path);
  if (!f.open(QIODevice::ReadOnly)) return;
  const QJsonObject all = QJsonDocument::fromJson(f.readAll()).object(), ui = all["ui"].toObject(), en = all["engine"].toObject();
  for (auto i = ui.begin(); i != ui.end(); ++i) if (!i.value().toString().isEmpty()) { g_ui.insert(i.key(), i.value().toString()); g_loose.insert(loose(i.key()), i.value().toString()); }
  for (auto i = en.begin(); i != en.end(); ++i) if (!i.value().toString().isEmpty()) g_engine[i.key().toInt()] = i.value().toString().toStdU16String();
}

const QRegularExpression & tail() { static const QRegularExpression r(QStringLiteral("(\\s*(\\.\\.\\.|\\x{2026}|:))+$")); return r; }

// Texts of Qt itself that can be seen here. Nothing else of Qt is asked for in the tables: its names for things might be ours for others.
const char * const kQtTexts[] = {
  // buttons of message boxes and dialogs
  TN("OK"), TN("Cancel"), TN("&Yes"), TN("&No"), TN("Yes to &All"), TN("N&o to All"), TN("Save"), TN("&Save"), TN("Save All"), TN("Open"), TN("&Open"), TN("Close"), TN("&Close"),
  TN("Apply"), TN("Reset"), TN("Help"), TN("Discard"), TN("Don't Save"), TN("Abort"), TN("Retry"), TN("Ignore"), TN("Restore Defaults"),
  // the menu of an edit box, a spin box
  TN("&Undo"), TN("&Redo"), TN("Cu&t"), TN("&Copy"), TN("&Paste"), TN("Delete"), TN("Select All"), TN("&Select All"), TN("Copy &Link Location"), TN("&Step up"), TN("Step &down"),
  // macOS's application menu
  TN("Services"), TN("Hide %1"), TN("Hide Others"), TN("Show All"), TN("Preferences\xE2\x80\xA6"), TN("Settings\xE2\x80\xA6"), TN("Quit %1"), TN("About %1"),
  // choosing colors and files, where the system has no dialog for it
  TN("Select Color"), TN("&Basic colors"), TN("&Custom colors"), TN("&Add to Custom Colors"), TN("&Pick Screen Color"), TN("Hu&e:"), TN("&Sat:"), TN("&Val:"), TN("&Red:"), TN("&Green:"), TN("Bl&ue:"), TN("&HTML:"),
  TN("Look in:"), TN("&Choose"), TN("File &name:"), TN("Files of type:"), TN("&Directory:"), TN("Directory:"), TN("Back"), TN("Forward"), TN("Parent Directory"), TN("List View"), TN("Detail View"), TN("Create New Folder"),
  TN("&New Folder"), TN("New Folder"), TN("&Rename"), TN("&Delete"), TN("Show &hidden files"), TN("All Files (*)"), TN("Name"), TN("Size"), TN("Type"), TN("Kind"), TN("Date Modified"),
  TN("%1 already exists.\nDo you want to replace it?"),
};

// "key:": not to be mistaken for WinSCP's "Left" and "Up". A language without them shows the English names.
const char * const kKeyNames[] = { TN("key:Shift"), TN("key:Del"), TN("key:Ins"), TN("key:Enter"), TN("key:Backspace"), TN("key:Left"), TN("key:Right"), TN("key:Up"), TN("key:Down"), TN("key:Home"), TN("key:End"), TN("key:PgUp"), TN("key:PgDown"), TN("key:Space") };
QString keyName(const QString & english)
{
  static const QSet<QString> known = [] { QSet<QString> r; for (const char * t : kKeyNames) r << QString::fromUtf8(t); return r; }();
  const QString k = "key:" + (english == "Delete" ? QString("Del") : english);
  return known.contains(k) ? g_ui.value(k, english) : english;
}

class QtTexts : public QTranslator
{
public:
  using QTranslator::QTranslator;
  QString translate(const char * context, const char * source, const char *, int) const override
  {
    if (qstrcmp(context, "QShortcut") == 0) { const QString e = QString::fromUtf8(source), t = keyName(e); return t == e ? QString() : t; }
    static const QSet<QString> ours = [] { QSet<QString> r; for (const char * t : kQtTexts) r << QString::fromUtf8(t); return r; }();
    const QString english = QString::fromUtf8(source);
    if (!ours.contains(english)) return QString();              // null: Qt's own text
    const QString t = ::translate::text(english);
    return t == english ? QString() : t;
  }
  bool isEmpty() const override { return false; }
};

} // namespace

namespace translate {

QString key(const QString & english)
{
  QString k = english;
  static const QRegularExpression mark("&(?=\\S)");             // ("Privacy & Security": to be read)
  k.replace("&&", QChar(0)).remove(mark).replace(QChar(0), "&");
  return k.remove(tail()).trimmed();
}

QString keyNames(const QString & keys)
{
  QStringList parts = keys.split('+');
  for (QString & p : parts) p = keyName(p);
  return parts.join('+');
}
QString keyNamesIn(const QString & sentence)
{
  static const QRegularExpression inBrackets("(?<=\\()(?:(?:Ctrl|Shift|Alt|Meta)\\+)*(?:Del|Delete|Ins|Enter|Backspace|Left|Right|Up|Down|Home|End|PgUp|PgDown|Space|F\\d+|[^\\s\\w()]|\\w)(?=\\))");
  if (!sentence.contains('(')) return sentence;
  QString out; qsizetype at = 0;
  for (auto i = inBrackets.globalMatch(sentence); i.hasNext(); )
  { const auto m = i.next(); out += sentence.mid(at, m.capturedStart() - at) + keyNames(m.captured()); at = m.capturedEnd(); }
  return out + sentence.mid(at);
}

QString text(const QString & english)
{
  if (g_ui.isEmpty() || english.isEmpty()) return english;
  if (const auto exact = g_ui.constFind(english); exact != g_ui.constEnd()) { if (key(english) == english && !exact->contains('&') && !tail().match(*exact).hasMatch()) return *exact; }
  const int tab = english.contains('\n') ? -1 : english.indexOf('\t');       // (a tab in a table is not a shortcut's)
  const QString words = tab < 0 ? english : english.left(tab), shortcut = tab < 0 ? QString() : english.mid(tab);
  const QString k = key(words);
  auto found = g_ui.constFind(k);
  if (found == g_ui.constEnd()) { found = g_loose.constFind(loose(k)); if (found == g_loose.constEnd()) return english; }
  QString t = *found;
  const auto had = tail().match(t);
  if (had.hasMatch()) t.truncate(had.capturedStart());
  const auto wants = tail().match(words);
  if (wants.hasMatch()) t += wants.captured();
  // a mnemonic only where the English text has one: elsewhere '&' would be shown
  static const QRegularExpression marked("&(?=[^\\s&])");
  const bool mnemonic = QString(words).remove("&&").contains(marked);
  if (mnemonic && !QString(t).remove("&&").contains('&'))          // WinSCP lets Delphi choose one; which it is in the end: mnemonics.h
  {
    qsizetype i = 0; while (i < t.size() && !t[i].isLetter()) ++i;
    if (i < t.size() && t[i].script() < QChar::Script_Hangul) t.insert(i, '&');
  }
  if (!mnemonic) t.replace("&&", QChar(0)).remove('&').replace(QChar(0), words.contains("&&") ? "&&" : "&");
#ifdef Q_OS_MACOS
  return t + shortcut;                          // (the menu bar reads it, and shows the symbols of the keys)
#else
  return t + (shortcut.isEmpty() ? shortcut : "\t" + keyNames(shortcut.mid(1)));
#endif
}

QString number(long long n) { return QLocale().toString(static_cast<qlonglong>(n)); }
QString Arg::number(long long n) { return translate::number(n); }
void setupNumbers(bool test)
{
  const QString locales = qEnvironmentVariable("FREESCP_TEST_LOCALES");
  if (!locales.isEmpty()) QLocale::setDefault(QLocale(locales.section(',', 0, 0).replace('-', '_')));
  else if (test) QLocale::setDefault(QLocale(QLocale::English, QLocale::UnitedStates));
}

QString format(const QString & text, std::initializer_list<Arg> args)
{
  QString out; out.reserve(text.size() + 32);
  for (qsizetype i = 0; i < text.size(); ++i)
  {
    if (text[i] == '%')
    {
      const bool grouped = i + 1 < text.size() && text[i + 1] == 'L';
      const qsizetype at = i + (grouped ? 2 : 1); const int n = at < text.size() ? text[at].digitValue() : -1;
      if (n >= 1 && n <= static_cast<int>(args.size())) { const Arg & a = *(args.begin() + (n - 1)); out += grouped ? a.grouped : a.plain; i = at; continue; }
    }
    out += text[i];
  }
  return out;
}

QString choose(const QStringList & locales)
{
  for (const QString & l : locales)
  {
    const QString want = QString(l).replace('_', '-').toLower();
    if (want.startsWith("zh")) return want.contains("hant") || want.contains("tw") || want.contains("hk") || want.contains("mo") ? "CH" : "CHS";
    for (const Language & k : kLanguages) if (want == QString(k.locale).toLower()) return k.code;
    const QString base = want.section('-', 0, 0);
    if (base == "no" || base == "nn") return "NO";
    if (base == "pt") return want == "pt" ? "PT" : "PTG";
    for (const Language & k : kLanguages) if (base == k.locale) return k.code;
  }
  return "EN";
}

QString automatic()
{
  const QString test = qEnvironmentVariable("FREESCP_TEST_LOCALES");
  return choose(test.isEmpty() ? QLocale::system().uiLanguages() : test.split(','));
}

void installForQt() { if (g_code != "EN") QCoreApplication::installTranslator(new QtTexts(QCoreApplication::instance())); }

QString name(const QString & code) { for (const Language & k : kLanguages) if (code == k.code) return QString::fromUtf8(k.name); return code; }

void setup(const QString & setting)
{
  g_ui.clear(); g_loose.clear(); g_engine.clear(); g_code = "EN"; winscp_translate_resstr = nullptr;
  QString code;
  for (const Language & k : kLanguages) if (setting == k.code) code = k.code;
  if (code.isEmpty()) code = automatic();
  if (code == "EN") return;
  load(":/i18n/" + code + ".json"); load(":/i18n/own_" + code + ".json");
  if (g_ui.isEmpty()) return;
  g_engine[-1] = text("Cancel").toStdU16String();          // (rtlcompat: Consts.hpp)
  g_code = code; winscp_translate_resstr = engineText;
}

QString current() { return g_code; }

QList<QPair<QString, QString>> languages()
{
  QList<QPair<QString, QString>> r;
  for (const Language & k : kLanguages) r.append({ k.code, QString::fromUtf8(k.name) });
  return r;
}

}
