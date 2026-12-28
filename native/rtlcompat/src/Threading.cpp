//---------------------------------------------------------------------------
// Threading.cpp — Win32 thread/event emulation (std::thread + condition_variable) and the
// engine's StartThread (declared in Interface.h). HANDLEs are integer ids in g_objects.
//---------------------------------------------------------------------------
#include "winscp/WinThreads.h"
#include "Classes.hpp"          // TThreadFunc
#include <thread>
#include <mutex>
#include <condition_variable>
#include <map>
#include <memory>
#include <chrono>
#include <unistd.h>

// Socket-readiness pump (WinSock.cpp): signals WSA event handles whose sockets are ready, so the
// engine's WaitForMultipleObjects loop wakes on network activity. Weakly used; harmless if no
// sockets are registered.
extern "C" int winscp_pump_socket_events(void);

namespace {

struct WaitObject
{
  virtual ~WaitObject() {}
  // returns true if signaled within ms (INFINITE waits forever)
  virtual bool Wait(DWORD ms) = 0;
};

struct EventObject : WaitObject
{
  std::mutex M;
  std::condition_variable CV;
  bool Signaled;
  bool Manual;
  EventObject(bool manual, bool initial) : Signaled(initial), Manual(manual) {}
  void Set()   { std::lock_guard<std::mutex> l(M); Signaled = true; CV.notify_all(); }
  void Reset() { std::lock_guard<std::mutex> l(M); Signaled = false; }
  bool Wait(DWORD ms) override
  {
    std::unique_lock<std::mutex> l(M);
    bool ok = true;
    if (ms == INFINITE) CV.wait(l, [&]{ return Signaled; });
    else ok = CV.wait_for(l, std::chrono::milliseconds(ms), [&]{ return Signaled; });
    if (ok && !Manual) Signaled = false;   // auto-reset
    return ok;
  }
};

struct ThreadObject : WaitObject
{
  // Shared with the thread: it may outlive this object. A thread of WinSCP's transfer queue that is
  // no longer needed destroys itself - it closes its own handle (TTerminalQueue::TerminalFinished).
  struct State
  {
    std::mutex M;
    std::condition_variable StartCV, DoneCV;
    bool Resumed = false, Done = false;
    DWORD ExitCode = 0;
  };
  std::shared_ptr<State> St = std::make_shared<State>();
  std::thread Th;

