//---------------------------------------------------------------------------
// SystemCertificates.h - the operating system's trusted CA certificates, for the native port.
//
// On Windows the engine trusts a TLS certificate that OpenSSL could not verify when the Windows
// certificate store does (Security.cpp, WindowsValidateCertificate), and FileZilla's OpenSSL has no
// CA file at all unless Configuration->CertificateStorage names one. Unix has neither the store nor
// a fixed CA file location; these functions are the replacements. Plain C++ (no engine types), so
// the unit test links them alone.
//---------------------------------------------------------------------------
#ifndef SystemCertificatesH
#define SystemCertificatesH

#include <cstddef>
#include <string>

namespace syscerts
{
// The system's CA bundle (PEM) that OpenSSL should load, or "" when none is found:
// $SSL_CERT_FILE, OpenSSL's compiled-in default file, then the usual distribution locations.
std::string CaBundleFile();
// Whether the system trusts the DER-encoded server certificate for TLS server use (chain and
// validity; the host name is checked by the caller, as on Windows). macOS: the Security framework
// (system and user keychains, intermediates fetched as needed). Elsewhere: OpenSSL's default
// verify paths. On failure Error says why.
bool ValidateServerCertificate(const unsigned char * Der, size_t Len, std::string & Error);
}

#endif
