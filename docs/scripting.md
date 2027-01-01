# Scripting

FreeSCP runs WinSCP's scripts: commands from a file, from the command line, or typed at a terminal. There is no window, and no screen is needed: it works
over SSH, from cron and in containers. The commands, their switches, the exit codes and the logs are WinSCP's, so its
[documentation](https://winscp.net/eng/docs/scripting) applies.

## The program

| | |
|---|---|
| macOS | `/Applications/FreeSCP.app/Contents/MacOS/winscp-qt` |
| Linux | the AppImage itself |

An alias makes it shorter, for example in `~/.zshrc`: `alias freescp=/Applications/FreeSCP.app/Contents/MacOS/winscp-qt`. The examples below use it.

## Examples

```sh
# commands on the command line
freescp -command "open sftp://user@example.com/ -privatekey=~/.ssh/id_ed25519" "put report.pdf /srv/reports/" "exit"

# a saved site, and a script file with a parameter (%1% in the script)
freescp "Work/web" -script=deploy.txt -parameter // v2.1

# a backup every night: crontab -e
0 3 * * *  freescp "Work/web" -log=/tmp/backup.log -command "synchronize local -delete /backup/web /srv/web" "exit" >/dev/null

# through a pipe
freescp -stdout "Work/web" -command "get /srv/db.sql.gz -" "exit" | gunzip | less

# the fingerprint of a server, for -hostkey (compare it with what its administrator says)
freescp -fingerprintscan sftp://example.com

# an OpenSSH key as a .ppk file, or a new passphrase for one
freescp -keygen ~/.ssh/id_ed25519 -output=key.ppk
freescp -keygen key.ppk -changepassphrase

# settings of many saved sites at once: a mask of their names, and WinSCP's names of the settings (see "Raw settings" on winscp.net)
freescp -batchsettings "Work/*" Compression=1 ProxyMethod=2 ProxyHost=proxy.example.com ProxyPort=1080

# typed commands; "help" lists them
freescp -console
```

`freescp -help` lists the switches. The exit code is 0, or 1 if anything went wrong. In a batch the first error ends the script, unless it has `option batch continue`.

**You do not have to write them yourself**: *Generate Code* in the Upload and Download dialogs (the small button beside *Transfer settings*) and *Tabs > Generate Session URL/Code* make
the script of what you would do in the window.

## Good to know

- **Switches** may start with `-` or, as in WinSCP, with `/`. What starts with `/` and is none of them is a path.
- **Host keys**: the servers you have accepted in FreeSCP are known to scripts, too. An unknown one is refused when nobody is there to answer. Give its fingerprint:
  `open sftp://user@host/ -hostkey="ssh-ed25519 255 ..."`.
- **Transfer settings**: those of *Preferences > Transfer > Default*, and it is said if they are not the factory's. A script that is to do the same on every computer gives `-ini=nul`, or
  its own switches (`put -transfer=binary -nopermissions ...`).
- **`-batchsettings`** neither reads nor changes passwords, and refuses them as a setting. A site keeps its password also if its host is changed: it is sent to the new one.
- **Saved sites** have their passwords. Only those of the site that is opened are read. With a master password it is asked for at the terminal; elsewhere it comes from the variable
  `WINSCP_MASTER_PASSWORD`, or from the keychain if you let FreeSCP remember it. On Linux without a desktop there is no keyring: use a key, or `-passwordsfromfiles`.
- **A password on the command line** can be seen by the other users of the computer (`ps`), and stays in the history of the shell. Better: a key, a saved site, or `-passwordsfromfiles`.
- **Private keys** of OpenSSH and PuTTY work, and so do the keys of the SSH agent.
- **Environment variables**: `%NAME%` in a command is replaced, as with WinSCP; a name that is not set stays as it is.
- **Names of sites** have to differ in more than upper and lower case, and a site cannot be opened by a name that is a folder of sites, too.
- **Transfer settings** are the defaults of a new installation, whatever Preferences say, so that a script does the same on every computer. Change them in the script
  (`-filemask`, `-permissions`, `-rawtransfersettings`, ...).
- `-ini=nul`: no saved sites, no known servers, and nothing is stored.
- Cloud storages (Google Drive, Dropbox ...) are not for scripts yet: use `rclone` itself.

## With a window

The same program opens the window when none of the switches above is given:

```sh
freescp "Work/web"                                   # a saved site, a site folder or a workspace
freescp "Work/web" -synchronize ~/web /srv/web       # opens the Synchronize dialog with these directories
freescp "Work/web" -keepuptodate ~/web /srv/web
freescp "Work/web" -edit /etc/hosts
```

## What is not there

The .NET assembly and `/batchsettings`.
