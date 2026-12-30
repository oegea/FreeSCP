//---------------------------------------------------------------------------
// editor.cpp — see editor.h.
//---------------------------------------------------------------------------
#include "editor.h"

#include <QAction>
#include <QCheckBox>
#include <QCloseEvent>
#include <QFontDatabase>
#include <QHBoxLayout>
#include <QInputDialog>
#include <QLabel>
#include <QLineEdit>
#include <QActionGroup>
#include <QMenu>
#include <QPlainTextEdit>
#include <QPushButton>
#include <QSettings>
#include <QStatusBar>
#include <QStringConverter>
#include <QTextBlock>
#include <QTextCursor>
#include <QTextDocument>
#include <QToolBar>
#include <QToolButton>
#include <QVBoxLayout>

#include "icons.h"
#include "uicommon.h"
#include "uioptions.h"

using editorlogic::Encoding;
using editorlogic::Eol;

EditorWindow * EditorWindow::create(QWidget * parent, const QString & title, const QByteArray & bytes, QString * refusal)
{
  auto * w = new EditorWindow(parent, title);
  if (!w->load(bytes, refusal)) { delete w; return nullptr; }
  return w;
}

EditorWindow::EditorWindow(QWidget * parent, const QString & title) : QMainWindow(parent), FBase(title)
{
  setAttribute(Qt::WA_DeleteOnClose);
  auto * central = new QWidget;
  auto * lay = new QVBoxLayout(central);
  lay->setContentsMargins(0, 0, 0, 0); lay->setSpacing(0);
  FEdit = new QPlainTextEdit;
  FEdit->setFrameShape(QFrame::NoFrame);
  lay->addWidget(FEdit, 1);

  // --- find / replace bar (hidden until asked for) ---
  FFindBar = new QWidget;
  auto * fl = new QVBoxLayout(FFindBar);
  fl->setContentsMargins(6, 4, 6, 4); fl->setSpacing(4);
  auto * row1 = new QHBoxLayout;
  FFindEdit = new QLineEdit; FFindEdit->setObjectName("find"); FFindEdit->setPlaceholderText(T("Find"));
  FCase = new QCheckBox(T("&Case sensitive"));
  auto * nextBtn = new QPushButton(T("Find &Next")); auto * prevBtn = new QPushButton(T("Find &Previous"));
  auto * closeBtn = new QToolButton; closeBtn->setIcon(appIcon("delete")); closeBtn->setAutoRaise(true); closeBtn->setToolTip(T("Close (Esc)"));
  row1->addWidget(new QLabel(T("Find:"))); row1->addWidget(FFindEdit, 1); row1->addWidget(FCase); row1->addWidget(nextBtn); row1->addWidget(prevBtn); row1->addWidget(closeBtn);
  fl->addLayout(row1);
  FReplaceRow = new QWidget;
  auto * row2 = new QHBoxLayout(FReplaceRow); row2->setContentsMargins(0, 0, 0, 0);
  FReplaceEdit = new QLineEdit; FReplaceEdit->setObjectName("replace"); FReplaceEdit->setPlaceholderText(T("Replace with"));
  auto * replBtn = new QPushButton(T("&Replace")); auto * replAllBtn = new QPushButton(T("Replace &All"));
  row2->addWidget(new QLabel(T("Replace:"))); row2->addWidget(FReplaceEdit, 1); row2->addWidget(replBtn); row2->addWidget(replAllBtn);
  fl->addWidget(FReplaceRow);
  FFindBar->setStyleSheet("QWidget#findbar { border-top:1px solid palette(mid); }"); FFindBar->setObjectName("findbar");
  FFindBar->hide();
  lay->addWidget(FFindBar);
  setCentralWidget(central);

  auto notFound = [this](const QString & what) { statusBar()->showMessage(T("\"%1\" was not found", what), 4000); };
  connect(nextBtn, &QPushButton::clicked, this, [this, notFound] { if (!findNext(FFindEdit->text(), FCase->isChecked())) notFound(FFindEdit->text()); });
  connect(prevBtn, &QPushButton::clicked, this, [this, notFound] { if (!findNext(FFindEdit->text(), FCase->isChecked(), true)) notFound(FFindEdit->text()); });
  connect(FFindEdit, &QLineEdit::returnPressed, this, [this, notFound] { if (!findNext(FFindEdit->text(), FCase->isChecked())) notFound(FFindEdit->text()); });
  connect(closeBtn, &QToolButton::clicked, this, [this] { FFindBar->hide(); FEdit->setFocus(); });
  connect(replBtn, &QPushButton::clicked, this, [this, notFound] {
    // replace the current match (if the selection is one), then move to the next
    QTextCursor c = FEdit->textCursor();
    const Qt::CaseSensitivity cs = FCase->isChecked() ? Qt::CaseSensitive : Qt::CaseInsensitive;
    if (c.hasSelection() && QString::compare(c.selectedText(), FFindEdit->text(), cs) == 0) c.insertText(FReplaceEdit->text());
    if (!findNext(FFindEdit->text(), FCase->isChecked())) notFound(FFindEdit->text());
  });
  connect(replAllBtn, &QPushButton::clicked, this, [this] {
    const int n = replaceAll(FFindEdit->text(), FReplaceEdit->text(), FCase->isChecked());
    statusBar()->showMessage(QString("%1 occurrence(s) replaced").arg(n), 4000);
  });

  // --- toolbar, in the order of WinSCP's editor ---
  auto * tb = addToolBar(T("Editor")); tb->setMovable(false); tb->setIconSize(QSize(16, 16));
  tb->setToolButtonStyle(Qt::ToolButtonTextBesideIcon);
  auto add = [&](const QString & icon, const QString & text, const QKeySequence & key, const std::function<void()> & fn, bool showText = false) {
    QAction * a = tb->addAction(appIcon(icon), text);
    if (!key.isEmpty()) { a->setShortcut(key); a->setToolTip(text + " (" + key.toString(QKeySequence::NativeText) + ")"); }
    if (!showText) a->setPriority(QAction::LowPriority);      // icon only
    connect(a, &QAction::triggered, this, fn);
    return a;
  };
  add("save", T("Save"), QKeySequence::Save, [this] { save(); }, true);
  add("refresh", T("Reload"), QKeySequence(Qt::CTRL | Qt::Key_R), [this] { reload(); });
  tb->addSeparator();
  add("cut", T("Cut"), QKeySequence::Cut, [this] { FEdit->cut(); });
  add("copy", T("Copy"), QKeySequence::Copy, [this] { FEdit->copy(); });
  add("paste", T("Paste"), QKeySequence::Paste, [this] { FEdit->paste(); });
  tb->addSeparator();
  QAction * undo = add("undo", T("Undo"), QKeySequence::Undo, [this] { FEdit->undo(); });
  QAction * redo = add("redo", T("Redo"), QKeySequence::Redo, [this] { FEdit->redo(); });
  undo->setEnabled(false); redo->setEnabled(false);
  connect(FEdit, &QPlainTextEdit::undoAvailable, undo, &QAction::setEnabled);
  connect(FEdit, &QPlainTextEdit::redoAvailable, redo, &QAction::setEnabled);
  tb->addSeparator();
  add("find", T("Find"), QKeySequence::Find, [this] { showFindBar(false); }, true);
#ifdef Q_OS_MACOS
  const QKeySequence replaceKey(Qt::CTRL | Qt::ALT | Qt::Key_F);     // Cmd+H hides the application
#else
  const QKeySequence replaceKey(Qt::CTRL | Qt::Key_H);
#endif
  add("replace", T("Replace"), replaceKey, [this] { showFindBar(true); });
  add("forward", T("Find Next"), QKeySequence(Qt::Key_F3), [this, notFound] {
    if (FFindEdit->text().isEmpty()) showFindBar(false);
    else if (!findNext(FFindEdit->text(), FCase->isChecked())) notFound(FFindEdit->text());
  });
  add("goto", T("Go to Line"), QKeySequence(Qt::CTRL | Qt::Key_G), [this] {
    bool ok = false;
    const int n = QInputDialog::getInt(this, T("Go to line"), T("Line number:"), FEdit->textCursor().blockNumber() + 1, 1, qMax(1, FEdit->blockCount()), 1, &ok);
    if (ok) goToLine(n);
  });
  tb->addSeparator();
  auto * enc = new QToolButton; enc->setObjectName("encoding"); enc->setText(T("Encoding") + "   "); enc->setToolTip(T("Change file encoding"));
  enc->setToolButtonStyle(Qt::ToolButtonTextOnly);      // (the blanks: room for the arrow) enc->setPopupMode(QToolButton::InstantPopup); enc->setFocusPolicy(Qt::NoFocus);
  FEncodings = new QMenu(enc); enc->setMenu(FEncodings);
  connect(FEncodings, &QMenu::aboutToShow, this, [this] { fillEncodings(); });
  tb->addWidget(enc);
  tb->addSeparator();
  QAction * wrap = tb->addAction(appIcon("wrap"), T("Word Wrap")); wrap->setCheckable(true);
  wrap->setToolTip(T("Word wrap")); wrap->setPriority(QAction::LowPriority);     // no shortcut: Ctrl/Cmd+W closes windows
  connect(wrap, &QAction::toggled, this, [this](bool w) {
    FEdit->setLineWrapMode(w ? QPlainTextEdit::WidgetWidth : QPlainTextEdit::NoWrap);
    if (w != gUi.editorWordWrap) { gUi.editorWordWrap = w; QSettings().setValue("editor/wordWrap", w); }     // as in WinSCP: for the next one, too
  });
  FWrap = wrap;
  applyOptions();
  auto * esc = new QAction(this); esc->setShortcut(Qt::Key_Escape);
  // As in WinSCP Escape and F10 close it (after the question, if it was changed) - the search bar first, if it is there
  connect(esc, &QAction::triggered, this, [this] { if (FFindBar->isVisible()) { FFindBar->hide(); FEdit->setFocus(); } else close(); });
  addAction(esc);
  auto * leave = new QAction(this); leave->setShortcuts({ QKeySequence(Qt::Key_F10), QKeySequence(Qt::CTRL | Qt::Key_W) });
  connect(leave, &QAction::triggered, this, [this] { close(); });
  addAction(leave);

  // --- status bar: position on the left, encoding and line endings on the right ---
  FPos = new QLabel; FEnc = new QLabel;
  statusBar()->addWidget(FPos, 1);
  statusBar()->addPermanentWidget(FEnc);
  connect(FEdit, &QPlainTextEdit::cursorPositionChanged, this, [this] { updateStatus(); });
  connect(FEdit->document(), &QTextDocument::modificationChanged, this, [this](bool) { updateTitle(); });
  resize(820, 600);
}

