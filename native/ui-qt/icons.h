//---------------------------------------------------------------------------
// icons.h — FreeSCP's own toolbar/panel icon set.
//
// Small flat icons drawn with QPainter (no image files, nothing taken from WinSCP), so the toolbars
// look the same on macOS and on every Linux desktop - the platform's standard icons differ from
// theme to theme and some themes lack half of them. Each icon is resolution independent.
//---------------------------------------------------------------------------
#ifndef WINSCP_UIQT_ICONS_H
#define WINSCP_UIQT_ICONS_H

#include <QColor>
#include <QIcon>
#include <QString>
#include <QStringList>

// An icon by name ("back", "upload", "delete", ...); a null icon for an unknown name.
QIcon appIcon(const QString & name);
// The same with its light blue areas (the screen of "login") in another color.
QIcon tintedIcon(const QString & name, const QColor & color);
// Every name appIcon() knows (for the icon sheet used to review them, and the tests).
QStringList appIconNames();
// `base` with a small "link" arrow in the lower-left corner (symbolic links in the file panels).
QIcon linkOverlayIcon(const QIcon & base);
QIcon lockOverlayIcon(const QIcon & base);     // an encrypted file (WinSCP)
// What stands beside a file in a list: a folder, or the icon of its type, known by its extension; with a link mark for a symbolic link. The platform's
// icons are used where it has them (some Linux themes have none: own ones then). One per extension is kept, so that long lists stay fast.
QIcon entryIcon(const QString & name, bool isDir, bool isLink = false);

#endif
