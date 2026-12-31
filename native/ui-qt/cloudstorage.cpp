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
#include <QCloseEvent>
#include <QApplication>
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
#include <QRadioButton>
#include <QRegularExpression>
#include <QScrollArea>
#include <QStackedWidget>
#include <QTemporaryFile>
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
// Where the assistant shows what is waited for, instead of a window of its own
struct Stage { std::function<void(const QString & text)> begin; QLabel * link = nullptr; std::function<void()> cancel; };
Stage * g_stage = nullptr;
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
  auto * own = new QLabel; own->setOpenExternalLinks(true); own->setTextFormat(Qt::RichText); own->hide();
  Stage * const stage = g_stage; QLabel * const link = stage ? stage->link : own;
  if (stage) { link->hide(); stage->begin(text); stage->cancel = [&w] { w.stop = true; }; }
  auto * bar = new QProgressBar; bar->setRange(0, 0);
  auto * bb = new QDialogButtonBox(QDialogButtonBox::Cancel);
  lay->addWidget(l); lay->addWidget(own); lay->addWidget(bar); lay->addWidget(bb);
  QObject::connect(&d, &QDialog::rejected, &d, [&] { w.stop = true; });
  QObject::connect(bb, &QDialogButtonBox::rejected, &d, &QDialog::reject);
  QTimer poll; QEventLoop loop;
  int ms = 0;
  QObject::connect(&poll, &QTimer::timeout, &loop, [&] {
    if (over) { loop.quit(); return; }
    if ((ms += 20) == 400 && !w.stop && !stage) d.show();
    std::lock_guard<std::mutex> g(w.mutex);
    if (!w.link.isEmpty() && link->isHidden()) { link->setText("<a href=\"" + w.link.toHtmlEscaped() + "\">" + T("Open the page again") + "</a>"); link->show(); }
  });
  poll.start(20); loop.exec();
  if (!over) w.stop = true;            // the application is asked to quit, which ends every loop: do not wait for a storage that does not answer
  t.join();
  if (stage) { stage->cancel = nullptr; link->hide(); }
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
    bool account = false;             // (some have a token although a password is asked for)
    for (const Json & o : p["Options"].items())
    {
      s.browser = s.browser || o["Name"].string() == "token"; account = account || (o["Required"].boolean() && o["IsPassword"].boolean());
      if (o["Hide"].integer() == 0 && o["Name"].string() != "description") s.options << readOption(o);
    }
    s.browser = s.browser && !account;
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
  void setOnly(const QStringList & names) { keep(); only_ = names; fill(); }        // empty: all
  // Passwords as they are typed; false: there is none in the form
  bool showPasswords(bool on)
  {
    bool any = false;
    for (const Option & o : service_.options) if (o.password || o.secret) if (auto * e = page_ ? page_->findChild<QLineEdit *>("cloud_" + o.name) : nullptr) { e->setEchoMode(on ? QLineEdit::Normal : QLineEdit::Password); any = true; }
    return any;
  }
  void setAdvanced(bool on) { advanced_ = on; keep(); fill(); }
  // changed values; those that were emptied; a text if something is missing
  QString read(Json & set, QStringList & unset)
  {
    keep(); set = Json::object();
    for (const Option & o : service_.options)
    {
      const QString was = stored_.value(o.name);
      if (o.required && !o.advanced && isFor(o.provider, provider()) && typed_.value(o.name, stored_.value(o.name, o.value)).isEmpty()) return T("Please enter: %1", label(o.name));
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
  Service service_; QMap<QString, QString> stored_, typed_; bool advanced_ = false; QStringList only_;
  QVBoxLayout * lay_; QWidget * page_ = nullptr;
  QMap<QString, std::function<QString()>> fields_;

  QString label(const QString & name) const
  {
    // What people know by another name than rclone's
    static const QMap<QString, const char *> known = {
      { "user", TN("User name") }, { "username", TN("User name") }, { "email", TN("E-mail address") }, { "apple_id", TN("Apple ID") }, { "pass", TN("Password") }, { "password", TN("Password") },
      { "2fa", TN("Verification code, if you use one") }, { "host", TN("Server") }, { "domain", TN("Domain, if there is one") }, { "client_id", TN("Client ID") }, { "client_secret", TN("Client secret") },
      { "remote", TN("Storage and directory (name:directory)") } };
    if (!only_.isEmpty() && service_.type == "b2") return name == "account" ? T("Key ID") : T("Application key");
    if (!only_.isEmpty() && service_.type == "azureblob") return name == "account" ? T("Storage account") : T("Access key");
    return only_.isEmpty() || !known.contains(name) ? raw(name) : T(known[name]);
  }
  static QString raw(const QString & name) { QString l = name; l.replace('_', ' '); return l.left(1).toUpper() + l.mid(1); }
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
      if (only_.isEmpty() ? o.advanced && !advanced_ : !only_.contains(o.name)) continue;
      if (!isFor(o.provider, provider()) || fields_.contains(o.name)) continue;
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
      if (o.yesNo) form->addRow(QString(), w); else { auto * l = new QLabel(label(o.name) + (o.required && only_.isEmpty() ? " *" : only_.isEmpty() ? "" : ":")); l->setBuddy(w); form->addRow(l, w); }
      if (const QString first = o.help.section('\n', 0, 0); !first.isEmpty() && (only_.isEmpty() || label(o.name) == raw(o.name)))
      { auto * h = new QLabel(first); h->setTextFormat(Qt::PlainText); h->setWordWrap(true); h->setStyleSheet("color: gray; font-size: 11px;"); form->addRow(QString(), h); }
    }
  }
};

