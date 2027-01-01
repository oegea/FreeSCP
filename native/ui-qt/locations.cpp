//---------------------------------------------------------------------------
// locations.cpp — see locations.h (WinSCP's OpenDirectory and LocationProfiles forms)
//---------------------------------------------------------------------------
#include "locations.h"

#include <QCheckBox>
#include <QDialog>
#include <QDialogButtonBox>
#include <QFileDialog>
#include <QGridLayout>
#include <QInputDialog>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QKeySequence>
#include <QKeySequenceEdit>
#include <QLabel>
#include <QLineEdit>
#include <QListWidget>
#include <QPushButton>
#include <QSettings>
#include <QTabBar>
#include <QTabWidget>
#include <QTreeWidget>
#include <QUrl>
#include <QVBoxLayout>
#include <algorithm>
#include <memory>

#include "icons.h"
#include "uicommon.h"

namespace
{
QString keyOf(const char * what, const QString & site) { return QString("%1/%2").arg(what, QString::fromLatin1(QUrl::toPercentEncoding(site))); }
enum Result { Rejected, Accepted, Switched };          // Switched: to the other dialog
}

namespace locations
{
QStringList bookmarks(const QString & site) { return QSettings().value(site.isEmpty() ? QString("bookmarks") : keyOf("siteBookmarks", site)).toStringList(); }
void setBookmarks(const QString & site, const QStringList & list)
{
  QSettings s; const QString key = site.isEmpty() ? QString("bookmarks") : keyOf("siteBookmarks", site);
  if (list.isEmpty()) s.remove(key); else s.setValue(key, list);
  s.sync();
}
QMap<QString, QString> shortcuts()
{
  QMap<QString, QString> r; const QVariantMap stored = QSettings().value("bookmarkShortcuts").toMap();
  for (const QString & b : bookmarks()) if (const QString k = stored.value(b).toString(); !k.isEmpty()) r[b] = k;
  return r;
}
QList<Profile> profiles(const QString & site)
{
  QList<Profile> r;
  for (const QJsonValue & v : QJsonDocument::fromJson(QSettings().value(site.isEmpty() ? QString("locationProfiles/shared") : keyOf("locationProfiles/site", site)).toString().toUtf8()).array())
  {
    const QJsonObject o = v.toObject();
    Profile p; p.folder = o["folder"].toString(); p.name = o["name"].toString(); p.local = o["local"].toString(); p.remote = o["remote"].toString();
    if (!p.name.isEmpty() && (!p.local.isEmpty() || !p.remote.isEmpty())) r << p;
  }
  return r;
}
void setProfiles(const QString & site, const QList<Profile> & list)
{
  QJsonArray a;
  for (const Profile & p : list) a.append(QJsonObject{ { "folder", p.folder }, { "name", p.name }, { "local", p.local }, { "remote", p.remote } });
  QSettings s; const QString key = site.isEmpty() ? QString("locationProfiles/shared") : keyOf("locationProfiles/site", site);
  if (a.isEmpty()) s.remove(key); else s.setValue(key, QString::fromUtf8(QJsonDocument(a).toJson(QJsonDocument::Compact)));
  s.sync();
}
bool sharedFirst() { return QSettings().value("locations/shared", false).toBool(); }
void setSharedFirst(bool on) { QSettings().setValue("locations/shared", on); }
bool useProfiles() { return QSettings().value("locations/profiles", false).toBool(); }
void setUseProfiles(bool on) { QSettings().setValue("locations/profiles", on); }

namespace
{
QPushButton * browseButton(QDialog * d, QLineEdit * edit)
{
  auto * b = new QPushButton(T("B&rowse\xE2\x80\xA6")); b->setAutoDefault(false);
  QObject::connect(b, &QPushButton::clicked, d, [d, edit] { const QString p = QFileDialog::getExistingDirectory(d, T("Select directory"), edit->text()); if (!p.isEmpty()) edit->setText(p); });
  return b;
}

// WinSCP's DoShortCutDialog. False: cancelled
bool askShortcut(QWidget * parent, QString & key, const QStringList & taken)
{
  QDialog d(parent); d.setWindowTitle(T("Keyboard Shortcut"));
  auto * lay = new QVBoxLayout(&d); auto * row = new QHBoxLayout;
  auto * keys = new QKeySequenceEdit(QKeySequence::fromString(key, QKeySequence::PortableText)); keys->setObjectName("keys");
#if QT_VERSION >= QT_VERSION_CHECK(6, 5, 0)
  keys->setMaximumSequenceLength(1);
#endif
  auto * label = new QLabel(T("&Keyboard shortcut:")); label->setBuddy(keys);
  auto * clear = new QPushButton(T("Clear")); clear->setAutoDefault(false); QObject::connect(clear, &QPushButton::clicked, keys, &QKeySequenceEdit::clear);
  row->addWidget(label); row->addWidget(keys, 1); row->addWidget(clear); lay->addLayout(row);
  auto * bb = new QDialogButtonBox(QDialogButtonBox::Ok | QDialogButtonBox::Cancel); lay->addWidget(bb);
  bb->button(QDialogButtonBox::Ok)->setObjectName("dialogOk");
  if (!qEnvironmentVariableIsEmpty("WINSCP_BOOKMARK_KEY")) keys->setKeySequence(QKeySequence::fromString(qEnvironmentVariable("WINSCP_BOOKMARK_KEY"), QKeySequence::PortableText));     // scripted runs
  QObject::connect(bb, &QDialogButtonBox::rejected, &d, &QDialog::reject);
  QObject::connect(bb, &QDialogButtonBox::accepted, &d, [&] {
    const QKeySequence k = keys->keySequence();
    // (a key without Ctrl, Alt or Command is for typing: it would never arrive in a field or in the quick search again)
    const bool function = !k.isEmpty() && k[0].key() >= Qt::Key_F1 && k[0].key() <= Qt::Key_F35;
    if (!k.isEmpty() && !function && !(k[0].keyboardModifiers() & (Qt::ControlModifier | Qt::AltModifier | Qt::MetaModifier)))
    { appMessage(&d, d.windowTitle(), T("Choose a shortcut with Ctrl, Alt or Command, or a function key.")); keys->setFocus(); return; }
    if (!k.isEmpty() && taken.contains(k.toString(QKeySequence::PortableText)))
    { appMessage(&d, d.windowTitle(), T("The keyboard shortcut %1 is already in use.", k.toString(QKeySequence::NativeText))); keys->setFocus(); return; }
    d.accept(); });
  keys->setFocus();
  if (execDialog(d, "shortcut") != QDialog::Accepted) return false;
  key = keys->keySequence().toString(QKeySequence::PortableText);
  return true;
}
QString pathOf(const QListWidgetItem * it) { return it->data(Qt::UserRole).toString(); }

// A list of bookmarks with its buttons; kept in the settings with every change
QWidget * bookmarkPage(QDialog * d, QLineEdit * edit, const QString & site, const char * name)
{
  auto * page = new QWidget; auto * h = new QHBoxLayout(page);
  auto * list = new QListWidget; list->setObjectName(name); h->addWidget(list, 1);
  auto keyed = std::make_shared<QMap<QString, QString>>(site.isEmpty() ? shortcuts() : QMap<QString, QString>());      // (WinSCP: only the shared ones have them)
  auto item = [list, keyed](const QString & p) {
    auto * it = new QListWidgetItem(p); it->setData(Qt::UserRole, p);
    if (const QString k = keyed->value(p); !k.isEmpty()) it->setText(QString("%1 (%2)").arg(p, QKeySequence::fromString(k, QKeySequence::PortableText).toString(QKeySequence::NativeText)));
    return it; };
  for (const QString & p : bookmarks(site)) list->addItem(item(p));
  auto * v = new QVBoxLayout; h->addLayout(v);
  auto button = [&](const QString & text, const char * what) { auto * b = new QPushButton(text); b->setObjectName(QString(name) + what); b->setAutoDefault(false); v->addWidget(b); return b; };
  auto * add = button(T("&Add"), "Add"), * remove = button(T("Remo&ve"), "Remove"), * up = button(T("&Up"), "Up"), * down = button(T("&Down"), "Down"), * key = site.isEmpty() ? button(T("&Shortcut\xE2\x80\xA6"), "Keys") : nullptr; v->addStretch(1);
  auto save = [list, site, keyed] { QStringList b; for (int i = 0; i < list->count(); ++i) b << pathOf(list->item(i)); setBookmarks(site, b);
    if (site.isEmpty()) { QVariantMap m; for (auto i = keyed->constBegin(); i != keyed->constEnd(); ++i) if (b.contains(i.key()) && !i.value().isEmpty()) m[i.key()] = i.value(); QSettings s; if (m.isEmpty()) s.remove("bookmarkShortcuts"); else s.setValue("bookmarkShortcuts", m); s.sync(); } };
  auto update = [=] { const int r = list->currentRow(); remove->setEnabled(r >= 0); up->setEnabled(r > 0); down->setEnabled(r >= 0 && r + 1 < list->count()); if (key != nullptr) key->setEnabled(r >= 0); };
  QObject::connect(add, &QPushButton::clicked, d, [=] {
    const QString p = edit->text().trimmed();
    if (p.isEmpty()) return;
    for (int i = 0; i < list->count(); ++i) if (pathOf(list->item(i)) == p) { list->setCurrentRow(i); return; }
    keyed->remove(p); list->addItem(item(p)); list->setCurrentRow(list->count() - 1); save();
  });
  QObject::connect(remove, &QPushButton::clicked, d, [=] { std::unique_ptr<QListWidgetItem> it(list->takeItem(list->currentRow())); if (it != nullptr) keyed->remove(pathOf(it.get())); save(); update(); });
  auto move = [=](int by) { const int r = list->currentRow(); auto * it = list->takeItem(r); list->insertItem(r + by, it); list->setCurrentRow(r + by); save(); };
  QObject::connect(up, &QPushButton::clicked, d, [=] { move(-1); });
  QObject::connect(down, &QPushButton::clicked, d, [=] { move(1); });
  if (key != nullptr) QObject::connect(key, &QPushButton::clicked, d, [=] {
    auto * it = list->currentItem(); if (it == nullptr) return;
    QStringList taken = shortcutsTaken ? shortcutsTaken() : QStringList();
    for (auto i = keyed->constBegin(); i != keyed->constEnd(); ++i) if (i.key() != pathOf(it)) taken << i.value();
    QString k = keyed->value(pathOf(it)); if (!askShortcut(d, k, taken)) return;
    (*keyed)[pathOf(it)] = k; std::unique_ptr<QListWidgetItem> shown(item(pathOf(it))); it->setText(shown->text()); save(); });
  QObject::connect(list, &QListWidget::currentItemChanged, d, [=](QListWidgetItem * it) { if (it != nullptr) edit->setText(pathOf(it)); update(); });
  QObject::connect(list, &QListWidget::itemDoubleClicked, d, [=](QListWidgetItem * it) { edit->setText(pathOf(it)); d->accept(); });
  update();
  return page;
}

Result openDirectory(QWidget * parent, const QString & site, bool localSide, const Choice & current, const QStringList & recent, Choice & chosen, bool allowProfiles)
{
  QDialog d(parent); d.setWindowTitle(T("Open directory")); d.resize(500, 400);
  auto * lay = new QVBoxLayout(&d);
  auto * edit = new QLineEdit(localSide ? current.local : current.remote); edit->setObjectName("path");
  auto * label = new QLabel(T("&Open directory:")); label->setBuddy(edit); lay->addWidget(label);
  auto * row = new QHBoxLayout; row->addWidget(edit, 1); if (localSide) row->addWidget(browseButton(&d, edit)); lay->addLayout(row);
  auto * tabs = new QTabWidget; tabs->setObjectName("tabs"); lay->addWidget(tabs, 1);
  if (!site.isEmpty()) tabs->addTab(bookmarkPage(&d, edit, site, "siteBookmarks"), T("Site bookmarks"));
  const int shared = tabs->addTab(bookmarkPage(&d, edit, QString(), "bookmarks"), site.isEmpty() ? T("Bookmarks") : T("Shared bookmarks"));
  auto * recentList = new QListWidget; recentList->addItems(recent); tabs->addTab(recentList, T("Recent directories"));
  QObject::connect(recentList, &QListWidget::currentTextChanged, &d, [edit](const QString & t) { if (!t.isEmpty()) edit->setText(t); });
  QObject::connect(recentList, &QListWidget::itemDoubleClicked, &d, [&d, edit](QListWidgetItem * it) { edit->setText(it->text()); d.accept(); });
  // (a site without bookmarks of its own yet: the shared ones, if there are any)
  tabs->setCurrentIndex(site.isEmpty() || sharedFirst() || (bookmarks(site).isEmpty() && !bookmarks().isEmpty()) ? shared : 0);
  auto * bb = new QDialogButtonBox(QDialogButtonBox::Ok | QDialogButtonBox::Cancel); lay->addWidget(bb);
  bool toProfiles = false;
  if (!site.isEmpty() && allowProfiles)
  {
    auto * b = bb->addButton(T("&Location Profiles\xE2\x80\xA6"), QDialogButtonBox::ResetRole); b->setObjectName("toProfiles"); b->setAutoDefault(false);
    QObject::connect(b, &QPushButton::clicked, &d, [&] { toProfiles = true; d.reject(); });
  }
  QObject::connect(bb, &QDialogButtonBox::rejected, &d, &QDialog::reject);
  QObject::connect(bb, &QDialogButtonBox::accepted, &d, [&] { if (!edit->text().trimmed().isEmpty()) d.accept(); });
  edit->setFocus(); edit->selectAll();
  d.resize(qMax(d.width(), tabs->tabBar()->sizeHint().width() + 44), d.height());        // all tabs can be seen
  const bool ok = execDialog(d, "opendir") == QDialog::Accepted;
  if (ok && !site.isEmpty() && tabs->currentIndex() <= shared) setSharedFirst(tabs->currentIndex() == shared);
  if (toProfiles) return Switched;
  if (!ok) return Rejected;
  chosen = Choice(); (localSide ? chosen.local : chosen.remote) = edit->text().trimmed();
  return Accepted;
}

bool validName(const QString & n) { bool number = false; n.toLongLong(&number); return !n.isEmpty() && !number; }      // (as in WinSCP)

// The tree of the profiles: folders (one level) first, then what is in none
struct ProfilePage : QWidget
{
  QString site; QList<Profile> list; QTreeWidget * tree; QLineEdit * local, * remote; QDialog * dialog;
  QPushButton * bAdd, * bRemove, * bRename, * bMove, * bUp, * bDown;
  static constexpr int Index = Qt::UserRole;               // of the profile, -1: a folder

