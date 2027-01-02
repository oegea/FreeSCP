//---------------------------------------------------------------------------
// extensions.cpp - see extensions.h
//---------------------------------------------------------------------------
#include "extensions.h"

#include <QCheckBox>
#include <QComboBox>
#include <QDesktopServices>
#include <QDialogButtonBox>
#include <QDir>
#include <QEventLoop>
#include <QFileDialog>
#include <QFormLayout>
#include <QFrame>
#include <QGroupBox>
#include <QHBoxLayout>
#include <QKeySequenceEdit>
#include <QLabel>
#include <QLineEdit>
#include <QNetworkAccessManager>
#include <QNetworkReply>
#include <QProgressDialog>
#include <QPushButton>
#include <QRegularExpression>
#include <QSettings>
#include <QStandardPaths>
#include <QUrl>
#include <QVBoxLayout>

#include <filesystem>

#include "history.h"
#include "localops.h"
#include "uicommon.h"

using extensionlogic::Option;

namespace
{
const qint64 kMaxSize = 1024 * 1024;              // (they are scripts)

QString plainName(QString name) { name.remove('&').remove(QChar(0x2026)); return name.endsWith("...") ? name.chopped(3) : name; }

QString said(const extensionlogic::Problem & p)
{
  switch (p.kind)
  {
    case extensionlogic::Problem::NotFound: return T("No extension found in the document.");
    case extensionlogic::Problem::BadValue: return T("Invalid value \"%1\" of extension directive %2.", u8(p.value), u8(p.directive));
    case extensionlogic::Problem::Missing: return T("Missing mandatory extension directive %1.", u8(p.directive));
    default: return QString();
  }
}

// "@require": what cannot be had here is named, as WinSCP does
QString unmet(const extensionlogic::Extension & e)
{
  for (const auto & r : e.require)
  {
    const bool ok = r.first == "winscp" ? extensionlogic::versionEnough(engine::winscpVersion(), r.second)
                  : r.first == "pwsh" ? !QStandardPaths::findExecutable("pwsh").isEmpty() : false;
    if (!ok) return T("The extension requires %1.", u8(r.first + (r.second.empty() ? "" : " " + r.second)));
  }
  return QString();
}

bool parsed(const QByteArray & text, extensionlogic::Extension & e, QString & error)
{
  error = said(extensionlogic::parse(text.toStdString(), e));
  if (error.isEmpty() && !e.shortcut.empty() && !extensionlogic::shortcutAllowed(s8(QKeySequence::fromString(u8(e.shortcut), QKeySequence::PortableText).toString(QKeySequence::PortableText)))) error = T("Invalid value \"%1\" of extension directive %2.", u8(e.shortcut), "@shortcut");
  if (error.isEmpty()) error = unmet(e);
  return error.isEmpty();
}

bool readFile(const QString & path, QByteArray & text, QString & error)
{
  QFile f(path);
  if (!f.open(QIODevice::ReadOnly)) { error = f.errorString(); return false; }
  if (f.size() > kMaxSize) { error = T("No extension found in the document."); return false; }
  text = f.readAll(); return true;
}

customcommands::Command made(const QString & path, const extensionlogic::Extension & e)
{
  customcommands::Command c;
  c.extension = u8(extensionlogic::idOf(s8(QFileInfo(path).fileName()))); c.file = path; c.details = std::make_shared<const extensionlogic::Extension>(e);
  c.name = u8(e.name); c.local = e.local; c.directories = e.directories; c.recursive = e.recursive; c.showResults = e.showResults; c.copyResults = e.copyResults; c.remoteFiles = e.remoteFiles; c.messageResults = e.messageResults;
  c.shortcut = QKeySequence::fromString(u8(e.shortcut), QKeySequence::PortableText).toString(QKeySequence::PortableText);
  c.command = extensions::commandOf(c, extensions::storedValues(), QString());
  return c;
}

QString keyOf(const customcommands::Command & c, const Option & o, const QString & site) { return u8(extensionlogic::optionKey(s8(c.extension), o, s8(site))); }

// The options of a command for which `flag` is set, as fields. `values` has what they hold, and gets what is entered. `untouched`: the keys of
// those whose default has patterns that are not shown.
bool optionsDialog(QWidget * parent, const customcommands::Command & c, unsigned flag, const QString & site, QVariantMap & values, const QStringList & untouched, QString * shortcut,
                   const std::function<QString(const QKeySequence &)> & inUse = nullptr)
{
  QDialog d(parent); d.setWindowTitle(plainName(c.name)); d.setMinimumWidth(440);
  auto * lay = new QVBoxLayout(&d);
  if (!c.details->description.empty() && shortcut != nullptr) { auto * l = new QLabel(u8(c.details->description)); l->setTextFormat(Qt::PlainText); l->setWordWrap(true); lay->addWidget(l); }
  QFormLayout * form = nullptr; bool groups = false;
  const auto fields = [&] { if (form == nullptr) { form = new QFormLayout; form->setRowWrapPolicy(QFormLayout::WrapAllRows); form->setFieldGrowthPolicy(QFormLayout::ExpandingFieldsGrow); lay->addLayout(form); } return form; };
  struct Field { const Option * option; std::function<QString()> value; };
  std::vector<Field> all;
  const auto line = [&] { auto * f = new QFrame; f->setFrameShape(QFrame::HLine); f->setFrameShadow(QFrame::Sunken); fields()->addRow(f); };
  for (const Option & o : c.details->options)
  {
    if ((o.flags & flag) == 0) continue;
    const QString name = u8(o.id), caption = u8(o.caption), key = keyOf(c, o, site), value = values.contains(key) ? values.value(key).toString() : u8(o.byDefault);
    if (o.kind == Option::Label || o.kind == Option::Link)
    {
      const QUrl url(o.kind == Option::Link ? (caption.startsWith("http", Qt::CaseInsensitive) ? caption : u8(o.byDefault)) : QString());
      auto * l = new QLabel; l->setWordWrap(true);
      if (url.scheme() == "https" || url.scheme() == "http")
      { l->setTextFormat(Qt::RichText); l->setText("<a href=\"" + QString(url.toEncoded()).toHtmlEscaped() + "\">" + caption.toHtmlEscaped() + "</a>"); l->setOpenExternalLinks(true); }
      else { l->setTextFormat(Qt::PlainText); l->setText(caption); }
      fields()->addRow(l);
    }
    else if (o.kind == Option::Group)
    {
      auto * box = new QGroupBox(caption); form = new QFormLayout(box); form->setRowWrapPolicy(QFormLayout::WrapAllRows); form->setFieldGrowthPolicy(QFormLayout::ExpandingFieldsGrow); lay->addWidget(box); groups = true;
    }
    else if (o.kind == Option::Separator) line();
    else if (o.kind == Option::TextBox || o.kind == Option::File)
    {
      auto * edit = new QLineEdit(value); edit->setObjectName(name);
      auto * box = history::dropDown(&d, edit, "extension/" + QString(key).replace('/', '_'));
      auto * label = new QLabel(caption.isEmpty() && o.sessionLog ? T("&Session log file:") : caption); label->setTextFormat(Qt::PlainText); label->setBuddy(edit);
      if (o.kind == Option::TextBox) fields()->addRow(label, box);
      else
      {
        auto * row = new QHBoxLayout; auto * browse = new QPushButton(T("B&rowse\xE2\x80\xA6")); browse->setAutoDefault(false); row->addWidget(box, 1); row->addWidget(browse);
        fields()->addRow(label, row);
        const QString title = o.sessionLog ? T("Select file for session log") : T("Select '%1'", plainName(label->text()).remove(QRegularExpression(":$")));
        const QString first = o.sessionLog ? QDir::tempPath() + "/" + c.extension + ".log" : QString(); const bool log = o.sessionLog;
        QObject::connect(browse, &QPushButton::clicked, &d, [&d, edit, title, first, log] {
          const QString at = edit->text().isEmpty() ? first : edit->text();
          const QString f = log ? QFileDialog::getSaveFileName(&d, title, at, QString(), nullptr, QFileDialog::DontConfirmOverwrite) : QFileDialog::getOpenFileName(&d, title, at);
          if (!f.isEmpty()) edit->setText(f); });
      }
      all.push_back({ &o, [edit] { return edit->text(); } });
    }
    else if (o.kind == Option::DropDownList || o.kind == Option::ComboBox)
    {
      auto * box = new QComboBox; box->setObjectName(name); box->setEditable(o.kind == Option::ComboBox); box->setInsertPolicy(QComboBox::NoInsert);
      int at = -1;
      for (const std::string & p : o.params) { const auto x = extensionlogic::entry(p); if (at < 0 && u8(x.first) == value) at = box->count(); box->addItem(u8(x.second), u8(x.first)); }
      box->setCurrentIndex(at); if (at < 0 && box->isEditable()) box->setEditText(value);
      auto * label = new QLabel(caption); label->setTextFormat(Qt::PlainText); label->setBuddy(box); fields()->addRow(label, box);
      const QString byDefault = u8(o.byDefault);
      // (typed: the text, unless it is that of an entry)
      all.push_back({ &o, [box, byDefault] { const int i = box->isEditable() ? box->findText(box->currentText(), Qt::MatchExactly | Qt::MatchCaseSensitive) : box->currentIndex(); return i >= 0 ? box->itemData(i).toString() : box->isEditable() ? box->currentText() : byDefault; } });
    }
    else if (o.kind == Option::CheckBox)
    {
      auto * box = new QCheckBox(caption.isEmpty() && o.pause ? T("&Pause at the end") : caption); box->setObjectName(name);
      const QString on = o.params.empty() ? QString() : u8(o.params[0]), off = o.params.size() < 2 ? QString() : u8(o.params[1]);
      box->setChecked(!o.params.empty() && value == on); fields()->addRow(box);
      all.push_back({ &o, [box, on, off] { return box->isChecked() ? on : off; } });
    }
  }
  QKeySequenceEdit * keys = nullptr;
  if (shortcut != nullptr)
  {
    if (groups) { auto * box = new QGroupBox(T("General")); form = new QFormLayout(box); lay->addWidget(box); } else if (!all.empty()) line();
    keys = new QKeySequenceEdit(QKeySequence::fromString(*shortcut, QKeySequence::PortableText)); keys->setObjectName("shortcut");
    auto * clear = new QPushButton(T("Clear")); clear->setAutoDefault(false); QObject::connect(clear, &QPushButton::clicked, keys, &QKeySequenceEdit::clear);
    auto * row = new QHBoxLayout; row->addWidget(keys, 1); row->addWidget(clear); auto * label = new QLabel(T("&Keyboard shortcut:")); label->setBuddy(keys); fields()->addRow(label, row);
  }
  lay->addStretch(1);
  auto * bb = new QDialogButtonBox(QDialogButtonBox::Ok | QDialogButtonBox::Cancel); lay->addWidget(bb);
  const QUrl help(u8(!c.details->optionsPage.empty() ? c.details->optionsPage : c.details->homePage));
  if (help.scheme() == "https" || help.scheme() == "http") QObject::connect(bb->addButton(QDialogButtonBox::Help), &QPushButton::clicked, &d, [help] { QDesktopServices::openUrl(help); });
  QObject::connect(bb, &QDialogButtonBox::rejected, &d, &QDialog::reject);
  QObject::connect(bb, &QDialogButtonBox::accepted, &d, [&] {
    if (const QString why = keys != nullptr && inUse ? inUse(keys->keySequence()) : QString(); !why.isEmpty()) { appMessage(&d, d.windowTitle(), why); keys->setFocus(); return; }
    d.accept(); });
  if (execDialog(d, "extension") != QDialog::Accepted) return false;
  for (const Field & f : all)
  {
    const QString key = keyOf(c, *f.option, site), v = f.value();
    // (a default with patterns, left as it was: it is still the default, and they are filled in when the command is run)
    if (!values.contains(key) && untouched.contains(key) && v == u8(f.option->byDefault)) continue;
    values.insert(key, v);
  }
  if (keys != nullptr) *shortcut = keys->keySequence().toString(QKeySequence::PortableText);
  return true;
}

// From the web: only encrypted, and not more than a script has
bool fetch(QWidget * parent, const QUrl & url, QByteArray & text, QString & error)
{
  QNetworkAccessManager nam; nam.setTransferTimeout(30000);
  QNetworkRequest rq(url); rq.setAttribute(QNetworkRequest::RedirectPolicyAttribute, QNetworkRequest::NoLessSafeRedirectPolicy);
  rq.setRawHeader("Accept", "text/winscpextension,text/plain"); rq.setHeader(QNetworkRequest::UserAgentHeader, "FreeSCP");
  QNetworkReply * r = nam.get(rq); QEventLoop loop;
  QProgressDialog wait(T("Downloading\xE2\x80\xA6"), T("Cancel"), 0, 0, parent); wait.setWindowTitle(T("Add Extension")); wait.setWindowModality(Qt::ApplicationModal); wait.setMinimumDuration(700);
  bool stopped = false, big = false;
  QObject::connect(&wait, &QProgressDialog::canceled, r, [&] { stopped = true; r->abort(); });
  QObject::connect(r, &QNetworkReply::downloadProgress, r, [&](qint64 got, qint64) { if (got > kMaxSize) { big = true; r->abort(); } });
  QObject::connect(r, &QNetworkReply::finished, &loop, &QEventLoop::quit);
  wait.setValue(0); loop.exec();
  if (stopped) { error.clear(); return false; }
  if (big) { error = T("No extension found in the document."); return false; }
  if (r->error() != QNetworkReply::NoError) { error = r->errorString(); return false; }
  text = r->readAll(); return true;
}
}

