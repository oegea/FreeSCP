//---------------------------------------------------------------------------
// transferdialog.cpp — see transferdialog.h. Layout, wording and behaviour: source/forms/CopyParams.*, CopyParamPreset.*,
// CopyParamCustom.*, Preferences.* (page Transfer) and CopyParamListPopup in source/windows/WinInterface.cpp.
//---------------------------------------------------------------------------
#include "transferdialog.h"
#include "history.h"
#include "editmask.h"
#include "uicommon.h"

#include <QCheckBox>
#include <QComboBox>
#include <QDialog>
#include <QDialogButtonBox>
#include <QFile>
#include <QGridLayout>
#include <QGroupBox>
#include <QHBoxLayout>
#include <QHeaderView>
#include <QKeyEvent>
#include <QLabel>
#include <QLineEdit>
#include <QMenu>
#include <QPushButton>
#include <QRadioButton>
#include <QRegularExpression>
#include <QSettings>
#include <QShortcut>
#include <QSpinBox>
#include <QTreeWidget>
#include <QVBoxLayout>
#include <QWidgetAction>
#include <algorithm>

typedef engine::TransferSettings Settings;

QString transferSummary(const Settings & x, int limits) { return u8(engine::transferInfo(x, "; ", limits)); }

bool validateTransferSettings(const Settings & x, QString * error)
{
  std::string why;
  if (!x.textMask.empty() && !engine::validateFileMask(x.textMask, &why))
  { if (error) *error = T("The text file mask is not valid.\n%1", u8(why)); return false; }
  if (!x.fileMask.empty() && !engine::validateFileMask(x.fileMask, &why))
  { if (error) *error = T("The file mask is not valid.\n%1", u8(why)); return false; }
  if (x.setRights && !QRegularExpression("^[0-7]{3,4}$").match(u8(x.rightsOctal)).hasMatch())
  { if (error) *error = T("Permissions must be 3 or 4 octal digits, for example 644."); return false; }
  if (x.resumeThresholdKB < 0) { if (error) *error = T("The resume threshold cannot be negative."); return false; }
  return true;
}

//--- the controls (TCopyParamsFrame) ---------------------------------------------
// Not there: replacing the characters Windows forbids in names, the "Archive" attribute, encryption.
namespace {
class SettingsFrame : public QWidget
{
public:
  SettingsFrame(const Settings & settings, int limits) : FRest(settings), FLimits(limits)
  {
    auto * outer = new QVBoxLayout(this); outer->setContentsMargins(0, 0, 0, 0);
    auto check = [](const QString & text, const char * name) { auto * c = new QCheckBox(text); c->setObjectName(name); return c; };
    auto radio = [](const QString & text, const char * name) { auto * r = new QRadioButton(text); r->setObjectName(name); return r; };
    auto * top = new QHBoxLayout; outer->addLayout(top);
    FModeBox = new QGroupBox(T("Transfer mode")); auto * modeLay = new QVBoxLayout(FModeBox); top->addWidget(FModeBox, 3);
    FText = radio(T("&Text (plain text, html, scripts, ...)"), "modeText");
    FBinary = radio(T("&Binary (archives, doc, ...)"), "modeBinary");
    FAuto = radio(T("&Automatic"), "modeAuto");
    FTextMask = new QLineEdit; FTextMask->setObjectName("textMask"); FTextMask->setPlaceholderText(u8(engine::defaultTextMask()));
    FTextMaskLabel = new QLabel(T("Transfer following &files in text mode:")); FTextMaskLabel->setBuddy(FTextMask);
    FTextMaskBox = history::dropDown(nullptr, FTextMask, history::Mask);
    for (QWidget * w : std::initializer_list<QWidget *>{ FText, FBinary, FAuto, FTextMaskLabel, FTextMaskBox }) modeLay->addWidget(w);
    FNameBox = new QGroupBox(T("Filename modification")); auto * nameLay = new QVBoxLayout(FNameBox); top->addWidget(FNameBox, 2);
    FCase[0] = radio(T("No chan&ge"), "caseNone"); FCase[1] = radio(T("&Upper case"), "caseUpper");
    FCase[2] = radio(T("Lo&wer case"), "caseLower"); FCase[3] = radio(T("Lower case &8.3"), "caseLower83");
    for (QRadioButton * b : FCase) nameLay->addWidget(b);
    nameLay->addStretch(1);

    auto * middle = new QHBoxLayout; outer->addLayout(middle);
    FUploadBox = new QGroupBox(T("Upload options")); auto * upLay = new QGridLayout(FUploadBox); middle->addWidget(FUploadBox, 1);
    FSetRights = check(T("Set pe&rmissions:"), "setRights");
    FRights = new QLineEdit; FRights->setObjectName("rights"); FRights->setMaximumWidth(70); FRights->setMaxLength(4);
    FRights->setToolTip(T("Octal, e.g. 644."));
    FAddX = check(T("Add &X to directories"), "addX");
    FIgnorePerm = check(T("Ign&ore permission errors"), "ignorePermErrors");
    FBom = check(T("Remo&ve BOM and EOF marks"), "removeBom");
    upLay->addWidget(FSetRights, 0, 0); upLay->addWidget(FRights, 0, 1); upLay->addWidget(FAddX, 1, 0, 1, 2);
    FEncrypt = check(T("&Encrypt new files"), "encryptNewFiles");
    upLay->addWidget(FIgnorePerm, 2, 0, 1, 2); upLay->addWidget(FBom, 3, 0, 1, 2); upLay->addWidget(FEncrypt, 4, 0, 1, 2); upLay->setRowStretch(5, 1); upLay->setColumnStretch(1, 1);
    upLay->setColumnMinimumWidth(0, 0);
    auto * right = new QVBoxLayout; middle->addLayout(right, 1);
    FCommonBox = new QGroupBox(T("Common options")); auto * coLay = new QGridLayout(FCommonBox); right->addWidget(FCommonBox);
    FTime = check(T("&Preserve timestamp"), "preserveTime"); FTimeDirs = check(T("Including directories"), "preserveTimeDirs");
    FSize = check(T("&Calculate total size"), "calculateSize");
    FSpeed = new QSpinBox; FSpeed->setObjectName("speed"); FSpeed->setRange(0, 10000000); FSpeed->setSpecialValueText(T("Unlimited")); FSpeed->setSingleStep(128);
    auto * speedLabel = new QLabel(T("&Speed (KB/s):")); speedLabel->setBuddy(FSpeed);
    auto * indent = new QHBoxLayout; indent->addSpacing(18); indent->addWidget(FTimeDirs); indent->addStretch(1);
    coLay->addWidget(FTime, 0, 0, 1, 2); coLay->addLayout(indent, 1, 0, 1, 2); coLay->addWidget(FSize, 2, 0, 1, 2);
    coLay->addWidget(speedLabel, 3, 0); coLay->addWidget(FSpeed, 3, 1);
    FDownloadBox = new QGroupBox(T("Download options")); auto * doLay = new QVBoxLayout(FDownloadBox); right->addWidget(FDownloadBox);
    FReadOnly = check(T("Preserve rea&d-only"), "preserveReadOnly"); doLay->addWidget(FReadOnly);

    auto * otherBox = new QGroupBox(T("Other")); auto * otLay = new QGridLayout(otherBox); outer->addWidget(otherBox);
    FMask = new QLineEdit; FMask->setObjectName("fileMask"); FMask->setPlaceholderText(T("all files   (example:  *.html; *.css | *.bak; temp/ )"));
    FMaskLabel = new QLabel(T("File &mask:")); FMaskLabel->setBuddy(FMask);
    FNewer = check(T("&New and updated files only"), "newerOnly"); FHidden = check(T("Exclude h&idden files"), "excludeHidden");
    FEmpty = check(T("E&xclude empty directories"), "excludeEmptyDirs");
    otLay->addWidget(FMaskLabel, 0, 0, 1, 2); { auto * row = new QHBoxLayout; FMaskEdit = editMaskButton(FMask); FMaskBox = history::dropDown(nullptr, FMask, "IncludeMask"); row->addWidget(FMaskBox, 1); row->addWidget(FMaskEdit); otLay->addLayout(row, 1, 0, 1, 2); }
    otLay->addWidget(FNewer, 2, 0); otLay->addWidget(FHidden, 2, 1); otLay->addWidget(FEmpty, 3, 0);

    for (QRadioButton * b : { FText, FBinary, FAuto }) connect(b, &QRadioButton::toggled, this, [this] { updateControls(); });
    for (QCheckBox * b : { FSetRights, FTime }) connect(b, &QCheckBox::toggled, this, [this] { updateControls(); });
    set(settings);
  }

