//---------------------------------------------------------------------------
// messagetext.h - what of a message is its main instruction, and what comes below it
//---------------------------------------------------------------------------
#ifndef WINSCP_UIQT_MESSAGETEXT_H
#define WINSCP_UIQT_MESSAGETEXT_H

#include <QString>
#include <QStringList>

// What a message begins with is its main instruction, in bold: its first line, or the first sentence of that (not one that ends in a
// quoted name). Returns where that ends.
inline qsizetype mainInstructionEnd(const QString & s)
{
  QChar until;
  for (qsizetype i = 0; i < s.size(); ++i)
  {
    const QChar c = s[i], before = i > 0 ? s[i - 1] : QChar(' '), after = i + 1 < s.size() ? s[i + 1] : QChar(' ');
    if (!until.isNull()) { if (c == until && !after.isLetterOrNumber()) until = QChar(); continue; }
    if (c == '\n') return i;
    if (c == '"' || (c == '\'' && !before.isLetterOrNumber())) until = c;
    else if (c == QChar(0xAB)) until = QChar(0xBB);
    else if (c == QChar(0x201C)) until = QChar(0x201D);
    else if (c == QChar(0x3002) && i + 1 < s.size()) return i + 1;
    else if ((c == '.' || c == '?' || c == '!') && after.isSpace() && i + 2 < s.size() && (after == '\n' || !(s[i + 2].isLower()))) return i + 1;
  }
  // (a quote that never ended)
  const qsizetype line = until.isNull() ? -1 : s.indexOf('\n');
  return line < 0 ? s.size() : line;
}
inline void splitMessage(const QString & text, QString & main, QString & more)
{
  const QString all = text.trimmed(); const qsizetype at = mainInstructionEnd(all);
  main = all.left(at).trimmed();
  // said once (the engine's errors end with what they began with)
  QStringList lines; for (const QString & l : all.mid(at).split('\n')) if (l.trimmed() != main) lines << l;
  more = lines.join('\n').trimmed();
}

#endif