QString extensions::directory()
{
  if (const QString test = uiScripted() ? qEnvironmentVariable("FREESCP_EXTENSIONS") : QString(); !test.isEmpty()) return test;
  // (not AppDataLocation: that has the name of the organization in it)
  return QStandardPaths::writableLocation(QStandardPaths::GenericDataLocation) + "/FreeSCP/Extensions";
}

QVariantMap extensions::storedValues() { return QSettings().value("extensions/options").toMap(); }

QString extensions::commandOf(const customcommands::Command & c, const QVariantMap & values, const QString & site, const QStringList & foreign)
{
  return u8(extensionlogic::expand(*c.details, s8(c.file), [&](const Option & o, extensionlogic::Value & v) {
    const QString key = keyOf(c, o, site); const auto i = values.constFind(key);
    if (i == values.constEnd()) return false;
    QString text = i->toString();
    if (o.kind == Option::File && (text == "~" || text.startsWith("~/"))) text.replace(0, 1, QDir::homePath());        // (in quotes the shell does not do it)
    v.text = s8(text); v.foreign = foreign.contains(key); return true; }));
}

customcommands::List extensions::load()
{
  customcommands::List list;
  for (const QFileInfo & f : QDir(directory()).entryInfoList(QDir::Files | QDir::Hidden, QDir::Name))
  {
    if (extensionlogic::idOf(s8(f.fileName())).empty()) continue;
    QByteArray text; QString error; extensionlogic::Extension e;
    if (!readFile(f.filePath(), text, error) || !parsed(text, e, error)) { engine::logLine(s8("[extensions] " + f.fileName() + ": " + error)); continue; }
    const customcommands::Command c = made(f.filePath(), e);
    // (two files "a.WinSCPextension.sh" and "a.WinSCPextension.py" would share their options)
    if (std::none_of(list.begin(), list.end(), [&](const customcommands::Command & x) { return x.extension == c.extension; })) list.push_back(c);
  }
  QSettings s; const QStringList order = s.value("extensions/order").toStringList(); const QVariantMap keys = s.value("extensions/shortcuts").toMap();
  for (customcommands::Command & c : list) if (keys.contains(c.extension)) c.shortcut = keys.value(c.extension).toString();
  const auto place = [&](const customcommands::Command & c) { const qsizetype i = order.indexOf(c.extension); return i < 0 ? order.size() : i; };
  std::stable_sort(list.begin(), list.end(), [&](const customcommands::Command & a, const customcommands::Command & b) { return place(a) < place(b); });
  return list;
}

