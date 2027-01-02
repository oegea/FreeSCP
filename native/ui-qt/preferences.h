//---------------------------------------------------------------------------
// preferences.h - the Preferences dialog, and the settings it edits that belong to no other file.
//---------------------------------------------------------------------------
#ifndef WINSCP_UIQT_PREFERENCES_H
#define WINSCP_UIQT_PREFERENCES_H

#include <QStringList>
#include <vector>
#include "customcommands.h"
#include "enginebridge.h"
#include "externaleditor.h"

class QWidget;

// Preferences > Endurance (WinSCP's defaults). The transfer and stall ones are the engine's
// (engine::setEndurance); these two are the GUI's, as in WinSCP's GUIConfiguration.
inline int gReopenAutoIdleMs = 9000;   // "if it breaks while idle": Reconnect presses itself after this (0 = off)
inline int gReopenTimeoutMs = 0;       // "Keep reconnecting for" (0 = unlimited)
inline engine::Endurance gEndurance;

inline std::vector<exteditor::Editor> gEditors = exteditor::defaults();     // Preferences > Editors
std::vector<exteditor::Editor> loadEditors();
void saveEditors(const std::vector<exteditor::Editor> & list);
// WinSCP's Add / Edit Editor dialog: which editor, and for which files.
bool editEditorDialog(QWidget * parent, exteditor::Editor & e, bool adding);

inline engine::LogSettings gLogging;        // Preferences > Logging

inline bool gConfirmDelete = true;     // confirm before deleting
inline bool gConfirmOverwrite = true;  // confirm before overwriting
inline bool gConfirmResume = true;     // confirm before a transfer is resumed
inline int  gParallelMax = 2;          // max concurrent connections for queue parallelism (1-4)
inline bool gNotifications = true;     // tell when the queue is empty while another application is in front
inline bool gAltColors = false;        // alternating row colors in panels
inline bool gCompareByTime = true;     // Compare Directories criteria (WinSCP defaults: time on, size off)
inline bool gCompareBySize = false;

namespace preferences {

// Defaults that have changed, for those who start FreeSCP for the first time only: nothing is stored yet. The others keep what they have
// always seen. Hidden files are not shown (WinSCP). Once, before anything is stored.
void decideDefaults();
void load();                              // the settings above, when the application starts

void applyLogging();                      // gLogging -> the engine, as soon as it is free

enum class Page { First, Commands, Transfer, Editors };
// What the dialog shows of the main window, and what of it the window has to do afterwards.
struct Context
{
  QWidget * parent = nullptr;
  Page page = Page::First;
  const engine::TransferRule * here = nullptr;     // the session and directories shown, for a preset's rule
  QStringList shortcutsInUse;
  customcommands::List * commands = nullptr;       // edited in place
  QString site;                                    // "user@host" of the session shown: some options of extensions are kept for each
  bool presetsChanged = false;                     // out
};
// False = cancelled: nothing has changed.
bool show(Context & context);

} // namespace preferences

#endif