  ThreadObject(TThreadFunc fn, void * param, bool suspended)
  {
    St->Resumed = !suspended;
    Th = std::thread([st = St, fn, param]{
      { std::unique_lock<std::mutex> l(st->M); st->StartCV.wait(l, [&]{ return st->Resumed; }); }
      const DWORD code = static_cast<DWORD>(fn(param));
      { std::lock_guard<std::mutex> l(st->M); st->ExitCode = code; st->Done = true; } st->DoneCV.notify_all();
    });
  }
  ~ThreadObject() override
  {
    if (!Th.joinable()) return;
    if (Th.get_id() == std::this_thread::get_id()) { Th.detach(); return; }
    Resume(); Th.join();
  }
  // Returns whether the thread was still suspended (i.e. this call is what started it).
  bool Resume() { bool was; { std::lock_guard<std::mutex> l(St->M); was = !St->Resumed; St->Resumed = true; } St->StartCV.notify_all(); return was; }
  bool Wait(DWORD ms) override
  {
    std::shared_ptr<State> st = St;
    std::unique_lock<std::mutex> l(st->M);
    if (ms == INFINITE) { st->DoneCV.wait(l, [&]{ return st->Done; }); return true; }
    return st->DoneCV.wait_for(l, std::chrono::milliseconds(ms), [&]{ return st->Done; });
  }
};

// A thread started through the Win32-style CreateThread (the FileZilla backend). Its HANDLE is
// signaled when the routine returns, and may be closed at any moment - also by the thread itself
// (CMainThread::Run ends with `delete this`, whose destructor closes its own handle) and while
// another thread is still waiting on it (CFileZillaApi::Destroy waits up to 10 s for the thread to
// finish before the objects it uses are freed).
struct RoutineThreadObject : WaitObject
{
  std::mutex M;
  std::condition_variable CV;
  bool Done = false;
  // CREATE_SUSPENDED: the routine does not start before ResumeThread. CFileZillaApi::Init fills in
  // the thread object between the two; a thread that ran at once could read it half filled in
  // (a control socket without its TFileZillaIntern: a crash at the first timer tick) and report
  // "started" before the creator began to wait for that (which then waited for ever).
  bool Resumed = true;
  std::condition_variable StartCV;
  void WaitResumed() { std::unique_lock<std::mutex> l(M); StartCV.wait(l, [&]{ return Resumed; }); }
  bool Resume() { bool was; { std::lock_guard<std::mutex> l(M); was = !Resumed; Resumed = true; } StartCV.notify_all(); return was; }
  void SetDone() { { std::lock_guard<std::mutex> l(M); Done = true; } CV.notify_all(); }
  bool Wait(DWORD ms) override
  {
    std::unique_lock<std::mutex> l(M);
    if (ms == INFINITE) { CV.wait(l, [&]{ return Done; }); return true; }
    return CV.wait_for(l, std::chrono::milliseconds(ms), [&]{ return Done; });
  }
};

// Objects are shared: whoever looked one up keeps it alive for the duration of its call, so
// CloseHandle on one thread cannot free an event/thread another thread is waiting on.
typedef std::shared_ptr<WaitObject> WaitObjectPtr;
std::mutex g_mtx;
std::map<int, WaitObjectPtr> g_objects;
// Wait-object ids live far above any file descriptor: a HANDLE is either one of these or an fd
// packed by CreateFile (SysExtra.cpp), and CloseHandle must tell them apart. (Both used to be small
// integers: closing local file 9 destroyed wait object 9 - e.g. another session's socket event.)
const int kFirstObjectId = 0x40000000;
int g_next = kFirstObjectId;

int Register(WaitObjectPtr o) { std::lock_guard<std::mutex> l(g_mtx); int id = g_next++; g_objects[id] = std::move(o); return id; }
int Register(WaitObject * o) { return Register(WaitObjectPtr(o)); }
WaitObjectPtr Lookup(HANDLE h) { std::lock_guard<std::mutex> l(g_mtx); auto it = g_objects.find((int)(NativeInt)h); return it == g_objects.end() ? WaitObjectPtr() : it->second; }
HANDLE AsHandle(int id) { return (HANDLE)(NativeInt)id; }

} // namespace

HANDLE __fastcall CreateEvent(void *, BOOL ManualReset, BOOL InitialState, const wchar_t *)
{ return AsHandle(Register(new EventObject(ManualReset != 0, InitialState != 0))); }
BOOL __fastcall SetEvent(HANDLE Event)   { WaitObjectPtr sp = Lookup(Event); auto * e = dynamic_cast<EventObject *>(sp.get()); if (e) e->Set(); return e != nullptr; }
BOOL __fastcall ResetEvent(HANDLE Event) { WaitObjectPtr sp = Lookup(Event); auto * e = dynamic_cast<EventObject *>(sp.get()); if (e) e->Reset(); return e != nullptr; }
BOOL __fastcall PulseEvent(HANDLE Event) { WaitObjectPtr sp = Lookup(Event); auto * e = dynamic_cast<EventObject *>(sp.get()); if (e) { e->Set(); e->Reset(); } return e != nullptr; }

DWORD __fastcall WaitForSingleObject(HANDLE Object, DWORD Milliseconds)
{ WaitObjectPtr o = Lookup(Object); if (!o) return WAIT_FAILED; return o->Wait(Milliseconds) ? WAIT_OBJECT_0 : WAIT_TIMEOUT; }

DWORD __fastcall WaitForMultipleObjects(DWORD Count, const HANDLE * Handles, BOOL WaitAll, DWORD Milliseconds)
{
  // Simplified: WaitAll waits each in turn; else poll until one signals or timeout.
  if (WaitAll)
  { for (DWORD i = 0; i < Count; ++i) { WaitObjectPtr o = Lookup(Handles[i]); if (!o || !o->Wait(Milliseconds)) return WAIT_TIMEOUT; } return WAIT_OBJECT_0; }
  const bool infinite = (Milliseconds == INFINITE);
  auto deadline = std::chrono::steady_clock::now() + std::chrono::milliseconds(infinite ? 0 : Milliseconds);
  for (;;)
  {
    winscp_pump_socket_events();   // wake FSocketEvent when its socket becomes ready (WinSock.cpp)
    for (DWORD i = 0; i < Count; ++i) { WaitObjectPtr o = Lookup(Handles[i]); if (o && o->Wait(0)) return WAIT_OBJECT_0 + i; }
    if (!infinite && std::chrono::steady_clock::now() >= deadline) return WAIT_TIMEOUT;
    std::this_thread::sleep_for(std::chrono::milliseconds(2));
  }
}

