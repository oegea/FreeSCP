//---------------------------------------------------------------------------
// uioptions.h - how the interface looks and behaves (Preferences), for whoever draws or does it. The values here are the
// defaults. Read and written by prefpages.cpp.
//---------------------------------------------------------------------------
#ifndef WINSCP_UIQT_UIOPTIONS_H
#define WINSCP_UIQT_UIOPTIONS_H

#include <QFont>
#include <QString>

struct UiOptions
{
  // Interface
  enum { ThemeAutomatic, ThemeLight, ThemeDark };
  int theme = ThemeAutomatic;
  // Panels
  enum { SizeBytes, SizeKilobytes, SizeShort };
  int sizeFormat = SizeKilobytes;
  QString panelFontName; int panelFontSize = 0;      // "" = the system's
  // Editors > Internal editor. Colors are 0xRRGGBB, -1 = the theme's.
  QString editorFontName; int editorFontSize = 0;
  int editorTextColor = -1, editorBackground = -1;
  int editorTabSize = 8;
  bool editorWordWrap = false;
  int editorEncoding = 0;                            // of files that do not tell: 0 = UTF-8, 1 = ISO-8859-1
};
inline UiOptions gUi;

namespace theme {
// One of UiOptions::Theme...; at once, in all windows.
void apply(int theme);
}

#endif
