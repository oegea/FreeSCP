//---------------------------------------------------------------------------
// consoletext.h - what the console does with texts: which commands it remembers, what it shows of the output, names as words of a command.
//---------------------------------------------------------------------------
#ifndef WINSCP_UIQT_CONSOLETEXT_H
#define WINSCP_UIQT_CONSOLETEXT_H

#include <QRegularExpression>
#include <QString>

#include "terminallogic.h"

namespace console
{
// Is it worth remembering, and harmless?
inline bool forHistory(const QString & command)
{
  if (command.trimmed().isEmpty() || command.at(0).isSpace()) return false;         // (a blank before it: as in the shells)
  static const QRegularExpression secret("pass|pwd\\s*=|pswd|secret|token|credential|api.?key|private.?key|authorization|bearer|\\bacct\\b"
                                         "|://[^/\\s]*:[^/\\s]*@|(^|\\s)(-u|--user)[\\s=]*[^\\s:]+:|\\b(mysql|mariadb)\\w*\\b.*\\s-p\\S|\\bredis-cli\\b.*\\s-a\\b",
                                         QRegularExpression::CaseInsensitiveOption);
  return !secret.match(command).hasMatch();
}

// A line of output as text: "\x1b" becomes a picture of itself, and what would turn the direction of the text around, or cannot be seen, a sign that
// there is something
inline QString printable(const QString & line)
{
  QString r; r.reserve(line.size());
  qsizetype end = line.size(); while (end > 0 && line.at(end - 1) == '\r') --end;     // (of a program that writes for Windows)
  for (qsizetype i = 0; i < end; ++i)
  {
    const ushort c = line.at(i).unicode();
    if (c < 0x20 && c != '\t') r += QChar(0x2400 + c);
    else if (c == 0x7F) r += QChar(0x2421);
    else if ((c >= 0x80 && c < 0xA0) || c == 0x200B || c == 0x200E || c == 0x200F || (c >= 0x2028 && c <= 0x202E) || (c >= 0x2060 && c <= 0x206F) || c == 0x061C || c == 0xFEFF || (c >= 0xFFF9 && c <= 0xFFFC)) r += QChar(0xFFFD);
    else r += line.at(i);
  }
  return r;
}

// A file name as one word of a shell
inline QString quoted(const QString & name)
{
  static const QRegularExpression plain("^[\\w./+,:@%=-]+\\z", QRegularExpression::UseUnicodePropertiesOption);
  // (a name that begins with "-" would be an option, "~" the home directory)
  const QString n = name.startsWith('-') ? "./" + name : name;
  return plain.match(n).hasMatch() ? n : QString::fromStdString(terminallogic::shellQuote(n.toStdString()));
}
}

#endif
