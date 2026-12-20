//---------------------------------------------------------------------------
// test_syscerts - SystemCertificates.cpp: the system CA bundle and the certificate store check.
// Certificates are made here: a self-signed one, and a CA with a server certificate it signed.
//   - nothing made here is trusted by the system store (negative cases, every platform);
//   - CaBundleFile() follows $SSL_CERT_FILE and refuses a missing file;
//   - Linux: with $SSL_CERT_FILE naming the CA, the CA's server certificate is trusted and the
//     self-signed one still is not (macOS asks the keychains, which do not read SSL_CERT_FILE).
//   - optional: FREESCP_TEST_DER=<DER file of a publicly trusted certificate> must be trusted.
//---------------------------------------------------------------------------
#undef NDEBUG
#include "../SystemCertificates.h"
#include <openssl/evp.h>
#include <openssl/pem.h>
#include <openssl/x509v3.h>
#include <cassert>
#include <cstdio>
#include <cstdlib>
#include <fstream>
#include <iterator>
#include <string>
#include <vector>
#include <unistd.h>
//---------------------------------------------------------------------------
static EVP_PKEY * NewKey() { return EVP_RSA_gen(2048); }
//---------------------------------------------------------------------------
static void AddExt(X509 * Cert, X509 * Issuer, int Nid, const char * Value)
{
  X509V3_CTX Ctx;
  X509V3_set_ctx_nodb(&Ctx);
  X509V3_set_ctx(&Ctx, Issuer, Cert, nullptr, nullptr, 0);
  X509_EXTENSION * Ext = X509V3_EXT_conf_nid(nullptr, &Ctx, Nid, Value);
  assert(Ext != nullptr);
  X509_add_ext(Cert, Ext, -1);
  X509_EXTENSION_free(Ext);
}
//---------------------------------------------------------------------------
static X509 * MakeCert(const char * CN, EVP_PKEY * Key, X509 * Issuer, EVP_PKEY * IssuerKey, bool CA)
{
  X509 * Cert = X509_new();
  X509_set_version(Cert, 2);
  static long Serial = 1;
  ASN1_INTEGER_set(X509_get_serialNumber(Cert), Serial++);
  X509_gmtime_adj(X509_getm_notBefore(Cert), -3600);
  X509_gmtime_adj(X509_getm_notAfter(Cert), 30L * 24 * 3600);
  X509_set_pubkey(Cert, Key);
  X509_NAME * Name = X509_get_subject_name(Cert);
  X509_NAME_add_entry_by_txt(Name, "CN", MBSTRING_ASC, reinterpret_cast<const unsigned char *>(CN), -1, -1, 0);
  X509_set_issuer_name(Cert, (Issuer != nullptr) ? X509_get_subject_name(Issuer) : Name);
  X509 * IssuerCert = (Issuer != nullptr) ? Issuer : Cert;
  if (CA)
  {
    AddExt(Cert, IssuerCert, NID_basic_constraints, "critical,CA:TRUE");
    AddExt(Cert, IssuerCert, NID_key_usage, "critical,keyCertSign,cRLSign");
  }
  else
  {
    AddExt(Cert, IssuerCert, NID_basic_constraints, "CA:FALSE");
    AddExt(Cert, IssuerCert, NID_ext_key_usage, "serverAuth");
    AddExt(Cert, IssuerCert, NID_subject_alt_name, "DNS:localhost");
  }
  X509_sign(Cert, (IssuerKey != nullptr) ? IssuerKey : Key, EVP_sha256());
  return Cert;
}
//---------------------------------------------------------------------------
static std::vector<unsigned char> Der(X509 * Cert)
{
  unsigned char * Buf = nullptr;
  int Len = i2d_X509(Cert, &Buf);
  assert(Len > 0);
  std::vector<unsigned char> Result(Buf, Buf + Len);
  OPENSSL_free(Buf);
  return Result;
}
//---------------------------------------------------------------------------
static bool Validate(const std::vector<unsigned char> & D, std::string & Error)
{
  Error.clear();
  return syscerts::ValidateServerCertificate(D.data(), D.size(), Error);
}
//---------------------------------------------------------------------------
int main()
{
  EVP_PKEY * SelfKey = NewKey();
  X509 * Self = MakeCert("localhost", SelfKey, nullptr, nullptr, false);
  EVP_PKEY * CAKey = NewKey();
  X509 * CA = MakeCert("FreeSCP test root", CAKey, nullptr, nullptr, true);
  EVP_PKEY * SrvKey = NewKey();
  X509 * Srv = MakeCert("localhost", SrvKey, CA, CAKey, false);

  char Dir[] = "/tmp/test_syscerts.XXXXXX";
  assert(mkdtemp(Dir) != nullptr);
  std::string CAFile = std::string(Dir) + "/ca.pem";
  FILE * F = fopen(CAFile.c_str(), "w");
  assert(F != nullptr);
  PEM_write_X509(F, CA);
  fclose(F);

  std::string Error;
  unsetenv("SSL_CERT_FILE");
  // nothing made here is trusted by the system
  assert(!Validate(Der(Self), Error) && !Error.empty());
  assert(!Validate(Der(Srv), Error) && !Error.empty());
  // garbage is refused, not trusted
  std::vector<unsigned char> Junk(100, 0x30);
  assert(!Validate(Junk, Error));
  std::printf("untrusted certificates refused (%s)\n", Error.c_str());

  // the bundle: something on a normal system, $SSL_CERT_FILE when set, nothing for a missing file
  std::printf("system CA bundle: '%s'\n", syscerts::CaBundleFile().c_str());
  setenv("SSL_CERT_FILE", CAFile.c_str(), 1);
  assert(syscerts::CaBundleFile() == CAFile);
  setenv("SSL_CERT_FILE", (std::string(Dir) + "/missing.pem").c_str(), 1);
  assert(syscerts::CaBundleFile().empty());

#ifndef __APPLE__
  setenv("SSL_CERT_FILE", CAFile.c_str(), 1);
  assert(Validate(Der(Srv), Error));
  assert(!Validate(Der(Self), Error));
  std::printf("a certificate of a trusted CA is trusted\n");
#endif
  unsetenv("SSL_CERT_FILE");

  if (const char * DerFile = std::getenv("FREESCP_TEST_DER"))
  {
    std::ifstream In(DerFile, std::ios::binary);
    std::vector<unsigned char> D((std::istreambuf_iterator<char>(In)), std::istreambuf_iterator<char>());
    bool Trusted = Validate(D, Error);
    std::printf("%s: %s %s\n", DerFile, Trusted ? "trusted" : "NOT trusted", Error.c_str());
    assert(Trusted);
  }

  unlink(CAFile.c_str());
  rmdir(Dir);
  X509_free(Self); X509_free(CA); X509_free(Srv);
  EVP_PKEY_free(SelfKey); EVP_PKEY_free(CAKey); EVP_PKEY_free(SrvKey);
  std::printf("test_syscerts: all passed\n");
  return 0;
}