QFont defaultEditorFont()
{
  QFont f = QFontDatabase::systemFont(QFontDatabase::FixedFont);
  if (f.pointSizeF() < 11) f.setPointSizeF(11);
  return f;
}

void EditorWindow::applyOptions()
{
  QFont f = defaultEditorFont();
  if (!gUi.editorFontName.isEmpty()) { f = QFont(gUi.editorFontName); f.setPointSize(qBound(4, gUi.editorFontSize, 96)); }
  FEdit->setFont(f);
  FEdit->setTabStopDistance(qBound(1, gUi.editorTabSize, 99) * QFontMetricsF(f).horizontalAdvance(' '));
  QPalette p;
  if (gUi.editorBackground >= 0)
  {
    const QColor c = QColor(QRgb(gUi.editorBackground)); p.setColor(QPalette::Base, c);
    p.setColor(QPalette::Text, c.lightness() < 128 ? Qt::white : Qt::black);     // the theme's text need not be readable on it
  }
  if (gUi.editorTextColor >= 0) p.setColor(QPalette::Text, QColor(QRgb(gUi.editorTextColor)));
  FEdit->setPalette(p);
  FEdit->setLineWrapMode(gUi.editorWordWrap ? QPlainTextEdit::WidgetWidth : QPlainTextEdit::NoWrap); FWrap->setChecked(gUi.editorWordWrap);
}

