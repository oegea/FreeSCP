//---------------------------------------------------------------------------
// nameorder.h - the order of names in the panels, the trees and the list of sites (WinSCP: CompareLogicalText).
// Upper and lower case, and letters with and without accents, stand together; with `natural`, "photo 2" comes before
// "photo 10". Not QCollator's numeric mode: it does nothing in the C / POSIX locale, which programs started from a
// service or over ssh have. Unit-tested in tests/nameorder_test.cpp.
//---------------------------------------------------------------------------
#ifndef WINSCP_UIQT_NAMEORDER_H
#define WINSCP_UIQT_NAMEORDER_H

#include <QString>
#include <QStringList>
#include <algorithm>

namespace nameorder {

// What a name is compared by first. Made once for each name when many are sorted.
inline QString key(const QString & name)
{
  if (std::all_of(name.begin(), name.end(), [](QChar c) { return c.unicode() < 0x80; })) return name.toCaseFolded();
  QString s = name.normalized(QString::NormalizationForm_D);
  s.removeIf([](QChar c) { return c.unicode() >= 0x300 && c.unicode() < 0x370; });       // (the accents of Latin, Greek and Cyrillic letters)
  return s.toCaseFolded();
}

inline bool isDigit(QChar c) { return c >= u'0' && c <= u'9'; }

// By the keys alone. Numbers of any length; one with zeros before it is as large as without.
inline int compareKeys(const QString & a, const QString & b, bool natural)
{
  if (!natural) return QString::compare(a, b);
  qsizetype i = 0, k = 0;
  while (i < a.size() && k < b.size())
  {
    if (!isDigit(a[i]) || !isDigit(b[k]))
    {
      if (a[i] != b[k]) return a[i] < b[k] ? -1 : 1;
      ++i; ++k; continue;
    }
    while (i < a.size() && a[i] == u'0') ++i;
    while (k < b.size() && b[k] == u'0') ++k;
    const qsizetype from = i, there = k;
    while (i < a.size() && isDigit(a[i])) ++i;
    while (k < b.size() && isDigit(b[k])) ++k;
    if (i - from != k - there) return i - from < k - there ? -1 : 1;
    if (const int r = QStringView(a).mid(from, i - from).compare(QStringView(b).mid(there, k - there)); r != 0) return r < 0 ? -1 : 1;
  }
  return (i < a.size() ? 1 : 0) - (k < b.size() ? 1 : 0);
}

// Two names that are not the same are never "equal": the order does not depend on what it was before.
inline int compare(const QString & a, const QString & keyOfA, const QString & b, const QString & keyOfB, bool natural)
{
  int r = compareKeys(keyOfA, keyOfB, natural);
  if (r == 0) r = QString::compare(a, b, Qt::CaseInsensitive);
  return r != 0 ? r : QString::compare(a, b);
}
inline int compare(const QString & a, const QString & b, bool natural) { return compare(a, key(a), b, key(b), natural); }

inline void sort(QStringList & names, bool natural)
{
  QList<std::pair<QString, QString>> all; all.reserve(names.size());
  for (const QString & n : names) all.append({ key(n), n });
  std::sort(all.begin(), all.end(), [natural](const auto & a, const auto & b) { return compare(a.second, a.first, b.second, b.first, natural) < 0; });
  for (qsizetype i = 0; i < names.size(); ++i) names[i] = all[i].second;
}

} // namespace nameorder

#endif
