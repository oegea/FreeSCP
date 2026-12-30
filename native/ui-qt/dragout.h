//---------------------------------------------------------------------------
// dragout.h — remote files dragged to other applications.
//
// macOS: file promises. The drag names the files only; when they are dropped the receiver says where it
// wants each of them, and they are downloaded to there. (WinSCP drags a fake directory and finds out where
// Explorer put it.) Elsewhere there is nothing like it that file managers share: see main.cpp, "handover".
//---------------------------------------------------------------------------
#ifndef WINSCP_UIQT_DRAGOUT_H
#define WINSCP_UIQT_DRAGOUT_H

#include <QImage>
#include <QList>
#include <QString>
#include <QStringList>
#include <functional>

class QWidget;

namespace dragout {

struct Item { QString name; bool directory = false; QImage icon; };
// To be called once, when the file is at its place (true) or will not come (false)
typedef std::function<void(bool)> Done;
// UI thread: `name` has been dropped and is wanted at `path`
typedef std::function<void(const QString & name, const QString & path, const Done & done)> Write;

// Starts dragging, from a mouse move over `view`. Returns at once; `ended`: the button was released. The
// files may be asked for later. False where there are no promises.
bool start(QWidget * view, const QList<Item> & items, const Write & write, const std::function<void()> & ended);
// Test: makes the same promises and asks for them as a receiver does, for the directory `dir`. (The system's
// own NSFilePromiseReceiver only works at the end of a real drag, which needs a mouse.)
// `received` gets "name=path" or "name!error" for each.
bool collect(const QList<Item> & items, const Write & write, const QString & dir, const std::function<void(const QStringList &)> & received);
// A new directory on the volume of `dir` to download into; "" and `error` if there is none
QString staging(const QString & dir, QString & error);

} // namespace dragout

#endif