// Win32 returns the PREVIOUS suspend count: 1 for a thread created CREATE_SUSPENDED. The engine
// depends on it - TSimpleThread::Start() only clears FFinished `if (ResumeThread(FThread) == 1)`,
// and a thread still marked finished is never told to terminate (TTunnelThread kept running and
// closing a tunnelled session blocked forever in the join).
DWORD __fastcall ResumeThread(HANDLE Thread)
{
  WaitObjectPtr sp = Lookup(Thread);
  auto * t = dynamic_cast<ThreadObject *>(sp.get());
  if (t != nullptr) return t->Resume() ? 1 : 0;
  auto * rt = dynamic_cast<RoutineThreadObject *>(sp.get());
  if (rt == nullptr) return (DWORD)-1;
  return rt->Resume() ? 1 : 0;
}
DWORD __fastcall SuspendThread(HANDLE)        { return 0; }  // not supported post-start
BOOL  __fastcall SetThreadPriority(HANDLE, int) { return TRUE; }
int   __fastcall GetThreadPriority(HANDLE)    { return THREAD_PRIORITY_NORMAL; }
// A Windows thread id is 32 bits and the engine stores it in `unsigned int` (TTunnelUI::FTerminalThread,
// TTerminalQueue::FMainThread). DWORD is 8 bytes here, so the full hash never compared equal to the
// stored copy: TTunnelUI answered every host-key query / prompt as "other thread" = abort, and no SSH
// tunnel could be opened. Keep the id within 32 bits.
DWORD __fastcall GetCurrentThreadId()
{
  size_t h = std::hash<std::thread::id>{}(std::this_thread::get_id());
  return (DWORD)(unsigned int)(h ^ (h >> 32));
}
HANDLE __fastcall GetCurrentThread()          { return (HANDLE)(NativeInt)-2; }
BOOL  __fastcall GetExitCodeThread(HANDLE Thread, DWORD * ExitCode)
{ WaitObjectPtr sp = Lookup(Thread); auto * t = dynamic_cast<ThreadObject *>(sp.get()); if (t && ExitCode) *ExitCode = t->St->ExitCode; return t != nullptr; }
BOOL  __fastcall TerminateThread(HANDLE, DWORD) { return FALSE; }  // unsafe on POSIX; no-op

// CloseHandle for our objects (overrides the SysExtra stub via the linker? No — defined once
// here; SysExtra's stub is removed).
BOOL __fastcall CloseHandle(HANDLE h)
{
  WaitObjectPtr dying;   // destroyed after g_mtx is released (a ThreadObject joins in its destructor)
  {
    std::lock_guard<std::mutex> l(g_mtx);
    auto it = g_objects.find((int)(NativeInt)h);
    if (it != g_objects.end()) { dying = std::move(it->second); g_objects.erase(it); return TRUE; }
  }
  // Not one of ours: a file handle from CreateFile. Win32 CloseHandle closes the file - the engine
  // relies on it (uploads, downloads, timestamp updates); without the close every transferred file
  // leaked a descriptor until the process ran out of them.
  const NativeInt v = (NativeInt)h;
  if (v > 2 && v < kFirstObjectId) return (::close((int)v) == 0) ? TRUE : FALSE;
  return TRUE;
}

HANDLE __fastcall StartRoutineThread(unsigned long (* Routine)(void *), void * Parameter, bool Suspended)
{
  auto obj = std::make_shared<RoutineThreadObject>();
  obj->Resumed = !Suspended;
  int id = Register(WaitObjectPtr(obj));
  std::thread([obj, Routine, Parameter]{ obj->WaitResumed(); if (Routine) Routine(Parameter); obj->SetDone(); }).detach();
  return AsHandle(id);
}

// Engine's StartThread (Interface.h). Returns the thread HANDLE as int.
int __fastcall StartThread(void *, unsigned, TThreadFunc ThreadFunc, void * Parameter,
                           unsigned CreationFlags, TThreadID & ThreadId)
{
  bool suspended = (CreationFlags & CREATE_SUSPENDED) != 0;
  int id = Register(new ThreadObject(ThreadFunc, Parameter, suspended));
  ThreadId = (TThreadID)id;
  return id;
}