QString EditorWindow::look() const
{
  const QPalette p = FEdit->palette();
  return QString("font=%1 %2 text=%3 background=%4 tab=%5 wrap=%6").arg(FEdit->font().family()).arg(FEdit->font().pointSize())
    .arg(p.color(QPalette::Text).name(), p.color(QPalette::Base).name())
    .arg(qRound(FEdit->tabStopDistance() / QFontMetricsF(FEdit->font()).horizontalAdvance(' '))).arg(FEdit->lineWrapMode() != QPlainTextEdit::NoWrap ? 1 : 0);
}

bool EditorWindow::load(const QByteArray & bytes, QString * refusal)
{
  const std::string raw(bytes.constData(), static_cast<size_t>(bytes.size()));
  const editorlogic::FileKind k = editorlogic::detect(raw, gUi.editorEncoding == 1 ? Encoding::Latin1 : Encoding::Utf8);
  if (k.binary)
  {
    if (refusal) *refusal = T("This does not look like a text file. The editor only opens text files, because saving would change a binary file.");
    return false;
  }
  return show_(bytes, k, refusal);
}

bool EditorWindow::show_(const QByteArray & bytes, const editorlogic::FileKind & k, QString * refusal)
{
  const QByteArray body = bytes.mid(static_cast<qsizetype>(k.bomSize));
  QString text;
  switch (k.encoding)
  {
    case Encoding::Utf8: case Encoding::Utf8Bom: text = QString::fromUtf8(body); break;
    case Encoding::Latin1: text = QString::fromLatin1(body); break;
    case Encoding::Utf16LE: { QStringDecoder d(QStringConverter::Utf16LE); text = d(body); break; }
    case Encoding::Utf16BE: { QStringDecoder d(QStringConverter::Utf16BE); text = d(body); break; }
  }
  // (the document has these for itself, and would give back line ends)
  if (text.contains(QChar::ParagraphSeparator) || text.contains(QChar(0xFDD0)) || text.contains(QChar(0xFDD1)))
  {
    if (refusal) *refusal = T("The file contains special characters (paragraph separators) this editor would change. Open it with another editor.");
    return false;
  }
  text.replace("\r\n", "\n"); text.replace('\r', '\n');
  FKind = k; FBytes = bytes;
  FEdit->setPlainText(text);
  FEdit->document()->setModified(false);
  updateTitle(); updateStatus();
  return true;
}

