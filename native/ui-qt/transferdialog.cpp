//---------------------------------------------------------------------------
// transferdialog.cpp — see transferdialog.h.
//---------------------------------------------------------------------------
#include "transferdialog.h"
#include "uicommon.h"

#include <QCheckBox>
#include <QComboBox>
#include <QDialog>
#include <QDialogButtonBox>
#include <QFormLayout>
#include <QGridLayout>
#include <QGroupBox>
#include <QHBoxLayout>
#include <QLabel>
#include <QLineEdit>
#include <QPushButton>
#include <QRadioButton>
#include <QRegularExpression>
#include <QSettings>
#include <QSpinBox>
#include <QVBoxLayout>
#include <algorithm>

QString transferSummary(const engine::TransferSettings & x)
{
  const engine::TransferSettings d;
  QStringList parts;
  parts << (x.mode == 1 ? QString("Transfer type: Text") : x.mode == 2 ? QString("Transfer type: Automatic") : QString("Transfer type: Binary"));
  if (x.fileNameCase == 1) parts << "Filename modification: Upper case";
  else if (x.fileNameCase == 2) parts << "Filename modification: Lower case";
  if (x.setRights) parts << "Set permissions: " + u8(x.rightsOctal);
  if (!x.preserveTime) parts << "Do not preserve timestamp";
  if (!x.fileMask.empty()) parts << "File mask: " + u8(x.fileMask);
  if (x.speedLimitKB > 0) parts << QString("Transfer speed limit: %1 KB/s").arg(x.speedLimitKB);
  if (x.newerOnly) parts << "New and updated files only";
  if (x.excludeHidden) parts << "Exclude hidden files";
  if (x.resume == 0) parts << "Resume: all files";
  else if (x.resume == 2) parts << "Resume: disabled";
  else if (x.resumeThresholdKB != d.resumeThresholdKB) parts << QString("Resume: files above %1 KB").arg(x.resumeThresholdKB);
  return parts.join("; ");
}

engine::TransferSettings loadTransferSettings()
{
  engine::TransferSettings x;
  QSettings s;
  s.beginGroup("transfer");
  x.mode = qBound(0, s.value("mode", x.mode).toInt(), 2);
  x.textMask = s8(s.value("textMask").toString());
  x.preserveTime = s.value("preserveTime", x.preserveTime).toBool();
  x.setRights = s.value("setRights", x.setRights).toBool();
  x.rightsOctal = s8(s.value("rights", u8(x.rightsOctal)).toString());
  x.fileNameCase = qBound(0, s.value("fileNameCase", x.fileNameCase).toInt(), 2);
  x.resume = qBound(0, s.value("resume", x.resume).toInt(), 2);
  x.resumeThresholdKB = s.value("resumeThresholdKB", (qlonglong)x.resumeThresholdKB).toLongLong();
  x.speedLimitKB = qMax(0, s.value("speedLimitKB", x.speedLimitKB).toInt());
  x.fileMask = s8(s.value("fileMask").toString());
  x.newerOnly = s.value("newerOnly", x.newerOnly).toBool();
  x.excludeHidden = s.value("excludeHidden", x.excludeHidden).toBool();
  s.endGroup();
  QString err;
  if (!validateTransferSettings(x, &err)) x = engine::TransferSettings();   // never start with settings the engine rejects
  return x;
}

void saveTransferSettings(const engine::TransferSettings & x)
{
  QSettings s;
  s.beginGroup("transfer");
  s.setValue("mode", x.mode);
  s.setValue("textMask", u8(x.textMask));
  s.setValue("preserveTime", x.preserveTime);
  s.setValue("setRights", x.setRights);
  s.setValue("rights", u8(x.rightsOctal));
  s.setValue("fileNameCase", x.fileNameCase);
  s.setValue("resume", x.resume);
  s.setValue("resumeThresholdKB", (qlonglong)x.resumeThresholdKB);
  s.setValue("speedLimitKB", x.speedLimitKB);
  s.setValue("fileMask", u8(x.fileMask));
  s.setValue("newerOnly", x.newerOnly);
  s.setValue("excludeHidden", x.excludeHidden);
  s.endGroup();
  s.sync();
}