void extensions::saveOrder(const customcommands::List & list)
{
  QStringList order; QVariantMap keys;
  for (const customcommands::Command & c : list) if (!c.extension.isEmpty())
  {
    order << c.extension;
    if (c.shortcut != QKeySequence::fromString(u8(c.details->shortcut), QKeySequence::PortableText).toString(QKeySequence::PortableText)) keys.insert(c.extension, c.shortcut);      // (also "none")
  }
  QSettings s;
  if (order.isEmpty()) { s.remove("extensions/order"); s.remove("extensions/shortcuts"); return; }
  s.setValue("extensions/order", order); s.setValue("extensions/shortcuts", keys);
}

bool extensions::askOptions(QWidget * parent, const customcommands::Command & c, const QString & site, const std::function<QString(const QString &)> & complete, QString & command)
{
  QVariantMap values = storedValues(); QStringList foreign;
  if (c.details->any(Option::Run))
  {
    QStringList untouched;
    for (const Option & o : c.details->options)
    {
      // TOption::HasPatterns: of a default that is asked about each time
      if (!o.canHavePatterns() || !(o.flags & Option::Run) || (o.flags & Option::Config) || !QString(u8(o.byDefault)).contains('!')) continue;
      const QString key = keyOf(c, o, site);
      // (a password is not shown, and not kept in the list of what was entered before)
      if (extensionlogic::keepsPatterns(o.byDefault)) { untouched << key; values.remove(key); continue; }
      values.insert(key, complete(u8(o.byDefault))); foreign << key;
    }
    if (!optionsDialog(parent, c, Option::Run, site, values, untouched, nullptr)) return false;
  }
  command = commandOf(c, values, site, foreign);
  return true;
}

