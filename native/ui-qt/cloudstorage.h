//---------------------------------------------------------------------------
// cloudstorage.h - the storages in rclone's configuration: list, add, change, remove.
//
// They are rclone's own ("remotes"), in its own configuration file: what was set up with rclone is there in FreeSCP, and the reverse.
//---------------------------------------------------------------------------
#ifndef CLOUDSTORAGE_H
#define CLOUDSTORAGE_H

#include <QList>
#include <QString>

class QWidget;

namespace cloudstorage {

struct Storage { QString name, type, description; };

void setup();                                   // where rclone is; when the application starts
bool available();                               // there is one
bool choose(QWidget * parent);                  // one that is on this computer already

// false: `error` says why; empty: the user gave up
bool list(QWidget * parent, QList<Storage> & storages, QString * error);
QString add(QWidget * parent);                  // the name of the new one, "" = none
bool change(QWidget * parent, const QString & name);
bool remove(QWidget * parent, const QString & name);

} // namespace cloudstorage
#endif
