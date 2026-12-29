//---------------------------------------------------------------------------
// C functions with a result in their own memory, called by several threads at once (PerThread.h): each thread must
// read its own. Written after two parallel FTP connections mixed up their addresses.
//---------------------------------------------------------------------------
#include "winscp/WcsCompat.h"
#undef NDEBUG   // these tests ARE the asserts
#include <atomic>
#include <cassert>
#include <cstdio>
#include <cstring>
#include <string>
#include <thread>
#include <vector>

int main()
{
  setenv("TZ", "UTC", 1); tzset();
  std::atomic<int> wrong[4] = {};
  std::vector<std::thread> threads;
  for (int t = 0; t < 4; t++)
    threads.emplace_back([t, &wrong] {
      const std::string ip = t % 2 ? "1.2.3.4" : "203.113.209.18" + std::to_string(t);
      in_addr a{}; assert(inet_pton(AF_INET, ip.c_str(), &a) == 1);
      const time_t when = time_t(t) * 40000000 + 12345;
      tm want{}; gmtime_r(&when, &want);
      for (int i = 0; i < 100000; i++)
      {
        if (ip != inet_ntoa(a)) wrong[0]++;
        const tm * g = gmtime(&when); if (g->tm_year != want.tm_year || g->tm_yday != want.tm_yday) wrong[1]++;
        if (i % 20 == 0) { const tm * l = localtime(&when); if (l->tm_year != want.tm_year || l->tm_yday != want.tm_yday) wrong[2]++; }
        if (i % 200 == 0) { const hostent * h = gethostbyname(ip.c_str()); if (h == nullptr || memcmp(h->h_addr_list[0], &a, 4) != 0) wrong[3]++; }
      }
    });
  for (std::thread & t : threads) t.join();
  printf("per thread: inet_ntoa %d, gmtime %d, localtime %d, gethostbyname %d wrong\n", wrong[0].load(), wrong[1].load(), wrong[2].load(), wrong[3].load());
  fflush(stdout);
  for (auto & w : wrong) assert(w == 0);
  assert(gethostbyname("no-such-host.invalid") == nullptr);
  return 0;
}
