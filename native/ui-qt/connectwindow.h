//---------------------------------------------------------------------------
// connectwindow.h - the window shown while a session opens (WinSCP's Authenticate form,
// source/forms/Authenticate.cpp): the steps of the login as the engine reports them, the time it has
// taken, and Cancel.
//
// It is application-modal and shown without exec(): connect() runs on the UI thread and keeps the
// window alive through the engine's GUI pump (engine::setGuiPump). Authentication prompts and the
// server-identity question open on top of it.
//---------------------------------------------------------------------------
#ifndef WINSCP_UIQT_CONNECTWINDOW_H
#define WINSCP_UIQT_CONNECTWINDOW_H

#include "uicommon.h"
#include <QDialog>
#include <QListWidget>
#include <QLabel>
#include <QPushButton>
#include <QVBoxLayout>
#include <QHBoxLayout>
#include <QElapsedTimer>
#include <QTimer>
#include <QCloseEvent>
#include <functional>

class ConnectWindow : public QDialog
{
public:
  // onCancel is called once, when Cancel is pressed (or the window is closed)
  ConnectWindow(QWidget * parent, const QString & session, std::function<void()> onCancel)
    : QDialog(parent), FOnCancel(std::move(onCancel))
  {
    setWindowTitle(session + " - FreeSCP");
    setWindowModality(Qt::ApplicationModal);
    setObjectName("connectWindow");
    auto * v = new QVBoxLayout(this);
    FSteps = new QListWidget(this);
    FSteps->setObjectName("connectSteps");
    FSteps->setSelectionMode(QAbstractItemView::NoSelection);
    FSteps->setFocusPolicy(Qt::NoFocus);
    FSteps->setMinimumSize(380, 150);
    v->addWidget(FSteps);
    auto * h = new QHBoxLayout();
    FElapsed = new QLabel(this);
    FElapsed->setObjectName("connectElapsed");
    h->addWidget(FElapsed, 1);
    FCancel = new QPushButton(T("Cancel"), this);
    FCancel->setObjectName("connectCancel");
    h->addWidget(FCancel);
    v->addLayout(h);
    QObject::connect(FCancel, &QPushButton::clicked, this, [this] { cancel(); });
    FClock.start();
    showElapsed();
    QObject::connect(&FTick, &QTimer::timeout, this, [this] { showElapsed(); });
    FTick.start(1000);
  }

  void addStep(const QString & text)
  {
    // the engine reports some steps twice (e.g. once for the tunnel): list each once in a row
    if (FSteps->count() > 0 && FSteps->item(FSteps->count() - 1)->text() == text) return;
    FSteps->addItem(text);
    FSteps->scrollToBottom();
    if (uiScripted()) fprintf(stderr, "[connecting] %s\n", text.toUtf8().constData());
  }
  bool cancelled() const { return FCancelled; }
  QStringList steps() const
  {
    QStringList r;
    for (int i = 0; i < FSteps->count(); i++) r << FSteps->item(i)->text();
    return r;
  }
  void cancel()
  {
    if (FCancelled) return;
    FCancelled = true;
    FCancel->setEnabled(false);
    addStep(T("Cancelling\xE2\x80\xA6"));
    if (FOnCancel) FOnCancel();
  }

protected:
  void closeEvent(QCloseEvent * e) override { e->ignore(); cancel(); }   // closed while connecting = Cancel
  void reject() override { cancel(); }                                    // Esc

private:
  void showElapsed()
  {
    const qint64 s = FClock.elapsed() / 1000;
    FElapsed->setText(T("Elapsed: %1:%2", s / 60, QString::number(s % 60).rightJustified(2, '0')));
  }

  std::function<void()> FOnCancel;
  QListWidget * FSteps = nullptr;
  QLabel * FElapsed = nullptr;
  QPushButton * FCancel = nullptr;
  QElapsedTimer FClock;
  QTimer FTick;
  bool FCancelled = false;
};

#endif
