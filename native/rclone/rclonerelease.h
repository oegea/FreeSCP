//---------------------------------------------------------------------------
// rclonerelease.h - the version of rclone that FreeSCP offers to download, and that the tests use (native/scripts/e2e-rclone.py reads
// this file, too). The checksums are those of SHA256SUMS on downloads.rclone.org, compared with the release on GitHub.
//---------------------------------------------------------------------------
#ifndef RCLONERELEASE_H
#define RCLONERELEASE_H

namespace rclone {

const char kVersion[] = "1.76.1";
const struct { const char * system; const char * sha256; } kFiles[] = {
  { "osx-arm64", "f8a11796fca19cf93e8f2ea9975c63ce976b48975af3f3ccf734441479eac292" },
  { "osx-amd64", "e87e6578a46f1f4fc6c47f06cc998b738c6ef4499ead8409f1a85fef63386213" },
  { "linux-amd64", "76e009a1d5d9325eeec3f9e0f6140c48f7b06a8cc66cec4d8ce8f1024ffa6c31" },
  { "linux-arm64", "3eef4b7ed3f71f9d8c37ab63939caafb35f61441819bb91c53b4ce5c1181c698" },
};

} // namespace rclone
#endif
