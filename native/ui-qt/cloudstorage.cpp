//---------------------------------------------------------------------------
// cloudstorage.cpp - see cloudstorage.h.
//
// rclone describes every service by itself: which settings it has, and what is still to be asked ("config/providers", and a
// configuration that goes from question to question). The dialogs are made from that, so a new service of a new rclone needs nothing here.
//---------------------------------------------------------------------------
#include "cloudstorage.h"
#include "../rclone/rclonedaemon.h"
#include "enginebridge.h"
#include "uicommon.h"

#include <QCheckBox>
#include <QCoreApplication>
#include <QComboBox>
#include <QDialog>
#include <QDialogButtonBox>
#include <QEventLoop>
#include <QFileDialog>
#include <QFormLayout>
#include <QInputDialog>
#include <QLabel>
#include <QLineEdit>
#include <QListWidget>
#include <QProgressBar>
#include <QPushButton>
#include <QRegularExpression>
#include <QScrollArea>
#include <QSettings>
#include <QTimer>
#include <QUrl>
#include <QVBoxLayout>
#include <atomic>
#include <functional>
#include <memory>
#include <mutex>
#include <thread>

using rclone::Json;

namespace cloudstorage {

namespace {

const char * const kGoogleGuide = "https://rclone.org/drive/#making-your-own-client-id";
struct GivenUp {};
void note(const QString & s) { engine::logLine("[rclone] " + s8(s)); if (uiScripted()) fprintf(stderr, "[rclone] %s\n", s.toUtf8().constData()); }

// Runs `work` in a thread, with a window to cancel it if it takes a moment. False: `error`, or given up (empty).
// `link`: an address to open that `work` may set (the page where the user signs in).
struct Waiting { std::atomic<bool> stop{false}; std::mutex mutex; QString link; };
bool run(QWidget * parent, const QString & text, const std::function<void(const rclone::Tick &, Waiting &)> & work, QString * error)
{
  Waiting w; QString problem; bool given = false; std::atomic<bool> over{false};
  std::thread t([&] {
    try { work([&w] { if (w.stop) throw GivenUp(); }, w); }
    catch (const GivenUp &) { given = true; }
    catch (const std::exception & e) { problem = u8(e.what()); }
    over = true;
  });
  QDialog d(parent); d.setWindowTitle(T("Cloud storage")); d.setModal(true); d.setMinimumWidth(400);
  auto * lay = new QVBoxLayout(&d); auto * l = new QLabel(text); l->setWordWrap(true);
  auto * link = new QLabel; link->setOpenExternalLinks(true); link->setTextFormat(Qt::RichText); link->hide();
  auto * bar = new QProgressBar; bar->setRange(0, 0);
  auto * bb = new QDialogButtonBox(QDialogButtonBox::Cancel);
  lay->addWidget(l); lay->addWidget(link); lay->addWidget(bar); lay->addWidget(bb);
  QObject::connect(&d, &QDialog::rejected, &d, [&] { w.stop = true; });
  QObject::connect(bb, &QDialogButtonBox::rejected, &d, &QDialog::reject);
  QTimer poll; QEventLoop loop;
  int ms = 0;
  QObject::connect(&poll, &QTimer::timeout, &loop, [&] {
    if (over) { loop.quit(); return; }
    if ((ms += 20) == 400 && !w.stop) d.show();
    std::lock_guard<std::mutex> g(w.mutex);
    if (!w.link.isEmpty() && link->isHidden()) { link->setText("<a href=\"" + w.link.toHtmlEscaped() + "\">" + T("Open the page again") + "</a>"); link->show(); }
  });
  poll.start(20); loop.exec();
  if (!over) w.stop = true;            // the application is asked to quit, which ends every loop: do not wait for a storage that does not answer
  t.join();
  if (given || w.stop) { if (error) error->clear(); return false; }
  if (!problem.isEmpty()) { if (error) *error = problem; return false; }
  return true;
}

// rclone, with its configuration readable: asks for the password it may have
bool ready(QWidget * parent, std::shared_ptr<rclone::Daemon> & daemon, QString * error)
{
  if (!available()) { if (error) *error = T("rclone, which FreeSCP uses for cloud storage, is not there."); return false; }
  QString password; bool typed = false;
  for (;;)
  {
    QString problem; bool locked = false;
    if (!run(parent, T("Starting rclone\xE2\x80\xA6"), [&](const rclone::Tick & tick, Waiting &) {
          daemon = rclone::Daemon::get(tick);
          if (typed) { try { daemon->call("config/unlock", Json::object().set("configPassword", s8(password)), tick); } catch (const rclone::Error & e) { if (e.lost) throw; } }
          try { daemon->call("config/listremotes", Json::object(), tick); }
          catch (const rclone::Error & e) { if (e.lost || !u8(e.what()).contains("decrypt", Qt::CaseInsensitive)) throw; locked = true; }
        }, &problem)) { if (error) *error = problem; return false; }
    if (!locked) return true;
    if (uiScripted() && typed) { if (error) *error = T("The password is not correct."); return false; }
    bool given = false;
    password = uiScripted() ? qEnvironmentVariable("FREESCP_CLOUD_PASSWORD")
      : QInputDialog::getText(parent, T("Password of rclone's configuration"), typed ? T("The password is not correct. Password:") : T("Password:"), QLineEdit::Password, QString(), &given);
    if (!uiScripted() && !given) { if (error) error->clear(); return false; }
    typed = true;
  }
}

//--- what the services want to know ---
struct Option { QString name, help, value; bool password = false, secret = false, required = false, advanced = false, yesNo = false, fixed = false; QString provider; QList<std::pair<QString, QString>> examples; QStringList exampleFor; };
struct Service { QString type, description; bool browser = false; QList<Option> options; };

Option readOption(const Json & o)
{
  Option r;
  r.name = u8(o["Name"].string()); r.help = u8(o["Help"].string()).trimmed(); r.value = u8(o["DefaultStr"].string());
  r.password = o["IsPassword"].boolean(); r.required = o["Required"].boolean(); r.advanced = o["Advanced"].boolean();
  // (what rclone does not obscure is not marked as a password, as the secret key of S3 - but is not to be read over one's shoulder either)
  static const QRegularExpression secret("secret|token|pass|credentials$|_pem$|(^|_)key$");
  r.secret = r.password || (o["Sensitive"].boolean() && secret.match(r.name).hasMatch());
  r.yesNo = o["Type"].string() == "bool"; r.fixed = o["Exclusive"].boolean(); r.provider = u8(o["Provider"].string());
  for (const Json & e : o["Examples"].items()) { r.examples << std::make_pair(u8(e["Value"].string()), u8(e["Help"].string()).section('\n', 0, 0)); r.exampleFor << u8(e["Provider"].string()); }
  return r;
}
QList<Service> readServices(const Json & answer)
{
  QList<Service> all;
  for (const Json & p : answer["providers"].items())
  {
    Service s; s.type = u8(p["Name"].string()); s.description = u8(p["Description"].string());
    // (this computer is the other panel; "memory" is gone with rclone, "cache" is deprecated)
    if (p["Hide"].boolean() || s.type == "local" || s.type == "memory" || s.type == "cache" || s.type.isEmpty()) continue;
    for (const Json & o : p["Options"].items())
    {
      s.browser = s.browser || o["Name"].string() == "token";
      if (o["Hide"].integer() == 0 && o["Name"].string() != "description") s.options << readOption(o);
    }
    all << s;
  }
  std::sort(all.begin(), all.end(), [](const Service & a, const Service & b) { return a.description.compare(b.description, Qt::CaseInsensitive) < 0; });
  return all;
}
// rclone's rule "AWS,Ceph" or "!AWS,Ceph", for the provider that is chosen
bool isFor(const QString & rule, const QString & provider)
{
  if (rule.isEmpty()) return true;
  const bool no = rule.startsWith('!');
  return rule.mid(no ? 1 : 0).split(',').contains(provider) != no;
}

bool goodName(const QString & n)
{
  static const QRegularExpression ok("^[\\w.+@](?:[\\w.+@ -]*[\\w.+@-])?$", QRegularExpression::UseUnicodePropertiesOption);
  return ok.match(n).hasMatch();
}

// The settings of one service as a form. Only what the user has changed is given to rclone.
class Form : public QWidget
{
public:
  Form() { lay_ = new QVBoxLayout(this); lay_->setContentsMargins(0, 0, 0, 0); }
  void load(const Service & s, const QMap<QString, QString> & stored) { service_ = s; stored_ = stored; typed_.clear(); fill(); }
  void setAdvanced(bool on) { advanced_ = on; keep(); fill(); }
  // changed values; those that were emptied; a text if something is missing
  QString read(Json & set, QStringList & unset)
  {
    keep(); set = Json::object();
    for (const Option & o : service_.options)
    {
      const QString was = stored_.value(o.name);
      if (o.required && !o.advanced && isFor(o.provider, provider()) && typed_.value(o.name, was).isEmpty()) return T("Please enter: %1", label(o.name));
      // (what was typed for another provider, before this one was chosen)
      if (!typed_.contains(o.name) || !isFor(o.provider, provider())) continue;
      const QString now = typed_[o.name];
      if (now == was && !(o.password && !now.isEmpty())) continue;
      if (now.isEmpty()) { if (!was.isEmpty()) unset << o.name; } else set.set(s8(o.name), s8(now));
    }
    return QString();
  }
  QString value(const QString & name) { keep(); return typed_.value(name, stored_.value(name)); }
private:
  Service service_; QMap<QString, QString> stored_, typed_; bool advanced_ = false;
  QVBoxLayout * lay_; QWidget * page_ = nullptr;
  QMap<QString, std::function<QString()>> fields_;