// Google's part, step by step: rclone's guide is long, and in English
QString link(const char * address, const QString & text) { return "<a href=\"" + QString(address) + "\">" + text.toHtmlEscaped() + "</a>"; }
QString googleSteps()
{
  const QStringList steps = {
    T("Open %1 and sign in with any Google account. Create a project if you have none; its name does not matter.", link("https://console.cloud.google.com/projectcreate", "Google Cloud")),
    T("Open %1 and press Enable.", link("https://console.cloud.google.com/apis/library/drive.googleapis.com", "Google Drive API")),
    T("Open %1 and press Get started: any name for the application, your e-mail address, and External as the audience.", link("https://console.cloud.google.com/auth/overview", T("the consent screen"))),
    T("Open %1 and press Publish app. Otherwise the access ends after seven days.", link("https://console.cloud.google.com/auth/audience", T("the audience"))),
    T("Open %1, choose Desktop app and press Create.", link("https://console.cloud.google.com/auth/clients/create", T("a new client"))),
    T("Copy the client ID and the client secret into the two fields here, and go on."),
    T("Your browser opens. Google warns that the application is not verified: it is your own, so choose Advanced and go on."),
  };
  QString html = "<ol>"; for (const QString & s : steps) html += "<li style=\"margin-bottom: 8px\">" + s + "</li>";
  return html + "</ol>";
}
void googleGuide(QWidget * parent)
{
  QDialog d(parent); d.setWindowTitle(T("A client ID for Google Drive")); d.setMinimumWidth(520);
  auto * lay = new QVBoxLayout(&d);
  auto * intro = new QLabel(T("Google wants to know which application reaches your files, and gives everybody an identifier for that. It is free, takes a few minutes and is needed once.")); intro->setWordWrap(true); lay->addWidget(intro);
  auto * l = new QLabel(googleSteps()); l->setObjectName("googleSteps"); l->setTextFormat(Qt::RichText); l->setWordWrap(true); l->setOpenExternalLinks(true); l->setTextInteractionFlags(Qt::TextBrowserInteraction); lay->addWidget(l);
  auto * more = new QLabel(link(kGoogleGuide, T("The same in more detail, on rclone's page (in English)"))); more->setTextFormat(Qt::RichText); more->setOpenExternalLinks(true); lay->addWidget(more);
  auto * bb = new QDialogButtonBox(QDialogButtonBox::Close); lay->addWidget(bb); QObject::connect(bb, &QDialogButtonBox::rejected, &d, &QDialog::reject);
  execDialog(d, "googleguide");
}

