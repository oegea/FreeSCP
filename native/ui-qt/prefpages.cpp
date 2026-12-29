//---------------------------------------------------------------------------
// prefpages.cpp - see prefpages.h.
//---------------------------------------------------------------------------
#include "prefpages.h"

#include <QButtonGroup>
#include <QCheckBox>
#include <QComboBox>
#include <QCoreApplication>
#include <QDialog>
#include <QFileDialog>
#include <QGridLayout>
#include <QGroupBox>
#include <QHBoxLayout>
#include <QLabel>
#include <QLineEdit>
#include <QPushButton>
#include <QRadioButton>
#include <QSettings>
#include <QSpinBox>
#include <QTimer>
#include <QVBoxLayout>

#include "preferences.h"
#include "uicommon.h"

namespace preferences {

qint64 parseSize(const QString & text)
{
  QString t = text.trimmed().toUpper();
  qint64 unit = 1;
  if (t.endsWith('B')) t.chop(1);
  if (t.endsWith('K')) unit = 1024; else if (t.endsWith('M')) unit = 1024 * 1024; else if (t.endsWith('G')) unit = 1024 * 1024 * 1024;
  if (unit > 1) t.chop(1);
  bool ok = false; const qint64 n = t.trimmed().toLongLong(&ok);
  return (ok && n > 0 && n <= (Q_INT64_C(1) << 50) / unit) ? n * unit : -1;
}

QString sizeText(qint64 bytes)
{
  for (const auto & u : { std::make_pair(30, "G"), std::make_pair(20, "M"), std::make_pair(10, "K") })
    if (bytes > 0 && bytes % (Q_INT64_C(1) << u.first) == 0) return QString::number(bytes >> u.first) + u.second;
  return QString::number(bytes);
}

//--- Logging ---------------------------------------------------------------
void loadLogging(QSettings & s)
{
  engine::LogSettings l;
  l.enabled = s.value("logging/enabled", false).toBool();
  l.level = qBound(-1, s.value("logging/level", 0).toInt(), 2);
  l.file = s8(s.value("logging/file", u8(engine::defaultLogFile(false))).toString());
  l.append = s.value("logging/append", true).toBool();
  l.sensitive = s.value("logging/sensitive", false).toBool();
  l.maxSize = qMax(Q_INT64_C(0), s.value("logging/maxSize", 0).toLongLong());
  l.maxCount = qBound(0, s.value("logging/maxCount", 0).toInt(), 999);
  l.xml = s.value("logging/xml", false).toBool();
  l.xmlFile = s8(s.value("logging/xmlFile", u8(engine::defaultLogFile(true))).toString());
  gLogging = l;
}

void applyLogging()
{
  if (!engine::setLogging(gLogging)) QTimer::singleShot(200, QCoreApplication::instance(), [] { applyLogging(); });
}

PrefPage loggingPage(QDialog * dialog)
{
  auto * page = new QWidget; auto * lay = new QVBoxLayout(page);
  const engine::LogSettings & l = gLogging;
  const QString patterns = "Patterns:\n!Y !M !D \xE2\x80\x94 year, month and day\n!T \xE2\x80\x94 time\n!P \xE2\x80\x94 process ID\n"
                           "!@ \xE2\x80\x94 host name\n!S \xE2\x80\x94 session name\n!! \xE2\x80\x94 an exclamation mark\n%NAME% \xE2\x80\x94 an environment variable";
  auto pathRow = [=](QLineEdit * edit, const QString & what) {
    auto * row = new QHBoxLayout; auto * browse = new QPushButton("B&rowse\xE2\x80\xA6"); browse->setAutoDefault(false);
    edit->setToolTip(patterns);
    row->addWidget(edit, 1); row->addWidget(browse);
    QObject::connect(browse, &QPushButton::clicked, dialog, [=] {
      const QString now = edit->text().contains('/') ? edit->text().section('/', 0, -2) : u8(engine::logDirectory());
      const QString f = QFileDialog::getSaveFileName(dialog, what, now, QString(), nullptr, QFileDialog::DontConfirmOverwrite);
      if (!f.isEmpty()) edit->setText(f);
    });
    QObject::connect(edit, &QLineEdit::textChanged, browse, [=] { browse->setEnabled(edit->isEnabled()); });
    return std::make_pair(row, browse);
  };
  auto hint = [=] { auto * h = new QLabel("Patterns such as !S (session), !Y !M !D (date) and !T (time) can be used."); h->setToolTip(patterns); h->setWordWrap(true); h->setForegroundRole(QPalette::PlaceholderText); return h; };

  auto * box = new QGroupBox("Session log"); auto * g = new QGridLayout(box);
  auto * on = new QCheckBox("Enable &session logging on level:"); on->setObjectName("logEnabled"); on->setChecked(l.enabled);
  auto * level = new QComboBox; level->setObjectName("logLevel"); level->addItems({ "Reduced", "Normal", "Debug 1", "Debug 2" }); level->setCurrentIndex(l.level + 1);
  auto * file = new QLineEdit(u8(l.file)); file->setObjectName("logFile");
  auto * fileLabel = new QLabel("&Log path:"); fileLabel->setBuddy(file);
  const auto fileRow = pathRow(file, "Select file for session log.");
  auto * append = new QRadioButton("Appe&nd"); append->setObjectName("logAppend");
  auto * overwrite = new QRadioButton("&Overwrite"); overwrite->setObjectName("logOverwrite");
  auto * group = new QButtonGroup(box); group->addButton(append); group->addButton(overwrite);
  (l.append ? append : overwrite)->setChecked(true);
  auto * rotate = new QCheckBox("&Rotate log files after reaching"); rotate->setObjectName("logRotate"); rotate->setChecked(l.maxSize > 0);
  auto * size = new QComboBox; size->setObjectName("logMaxSize"); size->setEditable(true); size->addItems({ "1M", "10M", "100M", "1G" });
  size->setCurrentText(sizeText(l.maxSize > 0 ? l.maxSize : 1024 * 1024));
  auto * drop = new QCheckBox("&Delete old log files, keep"); drop->setObjectName("logDeleteOld"); drop->setChecked(l.maxCount > 0);
  auto * count = new QSpinBox; count->setObjectName("logMaxCount"); count->setRange(1, 999); count->setValue(l.maxCount > 0 ? l.maxCount : 5); count->setSuffix(" files");
  auto * sensitive = new QCheckBox("Log pass&words and other sensitive information"); sensitive->setObjectName("logSensitive"); sensitive->setChecked(l.sensitive);
  auto * fileHint = hint();
  g->addWidget(on, 0, 0, 1, 2); g->addWidget(level, 0, 2);
  g->setColumnMinimumWidth(0, 16); g->setColumnStretch(1, 1);
  g->addWidget(fileLabel, 1, 1, 1, 2); g->addLayout(fileRow.first, 2, 1, 1, 2); g->addWidget(fileHint, 3, 1, 1, 2);
  auto * modes = new QHBoxLayout; modes->addWidget(append); modes->addWidget(overwrite); modes->addStretch(1); g->addLayout(modes, 4, 1, 1, 2);
  g->addWidget(rotate, 5, 1); g->addWidget(size, 5, 2);
  auto * dropRow = new QHBoxLayout; dropRow->addSpacing(16); dropRow->addWidget(drop); dropRow->addStretch(1); g->addLayout(dropRow, 6, 1); g->addWidget(count, 6, 2);
  g->addWidget(sensitive, 7, 1, 1, 2);

  auto * xmlBox = new QGroupBox("XML log"); auto * xg = new QGridLayout(xmlBox);
  auto * xml = new QCheckBox("Enable &XML logging to file:"); xml->setObjectName("logXml"); xml->setChecked(l.xml);
  auto * xmlFile = new QLineEdit(u8(l.xmlFile)); xmlFile->setObjectName("logXmlFile");
  const auto xmlRow = pathRow(xmlFile, "Select file for XML log.");
  auto * xmlHint = new QLabel("What is changed on the servers: files deleted, renamed, directories created and so on. Transfers in the queue are not in it.");
  xmlHint->setWordWrap(true); xmlHint->setForegroundRole(QPalette::PlaceholderText);
  xg->setColumnMinimumWidth(0, 16); xg->setColumnStretch(1, 1);
  xg->addWidget(xml, 0, 0, 1, 2); xg->addLayout(xmlRow.first, 1, 1); xg->addWidget(xmlHint, 2, 1);

  auto * slow = new QLabel("The selected logging level severely degrades performance. Use it when troubleshooting only."); slow->setWordWrap(true);
  lay->addWidget(box); lay->addWidget(xmlBox); lay->addWidget(slow); lay->addStretch(1);
  auto sync = [=] {
    const bool o = on->isChecked();
    for (QWidget * w : std::initializer_list<QWidget *>{ level, fileLabel, file, fileRow.second, fileHint, append, overwrite, rotate, sensitive }) w->setEnabled(o);
    size->setEnabled(o && rotate->isChecked()); drop->setEnabled(size->isEnabled()); count->setEnabled(drop->isEnabled() && drop->isChecked());
    for (QWidget * w : std::initializer_list<QWidget *>{ xmlFile, xmlRow.second }) w->setEnabled(xml->isChecked());
    slow->setVisible(o && level->currentIndex() >= 2);
  };
  sync();
  for (QCheckBox * c : { on, rotate, drop, xml }) QObject::connect(c, &QCheckBox::toggled, page, sync);
  QObject::connect(level, &QComboBox::currentIndexChanged, page, sync);

  PrefPage p; p.name = "Logging"; p.widget = page;
  p.check = [=] {
    if (on->isChecked() && rotate->isChecked() && parseSize(size->currentText()) < 0)
      return QString("'%1' is not a valid size. Enter for example 500K, 10M or 1G.").arg(size->currentText());
    return QString();
  };
  p.apply = [=](QSettings & s) {
    engine::LogSettings n;
    n.enabled = on->isChecked(); n.level = level->currentIndex() - 1; n.append = append->isChecked(); n.sensitive = sensitive->isChecked();
    n.file = file->text().trimmed().isEmpty() ? engine::defaultLogFile(false) : s8(file->text().trimmed());
    n.maxSize = rotate->isChecked() ? qMax(Q_INT64_C(0), parseSize(size->currentText())) : 0;
    n.maxCount = drop->isChecked() ? count->value() : 0;
    n.xml = xml->isChecked(); n.xmlFile = xmlFile->text().trimmed().isEmpty() ? engine::defaultLogFile(true) : s8(xmlFile->text().trimmed());
    s.setValue("logging/enabled", n.enabled); s.setValue("logging/level", n.level); s.setValue("logging/file", u8(n.file)); s.setValue("logging/append", n.append);
    s.setValue("logging/sensitive", n.sensitive); s.setValue("logging/maxSize", (qlonglong)n.maxSize); s.setValue("logging/maxCount", n.maxCount);
    s.setValue("logging/xml", n.xml); s.setValue("logging/xmlFile", u8(n.xmlFile));
    gLogging = n;
    applyLogging();
  };
  return p;
}

} // namespace preferences