  void set(const Settings & x)
  {
    FRest = x;                    // what has no control here is kept
    (x.mode == 1 ? FText : x.mode == 2 ? FAuto : FBinary)->setChecked(true);
    FTextMask->setText(u8(x.textMask)); FCase[qBound(0, x.fileNameCase, 3)]->setChecked(true);
    FSetRights->setChecked(x.setRights); FRights->setText(u8(x.rightsOctal)); FAddX->setChecked(x.addXToDirs);
    FIgnorePerm->setChecked(x.ignorePermErrors); FBom->setChecked(x.removeBomEof); FEncrypt->setChecked(x.encryptNewFiles);
    FTime->setChecked(x.preserveTime); FTimeDirs->setChecked(x.preserveTimeDirs); FSize->setChecked(x.calculateSize);
    FSpeed->setValue(qMax(0, x.speedLimitKB)); FReadOnly->setChecked(x.preserveReadOnly);
    FMask->setText(u8(x.fileMask)); FNewer->setChecked(x.newerOnly); FHidden->setChecked(x.excludeHidden); FEmpty->setChecked(x.excludeEmptyDirs);
    updateControls();
  }
  Settings get() const
  {
    Settings x = FRest;
    x.mode = FText->isChecked() ? 1 : FAuto->isChecked() ? 2 : 0;
    x.textMask = s8(FTextMask->text().trimmed());
    x.fileNameCase = 0; for (int i = 1; i < 4; ++i) if (FCase[i]->isChecked()) x.fileNameCase = i;
    x.setRights = FSetRights->isChecked(); x.rightsOctal = s8(FRights->text().trimmed()); x.addXToDirs = FAddX->isChecked();
    x.ignorePermErrors = FIgnorePerm->isChecked(); x.removeBomEof = FBom->isChecked(); x.encryptNewFiles = FEncrypt->isChecked();
    x.preserveTime = FTime->isChecked(); x.preserveTimeDirs = FTimeDirs->isChecked(); x.calculateSize = FSize->isChecked();
    x.speedLimitKB = FSpeed->value(); x.preserveReadOnly = FReadOnly->isChecked();
    x.fileMask = s8(FMask->text().trimmed()); x.newerOnly = FNewer->isChecked(); x.excludeHidden = FHidden->isChecked(); x.excludeEmptyDirs = FEmpty->isChecked();
    return x;
  }

private:
  void updateControls()           // TCopyParamsFrame::UpdateControls
  {
    auto can = [this](int limit) { return (FLimits & (limit | engine::tlMaskOnly)) == 0; };
    FCommonBox->setEnabled(can(0)); FDownloadBox->setEnabled(can(0)); FUploadBox->setEnabled(can(0)); FNameBox->setEnabled(can(0));
    FModeBox->setEnabled(can(engine::tlNoMode));
    FTextMaskBox->setEnabled(FAuto->isChecked()); FTextMaskLabel->setEnabled(FAuto->isChecked());
    FSetRights->setEnabled(can(engine::tlNoRights));
    const bool rights = can(engine::tlNoRights) && FSetRights->isChecked();
    FRights->setEnabled(rights); FAddX->setEnabled(rights);
    FReadOnly->setEnabled(can(engine::tlNoReadOnly));
    const bool noEof = (FLimits & engine::tlNoEof) != 0, noBom = (FLimits & engine::tlNoBom) != 0;
    FBom->setText(noEof && !noBom ? T("Remo&ve BOM mark") : T("Remo&ve BOM and EOF marks"));
    FBom->setEnabled(!(noEof && noBom) && can(0) && !FBinary->isChecked());
    FTime->setEnabled(can(engine::tlNoTime)); FTimeDirs->setEnabled(can(engine::tlNoTimeDirs) && FTime->isChecked());
    FSize->setEnabled(can(engine::tlNoSize)); FEncrypt->setEnabled(can(engine::tlNoEncrypt));
    FIgnorePerm->setEnabled((rights || (can(engine::tlNoTime) && FTime->isChecked())) && can(engine::tlNoIgnorePermErrors));
    const bool mask = (FLimits & engine::tlNoMask) == 0 || (FLimits & engine::tlMaskOnly) != 0;
    FMaskBox->setEnabled(mask); FMaskEdit->setEnabled(mask); FMaskLabel->setEnabled(mask); FHidden->setEnabled(mask);
    FNewer->setEnabled(can(engine::tlNoNewerOnly)); FEmpty->setEnabled(can(0));
  }

