//---------------------------------------------------------------------------
// keytools.cpp — see keytools.h. Wording: source/resource/TextsWin1.rc (LOGIN_...), TextsCore1.rc (PUBLIC_KEY_...).
//---------------------------------------------------------------------------
#include "keytools.h"
#include "opwindow.h"
#include "uicommon.h"

#include <QApplication>
#include <QClipboard>
#include <QCryptographicHash>
#include <QDialogButtonBox>
#include <QDir>
#include <QFileDialog>
#include <QFileInfo>
#include <QFontDatabase>
#include <QFormLayout>
#include <QHBoxLayout>
#include <QInputDialog>
#include <QProcess>
#include <QProcessEnvironment>
#include <QPushButton>
#include <QSaveFile>
#include <QStandardPaths>
#include <QSysInfo>
#include <QToolButton>
#include <QTreeWidget>
#include <QVBoxLayout>

namespace {

std::function<engine::ConnectResult(const engine::ConnectOptions &)> gConnect;

QString keygenPath() { return QStandardPaths::findExecutable("ssh-keygen"); }

// The public key of a file; asks for the passphrase where it cannot be read without. `line` stays empty: cancelled or reported.
engine::PublicKeyLine publicKeyOf(QWidget * parent, const QString & title, const QString & keyFile)
{
  engine::PublicKeyLine k = engine::publicKeyLine(s8(keyFile), std::string());
  for (int attempt = 0; attempt < 3 && k.line.empty() && k.needsPassphrase; ++attempt)
  {
    QString pass; bool given = true;
    if (uiScripted()) { pass = qEnvironmentVariable("WINSCP_KEY_PASSPHRASE"); given = attempt == 0 && !pass.isEmpty(); }
    else pass = QInputDialog::getText(parent, title, (attempt == 0 ? QString() : T("Wrong passphrase.") + "\n\n") + T("Passphrase for key \"%1\":", QFileInfo(keyFile).fileName()),
                                      QLineEdit::Password, QString(), &given);
    if (!given) return k;
    k = engine::publicKeyLine(s8(keyFile), s8(pass));
  }
  if (k.line.empty()) appMessage(parent, title, u8(k.error));
  return k;
}

} // namespace

