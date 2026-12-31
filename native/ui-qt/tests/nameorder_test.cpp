// The order of names (nameorder.h).
#undef NDEBUG
#include "../nameorder.h"
#include <QElapsedTimer>
#include <cassert>
#include <cstdio>
#include <random>

static QString sorted(QStringList l, bool natural) { nameorder::sort(l, natural); return l.join(' '); }

int main()
{
  const QStringList photos = { "photo10.jpg", "photo2.jpg", "Photo1.jpg", "photo.jpg", "photo02.jpg", "photo100.jpg" };
  assert(sorted(photos, true) == "photo.jpg Photo1.jpg photo02.jpg photo2.jpg photo10.jpg photo100.jpg");
  assert(sorted(photos, false) == "photo.jpg photo02.jpg Photo1.jpg photo10.jpg photo100.jpg photo2.jpg");
  assert(sorted({ "v1.10.0", "v1.9.3", "v1.9", "v1.9.12", "v1" }, true) == "v1 v1.9 v1.9.3 v1.9.12 v1.10.0");
  // more digits than any number type has
  assert(sorted({ "99999999999999999999999999999999", "100000000000000000000000000000000", "3" }, true) == "3 99999999999999999999999999999999 100000000000000000000000000000000");
  assert(sorted({ "a0", "a00", "a", "a000x", "a0x" }, true) == "a a0 a00 a000x a0x");
  // accents and case: together, and in the same order every time - also one name written in two ways (macOS, Linux)
  const QString one = QString::fromUtf8("\xC3\xA1rbol"), two = one.normalized(QString::NormalizationForm_D);
  assert(sorted({ "zeta", one, "arco", "Bola", "arce" }, true) == one + " arce arco Bola zeta");
  assert(nameorder::compareKeys(nameorder::key(one), nameorder::key(two), true) == 0 && nameorder::compare(one, two, true) != 0);
  assert(sorted({ "b", "B", "a", "A" }, true) == sorted({ "A", "B", "a", "b" }, true));
  assert(nameorder::compare("", "", true) == 0 && nameorder::compare("", "a", true) < 0 && nameorder::compare("1", "", true) > 0);
  // an order at all: std::sort may do anything with one that contradicts itself
  std::mt19937 rnd(7); const QString letters = QString::fromUtf8("0012aAbB-_ .\xC3\xA1\xC3\x81\xE6\x97\xA5");
  QStringList some; for (int i = 0; i < 90; ++i) { QString s; for (int n = int(rnd() % 6); n > 0; --n) s += letters[int(rnd() % unsigned(letters.size()))]; some << s; }
  auto sign = [](int x) { return (x > 0) - (x < 0); };
  for (bool natural : { true, false })
    for (const QString & a : some) for (const QString & b : some)
    {
      const int ab = sign(nameorder::compare(a, b, natural));
      assert(ab == -sign(nameorder::compare(b, a, natural)) && (ab == 0) == (a == b));
      if (ab < 0) for (const QString & c : some) if (nameorder::compare(b, c, natural) < 0) assert(nameorder::compare(a, c, natural) < 0);
    }
  QStringList many; for (int i = 0; i < 100000; ++i) many << QString("IMG_%1 copia.jpg").arg(rnd() % 1000000);
  QElapsedTimer t; t.start(); nameorder::sort(many, true);
  printf("name order: all assertions passed; 100000 names in %lld ms\n", (long long)t.elapsed());
  return 0;
}
