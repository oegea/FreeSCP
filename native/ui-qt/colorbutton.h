//---------------------------------------------------------------------------
// colorbutton.h - a button with a color, and WinSCP's menu to choose another one.
//---------------------------------------------------------------------------
#ifndef WINSCP_UIQT_COLORBUTTON_H
#define WINSCP_UIQT_COLORBUTTON_H

#include <QPushButton>
#include <functional>

// The color is 0xRRGGBB, -1 = "Default" (if the button offers it).
class ColorButton : public QPushButton
{
public:
  ColorButton(const QString & text, int color, bool withDefault, QWidget * dialog);
  int color() const { return FColor; }
  void setColor(int color);
  std::function<void()> onChange;
protected:
  bool event(QEvent * ev) override;          // the property "color" = "#rrggbb" or "default": scripted checks
private:
  void fill();
  int FColor; bool FWithDefault; QWidget * FDialog; QString FText;
};

#endif