namespace keytools {

void setConnect(const std::function<engine::ConnectResult(const engine::ConnectOptions &)> & connect) { gConnect = connect; }
bool canGenerate() { return !keygenPath().isEmpty(); }

QString generateKeyPair(QWidget * parent)
{
  const QString title = T("Generate New Key Pair");
  struct Kind { const char * text; const char * type; const char * bits; const char * file; };
  static const Kind kinds[] = { { TN("EdDSA (Ed25519)"), "ed25519", "", "id_ed25519" }, { TN("RSA (4096 bits)"), "rsa", "4096", "id_rsa" }, { TN("ECDSA (NIST P-521)"), "ecdsa", "521", "id_ecdsa" } };
  QDialog d(parent);
  d.setWindowTitle(title); d.setMinimumWidth(460);
  auto * lay = new QVBoxLayout(&d);
  auto * form = new QFormLayout; form->setFieldGrowthPolicy(QFormLayout::ExpandingFieldsGrow); lay->addLayout(form);
  auto * type = new QComboBox; type->setObjectName("keyType"); for (const Kind & k : kinds) type->addItem(k.text);
  auto * file = new QLineEdit; file->setObjectName("keyFile");
  auto * comment = new QLineEdit(qEnvironmentVariable("USER") + "@" + QSysInfo::machineHostName()); comment->setObjectName("comment");
  auto * pass = new QLineEdit, * again = new QLineEdit; pass->setObjectName("passphrase"); again->setObjectName("passphrase2");
  pass->setEchoMode(QLineEdit::Password); again->setEchoMode(QLineEdit::Password);
  auto * fileRow = new QWidget; auto * fileLay = new QHBoxLayout(fileRow); fileLay->setContentsMargins(0, 0, 0, 0);
  auto * browse = new QToolButton; browse->setText("\xE2\x80\xA6"); fileLay->addWidget(file, 1); fileLay->addWidget(browse);
  form->addRow(T("Key &type:"), type); form->addRow(T("Private &key file:"), fileRow); form->addRow(T("Key &comment:"), comment);
  form->addRow(T("Key &passphrase:"), pass); form->addRow(T("C&onfirm passphrase:"), again);
  auto * hint = new QLabel(T("The public key is saved beside the private one, with the extension .pub. The passphrase protects the private key if somebody gets hold of the file; it cannot be recovered."));
  hint->setWordWrap(true); hint->setStyleSheet("color: gray;"); lay->addWidget(hint); lay->addStretch(1);
  auto propose = [=] {           // a name that is free
    const QString base = QDir::homePath() + "/.ssh/" + kinds[type->currentIndex()].file;
    QString f = base; for (int i = 2; QFileInfo::exists(f) || QFileInfo::exists(f + ".pub"); ++i) f = base + "_" + QString::number(i);
    file->setText(f); };
  propose();
  QObject::connect(type, &QComboBox::currentIndexChanged, &d, [=](int) { if (QFileInfo(file->text()).path() == QDir::homePath() + "/.ssh") propose(); });
  QObject::connect(browse, &QToolButton::clicked, &d, [&d, file] {
    const QString f = QFileDialog::getSaveFileName(&d, T("Save private key"), file->text(), QString(), nullptr, QFileDialog::DontConfirmOverwrite);
    if (!f.isEmpty()) file->setText(f); });
  auto * bb = new QDialogButtonBox(QDialogButtonBox::Ok | QDialogButtonBox::Cancel);
  bb->button(QDialogButtonBox::Ok)->setText(T("&Generate")); bb->button(QDialogButtonBox::Ok)->setObjectName("dialogOk"); lay->addWidget(bb);
  QObject::connect(bb, &QDialogButtonBox::rejected, &d, &QDialog::reject);
  QString made;
  QObject::connect(bb, &QDialogButtonBox::accepted, &d, [&] {
    auto refuse = [&](const QString & text, QWidget * w) { appMessage(&d, title, text); w->setFocus(); };
    QString f = file->text().trimmed(); if (f.startsWith("~/")) f = QDir::homePath() + f.mid(1);
    if (!f.startsWith('/')) { refuse(T("Enter the full path of the private key file."), file); return; }
    for (const QString & x : { f, f + ".pub" }) if (QFileInfo::exists(x) || QFileInfo(x).isSymLink()) { refuse(T("\"%1\" already exists. Choose another name.", x), file); return; }
    if (pass->text() != again->text()) { refuse(T("The two passphrases are not the same."), again); return; }
    if (!pass->text().isEmpty() && pass->text().size() < 5) { refuse(T("The passphrase needs at least five characters."), pass); return; }
    const QString dir = QFileInfo(f).path();
    if (!QFileInfo(dir).isDir())
    {
      if (dir != QDir::homePath() + "/.ssh" || !QDir().mkdir(dir)) { refuse(T("The directory \"%1\" does not exist.", dir), file); return; }
      QFile::setPermissions(dir, QFile::ReadOwner | QFile::WriteOwner | QFile::ExeOwner);
    }
    const Kind & k = kinds[type->currentIndex()];
    QStringList args = { "-q", "-t", k.type, "-C", comment->text().trimmed(), "-f", f };
    if (*k.bits) args << "-b" << k.bits;
    QProcess p;
    QProcessEnvironment env = QProcessEnvironment::systemEnvironment(); env.remove("SSH_ASKPASS"); env.remove("SSH_ASKPASS_REQUIRE"); env.remove("DISPLAY"); p.setProcessEnvironment(env);
    p.setProcessChannelMode(QProcess::MergedChannels);
    QApplication::setOverrideCursor(Qt::WaitCursor);
    p.start(keygenPath(), args);
    // the passphrase goes through its standard input: every user of the computer can read the arguments of a program
    p.write((pass->text() + "\n" + pass->text() + "\n").toUtf8()); p.closeWriteChannel();
    const bool ended = p.waitForFinished(120000);
    if (!ended) { p.kill(); p.waitForFinished(2000); }
    QApplication::restoreOverrideCursor();
    if (!ended || p.exitStatus() != QProcess::NormalExit || p.exitCode() != 0 || !QFileInfo::exists(f) || !QFileInfo::exists(f + ".pub"))
    { refuse(T("The key pair could not be made.\n\n%1", QString::fromUtf8(p.readAll()).trimmed()), file); return; }
    made = f; d.accept();
  });
  if (execDialog(d, "generatekey") != QDialog::Accepted) return QString();
  if (uiScripted()) fprintf(stderr, "[generatekey] %s\n", made.toUtf8().constData());
  return made;
}

QString chooseAgentKey(QWidget * parent, const QString & current)
{
  const QString title = T("Keys of the Agent");
  std::vector<agentkeys::Key> keys; bool answered = false;
  const opwindow::Outcome o = opwindow::run(parent, title, "lock", 0, [&](const opwindow::Step & step) { step(u8(engine::agentSocket()), 0); answered = engine::agentIdentities(keys); });
  if (o.cancelled) return QString();
  if (!answered) { appMessage(parent, title, T("The SSH agent does not answer.")); return QString(); }
  if (keys.empty()) { appMessage(parent, title, T("The SSH agent has no keys. If it belongs to a password manager, that may have to be unlocked first.")); return QString(); }
  auto line = [](const agentkeys::Key & k) { return u8(k.algorithm) + " " + QString::fromLatin1(QByteArray::fromStdString(k.blob).toBase64()); };
  auto hash = [](const agentkeys::Key & k) { return QCryptographicHash::hash(QByteArray::fromStdString(k.blob), QCryptographicHash::Sha256); };

  QDialog d(parent); d.setWindowTitle(title); d.resize(720, 300);
  auto * lay = new QVBoxLayout(&d);
  auto * label = new QLabel(T("&Key to log in with:")); lay->addWidget(label);
  auto * list = new QTreeWidget; list->setObjectName("agentKeys"); label->setBuddy(list); lay->addWidget(list, 1);
  list->setRootIsDecorated(false); list->setUniformRowHeights(true); list->setHeaderLabels({ T("Comment"), T("Type"), T("Fingerprint") });
  QString now; if (QFile f(current); !current.isEmpty() && f.size() < 100000 && f.open(QIODevice::ReadOnly)) now = QString::fromUtf8(f.readAll());
  for (const agentkeys::Key & k : keys)
  {
    auto * it = new QTreeWidgetItem(list, { u8(k.comment), u8(k.algorithm), "SHA256:" + QString::fromLatin1(hash(k).toBase64(QByteArray::OmitTrailingEquals)) });
    if (now.contains(line(k)) || list->currentItem() == nullptr) list->setCurrentItem(it);
  }
  for (int c = 0; c < 3; ++c) list->resizeColumnToContents(c);
  list->setColumnWidth(0, qBound(120, list->columnWidth(0) + 12, 260)); list->setColumnWidth(1, list->columnWidth(1) + 12);
  auto * hint = new QLabel(T("Only this key is then requested from the agent, where the private key stays. The site gets a file with the public key."));
  hint->setWordWrap(true); hint->setStyleSheet("color: gray;"); lay->addWidget(hint);
  auto * bb = new QDialogButtonBox(QDialogButtonBox::Ok | QDialogButtonBox::Cancel); lay->addWidget(bb);
  QObject::connect(bb, &QDialogButtonBox::accepted, &d, &QDialog::accept); QObject::connect(bb, &QDialogButtonBox::rejected, &d, &QDialog::reject);
  QObject::connect(list, &QTreeWidget::itemDoubleClicked, &d, &QDialog::accept);
  if (uiScripted()) for (int i = 0; i < list->topLevelItemCount(); ++i) fprintf(stdout, "[agentkey] <%s> %s %s\n", list->topLevelItem(i)->text(0).toUtf8().constData(), list->topLevelItem(i)->text(1).toUtf8().constData(), list->topLevelItem(i)->text(2).toUtf8().constData());
  if (execDialog(d, "agentkeys") != QDialog::Accepted || list->currentItem() == nullptr) return QString();
  const agentkeys::Key & k = keys[(size_t)list->indexOfTopLevelItem(list->currentItem())];
  if (now.contains(line(k))) return current;                        // (a file of the user's own)

  const QString dir = QFileInfo(u8(engine::engineIniFile())).absolutePath() + "/freescp-agent-keys", file = dir + "/" + u8(agentkeys::fileName(k, hash(k).toHex().left(12).toStdString()));
  const QByteArray text = (line(k) + " " + u8(k.comment)).trimmed().toUtf8() + "\n";
  if (QFile f(file); f.open(QIODevice::ReadOnly) && f.readAll() == text) return file;
  QSaveFile f(file);
  if ((!QFileInfo(dir).isDir() && (!QDir().mkpath(dir) || !QFile::setPermissions(dir, QFile::ReadOwner | QFile::WriteOwner | QFile::ExeOwner)))
      || !f.open(QIODevice::WriteOnly) || f.write(text) != text.size() || !f.commit())
  { appMessage(parent, title, T("The file \"%1\" could not be written.", file)); return QString(); }
  return file;
}

void displayPublicKey(QWidget * parent, const QString & keyFile)
{
  const engine::PublicKeyLine k = publicKeyOf(parent, T("Display Public Key"), keyFile);
  if (k.line.empty()) return;
  QDialog d(parent);
  d.setWindowTitle(T("Information")); d.resize(560, 240);
  auto * lay = new QVBoxLayout(&d);
  auto * caption = new QLabel(k.certificate ? T("This key contains an OpenSSH certificate.\nIt is not supposed to be added to OpenSSH authorized_keys file.")
                                            : T("Public key for pasting into OpenSSH authorized_keys file:"));
  QFont bold = caption->font(); bold.setBold(true); caption->setFont(bold); lay->addWidget(caption);
  auto * text = new QPlainTextEdit(u8(k.line)); text->setObjectName("publicKey"); text->setReadOnly(true);
  text->setWordWrapMode(QTextOption::WrapAnywhere); text->setFont(QFontDatabase::systemFont(QFontDatabase::FixedFont)); lay->addWidget(text, 1);
  auto * bb = new QDialogButtonBox(QDialogButtonBox::Ok);
  auto * copy = bb->addButton(T("&Copy Key"), QDialogButtonBox::ActionRole); copy->setObjectName("copyKey");
  lay->addWidget(bb);
  QObject::connect(copy, &QPushButton::clicked, &d, [&] { QApplication::clipboard()->setText(u8(k.line)); });
  QObject::connect(bb, &QDialogButtonBox::accepted, &d, &QDialog::accept);
  if (uiScripted()) fprintf(stderr, "[publickey] %s\n", k.line.c_str());
  execDialog(d, "publickey");
}

bool installPublicKey(QWidget * parent, const engine::ConnectOptions * site, QString & keyFile)
{
  const QString title = T("Install Public Key into Server");
  QString file = keyFile;
  if (uiScripted()) { if (!qEnvironmentVariableIsEmpty("WINSCP_KEY_FILE")) file = qEnvironmentVariable("WINSCP_KEY_FILE"); }
  else file = QFileDialog::getOpenFileName(parent, T("Select key to install into server"), file.isEmpty() ? QDir::homePath() + "/.ssh" : file, T("All Files (*)"));
  if (file.isEmpty()) return false;
  const engine::PublicKeyLine k = publicKeyOf(parent, title, file);
  if (k.line.empty()) return false;
  if (k.certificate)
  { appMessage(parent, title, T("This key contains an OpenSSH certificate.\nIt is not supposed to be added to OpenSSH authorized_keys file.")); return false; }

  // The site's account: over a session of its own, which nobody sees and which is gone afterwards
  struct Own { int before = -1; bool open = false; ~Own() { if (open) { engine::closeSession(engine::activeSession()); if (before >= 0) engine::switchSession(before); } } } own;
  if (site != nullptr)
  {
    engine::ConnectOptions o = *site;
    o.protocol = engine::Protocol::Sftp; o.scpFallback = false;
    o.encryptFiles = false; o.encryptKey.clear(); o.remoteDir.clear(); o.localDir.clear();
    if (QFileInfo(u8(o.keyFile)) == QFileInfo(file))
    {
      // The server does not know this key yet. What stands in the password field is the key's passphrase if it has one:
      // that is not to be sent to the server. (The account's password is asked for then.)
      o.keyFile.clear();
      if (k.encrypted) o.password.clear();
    }
    own.before = engine::activeSession();
    if (!gConnect) return false;
    const engine::ConnectResult r = gConnect(o);
    if (!r.ok) { if (!r.cancelled) appMessage(parent, title, u8(r.error)); return false; }
    own.open = true;
  }
  if (!engine::sshIsOpenSsh()
      && appMessage(parent, title, T("Install public key to non-OpenSSH server?\n\nInstalling public key is supported for OpenSSH server only (authorized_keys file).\n\nYour server is %1.", u8(engine::sshImplementation())), QMessageBox::Ok | QMessageBox::Cancel, QMessageBox::Ok, QMessageBox::Cancel) != QMessageBox::Ok) return false;
  std::string message, error;
  QApplication::setOverrideCursor(Qt::WaitCursor);
  const bool ok = engine::installPublicKey(k.line, &message, &error);
  QApplication::restoreOverrideCursor();
  if (ok) appInformation(parent, title, u8(message)); else appMessage(parent, title, u8(error));
  if (ok) keyFile = file;
  return ok;
}

} // namespace keytools
