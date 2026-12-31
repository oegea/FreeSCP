//---------------------------------------------------------------------------
// keys.h - the keys that are not the same on every system or in both interfaces. The whole table, with WinSCP's: docs/keyboard-shortcuts.md
//
// Written as Qt does: "Ctrl" is the Command key on macOS, and "Meta" the Control key.
//---------------------------------------------------------------------------
#ifndef WINSCP_UIQT_KEYS_H
#define WINSCP_UIQT_KEYS_H

#include "translate.h"

#include <QKeySequence>
#include <QRegularExpression>
#include <QString>

namespace keys
{
#ifdef Q_OS_MACOS
inline constexpr bool mac = true;
#else
inline constexpr bool mac = false;
#endif
// (Cmd+W and Cmd+T are what every application there has for a tab; Ctrl+Shift+D works, too)
inline const char * closeTab() { return mac ? "Ctrl+W" : "Ctrl+Shift+D"; }
inline const char * newTab(bool explorer) { return mac || !explorer ? "Ctrl+T" : "Ctrl+N"; }        // Ctrl+T is Download in WinSCP's Explorer
inline const char * newLocalTab() { return "Ctrl+Shift+N"; }                                       // of the Commander
inline const char * download() { return mac ? "Ctrl+K" : "Ctrl+T"; }                                // of the Explorer. (Ctrl+K: WinSCP's Commander with the keys of Explorer)
// Cmd+Q quits, Cmd+Shift+Q logs out, Cmd+Alt+H hides the other applications
inline const char * queue() { return mac ? "Meta+Q" : "Ctrl+Q"; }
inline const char * processQueue() { return mac ? "Meta+Shift+Q" : "Ctrl+Shift+Q"; }
inline const char * hiddenFiles() { return mac ? "Ctrl+Shift+." : "Ctrl+Alt+H"; }                   // (Finder's)
inline const char * preferences() { return mac ? "Ctrl+," : "Ctrl+Alt+P"; }

// "Refresh (Ctrl+R)" as it is written on this system's keyboards. The texts keep the keys as they are above, in every language.
inline QString shown(const QString & text)
{
  if (!mac || !text.contains('+')) return translate::keyNamesIn(text);
  static const QRegularExpression key("\\b(?:Ctrl|Shift|Alt|Meta)\\+(?:(?:Ctrl|Shift|Alt|Meta)\\+)*(?:F\\d+|Left|Right|Up|Down|Enter|Return|Del|Ins|Tab|[^\\s\\w]|\\w)(?!\\w)");
  QString out; qsizetype at = 0;
  for (auto i = key.globalMatch(text); i.hasNext(); )
  {
    const QRegularExpressionMatch m = i.next();
    out += text.mid(at, m.capturedStart() - at) + QKeySequence::fromString(m.captured(), QKeySequence::PortableText).toString(QKeySequence::NativeText);
    at = m.capturedEnd();
  }
  return translate::keyNamesIn(out + text.mid(at));
}
// ... behind the text of a menu entry (macOS reads it there)
inline QString inMenu(const QString & keys) { return "\t" + (mac ? keys : translate::keyNames(keys)); }
}

#endif