bool validateTransferSettings(const engine::TransferSettings & x, QString * error)
{
  std::string why;
  if (!x.textMask.empty() && !engine::validateFileMask(x.textMask, &why))
  { if (error) *error = "The text file mask is not valid.\n" + u8(why); return false; }
  if (!x.fileMask.empty() && !engine::validateFileMask(x.fileMask, &why))
  { if (error) *error = "The file mask is not valid.\n" + u8(why); return false; }
  if (x.setRights && !QRegularExpression("^[0-7]{3,4}$").match(u8(x.rightsOctal)).hasMatch())
  { if (error) *error = "Permissions must be 3 or 4 octal digits, for example 644."; return false; }
  if (x.resumeThresholdKB < 0) { if (error) *error = "The resume threshold cannot be negative."; return false; }
  return true;
}

bool showTransferSettingsDialog(QWidget * parent, engine::TransferSettings & settings)
{
  QDialog d(parent);
  auto * outer = new QVBoxLayout(&d);

  d.setWindowTitle("Transfer settings");
  auto * two = new QHBoxLayout; outer->addLayout(two);
  auto * colL = new QVBoxLayout; auto * colR = new QVBoxLayout; two->addLayout(colL, 3); two->addLayout(colR, 2);
  //--- transfer mode ---
  auto * modeBox = new QGroupBox("Transfer mode"); auto * modeLay = new QVBoxLayout(modeBox);
  auto * rbText = new QRadioButton("&Text (plain text, html, scripts, ...)");
  auto * rbBinary = new QRadioButton("&Binary (archives, doc, ...)");
  auto * rbAuto = new QRadioButton("&Automatic");
  auto * textMask = new QLineEdit; textMask->setPlaceholderText(u8(engine::defaultTextMask())); textMask->setText(u8(settings.textMask));
  auto * maskLabel = new QLabel("Transfer &following files in text mode:"); maskLabel->setBuddy(textMask);
  for (QWidget * w : { (QWidget *)rbText, (QWidget *)rbBinary, (QWidget *)rbAuto, (QWidget *)maskLabel, (QWidget *)textMask }) modeLay->addWidget(w);
  (settings.mode == 1 ? rbText : settings.mode == 2 ? rbAuto : rbBinary)->setChecked(true);
  colL->addWidget(modeBox);
  //--- upload options ---
  auto * upBox = new QGroupBox("Upload options"); auto * upLay = new QHBoxLayout(upBox);
  auto * cbRights = new QCheckBox("&Set permissions:"); cbRights->setChecked(settings.setRights);
  auto * rights = new QLineEdit(u8(settings.rightsOctal)); rights->setMaximumWidth(70); rights->setMaxLength(4);
  rights->setToolTip("Octal, e.g. 644. Directories also get x.");
  upLay->addWidget(cbRights); upLay->addWidget(rights); upLay->addStretch(1);
  colL->addWidget(upBox); colL->addStretch(1);
  //--- file name modification ---
  auto * nameBox = new QGroupBox("Filename modification"); auto * nameLay = new QVBoxLayout(nameBox);
  QRadioButton * nameCase[] = { new QRadioButton("&No change"), new QRadioButton("&Upper case"), new QRadioButton("&Lower case") };
  for (QRadioButton * b : nameCase) nameLay->addWidget(b);
  nameCase[qBound(0, settings.fileNameCase, 2)]->setChecked(true);
  colR->addWidget(nameBox);
  //--- common options ---
  auto * commonBox = new QGroupBox("Common options"); auto * commonLay = new QGridLayout(commonBox);
  auto * cbTime = new QCheckBox("&Preserve timestamp"); cbTime->setChecked(settings.preserveTime);
  auto * speed = new QSpinBox; speed->setRange(0, 10000000); speed->setSpecialValueText("Unlimited");
  speed->setSingleStep(128); speed->setValue(qMax(0, settings.speedLimitKB));
  auto * speedLabel = new QLabel("Spee&d (KB/s):"); speedLabel->setBuddy(speed);
  commonLay->addWidget(cbTime, 0, 0, 1, 2); commonLay->addWidget(speedLabel, 1, 0); commonLay->addWidget(speed, 1, 1);
  colR->addWidget(commonBox); colR->addStretch(1);
  //--- other ---
  auto * otherBox = new QGroupBox("Other"); auto * otherLay = new QGridLayout(otherBox);
  auto * fileMask = new QLineEdit(u8(settings.fileMask)); fileMask->setPlaceholderText("all files   (example:  *.html; *.css | *.bak; temp/ )");
  auto * fileMaskLabel = new QLabel("File &mask:"); fileMaskLabel->setBuddy(fileMask);
  auto * cbHidden = new QCheckBox("E&xclude hidden files"); cbHidden->setChecked(settings.excludeHidden);
  auto * cbNewer = new QCheckBox("New and updated files &only"); cbNewer->setChecked(settings.newerOnly);
  otherLay->addWidget(fileMaskLabel, 0, 0, 1, 2); otherLay->addWidget(fileMask, 1, 0, 1, 2);
  otherLay->addWidget(cbNewer, 2, 0); otherLay->addWidget(cbHidden, 2, 1);
  outer->addWidget(otherBox);
  //--- resume (in WinSCP on Preferences > Endurance) ---
  auto * resumeBox = new QGroupBox("Enable transfer resume/transfer to temporary filename for"); auto * resumeLay = new QHBoxLayout(resumeBox);
  auto * resume = new QComboBox; resume->addItems({ "All files", "Files above:", "Disable" }); resume->setCurrentIndex(qBound(0, settings.resume, 2));
  auto * threshold = new QSpinBox; threshold->setRange(0, 100000000); threshold->setSuffix(" KB");
  threshold->setValue((int)std::min<std::int64_t>(std::max<std::int64_t>(settings.resumeThresholdKB, 0), 100000000));
  resumeLay->addWidget(resume); resumeLay->addWidget(threshold); resumeLay->addStretch(1);
  outer->addWidget(resumeBox);

  auto sync = [=] {
    textMask->setEnabled(rbAuto->isChecked()); maskLabel->setEnabled(rbAuto->isChecked());
    rights->setEnabled(cbRights->isChecked());
    threshold->setEnabled(resume->currentIndex() == 1);
  };
  for (QRadioButton * rb : { rbBinary, rbText, rbAuto }) QObject::connect(rb, &QRadioButton::toggled, &d, [=](bool) { sync(); });
  QObject::connect(cbRights, &QCheckBox::toggled, &d, [=](bool) { sync(); });
  QObject::connect(resume, &QComboBox::currentIndexChanged, &d, [=](int) { sync(); });
  sync();

  engine::TransferSettings result = settings;
  auto collect = [&] {
    engine::TransferSettings x;
    x.mode = rbText->isChecked() ? 1 : rbAuto->isChecked() ? 2 : 0;
    x.textMask = s8(textMask->text().trimmed());
    x.preserveTime = cbTime->isChecked();
    x.setRights = cbRights->isChecked();
    x.rightsOctal = s8(rights->text().trimmed());
    x.fileNameCase = nameCase[1]->isChecked() ? 1 : nameCase[2]->isChecked() ? 2 : 0;
    x.resume = resume->currentIndex();
    x.resumeThresholdKB = threshold->value();
    x.speedLimitKB = speed->value();
    x.fileMask = s8(fileMask->text().trimmed());
    x.newerOnly = cbNewer->isChecked();
    x.excludeHidden = cbHidden->isChecked();
    return x;
  };

  auto * bb = new QDialogButtonBox(QDialogButtonBox::Ok | QDialogButtonBox::Cancel | QDialogButtonBox::RestoreDefaults);
  outer->addWidget(bb);
  QObject::connect(bb, &QDialogButtonBox::rejected, &d, &QDialog::reject);
  QObject::connect(bb->button(QDialogButtonBox::RestoreDefaults), &QPushButton::clicked, &d, [&] {
    engine::TransferSettings def;
    rbBinary->setChecked(true); textMask->clear(); cbTime->setChecked(def.preserveTime);
    cbRights->setChecked(def.setRights); rights->setText(u8(def.rightsOctal)); nameCase[0]->setChecked(true);
    fileMask->clear(); cbHidden->setChecked(false); cbNewer->setChecked(false);
    resume->setCurrentIndex(def.resume); threshold->setValue((int)def.resumeThresholdKB); speed->setValue(0);
    sync();
  });
  QObject::connect(bb, &QDialogButtonBox::accepted, &d, [&] {
    engine::TransferSettings x = collect();
    QString err;
    if (!validateTransferSettings(x, &err)) { appMessage(&d, "Transfer Settings", err); return; }
    result = x;
    d.accept();
  });

  if (execDialog(d, "transfersettings") != QDialog::Accepted) return false;
  QString err;
  engine::TransferSettings x = collect();          // (scripted accept bypasses the OK handler)
  if (!validateTransferSettings(x, &err)) return false;
  settings = x;
  return true;
}
