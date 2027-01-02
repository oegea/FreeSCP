//---------------------------------------------------------------------------
// ScriptShim.h — what WinSCP's ConsoleRunner.cpp and SynchronizeController.cpp take from its Windows interface, as little as they need.
// Only for those two (../CMakeLists.txt, ../scriptrunner.cpp).
//---------------------------------------------------------------------------
#ifndef WINSCP_UIQT_SCRIPTSHIM_H
#define WINSCP_UIQT_SCRIPTSHIM_H
#include <CorePCH.h>
#include <functional>
#include <thread>
#include <StrUtils.hpp>
#include "CoreMain.h"
#include "Interface.h"
#include "TextsCore.h"
#include "TextsWin.h"
#include "Terminal.h"
#include "Queue.h"
#include "SessionInfo.h"
#include "Script.h"
#include "DiscMon.hpp"

// Waiting for something to happen: the watched directories are looked at here
struct TScriptApplication : public TComponent
{
  void HandleMessage() { std::this_thread::sleep_for(std::chrono::milliseconds(50)); TDiscMonitor::Poll(); }
};
extern TScriptApplication * Application;
struct TTimer
{
  explicit TTimer(TComponent *) {}
  std::function<void(TObject *)> OnTimer; int Interval = 0; bool Enabled = false;
};
// The settings of transfers: the "Default" ones of Preferences, as in WinSCP (which says so if they are not the factory's); with -ini the factory's.
struct TScriptGUIConfiguration
{
  TCopyParamType DefaultCopyParam;
  int SynchronizeParams = TTerminal::spNoConfirmation | TTerminal::spPreviewChanges;
  int MaxWatchDirectories = 500;
  int KeepUpToDateChangeDelay = 500;
};
// (not the presets' variable of this name, GUIConfiguration.cpp)
#define GUIConfiguration ScriptGUIConfiguration
extern TScriptGUIConfiguration * GUIConfiguration;
struct TScriptWinConfiguration
{
  std::function<void()> OnMasterPasswordPrompt;
  bool ValidateMasterPassword(const UnicodeString & Password);
  void SetMasterPassword(const UnicodeString & Password);
};
extern TScriptWinConfiguration * WinConfiguration;
const int soRecurse = 0x01, soSynchronize = 0x02;       // GUIConfiguration.h
// Delphi's Pos with the place to start from
inline int Pos(const UnicodeString & SubStr, const UnicodeString & S, int Offset) { return PosEx(SubStr, S, Offset); }
// (lines up what is behind a tab in several lines, for the fingerprints of certificates; here each tab is a blank)
inline void ApplyTabs(UnicodeString & Text, wchar_t Padding, void *, void *) { Text = ReplaceStr(Text, L"\t", UnicodeString(Padding, 1)); }
UnicodeString __fastcall FormatMainFormCaption(const UnicodeString & Caption);

//--- WinInterface.h ---
enum TConsoleFlag { cfLimitedOutput, cfLiveOutput, cfNoInteractiveInput, cfInteractive, cfCommandLineOnly, cfWantsProgress, cfStdOut, cfStdIn };
class TConsole
{
public:
  virtual __fastcall ~TConsole() {}
  virtual void __fastcall Print(UnicodeString Str, bool FromBeginning = false, bool Error = false) = 0;
  void __fastcall PrintLine(const UnicodeString & Str = UnicodeString(), bool Error = false) { Print(Str + L"\n", false, Error); }
  virtual bool __fastcall Input(UnicodeString & Str, bool Echo, unsigned int Timer) = 0;
  virtual int __fastcall Choice(UnicodeString Options, int Cancel, int Break, int Continue, int Timeouted, bool Timeouting, unsigned int Timer, UnicodeString Message) = 0;
  virtual bool __fastcall HasFlag(TConsoleFlag Flag) const = 0;
  virtual bool __fastcall PendingAbort() = 0;
  virtual void __fastcall SetTitle(UnicodeString Title) = 0;
  virtual void __fastcall WaitBeforeExit() = 0;
  virtual void __fastcall Progress(TScriptProgress & Progress) = 0;
  virtual void __fastcall TransferOut(const unsigned char * Data, size_t Len) = 0;
  virtual size_t __fastcall TransferIn(unsigned char * Data, size_t Len) = 0;
  virtual UnicodeString __fastcall FinalLogMessage() = 0;
};
enum { RESULT_SUCCESS = 0, RESULT_ANY_ERROR = 1 };
#define BATCH_INPUT_TIMEOUT 10000

// The script that opens sessions as FreeSCP does: saved sites with their passwords, OpenSSH keys (scriptrunner.cpp)
class TFreeScpScript : public TManagementScript
{
public:
  __fastcall TFreeScpScript(TStoredSessionList * StoredSessions, bool LimitedOutput) : TManagementScript(StoredSessions, LimitedOutput) {}
protected:
  virtual void __fastcall ConnectTerminal(TTerminal * ATerminal);
};
#endif
