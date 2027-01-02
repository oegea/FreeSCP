//---------------------------------------------------------------------------
// locations.h — bookmarks (of a site, and shared by all) and location profiles (a local and a remote directory under one name),
// with WinSCP's Open Directory and Location Profiles dialogs.
//---------------------------------------------------------------------------
#ifndef WINSCP_UIQT_LOCATIONS_H
#define WINSCP_UIQT_LOCATIONS_H

#include <QList>
#include <QMap>
#include <QString>
#include <QStringList>
#include <functional>

class QWidget;
namespace locations
{
// `site`: whose bookmarks ("user@host:port"; it does not change when the site is renamed), "" = the shared ones
QStringList bookmarks(const QString & site = QString());
void setBookmarks(const QString & site, const QStringList & list);
// Keyboard shortcuts of the shared bookmarks (QKeySequence::PortableText), by their path. Only of those that are in the list.
QMap<QString, QString> shortcuts();
inline std::function<QStringList()> shortcutsTaken;          // those of everything else; set by the window

struct Profile { QString folder, name, local, remote; bool operator==(const Profile & o) const { return folder == o.folder && name == o.name && local == o.local && remote == o.remote; } };
QList<Profile> profiles(const QString & site = QString());
void setProfiles(const QString & site, const QList<Profile> & list);

bool sharedFirst();                // WinSCP's UseSharedBookmarks: the list that was used last
void setSharedFirst(bool on);
bool useProfiles();                // Open Directory shows the location profiles (the dialog used last)
void setUseProfiles(bool on);

struct Choice { QString local, remote; };         // what to open; one of them may be empty
// `site` "" = no session: only the shared bookmarks, no profiles. `localSide`: the panel it was opened from.
bool open(QWidget * parent, const QString & site, bool localSide, const Choice & current, const QStringList & recent, Choice & chosen, bool allowProfiles = true);
}

#endif
