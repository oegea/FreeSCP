//---------------------------------------------------------------------------
// propsdialog.h — the small dialogs of the file panels, modelled on WinSCP's: Properties
// (permissions, owner, group), Create Link, Duplicate / Move (server side), Select / Filter by mask,
// Open Directory (with bookmarks) and Server and Protocol Information.
//---------------------------------------------------------------------------
#ifndef WINSCP_UIQT_PROPSDIALOG_H
#define WINSCP_UIQT_PROPSDIALOG_H

#include <QString>
#include <QStringList>
#include <functional>
#include "enginebridge.h"

class QWidget;

struct PropsRequest
{
  QStringList names;            // the selected entries (one or more)
  QString location;             // directory they are in
  bool remote = true;
  bool anyDirectory = false;    // offers "recursively" / "add X to directories"
  QString sizeText;             // "1.2 KiB", or "3 files" style text
  QString linkTarget;           // single symbolic link: what it points to
  QString modified;
  QString owner, group;         // as shown: what the entries share ("name [id]" where the session changes
                                // ownership by id); empty when unknown or when they differ
  QStringList owners, groups;   // remote: the users / groups the session knows, for the drop-down lists
  int rights = -1;              // of the first entry (octal value), -1 when unknown
  // S3: `rights` has the permissions all of them have (engine::FileAcl::bits), `aclMixed` what only some have
  bool acl = false; int aclMixed = 0;
  bool canChangeRights = true, canChangeOwner = false, canChangeGroup = false;
  // S3, one file: its tags (key, value)
  bool hasTags = false; QList<QPair<QString, QString>> tags;
  // The Checksum page, if the server can calculate them. `checksum` fills in file and checksum of each; "" or what went wrong
  QStringList algorithms;
  std::function<QString(const QString & algorithm, QList<QPair<QString, QString>> & result)> checksum;
};
struct PropsResult
{
  bool accepted = false;
  bool rightsChanged = false; QString octal; bool addXToDirs = false;
  int aclSet = 0, aclUnset = 0;               // S3: instead of `octal`, what was ticked and unticked
  bool ownerChanged = false;  QString owner;
  bool groupChanged = false;  QString group;
  bool tagsChanged = false; QList<QPair<QString, QString>> tags;
  bool recursive = false;
  bool anything() const { return rightsChanged || ownerChanged || groupChanged || tagsChanged; }
};
PropsResult showPropertiesDialog(QWidget * parent, const PropsRequest & request);

// Create Link. `name` is pre-filled; returns false if cancelled.
bool showLinkDialog(QWidget * parent, QString & name, QString & target, bool & symbolic, bool canSymbolic, bool canHard, bool edit = false);   // edit: of the link `name`

// Duplicate / Move on the server: target directory and (for a single entry) the new name.
bool showRemoteCopyDialog(QWidget * parent, bool move, const QStringList & names, QString & targetDir, QString & newName, bool remote = true);

// Create folder. `octal`: the permissions it gets, "" = none are set. (Only for a remote one, as in WinSCP)
bool showCreateFolderDialog(QWidget * parent, bool remote, bool canSetRights, QString & name, QString & octal);

// Select / Unselect files by mask.
bool showSelectDialog(QWidget * parent, bool select, QString & mask, bool & applyToDirectories);
// The panel filter mask (empty = show everything).
bool showFilterDialog(QWidget * parent, QString & mask);

// Server and Protocol Information. `space(path, info, error)` is called for the "Space available" page.
void showSessionInfoDialog(QWidget * parent, const engine::SessionInformation & info, const QString & path,
                           const std::function<bool(const QString &, engine::SpaceInfo &, QString *)> & space);
// The same information as plain text (Copy to Clipboard, and the scripted checks).
QString sessionInfoText(const engine::SessionInformation & info);

#endif
