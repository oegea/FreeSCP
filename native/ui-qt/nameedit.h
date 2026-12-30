//---------------------------------------------------------------------------
// nameedit.h - the field in which a file is renamed in the list of a panel, over its name (WinSCP: the list view's EditCaption).
//
// Enter and a click elsewhere take the name, Escape does not. Nothing typed in it gets to the list or to the commands of the window: F8 there
// would delete the file. Another window in front (a question of a transfer, another application) ends nothing.
//---------------------------------------------------------------------------
#ifndef WINSCP_UIQT_NAMEEDIT_H
#define WINSCP_UIQT_NAMEEDIT_H

#include <QEvent>
#include <QFocusEvent>
#include <QKeyEvent>
#include <QLineEdit>
#include <functional>

class NameEdit : public QLineEdit
{
public:
  std::function<void(bool take, bool byKey)> onEnd;        // called once

  using QLineEdit::QLineEdit;
  void end(bool take, bool byKey) { if (FEnded) return; FEnded = true; if (onEnd) onEnd(take, byKey); }

protected:
  bool event(QEvent * ev) override
  {
    if (ev->type() == QEvent::ShortcutOverride) { ev->accept(); return true; }
    if (ev->type() == QEvent::KeyPress)
      if (const int k = static_cast<QKeyEvent *>(ev)->key(); k == Qt::Key_Tab || k == Qt::Key_Backtab) { ev->accept(); return true; }
    return QLineEdit::event(ev);
  }
  void keyPressEvent(QKeyEvent * ev) override
  {
    if (ev->key() == Qt::Key_Escape) end(false, true);
    else if (ev->key() == Qt::Key_Return || ev->key() == Qt::Key_Enter) end(true, true);
    else QLineEdit::keyPressEvent(ev);
    ev->accept();
  }
  void focusOutEvent(QFocusEvent * ev) override
  {
    QLineEdit::focusOutEvent(ev);
    if (ev->reason() != Qt::ActiveWindowFocusReason && ev->reason() != Qt::PopupFocusReason && ev->reason() != Qt::MenuBarFocusReason) end(true, false);
  }

private:
  bool FEnded = false;
};

#endif