QString EditorWindow::text() const
{
  // toRawText(): toPlainText() turns no-break spaces into spaces, i.e. it would change the file.
  QString t = FEdit->document()->toRawText();
  t.replace(QChar::ParagraphSeparator, QChar('\n'));
  return t;
}

void EditorWindow::setText(const QString & text)
{
  QTextCursor c(FEdit->document());
  c.beginEditBlock(); c.select(QTextCursor::Document); c.insertText(text); c.endEditBlock();
}

bool EditorWindow::isModified() const { return FEdit->document()->isModified(); }

QByteArray EditorWindow::encoded(bool * cancelled)
{
  if (cancelled) *cancelled = false;
  QString t = text();
  if (FKind.encoding == Encoding::Latin1)
  {
    bool fits = true;
    for (const QChar ch : t) if (ch.unicode() > 0xFF) { fits = false; break; }
    if (!fits)
    {
      // typed or pasted text the file's encoding cannot hold
      const auto r = appMessage(this, T("Save"), T("The file is encoded in ISO-8859-1, but the text now contains characters that encoding "
                                              "does not have.\n\nSave it as UTF-8 instead?"), QMessageBox::Yes | QMessageBox::Cancel, QMessageBox::Yes);
      if (r != QMessageBox::Yes) { if (cancelled) *cancelled = true; return QByteArray(); }
      FKind.encoding = Encoding::Utf8;
    }
  }
  if (FKind.mixedEol)
  {
    // the file had several kinds of line ending; the editor works with one
    const auto r = appMessage(this, T("Save"), T("This file mixes different line endings. Saving writes %1 on every line.\n\nSave it?", editorlogic::eolName(FKind.eol)), QMessageBox::Yes | QMessageBox::Cancel, QMessageBox::Yes);
    if (r != QMessageBox::Yes) { if (cancelled) *cancelled = true; return QByteArray(); }
    FKind.mixedEol = false;
  }
  if (FKind.eol == Eol::CrLf) t.replace("\n", "\r\n");
  else if (FKind.eol == Eol::Cr) t.replace('\n', '\r');
  QByteArray out;
  switch (FKind.encoding)
  {
    case Encoding::Utf8: out = t.toUtf8(); break;
    case Encoding::Utf8Bom: out = QByteArray("\xEF\xBB\xBF") + t.toUtf8(); break;
    case Encoding::Latin1: out = t.toLatin1(); break;
    case Encoding::Utf16LE: { QStringEncoder e(QStringConverter::Utf16LE); out = QByteArray("\xFF\xFE", 2) + QByteArray(e(t)); break; }
    case Encoding::Utf16BE: { QStringEncoder e(QStringConverter::Utf16BE); out = QByteArray("\xFE\xFF", 2) + QByteArray(e(t)); break; }
  }
  return out;
}

