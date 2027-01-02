//---------------------------------------------------------------------------
// interface_stub.cpp — headless implementations of the GUI/Interface boundary the engine calls
// but which upstream live in source/windows (the VCL app). Enough to LINK + run a non-interactive
// SFTP session: no UI, no clipboard, prompts answered by the harness's Seat. Replace piecemeal as
// the Qt UI grows.
//---------------------------------------------------------------------------
#include <vcl.h>
#include "CoreMain.h"
#include "Interface.h"
#include "Security.h"
#include "NeonIntf.h"
#include "S3FileSystem.h"
#include "Terminal.h"
#include "TextsCore.h"

//--- engine-wide globals (CoreMain owns these in the VCL app; the harness sets Configuration) ---
TConfiguration * Configuration = nullptr;
TStoredSessionList * StoredSessions = nullptr;
bool AnySession = false;
TApplicationLog * ApplicationLog = nullptr;
// (ToggleNames is Script.cpp's)

//--- Interface.h: app identity / registry ---
UnicodeString __fastcall AppNameString() { return L"WinSCP"; }
UnicodeString __fastcall SshVersionString() { return L"WinSCP-native"; }
UnicodeString __fastcall GetRegistryKey() { return L"Software\\Martin Prikryl\\WinSCP 2"; }
UnicodeString __fastcall GetCompanyRegistryKey() { return L"Software\\Martin Prikryl"; }
TOptions * __fastcall GetGlobalOptions() { return nullptr; }

//--- Interface.h: GUI hooks — no-ops headless ---
void * __fastcall BusyStart() { return nullptr; }
void __fastcall BusyEnd(void *) {}
// The engine calls ProcessGUI() about every 100 ms while it waits (for the network, mostly). A GUI
// sets FreeSCPGuiPump (engine::setGuiPump) to keep its windows alive meanwhile; headless, unset.
void (*FreeSCPGuiPump)() = nullptr;
bool __fastcall ProcessGUI(bool) { if (FreeSCPGuiPump != nullptr) FreeSCPGuiPump(); return false; }
// Cloud storage: set by the interface's engine bridge (native/ui-qt/rclonefs.cpp)
TCustomFileSystem * (*FreeSCPCreateRcloneFileSystem)(TTerminal *) = nullptr;
void SystemRequired() {}
// The clipboard: set by the interface's engine bridge (engine::setClipboard)
std::function<void(const UnicodeString &)> FreeSCPCopyText;
std::function<bool(UnicodeString &)> FreeSCPPasteText;
void __fastcall CopyToClipboard(UnicodeString Text) { if (FreeSCPCopyText) FreeSCPCopyText(Text); }
bool __fastcall TextFromClipboard(UnicodeString & Text, bool Trim)
{
  if (!FreeSCPPasteText || !FreeSCPPasteText(Text)) return false;
  if (Trim) Text = Text.Trim();
  return true;
}

//--- Interface.h: diagnostics ---
// 6.6+ signatures (stack traces are a Windows/JCL debugging aid; nothing to add here)
bool AppendExceptionStackTrace(Exception *, TStrings *&) { return false; }
UnicodeString GetExceptionDebugInfo(Exception *) { return UnicodeString(); }

//--- Interface.h: prompt classification (drives Seat answering) ---
bool __fastcall IsAuthenticationPrompt(TPromptKind Kind)
{
  return (Kind == pkUserName) || (Kind == pkPassword) || (Kind == pkPassphrase) ||
         (Kind == pkNewPassword) || (Kind == pkTIS) || (Kind == pkCryptoCard) ||
         (Kind == pkKeybInteractive);
}
// Same rule as upstream CoreMain.cpp: only a single hidden field is a "password" the engine may
// answer with the remembered one. A multi-field keyboard-interactive challenge (password + one-time
// code) is NOT - the earlier "any keyboard-interactive" shortcut answered field 0 and left the rest empty.
bool __fastcall IsPasswordOrPassphrasePrompt(TPromptKind Kind, TStrings * Prompts)
{
  return
    (Prompts != nullptr) && (Prompts->Count == 1) &&
    ((reinterpret_cast<intptr_t>(Prompts->Objects[0]) & pupEcho) == 0) &&
    ((Kind == pkPassword) || (Kind == pkPassphrase) || (Kind == pkKeybInteractive) ||
     (Kind == pkTIS) || (Kind == pkCryptoCard));
}
bool __fastcall IsPasswordPrompt(TPromptKind Kind, TStrings * Prompts)
{
  return IsPasswordOrPassphrasePrompt(Kind, Prompts) && (Kind != pkPassphrase);
}
void __fastcall AnswerNameAndCaption(unsigned int, UnicodeString & Name, UnicodeString & Caption)
{ Name = UnicodeString(); Caption = UnicodeString(); }