  Settings FRest; int FLimits;
  QGroupBox * FModeBox, * FNameBox, * FUploadBox, * FCommonBox, * FDownloadBox;
  QRadioButton * FText, * FBinary, * FAuto, * FCase[4];
  // What was entered is remembered with the dialog this is in
  void showEvent(QShowEvent * e) override
  {
    QWidget::showEvent(e);
    if (auto * d = qobject_cast<QDialog *>(window()); d != nullptr && !FRemembers)
    { FRemembers = true; QObject::connect(d, &QDialog::accepted, this, [this] { if (FTextMaskBox->isEnabled()) history::remember(history::Mask, FTextMask->text()); if (FMaskBox->isEnabled()) history::remember("IncludeMask", FMask->text()); }); }
  }
  bool FRemembers = false; QComboBox * FTextMaskBox, * FMaskBox;
  QLineEdit * FTextMask, * FRights, * FMask; QLabel * FTextMaskLabel, * FMaskLabel; QPushButton * FMaskEdit;
  QCheckBox * FSetRights, * FAddX, * FIgnorePerm, * FBom, * FEncrypt, * FTime, * FTimeDirs, * FSize, * FReadOnly, * FNewer, * FHidden, * FEmpty;
  QSpinBox * FSpeed;
};
} // namespace

bool showTransferSettingsDialog(QWidget * parent, Settings & settings, int limits)
{
  QDialog d(parent);
  d.setWindowTitle(T("Transfer settings"));
  auto * outer = new QVBoxLayout(&d);
  auto * frame = new SettingsFrame(settings, limits); outer->addWidget(frame);
  auto * bb = new QDialogButtonBox(QDialogButtonBox::Ok | QDialogButtonBox::Cancel | QDialogButtonBox::RestoreDefaults);
  bb->button(QDialogButtonBox::Ok)->setObjectName("dialogOk");
  outer->addWidget(bb);
  QObject::connect(bb, &QDialogButtonBox::rejected, &d, &QDialog::reject);
  QObject::connect(bb->button(QDialogButtonBox::RestoreDefaults), &QPushButton::clicked, &d, [&] {
    Settings x; x.resume = settings.resume; x.resumeThresholdKB = settings.resumeThresholdKB; frame->set(x); });
  QObject::connect(bb, &QDialogButtonBox::accepted, &d, [&] {
    QString err;
    if (!validateTransferSettings(frame->get(), &err)) { appMessage(&d, T("Transfer settings"), err); return; }
    d.accept();
  });
  if (execDialog(d, "transfersettings") != QDialog::Accepted) return false;
  settings = frame->get();
  return true;
}

