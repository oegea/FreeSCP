//---------------------------------------------------------------------------
// winmsg.h — minimal Win32 window-message + WSAAsyncSelect emulation for FileZilla's async socket
// layer. FileZilla drives sockets the Windows way: WSAAsyncSelect posts FD_* socket events as window
// messages to a hidden helper window, whose WndProc turns them into OnReceive/OnSend/... callbacks,
// pumped by a message loop. We emulate that on POSIX: a global message queue + window registry, plus
// a background select() thread that posts FD_* messages as sockets become ready.
//
// NOTE: WSAAsyncSelect is edge-ish (re-armed per operation); this first cut is level-triggered with
// per-(socket,event) one-shot latches to avoid busy-loops. Runtime semantics get tuned once the full
// FileZilla lib links and can be exercised against a real FTP server.
//---------------------------------------------------------------------------
#ifndef WINSCP_FZ_WINMSG_H
#define WINSCP_FZ_WINMSG_H

#include "afx.h"
#include "winsock2.h"

#define WM_USER     0x0400
#define WM_TIMER    0x0113
#define WM_DESTROY  0x0002
#define WM_PAINT    0x000F
#define WM_QUIT     0x0012
#define WM_CLOSE    0x0010

// MFC exception macros -> C++ try/catch.
#define TRY            try {
#define CATCH(cls, e)  } catch (cls * e) { (void)e;
#define CATCH_ALL(e)   } catch (CException * e) { (void)e;
#define AND_CATCH(cls, e) } catch (cls * e) { (void)e;
#define END_CATCH      }
#define END_CATCH_ALL  }
#define THROW(e)       throw (e)
#define THROW_LAST()   throw

// Threading + sync (CMainThread runs its own worker thread).
#define CREATE_SUSPENDED        0x00000004
#define INFINITE                0xFFFFFFFF
#define WAIT_OBJECT_0           0
#define WAIT_TIMEOUT            0x00000102
#define THREAD_PRIORITY_NORMAL  0
#define THREAD_PRIORITY_IDLE    (-15)
typedef DWORD (CALLBACK * LPTHREAD_START_ROUTINE)(void *);
HANDLE CreateThread(void * sec, size_t stack, LPTHREAD_START_ROUTINE fn, void * param, DWORD flags, DWORD * tid);
DWORD  ResumeThread(HANDLE);
BOOL   SetThreadPriority(HANDLE, int);
DWORD  WaitForSingleObject(HANDLE, DWORD);
BOOL   CloseHandle(HANDLE);
BOOL   PostThreadMessage(DWORD threadId, UINT msg, WPARAM wParam, LPARAM lParam);
UINT   RegisterWindowMessage(const wchar_t * name);
extern HINSTANCE afxCurrentResourceHandle;   // assignable lvalue (FileZillaIntf sets it)
#define PM_NOREMOVE 0x0000
#define PM_REMOVE   0x0001
#define GWL_USERDATA   (-21)
#define GWLP_USERDATA  (-21)
#define GWL_WNDPROC    (-4)

#define MAKELONG(lo, hi)  ((LONG)(((WORD)(lo)) | (((DWORD)((WORD)(hi))) << 16)))
#define WSAGETSELECTEVENT(l)  ((WORD)((l) & 0xFFFF))
#define WSAGETSELECTERROR(l)  ((WORD)(((l) >> 16) & 0xFFFF))
#define LOWORD_(l)  ((WORD)((l) & 0xFFFF))

typedef LRESULT (CALLBACK * WNDPROC)(HWND, UINT, WPARAM, LPARAM);

struct MSG { HWND hwnd; UINT message; WPARAM wParam; LPARAM lParam; DWORD time; };
typedef MSG * LPMSG;

struct WNDCLASSEXW {
  UINT cbSize, style; WNDPROC lpfnWndProc; int cbClsExtra, cbWndExtra;
  HINSTANCE hInstance; void * hIcon; void * hCursor; void * hbrBackground;
  const wchar_t * lpszMenuName; const wchar_t * lpszClassName; void * hIconSm;
};
typedef WNDCLASSEXW WNDCLASSEX;

inline HINSTANCE GetModuleHandle(const wchar_t *) { return nullptr; }

unsigned short RegisterClassEx(const WNDCLASSEX * wc);
HWND  CreateWindow(const wchar_t * cls, const wchar_t * name, DWORD style, int x, int y, int w, int h,
                   HWND parent, void * menu, HINSTANCE inst, void * param);
BOOL  DestroyWindow(HWND hWnd);
INT_PTR GetWindowLongPtr(HWND hWnd, int index);
INT_PTR SetWindowLongPtr(HWND hWnd, int index, INT_PTR value);
inline LONG GetWindowLong(HWND h, int i) { return (LONG)GetWindowLongPtr(h, i); }
inline LONG SetWindowLong(HWND h, int i, LONG v) { return (LONG)SetWindowLongPtr(h, i, (INT_PTR)v); }

BOOL  PostMessage(HWND hWnd, UINT msg, WPARAM wParam, LPARAM lParam);
BOOL  PeekMessage(LPMSG msg, HWND hWnd, UINT filterMin, UINT filterMax, UINT removeFlag);
BOOL  GetMessage(LPMSG msg, HWND hWnd, UINT filterMin, UINT filterMax);
inline BOOL TranslateMessage(const MSG *) { return FALSE; }
LRESULT DispatchMessage(const MSG * msg);
LRESULT DefWindowProc(HWND hWnd, UINT msg, WPARAM wParam, LPARAM lParam);

// Timers (winmsg.cpp): WM_TIMER is posted to the owner's message queue every `ms` milliseconds, as on
// Win32 (hwnd == NULL: a thread timer of the calling thread, the returned id identifies it; pending
// WM_TIMERs of one timer are coalesced). FileZilla depends on them for the control-connection
// timeout, keep-alive and the delayed close notification of layered (TLS / proxy) sockets.
typedef void (CALLBACK * TIMERPROC)(HWND, UINT, UINT_PTR, DWORD);
UINT_PTR SetTimer(HWND hWnd, UINT_PTR id, UINT ms, TIMERPROC);
BOOL KillTimer(HWND hWnd, UINT_PTR id);

// WSAAsyncSelect: register socket -> (hwnd, baseMsg, eventMask). lEvent==0 unregisters. A background
// select() thread posts baseMsg with wParam=socket, lParam=MAKELONG(FD_event, 0) on readiness.
int WSAAsyncSelect(SOCKET s, HWND hWnd, UINT msg, long lEvent);
// Used for IPv4-only sessions ("Internet protocol version"). Resolves at once, as the getaddrinfo() of the other
// sessions does, and posts the answer: `msg`, wParam = the returned handle, lParam = the error in the high word.
typedef HANDLE HANDLE_WSAGHBN;
HANDLE WSAAsyncGetHostByName(HWND hWnd, UINT msg, const char * name, char * buf, int bufLen);
#ifndef MAXGETHOSTSTRUCT
  #define MAXGETHOSTSTRUCT 1024
#endif

#endif