  static QString label(const QString & name) { QString l = name; l.replace('_', ' '); return l.left(1).toUpper() + l.mid(1); }
  QString provider() const { return typed_.value("provider", stored_.value("provider")); }
  void keep()
  {
    for (auto i = fields_.constBegin(); i != fields_.constEnd(); ++i)
    {
      const QString v = i.value()(), d = defaultOf(i.key());
      if (v.isNull()) continue;                                        // (a password that is there, and was not touched)
      if (v == d && !stored_.contains(i.key())) typed_.remove(i.key()); else typed_[i.key()] = v;
    }
  }
  QString defaultOf(const QString & name) const { for (const Option & o : service_.options) if (o.name == name && isFor(o.provider, provider())) return o.value; return QString(); }
  void fill()
  {
    fields_.clear(); delete page_; page_ = new QWidget; lay_->addWidget(page_);
    auto * form = new QFormLayout(page_); form->setFieldGrowthPolicy(QFormLayout::AllNonFixedFieldsGrow); form->setRowWrapPolicy(QFormLayout::WrapLongRows);
    for (const Option & o : service_.options)
    {
      if ((o.advanced && !advanced_) || !isFor(o.provider, provider()) || fields_.contains(o.name)) continue;
      const QString now = typed_.value(o.name, stored_.value(o.name, o.value));
      QWidget * w = nullptr;
      if (o.yesNo)
      {
        auto * c = new QCheckBox(label(o.name)); c->setChecked(now == "true"); w = c;
        fields_[o.name] = [c] { return QString(c->isChecked() ? "true" : "false"); };
      }
      else if (!o.examples.isEmpty() && !o.password)
      {
        auto * c = new QComboBox; c->setEditable(!o.fixed); c->setInsertPolicy(QComboBox::NoInsert); c->setSizeAdjustPolicy(QComboBox::AdjustToMinimumContentsLengthWithIcon); c->setMinimumContentsLength(24);
        for (int i = 0; i < o.examples.size(); ++i)
          if (isFor(o.exampleFor[i], provider())) c->addItem(o.examples[i].second.isEmpty() || o.examples[i].second == o.examples[i].first ? o.examples[i].first : o.examples[i].first + " \xE2\x80\x93 " + o.examples[i].second, o.examples[i].first);
        const int at = c->findData(now);
        if (at >= 0) c->setCurrentIndex(at); else if (!o.fixed) { c->setCurrentIndex(-1); c->setEditText(now); } else { c->insertItem(0, QString(), QString()); c->setCurrentIndex(0); }
        w = c;
        fields_[o.name] = [c] { const int i = c->currentIndex(); return i >= 0 && c->currentText() == c->itemText(i) ? c->itemData(i).toString() : c->currentText().trimmed() + QString(""); };
        if (o.name == "provider") QObject::connect(c, &QComboBox::activated, this, [this] { QTimer::singleShot(0, this, [this] { keep(); fill(); }); });
      }
      else
      {
        auto * e = new QLineEdit; w = e;
        if (o.password)
        {
          e->setEchoMode(QLineEdit::Password); e->setText(typed_.value(o.name));
          if (!stored_.value(o.name).isEmpty()) e->setPlaceholderText(T("(unchanged)"));
          fields_[o.name] = [e, has = !stored_.value(o.name).isEmpty()] { return has && !e->isModified() && e->text().isEmpty() ? QString() : e->text() + QString(""); };
        }
        else { if (o.secret) e->setEchoMode(QLineEdit::Password); e->setText(now); fields_[o.name] = [e] { return e->text().trimmed() + QString(""); }; }
      }
      w->setObjectName("cloud_" + o.name);
      w->setToolTip(plainTip(o.help));
      if (o.yesNo) form->addRow(QString(), w); else { auto * l = new QLabel(label(o.name) + (o.required ? " *" : "")); l->setBuddy(w); form->addRow(l, w); }
      if (const QString first = o.help.section('\n', 0, 0); !first.isEmpty())
      { auto * h = new QLabel(first); h->setTextFormat(Qt::PlainText); h->setWordWrap(true); h->setStyleSheet("color: gray; font-size: 11px;"); form->addRow(QString(), h); }
    }
  }
};

// Google's part, step by step: rclone's guide is long, and in English
void googleGuide(QWidget * parent)
{
  QDialog d(parent); d.setWindowTitle(T("A client ID for Google Drive")); d.setMinimumWidth(520);
  auto * lay = new QVBoxLayout(&d);
  auto * intro = new QLabel(T("Google wants to know which application reaches your files, and gives everybody an identifier for that. It is free, takes a few minutes and is needed once.")); intro->setWordWrap(true); lay->addWidget(intro);
  const auto link = [](const char * address, const QString & text) { return "<a href=\"" + QString(address) + "\">" + text.toHtmlEscaped() + "</a>"; };
  const QStringList steps = {
    T("Open %1 and sign in with any Google account. Create a project if you have none; its name does not matter.", link("https://console.cloud.google.com/projectcreate", "Google Cloud")),
    T("Open %1 and press Enable.", link("https://console.cloud.google.com/apis/library/drive.googleapis.com", "Google Drive API")),
    T("Open %1 and press Get started: any name for the application, your e-mail address, and External as the audience.", link("https://console.cloud.google.com/auth/overview", T("the consent screen"))),
    T("Open %1 and press Publish app. Otherwise the access ends after seven days.", link("https://console.cloud.google.com/auth/audience", T("the audience"))),
    T("Open %1, choose Desktop app and press Create.", link("https://console.cloud.google.com/auth/clients/create", T("a new client"))),
    T("Copy the client ID and the client secret into FreeSCP and press Connect."),
    T("Your browser opens. Google warns that the application is not verified: it is your own, so choose Advanced and go on."),
  };
  QString html = "<ol>"; for (const QString & s : steps) html += "<li style=\"margin-bottom: 8px\">" + s + "</li>";
  auto * l = new QLabel(html + "</ol>"); l->setObjectName("googleSteps"); l->setTextFormat(Qt::RichText); l->setWordWrap(true); l->setOpenExternalLinks(true); l->setTextInteractionFlags(Qt::TextBrowserInteraction); lay->addWidget(l);
  auto * more = new QLabel(link(kGoogleGuide, T("The same in more detail, on rclone's page (in English)"))); more->setTextFormat(Qt::RichText); more->setOpenExternalLinks(true); lay->addWidget(more);
  auto * bb = new QDialogButtonBox(QDialogButtonBox::Close); lay->addWidget(bb); QObject::connect(bb, &QDialogButtonBox::rejected, &d, &QDialog::reject);
  execDialog(d, "googleguide");
}

// A question of rclone on the way ("Use web browser to automatically authenticate?")
bool ask(QWidget * parent, const Service & s, const Option & o, const QString & said, QString & answer)
{
  if (o.name == "config_is_local") { answer = "true"; return true; }                  // (rclone runs where the browser is)
  if (o.name == "config_shared_client_id")
  {
    QueryView q; q.title = s.description; q.icon = QMessageBox::Warning; q.mainInstruction = T("Google wants an identifier of your own.");
    q.message = T("Without a client ID, rclone's shared one is used, which stops working during 2026. Your own is free and is made once, on a page of Google; the guide shows the steps.");
    q.buttons = QStringList{ T("Show the Guide"), T("Use the Shared One"), T("Cancel") }; q.defaultIndex = 0; q.cancelIndex = 2;
    const int a = askQuery(parent, q);
    if (a == 0) googleGuide(parent);
    answer = "true"; return a == 1;
  }
  QDialog d(parent); d.setWindowTitle(s.description); d.setMinimumWidth(460);
  auto * lay = new QVBoxLayout(&d);
  if (!said.isEmpty()) { auto * e = new QLabel(said); e->setWordWrap(true); e->setTextFormat(Qt::PlainText); e->setStyleSheet("color: #b00020;"); lay->addWidget(e); }
  auto * l = new QLabel(o.help); l->setWordWrap(true); l->setTextFormat(Qt::PlainText); l->setTextInteractionFlags(Qt::TextSelectableByMouse); lay->addWidget(l);
  QComboBox * c = nullptr; QLineEdit * e = nullptr;
  if (!o.examples.isEmpty())
  {
    c = new QComboBox; c->setObjectName("answer"); c->setEditable(!o.fixed);
    for (const auto & x : o.examples) c->addItem(x.second.isEmpty() ? x.first : x.second, x.first);
    const int at = c->findData(o.value); c->setCurrentIndex(at); if (at < 0 && !o.fixed) c->setEditText(o.value); else if (at < 0) c->setCurrentIndex(0);
    lay->addWidget(c);
  }
  else { e = new QLineEdit(o.password ? QString() : o.value); e->setObjectName("answer"); if (o.password) e->setEchoMode(QLineEdit::Password); lay->addWidget(e); }
  auto * bb = new QDialogButtonBox(QDialogButtonBox::Ok | QDialogButtonBox::Cancel); lay->addWidget(bb);
  QObject::connect(bb, &QDialogButtonBox::accepted, &d, &QDialog::accept); QObject::connect(bb, &QDialogButtonBox::rejected, &d, &QDialog::reject);
  if (execDialog(d, "cloudquestion") != QDialog::Accepted) return false;
  answer = e != nullptr ? e->text() : c->currentIndex() >= 0 && c->currentText() == c->itemText(c->currentIndex()) ? c->currentData().toString() : c->currentText();
  return true;
}

// Gives rclone the settings and answers what it wants to know, up to a storage that can be read.
bool configure(QWidget * parent, const std::shared_ptr<rclone::Daemon> & daemon, const Service & s, const QString & name, bool create, const Json & values, const QStringList & unset, QString * error)
{
  Json rq = Json::object().set("name", s8(name)).set("parameters", values).set("opt", Json::object().set("nonInteractive", true).set("obscure", true));
  if (create) rq.set("type", s8(s.type));
  std::string command = create ? "config/create" : "config/update";
  if (!unset.isEmpty())
  {
    Json keys; for (const QString & k : unset) keys.add(s8(k));
    if (!run(parent, T("Saving\xE2\x80\xA6"), [&](const rclone::Tick & t, Waiting &) { daemon->call("config/unset", Json::object().set("name", s8(name)).set("keys", keys), t); }, error)) return false;
  }
  for (int i = 0; i < 100; ++i)
  {
    Json r;
    const QString text = s.browser ? T("Your browser opens: sign in there and allow the access. This goes on by itself afterwards.") : T("Setting up %1\xE2\x80\xA6", s.description);
    const bool ok = run(parent, text, [&](const rclone::Tick & tick, Waiting & w) {
      int n = 0;
      try
      {
        r = daemon->job(command, rq, [&] {
          tick();
          if (!s.browser || ++n % 20 != 0) return;
          std::string url;
          try { url = daemon->call("config/oauthstatus", Json::object())["authUrl"].string(); }
          catch (const rclone::Error & e) { if (e.lost) throw; }                 // (another rclone, which does not know it: the browser opens all the same)
          if (url.compare(0, 7, "http://") == 0) { std::lock_guard<std::mutex> l(w.mutex); w.link = u8(url); }
        });
      }
      catch (...) { try { daemon->call("config/oauthstop", Json::object()); } catch (const rclone::Error &) {} throw; }
    }, error);
    if (!ok) return false;
    const std::string state = r["State"].string();
    if (state.empty()) { if (!r["Error"].string().empty()) { *error = u8(r["Error"].string()); return false; } return true; }
    QString answer;
    const Option o = readOption(r["Option"]);
    if (!r["Option"].isNull() && !ask(parent, s, o, u8(r["Error"].string()), answer)) { error->clear(); return false; }
    command = "config/update";
    rq = Json::object().set("name", s8(name)).set("parameters", Json::object())
      .set("opt", Json::object().set("nonInteractive", true).set("obscure", true).set("continue", true).set("state", state).set("result", s8(answer)));
  }
  *error = T("rclone asks without end."); return false;
}

// A storage as it was before a change that did not work or was given up. (rclone has written the new settings by then, before it asks or tries.)
void restore(QWidget * parent, const std::shared_ptr<rclone::Daemon> & daemon, const QString & name, const Json & before)
{
  QString e;
  if (!run(parent, T("Saving\xE2\x80\xA6"), [&](const rclone::Tick &, Waiting &) {
        Json was = Json::object(), more; const Json now = daemon->call("config/get", Json::object().set("name", s8(name)));
        for (const auto & m : before.members()) if (m.first != "type" && m.second.string() != now[m.first].string()) was.set(m.first, m.second);
        for (const auto & m : now.members()) if (before[m.first].isNull()) more.add(m.first);
        if (more.type() == Json::Array) daemon->call("config/unset", Json::object().set("name", s8(name)).set("keys", more));
        if (!was.members().empty()) daemon->call("config/update", Json::object().set("name", s8(name)).set("parameters", was).set("opt", Json::object().set("nonInteractive", true).set("noObscure", true)));
      }, &e) && !e.isEmpty()) { note(e); appMessage(parent, T("Cloud storage"), e); }
}

// `name` empty: a new one
QString edit(QWidget * parent, const QString & name)
{
  std::shared_ptr<rclone::Daemon> daemon; QString error;
  const auto failed = [&](const QString & e) { if (!e.isEmpty()) { note(e); appMessage(parent, T("Cloud storage"), e); } return QString(); };
  if (!ready(parent, daemon, &error)) return failed(error);
  Json services, stored, names;
  if (!run(parent, T("Reading the configuration\xE2\x80\xA6"), [&](const rclone::Tick & t, Waiting &) {
        services = daemon->call("config/providers", Json::object(), t); names = daemon->call("config/listremotes", Json::object(), t);
        if (!name.isEmpty()) stored = daemon->call("config/get", Json::object().set("name", s8(name)), t); }, &error)) return failed(error);
  QList<Service> all = readServices(services);
  QStringList taken; for (const Json & n : names["remotes"].items()) taken << u8(n.string());
  QMap<QString, QString> values;
  for (const auto & m : stored.members()) values[u8(m.first)] = m.second.type() == Json::String ? u8(m.second.string()) : u8(m.second.dump());
  if (!name.isEmpty()) for (int i = all.size(); i-- > 0;) if (all[i].type != values.value("type")) all.removeAt(i);
  if (all.isEmpty()) return failed(T("rclone does not know this type of storage: %1", values.value("type")));

  QDialog d(parent); d.setWindowTitle(name.isEmpty() ? T("New cloud storage") : T("Cloud storage %1", name)); d.resize(name.isEmpty() ? 780 : 560, 520);
  auto * outer = new QVBoxLayout(&d); auto * top = new QHBoxLayout; outer->addLayout(top, 1);
  auto * find = new QLineEdit; find->setPlaceholderText(T("Search")); find->setObjectName("cloudFind"); find->setClearButtonEnabled(true);
  auto * services_ = new QListWidget; services_->setObjectName("cloudServices"); services_->setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff); services_->setTextElideMode(Qt::ElideRight);
  if (name.isEmpty()) { auto * leftCol = new QVBoxLayout; leftCol->addWidget(find); leftCol->addWidget(services_, 1); top->addLayout(leftCol, 2); }
  auto fillList = [&] {
    const QString want = services_->currentItem() ? services_->currentItem()->data(Qt::UserRole).toString() : QString();
    services_->clear();
    // Those most people look for first, then by name
    static const QStringList known = { "drive", "onedrive", "dropbox", "iclouddrive", "box", "google photos", "pcloud", "mega", "protondrive", "smb" };
    for (int part = 0; part <= known.size(); ++part)
      for (const Service & s : all)
      {
        const qsizetype k = known.indexOf(s.type);
        if ((k < 0 ? known.size() : k) != part || !(s.description + " " + s.type).contains(find->text(), Qt::CaseInsensitive)) continue;
        auto * i = new QListWidgetItem(s.description, services_); i->setData(Qt::UserRole, s.type); i->setToolTip(plainTip(s.description + " (" + s.type + ")"));
        if (s.type == want) services_->setCurrentItem(i);
      }
    if (services_->currentItem() == nullptr && services_->count() > 0) services_->setCurrentRow(0);
  };
  auto * right = new QVBoxLayout; top->addLayout(right, 3);
  auto * nameEdit = new QLineEdit(name); nameEdit->setObjectName("cloudName"); nameEdit->setReadOnly(!name.isEmpty());
  auto * nameLabel = new QLabel(T("&Name in FreeSCP and rclone:")); nameLabel->setBuddy(nameEdit);
  right->addWidget(nameLabel); right->addWidget(nameEdit);
  auto * hint = new QLabel; hint->setWordWrap(true); hint->setTextFormat(Qt::RichText); right->addWidget(hint);
  QObject::connect(hint, &QLabel::linkActivated, &d, [&d] { googleGuide(&d); });
  auto * form = new Form; auto * scroll = new QScrollArea; scroll->setWidgetResizable(true); scroll->setFrameShape(QFrame::NoFrame); scroll->setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
  auto * holder = new QWidget; auto * hl = new QVBoxLayout(holder); hl->addWidget(form); hl->addStretch(1); scroll->setWidget(holder);
  right->addWidget(scroll, 1);
  auto * advanced = new QCheckBox(T("Show &advanced settings")); advanced->setObjectName("cloudAdvanced"); right->addWidget(advanced);
  QObject::connect(advanced, &QCheckBox::toggled, &d, [&](bool on) { form->setAdvanced(on); });
  Service chosen = all.first();
  auto showService = [&](const QString & type) {
    for (const Service & s : all) if (s.type == type) chosen = s;
    if (name.isEmpty() && !nameEdit->isModified())
    {
      QString n = chosen.type; for (int i = 2; taken.contains(n); ++i) n = chosen.type + QString::number(i);
      nameEdit->setText(n);
    }
    QString text;
    if (chosen.browser) text = T("You sign in with your browser. FreeSCP does not get to see your password.");
    if (chosen.type == "drive") text += "<br>" + T("Google Drive needs a client ID of your own, which is free: %1", "<a href=\"guide\">" + T("how to get it") + "</a>");
    hint->setText(text); hint->setVisible(!text.isEmpty());
    form->load(chosen, values);
  };
  QObject::connect(services_, &QListWidget::currentItemChanged, &d, [&](QListWidgetItem * i, QListWidgetItem *) { if (i) showService(i->data(Qt::UserRole).toString()); });
  if (name.isEmpty())
  {
    QObject::connect(find, &QLineEdit::textChanged, &d, fillList); fillList();
    for (int i = 0; i < services_->count(); ++i) if (services_->item(i)->data(Qt::UserRole) == "drive") services_->setCurrentRow(i);
    find->setFocus();
  }
  else showService(values.value("type"));
  auto * bb = new QDialogButtonBox(QDialogButtonBox::Cancel); auto * ok = bb->addButton(name.isEmpty() ? T("&Connect") : T("&Save"), QDialogButtonBox::AcceptRole); ok->setObjectName("dialogOk"); ok->setDefault(true);
  outer->addWidget(bb);
  QObject::connect(bb, &QDialogButtonBox::rejected, &d, &QDialog::reject);
  QString result; bool busy = false;
  QObject::connect(bb, &QDialogButtonBox::accepted, &d, [&] {
    if (busy) return;
    const QString n = nameEdit->text().trimmed();
    const auto no = [&](const QString & t) { note(t); appMessage(&d, T("Cloud storage"), t); };
    if (name.isEmpty() && !goodName(n)) { no(T("The name can have letters, digits, spaces and - _ . + @, and begins with a letter or digit.")); nameEdit->setFocus(); return; }
    if (name.isEmpty() && taken.contains(n)) { no(T("There is a storage with this name already.")); nameEdit->setFocus(); return; }
    Json set; QStringList unset;
    if (const QString missing = form->read(set, unset); !missing.isEmpty()) { no(missing); return; }
    busy = true;
    QString e; const bool create = name.isEmpty();
    // As it is now: a storage of this name may have come from elsewhere, and a session may have renewed the access
    Json before; bool other = false;
    if (!run(&d, T("Reading the configuration\xE2\x80\xA6"), [&](const rclone::Tick & t, Waiting &) {
          const Json all = daemon->call("config/listremotes", Json::object(), t); for (const Json & x : all["remotes"].items()) other = other || u8(x.string()) == n;
          if (!create) before = daemon->call("config/get", Json::object().set("name", s8(n)), t); }, &e)) { if (!e.isEmpty()) no(e); busy = false; return; }
    if (create && other) { no(T("There is a storage with this name already.")); busy = false; return; }
    bool good = configure(&d, daemon, chosen, n, create, set, unset, &e);
    if (good)
    {
      // Does it work? A mistake is better seen here than at the first transfer.
      // (a directory that is not there yet is made with the first upload)
      QString why; bool only = false;
      if (!run(&d, T("Trying to read %1\xE2\x80\xA6", n), [&](const rclone::Tick & t, Waiting &) {
            try { daemon->call("operations/list", Json::object().set("fs", s8(n + ":")).set("remote", "").set("opt", Json::object().set("noMimeType", true).set("noModTime", true)), t); }
            catch (const rclone::Error & x) { only = x.notFound(); throw; } }, &why))
        good = appMessage(&d, T("Cloud storage"), why.isEmpty() ? T("The storage has not been tried to the end. Keep it all the same?") : T("The storage cannot be read:\n\n%1\n\nKeep it all the same?", why), QMessageBox::Yes | QMessageBox::No, only ? QMessageBox::Yes : QMessageBox::No) == QMessageBox::Yes;
    }
    else if (!e.isEmpty()) no(e);
    if (!good && !create) restore(&d, daemon, n, before);
    // Nothing half-made stays - only what was made here
    if (!good && create) run(&d, T("Saving\xE2\x80\xA6"), [&](const rclone::Tick &, Waiting &) { daemon->call("config/delete", Json::object().set("name", s8(n))); }, nullptr);
    busy = false;
    if (good) { result = n; note("configured: " + n); d.accept(); }
  });
  execDialog(d, "cloudstorage");
  return result;
}

} // namespace