//--- presets: the settings file ----------------------------------------------------
// "transfer": the Default set, in the keys it had when it was the only one. "transferPresets": the others - not there
// until they are changed, as in WinSCP: the built-in ones then.
namespace presets {
namespace {
const int kVersion = 1;              // of both groups; a file without it is from before there were presets
const char * const kDefaults = "transfer", * const kPresets = "transferPresets";

Store gStore;
bool gDefaultsUnreadable = false, gPresetsUnreadable = false;     // kept aside before they are written over
QString gCurrent, gStandard, gAutoSelected;                       // WinSCP: CopyParamCurrent, FCopyParamDefault, FCopyParamAutoSelected
std::function<void()> gChanged;
std::function<void(QWidget *)> gConfigure;

// Values as we write them (the native macOS format may give any of these types), and nothing else.
struct Reader
{
  QSettings & s; QStringList bad;
  void boolean(const char * key, bool & x)
  {
    if (!s.contains(key)) return;
    const QString v = s.value(key).toString().toLower();
    if (v == "true" || v == "1") x = true; else if (v == "false" || v == "0") x = false; else bad << key;
  }
  void number(const char * key, qint64 & x, qint64 low, qint64 high)
  {
    if (!s.contains(key)) return;
    bool ok = false; const qint64 v = s.value(key).toString().toLongLong(&ok);
    if (ok && v >= low && v <= high) x = v; else bad << key;
  }
  void number(const char * key, int & x, int low, int high) { qint64 v = x; number(key, v, low, high); x = (int)v; }
  void text(const char * key, std::string & x)
  {
    if (!s.contains(key)) return;
    const QVariant v = s.value(key);
    // (the INI format reads a value with commas as a list; we never write one)
    if (!v.canConvert<QString>() || v.toStringList().size() > 1) bad << key; else x = s8(v.toString());
  }
};

bool readSettings(Reader & r, Settings & x, QString * why)
{
  qint64 threshold = x.resumeThresholdKB;
  r.number("mode", x.mode, 0, 2); r.text("textMask", x.textMask); r.boolean("preserveTime", x.preserveTime);
  r.boolean("setRights", x.setRights); r.text("rights", x.rightsOctal); r.number("fileNameCase", x.fileNameCase, 0, 3);
  r.number("resume", x.resume, 0, 2); r.number("resumeThresholdKB", threshold, 0, 100000000); x.resumeThresholdKB = threshold;
  r.number("speedLimitKB", x.speedLimitKB, 0, 10000000); r.text("fileMask", x.fileMask);
  r.boolean("newerOnly", x.newerOnly); r.boolean("excludeHidden", x.excludeHidden);
  r.boolean("addXToDirs", x.addXToDirs); r.boolean("preserveTimeDirs", x.preserveTimeDirs); r.boolean("ignorePermErrors", x.ignorePermErrors);
  r.boolean("preserveReadOnly", x.preserveReadOnly); r.boolean("calculateSize", x.calculateSize); r.boolean("removeBomEof", x.removeBomEof);
  r.boolean("excludeEmptyDirs", x.excludeEmptyDirs); r.boolean("encryptNewFiles", x.encryptNewFiles);
  if (!r.bad.isEmpty()) { *why = T("The value of \"%1\" is not known.", r.bad.first()); return false; }
  return validateTransferSettings(x, why);
}
void writeSettings(QSettings & s, const Settings & x)
{
  s.setValue("mode", x.mode); s.setValue("textMask", u8(x.textMask)); s.setValue("preserveTime", x.preserveTime);
  s.setValue("setRights", x.setRights); s.setValue("rights", u8(x.rightsOctal)); s.setValue("fileNameCase", x.fileNameCase);
  s.setValue("resume", x.resume); s.setValue("resumeThresholdKB", (qlonglong)x.resumeThresholdKB);
  s.setValue("speedLimitKB", x.speedLimitKB); s.setValue("fileMask", u8(x.fileMask));
  s.setValue("newerOnly", x.newerOnly); s.setValue("excludeHidden", x.excludeHidden);
  s.setValue("addXToDirs", x.addXToDirs); s.setValue("preserveTimeDirs", x.preserveTimeDirs); s.setValue("ignorePermErrors", x.ignorePermErrors);
  s.setValue("preserveReadOnly", x.preserveReadOnly); s.setValue("calculateSize", x.calculateSize); s.setValue("removeBomEof", x.removeBomEof);
  s.setValue("excludeEmptyDirs", x.excludeEmptyDirs); s.setValue("encryptNewFiles", x.encryptNewFiles);
}

bool validRule(const engine::TransferRule & r, QString * why)
{
  std::string err;
  for (const std::string * m : { &r.hostName, &r.userName, &r.remoteDir, &r.localDir })
    if (!m->empty() && !engine::validateFileMask(*m, &err)) { *why = u8(err); return false; }
  if (r.hostName.empty() && r.userName.empty() && r.remoteDir.empty() && r.localDir.empty())
  { *why = T("You have not specified any autoselection rule mask."); return false; }
  return true;
}

bool sameRule(const engine::TransferRule & a, const engine::TransferRule & b)
{ return a.hostName == b.hostName && a.userName == b.userName && a.remoteDir == b.remoteDir && a.localDir == b.localDir; }
bool samePresets(const std::vector<engine::TransferPreset> & a, const std::vector<engine::TransferPreset> & b)
{
  return a.size() == b.size() && std::equal(a.begin(), a.end(), b.begin(), [](const engine::TransferPreset & x, const engine::TransferPreset & y) {
    return x.name == y.name && x.settings == y.settings && x.hasRule == y.hasRule && (!x.hasRule || sameRule(x.rule, y.rule)); });
}

void keepAside(QSettings & s, const QString & group)      // what this version could not read is not simply lost
{
  s.remove(group + "Unreadable");
  s.beginGroup(group);
  QHash<QString, QVariant> all;
  for (const QString & k : s.allKeys()) all.insert(k, s.value(k));
  s.endGroup();
  for (auto it = all.constBegin(); it != all.constEnd(); ++it) s.setValue(group + "Unreadable/" + it.key(), it.value());
}

void save()
{
  QSettings s;
  if (gDefaultsUnreadable) { keepAside(s, kDefaults); gDefaultsUnreadable = false; }
  s.beginGroup(kDefaults); writeSettings(s, gStore.standard); s.setValue("version", kVersion); s.endGroup();
  if (gPresetsUnreadable) keepAside(s, kPresets);
  s.remove(kPresets);
  s.beginGroup(kPresets);
  s.setValue("announce", gStore.announce);
  if (!samePresets(gStore.list, engine::defaultTransferPresets()))
  {
    s.setValue("version", kVersion); s.setValue("count", (int)gStore.list.size());
    for (size_t i = 0; i < gStore.list.size(); ++i)
    {
      const engine::TransferPreset & p = gStore.list[i];
      s.beginGroup(QString::number(i));
      s.setValue("name", u8(p.name)); writeSettings(s, p.settings); s.setValue("hasRule", p.hasRule);
      if (p.hasRule)
      { s.setValue("ruleHost", u8(p.rule.hostName)); s.setValue("ruleUser", u8(p.rule.userName));
        s.setValue("ruleRemoteDir", u8(p.rule.remoteDir)); s.setValue("ruleLocalDir", u8(p.rule.localDir)); }
      s.endGroup();
    }
  }
  s.endGroup();
  gPresetsUnreadable = false;
  s.sync();
}

void apply()                         // the engine and the window follow
{
  if (!gCurrent.isEmpty() && indexOf(gStore, gCurrent) < 0) gCurrent.clear();
  if (!gStandard.isEmpty() && indexOf(gStore, gStandard) < 0) gStandard.clear();
  if (!gAutoSelected.isEmpty() && indexOf(gStore, gAutoSelected) < 0) gAutoSelected.clear();
  engine::setTransferSettings(settingsOf(gStore, gCurrent));
  if (gChanged) gChanged();
}

bool newerVersion(QSettings & s) { bool ok = true; const int v = s.value("version", 0).toString().toInt(&ok); return !ok || v < 0 || v > kVersion; }
} // namespace

bool same(const Store & a, const Store & b) { return a.standard == b.standard && a.announce == b.announce && samePresets(a.list, b.list); }
QString plainName(QString name) { return name.isEmpty() ? T("Default") : name.remove('&'); }
int indexOf(const Store & s, const QString & name)
{
  if (!name.isEmpty()) for (size_t i = 0; i < s.list.size(); ++i) if (u8(s.list[i].name).compare(name, Qt::CaseInsensitive) == 0) return (int)i;
  return -1;
}
Settings settingsOf(const Store & s, const QString & name)     // TGUIConfiguration::GetCopyParamPreset
{
  const int i = indexOf(s, name);
  if (i < 0) return s.standard;
  Settings x = s.list[(size_t)i].settings;
  x.resume = s.standard.resume; x.resumeThresholdKB = s.standard.resumeThresholdKB;
  return x;
}

bool gFileDamaged = false;
void noteSettingsFile()
{
  const QSettings s;
  gFileDamaged = s.status() == QSettings::FormatError;
  if (!gFileDamaged) return;
  // Qt will write the file again with what it could read: the rest - saved sites, too - would be gone
  const QString copy = s.fileName() + ".damaged";
  QFile::remove(copy);
  if (QFile::copy(s.fileName(), copy)) QFile::setPermissions(copy, QFile::ReadOwner | QFile::WriteOwner);
}

Store load(QStringList * problems)
{
  Store x;
  QSettings s;
  if (gFileDamaged || s.status() == QSettings::FormatError)
  {
    problems->append(T("The settings file \"%1\" is damaged. Saved sites and other settings may be missing. The default transfer settings and the predefined presets are used.\nThe damaged file is kept as \"%1.damaged\".", s.fileName()));
    gDefaultsUnreadable = gPresetsUnreadable = true;
    return x;                        // half a set would transfer files in a way nobody has chosen
  }
  QString why;
  s.beginGroup(kDefaults);
  {
    Reader r{ s, {} };
    const bool newer = newerVersion(s);
    if (newer) why = T("They were saved by a newer version of FreeSCP.");
    if (newer || !readSettings(r, x.standard, &why))
    {
      x.standard = Settings(); gDefaultsUnreadable = true;
      problems->append(T("The default transfer settings cannot be read. WinSCP's defaults are used instead: binary transfers, no file mask.\n%1", why));
    }
  }
  s.endGroup();

  s.beginGroup(kPresets);
  { Reader r{ s, {} }; r.boolean("announce", x.announce); }
  const bool newer = newerVersion(s);
  // nothing but "announce" there: the presets have never been changed
  const bool stored = newer || s.contains("version") || s.contains("count") || !s.childGroups().isEmpty();
  bool ok = false; const int count = s.value("count", -1).toString().toInt(&ok);
  if (stored && (newer || !ok || count < 0 || count > 10000))
  {
    gPresetsUnreadable = true;
    problems->append(T("The transfer settings presets cannot be read. The predefined ones are used instead, and no preset is selected automatically.") + "\n"
                     + (newer ? T("They were saved by a newer version of FreeSCP.") : T("The settings are damaged.")));
  }
  else if (stored)
  {
    x.list.clear();
    for (int i = 0; i < count; ++i)
    {
      s.beginGroup(QString::number(i));
      engine::TransferPreset p; Reader r{ s, {} }; std::string err;
      r.text("name", p.name); r.boolean("hasRule", p.hasRule);
      if (p.hasRule) { r.text("ruleHost", p.rule.hostName); r.text("ruleUser", p.rule.userName); r.text("ruleRemoteDir", p.rule.remoteDir); r.text("ruleLocalDir", p.rule.localDir); }
      why.clear();
      bool good = readSettings(r, p.settings, &why);
      if (good && !s.contains("mode")) { good = false; why = T("Its settings are missing."); }
      if (good && p.name.empty()) { good = false; why = T("It has no name."); }
      if (good && !engine::validatePresetName(p.name, &err)) { good = false; why = u8(err); }
      if (good && indexOf(x, u8(p.name)) >= 0) { good = false; why = T("There is another one of the same name."); }
      if (good && p.hasRule) good = validRule(p.rule, &why);
      s.endGroup();
      if (good) { x.list.push_back(p); continue; }
      gPresetsUnreadable = true;
      problems->append(T(p.hasRule ? TN("The transfer settings preset \"%1\" cannot be read and is not available: it is not selected automatically either.\n%2")
                                   : TN("The transfer settings preset \"%1\" cannot be read and is not available.\n%2"),
                         p.name.empty() ? QString("#%1").arg(i + 1) : plainName(u8(p.name)), why));
    }
  }
  s.endGroup();
  return x;
}

const Store & store() { return gStore; }
void setStore(const Store & s, bool write) { gStore = s; if (write) save(); apply(); }
QString current() { return gCurrent; }
void onChanged(const std::function<void()> & f) { gChanged = f; }
void onConfigure(const std::function<void(QWidget *)> & f) { gConfigure = f; }
void configure(QWidget * parent) { if (gConfigure) gConfigure(parent); }

void choose(const QString & name)    // TCustomScpExplorerForm::TransferListChange
{
  const QString n = indexOf(gStore, name) < 0 ? QString() : name;
  if (gAutoSelected.isEmpty()) gStandard = n;
  gCurrent = n;
  apply();
}

bool autoSelect(const engine::TransferRule & where, Announcement * message)
{
  const QString before = gCurrent;
  const int i = engine::matchTransferRule(gStore.list, where);
  if (i < 0) { gAutoSelected.clear(); gCurrent = gStandard; }
  else
  {
    const QString name = u8(gStore.list[(size_t)i].name);
    // the same one as before: another chosen by hand meanwhile stays
    if (name != gAutoSelected) { gAutoSelected = name; gCurrent = name; }
  }
  if (gCurrent == before) return false;
  apply();
  if (message != nullptr)
  {
    message->title = i >= 0 ? T("Transfer settings preset '%1' was automatically selected.", plainName(gCurrent))
                   : gCurrent.isEmpty() ? T("Returned back to default transfer settings.")
                   : T("Returned back to transfer settings preset '%1'.", plainName(gCurrent));
    message->details = u8(engine::transferInfo(settingsOf(gStore, gCurrent), "\n", engine::transferLimits(engine::TransferSide::Any)));
    if (i >= 0) message->details += "\n\n" + T("Autoselection rule:") + "\n" + u8(engine::transferRuleInfo(gStore.list[(size_t)i].rule, "\n"));
  }
  return true;
}

//--- presets: the dialogs ------------------------------------------------------------
namespace {
enum class Mode { Add, Edit, Duplicate };

// TCopyParamPresetDialog. `index`: which one is edited (Edit), or -1.
bool presetDialog(QWidget * parent, const Store & s, Mode mode, int index, engine::TransferPreset & p, const engine::TransferRule * here)
{
  QDialog d(parent);
  d.setWindowTitle(mode == Mode::Edit ? T("Edit transfer settings preset") : T("Add transfer settings preset"));
  auto * lay = new QVBoxLayout(&d);
  auto * name = new QLineEdit(u8(p.name)); name->setObjectName("description");
  auto * nameLabel = new QLabel(T("Preset &description:")); nameLabel->setBuddy(name);
  lay->addWidget(nameLabel); lay->addWidget(name);
  auto * two = new QHBoxLayout; lay->addLayout(two, 1);
  auto * frame = new SettingsFrame(p.settings, 0); two->addWidget(frame, 3);
  auto * side = new QVBoxLayout; two->addLayout(side, 2);
  auto * hasRule = new QCheckBox(T("Automatically select this preset when")); hasRule->setObjectName("hasRule"); side->addWidget(hasRule);
  auto * box = new QGroupBox(T("Autoselection rule")); auto * boxLay = new QVBoxLayout(box); side->addWidget(box, 1);
  QLineEdit * mask[4];
  const char * const text[4] = { TN("Hostna&me mask:"), TN("Us&ername mask:"), TN("Remote director&y mask:"), TN("&Local directory mask:") };
  const char * const object[4] = { "ruleHost", "ruleUser", "ruleRemoteDir", "ruleLocalDir" };
  for (int i = 0; i < 4; ++i)
  {
    mask[i] = new QLineEdit; mask[i]->setObjectName(object[i]); mask[i]->setMinimumWidth(230);
    auto * l = new QLabel(T(text[i])); l->setBuddy(mask[i]); boxLay->addWidget(l); boxLay->addWidget(mask[i]);
  }
  auto setRule = [&](const engine::TransferRule & r) {
    mask[0]->setText(u8(r.hostName)); mask[1]->setText(u8(r.userName)); mask[2]->setText(u8(r.remoteDir)); mask[3]->setText(u8(r.localDir)); };
  auto rule = [&] { engine::TransferRule r; r.hostName = s8(mask[0]->text().trimmed()); r.userName = s8(mask[1]->text().trimmed());
                    r.remoteDir = s8(mask[2]->text().trimmed()); r.localDir = s8(mask[3]->text().trimmed()); return r; };
  auto * under = new QHBoxLayout; boxLay->addLayout(under); boxLay->addStretch(1);
  auto * currentRule = new QPushButton(T("Current")); currentRule->setObjectName("currentRule"); currentRule->setAutoDefault(false); currentRule->setVisible(here != nullptr);
  auto * hint = new QLabel(T("mask hints")); hint->setStyleSheet("color: gray;");
  hint->setToolTip(T("Example: *.example.com; test*\nAll that is filled in has to match. A directory's mask matches its subdirectories only with *: /home/*"));
  under->addWidget(currentRule); under->addStretch(1); under->addWidget(hint);
  if (p.hasRule) setRule(p.rule);
  hasRule->setChecked(p.hasRule);
  if (here != nullptr) QObject::connect(currentRule, &QPushButton::clicked, &d, [&] { setRule(*here); });

  auto * bb = new QDialogButtonBox(QDialogButtonBox::Ok | QDialogButtonBox::Cancel);
  auto * okButton = bb->button(QDialogButtonBox::Ok); okButton->setObjectName("dialogOk");
  lay->addWidget(bb);
  auto sync = [&] { okButton->setEnabled(!name->text().trimmed().isEmpty()); box->setEnabled(hasRule->isChecked()); };
  QObject::connect(name, &QLineEdit::textChanged, &d, sync); QObject::connect(hasRule, &QCheckBox::toggled, &d, sync); sync();
  name->setFocus();
  QObject::connect(bb, &QDialogButtonBox::rejected, &d, &QDialog::reject);
  QObject::connect(bb, &QDialogButtonBox::accepted, &d, [&] {
    const QString n = name->text().trimmed();
    std::string err; QString why;
    if (!engine::validatePresetName(s8(n), &err)) { appMessage(&d, d.windowTitle(), u8(err)); return; }
    const int other = indexOf(s, n);
    if (other >= 0 && !(mode == Mode::Edit && other == index))
    { name->setFocus(); appMessage(&d, d.windowTitle(), T("Transfer settings preset with description '%1' already exists.", n)); return; }
    if (!validateTransferSettings(frame->get(), &why)) { appMessage(&d, d.windowTitle(), why); return; }
    if (hasRule->isChecked() && !validRule(rule(), &why)) { appMessage(&d, d.windowTitle(), why); return; }
    d.accept();
  });
  if (execDialog(d, "transferpreset") != QDialog::Accepted) return false;
  p.name = s8(name->text().trimmed()); p.settings = frame->get();
  p.hasRule = hasRule->isChecked(); p.rule = p.hasRule ? rule() : engine::TransferRule();
  return true;
}
} // namespace

QWidget * preferencesPage(QDialog * dialog, std::shared_ptr<Store> s, const engine::TransferRule * hereIn)
{
  auto here = hereIn != nullptr ? std::make_shared<engine::TransferRule>(*hereIn) : std::shared_ptr<engine::TransferRule>();
  auto * page = new QWidget; auto * outer = new QVBoxLayout(page);
  auto * box = new QGroupBox(T("Transfer settings presets")); auto * lay = new QVBoxLayout(box); outer->addWidget(box, 1);
  auto * list = new QTreeWidget; list->setObjectName("presetList");
  list->setRootIsDecorated(false); list->setHeaderLabels({ T("Preset description"), T("Auto") });
  list->header()->setStretchLastSection(false); list->header()->setSectionResizeMode(0, QHeaderView::Stretch);
  auto * info = new QLabel; info->setWordWrap(true); info->setTextFormat(Qt::PlainText); info->setAlignment(Qt::AlignTop); info->setMinimumHeight(info->fontMetrics().height() * 4);
  auto button = [&](const QString & text, const char * name) { auto * b = new QPushButton(text); b->setObjectName(name); b->setAutoDefault(false); return b; };
  auto * add = button(T("&Add\xE2\x80\xA6"), "presetAdd"); auto * edit = button(T("&Edit\xE2\x80\xA6"), "presetEdit"); auto * dup = button(T("Du&plicate\xE2\x80\xA6"), "presetDuplicate");
  auto * remove = button(T("&Remove"), "presetRemove"); auto * up = button(T("&Up"), "presetUp"); auto * down = button(T("&Down"), "presetDown");
  auto * grid = new QGridLayout; grid->setColumnStretch(2, 1);
  grid->addWidget(add, 0, 0); grid->addWidget(edit, 0, 1); grid->addWidget(up, 0, 3); grid->addWidget(remove, 1, 0); grid->addWidget(dup, 1, 1); grid->addWidget(down, 1, 3);
  auto * announce = new QCheckBox(T("&Announce when transfer settings preset is autoselected")); announce->setObjectName("presetAnnounce"); announce->setChecked(s->announce);
  lay->addWidget(list, 1); lay->addWidget(info); lay->addLayout(grid); lay->addWidget(announce);
  QObject::connect(announce, &QCheckBox::toggled, page, [s](bool on) { s->announce = on; });

  auto row = [list] { return list->indexOfTopLevelItem(list->currentItem()); };       // 0 = Default
  auto sync = [=] {
    const int i = row(), n = (int)s->list.size();
    edit->setEnabled(i >= 0); dup->setEnabled(i >= 0); remove->setEnabled(i >= 1); up->setEnabled(i > 1); down->setEnabled(i >= 1 && i < n);
    announce->setEnabled(std::any_of(s->list.begin(), s->list.end(), [](const engine::TransferPreset & p) { return p.hasRule; }));
    if (i < 0) { info->clear(); return; }
    QString t = transferSummary(i == 0 ? s->standard : s->list[(size_t)i - 1].settings);
    if (i > 0 && s->list[(size_t)i - 1].hasRule) t += "\n" + T("Autoselection rule: %1", u8(engine::transferRuleInfo(s->list[(size_t)i - 1].rule, "; ")));
    info->setText(t);
  };
  auto fill = [=](int select) {
    { const QSignalBlocker block(list);
      list->clear();
      list->addTopLevelItem(new QTreeWidgetItem({ plainName(QString()), QString() }));
      for (const engine::TransferPreset & p : s->list) list->addTopLevelItem(new QTreeWidgetItem({ plainName(u8(p.name)), p.hasRule ? T("Yes") : T("No") }));
      list->setCurrentItem(list->topLevelItem(select)); }
    sync();
  };
  fill(0);
  QObject::connect(list, &QTreeWidget::currentItemChanged, page, sync);
  auto addEdit = [=](Mode mode) {        // TPreferencesDialog::AddEditCopyParam
    const int i = row();
    if (i == 0 && mode == Mode::Edit) { if (showTransferSettingsDialog(dialog, s->standard)) sync(); return; }
    engine::TransferPreset p;
    if (mode != Mode::Add && i >= 1) p = s->list[(size_t)i - 1];
    else if (mode == Mode::Duplicate) p.settings = s->standard;
    if (mode == Mode::Duplicate) p.name.clear();
    if (!presetDialog(dialog, *s, mode, mode == Mode::Edit ? i - 1 : -1, p, here.get())) return;
    int at = i - 1;                      // Add: before the selected one; Default selected, or a duplicate: at the end
    if (mode == Mode::Edit) s->list[(size_t)at] = p;
    else { if (at < 0 || mode == Mode::Duplicate) at = (int)s->list.size(); s->list.insert(s->list.begin() + at, p); }
    fill(at + 1);
  };
  auto move = [=](int by) { const int i = row() - 1; std::swap(s->list[(size_t)i], s->list[(size_t)(i + by)]); fill(i + by + 1); };
  auto removeRow = [=] { const int i = row(); if (i < 1) return; s->list.erase(s->list.begin() + i - 1); fill(qMin(i, (int)s->list.size())); };
  QObject::connect(add, &QPushButton::clicked, page, [=] { addEdit(Mode::Add); });
  QObject::connect(edit, &QPushButton::clicked, page, [=] { addEdit(Mode::Edit); });
  QObject::connect(dup, &QPushButton::clicked, page, [=] { addEdit(Mode::Duplicate); });
  QObject::connect(list, &QTreeWidget::itemDoubleClicked, page, [=] { addEdit(Mode::Edit); });
  QObject::connect(remove, &QPushButton::clicked, page, removeRow);
  QObject::connect(up, &QPushButton::clicked, page, [=] { move(-1); });
  QObject::connect(down, &QPushButton::clicked, page, [=] { move(1); });
  auto * del = new QShortcut(QKeySequence::Delete, list); del->setContext(Qt::WidgetShortcut); QObject::connect(del, &QShortcut::activated, page, removeRow);
  return page;
}

void fillToolbarMenu(QMenu * menu)
{
  menu->clear(); menu->setMinimumWidth(350);
  const int limits = engine::transferLimits(engine::TransferSide::Any);
  auto * text = new QLabel; text->setWordWrap(true); text->setTextFormat(Qt::PlainText); text->setMargin(6); text->setStyleSheet("color: gray;");
  text->setFixedWidth(350); text->setAlignment(Qt::AlignTop); text->setFixedHeight(text->fontMetrics().height() * 3 + 12);
  auto add = [&](const QString & name) {
    QAction * a = menu->addAction(name.isEmpty() ? T("&Default") : name); a->setObjectName("preset:" + (name.isEmpty() ? QString("Default") : plainName(name)));
    a->setCheckable(true); a->setChecked(indexOf(gStore, name) == indexOf(gStore, gCurrent));
    QObject::connect(a, &QAction::triggered, menu, [name] { choose(name); });
    QObject::connect(a, &QAction::hovered, text, [text, name, limits] { text->setText(transferSummary(settingsOf(gStore, name), limits)); });
  };
  add(QString());
  for (const engine::TransferPreset & p : gStore.list) add(u8(p.name));
  text->setText(transferSummary(settingsOf(gStore, gCurrent), limits));
  auto * w = new QWidgetAction(menu); w->setDefaultWidget(text); menu->addAction(w);
  menu->addSeparator();
  QObject::connect(menu->addAction(T("&Configure\xE2\x80\xA6")), &QAction::triggered, menu, [menu] { configure(menu->parentWidget() ? menu->parentWidget()->window() : nullptr); });
}
} // namespace presets