//--- Interface.h: TQueryButtonAlias ---
TQueryButtonAlias::TQueryButtonAlias() :
  Button(0), OnSubmit(nullptr), GroupWith(-1), ElevationRequired(false), MenuButton(false) {}
// (the interface has its own words for these two; the console has WinSCP's)
TQueryButtonAlias TQueryButtonAlias::CreateYesToAllGrouppedWithYes() { return TQueryButtonAlias(); }
TQueryButtonAlias TQueryButtonAlias::CreateNoToAllGrouppedWithNo() { return TQueryButtonAlias(); }
TQueryButtonAlias TQueryButtonAlias::CreateAllAsYesToNewerGrouppedWithYes() { TQueryButtonAlias A; if (!Configuration->Scripting) return A; A.Button = qaAll; A.Alias = LoadStr(YES_TO_NEWER_BUTTON); return A; }
TQueryButtonAlias TQueryButtonAlias::CreateIgnoreAsRenameGrouppedWithNo() { TQueryButtonAlias A; if (!Configuration->Scripting) return A; A.Button = qaIgnore; A.Alias = LoadStr(RENAME_BUTTON); return A; }

//--- Interface.h: TQueryParams ---
TQueryParams::TQueryParams(unsigned int AParams, UnicodeString AHelpKeyword) :
  Aliases(nullptr), AliasesCount(0), Params(AParams), Timer(0), TimerEvent(nullptr),
  TimerAnswers(0), TimerQueryType(qtConfirmation), Timeout(0), TimeoutAnswer(0),
  TimeoutResponse(0), NoBatchAnswers(0), HelpKeyword(AHelpKeyword) {}
void TQueryParams::Assign(const TQueryParams & Source) { *this = Source; }

//--- Interface.h: operation visualizers (busy-cursor RAII) — no-ops headless ---
__fastcall TOperationVisualizer::TOperationVisualizer(bool UseBusyCursor) :
  FUseBusyCursor(UseBusyCursor), FToken(nullptr) {}
__fastcall TOperationVisualizer::~TOperationVisualizer() {}
__fastcall TInstantOperationVisualizer::TInstantOperationVisualizer() : TOperationVisualizer(true) {}
__fastcall TInstantOperationVisualizer::~TInstantOperationVisualizer() {}

//--- Security.h: stored-password obfuscation. Passthrough for now (no WinSCP.ini interop yet) ---
RawByteString EncryptPassword(UnicodeString Password, UnicodeString /*Key*/, Integer /*Algorithm*/)
{ return RawByteString(UTF8String(Password)); }
UnicodeString DecryptPassword(RawByteString Password, UnicodeString /*Key*/, Integer /*Algorithm*/)
{ return UTF8ToString(Password); }

//--- NeonIntf.h: CertificateSummary/CertificateVerificationMessage/NeonWindowsValidateCertificate-
//    WithMessage are now provided by the real NeonIntf.cpp (Phase 4 winscpcore_neon group).
// Security.h: WindowsValidateCertificate (the certificate store, last resort) is in
// native/core/UnixCertificates.cpp.

//--- S3 env helpers (S3LibDefaultHostName/S3EnvUserName/...) are now provided by the real
//    S3FileSystem.cpp (Phase 4 winscpcore_neon group). ---
