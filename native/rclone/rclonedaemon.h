//---------------------------------------------------------------------------
// rclonedaemon.h - one rclone process for the whole application, spoken to through its remote control.
//
// `rclone rcd` listens on a Unix socket in a directory that only the user can enter: no port, no password, nothing another
// account of the computer could talk to. There is one for all tabs, the queue and the dialogs, because every rclone process
// renews the access tokens and writes them into the configuration by itself; two of them could overwrite each other's.
// It ends with the application, also when that crashes: a shell between the two waits for the end of a pipe.
//
// Standard library and POSIX only; may be called from any thread.
//---------------------------------------------------------------------------
#ifndef RCLONEDAEMON_H
#define RCLONEDAEMON_H

#include "rclonejson.h"

#include <functional>
#include <memory>
#include <mutex>
#include <set>
#include <stdexcept>
#include <string>

namespace rclone {

// `lost`: rclone does not answer any more (it ended): what it was doing has failed, a new one has to be started.
struct Error : std::runtime_error
{
  Error(const std::string & what, int status = 0, bool lost = false) : std::runtime_error(what), status(status), lost(lost) {}
  int status;
  bool lost;
  bool notFound() const { return status == 404; }
};

// Called about every 50 ms while something is waited for. It may throw to give up: a job is stopped then.
typedef std::function<void()> Tick;
struct Progress { int64_t bytes = 0, size = -1; };

// The program: the one chosen (setProgram), else the one that comes with FreeSCP (setOwnProgram), else one that is installed. "" = none.
void setProgram(const std::string & path);
std::string program();
void setOwnProgram(const std::string & path);

class Daemon
{
public:
  // The running one, started if there is none. Throws Error.
  static std::shared_ptr<Daemon> get(const Tick & tick = Tick());
  // Ends it (the application quits, or another program was chosen). Sessions that use it are told that it is lost.
  static void shutdown();
  ~Daemon();

  bool alive();
  // One command and its answer. For what is quick, or does no harm when it is given up half-way.
  Json call(const std::string & command, const Json & parameters, const Tick & tick = Tick());
  // As a job: when `tick` or `progress` throws, it is stopped, and its end is waited for before the exception goes on.
  // `transfer`: one file has to have been transferred. rclone reports success also when it decided that there was nothing to do.
  Json job(const std::string & command, Json parameters, const Tick & tick = Tick(),
           const std::function<void(const Progress &)> & progress = {}, bool transfer = false);

  // rclone reads the names of local files its own way, too, so it never gets to see one: a link in the private directory stands for the
  // file or directory `target`, with the ending of its name (the storage takes the type of the contents from it).
  class Link
  {
  public:
    Link(const std::shared_ptr<Daemon> & daemon, const std::string & target);
    ~Link();
    Link(const Link &) = delete;
    std::string remote;              // to be used with fs = kLinks
  private:
    std::string path_;
  };

  // Directories made in a storage that does not know empty ones (buckets): they are there for the sessions of this run.
  void addEmpty(const std::string & fs, const std::string & path);
  void forgetEmpty(const std::string & fs, const std::string & path);      // and what is in it
  void copyEmpty(const std::string & fs, const std::string & from, const std::string & to);        // `from` and what is in it, for a copy or move
  void hasFile(const std::string & fs, const std::string & path);          // something was put there: its directories are real ones now
  std::set<std::string> emptyIn(const std::string & fs, const std::string & path);     // names
  bool isEmpty(const std::string & fs, const std::string & path);

  Daemon(const Daemon &) = delete;
private:
  Daemon() = default;
  void start(const std::string & program, const Tick & tick);
  std::string log() const;
  std::string directory_;
  std::mutex mutex_;                 // pid_, pipe_, started_, empty_
  int pid_ = -1, pipe_ = -1;
  bool started_ = false;
  std::set<std::pair<std::string, std::string>> empty_;
};

extern const char * const kLinks;    // the fs of Daemon::Link

// The options that every transfer and deletion is given, so that no setting of the user's rclone (RCLONE_DRY_RUN=true,
// --ignore-existing ...) makes it report success for what it did not do.
Json transferConfig();

// rclone's names. In a name it lists, characters that a name cannot have stand as others that look like them ("/" as U+FF0F, a line
// break as U+240A), and U+201B before one of those says that it is meant itself; U+201B alone is doubled. shownName() makes control characters
// of them again and takes the doubling away, for the panel and for names on this computer; storedPath() is the way back, also for what is uploaded and typed: without "."
// and "..", without slashes at the ends.
std::string shownName(const std::string & listed);
std::string storedPath(const std::string & shown);

// "2026-12-30T17:01:20.79+01:00" -> seconds since 1970. false: no usable time.
bool parseTime(const std::string & text, int64_t & seconds);

} // namespace rclone
#endif
