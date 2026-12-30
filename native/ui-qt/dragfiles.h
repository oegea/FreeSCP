//---------------------------------------------------------------------------
// dragfiles.h — putting downloaded files where they were dropped. They are downloaded into a directory of
// their own on the same volume and get their name only when they are complete; nothing that is already
// there is ever replaced. No Qt, no engine (unit-tested).
//---------------------------------------------------------------------------
#ifndef WINSCP_UIQT_DRAGFILES_H
#define WINSCP_UIQT_DRAGFILES_H

#include <cerrno>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <fcntl.h>
#include <filesystem>
#include <string>
#include <sys/stat.h>
#include <unistd.h>
#ifdef __linux__
#include <sys/syscall.h>
#endif

namespace dragfiles {

// "notes.txt" -> "notes 2.txt", "photos" -> "photos 2" (what Finder does)
inline std::string numbered(const std::string & name, int n, bool directory)
{
  if (n < 2) return name;
  const size_t dot = directory ? std::string::npos : name.find_last_of('.');
  const std::string suffix = " " + std::to_string(n);
  if (dot == std::string::npos || dot == 0) return name + suffix;
  return name.substr(0, dot) + suffix + name.substr(dot);
}

inline bool present(const std::string & path) { struct stat st; return ::lstat(path.c_str(), &st) == 0; }

// rename() that fails with EEXIST instead of replacing
inline bool renameNew(const std::string & from, const std::string & to)
{
#ifdef __APPLE__
  if (::renamex_np(from.c_str(), to.c_str(), RENAME_EXCL) == 0) return true;
#elif defined(SYS_renameat2)
  if (::syscall(SYS_renameat2, AT_FDCWD, from.c_str(), AT_FDCWD, to.c_str(), 1 /* RENAME_NOREPLACE */) == 0) return true;
#else
  errno = ENOSYS;
#endif
  if (errno != ENOTSUP && errno != EOPNOTSUPP && errno != EINVAL && errno != ENOSYS) return false;
  // A file system without it (exFAT, some network volumes): take the name first, then replace our own empty entry
  struct stat st;
  if (::lstat(from.c_str(), &st) != 0) return false;
  if (S_ISDIR(st.st_mode)) { if (::mkdir(to.c_str(), 0700) != 0) return false; }
  else
  {
    const int fd = ::open(to.c_str(), O_CREAT | O_EXCL | O_WRONLY, 0600);
    if (fd < 0) return false;
    ::close(fd);
  }
  if (::rename(from.c_str(), to.c_str()) == 0) return true;
  const int e = errno;
  if (S_ISDIR(st.st_mode)) ::rmdir(to.c_str()); else ::unlink(to.c_str());
  errno = e;
  return false;
}

// Moves `from` into `dir` as `name`, or as the next free "name 2". Returns the name it got, "" on failure.
inline std::string place(const std::string & from, const std::string & dir, const std::string & name, std::string & error)
{
  struct stat st;
  const bool directory = ::lstat(from.c_str(), &st) == 0 && S_ISDIR(st.st_mode);
  for (int n = 1; n < 10000; ++n)
  {
    const std::string as = numbered(name, n, directory);
    if (renameNew(from, dir + "/" + as)) return as;
    if (errno != EEXIST && errno != ENOTEMPTY) break;
  }
  error = std::strerror(errno);
  return std::string();
}

// A new directory inside `dir`, hidden and only for this user; "" if nothing can be written there
inline std::string stagingIn(const std::string & dir, std::string & error)
{
  std::string t = dir + "/.freescp-XXXXXX";
  if (::mkdtemp(&t[0]) != nullptr) return t;
  error = std::strerror(errno);
  return std::string();
}

// What has been downloaded into a staging directory: its one entry ("" = nothing)
inline std::string arrived(const std::string & staging)
{
  std::error_code ec;
  std::filesystem::directory_iterator i(staging, ec);
  return (ec || i == std::filesystem::directory_iterator()) ? std::string() : i->path().string();
}

// Is there any file in this directory tree?
inline bool holdsFiles(const std::string & dir)
{
  std::error_code ec;
  for (std::filesystem::recursive_directory_iterator i(dir, std::filesystem::directory_options::skip_permission_denied, ec), end; !ec && i != end; i.increment(ec))
  { std::error_code e; if (i->is_symlink(e) || !i->is_directory(e)) return true; }
  return false;
}

inline void discard(const std::string & staging)
{
  if (staging.empty()) return;
  std::error_code ec;
  std::filesystem::remove_all(staging, ec);
}

} // namespace dragfiles

#endif