// A question of rclone on the way ("Use web browser to automatically authenticate?")
bool ask(QWidget * parent, const Service & s, const Option & o, const QString & said, bool simple, QString & answer)
{
  // The assistant: what rclone proposes, unless that did not work or there is something to choose
  if (simple && said.isEmpty() && o.name == "config_shared_client_id") { answer = "true"; return true; }        // (chosen before)
  if (simple && said.isEmpty() && !o.password && !o.value.isEmpty()) { answer = o.value; return true; }
  if (simple && said.isEmpty() && o.fixed && o.examples.size() == 1) { answer = o.examples[0].first; return true; }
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

// What the browser shows at the end, instead of rclone's "All done. Please go back to rclone." (A Go template, filled in by rclone.)
QByteArray lastPage()
{
  const auto h = [](const QString & s) { return s.toHtmlEscaped().replace("{{", "").toUtf8(); };
  return "<!DOCTYPE html><html><head><meta charset=\"utf-8\"><meta name=\"viewport\" content=\"width=device-width\"><title>FreeSCP</title><style>"
    "body{font-family:-apple-system,system-ui,sans-serif;background:#f4f6f8;color:#222;display:flex;min-height:90vh;align-items:center;justify-content:center;text-align:center}"
    "main{background:#fff;border-radius:14px;padding:44px 56px;box-shadow:0 2px 18px rgba(0,0,0,.09);max-width:430px}"
    ".i{font-size:52px;line-height:1}.y{color:#2e9e4f}.n{color:#b00020}h1{font-size:23px;margin:16px 0 8px}p{color:#555;margin:0}"
    "@media(prefers-color-scheme:dark){body{background:#1c1e21;color:#eee}main{background:#2a2d31}p{color:#bbb}}</style></head><body><main>"
    "{{ if .OK }}<div class=\"i y\">&#10003;</div><h1>" + h(T("You are signed in")) + "</h1><p>" + h(T("You can close this page and go back to FreeSCP.")) + "</p>"
    "{{ else }}<div class=\"i n\">&#10007;</div><h1>" + h(T("That did not work")) + "</h1><p>{{ .Name }} {{ .Description }}</p><p>" + h(T("Close this page and try again in FreeSCP.")) + "</p>{{ end }}"
    // (the address has a code in it, which has been used already: not to be left in sight, nor in the history)
    "</main><script>history.replaceState(null,'','/');</script></body></html>";
}

// Gives rclone the settings and answers what it wants to know, up to a storage that can be read.
bool configure(QWidget * parent, const std::shared_ptr<rclone::Daemon> & daemon, const Service & s, const QString & name, bool create, bool simple, const Json & values, const QStringList & unset, QString * error)
{
  Json rq = Json::object().set("name", s8(name)).set("parameters", values).set("opt", Json::object().set("nonInteractive", true).set("obscure", true));
  if (create) rq.set("type", s8(s.type));
  std::string command = create ? "config/create" : "config/update";
  // The page is given as a file, with every step (what begins with "config_" counts for one only, and is not stored)
  QTemporaryFile page; Json more = Json::object();
  if (s.browser && page.open() && page.write(lastPage()) > 0 && page.flush())
  {
    more.set("config_template_file", s8(page.fileName()));
    rq.set("parameters", Json(values).set("config_template_file", s8(page.fileName())));
  }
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
    if (!r["Option"].isNull() && !ask(parent, s, o, u8(r["Error"].string()), simple, answer)) { error->clear(); return false; }
    command = "config/update";
    rq = Json::object().set("name", s8(name)).set("parameters", more)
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

// The settings of a storage there is, all of them
QString edit(QWidget * parent, const QString & name)
{
  std::shared_ptr<rclone::Daemon> daemon; QString error;
  const auto failed = [&](const QString & e) { if (!e.isEmpty()) { note(e); appMessage(parent, T("Cloud storage"), e); } return QString(); };
  if (!ready(parent, daemon, &error)) return failed(error);
  Json services, stored;
  if (!run(parent, T("Reading the configuration\xE2\x80\xA6"), [&](const rclone::Tick & t, Waiting &) {
        services = daemon->call("config/providers", Json::object(), t);
        stored = daemon->call("config/get", Json::object().set("name", s8(name)), t); }, &error)) return failed(error);
  QList<Service> all = readServices(services);
  QMap<QString, QString> values;
  for (const auto & m : stored.members()) values[u8(m.first)] = m.second.type() == Json::String ? u8(m.second.string()) : u8(m.second.dump());
  for (int i = all.size(); i-- > 0;) if (all[i].type != values.value("type")) all.removeAt(i);
  if (all.isEmpty()) return failed(T("rclone does not know this type of storage: %1", values.value("type")));

  QDialog d(parent); d.setWindowTitle(T("Cloud storage %1", name)); d.resize(560, 520);
  auto * outer = new QVBoxLayout(&d);
  auto * right = new QVBoxLayout; outer->addLayout(right, 1);
  auto * form = new Form; auto * scroll = new QScrollArea; scroll->setWidgetResizable(true); scroll->setFrameShape(QFrame::NoFrame); scroll->setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
  auto * holder = new QWidget; auto * hl = new QVBoxLayout(holder); hl->addWidget(form); hl->addStretch(1); scroll->setWidget(holder);
  right->addWidget(scroll, 1);
  auto * advanced = new QCheckBox(T("Show &advanced settings")); advanced->setObjectName("cloudAdvanced"); right->addWidget(advanced);
  QObject::connect(advanced, &QCheckBox::toggled, &d, [&](bool on) { form->setAdvanced(on); });
  const Service chosen = all.first();
  form->load(chosen, values);
  auto * bb = new QDialogButtonBox(QDialogButtonBox::Cancel); auto * ok = bb->addButton(T("&Save"), QDialogButtonBox::AcceptRole); ok->setObjectName("dialogOk"); ok->setDefault(true);
  outer->addWidget(bb);
  QObject::connect(bb, &QDialogButtonBox::rejected, &d, &QDialog::reject);
  QString result; bool busy = false;
  QObject::connect(bb, &QDialogButtonBox::accepted, &d, [&] {
    if (busy) return;
    const QString n = name;
    const auto no = [&](const QString & t) { note(t); appMessage(&d, T("Cloud storage"), t); };
    Json set; QStringList unset;
    if (const QString missing = form->read(set, unset); !missing.isEmpty()) { no(missing); return; }
    busy = true;
    QString e;
    // As it is now: a session may have renewed the access
    Json before;
    if (!run(&d, T("Reading the configuration\xE2\x80\xA6"), [&](const rclone::Tick & t, Waiting &) {
          before = daemon->call("config/get", Json::object().set("name", s8(n)), t); }, &e)) { if (!e.isEmpty()) no(e); busy = false; return; }
    bool good = configure(&d, daemon, chosen, n, false, false, set, unset, &e);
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
    if (!good) restore(&d, daemon, n, before);
    busy = false;
    if (good) { result = n; note("configured: " + n); d.accept(); }
  });
  execDialog(d, "cloudstorage");
  return result;
}

//--- the assistant for a new one ---
// What the services most people look for are called, and what is to be known about them before one begins
struct Known { const char * type, * name, * what; QStringList fields; };      // name "": what it does is its name
const QList<Known> & knownServices()
{
  static const QList<Known> all = {
    { "onedrive", "OneDrive", TN("Sign in with the browser"), {} },
    { "dropbox", "Dropbox", TN("Sign in with the browser"), {} },
    { "drive", "Google Drive", TN("Google asks for some steps first"), { "client_id", "client_secret" } },
    { "iclouddrive", "iCloud Drive", TN("Apple ID and password, then a code"), { "apple_id", "password" } },
    { "pcloud", "pCloud", TN("Sign in with the browser"), {} },
    { "box", "Box", TN("Sign in with the browser"), {} },
    { "mega", "MEGA", TN("User name and password"), { "user", "pass", "2fa" } },
    { "protondrive", "Proton Drive", TN("User name and password"), { "username", "password", "2fa" } },
    { "smb", "Windows / SMB", TN("A shared folder in your network"), { "host", "user", "pass", "domain" } },
    { "b2", "Backblaze B2", TN("Key ID and application key"), { "account", "key" } },
    { "azureblob", "Azure Blob Storage", TN("Storage account and key"), { "account", "key" } },
    { "crypt", "", TN("Encrypt the files in another storage"), { "remote", "password" } },
    { "google photos", "Google Photos", TN("Only photos that were uploaded with this program"), { "client_id", "client_secret" } },
    { "google cloud storage", "Google Cloud Storage", TN("Google asks for some steps first"), { "client_id", "client_secret", "project_number" } },
  };
  return all;
}
const Known * knownService(const QString & type) { for (const Known & k : knownServices()) if (type == k.type) return &k; return nullptr; }
// Google's own services want an identifier of the user's
bool wantsClientId(const QString & type) { return type == "drive" || type == "google photos" || type == "google cloud storage"; }

struct WizardDialog : QDialog
{
  using QDialog::QDialog;
  std::function<bool()> mayClose;
  bool closing = false;                // the window itself, or the application: not only what it is doing
  void reject() override { if (!mayClose || mayClose()) QDialog::reject(); }
protected:
  void closeEvent(QCloseEvent * ev) override { closing = true; QDialog::closeEvent(ev); }
};

Added wizard(QWidget * parent)
{
  Added result;
  std::shared_ptr<rclone::Daemon> daemon; QString error;
  if (!ready(parent, daemon, &error)) { if (!error.isEmpty()) { note(error); appMessage(parent, T("Cloud storage"), error); } return result; }
  Json answer;
  if (!run(parent, T("Reading the configuration\xE2\x80\xA6"), [&](const rclone::Tick & t, Waiting &) { answer = daemon->call("config/providers", Json::object(), t); }, &error))
  { if (!error.isEmpty()) appMessage(parent, T("Cloud storage"), error); return result; }
  const QList<Service> all = readServices(answer);
  if (all.isEmpty()) return result;

  WizardDialog d(parent); d.setWindowTitle(T("New cloud storage")); d.resize(580, 610);
  auto * outer = new QVBoxLayout(&d);
  auto * title = new QLabel; { QFont f = title->font(); f.setBold(true); f.setPointSizeF(f.pointSizeF() * 1.25); title->setFont(f); } title->setTextFormat(Qt::PlainText); title->setWordWrap(true);
  auto * pages = new QStackedWidget; outer->addWidget(title); outer->addWidget(pages, 1);
  auto text = [](const QString & t = QString()) { auto * l = new QLabel(t); l->setWordWrap(true); l->setTextFormat(Qt::PlainText); return l; };

  // 1: which one
  auto * first = new QWidget; auto * firstLay = new QVBoxLayout(first); firstLay->setContentsMargins(0, 6, 0, 0); pages->addWidget(first);
  auto * find = new QLineEdit; find->setPlaceholderText(T("Search")); find->setObjectName("cloudFind"); find->setClearButtonEnabled(true); firstLay->addWidget(find);
  auto * list = new QListWidget; list->setObjectName("cloudServices"); list->setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff); list->setTextElideMode(Qt::ElideRight); firstLay->addWidget(list, 1);
  auto * nothing = text(T("Nothing with this name. Services come and go: what is not here cannot be reached with this version.")); nothing->hide(); firstLay->addWidget(nothing);
  auto * next = new QPushButton; next->setObjectName("dialogOk"); next->setDefault(true);
  auto fillList = [&] {
    list->clear();
    const QString want = find->text().trimmed();
    int best = -1;                     // a name that begins with it, before one that only has it in it ("box", Dropbox)
    const auto added = [&](const QString & name) { if (best < 0 && !want.isEmpty() && name.startsWith(want, Qt::CaseInsensitive)) best = list->count() - 1; };
    for (const Known & k : knownServices())
      for (const Service & s : all)
        if (s.type == k.type && (QString(k.name) + " " + T(k.what) + " " + s.description + " " + s.type).contains(want, Qt::CaseInsensitive))
        { auto * i = new QListWidgetItem(*k.name ? QString(k.name) + "  \xE2\x80\x93  " + T(k.what) : T(k.what), list); i->setData(Qt::UserRole, s.type); i->setSizeHint(QSize(0, 28)); added(k.name); }
    bool others = false;
    for (const Service & s : all)
    {
      if (knownService(s.type) || !(s.description + " " + s.type).contains(want, Qt::CaseInsensitive)) continue;
      if (!others && list->count() > 0) { auto * h = new QListWidgetItem(T("Others"), list); h->setFlags(Qt::NoItemFlags); QFont f = h->font(); f.setBold(true); h->setFont(f); }
      others = true;
      auto * i = new QListWidgetItem(s.description, list); i->setData(Qt::UserRole, s.type); i->setToolTip(plainTip(s.description)); added(s.description); if (best < 0 && s.type.compare(want, Qt::CaseInsensitive) == 0) best = list->count() - 1;
    }
    if (list->count() > 0) list->setCurrentRow(qMax(0, best));
    nothing->setVisible(list->count() == 0); next->setEnabled(list->count() > 0);
  };

  // 2: what it needs
  auto * second = new QWidget; auto * secondLay = new QVBoxLayout(second); secondLay->setContentsMargins(0, 0, 0, 0);
  auto * scroll = new QScrollArea; scroll->setWidgetResizable(true); scroll->setFrameShape(QFrame::NoFrame); scroll->setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff); scroll->setWidget(second); pages->addWidget(scroll);
  auto * problem = text(); problem->setObjectName("cloudProblem"); problem->setStyleSheet("color: #b00020;"); secondLay->addWidget(problem);
  auto * intro = text(); intro->setObjectName("cloudIntro"); secondLay->addWidget(intro);
  auto * withId = new QRadioButton(T("With a client ID of my own (recommended)")); withId->setObjectName("cloudOwnId"); withId->setChecked(true); secondLay->addWidget(withId);
  auto * steps = new QLabel(googleSteps()); steps->setTextFormat(Qt::RichText); steps->setWordWrap(true); steps->setOpenExternalLinks(true); steps->setTextInteractionFlags(Qt::TextBrowserInteraction); secondLay->addWidget(steps);
  auto * form = new Form; secondLay->addWidget(form);
  auto * without = new QRadioButton(T("Without one, only to try")); without->setObjectName("cloudShared"); secondLay->addWidget(without);
  auto * withoutText = text(T("Nothing to prepare, but Google is switching this off during 2026: it may not work any more, or stop from one day to the next.")); withoutText->setStyleSheet("color: gray;"); withoutText->setIndent(20); secondLay->addWidget(withoutText);
  auto * reveal = new QCheckBox(T("Show what I &type")); reveal->setObjectName("cloudReveal"); secondLay->addWidget(reveal);
  secondLay->addSpacing(10);
  auto * nameLabel = new QLabel(T("&Name for it:")); auto * nameEdit = new QLineEdit; nameEdit->setObjectName("cloudName"); nameLabel->setBuddy(nameEdit);
  auto * nameRow = new QHBoxLayout; nameRow->addWidget(nameLabel); nameRow->addWidget(nameEdit, 1); secondLay->addLayout(nameRow);
  auto * everything = new QCheckBox(T("Show &all settings (for experts, in English)")); everything->setObjectName("cloudAdvanced"); secondLay->addWidget(everything);
  secondLay->addStretch(1);

  // 3: it is done
  auto * third = new QWidget; auto * thirdLay = new QVBoxLayout(third); pages->addWidget(third);
  auto * doing = text(); doing->setObjectName("cloudDoing"); auto * link = new QLabel; link->setOpenExternalLinks(true); link->setTextFormat(Qt::RichText); link->hide(); auto * bar = new QProgressBar; bar->setRange(0, 0);
  thirdLay->addStretch(1); thirdLay->addWidget(doing); thirdLay->addWidget(link); thirdLay->addWidget(bar); thirdLay->addStretch(2);

  // 4: and works
  auto * fourth = new QWidget; auto * fourthLay = new QVBoxLayout(fourth); pages->addWidget(fourth);
  auto * done = text(); done->setObjectName("cloudDone");
  auto * openNow = new QCheckBox(T("&Open it now")); openNow->setObjectName("cloudOpen"); openNow->setChecked(true);
  auto * saveSite = new QCheckBox(T("&Keep it in the list of sites")); saveSite->setObjectName("cloudSave"); saveSite->setChecked(true);
  fourthLay->addStretch(1); fourthLay->addWidget(done); fourthLay->addSpacing(12); fourthLay->addWidget(openNow); fourthLay->addWidget(saveSite); fourthLay->addStretch(2);

  auto * buttons = new QHBoxLayout; outer->addLayout(buttons);
  auto * cancel = new QPushButton(T("Cancel")); auto * back = new QPushButton(T("&Back")); back->setObjectName("cloudBack");
  cancel->setAutoDefault(false); back->setAutoDefault(false);
  buttons->addWidget(cancel); buttons->addStretch(1); buttons->addWidget(back); buttons->addWidget(next);

  Service chosen; QString made; bool busy = false;
  auto niceName = [&] {
    const Known * k = knownService(chosen.type);
    return k ? *k->name ? QString(k->name) : T(k->what) : chosen.description.section(" (", 0, 0).section(" including ", 0, 0).section(", ", 0, 0).section(" - ", 0, 0); };
  auto syncDetails = [&] {
    const bool expert = everything->isChecked(), google = wantsClientId(chosen.type), own = !google || withId->isChecked();
    const Known * k = knownService(chosen.type);
    QStringList only;
    if (!expert)
    {
      if (k) only = k->fields;
      else if (!chosen.browser) for (const Option & o : chosen.options) { if (!o.advanced && !only.contains(o.name)) only << o.name; }
      else for (const Option & o : chosen.options) if (o.required && o.value.isEmpty()) only << o.name;
      // (never something that has to be there and cannot be seen)
      for (const Option & o : chosen.options) if (o.required && !o.advanced && o.value.isEmpty() && o.provider.isEmpty() && !only.contains(o.name)) only << o.name;
      if (!own) only.clear();
      if (only.isEmpty()) only << "-";                         // (none: an empty list means all)
    }
    form->setAdvanced(expert); form->setOnly(only);
    for (QWidget * w : { (QWidget *)withId, (QWidget *)without, (QWidget *)withoutText }) w->setVisible(google);
    steps->setVisible(google && own);
    form->setVisible(expert || only != QStringList("-"));
    reveal->setVisible(form->showPasswords(reveal->isChecked()));
    next->setText(chosen.browser ? T("&Sign In") : T("&Connect"));
  };
  auto show = [&](int page) {
    pages->setCurrentIndex(page);
    back->setVisible(page == 1); cancel->setVisible(page != 3); next->setVisible(page != 2);
    if (page == 0) { title->setText(T("Where are your files?")); next->setText(T("&Continue")); find->setFocus(); }
    if (page == 1) { title->setText(niceName()); syncDetails(); }
    if (page == 3) { title->setText(T("%1 is connected", made)); next->setText(T("&Finish")); next->setFocus(); }
    mnemonics::resolve(&d);
  };
  QObject::connect(withId, &QRadioButton::toggled, &d, [&] { syncDetails(); });
  QObject::connect(reveal, &QCheckBox::toggled, &d, [&](bool on) { form->showPasswords(on); });
  QObject::connect(everything, &QCheckBox::toggled, &d, [&] { syncDetails(); });
  auto choose = [&] {
    QListWidgetItem * i = list->currentItem();
    if (i == nullptr || i->data(Qt::UserRole).toString().isEmpty()) return;
    const QString type = i->data(Qt::UserRole).toString();
    if (type != chosen.type)
    {
      for (const Service & s : all) if (s.type == type) chosen = s;
      // On top of another storage: those there are, to choose from
      try
      {
        const Json names = daemon->call("config/listremotes", Json::object());
        for (Option & o : chosen.options)
          if (o.name == "remote" && !o.advanced && o.examples.isEmpty()) for (const Json & n : names["remotes"].items()) { o.examples << std::make_pair(u8(n.string()) + ":" + (chosen.type == "crypt" ? T("encrypted") : QString()), QString()); o.exampleFor << QString(); }
      }
      catch (const rclone::Error &) {}
      form->setOnly({ "-" }); form->load(chosen, {}); everything->setChecked(false); reveal->setChecked(false); withId->setChecked(true); nameEdit->clear(); nameEdit->setModified(false);
      static const QMap<QString, const char *> ours = { { "sftp", "SFTP" }, { "ftp", "FTP" }, { "webdav", "WebDAV" }, { "s3", TN("Amazon S3") } };
      intro->setText(ours.contains(type) ? T("FreeSCP can do this by itself, with more of its features: close this window and choose the protocol %1.", T(ours[type]))
        : type == "crypt" ? T("Files are encrypted before they leave this computer. Choose a storage you have set up, and a directory in it. Without the password nobody can read the files again, not even you: write it down.")
        : type == "google photos" ? T("Google only shows a program the photos that were uploaded with it. The ones you have already will not be there. For everything else there is Google Drive.")
        : wantsClientId(type) ? T("Google wants to know which program reaches your files. For that it gives you an identifier: free, and needed once.")
        : type == "iclouddrive" ? T("Apple sends a code to your devices afterwards, which is asked for here. An account with Advanced Data Protection may not let other programs in.")
        : chosen.browser ? T("Your browser opens in the next step. Sign in there as always and allow the access. FreeSCP does not get to see your password.")
        : std::any_of(chosen.options.begin(), chosen.options.end(), [](const Option & o) { return o.password && !o.advanced; }) ? T("The password is kept in rclone's configuration on this computer.") : QString());
      intro->setVisible(!intro->text().isEmpty());
    }
    problem->clear(); problem->hide();
    if (!nameEdit->isModified())
    {
      QStringList taken; QString base = niceName().remove('/').simplified(); if (!goodName(base) || base.size() > 28) base = chosen.type;
      try { const Json names = daemon->call("config/listremotes", Json::object()); for (const Json & n : names["remotes"].items()) taken << u8(n.string()); } catch (const rclone::Error &) {}
      QString n = base; for (int k = 2; taken.contains(n); ++k) n = base + " " + QString::number(k);
      nameEdit->setText(n);
    }
    show(1);
  };
  auto connectIt = [&] {
    const auto no = [&](const QString & t) { note(t); problem->setText(t); problem->show(); show(1); scroll->ensureWidgetVisible(problem); };
    const QString n = nameEdit->text().trimmed();
    if (!goodName(n)) { no(T("The name can have letters, digits, spaces and - _ . + @, and begins with a letter or digit.")); nameEdit->setFocus(); return; }
    Json set; QStringList unset;
    if (const QString missing = form->read(set, unset); !missing.isEmpty()) { no(missing); return; }
    const bool google = wantsClientId(chosen.type), shared = google && without->isChecked();
    if (google && !shared && !everything->isChecked() && (form->value("client_id").isEmpty() || form->value("client_secret").isEmpty()))
    { no(T("Enter the client ID and the client secret that Google gives you, or choose to try it without them.")); return; }
    if (shared) { Json rest = Json::object(); for (const auto & m : set.members()) if (m.first != "client_id" && m.first != "client_secret") rest.set(m.first, m.second); set = rest; }
    busy = true; show(2);
    Stage stage; stage.link = link; stage.begin = [&](const QString & t) { doing->setText(t); };
    g_stage = &stage;
    const auto stop = QObject::connect(cancel, &QPushButton::clicked, &d, [&] { doing->setText(T("Cancelling\xE2\x80\xA6")); if (stage.cancel) stage.cancel(); });
    QString e; bool good = false, other = false, mine = false; int found = 0;
    if (run(&d, T("Reading the configuration\xE2\x80\xA6"), [&](const rclone::Tick & t, Waiting &) {
          const Json names = daemon->call("config/listremotes", Json::object(), t); for (const Json & x : names["remotes"].items()) other = other || u8(x.string()) == n; }, &e))
    {
      if (other) e = T("There is a storage with this name already.");
      else
      {
        mine = true;
        good = configure(&d, daemon, chosen, n, true, !everything->isChecked(), set, unset, &e);
        if (good)
        {
          // Does it work? A mistake is better seen here than at the first transfer.
          bool only = false; Json top;
          good = run(&d, T("Looking into %1\xE2\x80\xA6", n), [&](const rclone::Tick & t, Waiting &) {
            try { top = daemon->call("operations/list", Json::object().set("fs", s8(n + ":")).set("remote", "").set("opt", Json::object().set("noMimeType", true).set("noModTime", true)), t); }
            catch (const rclone::Error & x) { only = x.notFound(); if (!only) throw; } }, &e);         // (a directory that is not there is made with the first upload)
          found = int(top["list"].items().size());
        }
      }
    }
    // Nothing half-made stays - only what was made here
    if (!good && mine) run(&d, T("Saving\xE2\x80\xA6"), [&](const rclone::Tick &, Waiting &) { daemon->call("config/delete", Json::object().set("name", s8(n))); }, nullptr);
    QObject::disconnect(stop); g_stage = nullptr; busy = false;
    if (!good) { if (e.isEmpty()) { problem->hide(); show(1); } else no(other ? e : T("That did not work. %1 says: %2", niceName(), e)); return; }
    made = n; note("configured: " + n);
    d.raise(); d.activateWindow(); QApplication::alert(&d);         // (the browser is in front)
    done->setText(found == 0 ? T("It can be read. There is nothing in it yet.") : T("It can be read: %1 files and folders at the top.", found));
    show(3);
  };
  QObject::connect(find, &QLineEdit::textChanged, &d, fillList); fillList();
  QObject::connect(list, &QListWidget::itemDoubleClicked, &d, [&] { choose(); });
  QObject::connect(back, &QPushButton::clicked, &d, [&] { show(0); });
  QObject::connect(cancel, &QPushButton::clicked, &d, [&] { if (!busy) d.reject(); });
  QObject::connect(next, &QPushButton::clicked, &d, [&] { const int p = pages->currentIndex(); if (busy) return; if (p == 0) choose(); else if (p == 1) connectIt(); else d.accept(); });
  // Escape, while it is busy, only stops that
  d.mayClose = [&] { if (busy) { if (g_stage && g_stage->cancel) g_stage->cancel(); return d.closing; } return true; };
  show(0);
  // (test runs: Cancel is pressed that long after it has begun to wait)
  if (const int ms = uiScripted() ? qEnvironmentVariableIntValue("FREESCP_CLOUD_CANCEL") : 0; ms > 0) QTimer::singleShot(ms, &d, [&] { cancel->click(); });
  const int rc = execDialog(d, "cloudwizard");
  if (made.isEmpty()) return result;
  result.name = made; result.open = rc == QDialog::Accepted && openNow->isChecked(); result.save = saveSite->isChecked();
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
  return !f.isEmpty() && use(parent, f);
}

