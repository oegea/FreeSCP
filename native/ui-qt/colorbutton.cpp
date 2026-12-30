//---------------------------------------------------------------------------
// colorbutton.cpp - see colorbutton.h.
//---------------------------------------------------------------------------
#include "colorbutton.h"

#include <QColorDialog>
#include <QDynamicPropertyChangeEvent>
#include <QMenu>
#include <QPainter>

#include "translate.h"

static QIcon swatch(int color, const QWidget * w)
{
  QPixmap pm(32, 32); pm.setDevicePixelRatio(2); pm.fill(Qt::transparent);
  QPainter p(&pm); p.setRenderHint(QPainter::Antialiasing);
  p.setPen(QPen(w->palette().color(QPalette::ButtonText), color < 0 ? 0.6 : 1)); p.setBrush(color < 0 ? QBrush(Qt::NoBrush) : QBrush(QColor(QRgb(color))));
  p.drawRoundedRect(QRectF(1.5, 1.5, 13, 13), 2, 2);
  if (color < 0) p.drawLine(QPointF(3, 13), QPointF(13, 3));        // none of its own
  return QIcon(pm);
}

ColorButton::ColorButton(const QString & text, int color, bool withDefault, QWidget * dialog)
  : QPushButton(text), FColor(color), FWithDefault(withDefault), FDialog(dialog), FText(text)
{
  setAutoDefault(false); setIconSize(QSize(16, 16));
  setMenu(new QMenu(this));
  QObject::connect(menu(), &QMenu::aboutToShow, this, [this] { fill(); });
  setProperty("color", QString("start"));
  setColor(color);
}

void ColorButton::setColor(int color)
{
  FColor = color < 0 ? (FWithDefault ? -1 : 0) : (color & 0xFFFFFF);
  setIcon(swatch(FColor, this));
  if (onChange) onChange();
}

bool ColorButton::event(QEvent * ev)
{
  if (ev->type() == QEvent::DynamicPropertyChange && static_cast<QDynamicPropertyChangeEvent *>(ev)->propertyName() == "color")
  {
    const QString v = property("color").toString();
    if (v == "default") setColor(-1); else if (const QColor c(v); v.startsWith('#') && c.isValid()) setColor(int(c.rgb() & 0xFFFFFF));
  }
  if (ev->type() == QEvent::PaletteChange) setIcon(swatch(FColor, this));
  return QPushButton::event(ev);
}

void ColorButton::fill()
{
  static const struct { const char * name; int rgb; } kColors[] = {
    { TN("Black"), 0x000000 }, { TN("White"), 0xFFFFFF }, { TN("Gray"), 0x808080 }, { TN("Red"), 0xD02020 }, { TN("Orange"), 0xD07000 }, { TN("Yellow"), 0xB09000 }, { TN("Green"), 0x208020 },
    { TN("Turquoise"), 0x108888 }, { TN("Blue"), 0x1060D0 }, { TN("Purple"), 0x8030B0 }, { TN("Pink"), 0xC83080 }, { TN("Brown"), 0x804820 } };
  QMenu * m = menu(); m->clear();
  auto add = [&](const QString & text, int rgb) {
    auto * a = m->addAction(swatch(rgb, this), text, this, [this, rgb] { setColor(rgb); });
    a->setCheckable(true); a->setChecked(rgb == FColor); a->setIconVisibleInMenu(true);
  };
  if (FWithDefault) { add(T("&Default"), -1); m->addSeparator(); }
  for (const auto & c : kColors) add(T(c.name), c.rgb);
  m->addSeparator();
  m->addAction(T("&More Colors\xE2\x80\xA6"), this, [this] {
    const QColor c = QColorDialog::getColor(FColor < 0 ? QColor(Qt::gray) : QColor(QRgb(FColor)), FDialog, FText);
    if (c.isValid()) setColor(int(c.rgb() & 0xFFFFFF));
  });
}
