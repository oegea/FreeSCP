//---------------------------------------------------------------------------
// UnixCertificates.cpp - the engine's entry points to the system's trusted certificates.
//
// WindowsValidateCertificate() is upstream's last resort for a TLS certificate OpenSSL could not
// verify (FtpFileSystem.cpp, Http.cpp, NeonIntf.cpp): on Windows it asks the certificate store.
// Here it asks the system's equivalent (SystemCertificates.cpp). It used to be a stub returning
// false, so every FTPS server - Let's Encrypt included - was "not known" and had to be confirmed.
//
// UnixSystemCertificateFile() is the CA bundle FileZilla's OpenSSL loads when no CertificateStorage
// is configured (FtpFileSystem.cpp, OPTION_MPEXT_CERT_STORAGE - guarded patch, see
// UPSTREAM-PATCHES.md), so FTPS verifies the server's whole chain as neon already does. Only there:
// neon trusts the system's CAs by itself, and handing it a storage on an http:// session crashed.
//---------------------------------------------------------------------------
#include <CorePCH.h>
#pragma hdrstop

#include "Security.h"
#include "SystemCertificates.h"
//---------------------------------------------------------------------------
bool WindowsValidateCertificate(const unsigned char * Certificate, size_t Len, UnicodeString & Error)
{
  std::string ErrorUtf8;
  bool Result = syscerts::ValidateServerCertificate(Certificate, Len, ErrorUtf8);
  if (!Result)
  {
    Error = UTF8ToString(ErrorUtf8.c_str());
  }
  return Result;
}
//---------------------------------------------------------------------------
UnicodeString UnixSystemCertificateFile()
{
  return UTF8ToString(syscerts::CaBundleFile().c_str());
}
//---------------------------------------------------------------------------
