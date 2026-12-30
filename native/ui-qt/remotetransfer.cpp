//---------------------------------------------------------------------------
// remotetransfer.cpp — see remotetransfer.h
//---------------------------------------------------------------------------
#include "remotetransfer.h"
#include "history.h"

#include <QCheckBox>
#include <QComboBox>
#include <QDialog>
#include <QDialogButtonBox>
#include <QGridLayout>
#include <QGroupBox>
#include <QLabel>
#include <QLineEdit>
#include <QMessageBox>
#include <QPushButton>
#include <QSettings>
#include <QVBoxLayout>

#include "enginebridge.h"
#include "icons.h"
#include "panellogic.h"
#include "uicommon.h"

namespace targetpath
{
QString withSlash(const QString & dir) { return dir.endsWith('/') ? dir : dir + "/"; }

void split(const QString & typed, const QString & shown, QString & dir, QString & mask)
{
  const QString full = typed.startsWith('/') ? typed : withSlash(shown) + typed;
  const int at = (int)full.lastIndexOf('/');
  mask = full.mid(at + 1);
  dir = u8(panellogic::normalizePath(s8(at == 0 ? QString("/") : full.left(at))));
}

bool confirmOneName(QWidget * parent, const QString & dir, const QString & mask)
{
  return appMessage(parent, T("Confirm"), T("Are you sure you want to transfer multiple files to a single file '%1' in a directory '%2'?\n\nThe files will overwrite one another.\n\n"
                                            "If you actually want to transfer all files to a directory '%3', keeping their name, make sure you terminate the path with a slash.", mask, dir, withSlash(dir) + mask),
                    QMessageBox::Ok | QMessageBox::Cancel, QMessageBox::Ok, QMessageBox::Cancel) == QMessageBox::Ok;
}
}
using namespace targetpath;

namespace
{

bool confirmShell(QWidget * parent, bool directories)
{
  if (!QSettings().value("prefs/confirmCommandSession", true).toBool()) return true;
  const QString main = directories ? T("Do you want to open a separate shell session to duplicate the directory(ies)?") : T("Do you want to open a separate shell session to duplicate the file(s)?");
  if (uiScripted())
  {
    const bool no = !qEnvironmentVariableIsEmpty("WINSCP_MESSAGE_CANCEL");
    fprintf(stderr, "[dialog] %s -> %s\n", main.toUtf8().constData(), no ? "Cancel" : "OK");
    return !no;
  }
  QMessageBox box(parent); ownMessageBox(box);
  box.setWindowTitle(T("Confirm")); box.setIcon(QMessageBox::Question); box.setTextFormat(Qt::PlainText); box.setText(main);
  setPlainInformativeText(box, directories
    ? T("Current session does not support direct duplication of remote directory(ies). A separate shell session may be opened to process the duplication. "
        "Alternatively you may duplicate the directory(ies) via local temporary copy.")
    : T("Current session does not support direct duplication of remote file(s). A separate shell session may be opened to process the duplication. "
        "Alternatively you may duplicate the file(s) via local temporary copy."));
  box.setStandardButtons(QMessageBox::Ok | QMessageBox::Cancel); box.setDefaultButton(QMessageBox::Ok);
  auto * never = new QCheckBox(T("&Never ask me again")); box.setCheckBox(never);
  if (box.exec() != QMessageBox::Ok) return false;
  if (never->isChecked()) QSettings().setValue("prefs/confirmCommandSession", false);
  return true;
}
}

bool showRemoteTransferDialog(QWidget * parent, RemoteTransfer & t)
{
  QDialog d(parent); d.setWindowTitle(T("Duplicate")); d.setMinimumWidth(500);
  auto * lay = new QVBoxLayout(&d);
  auto * group = new QGroupBox; lay->addWidget(group);
  auto * grid = new QGridLayout(group); grid->setColumnStretch(1, 1); grid->setHorizontalSpacing(12);
  auto * icon = new QLabel; icon->setPixmap(appIcon("duplicate").pixmap(32, 32)); grid->addWidget(icon, 0, 0, 2, 1, Qt::AlignTop);
  auto * session = new QComboBox; session->setObjectName("session"); session->setMaxVisibleItems(16);
  auto * sessionLabel = new QLabel(T("Target &session:")); sessionLabel->setBuddy(session);
  for (const RemoteTransfer::Session & s : t.sessions) { session->addItem(s.name, s.id); if (s.id == t.target) session->setCurrentIndex(session->count() - 1); }
  auto * path = new QLineEdit(withSlash(t.directory) + t.mask); path->setObjectName("target");
  auto * pathLabel = new QLabel(T("Target remote &path:")); pathLabel->setBuddy(path);
  auto * temporary = new QCheckBox(T("Duplicate via local &temporary copy")); temporary->setObjectName("temporary");
  grid->addWidget(sessionLabel, 0, 1); grid->addWidget(session, 1, 1); grid->addWidget(pathLabel, 2, 1); grid->addWidget(history::dropDown(&d, path, history::RemoteTarget), 3, 1); grid->addWidget(temporary, 4, 1);
  auto * bb = new QDialogButtonBox(QDialogButtonBox::Ok | QDialogButtonBox::Cancel);
  auto * ok = bb->button(QDialogButtonBox::Ok); ok->setObjectName("dialogOk");
  lay->addWidget(bb);

  auto chosen = [&] { return t.sessions.value(session->currentIndex()); };
  bool wantTemporary = t.direct == RemoteTransfer::Disallow;       // for the files' own session; kept while another one is chosen
  auto update = [&] {
    const bool own = chosen().id == t.source;
    temporary->setEnabled(own && t.direct != RemoteTransfer::Disallow);
    temporary->setChecked(!own || wantTemporary);
    ok->setEnabled(!path->text().isEmpty());
  };
  QObject::connect(temporary, &QCheckBox::clicked, &d, [&](bool on) { if (chosen().id == t.source) wantTemporary = on; });
  QObject::connect(path, &QLineEdit::textChanged, &d, update);
  QObject::connect(session, &QComboBox::currentIndexChanged, &d, [&] { path->setText(withSlash(chosen().dir) + path->text().section('/', -1)); update(); });
  QObject::connect(bb, &QDialogButtonBox::rejected, &d, &QDialog::reject);
  QObject::connect(bb, &QDialogButtonBox::accepted, &d, [&] {
    QString dir, mask;
    split(path->text(), chosen().dir, dir, mask);
    if (mask == "." || mask == ".." || (!engine::isNameMask(s8(mask)) && t.directoryExists(chosen().id, withSlash(dir) + mask)))
    {
      path->setText(withSlash(path->text()) + "*.*");
      split(path->text(), chosen().dir, dir, mask);
    }
    if (t.several && !engine::isNameMask(s8(mask)) && !confirmOneName(&d, dir, mask)) return;
    if (!temporary->isChecked() && (t.direct == RemoteTransfer::ConfirmShellFiles || t.direct == RemoteTransfer::ConfirmShellDirectories) &&
        !confirmShell(&d, t.direct == RemoteTransfer::ConfirmShellDirectories)) return;
    t.target = chosen().id; t.directory = dir; t.mask = mask; t.viaTemporaryCopy = temporary->isChecked();
    d.accept();
  });
  update();
  path->setFocus();
  return execDialog(d, "duplicate") == QDialog::Accepted;
}