extensions::Changes::~Changes() { for (const QString & f : FAdded) QFile::remove(f); }

bool extensions::Changes::add(QWidget * parent, const customcommands::List & list, customcommands::Command & added)
{
  const QString title = T("Add Extension");
  QDialog d(parent); d.setWindowTitle(title); d.setMinimumWidth(460);
  auto * lay = new QVBoxLayout(&d); auto * edit = new QLineEdit; edit->setObjectName("extension");
  auto * label = new QLabel(T("Enter URL or path to the &extension:")); label->setBuddy(edit); lay->addWidget(label);
  auto * row = new QHBoxLayout; auto * browse = new QPushButton(T("B&rowse\xE2\x80\xA6")); browse->setAutoDefault(false); row->addWidget(history::dropDown(&d, edit, "ExtensionPath"), 1); row->addWidget(browse); lay->addLayout(row);
  auto * bb = new QDialogButtonBox(QDialogButtonBox::Ok | QDialogButtonBox::Cancel); lay->addWidget(bb);
  auto * ok = bb->button(QDialogButtonBox::Ok); ok->setEnabled(false); QObject::connect(edit, &QLineEdit::textChanged, ok, [ok](const QString & t) { ok->setEnabled(!t.trimmed().isEmpty()); });
  QObject::connect(browse, &QPushButton::clicked, &d, [&d, edit, title] { const QString f = QFileDialog::getOpenFileName(&d, title, edit->text()); if (!f.isEmpty()) edit->setText(f); });
  QObject::connect(bb, &QDialogButtonBox::accepted, &d, &QDialog::accept); QObject::connect(bb, &QDialogButtonBox::rejected, &d, &QDialog::reject);
  if (execDialog(d, "addextension") != QDialog::Accepted) return false;
  QString from = edit->text().trimmed();
  const auto fail = [&](const QString & why) { appMessage(parent, title, T("Error loading an extension from \"%1\".", from) + (why.isEmpty() ? QString() : "\n\n" + why)); return false; };

  QByteArray text; QString error, name; const bool web = from.contains(QRegularExpression("^https?://", QRegularExpression::CaseInsensitiveOption));
  if (web)
  {
    QUrl url(from);
    if (url.scheme() == "http" && !(uiScripted() && url.host() == "127.0.0.1")) url.setScheme("https");         // (WinSCP's SecureUrl)
    if (!fetch(parent, url, text, error)) return error.isEmpty() ? false : fail(error);
    name = url.fileName();
  }
  else
  {
    if (from.startsWith("~/")) from.replace(0, 1, QDir::homePath());
    if (!QFileInfo(from).isFile()) return fail(T("The file \"%1\" does not exist.", from));
    if (!readFile(from, text, error)) return fail(error);
    name = QFileInfo(from).fileName();
  }
  extensionlogic::Extension e;
  if (!parsed(text, e, error)) return fail(error);
  const QString dir = directory();
  const bool there = !web && QFileInfo(from).canonicalPath() == QFileInfo(dir).canonicalFilePath() && !extensionlogic::idOf(s8(name)).empty();
  // (the same file, however its name was written: the disk of a Mac does not tell "A" from "a")
  const auto same = [](const QString & a, const QString & b) { std::error_code ec; return std::filesystem::equivalent(s8(a), s8(b), ec); };
  if (there) for (const customcommands::Command & c : list) if (same(c.file, from)) { appMessage(parent, title, T("The extension is installed already.")); return false; }
  for (const customcommands::Command & c : list)
    if (plainName(c.name).compare(plainName(u8(e.name)), Qt::CaseInsensitive) == 0) { appMessage(parent, title, T("There is already an extension with the name \"%1\".", plainName(u8(e.name)))); return false; }
  // WinSCP trusts the files on the computer and its own site's. It is a program that is going to be run: of one from the web the user decides.
  if (web && appWarning(parent, title, T("The extension does not come from a trusted source. Are you sure you want to install it?"), QMessageBox::Ok | QMessageBox::Cancel, QMessageBox::Cancel, QMessageBox::Cancel) != QMessageBox::Ok) return false;
  QString path = from;
  if (there)
  {
    for (const QFileInfo & f : QDir(dir).entryInfoList(QDir::Files | QDir::Hidden)) if (f.fileName() == name || same(f.filePath(), from)) path = f.filePath();
    FRemoved.removeIf([&](const QString & f) { return same(f, from); });
  }
  else
  {
    name.replace(QRegularExpression("[^\\w .,+@=()-]", QRegularExpression::UseUnicodePropertiesOption), "_");      // (nothing in it that a shell or a file mask would read)
    while (name.startsWith('.')) name.remove(0, 1);
    if (extensionlogic::idOf(s8(name)).empty())
    {
      const QString base = QFileInfo(name).completeBaseName(), suffix = QFileInfo(name).suffix();
      name = (base.isEmpty() ? plainName(u8(e.name)).replace('/', '_') : base) + extensionlogic::kSuffix + (suffix.isEmpty() ? "" : "." + suffix);
    }
    if (!QDir().mkpath(dir)) return fail(T("The directory \"%1\" could not be created.", dir));
    const QString id = u8(extensionlogic::idOf(s8(name))), rest = name.mid(id.size());
    // (not only the name of a file: what a removed one had as its options is not for this one)
    const QStringList files = QDir(dir).entryList(QDir::AllEntries | QDir::Hidden | QDir::System | QDir::NoDotAndDotDot);
    const auto used = [&](const QString & i) { return std::any_of(files.begin(), files.end(), [&](const QString & f) { return u8(extensionlogic::idOf(s8(f))).compare(i, Qt::CaseInsensitive) == 0; }); };
    QString as = id; for (int n = 2; used(as); ++n) as = id + QString::number(n);
    path = dir + "/" + as + rest;
    QFile f(path);                           // (NewOnly: whatever is there, it is not replaced)
    if (!f.open(QIODevice::WriteOnly | QIODevice::NewOnly)) return fail(f.errorString());
    if (f.write(text) != text.size() || !f.flush()) { const QString why = f.errorString(); f.close(); f.remove(); return fail(why); }
    f.close();
    // (as it was: a script may be meant to be run by itself. Not one from the web.)
    QFile::setPermissions(path, QFile::ReadOwner | QFile::WriteOwner | (!web && QFileInfo(from).isExecutable() ? QFile::ExeOwner : QFile::Permissions()));
    FAdded << path;
  }
  added = made(path, e);
  return true;
}

