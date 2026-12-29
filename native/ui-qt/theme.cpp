//---------------------------------------------------------------------------
// theme.cpp - WinSCP's "Interface theme": automatic (the system's), light or dark. See uioptions.h.
//---------------------------------------------------------------------------
#include "uioptions.h"

#include <QApplication>
#include <QPalette>
#include <QPointer>
#include <QStyleHints>
#include <QWidget>

namespace {

QPalette own(bool dark)
{
  const auto c = [](int v) { return QColor(v, v, v); };
  QPalette p;
  const QColor window = dark ? c(0x2b) : c(0xef), base = dark ? c(0x1e) : c(0xff), text = dark ? c(0xe6) : c(0x14), button = dark ? c(0x3a) : c(0xf5);
  const QColor off = dark ? c(0x85) : c(0x8c), accent = dark ? QColor(0x2f, 0x65, 0xb5) : QColor(0x30, 0x7b, 0xd6);
  p.setColor(QPalette::Window, window); p.setColor(QPalette::WindowText, text);
  p.setColor(QPalette::Base, base); p.setColor(QPalette::AlternateBase, dark ? c(0x27) : c(0xf4)); p.setColor(QPalette::Text, text);
  p.setColor(QPalette::Button, button); p.setColor(QPalette::ButtonText, text); p.setColor(QPalette::BrightText, dark ? QColor(0xff, 0x80, 0x80) : QColor(Qt::red));
  p.setColor(QPalette::ToolTipBase, dark ? c(0x3a) : QColor(0xff, 0xff, 0xdc)); p.setColor(QPalette::ToolTipText, text);
  p.setColor(QPalette::PlaceholderText, dark ? c(0xa0) : c(0x6b));
  p.setColor(QPalette::Highlight, accent); p.setColor(QPalette::HighlightedText, Qt::white);
  p.setColor(QPalette::Link, dark ? QColor(0x7a, 0xb3, 0xff) : QColor(0x00, 0x57, 0xae)); p.setColor(QPalette::LinkVisited, dark ? QColor(0xc3, 0x9b, 0xf5) : QColor(0x6a, 0x3d, 0x9a));
  p.setColor(QPalette::Light, dark ? c(0x55) : c(0xff)); p.setColor(QPalette::Midlight, dark ? c(0x45) : c(0xe2));
  p.setColor(QPalette::Mid, dark ? c(0x4a) : c(0xc4)); p.setColor(QPalette::Dark, dark ? c(0x18) : c(0x9a)); p.setColor(QPalette::Shadow, dark ? c(0x0c) : c(0x6e));
  for (QPalette::ColorRole r : { QPalette::WindowText, QPalette::Text, QPalette::ButtonText }) p.setColor(QPalette::Disabled, r, off);
  p.setColor(QPalette::Disabled, QPalette::Base, window); p.setColor(QPalette::Disabled, QPalette::Highlight, dark ? c(0x50) : c(0xb8)); p.setColor(QPalette::Disabled, QPalette::HighlightedText, dark ? c(0xb0) : c(0x50));
  return p;
}

} // namespace

static void setColors(int theme)
{
  static bool ownInUse = false;
  if (ownInUse) { QApplication::setPalette(QPalette()); ownInUse = false; }       // the system's again
#if QT_VERSION >= QT_VERSION_CHECK(6, 8, 0)
  QGuiApplication::styleHints()->setColorScheme(theme == UiOptions::ThemeDark ? Qt::ColorScheme::Dark : theme == UiOptions::ThemeLight ? Qt::ColorScheme::Light : Qt::ColorScheme::Unknown);
#endif
  if (theme == UiOptions::ThemeAutomatic) return;
#ifdef Q_OS_MACOS
#if QT_VERSION >= QT_VERSION_CHECK(6, 8, 0)
  if (QGuiApplication::platformName() == "cocoa") return;      // the system changes everything, the title bars too
#endif
#endif
  // Older versions of Qt, and desktops that do not tell applications to change, leave the colors as they are: ours then.
  if ((QApplication::palette().color(QPalette::Window).lightness() < 128) != (theme == UiOptions::ThemeDark))
  { QApplication::setPalette(own(theme == UiOptions::ThemeDark)); ownInUse = true; }
}

// What a style sheet is about keeps the colors it was first drawn with, and so does everything inside of it: the style sheets
// are set again. (Also when the system changes: see main.cpp.)
void theme::renew()
{
  const QWidgetList all = QApplication::allWidgets();
  QList<QPointer<QWidget>> styled;
  for (QWidget * w : all) if (!w->styleSheet().isEmpty()) styled << w;
  for (const QPointer<QWidget> & w : styled)
    if (w) { const QString sheet = w->styleSheet(); w->setStyleSheet(QString()); w->setStyleSheet(sheet); }
}

void theme::apply(int theme)
{
  setColors(theme);
  renew();
}
