//---------------------------------------------------------------------------
// updatesign.h — is this file the release it claims to be? (no Qt; OpenSSL)
//
// Every Linux file of a release has a signature "<file>.sig": Ed25519, base64, over a text that names the
// version, the file and its SHA-256 - so a genuine old file cannot be passed off as a newer one, nor one
// architecture as another. The private key is a secret of the GitHub environment "release", which only runs of
// a tag "v*" can use, after the maintainer has approved them (docs/adr/0011-updates-in-the-application.md).
// The macOS app needs none of this: it is signed and notarized with the maintainer's Apple certificate.
//---------------------------------------------------------------------------
#ifndef WINSCP_UIQT_UPDATESIGN_H
#define WINSCP_UIQT_UPDATESIGN_H

#include <openssl/evp.h>
#include <string>

namespace updatesign {

const char * const kPublicKey = "3059bc4b7c38b686a1832039e896aa9df0b6ab1789ce587e598fd0d50c37f301";

inline std::string message(const std::string & version, const std::string & file, const std::string & sha256Hex)
{ return "FreeSCP update 1\n" + version + "\n" + file + "\n" + sha256Hex + "\n"; }

inline bool unhex(const std::string & s, std::string & out)
{
  out.clear();
  if (s.size() % 2 != 0) return false;
  auto digit = [](char c) { return c >= '0' && c <= '9' ? c - '0' : c >= 'a' && c <= 'f' ? c - 'a' + 10 : -1; };
  for (size_t i = 0; i < s.size(); i += 2)
  { const int a = digit(s[i]), b = digit(s[i + 1]); if (a < 0 || b < 0) return false; out += (char)(a * 16 + b); }
  return true;
}

// `signature`: the 64 bytes. False for anything that is not a valid signature by the key.
inline bool verify(const std::string & publicKeyHex, const std::string & text, const std::string & signature)
{
  std::string key;
  if (!unhex(publicKeyHex, key) || key.size() != 32 || signature.size() != 64) return false;
  EVP_PKEY * pk = EVP_PKEY_new_raw_public_key(EVP_PKEY_ED25519, nullptr, reinterpret_cast<const unsigned char *>(key.data()), key.size());
  EVP_MD_CTX * ctx = EVP_MD_CTX_new();
  const bool ok = pk != nullptr && ctx != nullptr && EVP_DigestVerifyInit(ctx, nullptr, nullptr, nullptr, pk) == 1
    && EVP_DigestVerify(ctx, reinterpret_cast<const unsigned char *>(signature.data()), signature.size(),
                        reinterpret_cast<const unsigned char *>(text.data()), text.size()) == 1;
  EVP_MD_CTX_free(ctx);
  EVP_PKEY_free(pk);
  return ok;
}

} // namespace updatesign

#endif
