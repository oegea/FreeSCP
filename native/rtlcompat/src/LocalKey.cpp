// LocalKey.cpp - names of local files that are one file. On its own: CoreFoundation's headers and those of the RTL define the same types.
#include <string>
#include <vector>
#ifdef __APPLE__
#include <CoreFoundation/CoreFoundation.h>
#endif

//---------------------------------------------------------------------------
// The same for every way to write a name (UTF-8) that a disk takes for the same file. macOS's disks do not tell a composed "\xC3\xA9" from "e" and its
// accent, and mostly not upper from lower case (`foldCase`) - of any letter, not only of A to Z. Elsewhere names are bytes.
#ifdef __APPLE__
std::string winscp_local_key(const std::string & name, bool foldCase)
{
  std::string r = name;
  CFStringRef s = CFStringCreateWithBytes(nullptr, reinterpret_cast<const UInt8 *>(name.data()), (CFIndex)name.size(), kCFStringEncodingUTF8, false);
  if (s == nullptr) return r;                    // (not UTF-8: the disk would not take it either)
  CFMutableStringRef m = CFStringCreateMutableCopy(nullptr, 0, s); CFRelease(s);
  CFStringNormalize(m, kCFStringNormalizationFormD);
  if (foldCase) { CFStringFold(m, kCFCompareCaseInsensitive, nullptr); CFStringNormalize(m, kCFStringNormalizationFormD); }
  std::vector<char> b((size_t)CFStringGetMaximumSizeForEncoding(CFStringGetLength(m), kCFStringEncodingUTF8) + 1);
  if (CFStringGetCString(m, b.data(), (CFIndex)b.size(), kCFStringEncodingUTF8)) r = b.data();
  CFRelease(m);
  return r;
}
#else
std::string winscp_local_key(const std::string & name, bool foldCase)
{ std::string r = name; if (foldCase) for (char & c : r) if (c >= 'A' && c <= 'Z') c += 'a' - 'A'; return r; }
#endif
