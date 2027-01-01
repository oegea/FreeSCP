//---------------------------------------------------------------------------
// sites.h — the saved sites (WinSCP's stored sessions) with their folders, workspaces (a set of
// tabs), and importing the sites of other programs.
//---------------------------------------------------------------------------
#ifndef WINSCP_UIQT_SITES_H
#define WINSCP_UIQT_SITES_H

#include <QList>
#include <QMap>
#include <QString>
#include <QStringList>
#include <QVariant>
#include "enginebridge.h"

class QWidget;

// Site names are "Folder/Subfolder/Name" (see sitelogic.h).
// Saved sites (QSettings group "sites/<name>").
QStringList savedSiteNames();
bool loadSite(const QString & name, engine::ConnectOptions & o, bool passwords = true);       // `passwords` = false: nobody is asked for anything
// False if the site was not saved (a master password is set and was not given, or the keychain
// refused: see secrets.h). `carryFrom`: while a stored password could not be read in this run, an
// EMPTY password in `o` means "could not be read", not "none": the value stored for that site is
// kept as it is. Renaming (`carryFrom` != `name`, then deleteSite(carryFrom)) moves the keychain items.
// deleteSite deletes the site's keychain items too.
// `ask` = false: one of many (import): a keychain that refused, or a master password that was not given,
// is not asked for again for each.
bool saveSite(const QString & name, const engine::ConnectOptions & o, const QString & carryFrom = QString(), bool ask = true);
// Writes what differs between the two, and nothing else, into the stored site (-batchsettings). Its passwords are neither read nor touched.
// WouldMix: nothing was written. What is stored is the passphrase of a key and would be sent as the password of the account from then on, or the
// other way round (there is one field for both).
enum class SiteUpdate { Same, Changed, Failed, WouldMix };
SiteUpdate updateSite(const QString & name, const engine::ConnectOptions & before, const engine::ConnectOptions & after);
QString siteNotSaved();              // ...and why it was not, as a sentence
void deleteSite(const QString & name);
// Save under `to`, then delete `from` (Login > Manage > Rename). False: nothing was changed.
bool renameSite(const QString & from, const QString & to);

// The engine::SiteOptions of `o` that differ from the defaults, by their keys.
QMap<QString, QVariant> changedSiteOptions(const engine::ConnectOptions & o);
// "Remember last used directory": stores only these, if the site (still) wants it.
void rememberSiteDirectories(const QString & name, const QString & remote, const QString & local, bool syncBrowsing);
// The user has confirmed the commands of an imported site: it does not ask again, as long as they are these.
void confirmSiteCommands(const QString & name, const engine::ConnectOptions & o);
// The account's password was changed on the server: stored with the site, if it is this account's and has one stored.
enum class PasswordUpdate { NotStored, Stored, Failed };
PasswordUpdate updateSitePassword(const engine::ConnectOptions & o, const std::string & password);
int siteColor(const QString & name);             // without reading (and asking for) its passwords
bool siteEncrypts(const QString & name);         // it has an encryption key (which goes when the site is deleted)
QString siteSearchText(const QString & name);     // host, user and note
QString siteFolder(const QString & name);        // "a/b/c" -> "a/b"
QString siteBaseName(const QString & name);      // "a/b/c" -> "c"
QString cleanSiteName(const QString & name);     // " /a//b " -> "a/b"
QStringList siteFolders();                       // every folder that has a site in or below it
QStringList sitesIn(const QString & folder);     // also those in its subfolders
// Rename or move a folder with all its sites. False: `error` says why (a name is taken: nothing was changed).
bool moveSiteFolder(const QString & from, const QString & to, QString * error);

// A workspace: the tabs that were open, with their directories, names and colors. A tab of a saved site
// refers to it; one of another session has all of its own settings.
struct WorkspaceTab { engine::ConnectOptions o; QString title; bool local = false; };       // local: two local panels, o.localDir and o.remoteDir
QStringList workspaceNames();
// `passwords`: also those of sessions that are not saved sites, kept like the ones of sites (secrets.h). Otherwise they are asked for.
void saveWorkspace(const QString & name, const QList<WorkspaceTab> & tabs, bool passwords = false);
QList<WorkspaceTab> loadWorkspace(const QString & name, bool passwords = true);       // false: nobody is asked for anything
bool workspaceHasPasswords(const QString & name);
bool renameWorkspace(const QString & from, const QString & to);       // with its passwords. False: they could not be moved, nothing was changed
void deleteWorkspace(const QString & name);

// "Save session as site" (WinSCP: site name, folder, Save password). `name` is the proposal and the
// result; `original`: the site being saved over needs no "Overwrite?". `savePassword` may be null.
bool askSiteName(QWidget * parent, const QString & original, QString & name, bool * savePassword);
// The Import Sites dialog. Returns the names of the new sites.
QStringList showImportSites(QWidget * parent);

#endif