bool use(QWidget * parent, const QString & f)
{
  auto before = [] { rclone::setProgram(s8(QSettings().value("rclone/program").toString())); };
  rclone::setProgram(s8(f));
  const bool program = rclone::program() == s8(f);
  before();
  if (!program) { appMessage(parent, T("Cloud storage"), T("\"%1\" is not a program.", f)); return false; }
  // The one that is running ends, and with it what it is doing
  if (const int n = engine::cloudTransfers(); n > 0
      && appWarning(parent, T("Cloud storage"), T("%1 transfer(s) with cloud storages have not finished yet. They are interrupted if another rclone is used now.\n\nDo you want to interrupt them?", n),
                    QMessageBox::Yes | QMessageBox::No, QMessageBox::No, qEnvironmentVariableIsEmpty("FREESCP_CLOUD_INTERRUPT") ? QMessageBox::No : QMessageBox::Yes) != QMessageBox::Yes) return false;
  rclone::setProgram(s8(f));
  QString error;
  rclone::Daemon::shutdown();
  if (run(parent, T("Starting rclone\xE2\x80\xA6"), [&](const rclone::Tick & tick, Waiting &) { rclone::Daemon::get(tick); }, &error)) { QSettings().setValue("rclone/program", f); return true; }
  before();                                                                     // the one there was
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

Added add(QWidget * parent) { return wizard(parent); }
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
