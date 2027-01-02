//---------------------------------------------------------------------------
// customcommands.cpp - see customcommands.h.
//---------------------------------------------------------------------------
#include "customcommands.h"
#include "enginebridge.h"
#include "extensions.h"
#include "history.h"
#include "uicommon.h"

#include <QApplication>
#include <QCheckBox>
#include <QClipboard>
#include <QDialog>
#include <QDialogButtonBox>
#include <QEventLoop>
#include <QFontDatabase>
#include <QFormLayout>
#include <QGridLayout>
#include <QGroupBox>
#include <QHBoxLayout>
#include <QKeySequenceEdit>
#include <QLabel>
#include <QLineEdit>
#include <QMenu>
#include <QPlainTextEdit>
#include <QProcess>
#include <QProgressDialog>
#include <QPushButton>
#include <QRadioButton>
#include <QSettings>
#include <QTreeWidget>
#include <QVBoxLayout>

namespace customcommands
{

List defaults()
{
  // TWinConfiguration::DefaultLocalized; "Print" with this system's command instead of Notepad
  auto make = [](const QString & name, const QString & command) { Command c; c.name = name; c.command = command; return c; };
  Command execute = make(T("&Execute"), "\"./!\"");
  Command touch = make(T("&Touch"), "touch \"!\""); touch.directories = touch.recursive = true;
  Command tar = make(T("Ta&r/GZip\xE2\x80\xA6"), "tar -cz  -f \"!?" + T("&Archive Name:") + "?archive.tgz!\" !&"); tar.directories = true;
  Command untar = make(T("&UnTar/GZip\xE2\x80\xA6"), "tar -xz --directory=\"!?" + T("&Extract to directory:") + "?.!\" -f \"!\"");
  Command grep = make(T("&Grep\xE2\x80\xA6"), "grep \"!?" + T("&Search for pattern:") + "?!\" !&"); grep.showResults = true;
  Command print = make(T("&Print"), "lpr \"!\""); print.local = true;
  return { execute, touch, tar, untar, grep, print };
}

static List own()
{
  QSettings s;
  if (!s.contains("customCommands/size")) return defaults();
  List list;
  const int n = s.beginReadArray("customCommands");
  for (int i = 0; i < n; ++i)
  {
    s.setArrayIndex(i);
    Command c;
    c.name = s.value("name").toString(); c.command = s.value("command").toString();
    c.local = s.value("local").toBool(); c.directories = s.value("directories").toBool();
    c.recursive = s.value("recursive").toBool(); c.showResults = s.value("showResults").toBool();
    c.copyResults = s.value("copyResults").toBool(); c.remoteFiles = s.value("remoteFiles").toBool();
    c.shortcut = s.value("shortcut").toString();
    if (!c.name.isEmpty() && !c.command.isEmpty()) list.push_back(c);
  }
  s.endArray();
  return list;
}

List load() { List list = own(); for (const Command & c : extensions::load()) list.push_back(c); return list; }

void save(const List & all)
{
  List list; for (const Command & c : all) if (c.extension.isEmpty()) list.push_back(c);
  QSettings s;
  s.remove("customCommands");
  s.beginWriteArray("customCommands", (int)list.size());
  for (int i = 0; i < (int)list.size(); ++i)
  {
    const Command & c = list[(size_t)i];
    s.setArrayIndex(i);
    s.setValue("name", c.name); s.setValue("command", c.command); s.setValue("local", c.local);
    s.setValue("directories", c.directories); s.setValue("recursive", c.recursive);
    s.setValue("showResults", c.showResults); s.setValue("copyResults", c.copyResults);
    s.setValue("remoteFiles", c.remoteFiles); s.setValue("shortcut", c.shortcut);
  }
  s.endArray();
  s.setValue("customCommands/size", (int)list.size());    // also when it is empty: not the defaults again
  s.sync();
}

bool editDialog(QWidget * parent, Command & c, Mode mode, const List & list, const QStringList & taken)
{
  QDialog d(parent);
  d.setWindowTitle(mode == Mode::Add ? T("Add Custom Command") : mode == Mode::Edit ? T("Edit Custom Command") : T("Custom Command"));
  auto * lay = new QVBoxLayout(&d);
  auto * box = new QGroupBox; auto * grid = new QGridLayout(box);
  auto * name = new QLineEdit(c.name); name->setObjectName("description");
  auto * command = new QLineEdit(c.command); command->setObjectName("command"); command->setMinimumWidth(420);
  auto * nameLabel = new QLabel(T("&Description:")); nameLabel->setBuddy(name);
  auto * commandLabel = new QLabel(T("&Custom command:")); commandLabel->setBuddy(command);
  auto * hint = new QLabel("<a href=\"#\">" + T("patterns") + "</a>"); hint->setTextFormat(Qt::RichText); hint->setObjectName("patterns");
  const QString patterns =
    T("!!\texclamation mark\n!\tfile name\n!&\tlist of selected files (quoted, space-delimited)\n!/\tcurrent remote path\n"
    "!S\tcurrent session URL\n!@\tcurrent session hostname\n!U\tcurrent session username\n!P\tcurrent session password\n"
    "!#\tcurrent session port number\n!N\tcurrent session name\n!K\tcurrent session private key path\n"
    "!?prompt[\\]?default!\tuser-entered value with given prompt and default (optional \\ avoids escaping)\n"
    "!`command`\toutput of local command\n\nLocal command patterns:\n!\\\tcurrent local path\n!^!\tfile name from local panel\n\n"
    "Example:\ngrep \"!?Pattern:?!\" !&");
  hint->setToolTip(patterns);
  QObject::connect(hint, &QLabel::linkActivated, &d, [&d, patterns] { appInformation(&d, T("Patterns"), patterns); });
  auto * remote = new QRadioButton(T("&Remote command")); remote->setObjectName("remote");
  auto * local = new QRadioButton(T("&Local command")); local->setObjectName("local");
  auto * dirs = new QCheckBox(T("&Apply to directories")); dirs->setObjectName("directories");
  auto * recursive = new QCheckBox(T("&Execute recursively")); recursive->setObjectName("recursive");
  auto * show = new QCheckBox(T("&Show results")); show->setObjectName("showResults");
  auto * copy = new QCheckBox(T("Copy results to clip&board")); copy->setObjectName("copyResults");
  auto * remoteFiles = new QCheckBox(T("&Use remote files")); remoteFiles->setObjectName("remoteFiles");
  auto * keys = new QKeySequenceEdit(QKeySequence::fromString(c.shortcut, QKeySequence::PortableText));
  auto * keysLabel = new QLabel(T("&Keyboard shortcut:")); keysLabel->setBuddy(keys);
  auto * keysClear = new QPushButton(T("Clear")); keysClear->setAutoDefault(false);
  QObject::connect(keysClear, &QPushButton::clicked, keys, &QKeySequenceEdit::clear);
  (c.local ? local : remote)->setChecked(true);
  dirs->setChecked(c.directories); recursive->setChecked(c.recursive); show->setChecked(c.showResults);
  copy->setChecked(c.copyResults); remoteFiles->setChecked(c.remoteFiles);
  int r = 0;
  if (mode != Mode::AdHoc) { grid->addWidget(nameLabel, r++, 0, 1, 2); grid->addWidget(name, r++, 0, 1, 2); }
  grid->addWidget(commandLabel, r++, 0, 1, 2); grid->addWidget(history::dropDown(&d, command, "CustomCommand"), r++, 0, 1, 2);
  grid->addWidget(hint, r++, 1, Qt::AlignRight);
  grid->addWidget(remote, r, 0); grid->addWidget(local, r++, 1);
  grid->addWidget(dirs, r, 0); grid->addWidget(recursive, r++, 1);
  grid->addWidget(show, r, 0); grid->addWidget(copy, r++, 1);
  grid->addWidget(remoteFiles, r++, 0);
  if (mode != Mode::AdHoc)
  {
    auto * row = new QHBoxLayout; row->addWidget(keysLabel); row->addWidget(keys, 1); row->addWidget(keysClear);
    grid->addLayout(row, r++, 0, 1, 2);
  }
  lay->addWidget(box);
  auto * bb = new QDialogButtonBox(QDialogButtonBox::Ok | QDialogButtonBox::Cancel);
  auto * ok = bb->button(QDialogButtonBox::Ok); ok->setObjectName("dialogOk");
  lay->addWidget(bb);

  // What the patterns allow, as TCustomCommandDialog::UpdateControls has it
  auto sync = [=] {
    ok->setEnabled(!command->text().trimmed().isEmpty() && (mode == Mode::AdHoc || !name->text().trimmed().isEmpty()));
    const engine::CommandTraits t = engine::commandTraits(s8(command->text()), local->isChecked());
    const bool known = t.error.empty();
    remoteFiles->setEnabled(local->isChecked() && known && t.file && !recursive->isChecked());
    recursive->setEnabled((!known || (t.file && !t.fileList && !t.localFile)) && !(remoteFiles->isEnabled() && remoteFiles->isChecked()));
    dirs->setEnabled(!known || t.file);
    show->setEnabled(remote->isChecked());
  };
  sync();
  for (QLineEdit * e : { name, command }) QObject::connect(e, &QLineEdit::textChanged, &d, sync);
  for (QAbstractButton * b : { (QAbstractButton *)remote, (QAbstractButton *)local, (QAbstractButton *)recursive, (QAbstractButton *)remoteFiles })
    QObject::connect(b, &QAbstractButton::toggled, &d, sync);
  QObject::connect(bb, &QDialogButtonBox::rejected, &d, &QDialog::reject);
  const QString original = c.name, originalKeys = c.shortcut;
  QObject::connect(bb, &QDialogButtonBox::accepted, &d, [&] {
    const QString n = name->text().trimmed();
    if (mode != Mode::AdHoc && (mode == Mode::Add || n != original))
      for (const Command & other : list)
        if (other.name.compare(n, Qt::CaseInsensitive) == 0)
        { appMessage(&d, d.windowTitle(), T("Custom command with description '%1' already exists.", n)); name->setFocus(); return; }
    const engine::CommandTraits t = engine::commandTraits(s8(command->text()), local->isChecked());
    if (!t.error.empty()) { appMessage(&d, d.windowTitle(), u8(t.error)); command->setFocus(); return; }
    const QString k = keys->keySequence().toString(QKeySequence::PortableText);
    if (!k.isEmpty() && k != originalKeys)
    {
      bool used = taken.contains(k);
      for (const Command & other : list) used = used || (other.shortcut == k);
      if (used) { appMessage(&d, d.windowTitle(), T("The keyboard shortcut %1 is already in use.", keys->keySequence().toString(QKeySequence::NativeText))); keys->setFocus(); return; }
    }
    d.accept();
  });
  if (execDialog(d, "customcommand") != QDialog::Accepted) return false;
  c.name = name->text().trimmed(); c.command = command->text();
  c.local = local->isChecked();
  c.directories = dirs->isChecked();
  c.recursive = recursive->isChecked() && recursive->isEnabled();
  c.showResults = show->isChecked() && show->isEnabled();
  c.copyResults = copy->isChecked();
  c.remoteFiles = remoteFiles->isChecked() && remoteFiles->isEnabled();
  c.shortcut = keys->keySequence().toString(QKeySequence::PortableText);
  return true;
}

QWidget * preferencesPage(QDialog * dialog, const std::shared_ptr<List> & items, const std::shared_ptr<extensions::Changes> & changes, const QString & site, const QStringList & taken)
{
  auto * page = new QWidget; auto * lay = new QVBoxLayout(page);
  auto * box = new QGroupBox(T("Custom commands")); auto * boxLay = new QVBoxLayout(box);
  auto * view = new QTreeWidget; view->setObjectName("customCommandList");
  view->setRootIsDecorated(false); view->setHeaderLabels({ T("Description"), T("Command"), "L/R" });
  view->setColumnWidth(0, 130); view->setColumnWidth(1, 230);
  auto fill = [view, items](int select) {
    view->clear();
    for (const Command & c : *items)
    {
      auto * item = new QTreeWidgetItem({ QString(c.name).remove('&'), c.command, c.local ? "L" : "R" });
      if (!c.extension.isEmpty()) item->setToolTip(0, plainTip(QString(c.name).remove('&') + (c.details->description.empty() ? QString() : "\n" + u8(c.details->description)) + "\n" + c.file));
      view->addTopLevelItem(item);
    }
    if (select >= 0 && select < view->topLevelItemCount()) view->setCurrentItem(view->topLevelItem(select));
  };
  fill(0);
  auto * btns = new QGridLayout;
  auto * add = new QPushButton(T("&Add\xE2\x80\xA6")); auto * edit = new QPushButton(T("&Edit\xE2\x80\xA6")); edit->setObjectName("commandEdit"); auto * remove = new QPushButton(T("&Remove")); remove->setObjectName("commandRemove");
  auto * up = new QPushButton(T("&Up")); auto * down = new QPushButton(T("&Down"));
  btns->addWidget(add, 0, 0); btns->addWidget(edit, 0, 1); btns->addWidget(up, 0, 3); btns->addWidget(remove, 1, 0); btns->addWidget(down, 1, 3); btns->setColumnStretch(2, 1);
  boxLay->addWidget(view, 1); boxLay->addLayout(btns);
  auto current = [view] { return view->indexOfTopLevelItem(view->currentItem()); };
  auto sync = [=] {
    const int i = current(), n = (int)items->size();
    const auto isExtension = [&](int k) { return k >= 0 && k < n && !(*items)[(size_t)k].extension.isEmpty(); };
    edit->setEnabled(i >= 0); edit->setText(isExtension(i) ? T("&Configure\xE2\x80\xA6") : T("&Edit\xE2\x80\xA6")); remove->setEnabled(i >= 0);
    up->setEnabled(i > 0 && isExtension(i) == isExtension(i - 1)); down->setEnabled(i >= 0 && i < n - 1 && isExtension(i) == isExtension(i + 1));
  };
  sync();
  QObject::connect(view, &QTreeWidget::currentItemChanged, dialog, sync);
  // the commands are the first ones, the extensions the last
  auto own = [items] { return (int)std::count_if(items->begin(), items->end(), [](const Command & c) { return c.extension.isEmpty(); }); };
  auto * kinds = new QMenu(add); add->setMenu(kinds);
  kinds->addAction(T("&Custom Command\xE2\x80\xA6"), dialog, [=] {
    Command c;
    if (!editDialog(dialog, c, Mode::Add, *items, taken)) return;
    int i = current(); if (i < 0 || i > own()) i = own();
    items->insert(items->begin() + i, c); fill(i); sync();
  });
  auto * addExtension = kinds->addAction(T("E&xtension\xE2\x80\xA6"), dialog, [=] {
    Command c;
    if (!changes->add(dialog, *items, c)) return;
    const int i = current() >= own() ? current() : (int)items->size();
    items->insert(items->begin() + i, c); fill(i); sync();
  });
  addExtension->setObjectName("addExtension");
  auto change = [=] {
    const int i = current(); if (i < 0) return;
    Command c = (*items)[(size_t)i];
    if (!c.extension.isEmpty()) { if (changes->configure(dialog, c, site, *items, taken)) { (*items)[(size_t)i] = c; fill(i); sync(); } return; }
    if (editDialog(dialog, c, Mode::Edit, *items, taken)) { (*items)[(size_t)i] = c; fill(i); sync(); }
  };
  QObject::connect(edit, &QPushButton::clicked, dialog, change);
  QObject::connect(view, &QTreeWidget::itemDoubleClicked, dialog, change);
  QObject::connect(remove, &QPushButton::clicked, dialog, [=] {
    const int i = current(); if (i < 0) return;
    if (const Command & c = (*items)[(size_t)i]; !c.extension.isEmpty()) changes->remove(c);
    items->erase(items->begin() + i); fill(qMin(i, (int)items->size() - 1)); sync();
  });
  auto move = [=](int by) {
    const int i = current(), j = i + by;
    if (i < 0 || j < 0 || j >= (int)items->size() || (*items)[(size_t)i].extension.isEmpty() != (*items)[(size_t)j].extension.isEmpty()) return;
    std::swap((*items)[(size_t)i], (*items)[(size_t)j]); fill(j); sync();
  };
  QObject::connect(up, &QPushButton::clicked, dialog, [=] { move(-1); });
  QObject::connect(down, &QPushButton::clicked, dialog, [=] { move(1); });
  auto * hint = new QLabel(T("Run them from Files > File Custom Commands, or with their keyboard shortcut."));
  hint->setWordWrap(true); hint->setStyleSheet("color: gray;");
  lay->addWidget(box, 1); lay->addWidget(hint);
  return page;
}

bool ask(QWidget * parent, const Command & c, const QString & localDir, QString & answered, QString & error)
{
  error.clear();
  const std::vector<engine::CommandPrompt> prompts = engine::commandPrompts(s8(c.command), c.local);
  std::vector<std::string> answers;
  if (!prompts.empty())
  {
    QDialog d(parent);
    const QString name = QString(c.name).remove('&').remove(QChar(0x2026));
    d.setWindowTitle(name.isEmpty() ? T("Custom Command") : T("'%1' command parameters", name));
    auto * form = new QFormLayout(&d); form->setRowWrapPolicy(QFormLayout::WrapAllRows);
    std::vector<QLineEdit *> edits;
    for (const engine::CommandPrompt & p : prompts)
    {
      auto * e = new QLineEdit(u8(p.value)); e->setMinimumWidth(320);
      e->setObjectName(QString("param%1").arg(edits.size()));
      form->addRow(p.prompt.empty() ? T("&Parameter value:") : u8(p.prompt), e);
      edits.push_back(e);
    }
    auto * bb = new QDialogButtonBox(QDialogButtonBox::Ok | QDialogButtonBox::Cancel);
    form->addRow(bb);
    QObject::connect(bb, &QDialogButtonBox::accepted, &d, &QDialog::accept);
    QObject::connect(bb, &QDialogButtonBox::rejected, &d, &QDialog::reject);
    if (execDialog(d, "commandparams") != QDialog::Accepted) return false;
    for (QLineEdit * e : edits) answers.push_back(s8(e->text()));
  }
  std::string done, err;
  const bool ok = engine::answerCommand(s8(c.command), c.local, answers, s8(localDir),
    [&](const engine::LocalCommandLine & cmd, std::string & out) {
      QString o, e;
      if (!runLocal(parent, u8(cmd.command), cmd, localDir, &o, e)) { error = e; return false; }
      while (!o.isEmpty() && o.back().isSpace()) o.chop(1);     // as WinSCP does
      out = s8(o);
      return true;
    }, done, &err);
  if (!ok && error.isEmpty()) error = u8(err);
  answered = u8(done);
  return ok;
}

static void prepare(QProcess & p, const engine::LocalCommandLine & line, const QString & dir)
{
  QProcessEnvironment env = QProcessEnvironment::systemEnvironment();
  for (const std::string & v : line.environment) { const size_t eq = v.find('='); env.insert(u8(v.substr(0, eq)), u8(v.substr(eq + 1))); }
  p.setProcessEnvironment(env);
  p.setWorkingDirectory(dir);
  p.setStandardInputFile(QProcess::nullDevice());
  p.setProgram("/bin/sh");
  p.setArguments({ "-c", u8(line.command) });
}

bool startLocal(const engine::LocalCommandLine & line, const QString & dir)
{
  QProcess p;
  prepare(p, line, dir);
  return p.startDetached();
}

bool runLocal(QWidget * parent, const QString & name, const engine::LocalCommandLine & line, const QString & dir, QString * output, QString & error)
{
  error.clear();
  QProcess p;
  prepare(p, line, dir);
  QByteArray out, err;
  QObject::connect(&p, &QProcess::readyReadStandardOutput, &p, [&] { out += p.readAllStandardOutput(); });
  QObject::connect(&p, &QProcess::readyReadStandardError, &p, [&] { err += p.readAllStandardError(); });
  QProgressDialog wait(QString(name).remove('&'), T("Stop"), 0, 0, parent);
  wait.setWindowTitle(T("Custom Command")); wait.setWindowModality(Qt::ApplicationModal); wait.setMinimumDuration(700);
  bool stopped = false;
  QEventLoop loop;
  QObject::connect(&p, &QProcess::finished, &loop, &QEventLoop::quit);
  QObject::connect(&p, &QProcess::errorOccurred, &loop, [&](QProcess::ProcessError e) { if (e == QProcess::FailedToStart) loop.quit(); });
  QObject::connect(&wait, &QProgressDialog::canceled, &p, [&] { stopped = true; p.terminate(); QTimer::singleShot(2000, &p, [&p] { p.kill(); }); });
  p.start();
  wait.setValue(0);
  if (p.state() != QProcess::NotRunning) loop.exec();
  if (stopped) return false;
  if (p.error() == QProcess::FailedToStart) { error = p.errorString(); return false; }
  out += p.readAllStandardOutput(); err += p.readAllStandardError();
  if (output != nullptr) *output = QString::fromUtf8(out);
  if (p.exitStatus() == QProcess::NormalExit && (p.exitCode() == 126 || p.exitCode() == 127))   // the shell could not run it
  { error = QString::fromUtf8(err).trimmed(); if (error.isEmpty()) error = T("The command could not be run: %1", u8(line.command)); return false; }
  return true;
}

void showResults(QWidget * parent, const QString & name, const QStringList & lines)
{
  if (uiScripted()) for (const QString & l : lines) { fprintf(stdout, "[result] %s\n", l.toUtf8().constData()); fflush(stdout); }
  QDialog d(parent);
  d.setWindowTitle(QString(name).remove('&'));
  d.resize(720, 420);
  auto * lay = new QVBoxLayout(&d);
  auto * text = new QPlainTextEdit(lines.join('\n')); text->setReadOnly(true); text->setLineWrapMode(QPlainTextEdit::NoWrap);
  text->setFont(QFontDatabase::systemFont(QFontDatabase::FixedFont));
  auto * bb = new QDialogButtonBox(QDialogButtonBox::Close);
  auto * copy = bb->addButton(T("&Copy"), QDialogButtonBox::ActionRole);
  QObject::connect(copy, &QPushButton::clicked, text, [text] { QApplication::clipboard()->setText(text->toPlainText()); });
  QObject::connect(bb, &QDialogButtonBox::rejected, &d, &QDialog::reject);
  lay->addWidget(text, 1); lay->addWidget(bb);
  execDialog(d, "commandresults");
}

}
