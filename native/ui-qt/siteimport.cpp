//---------------------------------------------------------------------------
// siteimport.cpp — the dialogs around saved sites (see sites.h): "Save session as site" and WinSCP's
// "Import sites".
//---------------------------------------------------------------------------
#include "sites.h"
#include "secrets.h"
#include "sitelogic.h"
#include "uicommon.h"

#include <QDialogButtonBox>
#include <QDir>
#include <QFileDialog>
#include <QFormLayout>
#include <QHBoxLayout>
#include <QLabel>
#include <QTreeWidget>
#include <QVBoxLayout>

bool askSiteName(QWidget * parent, const QString & original, QString & name, bool * savePassword)
{
  QDialog d(parent);
  d.setWindowTitle(T("Save session as site"));
  d.setMinimumWidth(380);
  auto * lay = new QVBoxLayout(&d);
  auto * form = new QFormLayout;
  auto * edName = new QLineEdit(siteBaseName(name)); edName->setObjectName("siteName");
  auto * cbFolder = new QComboBox; cbFolder->setObjectName("siteFolder"); cbFolder->setEditable(true);
  const QString none = T("<none>");                   // the first entry; a folder cannot be called so ("<" in it, in every language)
  cbFolder->addItem(none); cbFolder->addItems(siteFolders());
  cbFolder->setCurrentText(siteFolder(name).isEmpty() ? none : siteFolder(name));
  form->setFieldGrowthPolicy(QFormLayout::ExpandingFieldsGrow);
  form->addRow(T("&Site name:"), edName);
  form->addRow(T("&Folder:"), cbFolder);
  lay->addLayout(form);
  QCheckBox * cbPass = nullptr;
  if (savePassword != nullptr)
  {
    // recommended where the password is protected (WinSCP: with a master password)
    const bool safe = secrets::masterEnabled() || secrets::keychainEnabled();
    cbPass = new QCheckBox(safe ? T("Save &password") : T("Save &password (not recommended)"));
    cbPass->setObjectName("savePassword"); cbPass->setChecked(safe);
    lay->addWidget(cbPass);
  }
  auto * bb = new QDialogButtonBox(QDialogButtonBox::Ok | QDialogButtonBox::Cancel);
  bb->button(QDialogButtonBox::Ok)->setObjectName("dialogOk");
  lay->addWidget(bb);
  QObject::connect(bb, &QDialogButtonBox::rejected, &d, &QDialog::reject);
  QString result;
  QObject::connect(bb, &QDialogButtonBox::accepted, &d, [&] {
    const QString folder = (cbFolder->currentText() == none) ? QString() : cleanSiteName(cbFolder->currentText());
    const QString n = edName->text().trimmed();
    if (n.isEmpty()) return;
    if (n.contains('/')) { appMessage(&d, T("Save session as site"), T("A site name cannot contain '/'. Choose the folder below it.")); return; }
    result = u8(sitelogic::join(s8(folder), s8(n)));
    for (QString f = folder; !f.isEmpty(); f = siteFolder(f))
      if (!f.contains('/') && workspaceNames().contains(f)) { appMessage(&d, T("Save session as site"), T("'%1' is workspace, not site folder.", f)); return; }
    if (result != original && savedSiteNames().contains(result)
        && appMessage(&d, T("Save session as site"), T("Site with name '%1' already exists. Overwrite?", result),
                      QMessageBox::Ok | QMessageBox::Cancel, QMessageBox::Ok, QMessageBox::Cancel) != QMessageBox::Ok) return;
    d.accept();
  });
  edName->selectAll(); edName->setFocus();
  if (execDialog(d, "savesite") != QDialog::Accepted) return false;
  name = result;
  if (savePassword != nullptr) *savePassword = cbPass->isChecked();
  return true;
}

