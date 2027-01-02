//---------------------------------------------------------------------------
// uioptions.h - how the interface looks and behaves (Preferences), for whoever draws or does it. The values here are the
// defaults. Read and written by prefpages.cpp.
//---------------------------------------------------------------------------
#ifndef WINSCP_UIQT_UIOPTIONS_H
#define WINSCP_UIQT_UIOPTIONS_H

#include <QFont>
#include <QList>
#include <QString>

struct FileColor { QString mask; int color; };        // 0xRRGGBB

struct UiOptions
{
  // Interface
  enum { ThemeAutomatic, ThemeLight, ThemeDark };
  int theme = ThemeAutomatic;
  bool explorer = false;                             // WinSCP's Explorer interface instead of the Commander; from the next start
  bool explorerFullPath = true;                      // Explorer: the whole path in the address bar
  int toolbarSize = 0;                               // of the toolbars' icons: 0 = normal, 1 = large, 2 = very large
  bool toolbarText = true;                           // a text beside some of them ("selective text labels")
  bool toolbarsLocked = false;                       // they cannot be dragged to another place
  // Window
  enum { PathNone, PathShort, PathFull };
  int pathInTitle = PathShort;                       // the remote directory in the title of the window
  bool urlInExistingWindow = true;                   // a session URL goes to the application that is running (macOS: always)
  bool minimizeToTray = false;                       // minimized, the window is an icon in the menu bar or the system tray
  bool keepOpen = true;                              // when the last session is closed
  bool loginWhenNoSession = true;                    // the Login dialog at the start, and when the last session has been closed
  bool truncateTabs = true;
  bool silentDisconnect = false;                     // no message when an idle session is lost
  // Drag & Drop, Storage
  bool warnTempSpace = true;
  QString tempDirectory;                             // for the copies of remote files; "" = the system's
  bool tempCleanup = true, confirmTempCleanup = true;
  bool tempAppendSession = false, tempAppendPath = false;
  // Panels
  bool renameWholeName = false;                      // renaming selects the extension, too
  enum { SizeBytes, SizeKilobytes, SizeShort };
  int sizeFormat = SizeKilobytes;
  bool naturalOrder = true;                          // "photo 2" before "photo 10" (WinSCP's "natural order numerical sorting")
  bool dirsByName = false;                           // directories stay sorted by name, whatever the files are sorted by
  QString panelFontName; int panelFontSize = 0;      // "" = the system's
  enum { DoubleClickOpen, DoubleClickCopy, DoubleClickEdit };
  int doubleClick = DoubleClickEdit;                 // on a file (WinSCP's default is Open)
  bool confirmDoubleClickCopy = true;
  bool explorerSelection = false;                    // Commander: the keyboard, too, marks as in Explorer (WinSCP's "Explorer-style selection")
  bool showInaccessible = true;                      // remote directories that cannot be entered
  QList<FileColor> fileColors;                       // the first mask that matches wins
  // Environment: what is asked and told besides gConfirm...
  bool confirmClosing = true;                        // closing the application with sessions open
  bool deleteToTrash = true;                         // local files go to the recycle bin (WinSCP's DeleteToRecycleBin)
  bool confirmDrop = false;                          // files dropped on the other panel
  bool syncSummary = true;
  bool beep = false; int beepAfter = 30;             // seconds
  // Transfer > Background: the queue list
  enum { QueueShow, QueueHideWhenEmpty, QueueHide };
  int queueView = QueueHideWhenEmpty;
  int queueKeep = 15;                                // seconds a completed transfer stays in it, 0 = none, -1 = for ever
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
void renew();             // after the colors have changed
QString outlines();       // for scripted checks: the contrast of the controls' outlines, and whether they are drawn as by Qt
}

#endif
