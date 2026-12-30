//---------------------------------------------------------------------------
// theme.cpp - WinSCP's "Interface theme": automatic (the system's), light or dark. See uioptions.h.
//---------------------------------------------------------------------------
#include "uioptions.h"

#include <QApplication>
#include <QCheckBox>
#include <QComboBox>
#include <QLineEdit>
#include <QPainter>
#include <QPalette>
#include <QPixmap>
#include <QPlainTextEdit>
#include <QPointer>
#include <QProxyStyle>
#include <QRadioButton>
#include <QSpinBox>
#include <QStyleFactory>
#include <QStyleHints>
#include <QStyleOption>
#include <QWidget>

#include <memory>

#include "panellogic.h"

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

// Fusion draws the outline of check boxes, radio buttons and input fields in the color of the window, darkened: in a dark window
// there is nothing to see. For these it is told of a lighter window there. In a light one it draws as always.
struct OutlineStyle : QProxyStyle
{
  using QProxyStyle::QProxyStyle;
  static bool dark(const QPalette & p) { return p.color(QPalette::Window).lightness() < 128; }
  // the color a third as bright again (Fusion: darker(140)) is told from the window by 3:1, the least there should be; a disabled one by less
  static QPalette lighter(QPalette p, bool enabled, bool thin)
  {
    const int window = int(p.color(QPalette::Window).rgb() & 0xFFFFFF), text = int(p.color(QPalette::Active, QPalette::WindowText).rgb() & 0xFFFFFF);
    int line = text;
    for (int step = 1; step < 20; ++step)
      if (const int c = panellogic::mixed(window, text, step / 20.0); panellogic::contrast(c, window) >= (enabled ? 3.3 : 2.0) * (thin ? 1.35 : 1)) { line = c; break; }
    p.setColor(QPalette::Window, QColor(QRgb(line)).lighter(140));
    return p;
  }
  // thin: a circle, smoothed
  template <class Option> static Option changed(const Option * o, bool thin = false) { Option c(*o); c.palette = lighter(o->palette, o->state & State_Enabled, thin); return c; }
  mutable bool FInside = false;               // a combo box draws its frame through here again, with the changed colors
  void drawPrimitive(PrimitiveElement e, const QStyleOption * o, QPainter * p, const QWidget * w) const override
  {
    if (!FInside && dark(o->palette))
    {
      if (e == PE_IndicatorCheckBox || e == PE_IndicatorRadioButton)
      {
        if (const auto * b = qstyleoption_cast<const QStyleOptionButton *>(o)) { const auto c = changed(b, e == PE_IndicatorRadioButton); QProxyStyle::drawPrimitive(e, &c, p, w); return; }
        // (in a list it comes as an entry of it)
        const QStyleOption c = changed(o); QStyleOptionButton b; static_cast<QStyleOption &>(b) = c; b.version = QStyleOptionButton::Version; b.type = QStyleOptionButton::Type;
        QProxyStyle::drawPrimitive(e, &b, p, w); return;
      }
      if (e == PE_FrameLineEdit || (e == PE_Frame && w != nullptr && w->inherits("QAbstractScrollArea")))
        if (const auto * f = qstyleoption_cast<const QStyleOptionFrame *>(o)) { const auto c = changed(f); QProxyStyle::drawPrimitive(e, &c, p, w); return; }
    }
    QProxyStyle::drawPrimitive(e, o, p, w);
  }
  void drawComplexControl(ComplexControl e, const QStyleOptionComplex * o, QPainter * p, const QWidget * w) const override
  {
    if (dark(o->palette))
    {
      if (const auto * c = qstyleoption_cast<const QStyleOptionComboBox *>(o); c != nullptr && e == CC_ComboBox) { const auto x = changed(c); FInside = true; QProxyStyle::drawComplexControl(e, &x, p, w); FInside = false; return; }
      if (const auto * s = qstyleoption_cast<const QStyleOptionSpinBox *>(o); s != nullptr && e == CC_SpinBox) { const auto x = changed(s); FInside = true; QProxyStyle::drawComplexControl(e, &x, p, w); FInside = false; return; }
    }
    QProxyStyle::drawComplexControl(e, o, p, w);
  }
};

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
  // (only Fusion - Linux, mostly; macOS and other styles draw controls of their own)
  static bool styled = false;
  if (!styled && QApplication::style()->objectName().compare("fusion", Qt::CaseInsensitive) == 0) QApplication::setStyle(new OutlineStyle(QStyleFactory::create("Fusion")));
  styled = true;
  setColors(theme);
  renew();
}

QString theme::outlines()
{
  QString out;
  const std::unique_ptr<QStyle> plain(QStyleFactory::create("Fusion"));
  QWidget box; box.resize(200, 60);
  const int window = int(box.palette().color(QPalette::Window).rgb() & 0xFFFFFF);
  auto * check = new QCheckBox(&box); auto * ticked = new QCheckBox(&box); ticked->setChecked(true); auto * radio = new QRadioButton(&box);
  auto * combo = new QComboBox(&box); auto * editable = new QComboBox(&box); editable->setEditable(true);
  const QList<std::pair<const char *, QWidget *>> all { { "check", check }, { "ticked", ticked }, { "radio", radio }, { "edit", new QLineEdit(&box) }, { "spin", new QSpinBox(&box) },
                                                        { "combo", combo }, { "editcombo", editable }, { "text", new QPlainTextEdit(&box) } };
  for (bool enabled : { true, false })
    for (const auto & one : all)
    {
      QWidget * w = one.second; w->setEnabled(enabled); w->resize(120, 30);
      auto draw = [&] { QPixmap pm(w->size()); pm.fill(QColor(QRgb(window))); w->render(&pm, QPoint(), QRegion(), QWidget::DrawChildren); return pm.toImage().convertToFormat(QImage::Format_RGB32); };
      const QImage now = draw();
      w->setStyle(plain.get()); const bool same = draw() == now; w->setStyle(nullptr);
      // from the left, half-way down: what stands out most in the first pixels is the outline (the field behind it is next to the window's color)
      double most = 1;
      for (int x = 0; x < 5; ++x) most = qMax(most, panellogic::contrast(int(now.pixel(x, now.height() / 2) & 0xFFFFFF), window));
      out += QString("[outline] %1 %2 contrast=%3 qt=%4\n").arg(one.first, enabled ? "enabled" : "disabled").arg(most, 0, 'f', 1).arg(same ? "same" : "other");
    }
  return out;
}
