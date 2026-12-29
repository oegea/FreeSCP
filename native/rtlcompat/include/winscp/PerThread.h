//---------------------------------------------------------------------------
// PerThread.h - C functions that return a pointer to their own memory, as they behave on Windows.
//
// There each thread has its own result, and WinSCP's and FileZilla's code relies on it. On Unix all threads share
// one: two FTP connections opened at the same time read each other's half-written address on macOS (inet_ntoa:
// "Connecting to 1inet_ntoa error]:21005"), so a transfer failed - or could have gone to the other server.
// The same holds for localtime and gmtime, and for gethostbyname on Linux.
//
// Force-included (by WcsCompat.h) before the engine's sources; the macros only take calls, not other uses of the names.
//---------------------------------------------------------------------------
#ifndef WINSCP_PERTHREAD_H
#define WINSCP_PERTHREAD_H

#include <arpa/inet.h>
#include <netdb.h>
#include <netinet/in.h>
#include <sys/socket.h>
#include <time.h>
#include <ctime>     // before the macros: libstdc++'s <ctime> #undefs localtime and gmtime

namespace perthread
{

inline char * InetNtoa(struct in_addr Address)
{
  static thread_local char Buffer[INET_ADDRSTRLEN];
  return const_cast<char *>(inet_ntop(AF_INET, &Address, Buffer, sizeof(Buffer)));
}

inline struct tm * LocalTime(const time_t * Time)
{
  static thread_local struct tm Buffer;
  tzset();                            // localtime() does it, localtime_r() need not
  return localtime_r(Time, &Buffer);
}

inline struct tm * GmTime(const time_t * Time)
{
  static thread_local struct tm Buffer;
  return gmtime_r(Time, &Buffer);
}

inline struct hostent * GetHostByName(const char * Name)
{
#ifdef __APPLE__
  return gethostbyname(Name);         // per thread already (gethostbyname(3))
#else
  static thread_local struct hostent Entry;
  static thread_local char Buffer[16384];
  struct hostent * Result = nullptr;
  int Error = 0;
  if (gethostbyname_r(Name, &Entry, Buffer, sizeof(Buffer), &Result, &Error) != 0) Result = nullptr;
  if (Result == nullptr) h_errno = Error;
  return Result;
#endif
}

}

#define inet_ntoa(ADDRESS) (::perthread::InetNtoa(ADDRESS))
#define localtime(TIME) (::perthread::LocalTime(TIME))
#define gmtime(TIME) (::perthread::GmTime(TIME))
#define gethostbyname(NAME) (::perthread::GetHostByName(NAME))

#endif
