//---------------------------------------------------------------------------
// SystemCertificates.cpp - see SystemCertificates.h.
//---------------------------------------------------------------------------
#include "SystemCertificates.h"

#include <cstdlib>
#include <sys/stat.h>
#include <openssl/x509.h>
#include <openssl/x509_vfy.h>
#include <openssl/x509v3.h>
#include <openssl/err.h>
#ifdef __APPLE__
#include <Security/Security.h>
#include <CoreFoundation/CoreFoundation.h>
#endif
//---------------------------------------------------------------------------
namespace syscerts
{
//---------------------------------------------------------------------------
static bool IsReadableFile(const char * Path)
{
  struct stat St;
  return (Path != nullptr) && (*Path != '\0') && (stat(Path, &St) == 0) && S_ISREG(St.st_mode);
}
//---------------------------------------------------------------------------
std::string CaBundleFile()
{
  // as OpenSSL's own X509_STORE_set_default_paths: the environment first
  if (const char * Env = std::getenv(X509_get_default_cert_file_env()))
  {
    return IsReadableFile(Env) ? std::string(Env) : std::string();
  }
  static const char * const Candidates[] = {
    nullptr,                                              // OpenSSL's compiled-in default
    "/etc/ssl/cert.pem",                                  // macOS, Alpine, Arch, Fedora (link)
    "/etc/ssl/certs/ca-certificates.crt",                 // Debian, Ubuntu, Gentoo, Arch
    "/etc/pki/tls/certs/ca-bundle.crt",                   // Fedora, RHEL, CentOS
    "/etc/pki/ca-trust/extracted/pem/tls-ca-bundle.pem",  // RHEL 7+
    "/etc/ssl/ca-bundle.pem",                             // openSUSE
    "/etc/pki/tls/cacert.pem",                            // OpenELEC
  };
  for (const char * Candidate : Candidates)
  {
    const char * Path = (Candidate != nullptr) ? Candidate : X509_get_default_cert_file();
    if (IsReadableFile(Path))
    {
      return Path;
    }
  }
  return std::string();
}
//---------------------------------------------------------------------------
#ifdef __APPLE__
static std::string CFStringToUtf8(CFStringRef Str)
{
  std::string Result;
  if (Str != nullptr)
  {
    CFIndex Size = CFStringGetMaximumSizeForEncoding(CFStringGetLength(Str), kCFStringEncodingUTF8) + 1;
    Result.resize(static_cast<size_t>(Size));
    if (CFStringGetCString(Str, &Result[0], Size, kCFStringEncodingUTF8))
    {
      Result.resize(std::char_traits<char>::length(Result.c_str()));
    }
    else
    {
      Result.clear();
    }
  }
  return Result;
}
//---------------------------------------------------------------------------
bool ValidateServerCertificate(const unsigned char * Der, size_t Len, std::string & Error)
{
  bool Result = false;
  CFDataRef Data = CFDataCreate(kCFAllocatorDefault, Der, static_cast<CFIndex>(Len));
  SecCertificateRef Certificate = (Data != nullptr) ? SecCertificateCreateWithData(kCFAllocatorDefault, Data) : nullptr;
  if (Certificate == nullptr)
  {
    Error = "Cannot parse the certificate";
  }
  else
  {
    // SSL server policy without a host name: the engine verifies the name itself
    // (as CERT_CHAIN_POLICY_SSL without extra parameters on Windows)
    SecPolicyRef Policy = SecPolicyCreateSSL(true, nullptr);
    SecTrustRef Trust = nullptr;
    OSStatus Status = SecTrustCreateWithCertificates(Certificate, Policy, &Trust);
    if (Status != errSecSuccess)
    {
      Error = "Cannot create a trust object (" + std::to_string(static_cast<int>(Status)) + ")";
    }
    else
    {
      CFErrorRef TrustError = nullptr;
      Result = SecTrustEvaluateWithError(Trust, &TrustError);
      if (!Result && (TrustError != nullptr))
      {
        CFStringRef Description = CFErrorCopyDescription(TrustError);
        Error = CFStringToUtf8(Description);
        if (Description != nullptr) CFRelease(Description);
      }
      if (TrustError != nullptr) CFRelease(TrustError);
      CFRelease(Trust);
    }
    if (Policy != nullptr) CFRelease(Policy);
    CFRelease(Certificate);
  }
  if (Data != nullptr) CFRelease(Data);
  return Result;
}
#else
//---------------------------------------------------------------------------
bool ValidateServerCertificate(const unsigned char * Der, size_t Len, std::string & Error)
{
  bool Result = false;
  const unsigned char * P = Der;
  X509 * Certificate = d2i_X509(nullptr, &P, static_cast<long>(Len));
  X509_STORE * Store = X509_STORE_new();
  X509_STORE_CTX * Ctx = X509_STORE_CTX_new();
  if (Certificate == nullptr)
  {
    Error = "Cannot parse the certificate";
  }
  else if ((Store == nullptr) || (Ctx == nullptr) || !X509_STORE_set_default_paths(Store))
  {
    Error = "Cannot load the system's certificate store";
  }
  else
  {
    std::string Bundle = CaBundleFile();
    if (!Bundle.empty())
    {
      X509_STORE_load_file(Store, Bundle.c_str());
    }
    if (X509_STORE_CTX_init(Ctx, Store, Certificate, nullptr) &&
        X509_STORE_CTX_set_purpose(Ctx, X509_PURPOSE_SSL_SERVER))
    {
      Result = (X509_verify_cert(Ctx) == 1);
      if (!Result)
      {
        Error = X509_verify_cert_error_string(X509_STORE_CTX_get_error(Ctx));
      }
    }
    else
    {
      Error = "Cannot set up the certificate verification";
    }
  }
  ERR_clear_error();
  if (Ctx != nullptr) X509_STORE_CTX_free(Ctx);
  if (Store != nullptr) X509_STORE_free(Store);
  if (Certificate != nullptr) X509_free(Certificate);
  return Result;
}
#endif
//---------------------------------------------------------------------------
} // namespace syscerts