bool EditorWindow::save()
{
  bool cancelled = false;
  const QByteArray bytes = encoded(&cancelled);
  if (cancelled || !onSave || !onSave(bytes)) return false;
  FBytes = bytes;
  FEdit->document()->setModified(false);
  updateTitle(); updateStatus();
  return true;
}

void EditorWindow::fillEncodings()
{
  FEncodings->clear();
  auto * group = new QActionGroup(FEncodings);
  auto add = [&](Encoding e, const QString & hint) {
    QAction * a = FEncodings->addAction(editorlogic::encodingName(e)); a->setToolTip(hint); a->setCheckable(true); group->addAction(a);
    a->setChecked(editorlogic::sameChoice(FKind.encoding, e));
    connect(a, &QAction::triggered, this, [this, e] { changeEncoding(e); });
  };
  // WinSCP's two: the system's (here ISO-8859-1), UTF-8. What a file of another kind is, is shown.
  add(Encoding::Latin1, T("Default system encoding")); add(Encoding::Utf8, T("UTF-8 encoding"));
  if (FKind.encoding == Encoding::Utf16LE || FKind.encoding == Encoding::Utf16BE) add(FKind.encoding, "");
}

QString EditorWindow::encodingMenu() const
{
  emit FEncodings->aboutToShow();
  QStringList out; for (const QAction * a : FEncodings->actions()) out << (a->isChecked() ? "*" : "") + a->text();
  return out.join(", ");
}

bool EditorWindow::changeEncoding(Encoding encoding)
{
  if (editorlogic::sameChoice(FKind.encoding, encoding)) return true;
  if (isModified() && appMessage(this, T("Confirm"), T("File was modified. Changes will be lost, if file is reloaded using different encoding. Continue?"),
                                 QMessageBox::Ok | QMessageBox::Cancel, QMessageBox::Ok, QMessageBox::Cancel) != QMessageBox::Ok) return false;
  editorlogic::FileKind k;
  QString why;
  const int line = FEdit->textCursor().blockNumber() + 1;
  // what is not text in it stays as it is: with replacement characters it would be damaged by the next save
  if (!editorlogic::readAs(FBytes.toStdString(), encoding, k) || !show_(FBytes, k, &why))
  {
    appMessage(this, T("Error"), T("Error loading file '%1' using '%2' encoding.", FBase.section("  ", 0, 0), editorlogic::encodingName(encoding)) + (why.isEmpty() ? QString() : "\n\n" + why));
    return false;
  }
  FChosen = true;
  goToLine(line);
  return true;
}

bool EditorWindow::reload()
{
  if (!onReload) return false;
  if (isModified() && appMessage(this, T("Reload"), T("Discard the changes and read the file again?"),
                                 QMessageBox::Yes | QMessageBox::No, QMessageBox::Yes) != QMessageBox::Yes) return false;
  QByteArray bytes; QString error;
  if (!onReload(bytes, &error)) { appMessage(this, T("Reload"), T("The file could not be read again:\n\n%1", error)); return false; }
  const int line = FEdit->textCursor().blockNumber() + 1;
  QString refusal;
  // in the encoding the user has chosen; without one, or if it is not in that anymore, in what it is now
  editorlogic::FileKind k;
  const bool same = FChosen && editorlogic::readAs(bytes.toStdString(), FKind.encoding, k) && show_(bytes, k, &refusal);
  if (!same && !load(bytes, &refusal)) { appMessage(this, T("Reload"), refusal); return false; }
  goToLine(line);
  statusBar()->showMessage(T("Reloaded"), 3000);
  return true;
}

