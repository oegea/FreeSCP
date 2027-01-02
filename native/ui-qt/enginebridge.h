//---------------------------------------------------------------------------
// enginebridge.h — clean boundary between the Qt UI and the ported engine.
//
// The engine + rtlcompat are compiled with -fshort-wchar (2-byte wchar_t, Delphi UTF-16) and
// expose UnicodeString everywhere. Qt is compiled normally (4-byte wchar_t, QString). Mixing
// the two ABIs in one translation unit is unsafe, so ALL engine access goes through this
// header, which uses only std types (UTF-8 std::string). enginebridge.cpp is the ONLY TU
// compiled with the engine flags; the Qt code includes just this header.
//
// This is the pattern the whole GUI uses to talk to the engine (local now; remote sessions
// the same way once the SSH/SFTP backend lands).
//---------------------------------------------------------------------------
#ifndef WINSCP_UIQT_ENGINEBRIDGE_H
#define WINSCP_UIQT_ENGINEBRIDGE_H

#include "agentkeys.h"
#include <string>
#include <vector>
#include <cstdint>
#include <functional>

namespace engine {

struct DirEntry
{
  std::string name;       // UTF-8
  std::int64_t size = 0;
  bool isDir = false;
  bool isParent = false;  // the ".." entry
  std::string modified;   // formatted timestamp (empty for "..")
  std::int64_t mtimeSecs = 0;   // modification time in whole seconds (local time, comparable between
                                // local and remote listings); 0 = unknown
  bool mtimeHasSeconds = true;  // false when the listing only gave minute (or coarser) precision
  std::string rights;     // remote: unix rights string (e.g. "rwxr-xr-x"); empty for local
  std::string owner;      // remote: owner[/group]; empty for local
  std::string ownerName;  // remote: owner alone (name, or numeric id when the server gives no name)
  std::string groupName;  // remote: group alone
  bool isLink = false;    // a symbolic link (local or remote)
  std::string linkTarget; // where it points, when known
  bool encrypted = false;     // file encryption: name (as shown) and contents are encrypted on the server
  bool undecryptable = false; // ...or the name looks like it, but not with this key: it is shown as it is there
  bool inaccessible = false;   // a remote directory whose permissions do not let the user in
};

// The texts of the bridge in the user's language: what the interface's T() does (translate.h), UTF-8. Unset: English. Before anything
// else is called; any thread may ask.
void setTranslator(std::string (*translate)(const std::string & english));

// Engine version/banner (proves winscpcore is linked and callable).
std::string banner();

//--- diagnostics log ---
// Append a line to the diagnostics log (logPath(): a private per-user directory), flushed immediately.
void logLine(const std::string & msg);
// Path of the diagnostics log file (for showing the user / opening it).
std::string logPath();
// Install signal handlers that dump a backtrace to the log on a hard crash. Call once at startup.
void installCrashHandler();

// List a local directory via the ported engine file enumeration (FindFirst/TSearchRec).
// Returns entries sorted dirs-first then by name; includes ".." unless at root.
std::vector<DirEntry> listLocalDir(const std::string & utf8Path);

// Path helpers (ported engine routines).
std::string homeDir();
std::string parentDir(const std::string & utf8Path);
std::string joinPath(const std::string & dir, const std::string & name);
// Numbers for people are written as the system's settings say ("1.206 KB"). Unset (the command-line tool): "1,206 KB", "3.91 KB".
void setNumberFormat(std::string (*grouped)(std::int64_t), const std::string & decimalPoint);
std::string formatSize(std::int64_t bytes);        // "28.0 KB"
std::string formatPanelSize(std::int64_t bytes);   // "29 KB": the Size column of a panel
void setPanelSizeFormat(int format);               // ... or 0 = bytes "28,672", 2 = short "28.0 KB" (1 = kilobytes, the default)

// Copy a local file (real file operation via the platform layer). Returns true on success.
// With times, permissions, links as links. `over`: a file that is there is replaced (whoever says so has asked); else that is an error.
bool copyFile(const std::string & srcUtf8, const std::string & dstUtf8, bool move = false, bool over = false, std::string * error = nullptr);
// Would `file` go to the directory it is in already, or a directory into itself?
bool ontoItself(const std::string & file, const std::string & dir, const std::string & as = std::string());        // as: the name it gets there, if that is another one
// Two ways to write one entry of a directory ("File" and "file" on a disk that does not distinguish them)
bool sameLocalEntry(const std::string & a, const std::string & b);
std::int64_t localSeconds(std::int64_t unixTime);           // as DirEntry::mtimeSecs
// Renames, and replaces nothing. 0, or an error number (EEXIST)
int renameToNew(const std::string & from, const std::string & to);

// Local file operations (std::filesystem). `dir` is the directory; `name`/`old`/`new` are entries.
bool localMakeDir(const std::string & dirUtf8, const std::string & nameUtf8, std::string * error = nullptr);
bool localDelete(const std::string & dirUtf8, const std::string & nameUtf8, std::string * error = nullptr);
bool localRename(const std::string & dirUtf8, const std::string & oldUtf8, const std::string & newUtf8,
                 std::string * error = nullptr);

//--- remote SFTP session (a single active session; mirrors the local panel) ---
struct ConnectResult
{
  bool ok = false;
  std::string error;        // human-readable on failure
  std::string currentDir;   // resolved home directory on success
  bool cancelled = false;   // the user cancelled it (engine::cancelConnect)
  std::string newPassword;  // the server had the user change an expired password while logging in: the new one
};

// File-transfer protocol for a remote session.
enum class Protocol { Sftp = 0, Scp = 1, WebDav = 2, S3 = 3, Ftp = 4, Rclone = 5 };   // Rclone: `host` is a storage of rclone's configuration

// The rest of WinSCP's Advanced Site Settings. To be stored with a site, copied and set by the test tools a
// member only has to be listed in eachSiteOption(); it is stored when it differs from its default. The defaults
// are what sites of older versions get: they stay as those sites have always behaved, which is not WinSCP's
// default everywhere (marked "WinSCP: ...").
// "Automatic" switches: 0 = auto, 1 = on, 2 = off.
struct SiteOptions
{
  // Environment
  int timeOffset = 0;             // server time zone offset in minutes: SCP (listings without a zone), FTP without MLSD
  bool timeOffsetAuto = true;     // FTP: "Detect automatically"
  bool dstWin = false;            // SFTP/SCP: "Adjust remote timestamp with DST" instead of "to local conventions"
  // Environment > Encryption (SFTP). The key is a secret of ConnectOptions; this says that there has to be one:
  // connect() asks for a key that is missing, and never goes on without (files would be uploaded readable).
  bool encryptFiles = false;
  // Environment > Recycle bin
  bool recycleDeleted = false, recycleOverwritten = false;
  std::string recyclePath;        // empty = /tmp (WinSCP)
  // Environment > Directories
  bool rememberDir = false;       // the panels' directories are stored with the site when it is closed (WinSCP: on)
  bool syncBrowsing = false;      // the interface's Synchronize Browsing, for this session
  bool cacheDirs = false, cacheDirChanges = false, cachePermanent = false;   // (WinSCP: all on)
  bool resolveLinks = true;
  bool followLinks = false;       // transfers go into links to directories
  // Environment > FTP (automatic switches, but for the first two)
  std::string ftpAccount;                          // a second password (a secret, kept as the passwords are)
  std::string ftpPostLogin;                        // post login commands: one per line
  int ftpListAll = 0, ftpMlsd = 0, ftpForcePasvIp = 0, ftpHost = 0;
  // Connection
  int ipVersion = 0;              // 0 = auto, 1 = IPv4, 2 = IPv6: SSH (also to the tunnel's host), FTP
  bool bufferOpt = true;          // "Optimize connection buffer size"
  // Connection > Proxy (SSH, also the tunnel's connection)
  std::string proxyTelnetCommand = "connect %host %port\\n", proxyLocalCommand;
  bool proxyLocalhost = false;
  int proxyDns = 0;               // automatic switch
  // SSH, SSH > Key exchange. The lists are the engine's names in order of preference ("aes,chacha20,...,WARN,...");
  // empty = the engine's own order, also of later versions.
  bool compression = false;
  std::string cipherList, kexList;
  int rekeyMinutes = 60; std::string rekeyData = "1G";
  // SSH > Authentication > GSSAPI (Kerberos), also the tunnel's connection. On as in WinSCP: without a ticket nothing
  // is different. Delegation gives the server the user's ticket, to log in elsewhere with.
  bool gssapiAuth = true, gssapiDelegate = false, gssapiKex = false;
  // Environment > SFTP
  std::string sftpServer;         // empty = the server's sftp subsystem
  bool scpFallback = false;       // (WinSCP: on)
  int sftpMaxVersion = -1;        // -1 = auto
  bool posixRename = false;
  int sftpRealPath = 0, sftpBugSymlink = 0, sftpBugSignedTs = 0;             // automatic switches
  // Environment > SCP/Shell
  std::string shell, returnVar;   // empty = the user's, detected
  std::string listingCommand = "ls -la";
  bool clearAliases = true, clearNationalVars = true, ignoreLsWarnings = true, lsFullTime = true, scp1 = false;
  int lookupGroups = 0;           // automatic switch
  // SSH > Authentication. noUserAuth: "Bypass authentication entirely" - nothing is given to the server
  bool noUserAuth = false, authKi = true, authKiPassword = true;
  std::string sshCert;            // "Certificate to use with the private key": an OpenSSH certificate (.pub) beside the key file
  bool sshLegacyDes = false;      // "Enable legacy use of single-DES"
  // SSH > Bugs (automatic switches; not for the connection to a tunnel, as in WinSCP)
  int bugHmac = 0, bugDeriveKey = 0, bugRsaPad = 0, bugPkSessId = 0, bugRekey = 0, bugMaxPkt = 0, bugIgnore = 0, bugWinAdj = 0;
  int tunnelLocalPort = 0;        // Connection > Tunnel: 0 = one that is free
  // Connection > TLS/SSL: 0 = TLS 1.0 ... 3 = TLS 1.3. The certificate is for FTP and WebDAV; its passphrase is a secret of ConnectOptions.
  int tlsMin = 2, tlsMax = 3;
  bool tlsReuse = true;           // FTP: the data connections continue the TLS session of the control connection
  std::string tlsCert;            // client certificate with its key: .pfx, .p12, .pem, .key (and the certificate beside it, .cer or .crt)
  // Environment > WebDAV
  bool davLiberalEscaping = false, davRedirects = false;
  // S3
  std::string s3Region;           // empty = us-east-1
  bool s3VirtualHost = false;     // the bucket in the host name (WinSCP: on) instead of in the path
  bool s3RequesterPays = false;
  bool s3Env = false;             // credentials from the AWS environment: the variables, or
  std::string s3Profile;          // this profile of ~/.aws/credentials and ~/.aws/config; empty = "General"
  std::string s3RoleArn;          // Amazon only: the role taken on (AWS STS) with these credentials; empty = the one of the AWS environment, if any
  std::string s3RoleSession;      // ...under this name (empty: WinSCP's). As in WinSCP not in the dialog; it comes with imported sites
  // The site was imported (or is part of something imported) and has commands - siteCommands() - that the user has
  // not confirmed: connect() asks before anything of it runs.
  bool commandsUnseen = false;
};
// f(key, member) for a switch or a text, f(key, member, min, max) for a number.
template <class O, class F> void eachSiteOption(O & o, F f)
{
  f("timeOffset", o.timeOffset, -26 * 60, 26 * 60);
  f("timeOffsetAuto", o.timeOffsetAuto);
  f("dstWin", o.dstWin);
  f("ftpMlsd", o.ftpMlsd, 0, 2);
  f("encryptFiles", o.encryptFiles);
  f("recycleDeleted", o.recycleDeleted);
  f("recycleOverwritten", o.recycleOverwritten);
  f("recyclePath", o.recyclePath);
  f("rememberDir", o.rememberDir);
  f("syncBrowsing", o.syncBrowsing);
  f("cacheDirs", o.cacheDirs);
  f("cacheDirChanges", o.cacheDirChanges);
  f("cachePermanent", o.cachePermanent);
  f("resolveLinks", o.resolveLinks);
  f("followLinks", o.followLinks);
  f("ftpPostLogin", o.ftpPostLogin);
  f("ftpListAll", o.ftpListAll, 0, 2);
  f("ftpForcePasvIp", o.ftpForcePasvIp, 0, 2);
  f("ftpHost", o.ftpHost, 0, 2);
  f("ipVersion", o.ipVersion, 0, 2);
  f("bufferOpt", o.bufferOpt);
  f("proxyTelnetCommand", o.proxyTelnetCommand);
  f("proxyLocalCommand", o.proxyLocalCommand);
  f("proxyLocalhost", o.proxyLocalhost);
  f("proxyDns", o.proxyDns, 0, 2);
  f("compression", o.compression);
  f("cipherList", o.cipherList);
  f("kexList", o.kexList);
  f("rekeyMinutes", o.rekeyMinutes, 0, 1440);
  f("rekeyData", o.rekeyData);
  f("gssapiAuth", o.gssapiAuth);
  f("gssapiDelegate", o.gssapiDelegate);
  f("gssapiKex", o.gssapiKex);
  f("sftpServer", o.sftpServer);
  f("scpFallback", o.scpFallback);
  f("sftpMaxVersion", o.sftpMaxVersion, -1, 6);
  f("posixRename", o.posixRename);
  f("sftpRealPath", o.sftpRealPath, 0, 2);
  f("sftpBugSymlink", o.sftpBugSymlink, 0, 2);
  f("sftpBugSignedTs", o.sftpBugSignedTs, 0, 2);
  f("shell", o.shell);
  f("returnVar", o.returnVar);
  f("listingCommand", o.listingCommand);
  f("clearAliases", o.clearAliases);
  f("clearNationalVars", o.clearNationalVars);
  f("ignoreLsWarnings", o.ignoreLsWarnings);
  f("lsFullTime", o.lsFullTime);
  f("scp1", o.scp1);
  f("lookupGroups", o.lookupGroups, 0, 2);
  f("noUserAuth", o.noUserAuth);
  f("authKi", o.authKi);
  f("authKiPassword", o.authKiPassword);
  f("sshCert", o.sshCert);
  f("sshLegacyDes", o.sshLegacyDes);
  f("bugHmac", o.bugHmac, 0, 2);
  f("bugDeriveKey", o.bugDeriveKey, 0, 2);
  f("bugRsaPad", o.bugRsaPad, 0, 2);
  f("bugPkSessId", o.bugPkSessId, 0, 2);
  f("bugRekey", o.bugRekey, 0, 2);
  f("bugMaxPkt", o.bugMaxPkt, 0, 2);
  f("bugIgnore", o.bugIgnore, 0, 2);
  f("bugWinAdj", o.bugWinAdj, 0, 2);
  f("tunnelLocalPort", o.tunnelLocalPort, 0, 65535);
  f("tlsMin", o.tlsMin, 0, 3);
  f("tlsMax", o.tlsMax, 0, 3);
  f("tlsReuse", o.tlsReuse);
  f("tlsCert", o.tlsCert);
  f("davLiberalEscaping", o.davLiberalEscaping);
  f("davRedirects", o.davRedirects);
  f("s3Region", o.s3Region);
  f("s3VirtualHost", o.s3VirtualHost);
  f("s3RequesterPays", o.s3RequesterPays);
  f("s3Env", o.s3Env);
  f("s3Profile", o.s3Profile);
  f("s3RoleArn", o.s3RoleArn);
  f("s3RoleSession", o.s3RoleSession);
  f("commandsUnseen", o.commandsUnseen);
}
// Sets the member `key` from a text (test tools). False: there is no such member.
bool setSiteOption(SiteOptions & o, const std::string & key, const std::string & value);
// SiteOptions::cipherList / kexList as the engine takes it: every algorithm it has, those the list does not name where
// their importance puts them. Empty = the engine's own order.
std::string fullAlgorithmList(bool kex, const std::string & list);
extern const char * const kDefaultRecyclePath;   // "/tmp"

// File encryption: a new random key, and whether a typed one can be used (`error`: WinSCP's explanation).
std::string generateEncryptKey();
bool validateEncryptKey(const std::string & key, std::string * error);

// The types of FTP proxies, WinSCP's list: what they are told when the session logs in (LogOnToServer in FtpControlSocket.cpp).
// ConnectOptions::proxyMethod is kFtpProxy + 1 for the first one (WinSCP's FtpProxyLogonType + kFtpProxy).
constexpr int kFtpProxy = 10, kFtpProxyCount = 8;
extern const char * const kFtpProxyTypes[kFtpProxyCount];
inline bool isFtpProxy(int proxyMethod) { return proxyMethod > kFtpProxy && proxyMethod <= kFtpProxy + kFtpProxyCount; }

// Everything the Login dialog can configure for one connection.
struct ConnectOptions : SiteOptions
{
  std::string host; int port = 22;
  std::string user, password;
  std::string s3Token;            // S3: session token of temporary credentials (a secret, kept as the passwords are)
  std::string encryptKey;         // encryptFiles: the AES-256 key, 64 hexadecimal digits (a secret, too)
  std::string certPass;           // tlsCert: the passphrase of its private key (a secret, too; never sent to anybody)
  Protocol protocol = Protocol::Sftp;
  bool tls = false;               // WebDAV/S3: HTTPS. FTP: TLS (see ftpExplicitTls)
  bool ftpExplicitTls = true;     // FTP + tls: explicit (AUTH TLS, port 21) vs implicit (port 990)
  bool ftpPassive = true;         // FTP passive mode
  bool serverCrLf = false;        // the server's text files use CR/LF line endings (Windows servers);
                                  // only matters for text-mode transfers over SFTP/SCP
  int utf8Names = 0;              // UTF-8 encoding for file names: 0 = auto-detect, 1 = on, 2 = off.
                                  // (SCP on a server whose shell locale is not UTF-8, or an FTP server
                                  // that does not announce UTF8, needs "on" for non-ASCII names.)
  std::string keyFile;            // SSH private key; `password` is then its passphrase
                                  // A public key file (.pub) selects that key among the agent's.
  bool agentForward = false;      // SSH: "Allow agent forwarding" - the server can use the agent for logins from there
  bool useAgent = true;           // SSH: try the keys of the running ssh-agent first (also for the tunnel)
  // SSH tunnel (jump host): the session is opened through a local port forwarded by this SSH server.
  bool tunnel = false;
  std::string tunnelHost; int tunnelPort = 22;
  std::string tunnelUser, tunnelPassword, tunnelKeyFile;   // tunnelPassword = key passphrase if a key is set
  // Proxy. method: 0 = none, 1 = SOCKS4, 2 = SOCKS5, 3 = HTTP (CONNECT); for SSH connections (SFTP, SCP and
  // the tunnel) also 4 = Telnet, 5 = a local command; for FTP also kFtpProxy + 1...8, an FTP proxy: kFtpProxyTypes.
  int proxyMethod = 0;
  std::string proxyHost; int proxyPort = 0;
  std::string proxyUser, proxyPassword;
  // Directories the session opens in (WinSCP's Environment > Directories); empty = the home
  // directory / the local panel stays where it is. Used by the GUI, not by the engine.
  std::string remoteDir, localDir;
  // WinSCP's Connection page. timeout: seconds the server may stay silent before "Host is not
  // communicating" is asked (WinSCP: 15). Keepalives keep a quiet connection alive (and find a dead
  // one): SSH 0 = off, 1 = null SSH packets, 2 = dummy protocol commands (WinSCP default: off);
  // FTP 0 = off, 1 = dummy protocol commands, 2 = and additionally reading the current directory
  // (default: dummy commands). Intervals in seconds.
  int timeout = 15;
  int pingType = 0, pingInterval = 30;
  int ftpPingType = 1, ftpPingInterval = 30;
  // Used by the GUI only: the saved site this comes from ("Folder/Name", empty = none), its color
  // (0xRRGGBB, 0 = none) and note.
  std::string siteName, note;
  int color = 0;
};

// The system has a GSSAPI (Kerberos) library: "Attempt GSSAPI authentication" can work.
bool gssapiAvailable();
// ... and the user has a ticket that has not expired (only the ticket cache is read, nobody is asked).
bool gssapiTicket();

// The profiles with credentials in the AWS configuration files, and the access key ID that a session with
// credentials from the AWS environment uses, if it is known without asking anybody.
std::vector<std::string> s3Profiles();
std::string s3EnvAccessKey(const std::string & profile);
std::string s3EnvRoleArn(const std::string & profile);      // ... and the role it takes on
bool isAmazonS3(const std::string & host);                  // only there a role can be taken on

// What a site has run without further ado, one line each: a local proxy command (on this computer!), the Telnet
// proxy's command, post login commands, the SFTP server, the shell, the listing command.
std::vector<std::string> siteCommands(const ConnectOptions & o);
// The local proxy command with its patterns (%host, %port, %user, %pass, %proxyhost, %proxyport) filled in.
std::string localProxyCommand(const ConnectOptions & o, bool hidePassword);

// Sites of other programs (WinSCP's Import Sites, with its own readers). `file`: empty = where that
// program keeps them. Passwords come along where the program stores them readably; `warning` says what
// of a site could not be taken over. Workspaces are left out.
enum class SiteSource { Putty, FileZilla, OpenSsh, WinScpIni };
struct ImportedSite { std::string name; ConnectOptions o; std::string warning; };
std::vector<ImportedSite> importSites(SiteSource source, const std::string & file, std::string * error);
// The host keys a WinSCP.ini holds for these sites of it (as WinSCP does when it imports them).
// "host:port" each. refused: this computer knows another key of that host; it stays the one that counts.
struct ImportedKeys { std::vector<std::string> added, refused; };
ImportedKeys importHostKeys(const std::string & iniFile, const std::vector<std::string> & names);

// An authentication prompt the server (or the tunnel's server) asks during connect:
// password, key passphrase, keyboard-interactive / 2FA challenges, proxy credentials.
struct PromptRequest
{
  int kind = 0;                         // engine TPromptKind (informational)
  bool forTunnel = false;               // asked by the SSH tunnel (jump host), not the target server
  std::string name;                     // dialog caption (e.g. "Server prompt - user@host")
  std::string instructions;             // server-supplied text, may be empty
  std::vector<std::string> prompts;     // one label per field
  std::vector<bool> echo;               // per field: false = hide typing (password-style)
  bool rejected = false;                // the password (passphrase) stored, or entered before, was not accepted
  std::string account;                  // whose: user@host, of the jump host for the tunnel
  bool passphrase = false;              // of a key, not the password of the account
  bool newPassword = false;             // the server wants the password changed: current, new, new again
};
// Asked on the thread that called connect() (the UI thread). Fill `answers` (one per prompt) and
// return true, or return false to cancel the login. If no callback is set, every field is answered
// with the session password (headless tools).
void setPromptCallback(const std::function<bool(const PromptRequest &, std::vector<std::string> & answers)> & cb);

//--- keeping the GUI alive while the engine works on its thread ---
// The engine calls `pump` about every 100 ms while it waits (connecting, listing, ...) on the thread
// that calls setGuiPump (the UI thread). The pump may repaint and handle the Connecting window, but
// must not call the engine: work that would is deferred while insideEngine() is true.
void setGuiPump(const std::function<void()> & pump);
// True while the UI runs inside an engine call on its thread (the pump, a question, a prompt):
// nothing may call the engine then - such work is deferred until it is false.
bool insideEngine();
// A question asked from another thread has been answered, on the UI thread: the engine is not lent to it any more, before that thread goes on.
void questionAnswered();
long pumpCount();   // how many times the pump ran (tests)
// Cancel of the Connecting window: the session being opened is aborted at the engine's next wait.
void cancelConnect();
// The steps of opening a session ("Searching for host...", "Authenticating...", "Session started."),
// as WinSCP's Authenticate window lists them. UI thread, while connect() runs.
void setInformationCallback(const std::function<void(const std::string &)> & cb);

// The SSH agent socket to use instead of $SSH_AUTH_SOCK ("" = the environment's). A desktop may
// not pass the variable to applications started from its menu. "~/" is the home directory.
void setAgentSocket(const std::string & path);
// The agent socket in effect ("" = none), and whether something is there to talk to.
std::string agentSocket();
bool agentAvailable();
// Its keys, in its order. False: it does not answer, or not as an agent. It may take its time (15 s); any thread.
bool agentIdentities(std::vector<agentkeys::Key> & keys);

// The private key to give the system ssh client (Open Terminal) for `keyFile` (`passphrase` is its
// passphrase). OpenSSH cannot read .ppk keys: those are converted to a temporary OpenSSH file
// (`temporary`), which the caller removes once ssh no longer needs it; so is the link that stands in
// for a path containing '%' (which ssh cannot take).
struct TerminalKey { std::string path, error; bool temporary = false, wrongPassphrase = false; };
TerminalKey terminalKeyFile(const std::string & keyFile, const std::string & passphrase);

//--- public keys on the server (WinSCP's "Install Public Key into Server") ---
// The line for authorized_keys ("ssh-ed25519 AAAA... comment") of a private key in any format, or of a .pub file.
struct PublicKeyLine
{
  std::string line, comment, error;
  bool needsPassphrase = false;   // it can only be read with the key's passphrase (`error`: it was a wrong one)
  bool encrypted = false;         // the private key has a passphrase
  bool certificate = false;       // an OpenSSH certificate: does not belong in authorized_keys
};
PublicKeyLine publicKeyLine(const std::string & keyFile, const std::string & passphrase);
// Adds the line to ~/.ssh/authorized_keys of the active session's account (SFTP), if it is not there. What is in the file
// is never rewritten, only added to. `message`: what was done, and what is to be looked at.
bool installPublicKey(const std::string & line, std::string * message, std::string * error);
// The server's name for itself ("OpenSSH_9.6"), and whether it uses that file.
std::string sshImplementation();
bool sshIsOpenSsh();

// WinSCP's Change Password: logs in once more for it; the server's questions are asked with the prompt callback. Only when
// the server has accepted it, `newPassword` is set and the session (its later connections) uses it.
bool changePassword(std::string & newPassword, std::string * error);

// Open a remote session (blocking) and make it the active one (a new tab).
ConnectResult connect(const ConnectOptions & options);

// Open a remote session (blocking). One session at a time; a new connect replaces the old.
// `protocol` selects SFTP (default) or SCP — both run over the same SSH transport.
ConnectResult connectSftp(const std::string & host, int port,
                          const std::string & user, const std::string & password,
                          Protocol protocol = Protocol::Sftp, bool tls = false,
                          const std::string & keyFile = "");   // private key path (SSH); password = its passphrase
bool remoteConnected();
std::string remoteCurrentDir();
// The session's directory caches (WinSCP's Commands > Clear Caches)
bool cachesEmpty();
void clearCaches();
void clearCachesOf(int tab);               // ...of whichever session
// The active session was open and its connection is gone (dropped by the server, the network, a
// sleeping laptop): every remote call now fails with "not connected".
bool sessionLost();
// Open the active session again with the options (and the credentials typed at its prompts) it was
// opened with, in the same tab. On failure the lost session stays, so it can be retried or closed.
ConnectResult reconnect();
// Test hook: close the active session's connection without removing the session.
void debugDropConnection();

// Richer transfer progress, reported during upload/download.
struct TransferProgress
{
  std::string file;            // current file name (UTF-8)
  std::int64_t transferred = 0; // bytes transferred for this file
  std::int64_t total = 0;       // total bytes for this file (0 if unknown)
  std::int64_t cps = 0;         // current speed, bytes/sec
};
// Register a transfer-progress sink. Return TRUE to request cancellation of the current transfer.
// Pass an empty std::function to clear. Fired on the thread running the transfer.
void setProgressSink(const std::function<bool(const TransferProgress &)> & cb);
// A question the engine asks while a session is being opened: the server's identity (an SSH host key
// that is not cached or does not match, a TLS certificate that is not trusted) and the few other
// questions of a login. The buttons are the engine's own (WinSCP's labels: "Accept", "Connect Once",
// "Update", "Add", ...), in WinSCP's order; the callback returns the index of the chosen one, or -1
// for "Cancel". Only called on the thread that opened the session, while it opens it. Unset, or for a
// connection opened without a user (parallel transfers, unattended reconnects), an identity question
// is answered Cancel: no server is ever trusted without being asked.
//
// The same callback gets the engine's timed questions on the UI thread: "connection lost -
// Reconnect" (pressed by itself after a few seconds, WinSCP's automatic reconnect) and "host is not
// communicating - Retry / Abort" (closes by itself when data arrives).
struct ServerQuery
{
  enum Kind { Information, Warning, Error, Confirmation };
  Kind kind = Warning;
  bool identity = false;              // host key / certificate verification
  bool changed = false;               // ... and the cached key does not match (possible attack)
  bool careful = false;               // Enter refuses (the commands of an imported site)
  std::string mainInstruction;        // the first, bold line
  std::string message;                // the rest
  std::vector<std::string> buttons;   // labels, without '&'
  int cancelIndex = -1;               // the button that refuses (-1: none)
  int timeoutMs = 0;                  // > 0: button timeoutIndex presses itself after that long
  int timeoutIndex = -1;
  int pollMs = 0;                     // > 0: call poll() that often; true = the question is answered
  std::function<bool()> poll;         //       by itself - return -2 then
  // Buttons that do not answer: WinSCP's "Copy Key" and "Paste key". On the thread that shows the question. Returns the button (of `buttons`)
  // that is answered with by that, or -1: the question stays. `said` is then what to tell the user ("" = nothing).
  struct Extra { std::string label; std::function<int(std::string & said)> press; };
  std::vector<Extra> extras;
};
// The system's clipboard, for those. Called on the thread that shows the question.
void setClipboard(const std::function<void(const std::string &)> & copy, const std::function<std::string()> & paste);
void setQueryCallback(const std::function<int(const ServerQuery &)> & cb);
// List the remote directory (empty path = current/home). Sorted dirs-first; includes "..".
// On failure (cannot change to / read the directory) returns what could be read - usually nothing -
// and sets `error` to the engine's message; the session stays in its previous directory.
// `mayUseCache`: going to another directory, which a site with "Cache visited remote directories" shows as it
// was read before; everything else (a refresh, looking before an operation) always asks the server.
std::vector<DirEntry> listRemoteDir(const std::string & utf8Path, std::string * error = nullptr, bool mayUseCache = false);
// Does the active session look where symbolic links point to? (If not, a link may be a directory.)
bool remoteResolvesLinks();

//--- protecting stored passwords with a master password ---
// WinSCP's own scheme (Cryptography.cpp): AES-256 with a key derived from the master password and a
// random salt, plus a MAC. The result is text (hex) for the settings store.
std::string protectSecret(const std::string & plainUtf8, const std::string & masterPassword);
// False if the master password is wrong or the value is damaged; `plain` is then left alone.
bool unprotectSecret(const std::string & hex, const std::string & masterPassword, std::string & plainUtf8);
// A value that tells whether a master password is the right one without storing it.
std::string masterVerifier(const std::string & masterPassword);
bool masterVerify(const std::string & masterPassword, const std::string & verifierHex);

//--- transfer settings (WinSCP "Transfer Settings": TCopyParamType) ---
// Apply to every upload, download and synchronization started after they are set.
struct TransferSettings
{
  int mode = 0;                    // 0 = binary, 1 = text (convert line endings), 2 = automatic: text for
                                   //     files matching textMask, binary for the rest
  std::string textMask;            // "*.txt; *.html; ..." - empty = the engine's default list
  bool preserveTime = true;        // keep the source file's modification time
  bool setRights = false;          // upload: set these permissions on uploaded files...
  std::string rightsOctal = "644"; //   (directories also get x where r is set)
  int fileNameCase = 0;            // 0 = no change, 1 = UPPER CASE, 2 = lower case, 3 = lower case 8.3
  int resume = 1;                  // transfer to a temporary ".filepart" and resume an interrupted transfer:
                                   //   0 = all files, 1 = files above resumeThresholdKB, 2 = never
  std::int64_t resumeThresholdKB = 100;
  int speedLimitKB = 0;            // KB/s, 0 = unlimited
  std::string fileMask;            // include/exclude mask ("*.jpg; *.png | *.tmp"), empty = everything
  bool newerOnly = false;          // transfer only files newer than the target
  bool excludeHidden = false;      // skip hidden (dot) files
  bool addXToDirs = true;          // with setRights: directories also get x where r is set
  bool preserveTimeDirs = false;   // with preserveTime: also of directories
  bool ignorePermErrors = false;   // upload: a file whose permissions or time cannot be set is not a failure
  bool preserveReadOnly = false;   // download: a file nobody may write is read-only here, too
  bool calculateSize = true;       // add the sizes up before starting (total progress)
  bool removeBomEof = false;       // upload as text: leave out the byte-order mark and the final Ctrl+Z
  bool excludeEmptyDirs = false;
  bool encryptNewFiles = true;     // a session that encrypts files: also those that are new on the server
  std::string newNames;            // of one transfer, never stored: the mask of the names there ("*.bak"; see nameAsMask), empty = unchanged
  bool operator==(const TransferSettings & o) const;
  bool operator!=(const TransferSettings & o) const { return !(*this == o); }
};
// The settings of what is started from now on without settings of its own (the preset in use).
void setTransferSettings(const TransferSettings & settings);
TransferSettings transferSettings();

// What of the settings has no meaning somewhere: WinSCP's cpa* flags (CopyParam.h), which gray it out.
enum TransferLimit { tlMaskOnly = 0x01, tlNoMode = 0x02, tlNoMask = 0x04, tlNoTime = 0x10, tlNoRights = 0x20, tlNoReadOnly = 0x40,
                     tlNoIgnorePermErrors = 0x80, tlNoNewerOnly = 0x100, tlNoEof = 0x200, tlNoBom = 0x400, tlNoTimeDirs = 0x800, tlNoEncrypt = 0x2000,
                     tlNoSize = 0x4000 };
enum class TransferSide { Any, Upload, Download };
int transferLimits(TransferSide side);     // of the active session; 0 without one, or while the engine is busy
// "Transfer type: Text; Set permissions: rw-r--r--; ..." as WinSCP says it, and whether anything of it can be used
std::string transferInfo(const TransferSettings & settings, const std::string & separator, int limits = 0);
bool transferUsable(const TransferSettings & settings, int limits);

// WinSCP's transfer settings presets (TCopyParamList) and when one is selected by itself (TCopyParamRule): masks,
// an empty one matches everything.
struct TransferRule { std::string hostName, userName, remoteDir, localDir; };
struct TransferPreset { std::string name; TransferSettings settings; bool hasRule = false; TransferRule rule; };
std::vector<TransferPreset> defaultTransferPresets();
bool validatePresetName(const std::string & name, std::string * error);
int matchTransferRule(const std::vector<TransferPreset> & presets, const TransferRule & where);   // the first one, or -1
std::string transferRuleInfo(const TransferRule & rule, const std::string & separator);
// The engine's default text-file mask (shown when the user has not set one).
std::string defaultTextMask();
// Is `mask` a valid file mask? On failure `error` gets the reason.
bool validateFileMask(const std::string & mask, std::string * error = nullptr);
// The masks a file mask consists of, and back (WinSCP's file mask editor). False: not valid.
struct FileMaskParts { std::vector<std::string> includeFiles, excludeFiles, includeDirectories, excludeDirectories; };
bool splitFileMask(const std::string & mask, FileMaskParts & parts, std::string * error = nullptr);
bool composeFileMask(const FileMaskParts & parts, std::string & mask, std::string * error = nullptr);
// Which of `entries` match the WinSCP file mask `mask` ("*.txt", "*.jpg; *.png | thumb*", "*>1M", a
// trailing "/" for directories): matches[i] for entries[i]. An empty mask matches everything.
// Returns false (and everything matching) for an invalid mask.
bool matchFileMask(const std::string & mask, const std::vector<DirEntry> & entries, std::vector<bool> & matches,
                   std::string * error = nullptr);
// WinSCP's file colors: for each entry of `dir` the first of these masks that matches it, -1 = none. Masks with a path are for the files
// of that directory, "name/" for directories. What cannot be understood matches nothing.
std::vector<int> firstMatchingMasks(const std::vector<std::string> & masks, const std::string & dir, const std::vector<DirEntry> & entries);

// What the transfer settings left out (file mask, newer files only, hidden files, empty directories) of a file or
// directory: the file itself, or something in it as far as that is known - of a moved directory always, as it then stays.
// That is no error, but it has not been transferred, or not moved, and the user has to see it.
struct LeftOut { bool any = false, folder = false, kept = false; };     // kept: an existing file was not to be overwritten

//--- questions of a transfer: "Overwrite remote file 'x'?", "append or resume?", "resume the partial file?" ---
// With WinSCP's answers. Those "to all" are remembered for what was started together.
struct TransferQuestion
{
  std::string mainInstruction, message;        // message: the sizes and times of both files, in lines with tabs
  std::string file;                            // the name at the target
  bool upload = false;
  struct Button { unsigned answer = 0; std::string label, caption; };       // caption: with its mnemonic, "" = like the label
  std::vector<Button> buttons;
  bool overwrite = false;                      // else append or resume / resume
  bool neverAsk = false;                       // has "Never ask me again"
};
struct TransferAnswer
{
  enum : unsigned { Yes = 0x01, No = 0x04, Cancel = 0x10, YesToAll = 0x20, NoToAll = 0x40, Retry = 0x100, Rename = 0x200, Newer = 0x800, Abort = 0x80, Skip = 0x400 };     // the engine's
  unsigned answer = Cancel;
  bool neverAgain = false;                     // "Never ask me again" (with Yes)
  std::string newName;                         // with Rename
};
// For transfers on the session itself (uploadToRemote / downloadFromRemote, not plain ones): called on their thread. Without it
// they overwrite. Setting it forgets the answers given "to all".
void setTransferQuestions(const std::function<TransferAnswer(const TransferQuestion &)> & cb);
// Preferences: ask before a file is overwritten; before a partial file is resumed (which only happens below the size set in Endurance)
void setConfirmations(bool overwrite, bool resume);

// Transfer a single file over the live SFTP session (TTerminal CopyToRemote/CopyToLocal).
// localPath/remotePath are full paths; the target is a directory. Returns true on success;
// on failure `error` (if non-null) gets a human-readable message.
// `plain` = an internal transfer of exactly this file (edit / open / compare / drag-out / new file):
// binary, no file mask, no renaming, no speed limit, no .filepart - the user's Transfer Settings
// are for the transfers they start, and e.g. a mask of "*.jpg" must not stop F4 from opening a .txt.
// `settings`: of this transfer (null = the ones in use). `move`: the source is deleted, as far as it was transferred.
bool uploadToRemote(const std::string & localPathUtf8, const std::string & remoteDirUtf8,
                    std::string * error = nullptr, bool plain = false, const TransferSettings * settings = nullptr, bool move = false, LeftOut * left = nullptr);
bool downloadFromRemote(const std::string & remotePathUtf8, const std::string & localDirUtf8,
                        std::string * error = nullptr, bool plain = false, const TransferSettings * settings = nullptr, bool move = false, LeftOut * left = nullptr);

// Remote file operations on the live SFTP session (TTerminal). `name` is the entry name in the
// current remote directory (rename/delete look it up in the live listing). Return true on success.
bool remoteMakeDir(const std::string & nameUtf8, std::string * error = nullptr, const std::string & octal = std::string());     // octal: its permissions, "" = the server decides
// `alternative` (Shift+Delete): the other way than the site's setting - really deleted instead of moved to the
// remote recycle bin. Nothing is deleted when the recycle bin cannot take the file: that is an error.
bool remoteDelete(const std::string & nameUtf8, std::string * error = nullptr, bool alternative = false);
// Would that move the files of the current directory to the recycle bin (the text of the question)?
bool deleteRecycles(bool alternative = false);
// How Synchronize deletes a local file or directory (WinSCP: to the recycle bin). False, with the reason: it was not deleted. Called from the
// thread that synchronizes. Without one they are deleted for good.
void setLocalDeleter(const std::function<bool(const std::string & path, std::string * error)> & cb);
// The last operation was not done because the user said no to a question of it (the error says so, too)
bool userDeclined();
bool remoteRename(const std::string & oldNameUtf8, const std::string & newNameUtf8,
                  std::string * error = nullptr);

// Current unix permissions of a remote entry as an octal string (e.g. "644"), empty if unknown.
std::string remoteFileOctal(const std::string & nameUtf8);
// Set remote permissions from an octal string. Returns true on success.
bool remoteChmod(const std::string & nameUtf8, const std::string & octalUtf8, bool recursive = false, std::string * error = nullptr);

//--- properties: permissions, owner, group ---
struct RemoteProps
{
  bool setRights = false;  std::string octal;      // e.g. "644" (or "0644")
  bool addXToDirs = false;                         // recursive: directories also get x where r is set
  bool setOwner = false;   std::string owner;      // as typed: a name, a numeric id, or "name [id]"
  bool setGroup = false;   std::string group;
  bool recursive = false;                          // apply to a directory's contents too
  // S3, files only: the permissions (see FileAcl) to give and to take away. What is in neither stays, as do those of other accounts.
  bool setAcl = false;     int aclSet = 0, aclUnset = 0;
  bool setTags = false;    std::vector<std::pair<std::string, std::string>> tags;     // S3, one file: all of its tags from now on
};
// The permissions of a file on S3 (ACL) as WinSCP keeps them, in the bits of Unix permissions: owner, group = users of AWS, others =
// everyone; r = read, x = read the ACL, and set UID, set GID, sticky = write the ACL of the owner, the users, everyone.
struct FileAcl { std::string name, text; bool known = false; int bits = 0; };
// Owner and group of entries of the CURRENT remote directory, as WinSCP's Properties dialog shows
// them, and the users / groups the session knows (for the drop-down lists).
struct OwnershipInfo
{
  bool byId = false;                          // the session changes ownership by numeric id only (SFTP before
                                              // version 4): values read "name [id]" ("[id]" without a name)
  std::string owner, group;                   // what all the named entries share; "" when they differ
  std::vector<std::string> owners, groups;    // known users / groups; empty when the server cannot change them
};
OwnershipInfo remoteOwnership(const std::vector<std::string> & names);

// Change the properties of an entry of the CURRENT remote directory. Only the parts marked "set" are sent.
bool remoteSetProperties(const std::string & nameUtf8, const RemoteProps & props, std::string * error = nullptr);

// Create a link named `name` in the current remote directory pointing to `target`
// (symbolic = false: a hard link, where the server supports it).
bool remoteCreateLink(const std::string & nameUtf8, const std::string & targetUtf8, bool symbolic, std::string * error = nullptr);
// Lets the symbolic link `name` of the current remote directory point to `target`. The new link is made under another name and
// takes the place of the former one, which is deleted last: whatever fails, there is a link. True with `error` set: done, but
// something is left behind.
bool remoteEditLink(const std::string & nameUtf8, const std::string & targetUtf8, std::string * error = nullptr);

// Server-side copy ("Duplicate") / move of an entry of the current remote directory into `targetDir`
// under `newName` (empty = same name). No data passes through this machine.
bool remoteDuplicate(const std::string & nameUtf8, const std::string & targetDirUtf8, const std::string & newNameUtf8, std::string * error = nullptr);
bool remoteMoveTo(const std::string & nameUtf8, const std::string & targetDirUtf8, const std::string & newNameUtf8, std::string * error = nullptr);
// Several entries at once, on a thread of its own (the questions of the engine come up on the UI thread meanwhile). `step` is told what is being
// worked on and how many entries are finished; false stops the operation. The server's directory is read again once, at the end.
typedef std::function<bool(const std::string & file, int finished)> OperationStep;
struct ManyResult
{
  int done = 0;
  std::vector<std::string> failed;      // these could not be done; `error` is why (the last one)
  std::string error;
  bool cancelled = false;               // neither done nor failed: not begun, or stopped in the middle
  std::vector<std::string> finished;    // the names of those that are done
};
ManyResult remoteDeleteMany(const std::vector<std::string> & names, bool alternative, const OperationStep & step);
ManyResult remoteSetPropertiesMany(const std::vector<std::string> & names, const RemoteProps & props, const OperationStep & step);
// The permissions of these files of the current directory, asked for one by one (a listing does not have them). result.failed: not known.
ManyResult remoteAclMany(const std::vector<std::string> & names, std::vector<FileAcl> & acls, const OperationStep & step);
// The tags of a file on S3 (key, value), asked for. False: not known - the server has none, or does not say
bool remoteTags(const std::string & nameUtf8, std::vector<std::pair<std::string, std::string>> & tags, std::string * error);
// Properties > Checksum: what the server can calculate (over SFTP mostly in a separate shell session, see shellAvailable), of files and of all
// the files in directories. result: file (relative to the directory shown), checksum.
std::vector<std::string> checksumAlgorithms();
bool remoteChecksums(const std::vector<std::string> & names, const std::string & algorithm, std::vector<std::pair<std::string, std::string>> & result, const OperationStep & step, std::string * error);
// `newName`: for a single entry. `held`, `mask`: as heldDuplicate
ManyResult remoteCopyOrMoveMany(bool move, const std::vector<std::string> & names, const std::string & targetDir, const std::string & newName, const OperationStep & step,
                                int held = 0, const std::string * mask = nullptr);
// The same as remoteDuplicate with an entry kept by dragPrepare, whatever directory is shown now. Active session only.
// `mask`: the name it gets ("*.bak"), null = the same one. A directory over SFTP needs shellAvailable().
bool heldDuplicate(int held, const std::string & nameUtf8, const std::string & targetDirUtf8, std::string * error = nullptr, const std::string * mask = nullptr);

// What the active session's protocol/server can do (WinSCP disables what is not available).
enum class Capability { ChangeMode, ChangeOwner, ChangeGroup, SymbolicLink, HardLink, RemoteCopy, RemoteMove,
                        SpaceAvailable, Rename, AnyCommand, TimestampChanging, Checksum, ChangePassword, ChangeAcl, Tags };
bool remoteCapable(Capability capability);
bool encryptingFiles();     // the active session encrypts files

//--- custom commands (WinSCP's patterns: "!" the file, "!&" the selected files, "!/" the remote path, ...) ---
// What a command works on, which decides when it can be run. `error`: the patterns are not valid.
struct CommandTraits
{
  std::string error;
  bool file = false;        // "!" or "!&" (local commands: also "!^!")
  bool fileList = false;    // "!&"
  bool localFile = false;   // "!^!": the file selected in the local panel
  bool session = false;     // needs a session ("!@", "!U", "!S", ...)
};
CommandTraits commandTraits(const std::string & command, bool local);
// The patterns of a text that stand for the session and the directories, filled in to be shown (an extension's option)
std::string completeForShow(const std::string & text, const std::string & localDir);
const char * winscpVersion();             // the one this is a port of
// "!?prompt?default!": what has to be asked before the command runs, in order
struct CommandPrompt { std::string prompt, value; };
std::vector<CommandPrompt> commandPrompts(const std::string & command, bool local);
// A local command as it is run: the command for `/bin/sh -c`, and the variables ("NAME=value") that carry
// what its patterns stand for. File names are not part of the command, so they cannot add to it.
struct LocalCommandLine { std::string command; std::vector<std::string> environment; };
// Puts the answers in, and the output of the "!`local command`" patterns (run by `execute`; false = stop).
bool answerCommand(const std::string & command, bool local, const std::vector<std::string> & answers,
                   const std::string & localDir,
                   const std::function<bool(const LocalCommandLine & command, std::string & output)> & execute,
                   std::string & result, std::string * error);
LocalCommandLine completeLocalCommand(const std::string & command, const std::string & file, const std::string & localFile,
                                      const std::vector<std::string> & files, const std::string & localDir, std::string * error);
// A remote command needs a shell. SCP has one; an SFTP session opens a second, separate session for it
// (WinSCP asks first). shellAvailable: a command can run now; shellPossible: ...or after openShellSession.
bool shellAvailable();
bool shellPossible();
bool openShellSession(std::string * error = nullptr);
// Runs an answered command in the current remote directory on the given entries of it (none: a command
// that takes no files). `output` gets what it printed, also when it failed. `cancelled` is asked about ten times a second: the shell it runs
// in is closed then, and with SCP that is the session itself. `stopped`: it was.
struct CommandScope { bool directories = false, recursive = false; };
bool runRemoteCommand(const std::string & command, const std::vector<std::string> & names, const CommandScope & scope,
                      std::vector<std::string> & output, std::string * error, const std::function<bool()> & cancelled = nullptr, bool * stopped = nullptr);

//--- the console (WinSCP's TConsoleDialog) ---
// Any command, in the current remote directory: of the shell, with FTP one of the protocol. consoleReady: it can run now; else
// openShellSession first.
bool consolePossible();
bool consoleReady();
struct ConsoleResult
{
  bool ok = false;
  bool cancelled = false;     // stopped by closing the connection it ran on: there is no other way. The server may go on with it.
  bool lost = false;          // ...which was that of the session itself (SCP, FTP), or the command has ended it
  std::string error;          // what WinSCP shows in a message ("Command 'x' failed with return code 1...")
  std::string directory;      // the current one afterwards ("cd"), if the session is still there
};
// Waits for its end, on any thread; `cancelled` is asked about ten times a second. Neither the command nor what it prints goes into a log
// (they may hold passwords), unless passwords are logged, too (LogSettings::sensitive).
ConsoleResult consoleCommand(const std::string & command, const std::function<void(const std::string & line, bool error)> & output,
                             const std::function<bool()> & cancelled);

// Can this client certificate be used (a wrong or missing passphrase is no error here: `encrypted`)?
bool checkClientCertificate(const std::string & file, bool * encrypted, std::string * error);

// Disk space of the file system holding `path` (SFTP statvfs / space-available extensions, WebDAV quota).
struct SpaceInfo { std::int64_t total = 0, unused = 0, totalForUser = 0, unusedForUser = 0; };
bool remoteSpaceAvailable(const std::string & pathUtf8, SpaceInfo & info, std::string * error = nullptr);

// "Server and protocol information" of the active session, as label/value rows per section.
struct InfoRow { std::string label, value; };
struct SessionInformation
{
  std::string protocol;              // e.g. "SFTP-3", "FTP", "WebDAV", "S3"
  bool encrypted = false;            // SSH or TLS
  std::int64_t loginSecs = 0;        // when the session was opened (seconds, local time; see DirEntry::mtimeSecs)
  std::vector<InfoRow> session;      // protocol, encryption, compression, server software, fingerprints
  std::vector<InfoRow> capabilities; // "Can change permissions" -> "Yes"/"No", ...
  std::string additional;            // free text from the server (SFTP extensions, FTP FEAT, ...)
};
SessionInformation sessionInformation();

//--- find files / directory sizes ---
struct FoundFile
{
  std::string path;        // full path
  std::string dir;         // directory it is in
  std::string name;
  std::int64_t size = 0;
  bool isDir = false;
  std::string modified;    // formatted timestamp
  std::int64_t mtimeSecs = 0; bool mtimeHasSeconds = true;   // as in DirEntry
};
// Recursive search below `dir` for entries matching `mask` (WinSCP file mask: "*.txt", "*.log; *.tmp",
// "*.jpg | thumb*", "*>1M", ...). `onFound` is called for every match, `onDirectory` when a directory
// is entered; either may return true to stop. Returns false with `error` set if the search failed
// (a stopped search is not a failure). Blocking; call from a worker thread.
bool remoteFind(const std::string & dir, const std::string & mask,
                const std::function<bool(const FoundFile &)> & onFound,
                const std::function<bool(const std::string &)> & onDirectory, std::string * error = nullptr);
bool localFind(const std::string & dir, const std::string & mask,
               const std::function<bool(const FoundFile &)> & onFound,
               const std::function<bool(const std::string &)> & onDirectory, std::string * error = nullptr);

struct SizeResult { std::int64_t bytes = 0; int files = 0; int dirs = 0; };
// Total size of one entry of the CURRENT remote directory (a directory is summed recursively).
// `cancelled` (optional) is polled; returning true stops the calculation (the result is then partial
// and the function returns false with an empty error).
bool remoteCalculateSize(const std::string & name, SizeResult & result,
                         const std::function<bool()> & cancelled = nullptr, std::string * error = nullptr);
bool localCalculateSize(const std::string & path, SizeResult & result,
                        const std::function<bool()> & cancelled = nullptr, std::string * error = nullptr);

void disconnectSftp();   // closes + removes the active session (tab)

//--- session tabs (multiple concurrent connections) ---
//--- logging (WinSCP's Preferences > Logging) ---
struct LogSettings
{
  bool enabled = false;
  int level = 0;                   // -1 reduced, 0 normal, 1 debug 1, 2 debug 2
  std::string file;                // with WinSCP's patterns (!S !Y !M !D !T !P !@ !!), "~/" and %VARIABLE%; relative: in logDirectory()
  bool append = true;              // false: a session begins with an empty file
  bool sensitive = false;          // passwords, passphrases, key files
  std::int64_t maxSize = 0;        // bytes, then the file becomes <name>.1 and so on (0 = no limit)
  int maxCount = 0;                // how many of these are kept (0 = all)
  bool xml = false;                // what is changed on the servers (not by transfers in the queue, as in WinSCP)
  std::string xmlFile;
};
std::string logDirectory();
std::string defaultLogFile(bool xml);
// Also for the sessions that are open. False: the engine is busy, nothing has been done; try again.
bool setLogging(const LogSettings & settings);
// A log cannot be written: the engine has turned it off and goes on. Called on any thread.
void setLoggingFailedCallback(const std::function<void(const std::string & message)> & cb);

//--- endurance (WinSCP's Preferences > Endurance) and session upkeep ---
struct Endurance
{
  int reopenAuto = 5000;      // ms: a session that breaks during a transfer reconnects after this (0 = asks)
  int reopenAutoStall = 60000;// ms: a stalled session (server silent) is reconnected after this (0 = off)
  int reopenTimeout = 0;      // ms: keep reconnecting for this long (0 = unlimited)
};
void setEndurance(const Endurance & e);
// Preferences > Network, for the connections made from now on
struct NetworkOptions
{
  std::string externalIp;     // what an FTP server in active mode is told to connect to; "" = the address the system says
  int portMin = 0, portMax = 0;       // ... and on which ports (0 = any)
  bool knockFtp = true;       // an SFTP connection to port 22 is refused: look whether there is an FTP server, and say so
};
void setNetworkOptions(const NetworkOptions & n);
// The engine's upkeep of the open sessions (TTerminal::Idle, as WinSCP runs it when the application is
// idle): keepalives, and noticing a connection the server or the network has closed. Skipped while
// the engine is busy (a transfer, or this thread inside an engine call). Returns the sessions found
// lost by this call, each once.
struct LostSession { int index = -1; bool active = false; std::string reason; };
std::vector<LostSession> idle();
// Why the active session was lost, if known ("Network error: Software caused connection abort").
std::string sessionLostReason();
// The active session's loss has been dealt with (offered to reconnect): idle() does not report it again.
void acknowledgeLost();
int sessionCount();                 // number of open sessions
int activeSession();                // index of the active session (-1 if none)
// A number that identifies the active session for as long as its tab exists (the index changes when
// another tab is closed; a reconnect keeps the id). 0 if there is no session.
int activeSessionId();
// The same without waiting for the engine, which a job on another thread may hold for long. UI thread.
int shownSessionId();
bool engineFree();                  // nothing holds the engine now: a call would not wait
int sessionIdAt(int i);             // the id of tab i
// "sftp://user:password@host:port/dir" -> where that is. False if the text is no URL of a protocol of ours.
// `file`: as in WinSCP the last part of a path that does not end with "/" is a file, and `o` has the directory it is in.
bool parseSessionUrl(const std::string & url, ConnectOptions & o, std::string * file = nullptr);
// The active session as a URL, or as WinSCP's script. What there is of it (urlParts) and what is wanted (generateUrl)
struct UrlParts { bool userName = false, password = false, hostKey = false, remoteDir = false, specific = false, save = false, rawSettings = false; };
UrlParts urlParts();
// `paths`: files (one URL per line) instead of the session
std::string generateUrl(const UrlParts & parts, const std::vector<std::string> & paths, std::string * error);
// A transfer as it would be in a script ("Generate Code" of the Upload / Download dialog)
struct CodeTransfer
{
  bool upload = true, move = false;
  std::vector<std::string> files;      // names in the source directory
  std::string localDir, remoteDir, newName;       // newName: a name or a mask, "" = as they are
  TransferSettings settings;
};
// Commands for WinSCP's scripting, one each (scriptcode.h): `open` for the active session, and the transfer, if there is one. `password`: with it
std::vector<std::string> scriptCommands(bool password, const CodeTransfer * transfer, std::string * error);
std::string sessionLabel(int i);    // "user@host" for tab i
void switchSession(int i);          // make session i active (subsequent remote calls target it)
void closeSession(int i);           // close + remove session i
// A tab that is not connected yet (a workspace, a folder of sites): a session that has its options but
// no connection. reconnect() opens it when its tab is shown. Returns its index; the active one stays.
int addDormantSession(const ConnectOptions & o);
// A tab without a server: both panels show this computer (WinSCP's local tab). It has a place among the sessions, and is never connected, dormant or lost.
int addLocalSession();
bool sessionLocal(int i = -1);                       // -1: the active one
bool sessionDormant(int i = -1);    // -1 = the active one. (Not "lost": sessionLost() is false.)
void disconnectSession(int i = -1); // closes the connection of session i (-1: the active one), the tab stays (dormant)
void moveSession(int from, int to); // the tab was dragged to another place
void setSiteName(const std::string & name);  // the active session has been saved as this site
ConnectOptions sessionOptions(int i = -1);   // what tab i was opened with, a password typed at its prompt included

//--- the transfer queue (WinSCP's TTerminalQueue, source/core/Queue.cpp) ---
// Each session has a queue. Its transfers run in the background over connections of their own (up to
// the limit), so the session stays free for browsing. UI thread only, except where noted; none of it
// waits for a transfer, and it may be called while the engine is busy (insideEngine).
struct QueueItem
{
  enum State { Waiting, Connecting, Active, Suspended, Question, Done, Failed, Cancelled, Skipped };   // Question: see queueQuestion; Skipped: see LeftOut
  int id = 0;
  int session = 0;              // activeSessionId() of the session it belongs to
  bool upload = false, move = false;
  bool remove = false;          // a deletion (queueDelete): `source` is the directory the files are in
  bool copy = false;            // from one server to another (queueCopy): `upload` is set, `source` is a remote path, `session` the target
  std::string source, target;   // full path, and the directory it goes to
  State state = Waiting;
  std::string file;             // being transferred now (in a directory)
  int percent = 0;
  std::int64_t transferred = 0, cps = 0, secondsLeft = 0;
  std::string error;
  bool folder = false;          // the source is a directory
  bool hidden = false;          // not the user's (thumbnailFetch): it does not count as a transfer
  bool kept = false;            // (Skipped) because an existing file was not to be overwritten
};
// False for a login that cannot be repeated without the user (one-time codes): transfers then use
// the session itself (uploadToRemote / downloadFromRemote).
bool queueSupported();
// Adds transfers of the active session, one item each: local paths, or names of entries of the current
// remote directory. They keep `settings` (null = the ones in use now), whatever is changed later. Returns their ids, or none.
std::vector<int> queueAdd(bool upload, const std::vector<std::string> & sources, const std::string & targetDir, bool move, std::string * error = nullptr,
                          const TransferSettings * settings = nullptr, int held = 0, bool confirm = false, int session = 0, bool plain = false);
// session: for uploads, of whichever session (0 = the active one). plain: this exact file, whatever the transfer settings are.
// confirm: a file that exists is asked about (queueQuestion), else it is overwritten.
// (held: names of entries kept by dragPrepare instead, of whichever session they are.)
// Downloads this file of the directory shown for the view Thumbnails, exactly as it is. An item of the queue that is not for the user; its id, or 0.
int thumbnailFetch(const std::string & dir, const std::string & name, const std::string & targetDir, std::string * error = nullptr);
// WinSCP's "Proceed in Background" of a deletion: these entries of the current remote directory are deleted by one item of the queue. Its id, or 0.
int queueDelete(const std::vector<std::string> & names, bool alternative, std::string * error = nullptr);
// Which of these transfers would write to (or read) what an unfinished one is still writing: two
// connections writing one file would mix them - the second even "resumes" the first one's partial file.
std::vector<size_t> queueConflicts(bool upload, const std::vector<std::string> & sources, const std::string & targetDir, const TransferSettings * settings = nullptr);
// Files dragged out of the application are downloaded when they are dropped, which may be after the panel
// has moved on: dragPrepare keeps what the current listing knows about them (0 = it does not), dragDownload
// adds the download of one of them to the queue of their session (its id, or 0), dragRelease forgets them.
int dragPrepare(const std::vector<std::string> & names);
int dragDownload(int drag, const std::string & name, const std::string & targetDir, std::string * error = nullptr);
void dragRelease(int drag);
//--- copying from one session to another ---
// Through a temporary copy on this computer, as WinSCP does it. `held`: entries kept by dragPrepare. The sessions are named by their ids;
// they need not be the ones shown. One item each in the queue; `mask`: the names they get (nameAsMask, "*.*", "*.bak").
// Everything of an item is read before anything of it is written, and what cannot be read completely is not copied at all.
// `temporaryDir`: a private directory; what is made in it is removed again however it ends.
std::vector<int> queueCopy(int held, const std::vector<std::string> & names, int toSession, const std::string & targetDir, const std::string & mask,
                           const TransferSettings & settings, bool confirm, const std::string & temporaryDir, std::string * error);
// The same for one entry, on the sessions themselves (when one of them does not have sessionQueues). Any thread; questions: setTransferQuestions.
bool copyBetween(int held, const std::string & name, int toSession, const std::string & targetDir, const std::string & mask,
                 const TransferSettings & settings, const std::string & temporaryDir, std::string * error, LeftOut * left);
bool sessionReady(int session);             // it is connected
bool sessionQueues(int session);            // see queueSupported
bool sessionDirectoryExists(int session, const std::string & path);
// The entries of a directory of any session, without going there
std::vector<DirEntry> sessionListDir(int session, const std::string & path, std::string * error);
bool heldEntry(int held, const std::string & name, DirEntry & entry);
std::string maskedName(const std::string & name, const std::string & mask);     // "a.txt", "*.bak" -> "a.bak"
// The name a transfer gives it, with all of its settings; "" = not one that is allowed
std::string nameThere(const std::string & name, const TransferSettings & settings, bool upload);
std::string nameAsMask(const std::string & name);                               // the mask that stands for exactly this name
bool isNameMask(const std::string & mask);                                      // for several names ("*.*"), not for one

// All items in queue order, finished ones included until queueRemove. To be called regularly: it also
// answers what a transfer asks (as an unattended one: errors skip the file and are reported here).
std::vector<QueueItem> queueItems();
// What an item in the state Question waits for, and the answer. Cancel is for everything that was added with it.
bool queueQuestion(int id, TransferQuestion & question);
void queueAnswer(int id, const TransferAnswer & answer);
// The files an item has transferred so far, the last one being the present one while it runs (WinSCP's File List)
std::vector<std::string> queueFiles(int id);
bool queueSuspend(int id);
bool queueResume(int id);
// The speed limit of an item that has not ended, in KB/s (0 = unlimited), also while it runs. False: it has ended, or is no transfer.
bool queueSpeed(int id, int & limitKB);
bool queueSetSpeed(int id, int limitKB);
bool queueCancel(int id);                 // a waiting item, or a running one (which ends a little later)
bool queueExecute(int id);                // "Execute Now": start it even if the limit is reached
bool queueMove(int id, bool sooner);      // among the waiting items
void queueRemove(int id);                 // forget a finished item
void setQueueLimit(int connections);      // transfers at the same time, per session
void setQueueEnabled(bool enabled);       // "Process Queue": off = waiting items do not start by themselves
bool queueBusy(int session = 0);          // unfinished items (0 = of any session)
int cloudTransfers();                     // how many of them go through rclone

//--- parallel-transfer connection pool (extra connections to the same server) ---
// Open an additional connection to the primary's server. Returns a handle (>=1) or 0 on failure.
bool parallelSupported();   // false for FTP (its backend can't run concurrent connections reliably)
int openParallelConnection(std::string * error = nullptr);
void setProgressSinkVia(int handle, const std::function<bool(const TransferProgress &)> & cb);
bool uploadVia(int handle, const std::string & localPath, const std::string & remoteDir, std::string * error = nullptr);
bool downloadVia(int handle, const std::string & remotePath, const std::string & localDir, std::string * error = nullptr);
void closeParallelConnections();

// Orderly teardown at application exit: closes the parallel connections and every session while
// the engine is still fully alive. Without it they were destroyed by static destructors after
// exit(), in an order where the engine's own statics (mutexes) were already gone ->
// "mutex lock failed" abort = a crash report on every quit with a session open.
// Returns false if the engine stayed busy (a transfer still running) for timeoutMs; the caller
// should then leave with _exit() so no destructor touches the engine underneath the worker.
bool shutdown(int timeoutMs);

std::string engineIniFile();              // where the engine keeps its settings

//--- directory synchronization (TSynchronizeChecklist) ---
struct SyncItem
{
  std::string action;   // "Upload" | "Download" | "Delete remote" | "Delete local"
  std::string name;     // relative file/dir name
  std::int64_t size = 0;
  bool isDir = false;
  // The checklist's view of it (synchronizeCompare)
  enum Kind { None, UploadNew, DownloadNew, UploadUpdate, DownloadUpdate, DeleteRemote, DeleteLocal };   // TSynchronizeChecklist::TAction
  struct Side { std::string dir; std::int64_t size = 0; std::int64_t mtimeSecs = 0; bool secondsKnown = true; };
  int index = -1;              // for synchronizeSet
  Kind kind = None;
  bool checked = false;
  Side local, remote;
  bool sizeKnown = true;       // of a directory: only once synchronizeCalculateSize has been there
};
// WinSCP's Synchronize dialog.
struct SyncOptions
{
  int direction = 0;           // target: 0 = remote, 1 = local, 2 = both
  int mode = 0;                // 0 = synchronize files, 1 = mirror files, 2 = synchronize timestamps
  bool del = false, existingOnly = false, subdirs = true;
  bool byTime = true, bySize = false, byChecksum = false, caseSensitive = false;
  bool selectedOnly = false;                // only `selected`: names in the two directories themselves. What is not among them is not looked at, nor deleted
  std::vector<std::string> selected;
  // Two directories of this computer ("local" is the left one, "remote" the right one); no session is needed. Names are compared as the disks do, so
  // `caseSensitive` is not used; mode 2 and the transfer settings are not either (WinSCP). Links are compared as links.
  bool localBoth = false;
};
// What the last comparison of two local directories left out: a link on one side only, or another one; names that are the same for one of the disks; pipes
std::vector<std::string> synchronizeLeftOut();
// Compares the directories and keeps the checklist; every item WinSCP's checklist shows, also those that are not
// checked. `progress` is called with the directory being read; it returns false to stop (the result is then empty
// and `error` too). `settings`: of this synchronization, for the comparison (masks) and synchronizeApply (null = the ones in use).
std::vector<SyncItem> synchronizeCompare(const std::string & localDir, const std::string & remoteDir, const SyncOptions & o,
                                         const std::function<bool(const std::string & dir)> & progress, std::string * error,
                                         const TransferSettings * settings = nullptr);
// Checks an item (or not), and optionally turns its direction round. Returns the item as it is then.
SyncItem synchronizeSet(int index, bool checked, bool reverse = false);
// Files that were only moved (WinSCP's checklist, "Move"): instead of deleting `from` (items to be deleted) and transferring `to` (a new one, on
// the same side), what is there moves to where `to` would go - at once. If `to` is a directory and `from` are not one directory, they
// move into it. Nothing that exists is overwritten. `moved`: those of `from` that were moved, also when it fails half-way.
bool synchronizeMove(const std::vector<int> & from, int to, std::vector<int> & moved, std::string * error);
// The sizes of these directories (WinSCP's checklist, "Calculate"), as much of them as would be transferred. `step` is called with each one
// and polled meanwhile; false stops. False: stopped, or `error` - what could not be read completely has no size then, the others have.
bool synchronizeCalculateSize(const std::vector<int> & indexes, const std::function<bool(const std::string & name)> & step, std::string * error);
SyncItem synchronizeItem(int index);                      // as it is now
// An item that is on both sides, for the custom commands: where it is, and a copy of the remote file in `localDir`
bool synchronizePaths(int index, std::string & local, std::string & remote);
bool synchronizeFetch(int index, const std::string & localDir, std::string * error);
struct SyncStatistics { std::int64_t uploaded = 0, uploadedBytes = 0, downloaded = 0, downloadedBytes = 0, deletedLocal = 0, deletedRemote = 0; };
// Compare localDir vs remoteDir. mode: 0 = mirror local->remote, 1 = mirror remote->local, 2 = both.
// `del` includes deletions of extra files on the target. Returns the change list and keeps an internal
// checklist for synchronizeApply(). On failure returns empty + sets error.
// `subdirs` = false compares the two directories' own files only.
std::vector<SyncItem> synchronizeCollect(const std::string & localDir, const std::string & remoteDir,
                                         int mode, bool del, std::string * error = nullptr, bool subdirs = true,
                                         const TransferSettings * settings = nullptr, bool existingOnly = false,
                                         const std::vector<std::string> & only = {});      // (names in the two directories; empty: all)
bool synchronizeApply(std::string * error = nullptr, SyncStatistics * statistics = nullptr);    // execute what is checked
void synchronizeRelease();                                // free the checklist

} // namespace engine

#endif
