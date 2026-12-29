//---------------------------------------------------------------------------
// translate.cpp - see translate.h.
//---------------------------------------------------------------------------
#include "translate.h"

#include <QFile>
#include <QHash>
#include <QJsonDocument>
#include <QJsonObject>
#include <QLocale>
#include <QRegularExpression>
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
QHash<QString, QString> g_ui;
std::unordered_map<int, std::u16string> g_engine;

const wchar_t * engineText(int id)
{
  const auto i = g_engine.find(id);
  return i == g_engine.end() ? nullptr : reinterpret_cast<const wchar_t *>(i->second.c_str());      // wchar_t has 2 bytes here
}

void load(const QString & path)
{
  QFile f(path);
  if (!f.open(QIODevice::ReadOnly)) return;
  const QJsonObject all = QJsonDocument::fromJson(f.readAll()).object(), ui = all["ui"].toObject(), en = all["engine"].toObject();
  for (auto i = ui.begin(); i != ui.end(); ++i) if (!i.value().toString().isEmpty()) g_ui.insert(i.key(), i.value().toString());
  for (auto i = en.begin(); i != en.end(); ++i) if (!i.value().toString().isEmpty()) g_engine[i.key().toInt()] = i.value().toString().toStdU16String();
}

const QRegularExpression & tail() { static const QRegularExpression r(QStringLiteral("(\\s*(\\.\\.\\.|\\x{2026}|:))+$")); return r; }

} // namespace

namespace translate {

QString key(const QString & english)
{
  QString k = english;
  k.replace("&&", QChar(0)).remove('&').replace(QChar(0), "&");
  return k.remove(tail()).trimmed();
}

QString text(const QString & english)
{
  if (g_ui.isEmpty() || english.isEmpty()) return english;
  if (const auto exact = g_ui.constFind(english); exact != g_ui.constEnd()) { if (key(english) == english && !exact->contains('&') && !tail().match(*exact).hasMatch()) return *exact; }
  const int tab = english.indexOf('\t');
  const QString words = tab < 0 ? english : english.left(tab), shortcut = tab < 0 ? QString() : english.mid(tab);
  const auto found = g_ui.constFind(key(words));
  if (found == g_ui.constEnd()) return english;
  QString t = *found;
  const auto had = tail().match(t);
  if (had.hasMatch()) t.truncate(had.capturedStart());
  const auto wants = tail().match(words);
  if (wants.hasMatch()) t += wants.captured();
  // a mnemonic only where the English text has one: elsewhere '&' would be shown
  const bool mnemonic = QString(words).remove("&&").contains('&');
  if (!mnemonic) t.replace("&&", QChar(0)).remove('&').replace(QChar(0), words.contains("&&") ? "&&" : "&");
  return t + shortcut;
}

QString Arg::number(long long n) { return QLocale().toString(static_cast<qlonglong>(n)); }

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

void setup(const QString & setting)
{
  g_ui.clear(); g_engine.clear(); g_code = "EN"; winscp_translate_resstr = nullptr;
  QString code;
  for (const Language & k : kLanguages) if (setting == k.code) code = k.code;
  if (code.isEmpty()) code = choose(QLocale::system().uiLanguages());
  if (code == "EN") return;
  load(":/i18n/" + code + ".json"); load(":/i18n/own_" + code + ".json");
  if (g_ui.isEmpty()) return;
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
