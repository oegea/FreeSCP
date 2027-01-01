//---------------------------------------------------------------------------
// generateurl.cpp — see generateurl.h
//
// Of WinSCP's tabs: the URL, and the script (docs/scripting.md) as a file, a command line, or a shell script, where WinSCP has batch files and
// PowerShell. The .NET assembly does not exist here. The password is never in it before it is asked for, nor remembered.
//---------------------------------------------------------------------------
#include "generateurl.h"

#include <QApplication>
#include <QCheckBox>
#include <QClipboard>
#include <QComboBox>
#include <QDialog>
#include <QDialogButtonBox>
#include <QFontDatabase>
#include <QFileInfo>
#include <QGridLayout>
#include <QGroupBox>
#include <QPlainTextEdit>
#include <QPushButton>
#include <QSettings>
#include <QTabWidget>
#include <QVBoxLayout>

#include "enginebridge.h"
#include "scriptcode.h"
#include "uicommon.h"

void showGenerateUrlDialog(QWidget * parent, const QStringList & paths, const engine::CodeTransfer * transfer)
{
  const engine::UrlParts can = engine::urlParts();
  const bool files = !paths.isEmpty();
  QDialog d(parent); d.setWindowTitle(transfer ? T("Generate transfer code") : files ? T("Generate file URL") : T("Generate session URL/code")); d.resize(640, 420);
  auto * lay = new QVBoxLayout(&d);
  auto * tabs = new QTabWidget; tabs->setObjectName("tabs"); lay->addWidget(tabs);
  QSettings st;
  auto check = [&](const QString & text, const char * name, bool possible, bool standard) {
    auto * c = new QCheckBox(text); c->setObjectName(name); c->setEnabled(possible);
    c->setChecked(possible && st.value(QString("generateUrl/") + name, standard).toBool());
    return c;
  };
  auto * url = new QWidget; auto * g = new QGridLayout(url);
  auto * user = check(T("&Username"), "userName", can.userName, true), * password = check(T("&Password"), "urlPassword", can.password, false), * hostKey = check(T("SSH &host key"), "hostKey", can.hostKey, false);
  auto * dir = check(T("Initial &directory"), "remoteDir", !files, true), * special = check(T("&WinSCP-specific"), "specific", true, false), * save = check(T("&Save extension"), "save", !files, false);
  auto * raw = check(T("&Advanced settings"), "rawSettings", can.rawSettings, false);
  password->setChecked(false);
  g->addWidget(user, 0, 0); g->addWidget(password, 0, 1); g->addWidget(hostKey, 0, 2); g->addWidget(dir, 1, 0); g->addWidget(special, 1, 1); g->addWidget(save, 1, 2); g->addWidget(raw, 2, 0);
  if (files) { dir->hide(); save->hide(); }
  if (transfer) url->setParent(&d), url->hide(); else tabs->addTab(url, "URL");
  auto * scriptPassword = new QCheckBox(T("&Password")); scriptPassword->setObjectName("scriptPassword"); scriptPassword->setEnabled(can.password);
  auto * format = new QComboBox; format->setObjectName("scriptFormat"); format->addItems({ T("Script file"), T("Command-line arguments"), T("Shell script") });
  format->setCurrentIndex(qBound(0, st.value("generateUrl/scriptFormat", 0).toInt(), 2));
  if (files) format->hide(), format->setParent(&d);
  else
  {
    auto * script = new QWidget; auto * v = new QVBoxLayout(script);
    auto * formatLabel = new QLabel(T("&Format:")); formatLabel->setBuddy(format);
    auto * row = new QHBoxLayout; row->addWidget(formatLabel); row->addWidget(format, 1); v->addLayout(row);
    v->addWidget(scriptPassword);
    auto * hint = new QLabel(T("The same with FreeSCP from a terminal or a script, without a window. Without the password it is asked for, or the script fails where nobody can answer: a private key is better there."));
    hint->setWordWrap(true); hint->setStyleSheet("color: gray;"); v->addWidget(hint); v->addStretch(1);
    tabs->addTab(script, T("Script"));
  }
  auto * box = new QGroupBox; auto * bl = new QVBoxLayout(box); lay->addWidget(box, 1);
  auto * result = new QPlainTextEdit; result->setObjectName("result"); result->setReadOnly(true); result->setFont(QFontDatabase::systemFont(QFontDatabase::FixedFont)); bl->addWidget(result);
  auto * bb = new QDialogButtonBox(QDialogButtonBox::Close); lay->addWidget(bb);
  auto * copy = bb->addButton(T("&Copy to Clipboard"), QDialogButtonBox::ActionRole); copy->setObjectName("copy");
  auto update = [&] {
    password->setEnabled(can.password && user->isChecked()); hostKey->setEnabled(can.hostKey && user->isChecked()); raw->setEnabled(can.rawSettings && user->isChecked());
    std::string error, text;
    if (transfer || tabs->currentIndex() == 1)
    {
      box->setTitle(format->currentText());
      const std::vector<std::string> commands = engine::scriptCommands(scriptPassword->isChecked(), transfer, &error);
      const QString image = qEnvironmentVariable("APPIMAGE");
      if (error.empty()) text = scriptcode::make(static_cast<scriptcode::Format>(format->currentIndex()), commands, s8(image.isEmpty() ? QCoreApplication::applicationFilePath() : image), s8(T("Execute the script using a command like:")));
    }
    else
    {
      box->setTitle("URL");
      auto on = [](QCheckBox * c) { return c->isEnabled() && c->isChecked(); };
      engine::UrlParts p; p.userName = on(user); p.password = on(password); p.hostKey = on(hostKey); p.remoteDir = on(dir); p.specific = on(special); p.save = on(save); p.rawSettings = on(raw);
      std::vector<std::string> list; for (const QString & x : paths) list.push_back(s8(x));
      text = engine::generateUrl(p, list, &error);
    }
    result->setPlainText(error.empty() ? u8(text) : u8(error)); copy->setEnabled(error.empty());
  };
  for (QCheckBox * c : { user, password, hostKey, dir, special, save, raw, scriptPassword }) QObject::connect(c, &QCheckBox::toggled, &d, update);
  QObject::connect(tabs, &QTabWidget::currentChanged, &d, update);
  QObject::connect(format, &QComboBox::currentIndexChanged, &d, update);
  QObject::connect(copy, &QPushButton::clicked, &d, [result] { QApplication::clipboard()->setText(result->toPlainText()); });
  QObject::connect(bb, &QDialogButtonBox::rejected, &d, &QDialog::reject);
  update();
  if (qEnvironmentVariable("FREESCP_URL_TAB") == "script") tabs->setCurrentIndex(1);        // scripted runs
  execDialog(d, "generateurl");
  if (!files) st.setValue("generateUrl/scriptFormat", format->currentIndex());
  if (transfer) return;
  for (QCheckBox * c : { user, hostKey, dir, special, save, raw }) if (c->isEnabled() && !c->isHidden()) st.setValue("generateUrl/" + c->objectName(), c->isChecked());     // (never the password)
}