bool EditorWindow::findNext(const QString & what, bool caseSensitive, bool backward)
{
  if (what.isEmpty()) return false;
  QTextDocument::FindFlags flags;
  if (caseSensitive) flags |= QTextDocument::FindCaseSensitively;
  if (backward) flags |= QTextDocument::FindBackward;
  if (FEdit->find(what, flags)) return true;
  // wrap around
  QTextCursor saved = FEdit->textCursor();
  FEdit->moveCursor(backward ? QTextCursor::End : QTextCursor::Start);
  if (FEdit->find(what, flags)) return true;
  FEdit->setTextCursor(saved);
  return false;
}

int EditorWindow::replaceAll(const QString & what, const QString & with, bool caseSensitive)
{
  if (what.isEmpty()) return 0;
  QTextDocument::FindFlags flags;
  if (caseSensitive) flags |= QTextDocument::FindCaseSensitively;
  int n = 0;
  QTextCursor edit(FEdit->document());
  edit.beginEditBlock();                       // one undo step
  QTextCursor c(FEdit->document());
  for (;;)
  {
    c = FEdit->document()->find(what, c, flags);
    if (c.isNull()) break;
    c.insertText(with);                        // the cursor ends after the inserted text: no endless loop when `with` contains `what`
    ++n;
  }
  edit.endEditBlock();
  return n;
}

void EditorWindow::goToLine(int line)
{
  const QTextBlock b = FEdit->document()->findBlockByNumber(qBound(1, line, qMax(1, FEdit->blockCount())) - 1);
  if (!b.isValid()) return;
  QTextCursor c(b);
  FEdit->setTextCursor(c); FEdit->centerCursor(); FEdit->setFocus();
}

void EditorWindow::showFindBar(bool withReplace)
{
  FReplaceRow->setVisible(withReplace);
  FFindBar->show();
  const QString sel = FEdit->textCursor().selectedText();
  if (!sel.isEmpty() && !sel.contains(QChar::ParagraphSeparator)) FFindEdit->setText(sel);
  FFindEdit->setFocus(); FFindEdit->selectAll();
}

QString EditorWindow::info() const
{
  const QTextCursor c = FEdit->textCursor();
  return QString("encoding=%1 eol=%2%7 lines=%3 modified=%4 line=%5 column=%6")
    .arg(editorlogic::encodingName(FKind.encoding), editorlogic::eolName(FKind.eol)).arg(FEdit->blockCount())
    .arg(isModified() ? 1 : 0).arg(c.blockNumber() + 1).arg(c.positionInBlock() + 1).arg(FKind.mixedEol ? "(mixed)" : "");
}

void EditorWindow::updateTitle() { setWindowTitle((isModified() ? "* " : "") + FBase); }

void EditorWindow::updateStatus()
{
  const QTextCursor c = FEdit->textCursor();
  QString ch;
  const QString block = c.block().text();
  if (c.positionInBlock() < block.size())
  {
    const uint cp = block.at(c.positionInBlock()).unicode();
    ch = "   " + T("Character: %1 (0x%2)", cp, QString::number(cp, 16).toUpper().rightJustified(2, QChar('0')));
  }
  FPos->setText(T("Line: %1/%2", c.blockNumber() + 1, FEdit->blockCount()) + "   " + T("Column: %1", c.positionInBlock() + 1) + ch);
  FEnc->setText(T("Encoding: %1", editorlogic::encodingName(FKind.encoding)) + "   " + (FKind.mixedEol ? T("%1 (mixed)", editorlogic::eolName(FKind.eol)) : QString(editorlogic::eolName(FKind.eol))));
}

void EditorWindow::closeEvent(QCloseEvent * e)
{
  if (isModified())
  {
    const auto r = appMessage(this, T("Editor"), T("The file \"%1\" was modified. Save the changes?", FBase.section("  ", 0, 0)),
                              QMessageBox::Save | QMessageBox::Discard | QMessageBox::Cancel, QMessageBox::Save);
    if (r == QMessageBox::Cancel) { e->ignore(); return; }
    if (r == QMessageBox::Save && !save()) { e->ignore(); return; }
  }
  e->accept();
}
