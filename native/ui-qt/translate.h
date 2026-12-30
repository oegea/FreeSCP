//---------------------------------------------------------------------------
// translate.h - the interface in the user's language.
//
// Texts are looked up by their English original in i18n/<LANG>.json (WinSCP's translations, native/tools/gentranslations.py) and
// i18n/own_<LANG>.json (texts only FreeSCP has, and better words for some of WinSCP's). What is not found stays English. A text is found
// without its mnemonic, a trailing "...", ":" and a keyboard shortcut after a tab, these are put back as the English text has them; and
// with other capitals ("Word wrap", "Word Wrap") if it begins with the same one.
//
//   T("Queue")                                            a text
//   T("Copied %1 of %2 item(s) to '%3'", ok, all, dir)    a sentence: never put together from pieces, another language orders them differently
//   n == 1 ? T("%1 file", n) : T("%1 files", n)           plurals: two whole sentences
//   TN("Upload")                                          only marks a text of a table; whoever shows it calls T(table[i])
//
// Never decide by a translated text (item->text() == "Upload"): keep an id beside it. native/tools/checktexts.py looks for texts that
// are not marked, and for those without a Spanish translation.
//---------------------------------------------------------------------------
#ifndef WINSCP_UIQT_TRANSLATE_H
#define WINSCP_UIQT_TRANSLATE_H

#include <QList>
#include <QPair>
#include <QString>
#include <initializer_list>
#include <type_traits>

#include "textmark.h"

namespace translate {

// "" = the system's language; else a code of languages(), "EN" = English. (FREESCP_TEST_LOCALES="ca,es": what the system says, in tests.) Before the first window; the engine's messages follow.
void setup(const QString & setting);
QString current();                            // the code in use, "EN" if none
QList<QPair<QString, QString>> languages();   // code, its own name
// The language for a list of locale names ("es-ES", "ca"), best first. "EN" when none is there.
QString choose(const QStringList & locales);
QString automatic();                          // ... for the system's
// Which separators numbers get: those of the system's settings. In tests English ones, or of the first of FREESCP_TEST_LOCALES. Once, before the first window.
void setupNumbers(bool test);
QString number(long long n);                  // "1.206"
QString name(const QString & code);           // "Español"
QString text(const QString & english);
QString key(const QString & english);         // what is looked up (as key() in gentranslations.py)
// The names of the keys in "Ctrl+Shift+Del" as they are on this language's keyboards ("Ctrl+Mayús+Supr"); in a sentence only what is in brackets: "Back (Alt+Left)".
QString keyNames(const QString & keys);
QString keyNamesIn(const QString & sentence);
// Qt's own texts: standard buttons, menus of edit boxes, macOS's application menu. After setup(), once.
void installForQt();

// What a sentence is filled in with. In one pass: a file named "%2" stays "%2" (QString::arg() after arg() would replace it).
struct Arg
{
  QString plain, grouped;                     // %1, %L1 (digits grouped as in the system's settings)
  Arg(const QString & s) : plain(s), grouped(s) {}
  Arg(const char * s) : plain(QString::fromUtf8(s)), grouped(plain) {}
  Arg(QChar c) : plain(c), grouped(c) {}
  template <class N, class = std::enable_if_t<std::is_integral_v<N>>> Arg(N n) : plain(QString::number(n)), grouped(number(static_cast<long long>(n))) {}
private:
  static QString number(long long n);
};
QString format(const QString & text, std::initializer_list<Arg> args);

}

inline QString T(const char * english) { return translate::text(QString::fromUtf8(english)); }
inline QString T(const QString & english) { return translate::text(english); }
template <class... A> QString T(const char * english, const A &... args) { return translate::format(T(english), { translate::Arg(args)... }); }
// The same without looking it up: markup, what is not for people
template <class... A> QString filled(const char * text, const A &... args) { return translate::format(QString::fromUtf8(text), { translate::Arg(args)... }); }

#endif
