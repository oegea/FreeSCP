//---------------------------------------------------------------------------
// The signature of an update (updatesign.h): what is accepted, and above all what is not.
//---------------------------------------------------------------------------
#undef NDEBUG
#include <cassert>
#include <cstdio>
#include <vector>
#include "../updatesign.h"

int main()
{
  using namespace updatesign;
  // a key made here
  EVP_PKEY * pk = nullptr; EVP_PKEY_CTX * c = EVP_PKEY_CTX_new_id(EVP_PKEY_ED25519, nullptr);
  assert(EVP_PKEY_keygen_init(c) == 1 && EVP_PKEY_keygen(c, &pk) == 1);
  unsigned char raw[32]; size_t n = sizeof(raw); assert(EVP_PKEY_get_raw_public_key(pk, raw, &n) == 1 && n == 32);
  std::string key; for (unsigned char b : raw) { char h[3]; snprintf(h, 3, "%02x", b); key += h; }
  auto sign = [&](const std::string & text) {
    EVP_MD_CTX * m = EVP_MD_CTX_new(); std::string s(64, 0); size_t len = 64;
    assert(EVP_DigestSignInit(m, nullptr, nullptr, nullptr, pk) == 1);
    assert(EVP_DigestSign(m, reinterpret_cast<unsigned char *>(&s[0]), &len, reinterpret_cast<const unsigned char *>(text.data()), text.size()) == 1 && len == 64);
    EVP_MD_CTX_free(m); return s;
  };
  const std::string sha(64, 'a'), text = message("0.9.0", "FreeSCP-Linux-x86_64.AppImage", sha), good = sign(text);
  assert(verify(key, text, good));
  // another version, file or content; another key; the project's key; a damaged, short, long or empty signature
  assert(!verify(key, message("0.9.1", "FreeSCP-Linux-x86_64.AppImage", sha), good));
  assert(!verify(key, message("0.9.0", "FreeSCP-Linux-aarch64.AppImage", sha), good));
  assert(!verify(key, message("0.9.0", "FreeSCP-Linux-x86_64.AppImage", std::string(64, 'b')), good));
  assert(!verify(kPublicKey, text, good));
  for (size_t i = 0; i < good.size(); i++) { std::string bad = good; bad[i] ^= 1; assert(!verify(key, text, bad)); }
  assert(!verify(key, text, good.substr(1)) && !verify(key, text, good + "x") && !verify(key, text, "") && !verify(key, text, std::string(64, 0)));
  assert(!verify("", text, good) && !verify("zz", text, good) && !verify(key.substr(2), text, good) && !verify(std::string(64, 'g'), text, good));
  std::string bin; assert(unhex(kPublicKey, bin) && bin.size() == 32);
  puts("update signatures: all assertions passed");
}
