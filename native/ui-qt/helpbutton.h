//---------------------------------------------------------------------------
// helpbutton.h - the Help button of the dialogs WinSCP has one in, and F1: they open the page about it in the browser (helppages.h).
//---------------------------------------------------------------------------
#ifndef WINSCP_UIQT_HELPBUTTON_H
#define WINSCP_UIQT_HELPBUTTON_H

#include <QDesktopServices>
#include <QDialog>
#include <QDialogButtonBox>
#include <QGuiApplication>
#include <QPushButton>
#include <QShortcut>
#include <QUrl>

#include "helppages.h"
#include "translate.h"

bool uiScripted();

namespace helpbutton
{
inline void open(QWidget * dialog, const QString & name)
{
  const QWidget * pages = dialog->findChild<QWidget *>("navPages");
  const QString url = QString::fromStdString(helppages::url(name.toStdString(), pages != nullptr ? pages->property("pageName").toString().toStdString() : std::string()));
  if (url.isEmpty()) return;
  if (uiScripted() || QGuiApplication::platformName() == "offscreen") { fprintf(stdout, "[help] %s\n", url.toUtf8().constData()); fflush(stdout); return; }
  QDesktopServices::openUrl(QUrl(url));
}
// `own`: the button where the dialog has its own arrangement of them; else it goes into its QDialogButtonBox.
inline void attach(QDialog & d, const QString & name, QPushButton * own = nullptr)
{
  if (helppages::url(name.toStdString()).empty() || d.findChild<QShortcut *>("helpKey") != nullptr) return;
  auto * key = new QShortcut(QKeySequence(Qt::Key_F1), &d); key->setObjectName("helpKey");
  QObject::connect(key, &QShortcut::activated, &d, [&d, name] { open(&d, name); });
  const QList<QDialogButtonBox *> boxes = d.findChildren<QDialogButtonBox *>();
  QPushButton * b = own != nullptr ? own : boxes.isEmpty() ? nullptr : boxes.last()->addButton(QDialogButtonBox::Help);
  if (b == nullptr) return;
  b->setText(T("Help")); b->setObjectName("helpButton"); b->setAutoDefault(false);
  QObject::connect(b, &QPushButton::clicked, &d, [&d, name] { open(&d, name); });
}
}

#endif