  ProfilePage(QDialog * d, const QString & s, const char * name, QLineEdit * l, QLineEdit * r) : site(s), list(profiles(s)), local(l), remote(r), dialog(d)
  {
    auto * h = new QHBoxLayout(this);
    tree = new QTreeWidget; tree->setObjectName(name); tree->setHeaderHidden(true); h->addWidget(tree, 1);
    auto * v = new QVBoxLayout; h->addLayout(v);
    auto button = [&](const QString & text, const char * what) { auto * b = new QPushButton(text); b->setObjectName(QString(name) + what); b->setAutoDefault(false); v->addWidget(b); return b; };
    bAdd = button(T("&Add\xE2\x80\xA6"), "Add"); bRemove = button(T("Remo&ve"), "Remove"); bRename = button(T("Re&name"), "Rename"); bMove = button(T("&Move To\xE2\x80\xA6"), "Move"); bUp = button(T("&Up"), "Up"); bDown = button(T("&Down"), "Down"); v->addStretch(1);
    QObject::connect(bAdd, &QPushButton::clicked, this, [this] { add(); });
    QObject::connect(bRemove, &QPushButton::clicked, this, [this] { remove_(); });
    QObject::connect(bRename, &QPushButton::clicked, this, [this] { rename(); });
    QObject::connect(bMove, &QPushButton::clicked, this, [this] { moveTo(); });
    QObject::connect(bUp, &QPushButton::clicked, this, [this] { shift(-1); });
    QObject::connect(bDown, &QPushButton::clicked, this, [this] { shift(1); });
    QObject::connect(tree, &QTreeWidget::currentItemChanged, this, [this] { const int i = current(); if (i >= 0) { local->setText(list[i].local); remote->setText(list[i].remote); } update_(); });
    QObject::connect(tree, &QTreeWidget::itemDoubleClicked, this, [this] { if (current() >= 0) dialog->accept(); });
    fill(-1);
  }
  int current() const { return tree->currentItem() != nullptr ? tree->currentItem()->data(0, Index).toInt() : -2; }          // -2: nothing
  QString currentFolder() const { const int i = current(); return i >= 0 ? list[i].folder : i == -1 ? tree->currentItem()->text(0) : QString(); }
  QStringList folders() const { QStringList f; for (const Profile & p : list) if (!p.folder.isEmpty() && !f.contains(p.folder)) f << p.folder; f.sort(Qt::CaseInsensitive); return f; }
  void fill(int select, const QString & folder = QString())
  {
    tree->clear();
    QHash<QString, QTreeWidgetItem *> parents;
    QTreeWidgetItem * hit = nullptr;
    for (const QString & f : folders())
    { auto * it = new QTreeWidgetItem(tree, { f }); it->setIcon(0, appIcon("folder")); it->setData(0, Index, -1); parents.insert(f, it); if (!folder.isEmpty() && f == folder) hit = it; }
    for (int i = 0; i < list.size(); ++i)
    {
      const Profile & p = list[i];
      auto * it = p.folder.isEmpty() ? new QTreeWidgetItem(tree) : new QTreeWidgetItem(parents.value(p.folder));
      it->setText(0, p.name); it->setIcon(0, appIcon("bookmark")); it->setData(0, Index, i);
      it->setToolTip(0, plainTip(T("Local: %1\nRemote: %2", p.local, p.remote)));
      if (i == select) hit = it;
    }
    tree->expandAll();
    if (hit != nullptr) tree->setCurrentItem(hit);
    update_();
  }
  void kept(int select, const QString & folder = QString()) { setProfiles(site, list); fill(select, folder); }
  // the one before / after it in the same folder
  int neighbour(int i, int by) const { for (int k = i + by; k >= 0 && k < list.size(); k += by) if (list[k].folder == list[i].folder) return k; return -1; }
  void update_()
  {
    const int i = current();
    bRemove->setEnabled(i > -2); bRename->setEnabled(i > -2); bMove->setEnabled(i >= 0);
    bUp->setEnabled(i >= 0 && neighbour(i, -1) >= 0); bDown->setEnabled(i >= 0 && neighbour(i, 1) >= 0);
  }
  static bool ask(QWidget * parent, const QString & title, const QString & prompt, const char * shot, QString & text)
  {
    QDialog d(parent); d.setWindowTitle(title); d.setMinimumWidth(380); auto * lay = new QVBoxLayout(&d);
    auto * e = new QLineEdit(text); e->setObjectName("name"); auto * l = new QLabel(prompt); l->setBuddy(e);
    auto * bb = new QDialogButtonBox(QDialogButtonBox::Ok | QDialogButtonBox::Cancel);
    lay->addWidget(l); lay->addWidget(e); lay->addWidget(bb); e->selectAll();
    QObject::connect(bb, &QDialogButtonBox::accepted, &d, &QDialog::accept); QObject::connect(bb, &QDialogButtonBox::rejected, &d, &QDialog::reject);
    if (execDialog(d, shot) != QDialog::Accepted) return false;
    text = e->text().trimmed();
    return true;
  }
  bool named(const QString & name) { if (validName(name)) return true; appMessage(dialog, T("Location profiles"), T("'%1' is not valid Location Profile name.", name)); return false; }
  void add()
  {
    Profile p; p.local = local->text().trimmed(); p.remote = remote->text().trimmed(); p.folder = currentFolder();
    if (p.local.isEmpty() && p.remote.isEmpty()) return;
    p.name = p.remote.isEmpty() ? p.local : p.remote;
    if (!ask(dialog, T("Add Location Profile"), T("Location Profile &name:"), "profilename", p.name) || !named(p.name)) return;
    // the same name again: with these directories from now on (WinSCP)
    for (int i = 0; i < list.size(); ++i) if (list[i].name == p.name && list[i].folder == p.folder) { list[i] = p; kept(i); return; }
    const int at = current() >= 0 ? current() : (int)list.size();
    list.insert(at, p); kept(at);
  }
  void remove_()
  {
    const int i = current();
    if (i >= 0) { list.removeAt(i); kept(-1); return; }
    const QString f = currentFolder();
    if (i != -1 || appMessage(dialog, T("Location profiles"), T("Delete selected Location Profile folder?"), QMessageBox::Ok | QMessageBox::Cancel, QMessageBox::Ok, QMessageBox::Cancel) != QMessageBox::Ok) return;
    list.erase(std::remove_if(list.begin(), list.end(), [&](const Profile & p) { return p.folder == f; }), list.end());
    kept(-1);
  }
  void rename()
  {
    const int i = current(); if (i == -2) return;
    const QString was = i >= 0 ? list[i].name : currentFolder(); QString name = was;
    if (!ask(dialog, T("Rename"), i >= 0 ? T("Location Profile &name:") : T("New &folder name:"), "profilename", name) || name == was) return;
    if (i >= 0)
    {
      if (!named(name)) return;
      for (const Profile & p : list) if (p.folder == list[i].folder && p.name == name) { appMessage(dialog, T("Location profiles"), T("\"%1\" already exists.", name)); return; }
      list[i].name = name; kept(i); return;
    }
    if (!validName(name)) { appMessage(dialog, T("Location profiles"), T("'%1' is not valid Location Profile folder name.", name)); return; }
    if (folders().contains(name)) { appMessage(dialog, T("Location profiles"), T("Location Profile folder with name '%1' already exists.", name)); return; }
    for (Profile & p : list) if (p.folder == was) p.folder = name;
    kept(-1, name);
  }
  void moveTo()
  {
    const int i = current(); if (i < 0) return;
    QString f = list[i].folder;
    if (!ask(dialog, T("Move Location Profile"), T("New &folder name:"), "profilefolder", f) || f == list[i].folder) return;      // empty: out of its folder
    for (const Profile & p : list) if (p.folder == f && p.name == list[i].name) { appMessage(dialog, T("Location profiles"), T("\"%1\" already exists.", p.name)); return; }
    list[i].folder = f; kept(i);
  }
  void shift(int by) { const int i = current(), k = i >= 0 ? neighbour(i, by) : -1; if (k < 0) return; std::swap(list[i], list[k]); kept(k); }
};

Result openProfile(QWidget * parent, const QString & site, bool localSide, const Choice & current, Choice & chosen)
{
  QDialog d(parent); d.setWindowTitle(T("Location profiles")); d.resize(560, 460);
  auto * lay = new QVBoxLayout(&d); auto * g = new QGridLayout; lay->addLayout(g);
  auto * local = new QLineEdit(current.local), * remote = new QLineEdit(current.remote); local->setObjectName("local"); remote->setObjectName("remote");
  auto * a = new QLabel(T("&Local directory:")), * b = new QLabel(T("&Remote directory:")); a->setBuddy(local); b->setBuddy(remote);
  g->addWidget(a, 0, 0); g->addWidget(local, 0, 1); g->addWidget(browseButton(&d, local), 0, 2); g->addWidget(b, 1, 0); g->addWidget(remote, 1, 1, 1, 2);
  auto * tabs = new QTabWidget; lay->addWidget(tabs, 1);
  tabs->addTab(new ProfilePage(&d, site, "siteProfiles", local, remote), T("Site Location profiles"));
  tabs->addTab(new ProfilePage(&d, QString(), "sharedProfiles", local, remote), T("Shared Location profiles"));
  tabs->setCurrentIndex(sharedFirst() ? 1 : 0);
  auto * bb = new QDialogButtonBox(QDialogButtonBox::Ok | QDialogButtonBox::Cancel); lay->addWidget(bb);
  auto * back = bb->addButton(T("&Bookmarks\xE2\x80\xA6"), QDialogButtonBox::ResetRole); back->setObjectName("toBookmarks"); back->setAutoDefault(false);
  bool toBookmarks = false;
  QObject::connect(back, &QPushButton::clicked, &d, [&] { toBookmarks = true; d.reject(); });
  d.resize(qMax(d.width(), tabs->tabBar()->sizeHint().width() + 44), d.height());
  auto enable = [=] { bb->button(QDialogButtonBox::Ok)->setEnabled(!local->text().trimmed().isEmpty() || !remote->text().trimmed().isEmpty()); };
  QObject::connect(local, &QLineEdit::textChanged, &d, enable); QObject::connect(remote, &QLineEdit::textChanged, &d, enable); enable();
  QObject::connect(bb, &QDialogButtonBox::accepted, &d, &QDialog::accept); QObject::connect(bb, &QDialogButtonBox::rejected, &d, &QDialog::reject);
  (localSide ? local : remote)->setFocus();
  const bool ok = execDialog(d, "profiles") == QDialog::Accepted;
  setSharedFirst(tabs->currentIndex() == 1);
  if (toBookmarks) return Switched;
  if (!ok) return Rejected;
  chosen.local = local->text().trimmed(); chosen.remote = remote->text().trimmed();
  return Accepted;
}
}

bool open(QWidget * parent, const QString & site, bool localSide, const Choice & current, const QStringList & recent, Choice & chosen, bool allowProfiles)
{
  for (int turns = 0; turns < 100; ++turns)
  {
    const bool withProfiles = allowProfiles && !site.isEmpty() && useProfiles();
    const Result r = withProfiles ? openProfile(parent, site, localSide, current, chosen) : openDirectory(parent, site, localSide, current, recent, chosen, allowProfiles);
    if (r != Switched) return r == Accepted;
    setUseProfiles(!withProfiles);
  }
  return false;
}
}