void setup()
{
  // the one that comes with FreeSCP, beside its own program
  rclone::setOwnProgram(s8(QCoreApplication::applicationDirPath() + "/rclone"));
  rclone::setProgram(s8(QSettings().value("rclone/program").toString()));
}
bool available() { return !rclone::program().empty(); }

bool choose(QWidget * parent)
{
  const QString f = QFileDialog::getOpenFileName(parent, T("Select rclone"), "/usr/local/bin");
  if (f.isEmpty()) return false;
  rclone::setProgram(s8(f));
  QString error;
  rclone::Daemon::shutdown();
  if (rclone::program() != s8(f)) error = T("\"%1\" is not a program.", f);
  else if (run(parent, T("Starting rclone\xE2\x80\xA6"), [&](const rclone::Tick & tick, Waiting &) { rclone::Daemon::get(tick); }, &error)) { QSettings().setValue("rclone/program", f); return true; }
  rclone::setProgram(s8(QSettings().value("rclone/program").toString()));       // the one there was
  if (!error.isEmpty()) appMessage(parent, T("Cloud storage"), error);
  return false;
}

bool list(QWidget * parent, QList<Storage> & storages, QString * error)
{
  storages.clear();
  std::shared_ptr<rclone::Daemon> daemon; QString own; if (error == nullptr) error = &own;
  if (!ready(parent, daemon, error)) return false;
  return run(parent, T("Reading the configuration\xE2\x80\xA6"), [&](const rclone::Tick & t, Waiting &) {
    const Json names = daemon->call("config/listremotes", Json::object(), t);
    for (const Json & n : names["remotes"].items())
    {
      Storage s; s.name = u8(n.string());
      s.type = u8(daemon->call("config/get", Json::object().set("name", n), t)["type"].string());
      storages << s;
    }
  }, error);
}

QString add(QWidget * parent) { return edit(parent, QString()); }
bool change(QWidget * parent, const QString & name) { return !edit(parent, name).isEmpty(); }

bool remove(QWidget * parent, const QString & name)
{
  if (appMessage(parent, T("Cloud storage"), T("Remove the storage \"%1\" from rclone's configuration? Other programs that use rclone lose it, too. The files in it stay.", name),
                 QMessageBox::Yes | QMessageBox::No, QMessageBox::No, QMessageBox::Yes) != QMessageBox::Yes) return false;
  std::shared_ptr<rclone::Daemon> daemon; QString error;
  if (ready(parent, daemon, &error) && run(parent, T("Saving\xE2\x80\xA6"), [&](const rclone::Tick & t, Waiting &) { daemon->call("config/delete", Json::object().set("name", s8(name)), t); }, &error)) return true;
  if (!error.isEmpty()) appMessage(parent, T("Cloud storage"), error);
  return false;
}

} // namespace cloudstorage