//--- the settings of one transfer -----------------------------------------------------
TransferChoice::TransferChoice(QDialog * dialog, bool canSetDefault, const std::function<int()> & limits)
  : QObject(dialog), FDialog(dialog), FCanSetDefault(canSetDefault), FLimits(limits), FSettings(engine::transferSettings()), FPreset(presets::current())
{
  FBox = new QGroupBox(T("Transfer settings")); auto * lay = new QVBoxLayout(FBox);
  FText = new QLabel; FText->setObjectName("transferInfo"); FText->setWordWrap(true); FText->setTextFormat(Qt::PlainText); lay->addWidget(FText);
  FButton = new QPushButton(T("Transfer settin&gs\xE2\x80\xA6")); FButton->setObjectName("transferSettings"); FButton->setAutoDefault(false);
  FList = new QPushButton(QString(QChar(0x25BE))); FList->setObjectName("transferList"); FList->setAutoDefault(false); FList->setFixedWidth(34);
  FList->setToolTip(T("Select transfer settings preset")); FList->setAccessibleName(FList->toolTip());
  FMenu = new QMenu(FList);
  connect(FList, &QPushButton::clicked, this, [this] { if (!uiScripted()) FMenu->popup(FList->mapToGlobal(QPoint(0, FList->height()))); });
  connect(FButton, &QPushButton::clicked, this, [this] { custom(); });
  connect(FMenu, &QMenu::aboutToShow, this, [this] { fillMenu(); });
  if (uiScripted()) fillMenu();                // WINSCP_DIALOG_SET finds its entries by name
  refresh();
}
void TransferChoice::refresh() { FText->setText(transferSummary(FSettings, FLimits())); }
void TransferChoice::custom() { if (showTransferSettingsDialog(FDialog, FSettings, FLimits())) refresh(); }
void TransferChoice::accepted()
{
  if (!FSetDefault) return;
  presets::Store s = presets::store(); s.standard = FSettings; presets::setStore(s);
}
void TransferChoice::fillMenu()                // CopyParamListPopup, CopyParamListPopupClick
{
  FMenu->clear();
  const int limits = FLimits();
  auto add = [&](const QString & text, const QString & name, const std::function<void()> & f) {
    QAction * a = FMenu->addAction(text); a->setObjectName(name); connect(a, &QAction::triggered, this, f); return a; };
  QAction * customize = add(T("Custo&m\xE2\x80\xA6"), "custom", [this] { custom(); }); customize->setCheckable(true);
  FMenu->setDefaultAction(customize);
  if (FCanSetDefault)
  { QAction * a = add(T("&Set as Default"), "setDefault", [this] { FSetDefault = !FSetDefault; }); a->setCheckable(true); a->setChecked(FSetDefault); }
  add(T("Save as &Preset\xE2\x80\xA6"), "savePreset", [this] {
    presets::Store s = presets::store();
    engine::TransferPreset p; p.settings = FSettings;
    if (!presets::presetDialog(FDialog, s, presets::Mode::Add, -1, p, nullptr)) return;
    s.list.push_back(p); presets::setStore(s);
    if (presets::settingsOf(s, u8(p.name)) == FSettings) FPreset = u8(p.name);    // saved as it is: it is the one selected now
  });
  if (FGenerate) add(T("&Generate Code\xE2\x80\xA6"), "generateCode", FGenerate);
  FMenu->addSection(T("Presets"));
  bool any = false;
  auto entry = [&](const QString & name) {
    const Settings x = presets::settingsOf(presets::store(), name);
    // "Binary" is all defaults, and still means something where there is another mode
    if (!name.isEmpty() && !engine::transferUsable(x, limits) && !(x == presets::settingsOf(presets::Store(), QString()) && (limits & (engine::tlMaskOnly | engine::tlNoMode)) == 0)) return;
    QAction * a = add(name.isEmpty() ? T("&Default") : name, "preset:" + (name.isEmpty() ? QString("Default") : presets::plainName(name)), [this, name] {
      FPreset = name; FSettings = presets::settingsOf(presets::store(), name); refresh(); });
    a->setCheckable(true); a->setChecked(FPreset == name && x == FSettings); any = any || a->isChecked();
  };
  entry(QString());
  for (const engine::TransferPreset & p : presets::store().list) entry(u8(p.name));
  customize->setChecked(!any);
  FMenu->addSeparator();
  add(T("&Configure\xE2\x80\xA6"), "configure", [this] {
    const bool matched = presets::settingsOf(presets::store(), FPreset) == FSettings;
    presets::configure(FDialog);
    if (matched && (FPreset.isEmpty() || presets::indexOf(presets::store(), FPreset) >= 0)) { FSettings = presets::settingsOf(presets::store(), FPreset); refresh(); }
  });
}