bool extensions::Changes::configure(QWidget * parent, customcommands::Command & c, const QString & site, const customcommands::List & list, const QStringList & taken)
{
  const auto inUse = [&](const QKeySequence & k) -> QString {
    const QString s = k.toString(QKeySequence::PortableText);
    if (s.isEmpty() || s == c.shortcut) return QString();
    bool used = taken.contains(s); for (const customcommands::Command & o : list) used = used || o.shortcut == s;
    return used ? T("The keyboard shortcut %1 is already in use.", k.toString(QKeySequence::NativeText)) : QString(); };
  if (!optionsDialog(parent, c, Option::Config, site, FValues, QStringList(), &c.shortcut, inUse)) return false;
  c.command = commandOf(c, FValues, site);
  return true;
}

void extensions::Changes::remove(const customcommands::Command & c)
{
  if (FAdded.removeAll(c.file) > 0) QFile::remove(c.file); else FRemoved << c.file;
}

void extensions::Changes::accept(QWidget * parent, const customcommands::List & list)
{
  FAdded.clear();
  QStringList kept; QString why;
  for (const QString & f : FRemoved)
  {
    // (it may be the only copy of what somebody has written)
    QString error; const bool gone = localTrash(f, &error);
    if (!gone && QFileInfo::exists(f)) { kept << f; why = error; }
    const QString id = u8(extensionlogic::idOf(s8(QFileInfo(f).fileName()))) + "/";
    if (gone) for (const QString & k : FValues.keys()) if (k.startsWith(id)) FValues.remove(k);
  }
  FRemoved.clear();
  if (FValues.isEmpty()) QSettings().remove("extensions/options"); else QSettings().setValue("extensions/options", FValues);
  saveOrder(list);
  if (!kept.isEmpty()) appMessage(parent, T("Preferences"), T("The extension could not be removed:\n\n%1\n\n%2", kept.join("\n"), why));
}
