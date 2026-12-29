#ifndef WINSCP_RTLCOMPAT_CONSTS_HPP
#define WINSCP_RTLCOMPAT_CONSTS_HPP

// Vcl.Consts resource strings the engine names directly (flat C++Builder identifiers).
#include "winscp/UnicodeString.h"
// Named in the host key question ("press Cancel"): as the button is called in the user's language. Id -1 of what LoadStr() asks for a
// translation (Format.cpp; ui-qt/translate.cpp).
extern const wchar_t * (*winscp_translate_resstr)(int id);
inline UnicodeString winscp_msgdlg_cancel()
{
  const wchar_t * s = (winscp_translate_resstr != nullptr) ? winscp_translate_resstr(-1) : nullptr;
  return UnicodeString(s != nullptr ? s : L"Cancel");
}
#define Vcl_Consts_SMsgDlgCancel winscp_msgdlg_cancel()

#endif