//--- Import sites ----------------------------------------------------------------
QStringList showImportSites(QWidget * parent)
{
  static const engine::SiteSource kSources[] = { engine::SiteSource::FileZilla, engine::SiteSource::Putty,
                                                 engine::SiteSource::OpenSsh, engine::SiteSource::WinScpIni };
  QDialog d(parent);
  d.setWindowTitle(T("Import sites"));
  d.resize(470, 380);
  auto * lay = new QVBoxLayout(&d);
  auto * row = new QHBoxLayout;
  auto * source = new QComboBox; source->setObjectName("importSource");
  source->addItems({ "FileZilla", "PuTTY", "OpenSSH", T("WinSCP INI file") });
  auto * file = new QLineEdit; file->setObjectName("importFile"); file->setPlaceholderText(T("(standard place)")); file->setMinimumWidth(qMin(220, file->fontMetrics().horizontalAdvance(file->placeholderText()) + 12));
  auto * browse = new QPushButton(T("B&rowse\xE2\x80\xA6"));
  auto * l = new QLabel(T("&Import from:")); l->setBuddy(source);
  row->addWidget(l); row->addWidget(source); row->addWidget(file, 1); row->addWidget(browse);
  lay->addLayout(row);
  auto * list = new QTreeWidget; list->setObjectName("importList");
  list->setRootIsDecorated(false); list->setHeaderHidden(true);
  lay->addWidget(list, 1);
  auto * info = new QLabel; info->setWordWrap(true); info->setTextFormat(Qt::PlainText); info->setStyleSheet("color: gray;");
  lay->addWidget(info);
  auto * bb = new QDialogButtonBox(QDialogButtonBox::Ok | QDialogButtonBox::Cancel);
  auto * all = bb->addButton(T("Un/check &all"), QDialogButtonBox::ActionRole);
  auto * ok = bb->button(QDialogButtonBox::Ok);
  lay->addWidget(bb);

  std::vector<engine::ImportedSite> found;
  auto anyChecked = [&] { for (int i = 0; i < list->topLevelItemCount(); ++i) if (list->topLevelItem(i)->checkState(0) == Qt::Checked) return true; return false; };
  auto load = [&] {
    const engine::SiteSource s = kSources[source->currentIndex()];
    std::string error;
    const QStringList have = savedSiteNames();
    list->clear(); found.clear();
    file->setEnabled(s != engine::SiteSource::OpenSsh); browse->setEnabled(s != engine::SiteSource::OpenSsh);
    if (s == engine::SiteSource::WinScpIni && file->text().trimmed().isEmpty())
      error = s8(T("Select the WinSCP.ini file. In WinSCP it is made with Login > Tools > Export/Backup Configuration."));
    else found = engine::importSites(s, s8(file->text().trimmed()), &error);
    for (const engine::ImportedSite & x : found)
    {
      const engine::ConnectOptions & o = x.o;
      auto * it = new QTreeWidgetItem(list, QStringList(u8(x.name)));
      // as WinSCP: what is there already is not selected
      it->setCheckState(0, have.contains(cleanSiteName(u8(x.name))) ? Qt::Unchecked : Qt::Checked);
      it->setToolTip(0, plainTip((o.user.empty() ? QString() : u8(o.user) + "@") + u8(o.host) + (x.warning.empty() ? QString() : "\n" + u8(x.warning))));
    }
    info->setText(u8(error));
    if (uiScripted()) fprintf(stderr, "[import] %d site(s) %s\n", (int)found.size(), error.c_str());
    ok->setEnabled(anyChecked());
  };
  QObject::connect(list, &QTreeWidget::itemChanged, &d, [&](QTreeWidgetItem *, int) { ok->setEnabled(anyChecked()); });
  QObject::connect(source, &QComboBox::currentIndexChanged, &d, [&](int) { file->clear(); load(); });
  // read when the path is complete, not at every letter of it
  QObject::connect(file, &QLineEdit::editingFinished, &d, [&, last = QString()]() mutable { if (file->text() != last) { last = file->text(); load(); } });
  QObject::connect(browse, &QPushButton::clicked, &d, [&] {
    const engine::SiteSource s = kSources[source->currentIndex()];
    const QString f = (s == engine::SiteSource::Putty)
      ? QFileDialog::getExistingDirectory(&d, T("Select the directory with the PuTTY sessions"), QDir::homePath())
      : QFileDialog::getOpenFileName(&d, T("Select file to import sites from"), QDir::homePath(),
                                     s == engine::SiteSource::FileZilla ? T("FileZilla sites (*.xml);;All files (*)") : T("WinSCP INI file (*.ini);;All files (*)"));
    if (!f.isEmpty()) { file->setText(f); load(); }
  });
  QObject::connect(all, &QPushButton::clicked, &d, [&] {
    const Qt::CheckState to = anyChecked() ? Qt::Unchecked : Qt::Checked;
    for (int i = 0; i < list->topLevelItemCount(); ++i) list->topLevelItem(i)->setCheckState(0, to);
  });
  QObject::connect(bb, &QDialogButtonBox::accepted, &d, &QDialog::accept);
  QObject::connect(bb, &QDialogButtonBox::rejected, &d, &QDialog::reject);
  load();
  if (execDialog(d, "importsites") != QDialog::Accepted) return QStringList();
  if (uiScripted()) load();                  // the file was filled in by the script

  QStringList names = savedSiteNames(), added;
  const QStringList workspaces = workspaceNames();
  std::vector<std::string> original;
  int refused = 0; QStringList warnings;
  secrets::askAgain();
  for (int i = 0; i < list->topLevelItemCount(); ++i)
  {
    if (list->topLevelItem(i)->checkState(0) != Qt::Checked) continue;
    const engine::ImportedSite & x = found[(size_t)i];
    std::string name = sitelogic::clean(x.name);
    if (name.empty()) name = x.o.host;
    name = sitelogic::unique(name, [&](const std::string & n) { return names.contains(u8(n)) || workspaces.contains(u8(n).section('/', 0, 0)); });
    if (!saveSite(u8(name), x.o, QString(), false)) { ++refused; continue; }
    names << u8(name); added << u8(name); original.push_back(x.name);
    if (!x.warning.empty()) warnings << u8(name) + ": " + u8(x.warning).replace('\n', ' ');
  }
  if (kSources[source->currentIndex()] == engine::SiteSource::WinScpIni && !original.empty())
  {
    const engine::ImportedKeys keys = engine::importHostKeys(s8(file->text().trimmed()), original);
    auto list = [](const std::vector<std::string> & l) { QStringList r; for (const std::string & h : l) r << u8(h); return r.mid(0, 12).join(", ") + (r.size() > 12 ? QString(", \xE2\x80\xA6") : QString()); };
    if (!keys.refused.empty())
      appWarning(parent, T("Import sites"), T("The file has other host keys than the ones you have accepted for: %1.\n\nThey were not imported. If a server has a new key, "
                                                 "you are asked when you connect.", list(keys.refused)));
    if (!keys.added.empty())
      appInformation(parent, T("Import sites"), T("The host keys of these servers were taken from the file, and you are not asked about them when you connect: %1.\n\nThat is right "
                                                 "if the file is your own.", list(keys.added)));
  }
  if (refused > 0)
    appMessage(parent, T("Import sites"), T("%1 site(s) were not imported: their passwords could not be stored (master password / keychain).", refused));
  if (!warnings.isEmpty())
    appWarning(parent, T("Import sites"), T("%1 site(s) imported. Not everything could be taken over:", added.size()) + "\n\n"
               + warnings.mid(0, 12).join("\n") + (warnings.size() > 12 ? "\n" + T("\xE2\x80\xA6 and %1 more", warnings.size() - 12) : QString()));
  return added;
}
