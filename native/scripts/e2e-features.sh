#!/usr/bin/env bash
# End-to-end tests of the features built on top of the engine bridge, against real servers:
#
#   conn     listing errors, key files, UTF-8 file names                    (all protocols)
#   auth     keyboard-interactive / 2FA prompts, password prompts
#   agent    ssh-agent (SSH_AUTH_SOCK): keys held only by the agent, SFTP / SCP / tunnel / parallel
#            connections, the per-site switch, the socket setting, many keys and a .pub file to pick
#            one, keys that ask for confirmation, agents that are gone, mute or not agents at all
#   tunnel   SSH tunnel (jump host): SFTP, SCP, WebDAV, S3; parallel connections; failure paths
#   proxy    SOCKS4 / SOCKS5 / HTTP proxies, with and without authentication (all protocols)
#   ftps     FTP over TLS, explicit and implicit; active mode
#   xfer     Transfer Settings: timestamps, text mode, permissions, name case, masks, speed limit
#   presets  Transfer settings presets: the toolbar's list, autoselection rules with several tabs, the settings of
#            one transfer (Upload / Download, Synchronize), queued items, Preferences, old / damaged / newer settings
#   prefs    Preferences: the search box, logging (no secret in a log unless asked for, files private to the user, a log that
#            cannot be written), theme, fonts, sizes, colors, double-click, confirmations, queue list, file colors - each
#            option by its effect, at once and after a restart; Cancel
#   resume   interrupted uploads/downloads continue from the .filepart
#   find     Find Files and directory sizes, local and remote                (all protocols)
#   sync     Synchronize: both directions, mirror with delete (time-based decisions)
#   gui      the Qt app driven offscreen: saved sites, dialogs, transfer settings, find,
#            directory sizes, Compare Directories, Compare Files
#   ops      capabilities + session information, directory delete, permissions / owner / group,
#            links, server-side duplicate and move, free space                (all protocols)
#   panels   the Qt app's panels driven offscreen: columns, status lines, hidden files, filter,
#            selection, sorting, recent directories, bookmarks, and the Properties / Add Link /
#            Duplicate / Move To / Server Information dialogs, reconnect, Keep Remote Directory
#            up to Date
#   editor   the internal editor: encodings, byte-order marks and line endings survive a save,
#            binary files are refused, find / replace / go to line / reload, remote files
#   security the master password: the engine's encryption (checked against an independent
#            computation), saved sites encrypted / decrypted, set / change / remove, the refusals
#   terminal Open Terminal logs in like the session (key file, .ppk converted, jump host with its
#            own key) and a site's remote / local directories (Advanced > Directories)
#   hostkey  the server's identity: an unknown host key is asked about (Accept / Connect Once /
#            Cancel) and remembered as WinSCP does; another server behind the same address gets the
#            security breach warning (Update / Add / Connect Once / Cancel); parallel connections
#            and reconnects are pinned to the verified key; FTPS certificates; the app's dialogs
#   endurance Connection page (server response timeout, keepalives), Preferences > Endurance, the
#            Connecting window with Cancel, the interface served while the engine waits, sessions
#            that break while idle / stall / break during a transfer reconnect by themselves
#            (hostkey and endurance use e2e/switchfwd.py to change the server or cut the network)
#   keychain saved passwords in the Keychain / the desktop's keyring, one item per site, without a master password:
#            in a throw-away keychain file (FREESCP_KEYCHAIN), never the user's; rename / delete move
#            the items, migration of passwords stored as typed, a locked keychain, an item deleted,
#            master password on top, turning it off. Linux: the same with a GNOME Keyring of our own on a
#            message bus of our own, plus a service that is missing, dies, is mute, refuses or asks
#   editors  Preferences > Editors: Add Editor, F4 in an external editor (a path with a blank, !.!), the
#            remote copy uploaded again when the editor saves, masks, the associated application,
#            an editor that cannot be started, the page rendered
#   selection a transferred file is no longer selected, a failed one still is (WinSCP); refresh keeps the
#            selection; with nothing selected a command works on the focused file
#   custom   custom commands: remote ones (SCP's shell, the separate shell session of SFTP, none on FTP),
#            local ones on local files and on copies of remote files, prompts, results, the menus,
#            file names a shell would take for something else, Preferences > Commands
#   queue    the transfer queue: suspend, resume, order, cancel, execute now, moves with all protocols;
#            browsing and queueing more meanwhile; tunnels, keys, a cut connection, closing with transfers left
#   twolocal two directories of this computer: Synchronize, and the tab with two local panels
#   script   WinSCP's scripting: commands from the command line, a file and a terminal; every protocol, exit codes, saved sites and their
#            passwords, what a batch does when something fails, standard input and output, logs, keepuptodate
#   workspaces the passwords kept in a workspace, connecting all of its sessions
#   dragout  remote files and directories dragged to other applications (what the drop writes, without a mouse),
#            the Dock icon / launcher entry and the notification when the queue is empty (none is really shown)
#   advanced the options of Advanced Site Settings, each by its effect: recycle bin, times (DST, zone offset), ...
#   encrypt  file encryption: everything written is compared with an independent implementation (e2e/aesctr.py) and the
#            reverse; wrong and missing keys, mixed directories, cuts, the queue, editors, Synchronize, where the key is kept
#   authtools Install Public Key into Server (a server of its own, with StrictModes: files without a last line end, links, others'
#            files, a full disk, a connection cut anywhere), generating and showing keys, Change Password, expired passwords
#   commands the everyday commands of the menus: columns and their order, sorting, Restore Selection, same extension,
#            incremental search, Explore Directory, Clear Caches, Edit With, Edit Link (broken at each step), copy and paste
#   answers  the question when a file exists: Yes, No, to all, Newer only, New name, Append, Resume, Cancel; every protocol, both
#            ways, copying and moving, in directories, with the connection cut off in the middle
#   between  copying from one server to another (and Duplicate on one): every protocol, what exists, transfer settings, a lost
#            connection, a full or read-only target, cancel, closed tabs, leaving - always both sides, and no temporary copy left
#   urls     session URLs from outside: command line, macOS's URL event, a second start; hostile ones; registration
#   kerberos GSSAPI: login with a ticket, and as ever without one (none, expired, another realm, another host, the server's
#            clock, no library, a KDC that does not answer), delegation, key exchange and the host key, tunnel, queue
#   explorer WinSCP's Explorer interface: the one panel, its tree and address bar, without a session, downloads into the directory of the
#            dialog, what the local panel is not there for, switching
#   console  the console and the command line: the shell of the server, or FTP commands; cd, cancel, output without end; what is typed is
#            in no log; at the keyboard, with the history
#   tls      Advanced Site Settings: TLS versions and session reuse, client certificates (with a server that demands one), WebDAV options, SSH bugs,
#            authentication options, certificates, single-DES, the tunnel's local port; where the passphrase is kept, import, URL and script
#   leaks    who is given a stored secret: not a proxy that asks for one, not a server that asks for something else than it is for;
#            imported sites and host keys, and that a question shows what it asks about
#   losses   files that were lost, mixed or written to the wrong place, as an independent review found them: names with ":" and line
#            breaks, long paths, two files of one name, links, protected files, times, unreadable directories, outside editors
#   keys     as somebody at the keyboard uses it (e2e/keys.cpp): real key presses, dialogs that really open and wait - questions while a
#            transfer waits, marks and focus, the place in the list, deleting, the keys of WinSCP
#   daily    the daily use as in WinSCP: a site being edited, the target of F5 and F6 (a directory with a name or a mask), closing with a session
#            open, the message boxes, numbers as in the system's settings, renaming in the list, a narrow window, hidden files, Spanish
#   toolbars the toolbars and their buttons shown and hidden, icon sizes, texts, tabs and status bar, the menu of a tab
#   language the interface in another language: which one, Preferences > Languages, texts and mnemonics that fit, whole operations in
#            Spanish, what is stored
#   review   regressions found by code review: editor vs. panel directory / other tabs / failed
#            uploads / closing the window, relative and typed targets, tab changes during a
#            transfer, saving a site without the master password, keep-up-to-date after an error
#
# Usage:  native/scripts/e2e/servers.sh up <data-dir>
#         native/scripts/e2e-features.sh <build-dir> <data-dir> [section ...]     (default: all)
#         E2E_RUN="arch -x86_64" native/scripts/e2e-features.sh <universal build dir> <data-dir>   (Rosetta)
#
# Uses the bridge CLI (ui-qt/tests/bridgecli.cpp) - the same API the GUI calls - and the app's
# scripted-UI hooks (WINSCP_UITEST, see main.cpp). Everything is created under /tmp/freescp-e2e and
# in dedicated "e2e-*" directories on the servers.
set -uo pipefail

# A data directory of another set of servers (E2E_STACK in e2e/servers.sh): this script again, with the ports and containers of that one
if [ -s "${2:-}/ports.sed" ] && [ -z "${E2E_SCRIPT:-}" ]; then
  E2E_SCRIPT="$2/run/e2e-$$.sh"; sed -E -f "$2/ports.sed" "$0" | sed "s|\"\$(dirname \"\$0\")|\"$(cd "$(dirname "$0")" && pwd)|g; s|\$(dirname \"\$0\")|$(cd "$(dirname "$0")" && pwd)|g" > "$E2E_SCRIPT"
  export E2E_SCRIPT; bash "$E2E_SCRIPT" "$@"; R=$?; rm -f "$E2E_SCRIPT"; exit $R
fi
BUILD="$(cd "${1:?build dir}" && pwd)"; DATA="$(cd "${2:?data dir (servers.sh up)}" && pwd)"; shift 2
SECTIONS="${*:-conn auth agent tunnel proxy ftps xfer resume find sync twolocal script gui ops panels editor security keychain terminal review hostkey endurance editors selection custom queue dragout sites workspaces advanced update presets encrypt authtools commands answers prefs between urls kerberos explorer toolbars leaks losses language keys daily console tls background extensions thumbnails}"
. "$DATA/env.sh"
C="$BUILD/ui-qt/freescp-bridge-cli"
if [ -x "$BUILD/ui-qt/winscp-qt.app/Contents/MacOS/winscp-qt" ]; then APP="$BUILD/ui-qt/winscp-qt.app/Contents/MacOS/winscp-qt"
else APP="$BUILD/ui-qt/winscp-qt"; fi
W="${E2E_WORK:-/tmp/freescp-e2e}"; rm -rf "$W"; mkdir -p "$W/dl" "$W/shots"     # E2E_WORK: another work directory
# E2E_RUN="arch -x86_64" runs both binaries through a launcher (the universal macOS build under
# Rosetta); E2E_CLI / E2E_APP name other binaries than the build tree's.
C="${E2E_CLI:-$C}"; APP="${E2E_APP:-$APP}"; APPBIN="$APP"
if [ -n "${E2E_RUN:-}" ]; then
  mkdir -p "$W/bin"
  printf '#!/bin/sh\nexec %s "%s" "$@"\n' "$E2E_RUN" "$C" > "$W/bin/cli"; printf '#!/bin/sh\nexec %s "%s" "$@"\n' "$E2E_RUN" "$APP" > "$W/bin/app"
  chmod +x "$W/bin/cli" "$W/bin/app"; C="$W/bin/cli"; APP="$W/bin/app"
fi
# the app's diagnostics / protocol logs (normally ~/Library/Logs/FreeSCP or ~/.local/state/freescp)
export FREESCP_LOG_DIR="$W/logs"
OUT="$W/last.out"; LOG="$FREESCP_LOG_DIR/freescp-session.log"
# The developer's own ssh-agent must not take part: with its keys every "wrong password" case would
# first try them (and a key that asks for confirmation would stop the run). Section agent sets its own.
unset SSH_AUTH_SOCK SSH_AGENT_PID
# Nor the developer's Kerberos tickets. Section kerberos sets its own.
export KRB5CCNAME="FILE:$W/no-tickets"
# the app's settings of this run (WINSCP_SETTINGS_ORG: several runs at the same time)
ORG="${WINSCP_SETTINGS_ORG:-WinSCP-native-port-test}"; DOM="com.$(echo "$ORG" | tr 'A-Z' 'a-z').WinSCP"
export WINSCP_INI="$W/engine.ini"    # private host-key / certificate cache for the bridge CLI and the app
IP="${E2E_LAN_IP:-}"; K="$DATA/keys"

FAILED=0; PASSED=0; SKIPPED=0
# (a check that took 5 s or more says so: that is where the time goes)
SINCE=$SECONDS; took() { local t=$((SECONDS-SINCE)); SINCE=$SECONDS; [ $t -lt 5 ] || printf '   [%d s]' $t; }
ok()   { echo "  ok    $1$(took)"; SINCE=$SECONDS; PASSED=$((PASSED+1)); }
bad()  { echo "  FAIL  $1$(took)"; SINCE=$SECONDS; FAILED=$((FAILED+1)); [ -f "$OUT" ] && tail -8 "$OUT" | sed 's/^/        | /'; }
skip() { echo "  skip  $1"; SKIPPED=$((SKIPPED+1)); }
chk()  { if eval "$2"; then ok "$1"; else bad "$1"; fi; }
# A section has directories of its own on the servers, the same ones in every run: two runs at once (another checkout, another
# agent) must take turns, or each finds the other's files. The lock names the process, so one left by a killed run does not count.
TURN=""
# A port for a helper of this run (not of those FreeSCP takes for tunnels, 30000-32700). Not a fixed one: two sections that had chosen the same number got each other's servers.
# Nor one given before in this run, though its helper may have ended: FreeSCP remembers the host key of that port, and refuses the next server on it.
freeport() { python3 -c '
import os, random, socket, sys
given = open(sys.argv[1]).read().split() if os.path.exists(sys.argv[1]) else []
while True:
    port = random.randrange(22000, 29900); s = socket.socket()
    if str(port) in given: continue
    try: s.bind(("127.0.0.1", port)); break
    except OSError: pass
print(port, file=open(sys.argv[1], "a")); print(port)' "$W/ports-given"; }
turn() {   # turn [section] : give back the last one, take this one
  [ -n "$TURN" ] && [ "$(cat "$TURN" 2>/dev/null)" = $$ ] && rm -f "$TURN"; TURN=""
  [ -n "${1:-}" ] || return 0
  local lock="$DATA/run/turn-$1" said=0 owner
  until ( set -C; echo $$ > "$lock" ) 2>/dev/null; do
    owner="$(cat "$lock" 2>/dev/null)"
    # (the number of a run that was killed can belong to another program by now)
    if [ -n "$owner" ] && ! ps -o command= -p "$owner" 2>/dev/null | grep -q e2e-; then rm -f "$lock"; continue; fi
    [ $said = 1 ] || { echo "(waiting for another run of $1)"; said=1; }
    sleep 2
  done
  TURN="$lock"
}
# part <name> : is this piece of the section wanted? (E2E_PART="name name": only these; test.py runs them side by side, on servers of their own.)
# What more than one part needs is before the first one. The line "# parts:" of a section names all of them.
part() { [ -z "${E2E_PART:-}" ] || case " $E2E_PART " in *" $1 "*) ;; *) return 1;; esac; }
want() {
  case " $SECTIONS " in *" $1 "*) ;; *) return 1;; esac
  # (one part alone: the host key that earlier ones have accepted, and that these are not about)
  [ -z "${E2E_PART:-}" ] || run $SSH -- ls
  case "$1" in review) turn panels;; dragout) turn dragout;; *) turn "$1";; esac       # panels and review share theirs
}
# tmo <seconds> cmd... : hard timeout (exit 142), nothing left running behind it
tmo()  { local s="$1"; shift; perl -e 'alarm shift; exec @ARGV or die "exec: $!"' "$s" "$@"; }
run()  { tmo "${TMO:-90}" "$C" "$@" > "$OUT" 2>&1; RC=$?; }
has()  { grep -aq -- "$1" "$OUT"; }
# On a Mac a container keeps what it knows about a file of the shared directory for a second (Docker's virtiofs): after a change from this
# side, before the server has to see it (docs/porting/LEARNINGS.md, n). Elsewhere it is the same file system.
settle() { [ "$(uname)" != Darwin ] || sleep 1.2; }
# until_true <seconds> <condition> : waits for it, not longer than needed; false if it does not come
until_true() { local end=$((SECONDS+$1)); until eval "$2"; do [ $SECONDS -lt $end ] || return 1; sleep 0.05; done; }
# listening <port> : until something on this computer answers there (not for a server that counts its connections)
listening() { until_true 10 "(exec 3<>/dev/tcp/127.0.0.1/$1) 2>/dev/null"; }
mt()   { if stat -f %m "$1" >/dev/null 2>&1; then stat -f %m "$1"; else stat -c %Y "$1"; fi; }
sz()   { if stat -f %z "$1" >/dev/null 2>&1; then stat -f %z "$1"; else stat -c %s "$1" 2>/dev/null || echo 0; fi; }
perm() { if stat -f %Lp "$1" >/dev/null 2>&1; then stat -f %Lp "$1"; else stat -c %a "$1"; fi; }
freshdl() { rm -rf "$W/dl"; mkdir -p "$W/dl"; }
# What a proxy has written since "proxylog <its log>". (Not emptied: another part, on the same servers at the same time, may be reading it.)
proxylog() { eval "FROM_$1=$(($(wc -c < "$DATA/run/$1.log" 2>/dev/null || echo 0)))"; }
logged() { local from; eval "from=\${FROM_$1:-0}"; tail -c "+$((from+1))" "$DATA/run/$1.log" 2>/dev/null; }
inlog()  { logged "$1" | grep -- "$2" > /dev/null; }

SSH="port=2223 user=winscp pass=winscp123"
FTP="port=21 user=winscp pass=winscp123 proto=ftp"
DAV="port=8087 user=winscp pass=winscp123 proto=dav"
S3="port=9101 user=minioadmin pass=minioadmin123 proto=s3"
# name | options | remote base dir | the same directory on this machine
PROTOS=( "sftp|$SSH|/config|$DATA/sshhome"
         "scp|$SSH proto=scp utf8=on|/config|$DATA/sshhome"
         "ftp|$FTP|/home/winscp|$DATA/ftphome"
         "dav|$DAV||$DATA/davdata/data"
         "s3|$S3|/testbucket|$DATA/s3data/testbucket" )

# atkeys <dir> : somebody at the keyboard (e2e/keys.cpp) for a section, with files in <dir>
atkeys() {
  X="$1"
  KH="$X/home"
  KSO="${E2E_KEYS:-$BUILD/ui-qt/freescp-e2e-keys.so}"; [ -f "$KSO" ] || bad "the driver was not built (Qt's Test module is missing): $KSO"
  # many <dir> <n> : files 0001.txt...
  many() { mkdir -p "$1"; (cd "$1" && seq -f '%04g.txt' "$2" | xargs touch); chmod -R 777 "$1"; }
  # A home directory and settings of its own for each run. kset <setting> <value>, before kb: from then on (kclean forgets it)
  KPRE=""; kset() { KPRE="$KPRE;setting|$1|$2"; }; kclean() { KPRE=""; }
  # kb [VAR=value ...] < script : the application, with somebody at the keyboard (KEEP=1: with the home directory and the settings of the run before)
  kb() {
    local org="fse-k-$(echo "$ORG" | tr -cd 'A-Za-z0-9')"
    if [ -z "${KEEP:-}" ]; then
      rm -rf "$KH"; mkdir -p "$KH/Documents"; for i in 1 2 3; do echo "note $i" > "$KH/note$i.txt"; done
      [ "$(uname)" = Darwin ] && defaults delete "com.$org.WinSCP" >/dev/null 2>&1
      env -u XDG_CONFIG_HOME HOME="$KH" QT_QPA_PLATFORM=offscreen WINSCP_NO_AUTOLOGIN=1 WINSCP_SETTINGS_ORG="$org" WINSCP_UITEST="setting|prefs/notifications|false;setting|ui/welcomeShown|true$KPRE" "$APP" >/dev/null 2>&1
    fi
    cat > "$X/script"
    # (the variable for the loader is set last: macOS takes it away from the programs of the system on the way)
    ( unset XDG_CONFIG_HOME XDG_DATA_HOME; tmo "${TMO:-120}" env HOME="$KH" FREESCP_TRASH="$X/trash" FREESCP_KEYCHAIN=off WINSCP_UPDATE_URL=http://127.0.0.1:9/ QT_QPA_PLATFORM=offscreen WINSCP_NO_AUTOLOGIN=1 WINSCP_SETTINGS_ORG="$org" \
        FREESCP_KEYS="$X/script" FREESCP_AT_KEYS=1 "$@" perl -e 'my ($so, $run, $app) = @ARGV; if ($run) { exec(split(" ", $run), "-e", "DYLD_INSERT_LIBRARIES=$so", $app) } $ENV{DYLD_INSERT_LIBRARIES} = $ENV{LD_PRELOAD} = $so; exec($app)' \
        "$KSO" "${E2E_RUN:-}" "$APPBIN" ) 2>&1 | grep -v 'propagateSizeHints\|qt.qpa\|This plugin does not' > "$OUT"
  }
  # The script has come to its end, and nothing in it waited in vain
  kend() { has '^.keys. end' && ! has 'TIMEOUT\|HANG\|^.click. no\|^.clickrow. no\|^.keys. unknown'; }
  n() { grep -ac -- "$1" "$OUT"; }
  nth() { grep -a "^.$1. " "$OUT" | sed -n "$2p" | sed "s/^.$1. //"; }      # nth list 2 : what the second "list" has printed
  login() { printf '%s\n' "key Ctrl+N" "until Login" "click host" "key Ctrl+A" "type 127.0.0.1" "key Tab" "key Ctrl+A" "type ${1:-2223}" "key Tab" "type ${2:-winscp}" "key Tab" "type ${3:-winscp123}" "key Return"; }
  goto() { printf '%s\n' "panel $1" "key Ctrl+O" "until Open" "key Ctrl+A" "type $2" "key Return" "untilrow .."; }
}

#==============================================================================================
if want conn; then
  # parts: listing private utf
  if part listing; then
  echo "== conn: listing errors are errors (never an empty directory)"
  for e in "${PROTOS[@]}"; do
    IFS='|' read -r name opts base host <<< "$e"
    run $opts -- "ls|${base}/e2e-no-such-dir" "ls|${base:-/}"
    chk "$name: missing directory is reported, the session keeps working" "[ $RC -eq 2 ] && has 'FAIL ls|' && has 'OK   ls|'"
  done
  run $SSH -- "ls|/root"; chk "sftp: unreadable directory -> 'Permission denied'" "[ $RC -eq 2 ] && has 'Permission denied'"
  fi

  if part private; then
  echo "== conn: private keys"
  PAR=par-$$.txt; echo par > "$W/$PAR"
  run port=2223 user=winscp "key=$K/k_plain" -- ls parallel;                  chk "OpenSSH key without passphrase (+ parallel connection)" "[ $RC -eq 0 ] && has 'PARALLEL supported=1'"
  run port=2223 user=winscp "key=$K/k_enc" pass=keypass -- ls "parallel|$W/$PAR|/config"; chk "encrypted OpenSSH key + passphrase (+ upload over a parallel connection)" "[ $RC -eq 0 ]"
  run port=2223 user=winscp "key=$K/k_rsa_pem" -- ls;                          chk "RSA PEM key" "[ $RC -eq 0 ]"
  run port=2223 user=winscp "key=$K/k_enc" pass=wrong -- ls;                   chk "wrong passphrase -> clean failure" "[ $RC -eq 1 ]"
  keysleft() { find /tmp "$FREESCP_LOG_DIR" -maxdepth 1 \( -name '.key-*' -o -name '.freescp-key-*' \) 2>/dev/null | wc -l | tr -d ' '; }
  chk "no converted key left on disk" "[ \"\$(keysleft)\" = 0 ]"
  ( sleep 2; cp "$FREESCP_LOG_DIR"/.key-* "$W/convkey" 2>/dev/null ) & run port=2223 user=winscp agent=0 "key=$K/k_plain" -- "sleep|4"; wait $!
  chk "while the session is open the converted key is encrypted" "grep -q '^Encryption: aes256' $W/convkey"
  ( tmo 30 "$C" port=2223 user=winscp agent=0 "key=$K/k_plain" -- "sleep|20" >/dev/null 2>&1 & sleep 3
    kill -9 "$(ls -A "$FREESCP_LOG_DIR" | sed -n 's/^\.key-\([0-9]*\)-.*/\1/p' | head -1)"; wait ) 2>/dev/null
  L1="$(keysleft)"; run port=2223 user=winscp pass=winscp123 -- ls
  chk "one left by a killed process ($L1) is deleted at the next start" "[ $L1 = 1 ] && [ \"\$(keysleft)\" = 0 ]"
  fi

  if part utf; then
  echo "== conn: UTF-8 file names over SCP (server shell locale is not UTF-8)"
  mkdir -p "$W/utf"; echo x > "$W/utf/añ ö 测试.txt"; rm -rf "$DATA/sshhome/e2e-utf"; mkdir -p "$DATA/sshhome/e2e-utf"
  run $SSH proto=scp utf8=on -- "put|$W/utf/añ ö 测试.txt|/config/e2e-utf"
  chk "utf8=on: non-ASCII name uploaded intact" "[ $RC -eq 0 ] && [ -f \"$DATA/sshhome/e2e-utf/añ ö 测试.txt\" ]"
  fi
fi

#==============================================================================================
if want auth; then
  echo "== auth: prompts"
  run $SSH -- ls;                                               chk "stored password, no prompt" "[ $RC -eq 0 ] && ! has PROMPT"
  run port=2223 user=winscp "answers=winscp123" -- ls parallel; chk "no stored password: asked once, then reused for parallel connections" "[ $RC -eq 0 ] && has 'PROMPT kind=7' && has 'PARALLEL supported=1'"
  run port=2223 user=winscp pass=nope "answers=winscp123" -- ls; chk "wrong stored password: asked, right one accepted" "[ $RC -eq 0 ] && has PROMPT"
  run port=2223 user=winscp pass=nope -- ls;                    chk "wrong password, nobody to ask: fails, does not loop" "[ $RC -eq 1 ] && has 'Authentication failed'"
  if [ "${E2E_HAVE_KBDINT:-0}" = 1 ]; then
    run port=2231 user=twofa pass=pw-secret "answers=pw-secret|246810" -- ls parallel
    chk "2FA, password + code in one challenge (two fields; parallel connections disabled)" "[ $RC -eq 0 ] && has 'fields=2' && has 'PARALLEL supported=0'"
    run port=2231 user=twofa pass=pw-secret "answers=pw-secret|000000|pw-secret|246810" -- ls
    chk "2FA, wrong code: asked again, then accepted" "[ $RC -eq 0 ] && [ \"\$(grep -ac '^PROMPT' $OUT)\" = 2 ]"
    run port=2231 user=twofa pass=pw-secret "answers=" -- ls
    chk "2FA cancelled by the user -> clean failure" "[ $RC -eq 1 ]"
    run port=2232 user=twofa pass=pw-secret "answers=246810" -- ls
    chk "2FA in two rounds: stored password answers the first, the code is asked" "[ $RC -eq 0 ] && has 'Verification code' && [ \"\$(grep -ac '^PROMPT' $OUT)\" = 1 ]"
    run port=2232 user=twofa "answers=pw-secret|246810" -- ls
    chk "2FA in two rounds without a stored password: both asked" "[ $RC -eq 0 ] && [ \"\$(grep -ac '^PROMPT' $OUT)\" = 2 ]"
    run port=2233 user=twofa pass=whatever "answers=246810" -- ls
    chk "one-time code only (hidden field): the stored password is tried, then the user is asked" "[ $RC -eq 0 ] && has 'One-time code'"
    run port=2231 user=twofa pass=pw-secret -- ls
    chk "2FA with nobody to ask: fails, does not loop" "[ $RC -eq 1 ]"
  else skip "2FA servers not available (asyncssh)"; fi
fi

#==============================================================================================
if want agent; then
  # parts: keys which agent many keys-ask ssh the
  AD="$W/agent"; rm -rf "$AD"; mkdir -p "$AD"; chmod 700 "$AD"
  cp "$K/k_agent" "$K/k_agent_rsa" "$K/k_plain" "$DATA"/agentkeys/decoy? "$DATA"/agentkeys/decoy1? "$AD/"; chmod 600 "$AD"/*      # ssh-add wants private modes
  AGPIDS=""
  # agent_start <socket> [VAR=value ...] : an ssh-agent of our own on that socket
  agent_start() { local sock="$1"; shift; rm -f "$sock"; AGPID="$(env "$@" ssh-agent -a "$sock" -s | sed -n 's/^SSH_AGENT_PID=\([0-9]*\).*/\1/p')"; AGPIDS="$AGPIDS $AGPID"; }
  agent_stop_all() { for p in $AGPIDS; do kill "$p" 2>/dev/null; done; AGPIDS=""; [ -n "${FAKEPID:-}" ] && kill "$FAKEPID" 2>/dev/null; FAKEPID=""; }
  trap agent_stop_all EXIT
  add() { SSH_AUTH_SOCK="$1" ssh-add "${@:2}" >/dev/null 2>&1; }
  A="$AD/a.sock"; agent_start "$A"; add "$A" "$AD/k_agent"
  NP="port=2223 user=winscp"                                    # no password, no key file
  if part keys; then
  echo "== agent: keys held by a running ssh-agent (SSH_AUTH_SOCK)"

  export SSH_AUTH_SOCK="$A"
  run $NP -- ls;                 chk "SFTP: a key held only by the agent logs in (no password, no key file, no prompt)" "[ $RC -eq 0 ] && has '^CONNECTED' && ! has PROMPT"
  run $NP proto=scp -- ls;       chk "SCP: the same" "[ $RC -eq 0 ] && has '^CONNECTED'"
  echo agent-up > "$W/ag.txt"; freshdl
  run $NP -- "put|$W/ag.txt|/config" "get|/config/ag.txt|$W/dl" "rm|ag.txt" ls parallel
  chk "a round trip, and the parallel connections authenticate through the agent too" "[ $RC -eq 0 ] && cmp -s $W/ag.txt $W/dl/ag.txt && has 'PARALLEL supported=1'"
  run $NP agent=0 -- ls;         chk "\"use the agent\" switched off for the site: its keys are not used" "[ $RC -eq 1 ] && has 'CONNECT FAILED'"
  run $NP agent=0 pass=winscp123 -- ls;   chk "switched off, with the password: logs in" "[ $RC -eq 0 ]"
  run $NP pass=nope -- ls;       chk "the agent's key wins over a wrong stored password" "[ $RC -eq 0 ] && ! has PROMPT"
  run $NP "key=$K/k_enc" pass=keypass -- ls;   chk "agent and a key file together: logs in" "[ $RC -eq 0 ]"

  # an RSA key: the signature has to be asked for with the SHA-2 flags the server negotiated
  R="$AD/r.sock"; agent_start "$R"; add "$R" "$AD/k_agent_rsa"
  SSH_AUTH_SOCK="$R" run $NP -- ls;   chk "an RSA key in the agent (rsa-sha2 signature)" "[ $RC -eq 0 ]"
  fi

  if part which; then
  echo "== agent: which socket"
  unset SSH_AUTH_SOCK
  run $NP -- ls;                 chk "no SSH_AUTH_SOCK and no setting: no agent, so no login without a password" "[ $RC -eq 1 ]"
  run $NP "agentsock=$A" -- ls;  chk "the socket setting is used when SSH_AUTH_SOCK is not set" "[ $RC -eq 0 ]"
  SSH_AUTH_SOCK="$AD/nothing.sock" run $NP "agentsock=$A" -- ls;   chk "the socket setting wins over SSH_AUTH_SOCK" "[ $RC -eq 0 ]"
  mkdir -p "$W/aghome"; ln -sf "$A" "$W/aghome/agent.sock"
  LONGS="$AD/$(printf 'x%.0s' $(seq 1 200)).sock"
  SSH_AUTH_SOCK="$A" run $NP "agentsock=$LONGS" -- ls
  chk "a socket setting too long to be a socket address is not replaced by the agent of SSH_AUTH_SOCK" "[ $RC -ne 0 ]"
  HOME="$W/aghome" run $NP "agentsock=~/agent.sock" -- ls;   chk "the setting may start with ~/ (and be a link to the socket)" "[ $RC -eq 0 ]"
  fi

  if part agent; then
  echo "== agent: the agent is gone, mute, or not an agent - the login goes on with the password"
  SSH_AUTH_SOCK="$AD/nothing.sock" run $SSH -- ls;   chk "SSH_AUTH_SOCK names a socket that does not exist" "[ $RC -eq 0 ]"
  echo x > "$AD/plainfile"; SSH_AUTH_SOCK="$AD/plainfile" run $SSH -- ls;   chk "it names a regular file" "[ $RC -eq 0 ]"
  SSH_AUTH_SOCK="$AD" run $SSH -- ls;   chk "it names a directory" "[ $RC -eq 0 ]"
  LONG="$AD/$(printf 'x%.0s' $(seq 1 200)).sock"; SSH_AUTH_SOCK="$LONG" run $SSH -- ls;   chk "it is longer than a socket address can be" "[ $RC -eq 0 ]"
  S2="$AD/dead.sock"; agent_start "$S2"; kill "$AGPID"; sleep 0.5
  python3 -c "import socket,sys; s=socket.socket(socket.AF_UNIX); s.bind(sys.argv[1])" "$S2.left" 2>/dev/null     # a socket file nobody listens on
  SSH_AUTH_SOCK="$S2.left" run $SSH -- ls;   chk "the socket file is there but nobody listens (the agent died)" "[ $RC -eq 0 ]"
  for mode in close garbage short failure http; do
    F="$AD/f-$mode.sock"; python3 "$(dirname "$0")/e2e/fakeagent.py" "$F" $mode > "$AD/fake.out" 2>&1 & FAKEPID=$!
    for i in 1 2 3 4 5 6 7 8 9 10; do [ -S "$F" ] && break; sleep 0.3; done
    SSH_AUTH_SOCK="$F" run $SSH -- ls;   chk "something on the socket that is not a working agent ($mode)" "[ $RC -eq 0 ] && has '^CONNECTED'"
    SSH_AUTH_SOCK="$F" run $NP -- ls;    chk "the same without a password: a clean failure" "[ $RC -eq 1 ] && has 'CONNECT FAILED'"
    kill $FAKEPID 2>/dev/null; wait $FAKEPID 2>/dev/null; FAKEPID=""
  done
  F="$AD/f-mute.sock"; python3 "$(dirname "$0")/e2e/fakeagent.py" "$F" mute > "$AD/fake.out" 2>&1 & FAKEPID=$!
  for i in 1 2 3 4 5 6 7 8 9 10; do [ -S "$F" ] && break; sleep 0.3; done
  T0=$(date +%s); SSH_AUTH_SOCK="$F" run $SSH -- ls; T1=$(date +%s)
  chk "an agent that never answers: given up after a bounded wait ($((T1-T0)) s), then the password" "[ $RC -eq 0 ] && [ $((T1-T0)) -ge 10 ] && [ $((T1-T0)) -le 40 ]"
  kill $FAKEPID 2>/dev/null; wait $FAKEPID 2>/dev/null; FAKEPID=""
  fi

  if part many; then
  echo "== agent: many keys, and choosing one"
  M="$AD/m.sock"; agent_start "$M"
  for i in $(seq 13); do add "$M" "$AD/decoy$i"; done; add "$M" "$AD/k_agent"
  export SSH_AUTH_SOCK="$M"
  run $NP -- ls;   chk "14 keys in the agent, the right one last (OpenSSH 10.6 lets a client try 12, earlier ones 6): the server gives up, and the message says what to do" "[ $RC -eq 1 ] && has 'Too many authentication failures' && has 'public key file (.pub)'"
  run $NP "key=$K/k_agent.pub" -- ls;   chk "a public key file (.pub) as the site's key: only that key is requested from the agent" "[ $RC -eq 0 ] && ! has PROMPT"
  run $NP "key=$K/k_agent.pub" proto=scp -- ls;   chk "the same over SCP" "[ $RC -eq 0 ]"
  run $NP "key=$DATA/agentkeys/decoy1.pub" -- ls;   chk "a .pub the server does not accept: a clean failure" "[ $RC -eq 1 ] && has 'CONNECT FAILED'"
  run $NP "key=$K/k_plain.pub" -- ls;   chk "a .pub whose key the agent does not hold: a clean failure" "[ $RC -eq 1 ] && has 'CONNECT FAILED'"
  run $NP "key=$K/k_plain" -- ls;   chk "a private key file that is not in the agent is still used from the file" "[ $RC -eq 0 ]"
  SSH_AUTH_SOCK="$M" ssh-add -D >/dev/null 2>&1
  run $NP -- ls;   chk "the keys were removed from the agent (password manager locked): no login" "[ $RC -eq 1 ]"
  run $SSH -- ls;  chk "an agent without keys, and a password: logs in" "[ $RC -eq 0 ]"
  fi

  if part keys-ask; then
  echo "== agent: keys that ask for confirmation"
  printf '#!/bin/sh\nsleep 3\nexit 0\n' > "$AD/askyes"; printf '#!/bin/sh\nexit 1\n' > "$AD/askno"; chmod +x "$AD/askyes" "$AD/askno"
  Y="$AD/y.sock"; agent_start "$Y" SSH_ASKPASS="$AD/askyes" SSH_ASKPASS_REQUIRE=force DISPLAY=:0
  if SSH_AUTH_SOCK="$Y" ssh-add -c "$AD/k_agent" >/dev/null 2>&1; then
    T0=$(date +%s); SSH_AUTH_SOCK="$Y" run $NP -- ls; T1=$(date +%s)
    chk "the agent asks its user before signing (3 s): the login waits for the answer ($((T1-T0)) s)" "[ $RC -eq 0 ] && [ $((T1-T0)) -ge 3 ]"
    N="$AD/n.sock"; agent_start "$N" SSH_ASKPASS="$AD/askno" SSH_ASKPASS_REQUIRE=force DISPLAY=:0
    SSH_AUTH_SOCK="$N" ssh-add -c "$AD/k_agent" >/dev/null 2>&1
    SSH_AUTH_SOCK="$N" run $NP -- ls;    chk "the user refuses: no login, a clean failure" "[ $RC -eq 1 ] && has 'CONNECT FAILED'"
    SSH_AUTH_SOCK="$N" run $SSH -- ls;   chk "the user refuses, and there is a password: logs in with it" "[ $RC -eq 0 ]"
  else skip "this ssh-add cannot add a key with confirmation"; fi
  fi

  if part ssh; then
  echo "== agent: SSH tunnel"
  export SSH_AUTH_SOCK="$A"
  T="host=freescp-e2e-sshd port=2222 user=winscp"
  run $T "tunnel=127.0.0.1:2224:jumper:" -- ls;   chk "jump host and target both by the agent's key" "[ $RC -eq 0 ] && ! has PROMPT"
  run $T pass=winscp123 agent=0 "tunnel=127.0.0.1:2224:jumper:" -- ls;   chk "switched off: the jump host does not get the agent's key either" "[ $RC -eq 1 ]"
  run $T agent=0 pass=winscp123 "tunnel=127.0.0.1:2224:jumper:jump456" -- ls;   chk "switched off, both passwords: logs in" "[ $RC -eq 0 ]"

  DV="host=freescp-e2e-dav port=80 user=winscp pass=winscp123 proto=dav"
  run $DV "tunnel=127.0.0.1:2224:jumper:" -- ls;           chk "WebDAV through a tunnel whose jump host takes the agent's key" "[ $RC -eq 0 ]"
  run $DV agent=0 "tunnel=127.0.0.1:2224:jumper:" -- ls;   chk "the same with the agent switched off for the site: no tunnel" "[ $RC -eq 1 ]"
  fi

  if part the; then
  echo "== agent: the app (offscreen)"
  export SSH_AUTH_SOCK="$A"
  SH="$W/shots"; GO="$W/gui.out"; mkdir -p "$SH"
  export QT_QPA_PLATFORM=offscreen WINSCP_NO_AUTOLOGIN=1
  gui() { tmo 120 env "$@" "$APP" > "$GO" 2>&1; RC=$?; cp "$GO" "$OUT"; }
  ghas() { grep -aq -- "$1" "$GO"; }
  defaults delete "$DOM" >/dev/null 2>&1; rm -rf "$HOME/.config/$ORG" 2>/dev/null
  gui WINSCP_AUTOCONNECT=127.0.0.1:2223:winscp::sftp WINSCP_UITEST="agentinfo;mainstatus;nav|right|/opt/e2e-grp;print|right"
  chk "the app connects with the agent's key (no password stored)" "[ $RC -eq 0 ] && ghas \"^\\[agent\\] socket=<$A> available=1\" && ghas \"protocol='SFTP-\" && ghas 'b.txt'"
  gui WINSCP_DIALOG_SHOTS=$SH WINSCP_LOGIN_OPEN_ADVANCED=1 WINSCP_ADVANCED_TAB=3 WINSCP_UITEST="login"
  chk "Advanced Site Settings: the Authentication page renders" "[ $RC -eq 0 ] && [ -s $SH/advanced.png ]"; cp "$SH/advanced.png" "$SH/advanced-authentication.png" 2>/dev/null
  gui WINSCP_UITEST="savesite|e2e-ag|127.0.0.1:2223:winscp:;siteinfo|e2e-ag"
  chk "a new site uses the agent" "ghas 'site\\] e2e-ag ok=1 .* agent=1 '"
  gui WINSCP_LOGIN_SELECT_SITE=e2e-ag WINSCP_LOGIN_OPEN_ADVANCED=1 WINSCP_DIALOG_SET="advanced.useAgent=0" WINSCP_DIALOG_ACCEPT=advanced WINSCP_LOGIN_SAVE_AS=e2e-noag WINSCP_UITEST="login;siteinfo|e2e-noag;siteinfo|e2e-ag"
  chk "unticking it in Advanced Site Settings is saved with the site (and only that site)" "ghas 'site\\] e2e-noag ok=1 .* agent=0 ' && ghas 'site\\] e2e-ag ok=1 .* agent=1 '"
  # agent forwarding: what ssh-add says on the server (SFTP runs commands in a shell session of its own, SCP in its own shell)
  FW='nav|right|/config;customadd|AgKeys|show|ssh-add -L;custom|right|AgKeys'; AK="$(cut -d' ' -f2 "$K/k_agent.pub")"
  for P in scp sftp; do
    gui WINSCP_UITEST="savesite|e2e-f$P|127.0.0.1:2223:winscp:||||||$P;siteinfo|e2e-f$P;connectsite|e2e-f$P;$FW"
    chk "$P: the server cannot use the agent unless the site allows it" "ghas 'agent=1 forward=0' && ghas 'uthentication agent' && ! ghas '$AK'"
    gui WINSCP_LOGIN_SELECT_SITE=e2e-f$P WINSCP_LOGIN_OPEN_ADVANCED=1 WINSCP_DIALOG_SET="advanced.agentForward=1" WINSCP_DIALOG_ACCEPT=advanced WINSCP_LOGIN_SAVE_AS=e2e-g$P \
        WINSCP_UITEST="login;siteinfo|e2e-g$P;connectsite|e2e-g$P;$FW"
    chk "$P: with \"Allow agent forwarding\" in Advanced Site Settings it can" "ghas 'agent=1 forward=1' && ghas '$AK'"
  done
  gui WINSCP_UITEST="connectsite|e2e-ag;mainstatus"
  chk "the saved site connects through the agent" "ghas \"protocol='SFTP-\""
  gui WINSCP_UITEST="connectsite|e2e-noag;mainstatus"
  chk "the site with the agent switched off does not" "ghas \"^\\[mainstatus\\] protocol=''\""
  # one of its keys, chosen from a list: with eight of them the server gives up before the right one
  ML="$AD/list.sock"; agent_start "$ML"; for i in 1 2 3 4 5 6 7; do add "$ML" "$AD/decoy$i"; done; add "$ML" "$AD/k_agent"; AKD="$(dirname "$WINSCP_INI")/freescp-agent-keys"; rm -rf "$AKD"
  pick() { gui SSH_AUTH_SOCK="$1" WINSCP_DIALOG_DUMP=1 WINSCP_LOGIN_SELECT_SITE="$2" WINSCP_LOGIN_OPEN_ADVANCED=1 WINSCP_ADVANCED_TAB=3 WINSCP_DIALOG_SET="$3" WINSCP_DIALOG_ACCEPT="$4" WINSCP_LOGIN_SAVE_AS=e2e-pick WINSCP_UITEST="login;siteinfo|e2e-pick"; }
  pick "$ML" e2e-ag "advanced.agentKey=1;agentkeys.agentKeys=7" advanced,agentkeys
  FP="$(ssh-keygen -lf "$K/k_agent.pub" | cut -d' ' -f2)"; KF="$(ls "$AKD")"
  chk "the keys of the agent in a list, with their fingerprints; the one chosen is the site's, by its public part" "[ \$(grep -ac '^.agentkey. ' $GO) = 8 ] && grep -a '^.agentkey. ' $GO | tail -1 | grep -qF '$FP' && ghas \"site. e2e-pick ok=1 .*key=<$AKD/$KF>\" && grep -qF '$AK' \"$AKD/$KF\" && ! grep -rq PRIVATE $AKD"
  gui SSH_AUTH_SOCK="$ML" WINSCP_UITEST="connectsite|e2e-pick;mainstatus"; chk "...and it logs in with that one alone" "ghas \"protocol='SFTP-\""
  pick "$ML" e2e-pick "advanced.agentKey=1" advanced,agentkeys; chk "chosen again: the same one is proposed, and no second file made" "ghas \"advanced.keyFile=<$AKD/$KF>\" && [ \"\$(ls $AKD)\" = '$KF' ]"
  pick "$ML" e2e-pick "advanced.agentKey=1;agentkeys.agentKeys=0" advanced; chk "cancelled: it stays as it was" "ghas \"advanced.keyFile=<$AKD/$KF>\" && [ \"\$(ls $AKD)\" = '$KF' ]"
  gui SSH_AUTH_SOCK="$ML" WINSCP_DIALOG_DUMP=1 WINSCP_LOGIN_OPEN_ADVANCED=1 WINSCP_ADVANCED_TAB=3 WINSCP_DIALOG_SET="advanced.keyFile=$K/k_agent.pub;advanced.agentKey=1" WINSCP_DIALOG_ACCEPT=agentkeys WINSCP_UITEST="login"
  chk "a .pub file of the user's own with that key stays the site's" "ghas 'advanced.keyFile=<$K/k_agent.pub>'"
  SSH_AUTH_SOCK="$ML" ssh-add -D >/dev/null 2>&1; pick "$ML" e2e-ag "advanced.agentKey=1" advanced; chk "an agent without keys: said" "ghas 'The SSH agent has no keys'"
  for M in close garbage short failure http; do
    python3 "$(dirname "$0")/e2e/fakeagent.py" "$AD/fl-$M.sock" $M & FAKEPID=$!; until_true 5 "[ -S $AD/fl-$M.sock ]"
    pick "$AD/fl-$M.sock" e2e-ag "advanced.agentKey=1" advanced; chk "an agent that is none ($M): said, and nothing is changed" "ghas 'The SSH agent does not answer' && ghas 'advanced.keyFile=<>'"
    kill $FAKEPID 2>/dev/null; wait $FAKEPID 2>/dev/null; FAKEPID=""
  done
  unset SSH_AUTH_SOCK
  gui WINSCP_UITEST="agentinfo;connectsite|e2e-ag;mainstatus"
  chk "without SSH_AUTH_SOCK the app has no agent" "ghas '^\\[agent\\] socket=<> available=0' && ghas \"^\\[mainstatus\\] protocol=''\""
  gui WINSCP_DIALOG_SHOTS=$SH WINSCP_PREFS_TAB=5 WINSCP_DIALOG_SET="preferences.agentSocket=$A" WINSCP_DIALOG_ACCEPT=preferences WINSCP_UITEST="prefs;agentinfo"
  chk "Preferences > Security: the agent socket can be entered, and applies at once" "[ $RC -eq 0 ] && [ -s $SH/preferences.png ] && ghas \"^\\[agent\\] socket=<$A> available=1\""; cp "$SH/preferences.png" "$SH/preferences-security.png" 2>/dev/null
  gui WINSCP_UITEST="agentinfo;connectsite|e2e-ag;mainstatus"
  chk "the setting is kept for the next start, and the site connects through that agent" "ghas \"^\\[agent\\] socket=<$A> available=1\" && ghas \"protocol='SFTP-\""
  gui WINSCP_PREFS_TAB=5 WINSCP_DIALOG_SET="preferences.agentSocket=" WINSCP_DIALOG_ACCEPT=preferences WINSCP_UITEST="prefs;agentinfo"
  chk "emptying the setting goes back to SSH_AUTH_SOCK" "ghas '^\\[agent\\] socket=<> available=0'"
  unset QT_QPA_PLATFORM WINSCP_NO_AUTOLOGIN
  agent_stop_all; trap - EXIT
  fi
fi

#==============================================================================================
if want tunnel; then
  echo "== tunnel: SSH jump host (targets are addressed by a name only the jump host can resolve)"
  J="tunnel=127.0.0.1:2224:jumper:jump456"; T="host=freescp-e2e-sshd port=2222 user=winscp"
  head -c 8000000 /dev/urandom > "$W/tun.bin"; PAR=par-$$.txt; echo par > "$W/$PAR"
  freshdl; run $T pass=winscp123 $J -- "put|$W/tun.bin|/config" "get|/config/tun.bin|$W/dl" "rm|tun.bin"
  chk "SFTP through the tunnel: 8 MB round trip, byte-identical" "[ $RC -eq 0 ] && cmp -s $W/tun.bin $W/dl/tun.bin"
  run $T pass=winscp123 proto=scp $J -- ls;                            chk "SCP through the tunnel" "[ $RC -eq 0 ]"
  run $T pass=winscp123 $J -- ls "parallel|$W/$PAR|/config";        chk "parallel connection opens its own tunnel and uploads" "[ $RC -eq 0 ] && has 'PARALLEL supported=1'"
  run $T pass=winscp123 "tunnel=127.0.0.1:2224:jumper:keypass" "tunnelkey=$K/k_enc" -- ls; chk "jump host by (encrypted) key, target by password" "[ $RC -eq 0 ]"
  run $T "key=$K/k_plain" $J -- ls;                                    chk "jump host by password, target by key" "[ $RC -eq 0 ]"
  freshdl; run host=freescp-e2e-dav port=80 user=winscp pass=winscp123 proto=dav timeout=60 $J -- "put|$W/tun.bin|/" "get|/tun.bin|$W/dl" "rm|tun.bin"
  chk "WebDAV through the tunnel: 8 MB round trip" "[ $RC -eq 0 ] && cmp -s $W/tun.bin $W/dl/tun.bin"
  freshdl; run host=freescp-e2e-s3 port=9000 user=minioadmin pass=minioadmin123 proto=s3 $J -- "ls|/testbucket" "put|$W/tun.bin|/testbucket" "get|/testbucket/tun.bin|$W/dl"
  chk "S3 through the tunnel: 8 MB round trip (several forwarded connections)" "[ $RC -eq 0 ] && cmp -s $W/tun.bin $W/dl/tun.bin"
  run $T pass=winscp123 "tunnel=127.0.0.1:2224:jumper:wrong" -- ls;    chk "wrong jump password, nobody to ask -> authentication failure" "[ $RC -eq 1 ] && has 'Authentication failed'"
  run $T pass=winscp123 "tunnel=127.0.0.1:2224:jumper:wrong" "answers=jump456" -- ls
  chk "wrong jump password: the prompt says it is for the tunnel, right one accepted" "[ $RC -eq 0 ] && has 'tunnel=1' && has 'Authenticating tunnel through'"
  run $T pass=winscp123 "tunnel=127.0.0.1:2298:jumper:jump456" -- ls;  chk "jump host down -> refused" "[ $RC -eq 1 ] && grep -aqi refused $OUT"
  run host=e2e-no-such-box port=2222 user=winscp pass=winscp123 $J -- ls; chk "target unknown to the jump host -> tunnel error" "[ $RC -eq 1 ] && has 'Error while tunneling'"
  run host=freescp-e2e-jump port=2222 user=jumper pass=jump456 "tunnel=127.0.0.1:2223:winscp:winscp123" -- ls
  chk "jump host forbids forwarding -> 'Administratively prohibited'" "[ $RC -eq 1 ] && has 'Administratively prohibited'"
  run host=freescp-e2e-ftp port=21 user=winscp pass=winscp123 proto=ftp $J -- ls
  chk "FTP through the tunnel: the data connection cannot be tunnelled -> an error, not an empty listing" "[ $RC -eq 2 ] && has 'Error listing directory'"
  T0=$(date +%s); /usr/bin/time -p "$C" $T pass=winscp123 $J -- "sleep|8" > "$OUT" 2>&1
  CPU=$(awk '/^user/{u=$2} /^sys/{s=$2} END{printf "%d", (u+s)*100}' "$OUT")
  chk "an idle tunnelled session does not spin the CPU (${CPU} cs of CPU in 8 s)" "[ ${CPU:-999} -lt 150 ]"
fi

#==============================================================================================
if want proxy; then
  # parts: general ftp
  if part general; then
  echo "== proxy"
  if [ -z "$IP" ]; then skip "no non-localhost address of this machine (SFTP/SCP never proxy localhost)"; else
    B="host=$IP port=2223 user=winscp pass=winscp123"
    proxylog socks;     run $B proxy=socks5:127.0.0.1:11080 -- ls;             chk "SFTP via SOCKS5" "[ $RC -eq 0 ] && inlog socks 'socks5 $IP:2223'"
    proxylog socks;     run $B proxy=socks4:127.0.0.1:11080 -- ls;             chk "SFTP via SOCKS4" "[ $RC -eq 0 ] && inlog socks 'socks4 $IP:2223'"
    proxylog socks;     run $B proto=scp proxy=socks5:127.0.0.1:11080 -- ls;   chk "SCP via SOCKS5" "[ $RC -eq 0 ] && inlog socks 'socks5 $IP:2223'"
    proxylog socksauth; run $B proxy=socks5:127.0.0.1:11081:puser:ppass -- ls; chk "SOCKS5 with user/password" "[ $RC -eq 0 ] && inlog socksauth 'auth=puser'"
    run $B proxy=socks5:127.0.0.1:11081:puser:wrong -- ls;                     chk "SOCKS5 wrong password -> 'rejected our password'" "[ $RC -eq 1 ] && has 'rejected our password'"
    proxylog http;      run $B proxy=http:127.0.0.1:13128 -- ls;               chk "SFTP via HTTP CONNECT" "[ $RC -eq 0 ] && inlog http 'http $IP:2223'"
    proxylog httpauth;  run $B proxy=http:127.0.0.1:13129:puser:ppass -- ls;   chk "HTTP proxy with Basic auth (407, retry on the same connection)" "[ $RC -eq 0 ] && inlog httpauth 'auth=puser'"
    proxylog httpclose; run $B proxy=http:127.0.0.1:13130:puser:ppass -- ls;   chk "HTTP proxy that closes after 407 (reconnect)" "[ $RC -eq 0 ] && inlog httpclose 'auth=puser'"
    run $B proxy=http:127.0.0.1:13129:puser:wrong -- ls;                       chk "HTTP proxy wrong password, nobody to ask: fails, does not loop" "[ $RC -eq 1 ]"
    run $B proxy=http:127.0.0.1:13129:puser:wrong "answers=ppass" -- ls;       chk "HTTP proxy wrong password: asked ('Proxy password'), accepted" "[ $RC -eq 0 ] && has 'Proxy'"
    run $B proxy=socks5:127.0.0.1:11099 -- ls;                                 chk "proxy down -> refused" "[ $RC -eq 1 ] && grep -aqi refused $OUT"
    proxylog socks; run host=freescp-e2e-sshd port=2222 user=winscp pass=winscp123 "tunnel=$IP:2224:jumper:jump456" proxy=socks5:127.0.0.1:11080 -- ls
    chk "tunnel + proxy: the jump host is reached through the proxy" "[ $RC -eq 0 ] && inlog socks 'socks5 $IP:2224'"
  fi
  head -c 3000000 /dev/urandom > "$W/px.bin"
  for kind in socks5:127.0.0.1:11080 socks4:127.0.0.1:11080 http:127.0.0.1:13128; do
    lg=socks; [ "${kind%%:*}" = http ] && lg=http
    proxylog $lg; freshdl; run $FTP proxy=$kind -- "put|$W/px.bin|/home/winscp" "get|/home/winscp/px.bin|$W/dl"
    chk "FTP via ${kind%%:*}: control + data connections through the proxy, 3 MB round trip" "[ $RC -eq 0 ] && cmp -s $W/px.bin $W/dl/px.bin && [ \$(logged $lg | wc -l) -ge 3 ]"
  done
  proxylog socks; run $DAV proxy=socks5:127.0.0.1:11080 -- ls;       chk "WebDAV via SOCKS5" "[ $RC -eq 0 ] && inlog socks ':8087'"
  proxylog http;  run $DAV proxy=http:127.0.0.1:13128 -- ls;         chk "WebDAV via HTTP proxy" "[ $RC -eq 0 ] && inlog http ':8087'"
  proxylog httpauth; run $DAV proxy=http:127.0.0.1:13129:puser:ppass -- ls; chk "WebDAV via HTTP proxy with auth" "[ $RC -eq 0 ] && inlog httpauth 'auth=puser'"
  proxylog socks; run $S3 proxy=socks5:127.0.0.1:11080 -- "ls|/testbucket"; chk "S3 via SOCKS5" "[ $RC -eq 0 ] && inlog socks ':9101'"
  proxylog http;  run $S3 proxy=http:127.0.0.1:13128 -- "ls|/testbucket";   chk "S3 via HTTP proxy" "[ $RC -eq 0 ] && inlog http ':9101'"
  fi

  if part ftp; then
  echo "== proxy: FTP proxies"
  PXD="$(cd "$(dirname "$0")" && pwd)/e2e"; X="$W/ftpproxy"; mkdir -p "$X/pub" "$X/dl"; PXPIDS=""; trap 'kill $PXPIDS 2>/dev/null' EXIT
  head -c 300000 /dev/urandom > "$X/up.bin"; echo hello > "$X/pub/f.txt"
  FP="${FTP#port=}"; FP="${FP%% *}"; FO="${FTP#* }"      # the real server: its port, and the rest
  # fpx <type> <log> [options] : a proxy of that type, in front of the real server; its port is in $PP
  fpx() { PP=$(freeport); : > "$2"; python3 "$PXD/ftpproxy.py" $PP "$2" "$1" pu ppw ftp.example:2100 "$FP" ${3:-} >/dev/null 2>&1 & PXPIDS="$PXPIDS $!"; until_true 10 "grep -q ready '$2'"; }
  # what each of them has to be told, and nothing else, until the server is connected (its own login follows)
  want1='USER pu|PASS ppw|SITE ftp.example:2100|* connected|USER winscp|PASS winscp123|'
  want2='USER pu|PASS ppw|USER winscp@ftp.example:2100|* connected|PASS winscp123|'
  want3='OPEN ftp.example:2100|* connected|USER winscp|PASS winscp123|'
  want4='USER pu|PASS ppw|* connected|USER winscp|PASS winscp123|'
  want5='USER winscp@ftp.example:2100|* connected|PASS winscp123|'
  want6='USER pu@ftp.example:2100|PASS ppw|* connected|USER winscp|PASS winscp123|'
  want7='USER winscp@ftp.example:2100 pu|* connected|PASS winscp123|ACCT ppw|'
  want8='USER winscp@pu@ftp.example:2100|* connected|PASS winscp123@ppw|'
  FX="host=ftp.example port=2100 $FO"
  for n in 1 2 3 4 5 6 7 8; do
    fpx $n "$X/p$n.log"; eval "expect=\$want$n"; rm -f "$X/dl/"*
    run $FX proxy=ftp$n:127.0.0.1:$PP:pu:ppw log="$X/s$n.log" loglevel=2 -- "put|$X/up.bin|/home/winscp" "get|/home/winscp/up.bin|$X/dl" "rm|up.bin"
    said="$(sed -n '2,$p' "$X/p$n.log" | sed '/^SYST/,$d' | tr '\n' '|')"
    chk "FTP proxy type $n: told what it has to be, in this order; a file there and back" "[ $RC -eq 0 ] && [ \"\$said\" = '$expect' ] && cmp -s $X/up.bin $X/dl/up.bin && grep -q '^\* data' $X/p$n.log"
    chk "  ... and no password in the session log" "[ -s $X/s$n.log ] && ! grep -aq 'ppw\|winscp123' $X/s$n.log"
  done
  fpx 6 "$X/q.log"; echo q > "$X/q.txt"; run $FX proxy=ftp6:127.0.0.1:$PP:pu:ppw -- "ls|/home/winscp" "qput|$X/q.txt|/home/winscp" qwait "ls|/home/winscp" "rm|q.txt"
  chk "the queue's connection goes through the proxy, too" "[ $RC -eq 0 ] && has ' q.txt ' && [ \$(grep -c '^USER pu@ftp.example:2100' $X/q.log) = 2 ]"
  fpx 5 "$X/n.log"; run host=ftp.example port=2100 user=winscp proto=ftp proxy=ftp5:127.0.0.1:$PP "answers=winscp123" -- ls
  chk "no password stored: asked for, once" "[ $RC -eq 0 ] && [ \$(grep -c 'PROMPT kind' $OUT) = 1 ]"
  fpx 8 "$X/p8.log"
  TMO=60 run $FX "proxy=ftp2:127.0.0.1:$PP:pu:ppw" -- ls; chk "another type than the proxy's is refused, with what it says" "[ $RC -eq 1 ] && has '530 USER user@proxyuser@host\|USER user@proxyuser@host'"
  # the proxy's password is wrong: nobody is asked for the server's, and the server's is not given to the proxy
  for n in 1 2 4 6; do
    fpx $n "$X/w$n.log"
    run $FX proxy=ftp$n:127.0.0.1:$PP:pu:wrong "answers=typed1|typed2" -- ls
    chk "type $n, wrong proxy password: said so, no other password asked for or sent, tried once" "[ $RC -eq 1 ] && has 'Proxy authentication failed' && ! has PROMPT && ! grep -q 'winscp123\|typed' $X/w$n.log && [ \$(grep -c '^PASS' $X/w$n.log) = 1 ]"
  done
  for n in 7; do fpx $n "$X/w$n.log"; run $FX proxy=ftp$n:127.0.0.1:$PP:pu:wrong "answers=typed1" -- ls; chk "type $n, wrong proxy password: refused" "[ $RC -eq 1 ] && has 'Proxy login incorrect' && ! grep -q typed $X/w$n.log"; done
  fpx 1 "$X/u.log"; run host=ftp.example port=2100 user=pu pass=ppw proto=ftp proxy=ftp1:127.0.0.1:$PP:pu:ppw "answers=ppw2" -- ls
  chk "a user of the server with the proxy's name: the server's password is the one asked for" "[ $RC -eq 1 ] && [ \$(grep -c 'PROMPT kind' $OUT) -ge 1 ] && ! has 'Proxy authentication failed' && [ \$(grep -c '^PASS ppw\$' $X/u.log) -ge 3 ]"
  fpx 2 "$X/s.log"; run host=ftp.example port=2100 user=winscp pass=bad proto=ftp proxy=ftp2:127.0.0.1:$PP:pu:ppw "answers=winscp123" -- ls
  chk "the server's password is wrong: that one is asked for, and it goes on" "[ $RC -eq 0 ] && [ \$(grep -c 'PROMPT kind' $OUT) = 1 ] && ! has 'Proxy authentication failed'"
  fpx 3 "$X/r.log" refuse; run $FX proxy=ftp3:127.0.0.1:$PP -- ls; chk "the proxy does not go there: its reason, no login sent" "[ $RC -eq 1 ] && has 'Not to ftp.example' && ! grep -q 'USER\|PASS' $X/r.log"
  run $FX proxy=ftp1:127.0.0.1:$(freeport):pu:ppw -- ls; chk "the proxy is down: an error, not past it" "[ $RC -eq 1 ]"
  fpx 5 "$X/x.log"
  run host=127.0.0.1 $SSH proxy=ftp5:127.0.0.1:$PP -- ls; chk "SFTP with an FTP proxy: refused, not past it" "[ $RC -eq 1 ] && has 'supported for FTP only' && ! grep -q USER $X/x.log"
  run $FX proxy=ftp5:127.0.0.1:$PP "tunnel=127.0.0.1:2224:jumper:jump456" -- ls; chk "a tunnel and an FTP proxy: refused" "[ $RC -eq 1 ] && has 'through an SSH tunnel' && ! grep -q USER $X/x.log"
  run $FX tls=1 proxy=ftp5:127.0.0.1:$PP -- ls; chk "TLS and a proxy without it: no password in the clear" "[ $RC -eq 1 ] && ! grep -q '^USER\|^PASS' $X/x.log && grep -q '^AUTH' $X/x.log"
  kill $PXPIDS 2>/dev/null; trap - EXIT
  fi
fi

#==============================================================================================
if want ftps; then
  echo "== ftps"
  head -c 2000000 /dev/urandom > "$W/ftps.bin"
  freshdl; run port=2121 user=winscp pass=winscp123 proto=ftp tls=1 -- "put|$W/ftps.bin|/home/winscp" ls "get|/home/winscp/ftps.bin|$W/dl"
  chk "explicit TLS: certificate shown for confirmation, 2 MB round trip over an encrypted data channel" "[ $RC -eq 0 ] && has CONFIRM && cmp -s $W/ftps.bin $W/dl/ftps.bin"
  freshdl; run port=2990 user=winscp pass=winscp123 proto=ftp tls=implicit -- "put|$W/ftps.bin|/home/winscp" "get|/home/winscp/ftps.bin|$W/dl"
  chk "implicit TLS: 2 MB round trip" "[ $RC -eq 0 ] && cmp -s $W/ftps.bin $W/dl/ftps.bin"
  run port=2121 user=winscp pass=winscp123 proto=ftp -- ls
  chk "plain FTP to a TLS-only server -> the server's reason is shown" "[ $RC -eq 1 ] && has 'must use encryption'"
  run $FTP passive=0 -- ls; chk "active mode listing" "[ $RC -eq 0 ]"
  # The data connection must present the certificate of the control connection (WinSCP issue 2500)
  DC="python3 $(dirname "$0")/e2e/ftps_datacert.py"; TL="$DATA/tls"; TC="$DATA/tlsca"; DO="port=2141 user=u pass=p proto=ftp tls=1"
  $DC 2141 "$TL/cert.pem" "$TL/key.pem" "$TL/cert.pem" "$TL/key.pem" > "$W/dc1.log" 2>&1 & DC1=$!
  $DC 2142 "$TL/cert.pem" "$TL/key.pem" "$TC/cert.pem" "$TC/key.pem" > "$W/dc2.log" 2>&1 & DC2=$!
  sleep 1
  TMO=60 run $DO -- "put|$W/ftps.bin|/" ls
  chk "data connection with the server's certificate: listing and upload" "[ $RC -eq 0 ] && has remote.txt && grep -q 'RECEIVED 2000000' $W/dc1.log"
  TMO=60 run ${DO/2141/2142} -- "put|$W/ftps.bin|/" ls
  chk "data connection with another certificate: refused, nothing is sent or listed" "[ $RC -ne 0 ] && ! has remote.txt && ! grep -q 'RECEIVED' $W/dc2.log"
  { kill $DC1 $DC2; wait $DC1 $DC2; } 2>/dev/null
fi

#==============================================================================================
if want xfer; then
  X="$W/x"; mkdir -p "$X"
  head -c 300000 /dev/urandom > "$X/data.bin"; touch -t 202508091011.12 "$X/data.bin"
  printf 'line1\nline2\nline3\n' > "$X/lf.txt"; touch -t 202602030405.06 "$X/lf.txt"
  printf 'line1\r\nline2\r\nline3\r\n' > "$X/crlf.txt"
  printf 'a\nb\n' > "$X/page.html"; head -c 4096 /dev/urandom > "$X/blob.bin"; printf '\n\n\n' >> "$X/blob.bin"
  for e in "${PROTOS[@]}"; do
    IFS='|' read -r name opts base host <<< "$e"
    R="$base/e2e-x"; H="$host/e2e-x"
    echo "== xfer: timestamps ($name)"
    rm -rf "$H"; mkdir -p "$H"; chmod 777 "$H" 2>/dev/null; freshdl
    run $opts -- "put|$X/data.bin|$R" "get|$R/data.bin|$W/dl"
    chk "$name: round trip" "[ $RC -eq 0 ] && cmp -s $X/data.bin $W/dl/data.bin"
    # Apache mod_dav and S3 stamp the object with the upload time: "preserve" then means the
    # download carries the SERVER's time.
    REF="$X/data.bin"; [ "$name" = dav ] && REF="$H/data.bin"; [ "$name" = s3 ] && { REF="$X/s3.ref"; docker exec freescp-e2e-s3 sh -c 'stat -c %Y /bitnami/minio/data/testbucket/e2e-x/data.bin/xl.meta 2>/dev/null || stat -c %Y /data/testbucket/e2e-x/data.bin/xl.meta' | python3 -c 'import os,sys; t=int(sys.stdin.read()); p=sys.argv[1]; open(p,"w").close(); os.utime(p,(t,t))' "$REF"; }
    if [ "$name" != dav ] && [ "$name" != s3 ]; then chk "$name: upload keeps the modification time on the server" "[ \"\$(mt $H/data.bin)\" = \"\$(mt $X/data.bin)\" ]"; fi
    # (the server's own file may be written a moment after the time it reports: allow one second
    # when the reference is the server's file - at a second boundary the two differ)
    TOL=0; { [ "$name" = dav ] || [ "$name" = s3 ]; } && TOL=1
    chk "$name: download keeps the modification time" "D=\$(( \$(mt $W/dl/data.bin) - \$(mt $REF) )); [ \${D#-} -le $TOL ]"
    freshdl; run $opts -- "set|time=0" "put|$X/lf.txt|$R" "get|$R/lf.txt|$W/dl"
    chk "$name: with 'preserve timestamp' off the download is stamped now" "[ $RC -eq 0 ] && [ \$(( \$(date +%s) - \$(mt $W/dl/lf.txt) )) -lt 120 ]"
    head -c 1500000 /dev/urandom > "$X/speed.bin"; freshdl
    T1=$(date +%s); run $opts -- "put|$X/speed.bin|$R"; T2=$(date +%s); MOST=$((10 + T2 - T1))       # (what the machine needs without a limit, when it has much to do)
    T1=$(date +%s); run $opts -- "set|speed=300" "get|$R/speed.bin|$W/dl"; T2=$(date +%s)
    chk "$name: download limited to 300 KB/s takes $((T2-T1)) s for 1.5 MB (about 5)" "[ $RC -eq 0 ] && [ $((T2-T1)) -ge 3 ] && [ $((T2-T1)) -le $MOST ] && cmp -s $X/speed.bin $W/dl/speed.bin"
    T1=$(date +%s); run $opts -- "set|speed=300" "put|$X/speed.bin|$R"; T2=$(date +%s)
    chk "$name: upload limited to 300 KB/s takes $((T2-T1)) s" "[ $RC -eq 0 ] && [ $((T2-T1)) -ge 3 ] && [ $((T2-T1)) -le $MOST ]"
  done
  H="$DATA/sshhome/e2e-x"; R=/config/e2e-x
  for proto in sftp scp; do
    echo "== xfer: text mode ($proto)"
    rm -rf "$H"; mkdir -p "$H"; freshdl
    run $SSH proto=$proto -- "set|mode=text" "put|$X/lf.txt|$R" "get|$R/lf.txt|$W/dl"
    chk "$proto: text mode, LF server: nothing to convert" "[ $RC -eq 0 ] && cmp -s $X/lf.txt $H/lf.txt && cmp -s $X/lf.txt $W/dl/lf.txt"
    rm -rf "$H"; mkdir -p "$H"; freshdl
    run $SSH proto=$proto crlf=1 -- "set|mode=text" "put|$X/lf.txt|$R" "get|$R/lf.txt|$W/dl"
    chk "$proto: text mode, CR/LF server: stored as CR/LF, downloaded back as LF" "[ $RC -eq 0 ] && cmp -s $X/crlf.txt $H/lf.txt && cmp -s $X/lf.txt $W/dl/lf.txt"
    rm -rf "$H"; mkdir -p "$H"
    run $SSH proto=$proto crlf=1 -- "set|mode=binary" "put|$X/lf.txt|$R"
    chk "$proto: binary mode leaves the bytes alone" "[ $RC -eq 0 ] && cmp -s $X/lf.txt $H/lf.txt"
    rm -rf "$H"; mkdir -p "$H"; freshdl
    run $SSH proto=$proto crlf=1 -- "set|mode=auto" "put|$X/page.html|$R" "put|$X/blob.bin|$R" "get|$R/blob.bin|$W/dl"
    chk "$proto: automatic mode: .html as text, .bin untouched both ways" "[ $RC -eq 0 ] && [ \"\$(xxd -p $H/page.html)\" = 610d0a620d0a ] && cmp -s $X/blob.bin $H/blob.bin && cmp -s $X/blob.bin $W/dl/blob.bin"
    rm -rf "$H"; mkdir -p "$H"
    run $SSH proto=$proto crlf=1 -- "set|mode=auto|textmask=*.bin" "put|$X/page.html|$R"
    chk "$proto: automatic mode with a custom text mask" "[ $RC -eq 0 ] && cmp -s $X/page.html $H/page.html"
    rm -rf "$H"; mkdir -p "$H" "$X/pdir/in"; echo x > "$X/pdir/in/f.txt"
    run $SSH proto=$proto -- "set|rights=600" "put|$X/lf.txt|$R" "put|$X/pdir|$R"
    chk "$proto: 'set permissions 600': files 600, directories 700" "[ $RC -eq 0 ] && [ \"\$(perm $H/lf.txt)\" = 600 ] && [ \"\$(perm $H/pdir)\" = 700 ] && [ \"\$(perm $H/pdir/in/f.txt)\" = 600 ]"
  done
  echo "== xfer: names, masks, newer-only"
  rm -rf "$H"; mkdir -p "$H"; freshdl; cp "$X/lf.txt" "$X/MixedCase.TXT"
  run $SSH -- "set|case=lower" "put|$X/MixedCase.TXT|$R" "set|case=upper" "get|$R/mixedcase.txt|$W/dl"
  chk "file name case: lower on upload, UPPER on download" "[ $RC -eq 0 ] && [ -f $H/mixedcase.txt ] && ls $W/dl | grep -qx MIXEDCASE.TXT"
  rm -rf "$X/tree"; mkdir -p "$X/tree/sub"; echo 1 > "$X/tree/a.txt"; echo 2 > "$X/tree/b.tmp"; echo 3 > "$X/tree/sub/c.txt"; echo 4 > "$X/tree/sub/d.log"; echo 5 > "$X/tree/.hidden"
  files() { (cd "$H/tree" 2>/dev/null && find . -type f | sort | tr '\n' ' '); }
  rm -rf "$H"; mkdir -p "$H"; run $SSH -- "set|mask=*.txt" "put|$X/tree|$R"
  chk "mask '*.txt'" "[ $RC -eq 0 ] && [ \"\$(files)\" = './a.txt ./sub/c.txt ' ]"
  rm -rf "$H"; mkdir -p "$H"; run $SSH -- "set|mask=^ *.tmp; *.log" "put|$X/tree|$R"
  chk "mask '| *.tmp; *.log' (exclusion)" "[ $RC -eq 0 ] && [ \"\$(files)\" = './.hidden ./a.txt ./sub/c.txt ' ]"
  rm -rf "$H"; mkdir -p "$H"; run $SSH -- "set|hidden=exclude" "put|$X/tree|$R"
  chk "exclude hidden files" "[ $RC -eq 0 ] && [ ! -e $H/tree/.hidden ] && [ -f $H/tree/a.txt ]"
  run $SSH -- "checkmask|*.txt; *.htm ^ *.bak"; chk "a valid mask is accepted" "[ $RC -eq 0 ]"
  run $SSH -- "checkmask|*>12zz";               chk "a malformed mask is rejected" "[ $RC -eq 2 ]"
  rm -rf "$H"; mkdir -p "$H"; echo OLD > "$X/n.txt"; touch -t 202001010000 "$X/n.txt"
  docker exec freescp-e2e-sshd sh -c 'echo NEWER-ON-SERVER > /config/e2e-x/n.txt; chown winscp /config/e2e-x/n.txt' 2>/dev/null || echo NEWER-ON-SERVER > "$H/n.txt"
  sleep 2; run $SSH -- "set|newer=1" "put|$X/n.txt|$R"
  chk "newer only: an older local file does not replace a newer remote one" "grep -q NEWER-ON-SERVER $H/n.txt"
  sleep 2; touch "$X/n.txt"; run $SSH -- "set|newer=1" "put|$X/n.txt|$R"
  chk "newer only: a newer local file does" "grep -q OLD $H/n.txt"
fi

if want xfer; then
  echo "== xfer: a disk that fills up"
  if docker exec freescp-e2e-sshd sh -c 'rm -rf /dev/shm/e2e-full && mkdir -m 777 /dev/shm/e2e-full' 2>/dev/null; then
    head -c 80000000 /dev/zero > "$W/huge.bin"; echo small > "$W/small.txt"
    for P in sftp scp; do
      run $SSH proto=$P -- "put|$W/huge.bin|/dev/shm/e2e-full" "ls|/config"
      chk "$P: an upload that does not fit is reported as failed, the session goes on" "has 'FAIL put' && has 'OK   ls'"
      docker exec freescp-e2e-sshd sh -c 'rm -rf /dev/shm/e2e-full/*'
    done
    docker exec freescp-e2e-sshd rm -rf /dev/shm/e2e-full; rm -f "$W/huge.bin"
  else skip "a full disk (docker exec not available)"; fi
  echo "== xfer: SCP listings of a server in another time zone"
  # this machine's zone changes, the server's (UTC) does not: the moment is the same one
  Z="$DATA/sshhome/e2e-tz"; rm -rf "$Z"; mkdir -p "$Z"; echo w > "$Z/w.txt"; echo s > "$Z/s.txt"
  TZ=UTC touch -t 202601151234.56 "$Z/w.txt"; TZ=UTC touch -t 202607151234.56 "$Z/s.txt"
  for T in "UTC|12:34:56|12:34:56" "Europe/Madrid|13:34:56|14:34:56" "America/New_York| 7:34:56| 8:34:56" "Asia/Kolkata|18:04:56|18:04:56"; do
    IFS='|' read -r z w s <<< "$T"
    TZ=$z run $SSH proto=scp utf8=on -- "ls|/config/e2e-tz"
    chk "scp, $z: local time, winter $w and summer $s" "grep -a ' w.txt' $OUT | grep -q '$w' && grep -a ' s.txt' $OUT | grep -q '$s'"
  done
  rm -rf "$Z"
  echo "== xfer: temporary S3 credentials stay out of the log"
  rm -f "$W/s3tok.log"
  tmo 60 env WINSCP_S3=1 WINSCP_S3_TOKEN=tok-S3CR3T-value "WINSCP_LOG=$W/s3tok.log" "${E2E_HARNESS:-$BUILD/harness/winscp-harness}" 127.0.0.1 9101 minioadmin minioadmin123 > "$OUT" 2>&1
  chk "S3 session token: sent, but not written to the session log" \
      "grep -aqi 'x-amz-security-token: \*\*\*' $W/s3tok.log && ! grep -aq 'S3CR3T' $W/s3tok.log && grep -aq 'S3: Session token: Yes' $W/s3tok.log"
fi

#==============================================================================================
if want resume; then
  echo "== resume (SFTP)"
  H="$DATA/sshhome/e2e-r"; R=/config/e2e-r; rm -rf "$H"; mkdir -p "$H"
  head -c 3000000 /dev/urandom > "$W/res.bin"
  ( "$C" $SSH -- "set|speed=300" "put|$W/res.bin|$R" > /dev/null 2>&1 & P=$!; until_true 20 "[ \$(sz $H/res.bin.filepart) -gt 200000 ]"; kill -9 $P ) 2>/dev/null; sleep 0.3
  PART=$(sz "$H/res.bin.filepart")
  chk "upload killed half-way: $PART of 3000000 bytes in a .filepart, no final file" "[ $PART -gt 100000 ] && [ $PART -lt 3000000 ] && [ ! -e $H/res.bin ]"
  rm -f "$LOG"; WINSCP_SESSIONLOG=1 tmo 60 "$C" $SSH -- "put|$W/res.bin|$R" > "$OUT" 2>&1; RC=$?
  chk "retry resumes instead of starting over" "[ $RC -eq 0 ] && grep -aq 'Resuming file transfer' $LOG"
  chk "resumed upload is byte-identical, the .filepart is gone" "cmp -s $W/res.bin $H/res.bin && [ ! -e $H/res.bin.filepart ]"
  freshdl
  ( "$C" $SSH -- "set|speed=300" "get|$R/res.bin|$W/dl" > /dev/null 2>&1 & P=$!; until_true 20 "[ \$(sz $W/dl/res.bin.filepart) -gt 200000 ]"; kill -9 $P ) 2>/dev/null
  PART=$(sz "$W/dl/res.bin.filepart")
  chk "download killed half-way: local .filepart of $PART bytes" "[ $PART -gt 100000 ] && [ $PART -lt 3000000 ] && [ ! -e $W/dl/res.bin ]"
  rm -f "$LOG"; WINSCP_SESSIONLOG=1 tmo 60 "$C" $SSH -- "get|$R/res.bin|$W/dl" > "$OUT" 2>&1; RC=$?
  chk "retry resumes" "[ $RC -eq 0 ] && grep -aq 'Partially transferred file exists' $LOG && grep -aq 'Resuming file transfer' $LOG"
  chk "resumed download is byte-identical, the .filepart is gone" "cmp -s $W/res.bin $W/dl/res.bin && [ ! -e $W/dl/res.bin.filepart ]"
  rm -rf "$H"; mkdir -p "$H"
  ( "$C" $SSH -- "set|speed=300|resume=off" "put|$W/res.bin|$R" > /dev/null 2>&1 & P=$!; until_true 20 "[ \$(sz $H/res.bin) -gt 0 ]"; kill -9 $P ) 2>/dev/null
  chk "resume off: written straight to the final name" "[ ! -e $H/res.bin.filepart ] && [ -e $H/res.bin ]"
  rm -rf "$H"; mkdir -p "$H"
  ( "$C" $SSH -- "set|speed=300|threshold=10000" "put|$W/res.bin|$R" > /dev/null 2>&1 & P=$!; until_true 20 "[ \$(sz $H/res.bin) -gt 0 ]"; kill -9 $P ) 2>/dev/null
  chk "smart resume with a 10 MB threshold: no .filepart for a 3 MB file" "[ ! -e $H/res.bin.filepart ] && [ -e $H/res.bin ]"
  # (created inside the container: a file written through the bind mount can be stat'ed stale for a moment)
  if docker exec freescp-e2e-sshd sh -c 'rm -rf /config/e2e-r; mkdir -p /config/e2e-r; head -c 4000000 /dev/urandom > /config/e2e-r/res.bin.filepart; chmod -R 777 /config/e2e-r' 2>/dev/null; then
    run $SSH -- "put|$W/res.bin|$R"; sleep 1
    chk "a .filepart larger than the source is discarded and the upload starts over" "[ $RC -eq 0 ] && cmp -s $W/res.bin $H/res.bin && [ ! -e $H/res.bin.filepart ]"
  else skip "docker exec not available for the oversized-.filepart case"; fi
fi

#==============================================================================================
mktree() {   # 1072 bytes in 6 files, 5 directories
  T="$W/e2e-tree"; rm -rf "$T"; mkdir -p "$T/sub/deep" "$T/empty" "$T/sp ace"
  head -c 10 /dev/zero > "$T/a.txt"; head -c 20 /dev/zero > "$T/b.log"; head -c 30 /dev/zero > "$T/sub/c.txt"
  head -c 1000 /dev/zero > "$T/sub/d.bin"; head -c 5 /dev/zero > "$T/sub/deep/e.txt"; head -c 7 /dev/zero > "$T/sp ace/ñ.txt"
}
found() { grep -a "FOUND" "$OUT" | sed -E 's/.*FOUND . +[0-9]+ ([^ ].*)   \(dir=.*/\1/' | sed "s|^$1/||" | sort | tr '\n' ','; }
if want find; then
  mktree
  echo "== find / sizes: local"
  run $SSH -- "lfind|$T|*.txt";              chk "find *.txt" "[ \"\$(found $T)\" = 'a.txt,sp ace/ñ.txt,sub/c.txt,sub/deep/e.txt,' ]"
  run $SSH -- "lfind|$T|*.txt; *.log ^ c.*"; chk "find with include | exclude" "[ \"\$(found $T)\" = 'a.txt,b.log,sp ace/ñ.txt,sub/deep/e.txt,' ]"
  run $SSH -- "lfind|$T|*>500";              chk "find by size (*>500)" "[ \"\$(found $T)\" = 'sub/d.bin,' ]"
  run $SSH -- "lfind|$T|deep/";              chk "find a directory (deep/)" "[ \"\$(found $T)\" = 'sub/deep,' ]"
  run $SSH -- "lfind|$T|*|2";                chk "the search stops when asked" "has 'matches=2 '"
  run $SSH -- "lfind|$W/e2e-nope|*";         chk "missing directory -> error" "[ $RC -eq 2 ] && has 'does not exist'"
  run $SSH -- "lfind|$T|*>12zz";             chk "malformed mask -> error" "[ $RC -eq 2 ]"
  run $SSH -- "ldu|$T";                      chk "size of the tree" "has 'DU bytes=1072 files=6 dirs=5'"
  for e in "${PROTOS[@]}"; do
    IFS='|' read -r name opts base host <<< "$e"
    R="$base/e2e-tree"
    echo "== find / sizes: $name"
    run $opts -- "ls|${base:-/}" "rm|e2e-tree"; run $opts -- "put|$T|${base:-/}"
    chk "$name: tree uploaded" "[ $RC -eq 0 ]"
    run $opts -- "find|$R|*.txt";              chk "$name: find *.txt" "[ \"\$(found $R)\" = 'a.txt,sp ace/ñ.txt,sub/c.txt,sub/deep/e.txt,' ]"
    run $opts -- "find|$R|*.txt; *.log ^ c.*"; chk "$name: find with include | exclude" "[ \"\$(found $R)\" = 'a.txt,b.log,sp ace/ñ.txt,sub/deep/e.txt,' ]"
    run $opts -- "find|$R|*>500";              chk "$name: find by size" "[ \"\$(found $R)\" = 'sub/d.bin,' ]"
    run $opts -- "find|$R|*|2";                chk "$name: the search stops when asked" "has 'matches=2 '"
    run $opts -- "find|$R/e2e-nope|*";         chk "$name: missing directory: no results, no crash" "has 'matches=0'"
    run $opts -- "find|$R|*>12zz";             chk "$name: malformed mask -> error" "[ $RC -eq 2 ]"
    run $opts -- "ls|${base:-/}" "du|e2e-tree";    chk "$name: size of the tree" "has 'DU bytes=1072 '"
  done
fi

#==============================================================================================
if want sync; then
  changes() { grep -aE "^  (Upload|Download|Delete)" "$OUT" | sed 's/^  //' | sort | tr '\n' ';'; }
  for e in "sftp|$SSH|/config/e2e-sy|$DATA/sshhome/e2e-sy" "ftp|$FTP|/home/winscp/e2e-sy|$DATA/ftphome/e2e-sy"; do
    IFS='|' read -r name opts R H <<< "$e"
    echo "== sync ($name)"
    L="$W/sy-$name"; rm -rf "$L" "$H"; mkdir -p "$L/sub" "$H/sub"; chmod -R 777 "$H"
    echo same > "$L/same.txt"; echo localnew > "$L/local-only.txt"; echo subfile > "$L/sub/in-sub.txt"
    echo v2-local > "$L/newer-local.txt"; echo v1 > "$L/older-local.txt"
    # (three minutes old: FTP listings have minute precision, and what is changed below has to be newer without doubt)
    AGO="$(python3 -c 'import time; print(time.strftime("%Y%m%d%H%M.00", time.localtime(time.time() - 180)))')"; find "$L" -type f -exec touch -t "$AGO" {} +
    run $opts -- "sync|$L|$R|up";          chk "$name: first upload sync" "[ $RC -eq 0 ] && [ -f $H/same.txt ] && [ -f $H/sub/in-sub.txt ]"
    run $opts -- "sync|$L|$R|up|dry";      chk "$name: in sync afterwards (upload direction)" "has 'SYNC 0 change'"
    run $opts -- "sync|$L|$R|down|dry";    chk "$name: in sync afterwards (download direction)" "has 'SYNC 0 change'"
    echo v3-local-edited > "$L/newer-local.txt"
    rm -f "$H/older-local.txt"   # (replaced, not rewritten: on a Linux host it belongs to the server's user)
    echo remote-edited-v2 > "$H/older-local.txt"; echo remote-only > "$H/remote-only.txt"; chmod 666 "$H"/*.txt 2>/dev/null
    settle
    run $opts -- "sync|$L|$R|up|dry";      chk "$name: upload sync = the locally newer file only" "[ \"\$(changes)\" = 'Upload newer-local.txt;' ]"
    run $opts -- "sync|$L|$R|down|dry";    chk "$name: download sync = remotely newer + remote-only" "[ \"\$(changes)\" = 'Download older-local.txt;Download remote-only.txt;' ]"
    run $opts -- "sync|$L|$R|both|dry";    chk "$name: both directions" "[ \"\$(changes)\" = 'Download older-local.txt;Download remote-only.txt;Upload newer-local.txt;' ]"
    run $opts -- "sync|$L|$R|up|delete|dry"; chk "$name: mirror upload with delete" "[ \"\$(changes)\" = 'Delete remote remote-only.txt;Upload newer-local.txt;' ]"
    run $opts -- "sync|$L|$R|both";        chk "$name: applying 'both' converges" "[ $RC -eq 0 ] && grep -q v3-local-edited $H/newer-local.txt && grep -q remote-edited-v2 $L/older-local.txt && [ -f $L/remote-only.txt ]"
    run $opts -- "sync|$L|$R|both|dry";    chk "$name: and is in sync again" "has 'SYNC 0 change'"
    rm -f "$H/same.txt"; mkdir -p "$L/gone-dir"; echo x > "$L/gone-dir/f.txt"; mkdir -p "$L/gone-empty"; echo y > "$L/extra-local.txt"; settle
    run $opts -- "sync|$L|$R|down|delete"
    chk "$name: mirror download with delete removes local extras (file, directory with content, empty directory)" "[ $RC -eq 0 ] && [ ! -e $L/same.txt ] && [ ! -e $L/gone-dir ] && [ ! -e $L/gone-empty ] && [ ! -e $L/extra-local.txt ] && [ -f $L/newer-local.txt ] && [ -f $L/sub/in-sub.txt ]"
    echo n > "$L/sub/new-in-sub.txt"; mkdir -p "$L/sub/deeper"; echo d > "$L/sub/deeper/d.txt"
    run $opts -- "sync|$L|$R|up|dry"
    chk "$name: a change below the top directory is listed with its path" "[ \"\$(changes)\" = 'Upload sub/deeper/;Upload sub/new-in-sub.txt;' ]"
    rm -rf "$L/sub/new-in-sub.txt" "$L/sub/deeper"
    # A remote directory that cannot be read must never be taken for an empty one: mirroring it
    # "with delete" would remove every local file.
    N0="$(find "$L" | wc -l | tr -d ' ')"
    run $opts -- "sync|$L|$R-e2e-nope|down|delete" "sync|$L|$R-e2e-nope|up|delete" "sync|$L|$R|up|dry"
    chk "$name: a missing remote directory is an error in both directions; nothing is deleted or uploaded" \
        "[ $RC -eq 2 ] && [ \$(grep -c '^FAIL sync' $OUT) = 2 ] && [ \"\$(find $L | wc -l | tr -d ' ')\" = \"$N0\" ] && [ ! -e $H-e2e-nope ] && has 'SYNC 0 change'"
    run $opts -- "sync|$W/e2e-no-such-local|$R|up|delete" "sync|$W/e2e-no-such-local|$R|down" "sync|$L|$R|up|dry"
    chk "$name: a missing local directory is an error; the remote directory is left alone" \
        "[ $RC -eq 2 ] && [ \$(grep -c 'does not exist' $OUT) = 2 ] && [ ! -e $W/e2e-no-such-local ] && [ -f $H/newer-local.txt ] && has 'SYNC 0 change'"
  done
  run $SSH -- "sync|$W/sy-sftp|/root|down|delete" "ls|/config"
  chk "sftp: an unreadable remote directory is an error, the local files stay, the session keeps working" "[ $RC -eq 2 ] && has '^FAIL sync' && [ -f $W/sy-sftp/newer-local.txt ] && has '^OK   ls|'"

  echo "== sync: the app's Synchronize and checklist (offscreen)"
  GO="$W/gui.out"; export QT_QPA_PLATFORM=offscreen WINSCP_NO_AUTOLOGIN=1
  ghas() { grep -aq -- "$1" "$GO"; }
  mtime() { python3 -c "import os,sys; print(int(os.stat(sys.argv[1]).st_mtime))" "$1"; }     # (stat -f means something else on Linux)
  sg() { local set="$1"; shift; tmo 120 env WINSCP_AUTOCONNECT=127.0.0.1:2223:winscp:winscp123:sftp WINSCP_DIALOG_ACCEPT=synchronize,checklist WINSCP_DIALOG_SET="$set" "$@" \
           WINSCP_UITEST="nav|left|$L;nav|right|/config/e2e-sg;sync|left" "$APP" > "$GO" 2>&1; RC=$?; cp "$GO" "$OUT"; }
  L="$W/sg"; H="$DATA/sshhome/e2e-sg"
  tree2() {   # both sides: new on one, on the other, newer on one, on the other, equal
    rm -rf "$L" "$H"; mkdir -p "$L/sub" "$H/sub"; chmod -R 777 "$H"
    echo same > "$L/same.txt"; echo old > "$H/up.txt"; echo newer > "$L/up.txt"; echo old > "$L/down.txt"; echo newer > "$H/down.txt"
    echo l > "$L/sub/only-l.txt"; echo r > "$H/sub/only-r.txt"; cp "$L/same.txt" "$H/same.txt"
    touch -t 202601010101.01 "$L/same.txt" "$H/same.txt" "$H/up.txt" "$L/down.txt"; touch -t 202602020202.02 "$L/up.txt" "$H/down.txt" "$L/sub/only-l.txt" "$H/sub/only-r.txt"; chmod -R a+rw "$H"; sleep 1; }
  cl() { grep -a '^\[checklist\] [x-]' "$GO" | sed 's/^\[checklist\] //' | sort | tr '\n' ';'; }
  tree2; sg "" WINSCP_CHECKLIST="uncheck|up.txt"
  chk "the checklist shows the changes; what is unchecked is not done, the rest is" \
      "[ $RC -eq 0 ] && ghas 'x Upload new local file: sub/only-l.txt' && ghas '^\[checklist\] - Upload updated local file: up.txt' && [ -f $H/sub/only-l.txt ] && [ \"\$(cat $H/up.txt)\" = old ] && [ -f $H/sub/only-r.txt ] && ghas 'Files uploaded: 1 '"
  tree2; sg "" WINSCP_CHECKLIST="reverse|up.txt"
  chk "a change turned round goes the other way" "ghas 'x Download updated remote file: up.txt' && [ \"\$(cat $L/up.txt)\" = old ] && ghas 'Files downloaded: 1 '"
  tree2; sg "" WINSCP_CHECKLIST="none"; chk "nothing checked: OK does nothing" "[ \"\$(cat $H/up.txt)\" = old ] && [ ! -e $H/sub/only-l.txt ] && ! ghas 'was completed'"
  tree2; sg "" WINSCP_DIALOG_ACCEPT=synchronize; chk "the checklist cancelled: nothing is changed" "[ \"\$(cat $H/up.txt)\" = old ] && [ ! -e $H/sub/only-l.txt ] && ! ghas 'was completed'"
  tree2; sg "synchronize.both=1"
  chk "both directions: each side gets the newer and the missing files" "cmp -s $L/up.txt $H/up.txt && grep -q newer $H/up.txt && grep -q newer $L/down.txt && [ -f $L/sub/only-r.txt ] && [ -f $H/sub/only-l.txt ]"
  tree2; sg "synchronize.mirror=1;synchronize.delete=1"
  chk "mirror with delete: the server becomes like the local side, also where it was newer" "grep -q newer $H/up.txt && grep -q old $H/down.txt && [ ! -e $H/sub/only-r.txt ] && [ -f $H/sub/only-l.txt ] && ghas 'Remote files deleted: 1'"
  tree2; sg "synchronize.existingOnly=1"; chk "existing files only: nothing new is created" "grep -q newer $H/up.txt && [ ! -e $H/sub/only-l.txt ]"
  tree2; echo bigger-content > "$H/same.txt"; touch -t 202601010101.01 "$H/same.txt"; sleep 1; sg "synchronize.byTime=0;synchronize.bySize=1;synchronize.preview=0"
  chk "by size, without preview: the file of another size is transferred at once" "[ \"\$(cat $H/same.txt)\" = same ] && ! ghas '^\[checklist\]'"
  tree2; cp "$L/up.txt" "$H/up.txt"; touch -t 202512121212.12 "$H/up.txt"; sleep 1; sg "synchronize.timestamps=1"
  chk "timestamps only: the time is corrected, no contents are sent, nothing is created" "[ \$(mtime $H/up.txt) = \$(mtime $L/up.txt) ] && grep -q newer $H/down.txt && [ ! -e $H/sub/only-l.txt ]"
  # files that were only moved (WinSCP: Find Move Candidate, Move). They stay the same file: the inode says that nothing was transferred
  ino() { ls -di "$1" 2>/dev/null | awk '{print $1}'; }
  fresh() { until_true 15 "docker exec freescp-e2e-sshd cat /config/e2e-sg/$1 2>/dev/null | cmp -s - $H/$1 && docker exec freescp-e2e-sshd test -f /config/e2e-sg/$2"; }      # the server sees them
  moved() {   # sub/a.bin -> a.bin, old.txt -> new.txt, and two of three files into a new directory; on the other side all is as before
    rm -rf "$L" "$H"; mkdir -p "$L/sub" "$H/sub"; chmod 777 "$H" "$H/sub"; head -c 5000 /dev/urandom > "$L/a.bin"; echo renamed > "$L/new.txt"; mkdir "$L/dir"; echo 11 > "$L/dir/p1"; echo 222 > "$L/dir/p2"; echo 3333 > "$L/dir/p3"
    cp "$L/a.bin" "$H/sub/a.bin"; cp "$L/new.txt" "$H/old.txt"; cp "$L/dir/p1" "$L/dir/p2" "$H/"; chmod -R a+rwX "$H"; fresh sub/a.bin p2; }
  D="synchronize.delete=1"
  moved; I1=$(ino "$H/sub/a.bin"); I2=$(ino "$H/old.txt")
  sg "$D" WINSCP_CHECKLIST="select|a.bin;select|a.bin|new.txt;find;find;select|a.bin|sub/a.bin;move;select|new.txt|old.txt;move"
  chk "found: the same file in another directory, and one with another name; only pairs can be moved" "ghas 'candidates <a.bin , sub/a.bin> move=1' && ghas 'candidates <new.txt , old.txt> move=1' && [ \$(grep -c '^.checklist. move=0' $GO) = 2 ] && [ \$(grep -c '^.checklist. move=1' $GO) = 2 ]"
  chk "moved on the server, not deleted and sent again; what is left is done as usual" "[ \$(ino $H/a.bin) = $I1 ] && [ \$(ino $H/new.txt) = $I2 ] && [ ! -e $H/sub/a.bin ] && [ ! -e $H/old.txt ] && cmp -s $L/a.bin $H/a.bin && ! ghas '^.checklist. . .*: a.bin' && [ -f $H/dir/p3 ]"
  moved; I1=$(ino "$H/p1"); sg "$D" WINSCP_CHECKLIST="select|dir|p1|p2;move"
  chk "several files into a new directory, which is then completed" "ghas '^.checklist. move=1' && diff -r $L $H && [ ! -e $H/p1 ] && ghas 'x Upload new local file: dir\$' && ! ghas 'Delete obsolete remote file: p1'"
  moved; I1=$(ino "$H/sub/a.bin"); sg "$D" WINSCP_DIALOG_ACCEPT=synchronize WINSCP_CHECKLIST="select|a.bin|sub/a.bin;move"; chk "it happens at once, also if the list is then cancelled" "[ \$(ino $H/a.bin) = $I1 ] && [ -f $H/old.txt ] && [ ! -e $H/dir ]"
  # the other direction: the files of this computer move
  other() { moved; mv "$L" "$L.x"; mkdir "$L"; cp -R "$H/." "$L/"; rm -rf "$H"; mkdir "$H"; cp -R "$L.x/." "$H/"; chmod -R a+rwX "$H"; rm -rf "$L.x"; fresh a.bin dir/p3; }
  other; I1=$(ino "$L/sub/a.bin"); sg "$D;synchronize.local=1" WINSCP_CHECKLIST="find;move;select|dir|p1|p2;move"
  chk "on this computer, too" "ghas 'candidates <a.bin , sub/a.bin> move=1' && [ \$(ino $L/a.bin) = $I1 ] && diff -r $L $H"
  # something is there now that was not when the directories were compared: it stays, and so does the file
  moved; sg "$D" WINSCP_DIALOG_ACCEPT=synchronize WINSCP_CHECKLIST="select|a.bin|sub/a.bin;run|echo mine > '$H/a.bin';move;move"
  chk "nothing is overwritten on the server" "ghas 'already exists' && [ \"\$(cat $H/a.bin)\" = mine ] && cmp -s $L/a.bin $H/sub/a.bin"
  other; sg "$D;synchronize.local=1" WINSCP_DIALOG_ACCEPT=synchronize WINSCP_CHECKLIST="select|a.bin|sub/a.bin;run|echo mine > '$L/a.bin';move"
  chk "nor on this computer; it is still in the list" "ghas 'already exists' && [ \"\$(cat $L/a.bin)\" = mine ] && cmp -s $H/a.bin $L/sub/a.bin && ghas '^.checklist. x .*: sub/a.bin'"
  # Tools > Calculate
  sizes() { rm -rf "$L" "$H"; mkdir -p "$L/up/in" "$L/up2" "$H/gone/in" "$H/shut/in"; head -c 3000 /dev/zero > "$L/up/a"; head -c 5000 /dev/zero > "$L/up/in/b"; head -c 700 /dev/zero > "$L/up2/c"
    echo f > "$L/file"; head -c 9000 /dev/zero > "$H/gone/in/d"; echo x > "$H/shut/x"; chmod -R a+rwX "$H"; fresh gone/in/d shut/x; }
  sizes; sg "synchronize.delete=1" WINSCP_DIALOG_ACCEPT=synchronize WINSCP_CHECKLIST="select|up;size;sizeall"
  chk "Calculate: the size of the selected directory, then of all, on both sides; it counts in the total" \
      "[ \"\$(grep -a '^.checklist. size' $GO | sed 's/.*size //' | head -4 | sort | tr '\n' ';')\" = 'gone local=<> remote=<>;shut local=<> remote=<>;up local=<8 KB> remote=<>;up2 local=<> remote=<>;' ] && ghas 'size gone local=<> remote=<9 KB>' && ghas 'size up2 local=<1 KB>' && ghas 'total 5 of 5 (8.50 KB)' && [ -d $H/gone ] && [ ! -e $H/up ]"
  sizes; chmod 000 "$H/shut/in"; sg "synchronize.delete=1" WINSCP_DIALOG_ACCEPT=synchronize WINSCP_CHECKLIST="run|rm -r '$L/up';sizeall"; chmod 755 "$H/shut/in"
  chk "...one that is gone, or cannot be read completely, has none, and it is said; the others have theirs" "ghas 'dialog. Synchronize: shut' && ghas '^up\$' && ghas 'size up local=<> ' && ghas 'size shut local=<> remote=<>' && ghas 'size gone local=<> remote=<9 KB>' && ghas 'size up2 local=<1 KB>'"
  # Commands: for pairs. Two files with one name, and one with a name for a shell
  EV="q\$(touch pwned)' x.txt"
  pairs() { rm -rf "$L" "$H" "$W/pairs"; mkdir -p "$L/sub" "$H/sub"; for f in same.txt sub/same.txt "$EV"; do echo "remote $f" > "$H/$f"; echo "local $f" > "$L/$f"; done; echo n > "$L/new.txt"
    find "$H" -type f -exec touch -t 202601010101 {} +; chmod -R a+rwX "$H"; fresh sub/same.txt same.txt; }
  defaults delete "$DOM" >/dev/null 2>&1; rm -rf "$HOME/.config/$ORG" 2>/dev/null
  tmo 60 env WINSCP_UITEST="customadd|Pair|local|cat \"!^!\" ! >> $W/pairs && echo merged >> !;customadd|Names|local,remotefiles|echo !^! ! >> $W/pairs;customadd|One|local|cat !" "$APP" > /dev/null 2>&1
  if [ "$(tmo 60 env WINSCP_UITEST="customadd|Probe|local,copy|echo ok;custom|left|Probe" "$APP" 2>&1 | grep -c 'fork failure')" != 0 ]; then skip "commands of the checklist (this emulator cannot start processes the way Qt does)"; else
  pairs; sg "" WINSCP_DIALOG_ACCEPT=synchronize WINSCP_CHECKLIST="commands;select|sub/same.txt|$EV;commands;command|Pair;select|new.txt;commands;select|sub/same.txt|new.txt;commands;command|Pair"
  chk "Commands: those for a pair of files, and only on files that are on both sides" "[ \"\$(grep -ao 'commands=.*' $GO | tr '\n' ';')\" = 'commands=off <Pair , Names>;commands=on <Pair , Names>;commands=off <Pair , Names>;commands=off <Pair , Names>;' ]"
  chk "each pair is the right one - not another file of that name -, whatever its name; a copy that was changed goes back to its place" \
      "[ \"\$(sort $W/pairs)\" = \"\$(printf '%s\n' \"local \$EV\" 'local sub/same.txt' \"remote \$EV\" 'remote sub/same.txt' | sort)\" ] && grep -q merged $H/sub/same.txt && grep -q merged \"\$H/\$EV\" && ! grep -q merged $H/same.txt && [ -z \"\$(find $L $H -name 'pwned*')\" ] && [ ! -e pwned ]"
  pairs; sg "" WINSCP_DIALOG_ACCEPT=synchronize WINSCP_CHECKLIST="select|sub/same.txt;command|Names;run|rm '$H/same.txt';select|same.txt;command|Pair"
  chk "the path of the remote file instead of a copy; one that is gone is an error, and the command does not run" "[ \"\$(cat $W/pairs)\" = '$L/sub/same.txt /config/e2e-sg/sub/same.txt' ] && ghas 'dialog. Pair: '"
  fi
  tree2; rm -rf "$H"; mkdir "$H"; chmod 777 "$H"; cp -Rp "$L/." "$H/"; sleep 1; sg ""; chk "no differences: said so" "ghas 'already synchronized'"
  rm -rf "$L" "$H"; unset QT_QPA_PLATFORM WINSCP_NO_AUTOLOGIN
fi

#==============================================================================================
if want script; then
  # parts: protocols commands keygen hostkey sites transfer terminal
  X="$W/script"; rm -rf "$X"; mkdir -p "$X"; export QT_QPA_PLATFORM=offscreen WINSCP_NO_AUTOLOGIN=1
  U="sftp://winscp:winscp123@127.0.0.1:2223"; P21="$(echo "$FTP" | sed 's/^port=\([0-9]*\).*/\1/')"
  # without a screen, as on a server or from cron
  SC() { ( cd "$X" && tmo "${TMO:-60}" env -u QT_QPA_PLATFORM -u DISPLAY -u WAYLAND_DISPLAY WINSCP_SETTINGS_ORG="$ORG" "$APP" "$@" ) > "$OUT" 2>"$X/err" < "${IN:-/dev/null}"; RC=$?; }
  gui() { tmo 120 env "$@" "$APP" > "$W/gui.out" 2>&1; }
  [ -s "$WINSCP_INI" ] || SC -command "open $U -hostkey=acceptnew" exit

  if part protocols; then
  echo "== script: every protocol, from the first command to the exit code"
  cd "$X"; printf 'hello\n' > "a b.txt"; head -c 300000 /dev/urandom > big.bin; mkdir -p d/sub; echo x > d/sub/x.txt; echo y > d/y.txt; cd - >/dev/null
  while IFS='|' read -r n u base dir; do
    settle; rm -rf "$dir/e2e-script"; mkdir -p "$X/dl-$n/all"
    SC -log="$n.log" -xmllog="$n.xml" -command "open $u" "cd $base" "mkdir e2e-script" "cd e2e-script" 'put "a b.txt" big.bin ./' "put d" "stat big.bin" "mv big.bin big2.bin" "get big2.bin dl-$n/" \
       "synchronize local dl-$n/all" "ls d/sub" 'rm *.txt' "synchronize remote -delete -criteria=size d d" "cd .." "pwd" "rmdir e2e-script" exit
    chk "$n: upload, rename, download, synchronize, delete" "[ $RC -eq 0 ] && cmp -s $X/big.bin $X/dl-$n/big2.bin && diff -r $X/d $X/dl-$n/all/d && [ -f '$X/dl-$n/all/a b.txt' ]"
    chk "$n: cd .. leads to where it came from, and the directory is deleted there" "grep -qx '$base' $OUT && ! has 'Error' && until_true 5 '[ ! -e $dir/e2e-script ]'"
    chk "$n: no password in the logs, which are the user's alone" "[ -s $X/$n.log ] && grep -q '</session>' $X/$n.xml && ! grep -qE 'winscp123|minioadmin123' $X/$n.log $X/$n.xml $OUT && [ \$(perm $X/$n.log) = 600 ]"
  done <<K
sftp|$U/|/config|$DATA/sshhome
scp|scp://winscp:winscp123@127.0.0.1:2223/|/config|$DATA/sshhome
ftp|ftp://winscp:winscp123@127.0.0.1:$P21/|/home/winscp|$DATA/ftphome
dav|dav://winscp:winscp123@127.0.0.1:8087/|/|$DATA/davdata/data
s3|s3://minioadmin:minioadmin123@127.0.0.1:9101/ -rawsettings S3UrlStyle=1 Ftps=0|/testbucket|$DATA/s3data/testbucket
K
  fi

  if part commands; then
  echo "== script: files, parameters, errors, standard input and output"
  H="$DATA/sshhome"; settle; rm -rf "$H"/sct-*; mkdir -p "$H/sct-c"; chmod 777 "$H/sct-c"
  printf '# a remark\nopen %s\ncd sct-c\necho [%%1%%] [%%2%%] %%TIMESTAMP#yyyy%%\ncall echo from the shell\nexit\n' "$U" > "$X/s.txt"
  SC -script=s.txt -parameter // one "two words"; chk "a script from a file, with parameters and the time" "[ $RC -eq 0 ] && has '^\[one\] \[two words\] $(date +%Y)' && has '^from the shell'"
  SC /script=s.txt /parameter // one two; chk "...with WinSCP's own way to write switches" "[ $RC -eq 0 ] && has '^\[one\] \[two\]'"
  BACKUP=day1 SC -command 'echo [%BACKUP%] [%NOSUCHTHING%]' exit; chk "environment variables; what is none stays as it is" "has '^\[day1\] \[%NOSUCHTHING%\]'"
  SC -command 'echo [%1%] [%2%]' exit -parameter // /output /Log=ABC; chk "parameters that look like switches stay what they are" "has '^\[/output\] \[/Log=ABC\]'"
  head -c 30000000 /dev/zero > "$DATA/ftphome/sct-big"; ( cd "$X"; env -u QT_QPA_PLATFORM WINSCP_SETTINGS_ORG="$ORG" perl -e 'alarm 40; exec @ARGV' "$APP" -stdout "ftp://winscp:winscp123@127.0.0.1:$P21" -command "get /home/winscp/sct-big -" exit 2>"$X/err" </dev/null; echo $? > "$X/rc" ) | head -c 10 > /dev/null
  rm -f "$DATA/ftphome/sct-big"; chk "FTP to a program that stops reading: an error, no crash" "[ \"\$(cat $X/rc)\" = 1 ] && grep -q 'standard output' $X/err && ! grep -q 'uncaught' $X/err"
  SC "$U" -command "cd sct-c" "mkdir one" "bogus" "mkdir two" exit
  chk "a batch ends with the first error, and says so with its exit code" "[ $RC -eq 1 ] && has bogus && until_true 5 '[ -d $H/sct-c/one ]' && [ ! -e $H/sct-c/two ]"
  SC "$U" -command "option batch continue" "cd sct-c" "cd nowhere" "pwd" "cd nowhere" "pwd" "mkdir two" exit
  chk "...or goes on, if it is to; a directory that is not there is not there the second time, either" "[ $RC -eq 1 ] && [ \$(grep -c 'changing directory' $OUT) = 2 ] && [ \$(grep -cx /config/sct-c $OUT) = 5 ] && until_true 5 '[ -d $H/sct-c/two ]'"
  echo content > "$X/in"; IN="$X/in" SC -stdin -command "open $U" "put - sct-c/piped" exit; chk "a file from the standard input" "[ $RC -eq 0 ] && until_true 5 'cmp -s $X/in $H/sct-c/piped'"
  SC -stdout -command "open $U" "get sct-c/piped -" exit; chk "...and to the standard output, where nothing else is" "[ $RC -eq 0 ] && cmp -s $OUT $X/in && grep -q 'Session started' $X/err"
  SC "ftp://winscp:winscp123@127.0.0.1:$P21" -stdout -command "put in /home/winscp/sct-out" "get /home/winscp/sct-out -" "rm /home/winscp/sct-out" exit; chk "...also with FTP" "[ $RC -eq 0 ] && cmp -s $OUT $X/in"
  mkdir -p "$X/sy/n"; echo 1 > "$X/sy/f"; echo 2 > "$X/sy/n/g"; echo old > "$H/sct-c/one/extra" 2>/dev/null || docker exec freescp-e2e-sshd sh -c 'echo old > /config/sct-c/one/extra'
  settle; SC "$U" -command "synchronize remote -preview -delete sy sct-c/one" exit; chk "synchronize -preview names everything and does nothing" "[ $RC -eq 0 ] && has extra && has '/f' && [ ! -e $H/sct-c/one/f ] && [ -e $H/sct-c/one/extra ]"
  SC "$U" -command "synchronize remote -delete sy sct-c/one" exit; settle; chk "...without it: does it" "[ $RC -eq 0 ] && diff -r $X/sy $H/sct-c/one"
  SC "$U" -command "ls sct-c/*.none" "get sct-c/none*" exit; chk "nothing that matches is no error" "[ $RC -eq 0 ] && [ \$(grep -c 'No file matching' $OUT) = 2 ]"
  SC "$U" -command "option failonnomatch on" "get sct-c/none*" exit; chk "...unless it is to be one" "[ $RC -eq 1 ]"
  SC -command "open sftp://winscp:wrong@127.0.0.1:2223" exit; chk "a wrong password ends at once, and is not shown" "[ $RC -eq 1 ] && ! has ':wrong@'"
  printf 'lls /etc/host*\nhelp put\nexit' > "$X/in"; IN="$X/in" SC -console; chk "commands from a pipe; the last line needs no end; the helps are there" "[ $RC -eq 0 ] && has 'hosts' && has 'Uploads one or more' && ! has 'str#'"
  SC -help; chk "-help" "[ $RC -eq 0 ] && has '-script=' && ! has 'str#\|winscp.com\|%APP%'"; SC -info; chk "-info" "[ $RC -eq 0 ] && has 'chacha20\|aes256' && has TLS_"
  SC "$U" -command "put in /config/sct-c/x y z/"; chk "(a command line that makes no sense is an error)" "[ $RC -eq 1 ]"
  mkdir -p "$X/odd" "$X/odd2"; echo 1 > "$X/odd/a:b<c>.txt"; echo 2 > "$X/odd/c%3Ad.txt"; SC "$U" -command "mkdir sct-c/odd" "put odd/*.txt sct-c/odd/" "get sct-c/odd/* odd2/" exit
  chk "names stay as they are, with characters that only Windows does not allow" "[ $RC -eq 0 ] && diff -r $X/odd $X/odd2 && [ -f \"$H/sct-c/odd/a:b<c>.txt\" ] && [ -f $H/sct-c/odd/c%3Ad.txt ]"
  cp "$K/k_plain" "$X/id"; cp "$K/k_plain.pub" "$X/id.pub"; chmod 600 "$X/id"
  SC "sftp://winscp@127.0.0.1:2223" -privatekey="$K/k_plain" -command pwd exit; chk "a private key of OpenSSH" "[ $RC -eq 0 ] && has '^/config' && ! ls -A $FREESCP_LOG_DIR | grep -q '^\.key-'"
  HOME="$X" SC -command "open sftp://winscp@127.0.0.1:2223 -privatekey=~/id" pwd exit; chk "...named from the home directory, in quotes" "[ $RC -eq 0 ] && has '^/config'"
  SC "sftp://winscp@127.0.0.1:2223" -privatekey="$K/k_enc" -passphrase=keypass -command pwd exit; chk "...with a passphrase" "[ $RC -eq 0 ] && has '^/config' && ! ls -A $FREESCP_LOG_DIR | grep -q '^\.key-'"
  rm -rf "$H"/sct-*
  fi

  if part keygen; then
  echo "== script: converting keys, and the fingerprints of a server"
  U0="sftp://winscp@127.0.0.1:2223"; PX="$(echo "$FTP" | sed 's/^port=\([0-9]*\).*/\1/')"
  ( umask 022; SC -keygen "$K/k_plain" -output=plain.ppk -comment="a comment"; exit $RC ); RC=$?; chk "an OpenSSH key as .ppk, for the user alone" "[ $RC -eq 0 ] && grep -q '^PuTTY-User-Key-File' $X/plain.ppk && grep -qx 'Comment: a comment' $X/plain.ppk && [ \$(perm $X/plain.ppk) = 600 ]"
  SC "$U0" -privatekey=plain.ppk -command pwd exit; chk "...it opens the server" "[ $RC -eq 0 ] && has '^/config'"
  SC -keygen "$K/k_enc" -output=enc.ppk -passphrase=keypass; chk "an encrypted one stays encrypted" "[ $RC -eq 0 ] && grep -q '^Encryption: aes' $X/enc.ppk && ! has keypass"
  cp "$X/enc.ppk" "$X/was.ppk"; SC -keygen enc.ppk -passphrase=wrong -changepassphrase=new; chk "the wrong passphrase: refused, the file stays as it is" "[ $RC -eq 1 ] && cmp -s $X/enc.ppk $X/was.ppk"
  SC -keygen enc.ppk -passphrase=keypass -changepassphrase=new; SC "$U0" -privatekey=enc.ppk -passphrase=new -command pwd exit; chk "another passphrase" "[ $RC -eq 0 ] && has '^/config'"
  SC -keygen "$K/k_plain.pub" -output=x.ppk; chk "a public key is none" "[ $RC -eq 1 ] && [ ! -e $X/x.ppk ]"
  FP="$(ssh-keyscan -t ed25519 -p 2223 127.0.0.1 2>/dev/null | ssh-keygen -lf - | sed 's/.*SHA256:\([^ ]*\).*/\1/')"
  WINSCP_INI="$X/scan.ini" SC -fingerprintscan "$U0"; chk "the fingerprint of an SSH server, as ssh-keyscan has it; nothing is accepted by looking" "[ $RC -eq 0 ] && [ -n '$FP' ] && has 'SHA-256: .*$FP' && ! grep -aqs 127.0.0.1 $X/scan.ini"
  SC -fingerprintscan "ftp://winscp@127.0.0.1:$PX"; chk "...of one without encryption: there is none" "[ $RC -eq 1 ]"
  fi

  if part hostkey; then
  echo "== script: a server that is not known"
  H="$DATA/sshhome"; rm -rf "$H/sct-unknown"
  TMO=30; WINSCP_INI="$X/new.ini" SC -command "open $U" "mkdir sct-unknown" exit; chk "an unknown host key is refused when nobody is there" "[ $RC -eq 1 ] && has 'hostkey' && [ ! -e $H/sct-unknown ] && ! grep -aq 127.0.0.1 $X/new.ini 2>/dev/null"
  FP="$(grep -a -o 'ssh-[a-z0-9]* [0-9]* [A-Za-z0-9+/=]*' "$OUT" | head -1)"
  WINSCP_INI="$X/new.ini" SC -ini=nul -command "open $U -hostkey=\"$FP\"" pwd exit; chk "...accepted by its fingerprint ($FP), and with -ini=nul nothing is stored" "[ -n \"$FP\" ] && [ $RC -eq 0 ] && has '^/config' && ! grep -aq 127.0.0.1 $X/new.ini 2>/dev/null"
  WINSCP_INI="$X/new.ini" SC -command "open $U -hostkey=\"ssh-ed25519 255 AAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAA\"" exit; chk "...another fingerprint: refused" "[ $RC -eq 1 ] && ! has 'Session started'"; TMO=
  fi

  if part transfer; then
  echo "== script: the transfer settings of Preferences"
  defaults delete "$DOM" >/dev/null 2>&1; rm -rf "$HOME/.config/$ORG" 2>/dev/null; export FREESCP_KEYCHAIN=off
  TB="${DATA:?}/sshhome/e2e-sctr"; rm -rf "${TB:?}" "${X:?}/t"; mkdir -p "$TB" "$X/t"; for f in a.txt b.log .hid; do echo $f > "$X/t/$f"; done; settle; WARN='different from factory defaults'
  # (a new directory each time: what is deleted here the server may still see for a second)
  TN=0; fresh() { TN=$((TN+1)); TH="$TB/$TN"; TR=/config/e2e-sctr/$TN; mkdir "$TH"; chmod 777 "$TH"; }
  send() { fresh; SC "$@" -command "open $U" "lcd $X/t" "put $PUT $TR/" exit; }; PUT="a.txt"
  send; chk "the factory's: nothing is said" "[ $RC -eq 0 ] && ! has '$WARN' && [ -f $TH/a.txt ]"
  gui WINSCP_UITEST="setxfer|case=upper|rights=600|mask=^ *.log"
  PUT="a.txt b.log"; send; chk "those of Preferences are used, and it is said" "[ $RC -eq 0 ] && has '$WARN' && [ -f $TH/A.TXT ] && [ ! -e $TH/B.LOG ] && [ ! -e $TH/b.log ] && ls -l $TH/A.TXT | grep -q '^-rw-------'"
  fresh; SC -ini=nul -command "open $U -hostkey=*" "lcd $X/t" "put $PUT $TR/" exit; chk "-ini=nul: the factory's" "[ $RC -eq 0 ] && ! has '$WARN' && [ -f $TH/a.txt ] && [ -f $TH/b.log ]"
  fresh; SC -command "open $U" "lcd $X/t" "put -filemask=*.log -permissions=644 b.log $TR/" exit; chk "a switch of the command counts more" "[ $RC -eq 0 ] && [ -f $TH/B.LOG ] && ls -l $TH/B.LOG | grep -q '^-rw-r--r--'"
  gui WINSCP_UITEST="setxfer|defaults=1|hidden=exclude"; fresh; echo h > "$TH/.hid"; echo v > "$TH/v.txt"; chmod 666 "$TH"/.hid "$TH"/v.txt
  for P in sftp scp; do rm -rf "${X:?}/back"; mkdir "$X/back"; SC -command "open ${U/sftp:/$P:}" "lcd $X/back" "get $TR/* ./" exit; chk "$P: without hidden files" "[ $RC -eq 0 ] && [ -f $X/back/v.txt ] && [ ! -e $X/back/.hid ]"; done
  rm -rf "${TB:?}" "${X:?}/t" "${X:?}/back"; defaults delete "$DOM" >/dev/null 2>&1; rm -rf "$HOME/.config/$ORG" 2>/dev/null; unset FREESCP_KEYCHAIN
  fi

  if part sites; then
  echo "== script: the saved sites"
  defaults delete "$DOM" >/dev/null 2>&1; rm -rf "$HOME/.config/$ORG" 2>/dev/null; export FREESCP_KEYCHAIN=off
  gui WINSCP_UITEST="savesite|Work/web|127.0.0.1:2223:winscp:winscp123||||/config/.ssh;savesite|k|127.0.0.1:2223:winscp:keypass|||$K/k_enc;savesite|bad|127.0.0.1:2223:winscp:nope;savesite|c|remote:0:::||||||rclone;savesite|f|127.0.0.1:$P21:winscp:winscp123||||||ftp"
  SC Work/web -log=site.log -command pwd exit; chk "a site with its password and its directory" "[ $RC -eq 0 ] && has '^/config/.ssh' && ! grep -q winscp123 $X/site.log"
  SC -command "open k" pwd exit; chk "...with a key and its passphrase" "[ $RC -eq 0 ] && has '^/config'"
  SC -command "open f" pwd close "open Work/web" session exit; chk "...one after the other, of another protocol" "[ $RC -eq 0 ] && has '/home/winscp'"
  SC -command "open c" exit; chk "a cloud storage: refused, and said" "[ $RC -eq 1 ] && has 'cannot be used in scripts'"
  SC -command "open nosuchsite" exit; chk "a name that is none" "[ $RC -eq 1 ]"
  TMO=30 SC Work/web -username=somebody -command pwd exit; chk "another user does not get this site's password" "[ $RC -eq 1 ] && ! has 'pre-entered password\|stored password'"
  SC -ini=nul -command "open Work/web" exit; chk "-ini=nul: no saved sites" "[ $RC -eq 1 ]"
  # names that begin with the name of another site, or differ in case only; a site that encrypts; "//"
  EK="$(printf 'ab%.0s' $(seq 32))"; mkdir -p "$DATA/sshhome/sct-work/web"; chmod -R 777 "$DATA/sshhome/sct-work"
  gui WINSCP_UITEST="savesite|Work|127.0.0.1:2223:winscp:winscp123||||/config/sct-work;savesite|dup|127.0.0.1:2223:winscp:winscp123;savesite|DUP|127.0.0.1:2223:winscp:winscp123;savesite|enc|127.0.0.1:2223:winscp:winscp123||||/config/sct-work;siteopts|enc|encryptFiles=1|encryptKey=$EK"
  SC -command "open \"Work/web\"" pwd exit; chk "the site Work/web, not the directory /web of the site Work" "[ $RC -eq 0 ] && has '^/config/.ssh'"
  SC -command "open Work" pwd exit; chk "...which is the name of a folder, too: not opened, as with WinSCP" "[ $RC -eq 1 ] && has 'Cannot open site folder' && ! has 'Session started'"
  SC -command "open DUP" pwd exit; chk "two names that differ only in case: neither is opened" "[ $RC -eq 1 ] && has 'differ only in upper and lower case' && ! has 'Session started'"
  SC enc -command "put in2.txt" exit >/dev/null; echo "plain text" > "$X/enc.txt"; SC enc -command "put enc.txt" "get enc.txt enc.back" exit
  chk "a site that encrypts files: they go up encrypted, and come back" "[ $RC -eq 0 ] && cmp -s $X/enc.txt $X/enc.back && ! grep -rqs 'plain text' $DATA/sshhome/sct-work && ls $DATA/sshhome/sct-work | grep -q 'aesctr.enc'"
  rm -rf "$DATA/sshhome/sct-work"
  # many sites at once: what is set is stored, and nothing else of a site changes, above all not its password
  opts() { gui WINSCP_UITEST="siteopts|$1"; cat "$W/gui.out" >> "$OUT"; }
  SC -batchsettings "Work/*" SendBuf=0 Compression=1 PingIntervalSecs=45 PingType=1; chk "-batchsettings: the sites of a mask, and how many" "[ $RC -eq 0 ] && has '^Work/web . Changed' && has 'Found 1 sites, Changed 1 sites' && ! has '^Work '"
  SC -batchsettings "Work/*" Compression=1; chk "...once more: nothing to change" "[ $RC -eq 0 ] && has '^Work/web . Not changed' && has 'Changed 0 sites'"
  opts Work/web; chk "...stored with the site" "has 'compression=' && grep -aq 'bufferOpt=false' $OUT"
  SC -batchsettings "Work/web" RemoteDirectory=/tmp; SC Work/web -command pwd exit; chk "...and it connects, with its password, to where the change says" "[ $RC -eq 0 ] && has '^/tmp'"
  SC -batchsettings "k" LocalDirectory=/tmp; SC -command "open k" pwd exit; chk "a site with a key and its passphrase has both afterwards" "[ $RC -eq 0 ] && has '^/config'"
  SC -batchsettings "*" Compression=1; chk "every site, also those that encrypt or have a key" "[ $RC -eq 0 ] && has '^enc . Changed' && has '^k . Changed' && has 'Found 9 sites'"
  mkdir -p "$DATA/sshhome/sct-work"; chmod 777 "$DATA/sshhome/sct-work"; echo "plain text" > "$X/enc2.txt"; SC enc -command "put enc2.txt" "get enc2.txt enc2.back" exit
  chk "a site that encrypts still has its key" "[ $RC -eq 0 ] && cmp -s $X/enc2.txt $X/enc2.back && ls $DATA/sshhome/sct-work | grep -q 'aesctr.enc'"; rm -rf "$DATA/sshhome/sct-work"
  # what is switched off stays stored, and nothing is changed that was not asked for
  SC -batchsettings "bad" ProxyHost=px.corp ProxyPort=1080 TunnelHostName=tun.corp TunnelPortNumber=2200 TunnelUserName=me Note=hello Color=255; places() { gui WINSCP_UITEST="siteplaces|$1"; cat "$W/gui.out" >> "$OUT"; }
  SC -batchsettings "bad" ProxyMethod=2 Tunnel=1; places bad; chk "a proxy and a tunnel that were switched off are the stored ones when they are switched on" "has '^.siteplaces. proxy=2 px.corp:1080 tunnel=1 me@tun.corp:2200'"
  SC -batchsettings "bad" ProxyMethod=0 Tunnel=0; places bad; chk "...and kept when they are switched off again" "has '^.siteplaces. proxy=0 px.corp:1080 tunnel=0 me@tun.corp:2200'"
  SC -batchsettings "bad" Note=hello Color=255; chk "what it is already: not changed" "has 'Changed 0 sites'"
  SC -batchsettings "bad" Note= Color=0; chk "a setting can be emptied" "has 'Changed 1 sites'"; SC -batchsettings "bad" Note= Color=0; chk "...for good" "has 'Changed 0 sites'"
  SC -batchsettings "k*" PublicKeyFile=; chk "the passphrase of a key does not become a password: refused, the others go on" "[ $RC -eq 1 ] && has 'passphrase of its key' && has 'Changed 0 sites'"
  SC -batchsettings "k" FSProtocol=5; SC -command "open k" pwd exit; chk "...nor by changing the protocol; the site works as before" "[ $RC -eq 0 ] && has '^/config'"
  gui WINSCP_UITEST="savesite|old|127.0.0.1:443:winscp:winscp123||||||dav"
  if [ "$(uname)" = Darwin ]; then defaults delete "$DOM" sites.old.tls; else sed -i 's/^old\\tls=.*$//' "$HOME/.config/$ORG/WinSCP.conf"; fi
  places old; WAS="$(grep -a '^.sitetls' "$W/gui.out")"; SC -batchsettings "old" PortNumber=8443; places old
  chk "a site of an old version, which is encrypted because of its port, stays so with another port" "[ \"$WAS\" = '[sitetls] 1 port=443' ] && has '^.sitetls. 1 port=8443'"; gui WINSCP_UITEST="deletesite|old"
  for BAD in "Password=x" "TunnelPasswordPlain=x" "EncryptKey=00" "FtpAccount=x"; do SC -batchsettings "*" Compression=0 "$BAD"; chk "a secret (${BAD%%=*}) is refused, and no site is changed" "[ $RC -eq 1 ] && grep -q 'cannot be changed this way' $X/err && ! has 'hanged'"; done
  SC -batchsettings "*" nonsense; R1=$RC; SC -batchsettings "*"; R2=$RC; SC -batchsettings; R3=$RC; SC -ini=nul -batchsettings "*" Compression=1; chk "without a value, settings or a mask, or with -ini: an error" "[ $R1$R2$R3$RC = 1111 ]"
  SC -batchsettings "nosuch*" Compression=1; chk "a mask that matches nothing" "[ $RC -eq 0 ] && has 'Found 0 sites'"
  gui WINSCP_UITEST="master|set|m1"
  SC -batchsettings "Work/web" RemoteDirectory=/config/.ssh; chk "with a master password: it is not needed for this" "[ $RC -eq 0 ] && has 'Changed 1 sites' && [ ! -s $X/err ]"
  WINSCP_MASTER_PASSWORD=m1 SC Work/web -command pwd exit; chk "protected by the master password, which comes from the environment" "[ $RC -eq 0 ] && has '^/config/.ssh'"
  TMO=30 SC Work/web -command pwd exit; chk "...that nobody gives: said, and no login" "[ $RC -eq 1 ] && grep -q 'aster password is needed' $X/err"
  SC -command "echo fine" exit; chk "...and is not asked for when no site is opened" "[ $RC -eq 0 ] && [ ! -s $X/err ]"
  tmo 60 env -u QT_QPA_PLATFORM WINSCP_SETTINGS_ORG="$ORG" python3 "$(dirname "$0")/e2e/scriptpty.py" master Work/web "$X" "$DATA/sshhome" "$APP" > "$OUT" 2>&1; chk "...typed at the terminal, after a wrong one; it is not shown" "has '^OK master'"
  defaults delete "$DOM" >/dev/null 2>&1; rm -rf "$HOME/.config/$ORG" 2>/dev/null; unset FREESCP_KEYCHAIN
  fi

  if part terminal; then
  echo "== script: at a terminal"
  H="$DATA/sshhome"; settle; rm -rf "$H"/sct-*; mkdir -p "$H/sct-int" "$H/sct-keep"; printf old > "$H/sct-int/ow"; chmod -R 777 "$H"/sct-*
  tty() { local c="$1" u="$2"; shift 2; tmo 90 env -u QT_QPA_PLATFORM WINSCP_SETTINGS_ORG="$ORG" "$@" python3 "$(dirname "$0")/e2e/scriptpty.py" "$c" "$u" "$X" "$H" "$APP" > "$OUT" 2>&1; }
  tty typed "$U" WINSCP_INI="$X/typed.ini"; chk "commands typed: a host key accepted, the password not shown, a mistake, an empty line" "has '^OK typed'"
  tty passphrase "sftp://winscp@127.0.0.1:2223 -privatekey=$K/k_enc"; chk "the passphrase of a key, not shown" "has '^OK passphrase'"
  tty overwrite "$U"; chk "the question when a file exists: No" "has '^OK overwrite'"
  tty interrupt "$U"; chk "Ctrl+C in a transfer" "has '^OK interrupt' && [ ! -e $H/sct-int/big ]"
  tty keep "$U"; chk "keepuptodate: new, in a new directory, changed, deleted; Ctrl+C" "has '^OK keep'"
  rm -rf "$H"/sct-*
  fi
fi

if want twolocal; then
  # parts: engine disks window
  L="$W/tl/left"; R="$W/tl/right"
  LS() { tmo 40 "$C" offline=1 -- "$@" > "$OUT" 2>&1; RC=$?; }
  did() { grep -aE '^  (Copy|Delete) ' "$OUT" | sed 's/^  //' | sort | tr '\n' ';'; }
  tfresh() { chmod -R u+rwx "$W/tl" 2>/dev/null; rm -rf "$W/tl"; mkdir -p "$L/sub" "$R/sub"; }
  two() {     # new on one side, on the other, newer on one, on the other, equal
    tfresh; echo same > "$L/same"; cp "$L/same" "$R/same"; echo old > "$R/up"; echo newer > "$L/up"; echo old > "$L/down"; echo newer > "$R/down"; echo l > "$L/sub/l"; echo r > "$R/sub/r"
    touch -t 202601010101.01 "$L/same" "$R/same" "$R/up" "$L/down"; touch -t 202602020202.02 "$L/up" "$R/down" "$L/sub/l" "$R/sub/r"; }
  leftovers() { find "$W/tl" -name '.freescp-*' | wc -l | tr -d ' '; }

  if part engine; then
  echo "== twolocal: two directories of this computer"
  two; LS "lsync|$L|$R|both" "lsync|$L|$R|both|dry"
  chk "both directions: each gets the newer and the missing files, and then there is nothing left to do" "[ $RC -eq 0 ] && diff -r $L $R && grep -q newer $R/up && grep -q newer $L/down && has 'DONE right=2 left=2' && has 'LSYNC 0 change'"
  two; LS "lsync|$L|$R|right"; chk "to the right: what is newer there stays, and nothing is deleted" "[ \"\$(did)\" = 'Copy to the right: sub/l;Copy to the right: up;' ] && grep -q newer $R/down && [ -f $R/sub/r ] && [ ! -e $L/sub/r ]"
  two; LS "lsync|$L|$R|left|delete"; chk "to the left, with delete" "[ $RC -eq 0 ] && [ -f $L/sub/r ] && [ ! -e $L/sub/l ] && grep -q newer $L/down && grep -q newer $L/up && grep -q old $R/up"
  two; mkdir -p "$L/new/deep/empty"; echo n > "$L/new/deep/n"; chmod 640 "$L/new/deep/n"; ln -s same "$L/link"; ln -s nowhere "$L/broken"
  LS "lsync|$L|$R|right|mirror|delete" "lsync|$L|$R|right|mirror|delete|dry"
  chk "mirrored: also directories, empty ones, links as links, permissions" "[ $RC -eq 0 ] && has 'LSYNC 0 change' && [ -d $R/new/deep/empty ] && [ \"\$(readlink $R/link)\" = same ] && [ \"\$(readlink $R/broken)\" = nowhere ] && [ \$(python3 -c 'import os,sys; print(oct(os.stat(sys.argv[1]).st_mode)[-3:])' $R/new/deep/n) = 640 ] && grep -q old $R/down && [ ! -e $R/sub/r ]"
  two; printf 'smAe\n' > "$R/same"; touch -t 202601010101.01 "$R/same"; LS "lsync|$L|$R|right|checksum"
  chk "by checksum: also a file of the same size and time" "[ $RC -eq 0 ] && cmp -s $L/same $R/same"
  two; N0="$(find "$W/tl" | sort | md5sum 2>/dev/null || find "$W/tl" | sort | md5)"
  LS "lsync|$L|$L/sub|right|delete" "lsync|$L/sub|$L|right|delete" "lsync|$L|$L/../left|left|delete" "lsync|$L|$W/tl/none|left|delete" "lsync|$W/tl/none|$R|right|delete"
  chk "refused: a directory with itself, with one inside of it, and with one that is not there" "[ \$(grep -c '^FAIL' $OUT) = 5 ] && [ \$(grep -c 'one of them is inside the other' $OUT) = 3 ] && [ \"\$(find $W/tl | sort | md5sum 2>/dev/null || find $W/tl | sort | md5)\" = \"$N0\" ]"
  # half a copy must not take the place of a whole file: it has a new date, and would be copied back over the good one
  two; head -c 3000000 /dev/urandom > "$L/big"; echo good > "$R/big"; touch -t 202601010101.01 "$R/big"; mkdir "$L/tree"; cp "$L/big" "$L/tree/big"; echo t > "$L/tree/a"
  ( trap '' XFSZ; ulimit -f 1000; LS "lsync|$L|$R|right"; exit $RC ); RC=$?
  chk "no room for a file: said, the old one is whole, the others are copied, nothing is left lying about" "[ $RC -eq 2 ] && has 'could not be copied' && [ \"\$(cat $R/big)\" = good ] && [ ! -e $R/tree/big ] && grep -q newer $R/up && [ \$(leftovers) = 0 ]"
  LS "lsync|$L|$R|right" "lsync|$L|$R|both|dry"; chk "  ... with room again it is completed" "[ $RC -eq 0 ] && cmp -s $L/big $R/big && cmp -s $L/big $R/tree/big"
  two; rm "$L/up"; head -c 3000000 /dev/urandom > "$L/big"; echo good > "$R/big"; touch -t 202601010101.01 "$R/big"
  LS "lsync|$L|$R|right|stop=2"; chk "stopped in the middle of a file: the old one is whole" "[ \"\$(cat $R/big)\" = good ] && [ ! -e $R/sub/l ] && [ \$(leftovers) = 0 ]"
  two; mkdir "$W/tl/out" "$L/o"; echo precious > "$W/tl/out/f"; ln -s ../out "$R/o"; ln -s .. "$L/loop"; ln -s .. "$R/loop"
  LS "lsync|$L|$R|right|mirror|delete"
  chk "a link on one side only is left out, and said; what it leads to stays; the same link on both sides is no difference (nor followed for ever)" "[ $RC -eq 0 ] && [ \"\$(cat $W/tl/out/f)\" = precious ] && [ \$(grep -c 'left out' $OUT) = 1 ] && has 'left out: .*right/o\$' && grep -q newer $R/up"
  two; echo changed-and-longer > "$L/same"; ln -s same "$L/ln"; ln -s same "$R/ln"; LS "lsync|$L|$R|right"; chk "a changed file with a link beside it is copied once" "[ $RC -eq 0 ] && cmp -s $L/same $R/same && [ -L $R/ln ] && ! has 'right: ln'"
  two; mkfifo "$L/pipe" "$R/pipe" "$L/sub/pipe"; LS "lsync|$L|$R|right|checksum"; chk "pipes are left out: nobody waits for what comes out of them" "[ $RC -eq 0 ] && has 'left out: .*/pipe' && cmp -s $L/same $R/same && [ ! -e $R/sub/pipe ]"
  two; mkdir "$L/n"; mkfifo "$L/n/b"; echo a > "$L/n/a"; echo c > "$L/n/c"; echo z > "$L/n/z"; LS "lsync|$L|$R|right"
  chk "one thing in a new directory that cannot be copied: named, and the rest of it is copied" "[ $RC -eq 2 ] && has 'n/b. could not be copied' && [ -f $R/n/a ] && [ -f $R/n/c ] && [ -f $R/n/z ] && has 'DONE right=5'"
  two; ln -s "$W/tl/out" "$R/away"; mkdir "$W/tl/out"; echo precious > "$W/tl/out/f"; LS "lsync|$L|$R|right|mirror|delete"
  chk "an obsolete link is deleted, not what it points to" "[ $RC -eq 0 ] && [ ! -L $R/away ] && [ -f $W/tl/out/f ]"
  two; LS "lsync|$L|$R|right|delete|change=echo mine-and-longer > $R/up; echo mine-and-longer > $R/sub/r; echo mine > $R/sub/l"
  chk "changed or made after the comparison: kept, and said" "[ $RC -eq 2 ] && grep -q mine $R/up && grep -q mine $R/sub/r && [ \"\$(cat $R/sub/l)\" = mine ] && has 'was changed after' && has 'already exists'"
  two; LS "lsync|$L|$R|right|delete|change=rm -rf $L"; chk "the source gone meanwhile (a disk pulled out): nothing is deleted" "[ $RC -eq 2 ] && has 'does not exist' && [ -f $R/sub/r ] && [ -f $R/up ]"
  if [ "$(id -u)" = 0 ]; then skip "a directory that cannot be read (root can read all)"
  else
    two; chmod 000 "$L/sub"; LS "lsync|$L|$R|right|delete"; chmod 755 "$L/sub"; chk "a directory that cannot be read is not an empty one: nothing is deleted" "[ $RC -eq 2 ] && [ -f $R/sub/r ] && grep -q old $R/up"
    two; chmod 444 "$R/up"; LS "lsync|$L|$R|right"; chk "a write-protected file is not replaced" "[ $RC -eq 2 ] && grep -q old $R/up && [ -f $R/sub/l ]"
  fi
  # one name in two ways: composed or not, upper or lower case. One file for a Mac's disk, two on Linux
  tfresh; printf 'first' > "$L/$(printf 'caf\303\251')"; printf 'second!' > "$R/$(printf 'CAFe\314\201')"; touch -t 202601010101.01 "$R/"CAF*; LS "lsync|$L|$R|right|delete" "lsync|$L|$R|right|delete|dry"
  chk "a name written in another way: one file with the new content" "[ $RC -eq 0 ] && has 'LSYNC 0 change' && [ \"\$(find $R -type f -exec cat {} +)\" = first ]"
  fi

  if part disks; then
  echo "== twolocal: disks that are different"
  if [ "$(uname)" = Darwin ]; then
    # locked in Finder, or not to be deleted: both would keep the copy from getting its name
    unlock() { chflags -R nouchg "$W/tl" 2>/dev/null; chmod -RN "$W/tl" 2>/dev/null; }
    unlock; two; echo l > "$L/locked"; echo a > "$L/acl"; touch -t 202401010101.01 "$L/locked"; chflags uchg "$L/locked"; chmod +a "everyone deny delete" "$L/acl"
    LS "lsync|$L|$R|right" "lsync|$L|$R|both|dry"
    chk "locked files, and those with an access list, are copied with that" "[ $RC -eq 0 ] && cmp -s $L/locked $R/locked && ls -lO $R/locked | grep -q uchg && ls -le $R/acl | grep -q 'deny delete' && [ \$(leftovers) = 0 ] && ! has 'locked.*locked' && [ \$(stat -f %m $R/locked) = \$(stat -f %m $L/locked) ]"
    unlock
    M="$W/m"; mkdir -p "$M"
    disk() { mkdir -p "$M/$1"; hdiutil create -quiet -size "$3" -fs "$2" -volname "FSE$1" "$W/$1-$$.dmg" && hdiutil attach -quiet -nobrowse -mountpoint "$M/$1" "$W/$1-$$.dmg"; }
    nodisks() { for d in fat ex cs; do hdiutil detach -quiet -force "$M/$d" 2>/dev/null; done; rm -f "$W"/*-$$.dmg; }
    trap nodisks EXIT; nodisks
    disk fat "MS-DOS FAT16" 20m; disk ex ExFAT 20m; disk cs "Case-sensitive APFS" 20m
    chk "the disks are there" "mount | grep -q '$M/fat ' && mount | grep -q '$M/ex ' && mount | grep -q '$M/cs '"
    for d in fat ex; do
      tfresh; R="$M/$d/t"; rm -rf "$R"; mkdir "$R"; echo one > "$L/one"; echo tagged > "$L/tag"; xattr -w user.note hello "$L/tag"; chmod 644 "$L/one"; touch -t 202401010101.02 "$L/one" "$L/tag"
      LS "lsync|$L|$R|right|delete" "lsync|$L|$R|right|delete" "lsync|$L|$R|both"
      chk "$d: dates stay, and with them there is nothing left to do; the attributes' own files are none of the user's" "[ $RC -eq 0 ] && [ \$(grep -c 'LSYNC 0 change' $OUT) = 2 ] && [ \$(stat -f %m $R/one) = \$(stat -f %m $L/one) ] && [ \"\$(xattr -p user.note $R/tag)\" = hello ] && [ -z \"\$(find $L -name '._*')\" ]"
      echo longer-from-the-stick > "$R/one"; LS "lsync|$L|$R|left"
      chk "$d: a file that comes back keeps the permissions it had here" "[ $RC -eq 0 ] && grep -q longer $L/one && [ \$(stat -f %Lp $L/one) = 644 ]"
    done
    # names that are two files on one disk and one on the other: the wrong one was overwritten, or deleted
    tfresh; R="$M/cs/t"; mkdir -p "$R/d" "$R/D"; echo UPPER > "$R/Makefile"; echo lower > "$R/makefile"; touch -t 202001010101.01 "$R/Makefile"; echo x > "$R/d/x"; echo y > "$R/D/y"; echo plain > "$R/plain"
    echo lower-newer > "$L/makefile"; mkdir "$L/d"; echo x > "$L/d/x"; echo y > "$L/d/y"
    LS "lsync|$L|$R|both" "lsync|$L|$R|right|delete" "lsync|$L|$R|left|delete" "lsync|$R|$L|both"
    chk "names that differ only in upper and lower case, if one disk does not tell them apart: nothing happens to them, and it is said" \
      "[ $RC -eq 0 ] && [ \$(cat $R/Makefile) = UPPER ] && [ \$(cat $R/makefile) = lower ] && [ \$(cat $L/makefile) = lower-newer ] && [ -f $R/d/x ] && [ -f $R/D/y ] && [ -f $L/d/x ] && [ -f $L/d/y ] && [ -f $L/plain ] && has 'left out: .*akefile'"
    tfresh; rm -rf "$R"; mkdir -p "$R/new/D" "$R/new/d"; echo 1 > "$R/new/D/f"; echo 2 > "$R/new/d/f"; echo 3 > "$R/new/other"; LS "lsync|$R|$L|right"
    chk "  ... in a new directory: one is copied, the other is named" "[ $RC -eq 2 ] && has 'already exists' && [ -f $L/new/other ] && [ \$(ls $L/new | wc -l) = 2 ]"
    R="$W/tl/right"; nodisks; trap - EXIT
  else
    two; mkdir "$L/D" "$L/d" "$R/d"; echo up > "$L/A"; echo low > "$L/a"; echo x > "$L/D/x"; echo y > "$L/d/y"; LS "lsync|$L|$R|right|delete" "lsync|$L|$R|right|delete|dry"
    chk "upper and lower case are two files here, and stay two" "[ $RC -eq 0 ] && has 'LSYNC 0 change' && [ \$(cat $R/A) = up ] && [ \$(cat $R/a) = low ] && [ -f $R/D/x ] && [ -f $R/d/y ]"
  fi
  fi

  if part window; then
  echo "== twolocal: a tab with two local panels"
  GO="$W/gui.out"; SH="$W/shots"; export QT_QPA_PLATFORM=offscreen WINSCP_NO_AUTOLOGIN=1
  gui() { tmo 120 env "$@" "$APP" > "$GO" 2>&1; RC=$?; cp "$GO" "$OUT"; }
  ghas() { grep -aq -- "$1" "$GO"; }
  defaults delete "$DOM" >/dev/null 2>&1; rm -rf "$HOME/.config/$ORG" 2>/dev/null
  two; gui WINSCP_UITEST="nav|left|$L;nav|right|$R;localtab;tabnames;shot|$SH/tl-tab.png;tabmenu;tabdo|duplicate;tabnames;nav|right|$W/tl;tabnames;tabdo|next;tabnames;print|right"
  chk "it is there without a server, named after its directories; each tab has its own" "[ $RC -eq 0 ] && ghas 'left . right' && [ \$(grep -ac 'left . tl' $GO) -ge 2 ] && ghas ' same '"
  gui WINSCP_AUTOCONNECT=127.0.0.1:2223:winscp:winscp123:sftp WINSCP_UITEST="nav|left|$L;nav|right|/config;localtab;nav|right|$R;print|right;tab|0;print|right;print|left;tab|1;print|right;tabs;closetab|0;tabs;print|right;closetab|0;tabs"
  chk "beside a session: going to and fro, closing either" "[ $RC -eq 0 ] && ghas 'count=2 current=1' && ghas 'count=1 current=0' && ghas 'count=0' && [ \$(grep -ac ' down ' $GO) -ge 4 ]"
  two; gui WINSCP_DIALOG_ACCEPT=copy WINSCP_UITEST="nav|left|$L;nav|right|$R;localtab;select|left|same;nav|right|$R/sub;copy|left;waitidle;print|right"
  chk "F5 copies from one to the other" "[ $RC -eq 0 ] && cmp -s $L/same $R/sub/same"
  sg() { local set="$1"; shift; gui WINSCP_DIALOG_ACCEPT=synchronize,checklist WINSCP_DIALOG_SET="$set" WINSCP_DIALOG_SHOTS="$SH" FREESCP_TRASH="$W/tl/trash" "$@"; }
  two; sg "" WINSCP_UITEST="nav|left|$L;nav|right|$R;localtab;sync|left"
  chk "Synchronize, from the left to the right" "[ $RC -eq 0 ] && ghas 'x Copy new file to the right: sub/l' && ghas 'x Copy updated file to the right: up' && ghas 'Files copied to the right: 2 ' && grep -q newer $R/up && grep -q newer $R/down && [ -f $R/sub/r ]"
  two; sg "synchronize.delete=1" WINSCP_UITEST="nav|left|$L;nav|right|$R;sync|right"
  chk "  ... from the panel in use to the other one, also without a tab; what is deleted is in the recycle bin" "[ $RC -eq 0 ] && ghas 'Deleted on the left: 1' && [ ! -e $L/sub/l ] && [ -f $W/tl/trash/l ] && grep -q newer $L/down && grep -q newer $L/up"
  two; sg "" WINSCP_DIALOG_ACCEPT=synchronize WINSCP_UITEST="nav|left|$L;nav|right|$R;sync|left"; chk "  ... cancelled: nothing is changed" "grep -q old $R/up && [ ! -e $R/sub/l ]"
  two; mv "$R/sub/r" "$R/r"; mv "$L/sub/l" "$L/l"; cp -p "$L/l" "$R/sub/moved"; rm "$R/r"; I1="$(ls -di "$R/sub/moved" | awk '{print $1}')"
  sg "synchronize.delete=1" WINSCP_CHECKLIST="select|l|sub/moved;move" WINSCP_UITEST="nav|left|$L;nav|right|$R;sync|left"
  chk "  ... a file that was only moved is moved" "ghas '^.checklist. move=1' && [ \"\$(ls -di $R/l | awk '{print \$1}')\" = $I1 ] && [ ! -e $R/sub/moved ]"
  two; mkdir "$L/big" "$R/old"; head -c 5000 /dev/zero > "$L/big/f"; head -c 300 /dev/zero > "$R/old/g"
  sg "synchronize.delete=1" WINSCP_CHECKLIST="sizeall" WINSCP_UITEST="nav|left|$L;nav|right|$R;sync|left"
  chk "  ... the size of the directories in the checklist" "[ $RC -eq 0 ] && ghas '^.checklist. size big local=<5 KB> remote=<>' && ghas '^.checklist. size old local=<> remote=<1 KB>' && [ -f $R/big/f ] && [ ! -e $R/old ]"
  two; ln -s .. "$L/loop"; mkdir "$R/loop"; sg "" WINSCP_UITEST="nav|left|$L;nav|right|$R;sync|left"; chk "  ... what was left out is named" "ghas 'These were left out' && ghas 'left/loop'"
  gui FREESCP_NEED_SESSION=1 WINSCP_NO_AUTOLOGIN= WINSCP_UITEST="localtab;closetab|0;print|left"; chk "New Tab makes local ones, and the last is closed: the window stays" "[ $RC -eq 0 ] && ! ghas 'needsession. closed'"
  gui WINSCP_DIALOG_ACCEPT=workspace WINSCP_UITEST="nav|left|$L;nav|right|$R;localtab;workspace|save"
  gui WINSCP_UITEST="workspace|open|My Workspace;tabnames;print|left;print|right"
  chk "a workspace brings it back" "[ $RC -eq 0 ] && ghas 'left . right' && [ \$(grep -ac ' down ' $GO) -ge 2 ]"
  unset QT_QPA_PLATFORM WINSCP_NO_AUTOLOGIN
  fi
fi

#==============================================================================================
if want gui; then
  echo "== gui (offscreen)"
  SH="$W/shots"; GO="$W/gui.out"
  export QT_QPA_PLATFORM=offscreen WINSCP_NO_AUTOLOGIN=1
  AC="WINSCP_AUTOCONNECT=127.0.0.1:2223:winscp:winscp123:sftp"
  gui() { tmo 120 env "$@" "$APP" > "$GO" 2>&1; RC=$?; cp "$GO" "$OUT"; }
  ghas() { grep -aq -- "$1" "$GO"; }
  marked() { awk -v side="$1" '$0 ~ "panel " side {p=1; next} /^\[panel/{p=0} p && /^  \*/{print $2}' "$GO" | tr '\n' ','; }
  # scripted runs use their own settings store; start from a clean one
  defaults delete "$DOM" >/dev/null 2>&1; rm -rf "$HOME/.config/$ORG" 2>/dev/null

  gui WINSCP_DIALOG_SHOTS=$SH WINSCP_UITEST="login";                       chk "Login dialog renders" "[ $RC -eq 0 ] && [ -s $SH/login.png ]"
  gui WINSCP_DIALOG_SHOTS=$SH WINSCP_LOGIN_OPEN_ADVANCED=1 WINSCP_ADVANCED_TAB=2 WINSCP_UITEST="login"; chk "Advanced Site Settings render" "[ -s $SH/advanced.png ]"
  gui WINSCP_DIALOG_SHOTS=$SH WINSCP_UITEST="xfersettings";                chk "Transfer Settings dialog renders" "[ -s $SH/transfersettings.png ]"
  gui WINSCP_DIALOG_SHOTS=$SH WINSCP_UITEST="prefs";                       chk "Preferences render" "[ -s $SH/preferences.png ]"

  # "a newer version is available": the answer comes from a local file, never from the network
  UPD="$W/upd"; mkdir -p "$UPD"; rm -f "$SH/update.png"
  echo '{"tag_name":"v99.0.0"}' > "$UPD/new.json"; echo '{"tag_name":"v0.0.1"}' > "$UPD/old.json"; echo '<html>not json</html>' > "$UPD/bad.json"
  gui WINSCP_UPDATE_URL="file://$UPD/new.json" WINSCP_DIALOG_SHOTS=$SH WINSCP_DIALOG_ACCEPT=update WINSCP_UITEST="until|10000|[update] latest;wait|300"
  chk "update: a newer version shows the notice; Update opens the releases page" "[ $RC -eq 0 ] && [ -s $SH/update.png ] && ghas 'newer=1' && ghas 'open https://freescp.com/releases.html'"
  rm -f "$SH/update.png"; gui WINSCP_UPDATE_URL="file://$UPD/new.json" WINSCP_DIALOG_SHOTS=$SH WINSCP_UITEST="until|10000|[update] latest;wait|300"
  chk "update: Close does nothing else" "[ $RC -eq 0 ] && [ -s $SH/update.png ] && ! ghas 'open https'"
  rm -f "$SH/update.png"; gui WINSCP_UPDATE_URL="file://$UPD/old.json" WINSCP_DIALOG_SHOTS=$SH WINSCP_UITEST="until|10000|[update] latest;wait|300"
  chk "update: no notice when up to date" "[ $RC -eq 0 ] && ghas 'newer=0' && [ ! -e $SH/update.png ]"
  gui WINSCP_UPDATE_URL="file://$UPD/bad.json" WINSCP_DIALOG_SHOTS=$SH WINSCP_UITEST="until|10000|[update] latest;wait|300"
  chk "update: an unusable answer is ignored" "[ $RC -eq 0 ] && ghas 'check failed' && [ ! -e $SH/update.png ]"
  gui WINSCP_UPDATE_URL="file://$UPD/missing.json" WINSCP_DIALOG_SHOTS=$SH WINSCP_UITEST="until|10000|[update] latest;wait|300"
  chk "update: a failed request is ignored" "[ $RC -eq 0 ] && ghas 'check failed' && [ ! -e $SH/update.png ]"
  gui WINSCP_UPDATE_URL="http://127.0.0.1:9/x" WINSCP_UITEST="until|10000|[update] latest;wait|300;checkupdate;until|10000|Could not check;wait|300"
  chk "update: manual check that fails says so and nothing more" "[ $RC -eq 0 ] && ghas 'Could not check'"
  gui WINSCP_UITEST="wait|2500"
  chk "update: scripted runs never go to the network by themselves" "[ $RC -eq 0 ] && ! ghas '\\[update\\]'"

  if [ -n "$IP" ]; then
    proxylog socks; rm -rf /tmp/dlq
    echo "gui tunnel" > "$DATA/sshhome/gui-a.txt"; head -c 5000000 /dev/urandom > "$DATA/sshhome/gui-b.bin"; mkdir -p "$DATA/sshhome/gui-dir/sub"; echo x > "$DATA/sshhome/gui-dir/sub/x.txt"
    gui WINSCP_DIALOG_SHOTS=$SH WINSCP_LOGIN_SAVE_AS=e2e-tunnel WINSCP_AUTOCONNECT=freescp-e2e-sshd:2222:winscp:winscp123:sftp \
        WINSCP_AC_TUNNEL=$IP:2224:jumper:jump456 WINSCP_AC_PROXY=socks5:127.0.0.1:11080 WINSCP_UITEST="loginpreset"
    sleep 2
    gui WINSCP_AUTOCONNECT_SITE=e2e-tunnel WINSCP_AUTOXFER=gui-a.txt,gui-b.bin,gui-dir WINSCP_UITEST="waitidle;queueprint;print|left"
    chk "a site saved from the Login form (tunnel + SOCKS5 proxy) connects and downloads 3 items over parallel connections" \
        "[ $RC -eq 0 ] && cmp -s $DATA/sshhome/gui-b.bin /tmp/dlq/gui-b.bin && diff -r $DATA/sshhome/gui-dir /tmp/dlq/gui-dir >/dev/null && [ \$(logged socks | grep -c 'socks5 $IP:2224') -ge 2 ]"
    # Tunnels opened at the same time must not choose the same local port, and a port just used is free again: one
    # port for each of the three connections, four times over.
    TP=0; for i in 1 2 3 4; do rm -rf /tmp/dlq
      gui FREESCP_TUNNEL_PORTS=23456-23458 WINSCP_AUTOCONNECT_SITE=e2e-tunnel WINSCP_AUTOXFER=gui-a.txt,gui-b.bin,gui-dir WINSCP_UITEST="waitidle;queueprint"
      cmp -s $DATA/sshhome/gui-b.bin /tmp/dlq/gui-b.bin && [ -f /tmp/dlq/gui-a.txt ] && diff -r $DATA/sshhome/gui-dir /tmp/dlq/gui-dir >/dev/null || break; TP=$i; done
    chk "parallel transfers through tunnels never share a local port ($TP of 4 rounds)" "[ $TP = 4 ]"
  else skip "saved site with tunnel + proxy (no non-localhost address)"; fi
  gui WINSCP_AUTOCONNECT_SITE=e2e-nope WINSCP_UITEST="wait|50";            chk "unknown saved site -> reported" "ghas 'no saved site named'"
  gui $AC WINSCP_UITEST="nav|right|/root;print|right;nav|right|/e2e-no-such;print|right"
  chk "unreadable / missing directory: an error dialog, the panel stays where it was" "ghas 'Error listing directory' && ghas 'Error changing directory' && [ \$(grep -c 'panel right\] /config\$' $GO) = 2 ]"
  if [ "${E2E_HAVE_KBDINT:-0}" = 1 ]; then
    gui WINSCP_AUTOCONNECT=127.0.0.1:2231:twofa:pw-secret:sftp "WINSCP_PROMPT_ANSWERS=pw-secret|246810" WINSCP_UITEST="print|right"
    chk "2FA login from the GUI (answers typed into the prompt)" "ghas 'panel right\] /' && ghas 'hello.txt'"
    gui WINSCP_DIALOG_SHOTS=$SH WINSCP_AUTOCONNECT=127.0.0.1:2231:twofa:pw-secret:sftp WINSCP_UITEST="wait|50"
    chk "the 2FA prompt dialog renders; cancelling it ends the login cleanly" "[ -s $SH/authprompt.png ] && ghas 'autoconnect\] failed'"
  else skip "2FA from the GUI (asyncssh)"; fi

  # transfer settings: remembered across runs, used by a transfer started from the panels
  H="$DATA/sshhome/e2e-g"; rm -rf "$H" "$W/gl"; mkdir -p "$H" "$W/gl"
  printf 'a\nb\n' > "$W/gl/note.txt"; head -c 2000 /dev/urandom > "$W/gl/img.bin"; echo x > "$W/gl/skip.tmp"
  gui WINSCP_UITEST="setxfer|mode=auto|speed=250|mask=^ *.tmp|rights=640;printxfer"
  gui WINSCP_UITEST="printxfer"
  chk "transfer settings are remembered across restarts" "ghas 'Transfer type: Automatic' && ghas 'speed limit: 250 KB/s' && ghas 'Set permissions: rw-r-----, Add X to directories'"
  gui $AC WINSCP_AC_CRLF=1 WINSCP_UITEST="nav|left|$W/gl;nav|right|/config/e2e-g;select|left|*;xfer|left;waitidle"
  chk "an upload from the panels honours them (text for .txt, mask, permissions)" \
      "[ \"\$(xxd -p $H/note.txt)\" = 610d0a620d0a ] && cmp -s $W/gl/img.bin $H/img.bin && [ ! -e $H/skip.tmp ] && [ \"\$(perm $H/note.txt)\" = 640 ]"
  gui $AC WINSCP_DIALOG_SHOTS=$SH WINSCP_UITEST="nav|left|$W/gl;select|left|*;copy|left"; chk "Copy dialog renders with the transfer settings line" "[ -s $SH/copy.png ]"

  # find / sizes
  mktree; rm -rf "$DATA/sshhome/e2e-tree"; cp -R "$T" "$DATA/sshhome/e2e-tree"; sleep 2
  gui WINSCP_DIALOG_SHOTS=$SH WINSCP_UITEST="nav|left|$T;find|left|*.txt";          chk "Find, local: 4 results" "ghas '\[find\] 4 result' && ghas 'sub/deep/e.txt'"
  gui $AC WINSCP_UITEST="nav|right|/config/e2e-tree;find|right|*.bin";                  chk "Find, remote: 1 result" "ghas '\[find\] 1 result' && ghas '/config/e2e-tree/sub/d.bin'"
  gui $AC WINSCP_FIND_FOCUS=1 WINSCP_UITEST="nav|right|/config/e2e-tree;find|right|e.txt;print|right;keys|right"
  chk "Find > Focus: the panel shows the file's directory with the file focused" "ghas 'panel right\] /config/e2e-tree/sub/deep' && ghas 'keys. focused=<e.txt>'"
  gui $AC WINSCP_UITEST="nav|right|/config/e2e-tree;find|right|*>12zz";                 chk "Find: invalid mask reported" "[ $RC -eq 0 ] && ghas 'invalid mask'"
  gui WINSCP_UITEST="nav|left|$T;dirsizes|left;waitidle;print|left";                chk "Directory sizes, local" "ghas 'sub/ | 2 KB' && ghas 'sp ace/ | 1 KB' && ghas 'empty/ | 0 KB'"
  gui $AC WINSCP_UITEST="nav|right|/config/e2e-tree;dirsizes|right;waitidle;print|right"; chk "Directory sizes, remote" "ghas 'sub/ | 2 KB' && ghas 'sp ace/ | 1 KB' && ghas 'empty/ | 0 KB'"
  gui $AC WINSCP_UITEST="nav|right|/config/e2e-tree;select|right|sub;dirsizes|right;waitidle;print|right"; chk "Directory sizes: only the selected directory" "ghas 'sub/ | 2 KB' && ghas 'empty/ |  |'"

  # compare directories
  CL="$W/cmp"; CR="$DATA/sshhome/e2e-cmp"; rm -rf "$CL" "$CR"; mkdir -p "$CL/dir-l" "$CR/dir-r"
  echo same > "$CL/same.txt"; cp -p "$CL/same.txt" "$CR/same.txt"
  echo l > "$CL/only-left.txt"; echo r > "$CR/only-right.txt"
  echo aaa > "$CL/newer-left.txt"; echo aaa > "$CR/newer-left.txt"; touch -t 202601010000 "$CR/newer-left.txt"; touch -t 202606010000 "$CL/newer-left.txt"
  echo bbb > "$CL/newer-right.txt"; echo bbb > "$CR/newer-right.txt"; touch -t 202601010000 "$CL/newer-right.txt"; touch -t 202606010000 "$CR/newer-right.txt"
  echo short > "$CL/size.txt"; echo muchlonger > "$CR/size.txt"; touch -t 202603030303 "$CL/size.txt" "$CR/size.txt"; sleep 2
  gui $AC WINSCP_UITEST="nav|left|$CL;nav|right|/config/e2e-cmp;comparedirs|time;print|left;print|right;shot|$SH/comparedirs.png"
  chk "Compare Directories by time: [$(marked left)] / [$(marked right)]" "[ \"\$(marked left)\" = 'newer-left.txt,only-left.txt,' ] && [ \"\$(marked right)\" = 'newer-right.txt,only-right.txt,' ]"
  gui $AC WINSCP_UITEST="nav|left|$CL;nav|right|/config/e2e-cmp;comparedirs|size;print|left;print|right"
  chk "Compare Directories by size" "[ \"\$(marked left)\" = 'only-left.txt,size.txt,' ] && [ \"\$(marked right)\" = 'only-right.txt,size.txt,' ]"
  rm -rf "$W/same" "$DATA/sshhome/e2e-same"; mkdir -p "$W/same" "$DATA/sshhome/e2e-same"; echo x > "$W/same/a.txt"; cp -p "$W/same/a.txt" "$DATA/sshhome/e2e-same/a.txt"; sleep 2
  gui $AC WINSCP_UITEST="nav|left|$W/same;nav|right|/config/e2e-same;comparedirs|time|size"
  chk "Compare Directories: identical directories -> 'No differences found'" "ghas 'No differences found'"

  # compare files
  FL="$W/diff"; FR="$DATA/sshhome/e2e-diff"; rm -rf "$FL" "$FR"; mkdir -p "$FL" "$FR"
  printf 'alpha\nbeta\ngamma\ndelta\nepsilon\n' > "$FL/doc.txt"; printf 'alpha\nBETA changed\ngamma\nepsilon\nzeta added\n' > "$FR/doc.txt"
  cp "$FL/doc.txt" "$FL/same.txt"; cp "$FL/doc.txt" "$FR/same.txt"
  head -c 3000 /dev/urandom > "$FL/blob.bin"; head -c 3000 /dev/urandom > "$FR/blob.bin"
  printf 'one\ntwo\n' > "$FL/eol.txt"; printf 'one\r\ntwo\r\n' > "$FR/eol.txt"
  echo solo > "$FL/solo.txt"; echo other > "$FR/other-name.txt"; sleep 2
  D0="nav|left|$FL;nav|right|/config/e2e-diff"
  gui $AC WINSCP_DIALOG_SHOTS=$SH WINSCP_UITEST="$D0;select|left|doc.txt;comparefiles|left"
  chk "Compare Files, local vs remote: 3 differences, window rendered" "ghas 'The files are different: 3 differences (5 / 5 lines)' && [ -s $SH/diff.png ]"
  gui $AC WINSCP_UITEST="$D0;select|right|doc.txt;comparefiles|right";               chk "Compare Files started from the remote panel" "ghas 'different: 3 differences'"
  gui $AC WINSCP_UITEST="$D0;select|left|same.txt;comparefiles|left";                chk "Compare Files: identical" "ghas 'The files are identical'"
  gui $AC WINSCP_UITEST="$D0;select|left|blob.bin;comparefiles|left";                chk "Compare Files: binary files are not shown as text" "ghas 'different (binary files'"
  gui $AC WINSCP_UITEST="$D0;select|left|eol.txt;comparefiles|left";                 chk "Compare Files: LF vs CR/LF = no differing lines" "ghas 'different: 0 differences'"
  gui $AC WINSCP_UITEST="$D0;select|left|solo.txt;select|right|other-name.txt;comparefiles|left"; chk "Compare Files: different names, one selected in each panel" "ghas 'different: 1 difference '"
  gui $AC WINSCP_UITEST="nav|left|$FL;nav|right|/config;select|left|solo.txt;select|right|e2e-nothing;comparefiles|left"; chk "Compare Files: no counterpart is explained" "ghas 'has no counterpart'"
  gui $AC WINSCP_UITEST="setxfer|defaults=1|mask=*.jpg|case=upper;$D0;select|left|doc.txt;comparefiles|left;setxfer|defaults=1"
  chk "Compare Files is not affected by the transfer settings (mask, name case)" "ghas 'different: 3 differences'"
  chk "no temporary comparison copies left behind" "[ \"\$(ls /tmp/freescp-compare 2>/dev/null | wc -l | tr -d ' ')\" = 0 ] || [ ! -d \"\${TMPDIR:-/tmp}/freescp-compare\" ] || [ \"\$(ls \"\${TMPDIR:-/tmp}/freescp-compare\" | wc -l | tr -d ' ')\" = 0 ]"
  unset QT_QPA_PLATFORM WINSCP_NO_AUTOLOGIN
  echo "  (screenshots: $SH)"
fi

#==============================================================================================
if want ops; then
  # parts: rename capabilities on-sftp on-scp on-ftp on-dav on-s3
  if part rename; then
  echo "== ops: rename / move / duplicate onto an existing name ask first (WinSCP's overwrite question)"
  RN="$DATA/sshhome/e2e-rn"; rnset() { rm -rf "$RN"; mkdir -p "$RN/dirB"; echo A > "$RN/a.txt"; echo B > "$RN/b.txt"; echo C > "$RN/c.txt"; echo D > "$RN/d.txt"; echo keep > "$RN/dirB/inside.txt"; }
  run $SSH -- ls    # the server's key accepted first: the answers below are for the overwrite question
  rnset; WINSCP_QUERY_ANSWER=No run $SSH -- "ls|/config/e2e-rn" "rename|a.txt|b.txt"
  chk "rename onto an existing file: asked; No keeps both files, reported as not renamed" \
      "[ $RC -ne 0 ] && has 'CONFIRM.*already exists' && [ \"\$(cat $RN/b.txt)\" = B ] && [ -f $RN/a.txt ]"
  rnset; WINSCP_QUERY_ANSWER=No run $SSH -- "ls|/config/e2e-rn" "rename|c.txt|dirB"
  chk "rename onto an existing directory: asked; No keeps the directory and its files" \
      "[ $RC -ne 0 ] && has 'CONFIRM.*already exists' && [ -f $RN/dirB/inside.txt ] && [ -f $RN/c.txt ]"
  rnset; WINSCP_QUERY_ANSWER=No run $SSH -- "ls|/config/e2e-rn" "mv|d.txt|/config/e2e-rn/|b.txt" "dup|d.txt|/config/e2e-rn/|c.txt"
  chk "Move To / Duplicate onto an existing name: asked; No keeps the target" \
      "[ $RC -ne 0 ] && [ \"\$(grep -c 'CONFIRM.*already exists' $OUT)\" = 2 ] && [ \"\$(cat $RN/b.txt)\" = B ] && [ \"\$(cat $RN/c.txt)\" = C ] && [ -f $RN/d.txt ]"
  rnset; WINSCP_QUERY_ANSWER=Yes run $SSH -- "ls|/config/e2e-rn" "rename|a.txt|b.txt"
  chk "rename onto an existing file, Yes: replaced, as in WinSCP" "[ $RC -eq 0 ] && has 'CONFIRM.*already exists' && [ \"\$(cat $RN/b.txt)\" = A ] && [ ! -e $RN/a.txt ]"
  rnset; run $SSH -- "ls|/config/e2e-rn" "rename|a.txt|new.txt"
  chk "rename to a free name: no question" "[ $RC -eq 0 ] && ! has CONFIRM && [ -f $RN/new.txt ]"
  rm -rf "$RN"
  fi

  OPS="$W/ops"; rm -rf "$OPS"; mkdir -p "$OPS"
  echo "alpha content" > "$OPS/a.txt"; echo "beta ñ" > "$OPS/b ñ.txt"; head -c 70000 /dev/urandom > "$OPS/c.bin"
  if part capabilities; then
  echo "== ops: capabilities and session information"
  for e in "${PROTOS[@]}"; do
    IFS='|' read -r name opts base host <<< "$e"
    case $name in
      sftp) caps='chmod=1 chown=1 chgrp=1 symlink=1 hardlink=1 copy=1 move=1 space=1'; proto='SFTP-'; enc=1;;
      scp)  caps='chmod=1 chown=1 chgrp=1 symlink=1 hardlink=1 copy=1 move=1 space=0'; proto='SCP';   enc=1;;
      ftp)  caps='chmod=1 chown=0 chgrp=0 symlink=0 hardlink=0 copy=0 move=1 space=0'; proto='FTP';   enc=0;;
      dav)  caps='chmod=0 chown=0 chgrp=0 symlink=0 hardlink=0 copy=1 move=1 space=1'; proto='WebDAV'; enc=0;;
      s3)   caps='chmod=0 chown=0 chgrp=0 symlink=0 hardlink=0 copy=1 move=1 space=0'; proto='S3';    enc=0;;
    esac
    run $opts -- caps info
    chk "$name: capabilities ($caps)" "[ $RC -eq 0 ] && has 'CAPS $caps'"
    chk "$name: session information names the protocol; encrypted=$enc" "has \"INFO protocol='$proto\" && has 'encrypted=$enc' && has 'S File transfer protocol = $proto'"
  done
  run port=2121 user=winscp pass=winscp123 proto=ftp tls=1 -- info
  chk "ftps: session information reports the TLS connection as encrypted" "[ $RC -eq 0 ] && has 'encrypted=1' && has 'S Cryptographic protocol = .*TLS'"
  run $SSH -- info
  chk "sftp: cipher, SSH implementation and host key fingerprint are reported" "has 'S Encryption algorithm' && has 'S SSH implementation = OpenSSH' && has 'S Server host key fingerprint (SHA-256) = '"

  fi

  for e in "${PROTOS[@]}"; do
    IFS='|' read -r name opts base host <<< "$e"
    part "on-$name" || continue
    echo "== ops: $name"
    d="$base/e2e-ops"; b="${base:-/}"
    # is the server's directory a plain directory on this machine? (S3: MinIO keeps its own layout)
    hd=""; [ "$name" != s3 ] && hd="$host/e2e-ops"
    tmo 60 "$C" $opts -- "ls|$b" "rm|e2e-ops" > /dev/null 2>&1      # left over from an earlier run

    # --- directories: create, delete empty, delete with contents (S3 sent "dir//" and failed) ---
    run $opts -- "ls|$b" "mkdir|e2e-ops" "ls|$d" "mkdir|empty" "mkdir|full" "ls|$d/full" "put|$OPS/a.txt|$d/full" "mkdir|inner" \
                 "put|$OPS/b ñ.txt|$d/full/inner" "ls|$d" "rm|empty" "rm|full" "lsl|$d"
    chk "$name: delete an empty directory and a directory with contents" "[ $RC -eq 0 ] && has 'OK   rm|empty' && has 'OK   rm|full' && ! has '^  L '"

    # --- a small tree for the rest ---
    run $opts -- "ls|$d" "put|$OPS/a.txt|$d" "put|$OPS/c.bin|$d" "mkdir|tree" "put|$OPS/a.txt|$d/tree" "ls|$d/tree" "mkdir|sub" "put|$OPS/b ñ.txt|$d/tree/sub"
    chk "$name: test tree created" "[ $RC -eq 0 ]"

    # --- permissions ---
    if [ $name = sftp ] || [ $name = scp ] || [ $name = ftp ]; then
      run $opts -- "ls|$d" "props|a.txt|rights=600" "lsl|$d"
      chk "$name: chmod 600" "[ $RC -eq 0 ] && has '  L - rw------- .* a.txt' && [ \"\$(perm $hd/a.txt)\" = 600 ]"
      run $opts -- "ls|$d" "props|tree|rights=640|recursive|addx" "lsl|$d" "lsl|$d/tree" "lsl|$d/tree/sub"
      chk "$name: recursive chmod 640, directories get x where r is set" \
          "[ $RC -eq 0 ] && has '  L d rwxr-x--- .* tree' && has '  L - rw-r----- .* a.txt' && has '  L d rwxr-x--- .* sub' && has '  L - rw-r----- .* b ñ.txt'"
      run $opts -- "ls|$d" "props|a.txt|rights=9z" "props|a.txt|rights=64" "props|e2e-nope|rights=600" "ls|$d"
      chk "$name: invalid permissions / unknown file are refused, the session keeps working" \
          "[ $RC -eq 2 ] && [ \$(grep -c 'Invalid permissions' $OUT) = 2 ] && has 'FAIL props|e2e-nope' && [ \$(grep -c '^OK   ls|' $OUT) = 2 ]"
    else
      run $opts -- "ls|$d" "props|a.txt|rights=600" "props|a.txt|owner=root" "ls|$d"
      chk "$name: permissions / owner cannot be changed: a clear refusal, the session keeps working" \
          "[ $RC -eq 2 ] && has 'does not support changing permissions' && has 'does not support changing the owner' && [ \$(grep -c '^OK   ls|' $OUT) = 2 ]"
    fi
    if [ $name = sftp ] || [ $name = scp ]; then
      # special bits, owner and group on the server's own file system (a bind mount from a Mac
      # drops setuid and accepts any chown)
      o="/tmp/e2e-own-$name"
      tmo 60 "$C" $opts -- "ls|/tmp" "rm|e2e-own-$name" > /dev/null 2>&1
      run $opts -- "ls|/tmp" "mkdir|e2e-own-$name" "put|$OPS/a.txt|$o" "put|$OPS/c.bin|$o" "ls|$o" "props|c.bin|rights=4755" "lsl|$o" "props|c.bin|rights=0644" "lsl|$o"
      chk "$name: special bits (4755 -> rwsr-xr-x) and a four-digit value" "[ $RC -eq 0 ] && has '  L - rwsr-xr-x .* c.bin' && has '  L - rw-r--r-- .* c.bin'"
      run $opts -- "ls|$o" "props|a.txt|group=1000" "lsl|$o"
      chk "$name: change the group by numeric id" "[ $RC -eq 0 ] && has '  L - .* winscp:users a.txt'"
      # by name: SCP runs chgrp with the name; SFTP-3 can only send ids, so the name must be one the
      # session knows (here: the group of the other file of the directory), otherwise a clear refusal
      G0="$(awk '/  L - .* c.bin/ { split($4, a, ":"); print a[2] }' "$OUT")"
      run $opts -- "ls|$o" "props|a.txt|group=$G0" "lsl|$o"
      chk "$name: change the group by name ($G0)" "[ $RC -eq 0 ] && [ -n \"$G0\" ] && has \"  L - .* winscp:$G0 a.txt\""
      if [ $name = sftp ]; then
        run $opts -- "ls|$o" "props|a.txt|group=e2e-nogroup" "props|a.txt|owner=e2e-nouser" "lsl|$o"
        chk "sftp: a name whose id is not known is refused (it is never sent as id 0)" "[ $RC -eq 2 ] && [ \$(grep -c 'by UID only' $OUT) = 2 ] && has \"  L - .* winscp:$G0 a.txt\""
        # as WinSCP's Properties dialog shows and takes them where ownership goes by id: "name [id]"
        run $opts -- "ls|$o" "owninfo|a.txt" "owninfo|a.txt|c.bin"
        chk "sftp: owner and group read \"name [id]\", and the known ones are listed" \
            "[ $RC -eq 0 ] && has \"^OWNINFO byid=1 owner=<winscp \\[[0-9]*\\]> group=<$G0 \\[[0-9]*\\]> owners=<.*winscp \\[[0-9]*\\].*> groups=<.*$G0 \\[[0-9]*\\].*>\" && [ \$(grep -c '^OWNINFO' $OUT) = 2 ]"
        run $opts -- "ls|$o" "props|a.txt|group=users [1000]" "lsl|$o" "props|a.txt|group=$G0" "props|a.txt|group=[1000]" "lsl|$o" "owninfo|a.txt|c.bin"
        chk "sftp: \"name [id]\" and \"[id]\" are accepted; files of different groups share no group" \
            "[ $RC -eq 0 ] && [ \$(grep -c '  L - .* winscp:users a.txt' $OUT) = 2 ] && has '^OWNINFO byid=1 owner=<winscp .*> group=<> '"
        run $opts -- "ls|$o" "props|a.txt|group=users [abc]" "props|a.txt|group=$G0" "lsl|$o"
        chk "sftp: a bracket that holds no number is refused (WinSCP's message)" "[ $RC -eq 2 ] && has 'Enter valid group name' && has \"  L - .* winscp:$G0 a.txt\""
      else
        run $opts -- "ls|$o" "owninfo|a.txt"
        chk "scp: owner and group are plain names (chown / chgrp take names)" "[ $RC -eq 0 ] && has \"^OWNINFO byid=0 owner=<winscp> group=<$G0> \""
        run $opts -- "ls|$o" "props|a.txt|group=users" "lsl|$o"
        chk "scp: change the group by a name not seen in the listing" "[ $RC -eq 0 ] && has '  L - .* winscp:users a.txt'"
      fi
      run $opts -- "ls|$o" "props|a.txt|owner=root" "lsl|$o" "props|a.txt|owner=|group=" "ls|$o"
      chk "$name: changing the owner without the right to is an error, nothing changes, the session keeps working" \
          "[ $RC -eq 2 ] && has 'FAIL props|a.txt|owner=root' && has '  L - .* winscp:[a-z]* a.txt' && has 'cannot be empty' && [ \$(grep -c '^OK   ls|' $OUT) = 2 ]"
      tmo 60 "$C" $opts -- "ls|/tmp" "rm|e2e-own-$name" > /dev/null 2>&1

      # --- owner and group as root (port 2225): the changes that an ordinary login may not make ---
      RO="port=2225 user=root pass=rootpw789"; [ $name = scp ] && RO="$RO proto=scp"
      ro="/tmp/e2e-rown-$name"
      tmo 60 "$C" $RO -- "ls|/tmp" "rm|e2e-rown-$name" > /dev/null 2>&1
      run $RO -- "ls|/tmp" "mkdir|e2e-rown-$name" "put|$OPS/a.txt|$ro" "put|$OPS/c.bin|$ro" "ls|$ro" "mkdir|tree" "put|$OPS/a.txt|$ro/tree" "ls|/opt/e2e-grp" "owninfo|a.txt" "lsl|$ro"
      chk "$name as root: fixture" "[ $RC -eq 0 ] && has '  L - .* root:root a.txt' && has '  L d .* root:root tree'"
      if [ $name = sftp ]; then WT="$(sed -n 's/^OWNINFO byid=1 owner=<\(winscp \[[0-9]*\]\)>.*/\1/p' "$OUT")"; else WT=winscp; fi
      WI="$(printf %s "$WT" | sed 's/.*\[\(.*\)\]/\1/')"
      run $RO -- "ls|$ro" "props|a.txt|owner=$WT" "lsl|$ro"
      chk "$name as root: change the owner ($WT)" "[ $RC -eq 0 ] && [ -n \"$WT\" ] && has '  L - .* winscp:root a.txt' && has '  L - .* root:root c.bin'"
      run $RO -- "ls|$ro" "props|a.txt|group=1000" "props|c.bin|group=1000" "lsl|$ro"
      chk "$name as root: the group alone, of files of different owners - each keeps its owner" "[ $RC -eq 0 ] && has '  L - .* winscp:users a.txt' && has '  L - .* root:users c.bin'"
      run $RO -- "ls|$ro" "props|c.bin|owner=65534|group=0" "lsl|$ro"
      chk "$name as root: owner and group at once, by id" "[ $RC -eq 0 ] && has '  L - .* nobody:root c.bin' && has '  L - .* winscp:users a.txt'"
      run $RO -- "ls|$ro" "props|tree|owner=$WT|group=1000|recursive" "lsl|$ro" "lsl|$ro/tree"
      chk "$name as root: owner and group of a directory, recursively" "[ $RC -eq 0 ] && has '  L d .* winscp:users tree' && [ \$(grep -c '  L - .* winscp:users a.txt' $OUT) = 2 ]"
      if [ $name = sftp ]; then
        run $RO -- "ls|$ro" "props|a.txt|owner=[$WI]" "props|c.bin|owner=$WI" "lsl|$ro"
        chk "sftp as root: \"[id]\" and the bare id name the same account" "[ $RC -eq 0 ] && has '  L - .* winscp:users a.txt' && has '  L - .* winscp:root c.bin'"
        # numbers that are not ids must never wrap round to one (4294967296 would be 0 = root)
        run $RO -- "ls|$ro" "props|a.txt|owner=4294967296" "props|a.txt|owner=x [4294967296]" "props|a.txt|owner=4294968296" "props|a.txt|group=99999999999" "props|a.txt|owner=1e3" "props|a.txt|owner=\xc4\xb1\xc4\xb0" "props|a.txt|owner= " "props|a.txt|owner=[]" "props|a.txt|owner=[-0]" "lsl|$ro"
        chk "sftp as root: a number beyond 32 bits, look-alike digits, blanks: all refused, nothing changes" \
            "[ $RC -eq 2 ] && [ \$(grep -c '^FAIL props' $OUT) = 9 ] && [ \$(grep -c 'by UID only' $OUT) = 5 ] && [ \$(grep -c 'Enter valid owner name' $OUT) = 3 ] && has 'cannot be empty' && has '  L - .* winscp:users a.txt'"
        run $RO -- "ls|$ro" "props|c.bin|owner=[-2]" "lsl|$ro" "owninfo|c.bin" "props|c.bin|owner=4294967294" "props|c.bin|owner=[$WI]" "lsl|$ro"
        chk "sftp as root: an id above 2^31 reads \"[-2]\" as in WinSCP, and is taken back that way" \
            "[ $RC -eq 0 ] && has '  L - .* 4294967294:root c.bin' && has '^OWNINFO byid=1 owner=<4294967294 \\[-2\\]> ' && has '  L - .* winscp:root c.bin'"
      else
        run $RO -- "ls|$ro" "props|c.bin|owner=e2e-nouser" "lsl|$ro"
        chk "scp as root: an account that does not exist is the server's error, nothing changes" "[ $RC -eq 2 ] && has '^FAIL props' && has '  L - .* nobody:root c.bin'"
      fi
      tmo 60 "$C" $RO -- "ls|/tmp" "rm|e2e-rown-$name" > /dev/null 2>&1
    fi

    # --- links ---
    if [ $name = sftp ] || [ $name = scp ]; then
      run $opts -- "ls|$d" "ln|lnk ñ|a.txt" "hardln|hard.txt|$d/a.txt" "lsl|$d"
      chk "$name: symbolic link (non-ASCII name) and hard link" \
          "[ $RC -eq 0 ] && has '  L l .* lnk ñ -> a.txt' && has '  L - .* hard.txt' && [ \"\$(readlink \"$hd/lnk ñ\")\" = a.txt ] && [ $hd/a.txt -ef $hd/hard.txt ]"
      run $opts -- "ls|$d" "ln|a.txt|c.bin" "ln||a.txt" "ln|x|" "ls|$d"
      chk "$name: a link over an existing name / without a name or target is refused" "[ $RC -eq 2 ] && [ \$(grep -c '^FAIL ln' $OUT) = 3 ] && [ \$(grep -c '^OK   ls|' $OUT) = 2 ]"
      freshdl; run $opts -- "getplain|$d/lnk ñ|$W/dl"
      chk "$name: a file is downloaded through its symbolic link" "[ $RC -eq 0 ] && cmp -s $OPS/a.txt \"$W/dl/lnk ñ\""
    else
      run $opts -- "ls|$d" "ln|lnk|a.txt" "hardln|hl|$d/a.txt" "ls|$d"
      chk "$name: links are not available: a clear refusal" "[ $RC -eq 2 ] && has 'does not support symbolic links' && has 'does not support hard links' && [ \$(grep -c '^OK   ls|' $OUT) = 2 ]"
    fi

    # --- duplicate (server-side copy) ---
    if [ $name = ftp ]; then
      run $opts -- "ls|$d" "dup|a.txt|$d|copy.txt" "lsl|$d"
      chk "ftp: duplicate is not available: a clear refusal, nothing created" "[ $RC -eq 2 ] && has 'does not support duplicating' && ! has ' copy.txt'"
    else
      freshdl
      run $opts -- "ls|$d" "dup|c.bin|$d|copy ñ.bin" "dup|a.txt|$d/tree/sub" "lsl|$d/tree/sub" "getplain|$d/copy ñ.bin|$W/dl"
      chk "$name: duplicate a file under a new (non-ASCII) name and into another directory, byte-identical" \
          "[ $RC -eq 0 ] && has '  L - .* a.txt' && cmp -s $OPS/c.bin \"$W/dl/copy ñ.bin\""
      if [ $name = s3 ]; then      # S3 has no directories to be missing: a new key prefix is simply created
        run $opts -- "ls|$d" "dup|a.txt|$d|a.txt" "dup|a.txt|" "lsl|$d"
        chk "s3: duplicate onto itself / nowhere is an error" "[ $RC -eq 2 ] && has 'same file' && [ \$(grep -c '^FAIL dup' $OUT) = 2 ]"
      else
        run $opts -- "ls|$d" "dup|a.txt|$d|a.txt" "dup|a.txt|$d/e2e-nope" "dup|a.txt|" "lsl|$d"
        chk "$name: duplicate onto itself / into a missing directory / nowhere is an error; nothing appears" \
            "[ $RC -eq 2 ] && has 'same file' && [ \$(grep -c '^FAIL dup' $OUT) = 3 ] && ! has ' e2e-nope'"
      fi
      if [ $name = scp ] || [ $name = dav ]; then
        run $opts -- "ls|$d" "dup|tree|$d|tree2" "lsl|$d/tree2" "lsl|$d/tree2/sub"
        chk "$name: duplicate a directory tree" "[ $RC -eq 0 ] && has '  L d .* sub' && has '  L - .* b ñ.txt'"
      else
        run $opts -- "ls|$d" "dup|tree|$d|tree2" "lsl|$d"
        chk "$name: a directory cannot be duplicated with this protocol: said so, nothing left behind" "[ $RC -eq 2 ] && has 'Duplicating a directory is not supported' && ! has ' tree2'"
      fi
    fi

    # --- move ---
    freshdl
    run $opts -- "ls|$d" "mv|c.bin|$d/tree|moved ñ.bin" "lsl|$d" "getplain|$d/tree/moved ñ.bin|$W/dl"
    chk "$name: move a file into another directory under a new name, byte-identical" \
        "[ $RC -eq 0 ] && ! has '  L - .* c.bin' && cmp -s $OPS/c.bin \"$W/dl/moved ñ.bin\""
    run $opts -- "ls|$d" "mv|tree|$d/tree|inside" "mv|tree|$d/tree/sub|inside" "mv|tree|$d/e2e-nope|x" "mv|e2e-nope|$d/tree" "lsl|$d" "lsl|$d/tree"
    chk "$name: a directory is not moved into itself or into a missing directory; it stays intact" \
        "[ $RC -eq 2 ] && [ \$(grep -c 'into itself' $OUT) = 2 ] && [ \$(grep -c '^FAIL mv' $OUT) = 4 ] && has '  L d .* tree' && has '  L d .* sub' && has 'moved ñ.bin'"
    if [ $name = s3 ]; then
      run $opts -- "ls|$d" "mv|tree|$d|tree moved" "rename|tree|tree renamed" "lsl|$d" "lsl|$d/tree"
      chk "s3: a folder cannot be moved or renamed: said so, it stays intact" "[ $RC -eq 2 ] && [ \$(grep -c 'folder is not supported on S3' $OUT) = 2 ] && has '  L d .* tree' && has 'moved ñ.bin'"
      run $opts -- "ls|$d" "rename|a.txt|a renamed ñ.txt" "lsl|$d"
      chk "s3: a file is renamed" "[ $RC -eq 0 ] && has 'a renamed ñ.txt'"
    else
      run $opts -- "ls|$d" "mv|tree|$d|tree moved" "lsl|$d" "lsl|$d/tree moved/sub"
      chk "$name: move (rename) a directory tree" "[ $RC -eq 0 ] && has '  L d .* tree moved' && has '  L - .* b ñ.txt'"
      run $opts -- "ls|$d" "rename|tree moved|tree ñ" "rename|a.txt|a renamed ñ.txt" "lsl|$d"
      chk "$name: rename a directory and a file" "[ $RC -eq 0 ] && has '  L d .* tree ñ' && has 'a renamed ñ.txt'"
    fi

    # --- free space ---
    run $opts -- "df|${base:-/}" "ls|$b"
    case $name in
      sftp) chk "sftp: free space of the file system" "[ $RC -eq 0 ] && has 'DF total=[1-9][0-9]* unused=[1-9]'";;
      dav)  chk "dav: free space request answered (this server reports no quota)" "[ $RC -eq 0 ] && has '^DF total='";;
      *)    chk "$name: free space is not available: said so, the session keeps working" "[ $RC -eq 2 ] && has 'does not tell how much space' && has '^OK   ls|'";;
    esac

    # --- a lost connection is noticed and the session reopened in place ---
    run $opts -- "ls|$b" lost drop lost "ls|$b" reconnect lost "ls|$b" "mkdir|e2e-ops-rc" "ls|$b" "rm|e2e-ops-rc"
    chk "$name: reconnect a session whose connection is gone" \
        "[ $RC -eq 2 ] && has 'LOST 0 connected=1' && has 'LOST 1 connected=0' && has 'RECONNECT ok=1 .* sessions=1 active=0' && has 'OK   mkdir|e2e-ops-rc' && has 'OK   rm|e2e-ops-rc'"

    run $opts -- "ls|$b" "rm|e2e-ops" "ls|$b"
    chk "$name: the whole test tree is deleted" "[ $RC -eq 0 ] && [ \$(grep -c '^  d .* e2e-ops  ' $OUT) = 1 ]"
  done
fi

#==============================================================================================
if want panels; then
  # parts: layout hidden selection navigation properties links rename tree reconnect keep keep-options server
  SH="$W/shots"; GO="$W/gui.out"; mkdir -p "$SH"
  export QT_QPA_PLATFORM=offscreen WINSCP_NO_AUTOLOGIN=1
  AC="WINSCP_AUTOCONNECT=127.0.0.1:2223:winscp:winscp123:sftp"
  gui() { tmo 120 env "$@" "$APP" > "$GO" 2>&1; RC=$?; cp "$GO" "$OUT"; }
  ghas() { grep -aq -- "$1" "$GO"; }
  gcount() { grep -ac -- "$1" "$GO"; }
  marked() { awk -v side="$1" '$0 ~ "panel " side {p=1; next} /^\[panel/{p=0} p && /^  \*/{print $2}' "$GO" | tr '\n' ','; }
  names() { awk -v side="$1" '$0 ~ "panel " side {p=1; next} /^\[/{p=0} p { if ($1 == "*") print $2; else print $1 }' "$GO" | tr '\n' ','; }
  # the Date modified cell of a row of a "columns|<side>" block (field number differs: local has a Type column)
  cell() { awk -F' [|] ' -v side="$1" -v row="  $2" -v f="$3" '$0 ~ "^\\[columns " side {p=1; next} /^\[/{p=0} p && $1 == row {print $f}' "$GO"; }
  defaults delete "$DOM" >/dev/null 2>&1; rm -rf "$HOME/.config/$ORG" 2>/dev/null

  PL="$W/pl"; rm -rf "$PL"; mkdir -p "$PL/dirA" "$PL/dir.txt"
  echo one > "$PL/a.txt"; echo two22 > "$PL/b.txt"; head -c 3000 /dev/zero > "$PL/big.bin"; echo h > "$PL/.hid"; echo m > "$PL/c.md"; echo k > "$PL/old.bak"
  ln -s a.txt "$PL/lnk"; chmod 644 "$PL/a.txt"; touch -t 202601021530.45 "$PL/a.txt"
  RP=/config/e2e-pn; HP="$DATA/sshhome/e2e-pn"; rm -rf "$HP"; mkdir -p "$HP/sub/deep"
  echo r1 > "$HP/r1.txt"; echo r2 > "$HP/r2.log"; echo n > "$HP/sub/n.txt"; echo d > "$HP/sub/deep/d.txt"; ln -s r1.txt "$HP/rl"
  chmod 644 "$HP/r1.txt" "$HP/r2.log" "$HP/sub/n.txt" "$HP/sub/deep/d.txt"; chmod 755 "$HP" "$HP/sub" "$HP/sub/deep"
  N="nav|left|$PL;nav|right|$RP"
  if part layout; then
  echo "== panels (offscreen): layout"

  gui $AC WINSCP_UITEST="hidden|1;$N;columns|left;columns|right;status|left;status|right;mainstatus"
  chk "columns: local = Name, Size, Type, Date modified; remote = Name, Size, Date modified, Rights, Owner, Group" \
      "[ $RC -eq 0 ] && ghas '^  Name | Size | Type | Date modified\$' && ghas '^  Name | Size | Date modified | Rights | Owner | Group\$'"
  chk "Type column: parent row, folders, links, files" \
      "ghas '^  \\.\\. |  | Parent directory | \$' && ghas '^  dirA |  | File folder | ' && ghas '^  lnk | .* | Symbolic link | ' && ghas '^  big.bin | .* | [A-Za-z].* | '"
  chk "remote rows show size, rights, owner and group; the link is a link" "ghas '^  r1.txt | 1 KB | .* | rw-r--r-- | winscp | [A-Za-z0-9_-][A-Za-z0-9_-]*\$' && [ -n \"\$(cell right rl 3)\" ]"
  chk "status lines: '<selected> of <total> in <n> of <count>'" "ghas '^\\[status left\\] 0 B of .* in 0 of 9 || \$' && ghas '^\\[status right\\] 0 B of .* in 0 of 4 || \$'"
  chk "main status bar: protocol, lock, session time" "ghas \"^\\[mainstatus\\] protocol='SFTP-[0-9]*' encrypted=1 time='0:00:0[0-9]'\""

  # a first start (no saved geometry): the default window
  defaults delete "$DOM" >/dev/null 2>&1; rm -rf "$HOME/.config/$ORG" 2>/dev/null
  gui $AC WINSCP_UITEST="$N;wait|200;fit|left;fit|right"
  FR="$(grep -a '^\[fit right\]' "$GO")"
  chk "default window: every column of both panels fits, no horizontal scrolling ($FR)" \
      "ghas '^\[fit left\] .* overflow=0\$' && ghas '^\[fit right\] .* overflow=0\$' && [ \"\$(echo \"\$FR\" | sed 's/.*columns=\([0-9]*\) viewport=\([0-9]*\).*/\1 \2/' | awk '{print (\$1 <= \$2)}')\" = 1 ]"

  gui $AC WINSCP_UITEST="$N;select|left|a.txt;xfer|left;waitidle;columns|left;columns|right"
  LT="$(cell left a.txt 4)"; RT="$(cell right a.txt 3)"
  chk "a timestamp reads the same in the local and the remote panel ($LT)" "[ -n \"\$LT\" ] && [ \"\$LT\" = \"\$RT\" ] && echo \"\$LT\" | grep -q '2026.*30.45\\|2026.*30:45'"
  rm -f "$HP/a.txt"

  gui $AC WINSCP_UITEST="whichpanel;activate|left;whichpanel;activate|right;whichpanel"
  chk "after connecting the keyboard is in the active panel, and stays with it" \
      "[ \"\$(sed -n 's/^.whichpanel. //p' $GO | tr '\n' ';')\" = 'active=right keyboard=right;active=left keyboard=left;active=right keyboard=right;' ]"
  gui $AC WINSCP_UITEST="newtabmenu"
  chk "the arrow of New Tab: a remote or a local tab" "grep '^.newtabmenu. ' $GO | grep -q 'Remote Tab.*Local Tab.*\*Default to Remote Tab'"
  gui $AC WINSCP_UITEST="wait|200;newtabpos;closetab|0;wait|200;newtabpos"
  chk "New Tab stands after the last tab, and at the left edge when there is none" \
      "[ \$(sed -n 's/^.newtabpos. \([0-9]*\) tabs=1/\1/p' $GO) -gt 80 ] && [ \$(sed -n 's/^.newtabpos. \([0-9]*\) tabs=0/\1/p' $GO) -lt 10 ]"
  gui $AC WINSCP_UITEST="closetab|0;mainstatus;columns|right"
  chk "after the session is closed the right panel is a local panel again and the status bar is empty" \
      "ghas \"^\\[mainstatus\\] protocol='' encrypted=0 time=''\" && ghas '^  Name | Size | Type | Date modified\$' && ! ghas 'Rights'"
  gui WINSCP_AUTOCONNECT=127.0.0.1:21:winscp:winscp123:ftp WINSCP_UITEST="mainstatus;columns|right"
  chk "ftp session: status bar says FTP, not encrypted; remote columns" "ghas \"protocol='FTP' encrypted=0\" && ghas '^  Name | Size | Date modified | Rights | Owner | Group\$'"
  gui WINSCP_AUTOCONNECT=127.0.0.1:2121:winscp:winscp123:ftp WINSCP_AC_TLS=explicit WINSCP_UITEST="mainstatus"
  chk "ftps session: status bar shows it as encrypted" "ghas \"protocol='FTP' encrypted=1\""
  gui WINSCP_AUTOCONNECT=127.0.0.1:8087:winscp:winscp123:dav WINSCP_UITEST="mainstatus;columns|right;status|right"
  chk "webdav session: status bar, columns and status line" "ghas \"protocol='WebDAV' encrypted=0\" && ghas '^  Name | Size | Date modified | Rights | Owner | Group\$' && ghas '^\\[status right\\] 0 B of '"
  gui WINSCP_AUTOCONNECT=127.0.0.1:9101:minioadmin:minioadmin123:s3 WINSCP_UITEST="nav|right|/testbucket;mkdir|right|e2e-gdel;print|right;select|right|e2e-gdel;delete|right;print|right;mainstatus"
  chk "s3 session: a directory created in the panel can be deleted from it" "ghas \"protocol='S3'\" && [ \$(gcount '^    e2e-gdel/ \\|^  \\* e2e-gdel/ ') = 1 ]"
  fi

  if part hidden; then
  echo "== panels: hidden files, filter"
  gui WINSCP_UITEST="nav|left|$PL;hidden|0;print|left;status|left;hidden|1;print|left;status|left"
  chk "hidden files off: gone from the list, counted on the status line; on again: back" \
      "[ \$(gcount '\\.hid |') = 1 ] && ghas '^\\[status left\\] 0 B of .* in 0 of 8 || 1 hidden\$' && ghas '^\\[status left\\] 0 B of .* in 0 of 9 || \$'"
  gui WINSCP_UITEST="nav|left|$PL;filter|left|*.txt;print|left;status|left"
  chk "filter *.txt: matching files and all directories stay" "[ \"\$(names left)\" = 'dir.txt/,dirA/,a.txt,b.txt,' ] && ghas '|| 5 filtered (\\*.txt)\$'"
  # in a scripted command ';' separates the steps and '|' the arguments: a mask list uses ',' and '^' stands for '|'
  gui WINSCP_UITEST="nav|left|$PL;filter|left|*^*.bak, *.md;print|left;filter|left;print|left;status|left"
  chk "filter with an exclude part; removing the filter shows everything again" \
      "[ \$(gcount 'old.bak |') = 1 ] && [ \$(gcount 'c.md |') = 1 ] && [ \$(gcount 'big.bin |') = 2 ] && ghas '^\\[status left\\] .* in 0 of 9 || \$'"
  gui WINSCP_UITEST="nav|left|$PL;filter|left|*>abc;print|left"
  chk "an invalid filter mask is refused and filters nothing" "ghas '^\\[filter\\] invalid' && ghas 'big.bin |' && ghas 'old.bak |'"
  gui WINSCP_DIALOG_SHOTS=$SH WINSCP_DIALOG_SET="filter.mask=*.md" WINSCP_DIALOG_ACCEPT=filter WINSCP_UITEST="nav|left|$PL;filter|left|dialog;print|left"
  chk "Filter dialog" "[ -s $SH/filter.png ] && [ \"\$(names left)\" = 'dir.txt/,dirA/,c.md,' ]"
  gui WINSCP_DIALOG_SET="filter.mask=*>abc" WINSCP_DIALOG_ACCEPT=filter WINSCP_UITEST="nav|left|$PL;filter|left|dialog;status|left"
  chk "Filter dialog refuses an invalid mask" "ghas 'The file mask is not valid' && ghas ' in 0 of 9 || \$'"
  gui $AC WINSCP_UITEST="$N;filter|right|*.log;print|right;status|right"
  chk "filter on the remote panel" "[ \"\$(names right)\" = 'sub/,r2.log,' ] && ghas '|| 2 filtered (\\*.log)\$'"
  fi

  if part selection; then
  echo "== panels: selection, sorting"
  gui WINSCP_UITEST="hidden|1"
  gui WINSCP_UITEST="nav|left|$PL;clearsel|left;selectmask|left|*.txt;print|left;status|left"
  chk "select by mask: files only" "[ \"\$(marked left)\" = 'a.txt,b.txt,' ] && ghas ' in 2 of 9 || \$'"
  gui WINSCP_UITEST="nav|left|$PL;clearsel|left;selectmask|left|*.txt|dirs;print|left"
  chk "select by mask applied to directories too" "[ \"\$(marked left)\" = 'dir.txt/,a.txt,b.txt,' ]"
  gui WINSCP_UITEST="nav|left|$PL;clearsel|left;selectmask|left|*.md, *.bak;print|left;selectmask|left|*>abc"
  chk "select by a mask list; an invalid mask is reported" "[ \"\$(marked left)\" = 'c.md,old.bak,' ] && ghas '^\\[selectmask\\] invalid mask'"
  gui WINSCP_UITEST="nav|left|$PL;selectall|left;status|left;invert|left;status|left;selectmask|left|*.txt;invert|left;print|left"
  chk "select all (never the parent row), invert" "ghas ' in 9 of 9 || \$' && ghas ' in 0 of 9 || \$' && [ \"\$(marked left)\" = 'dir.txt/,dirA/,.hid,big.bin,c.md,lnk,old.bak,' ]"
  gui WINSCP_DIALOG_SHOTS=$SH WINSCP_DIALOG_SET="select.mask=*.md;select.dirs=0" WINSCP_DIALOG_ACCEPT=select WINSCP_UITEST="nav|left|$PL;clearsel|left;selectdialog|left;print|left"
  chk "Select dialog" "[ -s $SH/select.png ] && [ \"\$(marked left)\" = 'c.md,' ]"
  gui WINSCP_UITEST="nav|left|$PL;sortby|left|name|asc;sort|left|1;print|left"
  S1="$(names left)"
  gui WINSCP_UITEST="nav|left|$PL;sortby|left|name|asc;sort|left|1;sort|left|1;print|left"
  S2="$(names left)"
  chk "sort by size: directories stay first, the largest first, then the smallest (as in WinSCP) ($S1)" \
      "echo \"\$S2\" | grep -q '^dir.txt/,dirA/,.*,big.bin,\$' && echo \"\$S1\" | grep -q '^dirA/,dir.txt/,big.bin,'"
  gui WINSCP_UITEST="nav|left|$PL;sortby|left|name|asc;sort|left|3;sort|left|3;print|left;sortby|left|name|asc"
  chk "sort by the Date modified column (the oldest file first, the second time)" "[ \"\$(names left | cut -d, -f3)\" = a.txt ]"
  # Group column: the fixture servers.sh creates in the sshd container (a.txt, c.txt: group users; b.txt: group root)
  gui $AC WINSCP_UITEST="nav|right|/opt/e2e-grp;columns|right;sortby|right|name|asc;sort|right|5;print|right"
  G1="$(names right)"; GB="$(cell right b.txt 6)"; GA="$(cell right a.txt 6)"
  gui $AC WINSCP_UITEST="nav|right|/opt/e2e-grp;sortby|right|name|asc;sort|right|5;sort|right|5;print|right;sortby|right|name|asc"
  G2="$(names right)"
  if echo "$G1" | grep -q 'a.txt'; then
    chk "Group column: each file shows its own group ($GA / $GB), and the panel sorts by it both ways ($G1 $G2)" \
        "[ \"\$GA\" = users ] && [ \"\$GB\" = root ] && [ \"\$G1\" = 'b.txt,a.txt,c.txt,' ] && [ \"\$G2\" = 'c.txt,a.txt,b.txt,' ]"
  else skip "the Group column fixture /opt/e2e-grp is not on the SSH server (servers.sh up creates it)"; fi
  fi

  if part navigation; then
  echo "== panels: navigation, recent directories, bookmarks"
  # "/ , /a , /a/b" - every directory from the root down to $1 (as the drop-down lists them)
  pathchain() { local p="" out="/" IFS=/; for c in ${1#/}; do p="$p/$c"; out="$out , $p"; done; echo "$out"; }
  gui WINSCP_UITEST="nav|left|$PL;nav|left|$PL/dirA;up|left;back|left;print|left;recent|left;forward|left;print|left"
  chk "up / back / forward" "ghas '^\\[panel left\\] $PL/dirA\$' && ghas '^\\[panel left\\] $PL\$'"
  chk "recent directories, most recent first; the drop-down lists the path from the root" \
      "ghas '^\\[recent left\\] $PL/dirA , $PL' && ghas \"^\\\\[dircombo left\\\\] \$(pathchain $PL/dirA) , \""
  gui WINSCP_UITEST="recent|left"
  chk "recent directories are remembered by the next start" "ghas '^\\[recent left\\] .*$PL/dirA'"
  gui WINSCP_UITEST="nav|left|$PL;nav|left|$PL/e2e-nope;print|left"
  chk "a local directory that does not exist: an error, the panel stays where it was" "ghas 'does not exist' && ghas '^\\[panel left\\] $PL\$'"
  gui WINSCP_UITEST="nav|left|$PL//dirA/;print|left"
  chk "a typed path is tidied (repeated / trailing slashes)" "ghas '^\\[panel left\\] $PL/dirA\$'"
  gui WINSCP_DIALOG_SHOTS=$SH WINSCP_DIALOG_SET="opendir.path=$PL/dirA" WINSCP_DIALOG_ACCEPT=opendir WINSCP_UITEST="nav|left|$PL;opendir|left;print|left"
  chk "Open Directory dialog" "[ -s $SH/opendir.png ] && ghas '^\\[panel left\\] $PL/dirA\$'"
  gui $AC WINSCP_DIALOG_SET="opendir.path=$RP/sub/deep" WINSCP_DIALOG_ACCEPT=opendir WINSCP_UITEST="opendir|right;print|right"
  chk "Open Directory on the remote panel" "ghas '^\\[panel right\\] $RP/sub/deep\$' && ghas 'd.txt |'"
  gui WINSCP_UITEST="nav|left|$PL;bookmark|left;nav|left|$PL/dirA;bookmark|left;bookmark|left;bookmarks"
  chk "bookmarks: added once each" "ghas '^\\[bookmarks\\] $PL , $PL/dirA\$'"
  fi

  if part properties; then
  echo "== panels: Properties"
  PA="WINSCP_DIALOG_ACCEPT=properties"
  gui $AC WINSCP_DIALOG_SHOTS=$SH WINSCP_DIALOG_SET="properties.octal=600" $PA WINSCP_UITEST="$N;select|right|r1.txt;props|right"
  chk "Properties dialog: permissions of a remote file" "[ -s $SH/properties.png ] && [ \"\$(perm $HP/r1.txt)\" = 600 ]"
  gui $AC WINSCP_DIALOG_SET="properties.octal=9z" $PA WINSCP_UITEST="$N;select|right|r1.txt;props|right"
  chk "Properties dialog refuses an invalid value; nothing changes" "ghas 'three or four octal digits' && [ \"\$(perm $HP/r1.txt)\" = 600 ]"
  gui $AC $PA WINSCP_UITEST="$N;select|right|r2.log;props|right"
  chk "Properties accepted without a change does nothing" "[ $RC -eq 0 ] && [ \"\$(perm $HP/r2.log)\" = 644 ] && ! ghas 'could not be changed'"
  gui $AC WINSCP_DIALOG_SET="properties.octal=640" $PA WINSCP_UITEST="$N;select|right|r1.txt, r2.log;props|right"
  chk "Properties of two files at once" "[ \"\$(perm $HP/r1.txt)\" = 640 ] && [ \"\$(perm $HP/r2.log)\" = 640 ]"
  gui $AC WINSCP_DIALOG_SET="properties.octal=640;properties.recursive=1;properties.addx=1" $PA WINSCP_UITEST="$N;select|right|sub;props|right"
  chk "Properties of a directory, recursively, adding x to directories" \
      "[ \"\$(perm $HP/sub)\" = 750 ] && [ \"\$(perm $HP/sub/n.txt)\" = 640 ] && [ \"\$(perm $HP/sub/deep)\" = 750 ] && [ \"\$(perm $HP/sub/deep/d.txt)\" = 640 ]"
  gui $AC WINSCP_DIALOG_SET="properties.octal=700" $PA WINSCP_UITEST="$N;select|right|sub;props|right"
  chk "Properties of a directory, not recursively: its contents are left alone" "[ \"\$(perm $HP/sub)\" = 700 ] && [ \"\$(perm $HP/sub/n.txt)\" = 640 ]"
  chmod 755 "$HP/sub"
  gui $AC WINSCP_DIALOG_SET="properties.group=1000" $PA WINSCP_UITEST="nav|right|/tmp;mkdir|right|e2e-gp;select|right|e2e-gp;props|right;columns|right;select|right|e2e-gp;props|right;select|right|e2e-gp;delete|right"
  chk "Properties dialog: change the group (numeric id)" "ghas '^\\[mkdir\\] ok' && ghas '^  e2e-gp | .* | winscp | users\$' && ! ghas 'could not be changed'"
  gui $AC WINSCP_DIALOG_DUMP=1 WINSCP_DIALOG_SHOTS=$SH WINSCP_UITEST="nav|right|/opt/e2e-grp;select|right|a.txt;props|right"; cp "$SH/properties.png" "$SH/properties-owner-group.png" 2>/dev/null
  chk "Properties dialog: owner and group are drop-down lists of the known ones, shown as \"name [id]\"" \
      "ghas '^\[field\] properties.owner=<winscp \[[0-9]*\]> items=<.*winscp \[[0-9]*\].*>\$' && ghas '^\[field\] properties.group=<users \[1000\]> items=<.*>\$' && ghas 'properties.group=.*items=<.*root \[0\].*>' && ghas 'properties.group=.*items=<.*users \[1000\].*>'"
  gui $AC WINSCP_DIALOG_DUMP=1 WINSCP_UITEST="nav|right|/opt/e2e-grp;select|right|a.txt, b.txt;props|right"
  chk "Properties of files of different groups: the group is left empty, the shared owner is shown" \
      "ghas '^\[field\] properties.group=<> ' && ghas '^\[field\] properties.owner=<winscp \['"
  gui $AC WINSCP_DIALOG_DUMP=1 WINSCP_UITEST="nav|left|$PL;select|left|a.txt;props|left"
  chk "Properties of a local file: owner and group are shown, not editable" "ghas '^\[field\] properties.ownerView=<..*>' && ghas '^\[field\] properties.groupView=<..*>' && ! ghas 'properties.owner='"
  gui $AC WINSCP_DIALOG_SET="properties.group=users [1000]" $PA WINSCP_UITEST="nav|right|/tmp;mkdir|right|e2e-gn;select|right|e2e-gn;props|right;columns|right;select|right|e2e-gn;delete|right"
  chk "Properties dialog: choosing \"users [1000]\" changes the group" "ghas '^  e2e-gn | .* | winscp | users\$' && ! ghas 'could not be changed'"
  gui $AC WINSCP_DIALOG_SET="properties.group=" $PA WINSCP_UITEST="nav|right|/tmp;mkdir|right|e2e-ge;select|right|e2e-ge;props|right;select|right|e2e-ge;delete|right"
  chk "Properties dialog: an emptied group field leaves the group as it is" "! ghas 'could not be changed' && ! ghas '\[dialog\] Properties'"
  # as root (port 2225), through the dialog: the owner, and the group of two files of different owners
  RO="port=2225 user=root pass=rootpw789"; RAC="WINSCP_AUTOCONNECT=127.0.0.1:2225:root:rootpw789:sftp"
  tmo 60 "$C" $RO -- "ls|/tmp" "rm|e2e-rgui" > /dev/null 2>&1
  tmo 60 "$C" $RO -- "ls|/tmp" "mkdir|e2e-rgui" "put|$PL/a.txt|/tmp/e2e-rgui" "put|$PL/b.txt|/tmp/e2e-rgui" "ls|/tmp/e2e-rgui" "props|b.txt|owner=65534" > /dev/null 2>&1
  gui $RAC WINSCP_DIALOG_DUMP=1 WINSCP_DIALOG_SET="properties.owner=nobody [65534]" $PA WINSCP_UITEST="nav|right|/tmp/e2e-rgui;select|right|a.txt;props|right;columns|right"
  chk "Properties dialog as root: change the owner (\"nobody [65534]\" from the list)" \
      "ghas '^\[field\] properties.owner=<nobody \[65534\]> items=<.*nobody \[65534\].*>' && ghas 'properties.owner=.*items=<.*root \[0\].*>' && ghas '^  a.txt | .* | nobody | root\$' && ! ghas 'could not be changed'"
  tmo 60 "$C" $RO -- "ls|/tmp/e2e-rgui" "props|a.txt|owner=0" > /dev/null 2>&1
  gui $RAC WINSCP_DIALOG_DUMP=1 WINSCP_DIALOG_SET="properties.group=users [1000]" $PA WINSCP_UITEST="nav|right|/tmp/e2e-rgui;select|right|a.txt, b.txt;props|right;columns|right"
  chk "Properties dialog as root: two files of different owners, group changed - the owner field is empty and each keeps its owner" \
      "ghas '^\[field\] properties.owner=<> ' && ghas '^  a.txt | .* | root | users\$' && ghas '^  b.txt | .* | nobody | users\$' && ! ghas 'could not be changed'"
  gui $RAC WINSCP_DIALOG_SET="properties.owner=4294967296" $PA WINSCP_UITEST="nav|right|/tmp/e2e-rgui;select|right|b.txt;props|right;columns|right"
  chk "Properties dialog as root: 4294967296 is refused (it is not uid 0)" "ghas 'by UID only' && ghas '^  b.txt | .* | nobody | users\$'"
  tmo 60 "$C" $RO -- "ls|/tmp" "rm|e2e-rgui" > /dev/null 2>&1
  gui $AC WINSCP_DIALOG_SET="properties.group=e2e-nogroup" $PA WINSCP_UITEST="nav|right|/tmp;mkdir|right|e2e-gq;select|right|e2e-gq;props|right;select|right|e2e-gq;delete|right"
  chk "Properties dialog: a group name the SFTP session cannot translate is refused with an explanation" "ghas 'by UID only'"
  gui $AC WINSCP_DIALOG_SET="properties.owner=root" $PA WINSCP_UITEST="nav|right|/tmp;mkdir|right|e2e-ow;select|right|e2e-ow;props|right;select|right|e2e-ow;delete|right;print|right"
  chk "Properties dialog: a refused owner change is reported" "ghas 'could not be changed' && ! ghas 'e2e-ow/'"
  gui WINSCP_DIALOG_SET="properties.octal=600" $PA WINSCP_UITEST="nav|left|$PL;select|left|b.txt;props|left"
  chk "Properties of a local file" "[ \"\$(perm $PL/b.txt)\" = 600 ]"
  gui WINSCP_AUTOCONNECT=127.0.0.1:8087:winscp:winscp123:dav WINSCP_DIALOG_SHOTS=$SH WINSCP_DIALOG_SET="properties.octal=600" $PA WINSCP_UITEST="mkdir|right|e2e-pp;select|right|e2e-pp;props|right;select|right|e2e-pp;delete|right;print|right"
  chk "Properties on a server without permissions (WebDAV): nothing is sent, no error" "[ $RC -eq 0 ] && ! ghas 'could not be changed' && ! ghas 'e2e-pp/'"
  fi

  if part links; then
  echo "== panels: links, duplicate, move"
  gui $AC WINSCP_DIALOG_SHOTS=$SH WINSCP_DIALOG_SET="link.name=nl ñ" WINSCP_DIALOG_ACCEPT=link WINSCP_UITEST="$N;select|right|r1.txt;newlink|right;columns|right"
  chk "Add Link dialog: a symbolic link to the selected remote file" "[ -s $SH/link.png ] && [ \"\$(readlink \"$HP/nl ñ\")\" = r1.txt ] && ghas '^  nl ñ | '"
  gui $AC WINSCP_DIALOG_ACCEPT=link WINSCP_UITEST="$N;select|right|r1.txt;newlink|right"
  chk "Add Link dialog refuses an empty name" "ghas 'Enter the name of the link'"
  gui $AC WINSCP_DIALOG_SET="link.name=r2.log" WINSCP_DIALOG_ACCEPT=link WINSCP_UITEST="$N;select|right|r1.txt;newlink|right"
  chk "a link over an existing file is an error" "ghas 'Error creating link' && [ ! -L $HP/r2.log ]"
  gui $AC WINSCP_UITEST="$N;mklink|right|hl|$RP/r1.txt|hard"
  chk "hard link on the server" "[ $HP/hl -ef $HP/r1.txt ]"
  gui WINSCP_DIALOG_SET="link.name=ll" WINSCP_DIALOG_ACCEPT=link WINSCP_UITEST="nav|left|$PL;select|left|a.txt;newlink|left;columns|left"
  chk "a symbolic link in the local panel" "[ \"\$(readlink $PL/ll)\" = a.txt ] && ghas '^  ll | .* | Symbolic link | '"
  gui WINSCP_UITEST="nav|left|$PL;mklink|left|lh|a.txt|hard;mklink|left|a.txt|b.txt"
  chk "a local hard link; a link over an existing name is an error" "[ $PL/lh -ef $PL/a.txt ] && ghas 'Error creating link'"

  gui $AC WINSCP_DIALOG_SHOTS=$SH WINSCP_DIALOG_SET="duplicate.target=$RP/r1 copy ñ.txt" WINSCP_DIALOG_ACCEPT=duplicate WINSCP_UITEST="$N;select|right|r1.txt;duplicate|right;print|right"
  chk "Duplicate dialog: a remote file under a new name" "[ -s $SH/duplicate.png ] && cmp -s $HP/r1.txt \"$HP/r1 copy ñ.txt\" && ghas 'r1 copy ñ.txt |'"
  gui $AC WINSCP_DIALOG_ACCEPT=duplicate WINSCP_UITEST="$N;select|right|r1.txt;duplicate|right"
  chk "Duplicate onto itself is an error" "ghas 'same file'"
  gui $AC WINSCP_DIALOG_SET="duplicate.target=$RP/sub" WINSCP_DIALOG_ACCEPT=duplicate WINSCP_UITEST="$N;select|right|r1.txt, r2.log;duplicate|right"
  chk "Duplicate two files into another directory" "cmp -s $HP/r1.txt $HP/sub/r1.txt && cmp -s $HP/r2.log $HP/sub/r2.log"
  gui WINSCP_DIALOG_SET="duplicate.name=a2.txt" WINSCP_DIALOG_ACCEPT=duplicate WINSCP_UITEST="nav|left|$PL;select|left|a.txt;duplicate|left"
  chk "Duplicate a local file" "cmp -s $PL/a.txt $PL/a2.txt"
  echo inner > "$PL/dirA/in.txt"
  gui WINSCP_DIALOG_SET="duplicate.name=dirB" WINSCP_DIALOG_ACCEPT=duplicate WINSCP_UITEST="nav|left|$PL;select|left|dirA;duplicate|left"
  chk "Duplicate a local directory tree" "diff -r $PL/dirA $PL/dirB >/dev/null"
  gui WINSCP_DIALOG_SET="duplicate.name=b.txt" WINSCP_DIALOG_ACCEPT=duplicate WINSCP_UITEST="nav|left|$PL;select|left|a.txt;duplicate|left"
  chk "Duplicate never overwrites an existing local file" "ghas 'already exists' && [ \"\$(cat $PL/b.txt)\" = two22 ]"
  gui WINSCP_DIALOG_SET="duplicate.target=$PL/dirA/x;duplicate.name=dirA" WINSCP_DIALOG_ACCEPT=duplicate WINSCP_UITEST="nav|left|$PL;select|left|dirA;duplicate|left"
  chk "a local directory is not duplicated into itself" "ghas 'does not exist\\|into itself' && [ ! -e $PL/dirA/x ]"

  gui $AC WINSCP_DIALOG_SHOTS=$SH WINSCP_DIALOG_SET="moveto.target=$RP/sub/deep;moveto.name=r2 moved.log" WINSCP_DIALOG_ACCEPT=moveto WINSCP_UITEST="$N;select|right|r2.log;moveto|right;print|right"
  chk "Move To dialog: a remote file into another directory under a new name" "[ -s $SH/moveto.png ] && [ ! -e $HP/r2.log ] && [ \"\$(cat \"$HP/sub/deep/r2 moved.log\")\" = r2 ] && ! ghas '  r2.log |'"
  gui $AC WINSCP_DIALOG_SET="moveto.target=$RP/sub/deep" WINSCP_DIALOG_ACCEPT=moveto WINSCP_UITEST="$N;select|right|sub;moveto|right"
  chk "a remote directory is not moved into itself" "ghas 'into itself' && [ -d $HP/sub/deep ]"
  gui WINSCP_DIALOG_SET="moveto.target=$PL/dirA" WINSCP_DIALOG_ACCEPT=moveto WINSCP_UITEST="nav|left|$PL;select|left|c.md, old.bak;moveto|left;print|left"
  chk "Move To: two local files into a subdirectory" "[ -f $PL/dirA/c.md ] && [ -f $PL/dirA/old.bak ] && [ ! -e $PL/c.md ] && ! ghas '  old.bak |'"
  fi

  if part rename; then
  echo "== panels: rename (F2) onto an existing name"
  echo keepme > "$PL/rn-target.txt"; echo src > "$PL/rn-src.txt"
  gui WINSCP_UITEST="nav|left|$PL;select|left|rn-src.txt;rename|left|rn-target.txt"
  chk "local: never replaces an existing file (the name is taken)" "ghas 'already exists' && [ \"\$(cat $PL/rn-target.txt)\" = keepme ] && [ -f $PL/rn-src.txt ]"
  mkdir -p "$HP/rn-dir"; echo keep > "$HP/rn-dir/inside.txt"; echo rs > "$HP/rn-src.txt"
  gui $AC WINSCP_QUERY_ANSWER=No WINSCP_UITEST="$N;select|right|rn-src.txt;rename|right|rn-dir"
  chk "remote: WinSCP's question ('All files in the target directory will be deleted!'), No keeps the directory" \
      "ghas 'query.*already exists' && ! ghas 'rename. Rename failed' && [ -f $HP/rn-dir/inside.txt ] && [ -f $HP/rn-src.txt ]"
  gui $AC WINSCP_UITEST="$N;select|right|rn-src.txt;rename|right|rn-new.txt"
  chk "remote: rename to a free name, no question" "! ghas 'query' && [ -f $HP/rn-new.txt ] && [ ! -e $HP/rn-src.txt ]"
  fi

  if part tree; then
  echo "== panels: renaming a directory in the tree"
  TR="$W/tr"; trset() { rm -rf "$TR"; mkdir -p "$TR/one/in/deep" "$TR/three" "$TR/zeta"; echo i > "$TR/one/in/i.txt"; echo z > "$TR/zeta/z.txt"; }
  T1="tree|left;tree|left|open|$TR;tree|left|open|$TR/one"
  trset; gui WINSCP_UITEST="nav|right|$TR/one/in;nav|left|$TR/one;press|Ctrl+Alt+T;$T1;tree|left|slowclick|$TR/one;shot|$SH/tree-rename.png;tree|left|type|two;tree|left;paths;nav|left|$TR;up|right;paths"
  chk "a slow second click on the name: the directory is renamed with what is in it, and both panels go on in it" "[ \"\$(cat $TR/two/in/i.txt)\" = i ] && [ ! -e $TR/one ] && ghas '^.paths. left=.*$TR/two> right=<$TR/two/in>' && ghas '^.paths. .*right=<$TR/two>'"
  chk "...in the tree at the place of its new name, with what was open in it" "grep -a '^.tree left' $GO | tail -1 | grep -q 'tr+; *three-; *two+\*; *in-; *zeta-'"
  trset; gui WINSCP_UITEST="nav|left|$TR/one;press|Ctrl+Alt+T;tree|left|click|$TR/one;press|F2;tree|left|escape|x;tree|left|doubleclick|$TR/one;tree|left|slowclick|/;paths"
  chk "Escape does not rename; a double click and the root have no field" "[ -d $TR/one ] && [ ! -e $TR/x ] && ghas 'tree. doubleclick.*: no' && ghas 'tree. slowclick /: no'"
  trset; gui WINSCP_MESSAGE_OK=1 WINSCP_UITEST="nav|left|$TR/one;press|Ctrl+Alt+T;tree|left|click|$TR/one;press|F2;tree|left|type|zeta;tree|left|type|a/b;tree|left|type|four;paths"
  chk "a name that is taken, or with a slash: refused, nothing is replaced, and it can be corrected" "ghas 'already exists' && ghas 'cannot contain' && [ \"\$(cat $TR/zeta/z.txt)\" = z ] && [ -f $TR/four/in/i.txt ] && ghas 'left=<$TR/four>'"
  trset; chmod 555 "$TR"; gui WINSCP_MESSAGE_OK=1 WINSCP_UITEST="nav|left|$TR/one;press|Ctrl+Alt+T;tree|left|click|$TR/one;press|F2;tree|left|type|five;tree|left|escape;paths"; chmod 755 "$TR"
  chk "one that may not be renamed: said, and the panel stays" "ghas 'Error renaming' && [ -d $TR/one ] && ghas 'left=<$TR/one>'"
  gui $AC WINSCP_UITEST="$N;press|Ctrl+Alt+T;tree|right|slowclick|$RP;tree|right"
  chk "the tree of the server is read-only, as in WinSCP" "ghas 'tree. slowclick $RP: no' && [ -d $HP ]"
  rm -rf "$TR"
  fi

  if part reconnect; then
  echo "== panels: reconnect"
  gui $AC WINSCP_UITEST="endurance|5000|200|60000|0;$N;dropsession;nav|right|$RP/sub;wait|600;print|right;mainstatus;tabs"
  chk "a lost session gets WinSCP's Reconnect (pressed by itself); the tab and the directory come back" \
      "ghas 'connection to the server was lost. \\[Reconnect|OK\\] -> Reconnect' && ghas '^\\[panel right\\] $RP\$' && ghas '  r1.txt\\|  rl ' && ghas \"protocol='SFTP-\" && ghas 'tabs\\] count=1 current=0 engine-active=0'"
  gui $AC WINSCP_UITEST="endurance|5000|200|60000|0;$N;nav|left|$PL/dirA;dropsession;select|right|rl;xfer|right;waitidle;wait|600;select|right|rl;xfer|right;waitidle;print|left"
  chk "a transfer that fails because the session is gone offers the reconnect; the next transfer works" "ghas 'connection to the server was lost. \\[Reconnect|OK\\] -> Reconnect' && [ \"\$(cat $PL/dirA/rl 2>/dev/null)\" = r1 ]"
  gui $AC WINSCP_UITEST="endurance|5000|200|60000|0;connect|127.0.0.1:2224:jumper:jump456:sftp;tabs;dropsession;nav|right|/config/logs;wait|600;tabs;tab|0;print|right"
  chk "reconnecting the second tab leaves the first one alone" \
      "ghas 'connection to the server was lost. \\[Reconnect|OK\\] -> Reconnect' && [ \$(gcount 'tabs\\] count=2 current=1 engine-active=1') = 2 ] && ghas '^\\[panel right\\] /config\$'"
  if docker exec freescp-e2e-jump true >/dev/null 2>&1; then
    # (only this session's processes, which have a command line of their own. Other sections use this server at the same time.)
    ( sleep 4; docker exec freescp-e2e-jump sh -c 'for p in $(pgrep -f "^/usr/lib/ssh/sftp-server -d /config"); do kill $p $(cut -d" " -f4 /proc/$p/stat) && echo dropped; done' ) > "$W/drop.txt" 2>&1 &
    gui WINSCP_UITEST="endurance|5000|200|60000|0;savesite|e2e-drop|127.0.0.1:2224:jumper:jump456;siteopts|e2e-drop|sftpServer=/usr/lib/ssh/sftp-server -d /config;connectsite|e2e-drop;print|right;wait|7000;nav|right|/config/logs;wait|1500;nav|right|/config/logs;print|right;mainstatus;deletesite|e2e-drop"
    wait
    chk "the server drops the connection for real: noticed at the next action, reconnected" \
        "grep -q dropped $W/drop.txt && ghas 'connection to the server was lost. \\[Reconnect|OK\\] -> Reconnect' && ghas '^\\[panel right\\] /config/logs\$' && ghas \"protocol='SFTP-\""
  else skip "connection dropped by the server (docker exec not available)"; fi
  fi

  if part keep-options; then
  echo "== panels: the options of keep remote directory up to date"
  KL="$W/keepo"; KR=/config/e2e-keepo; HK="$DATA/sshhome/e2e-keepo"; KN="nav|left|$KL;nav|right|$KR"
  ksetup() { chmod -R a+rwX "$HK" 2>/dev/null; rm -rf "$KL" "$HK"; mkdir -p "$KL/sub" "$HK"; for f in a.txt b.txt c.txt sub/s.txt; do echo "$f" > "$KL/$f"; done; cp -R "$KL/." "$HK/"; chmod -R a+rwX "$HK"
    find "$KL" "$HK" -type f -exec touch -t 202601021530 {} +; }       # (a change within the second of the copy is none: only times are compared)
  watching() { until_true 30 "grep -aqs '^.keep.*Watching' $GO"; }
  ksetup; : > "$GO"; ( watching; echo new >> "$KL/a.txt"; echo new >> "$KL/b.txt"; rm "$KL/c.txt"; echo new > "$KL/d.txt" ) &
  gui $AC WINSCP_KEEP_UNTIL="Upload  a.txt" WINSCP_KEEP_MS=30000 WINSCP_DIALOG_SHOTS=$SH WINSCP_DIALOG_SET="keepuptodate.selected=1;keepuptodate.delete=1;keepuptodate.same=1" WINSCP_UITEST="$KN;select|left|a.txt;keepuptodate"; wait
  chk "'Selected files only': nothing else is uploaded, or deleted" "[ $RC -eq 0 ] && cmp -s $KL/a.txt $HK/a.txt && [ \"\$(cat $HK/b.txt)\" = b.txt ] && [ -f $HK/c.txt ] && [ ! -e $HK/d.txt ]"
  ksetup; chmod 555 "$HK"; settle; : > "$GO"; ( watching; echo new > "$KL/new.txt" ) &
  gui $AC WINSCP_KEEP_UNTIL="Stopped" WINSCP_KEEP_MS=20000 WINSCP_DIALOG_SET="keepuptodate.continue=0" WINSCP_UITEST="$KN;keepuptodate"; wait
  chk "an error stops it, and is said" "[ $RC -eq 0 ] && ghas '^.keep.*Error' && ghas 'Watching has stopped because of an error' && [ \$(grep -ac '^.keep.*Error' $GO) = 1 ]"
  : > "$GO"; rm -f "$KL/new.txt"; ( watching; echo new > "$KL/new.txt"; until_true 20 "grep -aqs '^.keep.*Error' $GO"; chmod 777 "$HK" ) &
  gui $AC WINSCP_KEEP_UNTIL="Upload  new.txt" WINSCP_KEEP_MS=40000 WINSCP_DIALOG_SET="keepuptodate.continue=1" WINSCP_UITEST="$KN;keepuptodate"; wait
  chk "'Continue on error': it goes on, and tries again" "[ $RC -eq 0 ] && ghas '^.keep.*Error' && ! ghas 'has stopped because' && [ -f $HK/new.txt ]"
  if [ "$(uname)" = Darwin ]; then
    ksetup; python3 -c 'import os, sys, unicodedata
for d, f in ((sys.argv[1], "NFD"), (sys.argv[2], "NFC")): open(os.path.join(d, unicodedata.normalize(f, "café.txt")), "w").write("old")' "$KL" "$HK"; find "$KL" "$HK" -name 'caf*' -exec touch -t 202601021530 {} +; settle
    : > "$GO"; ( watching; for f in "$KL"/caf*; do echo new >> "$f"; done ) &
    gui $AC WINSCP_KEEP_UNTIL="Upload  caf" WINSCP_KEEP_MS=15000 WINSCP_DIALOG_SET="keepuptodate.selected=1;keepuptodate.continue=1" WINSCP_UITEST="$KN;select|left|caf*;keepuptodate"; wait
    chk "a selected name with an accent, written differently on the two sides: it is the same file" "ghas '(1 entries)' && [ \$(ls $HK | grep -c '^caf') = 1 ] && grep -q new $HK/caf*"
  fi
  # (the first run has ticked "Use same options next time", the others have not)
  gui WINSCP_UITEST="showsetting|keepuptodate/delete;showsetting|keepuptodate/continueOnError"; chk "only what is to be kept is kept" "[ \$(grep -ac true $GO) = 1 ]"
  rm -rf "$KL"; chmod -R a+rwX "$HK"; rm -rf "$HK"
  fi

  if part keep; then
  echo "== panels: keep remote directory up to date"
  KL="$W/keep"; KR=/config/e2e-keep; HK="$DATA/sshhome/e2e-keep"
  keepsetup() { rm -rf "$KL" "$HK"; mkdir -p "$KL/sub" "$HK"; echo a > "$KL/a.txt"; echo g > "$KL/gone.txt"; echo s > "$KL/sub/s.txt"; cp -R "$KL/." "$HK/"; chmod -R a+rwX "$HK"; }
  KN="nav|left|$KL;nav|right|$KR;keepuptodate"
  keepsetup
  : > "$GO"; ( until_true 30 "grep -aqs '^.keep.*Watching' $GO"; sleep 1; echo new > "$KL/new ñ.txt"; sleep 3; echo changed >> "$KL/a.txt"; mkdir -p "$KL/nd/deep"; echo x > "$KL/nd/deep/x.txt"; rm "$KL/gone.txt"; echo s2 >> "$KL/sub/s.txt" ) &
  gui $AC WINSCP_KEEP_UNTIL="Upload  new ñ.txt|Delete remote  gone.txt|Upload  sub/s.txt|Upload  nd" WINSCP_KEEP_MS=40000 WINSCP_DIALOG_SHOTS=$SH WINSCP_DIALOG_SET="keepuptodate.delete=1" WINSCP_UITEST="$KN;print|right"
  wait
  chk "local changes are reflected on the server while watching: new, modified, new tree, deleted (with 'Delete files')" \
      "[ $RC -eq 0 ] && diff -r $KL $HK >/dev/null && ghas 'Upload  new ñ.txt' && ghas 'Delete remote  gone.txt' && ghas 'Upload  sub/s.txt' && ghas 'Stopped' && [ -s $SH/keepuptodate.png ]"
  chk "afterwards the remote panel shows the new state" "ghas '  nd/ |' && ! ghas '  gone.txt |'"
  keepsetup
  : > "$GO"; ( until_true 30 "grep -aqs '^.keep.*Watching' $GO"; sleep 1; rm "$KL/gone.txt"; echo new > "$KL/new.txt" ) &
  gui $AC WINSCP_KEEP_UNTIL="Upload  new.txt" WINSCP_KEEP_MS=40000 WINSCP_DIALOG_SET="keepuptodate.delete=0" WINSCP_UITEST="$KN"
  wait
  chk "without 'Delete files' a file removed locally stays on the server" "[ -f $HK/gone.txt ] && [ -f $HK/new.txt ] && ! ghas 'Delete remote'"
  keepsetup
  : > "$GO"; ( until_true 30 "grep -aqs '^.keep.*Watching' $GO"; sleep 1; echo deep >> "$KL/sub/s.txt"; echo top > "$KL/top.txt" ) &
  gui $AC WINSCP_KEEP_UNTIL="Upload  top.txt" WINSCP_KEEP_MS=40000 WINSCP_DIALOG_SET="keepuptodate.subdirs=0" WINSCP_UITEST="$KN"
  wait
  # (failed once in some 150 runs, with "Upload top.txt" in the log: what both sides of the shared directory saw then)
  SEEN="$(ls "$HK" 2>&1 | tr '\n' ' ')<$(cat "$HK/sub/s.txt" 2>&1)>"
  if [ ! -f "$HK/top.txt" ] || [ "$(cat "$HK/sub/s.txt")" != s ]; then SEEN="$SEEN in the container: $(docker exec freescp-e2e-sshd sh -c 'ls -la /config/e2e-keep; cat /config/e2e-keep/sub/s.txt' 2>&1 | tr '\n' ' ')"; fi
  chk "without 'Update subdirectories' only the directory's own files are watched ($SEEN)" "[ -f $HK/top.txt ] && [ \"\$(cat $HK/sub/s.txt)\" = s ]"
  keepsetup; echo pre > "$KL/pre-existing.txt"
  gui $AC WINSCP_KEEP_UNTIL="Upload  pre-existing.txt" WINSCP_KEEP_MS=20000 WINSCP_DIALOG_SET="keepuptodate.initial=1;keepuptodate.subdirs=1" WINSCP_UITEST="$KN"
  chk "'Synchronize when starting' uploads what already differs" "[ \"\$(cat $HK/pre-existing.txt 2>/dev/null)\" = pre ] && ghas 'Upload  pre-existing.txt'"
  keepsetup; echo pre > "$KL/pre-existing.txt"
  gui $AC WINSCP_KEEP_MS=6000 WINSCP_DIALOG_SET="keepuptodate.initial=0" WINSCP_UITEST="$KN"
  chk "without it, what already differs is left alone until it changes" "[ ! -e $HK/pre-existing.txt ]"
  keepsetup; mkdir "$HK/empty"; mkdir -p "$KL/empty" "$KL/there/in"; chmod 777 "$HK/empty"
  find "$KL" "$HK" -type f -exec touch -t 202601021530 {} +       # (a change within the second of the copy is none: only times are compared)
  : > "$GO"; ( until_true 30 "grep -aqs '^.keep.*Watching' $GO"; echo new > "$KL/new.txt"; echo new > "$KL/empty/e.txt"; echo new > "$KL/there/in/x.txt"; mkdir "$KL/nd"; echo y > "$KL/nd/y.txt"; echo changed >> "$KL/sub/s.txt"; rm "$KL/gone.txt" ) &
  gui $AC WINSCP_KEEP_UNTIL="Upload  sub/s.txt|Delete remote  gone.txt" WINSCP_KEEP_MS=40000 WINSCP_DIALOG_SET="keepuptodate.existing=1;keepuptodate.delete=1;keepuptodate.initial=0;keepuptodate.same=1" WINSCP_UITEST="$KN"
  wait
  chk "'Existing files only': what is on the server is updated and deleted, no file and no directory is made" \
      "grep -q changed $HK/sub/s.txt && [ ! -e $HK/gone.txt ] && [ ! -e $HK/new.txt ] && [ ! -e $HK/nd ] && [ ! -e $HK/there ] && [ -z \"\$(ls $HK/empty)\" ] && ! ghas 'keep.*Error'"
  : > "$GO"; ( until_true 30 "grep -aqs '^.keep.*Watching' $GO"; echo more > "$KL/there/in/x.txt"; echo again >> "$KL/a.txt" ) &
  gui $AC WINSCP_KEEP_UNTIL="Upload  a.txt" WINSCP_KEEP_MS=40000 WINSCP_DIALOG_SET="keepuptodate.initial=0" WINSCP_UITEST="$KN"
  wait
  chk "...it is remembered, as 'Use same options next time' says; a change in a directory the server does not have is no error" "grep -q again $HK/a.txt && [ ! -e $HK/there ] && ! ghas 'keep.*Error'"
  keepsetup
  gui $AC WINSCP_KEEP_MS=4000 WINSCP_DIALOG_SET="keepuptodate.remote=/config/e2e-keep-nope;keepuptodate.delete=1;keepuptodate.initial=1" WINSCP_UITEST="$KN"
  chk "a remote directory that cannot be opened: refused, nothing is watched or uploaded" "ghas 'cannot be opened' && ! ghas 'Watching' && [ ! -e $DATA/sshhome/e2e-keep-nope ]"
  gui $AC WINSCP_KEEP_MS=4000 WINSCP_DIALOG_SET="keepuptodate.local=$W/e2e-keep-nope" WINSCP_UITEST="$KN"
  chk "a local directory that does not exist: refused" "ghas 'does not exist' && ! ghas 'Watching'"
  gui WINSCP_KEEP_MS=3000 WINSCP_UITEST="keepuptodate"
  chk "without a session it says so" "ghas 'Connect a remote session first'"
  KF="$DATA/ftphome/e2e-keep"; rm -rf "$KL" "$KF"; mkdir -p "$KL" "$KF"; chmod 777 "$KF"; echo a > "$KL/a.txt"
  : > "$GO"; ( until_true 30 "grep -aqs '^.keep.*Watching' $GO"; sleep 1; echo f1 > "$KL/f1.txt"; mkdir "$KL/fd"; echo f2 > "$KL/fd/f2.txt" ) &
  gui WINSCP_AUTOCONNECT=127.0.0.1:21:winscp:winscp123:ftp WINSCP_KEEP_UNTIL="Upload  f1.txt|Upload  fd" WINSCP_KEEP_MS=40000 WINSCP_DIALOG_SET="keepuptodate.initial=1;keepuptodate.delete=0;keepuptodate.existing=0" WINSCP_UITEST="nav|left|$KL;nav|right|/home/winscp/e2e-keep;keepuptodate"
  wait
  chk "the same over FTP" "[ \"\$(cat $KF/a.txt 2>/dev/null)\" = a ] && [ \"\$(cat $KF/f1.txt 2>/dev/null)\" = f1 ] && [ \"\$(cat $KF/fd/f2.txt 2>/dev/null)\" = f2 ]"
  rm -rf "$HK" "$KF" 2>/dev/null
  fi

  if part server; then
  echo "== panels: server information, icons"
  gui $AC WINSCP_UITEST="sessioninfo"
  chk "Server and Protocol Information: protocol, encryption, capabilities" \
      "ghas '^File transfer protocol: SFTP-' && ghas '^Encryption algorithm' && ghas '^Can create symbolic link: Yes' && ghas '^Can check available space: Yes'"
  for t in 0 1 2; do rm -f "$SH/sessioninfo.png"; gui $AC WINSCP_DIALOG_SHOTS=$SH WINSCP_INFO_TAB=$t WINSCP_UITEST="sessioninfo|dialog"; cp "$SH/sessioninfo.png" "$SH/sessioninfo-$t.png" 2>/dev/null; done
  chk "Server and Protocol Information dialog renders (all three pages)" "[ -s $SH/sessioninfo-0.png ] && [ -s $SH/sessioninfo-1.png ] && [ -s $SH/sessioninfo-2.png ]"
  gui WINSCP_UITEST="sessioninfo|dialog"
  chk "Server and Protocol Information without a session says so" "ghas 'Connect a remote session first'"
  gui WINSCP_UITEST="icons|$SH/icons.png"
  chk "every toolbar icon draws something" "[ -s $SH/icons.png ] && ghas '^\\[icons\\] [4-9][0-9] blank=0\$'"
  gui $AC WINSCP_UITEST="$N;wait|300;shot|$SH/main-panels.png"
  chk "main window renders with a session open" "[ $RC -eq 0 ] && [ -s $SH/main-panels.png ]"
  rm -rf "$HP"
  unset QT_QPA_PLATFORM WINSCP_NO_AUTOLOGIN
  echo "  (screenshots: $SH)"
  fi
fi

#==============================================================================================
if want editor; then
  # parts: offscreen encoding
  SH="$W/shots"; GO="$W/gui.out"; mkdir -p "$SH"
  export QT_QPA_PLATFORM=offscreen WINSCP_NO_AUTOLOGIN=1
  AC="WINSCP_AUTOCONNECT=127.0.0.1:2223:winscp:winscp123:sftp"
  gui() { tmo 120 env "$@" "$APP" > "$GO" 2>&1; RC=$?; cp "$GO" "$OUT"; }
  ghas() { grep -aq -- "$1" "$GO"; }
  gcount() { grep -ac -- "$1" "$GO"; }
  ED="$W/ed"; rm -rf "$ED"; mkdir -p "$ED"
  printf 'se\xf1or\r\nl\xednea dos\r\ncon\ttab y nbsp\xa0aqu\xed\r\n' > "$ED/latin.txt"
  printf '\xef\xbb\xbfbom line\nsegunda \xc3\xb1\n' > "$ED/bom.txt"
  printf 'plain\nutf8 \xc3\xb1 \xe6\xb5\x8b nbsp\xc2\xa0x\n' > "$ED/utf8.txt"
  printf '\xff\xfeh\x00i\x00\r\x00\n\x00' > "$ED/u16.txt"
  printf 'no final newline' > "$ED/nonl.txt"; : > "$ED/empty.txt"; printf 'banana\n' > "$ED/banana.txt"
  head -c 3000 /dev/urandom > "$ED/bin.dat"; printf 'ab\x00cd' > "$ED/nul.txt"
  for f in latin bom utf8 u16 nonl empty; do cp "$ED/$f.txt" "$ED/$f.orig"; done; cp "$ED/bin.dat" "$ED/bin.orig"
  printf 'added\r\nline' > "$ED/exp-crlf"; printf 'added\nline' > "$ED/exp-lf"; printf 'a\x00d\x00d\x00e\x00d\x00\r\x00\n\x00l\x00i\x00n\x00e\x00' > "$ED/exp-u16"
  edrun() { gui WINSCP_UITEST="nav|left|$ED;select|left|$1;edit|left;editinfo;editappend|added\\nline;editsave;editclose"; }
  edsame() { gui WINSCP_UITEST="nav|left|$ED;select|left|$1;edit|left;editsave;editclose"; }
  HE="$DATA/sshhome/e2e-ed"; rm -rf "$HE"; mkdir -p "$HE/a" "$HE/b"; chmod -R 777 "$HE"
  if part offscreen; then
  echo "== editor (offscreen)"
  for f in latin bom utf8 u16 nonl empty; do edsame $f.txt; cmp -s "$ED/$f.orig" "$ED/$f.txt" || break; done
  chk "editor: open + save changes nothing, whatever the encoding and line endings ($f)" "ghas 'saved=1' && cmp -s $ED/empty.orig $ED/empty.txt && cmp -s $ED/latin.orig $ED/latin.txt && cmp -s $ED/u16.orig $ED/u16.txt && [ $f = empty ]"
  edrun latin.txt
  chk "editor: ISO-8859-1 with CR/LF, a tab and a no-break space: recognised, the rest of the file untouched" \
      "ghas 'encoding=ISO-8859-1 eol=CR/LF lines=4 modified=0' && ghas 'saved=1' && cat $ED/latin.orig $ED/exp-crlf | cmp -s - $ED/latin.txt"
  edrun bom.txt
  chk "editor: UTF-8 with a byte-order mark keeps it" "ghas 'encoding=UTF-8 with BOM eol=LF' && cat $ED/bom.orig $ED/exp-lf | cmp -s - $ED/bom.txt"
  edrun utf8.txt
  chk "editor: UTF-8 (non-ASCII, no-break space)" "ghas 'encoding=UTF-8 eol=LF lines=3' && cat $ED/utf8.orig $ED/exp-lf | cmp -s - $ED/utf8.txt"
  edrun u16.txt
  chk "editor: UTF-16 LE with CR/LF" "ghas 'encoding=UTF-16 LE eol=CR/LF' && cat $ED/u16.orig $ED/exp-u16 | cmp -s - $ED/u16.txt"
  edrun nonl.txt
  chk "editor: a file without a final newline does not get one" "cat $ED/nonl.orig $ED/exp-lf | cmp -s - $ED/nonl.txt"
  gui WINSCP_UITEST="nav|left|$ED;select|left|bin.dat;edit|left;editinfo;select|left|nul.txt;edit|left;editinfo"
  chk "editor: binary files are not opened (saving would damage them)" "[ \$(gcount 'does not look like a text file') = 2 ] && [ \$(gcount '^\\[editor\\] none') = 2 ] && cmp -s $ED/bin.orig $ED/bin.dat"
  gui WINSCP_UITEST="nav|left|$ED;select|left|utf8.txt;edit|left;editfind|UTF8;editfind|UTF8|case;editfind|e2e-absent;editgoto|3;editinfo;editgoto|999;editinfo"
  chk "editor: find (case-insensitive / case-sensitive / absent), go to line" \
      "ghas 'found=1 .* line=2 column=5' && [ \$(gcount 'found=0') = 2 ] && ghas '^\\[editor\\] encoding.* line=3 column=1' && ghas ' line=4 column=1'"
  gui WINSCP_UITEST="nav|left|$ED;select|left|banana.txt;edit|left;editreplace|a|aa;editreplace|B|X|case;editreplace|b|X;editsave;editclose"
  chk "editor: replace all (also when the replacement contains what is searched)" "ghas 'replaced=3' && ghas 'replaced=0' && ghas 'replaced=1' && [ \"\$(cat $ED/banana.txt)\" = Xaanaanaa ]"
  cp "$ED/latin.orig" "$ED/latin.txt"
  gui WINSCP_UITEST="nav|left|$ED;select|left|latin.txt;edit|left;editappend|测;editsave;editinfo;editclose"
  chk "editor: text an ISO-8859-1 file cannot hold: asks, then saves as UTF-8 (nothing is replaced by '?')" \
      "ghas 'Save it as UTF-8 instead' && ghas 'encoding=UTF-8 eol=CR/LF' && grep -q \"\$(printf 'se\303\261or')\" $ED/latin.txt && grep -q '测' $ED/latin.txt"
  cp "$ED/utf8.orig" "$ED/utf8.txt"
  gui WINSCP_UITEST="nav|left|$ED;select|left|utf8.txt;edit|left;editappend|unsaved;editinfo;editreload;editinfo;editclose"
  chk "editor: reload discards the changes after asking" "ghas 'modified=1' && ghas 'Discard the changes' && ghas 'reloaded=1' && ghas 'lines=3 modified=0' && cmp -s $ED/utf8.orig $ED/utf8.txt"
  gui WINSCP_UITEST="nav|left|$ED;select|left|utf8.txt;edit|left;editappend|kept;editclose"
  chk "editor: closing a modified file asks and saves" "ghas 'was modified. Save the changes' && cat $ED/utf8.orig | tr -d '\\000' | cat - <(printf kept) | cmp -s - $ED/utf8.txt"
  printf 'remote\r\nfile \xf1\r\n' > "$HE/r.txt"; cp "$HE/r.txt" "$ED/r.orig"; echo in-a > "$HE/a/same.txt"; echo in-b > "$HE/b/same.txt"; chmod 666 "$HE"/r.txt "$HE"/*/same.txt
  gui $AC WINSCP_UITEST="nav|right|/config/e2e-ed;select|right|r.txt;edit|right;editinfo;editappend|added\\nline;editsave;until|15000|Uploaded;editclose"
  chk "editor: a remote file is downloaded, edited and uploaded on save, in its own encoding and line endings" \
      "ghas 'encoding=ISO-8859-1 eol=CR/LF' && ghas 'saved=1' && cat $ED/r.orig $ED/exp-crlf | cmp -s - $HE/r.txt"
  gui $AC WINSCP_UITEST="nav|right|/config/e2e-ed/a;select|right|same.txt;edit|right;nav|right|/config/e2e-ed/b;select|right|same.txt;edit|right;editappend|B;editsave;until|15000|Uploaded;editclose;editappend|A;editsave;until|15000|Uploaded;editclose"
  chk "editor: two remote files of the same name from different directories are kept apart" "[ \"\$(tr -d '\\n' < $HE/a/same.txt)\" = in-aA ] && [ \"\$(tr -d '\\n' < $HE/b/same.txt)\" = in-bB ]"
  printf 'changed on the server\n' > "$ED/srv.txt"
  gui $AC WINSCP_UITEST="nav|right|/config/e2e-ed;select|right|r.txt;edit|right;nav|right|/config;editreload;editinfo;editclose"
  chk "editor: reload of a remote file reads it from its own directory, wherever the panel is now" "ghas 'reloaded=1' && ghas 'lines=4 modified=0'"
  gui WINSCP_UITEST="nav|left|$ED;select|left|utf8.txt;edit|left;editshot|$SH/editor.png;editclose"
  chk "editor window renders (with the find / replace bar)" "[ -s $SH/editor.png ]"
  fi

  if part encoding; then
  echo "== editor: the Encoding button"
  for f in latin bom utf8 u16; do cp "$ED/$f.orig" "$ED/$f.txt"; done
  gui WINSCP_UITEST="nav|left|$ED;select|left|utf8.txt;edit|left;editencoding;editencoding|latin1;editinfo;editsave;editencoding|utf8;editinfo;editsave;editclose"
  chk "editor: read again as ISO-8859-1 and back; saved both ways, the file is what it was" \
      "ghas 'ok=-1 menu=<ISO-8859-1, \*UTF-8>' && ghas 'ok=1 menu=<\*ISO-8859-1, UTF-8> text=<plain.nutf8 Ã±' && ghas 'encoding=ISO-8859-1 eol=LF lines=3 modified=0' && ghas 'ok=1 menu=<ISO-8859-1, \*UTF-8> text=<plain.nutf8 ñ' && [ \$(gcount 'saved=1') = 2 ] && cmp -s $ED/utf8.orig $ED/utf8.txt"
  gui WINSCP_UITEST="nav|left|$ED;select|left|bom.txt;edit|left;editencoding|latin1;editsave;editencoding|utf8;editinfo;editsave;editclose"
  chk "editor: with a byte-order mark, too" "ghas 'encoding=UTF-8 with BOM eol=LF' && [ \$(gcount 'saved=1') = 2 ] && cmp -s $ED/bom.orig $ED/bom.txt"
  gui WINSCP_UITEST="nav|left|$ED;select|left|latin.txt;edit|left;editencoding|utf8;editinfo;editsave;editclose;select|left|u16.txt;edit|left;editencoding|latin1;editencoding|utf8;editinfo;editsave;editclose"
  chk "editor: what is not text in that encoding is refused, the text stays, a save changes nothing" \
      "ghas \"Error loading file 'latin.txt' using 'UTF-8' encoding\" && ghas \"Error loading file 'u16.txt' using 'ISO-8859-1' encoding\" && [ \$(gcount '^.editencoding. ok=0') = 3 ] && ghas 'ok=0 menu=<\*ISO-8859-1, UTF-8>' && ghas 'ok=0 menu=<ISO-8859-1, UTF-8, \*UTF-16 LE>' && ghas 'encoding=UTF-16 LE' && cmp -s $ED/latin.orig $ED/latin.txt && cmp -s $ED/u16.orig $ED/u16.txt"
  gui WINSCP_UITEST="nav|left|$ED;select|left|utf8.txt;edit|left;editappend|typed;editencoding|latin1;editinfo;editsave;editclose"
  chk "editor: with changes it asks first; Cancel keeps the changes and the encoding" "ghas 'Changes will be lost, if file is reloaded using different encoding' && ghas 'ok=0 menu=<ISO-8859-1, \*UTF-8> text=<plain.*typed>' && ghas 'encoding=UTF-8 .*modified=1' && cat $ED/utf8.orig <(printf typed) | cmp -s - $ED/utf8.txt"
  cp "$ED/utf8.orig" "$ED/utf8.txt"
  gui WINSCP_MESSAGE_OK=1 WINSCP_UITEST="nav|left|$ED;select|left|utf8.txt;edit|left;editappend|typed;editencoding|latin1;editinfo;editclose"
  chk "editor: ...OK: the file as it is, without them" "ghas 'encoding=ISO-8859-1 .*modified=0' && ! ghas 'menu=<\*ISO.*typed' && cmp -s $ED/utf8.orig $ED/utf8.txt"
  printf 'abc\n' > "$ED/ascii.txt"
  gui WINSCP_UITEST="nav|left|$ED;select|left|ascii.txt;edit|left;editencoding|latin1;editappend|ñ;editsave;editreload;editinfo;editclose"
  chk "editor: saved in the encoding chosen, and reloaded in it" "printf 'abc\n\361' | cmp -s - $ED/ascii.txt && ghas 'encoding=ISO-8859-1 eol=LF lines=2 modified=0'"
  gui WINSCP_MESSAGE_CANCEL=1 WINSCP_UITEST="nav|left|$ED;select|left|ascii.txt;edit|left;editencoding|latin1;editappend|测;editsave;editinfo"
  chk "editor: a character that encoding does not have: asked about; Cancel saves nothing and keeps the text" "ghas 'characters that encoding does not have' && ghas 'saved=0' && ghas 'encoding=ISO-8859-1 .*modified=1' && printf 'abc\n\361' | cmp -s - $ED/ascii.txt"
  printf 'one\xe2\x80\xa9two\n' > "$ED/para.txt"; cp "$ED/para.txt" "$ED/para.orig"
  gui WINSCP_UITEST="nav|left|$ED;select|left|para.txt;edit|left;editinfo"; chk "editor: a character the editor itself would change (a paragraph separator): not opened" "ghas 'special characters' && ghas '^.editor. none' && cmp -s $ED/para.orig $ED/para.txt"
  printf 'remote \xc3\xb1\n' > "$HE/enc.txt"; chmod 666 "$HE/enc.txt"
  gui $AC WINSCP_UITEST="nav|right|/config/e2e-ed;select|right|enc.txt;edit|right;editencoding|latin1;editappend|é;editsave;wait|300;editreload;editinfo;editencoding|utf8;editclose"
  chk "editor: a remote file: the bytes there are what was chosen; what is no UTF-8 anymore is not shown as such" "printf 'remote \303\261\n\351' | cmp -s - $HE/enc.txt && ghas 'encoding=ISO-8859-1 .*modified=0' && ghas \"using 'UTF-8' encoding\""
  rm -rf "$HE"
  unset QT_QPA_PLATFORM WINSCP_NO_AUTOLOGIN
  fi
fi

#==============================================================================================
if want security; then
  # parts: diagnostics settings password master
  if part diagnostics; then
  echo "== security: diagnostics logs are private"
  H="$W/loghome"; rm -rf "$H"; mkdir -p "$H"
  if [ "$(uname)" = Darwin ]; then LD="$H/Library/Logs/FreeSCP"; else LD="$H/.local/state/freescp"; fi
  [ -e /tmp/winscp-native.log ] && TMPLOG_BEFORE="$(mt /tmp/winscp-native.log)" || TMPLOG_BEFORE=none
  tmo 60 env -u FREESCP_LOG_DIR -u XDG_STATE_HOME HOME="$H" "$C" $SSH -- ls > "$OUT" 2>&1; RC=$?
  chk "default place: a per-user directory (0700), the log 0600, with the connection in it" \
      "[ $RC -eq 0 ] && [ \"\$(perm $LD)\" = 700 ] && [ \"\$(perm $LD/freescp.log)\" = 600 ] && grep -q 'connect(winscp@' $LD/freescp.log"
  chk "nothing written to the shared /tmp" "[ \"\$( [ -e /tmp/winscp-native.log ] && mt /tmp/winscp-native.log || echo none)\" = \"$TMPLOG_BEFORE\" ]"
  SD="$W/logsym"; rm -rf "$SD"; mkdir -p "$SD"; chmod 755 "$SD"; echo "someone else's file" > "$W/victim.txt"
  ln -s "$W/victim.txt" "$SD/freescp.log"
  FREESCP_LOG_DIR="$SD" WINSCP_SESSIONLOG=1 tmo 60 "$C" $SSH -- ls > "$OUT" 2>&1; RC=$?
  chk "a link planted where the log goes is not followed, the directory is made private" \
      "[ $RC -eq 0 ] && [ \"\$(cat $W/victim.txt)\" = \"someone else's file\" ] && [ \"\$(perm $SD)\" = 700 ]"
  chk "the protocol log (WINSCP_SESSIONLOG) goes to the same private directory, 0600" \
      "[ -s $SD/freescp-session.log ] && [ \"\$(perm $SD/freescp-session.log)\" = 600 ]"
  fi

  if part settings; then
  echo "== security: the settings file (saved sites) is the user's alone"
  QT_QPA_PLATFORM=offscreen WINSCP_NO_AUTOLOGIN=1 WINSCP_SETTINGS_ORG=freescp-e2e-perm WINSCP_UITEST="wait|100" tmo 60 "$APP" > "$OUT" 2>&1
  if [ "$(uname)" = Darwin ]; then SF="$HOME/Library/Preferences/com.freescp-e2e-perm.WinSCP.plist"; SDIR=""
  else SF="$HOME/.config/freescp-e2e-perm/WinSCP.conf"; SDIR="$HOME/.config/freescp-e2e-perm"; fi
  [ -n "$SDIR" ] || { defaults write com.freescp-e2e-perm.WinSCP probe -int 1; sleep 1; }
  chk "a new settings file: 0600 (directory 0700 where it is ours)" "[ -f \"$SF\" ] && [ \"\$(perm \"$SF\")\" = 600 ] && { [ -z \"$SDIR\" ] || [ \"\$(perm \"$SDIR\")\" = 700 ]; }"
  if [ -n "$SDIR" ]; then rm -rf "$SDIR"; else defaults delete com.freescp-e2e-perm.WinSCP >/dev/null 2>&1; rm -f "$SF"; fi
  fi

  if part password; then
  echo "== security: password protection (engine)"
  CO() { tmo 60 "$C" offline=1 -- "$@" > "$OUT" 2>&1; RC=$?; }
  CO "protect|s3cret ñ pw|master-1"; H1="$(awk '/^PROTECTED/{print $2}' "$OUT")"
  CO "protect|s3cret ñ pw|master-1"; H2="$(awk '/^PROTECTED/{print $2}' "$OUT")"
  chk "a protected value is hex, salted (two runs differ) and does not show the password" \
      "[ ${#H1} -ge 60 ] && [ \"$H1\" != \"$H2\" ] && echo \"$H1\" | grep -Eq '^[0-9a-f]+\$'"
  CO "unprotect|$H1|master-1" "unprotect|$H2|master-1"
  chk "the right master password gives the password back" "[ $RC -eq 0 ] && [ \$(grep -c 'ok=1 plain=s3cret ñ pw' $OUT) = 2 ]"
  T="${H1%?}"; [ "${H1: -1}" = 0 ] && T="${T}1" || T="${T}0"
  CO "unprotect|$H1|master-2" "unprotect|$T|master-1" "unprotect|${H1:0:20}|master-1" "unprotect|zz|master-1" "unprotect||master-1" "unprotect|$H1|"
  chk "a wrong master password, a changed, cut, non-hex or empty value: refused, nothing comes out" "[ $RC -eq 2 ] && [ \$(grep -c 'ok=0 plain=\$' $OUT) = 6 ]"
  CO "verifier|master-1"; V="$(awk '/^VERIFIER/{print $2}' "$OUT")"
  CO "verify|master-1|$V"; R1=$RC; CO "verify|master-2|$V" "verify||$V" "verify|master-1|abcd" "verify|master-1|"
  chk "the stored verifier recognises the master password and nothing else" "[ $R1 -eq 0 ] && [ $RC -eq 2 ] && [ \$(grep -c 'VERIFY ok=0' $OUT) = 4 ] && ! echo \"$V\" | grep -q master"
  # The same value computed without the engine: PBKDF2-HMAC-SHA1 (1000 rounds) -> AES-256 key + HMAC
  # key, AES-256-CTR with a little-endian counter from 1, HMAC-SHA1 cut to 10 bytes. This is what
  # WinSCP on Windows produces; on 64-bit Unix the engine's HMAC was wrong before it was patched.
  if command -v python3 >/dev/null 2>&1 && command -v openssl >/dev/null 2>&1; then
    CO "protect|abc DEF 123|independent"; HI="$(awk '/^PROTECTED/{print $2}' "$OUT")"
    PYO="$(python3 - "$HI" <<'PY'
import sys, hashlib, hmac, subprocess
h = bytes.fromhex(sys.argv[1]); salt, ct, mac = h[:16], h[16:-10], h[-10:]
dk = hashlib.pbkdf2_hmac('sha1', b'independent', salt, 1000, 66)
ks = subprocess.run(['openssl', 'enc', '-aes-256-ecb', '-K', dk[:32].hex(), '-nopad'], input=(1).to_bytes(16, 'little'), capture_output=True).stdout
print(bytes(a ^ b for a, b in zip(ct, ks)).decode(), hmac.new(dk[32:64], ct, hashlib.sha1).digest()[:10] == mac)
PY
)"
    chk "the encryption is the standard one (checked with an independent PBKDF2 / AES-CTR / HMAC computation)" "[ \"$PYO\" = 'abc DEF 123 True' ]"
  else skip "independent check of the encryption (python3 + openssl needed)"; fi
  fi

  if part master; then
  echo "== security: master password (offscreen)"
  SH="$W/shots"; GO="$W/gui.out"; mkdir -p "$SH"
  export QT_QPA_PLATFORM=offscreen WINSCP_NO_AUTOLOGIN=1
  gui() { tmo 120 env "$@" "$APP" > "$GO" 2>&1; RC=$?; cp "$GO" "$OUT"; }
  ghas() { grep -aq -- "$1" "$GO"; }
  ORG="${WINSCP_SETTINGS_ORG:-WinSCP-native-port-test}"; DOM="com.$(echo "$ORG" | tr 'A-Z' 'a-z').WinSCP"; CONF="$HOME/.config/$ORG/WinSCP.conf"
  sdump() { if [ "$(uname)" = Darwin ]; then defaults read "$DOM" 2>/dev/null; else cat "$CONF" 2>/dev/null; fi; }
  sclean() { defaults delete "$DOM" >/dev/null 2>&1; rm -rf "$HOME/.config/$ORG" 2>/dev/null; true; }
  sclean
  M1='M-one ñ'
  gui WINSCP_UITEST="savesite|e2e-sec|127.0.0.1:2223:winscp:winscp123|proxy-s3cret-π|tunnel-s3cret-π;siteinfo|e2e-sec;master|state"
  chk "without a master password a site's passwords are stored as typed (as before)" \
      "ghas 'pass=<winscp123> proxypass=<proxy-s3cret-π> tunnelpass=<tunnel-s3cret-π>' && ghas 'enabled=0 unlocked=1' && sdump | grep -q winscp123"
  gui WINSCP_UITEST="master|set|$M1;siteinfo|e2e-sec"
  chk "setting a master password encrypts every stored password" \
      "ghas 'set ok=1 enabled=1 unlocked=1' && ! sdump | grep -q 'winscp123\\|proxy-s3cret\\|tunnel-s3cret' && [ \$(sdump | grep -c 'enc:') = 3 ] && ghas 'pass=<winscp123> proxypass=<proxy-s3cret-π> tunnelpass=<tunnel-s3cret-π>'"
  chk "the master password itself is not stored" "! sdump | grep -q 'M-one'"
  gui WINSCP_UITEST="siteinfo|e2e-sec;master|state"
  chk "a new start without the master password: the saved passwords are not available" "ghas 'pass=<> proxypass=<> tunnelpass=<>' && ghas 'enabled=1 unlocked=0' && ghas 'master password is needed'"
  gui WINSCP_MASTER_PASSWORD="$M1" WINSCP_UITEST="siteinfo|e2e-sec;connectsite|e2e-sec;print|right;mainstatus"
  chk "with it they are decrypted and the saved site connects" "ghas 'pass=<winscp123>' && ghas '^\\[panel right\\] /config' && ghas \"protocol='SFTP\""
  gui WINSCP_MASTER_PASSWORD=wrong WINSCP_UITEST="siteinfo|e2e-sec"
  chk "a wrong master password opens nothing" "ghas 'master password given is wrong' && ghas 'pass=<> proxypass=<> tunnelpass=<>'"
  gui WINSCP_MASTER_PASSWORD="$M1" WINSCP_UITEST="savesite|e2e-sec2|127.0.0.1:2223:winscp:other-pw-456;siteinfo|e2e-sec2"
  chk "a site saved while a master password is set is stored encrypted" "ghas 'savesite\\] e2e-sec2 ok=1' && ghas 'pass=<other-pw-456>' && ! sdump | grep -q other-pw-456"
  gui WINSCP_UITEST="savesite|e2e-sec3|127.0.0.1:2223:winscp:third-pw-789;siteinfo|e2e-sec3"
  chk "without the master password a site with a password is NOT saved (never as plain text)" "ghas 'savesite\\] e2e-sec3 ok=0' && ghas 'site\\] e2e-sec3 ok=0' && ! sdump | grep -q 'third-pw-789\\|e2e-sec3'"
  gui WINSCP_UITEST="savesite|e2e-sec4|127.0.0.1:2223:winscp:;siteinfo|e2e-sec4"
  chk "a site without a password can be saved without the master password" "ghas 'savesite\\] e2e-sec4 ok=1' && ghas 'site\\] e2e-sec4 ok=1 user=winscp pass=<>'"
  gui WINSCP_UITEST="master|set|M-two|wrong-current;master|set|M-two|$M1;siteinfo|e2e-sec;siteinfo|e2e-sec2"
  chk "changing it needs the current one; afterwards everything opens with the new one" \
      "ghas 'set ok=0 .*current master password is wrong' && ghas 'set ok=1' && ghas 'e2e-sec ok=1 user=winscp pass=<winscp123>' && ghas 'pass=<other-pw-456>'"
  gui WINSCP_MASTER_PASSWORD="$M1" WINSCP_UITEST="siteinfo|e2e-sec";      chk "the old master password no longer works" "ghas 'pass=<> '"
  gui WINSCP_MASTER_PASSWORD=M-two WINSCP_UITEST="siteinfo|e2e-sec;master|lock;master|state;siteinfo|e2e-sec2"
  chk "the new one does; locking forgets it again (scripted runs take it from the environment once more)" "ghas 'e2e-sec ok=1 user=winscp pass=<winscp123>' && ghas 'lock ok=1 enabled=1 unlocked=0' && ghas 'pass=<other-pw-456>'"
  MD="WINSCP_DIALOG_ACCEPT=masterpassword"
  gui WINSCP_DIALOG_SHOTS=$SH WINSCP_DIALOG_SET="masterpassword.current=M-two;masterpassword.new=M-3;masterpassword.confirm=M-x" $MD WINSCP_UITEST="master|dialog"
  chk "dialog: the two new passwords must be the same" "[ -s $SH/masterpassword.png ] && ghas 'not the same' && ghas 'dialog ok=0'"
  gui WINSCP_DIALOG_SET="masterpassword.current=nope;masterpassword.new=M-3;masterpassword.confirm=M-3" $MD WINSCP_UITEST="master|dialog"
  chk "dialog: the current master password is checked" "ghas 'current master password is wrong' && ghas 'dialog ok=0'"
  gui WINSCP_DIALOG_SET="masterpassword.current=M-two;masterpassword.new=;masterpassword.confirm=" $MD WINSCP_UITEST="master|dialog"
  chk "dialog: an empty master password is refused" "ghas 'Enter the new master password' && ghas 'dialog ok=0'"
  gui WINSCP_DIALOG_SET="masterpassword.current=M-two;masterpassword.new=M-3;masterpassword.confirm=M-3" $MD WINSCP_UITEST="master|dialog;siteinfo|e2e-sec"
  chk "dialog: change the master password" "ghas 'dialog ok=1 enabled=1' && ghas 'pass=<winscp123>'"
  # a stored value that does not belong to this master password: nothing must be half-converted
  BAD="enc:00112233445566778899aabbccddeeff00112233445566778899aabbccddeeff"
  if [ "$(uname)" = Darwin ]; then defaults write "$DOM" "sites.e2e-sec2.pass" -string "$BAD"; else sed -i "s|^e2e-sec2\\\\pass=.*|e2e-sec2\\\\pass=$BAD|" "$CONF"; fi
  gui WINSCP_MASTER_PASSWORD=M-3 WINSCP_UITEST="siteinfo|e2e-sec2;master|remove|M-3;master|state;siteinfo|e2e-sec"
  chk "a stored value that cannot be decrypted: reads as no password; removing the master password changes nothing at all" \
      "ghas 'e2e-sec2 ok=1 user=winscp pass=<>' && ghas 'cannot be decrypted' && ghas 'state ok=1 enabled=1' && [ \$(sdump | grep -c 'enc:') = 4 ] && ghas 'e2e-sec ok=1 user=winscp pass=<winscp123>'"
  gui WINSCP_MASTER_PASSWORD=M-3 WINSCP_UITEST="savesite|e2e-sec2|127.0.0.1:2223:winscp:other-pw-456"
  gui WINSCP_DIALOG_SET="masterpassword.current=M-3;masterpassword.remove=1" $MD WINSCP_UITEST="master|dialog;master|state"
  chk "dialog: remove the master password: the passwords are stored as typed again" \
      "ghas 'dialog ok=1 enabled=0' && sdump | grep -q winscp123 && sdump | grep -q other-pw-456 && ! sdump | grep -q 'enc:\\|masterVerifier'"
  gui WINSCP_UITEST="siteinfo|e2e-sec;siteinfo|e2e-sec2;savesite|e2e-sec5|h:22:u:enc:abcd;savesite|e2e-sec6|h:22:u:plain:x;siteinfo|e2e-sec5;siteinfo|e2e-sec6"
  chk "afterwards everything is readable without a master password" "ghas 'e2e-sec ok=1 user=winscp pass=<winscp123> proxypass=<proxy-s3cret-π> tunnelpass=<tunnel-s3cret-π>' && ghas 'pass=<other-pw-456>'"
  chk "a password that itself starts with 'enc:' or 'plain:' is kept as it is" "ghas 'e2e-sec5 ok=1 user=u pass=<enc:abcd>' && ghas 'e2e-sec6 ok=1 user=u pass=<plain:x>'"
  gui WINSCP_UITEST="master|set|M-9;siteinfo|e2e-sec5;siteinfo|e2e-sec6;master|remove|M-9;siteinfo|e2e-sec5;siteinfo|e2e-sec6"
  chk "...also through setting and removing a master password" "[ \$(grep -ac 'pass=<enc:abcd>' $GO) = 2 ] && [ \$(grep -ac 'pass=<plain:x>' $GO) = 2 ]"
  gui WINSCP_DIALOG_SHOTS=$SH WINSCP_PREFS_TAB=5 WINSCP_UITEST="prefs"
  chk "Preferences > Security renders" "[ -s $SH/preferences.png ]"
  if [ "$(uname)" = Darwin ]; then SF="$HOME/Library/Preferences/$DOM.plist"; else SF="$HOME/.config/$ORG/WinSCP.conf"; fi
  chk "the settings file with the saved sites is still 0600 after they were written" "[ -f \"$SF\" ] && [ \"\$(perm \"$SF\")\" = 600 ]"
  sclean
  unset QT_QPA_PLATFORM WINSCP_NO_AUTOLOGIN
  fi
fi

#==============================================================================================
# Saved passwords in the macOS Keychain (Linux: the desktop's keyring), one item per site. Never the user's
# own: a keychain file, or a keyring on a message bus of our own.
if want keychain; then
  # parts: saved keyring
  # "Remember the master password", with a keychain that is open and settings without sites. $1: a command that prints the settings
  remembers() {
    local settings="$1"
    kg WINSCP_UITEST="savesite|r1|127.0.0.1:2223:winscp:winscp123;master|set|rm-pw-1;master|state"
    chk "the master password is not remembered unless wanted" "has 'state ok=1 enabled=1 unlocked=1 remembered=0' && [ \"\$(kcount)\" = 0 ]"
    kg WINSCP_MASTER_PASSWORD=rm-pw-1 WINSCP_UITEST="master|remember|1"
    chk "remembered: in the keychain, and not in the settings" "has 'remember ok=1 .*remembered=1' && [ \"\$(kcount)\" = 1 ] && ! $settings | grep -q rm-pw && ! has rm-pw"
    kg WINSCP_UITEST="siteinfo|r1;master|state"; chk "...the next start does not ask for it" "has 'pass=<winscp123>' && has 'unlocked=1' && ! has 'was not given'"
    kg WINSCP_UITEST="master|set|rm-pw-2|rm-pw-1"; kg WINSCP_UITEST="siteinfo|r1"; chk "changed: the new one is remembered" "has 'pass=<winscp123>' && [ \"\$(kcount)\" = 1 ]"
    kg WINSCP_UITEST="master|remember|0;master|lock;siteinfo|r1"; chk "not anymore: deleted there at once, and asked for" "has 'remember ok=1 .*remembered=0' && [ \"\$(kcount)\" = 0 ] && has 'pass=<> ' && has 'was not given' && ! $settings | grep -q masterRemembered"
    kg WINSCP_DIALOG_DUMP=1 WINSCP_DIALOG_SET="masterprompt.master=wrong;masterprompt.remember=1" WINSCP_DIALOG_ACCEPT=masterprompt WINSCP_UITEST="siteinfo|r1"
    chk "a wrong one is not remembered" "has 'pass=<> ' && has 'masterprompt.master=<wrong> dots' && [ \"\$(kcount)\" = 0 ]"
    kg WINSCP_DIALOG_SET="masterprompt.master=rm-pw-2;masterprompt.remember=1" WINSCP_DIALOG_ACCEPT=masterprompt WINSCP_UITEST="siteinfo|r1"; kg WINSCP_UITEST="siteinfo|r1"
    chk "ticked in the question for it: the next start does not ask" "has 'pass=<winscp123>' && [ \"\$(kcount)\" = 1 ]"
    kg FREESCP_KEYCHAIN=off WINSCP_DIALOG_DUMP=1 WINSCP_DIALOG_SET="masterprompt.master=rm-pw-2;masterprompt.remember=1" WINSCP_DIALOG_ACCEPT=masterprompt WINSCP_UITEST="siteinfo|r1"; cp "$OUT" "$W/rm1.out"; kg FREESCP_KEYCHAIN=off WINSCP_MASTER_PASSWORD=rm-pw-2 WINSCP_UITEST="master|remember|1"; cat "$W/rm1.out" >> "$OUT"
    chk "no keychain: it cannot be ticked, and is stored nowhere else" "has 'pass=<winscp123>' && has 'masterprompt.remember=<.> disabled' && has 'remember ok=0' && has 'No key\(chain\|ring\) is in use' && ! $settings | grep -q rm-pw"
    kg WINSCP_UITEST="siteinfo|r1;master|state"; chk "...a start without that keychain does not make it forget" "has 'pass=<winscp123>' && has 'remembered=1'"
    # changed where that keychain was not there: the old one that is left in it does not open anything
    kg FREESCP_KEYCHAIN=off WINSCP_UITEST="master|set|rm-pw-3|rm-pw-2;setting|security/masterRemembered|true"; kg WINSCP_UITEST="siteinfo|r1;master|state"
    chk "one that is not right anymore: deleted, and asked for" "has 'is not the present one' && has 'pass=<> ' && has 'remembered=0' && [ \"\$(kcount)\" = 0 ]"
    kg WINSCP_MASTER_PASSWORD=rm-pw-3 WINSCP_UITEST="master|remember|1;master|remove|rm-pw-3;siteinfo|r1"
    chk "the master password removed: so is the remembered one, and the site has its item again" "has 'pass=<winscp123>' && [ \"\$(kcount)\" = 1 ] && ! $settings | grep -q 'master[RV]'"
    kg WINSCP_UITEST="deletesite|r1"
  }
  if part saved; then
  echo "== keychain: saved passwords in the macOS Keychain / the desktop's keyring, one item per site"
  if [ "$(uname)" != Darwin ]; then
  # Linux: the desktop's keyring (freedesktop Secret Service). Everything is thrown away afterwards: a message
  # bus of our own (no activation: nothing can start or reach the user's keyring), a GNOME Keyring on it with
  # its own data directory, and settings of their own. The app gets that bus by its address only.
  KD="$W/keyring"; rm -rf "$KD"; mkdir -p "$KD/data" "$KD/run" "$KD/config" "$KD/home"; chmod 700 "$KD/run"
  KORG=freescp-e2e-kr; KCONF="$KD/config/$KORG/WinSCP.conf"; KPY=/usr/bin/python3      # the system's python has the D-Bus modules
  SVC="FreeSCP [$KORG]"; SVCP="FreeSCP proxy [$KORG]"; SVCT="FreeSCP tunnel [$KORG]"
  if ! command -v gnome-keyring-daemon >/dev/null || ! command -v secret-tool >/dev/null || ! command -v dbus-daemon >/dev/null || ! $KPY -c 'import dbus, gi' 2>/dev/null; then
    bad "keychain: needs dbus gnome-keyring libsecret-tools python3-dbus python3-gi (native/scripts/deps-linux.sh)"
  else
  cat > "$KD/bus.conf" <<XML
<!DOCTYPE busconfig PUBLIC "-//freedesktop//DTD D-Bus Bus Configuration 1.0//EN" "http://www.freedesktop.org/standards/dbus/1.0/busconfig.dtd">
<busconfig><type>session</type><listen>unix:path=$KD/run/bus</listen><policy context="default">
<allow send_destination="*" eavesdrop="true"/><allow eavesdrop="true"/><allow own="*"/></policy></busconfig>
XML
  KBUS="unix:path=$KD/run/bus"
  KBUSPID="$(dbus-daemon --config-file="$KD/bus.conf" --fork --print-pid)"; KRPID=""
  OWN=(env -u DISPLAY -u WAYLAND_DISPLAY DBUS_SESSION_BUS_ADDRESS="$KBUS" HOME="$KD/home" XDG_DATA_HOME="$KD/data" XDG_RUNTIME_DIR="$KD/run" XDG_CONFIG_HOME="$KD/home"); own() { "${OWN[@]}" "$@"; }
  owned() { own dbus-send --bus="$KBUS" --print-reply --dest=org.freedesktop.DBus / org.freedesktop.DBus.NameHasOwner string:org.freedesktop.secrets 2>/dev/null | grep -q "boolean $1"; }
  waitowned() { local i; for i in $(seq 1 50); do owned "$1" && return 0; sleep 0.1; done; echo "the keyring did not start / stop"; return 1; }
  kr_stop() { [ -z "$KRPID" ] || { kill "$KRPID" 2>/dev/null; wait "$KRPID" 2>/dev/null; KRPID=""; waitowned false; }; }
  # start it; with a password on its input it opens (the first time: makes) the keyring "login"
  kr_start() { kr_stop; printf %s "${1-e2e-kr}" > "$KD/pw"; "${OWN[@]}" gnome-keyring-daemon --foreground --components=secrets --unlock < "$KD/pw" > "$KD/daemon.log" 2>&1 & KRPID=$!; waitowned true; }
  fake() { kr_stop; rm -f "$KD/fake" "$KD/fake.log"; $KPY "$(dirname "$0")/e2e/fakesecrets.py" "$KBUS" "$KD/fake" "$1" > "$KD/fake.out" 2>&1 & KRPID=$!; waitowned true; }
  lock() { own dbus-send --bus="$KBUS" --print-reply --dest=org.freedesktop.secrets /org/freedesktop/secrets org.freedesktop.Secret.Service.Lock array:objpath:/org/freedesktop/secrets/collection/login >/dev/null; }
  trap 'kill $KRPID $KBUSPID 2>/dev/null' EXIT
  kg() { tmo 120 env QT_QPA_PLATFORM=offscreen WINSCP_NO_AUTOLOGIN=1 WINSCP_SETTINGS_ORG=$KORG XDG_CONFIG_HOME="$KD/config" FREESCP_KEYCHAIN="$KBUS" "$@" "$APP" > "$OUT" 2>&1; RC=$?; }
  kval() { sed -n "s/^$(echo "$1" | sed 's/ /%20/g')\\\\${2:-pass}=//p" "$KCONF" 2>/dev/null; }
  # through libsecret's own tool: what FreeSCP stores is what other programs find
  kpass() { own secret-tool lookup service "${2:-$SVC}" account "$1" 2>/dev/null; }
  kitem() { [ -n "$(kpass "$@")" ]; }
  kcount() { own secret-tool search --all --unlock xdg:schema org.freescp.SavedPassword 2>&1 | grep -c '^label = '; }
  kclean() { rm -rf "$KD/config"; mkdir -p "$KD/config/$KORG"; }
  # three passwords as an older version stored them
  kold() { kclean; printf '%s\n' '[sites]' 'old\host=127.0.0.1' 'old\port=2223' 'old\user=winscp' 'old\pass=winscp123' 'old\tunnelPass="tun ñ pw"' 'tagged\host=h' 'tagged\pass=plain:keychain:x' > "$KCONF"; }
  kasold() { [ "$(kval old)" = winscp123 ] && kval old tunnelPass | grep -q 'tun .* pw' && [ "$(kval tagged)" = plain:keychain:x ]; }

  kclean
  kg WINSCP_UITEST="keychain|state;savesite|n1|127.0.0.1:2223:winscp:winscp123;siteinfo|n1;keychain|text"
  chk "no keyring service (a server, an SSH session): as always, stored as typed in a 0600 file, and Preferences says so" \
      "has 'available=0 wanted=0 enabled=0' && has 'savesite. n1 ok=1' && [ \"\$(kval n1)\" = winscp123 ] && [ \"\$(perm $KCONF)\" = 600 ] && has 'pass=<winscp123>' && has 'stored unprotected, as typed. The .*keyring cannot be used. No keyring service is running'"
  kg FREESCP_KEYCHAIN="unix:path=$KD/run/none" WINSCP_UITEST="keychain|state;siteinfo|n1;savesite|n2|h:22:u:pw2"
  chk "no session bus at all: the same" "has 'available=0 wanted=0' && has 'pass=<winscp123>' && [ \"\$(kval n2)\" = pw2 ]"

  kclean; kr_start
  kg WINSCP_UITEST="keychain|state"
  chk "available and in use by default; no item before a password is saved" "has 'available=1 wanted=1 enabled=1' && [ \"\$(kcount)\" = 0 ]"
  kg WINSCP_UITEST="savesite|kc1|127.0.0.1:2223:winscp:winscp123|px-pw|tun-pw"
  chk "a saved site: each password is its own item; the settings hold only a marker" \
      "has 'savesite. kc1 ok=1' && [ \"\$(kval kc1)\" = keychain: ] && [ \"\$(kval kc1 proxyPass)\" = keychain: ] && [ \"\$(kval kc1 tunnelPass)\" = keychain: ] && [ \"\$(kpass kc1)\" = winscp123 ] && [ \"\$(kpass kc1 \"$SVCP\")\" = px-pw ] && [ \"\$(kpass kc1 \"$SVCT\")\" = tun-pw ] && ! grep -rq -e winscp123 -e px-pw -e tun-pw $KD/config"
  chk "...shown as \"FreeSCP: <site> (user@host)\"" "own secret-tool search service '$SVC' account kc1 2>/dev/null | grep -qx 'label = FreeSCP: kc1 (winscp@127.0.0.1)'"
  KEK=00112233445566778899aabbccddeeff0123456789abcdeffedcba9876543210
  kg WINSCP_UITEST="savesite|kce|127.0.0.1:2223:winscp:;siteopts|kce|encryptKey=$KEK;siteopts|kce;renamesite|kce|kcf;siteopts|kcf"
  chk "the key for encrypting files, too: its own item, which follows the site; only a marker in the settings" \
      "[ \"\$(grep -ac 'encryptKey=$KEK encryptFiles=true' $OUT)\" = 3 ] && [ \"\$(kval kcf encryptKey)\" = keychain: ] && [ \"\$(kpass kcf \"FreeSCP encryption key [$KORG]\")\" = $KEK ] && ! grep -rq $KEK $KD/config"
  kg WINSCP_UITEST="deletesite|kcf"; chk "...and goes with it" "[ \"\$(kcount)\" = 3 ]"
  kr_start      # a new login
  kg WINSCP_UITEST="siteinfo|kc1;keychain|text"
  chk "after a restart of the keyring and of FreeSCP they are read back" "has 'pass=<winscp123> proxypass=<px-pw> tunnelpass=<tun-pw>' && has 'kept in the desktop.s keyring, one item per site.'"
  kg WINSCP_AUTOCONNECT_SITE=kc1 WINSCP_UITEST="print|right"
  chk "...and the saved site connects with it" "has '^\[panel right\] /config'"
  kg WINSCP_UITEST="renamesite|kc1|kc1 renamed;siteinfo|kc1 renamed"
  chk "renaming a site moves its items (none left under the old name)" \
      "has 'renamesite. kc1 -> kc1 renamed ok=1' && has 'pass=<winscp123> proxypass=<px-pw> tunnelpass=<tun-pw>' && kitem 'kc1 renamed' && ! kitem kc1 && ! kitem kc1 \"$SVCP\" && ! kitem kc1 \"$SVCT\" && [ \"\$(kcount)\" = 3 ]"
  kg WINSCP_UITEST="savesite|kc1 renamed|127.0.0.1:2223:winscp:changed-pw"
  chk "saving it again: the password changed in its item, the cleared proxy / tunnel passwords' items deleted" \
      "[ \"\$(kpass 'kc1 renamed')\" = changed-pw ] && ! kitem 'kc1 renamed' \"$SVCP\" && ! kitem 'kc1 renamed' \"$SVCT\" && [ \"\$(kcount)\" = 1 ]"
  kg WINSCP_UITEST="deletesite|kc1 renamed"
  chk "deleting a site deletes its items" "[ \"\$(kcount)\" = 0 ] && [ -z \"\$(kval 'kc1 renamed' host)\" ]"

  kold; kg WINSCP_UITEST="siteinfo|old;siteinfo|tagged"
  chk "passwords stored as typed (older version) are moved into the keyring at start" \
      "[ \"\$(kval old)\" = keychain: ] && [ \"\$(kval old tunnelPass)\" = keychain: ] && [ \"\$(kpass old)\" = winscp123 ] && [ \"\$(kpass old \"$SVCT\")\" = 'tun ñ pw' ] && has 'pass=<winscp123>' && has 'tunnelpass=<tun ñ pw>'"
  chk "...also a password that itself looks like a marker" "[ \"\$(kpass tagged)\" = keychain:x ] && has 'site. tagged ok=1 user= pass=<keychain:x>'"
  kg WINSCP_MASTER_PASSWORD=mpw-1 WINSCP_UITEST="master|set|mpw-1;keychain|state"
  chk "a master password replaces the keyring: encrypted in the settings, the items deleted" \
      "has 'master=1' && has 'enabled=0' && [ \"\$(kcount)\" = 0 ] && kval old | grep -q '^enc:' && kval old tunnelPass | grep -q '^enc:'"
  kg WINSCP_MASTER_PASSWORD=mpw-1 WINSCP_UITEST="siteinfo|old"
  chk "...and opens with the master password" "has 'pass=<winscp123>' && has 'tunnelpass=<tun ñ pw>'"
  kr_stop; kg WINSCP_MASTER_PASSWORD=mpw-1 WINSCP_UITEST="master|remove|mpw-1;keychain|state"; kr_start
  chk "removing the master password while the keyring is missing: refused, nothing becomes plain text" "has 'remove ok=0' && has 'master=1' && kval old | grep -q '^enc:'"
  kg WINSCP_MASTER_PASSWORD=mpw-1 WINSCP_UITEST="master|remove|mpw-1;keychain|state"
  chk "removing it with the keyring there moves them back into it" "has 'master=0' && has 'enabled=1' && [ \"\$(kval old)\" = keychain: ] && [ \"\$(kcount)\" = 3 ]"

  # in use, and then the service is missing
  kr_stop
  kg WINSCP_UITEST="siteinfo|old;keychain|state;savesite|old|127.0.0.1:2223:winscp:;savesite|new|127.0.0.1:2223:winscp:new-pw;savesite|nopw|h:22:u:;renamesite|old|old2;keychain|off;keychain|text"
  chk "in use and missing now: no password, nothing is stored as typed because of it, and Preferences says why" \
      "[ \$RC -eq 0 ] && has 'site. old ok=1.* pass=<> ' && has 'available=0 wanted=1' && has 'savesite. new ok=0' && [ -z \"\$(kval new host)\" ] && ! grep -rq new-pw $KD/config && has 'which cannot be used now. No keyring service is running.'"
  chk "...a site without a password is saved; saving the form filled without it keeps the marker; rename and turning it off change nothing" \
      "has 'savesite. nopw ok=1' && has 'savesite. old ok=1' && [ \"\$(kval old)\" = keychain: ] && has 'renamesite. old -> old2 ok=0' && [ -z \"\$(kval old2 host)\" ] && has 'keychain. off ok=0'"
  rm -rf "$W/kcshots"; mkdir -p "$W/kcshots"
  kg WINSCP_UITEST="prefs;keychain|state" WINSCP_PREFS_TAB=5 WINSCP_DIALOG_SHOTS="$W/kcshots" WINSCP_DIALOG_SET="preferences.useKeychain=0"
  chk "...in Preferences: turning it off asks what to do with the passwords that cannot be read; not answered with Yes, it stays on" "has 'Turn it off all the same' && has 'wanted=1' && [ \"\$(kval old)\" = keychain: ] && [ -s $W/kcshots/preferences.png ]"
  mv "$W/kcshots/preferences.png" "$W/keyring-missing.png"
  kr_start; kg WINSCP_UITEST="siteinfo|old"
  chk "...and all of it is there again when the keyring is" "has 'pass=<winscp123>' && has 'tunnelpass=<tun ñ pw>'"

  lock
  kg WINSCP_UITEST="siteinfo|old;siteinfo|tagged;savesite|old|127.0.0.1:2223:winscp:;siteinfo|old;renamesite|old|old2;keychain|off;savesite|new|127.0.0.1:2223:winscp:new-pw"
  chk "a locked keyring: no password, tried once and not for every site, and no plain text anywhere" \
      "[ \$RC -eq 0 ] && has 'pass=<>' && has 'the keyring is locked' && has 'savesite. new ok=0' && [ -z \"\$(kval new host)\" ] && ! grep -rq new-pw $KD/config"
  chk "...saving the form filled without it keeps the item; rename and turning it off change nothing" \
      "has 'savesite. old ok=1' && [ \"\$(kval old)\" = keychain: ] && has 'renamesite. old -> old2 ok=0' && has 'keychain. off ok=0' && [ -z \"\$(kval old2 host)\" ]"
  kr_start; chk "...the items are all still there" "[ \"\$(kpass old)\" = winscp123 ] && [ \"\$(kcount)\" = 3 ]"
  kg WINSCP_UITEST="deletesite|tagged"; chk "deleting one site leaves the others' items" "[ \"\$(kcount)\" = 2 ] && kitem old"

  # the service goes away while FreeSCP runs, between two saves
  ( sleep 4; kill "$KRPID" ) & KILLER=$!
  kg WINSCP_UITEST="savesite|a1|h:22:u:first-pw;wait|7000;savesite|a2|h:22:u:second-pw"; wait $KILLER; kr_start
  chk "a keyring that goes away between two saves: the second site is refused, not stored as typed" \
      "has 'savesite. a1 ok=1' && has 'savesite. a2 ok=0' && [ \"\$(kpass a1)\" = first-pw ] && [ -z \"\$(kval a2 host)\" ] && ! grep -rq second-pw $KD/config"

  own secret-tool clear service "$SVC" account old
  kg WINSCP_UITEST="siteinfo|old;savesite|old|127.0.0.1:2223:winscp:again-pw;siteinfo|old"
  chk "an item deleted by another program: that site has no password; saving it again works" "[ \$RC -eq 0 ] && has 'site. old ok=1.* pass=<>' && has 'pass=<again-pw>' && [ \"\$(kpass old)\" = again-pw ]"
  kg WINSCP_UITEST="keychain|off;keychain|state"
  chk "turned off in Preferences: back in the settings as typed, the items deleted" \
      "has 'keychain. off ok=1' && has 'wanted=0 enabled=0' && [ \"\$(kval old)\" = again-pw ] && [ \"\$(kval a1)\" = first-pw ] && [ \"\$(kcount)\" = 0 ]"
  kg WINSCP_UITEST="savesite|kc2|127.0.0.1:2223:winscp:other-pw;keychain|state"
  chk "...and stays off: a new site is stored as typed" "has 'enabled=0' && [ \"\$(kval kc2)\" = other-pw ] && [ \"\$(kcount)\" = 0 ]"
  kg WINSCP_UITEST="keychain|on;keychain|state;siteinfo|kc2"
  chk "turned on again: every password back in its own item" "has 'enabled=1' && [ \"\$(kval kc2)\" = keychain: ] && [ \"\$(kpass kc2)\" = other-pw ] && has 'pass=<other-pw>' && [ \"\$(kcount)\" = 3 ]"
  kr_stop; kg WINSCP_UITEST="keychain|off|leave;keychain|state;savesite|late|h:22:u:late-pw;siteinfo|kc2"
  chk "a keyring that is gone for good can be turned off all the same: the markers stay, new sites are stored as typed" \
      "has 'keychain. off ok=1' && has 'wanted=0' && [ \"\$(kval kc2)\" = keychain: ] && [ \"\$(kval late)\" = late-pw ]"
  kr_stop; rm -rf "$KD/data/keyrings"; kclean; kr_start
  remembers "cat $KCONF"
  rm -rf "$W/kcshots"; mkdir -p "$W/kcshots"
  kr_start; kg WINSCP_UITEST="keychain|on;prefs" WINSCP_PREFS_TAB=5 WINSCP_DIALOG_SHOTS="$W/kcshots"
  chk "Preferences > Security renders with the keyring switch" "[ -s $W/kcshots/preferences.png ]"
  fi

  if part keyring; then
  echo "== keychain: a keyring that misbehaves (e2e/fakesecrets.py)"
  kold; fake refuse:3; kg WINSCP_UITEST="siteinfo|old"
  chk "moving at start, the last one is refused: none is moved, and none is left in the keyring" "kasold && [ ! -s $KD/fake ] && [ \"\$(grep -c create $KD/fake.log)\" = 3 ] && has 'stay as they were' && has 'pass=<winscp123>'"
  kold; fake die:2; kg WINSCP_UITEST="siteinfo|old"
  chk "...the service dies half-way: none is moved, all are readable" "kasold && has 'pass=<winscp123>' && has 'tunnelpass=<tun ñ pw>'"
  kold; fake garble; kg WINSCP_UITEST="siteinfo|old"
  chk "...it gives back something else than it was given: none is moved" "kasold && [ ! -s $KD/fake ] && has 'does not come back' && has 'pass=<winscp123>'"
  kclean; fake refuse:5
  kg WINSCP_UITEST="savesite|s1|h:22:u:pw-one|px-one|tn-one;savesite|s1|h:22:u:pw-two|px-two|tn-two;siteinfo|s1"
  chk "saving a site again, its second password is refused: not saved, and the first one can only be put back if the keyring takes it - which is said" \
      "has 'savesite. s1 ok=1' && has 'savesite. s1 ok=0' && has 'could not be put back'"
  kclean; fake refuse1:5
  kg WINSCP_UITEST="savesite|s1|h:22:u:pw-one|px-one|tn-one;savesite|s1|h:22:u:pw-two|px-two|tn-two;siteinfo|s1"
  chk "...refused once only: not saved, and the site has all its former passwords" "has 'savesite. s1 ok=0' && has 'pass=<pw-one> proxypass=<px-one> tunnelpass=<tn-one>' && ! grep -q two $KD/fake"
  kclean; fake refuse:2; kg WINSCP_UITEST="savesite|s2|h:22:u:pw-one|px-one"
  chk "a new site, its second password is refused: the first one does not stay in the keyring" "has 'savesite. s2 ok=0' && [ ! -s $KD/fake ] && [ -z \"\$(kval s2 host)\" ]"
  kclean; fake mute; T0=$(date +%s)
  kg WINSCP_UITEST="keychain|state;savesite|m1|h:22:u:pw-m;siteinfo|m1"; T1=$(($(date +%s)-T0))
  chk "a service that never answers does not hold FreeSCP for long ($T1 s), and is as none" "[ \$RC -eq 0 ] && [ $T1 -lt 20 ] && has 'available=0' && [ \"\$(kval m1)\" = pw-m ]"
  kold; fake mute; printf '%s\n' '[security]' 'keychainUsed=true' >> "$KCONF"; sed -i 's/^old.pass=.*/old\\pass=keychain:/;s/^tagged.pass=.*/tagged\\pass=keychain:/' "$KCONF"; T0=$(date +%s)
  kg WINSCP_UITEST="siteinfo|old;siteinfo|tagged;siteinfo|old;siteinfo|tagged"; T1=$(($(date +%s)-T0))
  chk "...also when it is in use: asked once, not for every site ($T1 s)" "[ \$RC -eq 0 ] && [ $T1 -lt 20 ] && has 'does not answer' && [ \"\$(kval old)\" = keychain: ]"
  kclean; fake nodefault; kg WINSCP_UITEST="keychain|state;savesite|d1|h:22:u:pw-d"
  chk "a service without a default keyring is as none" "has 'available=0 wanted=0' && [ \"\$(kval d1)\" = pw-d ]"
  kold; fake allow; kg FREESCP_KEYCHAIN_PROMPT=1 WINSCP_UITEST="siteinfo|old"
  chk "locked at start: nobody is asked just because FreeSCP starts, the passwords stay as they were" "kasold && [ ! -e $KD/fake.log ] && has 'pass=<winscp123>'"
  kclean; fake allow; kg FREESCP_KEYCHAIN_PROMPT=1 WINSCP_UITEST="savesite|p1|h:22:u:pw-p|px-p;siteinfo|p1"
  chk "locked when a site is saved: the user is asked once, unlocks it, and it is stored" "has 'savesite. p1 ok=1' && grep -q pw-p $KD/fake && [ \"\$(grep -c prompt $KD/fake.log)\" = 1 ] && has 'pass=<pw-p> proxypass=<px-p>'"
  kclean; fake slow; kg FREESCP_KEYCHAIN_PROMPT=1 WINSCP_UITEST="savesite|p3|h:22:u:pw-p"
  chk "...the user takes longer than a call may (7 s): it is waited for" "has 'savesite. p3 ok=1' && grep -q pw-p $KD/fake && [ \"\$(grep -c prompt $KD/fake.log)\" = 1 ]"
  kclean; fake dismiss; kg FREESCP_KEYCHAIN_PROMPT=1 WINSCP_UITEST="savesite|p2|h:22:u:pw-p|px-p"
  chk "...the user closes the question: not saved, asked only once" "has 'savesite. p2 ok=0' && has 'the keyring is locked' && [ \"\$(grep -c prompt $KD/fake.log)\" = 1 ] && ! grep -rq pw-p $KD/config"
  kclean; fake dismiss; $KPY "$(dirname "$0")/e2e/importdata.py" "$KD/imp"
  kg FREESCP_KEYCHAIN_PROMPT=1 WINSCP_UITEST="login" WINSCP_LOGIN_ACTIONS="import;tree" WINSCP_DIALOG_SET="importsites.importSource=0;importsites.importFile=$KD/imp/fz/sitemanager.xml" WINSCP_DIALOG_ACCEPT=importsites
  chk "...importing two sites with passwords: asked once, not for each; neither is stored as typed" "has '2 site(s) were not imported' && [ \"\$(grep -c prompt $KD/fake.log)\" = 1 ] && ! grep -q -e winscp123 -e pass= $KCONF"
  kold; fake hidden; sed -i 's/^old.pass=.*/old\\pass=keychain:/' "$KCONF"; kg WINSCP_UITEST="siteinfo|old;renamesite|old|old2;deletesite|x"
  chk "a locked keyring that does not say what is in it (KeePassXC): not taken for \"no password\", the site is not renamed without it" \
      "has 'the keyring is locked' && has 'renamesite. old -> old2 ok=0' && [ \"\$(kval old)\" = keychain: ] && [ -z \"\$(kval old2 host)\" ]"

  chk "a scripted run without FREESCP_KEYCHAIN never uses the user's keyring" \
      "own env -u FREESCP_KEYCHAIN QT_QPA_PLATFORM=offscreen WINSCP_NO_AUTOLOGIN=1 WINSCP_SETTINGS_ORG=$KORG WINSCP_UITEST='keychain|state' \"\$APP\" 2>&1 | grep -q 'available=0'"
  kr_stop; kill "$KBUSPID" 2>/dev/null; trap - EXIT; rm -rf "$KD"
  fi
  else
  KC="$W/e2e.keychain-db"; KORG=freescp-e2e-kc; KPL="com.$KORG.WinSCP"
  SVC="FreeSCP [$KORG]"; SVCP="FreeSCP proxy [$KORG]"; SVCT="FreeSCP tunnel [$KORG]"
  SAVED_LIST="$(security list-keychains -d user | tr -d '"' | xargs)"
  rm -f "$KC"; security create-keychain -p e2e-kc "$KC" && security unlock-keychain -p e2e-kc "$KC" && security set-keychain-settings "$KC"
  # (create-keychain adds it to the user's search list: put the list back, the test addresses it by file)
  security list-keychains -d user -s $SAVED_LIST
  defaults delete $KPL >/dev/null 2>&1
  kg() { tmo 120 env QT_QPA_PLATFORM=offscreen WINSCP_NO_AUTOLOGIN=1 WINSCP_SETTINGS_ORG=$KORG FREESCP_KEYCHAIN="$KC" "$@" "$APP" > "$OUT" 2>&1; RC=$?; }
  kval() { defaults read $KPL "sites.$1.${2:-pass}" 2>/dev/null; }
  # Only FreeSCP may read the items' passwords (their access list): reading one with `security -w`
  # makes macOS ask for the keychain's password. The tests read the passwords through the app
  # (siteinfo) and check the items' existence and attributes, which needs no permission.
  kitem() { security find-generic-password -s "${2:-$SVC}" -a "$1" "$KC" >/dev/null 2>&1; }
  kcount() { security dump-keychain "$KC" 2>/dev/null | grep -c '"svce"<blob>="FreeSCP'; }

  kg WINSCP_UITEST="keychain|state"
  chk "available and in use by default; no item before a password is saved" "has 'available=1 wanted=1 enabled=1' && [ \"\$(kcount)\" = 0 ]"
  kg WINSCP_UITEST="savesite|kc1|127.0.0.1:2223:winscp:winscp123|px-pw|tun-pw"
  chk "a saved site: each password is its own item; the settings hold only a marker" \
      "has 'savesite. kc1 ok=1' && [ \"\$(kval kc1)\" = keychain: ] && [ \"\$(kval kc1 proxyPass)\" = keychain: ] && kitem kc1 && kitem kc1 \"$SVCP\" && kitem kc1 \"$SVCT\" && ! defaults read $KPL | grep -q -e winscp123 -e px-pw -e tun-pw"
  chk "...shown in Keychain Access as \"FreeSCP: <site> (user@host)\"" \
      "security find-generic-password -s \"$SVC\" -a kc1 \"$KC\" | grep -q '0x00000007 <blob>=\"FreeSCP: kc1 (winscp@127.0.0.1)\"'"
  kg WINSCP_UITEST="siteinfo|kc1"
  chk "a new start reads them back without asking anything" "has 'pass=<winscp123> proxypass=<px-pw> tunnelpass=<tun-pw>' && ! has '\[master\]'"
  kg WINSCP_AUTOCONNECT_SITE=kc1 WINSCP_UITEST="print|right"
  chk "...and the saved site connects with it" "has '^\[panel right\] /config'"
  KEK=00112233445566778899aabbccddeeff0123456789abcdeffedcba9876543210
  kg WINSCP_UITEST="savesite|kce|127.0.0.1:2223:winscp:;siteopts|kce|encryptKey=$KEK;siteopts|kce;renamesite|kce|kcf;siteopts|kcf"
  chk "the key for encrypting files, too: its own item, which follows the site; only a marker in the settings" \
      "[ \"\$(grep -ac 'encryptKey=$KEK encryptFiles=true' $OUT)\" = 3 ] && [ \"\$(kval kcf encryptKey)\" = keychain: ] && kitem kcf \"FreeSCP encryption key [$KORG]\" && ! kitem kce \"FreeSCP encryption key [$KORG]\" && ! defaults read $KPL | grep -c $KEK >/dev/null"
  kg WINSCP_UITEST="deletesite|kcf"; chk "...and goes with it" "[ \"\$(kcount)\" = 3 ]"

  kg WINSCP_UITEST="renamesite|kc1|kc1 renamed;siteinfo|kc1 renamed"
  chk "renaming a site moves its items (none left under the old name)" \
      "has 'renamesite. kc1 -> kc1 renamed ok=1' && has 'pass=<winscp123> proxypass=<px-pw> tunnelpass=<tun-pw>' && kitem 'kc1 renamed' && ! kitem kc1 && ! kitem kc1 \"$SVCP\" && ! kitem kc1 \"$SVCT\" && [ \"\$(kcount)\" = 3 ]"
  kg WINSCP_UITEST="savesite|kc1 renamed|127.0.0.1:2223:winscp:changed-pw"
  chk "saving it again: the password changed in its item, the cleared proxy / tunnel passwords' items deleted" \
      "kitem 'kc1 renamed' && ! kitem 'kc1 renamed' \"$SVCP\" && ! kitem 'kc1 renamed' \"$SVCT\" && [ \"\$(kcount)\" = 1 ]"
  kg WINSCP_UITEST="deletesite|kc1 renamed"
  chk "deleting a site deletes its items" "[ \"\$(kcount)\" = 0 ] && [ -z \"\$(kval 'kc1 renamed' host)\" ]"

  defaults delete $KPL >/dev/null 2>&1
  defaults write $KPL "sites.old.host" -string 127.0.0.1; defaults write $KPL "sites.old.port" -int 2223
  defaults write $KPL "sites.old.user" -string winscp; defaults write $KPL "sites.old.pass" -string winscp123
  defaults write $KPL "sites.old.tunnelPass" -string "tun ñ pw"
  defaults write $KPL "sites.tagged.host" -string h; defaults write $KPL "sites.tagged.pass" -string "plain:keychain:x"
  kg WINSCP_UITEST="siteinfo|old;siteinfo|tagged"
  chk "passwords stored as typed (older version) are moved into the keychain at start" \
      "[ \"\$(kval old)\" = keychain: ] && [ \"\$(kval old tunnelPass)\" = keychain: ] && kitem old && kitem old \"$SVCT\" && has 'pass=<winscp123>' && has 'tunnelpass=<tun ñ pw>'"
  chk "...also a password that itself looks like a marker" "kitem tagged && has 'site. tagged ok=1 user= pass=<keychain:x>'"

  kg WINSCP_MASTER_PASSWORD=mpw-1 WINSCP_UITEST="master|set|mpw-1;keychain|state"
  chk "a master password replaces the keychain: encrypted in the settings, the items deleted" \
      "has 'master=1' && has 'enabled=0' && [ \"\$(kcount)\" = 0 ] && kval old | grep -q '^enc:' && kval old tunnelPass | grep -q '^enc:'"
  kg WINSCP_MASTER_PASSWORD=mpw-1 WINSCP_UITEST="siteinfo|old"
  chk "...and opens with the master password" "has 'pass=<winscp123>' && has 'tunnelpass=<tun ñ pw>'"
  kg WINSCP_MASTER_PASSWORD=mpw-1 WINSCP_UITEST="master|remove|mpw-1;keychain|state"
  chk "removing the master password moves them back into the keychain, not to plain text" \
      "has 'master=0' && has 'enabled=1' && [ \"\$(kval old)\" = keychain: ] && kitem old && [ \"\$(kcount)\" = 3 ]"

  kg FREESCP_KEYCHAIN=off WINSCP_UITEST="siteinfo|old;keychain|state"
  chk "no keychain to read (another computer, a copied settings file): no password, no crash" "[ \$RC -eq 0 ] && has 'site. old ok=1' && has 'pass=<>' && has 'available=0'"

  security lock-keychain "$KC"
  kg WINSCP_UITEST="siteinfo|old;savesite|old|127.0.0.1:2223:winscp:;siteinfo|old;renamesite|old|old2;keychain|off;savesite|new|127.0.0.1:2223:winscp:new-pw"
  security unlock-keychain -p e2e-kc "$KC"
  chk "a locked keychain (never a dialog in a test): no password, and no plain text anywhere" \
      "[ \$RC -eq 0 ] && has 'pass=<>' && has 'savesite. new ok=0' && [ -z \"\$(kval new host)\" ] && ! defaults read $KPL | grep -q new-pw"
  chk "...saving the form filled without it keeps the item; rename and turning it off change nothing" \
      "has 'savesite. old ok=1' && [ \"\$(kval old)\" = keychain: ] && kitem old && has 'renamesite. old -> old2 ok=0' && has 'keychain. off ok=0' && [ -z \"\$(kval old2 host)\" ]"

  security delete-generic-password -s "$SVC" -a old "$KC" >/dev/null 2>&1
  kg WINSCP_UITEST="siteinfo|old;savesite|old|127.0.0.1:2223:winscp:again-pw;siteinfo|old"
  chk "an item deleted in Keychain Access: that site has no password (the others keep theirs); saving it again works" \
      "[ \$RC -eq 0 ] && has 'pass=<> proxypass=<> tunnelpass=<tun ñ pw>' && kitem old && has 'pass=<again-pw>'"

  kg WINSCP_UITEST="keychain|off;keychain|state"
  chk "turned off in Preferences: back in the settings as typed, the items deleted" \
      "has 'keychain. off ok=1' && has 'wanted=0 enabled=0' && [ \"\$(kval old)\" = again-pw ] && [ \"\$(kval tagged)\" = plain:keychain:x ] && [ \"\$(kcount)\" = 0 ]"
  kg WINSCP_UITEST="savesite|kc2|127.0.0.1:2223:winscp:other-pw;keychain|state"
  chk "...and stays off: a new site is stored as typed" "has 'enabled=0' && [ \"\$(kval kc2)\" = other-pw ] && [ \"\$(kcount)\" = 0 ]"
  kg WINSCP_UITEST="keychain|on;keychain|state;siteinfo|kc2"
  chk "turned on again: every password back in its own item" "has 'enabled=1' && [ \"\$(kval kc2)\" = keychain: ] && kitem kc2 && has 'pass=<other-pw>' && [ \"\$(kcount)\" = 3 ]"

  kg WINSCP_UITEST="deletesite|old;deletesite|tagged;deletesite|kc2"; defaults delete $KPL >/dev/null 2>&1
  remembers "defaults read $KPL"
  kg WINSCP_UITEST="savesite|r2|127.0.0.1:2223:winscp:winscp123;master|set|rm-pw-1;master|remember|1"; security lock-keychain "$KC"
  kg WINSCP_UITEST="siteinfo|r2;master|state"; security unlock-keychain -p e2e-kc "$KC"
  chk "a locked keychain: the master password is asked for, and stays remembered" "has 'could not be read' && has 'pass=<> ' && has 'remembered=1' && [ \"\$(kcount)\" = 1 ]"
  kg WINSCP_UITEST="siteinfo|r2"; chk "...it opens again afterwards" "has 'pass=<winscp123>'"
  rm -rf "$W/kcshots"; mkdir -p "$W/kcshots"
  kg WINSCP_PREFS_TAB=5 WINSCP_DIALOG_SHOTS="$W/kcshots" WINSCP_DIALOG_SET="preferences.rememberMaster=0" WINSCP_UITEST="prefs;master|state"
  chk "Preferences > Security: turned off there, it is deleted at once" "[ -s $W/kcshots/preferences.png ] && has 'remembered=0' && [ \"\$(kcount)\" = 0 ]"
  kg WINSCP_UITEST="master|remove|rm-pw-1;deletesite|r2"
  rm -rf "$W/kcshots"; mkdir -p "$W/kcshots"
  kg WINSCP_UITEST="prefs" WINSCP_PREFS_TAB=5 WINSCP_DIALOG_SHOTS="$W/kcshots"
  chk "Preferences > Security renders with the keychain switch" "[ -s $W/kcshots/preferences.png ]"

  security delete-keychain "$KC" 2>/dev/null; security list-keychains -d user -s $SAVED_LIST
  defaults delete $KPL >/dev/null 2>&1
  chk "the user's own keychains were not touched (no item of the test store, the search list as before)" \
      "! security find-generic-password -s '$SVC' >/dev/null 2>&1 && [ \"\$(security list-keychains -d user | tr -d '\"' | xargs)\" = \"$SAVED_LIST\" ]"
  tmo 60 env QT_QPA_PLATFORM=offscreen WINSCP_NO_AUTOLOGIN=1 WINSCP_SETTINGS_ORG=$KORG WINSCP_UITEST="keychain|state" "$APP" > "$OUT" 2>&1
  chk "a scripted run without FREESCP_KEYCHAIN never uses the user's keychain" "has 'available=0'"
  defaults delete $KPL >/dev/null 2>&1
  fi
  fi
fi

#==============================================================================================
# Open Terminal (GitHub issue #2) and a site's directories.
if want terminal; then
  # parts: key open site
  TK="$W/tk"; rm -rf "$TK"; mkdir -p "$TK/dir with 'quote"
  run offline=1 -- "toppk|$K/k_enc|$TK/k_enc.ppk|keypass" "toppk|$K/k_plain|$TK/dir with 'quote/k plain.ppk|"
  PPKRC=$RC
  tkpath() { sed -n 's/.*path=\(.*\) temporary=.*/\1/p' "$OUT"; }
  GO="$W/gui.out"
  export QT_QPA_PLATFORM=offscreen WINSCP_NO_AUTOLOGIN=1
  gui() { tmo 120 env "$@" "$APP" > "$GO" 2>&1; RC=$?; cp "$GO" "$OUT"; }
  ghas() { grep -aq -- "$1" "$GO"; }
  if part key; then
  echo "== terminal: the key Open Terminal hands to ssh"
  chk "fixtures: OpenSSH keys written as .ppk" "[ $PPKRC -eq 0 ] && head -1 $TK/k_enc.ppk | grep -q PuTTY-User-Key-File"
  run offline=1 -- "termkey|$TK/k_enc.ppk|keypass"; P1="$(tkpath)"
  chk "an encrypted .ppk becomes an OpenSSH key (same key, same passphrase, 0600)" \
      "[ $RC -eq 0 ] && has 'temporary=1' && [ \"\$(ssh-keygen -y -P keypass -f '$P1' | cut -d' ' -f1-2)\" = \"\$(cut -d' ' -f1-2 $K/k_enc.pub)\" ] && [ \"\$(perm '$P1')\" = 600 ] && ! ssh-keygen -y -P '' -f '$P1' >/dev/null 2>&1"
  rm -f "$P1"
  run offline=1 -- "termkey|$TK/k_enc.ppk|wrong";   chk "a wrong passphrase is reported (the app then asks for it)" "[ $RC -eq 2 ] && has 'wrongpass=1'"
  run offline=1 -- "termkey|$K/k_plain|";            chk "an OpenSSH key is used as it is" "[ $RC -eq 0 ] && has \"path=$K/k_plain temporary=0\""
  run offline=1 -- "termkey|$K/k_agent.pub|";        chk "a .pub (picks the agent's key) is used as it is" "[ $RC -eq 0 ] && has 'temporary=0'"
  mkdir -p "$TK/a%hb"; cp "$K/k_plain" "$TK/a%hb/k"
  run offline=1 -- "termkey|$TK/a%hb/k|"; P1="$(tkpath)"
  chk "a path with '%' (ssh cannot take it): a temporary link to it" "[ $RC -eq 0 ] && has 'temporary=1' && [ -L '$P1' ] && [ \"\$(readlink '$P1')\" = '$TK/a%hb/k' ]"
  rm -f "$P1"
  fi

  if part open; then
  echo "== terminal: the app's Open Terminal (offscreen: the script is written, not opened, and run here)"
  if command -v ssh >/dev/null 2>&1; then
    printf '#!/bin/sh\necho keypass\n' > "$TK/askpass"; chmod +x "$TK/askpass"
    printf 'StrictHostKeyChecking no\nUserKnownHostsFile /dev/null\nLogLevel ERROR\nPasswordAuthentication no\nKbdInteractiveAuthentication no\n' > "$TK/ssh_config"
    # termrun <label> <env...>: Open Terminal, then run its script with a remote command instead of a shell
    termrun() {
      local label="$1"; shift
      gui "$@" WINSCP_UITEST="terminal"
      local sc; sc="$(sed -n 's/^\[terminal\] //p' "$GO")"
      if [ -z "$sc" ] || [ ! -f "$sc" ]; then bad "$label: no script"; return; fi
      sed -i.bak "s|^ssh |ssh -F $TK/ssh_config |; s|ProxyCommand=ssh |ProxyCommand=ssh -F $TK/ssh_config |; \$ s|\$| 'echo TERMINAL-OK \$(hostname)'|" "$sc"; rm -f "$sc.bak"
      cp "$sc" "$TK/last-script"
      TERM=dumb SSH_ASKPASS="$TK/askpass" SSH_ASKPASS_REQUIRE=force DISPLAY=:0 tmo 60 bash "$sc" < /dev/null > "$OUT" 2>&1
      chk "$label" "has TERMINAL-OK && [ ! -e '$sc' ] && [ \"\$(ls /tmp/.freescp-term-key-* 2>/dev/null | wc -l | tr -d ' ')\" = 0 ]"
    }
    termrun "encrypted .ppk: ssh logs in with the key; the script and the converted key are removed" \
      "WINSCP_AUTOCONNECT=127.0.0.1:2223:winscp:keypass:sftp:$TK/k_enc.ppk"
    termrun ".ppk in a directory with spaces and a quote (SCP session)" \
      "WINSCP_AUTOCONNECT=127.0.0.1:2223:winscp::scp:$TK/dir with 'quote/k plain.ppk"
    termrun "OpenSSH key: passed to ssh as it is" "WINSCP_AUTOCONNECT=127.0.0.1:2223:winscp:keypass:sftp:$K/k_enc"
    termrun "jump host with its own .ppk key (ProxyCommand), target by key" \
      "WINSCP_AUTOCONNECT=freescp-e2e-sshd:2222:winscp:keypass:sftp:$TK/k_enc.ppk" "WINSCP_AC_TUNNEL=127.0.0.1:2224:jumper:keypass:$TK/k_enc.ppk"
    gui "WINSCP_AUTOCONNECT=127.0.0.1:2223:winscp:winscp123:sftp" WINSCP_UITEST="terminal"
    sc="$(sed -n 's/^\[terminal\] //p' "$GO")"
    chk "a password session: plain ssh (no -i), as before" "[ -f '$sc' ] && grep -q \"^ssh -p 2223 -- 'winscp@127.0.0.1'\" '$sc'"; rm -f "$sc"
    # A site may come from someone else: nothing in it may become an ssh option or a shell command.
    PW="$TK/pwned"; mkdir -p "$TK/evil \$(touch $PW)%h"; cp "$K/k_enc" "$TK/evil \$(touch $PW)%h/k \"'q"
    termrun "a key path with \$( ), quotes and % (also inside the jump host's ProxyCommand): used as a path" \
      "WINSCP_AUTOCONNECT=freescp-e2e-sshd:2222:winscp:keypass:sftp:$TK/evil \$(touch $PW)%h/k \"'q" "WINSCP_AC_TUNNEL=127.0.0.1:2224:jumper:keypass:$TK/evil \$(touch $PW)%h/k \"'q"
    chk "  ... nothing in it was run, and the key itself is still there (only the link to it was removed)" "[ ! -e '$PW' ] && [ -f \"$TK/evil \\\$(touch $PW)%h/k \\\"'q\" ]"
    # (host and user names that would be ssh options or commands are refused: tests/logic_test.cpp)
  else
    skip "Open Terminal: no ssh client on this machine"
  fi
  fi

  if part site; then
  echo "== terminal: a site's directories (Advanced > Directories)"
  ORG="${WINSCP_SETTINGS_ORG:-WinSCP-native-port-test}"; DOM="com.$(echo "$ORG" | tr 'A-Z' 'a-z').WinSCP"
  defaults delete "$DOM" >/dev/null 2>&1; rm -rf "$HOME/.config/$ORG" 2>/dev/null
  mkdir -p "$DATA/sshhome/e2e-dirs/web" "$W/local dir ñ"; echo x > "$DATA/sshhome/e2e-dirs/web/index.html"; echo y > "$W/local dir ñ/here.txt"
  gui WINSCP_UITEST="savesite|e2e-dirs|127.0.0.1:2223:winscp:winscp123||||/config/e2e-dirs/web|$W/local dir ñ;siteinfo|e2e-dirs;connectsite|e2e-dirs;print|right;print|left"
  chk "saved with the site" "ghas 'remotedir=</config/e2e-dirs/web> localdir=<$W/local dir ñ>'"
  chk "connecting opens both panels there" "ghas '^\[panel right\] /config/e2e-dirs/web' && ghas 'index.html' && ghas \"^\\[panel left\\] $W/local dir ñ\" && ghas 'here.txt'"
  gui WINSCP_UITEST="savesite|e2e-dirs-bad|127.0.0.1:2223:winscp:winscp123||||/config/e2e-no-such-dir|;connectsite|e2e-dirs-bad;print|right"
  chk "a remote directory that is gone: reported, the session stays in the home directory" "ghas \"Error changing directory to '/config/e2e-no-such-dir'\" && ghas '^\[panel right\] /config\$'"
  gui WINSCP_LOGIN_SELECT_SITE=e2e-dirs WINSCP_LOGIN_OPEN_ADVANCED=1 WINSCP_DIALOG_SET="advanced.remoteDir=/config;advanced.localDir=" WINSCP_DIALOG_ACCEPT=advanced WINSCP_LOGIN_SAVE_AS=e2e-dirs2 WINSCP_UITEST="login;siteinfo|e2e-dirs2"
  chk "edited in Advanced Site Settings and saved" "ghas 'site\] e2e-dirs2 ok=1 .* remotedir=</config> localdir=<>'"
  gui WINSCP_DIALOG_SHOTS=$W/shots WINSCP_LOGIN_OPEN_ADVANCED=1 WINSCP_ADVANCED_TAB=4 WINSCP_UITEST="login"
  chk "the Directories page renders" "[ $RC -eq 0 ] && [ -s $W/shots/advanced.png ]"; cp "$W/shots/advanced.png" "$W/shots/advanced-directories.png" 2>/dev/null
  rm -rf "$DATA/sshhome/e2e-dirs" "$TK"
  unset QT_QPA_PLATFORM WINSCP_NO_AUTOLOGIN
  fi
fi

#==============================================================================================
# Regressions found by the code review of the 0.4 round (each was a way to lose or misplace data).
if want review; then
  echo "== review (offscreen)"
  SH="$W/shots"; GO="$W/gui.out"; mkdir -p "$SH"
  export QT_QPA_PLATFORM=offscreen WINSCP_NO_AUTOLOGIN=1
  AC="WINSCP_AUTOCONNECT=127.0.0.1:2223:winscp:winscp123:sftp"
  gui() { tmo 120 env "$@" "$APP" > "$GO" 2>&1; RC=$?; cp "$GO" "$OUT"; }
  ghas() { grep -aq -- "$1" "$GO"; }
  ORG="${WINSCP_SETTINGS_ORG:-WinSCP-native-port-test}"; DOM="com.$(echo "$ORG" | tr 'A-Z' 'a-z').WinSCP"; CONF="$HOME/.config/$ORG/WinSCP.conf"
  sdump() { if [ "$(uname)" = Darwin ]; then defaults read "$DOM" 2>/dev/null; else cat "$CONF" 2>/dev/null; fi; }
  defaults delete "$DOM" >/dev/null 2>&1; rm -rf "$HOME/.config/$ORG" 2>/dev/null
  RL="$W/rv"; rm -rf "$RL"; mkdir -p "$RL/sub"; echo one > "$RL/a.txt"; echo two > "$RL/b.txt"
  RR=/config/e2e-rv; HR="$DATA/sshhome/e2e-rv"; rm -rf "$HR"; mkdir -p "$HR/a" "$HR/b" "$HR/sub"; chmod -R 777 "$HR"
  echo in-a > "$HR/a/same.txt"; echo in-b > "$HR/b/same.txt"; echo r > "$HR/r.txt"; chmod 666 "$HR"/*/same.txt "$HR/r.txt"

  # an upload over a file that can be neither overwritten nor deleted must fail, not loop for ever
  mkdir -p "$HR/ro"; echo old > "$HR/ro/x.txt"; chmod 444 "$HR/ro/x.txt"; chmod 555 "$HR/ro"; echo new > "$RL/x.txt"
  TMO=40 run $SSH -- "ls|$RR/ro" "putplain|$RL/x.txt|$RR/ro" "put|$RL/x.txt|$RR/ro" "ls|/config"
  chmod 777 "$HR/ro"; chmod 666 "$HR/ro/x.txt"
  chk "upload over a read-only file in a read-only directory: a failure, not an endless loop; the session keeps working" \
      "[ $RC -eq 2 ] && [ \$(grep -c '^FAIL put' $OUT) = 2 ] && has '^OK   ls|/config' && [ \"\$(cat $HR/ro/x.txt)\" = old ]"

  # two tabs: a login that fails leaves the tab shown as the active one, and what the window knows of the
  # server (Open Terminal, Home) follows the tab. (Both went to the last tab: a folder made in the wrong server.)
  gui WINSCP_UITEST="savesite|e2e-ta|127.0.0.1:2223:winscp:winscp123||||$RR/a|;savesite|e2e-tb|localhost:2223:winscp:winscp123||||$RR/b|;savesite|e2e-bad|127.0.0.1:1:x:y;connectsite|e2e-ta;connectsite|e2e-tb;tab|0;connectsite|e2e-bad;tabs;mkdir|right|made;terminal;deletesite|e2e-ta;deletesite|e2e-tb;deletesite|e2e-bad"
  sc="$(sed -n 's/^\[terminal\] //p' "$GO")"
  chk "two tabs, a third login fails: the next command goes to the server of the tab shown" "[ $RC -eq 0 ] && ghas 'count=2 current=0 engine-active=0' && [ -d $HR/a/made ] && [ ! -e $HR/b/made ]"
  if [ -n "$sc" ]; then chk "Open Terminal goes to the server of the tab shown, not the one connected last" "grep -q 'winscp@127.0.0.1' '$sc'"; rm -f "$sc"; else skip "Open Terminal: no script"; fi
  rm -rf "$HR/a/made"

  # dropped on a folder of the list: into that folder; the panel and the session stay where they are
  mkdir -p "$HR/drop/in" "$HR/drop/other" "$RL/dl/box"; echo d1 > "$HR/drop/r1.txt"; echo d2 > "$HR/drop/r2.txt"; echo up > "$RL/dl/u.txt"; echo own > "$RL/dl/o.txt"; chmod -R 777 "$HR/drop"
  gui $AC WINSCP_UITEST="nav|left|$RL/dl;nav|right|$RR/drop;select|left|u.txt;drop|left|right|in;waitidle;select|right|r1.txt;drop|right|left|box;waitidle;dropurl|right|$RL/dl/u.txt|other;waitidle;mkdir|right|still-here;print|right"
  chk "files dropped on a folder go into it: upload, download, from outside; the next command stays in the panel's directory" \
      "[ $RC -eq 0 ] && [ -f $HR/drop/in/u.txt ] && [ ! -e $HR/drop/u.txt ] && [ -f $RL/dl/box/r1.txt ] && [ ! -e $RL/dl/r1.txt ] && [ -f $HR/drop/other/u.txt ] && [ -d $HR/drop/still-here ]"
  gui $AC WINSCP_UITEST="nav|left|$RL/dl;nav|right|$RR/drop;select|right|r2.txt;drop|right|right|;drop|right|right|in;select|left|o.txt;drop|left|left|box;select|right|r1.txt;drop|right|right|.."
  chk "within a panel: moved into the folder (or the parent); dropped beside the folders nothing happens" \
      "[ $RC -eq 0 ] && [ -f $HR/drop/in/r2.txt ] && [ ! -e $HR/drop/r2.txt ] && [ -f $RL/dl/box/o.txt ] && [ ! -e $RL/dl/o.txt ] && [ -f $HR/r1.txt ] && [ ! -e $HR/drop/r1.txt ]"
  rm -rf "$HR/drop" "$HR/r1.txt" "$RL/dl"

  # Find: Download, Edit and Delete act on the file that was found, wherever it is
  mkdir -p "$HR/fa/deep" "$HR/fa/other" "$RL/fd"; echo wanted > "$HR/fa/deep/needle.txt"; echo keep > "$HR/fa/other/needle2.txt"; chmod -R 777 "$HR/fa"
  gui $AC WINSCP_FIND_ACT=download WINSCP_DIALOG_ACCEPT=copy WINSCP_UITEST="nav|left|$RL/fd;nav|right|$RR/fa;find|right|needle.txt;waitidle"
  chk "Find > Download: the file found, into the local panel's directory" "[ \"\$(cat $RL/fd/needle.txt)\" = wanted ]"
  gui $AC WINSCP_FIND_ACT=delete WINSCP_UITEST="nav|right|$RR/fa;find|right|needle.txt"
  chk "Find > Delete asks first (No keeps the file)" "ghas \"delete file 'needle.txt'\" && [ -f $HR/fa/deep/needle.txt ]"
  gui $AC "WINSCP_FIND_ACT=delete!" WINSCP_UITEST="nav|right|$RR/fa;find|right|needle.txt"
  chk "Find > Delete: that file and no other" "[ ! -e $HR/fa/deep/needle.txt ] && [ -f $HR/fa/other/needle2.txt ]"
  rm -rf "$HR/fa" "$RL/fd"

  # the editor's Reload lists the file's own directory: the panel must get its directory back
  gui $AC WINSCP_UITEST="nav|right|$RR/a;select|right|same.txt;edit|right;nav|right|$RR/b;editreload;select|right|same.txt;delete|right;print|right;editclose"
  chk "after Reload in the editor, Delete in the panel deletes the panel's file, not the editor's" "ghas 'reloaded=1' && [ -f $HR/a/same.txt ] && [ ! -e $HR/b/same.txt ]"
  echo in-b > "$HR/b/same.txt"; chmod 666 "$HR/b/same.txt"
  gui $AC WINSCP_UITEST="nav|right|$RR/a;select|right|same.txt;edit|right;connect|127.0.0.1:2224:jumper:jump456:sftp;editappend|X;editsave;editreload;tab|0;editsave;editclose"
  chk "a file opened from one tab is not saved to (or reloaded from) the server of another tab" \
      "[ \$(grep -ac 'belongs to another session' $GO) -ge 2 ] && ghas 'saved=0' && ghas 'reloaded=0' && ghas 'saved=1' && [ \"\$(tr -d '\\n' < $HR/a/same.txt)\" = in-aX ] && [ ! -e $DATA/jumphome/e2e-rv ]"
  echo in-a > "$HR/a/same.txt"; chmod 444 "$HR/a/same.txt"; chmod 555 "$HR/a"
  gui $AC WINSCP_UITEST="nav|right|$RR/a;select|right|same.txt;edit|right;editappend|Y;editsave;editinfo;editclose"
  chmod 777 "$HR/a"; chmod 666 "$HR/a/same.txt"
  chk "an upload that fails leaves the editor's text marked as not saved, and says so" "ghas 'was not uploaded' && ghas 'saved=0' && ghas 'modified=1' && [ \"\$(cat $HR/a/same.txt)\" = in-a ]"
  cp "$RL/a.txt" "$RL/close.txt"
  gui WINSCP_UITEST="nav|left|$RL;select|left|close.txt;edit|left;editappend|unsaved;closewindow"
  chk "closing the main window with unsaved text in an editor asks, and saves" "ghas 'was modified. Save the changes' && grep -q unsaved $RL/close.txt"
  printf 'a\r\nb\r\nc\r\nd\n' > "$RL/mixed.txt"
  gui WINSCP_UITEST="nav|left|$RL;select|left|mixed.txt;edit|left;editinfo;editappend|x;editsave;editclose"
  chk "a file with mixed line endings: shown as such, saving asks first" "ghas 'eol=CR/LF(mixed)' && ghas 'mixes different line endings' && ghas 'saved=1' && [ \"\$(od -An -c $RL/mixed.txt | tr -d ' \\n')\" = 'a\\r\\nb\\r\\nc\\r\\nd\\r\\nx' ]"

  # a relative target of Duplicate / Move To is below the panel's directory, never "/"
  gui $AC WINSCP_DIALOG_SET="duplicate.target=sub" WINSCP_DIALOG_ACCEPT=duplicate WINSCP_UITEST="nav|right|$RR;select|right|r.txt;duplicate|right"
  chk "Duplicate with a relative target directory" "cmp -s $HR/r.txt $HR/sub/r.txt && [ ! -e $DATA/sshhome/r.txt ]"
  gui WINSCP_DIALOG_SET="moveto.target=sub" WINSCP_DIALOG_ACCEPT=moveto WINSCP_UITEST="nav|left|$RL;select|left|b.txt;moveto|left"
  chk "Move To with a relative target directory (local)" "[ -f $RL/sub/b.txt ] && [ ! -e $RL/b.txt ] && [ ! -e /b.txt ]"
  # a typed copy target: trailing slash is fine; a directory that cannot be opened cancels (also locally)
  gui $AC WINSCP_COPY_TARGET="$RR/sub/" WINSCP_DIALOG_ACCEPT=copy WINSCP_UITEST="nav|left|$RL;nav|right|$RR;select|left|a.txt;copy|left;waitidle"
  chk "F5 with a typed target ending in '/'" "cmp -s $RL/a.txt $HR/sub/a.txt"
  gui $AC WINSCP_COPY_TARGET="$RL/e2e-nope/" WINSCP_DIALOG_ACCEPT=copy WINSCP_UITEST="nav|left|$RL;nav|right|$RR;select|right|r.txt;copy|right;waitidle"
  chk "F5 into a local directory that does not exist is cancelled, not redirected to the previous directory" "[ ! -e $RL/r.txt ] && [ ! -e $RL/e2e-nope ]"
  gui $AC WINSCP_UITEST="nav|left|$RL;nav|right|$RR;select|right|a;props|right"
  touch "$RL/exists.txt"; echo keep > "$RL/exists.txt"
  # synchronized browsing: a panel that could not move does not drag the other one along
  # the tab is changed while a transfer runs: it goes on over its own connection
  head -c 6000000 /dev/urandom > "$HR/big.bin"; chmod 666 "$HR/big.bin"
  gui $AC WINSCP_UITEST="connect|127.0.0.1:2224:jumper:jump456:sftp;tab|0;nav|left|$RL;nav|right|$RR;setxfer|speed=1500;select|right|big.bin;xfer|right;tab|1;tabs;waitidle;setxfer|defaults=1;tabs"
  chk "the tab can be changed while a transfer runs; the transfer completes from the right server" "ghas 'tabs\\] count=2 current=1 engine-active=1' && cmp -s $HR/big.bin $RL/big.bin"

  # master password not given: saving a site keeps its encrypted passwords
  gui WINSCP_UITEST="savesite|e2e-rv|127.0.0.1:2223:winscp:winscp123|proxy-pw|tunnel-pw;master|set|M-rv"
  E0="$(sdump | grep -c 'enc:')"
  gui WINSCP_LOGIN_SELECT_SITE=e2e-rv WINSCP_LOGIN_SAVE_AS=e2e-rv WINSCP_UITEST="login"
  gui WINSCP_MASTER_PASSWORD=M-rv WINSCP_UITEST="siteinfo|e2e-rv"
  chk "a site saved again without the master password keeps its encrypted passwords" "[ \"$E0\" = 3 ] && [ \$(sdump | grep -c 'enc:') = 3 ] && ghas 'pass=<winscp123> proxypass=<proxy-pw> tunnelpass=<tunnel-pw>'"
  gui WINSCP_MASTER_PASSWORD=M-rv WINSCP_UITEST="master|remove|M-rv"

  # keep up to date: an error in one directory never becomes "synchronize everything" (with delete)
  KL="$W/keep"; HK="$DATA/sshhome/e2e-keep"; rm -rf "$KL" "$HK"; mkdir -p "$KL/sub" "$KL/pre/deep" "$HK/sub"; chmod -R 777 "$HK"
  echo a > "$KL/a.txt"; cp "$KL/a.txt" "$HK/"; echo s > "$KL/sub/s.txt"; cp "$KL/sub/s.txt" "$HK/sub/"; echo p > "$KL/pre/deep/p.txt"
  echo remote-only > "$HK/sub/remote-only.txt"; echo remote-top > "$HK/remote-top.txt"; chmod 666 "$HK"/*.txt "$HK"/sub/*.txt
  : > "$GO"; ( until_true 30 "grep -aqs '^.keep.*Watching' $GO"; sleep 1; echo p2 >> "$KL/pre/deep/p.txt" ) &
  gui $AC WINSCP_KEEP_UNTIL="p.txt" WINSCP_KEEP_MS=40000 WINSCP_DIALOG_SET="keepuptodate.delete=1;keepuptodate.initial=0" WINSCP_UITEST="nav|left|$KL;nav|right|/config/e2e-keep;keepuptodate"
  wait
  chk "a change in a local directory missing on the server uploads that directory; remote files elsewhere are not deleted" \
      "[ -f $HK/pre/deep/p.txt ] && grep -q p2 $HK/pre/deep/p.txt && [ -f $HK/sub/remote-only.txt ] && [ -f $HK/remote-top.txt ] && ! ghas 'Delete remote'"
  rm -rf "$HK" "$HR"
  unset QT_QPA_PLATFORM WINSCP_NO_AUTOLOGIN
fi

#==============================================================================================
# A forwarder (e2e/switchfwd.py) on 127.0.0.1:$FWP whose server the test changes while it runs:
# the sshd (2223) or the jump host (2224, another host key: the man in the middle), "drop" (the
# connection breaks) or "hang" (a dead network: no data either way).
FWP=$(freeport); FWC="$W/fwd.ctl"; FWPID=""
fwd()      { echo "$1" > "$FWC"; }
fwdstart() {
  [ -n "$FWPID" ] && return 0
  command -v python3 >/dev/null 2>&1 || return 1
  fwd 127.0.0.1:2223
  python3 "$(dirname "$0")/e2e/switchfwd.py" $FWP "$FWC" > "$W/fwd.out" 2>&1 & FWPID=$!
  for _ in 1 2 3 4 5 6 7 8 9 10; do nc -z 127.0.0.1 $FWP 2>/dev/null && return 0; sleep 0.3; done
  sleep 1; return 0
}
fwdstop()  { [ -n "$FWPID" ] && kill $FWPID 2>/dev/null; wait $FWPID 2>/dev/null; FWPID=""; }
trap fwdstop EXIT
NLOG="$FREESCP_LOG_DIR/freescp.log"
noreentry() { ! grep -q "REENTRANT" "$NLOG" 2>/dev/null; }

if want hostkey; then
  echo "== hostkey: the server's identity is checked, remembered and pinned"
  if fwdstart; then
    FW="port=$FWP user=winscp pass=winscp123"; : > "$NLOG"
    hk() { export WINSCP_INI="$W/hk-$1.ini"; }            # a host key cache of its own per case
    stored() { cat "$WINSCP_INI" 2>/dev/null | grep -c "@$FWP:127.0.0.1="; true; }
    hk none; rm -f "$WINSCP_INI"
    run $FW noquery=1 -- ls
    chk "no one to ask (headless): an unknown server is refused" "[ $RC -ne 0 ] && has \"Host key wasn't verified\" && [ \"\$(stored)\" = 0 ]"
    hk cancel; rm -f "$WINSCP_INI"
    WINSCP_QUERY_ANSWER=Cancel run $FW -- ls
    chk "unknown server, Cancel: not connected, nothing remembered" "[ $RC -ne 0 ] && has 'CONFIRM Continue connecting to an unknown server' && has '\\[Accept|Connect Once|Cancel\\]' && [ \"\$(stored)\" = 0 ]"
    hk once; rm -f "$WINSCP_INI"
    WINSCP_QUERY_ANSWER="Connect Once" run $FW -- ls
    chk "Connect Once: connected, nothing remembered" "[ $RC -eq 0 ] && has '-> Connect Once' && [ \"\$(stored)\" = 0 ]"
    WINSCP_QUERY_ANSWER="Connect Once" run $FW -- ls
    chk "... so the next connection asks again" "[ $RC -eq 0 ] && has CONFIRM"
    hk accept; rm -f "$WINSCP_INI"
    run $FW -- ls
    chk "Accept (the default): connected, the key is remembered as WinSCP stores it" "[ $RC -eq 0 ] && has '-> Accept' && grep -q '^ssh-ed25519@$FWP:127.0.0.1=0x' $WINSCP_INI"
    run $FW -- ls
    chk "a remembered server is not asked about again" "[ $RC -eq 0 ] && ! has CONFIRM"
    fwd 127.0.0.1:2224; K0="$(grep "@$FWP:" $WINSCP_INI)"
    run $FW -- ls
    chk "another server behind the same address: the security breach warning, refused by default" \
        "[ $RC -ne 0 ] && has 'CONFIRM CHANGED' && has '\\[Update|Add|Connect Once|Cancel\\] -> Cancel' && [ \"\$(grep '@$FWP:' $WINSCP_INI)\" = \"$K0\" ]"
    WINSCP_QUERY_ANSWER="Connect Once" run $FW user=jumper pass=jump456 -- ls
    chk "... Connect Once connects without forgetting the first key" "[ $RC -eq 0 ] && [ \"\$(grep '@$FWP:' $WINSCP_INI)\" = \"$K0\" ]"
    WINSCP_QUERY_ANSWER=Add run $FW user=jumper pass=jump456 -- ls
    fwd 127.0.0.1:2223; run $FW -- ls; R1=$RC; fwd 127.0.0.1:2224; run $FW user=jumper pass=jump456 -- ls; R2=$RC
    chk "... Add: both keys are accepted from then on" "[ $R1 -eq 0 ] && [ $R2 -eq 0 ] && ! has CONFIRM && grep '@$FWP:' $WINSCP_INI | grep -q ';'"
    hk update; rm -f "$WINSCP_INI"; fwd 127.0.0.1:2223
    run $FW -- ls; fwd 127.0.0.1:2224; K0="$(grep "@$FWP:" $WINSCP_INI)"
    WINSCP_QUERY_ANSWER=Update run $FW user=jumper pass=jump456 -- ls; R1=$RC
    run $FW user=jumper pass=jump456 -- ls; R2=$RC; H2=$(grep -c CONFIRM $OUT)
    fwd 127.0.0.1:2223; run $FW -- ls
    chk "... Update: the new key replaces the old one" "[ $R1 -eq 0 ] && [ $R2 -eq 0 ] && [ $H2 = 0 ] && has 'CONFIRM CHANGED' && ! grep '@$FWP:' $WINSCP_INI | grep -q ';' && [ \"\$(grep '@$FWP:' $WINSCP_INI)\" != \"$K0\" ]"

    echo "== hostkey: parallel connections and reconnects use the key the session verified"
    hk par1; rm -f "$WINSCP_INI"; PAR=par-$$.txt; echo par > "$W/$PAR"
    WINSCP_QUERY_ANSWER="Connect Once" run $FW -- "parallel|$W/$PAR|/config"
    chk "Connect Once, then a parallel transfer connection: no new question, transfer done" "[ $RC -eq 0 ] && [ \"\$(grep -c CONFIRM $OUT)\" = 1 ] && has 'OK   parallel'"
    hk par2; rm -f "$WINSCP_INI"
    ( sleep 4; fwd 127.0.0.1:2224 ) & BG=$!
    run $FW -- ls "sleep|6" "parallel|$W/$PAR|/config"; wait $BG; fwd 127.0.0.1:2223
    chk "Accept, then the server changes before a parallel connection: refused" "has 'FAIL parallel' && has 'does not match'"
    hk par3; rm -f "$WINSCP_INI"
    ( sleep 4; fwd 127.0.0.1:2224 ) & BG=$!
    WINSCP_QUERY_ANSWER="Connect Once" run $FW -- ls "sleep|6" "parallel|$W/$PAR|/config"; wait $BG; fwd 127.0.0.1:2223
    chk "Connect Once, then the server changes before a parallel connection: refused" "has 'FAIL parallel' && has 'does not match'"
    hk rec; rm -f "$WINSCP_INI"
    ( sleep 4; fwd 127.0.0.1:2224 ) & BG=$!
    WINSCP_QUERY_ANSWER="Connect Once" run $FW -- ls "sleep|6" drop reconnect ls; wait $BG; fwd 127.0.0.1:2223
    chk "Connect Once, then the server changes before a reconnect: refused" "[ $RC -ne 0 ] && has 'does not match'"
    rm -f "$DATA/sshhome/$PAR"

    echo "== hostkey: FTPS certificates"
    hk cert; rm -f "$WINSCP_INI"; FS="port=2121 user=winscp pass=winscp123 proto=ftp tls=1"
    WINSCP_QUERY_ANSWER=Cancel run $FS -- ls; chk "certificate, Cancel: not connected" "[ $RC -ne 0 ] && has CONFIRM && ! grep -q FtpsCertificates $WINSCP_INI 2>/dev/null"
    WINSCP_QUERY_ANSWER=No run $FS -- ls;     chk "certificate, No: connected once, not remembered" "[ $RC -eq 0 ] && ! grep -qA1 FtpsCertificates $WINSCP_INI 2>/dev/null"
    WINSCP_QUERY_ANSWER=Yes run $FS -- ls;    chk "certificate, Yes: remembered" "[ $RC -eq 0 ] && grep -A1 FtpsCertificates $WINSCP_INI | grep -q '='"
    run $FS -- ls;                            chk "a remembered certificate is not asked about again" "[ $RC -eq 0 ] && ! has CONFIRM"
    echo "== hostkey: FTPS certificates the system trusts (a test CA standing in for the system's)"
    rm -f "$WINSCP_INI"; FCA="host=localhost port=2122 user=winscp pass=winscp123 proto=ftp tls=1"
    SSL_CERT_FILE="$DATA/tlsca/ca.pem" WINSCP_QUERY_ANSWER=Cancel run $FCA -- ls
    chk "certificate of a trusted CA: connected without a question, nothing cached" "[ $RC -eq 0 ] && ! has CONFIRM && ! grep -qA1 FtpsCertificates $WINSCP_INI 2>/dev/null"
    WINSCP_QUERY_ANSWER=Cancel run $FCA -- ls
    chk "same certificate, CA not trusted: asked (Cancel: not connected)" "[ $RC -ne 0 ] && has CONFIRM"
    SSL_CERT_FILE="$DATA/tlsca/ca.pem" WINSCP_QUERY_ANSWER=Cancel run host=127.0.0.1 port=2122 user=winscp pass=winscp123 proto=ftp tls=1 -- ls
    chk "trusted CA, but the certificate is not for the host connected to: asked" "[ $RC -ne 0 ] && has CONFIRM"

    echo "== hostkey: the app's dialogs (offscreen)"
    GO="$W/gui.out"; export QT_QPA_PLATFORM=offscreen WINSCP_NO_AUTOLOGIN=1
    gui() { tmo 120 env "$@" "$APP" > "$GO" 2>&1; RC=$?; cp "$GO" "$OUT"; }
    ghas() { grep -aq -- "$1" "$GO"; }
    hk gui; rm -f "$WINSCP_INI"; mkdir -p "$W/shots/hk"
    gui WINSCP_DIALOG_SHOTS="$W/shots/hk" WINSCP_AUTOCONNECT=127.0.0.1:$FWP:winscp:winscp123:sftp WINSCP_UITEST="print|right"
    chk "app: an unknown server asks (Accept / Connect Once / Cancel), Accept remembers it" \
        "ghas '\\[query\\] Continue connecting to an unknown server' && ghas '\\[Accept|Connect Once|Cancel\\] -> Accept' && [ \"\$(stored)\" = 1 ] && [ -s $W/shots/hk/query.png ]"
    gui WINSCP_AUTOCONNECT=127.0.0.1:$FWP:winscp:winscp123:sftp WINSCP_UITEST="print|right"
    chk "app: a remembered server is not asked about again" "! ghas '\\[query\\]' && ghas 'panel right'"
    hk paste; rm -f "$WINSCP_INI"; HC="connect|127.0.0.1:$FWP:winscp:winscp123:sftp"
    gui WINSCP_QUERY_ANSWER="Copy Key" WINSCP_UITEST="$HC;clipboard"; HF="$(sed -n 's/^.clipboard. <\(.*\)\\n.*/\1/p' "$GO")"
    chk "app: Copy Key: both fingerprints are in the clipboard, and nothing is accepted" "echo \"\$HF\" | grep -q '^ssh-.* 2[0-9]* [A-Za-z0-9+/]' && [ \"\$(stored)\" = 0 ] && ! ghas 'Session started'"
    gui WINSCP_QUERY_ANSWER="Paste key" WINSCP_UITEST="cliptext|ssh-ed25519 255 AAAAnotthisone;$HC"
    chk "app: Paste key, of another server: said, not connected, nothing remembered" "ghas 'does not match the host key' && [ \"\$(stored)\" = 0 ] && ! ghas 'Session started'"
    gui WINSCP_QUERY_ANSWER="Paste key" WINSCP_UITEST="$HC"
    chk "app: Paste key with an empty clipboard: the same" "ghas 'does not match the host key' && [ \"\$(stored)\" = 0 ] && ! ghas 'Session started'"
    gui WINSCP_QUERY_ANSWER="Paste key" WINSCP_UITEST="cliptext|$HF;$HC;print|right"
    chk "app: Paste key, the right one: accepted and remembered" "ghas '-> Accept' && [ \"\$(stored)\" = 1 ] && ghas 'Session started'"
    hk gui
    fwd 127.0.0.1:2224
    gui WINSCP_DIALOG_SHOTS="$W/shots/hk" WINSCP_AUTOCONNECT=127.0.0.1:$FWP:jumper:jump456:sftp WINSCP_UITEST="print|right"
    chk "app: another server behind the address - the security breach warning, Cancel by default, not connected" \
        "ghas 'Potential security breach' && ghas '\\[Update|Add|Connect Once|Cancel\\] -> Cancel' && [ -s $W/shots/hk/query-changed.png ] && ghas '\\[autoconnect\\] failed' && ! ghas '\\[connecting\\] Session started'"
    fwd 127.0.0.1:2223
    chk "no engine call from inside a dialog the engine is waiting on" "noreentry"
    unset QT_QPA_PLATFORM WINSCP_NO_AUTOLOGIN
    export WINSCP_INI="$W/engine.ini"
    fwdstop                     # not left behind: other sections "wait" for their own background jobs
  else skip "hostkey: python3 needed for the test forwarder"; fi
fi

#==============================================================================================
if want endurance; then
  CP1=$(freeport)
  # parts: server preferences connecting cut broken transfer
  GO="$W/gui.out"; SH="$W/shots"; export QT_QPA_PLATFORM=offscreen WINSCP_NO_AUTOLOGIN=1
  gui() { tmo 150 env "$@" "$APP" > "$GO" 2>&1; RC=$?; cp "$GO" "$OUT"; }
  ghas() { grep -aq -- "$1" "$GO"; }
  ORG="${WINSCP_SETTINGS_ORG:-WinSCP-native-port-test}"; DOM="com.$(echo "$ORG" | tr 'A-Z' 'a-z').WinSCP"
  defaults delete "$DOM" >/dev/null 2>&1; rm -rf "$HOME/.config/$ORG" 2>/dev/null
  if part server; then
  echo "== endurance: server response timeout and keepalives (Advanced Site Settings > Connection)"
  if [ "$(uname)" = Darwin ]; then
    # FREESCP_LOCALNET stands in for macOS 15's question about the local network (see localnetwork.cpp)
    LN="WINSCP_AUTOCONNECT=127.0.0.1:2223:winscp:winscp123:sftp"
    gui $LN FREESCP_LOCALNET=1500 WINSCP_UITEST=mainstatus
    chk "local network: the login waits for the user's answer to macOS and goes on" "ghas 'Waiting for macOS to allow' && ghas \"protocol='SFTP-\""
    gui $LN FREESCP_LOCALNET=denied FREESCP_LOCALNET_WAIT=1000 WINSCP_UITEST=mainstatus
    chk "local network: not allowed - the error says where to turn it on" "ghas 'autoconnect\\] failed' && ghas 'Privacy & Security > Local Network'"
    gui $LN FREESCP_LOCALNET=denied WINSCP_CONNECT_CANCEL_MS=500 WINSCP_UITEST=mainstatus
    chk "local network: Cancel ends the wait" "ghas \"^\\[mainstatus\\] protocol=''\" && ! ghas 'Privacy & Security'"
  else skip "local network permission: macOS only"; fi
  rm -f $LOG
  WINSCP_SESSIONLOG=1 run $SSH timeout=33 ping=2:7 -- ls
  chk "SFTP: the timeout and the keepalive reach the engine" "[ $RC -eq 0 ] && grep -q 'Ping type: Dummy, Ping interval: 7 sec; Timeout: 33 sec' $LOG"
  rm -f $LOG
  WINSCP_SESSIONLOG=1 run $FTP ping=2:9 -- ls
  chk "FTP: 'and additionally reading the current directory'" "[ $RC -eq 0 ] && grep -q 'Ping type: List, Ping interval: 9 sec' $LOG"
  rm -f $LOG
  gui WINSCP_UITEST="savesite|e2e-en|127.0.0.1:2223:winscp:winscp123;siteinfo|e2e-en"
  chk "a site has WinSCP's defaults (15 s, SSH keepalives off, FTP dummy commands every 30 s)" "ghas 'timeout=15 ping=0/30 ftpping=1/30'"
  gui WINSCP_LOGIN_SELECT_SITE=e2e-en WINSCP_LOGIN_OPEN_ADVANCED=1 WINSCP_ADVANCED_TAB=0 WINSCP_DIALOG_SHOTS=$SH \
      WINSCP_DIALOG_SET="advanced.timeout=45;advanced.pingNull=1;advanced.pingInterval=12" WINSCP_DIALOG_ACCEPT=advanced WINSCP_LOGIN_SAVE_AS=e2e-en2 WINSCP_UITEST="login;siteinfo|e2e-en2"
  chk "the Connection page sets them and the site keeps them" "ghas 'timeout=45 ping=1/12 ftpping=1/30' && [ -s $SH/advanced.png ]"; cp "$SH/advanced.png" "$SH/advanced-connection.png" 2>/dev/null
  fi

  if part preferences; then
  echo "== endurance: Preferences > Endurance"
  gui WINSCP_PREFS_TAB=2 WINSCP_DIALOG_SHOTS=$SH WINSCP_DIALOG_SET="preferences.reopenAuto=7;preferences.reopenAutoIdleCheck=0;preferences.reopenTimeout=120" \
      WINSCP_DIALOG_ACCEPT=preferences WINSCP_UITEST="prefs;endurance"
  cp "$SH/preferences.png" "$SH/preferences-endurance.png" 2>/dev/null
  gui WINSCP_UITEST="endurance"
  chk "the Endurance page sets them and they are kept" "ghas 'transfer=7000 idle=0 stall=60000 keep=120000' && [ -s $SH/preferences-endurance.png ]"
  defaults delete "$DOM" >/dev/null 2>&1; rm -rf "$HOME/.config/$ORG" 2>/dev/null
  gui WINSCP_UITEST="endurance"; chk "WinSCP's defaults: 5 s / 9 s / 60 s, reconnecting without limit" "ghas 'transfer=5000 idle=9000 stall=60000 keep=0'"

  fi

  # through the forwarder, whose server the test takes away
  efwd() { fwdstart || { skip "endurance: python3 needed for the test forwarder"; return 1; }
    export WINSCP_INI="$W/en.ini"; rm -f "$WINSCP_INI"; : > "$NLOG"; FAC="WINSCP_AUTOCONNECT=127.0.0.1:$FWP:winscp:winscp123:sftp"; }
  # (the diagnostics log is read before it is emptied for what comes next)
  eend() { chk "$1: no engine call from inside the interface while the engine waits" "noreentry"; export WINSCP_INI="$W/engine.ini"; fwdstop; }
  if part connecting && efwd; then
    echo "== endurance: the Connecting window, and the interface while the engine waits"
    gui $FAC WINSCP_DIALOG_SHOTS=$SH WINSCP_UITEST="pumpcount"
    N="$(sed -n 's/^\[pump\] //p' "$GO")"
    chk "the connection's steps are shown as WinSCP shows them" \
        "ghas '\\[connecting\\] Searching for host' && ghas '\\[connecting\\] Authenticating' && ghas '\\[connecting\\] Session started' && [ -s $SH/connecting.png ]"
    chk "the interface keeps being served while the engine waits ($N passes)" "[ \"\${N:-0}\" -gt 0 ]"
    fwd hang; S0=$(date +%s)
    gui $FAC WINSCP_CONNECT_CANCEL_MS=1500 WINSCP_UITEST="print|right"; S1=$(( $(date +%s) - S0 )); fwd 127.0.0.1:2223
    chk "Cancel stops a connection to a server that does not answer, at once and without an error ($S1 s)" \
        "ghas 'Cancelling' && grep -q 'connect: cancelled by the user' $NLOG && ghas 'The connection was cancelled' && ! ghas '\\[dialog\\]' && [ $S1 -lt 12 ]"

    eend "Connecting"
  fi

  if part cut; then
    echo "== endurance: an upload whose connection is cut goes on after the engine logs in again"
    head -c 40000000 /dev/urandom > "$W/cut.bin"
    for A in "pass=winscp123" "key=$K/k_plain"; do
      : > "$W/cut.log"; python3 "$(dirname "$0")/e2e/cutfwd.py" $CP1 2223 10000000 > "$W/cut.log" 2>&1 & CUT=$!; until_true 10 "grep -q ready $W/cut.log"
      rm -f "$DATA/sshhome/cut.bin"; run port=$CP1 user=winscp agent=0 $A -- "put|$W/cut.bin|/config"
      chk "logged in with ${A%%=*}: complete and identical" "[ $RC -eq 0 ] && grep -q CUT $W/cut.log && cmp -s $W/cut.bin $DATA/sshhome/cut.bin"
      { kill $CUT; wait $CUT; } 2>/dev/null
    done
    rm -f "$DATA/sshhome/cut.bin" "$W/cut.bin"
  fi

  if part broken && efwd; then
    echo "== endurance: a broken session reconnects (WinSCP's Reconnect, pressed by itself)"
    : > "$GO"; ( until_true 40 "grep -aqs '^.uitest. wait' $GO"; sleep 1; fwd drop; sleep 2; fwd 127.0.0.1:2223 ) & BG=$!
    gui $FAC WINSCP_IDLE_MS=300 WINSCP_UITEST="endurance|5000|3000|60000|0;nav|right|/config/.ssh;wait|14000;print|right"; wait $BG
    chk "a session that breaks while idle is noticed, reconnected, back in its directory" \
        "ghas '\\[query\\] The connection to the server was lost. \\[Reconnect|OK\\] -> Reconnect' && ghas 'panel right\\] /config/.ssh' && grep -q 'idle: session 0 lost' $NLOG"
    : > "$GO"; ( until_true 40 "grep -aqs '^.uitest. wait' $GO"; sleep 1; fwd drop; sleep 14; fwd 127.0.0.1:2223 ) & BG=$!
    gui $FAC WINSCP_IDLE_MS=300 WINSCP_UITEST="endurance|5000|1000|60000|3000;wait|12000;print|right"; wait $BG
    chk "'keep reconnecting for': attempts stop after it, the session stays disconnected" \
        "[ \$(grep -c 'lost. \\[Reconnect|OK\\] -> Reconnect' $GO) -ge 2 ] && ghas 'lost. \\[Reconnect|OK\\] -> OK'"
    : > "$GO"; ( until_true 40 "grep -aqs '^.uitest. wait' $GO"; sleep 1; fwd hang; sleep 12; fwd 127.0.0.1:2223 ) & BG=$!
    gui $FAC WINSCP_IDLE_MS=300 WINSCP_AC_TIMEOUT=5 WINSCP_AC_PING=2:2 WINSCP_UITEST="endurance|5000|2000|3000|0;nav|right|/config/.ssh;wait|26000;print|right"; wait $BG
    chk "a dead network is found by the keepalives: 'Host is not communicating', then reconnected" \
        "ghas '\\[query\\] Host is not communicating for 5 seconds' && grep -A1 'lost. \\[Reconnect' $GO | grep -q . && ghas 'panel right\\] /config/.ssh'"

    : > "$GO"; ( for _ in $(seq 300); do grep -aq '^\[uitest\] wait|8000' "$GO" && break; sleep 0.2; done; fwd drop; sleep 3; fwd 127.0.0.1:2223 ) & BG=$!
    gui $FAC WINSCP_IDLE_MS=300 WINSCP_UITEST="endurance|5000|2000|60000|0;nav|right|/config/.ssh;connect|127.0.0.1:2223:winscp:winscp123;wait|8000;tabs;tab|0;wait|6000;tabs;print|right"; wait $BG
    chk "a session lost in another tab is marked, and reconnected when its tab is opened" \
        "ghas 'tabs\\] count=2 current=1 engine-active=1 lost=<0>' && ghas 'lost. \\[Reconnect|OK\\] -> Reconnect' && ghas 'tabs\\] count=2 current=0 engine-active=0 lost=<>' && ghas 'panel right\\] /config/.ssh'"

    eend "reconnecting"
  fi

  if part transfer && efwd; then
    echo "== endurance: a transfer that breaks continues by itself"
    EN="$DATA/sshhome/e2e-endur"; rm -rf "$EN" "$W/up"; mkdir -p "$EN" "$W/up"; chmod 777 "$EN"
    head -c 20000000 /dev/urandom > "$W/up/big.bin"; : > "$NLOG"
    ( sleep 7; fwd drop; sleep 2; fwd 127.0.0.1:2223 ) & BG=$!
    gui $FAC WINSCP_IDLE_MS=300 WINSCP_UITEST="endurance|1000|3000|60000|0;setxfer|speed=400;nav|left|$W/up;nav|right|/config/e2e-endur;select|left|big.bin;xfer|left;waitidle;setxfer|speed=0"; wait $BG
    # the queue's connection and the session's own are cut, and each logs in again by itself
    chk "an upload cut midway reconnects and completes intact" \
        "grep -q 'session 0 lost' $NLOG && grep -q 'Transferred 1/1' $NLOG && cmp -s $W/up/big.bin $EN/big.bin"
    gui WINSCP_UITEST="setxfer|speed=0"
    rm -rf "$EN"
    eend "transfers"
  fi
  unset QT_QPA_PLATFORM WINSCP_NO_AUTOLOGIN
fi

#==============================================================================================
if want selection; then
  echo "== selection: what a transfer leaves selected (offscreen)"
  GO="$W/gui.out"
  export QT_QPA_PLATFORM=offscreen WINSCP_NO_AUTOLOGIN=1
  SFTPAC="WINSCP_AUTOCONNECT=127.0.0.1:2223:winscp:winscp123:sftp"
  gui() { tmo 120 env "$@" "$APP" > "$GO" 2>&1; RC=$?; cp "$GO" "$OUT"; }
  ghas() { grep -aq -- "$1" "$GO"; }
  # marked <side> [n] : the selected names in the n-th listing printed for that panel
  marked() { awk -v side="$1" -v want="${2:-1}" '/^\[/{p=0} $0 ~ "^\\[panel " side {p=(++n==want)} p && /^  \*/{print $2}' "$GO" | tr '\n' ','; }
  defaults delete "$DOM" >/dev/null 2>&1; rm -rf "$HOME/.config/$ORG" 2>/dev/null
  SL="$W/sel"; SR="$DATA/sshhome/e2e-sel"; SF="$DATA/ftphome/e2e-sel"
  selfresh() {   # local: a, b, bad (unreadable), dir/, other; remote: r1, r2, rbad (unreadable)
    chmod -R u+rwX "$SL" "$SR" "$SF" 2>/dev/null; rm -rf "$SL" "$SR" "$SF"; mkdir -p "$SL/dir" "$SR" "$SF"; chmod 777 "$SR" "$SF"
    echo a > "$SL/a.txt"; echo b > "$SL/b.txt"; echo x > "$SL/bad.txt"; echo d > "$SL/dir/d.txt"; echo o > "$SL/other.log"; chmod 000 "$SL/bad.txt"
    echo 1 > "$SR/r1.txt"; echo 2 > "$SR/r2.txt"; echo 3 > "$SR/rbad.txt"; chmod 000 "$SR/rbad.txt"
  }
  N="nav|left|$SL;nav|right|/config/e2e-sel"

  selfresh; gui $SFTPAC WINSCP_UITEST="$N;select|left|a.txt;print|left;xfer|left;waitidle;print|left"
  chk "one uploaded file is deselected" "[ \"\$(marked left 1)\" = 'a.txt,' ] && [ -z \"\$(marked left 2)\" ] && cmp -s $SL/a.txt $SR/a.txt"
  selfresh; gui $SFTPAC WINSCP_UITEST="$N;select|left|*.txt,dir;xfer|left;waitidle;print|left"
  chk "parallel upload: files and a folder are deselected, the failed file stays selected" \
      "[ \"\$(marked left)\" = 'bad.txt,' ] && cmp -s $SL/b.txt $SR/b.txt && cmp -s $SL/dir/d.txt $SR/dir/d.txt"
  selfresh; echo x > "$SL/dir/dbad.txt"; chmod 000 "$SL/dir/dbad.txt"; gui $SFTPAC WINSCP_UITEST="$N;select|left|dir;xfer|left;waitidle;print|left"
  chk "a folder with a file that failed stays selected" "[ \"\$(marked left)\" = 'dir/,' ] && cmp -s $SL/dir/d.txt $SR/dir/d.txt"
  selfresh; gui $SFTPAC WINSCP_UITEST="$N;select|right|r*.txt;xfer|right;waitidle;print|right"
  chk "parallel download: the failed file stays selected" "[ \"\$(marked right)\" = 'rbad.txt,' ] && [ -f $SL/r1.txt ] && [ -f $SL/r2.txt ]"
  selfresh; gui WINSCP_AUTOCONNECT=127.0.0.1:21:winscp:winscp123:ftp WINSCP_UITEST="nav|left|$SL;nav|right|/home/winscp/e2e-sel;select|left|*.txt;xfer|left;waitidle;print|left"
  chk "FTP (one connection): the same" "[ \"\$(marked left)\" = 'bad.txt,' ] && [ -f $SF/a.txt ] && [ -f $SF/b.txt ]"
  selfresh; gui WINSCP_UITEST="nav|left|$SL;nav|right|$W/dl;select|left|*.txt;xfer|left;waitidle;print|left"
  chk "local copy: the same" "[ \"\$(marked left)\" = 'bad.txt,' ] && [ -f $W/dl/a.txt ]"

  selfresh; gui $SFTPAC WINSCP_DIALOG_ACCEPT=copy WINSCP_UITEST="$N;select|left|*.txt;move|left;waitidle;print|left"
  chk "move: the moved files are gone, the failed one is still there and selected" \
      "[ \"\$(marked left)\" = 'bad.txt,' ] && [ ! -e $SL/a.txt ] && [ -f $SR/a.txt ] && [ -e $SL/bad.txt ]"

  selfresh; rm -f "$SL/bad.txt"; head -c 900000 /dev/urandom > "$SL/z.txt"
  gui WINSCP_AUTOCONNECT=127.0.0.1:21:winscp:winscp123:ftp WINSCP_UITEST="setxfer|speed=150;nav|left|$SL;nav|right|/home/winscp/e2e-sel;select|left|*.txt;xfer|left;wait|2500;print|left;cancelxfer;waitidle;print|left;setxfer|defaults=1"
  chk "each file is deselected as soon as it is done, not at the end" "[ \"\$(marked left 1)\" = 'z.txt,' ]"
  chk "a cancelled file stays selected" "[ \"\$(marked left 2)\" = 'z.txt,' ]"

  selfresh; gui $SFTPAC WINSCP_UITEST="$N;select|left|a.txt;xfer|left;nav|left|$SL/dir;select|left|*;waitidle;print|left"
  chk "another directory opened meanwhile: its selection is left alone" "[ \"\$(marked left)\" = 'd.txt,' ]"

  selfresh; gui WINSCP_UITEST="nav|left|$SL;select|left|*.txt;refresh|left;print|left"
  chk "refresh keeps the selection" "[ \"\$(marked left)\" = 'a.txt,b.txt,bad.txt,' ]"

  # after the transfer nothing is selected: F5 again works on the focused file
  selfresh; gui $SFTPAC WINSCP_DIALOG_ACCEPT=copy WINSCP_UITEST="$N;focus|left|b.txt;print|left;copy|left;waitidle;print|left"
  chk "Copy with nothing selected transfers the focused file, and only that" "[ -z \"\$(marked left 1)\" ] && cmp -s $SL/b.txt $SR/b.txt && [ ! -e $SR/a.txt ]"
  selfresh; printf '1\n2\n3\n4\n' > "$SL/b.txt"; gui $SFTPAC WINSCP_UITEST="$N;focus|left|b.txt;refresh|left;edit|left;editinfo"
  chk "Edit with nothing selected opens the focused file, also after a refresh" "ghas '^\\[editor\\] .* lines=5 '"
  selfresh; gui WINSCP_UITEST="nav|left|$SL;focus|left|..;delete|left;print|left"
  chk "the parent directory is never operated on" "[ -e $SL/a.txt ] && [ -e $SL/dir/d.txt ] && [ -e $SL/other.log ]"
  chmod -R u+rwX "$SL" "$SR" 2>/dev/null; rm -rf "$SL" "$SR" "$SF"
  unset QT_QPA_PLATFORM WINSCP_NO_AUTOLOGIN
fi

#==============================================================================================
if want custom; then
  # parts: remote stopped the
  CR="$DATA/sshhome/e2e-cc"; CB=/config/e2e-cc; CL="$W/cc"
  EVIL="q\$(touch pwned)';touch pwned2;x.txt"
  ccfresh() {
    rm -rf "$CR" "$CL"; mkdir -p "$CR/d/e" "$CL/d/e"; chmod -R 777 "$CR"
    for x in "$CR" "$CL"; do echo "a needle" > "$x/a.txt"; echo blank > "$x/b c.txt"; echo deep > "$x/d/e/z.txt"; echo evil > "$x/$EVIL"; done
  }
  if part remote; then
  echo "== custom: remote custom commands (engine)"
  for P in sftp scp; do
    ccfresh; run $SSH proto=$P -- "ls|$CB" 'cc|grep "!?Pattern:?!" !&|names=a.txt,b c.txt|answers=needle'
    chk "$P: a list command with a prompt" "[ $RC -eq 0 ] && has 'OUT a.txt:a needle'"
    run $SSH proto=$P -- "ls|$CB" 'cc|echo !U !@ !# !/ !!'
    chk "$P: session patterns, in the panel's directory" "has 'OUT winscp 127.0.0.1 2223 $CB/ !'"
    run $SSH proto=$P -- "ls|$CB" "cc|cat \"!\"|names=$EVIL" "ls|$CB" "cc|cat !&|names=$EVIL"
    chk "$P: a file name is a file name, not a command" "[ $RC -eq 0 ] && [ \$(grep -c 'OUT evil' $OUT) = 2 ] && [ ! -e $CR/pwned ] && [ ! -e $CR/pwned2 ]"
    touch -t 202501010000 "$CR/d" "$CR/d/e" "$CR/d/e/z.txt"
    run $SSH proto=$P -- "ls|$CB" 'cc|touch "!"|names=d|dirs|recursive'
    chk "$P: apply to directories, recursively" "[ $RC -eq 0 ] && [ \$(mt $CR/d/e/z.txt) -gt 1760000000 ] && [ \$(mt $CR/d) -gt 1760000000 ]"
    run $SSH proto=$P -- "ls|$CB" 'cc|cat "!"; ls /e2e-nope|names=a.txt' "ls|$CB"
    chk "$P: a command that fails: its message, its output, and the session goes on" "has 'FAIL cc' && has 'No such file' && has 'OUT a needle' && [ \$(grep -c 'OK   ls' $OUT) = 2 ]"
  done
  for KY in "key=$K/k_plain" "key=$K/k_enc pass=keypass" "key=$K/k_rsa_pem"; do
    run port=2223 user=winscp agent=0 $KY -- 'cc|pwd'
    chk "sftp, logged in with a private key ($(basename "${KY%% *}")): the shell session uses it too" "[ $RC -eq 0 ] && has 'OUT /config'"
  done
  run $FTP -- 'cc|pwd'; chk "ftp: no shell, no command" "has 'possible=0' && has 'FAIL cc'"
  run $SSH -- 'cc|echo !?open'; chk "a pattern that does not end is an error" "has 'FAIL cc'"
  fi

  if part stopped; then
  echo "== custom: a remote command that does not end is stopped"
  ccfresh
  for CM in 'timeout 50 tail -f /dev/null' 'timeout 50 tail -f /dev/null; echo "!"|names=a.txt,b c.txt|recursive' 'timeout 50 tail -f /dev/null; cat !&|names=a.txt,b c.txt' 'yes'; do
    TMO=40 run $SSH -- "ls|$CB" "cc|$CM|stop=700" "ls|$CB" 'cc|cat a.txt'
    chk "sftp, ${CM%%|*}: stopped at once, not tried with the next file; the session and its next command work" \
        "has '^STOPPED 1 ' && has 'lost=0' && [ \$(sed -n 's/^STOPPED 1 late=\([0-9]*\).*/\1/p' $OUT) -lt 5000 ] && [ \$(grep -c 'OK   ls' $OUT) = 2 ] && has 'OUT a needle'"
  done
  # silent for longer than the server's timeout: the engine is in its question "Host is not communicating" then
  for CM in 'timeout 50 tail -f /dev/null; echo "!"|names=a.txt,b c.txt' 'timeout 50 tail -f /dev/null'; do
    TMO=40 run $SSH timeout=5 -- "ls|$CB" "cc|$CM|stop=6500" "ls|$CB" 'cc|cat a.txt'
    chk "sftp, ${CM%%|*}: stopped after the timeout has passed: the session goes on" "has '^STOPPED 1 ' && has 'lost=0' && [ \$(grep -c 'OK   ls' $OUT) = 2 ] && has 'OUT a needle'"
  done
  G=0; for ms in 5 20 40 60 80 100 130 160; do TMO=40 run $SSH -- "ls|$CB" "cc|echo \"!\"|names=a.txt,b c.txt|stop=$ms" "ls|$CB" 'cc|cat a.txt'; has 'lost=0' && [ $(grep -c 'OK   ls' $OUT) = 2 ] && has 'OUT a needle' && G=$((G+1)); done
  chk "stopped at any moment of a short command, also as it ends: the session goes on ($G of 8)" "[ $G = 8 ]"
  TMO=40 run $SSH proto=scp -- "ls|$CB" 'cc|timeout 50 tail -f /dev/null; echo "!"|names=a.txt,b c.txt|stop=700' reconnect "ls|$CB" 'cc|cat a.txt'
  chk "scp: its shell is the session: stopped, it is closed, and can be opened again" "has '^STOPPED 1 ' && has 'lost=1' && has 'RECONNECT ok=1' && has 'OUT a needle'"
  run $SSH -- "ls|$CB" 'cc|cat "!"|names=a.txt,b c.txt|stop=30000'; chk "a command that ends by itself is not touched" "[ $RC -eq 0 ] && has '^STOPPED 0 ' && has 'OUT a needle' && has 'OUT blank'"
  fi

  if part the; then
  echo "== custom: the app (offscreen)"
  ccfresh
  GO="$W/gui.out"; SH="$W/shots"; export QT_QPA_PLATFORM=offscreen WINSCP_NO_AUTOLOGIN=1
  gui() { tmo 120 env "$@" "$APP" > "$GO" 2>&1; RC=$?; cp "$GO" "$OUT"; }
  ghas() { grep -aq -- "$1" "$GO"; }
  ORG="${WINSCP_SETTINGS_ORG:-WinSCP-native-port-test}"; DOM="com.$(echo "$ORG" | tr 'A-Z' 'a-z').WinSCP"
  defaults delete "$DOM" >/dev/null 2>&1; rm -rf "$HOME/.config/$ORG" 2>/dev/null
  SFTPAC="WINSCP_AUTOCONNECT=127.0.0.1:2223:winscp:winscp123:sftp"; N="nav|left|$CL;nav|right|$CB"

  ccfresh; gui $SFTPAC WINSCP_UITEST="$N;select|right|a.txt;custommenu|right;custommenu|right|static;select|left|a.txt;custommenu|left"
  chk "menu on remote files: WinSCP's default commands" "ghas '^\\[custommenu\\] Execute , Touch , Tar/GZip , UnTar/GZip , Grep , Print , Enter , -Last , -Static Custom Commands , Customize\$'"
  chk "menu on local files: only local commands" "ghas '^\\[custommenu\\] Print , Enter , '"
  gui WINSCP_AUTOCONNECT=127.0.0.1:21:winscp:winscp123:ftp WINSCP_UITEST="nav|right|/home/winscp;select|right|*;custommenu|right"
  chk "menu over FTP: the remote commands are disabled" "ghas '^\\[custommenu\\] -Execute , -Touch '"
  gui $SFTPAC WINSCP_DIALOG_SHOTS=$SH WINSCP_DIALOG_SET="commandparams.param0=needle" WINSCP_DIALOG_ACCEPT=commandparams WINSCP_UITEST="$N;select|right|*.txt;custom|right|Grep"
  chk "Grep: asks for a shell session and the pattern, shows the result" "ghas 'separate shell session' && ghas '^\\[result\\] a.txt:a needle' && [ -s $SH/commandparams.png ] && [ -s $SH/commandresults.png ]"
  gui $SFTPAC WINSCP_DIALOG_SET="commandparams.param0=new.tgz" WINSCP_DIALOG_ACCEPT=commandparams WINSCP_UITEST="$N;select|right|a.txt,d;custom|right|Tar/GZip;print|right"
  chk "Tar/GZip: the archive holds the selection and appears in the panel" "ghas ' new.tgz' && [ \"\$(tar -tzf $CR/new.tgz | sort | tr '\n' ' ')\" = 'a.txt d/ d/e/ d/e/z.txt ' ]"
  gui $SFTPAC WINSCP_UITEST="customadd|Forever||timeout 50 tail -f /dev/null;customadd|After|show|cat a.txt;$N;stopwindow;custom|right|Forever;say;custom|right|After"
  chk "a command that does not end: Cancel in its window stops it, without an error; the next one works" "ghas '^.stopwindow. ' && ghas 'cancelled' && ! ghas 'return code' && ghas '^.result. a needle'"
  gui $SFTPAC WINSCP_UITEST="$N;select|right|a.txt;custom|right|Grep"
  chk "cancelling the question runs nothing" "! ghas '\\[result\\]'"

  # Docker's x86-64 emulation has no clone(CLONE_PIDFD), which Qt starts processes with
  gui WINSCP_SETTINGS_ORG="$ORG-q" WINSCP_UITEST="customadd|Probe|local,copy|echo ok;custom|left|Probe"
  defaults delete "$DOM-q" >/dev/null 2>&1; rm -rf "$HOME/.config/$ORG-q"
  if ghas 'fork failure'; then skip "local custom commands (this emulator cannot start processes the way Qt does)"; else
  gui WINSCP_UITEST="customadd|Upper|local|tr a-z A-Z < \"!\" > \"!.up\";nav|left|$CL;select|left|*.txt;custom|left|Upper"
  chk "local command on each local file, whatever its name" "[ \"\$(cat \"\$CL/\$EVIL.up\")\" = EVIL ] && [ \"\$(cat \"$CL/b c.txt.up\")\" = BLANK ] && [ ! -e $CL/pwned ] && [ ! -e $CL/pwned2 ]"
  ccfresh; gui WINSCP_UITEST="customadd|Raw|local,recursive|cat ! >> all.out;nav|left|$CL;select|left|d,q*;custom|left|Raw"
  chk "...also without quotes in the command; recursively" "[ \"\$(sort $CL/all.out | tr '\n' ' ')\" = 'deep evil ' ] && [ ! -e $CL/pwned ] && [ ! -e $CL/pwned2 ]"
  for Q in "cat '!' >> all.out" 'cat "$(echo "!")" >> all.out' 'cat `echo !` "!" !& "x!" >> all.out' 'cat "a\"b" !; cat "!" >> all.out'; do
    ccfresh; gui WINSCP_SETTINGS_ORG="$ORG-q" WINSCP_UITEST="customadd|Quote|local|${Q//;/ &&};nav|left|$CL;select|left|q*;custom|left|Quote"
    defaults delete "$DOM-q" >/dev/null 2>&1; rm -rf "$HOME/.config/$ORG-q"
    chk "...whatever the quotes around it: ${Q//[\"\`\$]/ }" "ghas 'custom|left|Quote' && [ ! -e \$CL/pwned ] && [ ! -e \$CL/pwned2 ] && [ ! -e pwned ]"
  done
  rm -f "$CL/all.out"
  gui $SFTPAC WINSCP_UITEST="customadd|Append|local|echo more >> \"!\";$N;select|right|a.txt,b c.txt;custom|right|Append;wait|300"
  chk "local command on remote files: works on copies, the changed ones are uploaded" "[ \"\$(tail -1 $CR/a.txt)\" = more ] && [ \"\$(tail -1 \"$CR/b c.txt\")\" = more ]"
  gui $SFTPAC WINSCP_UITEST="customadd|Nested|local,recursive|echo more >> \"!\";$N;select|right|d;custom|right|Nested;wait|300"
  chk "...also inside a directory" "[ \"\$(tail -1 $CR/d/e/z.txt)\" = more ]"
  gui $SFTPAC WINSCP_UITEST="customadd|Names|local,remotefiles,copy|printf '%s ' !&;$N;select|right|a.txt,b c.txt;custom|right|Names;clipboard"
  chk "'Use remote files' hands over the paths; results to the clipboard" "ghas '^\\[clipboard\\] <$CB/a.txt $CB/b c.txt >'"
  gui $SFTPAC WINSCP_UITEST="customadd|Diff|local,copy|diff \"!^!\" \"!\";$N;select|left|a.txt;select|right|b c.txt;custom|right|Diff;clipboard"
  chk "a file of each panel (!^!)" "ghas '< a needle' && ghas '> blank'"
  gui WINSCP_DIALOG_SHOTS=$SH WINSCP_UITEST="customadd|Clock|local,copy|echo now-!\`echo 1\`;custommenu|left|static;custom|left|Clock;clipboard"
  chk "a command without files, with the output of another one in it" "ghas '^\\[custommenu\\] .*Clock , ' && ghas '^\\[clipboard\\] <now-1' "
  gui WINSCP_UITEST="customadd|Bad|local|/e2e-no-such-program \"!\";nav|left|$CL;select|left|a.txt;custom|left|Bad"
  chk "a program that does not exist is reported" "ghas 'e2e-no-such-program'"
  fi
  gui WINSCP_UITEST="nav|left|$CL;focus|left|..;custom|left|Print"
  chk "nothing selected: 'cannot be executed right now'" "ghas 'cannot be executed right now'"

  gui WINSCP_DIALOG_SHOTS=$SH WINSCP_DIALOG_SET="customcommand.command=echo hi-!?Who??! ;customcommand.local=1;customcommand.copyResults=1;commandparams.param0=me" WINSCP_DIALOG_ACCEPT=customcommand,commandparams WINSCP_UITEST="customenter|left;clipboard;custommenu|left"
  chk "Enter...: an ad hoc command; it is offered again as Last" "[ -s $SH/customcommand.png ] && { ghas '^\\[clipboard\\] <hi-me' || ghas 'fork failure'; } && ghas ' , Last: echo hi-'"
  gui WINSCP_DIALOG_SHOTS=$SH WINSCP_DIALOG_ACCEPT=preferences WINSCP_UITEST="customize;custommenu|left"
  chk "Preferences > Commands renders and keeps the list" "[ -s $SH/preferences.png ] && ghas ' -Print ,'"
  chk "no engine call from inside a dialog the engine is waiting on" "! grep -q REENTRANT $FREESCP_LOG_DIR/freescp.log 2>/dev/null"
  cp "$SH/preferences.png" "$SH/preferences-commands.png" 2>/dev/null
  rm -rf "$CR" "$CL"; unset QT_QPA_PLATFORM WINSCP_NO_AUTOLOGIN
  fi
fi

#==============================================================================================
if want queue; then
  QP3=$(freeport)
  QP2=$(freeport)
  QP1=$(freeport)
  # parts: transfer speed how the
  QS="$W/qs"; mkdir -p "$QS"; head -c 6000000 /dev/urandom > "$QS/big"; for x in a b c; do head -c 1200000 /dev/urandom > "$QS/$x"; done
  mkdir -p "$QS/dir/in"; echo deep > "$QS/dir/in/deep.txt"; echo no > "$QS/unreadable"; chmod 000 "$QS/unreadable"
  H="$DATA/sshhome/e2e-qu"
  if part transfer; then
  echo "== queue: WinSCP's transfer queue, all protocols (engine)"
  for e in "${PROTOS[@]}"; do
    IFS='|' read -r name opts base hd <<< "$e"; R="$base/e2e-qu"; H="$hd/e2e-qu"; rm -rf "$H"; QL="$W/ql"; rm -rf "$QL"; mkdir -p "$QL"; cp "$QS/a" "$QL/moved"
    [ $name = s3 ] || { mkdir -p "$H"; chmod 777 "$H"; }
    # one at a time and slow: "moved" goes first in line, "big" is suspended half way, "a" is started by hand
    TMO=100 run $opts -- "set|speed=1500" "qlimit|1" "qput|$QS/big|$R" "qput|$QS/a|$R" "qput|$QS/b|$R" "qput|$QS/c|$R" "qput|$QL/moved|$R|move" \
      "qmove|5|up" "qmove|5|up" "qmove|5|up" "qsleep|1500" "qsuspend|1" "qsleep|700" qlist "ls|$base" "qsleep|1200" qlist "qexec|2" "quntil|2|done|10" qlist \
      "qcancel|3" "qresume|1" "qwait|50" "qput|$QS/dir|$R" "qput|$QS/unreadable|$R" "qwait|30" qlist
    chk "$name: suspended, it stands still; the others wait in the new order; the session can be used" \
        "[ \"\$(grep -a '^Q 1 suspended' $OUT | sort -u | wc -l | tr -d ' ')\" = 1 ] && [ \"\$(grep -a '^Q [25] waiting' $OUT | head -2 | cut -d' ' -f2 | tr '\n' ' ')\" = '5 2 ' ] && has 'OK   ls'"
    chk "$name: Execute Now starts one past the limit" "[ \"\$(grep -a '^Q 2 ' $OUT | sed -n 3p | cut -d' ' -f3)\" = done ]"
    chk "$name: resumed and finished; a cancelled one is not sent; a move deletes the source; an error stays with its file" \
        "has '^Q 1 done' && has '^Q 3 cancelled' && has '^Q 5 done' && [ ! -e $QL/moved ] && has '^Q 6 done' && has '^Q 7 failed.*unreadable'"
    TMO=60 run $opts -- "ls|$R" "qlimit|3" "qget|big|$QL" "qget|a|$QL" "qget|c|$QL" "qget|dir|$QL" "ls|$R" "qwait|40" "ls|$R" "qget|moved|$QL|move" "qwait|20" "ls|$R" qlist
    chk "$name: four downloads at once, identical; moved ones leave the server" \
        "cmp -s $QS/big $QL/big && cmp -s $QS/a $QL/a && cmp -s $QS/c $QL/c && diff -r $QS/dir $QL/dir && cmp -s $QS/a $QL/moved && [ ! -e $H/moved ] && [ \$(grep -ac '^Q . done' $OUT) = 5 ]"
  done
  chmod 600 "$QS/unreadable"
  fi

  if part speed; then
  echo "== queue: the speed limit of an item while it runs, waits or is suspended"
  pc() { grep -a "^Q $1 " "$OUT" | sed -n "$2p" | sed 's/^Q [0-9]* [a-z]* [a-z]* \([0-9]*\)%.*/\1/' | grep -xE '[0-9]+' || echo 0; }       # pc 1 2 : how far item 1 was at the second qlist
  for e in "${PROTOS[@]}"; do
    IFS='|' read -r name opts base hd <<< "$e"; R="$base/e2e-qu"; H="$hd/e2e-qu"; QL="$W/ql"; rm -rf "$QL"; mkdir -p "$QL"
    [ $name = s3 ] || { rm -rf "$H"; mkdir -p "$H"; chmod 777 "$H"; }       # (it was that of another part, if one had been there before on this server)
    TMO=200 run $opts timeout=60 "log=$W/speed-$name.log" -- "set|speed=800" "qput|$QS/big|$R" "qsleep|1200" "qspeed|1" "qspeed|1|200" "qsleep|3000" qlist "qsleep|3000" qlist "qspeed|1|0" "qwait|60" "ls|$R" "set|speed=0" \
      "qlimit|1" "qget|big|$QL" "qspeed|2|800" "qsleep|1500" "qspeed|2|200" "qsleep|3000" qlist "qsleep|3000" qlist "qspeed|2|0" "qwait|60" "qspeed|2"
    # (dav failed on a computer so busy that the server did not answer for 15 s, the default: what the log says if it happens again)
    ! has '^Q . failed' || grep -a 'rror\|imed out\|imeout wait\|HTTP/1.1 [45]' "$W/speed-$name.log" | tail -8 | cut -c1-200 >> "$OUT"
    U=$(( $(pc 1 2) - $(pc 1 1) )); D=$(( $(pc 2 2) - $(pc 2 1) ))       # 3 s at 200 KB/s are 10% of the 6 MB, at 800 KB/s 40%
    # (3 s before it is measured: FTP takes the new limit from the next report of its progress, and its allowance is dealt out by the second)
    chk "$name: limited to 200 KB/s half way: up $U% (at $(pc 1 1)%), down $D% (at $(pc 2 1)%) in 3 s (10 expected); then without a limit to the end, identical" \
        "has '^QSPEED 1 800' && [ $U -ge 6 ] && [ $U -le 16 ] && [ $D -ge 6 ] && [ $D -le 16 ] && ! has ' failed ' && cmp -s $QS/big $QL/big && has 'FAIL qspeed|2\$'"
  done
  run $SSH -- "set|speed=1500" "qlimit|1" "qput|$QS/big|/config/e2e-qu" "qput|$QS/a|/config/e2e-qu" "qspeed|2|77" "qspeed|2" "qsuspend|1" "qspeed|1|9000" "qresume|1" "qwait|3" qlist "qspeed|2" "qspeed|2|0" "qwait|20" "qspeed|99|5"
  chk "an item that waits keeps the limit it is given, one that is suspended too; there is no item 99" "[ \$(grep -ac '^QSPEED 2 77' $OUT) = 3 ] && has '^Q 1 done' && has '^Q 2 active' && has 'FAIL qspeed|99'"
  fi

  if part how; then
  echo "== queue: how the session was opened"
  H="$DATA/sshhome/e2e-qu"; chmod -R u+rwx "$H" 2>/dev/null; rm -rf "$H"; mkdir -p "$H"; chmod 777 "$H"; chmod 600 "$QS/unreadable"     # (a .filepart of the run before would be continued)
  for KY in "key=$K/k_plain" "key=$K/k_enc pass=keypass"; do
    rm -f "$H/b"; run port=2223 user=winscp agent=0 $KY -- "qput|$QS/b|/config/e2e-qu" "qwait|30" qlist
    chk "private key ($(basename "${KY%% *}"))" "[ $RC -eq 0 ] && cmp -s $QS/b $H/b"
  done
  if [ -n "$IP" ]; then
    rm -f "$H/a" "$H/b"; sleep 2; run host=freescp-e2e-sshd port=2222 user=winscp pass=winscp123 "tunnel=$IP:2224:jumper:jump456" -- "qput|$QS/a|/config/e2e-qu" "qput|$QS/b|/config/e2e-qu" "qwait|40" qlist
    chk "through an SSH tunnel, two at once" "[ $RC -eq 0 ] && cmp -s $QS/b $H/b && cmp -s $QS/a $H/a"
  fi
  head -c 30000000 /dev/urandom > "$QS/cut"
  for A in "pass=winscp123" "key=$K/k_plain"; do
    : > "$W/cut.log"; python3 "$(dirname "$0")/e2e/cutfwd.py" $QP1 2223 8000000 2 > "$W/cut.log" 2>&1 & CUT=$!; until_true 10 "grep -q ready $W/cut.log"
    # the first connection is the session's own; the one that is cut must be the queue's
    rm -f "$H/cut"; run port=$QP1 user=winscp agent=0 $A -- "qput|$QS/cut|/config/e2e-qu" "qwait|45" qlist
    chk "the transfer goes on by itself (${A%%=*}) [$(cat "$W/cut.log"); $(sz "$H/cut") bytes]" "grep -q CUT $W/cut.log && has '^Q 1 done' && cmp -s $QS/cut $H/cut"
    { kill $CUT; wait $CUT; } 2>/dev/null
  done
  run $SSH -- "set|speed=2000" "qput|$QS/big|/config/e2e-qu" "qsleep|800" drop reconnect "qput|$QS/c|/config/e2e-qu" "qwait|40" qlist "ls|/config"
  chk "the session is lost and opened again: its transfers go on, new ones are taken" "[ $RC -eq 0 ] && [ \$(grep -ac '^Q . done' $OUT) = 2 ] && cmp -s $QS/big $H/big"
  # found by code review (2026-12-28)
  mkdir -p "$QS/ro" "$H/ro"; cp "$QS/a" "$QS/ro/one"; cp "$QS/b" "$QS/ro/two"; echo old > "$H/ro/one"; echo old > "$H/ro/two"; chmod 444 "$H"/ro/*; chmod 555 "$H/ro"; sleep 1
  for a in Skip Delete; do
    TMO=40 run $SSH -- "qput|$QS/ro/one|/config/e2e-qu/ro" "qput|$QS/ro/two|/config/e2e-qu/ro" "qanswer|$a|25" qlist
    chk "two files that cannot be replaced, at once: asked, $a: neither is \"done\", no endless questions [$(sed -n 's/^ASKED //p' $OUT)]" \
        "[ $RC -eq 0 ] && [ \$(grep -Eac '^Q . (failed|skipped)' $OUT) = 2 ] && [ \$(sed -n 's/^ASKED //p' $OUT) -le 8 ] && [ \"\$(cat $H/ro/one)\$(cat $H/ro/two)\" = oldold ]"
  done
  chmod 755 "$H/ro"
  echo 127.0.0.1:2223 > "$W/hangctl"; python3 "$(dirname "$0")/e2e/switchfwd.py" $QP2 "$W/hangctl" > /dev/null 2>&1 & HF=$!; listening $QP2
  ( sleep 5; echo hang > "$W/hangctl" ) & HW=$!
  TMO=60 run port=$QP2 user=winscp pass=winscp123 timeout=5 -- "ls|/config/e2e-qu" "set|speed=1500" "qget|cut|$W" "qsleep|14000" qlongest "qcancel|1" "qsleep|2500" qlist
  chk "a network that hangs: the interface is not held up, Cancel works" "[ $RC -eq 0 ] && has '^Q 1 cancelled' && [ \$(sed -n 's/^LONGEST \([0-9]*\) ms/\1/p' $OUT) -lt 500 ]"
  { kill $HF $HW; wait $HF $HW; } 2>/dev/null
  # the same over and over: Cancel while the item waits for the answer to its question (crashed now and then)
  for i in 1 2 3 4 5 6 7 8; do
    ( echo 127.0.0.1:2223 > "$W/hc$i"; python3 "$(dirname "$0")/e2e/switchfwd.py" $((QP3+i)) "$W/hc$i" > /dev/null 2>&1 & HF=$!; listening $((QP3+i))
      ( sleep 4; echo hang > "$W/hc$i" ) & HW=$!
      WINSCP_INI="$W/hc$i.ini" tmo 50 "$C" port=$((QP3+i)) user=winscp pass=winscp123 timeout=5 -- "ls|/config/e2e-qu" "set|speed=1500" "qget|cut|$W/hcd$i" "qsleep|$((12500+i*150))" "qcancel|1" "qsleep|1500" > "$W/hc$i.out" 2>&1; echo $? > "$W/hc$i.rc"
      kill $HF $HW ) 2>/dev/null &
    HP="${HP:-} $!"; mkdir -p "$W/hcd$i"
  done; wait $HP; HP=""
  chk "cancelled at eight different moments of it: no crash (exit codes: $(cat "$W"/hc?.rc | tr '\n' ' '))" "[ \"\$(cat $W/hc?.rc | sort -u)\" = 0 ]"
  run $SSH -- "set|speed=500" "qput|$QS/cut|/config/e2e-qu" "qsleep|700" close; chk "a tab with transfers is closed, then the program: a clean exit" "[ $RC -eq 0 ]"
  C0=$(date +%s); run $SSH -- "set|speed=300" "qput|$QS/cut|/config/e2e-qu" "qsleep|1500" qlist
  chk "leaving while a transfer runs does not hang" "[ $RC -eq 0 ] && [ \$((\$(date +%s) - C0)) -lt 12 ]"
  fi

  if part the; then
  echo "== queue: the app (offscreen)"
  GO="$W/gui.out"; SH="$W/shots"; export QT_QPA_PLATFORM=offscreen WINSCP_NO_AUTOLOGIN=1
  gui() { tmo 120 env "$@" "$APP" > "$GO" 2>&1; RC=$?; cp "$GO" "$OUT"; }
  ghas() { grep -aq -- "$1" "$GO"; }
  ORG="${WINSCP_SETTINGS_ORG:-WinSCP-native-port-test}"; DOM="com.$(echo "$ORG" | tr 'A-Z' 'a-z').WinSCP"
  defaults delete "$DOM" >/dev/null 2>&1; rm -rf "$HOME/.config/$ORG" 2>/dev/null
  AC="WINSCP_AUTOCONNECT=127.0.0.1:2223:winscp:winscp123:sftp"; N="nav|left|$QS;nav|right|/config/e2e-qu"
  qfresh() { rm -rf "$H"; mkdir -p "$H/sub"; chmod 777 "$H"; echo s > "$H/sub/s.txt"; rm -rf "$W/qd"; mkdir -p "$W/qd"; }
  qfresh; gui $AC WINSCP_UITEST="setxfer|speed=1500;$N;select|left|a;xfer|left;untilqueue|20000|a=done;select|left|big;xfer|left;untilqueue|20000|big=active;queuecolors;waitidle;setxfer|defaults=1"
  chk "a finished item is dimmed, a running one has the normal text color (readable in dark mode)" "ghas 'queuecolors\\] .*a=own' && ghas 'queuecolors\\] .*big=normal'"
  qfresh; gui $AC WINSCP_UITEST="setxfer|speed=1500;$N;select|left|big;xfer|left;wait|700;nav|right|/config/e2e-qu/sub;print|right;mkdir|right|made;select|left|a;nav|right|/config/e2e-qu;xfer|left;queueprint;waitidle;queueprint;print|right;print|left;setxfer|defaults=1"
  chk "while a file goes up: other directories open, folders can be made, more files join the queue" \
      "ghas ' s.txt' && ghas '\\[mkdir\\] ok' && ghas '^\\[queuelist\\] big=active , a=\\(queued\\|connecting\\|active\\)' && ghas 'a=done , big=done\\|big=done , a=done' && cmp -s $QS/big $H/big && [ -d $H/sub/made ]"
  chk "the finished files show in the panel" "ghas ' big | 5,860 KB\\| big | '"
  qfresh; gui $AC WINSCP_DIALOG_SHOTS=$SH WINSCP_UITEST="setxfer|speed=1500;queue|process;$N;select|left|a,b,c;xfer|left;wait|800;queueprint;queue|up|c;queueprint;queue|cancel|b;queue|execute|a;wait|2500;queueprint;queue|process;waitidle;queueprint;shot|$SH/queue.png;queue|clear;queueprint;setxfer|defaults=1"
  chk "Process Queue off: nothing starts by itself; Move Up, Cancel and Execute Now on single files" \
      "ghas '^\\[queuelist\\] a=queued , b=queued , c=queued\$' && ghas '^\\[queuelist\\] a=queued , c=queued , b=queued\$' && ghas 'a=done.*c=queued\\|c=queued.*a=done'"
  chk "Process Queue on: the rest goes; Clear finished empties the list" "cmp -s $QS/c $H/c && [ ! -e $H/b ] && [ \"\$(grep -a '^\\[queuelist\\]' $GO | tail -1)\" = '[queuelist] ' ]"
  qfresh; gui $AC WINSCP_UITEST="setxfer|speed=1500;$N;select|left|big;xfer|left;untilqueue|20000|big=active;queue|suspend|big;untilqueue|20000|big=suspended;queueprint;queue|suspend|big;queue|resume|big;waitidle;queueprint;setxfer|defaults=1"
  chk "Suspend and Resume" "ghas '^\\[queuelist\\] big=suspended' && ghas '^\\[queue\\] suspend disabled' && ghas '^\\[queuelist\\] big=done' && cmp -s $QS/big $H/big"
  SP="menu|Commands|Queue|Speed"
  qfresh; gui $AC WINSCP_UITEST="setxfer|speed=300;$N;select|left|big;xfer|left;untilqueue|15000|big=active;queue|speed|big;$SP|16 KB/s;wait|600;queue|speed|big;$SP|Unlimited;untilqueue|12000|big=done;queueprint;queue|speed|big;setxfer|defaults=1"
  chk "the menu of the queue: Speed shows the limit, and changes it (6 MB at 300 KB/s would take 20 s)" "ghas 'speed limit 300\$' && ghas 'speed limit 16\$' && ghas 'speed limit 0 (ended)' && ghas '^\[queuelist\] big=done' && cmp -s $QS/big $H/big"
  qfresh; gui $AC WINSCP_UITEST="setxfer|speed=300;$N;select|left|big;xfer|left;untilqueue|15000|big=active;closetab|0;queueprint;closewindow;mainstatus"
  chk "closing the tab or the window with transfers left asks first (Cancel keeps both)" "[ \$(grep -ac 'still some background transfers' $GO) = 2 ] && ghas 'big=active' && ghas '^\\[closewindow\\] stays' && ghas \"protocol='SFTP-\""
  qfresh; gui $AC WINSCP_UITEST="setxfer|speed=1500;$N;select|left|big;xfer|left;wait|500;connect|127.0.0.1:21:winscp:winscp123:ftp;nav|left|$QS;select|left|c;nav|right|/home/winscp;xfer|left;waitidle;queueprint;setxfer|defaults=1"
  chk "two sessions, each with its own transfers; the tab can be changed meanwhile" "cmp -s $QS/big $H/big && cmp -s $QS/c $DATA/ftphome/c && ghas 'big=done , c=done\\|c=done , big=done'"
  rm -f "$DATA/ftphome/c"
  qfresh; mkdir -p "$W/qd/1" "$W/qd/2"; head -c 6000000 /dev/zero | tr '\0' A > "$W/qd/1/x.bin"; head -c 6000000 /dev/zero | tr '\0' B > "$W/qd/2/x.bin"
  gui $AC WINSCP_UITEST="setxfer|speed=2500;nav|left|$W/qd/1;nav|right|/config/e2e-qu;select|left|x.bin;xfer|left;wait|1000;nav|left|$W/qd/2;select|left|x.bin;xfer|left;waitidle;queueprint;setxfer|defaults=1"
  chk "another file for a target still being written is not queued: the two were mixed" "ghas 'Not added to the queue' && cmp -s $W/qd/1/x.bin $H/x.bin"
  qfresh; mkdir -p "$W/qd/m/d"; echo m > "$W/qd/m/d/ok"; echo m > "$W/qd/m/d/no"; chmod 000 "$W/qd/m/d/no"
  gui $AC WINSCP_DIALOG_ACCEPT=copy WINSCP_UITEST="nav|left|$W/qd/m;nav|right|/config/e2e-qu;select|left|d;move|left;waitidle;print|right;print|left"
  chk "a move that fails in part: what has arrived is shown, the folder stays selected" "ghas ' d/' && [ -e $H/d/ok ] && [ -e $W/qd/m/d/no ] && ghas '^  \\* d/'"
  chmod 600 "$W/qd/m/d/no" 2>/dev/null
  if [ "${E2E_HAVE_KBDINT:-0}" = 1 ]; then
    gui WINSCP_AUTOCONNECT=127.0.0.1:2231:twofa:pw-secret:sftp "WINSCP_PROMPT_ANSWERS=pw-secret|246810" WINSCP_UITEST="nav|left|$W/qd;select|right|hello.txt;xfer|right;waitidle;queueprint"
    chk "a login with a one-time code: transferred over the session itself" "[ -f $W/qd/hello.txt ] && ghas 'hello.txt=done'"
  else skip "one-time code (asyncssh)"; fi
  chk "no engine call from inside a dialog the engine is waiting on" "! grep -q REENTRANT $FREESCP_LOG_DIR/freescp.log 2>/dev/null"
  rm -rf "$H" "$QS" "$W/qd"; unset QT_QPA_PLATFORM WINSCP_NO_AUTOLOGIN
  fi
fi

#==============================================================================================
if want dragout; then
  # parts: can local dock
  GO="$W/gui.out"; SH="$W/shots"; export QT_QPA_PLATFORM=offscreen WINSCP_NO_AUTOLOGIN=1
  gui() { tmo 120 env "$@" "$APP" > "$GO" 2>&1; RC=$?; cp "$GO" "$OUT"; }
  ghas() { grep -aq -- "$1" "$GO"; }
  defaults delete "$DOM" >/dev/null 2>&1; rm -rf "$HOME/.config/$ORG" 2>/dev/null
  DD="$W/drop"; dfresh() { chmod -R u+rwx "$DD" 2>/dev/null; rm -rf "$DD"; mkdir -p "$DD"; }
  AC="WINSCP_AUTOCONNECT=127.0.0.1:2223:winscp:winscp123:sftp"; H="$DATA/sshhome/e2e-drag"
  # what is in the staging directories the run has printed (nothing may be left of them)
  staged() { sed -n 's/^\[dragstaging\] //p' "$GO" | sort -u; }
  stagedleft() { local n=0; while IFS= read -r d; do [ -n "$d" ] && [ -e "$d" ] && n=$((n+1)); done < <(staged); echo $n; }

  for e in "sftp|127.0.0.1:2223:winscp:winscp123:sftp|/config|$DATA/sshhome" "scp|127.0.0.1:2223:winscp:winscp123:scp|/config|$DATA/sshhome" "ftp|127.0.0.1:21:winscp:winscp123:ftp|/home/winscp|$DATA/ftphome"; do
    IFS='|' read -r name conn base hd <<< "$e"
    R="$hd/e2e-drag"; chmod -R u+rwx "$R" 2>/dev/null; rm -rf "$R"; mkdir -p "$R/tree/sub/empty" "$R/partly/deep"; chmod 755 "$R"
    head -c 3000000 /dev/urandom > "$R/big.bin"; echo one > "$R/one.txt"; echo deep > "$R/tree/sub/d.txt"; echo r > "$R/tree/r.txt"; echo c > "$R/with:colon é.txt"
    echo fine > "$R/partly/deep/fine.txt"; echo no > "$R/partly/no.txt"; chmod 000 "$R/partly/no.txt"
    echo "== dragout: $name"
    dfresh; gui WINSCP_AUTOCONNECT=$conn WINSCP_AC_UTF8=on WINSCP_UITEST="nav|left|$DD;nav|right|$base/e2e-drag;select|right|*;dragto|$DD;dragstaging;waitidle;queueprint;print|left"
    rm -rf "$W/want"; mkdir "$W/want"; cp -R "$R/tree" "$R/big.bin" "$R/one.txt" "$R/with:colon é.txt" "$W/want/"
    chk "$name: files and directories, also empty ones, arrive where they were dropped" "diff -r '$W/want/tree' '$DD/tree' && [ -d '$DD/tree/sub/empty' ] && cmp -s '$R/big.bin' '$DD/big.bin' && cmp -s '$R/one.txt' '$DD/one.txt' && cmp -s '$R/with:colon é.txt' '$DD/with:colon é.txt'"
    chk "$name: the panel that shows the directory shows them" "ghas ' tree/ ' && ghas ' one.txt '"
    if [ $name = scp ]; then     # (the protocol gives a directory up at the first file it cannot read)
      chk "scp: a directory that fails is not there, and the user is told" "[ ! -e '$DD/partly' ] && ghas 'partly=failed: ' && ghas '^\\[dragto\\] partly not written' && ghas 'dialog\\].*1 of 5 item(s) failed'"
      rm -rf "$DD/partly (incomplete)"; N=4
    else
      chk "$name: a directory that fails in part is called incomplete, and the user is told" \
          "[ -f '$DD/partly (incomplete)/deep/fine.txt' ] && [ ! -e '$DD/partly' ] && ghas 'partly=failed: .*partly (incomplete)' && ghas '^\\[dragto\\] partly not written' && ghas 'dialog\\].*1 of 5 item(s) failed'"; N=5
    fi
    chk "$name: nothing else is left behind" "[ \$(ls -A '$DD' | wc -l) -eq $N ] && [ \$(staged | wc -l) -ge 1 ] && [ \$(stagedleft) = 0 ]"
    dfresh; echo mine > "$DD/one.txt"; mkdir "$DD/tree"; echo mine > "$DD/tree/r.txt"
    gui WINSCP_AUTOCONNECT=$conn WINSCP_UITEST="nav|right|$base/e2e-drag;select|right|one.txt;dragto|$DD;waitidle;select|right|tr*;dragto|$DD;waitidle"
    chk "$name: what is already there is not touched: a new name, as in Finder" "[ \"\$(cat '$DD/one.txt')\" = mine ] && [ \"\$(cat '$DD/tree/r.txt')\" = mine ] && [ ! -e '$DD/tree/sub' ] && cmp -s '$R/one.txt' '$DD/one 2.txt' && cmp -s '$R/tree/sub/d.txt' '$DD/tree 2/sub/d.txt'"
  done

  ln -s tree "$H/dirlink"; ln -s one.txt "$H/filelink"; ln -s nowhere "$H/broken"
  if part can; then
  echo "== dragout: what can go wrong"
  dfresh; gui $AC WINSCP_UITEST="nav|right|/config/e2e-drag;select|right|*link;dragto|$DD;waitidle;select|right|broken;dragto|$DD;waitidle;queueprint"
  chk "links: a file's content; a link to a directory and a broken one are told, not silently missing" \
      "cmp -s '$H/one.txt' '$DD/filelink' && [ \$(ls -A '$DD' | wc -l) -eq 1 ] && ghas 'dirlink=failed: Nothing was transferred' && ghas 'broken=failed'"
  dfresh; gui $AC WINSCP_UITEST="setxfer|speed=500;nav|right|/config/e2e-drag;select|right|big.bin;dragto|$DD;untilqueue|30000|big.bin=active;dragstaging;queueprint;queue|cancel|big.bin;waitidle;queueprint;setxfer|defaults=1"
  chk "cancelled: nothing is there, and nobody waits for it any longer" "ghas 'big.bin=active' && ghas 'big.bin=cancelled' && [ -z \"\$(ls -A '$DD')\" ] && ghas 'big.bin not written' && [ \$(stagedleft) = 0 ] && ! ghas 'dialog\\] Transfer'"
  dfresh; gui $AC WINSCP_UITEST="setxfer|speed=500;nav|right|/config/e2e-drag;select|right|big.bin;dragto|$DD;untilqueue|30000|big.bin=active;dragstaging"
  chk "leaving FreeSCP while it is downloaded: nothing half-written stays" "[ $RC -eq 0 ] && [ \$(staged | wc -l) -eq 1 ] && [ \$(stagedleft) = 0 ] && [ -z \"\$(ls -A '$DD')\" ]"
  dfresh; gui $AC WINSCP_UITEST="setxfer|speed=500;nav|right|/config/e2e-drag;select|right|big.bin;dragto|$DD;untilqueue|30000|big.bin=active;closewindow;queueprint;setxfer|defaults=1"
  chk "closing the window meanwhile asks first" "ghas 'still some background transfers' && ghas '^\\[closewindow\\] stays' && ghas 'big.bin=active'"
  dfresh; gui $AC WINSCP_MESSAGE_OK=1 WINSCP_UITEST="setxfer|speed=500;nav|right|/config/e2e-drag;select|right|tree;select|right|big.bin;dragto|$DD;wait|2000;dragstaging;closetab|0;wait|7000;queueprint;setxfer|defaults=1"
  chk "its tab is closed meanwhile: cancelled, nothing is there" "ghas 'big.bin=cancelled' && ghas 'big.bin not written' && [ -z \"\$(ls -A '$DD')\" ] && [ \$(staged | wc -l) -eq 1 ] && [ \$(stagedleft) = 0 ]"
  dfresh; gui $AC WINSCP_UITEST="nav|right|/config/e2e-drag;select|right|one.txt;draghold;nav|right|/config;connect|127.0.0.1:21:winscp:winscp123:ftp;dragto|$DD;waitidle;queueprint"
  chk "asked for when the panel shows another session: still the file that was dragged" "cmp -s '$H/one.txt' '$DD/one.txt'"
  dfresh; gui $AC WINSCP_UITEST="nav|right|/config/e2e-drag;select|right|*;draghold;connect|127.0.0.1:21:winscp:winscp123:ftp;closetab|0;dragto|$DD;waitidle"
  chk "asked for after its session was closed: told (once, not for each file), nothing is written" "ghas 'The session has been closed' && [ \$(grep -ac 'dialog\\]' $GO) = 1 ] && ghas 'one.txt not written' && [ -z \"\$(ls -A '$DD')\" ]"
  dfresh; gui $AC WINSCP_UITEST="nav|right|/config/e2e-drag;select|right|one.txt;draghold;dropsession;dragto|$DD;waitidle"
  chk "asked for after the connection was lost: the queue has its own, it arrives" "[ $RC -eq 0 ] && cmp -s '$H/one.txt' '$DD/one.txt'"
  dfresh; chmod 555 "$DD"; gui $AC WINSCP_UITEST="nav|right|/config/e2e-drag;select|right|one.txt;dragto|$DD;waitidle"; chmod 755 "$DD"
  chk "a directory that cannot be written to: told before anything is downloaded" "ghas 'dialog\\].*1 item(s) could not be transferred' && ghas 'ermission denied' && ghas 'one.txt not written' && [ -z \"\$(ls -A '$DD')\" ]"
  dfresh; gui $AC WINSCP_UITEST="nav|left|$DD;nav|right|/config/e2e-drag;select|right|tree;drop|right|left|;waitidle;print|right"
  chk "a drop on the other panel is a transfer as before" "diff -r '$H/tree' '$DD/tree'"
  if [ "${E2E_HAVE_KBDINT:-0}" = 1 ]; then
    dfresh; gui WINSCP_AUTOCONNECT=127.0.0.1:2231:twofa:pw-secret:sftp "WINSCP_PROMPT_ANSWERS=pw-secret|246810" WINSCP_UITEST="select|right|hello.txt;dragto|$DD;waitidle;queueprint"
    chk "a login with a one-time code: over the session itself" "[ -s $DD/hello.txt ] && ghas 'hello.txt=done' && ghas 'hello.txt written'"
  else skip "one-time code (asyncssh)"; fi
  if [ "$(uname)" = Darwin ]; then
    dfresh; echo mine > "$DD/one.txt"; gui $AC WINSCP_UITEST="nav|right|/config/e2e-drag;select|right|*;promise|$DD;waitidle"
    chk "macOS: the promises of the drag keep the names, and answer for each file whether it is there" \
        "ghas '^\\[promise\\] tree=' && ghas '^\\[promise\\] with:colon é.txt=' && ghas '^\\[promise\\] broken!' && ghas '^\\[promise\\] one.txt!' && diff -r '$H/tree' '$DD/tree' && [ \"\$(cat '$DD/one.txt')\" = mine ]"
  fi

  # what the transfer settings leave out: said, nothing that looks complete, and the Dock icon does not wait for ever
  LX="$W/dragskip"; rm -rf "$LX" "$DATA/sshhome/e2e-ds"; mkdir -p "$LX" "$DATA/sshhome/e2e-ds/d"; echo a > "$DATA/sshhome/e2e-ds/d/a.txt"; echo b > "$DATA/sshhome/e2e-ds/d/b.bak"; echo c > "$DATA/sshhome/e2e-ds/c.bak"; chmod -R a+rwX "$DATA/sshhome/e2e-ds"
  gui WINSCP_AUTOCONNECT=127.0.0.1:2223:winscp:winscp123:sftp WINSCP_UITEST="setxfer|mask=^*.bak;nav|right|/config/e2e-ds;select|right|*;appactive|0;dragto|$LX;waitidle;queueprint;wait|2500;desktop;setxfer|defaults=1"
  chk "a file mask: the folder comes without what it leaves out (not said, as in WinSCP), a file left out is reported, the Dock icon is clear" \
      "[ \"\$(cd $LX && find . -type f | sort | tr '\n' ' ')\" = './d/a.txt ' ] && ghas ' d=done' && ghas 'c.bak=failed: Nothing was transferred' && ghas '^.desktop. nothing'"
  fi

  if part local; then
  echo "== dragout: local copies for the drag (where files cannot be promised)"
  # (the first is about what is offered, not about a busy computer's 1.2 s)
  gui $AC WINSCP_UITEST="nav|right|/config/e2e-drag;select|right|tree;dragwait|20000;dragurls;dragwait|1200;dragend|outside|taken;setxfer|speed=1000;select|right|big.bin;dragurls;dragend|outside;waitidle;wait|300;mainstatus;dragurls;setxfer|defaults=1"
  chk "a small directory is offered at once; a large file when it is dragged again" "[ \"\$(grep -a '^\\[dragurls\\]' $GO | sed 's/.*dragout.[0-9]*//' | tr '\\n' ' ')\" = '/tree> [dragurls] <> /big.bin> ' ] && ghas 'dragend\\] The files are being downloaded'"
  gui $AC WINSCP_UITEST="setxfer|speed=300;nav|right|/config/e2e-drag;select|right|big.bin;dragurls;dragend|inside;waitidle;queueprint;setxfer|defaults=1"
  chk "dropped on the other panel instead: that download is given up" "ghas 'big.bin=cancelled'"
  gui $AC WINSCP_UITEST="nav|right|/config/e2e-drag;select|right|partly;dragurls;dragurls;waitidle"
  chk "a directory that is not complete is never offered" "[ \$(grep -ac '^\\[dragurls\\] <>' $GO) = 2 ] && ghas 'dialog\\] Transfer'"
  fi

  if part dock; then
  echo "== dragout: Dock icon or launcher, and the notification"
  dfresh; gui $AC WINSCP_UITEST="appactive|0;setxfer|speed=1000;nav|right|/config/e2e-drag;select|right|one.txt;dragto|$DD;select|right|big.bin;dragto|$DD;wait|900;desktop;wait|700;desktop;wait|700;desktop;waitidle;wait|1500;desktop;setxfer|defaults=1;select|right|broken;dragto|$DD;select|right|one.txt;dragto|$DD;waitidle;wait|1500"
  # (looked at three times: once, at 83 %, was half a second before the end, too close for a busy machine)
  chk "progress and number while they run, nothing afterwards [$(grep -a '^\[desktop\]' "$GO" | tr '\n' ' ')]" "ghas '^\\[desktop\\] 1 at [1-9][0-9]*%' && [ \"\$(grep -a '^\\[desktop\\]' $GO | tail -1)\" = '[desktop] nothing' ]"
  chk "one notification for each time the queue is empty, with what failed" "[ \$(grep -ac '^\\[notification\\]' $GO) = 2 ] && ghas 'Transfer queue is empty. | 2 items transferred\\.' && ghas '| 1 item transferred, 1 failed\\.'"
  dfresh; gui $AC WINSCP_UITEST="appactive|1;nav|right|/config/e2e-drag;select|right|one.txt;dragto|$DD;waitidle;wait|1500;appactive|0;setxfer|speed=500;select|right|big.bin;dragto|$DD;wait|1500;queue|cancel|big.bin;waitidle;wait|1500;setxfer|defaults=1"
  chk "none while the user is looking, none for what was cancelled" "! ghas '^\\[notification\\]'"
  dfresh; gui $AC WINSCP_DIALOG_SHOTS=$SH WINSCP_DIALOG_SET="preferences.notifications=0" WINSCP_DIALOG_ACCEPT=preferences WINSCP_UITEST="prefs;appactive|0;nav|right|/config/e2e-drag;select|right|one.txt;dragto|$DD;waitidle;wait|1500"
  gui $AC WINSCP_UITEST="appactive|0;nav|right|/config/e2e-drag;select|right|one.txt;dragto|$DD;waitidle;wait|1500"
  chk "turned off in Preferences: none, also after a restart" "! ghas '^\\[notification\\]' && [ -f '$DD/one 2.txt' ]"
  defaults delete "$DOM" >/dev/null 2>&1; rm -rf "$HOME/.config/$ORG" 2>/dev/null
  if [ "$(uname)" = Linux ]; then
    # a bus of our own, with somebody who only writes down what is said
    SOCK="$W/bus"; dbus-daemon --session --nofork --address="unix:path=$SOCK" > "$W/bus.log" 2>&1 & BUS=$!; sleep 1
    dbus-monitor --address "unix:path=$SOCK" > "$W/bus.mon" 2>&1 & MON=$!; sleep 1
    dfresh; gui $AC FREESCP_TEST_DBUS="unix:path=$SOCK" WINSCP_UITEST="appactive|0;setxfer|speed=1000;nav|right|/config/e2e-drag;select|right|big.bin;dragto|$DD;waitidle;wait|1500;setxfer|defaults=1"
    sleep 0.5; { kill $MON $BUS; wait $MON $BUS; } 2>/dev/null
    chk "D-Bus: launcher entry updated and cleared, the notification sent; no notification server is no problem" \
        "[ $RC -eq 0 ] && grep -q 'com.canonical.Unity.LauncherEntry' $W/bus.mon && grep -q 'application://FreeSCP.desktop' $W/bus.mon && grep -q 'member=Notify' $W/bus.mon && grep -q '1 item transferred' $W/bus.mon"
  fi
  chk "no engine call from inside a dialog the engine is waiting on" "! grep -q REENTRANT $FREESCP_LOG_DIR/freescp.log 2>/dev/null"
  for R in "$DATA/sshhome/e2e-drag" "$DATA/ftphome/e2e-drag"; do chmod -R u+rwx "$R" 2>/dev/null; rm -rf "$R"; done
  dfresh; rm -rf "$DD" "$W/want"; unset QT_QPA_PLATFORM WINSCP_NO_AUTOLOGIN
  fi
fi

#==============================================================================================
# Site folders, workspaces, session tabs, Import Sites
if want workspaces; then
  # parts: passwords all
  GO="$W/gui.out"; SH="$W/shots"; export QT_QPA_PLATFORM=offscreen WINSCP_NO_AUTOLOGIN=1
  gui() { tmo 60 env "$@" "$APP" > "$GO" 2>&1; RC=$?; cp "$GO" "$OUT"; }
  ghas() { grep -aq -- "$1" "$GO"; }
  CONF="$HOME/.config/$ORG/WinSCP.conf"; wclean() { defaults delete "$DOM" >/dev/null 2>&1; rm -rf "$HOME/.config/$ORG" 2>/dev/null; }; wclean
  wdump() { if [ "$(uname)" = Darwin ]; then defaults read "$DOM" 2>/dev/null; else cat "$CONF" 2>/dev/null; fi; }
  A1="connect|127.0.0.1:2223:winscp:winscp123:sftp"; export FREESCP_KEYCHAIN=off

  if part passwords; then
  echo "== workspaces: the passwords of sessions that are no saved sites"
  gui WINSCP_DIALOG_SET="workspace.workspaceName=w0" WINSCP_DIALOG_ACCEPT=workspace WINSCP_UITEST="$A1;workspace|save"
  chk "nothing protects them: they are not stored unless it is ticked" "[ $RC -eq 0 ] && ! wdump | grep -q winscp123"
  gui WINSCP_DIALOG_SET="workspace.workspaceName=w1;workspace.workspacePasswords=1" WINSCP_DIALOG_ACCEPT=workspace WINSCP_DIALOG_SHOTS=$SH WINSCP_UITEST="$A1;workspace|save"
  gui WINSCP_PROMPT_ANSWERS=wrong WINSCP_UITEST="workspace|open|w1;tabsdone|20000;mainstatus"
  chk "ticked: the workspace opens without a question" "ghas \"protocol='SFTP\" && ! ghas '^.prompt'"
  gui WINSCP_UITEST="master|set|m1"; chk "a master password encrypts them, too" "! wdump | grep -q winscp123 && [ \$(wdump | grep -c 'enc:') -ge 1 ]"
  gui WINSCP_MASTER_PASSWORD=m1 WINSCP_UITEST="workspace|open|w1;tabsdone|20000;mainstatus"; chk "...with it the workspace opens as before" "ghas \"protocol='SFTP\""
  gui WINSCP_UITEST="login" WINSCP_LOGIN_ACTIONS="workspace|w1;tree"; chk "the Login dialog shows a workspace without asking for the master password" "! ghas 'master password is needed'"
  N1="$(wdump | grep -c 'enc:')"; gui WINSCP_UITEST="login" WINSCP_LOGIN_ACTIONS="workspace|w1;rename|w1b;tree;rename|w1;tree"; chk "renamed without the master password: the passwords stay" "[ $N1 -ge 1 ] && [ \$(wdump | grep -c 'enc:') = $N1 ]"
  gui WINSCP_DIALOG_SET="workspace.workspaceName=w1;workspace.workspacePasswords=1" WINSCP_DIALOG_ACCEPT=workspace WINSCP_PROMPT_ANSWERS=winscp123 WINSCP_UITEST="workspace|open|w1;tabsdone|20000;workspace|save"; chk "saved again without it: too" "[ \$(wdump | grep -c 'enc:') = $N1 ]"
  gui WINSCP_MASTER_PASSWORD=m1 WINSCP_UITEST="login" WINSCP_LOGIN_ACTIONS="workspace|w1;tree;rename|w2;tree"
  gui WINSCP_MASTER_PASSWORD=m1 WINSCP_UITEST="workspace|open|w2;tabsdone|20000;mainstatus;master|remove|m1"; chk "renamed, they come along" "ghas \"protocol='SFTP\""
  gui WINSCP_UITEST="workspace|open|w2;tabsdone|20000;mainstatus"; chk "...and without a master password again" "ghas \"protocol='SFTP\""
  # the keychain that has it is not there today (another one, or none): the place where it is must not be forgotten
  gui WINSCP_UITEST="setting|workspaces/w2/0000/pass|keychain:;setting|security/keychainUsed|true;setting|workspace/auto|true;setting|workspace/autoName|w2;setting|workspace/last|w2;setting|workspace/autoPasswords|true"
  gui FREESCP_KEYCHAIN="$W/nowhere.keychain" WINSCP_UITEST="workspace|open|w2;tabsdone|20000;closewindow"; gui WINSCP_UITEST="showsetting|workspaces/w2/0000/pass"; chk "a password that could not be read is not lost when the workspace is saved" "ghas 'keychain:'"
  fi

  if part all; then
  echo "== workspaces: connect all sessions"
  wclean; U3="savesite|F/1|127.0.0.1:2223:winscp:winscp123;savesite|F/2|127.0.0.1:2223:winscp:winscp123;savesite|F/3|127.0.0.1:2223:winscp:winscp123"
  gui WINSCP_UITEST="$U3;workspace|folder|F;tabsdone|20000;tabnames"; chk "without it, the first one only" "[ \$(grep -a tabnames $GO | tail -1 | grep -o '~#' | wc -l) -eq 2 ]"
  gui WINSCP_UITEST="setting|workspace/connectAll|true;workspace|folder|F;tabsdone|40000;tabnames"; chk "with it, all of them, and the first one is shown in the end" "ghas 'tabnames. \*1#0 , 2#0 , 3#0' || { ghas 'tabnames. \*' && ! grep -a tabnames $GO | tail -1 | grep -q '~#'; }"
  gui WINSCP_UITEST="savesite|F/2|127.0.0.1:2223:winscp:wrong;workspace|folder|F;tabsdone|40000;tabnames" WINSCP_PROMPT_ANSWERS=wrong; chk "one that fails does not keep the others from it" "[ \$(grep -a tabnames $GO | tail -1 | grep -o '~#' | wc -l) -eq 1 ]"
  gui WINSCP_UITEST="savesite|G/1|127.0.0.1:1:winscp:x;savesite|G/2|127.0.0.1:2223:winscp:winscp123;workspace|folder|G;tabsdone|40000;tabnames"; chk "the first one fails: tried once, not again at the end" "[ \$(grep -ac '^.dialog. Login' $GO) = 1 ] && [ \$(grep -a tabnames $GO | tail -1 | grep -o '~#' | wc -l) -eq 1 ]"
  fi
  wclean; unset FREESCP_KEYCHAIN
fi

if want sites; then
  # parts: offscreen import
  GO="$W/gui.out"; export QT_QPA_PLATFORM=offscreen WINSCP_NO_AUTOLOGIN=1
  gui() { tmo 120 env "$@" "$APP" > "$GO" 2>&1; RC=$?; cp "$GO" "$OUT"; }
  ghas() { grep -aq -- "$1" "$GO"; }
  ORG="${WINSCP_SETTINGS_ORG:-WinSCP-native-port-test}"; DOM="com.$(echo "$ORG" | tr 'A-Z' 'a-z').WinSCP"; CONF="$HOME/.config/$ORG/WinSCP.conf"
  sdump() { if [ "$(uname)" = Darwin ]; then defaults read "$DOM" 2>/dev/null; else cat "$CONF" 2>/dev/null; fi; }
  defaults delete "$DOM" >/dev/null 2>&1; rm -rf "$HOME/.config/$ORG" 2>/dev/null
  HS="$DATA/sshhome/e2e-si"; rm -rf "$HS"; mkdir -p "$HS/one" "$HS/two"; chmod -R 777 "$HS"; echo 1 > "$HS/one/f-one"; echo 2 > "$HS/two/f-two"
  P=127.0.0.1:2223:winscp:winscp123; L="$W/si"; rm -rf "$L"; mkdir -p "$L/la" "$L/lb"; echo a > "$L/la/in-la"; echo b > "$L/lb/in-lb"
  tree() { sed -n 's/^\[tree\] //p' "$GO" | tail -1; }
  if part offscreen; then
  echo "== sites (offscreen)"

  gui WINSCP_UITEST="savesite|Top/Sub/one|$P||||/config/e2e-si/one|$L/la;savesite|Top/two|$P||||/config/e2e-si/two|$L/lb;savesite|zeta|$P;savesite|Alpha 10|$P;savesite|Alpha 2|$P;sitesmenu;siteinfo|Top/Sub/one"
  chk "sites in folders are saved and read back, the menu has the folders as submenus" "ghas 'site\] Top/Sub/one ok=1 user=winscp pass=<winscp123>' && ghas 'sitesmenu\] Top(Sub(one,&Open All in This Folder),two,&Open All in This Folder),Alpha 2,Alpha 10,zeta'"
  gui WINSCP_UITEST=login WINSCP_LOGIN_ACTIONS="folder|Top;tree;form"
  chk "the tree: folders first, natural order; a folder shows its contents and Open" \
      "[ \"\$(tree)\" = '[Top] , [Top/Sub] , Top/Sub/one , Top/two , Alpha 2 , Alpha 10 , zeta current=<Top> host=<> contents=<Sub/one+two> search=<>' ] && ghas 'form\] .*login=1/Open'"
  gui WINSCP_UITEST=login WINSCP_LOGIN_ACTIONS="select|zeta;form;edit;form;host|changed.example.com;cancel;tree;form"
  chk "a saved site is read-only until Edit; Cancel brings the saved values back" \
      "[ \"\$(grep -a '^\[form\]' $GO | cut -d' ' -f2-7 | tr '\n' '/')\" = 'readonly=1 save=0 edit=1 cancel=0 advanced=0 login=1/Login/readonly=0 save=1 edit=0 cancel=1 advanced=1 login=0/Login/readonly=1 save=0 edit=1 cancel=0 advanced=0 login=1/Login/' ] && tree | grep -q 'host=<127.0.0.1>'"
  gui WINSCP_UITEST="login;siteinfo|zeta" WINSCP_LOGIN_ACTIONS="select|zeta;edit;host|new.example.com;save;form" WINSCP_ADVANCED_NOTE=x
  chk "Edit, then Save: stored under the same name, the password kept, read-only again" "ghas 'site\] zeta ok=1 user=winscp pass=<winscp123>.*host=new.example.com' && ghas 'form\] readonly=1'"
  gui WINSCP_UITEST="login;siteinfo|zeta" WINSCP_LOGIN_ACTIONS="select|zeta;edit;host|left.example.com;leave;form"
  chk "leaving a site being edited asks to save it (Yes)" "ghas 'You are editing a site' && ghas 'host=left.example.com'"
  gui WINSCP_UITEST="login;siteinfo|zeta" WINSCP_LOGIN_ACTIONS="select|zeta;edit;advanced;save;form" WINSCP_ADVANCED_NOTE="ask first" WINSCP_ADVANCED_COLOR=ffb3b3 WINSCP_DIALOG_SET="advanced.keyFile=$K/k_plain" WINSCP_DIALOG_ACCEPT=advanced
  chk "Advanced: note, color and private key file are saved; the note shows below the form" "ghas \"color=ffb3b3 note=<ask first> key=<$K/k_plain>\" && ghas 'note=<ask first>'"
  gui WINSCP_UITEST="login;login;siteinfo|Top/Sub/one" WINSCP_LOGIN_ACTIONS="newfolder| Top / New//;select|zeta;dropon|Top/New;tree"
  chk "a new folder; a site dropped on it moves there" "tree | grep -q '\[Top/New\] , Top/New/zeta' && ! tree | grep -q ' , zeta'"
  gui WINSCP_UITEST="login;siteinfo|Moved/Sub/one;siteinfo|Top/two" WINSCP_LOGIN_ACTIONS="folder|Top;rename|Moved;tree"
  chk "renaming a folder moves its sites, with their passwords" "tree | grep -q '\[Moved\] .*Moved/New/zeta .*Moved/Sub/one , Moved/two' && ghas 'site\] Moved/Sub/one ok=1 user=winscp pass=<winscp123>' && ghas 'site\] Top/two ok=0'"
  gui WINSCP_UITEST=login WINSCP_LOGIN_ACTIONS="folder|Moved/New;rename|Sub;newfolder|Moved/Sub;folder|Moved;rename|a/b;tree"
  chk "a folder name that is taken, or has a '/', is refused" "[ \$(grep -ac 'already exists' $GO) = 2 ] && ghas \"cannot contain '/'\" && tree | grep -q 'Moved/New/zeta'"
  gui WINSCP_UITEST=login WINSCP_LOGIN_ACTIONS="folder|Moved/New;delete;select|Alpha 2;delete;tree"
  chk "Delete: a folder with its sites, and a site, after asking" "ghas \"delete site folder 'Moved/New' with 1 site\" && ghas \"delete site 'Alpha 2'\" && ! tree | grep -qE 'zeta|Alpha 2 '"
  gui WINSCP_UITEST=login WINSCP_LOGIN_ACTIONS="type|on;tree;key|esc;type|w;key|down;tree;type|zzz;tree"
  chk "typing in the tree finds a site by a part of its name, also in a closed folder" "grep -a '^\[tree\]' $GO | head -1 | grep -q 'current=<Moved/Sub/one>.*search=<Search: on>' && ghas 'current=<Moved/two>' && ghas 'search=<Not found: wzzz>'"
  gui WINSCP_UITEST=login WINSCP_LOGIN_ACTIONS="select|Alpha 10;clone;tree;form"
  chk "Clone to New Site: the values in a form that can be edited" "tree | grep -q 'current=<> host=<127.0.0.1>' && ghas 'readonly=0 save=1'"
  gui WINSCP_UITEST=login WINSCP_LOGIN_ACTIONS="folder|Moved;save" ; gui WINSCP_UITEST="login;siteinfo|Moved/x@y" WINSCP_LOGIN_ACTIONS="select|Alpha 10;clone;save" WINSCP_DIALOG_SET="savesite.siteName=x@y;savesite.siteFolder=Moved" WINSCP_DIALOG_ACCEPT=savesite
  chk "Save in a folder (the dialog's Folder list)" "ghas 'site\] Moved/x@y ok=1 user=winscp pass=<winscp123>'"
  gui WINSCP_UITEST="deletesite|Moved/x@y"

  echo "== sites: tabs"
  gui WINSCP_UITEST="workspace|folder|Moved;wait|2500;tabnames;print|right;print|left;tabdo|next;wait|2500;tabnames;print|right;print|left;tabdo|previous;wait|300;print|right"
  chk "a folder opened: a tab per site, the first connects, the next one when it is shown, each in its directories" \
      "[ \"\$(grep -a '^\[tabnames\]' $GO | cut -d'|' -f1 | tr '\n' '/')\" = '[tabnames] *Moved/Sub/one#0 , Moved/two~#0 /[tabnames] Moved/Sub/one#0 , *Moved/two#0 /' ] && [ \$(grep -ac f-one $GO) = 2 ] && [ \$(grep -ac f-two $GO) = 1 ] && ghas in-la && ghas in-lb"
  gui WINSCP_UITEST="connectsite|Moved/Sub/one;connectsite|Moved/two;connectsite|Alpha 10;tabdo|move|2|0;tabnames;mkdir|right|in-alpha;tab|1;print|right;mkdir|right|in-one;tabdo|move|1|2;tabnames;mkdir|right|also-one;tab|1;mkdir|right|in-two"
  chk "tabs moved: the tab shown stays shown, commands go to its server" \
      "ghas 'tabnames\] \*Alpha 10#0 , Moved/Sub/one#0 , Moved/two#0 | engine=0' && ghas 'tabnames\] Alpha 10#0 , Moved/two#0 , \*Moved/Sub/one#0 | engine=2' && [ -d $HS/one/in-one ] && [ -d $HS/one/also-one ] && [ -d $HS/two/in-two ] && [ -d $DATA/sshhome/in-alpha ]"
  rmdir "$DATA/sshhome/in-alpha" "$HS"/*/in-* "$HS/one/also-one" 2>/dev/null
  gui WINSCP_UITEST="connectsite|Moved/Sub/one;connectsite|Moved/Sub/one;tabnames;nav|right|/config/e2e-si;tabnames;tabdo|rename|Mine & more;tabdo|color|b5d6ff;tabnames;tabdo|rename|;tabnames"
  chk "two tabs of one site show their directories; Rename Tab, Color" \
      "ghas 'tabnames\] Moved/Sub/one (one)#0 , \*Moved/Sub/one (one)#0' && ghas '\*Moved/Sub/one (e2e-si)#0' && ghas 'Moved/Sub/one#0 , \*Mine && more#b5d6ff | engine=1 tint=b5d6ff' && ghas '\*Moved/Sub/one (e2e-si)#b5d6ff'"
  gui WINSCP_UITEST="connectsite|Moved/Sub/one;connectsite|Moved/two;nav|right|/config/e2e-si;tabdo|duplicate;tabnames;print|right;tabdo|close|0;tabnames;print|right;tabdo|disconnect;tabnames;print|right;tabdo|reconnect;wait|2500;tabnames;print|right"
  chk "Duplicate Tab (same directory); a tab in the background closed; Disconnect Session keeps the tab, Reconnect Session" \
      "ghas 'Moved/Sub/one#0 , Moved/two (e2e-si)#0 , \*Moved/two (e2e-si)#0 | engine=2' && ghas '\] Moved/two (e2e-si)#0 , \*Moved/two (e2e-si)#0 | engine=1' && ghas '\] Moved/two#0 , \*Moved/two~#0' && [ \$(grep -a 'tabnames' $GO | tail -1 | grep -c '~') = 0 ] && [ \$(grep -ac '    one/ ' $GO) = 3 ]"
  gui WINSCP_UITEST="connect|127.0.0.1:2223:winscp:winscp123:sftp;nav|right|/config/e2e-si/two;tabdo|color|c2ebb5;tabdo|saveas;tabnames;siteinfo|Moved/kept" WINSCP_DIALOG_SET="savesite.siteName=kept;savesite.siteFolder=Moved;savesite.savePassword=1" WINSCP_DIALOG_ACCEPT=savesite
  chk "Save Session as Site: directory, color, password (the box is checked)" "ghas 'tabnames\] \*Moved/kept#c2ebb5' && ghas 'site\] Moved/kept ok=1 user=winscp pass=<winscp123>.*remotedir=</config/e2e-si/two>.*color=c2ebb5'"
  gui WINSCP_UITEST="connect|127.0.0.1:2223:winscp:winscp123:sftp;tabdo|saveas;siteinfo|nopass" WINSCP_DIALOG_SET="savesite.siteName=nopass;savesite.savePassword=0" WINSCP_DIALOG_ACCEPT=savesite
  chk "  ... and without it" "ghas 'site\] nopass ok=1 user=winscp pass=<>'"

  echo "== sites: workspaces"
  gui WINSCP_UITEST="connectsite|Moved/Sub/one;nav|right|/config/e2e-si;tabdo|rename|Renamed;connect|127.0.0.1:2223:winscp:winscp123:sftp;nav|right|/config/e2e-si/two;tabdo|color|ffd6a5;workspace|save" WINSCP_DIALOG_SET="workspace.workspaceName=My set" WINSCP_DIALOG_ACCEPT=workspace
  sdump > "$W/si.dump"
  gui WINSCP_UITEST="workspace|open|My set;wait|2500;tabnames;print|right;tab|1;wait|2500;tabnames;print|right" WINSCP_PROMPT_ANSWERS=winscp123
  chk "a workspace brings the tabs back: names, colors, directories; the ad hoc session asks for its password" \
      "ghas 'tabnames\] \*Renamed#0 , winscp@127.0.0.1~#ffd6a5' && ghas 'panel right\] /config/e2e-si\$' && ghas 'panel right\] /config/e2e-si/two' && ghas 'f-two'"
  chk "  ... which is not stored in it" "[ \$(grep -c 'winscp123' $W/si.dump) = \$(sdump | grep -c 'winscp123') ] && ! sed -n '/workspace/,\$p' $W/si.dump | grep -A60 'My set' | grep -q winscp123"
  gui WINSCP_UITEST="renamesite|Moved/Sub/one|Else/uno;workspace|open|My set;wait|2500;tabnames;deletesite|Else/uno;login" WINSCP_LOGIN_ACTIONS="workspace|My set;tree;rename|Set 2;tree;delete;tree"
  chk "a renamed site stays in its workspace, a deleted one is left out; rename and delete a workspace" \
      "ghas 'tabnames\] \*Renamed#0' && ghas '{My set}.*contents=<winscp@127.0.0.1>' && ghas '{Set 2}.*current=<Set 2>' && ! tree | grep -q '{'"
  gui WINSCP_UITEST="connectsite|Moved/two;workspace|save;closewindow;login" WINSCP_DIALOG_SET="workspace.workspaceName=Auto;workspace.workspaceAuto=1" WINSCP_DIALOG_ACCEPT=workspace WINSCP_LOGIN_ACTIONS="workspace|Auto;tree"
  chk "automatic saving: closing the window saves the workspace" "ghas 'closewindow\] closed' && tree | grep -q '{Auto}.*contents=<Moved/two>' && sdump | grep -qi 'openAtStart'"
  fi

  if part import; then
  echo "== sites: import"
  python3 "$(dirname "$0")/e2e/importdata.py" "$L/imp"
  imp() { gui WINSCP_UITEST="login;$3" WINSCP_LOGIN_ACTIONS="import;tree" WINSCP_DIALOG_SET="importsites.importSource=$1;importsites.importFile=$2" WINSCP_DIALOG_ACCEPT=importsites; }
  imp 0 "$L/imp/fz/sitemanager.xml" "siteinfo|fz & root;siteinfo|Work/Deepñ/ftps;connectsite|fz & root;print|right"
  chk "FileZilla: folders, passwords, protocol, note, directory; the site connects" \
      "ghas 'site\] fz & root ok=1 user=winscp pass=<winscp123>.*note=<from FileZilla>' && ghas 'site\] Work/Deepñ/ftps ok=1 user=u pass=<päss>.*proto=4 tls=1 host=ftp.example.com:990' && ghas 'panel right\] /config/e2e-si'"
  imp 1 "$L/imp/putty" "siteinfo|my box;siteinfo|serial"
  chk "PuTTY: user@host, port, key, proxy; what is not SSH is left out; a missing key is reported" "ghas 'site\] my box ok=1 user=root .*key=</no/such.ppk> proto=0 tls=0 host=box.example.com:2200 proxy=2' && ghas 'site\] serial ok=0' && ghas 'does not exist on this computer'"
  if [ "$(uname)" = Linux ]; then
    # (HOME moves the settings too: a directory of its own)
    gui HOME="$L/imp/home" WINSCP_UITEST="login;siteinfo|web;siteinfo|db;siteinfo|included" WINSCP_LOGIN_ACTIONS="import" WINSCP_DIALOG_SET="importsites.importSource=2" WINSCP_DIALOG_ACCEPT=importsites
  else
    gui HOME="$L/imp/home" WINSCP_UITEST="keychain|off;login;siteinfo|web;siteinfo|db;siteinfo|included" WINSCP_LOGIN_ACTIONS="import" WINSCP_DIALOG_SET="importsites.importSource=2" WINSCP_DIALOG_ACCEPT=importsites
  fi
  chk "OpenSSH config: hosts, included files, jump host" "ghas 'site\] web ok=1 user=deploy.*host=web.example.com:2201.*tunnel=<gate.example.com>' && ghas 'site\] db ok=1 user=deploy.*host=db:2201' && ghas 'site\] included ok=1.*id_inc'"
  imp 3 "$L/imp/WinSCP.ini" "siteinfo|Clients/ini one;siteinfo|old ftp;siteinfo|tunnel;siteinfo|master;siteinfo|My Workspace/0000;connectsite|Clients/ini one;mainstatus"
  chk "WinSCP.ini: folders, passwords, color, note; no Windows directories, no workspaces; the site connects" \
      "ghas 'site\] Clients/ini one ok=1 user=winscp pass=<winscp123>.*localdir=<> .*color=99ccff note=<line 1>' && ghas 'site\] old ftp ok=1 user=u pass=<x>.*proto=4 tls=1' && ghas 'Workspace/0000 ok=0' && ghas 'site\] tunnel ok=1 user=u pass=<A35C> proxypass=<ppw> tunnelpass=<gäte>' && ghas 'site\] master ok=1 user=u pass=<>' && ghas 'protected by a master password' && ghas 'SFTP'"
  imp 3 "$L/imp/WinSCP.ini" "siteinfo|Clients/ini one (1)"
  chk "imported again: what is there already is not selected" "ghas 'ini one (1) ok=0'"
  imp 0 "$L/imp/none.xml" "siteinfo|none"; chk "a file that is not there: no crash, nothing imported" "[ $RC -eq 0 ]"
  printf '<FileZilla3><Servers><Server>' > "$L/imp/bad.xml"; imp 0 "$L/imp/bad.xml" "siteinfo|none"; chk "a broken file neither" "[ $RC -eq 0 ]"
  if [ "$(uname)" = Darwin ]; then
    gui WINSCP_UITEST="siteinfo|Clients/ini one"; chk "macOS: the passwords of imported sites are where the others are" "ghas 'pass=<winscp123>'"
  fi
  if [ "$(uname)" != Darwin ] && [ "$(id -u)" != 0 ]; then
    # settings that cannot be written (as with a full disk): the file is a link into a directory that is read-only
    gui WINSCP_UITEST="savesite|e2e-ro|$P"; RO="$L/ro"; mkdir -p "$RO"; mv "$CONF" "$RO/WinSCP.conf"; ln -s "$RO/WinSCP.conf" "$CONF"; chmod 400 "$RO/WinSCP.conf"; chmod 500 "$RO"
    gui WINSCP_UITEST="savesite|e2e-ro2|$P;renamesite|e2e-ro|e2e-ro3"
    chk "settings that cannot be written: a site is not said to be saved, and a rename does not lose it" "ghas 'savesite\] e2e-ro2 ok=0' && ! grep -q 'e2e-ro2\|e2e-ro3' '$RO/WinSCP.conf' && grep -q 'e2e-ro' '$RO/WinSCP.conf'"
    gui WINSCP_UITEST="savesite|e2e-ro|evil.example:22:me:other;siteinfo|e2e-ro;siteinfo|e2e-ro2"
    chk "...and the site is what it was, server and password, also until FreeSCP is closed" "ghas 'savesite\\] e2e-ro ok=0' && ghas 'site\\] e2e-ro ok=1 user=winscp pass=<winscp123>.*host=127.0.0.1:2223' && ghas 'site\\] e2e-ro2 ok=0'"
    chmod 700 "$RO"; chmod 600 "$RO/WinSCP.conf"; rm -f "$CONF"
  fi
  defaults delete "$DOM" >/dev/null 2>&1; rm -rf "$HOME/.config/$ORG" "$HS" "$L" 2>/dev/null
  unset QT_QPA_PLATFORM WINSCP_NO_AUTOLOGIN
  fi
fi

#==============================================================================================
if want editors; then
  echo "== editors: Preferences > Editors, F4 in an external editor (offscreen)"
  GO="$W/gui.out"; SH="$W/shots"; mkdir -p "$SH"; export QT_QPA_PLATFORM=offscreen WINSCP_NO_AUTOLOGIN=1
  gui() { tmo 120 env "$@" "$APP" > "$GO" 2>&1; RC=$?; cp "$GO" "$OUT"; }
  ghas() { grep -aq -- "$1" "$GO"; }
  ORG="${WINSCP_SETTINGS_ORG:-WinSCP-native-port-test}"; DOM="com.$(echo "$ORG" | tr 'A-Z' 'a-z').WinSCP"
  defaults delete "$DOM" >/dev/null 2>&1; rm -rf "$HOME/.config/$ORG" 2>/dev/null
  AC="WINSCP_AUTOCONNECT=127.0.0.1:2223:winscp:winscp123:sftp"
  # a stand-in external editor in a directory with a blank: logs its arguments, then saves the file once
  ED="$W/my editor"; mkdir -p "$ED"; rm -f "$ED/calls.log"
  printf '#!/bin/sh\necho "args: $*" >> "%s/calls.log"\nf="$2"; [ -n "$f" ] || f="$1"\n( sleep 1; printf "edited by fake\\n" >> "$f" ) &\n' "$ED" > "$ED/fake-ed.sh"
  chmod +x "$ED/fake-ed.sh"
  HE="$DATA/sshhome/e2e-ext"; rm -rf "$HE"; mkdir -p "$HE"; printf 'hello\n' > "$HE/a.txt"; printf 'img\n' > "$HE/b.png"; chmod -R 777 "$HE"
  gui WINSCP_UITEST="editors"
  chk "WinSCP's default: the internal editor for every file" "ghas '^\\[editors\\] kind=0 command=<> mask=<\\*\\.\\*>' && [ \$(grep -c '^\\[editors\\]' $GO) = 1 ]"
  gui WINSCP_DIALOG_SHOTS=$SH WINSCP_DIALOG_SET="editorpref.editorCommand=\"$ED/fake-ed.sh\" -x !.!;editorpref.editorMask=*.txt, *.log" WINSCP_DIALOG_ACCEPT=editorpref WINSCP_UITEST="editoradd;editors"
  chk "Add Editor: an external editor for *.txt, placed first, kept" \
      "[ -s $SH/editorpref.png ] && [ \"\$(grep '^\\[editors\\]' $GO | head -1)\" = '[editors] kind=1 command=<\"$ED/fake-ed.sh\" -x !.!> mask=<*.txt, *.log>' ]"
  gui $AC WINSCP_UITEST="nav|right|/config/e2e-ext;select|right|a.txt;edit|right;until|15000|Uploaded;wait|300"
  chk "F4 on a remote .txt: the external editor gets the copy (path with a blank, !.! replaced)" \
      "ghas '^\\[exteditor\\] external $ED/fake-ed.sh \\[-x|' && grep -q '^args: -x .*/a.txt\$' '$ED/calls.log'"
  chk "... and the file is uploaded again when the editor saves it" "[ \"\$(cat $HE/a.txt)\" = \"\$(printf 'hello\\nedited by fake')\" ]"
  # "Force text transfer mode": the server's lines end in CR/LF, those of the copy in LF
  printf 'one\r\ntwo\r\n' > "$HE/t.conf"; chmod 666 "$HE/t.conf"
  gui WINSCP_DIALOG_SET="editorpref.editorCommand=\"$ED/fake-ed.sh\";editorpref.editorMask=*.conf;editorpref.editorText=1" WINSCP_DIALOG_ACCEPT=editorpref WINSCP_UITEST="editoradd;editors"
  chk "text transfer mode of an external editor is kept" "ghas 'mask=<\*.conf> text\$' && [ \$(grep -c ' text\$' $GO) = 1 ]"
  gui $AC WINSCP_AC_CRLF=1 WINSCP_UITEST="nav|right|/config/e2e-ext;select|right|t.conf;edit|right;until|15000|Uploaded"
  chk "...the editor's line, written with LF, arrives with CR/LF as the others" "[ \"\$(od -An -c $HE/t.conf | tr -d ' \n')\" = 'one\\r\\ntwo\\r\\neditedbyfake\\r\\n' ]"
  gui $AC WINSCP_UITEST="nav|right|/config/e2e-ext;select|right|b.png;edit|right;editinfo;editclose"
  chk "a file the mask does not cover opens in the internal editor" "! ghas '^\\[exteditor\\]' && ghas '^\\[editor\\] ' && ! ghas '^\\[editor\\] none'"
  LE="$W/local-edit"; rm -rf "$LE"; mkdir -p "$LE"; printf 'local\n' > "$LE/l.log"
  gui WINSCP_UITEST="nav|left|$LE;select|left|l.log;edit|left;wait|2500"
  chk "a local file is edited in place by the external editor" "ghas \"external $ED/fake-ed.sh \\[-x|$LE/l.log\\]\" && grep -q 'edited by fake' $LE/l.log"
  gui WINSCP_DIALOG_SET="editorpref.editorAssociated=1;editorpref.editorMask=*.md" WINSCP_DIALOG_ACCEPT=editorpref WINSCP_UITEST="editoradd"
  printf '# t\n' > "$LE/r.md"
  gui WINSCP_UITEST="editors;nav|left|$LE;select|left|r.md;edit|left"
  chk "Associated application: the file goes to the system's application" "ghas '^\\[editors\\] kind=2 command=<> mask=<\\*\\.md>' && ghas \"^\\[exteditor\\] associated $LE/r.md\""
  gui WINSCP_DIALOG_SET="editorpref.editorCommand=/nonexistent/editor-xyz;editorpref.editorMask=*.cfg" WINSCP_DIALOG_ACCEPT=editorpref WINSCP_UITEST="editoradd"
  printf 'x\n' > "$LE/c.cfg"
  gui WINSCP_UITEST="nav|left|$LE;select|left|c.cfg;edit|left"
  chk "an editor that cannot be started is reported" "ghas 'could not be started'"
  gui WINSCP_DIALOG_SHOTS=$SH WINSCP_PREFS_TAB=4 WINSCP_DIALOG_ACCEPT=preferences WINSCP_UITEST="prefs;editors"
  cp "$SH/preferences.png" "$SH/preferences-editors.png" 2>/dev/null
  chk "the Editors page renders; accepting Preferences keeps the list" "[ -s $SH/preferences-editors.png ] && [ \$(grep -c '^\\[editors\\]' $GO) = 5 ]"
  rm -rf "$HE" "$LE"
  defaults delete "$DOM" >/dev/null 2>&1; rm -rf "$HOME/.config/$ORG" 2>/dev/null
  unset QT_QPA_PLATFORM WINSCP_NO_AUTOLOGIN
fi


#==============================================================================================
# Updates: install the newer version over this one - and refuse whatever is not a genuine one
if want update; then
  UP1=$(freeport)
  echo "== update: install over the running copy (offscreen)"
  GO="$W/gui.out"; export QT_QPA_PLATFORM=offscreen WINSCP_NO_AUTOLOGIN=1
  ghas() { grep -aq -- "$1" "$GO"; }
  U="$W/upd"; rm -rf "$U"; mkdir -p "$U/apps" "$U/srv"; VER="$("$APP" --version | sed 's/^FreeSCP //')"
  chk "--version answers without starting the application" "[ -n '$VER' ]"
  printf '{"tag_name":"v%s","body":"## New\\n- something **better** ![x](https://example.com/x.png)"}' "$VER" > "$U/latest.json"
  SRC="$BUILD/ui-qt/winscp-qt.app"; MAC=0; [ "$(uname)" = Darwin ] && MAC=1
  if [ $MAC = 1 ]; then HAVE="$U/apps/FreeSCP.app"; FILE=FreeSCP-macOS-universal.zip; BIN="$HAVE/Contents/MacOS/winscp-qt"
  else HAVE="$U/apps/FreeSCP.AppImage"; FILE="FreeSCP-Linux-$(uname -m).AppImage"; BIN="$HAVE"
    openssl genpkey -algorithm ed25519 -out "$U/key.pem" 2>/dev/null; openssl genpkey -algorithm ed25519 -out "$U/other.pem" 2>/dev/null
    PUB="$(openssl pkey -in "$U/key.pem" -pubout -outform DER | tail -c 32 | xxd -p -c 64)"; fi
  sign() {   # sign <key.pem> <version> : as the workflow does
    printf 'FreeSCP update 1\n%s\n%s\n%s\n' "$2" "$FILE" "$(sha256sum "$U/srv/$FILE" | cut -d' ' -f1)" > "$U/msg"
    openssl pkeyutl -sign -rawin -inkey "$1" -in "$U/msg" | base64 -w0 > "$U/srv/$FILE.sig"; }
  marker() { if [ $MAC = 1 ]; then cat "$HAVE/Contents/Resources/marker" 2>/dev/null; else tail -c 3 "$HAVE"; fi; }
  offer() {  # offer [script] : put an installed copy ("old") and a genuine new one ("new") in place
    rm -rf "$U/apps" "$U/srv" "$U/new"; mkdir -p "$U/apps" "$U/srv" "$U/new"
    if [ $MAC = 1 ]; then
      cp -Rp "$SRC" "$HAVE"; echo old > "$HAVE/Contents/Resources/marker"; cp -Rp "$SRC" "$U/new/FreeSCP.app"; echo new > "$U/new/FreeSCP.app/Contents/Resources/marker"
      [ -n "${1:-}" ] && { printf '%s\n' "$1" > "$U/new/FreeSCP.app/Contents/MacOS/winscp-qt"; chmod +x "$U/new/FreeSCP.app/Contents/MacOS/winscp-qt"; }
      codesign --force --deep -s - -i "${ID:-org.freescp.app}" "$U/new/FreeSCP.app" 2>/dev/null; ditto -c -k --keepParent "$U/new/FreeSCP.app" "$U/srv/$FILE"
    else
      cp "$APPBIN" "$HAVE"; printf old >> "$HAVE"
      if [ -n "${1:-}" ]; then printf '%s\n' "$1" > "$U/srv/$FILE"; else cp "$APPBIN" "$U/srv/$FILE"; printf new >> "$U/srv/$FILE"; fi
      sign "$U/key.pem" "$VER"
    fi; }
  APPBIN="${E2E_APP:-$BUILD/ui-qt/winscp-qt}"
  up() { WINSCP_UPDATE_URL="file://$U/latest.json" WINSCP_DIALOG_ACCEPT=update FREESCP_UPDATE_BASE="file://$U/srv/" FREESCP_UPDATE_CURRENT="${CUR:-0.0.1}" FREESCP_UPDATE_KEY="${PUB:-}" \
         FREESCP_UPDATE_REQUIREMENT='=identifier "org.freescp.app"' APPIMAGE="$HAVE" APPDIR="$(dirname "$HAVE")" tmo 120 env "$@" WINSCP_UITEST="until|30000|$UPEND;wait|${UPWAIT:-300}" "$BIN" > "$GO" 2>&1; RC=$?; cp "$GO" "$OUT"; }
  UPEND="[update] ready|[update] not installed|[update] cancelled|[update] open|[update] not wanted|newer=0|installing an update already"      # what an update comes to
  clean() { [ -z "$(ls -A "$U/apps" | grep freescp-update)" ]; }
  same() { [ "$(marker)" = old ] && clean && ! ghas '\[update\] installed'; }
  offer; up FREESCP_UPDATE_ANSWER=now
  chk "Install: downloaded, checked, exchanged at the end, restarted; nothing is left behind" "[ $RC -eq 0 ] && ghas '\[update\] ready' && ghas '\[update\] installed $VER' && ghas '\[update\] restart' && [ \"\$(marker)\" = new ] && clean"
  offer; up FREESCP_UPDATE_ANSWER=later; chk "When I Quit: installed at the end, not restarted" "ghas 'installed $VER' && ! ghas '\[update\] restart' && [ \"\$(marker)\" = new ] && clean"
  offer; up FREESCP_UPDATE_ANSWER=no; chk "Do Not Install: nothing changes" "ghas 'not wanted' && same"
  offer; CUR=$VER up; chk "the version one has already is not offered" "ghas 'newer=0' && ! ghas 'ready' && same"
  offer; rm "$U/srv/$FILE"; up; chk "the file is missing: refused" "ghas 'Download failed' && same"
  if [ $MAC = 1 ]; then
    ID=com.example.other offer; up; chk "signed by somebody else: refused" "ghas 'is not signed by the FreeSCP project' && same"
    offer; rm -rf "$U/x"; ditto -x -k "$U/srv/$FILE" "$U/x"; echo changed > "$U/x/FreeSCP.app/Contents/Resources/marker"; rm "$U/srv/$FILE"; ditto -c -k --keepParent "$U/x/FreeSCP.app" "$U/srv/$FILE"
    up; chk "changed after it was signed: refused" "ghas 'is not signed by the FreeSCP project' && same"
    offer; up FREESCP_UPDATE_REQUIREMENT=; chk "without Apple's signature and the project's team (what a real run asks for): refused" "ghas 'is not signed by the FreeSCP project' && same"
  else
    offer; sign "$U/other.pem" "$VER"; up; chk "signed with another key: refused" "ghas 'is not signed by the FreeSCP project' && same"
    offer; printf x >> "$U/srv/$FILE"; up; chk "changed after it was signed: refused" "ghas 'is not signed by the FreeSCP project' && same"
    offer; sign "$U/key.pem" 0.0.9; up; chk "a genuine file of another version: refused" "ghas 'is not signed by the FreeSCP project' && same"
    offer; rm "$U/srv/$FILE.sig"; up; chk "no signature: refused" "ghas 'signature could not be downloaded' && same"
    offer; up FREESCP_UPDATE_KEY=; chk "not signed with the project's key (what a real run asks for): refused" "ghas 'is not signed by the FreeSCP project' && same"
  fi
  offer '#!/bin/sh
exit 1'; up; chk "a version that does not start here: refused before anything is exchanged" "ghas 'does not start' && same"
  offer '#!/bin/sh
case "$0" in *.freescp-update-*) echo "FreeSCP '"$VER"'";; *) exit 1;; esac'; up
  chk "it fails only when it is in place: the former version is put back" "ghas 'the former one was put back' && same"
  # the failure is said at the next start, once
  gui_next() { WINSCP_UPDATE_URL="file://$U/none.json" tmo 60 env WINSCP_UITEST="until|${1:-2500}|FreeSCP was not updated" "$APP" > "$GO" 2>&1; cp "$GO" "$OUT"; }
  gui_next 20000; chk "the next start says that the update failed" "ghas 'Update: FreeSCP was not updated' && ghas 'the former one was put back'"
  gui_next; chk "and says it only once" "! ghas 'FreeSCP was not updated'"
  # a leftover of a crash is removed; a link of that name, and what it points to, is not touched
  offer; mkdir -p "$U/apps/.freescp-update-old/x" "$U/precious"; echo keep > "$U/precious/file"; ln -s "$U/precious" "$U/apps/.freescp-update-link"; up
  chk "leftovers are removed, but nothing through a link" "ghas 'installed $VER' && [ ! -e '$U/apps/.freescp-update-old' ] && [ \"\$(cat $U/precious/file)\" = keep ]"
  # over HTTP: a redirect as GitHub's, a connection that ends early, Cancel in the middle
  cat > "$U/websrv.py" <<'PY'
import http.server, os, sys, time
class H(http.server.BaseHTTPRequestHandler):
    def log_message(self, *a): pass
    def do_GET(self):
        mode, name = self.path.strip('/').split('/')
        if mode == 'go':
            self.send_response(302); self.send_header('Location', '/file/' + name); self.end_headers(); return
        data = open(os.path.join(sys.argv[2], name), 'rb').read()
        self.send_response(200); self.send_header('Content-Length', str(len(data))); self.end_headers()
        try:
            if mode == 'cut': self.wfile.write(data[:len(data) // 2]); return
            if mode == 'slow':
                self.wfile.write(data[:1000]); self.wfile.flush(); time.sleep(20); return
            self.wfile.write(data)
        except OSError: pass
http.server.ThreadingHTTPServer(('127.0.0.1', int(sys.argv[1])), H).serve_forever()
PY
  python3 "$U/websrv.py" $UP1 "$U/srv" & UH=$!; until_true 10 "(echo > /dev/tcp/127.0.0.1/$UP1) 2>/dev/null"
  offer; up FREESCP_UPDATE_BASE=http://127.0.0.1:$UP1/go/; chk "over HTTP with a redirect: installed" "ghas 'installed $VER' && [ \"\$(marker)\" = new ] && clean"
  offer; up FREESCP_UPDATE_BASE=http://127.0.0.1:$UP1/cut/; chk "the connection ends half-way: refused" "ghas 'Download failed' && ! ghas 'refused' && same"
  offer; up FREESCP_UPDATE_BASE=http://127.0.0.1:$UP1/slow/ FREESCP_UPDATE_CANCEL=1500; chk "Cancel while it downloads: nothing changes" "ghas '\[update\] cancelled' && same"
  kill $UH 2>/dev/null; wait $UH 2>/dev/null
  # two running copies: the second one leaves the first one's update alone
  offer; (UPWAIT=5000 up FREESCP_UPDATE_ANSWER=later; cp "$GO" "$U/first.out") & FIRST=$!; until_true 30 "ghas '\[update\] ready'"
  GO="$W/gui2.out"; up; chk "a second window: refused while the first one has an update ready" "ghas 'installing an update already'"
  GO="$W/gui.out"; wait $FIRST; chk "and the first one installs its own" "grep -aq 'installed $VER' $U/first.out && [ \"\$(marker)\" = new ] && clean"
  if [ $MAC = 0 ]; then
    offer; mkdir -p "$U/elsewhere"; up APPDIR="$U/elsewhere"; chk "APPIMAGE of another program: that program is not touched" "ghas '\[update\] open https://freescp.com' && [ \"\$(marker)\" = old ]"
    offer; rm -f "$U/again"; up FREESCP_UPDATE_RELAUNCH="$U/again"; until_true 15 "grep -aqs 'wait|300' $U/again"; chk "Restart Now really starts the new version" "grep -aq 'wait|300' $U/again"
  fi
  offer; chmod 555 "$U/apps"; up; chk "a folder that cannot be written: the download page instead" "ghas '\[update\] open https://freescp.com' && [ \"\$(marker)\" = old ]"; chmod 755 "$U/apps"
  rm -rf "$U"; unset QT_QPA_PLATFORM WINSCP_NO_AUTOLOGIN
fi

#==============================================================================================
# Transfer settings presets: which one is applied is always checked by what arrives
if want presets; then
  # parts: settings application autoselection queued transfer moving preferences settings7
  X="${W:?}/pr"; mkdir -p "$X/up/tree/empty" "$X/up/tree/sub" "$X/down" "$X/ro" "$X/sy" "$X/2fa"
  H="${DATA:?}/sshhome/e2e-pr"; HF="${DATA:?}/ftphome/e2e-pr"        # this section's own directories on the servers
  printf 'one\ntwo\n' > "$X/up/lf.txt"; printf 'one\r\ntwo\r\n' > "$X/crlf"; printf '\xef\xbb\xbfone\ntwo\n\x1a' > "$X/up/bom.txt"; printf '\xef\xbb\xbfone\n' > "$X/up/bom2.txt"
  echo s > "$X/up/tree/sub/s.txt"; echo a > "$X/up/tree/sub/ABCDEFGH.TXT"; echo a > "$X/up/tree/sub/LongerThan8.TXT"; touch -t 202001010101 "$X/up/tree/sub" "$X/up/tree"
  prclean() { rm -rf "${H:?}" "${HF:?}"; mkdir -p "$H" "$HF"; chmod 777 "$H" "$HF"; }
  GO="$W/gui.out"; SH="$W/shots"; export QT_QPA_PLATFORM=offscreen WINSCP_NO_AUTOLOGIN=1
  gui() { tmo 120 env "$@" "$APP" > "$GO" 2>&1; RC=$?; cp "$GO" "$OUT"; }
  ghas() { grep -aq -- "$1" "$GO"; }
  marked() { awk -v side="$1" '$0 ~ "panel " side {p=1; next} /^\[panel/{p=0} p && /^  \*/{print $2}' "$GO" | tr '\n' ','; }
  used() { sed -n 's/.*presets\] current=<\([^>]*\)>.*/\1/p' "$GO" | tr '\n' ' '; }     # the presets in use, one for each "presets"
  CONF="$HOME/.config/${ORG:?}/WinSCP.conf"        # the settings of this test run only
  sclean() { if [ "$(uname)" = Darwin ]; then defaults delete "${DOM:?}" >/dev/null 2>&1; else rm -f "${CONF:?}"; fi; true; }
  sdump() { if [ "$(uname)" = Darwin ]; then defaults read "$DOM" 2>/dev/null; else cat "$CONF" 2>/dev/null; fi; }
  # sfile <group/key=value>... : a settings file with just this (the keys of a group together)
  sfile() {
    sclean; local g="" kv k
    [ "$(uname)" = Darwin ] || mkdir -p "$(dirname "$CONF")"
    for kv in "$@"; do k="${kv%%=*}"
      if [ "$(uname)" = Darwin ]; then defaults write "$DOM" "${k//\//.}" -string "${kv#*=}"
      else [ "${k%%/*}" = "$g" ] || { g="${k%%/*}"; echo "[$g]" >> "$CONF"; }; k="${k#*/}"; printf '%s="%s"\n' "${k//\//\\}" "${kv#*=}" >> "$CONF"; fi; done
    sleep 1
  }
  AC="WINSCP_AUTOCONNECT=127.0.0.1:2223:winscp:winscp123:sftp WINSCP_AC_CRLF=1"; U="nav|left|$X/up;nav|right|/config/e2e-pr"
  if part settings; then
  echo "== presets: settings the engine knows"
  for P in sftp scp; do
    prclean; run $SSH proto=$P crlf=1 -- "set|mode=text|bom=1" "put|$X/up/bom.txt|/config/e2e-pr"
    chk "$P: BOM and EOF marks removed from an uploaded text" "[ $RC -eq 0 ] && cmp -s $X/crlf $H/bom.txt"
    prclean; run $SSH proto=$P crlf=1 -- "set|mode=binary|bom=1" "put|$X/up/bom.txt|/config/e2e-pr"
    chk "$P: ...but never from a binary one" "[ $RC -eq 0 ] && cmp -s $X/up/bom.txt $H/bom.txt"
  done
  prclean; run $FTP -- "set|mode=text|bom=1" "put|$X/up/bom2.txt|/home/winscp/e2e-pr"
  chk "ftp: BOM removed from an uploaded text" "[ $RC -eq 0 ] && [ \"\$(cat $HF/bom2.txt)\" = one ]"
  prclean; mkdir "$H/2nd"; chmod 777 "$H/2nd"
  run $SSH -- "put|$X/up/tree|/config/e2e-pr" "set|emptydirs=exclude|timedirs=1|case=lower83" "put|$X/up/tree|/config/e2e-pr/2nd"
  chk "empty directories excluded" "[ $RC -eq 0 ] && [ -d $H/tree/empty ] && [ -f $H/2nd/tree/sub/s.txt ] && [ ! -e $H/2nd/tree/empty ]"
  chk "directories keep their time only when asked" "[ \"\$(mt $H/2nd/tree/sub)\" = \"\$(mt $X/up/tree/sub)\" ] && [ \"\$(mt $H/tree/sub)\" != \"\$(mt $X/up/tree/sub)\" ]"
  chk "lower case 8.3: only names of that form" "ls $H/2nd/tree/sub | grep -qx abcdefgh.txt && ls $H/2nd/tree/sub | grep -qx LongerThan8.TXT"
  run $SSH -- "set|emptydirs=exclude|size=0" "get|/config/e2e-pr/tree|$X/down"
  chk "download without calculating the size and without empty directories" "[ $RC -eq 0 ] && cmp -s $X/up/tree/sub/s.txt $X/down/tree/sub/s.txt && [ ! -e $X/down/tree/empty ]"
  prclean; mkdir "$H/keep"; run $SSH -- "set|rights=640|addx=0" "put|$X/up/lf.txt|/config/e2e-pr"
  chk "set permissions" "[ $RC -eq 0 ] && [ \"\$(perm $H/lf.txt)\" = 640 ]"
  chmod 444 "$H/lf.txt"
  for P in sftp scp; do mkdir -p "$X/ro/$P"; run $SSH proto=$P -- "set|readonly=1" "get|/config/e2e-pr/lf.txt|$X/ro/$P"
    chk "$P: read-only files stay read-only here when asked" "[ $RC -eq 0 ] && [ ! -w $X/ro/$P/lf.txt ] && cmp -s $X/up/lf.txt $X/ro/$P/lf.txt"; done
  fi

  if part application; then
  echo "== presets: the application (offscreen)"
  sclean; prclean
  gui WINSCP_UITEST="presets"
  chk "WinSCP's presets are there, Default is in use" "ghas 'current=<Default> shown=<Default> menu=\*Default , Text , Binary , New and updated files only , Exclude directories , Configure rules= settings=<Transfer type: Binary>'"
  for P in sftp scp; do
    PC="WINSCP_AUTOCONNECT=127.0.0.1:2223:winscp:winscp123:$P"; prclean
    gui $PC WINSCP_AC_CRLF=1 WINSCP_UITEST="$U;preset|Text;select|left|lf.txt;xfer|left;waitidle;presets"
    chk "$P: Text chosen in the toolbar: text" "cmp -s $X/crlf $H/lf.txt && ghas 'current=<Text> shown=<Text> menu=Default , \*Text , '"
    gui $PC WINSCP_AC_CRLF=1 WINSCP_UITEST="setxfer|mode=text;$U;preset|Binary;select|left|bom.txt;xfer|left;waitidle;preset|Default;select|left|bom2.txt;xfer|left;waitidle;setxfer|defaults=1"
    chk "$P: Binary: untouched; back to Default: its own settings (text here)" "cmp -s $X/up/bom.txt $H/bom.txt && [ \"\$(xxd -p $H/bom2.txt)\" = efbbbf6f6e650d0a ]"
    prclean; gui $PC WINSCP_UITEST="$U;preset|Exclude directories;selectall|left;xfer|left;waitidle"
    chk "$P: Exclude directories" "[ -f $H/lf.txt ] && [ ! -e $H/tree ]"
  done
  # over FTP the server converts line ends: what shows the preset there is the byte-order mark and the name
  prclean; gui WINSCP_AUTOCONNECT=127.0.0.1:21:winscp:winscp123:ftp WINSCP_DIALOG_ACCEPT=preferences,transferpreset \
    WINSCP_DIALOG_SET="transferpreset.description=Strip;transferpreset.modeText=1;transferpreset.removeBom=1;transferpreset.caseUpper=1;preferences.presetAdd=1" \
    WINSCP_UITEST="configurepresets;nav|left|$X/up;nav|right|/home/winscp/e2e-pr;select|left|bom.txt;xfer|left;waitidle;preset|Strip;select|left|bom2.txt;xfer|left;waitidle;nav|left|$X/down;select|right|bom.txt;xfer|right;waitidle"
  chk "ftp: Default, then a preset of one's own, both ways" "ls $HF | grep -qx bom.txt && cmp -s $X/up/bom.txt $HF/bom.txt && ls $HF | grep -qx BOM2.TXT && [ \"\$(cat $HF/BOM2.TXT)\" = one ] && ls $X/down | grep -qx BOM.TXT"
  gui WINSCP_UITEST="presets"; chk "presets are kept, the one in use is not (WinSCP): Default after a restart" "ghas 'current=<Default> .*Exclude directories , Strip , Configure'"
  fi

  if part autoselection; then
  echo "== presets: autoselection"
  sfile transferPresets/version=1 transferPresets/count=4 \
    transferPresets/0/name=Plain transferPresets/0/mode=0 \
    transferPresets/1/name=UpperJumper transferPresets/1/mode=0 transferPresets/1/fileNameCase=1 transferPresets/1/hasRule=true "transferPresets/1/ruleUser=jump*" \
    transferPresets/2/name=TextDir transferPresets/2/mode=1 transferPresets/2/hasRule=true transferPresets/2/ruleHost=127.0.0.1 "transferPresets/2/ruleRemoteDir=/config/e2e-pr/text*" \
    transferPresets/3/name=LocalDir transferPresets/3/mode=0 transferPresets/3/fileNameCase=1 transferPresets/3/hasRule=true "transferPresets/3/ruleLocalDir=$X/up/tree*"
  prclean; mkdir -p "$H/text/deep"; chmod -R 777 "$H"
  # (what it leaves in the other server's /tmp is a directory of its own, removed at the end)
  gui $AC WINSCP_UITEST="$U;connect|127.0.0.1:2224:jumper:jump456:sftp;presets;tab|0;presets;nav|left|$X/up;select|left|lf.txt;xfer|left;waitidle;tab|1;presets;nav|right|/tmp;mkdir|right|e2e-pr;nav|right|/tmp/e2e-pr;nav|left|$X/up;select|left|lf.txt;xfer|left;waitidle;print|right;nav|right|/tmp;select|right|e2e-pr;delete|right"
  chk "the user name's rule: selected with its tab, and not left behind in the other one [$(used)]" \
      "[ \"\$(used)\" = 'UpperJumper Default UpperJumper ' ] && ghas \"'UpperJumper' was automatically selected\" && ghas 'Username: jump\*' && ghas 'Returned back to default transfer settings'"
  chk "and that is how the files are transferred" "cmp -s $X/up/lf.txt $H/lf.txt && ls $H | grep -qx lf.txt && ghas ' LF.TXT'"
  gui $AC WINSCP_UITEST="$U;select|left|bom2.txt;xfer|left;waitidle;nav|right|/config/e2e-pr/text;presets;select|left|lf.txt;xfer|left;waitidle;nav|right|/config/e2e-pr/text/deep;presets;nav|right|/config/e2e-pr;presets;nav|left|$X/up/tree/sub;presets"
  chk "the remote directory's rule (with its subdirectories), then the local directory's [$(used)]" \
      "cmp -s $X/up/bom2.txt $H/bom2.txt && cmp -s $X/crlf $H/text/lf.txt && [ \"\$(used)\" = 'TextDir TextDir Default LocalDir ' ]"
  gui $AC WINSCP_UITEST="$U;preset|Plain;nav|right|/config/e2e-pr/text;presets;preset|Default;nav|right|/config/e2e-pr/text/deep;presets;nav|right|/config/e2e-pr;presets"
  chk "as in WinSCP: one chosen by hand stays while the same rule applies; after it, the one chosen before it [$(used)]" "[ \"\$(used)\" = 'TextDir Default Plain ' ]"
  gui $AC WINSCP_DIALOG_SET="preferences.presetList=3;preferences.presetRemove=1" WINSCP_DIALOG_ACCEPT=preferences WINSCP_UITEST="$U/text;presets;configurepresets;presets"
  chk "the preset in use is removed: Default [$(used)]" "[ \"\$(used)\" = 'TextDir Default ' ] && ! grep -a 'current=<Default>' $GO | grep -q TextDir"
  fi

  if part queued; then
  echo "== presets: queued transfers keep theirs"
  sclean; prclean
  gui $AC WINSCP_UITEST="$U;queue|process;preset|Text;select|left|lf.txt;xfer|left;preset|Binary;select|left|bom2.txt;xfer|left;preset|Default;setxfer|case=upper;wait|500;queueprint;queue|process;waitidle;setxfer|defaults=1"
  chk "waiting in the queue: a preset chosen, or the default changed, meanwhile is not for them" \
      "ghas 'queuelist\] lf.txt=queued , bom2.txt=queued' && cmp -s $X/crlf $H/lf.txt && cmp -s $X/up/bom2.txt $H/bom2.txt && [ \"\$(ls $H | tr '\n' ' ')\" = 'bom2.txt lf.txt ' ]"
  fi

  if part transfer; then
  echo "== presets: for one transfer"
  sclean; prclean
  gui $AC WINSCP_DIALOG_SHOTS=$SH WINSCP_DIALOG_SET="copy.preset:Text=1" WINSCP_DIALOG_ACCEPT=copy WINSCP_UITEST="$U;select|left|lf.txt;copy|left;waitidle;presets;select|left|bom2.txt;xfer|left;waitidle"
  chk "a preset chosen in the Upload dialog is for that upload only" "cmp -s $X/crlf $H/lf.txt && ghas 'presets\] current=<Default> .*settings=<Transfer type: Binary>' && cmp -s $X/up/bom2.txt $H/bom2.txt"
  prclean; gui $AC WINSCP_DIALOG_SET="copy.transferSettings=1;transfersettings.caseUpper=1;transfersettings.setRights=1;transfersettings.rights=600" WINSCP_DIALOG_ACCEPT=copy,transfersettings WINSCP_UITEST="$U;select|left|lf.txt;copy|left;waitidle;presets"
  chk "Transfer settings... there: also" "ls $H | grep -qx LF.TXT && [ \"\$(perm $H/LF.TXT)\" = 600 ] && ghas 'settings=<Transfer type: Binary>'"
  prclean; gui $AC WINSCP_DIALOG_SET="copy.transferSettings=1;transfersettings.caseUpper=1" WINSCP_DIALOG_ACCEPT=copy WINSCP_UITEST="$U;select|left|lf.txt;copy|left;waitidle"
  chk "cancelled there: as before" "ls $H | grep -qx lf.txt"
  prclean; gui $AC WINSCP_DIALOG_SET="copy.preset:Text=1;copy.setDefault=1" WINSCP_UITEST="$U;select|left|lf.txt;copy|left;presets"
  chk "a cancelled dialog changes no default" "ghas 'settings=<Transfer type: Binary>' && [ ! -e $H/lf.txt ]"
  gui $AC WINSCP_DIALOG_SET="copy.preset:Text=1;copy.setDefault=1" WINSCP_DIALOG_ACCEPT=copy WINSCP_UITEST="$U;select|left|lf.txt;copy|left;waitidle"; gui WINSCP_UITEST=presets
  chk "Set as Default: from then on" "cmp -s $X/crlf $H/lf.txt && ghas 'current=<Default> .*settings=<Transfer type: Text>'"
  sclean; gui $AC WINSCP_DIALOG_SET="copy.preset:Text=1;copy.savePreset=1;transferpreset.description=Mine" WINSCP_DIALOG_ACCEPT=transferpreset WINSCP_UITEST="$U;select|left|lf.txt;copy|left;presets;preset|Mine;presets"
  chk "Save as Preset: there at once, with those settings" "ghas 'Exclude directories , Mine , Configure' && ghas 'current=<Mine> .*settings=<Transfer type: Text>'"
  sclean; prclean; touch -t 202506070809 "$X/up/lf.txt"; cp -p "$X/up/lf.txt" "$X/sy/"
  gui $AC WINSCP_DIALOG_SET="synchronize.preset:Text=1;synchronize.remote=1" WINSCP_DIALOG_ACCEPT=synchronize,checklist WINSCP_UITEST="setxfer|time=0;nav|left|$X/sy;nav|right|/config/e2e-pr;sync|left;presets;setxfer|defaults=1"
  chk "Synchronize: a preset for this one only" "cmp -s $X/crlf $H/lf.txt && ghas 'settings=<Transfer type: Binary; Do not preserve timestamp'"
  prclean; gui $AC WINSCP_DIALOG_SET="synchronize.remote=1" WINSCP_DIALOG_ACCEPT=synchronize,checklist WINSCP_UITEST="setxfer|time=0|newer=1;nav|left|$X/sy;nav|right|/config/e2e-pr;sync|left;sync|left;setxfer|defaults=1"
  chk "Synchronize by time keeps the time whatever the settings say (WinSCP): the second one finds nothing" "[ \"\$(mt $H/lf.txt)\" = \"\$(mt $X/sy/lf.txt)\" ] && ghas 'already synchronized'"
  prclean; gui $AC WINSCP_KEEP_MS=4000 WINSCP_DIALOG_SET="keepuptodate.initial=1;keepuptodate.preset:Text=1" WINSCP_UITEST="nav|left|$X/sy;nav|right|/config/e2e-pr;keepuptodate;presets"
  chk "Keep remote directory up to date: also" "cmp -s $X/crlf $H/lf.txt && ghas 'settings=<Transfer type: Binary>'"
  if [ "${E2E_HAVE_KBDINT:-0}" = 1 ]; then
    gui WINSCP_AUTOCONNECT=127.0.0.1:2231:twofa:pw-secret:sftp "WINSCP_PROMPT_ANSWERS=pw-secret|246810" WINSCP_DIALOG_SET="copy.transferSettings=1;transfersettings.caseUpper=1" WINSCP_DIALOG_ACCEPT=copy,transfersettings \
        WINSCP_UITEST="nav|left|$X/2fa;select|right|hello.txt;copy|right;waitidle"
    chk "a session without a queue (one-time code): also" "ls $X/2fa | grep -qx HELLO.TXT"
    # a move there used to delete also what the mask had left out: gone from both sides
    KR="${DATA:?}/kbroot/e2e-pr"; rm -rf "${KR:?}"; mkdir -p "$KR/there" "$X/mv/dir"; chmod -R 777 "$KR"; for x in mv mv/dir; do echo keep > "$X/$x/k.tmp"; echo go > "$X/$x/g.txt"; done
    TF="WINSCP_AUTOCONNECT=127.0.0.1:2231:twofa:pw-secret:sftp"; tree() { (cd "$1" && find . -type f | sort | tr '\n' ' '); }
    gui $TF "WINSCP_PROMPT_ANSWERS=pw-secret|246810" WINSCP_DIALOG_ACCEPT=copy WINSCP_UITEST="setxfer|mask=^ *.tmp;nav|left|$X/mv;nav|right|/e2e-pr/there;selectall|left;move|left;waitidle;setxfer|defaults=1"
    chk "moving there: what the mask leaves out stays where it is" "[ \"\$(tree $X/mv)\" = './dir/k.tmp ./k.tmp ' ] && [ \"\$(tree $KR/there)\" = './dir/g.txt ./g.txt ' ]"
    for x in there there/dir; do echo keep > "$KR/$x/k.tmp"; done; mkdir -p "$X/mv2"
    gui $TF "WINSCP_PROMPT_ANSWERS=pw-secret|246810" WINSCP_DIALOG_ACCEPT=copy WINSCP_UITEST="setxfer|mask=^ *.tmp;nav|left|$X/mv2;nav|right|/e2e-pr/there;selectall|right;move|right;waitidle;setxfer|defaults=1"
    chk "...and back" "[ \"\$(tree $KR/there)\" = './dir/k.tmp ./k.tmp ' ] && [ \"\$(tree $X/mv2)\" = './dir/g.txt ./g.txt ' ]"
    rm -rf "${KR:?}"
  else skip "one-time code (asyncssh)"; fi
  fi

  if part moving; then
  echo "== presets: moving - what the settings leave out is never deleted"
  # both sides are looked at after each one: source and target hold files of the same name with different contents
  sfile prefs/confirmOverwrite=false
  contents() { (cd "$1" && find . -mindepth 1 | sort | while read -r f; do if [ -d "$f" ]; then printf '%s/ ' "$f"; else printf '%s=%s ' "$f" "$(cat "$f")"; fi; done); }
  # everything that was at the source is still there, or has arrived
  nothinglost() { local f; for f in old.txt new.txt .hid d/old.txt d/new.txt d/.hid; do grep -qs "^src-$f\$" "$1/$f" "$2/$f" || { echo "        | lost: $f"; return 1; }; done
                  for f in emp d/emp; do [ -d "$1/$f" ] || [ -d "$2/$f" ] || { echo "        | lost: $f/"; return 1; }; done; }
  KR="${DATA:?}/kbroot/e2e-pr"
  for e in "sftp|127.0.0.1:2223:winscp:winscp123:sftp|/config/e2e-pr|$H" "scp|127.0.0.1:2223:winscp:winscp123:scp|/config/e2e-pr|$H" "no queue|127.0.0.1:2231:twofa:pw-secret:sftp|/e2e-pr|$KR"; do
    IFS='|' read -r name ac r h <<< "$e"
    [ "$name" != "no queue" ] || [ "${E2E_HAVE_KBDINT:-0}" = 1 ] || { skip "without a queue (asyncssh)"; continue; }
    for dir in up down; do for c in newer hidden empty; do
      LS="$X/left"; rm -rf "${LS:?}" "${h:?}/mv"; mkdir -p "$LS" "$h/mv"
      if [ $dir = up ]; then S="$LS"; T="$h/mv"; from=left; else S="$h/mv"; T="$LS"; from=right; fi
      mkdir -p "$S/d/emp" "$S/emp" "$T/d"
      for f in old.txt new.txt .hid d/old.txt d/new.txt d/.hid; do echo "src-$f" > "$S/$f"; done
      for f in old.txt d/old.txt; do echo target > "$T/$f"; touch -t 202001010101 "$S/$f"; done
      # (only the newer file of the same name is in the way of "newer"; the others would be overwritten)
      [ $c = newer ] || rm -f "$T/old.txt" "$T/d/old.txt"
      chmod -R 777 "$h/mv"
      # What is made or deleted on this side of the mount is seen by the server a moment later (Docker on macOS): a target file
      # deleted just now is still "there" for it, and cannot be replaced ("Error deleting file").
      settle
      case $c in newer) set='newer=1';; hidden) set='hidden=exclude';; empty) set='emptydirs=exclude';; esac
      gui WINSCP_AUTOCONNECT=$ac "WINSCP_PROMPT_ANSWERS=pw-secret|246810" WINSCP_DIALOG_ACCEPT=copy WINSCP_UITEST="setxfer|$set;nav|left|$LS;nav|right|$r/mv;selectall|$from;move|$from;waitidle;queueprint;refresh|$from;print|$from;setxfer|defaults=1"
      case $c in newer) one=old.txt;; hidden) one=.hid;; empty) one=emp;; esac
      case "$name$dir$c" in scpupnewer|scpdownempty)   # SCP cannot tell: as in WinSCP, all is transferred
        chk "$name, $dir, $c: nothing is lost" "nothinglost $S $T"; continue;; esac
      chk "$name, $dir, $c: what is left out stays where it is, also in a folder; nothing is lost [$(contents "$S")| $(contents "$T")]" \
          "nothinglost $S $T && [ -e $S/$one ] && [ ! -e $S/new.txt ] && { [ $c = newer ] || [ ! -e $T/$one ]; } && { [ $c != newer ] || { [ \"\$(cat $T/old.txt)\" = target ] && [ \"\$(cat $T/d/old.txt)\" = target ]; }; } && [ -e $S/d/$one ]"
      chk "$name, $dir, $c: ...and is shown as skipped, and still selected" "grep -aEq 'queuelist\].* $one=skipped: ' $GO && grep -aEq '(^| )d=skipped: all or some' $GO && grep -aq 'queuelist\] .*new.txt=done' $GO && marked $from | tr ',' '\n' | sed 's,/\$,,' | grep -qx -- '$one'"
    done; done
  done
  gui $AC WINSCP_DIALOG_ACCEPT=copy WINSCP_UITEST="setxfer|mask=*.nothing;$U;select|left|lf.txt;copy|left;waitidle;queueprint;mainstatus;print|left;setxfer|defaults=1"
  chk "a copy that leaves the file out: also shown as skipped" "ghas 'lf.txt=skipped: left out by the transfer settings' && ghas '^  \* lf.txt'"
  rm -rf "${KR:?}"
  fi

  if part preferences; then
  echo "== presets: Preferences"
  sclean; AD="preferences.presetAdd=1;transferpreset.description"; PT="WINSCP_DIALOG_ACCEPT=preferences,transferpreset"; PU="configurepresets;presets"
  gui WINSCP_DIALOG_SHOTS=$SH WINSCP_DIALOG_SET="$AD=&text" $PT WINSCP_UITEST="$PU"; chk "a name twice (no matter the case) is refused" "ghas \"with description '&text' already exists\""
  chk "both dialogs render" "[ -s $SH/preferences.png ] && [ -s $SH/transferpreset.png ]"
  gui WINSCP_DIALOG_SET="$AD=a/b" $PT WINSCP_UITEST="$PU"; chk "a name with / is refused" "ghas 'Name cannot contain' && ! ghas 'menu=.*a/b'"
  gui WINSCP_DIALOG_SET="$AD=Mine;transferpreset.hasRule=1" $PT WINSCP_UITEST="$PU"; chk "a rule without a mask is refused" "ghas 'not specified any autoselection rule mask' && ! ghas 'menu=.*Mine'"
  gui WINSCP_DIALOG_SET="$AD=Mine;transferpreset.fileMask=*>12zz" $PT WINSCP_UITEST="$PU"; chk "a mask that is not valid is refused" "ghas 'file mask is not valid' && ! ghas 'menu=.*Mine'"
  gui WINSCP_DIALOG_SET="$AD=Mine" WINSCP_DIALOG_ACCEPT=transferpreset WINSCP_UITEST="$PU"; chk "Preferences cancelled: nothing is kept" "ghas 'menu=' && ! ghas 'menu=.*Mine'"
  gui WINSCP_DIALOG_SET="preferences.presetList=2;$AD=Mine;transferpreset.hasRule=1;transferpreset.ruleHost=*.example.com" $PT WINSCP_UITEST="configurepresets"; gui WINSCP_UITEST=presets
  chk "Add: before the selected one, with its rule" "ghas 'Default , Text , Mine , Binary' && ghas 'rules=Mine(Hostname: \*.example.com)'"
  gui WINSCP_DIALOG_SET="preferences.presetList=3;preferences.presetUp=1;preferences.presetDown=1;preferences.presetList=1;preferences.presetDown=1" WINSCP_DIALOG_ACCEPT=preferences WINSCP_UITEST="configurepresets"; gui WINSCP_UITEST=presets
  chk "Up and Down" "ghas 'Default , Mine , Text , Binary , New and'"
  gui WINSCP_DIALOG_SET="preferences.presetList=1;preferences.presetDuplicate=1;transferpreset.description=Second" $PT WINSCP_UITEST="configurepresets"
  gui WINSCP_DIALOG_SET="preferences.presetList=1;preferences.presetRemove=1;preferences.presetEdit=1;transferpreset.caseUpper=1" $PT WINSCP_UITEST="configurepresets"; gui WINSCP_UITEST="preset|Text;presets"
  chk "Duplicate goes to the end with its rule; Remove; Edit" "ghas 'menu=Default , \*Text , Binary , New and updated files only , Exclude directories , Second , Configure rules=Second(Hostname: \*.example.com)' && ghas 'settings=<Transfer type: Text; Filename modification: Upper case>'"
  gui WINSCP_DIALOG_SET="preferences.presetEdit=1;transfersettings.modeAuto=1;transfersettings.speed=77;preferences.resumeOff=1" WINSCP_DIALOG_ACCEPT=preferences,transfersettings WINSCP_UITEST="configurepresets"; gui WINSCP_UITEST=presets
  chk "Edit on Default; resuming is set in Endurance" "ghas 'settings=<Transfer type: Automatic; Transfer speed limit: 77 KB/s>' && sdump | grep -Eq 'resume\"* *= *\"*2'"
  fi

  if part settings7; then
  echo "== presets: settings files"
  prclean; sfile transfer/mode=1 transfer/speedLimitKB=400 "transfer/fileMask=| *.tmp" transfer/setRights=true transfer/rights=640 transfer/preserveTime=true transfer/resume=1 transfer/resumeThresholdKB=100
  gui $AC WINSCP_UITEST="presets;$U;select|left|lf.txt;xfer|left;waitidle"
  chk "of an older version: its settings are the Default preset, files go as before" \
      "ghas 'current=<Default> .*menu=\*Default , Text , .*settings=<Transfer type: Text; Set permissions: rw-r-----, Add X to directories; File mask: | \*.tmp; Transfer speed limit: 400 KB/s>' && cmp -s $X/crlf $H/lf.txt && [ \"\$(perm $H/lf.txt)\" = 640 ] && ! ghas 'dialog\] Transfer settings'"
  prclean; sfile transfer/mode=7 transfer/fileNameCase=1
  gui $AC WINSCP_UITEST="presets;$U;select|left|lf.txt;xfer|left;waitidle"
  chk "a value that is not known: said, and defaults for all of it - binary, not the nearest mode" "ghas 'dialog\] Transfer settings: The default transfer settings cannot be read' && ghas 'settings=<Transfer type: Binary>' && cmp -s $X/up/lf.txt $H/lf.txt"
  gui WINSCP_UITEST="presets"; chk "...said again at the next start, the file is left as it was" "ghas 'cannot be read' && sdump | grep -Eq 'mode\"* *= *\"*7'"
  gui WINSCP_UITEST="setxfer|speed=9"; gui WINSCP_UITEST="presets"
  chk "...until they are saved; what was there is kept aside" "! ghas 'cannot be read' && ghas 'speed limit: 9 KB' && sdump | grep -q 'transferUnreadable'"
  sfile transfer/version=2 transfer/mode=1; gui WINSCP_UITEST="presets"; chk "default settings of a newer version" "ghas 'saved by a newer version' && ghas 'settings=<Transfer type: Binary>'"
  sfile transferPresets/version=99 transferPresets/count=1 transferPresets/0/name=Future transferPresets/0/mode=1; gui WINSCP_UITEST="presets"
  chk "presets of a newer version: said, the predefined ones" "ghas 'presets cannot be read' && ghas 'saved by a newer version' && ghas 'Default , Text , Binary' && ! ghas 'menu=.*Future'"
  sfile transferPresets/version=1 transferPresets/count=many transferPresets/0/name=X transferPresets/0/mode=1; gui WINSCP_UITEST="presets"; chk "a damaged list: also" "ghas 'presets cannot be read' && ghas 'Default , Text , Binary'"
  sfile transferPresets/version=1 transferPresets/count=5 transferPresets/0/name=Good transferPresets/0/mode=1 transferPresets/1/name=BadMode transferPresets/1/mode=9 \
    transferPresets/2/name=BadRule transferPresets/2/mode=0 transferPresets/2/hasRule=true "transferPresets/2/ruleHost=*>12zz" transferPresets/3/name=good transferPresets/3/mode=0
  gui WINSCP_UITEST="presets"
  chk "damaged presets in a good list: each is named and left out, the others work" "ghas 'BadMode. cannot be read' && ghas 'BadRule. cannot be read' && ghas 'good. cannot be read' && ghas '#5. cannot be read' && ghas 'menu=\*Default , Good , Configure rules= '"
  if [ "$(uname)" != Darwin ]; then
    mkdir -p "$(dirname "$CONF")"; printf '[transfer]\nmode=1\n\001\002 no line of a settings file\n[transferPresets\ncount=2\n' > "$CONF"; gui WINSCP_UITEST="presets"
    chk "a settings file that is no settings file: said, no half of it is used, and it is kept" "ghas 'is damaged' && ghas 'settings=<Transfer type: Binary>' && grep -q 'no line of a settings file' '$CONF.damaged' && [ \$(stat -c %a '$CONF.damaged') = 600 ]"; rm -f "$CONF.damaged"
  fi
  sclean; prclean; unset QT_QPA_PLATFORM WINSCP_NO_AUTOLOGIN
  fi
fi

#==============================================================================================
if want commands; then
  # parts: columns sorting selection search directories edit edit-link names mask generate generate-code generate-files queue bookmarks
  GO="$W/gui.out"; SH="$W/shots"; export QT_QPA_PLATFORM=offscreen WINSCP_NO_AUTOLOGIN=1
  gui() { tmo 120 env "$@" "$APP" > "$GO" 2>&1; RC=$?; cp "$GO" "$OUT"; }
  ghas() { grep -aq -- "$1" "$GO"; }
  marked() { awk -v side="$1" '$0 ~ "panel " side {p=1; next} /^\[panel/{p=0} p && /^  \*/{print $2}' "$GO" | tr '\n' ','; }
  names() { awk -v side="$1" '$0 ~ "panel " side {p=1; next} /^\[/{p=0} p { if ($1 == "*") print $2; else print $1 }' "$GO" | tr '\n' ','; }
  heads() { grep -aA1 "^\[columns $1\]" "$GO" | sed -n 's/^  //p' | tr '\n' ';'; }
  sclean() { if [ "$(uname)" = Darwin ]; then defaults delete "${DOM:?}" >/dev/null 2>&1; else rm -f "${HOME:?}/.config/${ORG:?}/WinSCP.conf"; fi; true; }
  X="${W:?}/cmd"; H="${DATA:?}/sshhome/e2e-cmd"; R=/config/e2e-cmd; AC="WINSCP_AUTOCONNECT=127.0.0.1:2223:winscp:winscp123:sftp"
  cclean() { rm -rf "${X:?}" "${H:?}"; mkdir -p "$X" "$H"; chmod 777 "$H"; }
  sclean; cclean

  L="go|left|$X"; N="$L;go|right|$R"
  mkdir "$X/dir.zip"; echo 1 > "$X/a.zip"; echo 22 > "$X/B.txt"; echo 333 > "$X/c.zip"; echo 4444 > "$X/noext"; echo 5 > "$X/d.ZIP"; ln -s a.zip "$X/lnk"; chmod 640 "$X/B.txt"
  touch -t 202001010101 "$X/c.zip"; touch -t 202401010101 "$X/a.zip"; touch -t 202201010101 "$X/noext"
  echo r > "$H/r.txt"; echo s > "$H/s.tar.gz"; ln -s r.txt "$H/rl"
  if part columns; then
  echo "== commands: columns"
  gui $AC WINSCP_UITEST="$N;columnset|left|ext|1;columnset|left|rights|1;columnset|left|type|0;columnset|right|link|1;columnset|right|owner|0;columns|left;columns|right"
  chk "columns shown and hidden, each side its own; a new one stands where WinSCP has it" "[ \"\$(heads left)\" = 'Name | Ext | Size | Date modified | Rights;' ] && [ \"\$(heads right)\" = 'Name | Size | Date modified | Rights | Group | Link target;' ]"
  chk "extension, link target and local permissions" "ghas '^  B.txt | .txt | .* | rw-r-----\$' && ghas '^  noext |  | ' && ghas '^  dir.zip |  | ' && ghas '^  rl | .* | r.txt\$' && ghas '^  r.txt | .* | \$'"
  gui $AC WINSCP_UITEST="$N;columns|left;columns|right;columnmove|left|1|3;columnset|left|type|1;columns|left"
  chk "...remembered by the next start" "heads left | grep -q '^Name | Ext | Size | Date modified | Rights;' && [ \"\$(heads right)\" = 'Name | Size | Date modified | Rights | Group | Link target;' ]"
  gui WINSCP_UITEST="$L;columns|left;columnwidth|left|name|60;columnauto|left;columnwidth|left|name;columnwidth|left|name|333;go|right|$X|local;columns|right"
  chk "...and so is a column dragged to another place; two local panels have their own" "[ \"\$(heads left)\" = 'Name | Size | Type | Date modified | Ext | Rights;' ] && [ \"\$(heads right)\" = 'Name | Size | Type | Date modified;' ]"
  chk "Size Automatically: as wide as the names need" "[ \$(sed -n 's/^.columnwidth left. name=//p' $GO | sed -n 2p) -gt 60 ] && [ \$(sed -n 's/^.columnwidth left. name=//p' $GO | sed -n 2p) -lt 200 ]"
  gui WINSCP_UITEST="$L;columnwidth|left|name;sortby|left|size;menu|Local|Columns|Reset Layout;columns|left;columnwidth|left|name;print|left"
  chk "Reset Layout: columns, widths and sorting" "[ \"\$(heads left)\" = 'Name | Size | Type | Date modified;' ] && [ \"\$(sed -n 's/^.columnwidth left. name=//p' $GO | tr '\n' ' ')\" = '333 180 ' ] && [ \"\$(names left | cut -d, -f2)\" = a.zip ]"
  gui WINSCP_UITEST="$L;select|left|a.zip, noext;columnset|left|size|0;columnset|left|type|0;columnset|left|changed|0;columnset|left|name|0;columns|left;print|left;headermenu|left|0"
  chk "the last column stays; what is selected stays selected" "[ \"\$(heads left)\" = 'Name;' ] && [ \"\$(marked left)\" = 'a.zip,noext,' ] && ghas 'headermenu\] \*Sort Ascending, Sort Descending, By Extension, -Hide Column, Columns(\*Name, Extension, Size, '"
  sclean
  fi

  if part sorting; then
  echo "== commands: sorting"
  gui WINSCP_UITEST="$L;sortby|left|size;print|left"; chk "By Size: the largest first, as in WinSCP" "[ \"\$(names left)\" = 'dir.zip/,noext,c.zip,B.txt,lnk,d.ZIP,a.zip,' ]"
  gui WINSCP_UITEST="$L;print|left;menu|Local|Sort"; chk "the order is remembered by the next start" "[ \"\$(names left)\" = 'dir.zip/,noext,c.zip,B.txt,lnk,d.ZIP,a.zip,' ]"
  gui WINSCP_UITEST="menu|Local|Sort|By Extension;$L;print|left;menu|Local"; chk "By Extension, a column that is not shown" "[ \"\$(names left)\" = 'dir.zip/,lnk,noext,B.txt,a.zip,c.zip,d.ZIP,' ] && ghas 'Sort(\*Ascending, By Name, \*By Extension, By Size, By Type, By Date modified, By Permissions)'"
  gui WINSCP_UITEST="menu|Local|Sort|By Date modified;$L;select|left|c.zip;menu|Local|Sort|Ascending;print|left"
  chk "By Date modified: the newest first; Ascending turns it round, the selection stays" "[ \"\$(names left | cut -d, -f1-4)\" = 'dir.zip/,c.zip,noext,a.zip' ] && [ \"\$(marked left)\" = 'c.zip,' ]"
  gui $AC WINSCP_UITEST="$N;menu|Remote|Sort|By Owner;menu|Remote;print|right"; chk "the remote panel has its own" "ghas 'By Permissions, \*By Owner, By Group), Columns('"
  sclean
  Y="$X/num"; mkdir -p "$Y/d10" "$Y/d9" "$H/n10" "$H/n9"; for f in p10 p9 P1; do echo $f > "$Y/$f"; echo $f > "$H/$f"; done; touch -t 202001010101 "$Y/d9" "$Y/p9"; touch -t 202101010101 "$Y/d10" "$Y/p10"
  gui $AC WINSCP_UITEST="go|left|$Y;go|right|$R;print|left;print|right"
  chk "numbers in names by their value, on both sides" "[ \"\$(names left)\" = 'd9/,d10/,P1,p9,p10,' ] && names right | grep -q '^n9/,n10/,P1,p9,p10,'"
  gui WINSCP_DIALOG_SET="preferences.naturalOrder=0;preferences.dirsByName=1" WINSCP_DIALOG_ACCEPT=preferences WINSCP_UITEST="go|left|$Y;prefs;print|left"
  chk "...or digit by digit, at once" "[ \"\$(names left)\" = 'd10/,d9/,P1,p10,p9,' ]"
  gui WINSCP_UITEST="go|left|$Y;sortby|left|changed;print|left"; chk "remembered; directories always by name, whatever the files are sorted by" "[ \"\$(names left)\" = 'd9/,d10/,P1,p10,p9,' ]"
  sclean; rm -rf "${Y:?}"
  fi

  if part selection; then
  echo "== commands: selection"
  gui WINSCP_UITEST="$L;focus|left|c.zip;menu|Mark;menu|Mark|Select Files with Same Extension;print|left;menu|Mark|Unselect Files with Same Extension;status|left;focus|left|noext;sameext|left|1;print|left;focus|left|dir.zip;menu|Mark|Select Files with Same Extension"
  chk "files with the same extension: no matter the case, never directories" "[ \"\$(marked left)\" = 'a.zip,c.zip,d.ZIP,lnk,noext,' ] && ghas 'status left\] 0 B of .* in 0 of 7' && ghas '\[menu\] Mark > Select Files with Same Extension disabled'"
  chk "Restore Selection has nothing to restore yet" "ghas 'menu Mark\] .*-Restore Selection, Select Files with Same Extension'"
  gui $AC WINSCP_UITEST="$N;select|left|a.zip, B.txt;xfer|left;waitidle;print|left;menu|Mark|Restore Selection;menu|Local|Refresh;menu|Mark|Clear Selection;activate|left;menu|Mark|Restore Selection;print|left"
  chk "after an upload nothing is selected; Restore Selection brings it back" "[ \"\$(marked left)\" = 'a.zip,B.txt,' ] && [ -f $H/a.zip ]"
  gui WINSCP_MESSAGE_OK=1 WINSCP_UITEST="$L;select|left|a.zip, noext;activate|left;select|left|noext;delete|left;menu|Mark|Restore Selection;status|left;go|left|$X/dir.zip;go|left|$X;menu|Mark|Restore Selection"
  chk "what is gone is not selected; another directory forgets it" "[ ! -e $X/noext ] && ghas 'Mark > Restore Selection chosen' && ghas ' in 0 of 6' && ghas 'Mark > Restore Selection disabled'"
  fi

  if part search; then
  echo "== commands: search by typing"
  touch "$X/alpha1" "$X/alpha2" "$X/Alpine" "$X/beta"
  gui WINSCP_UITEST="$L;keys|left|al;keys|left|p;keys|left|<tab>;keys|left|<tab>;keys|left|<tab>;keys|left|<backtab>;keys|left|x;keys|left|<back><back><back>;keys|left|b;keys|left|<esc>;keys|left|c;whichpanel"
  FO="$(sed -n 's/^.keys. focused=<\([^>]*\)>.*/\1/p' "$GO" | tr '\n' ' ')"
  chk "goes to the next name that begins so, Tab to the next one, round the end [$FO]" "[ \"\$FO\" = 'alpha1 alpha1 alpha2 Alpine alpha1 Alpine Alpine Alpine B.txt B.txt c.zip ' ]"
  chk "the status line says it, as in WinSCP; Escape ends it" "ghas 'status=<Search: al (press Tab for next)>' && ghas 'focused=<Alpine> status=<Search: alp (press Tab for next)>' && ghas 'focused=<B.txt> status=<Search: b (press Tab for next)>' && ghas 'focused=<B.txt> status=<>' && ghas 'focused=<c.zip> status=<Search: c>' && ghas 'keyboard=left'"
  gui WINSCP_UITEST="$L;keys|left|A;keys|left|<esc>B;keys|left|<esc>bz;keys|left|<down>"
  chk "a capital is meant; what is not there changes nothing; moving ends it" "ghas 'focused=<Alpine> status=<Search: A>' && ghas 'focused=<B.txt> status=<Search: B>' && ghas 'focused=<B.txt> status=<Search: b (press' && [ \"\$(tail -1 $GO | grep -c 'status=<>\$')\" -le 1 ] && grep -a '^.keys' $GO | tail -1 | grep -q 'status=<>'"
  fi

  if part directories; then
  echo "== commands: directories, caches"
  mkdir -p "$X/other"
  gui WINSCP_UITEST="go|left|$X/other;go|right|$X|local;menu|Remote|Go To|Path from Other Panel;print|right;menu|Local|Go To|Path from Other Panel;menu|Local|Go To|Explore Directory;menu|Remote|Go To|Explore Directory;activate|left;menu|Local|Copy Path to Clipboard;clipboard"
  chk "Path from Other Panel; Explore Directory; Copy Path" "ghas '^.panel right. $X/other\$' && ghas 'Local > Go To > Path from Other Panel disabled' && [ \$(grep -ac '^.explore. $X/other\$' $GO) = 2 ] && ghas '^.clipboard. <$X/other>\$'"
  gui $AC WINSCP_UITEST="$N;menu|Remote;menu|Commands;placemenu|right"
  chk "with a session: no path of the other side; nothing to clear in Clear Caches, as directories are always read again" "ghas 'menu Remote. Go To(Open Directory/Bookmark, -Explore Directory, .*-Path from Other Panel' && ghas 'menu Commands. .*-Clear Caches, Quit' && ghas 'placemenu. Go To(.*), Refresh, .*New(File, Directory, Link)'"
  fi

  if part edit; then
  echo "== commands: Edit With"
  sclean; cclean; printf 'one\n' > "$X/e.txt"; printf 'one\n' > "$H/e.txt"; chmod 666 "$H/e.txt"
  printf '#!/bin/sh\necho edited-by-%s >> "$2"\n' '$1' > "$X/ed.sh"; chmod 755 "$X/ed.sh"; ES="WINSCP_DIALOG_SHOTS=$SH WINSCP_DIALOG_ACCEPT=editwith"
  gui $ES "WINSCP_DIALOG_SET=editwith.command=$X/ed.sh once" WINSCP_UITEST="$L;focus|left|e.txt;menu|Files|Edit With|Edit With;menu|Files;editors"
  until_true 20 "grep -q edited-by $X/e.txt"      # (an editor is a program of its own: this one has ended soon, but not at once)
  chk "Edit With...: another editor for this one time" "[ \"\$(cat $X/e.txt | tr '\n' ' ')\" = 'one edited-by-once ' ] && ghas 'Edit With(Internal editor, Edit With, Configure)' && [ \$(grep -c '^.editors.' $GO) = 1 ] && [ -s $SH/editwith.png ]"
  gui $AC $ES "WINSCP_DIALOG_SET=editwith.command=$X/ed.sh kept;editwith.remember=1" WINSCP_UITEST="$N;focus|right|e.txt;menu|Files|Edit With|Edit With;wait|2500;waitidle;menu|Files;editors"
  chk "...remembered: behind the others, in the menu; a remote file goes back when it is saved" "[ \"\$(cat $H/e.txt | tr '\n' ' ')\" = 'one edited-by-kept ' ] && ghas 'Edit With(Internal editor, $X/ed.sh kept, Edit With, Configure)' && grep -a '^.editors.' $GO | tail -1 | grep -q 'ed.sh kept'"
  gui WINSCP_DIALOG_ACCEPT=editwith WINSCP_UITEST="$L;focus|left|e.txt;menu|Files|Edit With|Edit With"; chk "without a command: refused" "ghas \"Enter the external editor's command\""
  gui WINSCP_UITEST="$L;focus|left|e.txt;menu|Files|Edit With|Internal editor;editinfo"; chk "Internal editor, whatever the list says" "ghas '^.editor. .*lines\|^.editor. [^n]'"
  sclean
  fi

  if part edit-link; then
  echo "== commands: Edit Link"
  XR="${DATA:?}/kbroot"
  for P in sftp scp; do
    cclean; echo a > "$H/a.txt"; mkdir "$H/dir"; echo in > "$H/dir/in.txt"; ln -s a.txt "$H/lnk"; ln -s dir "$H/dl"; chmod 777 "$H/dir"
    PC="WINSCP_AUTOCONNECT=127.0.0.1:2223:winscp:winscp123:$P WINSCP_AC_UTF8=on"; EL="WINSCP_DIALOG_ACCEPT=editlink WINSCP_DIALOG_SET=editlink.target"
    gui $PC WINSCP_DIALOG_SHOTS=$SH $EL="dir/in.txt" WINSCP_UITEST="$N;focus|right|lnk;menu|Files|Edit Link;print|right;focus|right|a.txt;menu|Files"
    chk "$P: a link points somewhere else; nothing is left behind" "[ \"\$(readlink $H/lnk)\" = dir/in.txt ] && [ \"\$(ls -A $H | tr '\n' ' ')\" = 'a.txt dir dl lnk ' ] && [ \"\$(cat $H/a.txt)\" = a ] && [ -s $SH/editlink.png ] && ghas ' -Edit Link'"
    gui $PC $EL="a b ñ" WINSCP_UITEST="$N;focus|right|dl;menu|Files|Edit Link"
    chk "$P: a link to a directory: the link is changed, the directory and what is in it stay (a target that does not exist is fine)" "[ \"\$(readlink $H/dl)\" = 'a b ñ' ] && [ \"\$(cat $H/dir/in.txt)\" = in ] && [ \"\$(ls -A $H/dir)\" = in.txt ]"
    gui $PC $EL= WINSCP_UITEST="$N;focus|right|lnk;menu|Files|Edit Link"; chk "$P: an empty target is refused" "ghas 'what it points to' && [ \"\$(readlink $H/lnk)\" = dir/in.txt ]"
    # the connection breaks at each step: there is always a link to the former or the new target, and the message names it
    for step in 1 2 3 4; do
      rm -f "$H"/.lnk* "$H/lnk"; ln -s a.txt "$H/lnk"; sleep 1
      gui $PC FREESCP_EDITLINK_BREAK=$step WINSCP_QUERY_ANSWER=OK $EL="dir/in.txt" WINSCP_UITEST="endurance|0|0|0|1;$N;focus|right|lnk;menu|Files|Edit Link"
      LS="$(cd "$H" && for f in lnk .lnk*; do [ -L "$f" ] && printf '%s>%s ' "$(echo "$f" | sed 's/-[0-9a-f]*$//')" "$(readlink "$f")"; done)"
      case $step in 1) W1="lnk>a.txt ";; 2) W1="lnk>a.txt .lnk.new>dir/in.txt ";; 3) W1=".lnk.new>dir/in.txt .lnk.old>a.txt ";; 4) W1="lnk>dir/in.txt .lnk.old>a.txt ";; esac
      chk "$P: the connection breaks at step $step: no target is lost, and it is said [$LS]" "[ \"\$LS\" = \"\$W1\" ] && ghas 'dialog. Edit Link' && { [ $step -lt 3 ] || ghas 'is now called'; }"
    done
    rm -f "$H"/.lnk* "$H/lnk"
  done
  cclean; ln -s a "$X/lnk"; mkdir "$X/d"; echo i > "$X/d/i"; ln -s d "$X/dl"
  gui WINSCP_DIALOG_ACCEPT=editlink WINSCP_DIALOG_SET="editlink.target=d/i" WINSCP_UITEST="$L;focus|left|lnk;menu|Files|Edit Link;focus|left|dl;menu|Files|Edit Link"
  chk "local links, also one to a directory" "[ \"\$(readlink $X/lnk)\" = d/i ] && [ \"\$(readlink $X/dl)\" = d/i ] && [ \"\$(ls -A $X | tr '\n' ' ')\" = 'd dl lnk ' ] && [ \"\$(cat $X/d/i)\" = i ]"
  chmod 555 "$X"; gui WINSCP_DIALOG_ACCEPT=editlink WINSCP_DIALOG_SET="editlink.target=x" WINSCP_UITEST="$L;focus|left|lnk;menu|Files|Edit Link"; chmod 755 "$X"
  chk "...in a directory that cannot be written: an error, and the link is as it was" "ghas 'Error changing link' && [ \"\$(readlink $X/lnk)\" = d/i ]"
  fi

  if part names; then
  echo "== commands: names and files on the clipboard"
  cclean; echo 1 > "$X/a.txt"; echo 2 > "$X/b c.txt"; mkdir "$X/dir" "$X/to"; echo 3 > "$X/dir/in.txt"; echo r > "$H/r ñ.txt"; mkdir "$H/rd" "$H/rto"; echo q > "$H/rd/q.txt"; chmod 777 "$H/rd" "$H/rto"
  gui WINSCP_UITEST="$L;select|left|a.txt, b c.txt;menu|Files|File Names|Copy to Clipboard;clipboard;menu|Files|File Names|Copy to Clipboard (Include Paths);clipboard"
  chk "names, with and without their directory, in quotes when there is a blank" "ghas '^.clipboard. <a.txt.n\"b c.txt\">\$' && ghas '^.clipboard. <$X/a.txt.n\"$X/b c.txt\">\$'"
  gui $AC WINSCP_UITEST="$N;select|left|a.txt, dir;activate|left;menu|Files|Copy to Clipboard;clipfiles;activate|right;menu|Files|Paste from Clipboard;waitidle;print|right"
  chk "local files are offered to other applications, and pasted in the remote panel they are uploaded" "ghas '^.clipfiles. <$X/dir , $X/a.txt> ours=0\$' && cmp -s $X/a.txt $H/a.txt && cmp -s $X/dir/in.txt $H/dir/in.txt && [ -f $X/a.txt ] && [ -d $X/dir ]"
  gui WINSCP_UITEST="clipurls|$X/b c.txt|$X/dir;go|left|$X/to;activate|left;menu|Files|Paste from Clipboard;waitidle;clipurls|$X/gone;menu|Files|Paste from Clipboard"
  chk "files copied in Finder are pasted in a local panel; what is gone is said" "cmp -s '$X/b c.txt' '$X/to/b c.txt' && cmp -s $X/dir/in.txt $X/to/dir/in.txt && ghas 'do not exist anymore'"
  gui WINSCP_UITEST="$L;clipurls|$X/a.txt;activate|left;menu|Files|Paste from Clipboard;waitidle;clipurls|$X/dir;go|left|$X/dir;menu|Files|Paste from Clipboard;waitidle;print|left"
  chk "a file is not pasted over itself, a directory not into itself" "[ \"\$(cat $X/a.txt)\" = 1 ] && [ \"\$(grep -c 'source and the target are the same' $GO)\" = 2 ] && [ \"\$(find $X/dir | wc -l | tr -d ' ')\" = 2 ]"
  gui $AC WINSCP_DIALOG_ACCEPT=copy WINSCP_UITEST="$N;activate|right;select|right|r *, rd;menu|Files|Copy to Clipboard;clipfiles;go|right|/config;go|left|$X/to;activate|left;menu|Files;menu|Files|Paste from Clipboard;waitidle;print|left;queueprint"
  chk "remote files pasted in the local panel are downloaded, though the panel shows another directory by then" "ghas 'ours=1' && cmp -s '$H/r ñ.txt' '$X/to/r ñ.txt' && cmp -s $H/rd/q.txt $X/to/rd/q.txt && ghas 'r ñ.txt=done' && ghas 'Copy to Clipboard, Paste from Clipboard'"
  gui $AC WINSCP_UITEST="$N;activate|right;select|right|r *;menu|Files|Copy to Clipboard;go|left|$X/to;activate|left;go|right|/config;menu|Files|Paste from Clipboard;waitidle"
  chk "...the Download dialog cancelled: nothing" "! ghas 'added to the transfer queue' && [ -z \"\$(find $X/to -newer $X/to/rd/q.txt -name 'r*' -type f)\" ]"
  for P in sftp scp; do
    rm -rf "$H/rto"; mkdir "$H/rto"; chmod 777 "$H/rto"; sleep 1
    gui WINSCP_AUTOCONNECT=127.0.0.1:2223:winscp:winscp123:$P WINSCP_AC_UTF8=on WINSCP_DIALOG_ACCEPT=duplicate WINSCP_UITEST="$N;activate|right;select|right|r *;menu|Files|Copy to Clipboard;go|right|$R/rto;menu|Files|Paste from Clipboard;say;print|right;go|right|$R;menu|Files|Paste from Clipboard"
    chk "$P: pasted in another directory of the server: duplicated there; over themselves: an error" "cmp -s '$H/r ñ.txt' '$H/rto/r ñ.txt' && ghas 'say. Duplicated 1 of 1' && ghas 'dialog. Paste: 1 of 1' && [ \"\$(cat '$H/r ñ.txt')\" = r ]"
  done
  gui $AC WINSCP_UITEST="$N;activate|right;select|right|rd;menu|Files|Copy to Clipboard;connect|127.0.0.1:2224:jumper:jump456:sftp;menu|Files|Paste from Clipboard;closetab|0;activate|left;menu|Files|Paste from Clipboard"
  chk "a session that is closed: said, nothing is done" "ghas 'has been closed'"
  gui WINSCP_UITEST="cliptext|$X/dir;activate|left;menu|Files|Paste from Clipboard;print|left"; chk "a path in the clipboard: the panel goes there" "ghas '^.panel left. $X/dir\$'"
  gui WINSCP_DIALOG_SHOTS=$SH WINSCP_DIALOG_DUMP=1 WINSCP_UITEST="cliptext|sftp://me:secret@127.0.0.1:2223/config/x;menu|Files|Paste from Clipboard"
  chk "a URL: the Login dialog with it, nothing is connected unasked" "ghas '^.field. login.*=<127.0.0.1>' && ghas '^.field. login.*=<me>' && ! ghas 'Connected'"
  if [ "$(uname)" = Darwin ]; then
    # Finder copies the empty directory the clipboard holds: the files come in its place
    mkdir -p "$X/finder"; echo mine > "$X/finder/r ñ.txt"
    ( for i in $(seq 1 100); do F="$(sed -n 's/^.clipfiles. <\(.*FreeSCP-.*\)> ours=1/\1/p' "$GO" 2>/dev/null)"; [ -n "$F" ] && break; sleep 0.2; done; sleep 1; cp -R "$F" "$X/finder/"; echo "$F" > "$X/fake" ) &
    gui $AC WINSCP_UITEST="$N;activate|right;select|right|r *, rd;menu|Files|Copy to Clipboard;clipfiles;go|right|/config;wait|5000;waitidle"; wait
    chk "macOS: pasted in Finder they are downloaded there; what is there already is not replaced; nothing of ours is left" \
        "[ \"\$(ls -A $X/finder | wc -l | tr -d ' ')\" = 3 ] && [ \"\$(cat '$X/finder/r ñ.txt')\" = mine ] && [ \"\$(cat '$X/finder/r ñ 2.txt')\" = r ] && cmp -s $H/rd/q.txt $X/finder/rd/q.txt && [ ! -e \"\$(cat $X/fake)\" ]"
  fi
  fi

  if part mask; then
  echo "== commands: file mask editor"
  sclean; cclean; mkdir "$X/temp" "$X/keep"; for f in a.html b.css c.bak temp/t.html keep/k.html; do echo x > "$X/$f"; done
  ME="WINSCP_DIALOG_SHOTS=$SH WINSCP_DIALOG_DUMP=1"
  # (a ';' cannot be given to a scripted dialog: lists with ',')
  gui $ME "WINSCP_DIALOG_SET=select.mask=*.html, a?.css | *.bak, temp/;select.maskEdit=1" WINSCP_DIALOG_ACCEPT=editmask WINSCP_UITEST="$L;activate|left;selectdialog|left"
  chk "a mask is taken apart into its four lists" "ghas 'editmask.includeFiles=<\*.html\\\\na?.css>' && ghas 'editmask.excludeFiles=<\*.bak>' && ghas 'editmask.includeDirectories=<>' && ghas 'editmask.excludeDirectories=<temp/*>' && [ -s $SH/editmask.png ]"
  gui $ME "WINSCP_DIALOG_SET=select.mask=nothing;select.maskEdit=1;editmask.includeFiles=*.html\n b.css \n\n;editmask.excludeFiles=c*;select.dirs=0" WINSCP_DIALOG_ACCEPT=select,editmask WINSCP_UITEST="$L;activate|left;selectdialog|left;print|left"
  chk "and put together again: Select Files uses it" "ghas 'select.mask=<\*.html; b.css | c\*>' && [ \"\$(marked left)\" = 'a.html,b.css,' ]"
  gui $ME "WINSCP_DIALOG_SET=filter.maskEdit=1;editmask.includeFiles=x;editmask.excludeDirectories=x;editmask.clear=1;editmask.excludeAll=1" WINSCP_DIALOG_ACCEPT=filter,editmask WINSCP_UITEST="$L;activate|left;filter|left|dialog;print|left"
  chk "Filter: Clear, All (do not recurse)" "ghas 'filter.mask=<| \*/>' && ghas 'editmask.includeFiles=<>' && [ \"\$(names left)\" = 'a.html,b.css,c.bak,' ]"
  gui $ME "WINSCP_DIALOG_SET=filter.mask=*.css;filter.maskEdit=1;editmask.includeFiles=*>12zz" WINSCP_DIALOG_ACCEPT=editmask WINSCP_UITEST="$L;activate|left;filter|left|dialog"
  chk "a mask that is not valid is refused, the field stays as it was" "ghas 'dialog. Edit file mask: The file mask is not valid' && ghas 'filter.mask=<\*.css>'"
  gui $AC $ME "WINSCP_DIALOG_SET=copy.transferSettings=1;transfersettings.fileMaskEdit=1;editmask.includeFiles=*.html;editmask.excludeDirectories=temp" WINSCP_DIALOG_ACCEPT=copy,transfersettings,editmask WINSCP_UITEST="$N;selectall|left;copy|left;waitidle"
  chk "in the transfer settings: that is what is transferred" "[ \"\$(cd $H && find . -type f | sort | tr '\n' ' ')\" = './a.html ./keep/k.html ' ]"
  fi

  if part generate; then
  echo "== commands: Generate URL"
  sclean; cclean; echo x > "$H/ä b;1.txt"; echo y > "$H/y.txt"; sleep 1
  GU="WINSCP_DIALOG_SHOTS=$SH WINSCP_DIALOG_DUMP=1"; SU="menu|Tabs|Generate Session URL/Code"; url() { sed -n 's/^.field. generateurl.result=<\(.*\)>$/\1/p' "$GO"; }
  gui $AC $GU WINSCP_UITEST="$N;$SU"; chk "a session's URL, without its password [$(url)]" "[ \"\$(url)\" = 'sftp://winscp@127.0.0.1:2223/config/e2e-cmd/' ] && ! ghas winscp123 && [ -s $SH/generateurl.png ]"
  gui $AC $GU "WINSCP_DIALOG_SET=generateurl.urlPassword=1;generateurl.hostKey=1;generateurl.save=1;generateurl.specific=1;generateurl.remoteDir=0;generateurl.copy=1" WINSCP_UITEST="$N;$SU;clipboard"
  chk "with all of it when asked for; Copy to Clipboard" "url | grep -Eq '^winscp-sftp://winscp:winscp123;fingerprint=[A-Za-z0-9_-]+@127.0.0.1:2223/;save\$' && ghas \"clipboard. <\$(url)>\""
  gui $AC $GU WINSCP_UITEST="$N;$SU"; chk "the next time the password has to be asked for again, the rest is remembered" "url | grep -q '^winscp-sftp://winscp;fingerprint=' && ! ghas winscp123"
  sclean
  gui $AC $GU FREESCP_URL_TAB=script WINSCP_UITEST="$N;$SU"
  chk "a script, without the password [$(url | cut -c1-120)]" "url | grep -Eq '^open sftp://winscp@127.0.0.1:2223/ -hostkey=.*# Your command 1.*exit' && ! ghas winscp123 && ! ghas 'rawsettings Cache'"
  gui $AC $GU FREESCP_URL_TAB=script "WINSCP_DIALOG_SET=generateurl.scriptPassword=1" WINSCP_UITEST="$N;$SU"; chk "...with it when asked for" "url | grep -q '^open sftp://winscp:winscp123@'"
  if [ "${E2E_HAVE_JUMP:-1}" = 1 ]; then
    gui WINSCP_AUTOCONNECT=freescp-e2e-sshd:2222:winscp:winscp123:sftp WINSCP_AC_TUNNEL=127.0.0.1:2224:jumper:jump456 $GU "WINSCP_DIALOG_SET=generateurl.rawSettings=1" WINSCP_UITEST="$SU"
    if ghas 'autoconnect. failed'; then skip "URL of a session through a tunnel (the tunnel's server is not reachable)"; else
      chk "Advanced settings: the tunnel is in it, its password is not" "url | grep -q 'x-tunnelhostname=127' && ! ghas jump456 && ! url | grep -qi 'tunnelpassword'"; fi
  fi
  # secrets that the engine writes among the ordinary settings
  FA="WINSCP_AUTOCONNECT=127.0.0.1:21:winscp:winscp123:ftp WINSCP_AC_OPTIONS=ftpAccount=acc-secret;ftpListAll=2"
  gui $FA $GU "WINSCP_DIALOG_SET=generateurl.rawSettings=1" WINSCP_UITEST="$SU"; chk "Advanced settings: the FTP account is a secret, too" "url | grep -q '^ftp://winscp;x-' && ! ghas acc-secret"
  gui $FA $GU FREESCP_URL_TAB=script WINSCP_UITEST="$SU"; chk "...and not in a script" "url | grep -q '^open ftp://winscp@' && ! ghas acc-secret"
  read -r TAK TSK TTOK <<< "$(python3 "$(dirname "$0")/e2e/ststoken.py" 9101 minioadmin minioadmin123 2>&1 | tail -1)"
  gui "WINSCP_AUTOCONNECT=127.0.0.1:9101:$TAK:$TSK:s3" "WINSCP_AC_OPTIONS=s3Token=$TTOK" $GU "WINSCP_DIALOG_SET=generateurl.rawSettings=1" WINSCP_UITEST="$SU"
  chk "...nor the session token of S3" "[ -n '$TTOK' ] && url | grep -q '^s3plain://.*x-s3' && ! url | grep -qi sessiontoken && ! ghas '$TTOK'"
  fi

  if part generate-code; then
  # What is generated is run, by the shell, and does the same as the dialog would
  echo "== commands: Generate Code of a transfer"
  GU="WINSCP_DIALOG_SHOTS=$SH WINSCP_DIALOG_DUMP=1"
  code() { python3 -c 'import re, sys
m = re.search(r"^.field. generateurl.result=<(.*)>$", open(sys.argv[1], errors="replace").read(), re.M)
sys.stdout.write(m.group(1).replace("\\n", "\n") if m else "")' "$GO"; }
  # (the program as the tests call it: with settings and a log of its own)
  runcode() { code > "$X/code.sh"; ( cd "$X" && HOME="$X" tmo 60 env -u QT_QPA_PLATFORM WINSCP_SETTINGS_ORG="$ORG" sh "$X/code.sh" ) > "$OUT" 2>&1 < /dev/null; RC=$?; }
  sclean; cclean; echo one > "$X/it's \$(id) one.txt"; echo two > "$X/two.txt"
  gui $AC $GU "WINSCP_DIALOG_SET=copy.transferSettings=1;transfersettings.setRights=1;transfersettings.rights=640;copy.generateCode=1;generateurl.scriptFormat=Shell script;generateurl.scriptPassword=1" WINSCP_DIALOG_ACCEPT=transfersettings WINSCP_UITEST="$N;select|left|*.txt;copy|left"
  chk "an upload as a shell script" "code | grep -q '^#!/bin/sh' && code | grep -Eq 'put .*-permissions=.?640' && [ ! -e $H/two.txt ]"
  runcode; settle; chk "...that does it, with names the shell would take for something else" "[ $RC -eq 0 ] && has '^Success' && cmp -s \"$X/it's \\\$(id) one.txt\" \"$H/it's \\\$(id) one.txt\" && [ \$(perm $H/two.txt) = 640 ] && [ -s $X/freescp.log ]"
  rm -f "$X/two.txt"
  gui $AC $GU "WINSCP_DIALOG_SET=copy.generateCode=1;generateurl.scriptFormat=Shell script;generateurl.scriptPassword=1" WINSCP_COPY_TARGET="$X/new.txt" WINSCP_UITEST="$N;select|right|two.txt;copy|right"
  runcode; chk "a download under another name" "[ $RC -eq 0 ] && grep -q two $X/new.txt && [ ! -e $X/two.txt ]"
  gui $AC $GU "WINSCP_DIALOG_SET=copy.generateCode=1;generateurl.scriptFormat=Shell script" WINSCP_UITEST="$N;select|right|two.txt;copy|right"
  runcode; chk "the password is not in it unless asked for: then the script fails, and says so" "! code | grep -q winscp123 && [ $RC -eq 1 ] && has '^Error'"
  gui $AC $GU "WINSCP_DIALOG_SET=copy.generateCode=1;generateurl.scriptFormat=Command-line arguments" WINSCP_UITEST="$N;select|right|two.txt;copy|right"
  chk "as arguments for the command line" "code | grep -q \"^-log=.* -ini=nul -command 'open sftp://winscp@.*' 'exit'\$\""
  cclean; settle
  docker exec freescp-e2e-sshd sh -c 'printf x > "/config/e2e-cmd/a
! touch pwned"'; settle; gui $AC $GU "WINSCP_DIALOG_SET=copy.generateCode=1" WINSCP_UITEST="$N;selectall|right;activate|right;copy|right"
  chk "a name from the server with a line break: no script is made of it" "code | grep -q 'line break' && ! code | grep -q '^! touch'"
  docker exec freescp-e2e-sshd sh -c 'rm -f /config/e2e-cmd/a*pwned'
  fi

  if part generate-files; then
  GU="WINSCP_DIALOG_SHOTS=$SH WINSCP_DIALOG_DUMP=1"; url() { sed -n 's/^.field. generateurl.result=<\(.*\)>$/\1/p' "$GO"; }
  cclean; echo x > "$H/ä b;1.txt"; echo y > "$H/y.txt"; settle
  sclean         # (the ticks are remembered)
  gui $AC $GU WINSCP_UITEST="$N;selectall|right;activate|right;menu|Files|File Names|Generate File URL"
  chk "files' URLs, one for each line, encoded" "url | grep -q 'sftp://winscp@127.0.0.1:2223/config/e2e-cmd/y.txt' && url | grep -q '/%C3%A4%20b%3B1.txt'"
  fi

  if part queue; then
  echo "== commands: the queue's file list, Once Empty, Hide when Empty"
  sclean; cclean; mkdir -p "$X/t/deep/er"; echo 1 > "$X/t/one.txt"; echo 2 > "$X/t/deep/two.txt"; : > "$X/t/deep/er/empty.txt"; head -c 1500000 /dev/urandom > "$X/big.bin"; echo s > "$X/small.txt"
  gui $AC WINSCP_UITEST="$N;queuemenu;select|left|t, small.txt;xfer|left;waitidle;queuefiles|t;menu|Options|Queue|File List;queuefiles|t;queuefiles|small.txt;shot|$SH/queuefiles.png"
  chk "the files of an item, with their directories, also empty ones" "ghas 'queuefiles. visible=0' && [ \"\$(sed -n 's/^.queuefiles. visible=1 <\(.*\)>/\1/p' $GO | head -1 | tr ',' '\n' | sed 's/ //g' | sort | tr '\n' ' ')\" = 't/deep/er/empty.txt t/deep/two.txt t/one.txt ' ] && ghas 'visible=1 <small.txt>' && diff -r $X/t $H/t"
  chk "Once Empty is gray when nothing is queued" "ghas 'queuemenu. -Once Empty(-\*Stay Idle, -Disconnect Session, -Sleep Computer, -Shut Down Computer), Options(Show, \*Hide when Empty, Hide, \*Toolbar, File List, Reset Columns Layout)'"
  gui $AC WINSCP_UITEST="queuefiles|x"; chk "File List is remembered" "ghas 'queuefiles. visible=1'"
  gui $AC WINSCP_UITEST="$N;queueshown;select|left|small.txt;xfer|left;waitidle;queueshown;queue|clear;queueshown;menu|Options|Queue|Show;queueshown;queue|clear;queueshown"
  chk "Hide when Empty: there with the first transfer, gone when cleared; Show: always" "[ \"\$(sed -n 's/^.queueshown. //p' $GO | tr '\n' ' ')\" = '0 1 0 1 1 ' ]"
  gui $AC WINSCP_UITEST="queueshown;$N;menu|Options|Queue|Hide;queueshown;select|left|small.txt;xfer|left;waitidle;queueshown;menu|Options|Queue|Hide when Empty;queueshown"
  chk "...remembered; Hide: a transfer does not bring it up" "[ \"\$(sed -n 's/^.queueshown. //p' $GO | tr '\n' ' ')\" = '1 0 0 1 ' ]"
  Q="setxfer|speed=500;$N;select|left|big.bin;xfer|left;wait|300"; E="menu|Options|Queue|Once Empty"
  gui $AC WINSCP_UITEST="$Q;$E|Disconnect Session;queuemenu;waitidle;wait|1500;tabnames;mainstatus;setxfer|defaults=1"
  chk "Once Empty > Disconnect Session: after the last transfer, which is whole" "ghas 'Once Empty(Stay Idle, \*Disconnect Session' && ghas \"mainstatus. protocol=''\" && cmp -s $X/big.bin $H/big.bin && ghas 'tabnames. .*~#'"
  gui $AC FREESCP_COUNTDOWN_MS=1500 WINSCP_UITEST="$Q;$E|Shut Down Computer;mainstatus;waitidle;wait|2500;mainstatus;queuemenu;setxfer|defaults=1"
  chk "Shut Down Computer: counts down first, then only (nothing is really shut down in a test)" "ghas 'query. The computer is going to be shut down. .Shut Down|Cancel. -> Shut Down' && [ \$(grep -c '^.power. shut down' $GO) = 1 ] && ghas \"protocol='SFTP-3'\" && ghas \"protocol=''\" && ! ghas 'power. sleep'"
  gui $AC WINSCP_QUERY_ANSWER=Cancel FREESCP_COUNTDOWN_MS=9000 WINSCP_UITEST="$Q;$E|Sleep Computer;waitidle;wait|1500;mainstatus;select|left|small.txt;xfer|left;waitidle;wait|1500;mainstatus;setxfer|defaults=1"
  chk "the countdown cancelled: nothing happens, nor after the next transfer" "ghas 'query. The computer is going to sleep. .Sleep|Cancel. -> Cancel' && ! ghas '^.power' && [ \$(grep -c \"mainstatus. protocol='SFTP-3'\" $GO) = 2 ] && [ \$(grep -c '^.query' $GO) = 1 ]"
  gui $AC FREESCP_COUNTDOWN_MS=6000 WINSCP_UITEST="$Q;$E|Sleep Computer;$E|Stay Idle;waitidle;wait|1500;mainstatus;setxfer|defaults=1"; chk "Stay Idle takes it back" "! ghas 'query. The computer' && ! ghas '^.power' && ghas \"protocol='SFTP-3'\""
  fi

  if part bookmarks; then
  echo "== commands: bookmarks of a site, location profiles"
  sclean; cclean; mkdir -p "$X/l1" "$X/l2" "$H/r1" "$H/r2"; chmod 777 "$H"/r?; sleep 1; J="connect|127.0.0.1:2224:jumper:jump456:sftp"; AB="WINSCP_DIALOG_ACCEPT=addbookmark"
  gui $AC $AB WINSCP_UITEST="go|left|$X/l1;go|right|$R/r1;bookmark|right;bookmark|right;bookmarks|site;bookmarks;$J;bookmarks|site;go|left|$X/l1;menu|Remote|Bookmarks"
  chk "a bookmark of this site: there once, not in another site's list nor in the shared one" "[ \"\$(sed -n 's/^.bookmarks. *//p' $GO | tr '\n' ';')\" = '$R/r1;;;' ]"
  gui $AC $AB "WINSCP_DIALOG_SET=addbookmark.shared=1" WINSCP_UITEST="go|right|$R/r2;bookmark|right;bookmarks|site;bookmarks;menu|Remote;nav|right|/config;menu|Remote|Bookmarks|$R/r1;print|right"
  chk "a shared one; both in the menu, which opens them" "[ \"\$(sed -n 's/^.bookmarks. *//p' $GO | tr '\n' ';')\" = '$R/r1;$R/r2;' ] && ghas 'Bookmarks($R/r1, $R/r2, Remove current directory)' && ghas '^.panel right. $R/r1\$'"
  gui $AC WINSCP_UITEST="go|right|$R/r2;bookmark|right"; gui $AC WINSCP_UITEST="bookmarks|site"; chk "...cancelled: not added; kept after a restart" "ghas '^.bookmarks. $R/r1\$'"
  OD="WINSCP_DIALOG_SHOTS=$SH WINSCP_DIALOG_ACCEPT=opendir"
  gui $AC $OD "WINSCP_DIALOG_SET=opendir.siteBookmarks=0" WINSCP_UITEST="opendir|right;print|right"; chk "Open Directory: a site bookmark" "ghas '^.panel right. $R/r1\$' && [ -s $SH/opendir.png ]"
  gui $AC $OD "WINSCP_DIALOG_SET=opendir.path=$R/r2;opendir.siteBookmarksAdd=1;opendir.siteBookmarksUp=1;opendir.bookmarks=0;opendir.bookmarksRemove=1;opendir.path=$R" WINSCP_UITEST="opendir|right;print|right;bookmarks|site;bookmarks"
  chk "...Add, Up, Remove" "ghas '^.bookmarks. $R/r2 , $R/r1\$' && ghas '^.bookmarks. \$' && ghas '^.panel right. $R\$'"
  # shortcuts of the shared ones
  KD="WINSCP_DIALOG_SHOTS=$SH WINSCP_DIALOG_ACCEPT=opendir,shortcut"
  gui $AC $KD WINSCP_BOOKMARK_KEY=Ctrl+Alt+9 "WINSCP_DIALOG_SET=opendir.path=$R/r1;opendir.bookmarksAdd=1;opendir.bookmarksKeys=1" WINSCP_UITEST="opendir|right;go|right|$R/r2;bookmarkkey|Ctrl+Alt+9;waitidle;print|right;bookmarks"
  chk "a shortcut of a shared bookmark opens it at once; the bookmark is the path alone" "[ -s $SH/shortcut.png ] && ghas '^.bookmarkkey. 1\$' && ghas '^.panel right. $R/r1\$' && ghas '^.bookmarks. $R/r1\$'"
  gui $AC WINSCP_UITEST="go|right|$R/r2;bookmarkkey|Ctrl+Alt+9;waitidle;print|right"; chk "...after a restart, too" "ghas '^.panel right. $R/r1\$'"
  gui $AC $KD WINSCP_BOOKMARK_KEY=Ctrl+O "WINSCP_DIALOG_SET=opendir.path=$R/r2;opendir.bookmarksAdd=1;opendir.bookmarksKeys=1" WINSCP_UITEST="opendir|right;bookmarkkey|Ctrl+O"; chk "one that is in use is refused, and the old one stays its owner's" "ghas 'already in use' && ghas '^.bookmarkkey. 0\$'"
  gui $AC $KD WINSCP_BOOKMARK_KEY=x "WINSCP_DIALOG_SET=opendir.bookmarks=0;opendir.bookmarksKeys=1" WINSCP_UITEST="opendir|right;bookmarkkey|X;bookmarkkey|Ctrl+Alt+9"; chk "a letter alone is refused" "ghas 'Choose a shortcut with' && ghas '^.bookmarkkey. 0\$' && ghas '^.bookmarkkey. 1\$'"
  gui $AC $KD "WINSCP_DIALOG_SET=opendir.bookmarks=1;opendir.bookmarksRemove=1;opendir.bookmarks=0;opendir.bookmarksRemove=1" WINSCP_UITEST="opendir|right;bookmarkkey|Ctrl+Alt+9;bookmarks"; chk "...removed with its bookmark" "ghas '^.bookmarkkey. 0\$' && ghas '^.bookmarks. \$'"
  gui $AC WINSCP_UITEST="go|right|$R/r1;menu|Remote|Bookmarks|Remove current directory;bookmarks|site"; chk "Remove current directory" "ghas '^.bookmarks. $R/r2\$'"
  LP="WINSCP_DIALOG_SHOTS=$SH"; PN="WINSCP_DIALOG_ACCEPT=profiles,profilename,profilefolder"
  gui $AC $LP $PN "WINSCP_DIALOG_SET=opendir.toProfiles=1;profiles.siteProfilesAdd=1;profilename.name=One" WINSCP_UITEST="go|left|$X/l1;go|right|$R/r1;opendir|right;profiles|site;profiles;nav|left|$X;nav|right|$R;menu|Remote;menu|Remote|Bookmarks|One;print|left;print|right"
  chk "Location Profiles: both directories under a name, which opens both panels" "ghas '^.profiles. /One=$X/l1,$R/r1\$' && ghas '^.profiles. \$' && ghas 'Bookmarks(One)' && ghas '^.panel left. $X/l1\$' && ghas '^.panel right. $R/r1\$' && [ -s $SH/profiles.png ]"
  gui $AC $LP $PN "WINSCP_DIALOG_SET=profiles.siteProfiles=0;profiles.siteProfilesMove=1;profilefolder.name=Work" WINSCP_UITEST="go|left|$X/l2;go|right|$R/r2;opendir|left;profiles|site;print|left;print|right;menu|Local"
  chk "Ctrl+O opens them from then on; Move To a folder; OK opens the chosen one" "ghas '^.profiles. Work/One=$X/l1,$R/r1\$' && ghas '^.panel left. $X/l1\$' && ghas '^.panel right. $R/r1\$' && ghas 'Bookmarks(Work(One))'"
  gui $AC $LP $PN "WINSCP_DIALOG_SET=profiles.siteProfiles=0;profiles.local=$X/l2;profiles.siteProfilesAdd=1;profilename.name=Two;profiles.siteProfiles=0.1;profiles.siteProfilesUp=1" WINSCP_UITEST="go|left|$X/l2;go|right|$R/r2;opendir|left;profiles|site"
  chk "Add in that folder, Up" "ghas '^.profiles. Work/Two=$X/l2,$R/r2 ; Work/One=$X/l1,$R/r1\$'"
  gui $AC $LP WINSCP_DIALOG_ACCEPT=profiles,profilename "WINSCP_DIALOG_SET=profiles.siteProfiles=0.0;profiles.siteProfilesRename=1;profilename.name=One" WINSCP_UITEST="opendir|left;profiles|site"; chk "a name twice in a folder is refused" "ghas 'already exists' && ghas 'Work/Two='"
  gui $AC $LP WINSCP_DIALOG_ACCEPT=profiles,profilename "WINSCP_DIALOG_SET=profiles.siteProfiles=0;profiles.siteProfilesRename=1;profilename.name=Play" WINSCP_UITEST="opendir|left;profiles|site"; chk "Rename of the folder" "ghas 'Play/Two=.* ; Play/One='"
  gui $AC $LP WINSCP_DIALOG_ACCEPT=profiles "WINSCP_DIALOG_SET=profiles.siteProfiles=0;profiles.siteProfilesRemove=1" WINSCP_UITEST="opendir|left;profiles|site"; chk "removing a folder asks first" "ghas 'Delete selected Location Profile folder' && ghas 'Play/One='"
  gui $AC $LP WINSCP_DIALOG_ACCEPT=profiles "WINSCP_DIALOG_SET=profiles.siteProfiles=0.0;profiles.siteProfilesRemove=1;profiles.local=$X/nowhere;profiles.remote=$R/nowhere" WINSCP_UITEST="go|left|$X;go|right|$R;opendir|left;profiles|site;print|left;print|right"
  chk "Remove; directories that are gone: said, the panels stay" "ghas '^.profiles. Play/One=' && ghas 'does not exist' && ghas '^.panel left. $X\$' && ghas '^.panel right. $R\$'"
  gui $AC $LP WINSCP_DIALOG_ACCEPT=opendir "WINSCP_DIALOG_SET=profiles.toBookmarks=1;opendir.path=$R/r2" WINSCP_UITEST="opendir|right;print|right;menu|Remote"; chk "back to the bookmarks" "ghas '^.panel right. $R/r2\$' && ghas 'Bookmarks($R/r2'"
  sclean; cclean; unset QT_QPA_PLATFORM WINSCP_NO_AUTOLOGIN
  fi
fi

#==============================================================================================
# "Overwrite remote file 'x'?" with all of WinSCP's answers. After each one whole files are compared, on both sides.
if want answers; then
  # parts: to-sftp to-scp to-ftp to-dav to-s3 to-noqueue remembered local copies connection
  GO="$W/gui.out"; SH="$W/shots"; export QT_QPA_PLATFORM=offscreen WINSCP_NO_AUTOLOGIN=1
  gui() { tmo 150 env "$@" "$APP" > "$GO" 2>&1; RC=$?; cp "$GO" "$OUT"; }
  ghas() { grep -aq -- "$1" "$GO"; }
  # (every run says where both panels have to be: "go" stops it otherwise)
  asked() { grep -ac '^\[ask\] [OD]' "$GO"; }
  marked() { awk -v side="$1" '$0 ~ "panel " side {p=1; next} /^\[panel/{p=0} p && /^  \*/{print $2}' "$GO" | tr '\n' ','; }
  sclean() { if [ "$(uname)" = Darwin ]; then defaults delete "${DOM:?}" >/dev/null 2>&1; else rm -f "${HOME:?}/.config/${ORG:?}/WinSCP.conf"; fi; true; }
  X="${W:?}/ans"; sclean
  # is <file> (relative) what it was in <source dir> at the start / what the target had?
  same() { cmp -s "$1" "$2" || { echo "        | differs: $1 $2"; return 1; }; }
  # the files of this test: three that exist at the target (two older, one newer there) and one that does not, a directory with both kinds
  mkfixture() { local d="$1"; rm -rf "${d:?}"; mkdir -p "$d/src/dir" "$d/dst/dir"
    for f in a.txt b.txt n.txt new.txt dir/in.txt dir/fresh.txt; do echo "source $f, the longer one of the two" > "$d/src/$f"; done
    for f in a.txt b.txt n.txt dir/in.txt; do echo "target $f" > "$d/dst/$f"; done
    touch -t 202501010101 "$d/src/a.txt" "$d/src/b.txt" "$d/src/dir/in.txt" "$d/src/new.txt" "$d/dst/n.txt"; touch -t 202402020202 "$d/dst/a.txt" "$d/dst/b.txt" "$d/dst/dir/in.txt" "$d/src/n.txt"; }
  # remote side of each protocol: put / fetch a whole tree
  rfill() { # rfill <from dir> : the remote directory holds exactly this
    if [ "$name" = s3 ]; then run $S3 -- "ls|/testbucket" "rm|e2e-ans"; run $S3 -- "ls|/testbucket" "mkdir|e2e-ans" "ls|/testbucket/e2e-ans" $(cd "$1" && for f in *; do echo "put|$1/$f|/testbucket/e2e-ans"; done)
    else rm -rf "${rh:?}"; mkdir -p "$rh"; cp -Rp "$1/." "$rh/"; chmod -R 777 "$rh"; sleep 1; fi; }
  rget() { # the remote directory as it is now -> $X/now
    rm -rf "$X/now"; mkdir -p "$X/now"
    if [ "$name" = s3 ]; then run $S3 -- "ls|/testbucket" "get|/testbucket/e2e-ans|$X/now"; mv "$X"/now/e2e-ans/* "$X/now/"; rmdir "$X/now/e2e-ans"; else cp -Rp "$rh/." "$X/now/"; fi; }
  # play <up/down> <move/copy> <files> <FREESCP_ASK> : F5 / F6 on the fixture. Afterwards $S and $T are the two sides
  play() {
    local SHOTS="WINSCP_DIALOG_SHOTS=$SH"; [ "$name" != "no queue" ] || SHOTS="A=1"      # (with pictures the login's questions are not answered)
    mkfixture "$X/f"; rm -rf "$X/here"; mkdir -p "$X/here"
    if [ $1 = up ]; then cp -Rp "$X/f/src/." "$X/here/"; rfill "$X/f/dst"; from=left; else cp -Rp "$X/f/dst/." "$X/here/"; rfill "$X/f/src"; from=right; fi
    gui WINSCP_AUTOCONNECT="$ac" "WINSCP_PROMPT_ANSWERS=pw-secret|246810" $SHOTS WINSCP_DIALOG_ACCEPT=copy "FREESCP_ASK=$4" \
        FREESCP_ASK_OPEN_MS=${OPEN:-0} WINSCP_UITEST="go|left|$X/here;go|right|$rd;select|$from|$3;$2|$from;waitidle;queueprint;print|$from"
    rget; if [ $1 = up ]; then S="$X/here"; T="$X/now"; else S="$X/now"; T="$X/here"; fi; }
  F="$X/f"
  for e in "sftp|127.0.0.1:2223:winscp:winscp123:sftp|/config/e2e-ans|$DATA/sshhome/e2e-ans" "scp|127.0.0.1:2223:winscp:winscp123:scp|/config/e2e-ans|$DATA/sshhome/e2e-ans" \
           "ftp|127.0.0.1:21:winscp:winscp123:ftp|/home/winscp/e2e-ans|$DATA/ftphome/e2e-ans" "dav|127.0.0.1:8087:winscp:winscp123:dav|/e2e-ans|$DATA/davdata/data/e2e-ans" \
           "s3|127.0.0.1:9101:minioadmin:minioadmin123:s3|/testbucket/e2e-ans|" "no queue|127.0.0.1:2231:twofa:pw-secret:sftp|/e2e-ans|$DATA/kbroot/e2e-ans"; do
    IFS='|' read -r name ac rd rh <<< "$e"
    [ "$name" != "no queue" ] || [ "${E2E_HAVE_KBDINT:-0}" = 1 ] || { skip "without a queue (asyncssh)"; continue; }
    part "to-${name// /}" || continue
    echo "== answers: $name"
    for d in up down; do
      play $d copy "a.txt, b.txt, new.txt" "No;Yes"
      chk "$name, $d: No keeps that file, Yes replaces the other, what does not exist is not asked about" \
          "[ \$(asked) = 2 ] && { same $T/a.txt $F/dst/a.txt && same $T/b.txt $F/src/b.txt || { same $T/a.txt $F/src/a.txt && same $T/b.txt $F/dst/b.txt; }; } && same $T/new.txt $F/src/new.txt && { [ '$name$d' = scpup ] || ghas 'skipped: the existing file was kept'; } && { [ '$name' = 'no queue' ] || [ -s $SH/overwrite.png ]; }"
      chk "$name, $d: the kept one stays selected; the source is untouched" "marked $from | grep -Eqx '[ab].txt,' && same $S/a.txt $F/src/a.txt && same $S/b.txt $F/src/b.txt && same $S/new.txt $F/src/new.txt"
      play $d copy "a.txt, b.txt, n.txt" "Yes to All"
      chk "$name, $d: Yes to All: asked once" "[ \$(asked) = 1 ] && same $T/a.txt $F/src/a.txt && same $T/b.txt $F/src/b.txt && same $T/n.txt $F/src/n.txt"
      play $d copy "a.txt, b.txt, new.txt" "No to All"
      chk "$name, $d: No to All: asked once, the others are transferred" "[ \$(asked) = 1 ] && same $T/a.txt $F/dst/a.txt && same $T/b.txt $F/dst/b.txt && same $T/new.txt $F/src/new.txt"
      if [ "$name" = sftp ] || [ "$name" = "no queue" ]; then
        # the window is really there, for longer than every timer of the application, while the transfer holds the engine
        OPEN=2500 play $d copy "a.txt, b.txt, new.txt" "Yes;No"
        chk "$name, $d: the question stays open for a while: nothing hangs, the answers count" \
            "[ \$(asked) = 2 ] && [ \$(grep -ac 'was open for as long as it should' $GO) = 2 ] && ! ghas REENTRANT && { same $T/a.txt $F/src/a.txt && same $T/b.txt $F/dst/b.txt || { same $T/a.txt $F/dst/a.txt && same $T/b.txt $F/src/b.txt; }; } && same $T/new.txt $F/src/new.txt"
      fi
      play $d copy "a.txt, b.txt" "Cancel"
      chk "$name, $d: Cancel: nothing is changed, and it does not look as if it were" "same $T/a.txt $F/dst/a.txt && same $T/b.txt $F/dst/b.txt && ! ghas 'txt=done'"
      if [ "$name" != s3 ]; then
        play $d copy "a.txt, b.txt, n.txt" "Newer only"
        chk "$name, $d: Newer only: asked once, the newer one at the target stays" "[ \$(asked) = 1 ] && same $T/a.txt $F/src/a.txt && same $T/b.txt $F/src/b.txt && same $T/n.txt $F/dst/n.txt"
      fi
      play $d move "a.txt, b.txt, new.txt" "No;Yes"
      chk "$name, $d: moving: what was not to be overwritten is still there, on both sides" \
          "{ [ -f $S/a.txt ] && same $S/a.txt $F/src/a.txt && same $T/a.txt $F/dst/a.txt && same $T/b.txt $F/src/b.txt && [ ! -e $S/b.txt ]; } || { same $S/b.txt $F/src/b.txt && same $T/b.txt $F/dst/b.txt && same $T/a.txt $F/src/a.txt && [ ! -e $S/a.txt ]; }"
      chk "$name, $d: ...and the new one has moved" "same $T/new.txt $F/src/new.txt && [ ! -e $S/new.txt ]"
      if [ "$name$d" != scpup ]; then
        play $d copy "dir" "No"
        chk "$name, $d: a file in a directory: also asked, the rest is transferred" "[ \$(asked) = 1 ] && same $T/dir/in.txt $F/dst/dir/in.txt && same $T/dir/fresh.txt $F/src/dir/fresh.txt && ghas 'dir=skipped: some of the existing files were kept'"
        chk "$name, $d: ...without New name, which might be the name of another file there" "! grep -a '^.ask' $GO | grep -q 'New name'"
        play $d move "dir" "No"
        chk "$name, $d: ...moving it: that file and its directory stay" "same $S/dir/in.txt $F/src/dir/in.txt && same $T/dir/in.txt $F/dst/dir/in.txt && same $T/dir/fresh.txt $F/src/dir/fresh.txt"
      else
        play $d copy "dir" "No"; chk "$name, $d: a directory is asked about as a whole (WinSCP's limit of SCP): No" "ghas \"ask. Directory 'dir' already exists\" && same $T/dir/in.txt $F/dst/dir/in.txt && [ ! -e $T/dir/fresh.txt ]"
      fi
      case "$name" in sftp|ftp|"no queue")
        play $d copy "a.txt" "New name=other.txt"
        chk "$name, $d: New name: both are there" "same $T/other.txt $F/src/a.txt && same $T/a.txt $F/dst/a.txt && same $S/a.txt $F/src/a.txt"
        play $d copy "a.txt" "New name=b.txt"
        chk "$name, $d: ...a name that is taken is refused" "ghas 'the name b.txt is taken' && same $T/b.txt $F/dst/b.txt && same $T/a.txt $F/dst/a.txt && [ ! -e $T/other.txt ]";; esac
      case "$name" in sftp|"no queue")
        play $d copy "a.txt" "Append;Yes"; cat "$F/dst/a.txt" "$F/src/a.txt" > "$X/both"
        chk "$name, $d: Append: the file at the end of the other one, once" "same $T/a.txt $X/both && same $S/a.txt $F/src/a.txt && ghas 'ask. Do you want to append file' && { [ '$name' = 'no queue' ] || [ -s $SH/appendorresume.png ]; }";; esac
      case "$name" in sftp|ftp|"no queue")
        # what is there is the beginning of the file: Resume adds the rest and nothing else
        mkfixture "$F"; head -c 700001 /dev/urandom > "$X/whole"; head -c 300000 "$X/whole" > "$X/part"; rm -rf "$X/here" "$X/r"; mkdir -p "$X/here" "$X/r"
        if [ $d = up ]; then cp "$X/whole" "$X/here/big.bin"; cp "$X/part" "$X/r/big.bin"; from=left; else cp "$X/part" "$X/here/big.bin"; cp "$X/whole" "$X/r/big.bin"; from=right; fi
        rfill "$X/r"; [ "$name" = ftp ] && AN="Resume" || AN="Append;No"
        gui WINSCP_AUTOCONNECT="$ac" "WINSCP_PROMPT_ANSWERS=pw-secret|246810" "FREESCP_ASK=$AN" WINSCP_UITEST="go|left|$X/here;go|right|$rd;select|$from|big.bin;xfer|$from;waitidle;queueprint"
        rget; chk "$name, $d: Resume: the rest is transferred, the file is whole" "same $X/now/big.bin $X/whole && same $X/here/big.bin $X/whole && ghas 'big.bin=done'";; esac
    done
  done

  if part remembered; then
  echo "== answers: remembered, asked for, unattended"
  name=sftp; ac=127.0.0.1:2223:winscp:winscp123:sftp; rd=/config/e2e-ans; rh="$DATA/sshhome/e2e-ans"
  play up copy "a.txt, b.txt" "Yes!"; chk "Never ask me again: not for the second one" "[ \$(asked) = 1 ] && same $T/a.txt $F/src/a.txt && same $T/b.txt $F/src/b.txt"
  play up copy "a.txt" "No"; chk "...nor after a restart" "[ \$(asked) = 0 ] && same $T/a.txt $F/src/a.txt"
  gui WINSCP_DIALOG_SHOTS=$SH WINSCP_DIALOG_SET="preferences.confirmOverwrite=1" WINSCP_DIALOG_ACCEPT=preferences WINSCP_UITEST="prefs"
  play up copy "a.txt" "No"; chk "Preferences turn it on again" "[ \$(asked) = 1 ] && same $T/a.txt $F/dst/a.txt"
  Q() { gui WINSCP_AUTOCONNECT="$ac" "FREESCP_ASK=$1" WINSCP_UITEST="go|left|$X/here;go|right|$rd;$2"; rget; }
  play up copy "a.txt" "No"; Q "Yes" "setting|queue/autoPopup|false;select|left|a.txt;xfer|left;wait|2500;queueprint;print|right;select|left|new.txt;xfer|left;wait|2500;queueprint;showquery|a.txt;waitidle;queueprint;setting|queue/autoPopup|true"
  chk "without questions popping up the transfer waits as Query, others go on; Show Query asks" "[ \$(asked) = 1 ] && ghas 'a.txt=question\$' && ghas 'new.txt=done , a.txt=question' && ghas 'new.txt=done , a.txt=done' && same $X/now/a.txt $F/src/a.txt"
  play up copy "a.txt" "No"; Q "Yes" "setting|queue/autoPopup|false;select|left|a.txt, b.txt;xfer|left;wait|2500;queue|cancel|a.txt;setting|queue/autoPopup|true;waitidle;queueprint"
  chk "a waiting question can be cancelled in the queue: nothing is changed" "[ \$(asked) = 1 ] && ghas 'a.txt=cancelled' && same $X/now/a.txt $F/dst/a.txt && same $X/now/b.txt $F/src/b.txt"
  play up copy "a.txt" "No"
  Q "No;Yes" "select|left|a.txt;xfer|left;wait|100;closetab|0;wait|1500;tabs"; chk "closing the tab while a question waits: no crash, no hang, nothing changed" "[ $RC = 0 ] && ghas 'tabs. count=[01]' "
  mkfixture "$F"; rfill "$F/dst"; mkdir -p "$X/two/x"; cp -p "$F/src/a.txt" "$X/two/a.txt"; echo "in x" > "$X/two/x/a.txt"
  gui WINSCP_AUTOCONNECT="$ac" "FREESCP_ASK=No;Yes" WINSCP_UITEST="go|right|$rd;dropurl|right|$X/two/a.txt|dir;waitidle;dropurl|right|$X/two/a.txt|;waitidle"; rget
  chk "dropped on a folder that has no such file: not asked; beside it: asked" "[ \$(asked) = 1 ] && same $X/now/dir/a.txt $F/src/a.txt && same $X/now/a.txt $F/dst/a.txt"
  fi

  if part local; then
  echo "== answers: local files over FTP"
  name=ftp; ac=127.0.0.1:21:winscp:winscp123:ftp; rd=/home/winscp/e2e-ans; rh="$DATA/ftphome/e2e-ans"
  FT() { gui WINSCP_AUTOCONNECT="$ac" "FREESCP_ASK=$1" WINSCP_UITEST="$2go|left|$X/he:re;go|right|$rd;selectall|$3;xfer|$3;waitidle;queueprint;setxfer|defaults=1"; rget; }
  rm -rf "$X/he:re" "$X/r"; mkdir -p "$X/he:re" "$X/r"; echo "remote, the older" > "$X/r/old.txt"; echo "remote, the newer" > "$X/r/new.txt"; echo "remote, longer é" > "$X/r/ñ é.txt"; echo "colon" > "$X/r/a:b.txt"
  for f in old.txt new.txt "ñ é.txt"; do echo "local $f" > "$X/he:re/$f"; done; touch -t 202001010101 "$X/r/old.txt" "$X/he:re/new.txt"; touch -t 202501010101 "$X/r/new.txt" "$X/he:re/old.txt" "$X/he:re/ñ é.txt" "$X/r/ñ é.txt"
  rfill "$X/r"; FT "" "setxfer|newer=1;" right
  chk "\"New and updated files only\": a newer local file is not overwritten, an older one is" "[ \"\$(cat '$X/he:re/old.txt')\" = 'local old.txt' ] && same '$X/he:re/new.txt' $X/r/new.txt"
  chk "a name and a directory with ':' stay as they are" "same '$X/he:re/a:b.txt' '$X/r/a:b.txt' && ! ls $X | grep -q he_re && ! ls '$X/he:re' | grep -q a_b"
  FT "No;No;No;No" "" right
  chk "a name that is not ASCII is asked about, too" "[ \$(asked) = 4 ] && ghas \"ask. Overwrite local file 'ñ é.txt'\" && [ \"\$(cat '$X/he:re/ñ é.txt')\" = 'local ñ é.txt' ]"
  rfill "$X/r"; FT "No to All" "" left; chk "...and up" "[ \$(asked) = 1 ] && same '$X/now/ñ é.txt' '$X/r/ñ é.txt'"
  fi

  if part copies; then
  echo "== answers: copies on this computer"
  mkfixture "$F"
  L() { rm -rf "$X/l1" "$X/l2"; cp -Rp "$F/src" "$X/l1"; cp -Rp "$F/dst" "$X/l2"; gui WINSCP_DIALOG_ACCEPT=copy "FREESCP_ASK=$1" WINSCP_UITEST="go|left|$X/l1;go|right|$X/l2|local;select|left|$2;$3|left;waitidle"; }
  L "No;Yes" "a.txt, b.txt, new.txt" copy; chk "local: No, Yes" "[ \$(asked) = 2 ] && same $X/l2/a.txt $F/dst/a.txt && same $X/l2/b.txt $F/src/b.txt && same $X/l2/new.txt $F/src/new.txt"
  L "Newer only" "a.txt, b.txt, n.txt" move; chk "local: moving, Newer only: the older one stays on both sides" "[ \$(asked) = 1 ] && same $X/l2/a.txt $F/src/a.txt && [ ! -e $X/l1/a.txt ] && same $X/l2/n.txt $F/dst/n.txt && same $X/l1/n.txt $F/src/n.txt"
  L "Cancel" "a.txt, new.txt" move; chk "local: Cancel" "same $X/l2/a.txt $F/dst/a.txt && same $X/l1/a.txt $F/src/a.txt && [ ! -e $X/l2/new.txt ]"
  fi

  if part connection; then
  echo "== answers: the connection breaks in the middle"
  # a slow transfer over a connection that is dropped and comes back
  name=sftp; rd=/config/e2e-ans; rh="$DATA/sshhome/e2e-ans"
  BP=$((25200 + $$ % 800)); BC="$X/ctl"; mkdir -p "$X"; echo 127.0.0.1:2223 > "$BC"; python3 "$(dirname "$0")/e2e/switchfwd.py" $BP "$BC" > /dev/null 2>&1 & BF=$!; listening $BP
  gui WINSCP_AUTOCONNECT=127.0.0.1:$BP:winscp:winscp123:sftp WINSCP_QUERY_ANSWER=Accept WINSCP_UITEST="mainstatus"       # (its host key is known from now on)
  head -c 3000000 /dev/urandom > "$X/whole"; head -c 1000000 "$X/whole" > "$X/part"
  broken() { # broken <up/down> <answer> <what is there already>
    rm -rf "$X/here" "$X/r"; mkdir -p "$X/here" "$X/r"; echo 127.0.0.1:2223 > "$BC"
    if [ $1 = up ]; then cp "$X/whole" "$X/here/big.bin"; cp "$3" "$X/r/big.bin"; from=left; else cp "$3" "$X/here/big.bin"; cp "$X/whole" "$X/r/big.bin"; from=right; fi
    rfill "$X/r"; ( sleep 1; for i in $(seq 1 60); do grep -aq 'uitest. xfer' "$GO" && break; sleep 0.3; done; sleep 4; echo drop > "$BC"; sleep 2; echo 127.0.0.1:2223 > "$BC" ) & local cut=$!
    gui WINSCP_AUTOCONNECT=127.0.0.1:$BP:winscp:winscp123:sftp WINSCP_QUERY_ANSWER=Reconnect "FREESCP_ASK=$2" WINSCP_UITEST="setxfer|speed=250;go|left|$X/here;go|right|$rd;select|$from|big.bin;xfer|$from;waitidle;queueprint;setxfer|defaults=1"
    wait $cut; rget; [ $1 = up ] && R="$X/now/big.bin" || R="$X/here/big.bin"; [ $1 = up ] && O="$X/here/big.bin" || O="$X/now/big.bin"; }
  for d in up down; do
    broken $d "Append;No" "$X/part"; chk "$d: resuming, cut off: it goes on and the file is whole" "same $R $X/whole && same $O $X/whole && ghas 'big.bin=done'"
    broken $d "Yes" "$X/part";       chk "$d: overwriting, cut off: also, and it is not asked again" "same $R $X/whole && [ \$(asked) = 1 ] && ghas 'big.bin=done'"
    broken $d "Append;Yes" "$X/part"; SZ=$(sz "$R"); head -c 1000000 "$R" > "$X/head"; tail -c +1000001 "$R" > "$X/tail"; head -c $((SZ-1000000)) "$X/whole" > "$X/exp"
    chk "$d: appending, cut off: not begun again - what was there is there, then a part of the file, and it says so ($SZ bytes)" \
        "[ $SZ -gt 1000000 ] && [ $SZ -lt 4000000 ] && same $X/head $X/part && same $X/tail $X/exp && ghas 'big.bin=failed: The connection was lost while the file was being appended'"
  done
  kill $BF 2>/dev/null; wait $BF 2>/dev/null
  name=s3; run $S3 -- "ls|/testbucket" "rm|e2e-ans"
  rm -rf "${DATA:?}/sshhome/e2e-ans" "${DATA:?}/ftphome/e2e-ans" "${DATA:?}/davdata/data/e2e-ans" "${DATA:?}/kbroot/e2e-ans" "${X:?}"
  unset QT_QPA_PLATFORM WINSCP_NO_AUTOLOGIN
  fi
fi

if want prefs; then
  # parts: search logging logging-levels logging-page interface window network storage double synchronization colors
  export QT_QPA_PLATFORM=offscreen WINSCP_NO_AUTOLOGIN=1
  GO="$W/prefs.out"; PD="$W/prefs"; mkdir -p "$PD/shots"
  CONF="$HOME/.config/${ORG:?}/WinSCP.conf"        # the settings of this test run only
  gui() { tmo 120 env "$@" "$APP" > "$GO" 2>&1; RC=$?; cp "$GO" "$OUT"; }
  ghas() { grep -aq -- "$1" "$GO"; }
  sclean() { if [ "$(uname)" = Darwin ]; then defaults delete "${DOM:?}" >/dev/null 2>&1; else rm -f "${CONF:?}"; fi; true; }
  LD="$PD/logs"; mkdir -p "$LD"; LS="python3 $(dirname "$0")/e2e/logsecrets.py"
  setprefs() { local s=";$1"; s="${s//;/;preferences.}"
               gui WINSCP_DIALOG_SET="${s#;}" WINSCP_DIALOG_ACCEPT=preferences WINSCP_UITEST="prefs${2:+;$2}"; }
  prefis() { if [ "$(uname)" = Darwin ]; then defaults read "$DOM" "${1/\//.}" | sed 's/^1$/true/;s/^0$/false/'; else sed -n "/^\[${1%%/*}\]/,/^\[/s/^${1#*/}=//p" "$CONF"; fi; }
  R="$DATA/sshhome/e2e-prefs"; AC="WINSCP_AUTOCONNECT=127.0.0.1:2223:winscp:winscp123:sftp"
  C1="docker exec -u root freescp-e2e-sshd"
  if part search; then
  echo "== prefs: the search box of Preferences and of Advanced Site Settings"
  # setprefs <field=value;...> [commands] : Preferences, OK, then the commands
  sclean
  gui WINSCP_DIALOG_SET="preferences.search=reconnect" WINSCP_UITEST="prefs"
  chk "only the pages that have it stay in the tree, with the page above them" "[ $RC -eq 0 ] && ghas '<reconnect> pages=<Transfer,Endurance> '"
  chk "... and the results say where they are" "ghas 'Endurance › Automatic reconnect/Keep reconnecting for:'"
  gui WINSCP_DIALOG_SET="preferences.search=Reconn" WINSCP_UITEST="prefs"
  chk "a capital letter: the case counts (WinSCP)" "ghas '<Reconn>.*Reconnect after:' && ! ghas '<Reconn>.*if it stalls'"
  gui WINSCP_DIALOG_SET="preferences.search=zzqq" WINSCP_UITEST="prefs"
  chk "nothing found: no page, no result" "ghas '<zzqq> pages=<> results=<>'"
  gui WINSCP_UITEST="searchpage|stalls"
  chk "the page opened from the results: what was found is marked there, and only that" "ghas 'page Endurance marks=1'"
  chk "... Enter in the search box does not press OK, Escape ends the search and not the dialog" "ghas 'enter: open escape: open text=<>'"
  gui WINSCP_DIALOG_SET="advanced.search=proxy" WINSCP_DIALOG_SHOTS="$PD/shots" WINSCP_LOGIN_OPEN_ADVANCED=1 WINSCP_UITEST="login"
  chk "Advanced Site Settings has it, too" "ghas '<proxy> pages=<[^>]*Proxy'"
  fi

  if part logging; then
  echo "== prefs: logging - no secret in a log unless it is asked for (real logins, Debug 2)"
  # logcase <name> <secrets, comma separated> <login options...> [-- commands]: the same login, without and with "Log passwords"
  logcase() {
    local name="$1" secrets="${2//,/ }" f="$LD/$1.log" n; shift 2
    local o=(); while [ $# -gt 0 ] && [ "$1" != -- ]; do o+=("$1"); shift; done; [ "${1:-}" = -- ] && shift; [ $# -gt 0 ] || set -- ls
    for n in 0 1; do rm -f "$f"
      run "${o[@]}" log="$f" loglevel=2 logsensitive=$n -- "$@"; local rc=$RC
      # (the engine is given a converted key with a passphrase of its own, never the user's)
      [ $name$n = key1 ] && { chk "key: ... and with the box ticked only the passphrase of the converted copy" "grep -Eq 'Passphrase: [0-9a-f]{64}' $f && $LS $f $secrets"; continue; }
      if [ $n = 0 ]; then
        cp "$FREESCP_LOG_DIR/freescp.log" "$LD/diag.txt" 2>/dev/null
        chk "$name: logged in, nothing secret in the log ($(sz "$f") bytes)" "[ $rc -eq 0 ] && [ $(sz "$f") -gt 800 ] && [ $(perm "$f") = 600 ] && $LS $f $secrets && $LS $LD/diag.txt $secrets"
      else chk "$name: ... and with the box ticked it is there (so the check above looks in the right place)" "[ $rc -eq 0 ] && ! $LS $f $secrets >/dev/null"; fi
    done
  }
  logcase sftp winscp123 $SSH
  logcase scp winscp123 $SSH proto=scp utf8=on
  logcase prompt winscp123 port=2223 user=winscp answers=winscp123
  logcase key keypass port=2223 user=winscp key="$K/k_enc" pass=keypass
  logcase ftp winscp123 $FTP
  logcase ftps winscp123 port=2121 user=winscp pass=winscp123 proto=ftp tls=1 answers=x
  logcase webdav winscp123 $DAV
  logcase s3 minioadmin123 $S3 -- "ls|/testbucket"
  logcase tunnel winscp123,jump456 host=freescp-e2e-sshd port=2222 user=winscp pass=winscp123 tunnel=127.0.0.1:2224:jumper:jump456
  logcase tunnelkey winscp123,keypass host=freescp-e2e-sshd port=2222 user=winscp pass=winscp123 tunnel=127.0.0.1:2224:jumper:keypass tunnelkey="$K/k_enc"
  if [ -n "$IP" ]; then
    logcase socks winscp123,ppass host=$IP port=2223 user=winscp pass=winscp123 proxy=socks5:127.0.0.1:11081:puser:ppass
    logcase httpproxy winscp123,ppass host=$IP port=2223 user=winscp pass=winscp123 proxy=http:127.0.0.1:13129:puser:ppass
  else skip "logging through a proxy: no non-localhost address"; fi
  [ "${E2E_HAVE_KBDINT:-0}" = 1 ] && logcase twofa pw-secret,246810 port=2231 user=twofa pass=pw-secret "answers=pw-secret|246810"
  # the password can be part of a proxy's command
  TPP=$(freeport)
  python3 "$(dirname "$0")/e2e/proxy.py" telnet $TPP "$LD/telnet.txt" > /dev/null 2>&1 & TPID=$!; sleep 1
  logcase telnetproxy winscp123,ppass-s3c $SSH proxy=telnet:127.0.0.1:$TPP:puser:ppass-s3c x.proxyLocalhost=1 "x.proxyTelnetCommand=connect %host %port as %user with %pass\\n"
  kill $TPID; wait $TPID 2>/dev/null
  logcase localproxy winscp123,ppass-s3c $SSH proxy=local:127.0.0.1:1:puser:ppass-s3c x.proxyLocalhost=1 "x.proxyLocalCommand=nc %host %port # %pass"
  logcase ftpaccount winscp123 $FTP x.ftpAccount=acc-s3cret
  run $SSH pass=not-the-one log="$LD/wrong.log" loglevel=2 -- ls
  chk "a password that is refused is not in it either" "[ $RC -eq 1 ] && [ -s $LD/wrong.log ] && $LS $LD/wrong.log not-the-one"
  fi

  if part logging-levels; then
  echo "== prefs: logging - files, levels, sizes"
  for l in -1 0 1 2; do run $SSH log="$LD/lev$l.log" loglevel=$l -- ls; done
  chk "Reduced, Normal, Debug 1, Debug 2: each says more" "[ $(sz $LD/lev-1.log) -gt 0 ] && [ $(sz $LD/lev-1.log) -lt $(sz $LD/lev0.log) ] && [ $(sz $LD/lev0.log) -lt $(sz $LD/lev1.log) ] && [ $(sz $LD/lev1.log) -lt $(sz $LD/lev2.log) ]"
  mkdir -p "$LD/pat"; ( umask 000; run $SSH log="$LD/pat/!S_!@_!Y!M!D-!T_!P_!!.log" logxml="$LD/pat/!S.xml" -- "mkdir|e2e-xml" ls "rm|e2e-xml" )
  chk "WinSCP's patterns in the name" "ls $LD/pat | grep -Eq '^winscp@127.0.0.1_127.0.0.1_$(date +%Y%m%d)-[0-9]{6}_[0-9]+_!\.log$'"
  chk "both logs are the user's alone, whatever the umask" "[ \"\$(for f in $LD/pat/*; do perm \$f; done | sort -u)\" = 600 ]"
  chk "the XML log is XML, with what was done" "python3 -c 'import sys,xml.dom.minidom as m; d=m.parse(sys.argv[1]); assert d.getElementsByTagName(\"mkdir\") and d.getElementsByTagName(\"rm\")' $LD/pat/winscp@127.0.0.1.xml"
  chk "times with milliseconds, in both" "grep -Eq '^\. [0-9-]{10} [0-9:]{8}\.[0-9]{3} ' $LD/pat/*.log && grep -Eq 'start=.[0-9-]{10}T[0-9:]{8}\.[0-9]{3}Z' $LD/pat/*.xml"
  echo old > "$LD/ap.log"; chmod 644 "$LD/ap.log"; cp "$LD/ap.log" "$LD/ov.log"
  run $SSH log="$LD/ap.log" -- ls; run $SSH log="$LD/ov.log" logappend=0 -- ls parallel
  chk "Append keeps what the file had, Overwrite does not; a file others could read is closed to them" "head -1 $LD/ap.log | grep -q '^old' && ! grep -q '^old' $LD/ov.log && [ $(perm $LD/ap.log) = 600 ]"
  chk "Overwrite: a second connection of the session does not empty the log of the first" "[ $(grep -c 'Session name:' $LD/ov.log) = 2 ]"
  run $SSH log="$LD/rot.log" loglevel=2 logmax=20000 logkeep=3 -- ls ls ls ls ls ls
  chk "rotated: no file larger than asked for, not more of them than asked for" "[ -f $LD/rot.log.1 ] && [ -f $LD/rot.log.3 ] && [ ! -e $LD/rot.log.4 ] && [ \"\$(for f in $LD/rot.log*; do [ \$(sz \$f) -le 20000 ] && [ \$(perm \$f) = 600 ] || echo bad; done)\" = '' ]"
  mkdir -p "$LD/ro"; chmod 555 "$LD/ro"; echo precious > "$LD/target"; ln -s "$LD/target" "$LD/link.log"; mkfifo "$LD/pipe.log"
  [ "$(id -u)" = 0 ] && rmdir "$LD/ro"           # (root can write everywhere)
  for f in "$LD/ro/x.log" "$LD/none/x.log" "$LD/link.log" "$LD/pipe.log" "$LD"; do
    printf data > "$W/lf.txt"; run $SSH log="$f" loglevel=1 -- "put|$W/lf.txt|/config" ls "rm|lf.txt"
    chk "a log that cannot be written (${f#$PD/}): said once, and everything works" "[ $RC -eq 0 ] && [ $(grep -c '^LOGFAILED' $OUT) = 1 ] && has \"LOGFAILED .*turned off\""
  done
  chk "... and the file behind a link is not touched" "[ \"\$(cat $LD/target)\" = precious ]"
  run $SSH logxml="$LD/none/x.xml" -- ls; chk "the same for the XML log" "[ $RC -eq 0 ] && has LOGFAILED"
  fi

  if part logging-page; then
  echo "== prefs: logging - the page"
  AC="WINSCP_AUTOCONNECT=127.0.0.1:2223:winscp:winscp123:sftp"; sclean
  setprefs "logEnabled=1;logLevel=Debug 1;logFile=$LD/gui/!S.log;logXml=1;logXmlFile=$LD/gui/!S.xml" ""
  mkdir -p "$LD/gui"; GL="$LD/gui/winscp@127.0.0.1"
  gui $AC WINSCP_UITEST="nav|right|/config"
  chk "set in Preferences, used after a restart" "[ $RC -eq 0 ] && grep -q 'Log level: Debug 1' $GL.log && [ -s $GL.xml ] && $LS $LD/gui winscp123"
  gui WINSCP_DIALOG_SET="preferences.logEnabled=0;preferences.logSensitive=1;preferences.logFile=/x" WINSCP_UITEST="prefs"; rm -f "$GL.log"
  gui $AC WINSCP_UITEST="nav|right|/config"; chk "Cancel changes nothing" "[ -s $GL.log ] && $LS $GL.log winscp123"
  rm -f "$GL.log"; gui $AC WINSCP_DIALOG_SET="preferences.logEnabled=0" WINSCP_DIALOG_ACCEPT=preferences WINSCP_UITEST="nav|right|/config;prefs;nav|right|/"
  chk "turned off: an open session stops at once" "[ -s $GL.log ] && grep -q 'config' $GL.log && ! tail -5 $GL.log | grep -q 'Opening directory \"/\"'"
  rm -f "$GL.log"; gui $AC WINSCP_DIALOG_SET="preferences.logEnabled=1" WINSCP_DIALOG_ACCEPT=preferences WINSCP_UITEST="prefs;nav|right|/config"
  chk "... turned on: it begins at once" "[ -s $GL.log ]"
  setprefs "logRotate=1;logMaxSize=lots" ""; chk "a size that is none is refused" "ghas \"'lots' is not a valid size\""
  gui $AC WINSCP_DIALOG_SET="preferences.logFile=$LD/none/x.log" WINSCP_DIALOG_ACCEPT=preferences WINSCP_UITEST="nav|right|/config;prefs;nav|right|/;wait|300;mainstatus"
  chk "a log that cannot be written: the window says so, the session stays" "ghas 'dialog. Logging: .*turned off' && ghas \"protocol='SFTP\""
  # Parallel transfers write a lot into a log that is rotated all the time, and its path is changed to one that cannot be written
  mkdir -p "$DATA/sshhome/e2e-prefs/ts" "$LD/rr"; for i in 1 2 3 4 5 6; do head -c 3000000 /dev/urandom > "$DATA/sshhome/e2e-prefs/ts/f$i.bin"; done
  CRASHED=0; GOT=0
  for k in 1 2 3 4 5; do
    sclean; setprefs "logEnabled=1;logLevel=Debug 2;logFile=$LD/rr/!S.log;logRotate=1;logMaxSize=3K;logDeleteOld=1;logMaxCount=2;transferLimit=3" ""; mkdir -p "$PD/rr$k"
    gui $AC WINSCP_DIALOG_SET="preferences.logFile=$LD/none/x.log" WINSCP_DIALOG_ACCEPT=preferences \
      WINSCP_UITEST="nav|left|$PD/rr$k;nav|right|/config/e2e-prefs/ts;setxfer|speed=2000;select|right|*;xfer|right|left;wait|600;prefs;waitidle"
    [ $RC -eq 0 ] || CRASHED=$((CRASHED+1)); for i in 1 2 3 4 5 6; do cmp -s "$PD/rr$k/f$i.bin" "$DATA/sshhome/e2e-prefs/ts/f$i.bin" && GOT=$((GOT+1)); done
  done
  chk "... in the middle of parallel transfers, five times: all 30 files arrive, nothing crashes" "[ $CRASHED -eq 0 ] && [ $GOT -eq 30 ]"
  sclean; setprefs "logEnabled=1;logLevel=Debug 2;logFile=$LD/m/!S.log" ""; mkdir -p "$LD/m"
  gui WINSCP_UITEST="savesite|e2e-log/x y|127.0.0.1:2223:winscp:winscp123|proxy-s3cret|tunnel-s3cret;master|set|M4ster-s3cret;connectsite|e2e-log/x y;mainstatus"
  chk "a saved site with a master password: neither is in a log" "ghas \"protocol='SFTP\" && $LS $LD/m winscp123 M4ster-s3cret proxy-s3cret tunnel-s3cret && $LS $FREESCP_LOG_DIR/freescp.log winscp123 M4ster-s3cret"
  chk "!S is the site's name" "[ -s \"$LD/m/e2e-log-x-y.log\" ]"
  fi

  if part interface; then
  echo "== prefs: interface, panel font, sizes, internal editor"
  sclean; PL="$PD/files"; mkdir -p "$PL"; head -c 1234567 /dev/zero > "$PL/a.bin"; head -c 999 /dev/zero > "$PL/b.bin"; printf 'x' > "$PL/c.bin"; printf 'one\ttwo\n' > "$PL/t.txt"
  gui WINSCP_UITEST="look"; chk "the default theme is the system's, as before" "ghas '^.look. window=light'"
  setprefs "theme=Dark" "look;nav|left|$PL;print|left"; chk "Dark: at once" "ghas '^.look. window=dark text=light'"
  chk "... in every part of the window, also those with a style sheet" "ghas 'mixed=<>'"
  gui WINSCP_UITEST="look"; chk "... and after a restart" "ghas '^.look. window=dark text=light'"
  gui WINSCP_DIALOG_SET="preferences.theme=Light" WINSCP_UITEST="prefs;look"; chk "Cancel leaves it" "ghas '^.look. window=dark'"
  setprefs "theme=Light" look; chk "Light: at once" "ghas '^.look. window=light text=dark'"
  setprefs "theme=Automatic" look; chk "Automatic: the system's again" "ghas '^.look. window=light'"
  sizes() { sed -n '/^\[panel left/,/^\[/p' "$GO" | grep -E '[abc]\.bin' | awk -F' \\| ' '{print $2}' | tr '\n' ';'; }
  gui WINSCP_UITEST="nav|left|$PL;print|left"; chk "sizes in kilobytes, as before" "[ \"\$(sizes)\" = '1,206 KB;1 KB;1 KB;' ]"
  gui WINSCP_DIALOG_SET="preferences.sizeFormat=Bytes" WINSCP_DIALOG_ACCEPT=preferences WINSCP_UITEST="nav|left|$PL;prefs;print|left"; chk "in bytes, at once" "[ \"\$(sizes)\" = '1,234,567;999;1;' ]"
  gui WINSCP_UITEST="nav|left|$PL;print|left"; chk "... and after a restart" "[ \"\$(sizes)\" = '1,234,567;999;1;' ]"
  setprefs "sizeFormat=Short format" "nav|left|$PL;print|left"; chk "short" "[ \"\$(sizes)\" = '1.17 MB;999 B;1 B;' ]"
  setprefs "sizeFormat=Kilobytes" ""
  gui WINSCP_DIALOG_DUMP=1 WINSCP_UITEST="look;prefs"; ROW0=$(sed -n 's/^\[look\].*row=//p' "$GO")
  FONT="$(sed -n 's/^\[field\] preferences.panelFont=<\([^>]*\)> items=<\(.*\)>$/\1|\2/p' "$GO" | awk -F'|' '{ for (i = 2; i <= NF; i++) if ($i != $1 && $i !~ /[^A-Za-z ]/) { print $i; exit } }')"
  if [ -z "$FONT" ]; then skip "panel font: this machine has one font only"; else
    gui WINSCP_DIALOG_SET="preferences.panelFontOwn=1;preferences.panelFont=$FONT;preferences.panelFontSize=22" WINSCP_DIALOG_ACCEPT=preferences WINSCP_UITEST="nav|left|$PL;select|left|b.bin;prefs;look;print|left"
    chk "a panel font of one's own ($FONT, 22): at once, with higher rows; the selection stays" "ghas \"^.look. .*font=$FONT 22 \" && [ \$(sed -n 's/^\\[look\\].*row=//p' $GO) -gt $ROW0 ] && ghas '^  . b.bin' && ghas '^  \\* *b.bin'"
    gui WINSCP_UITEST=look; chk "... and after a restart" "ghas \"^.look. .*font=$FONT 22 \""
    setprefs "panelFontOwn=0" look; chk "... and back" "[ \"\$(sed -n 's/^\\[look\\].*row=//p' $GO)\" = '$ROW0' ]"
  fi
  EF="nav|left|$PL;focus|left|t.txt;activate|left;edit|left|t.txt"
  gui WINSCP_UITEST="$EF;editlook;editinfo"; chk "the editor as before: tabulators of 8, no wrapping, UTF-8" "ghas 'tab=8 wrap=0' && ghas 'encoding=UTF-8 '"
  gui WINSCP_DIALOG_SET="preferences.editorWrap=1;preferences.editorTabSize=3;preferences.editorTextColor=#102030;preferences.editorBackground=#fffff0;preferences.editorEncoding=1;preferences.editorFontOwn=1;preferences.editorFontSize=17" \
    WINSCP_DIALOG_ACCEPT=preferences WINSCP_UITEST="$EF;prefs;editlook"
  chk "font, colors, tabulators, wrapping: at once in an open editor" "ghas ' 17 text=#102030 background=#fffff0 tab=3 wrap=1'"
  gui WINSCP_UITEST="$EF;editlook;editappend|señal;editsave"; chk "... and after a restart; the default encoding is what a plain text gets" "ghas ' 17 text=#102030 background=#fffff0 tab=3 wrap=1' && LC_ALL=C grep -q \$'se\\xf1al' $PL/t.txt"
  printf 'ma\xc3\xb1ana\n' > "$PL/t.txt"; gui WINSCP_UITEST="$EF;editinfo"; chk "... a file that is UTF-8 stays UTF-8" "ghas 'encoding=UTF-8 '"
  setprefs "editorTextColor=default;editorBackground=#101010" "$EF;editlook"; chk "a dark background alone: the text is light" "ghas 'text=#ffffff background=#101010'"
  fi

  if part window; then
  echo "== prefs: window - title, the last session, tabs, a lost session, renaming"
  TITLE() { sed -n 's/.* title=<\(.*\)> terminal=.*/\1/p' "$GO" | sed -n "${1}p"; }
  sclean; NT="nav|right|/config/logs;tabnames"
  gui $AC WINSCP_DIALOG_SET="preferences.pathFull=1" WINSCP_DIALOG_ACCEPT=preferences WINSCP_UITEST="$NT;prefs;tabnames"
  chk "the path in the title: short, as before; the full one at once" "[ \"\$(TITLE 1)\" = 'logs – winscp@127.0.0.1 – FreeSCP' ] && [ \"\$(TITLE 2)\" = '/config/logs – winscp@127.0.0.1 – FreeSCP' ]"
  setprefs "pathNone=1" ""; gui $AC WINSCP_UITEST="$NT"; chk "... or none, also after a restart" "[ \"\$(TITLE 1)\" = 'winscp@127.0.0.1 – FreeSCP' ]"
  gui WINSCP_DIALOG_DUMP=1 WINSCP_UITEST="prefs"; chk "at first: WinSCP's defaults" "ghas 'preferences.keepOpen=<1>' && ghas 'preferences.loginWhenNoSession=<1>' && ghas 'preferences.truncateTabs=<1>' && ghas 'preferences.silentDisconnect=<0>'"
  # (the Login dialog that comes is rendered and closed)
  last() { rm -f "$PD/shots/login.png"; gui $AC FREESCP_NEED_SESSION=1 WINSCP_DIALOG_SHOTS="$PD/shots" WINSCP_UITEST="closetab|0;until|9000|[needsession];tabs"; }
  last; chk "the last session closed: the Login dialog, and the window stays" "[ -s $PD/shots/login.png ] && ghas '^.needsession. stays'"
  setprefs "loginWhenNoSession=0" ""; last; chk "... or no dialog" "[ ! -e $PD/shots/login.png ] && ghas '^.needsession. stays'"
  setprefs "keepOpen=0" ""; last; chk "... or the end of the application" "[ $RC -eq 0 ] && [ ! -e $PD/shots/login.png ] && ghas '^.needsession. closed'"
  setprefs "loginWhenNoSession=1" ""; last; chk "... after the dialog has been closed without a login" "[ $RC -eq 0 ] && [ -s $PD/shots/login.png ] && ghas '^.needsession. closed'"
  # New Tab makes local ones: no dialog at the start, and the application must not take that for "no session", and end - nobody could change it back
  sclean; setprefs "keepOpen=0" ""; gui WINSCP_UITEST="menu|Tabs|New Local or Remote Tab|Default to Remote Tab"
  env -u WINSCP_NO_AUTOLOGIN WINSCP_SHOT= FREESCP_NEED_SESSION=1 "$APP" > "$GO" 2>&1 & P=$!; until_true 20 "ghas 'needsession'"; kill $P 2>/dev/null; wait $P 2>/dev/null; cp "$GO" "$OUT"
  chk "with New Tab for local tabs the application stays open at the start" "ghas '^.needsession. stays'"
  sclean; LO="until|9000|The connection to the server was lost"
  gui $AC WINSCP_IDLE_MS=100 WINSCP_QUERY_ANSWER=OK WINSCP_UITEST="dropsession;until|9000|[query];tabs"; chk "an idle session is lost: the message, as before" "ghas '^.query. The connection to the server was lost'"
  setprefs "silentDisconnect=1" ""; gui $AC WINSCP_IDLE_MS=100 WINSCP_UITEST="nav|right|/config/logs;dropsession;$LO;tabs;tabdo|reconnect;until|9000|Reconnected;tabs;tabnames"
  chk "... or without one: the tab is marked, Reconnect Session brings it back" "! ghas '^.query' && ghas '^.tabs. count=1 .* lost=<0>' && [ \"\$(grep -a '^.tabs' $GO | tail -1 | grep -c 'lost=<>')\" = 1 ]"
  mkdir -p "$PD/rn"; echo x > "$PD/rn/file.tar.gz"; sclean
  gui WINSCP_DIALOG_SET="preferences.renameWholeName=1" WINSCP_DIALOG_ACCEPT=preferences WINSCP_UITEST="nav|left|$PD/rn;renamefield|left|file.tar.gz;prefs;renamefield|left|file.tar.gz"
  chk "renaming selects the name without the extension, as before, or all of it" "[ \"\$(sed -n 's/^.renamefield. //p' $GO | tr '\\n' ' ')\" = '<file.tar> <file.tar.gz> ' ]"
  sclean; setprefs "workspaceAuto=1;workspaceDefault=e2e/ws" ""; chk "a workspace name that is none is refused" "ghas 'cannot contain' && [ -z \"\$(prefis workspace/autoName 2>/dev/null)\" ]"
  setprefs "workspaceAuto=1;workspaceDefault=e2e-ws" ""; gui $AC WINSCP_UITEST="closewindow"; gui WINSCP_UITEST="workspace|open|e2e-ws;tabs"
  chk "the default workspace name: under it the tabs are saved" "ghas '^.tabs. count=1'"
  sclean
  fi

  if part network; then
  echo "== prefs: network - active mode, the FTP port"
  PA=$(freeport); PB=$((PA+20))        # (some of them may be in use: the next one is taken)
  run $FTP passive=0 localports=$PA-$PB log="$LD/act.log" loglevel=1 -- ls
  chk "listening ports limited: the one told to the server is in the range, and it works" "[ $RC -eq 0 ] && python3 -c 'import re,sys; p=re.findall(r\"PORT \\d+,\\d+,\\d+,\\d+,(\\d+),(\\d+)\", open(sys.argv[1]).read()); assert p and all(int(sys.argv[2]) <= int(a)*256+int(b) <= int(sys.argv[3]) for a, b in p)' $LD/act.log $PA $PB"
  run $FTP passive=0 externalip=192.0.2.7 log="$LD/ext.log" loglevel=1 timeout=5 -- ls
  chk "another external address: that is what the server is told" "grep -q 'PORT 192,0,2,7,' $LD/ext.log && ! grep -q 'PORT 192,0,2,7,' $LD/act.log"
  sclean; setprefs "ipOwn=1;externalIp=192.0.2.8;portLimit=1;portMin=42000;portMax=42020;knockFtp=0;logEnabled=1;logFile=$LD/net/!S.log" ""; mkdir -p "$LD/net"
  gui WINSCP_AUTOCONNECT=127.0.0.1:21:winscp:winscp123:ftp WINSCP_AC_PASSIVE=0 WINSCP_UITEST="tabs"; chk "set in Preferences, used after a restart" "grep -q '192.0.2.8:42000-42020' $LD/net/*.log"
  setprefs "portMin=43000;portMax=42500" ""; chk "a range that ends before it begins is refused" "ghas 'larger than the last one' && [ \"\$(prefis network/portMin)\" = 42000 ]"
  for a in "300.1.1.1" "1.2.3" "a b" "x;y" "-a"; do setprefs "externalIp=${a%%;*}" ""; [ "$a" = "x;y" ] || chk "no address: $a" "ghas 'is not an IP address' && [ \"\$(prefis network/externalIp)\" = 192.0.2.8 ]"; setprefs "externalIp=192.0.2.8" ""; done
  setprefs "ipSystem=1;portLimit=0" ""; rm -f "$LD/net/"*.log; gui WINSCP_AUTOCONNECT=127.0.0.1:21:winscp:winscp123:ftp WINSCP_AC_PASSIVE=0 WINSCP_UITEST="tabs"; chk "... and off again" "[ -n \"\$(ls $LD/net)\" ] && ! grep -q '192.0.2.8' $LD/net/*.log"
  if (exec 3<>/dev/tcp/127.0.0.1/22) 2>/dev/null; then skip "knocking the FTP port: this computer has an SSH server on port 22"; else
    run host=127.0.0.1 port=22 user=u pass=p log="$LD/kn1.log" loglevel=1 -- ls; run host=127.0.0.1 port=22 user=u pass=p knock=0 log="$LD/kn0.log" loglevel=1 -- ls
    chk "SFTP refused: the FTP port is looked at, unless it is turned off" "grep -q 'Knocking FTP port' $LD/kn1.log && [ -s $LD/kn0.log ] && ! grep -q 'Knocking FTP port' $LD/kn0.log"
  fi
  sclean
  fi

  if part storage; then
  echo "== prefs: storage - the temporary directory"
  sclean; TD="$PD/tmp dir"; rm -rf "${TD:?}" "${R:?}"; mkdir -p "$TD" "$R/a/b"; echo one > "$R/a/b/one.txt"
  OF="nav|right|/config/e2e-prefs/a/b;dblclick|right|one.txt"; opened() { sed -n 's/^\[open\] //p' "$GO" | sed -n "${1}p"; }
  setprefs "doubleClick=Open" ""; setprefs "tempOwn=1;tempDirectory=$PD/none" ""; chk "a directory that does not exist is refused" "ghas \"The directory '$PD/none' does not exist\" && [ -z \"\$(prefis storage/tempDirectory 2>/dev/null)\" ]"
  gui $AC WINSCP_DIALOG_SET="preferences.tempOwn=1;preferences.tempDirectory=$TD" WINSCP_DIALOG_ACCEPT=preferences WINSCP_UITEST="$OF;prefs;$OF;tempobsolete"
  chk "one's own directory: used at once, by copies made from then on" "! opened 1 | grep -q '^$TD/' && opened 2 | grep -Eq '^$TD/freescp-[A-Za-z0-9]{6}/open/[0-9]+/one.txt\$'"
  chk "... the one in use is no old one; both are removed at the end" "ghas '^.tempobsolete. <>' && [ -z \"\$(ls -A '$TD')\" ] && [ ! -e \"\$(opened 1)\" ]"
  setprefs "tempAppendSession=1;tempAppendPath=1" ""; gui $AC WINSCP_UITEST="$OF"
  chk "with the session's name and the remote path in it" "opened 1 | grep -Eq '/open/1/winscp@127.0.0.1/config/e2e-prefs/a/b/one.txt\$'"
  # What a killed one leaves behind: found, asked about, deleted. Not what is still in use, nor what looks like it.
  # (not through tmo: that would be the process that is killed, and not the application)
  env $AC WINSCP_UITEST="$OF;until|60000|killed before" "$APP" > "$PD/holder.out" 2>&1 & HOLD=$!
  until_true 30 "grep -aq '^.open. ' '$PD/holder.out'"; HELD="$(ls "$TD")"
  mkdir -m 700 "$TD/freescp-abcdef"; echo precious > "$TD/freescp-abcdef/mine"; mkdir "$TD/freescp-notes"; ln -s "$R" "$TD/freescp-ghijkl"
  gui FREESCP_TEMP_CLEANUP=yes WINSCP_UITEST="barlayout;tempobsolete"; chk "one that is in use, or was not made by this version: neither offered nor touched" "! ghas 'past temporary folders' && [ -n '$HELD' ] && [ -e '$TD/$HELD/.in-use' ] && [ -s '$TD/freescp-abcdef/mine' ]"
  kill -9 $HOLD; wait $HOLD 2>/dev/null; until_true 5 "! kill -0 $HOLD 2>/dev/null"
  gui FREESCP_TEMP_CLEANUP=no WINSCP_UITEST="until|9000|past temporary folders"; chk "left behind by a crash: asked about; No keeps it" "ghas 'Do you want to delete past temporary folders' && ghas '$HELD' && [ -d '$TD/$HELD' ]"
  setprefs "tempCleanup=0" ""; gui FREESCP_TEMP_CLEANUP=yes WINSCP_UITEST="barlayout;tempobsolete"; chk "... nothing, if that is not wanted" "! ghas 'past temporary folders' && [ -d '$TD/$HELD' ]"
  setprefs "tempCleanup=1" ""; gui FREESCP_TEMP_CLEANUP=yes WINSCP_UITEST="until|9000|past temporary folders;tempobsolete"
  chk "... Yes deletes it, and only it" "ghas '^.tempobsolete. <>' && [ ! -e '$TD/$HELD' ] && [ -s '$TD/freescp-abcdef/mine' ] && [ -d '$TD/freescp-notes' ] && [ -s $R/a/b/one.txt ]"
  # the chosen directory is gone (a disk that is not connected): said, and nothing is put elsewhere
  rm -rf "${TD:?}"; gui $AC WINSCP_UITEST="$OF;until|5000|Cannot create temporary"; chk "the directory is gone: said so" "ghas \"Cannot create temporary directory '$TD'\" && [ -z \"\$(opened 1)\" ]"
  gui WINSCP_DIALOG_SET="preferences.theme=Light" WINSCP_DIALOG_ACCEPT=preferences WINSCP_UITEST="prefs;look"; chk "... other preferences can be changed all the same" "[ \"\$(prefis interface/theme)\" = 1 ] || [ \"\$(prefis interface/theme)\" = true ]"
  sclean
  echo "== prefs: drag & drop - space for the copies (Linux)"
  DU="nav|right|/config/e2e-prefs/a/b;select|right|one.txt;dragwait|9000;dragurls"
  gui $AC WINSCP_UITEST="$DU"; chk "enough: no question" "! ghas 'Too little space' && ghas '^.dragurls. </.*one.txt>'"
  gui $AC FREESCP_TEMP_FREE=3 WINSCP_UITEST="$DU;waitidle;dragurls"; chk "too little: asked; Yes downloads, to be dragged again" "ghas 'Too little space on temporary drive' && ghas '^.dragurls. <>' && ghas '^.dragurls. </.*one.txt>'"
  gui $AC FREESCP_TEMP_FREE=3 WINSCP_MESSAGE_CANCEL=1 WINSCP_UITEST="$DU;queueprint"; chk "... No downloads nothing" "ghas 'Too little space' && ! ghas 'one.txt=' && ! ghas '^.dragurls. </'"
  gui FREESCP_DRAG_COPIES=1 WINSCP_DIALOG_SET="preferences.warnTempSpace=0" WINSCP_DIALOG_ACCEPT=preferences WINSCP_UITEST="prefs"
  gui $AC FREESCP_TEMP_FREE=3 WINSCP_UITEST="$DU"; chk "... or never asked" "! ghas 'Too little space' && ghas '^.dragurls. </.*one.txt>'"
  sclean; rm -rf "${R:?}"
  fi

  if part double; then
  echo "== prefs: double-click, inaccessible directories, confirmations, beep, queue list"
  sclean; R="$DATA/sshhome/e2e-prefs"; RB="$DATA/run"
  rm -rf "${R:?}" "$PD/to"; mkdir -p "$R" "$PD/to"; echo remote > "$R/r.txt"; head -c 3000000 /dev/urandom > "$R/slow.bin"
  NV="nav|right|/config/e2e-prefs;nav|left|$PD/to"
  gui $AC WINSCP_UITEST="$NV;dblclick|right|r.txt;editinfo"; chk "double-click edits, as before" "ghas 'editor. encoding=' && ! ghas '^.open'"
  gui $AC WINSCP_DIALOG_SET="preferences.doubleClick=Open" WINSCP_DIALOG_ACCEPT=preferences WINSCP_UITEST="$NV;prefs;dblclick|right|r.txt;editinfo"
  chk "Open: at once" "ghas '^.open. /.*r.txt' && ghas 'editor. none'"
  gui $AC WINSCP_UITEST="$NV;dblclick|right|r.txt"; chk "... and after a restart" "ghas '^.open. /.*r.txt'"
  setprefs "doubleClick=Copy" ""
  gui $AC WINSCP_DIALOG_SHOTS="$PD/shots" WINSCP_UITEST="$NV;dblclick|right|r.txt;waitidle"; chk "Copy: asks first (Cancel copies nothing)" "[ -s $PD/shots/copy.png ] && [ ! -e $PD/to/r.txt ]"
  gui $AC WINSCP_DIALOG_ACCEPT=copy WINSCP_UITEST="$NV;dblclick|right|r.txt;waitidle"; chk "... OK copies, the original stays" "cmp -s $PD/to/r.txt $R/r.txt"
  setprefs "confirmDoubleClickCopy=0" ""; rm -f "$PD/to/r.txt" "$PD/shots/copy.png"
  gui $AC WINSCP_DIALOG_SHOTS="$PD/shots" WINSCP_UITEST="$NV;dblclick|right|r.txt;waitidle"; chk "Copy without asking" "[ ! -e $PD/shots/copy.png ] && cmp -s $PD/to/r.txt $R/r.txt"

  # (/root there is root's alone)
  gui $AC WINSCP_UITEST="nav|right|/;print|right"; chk "directories that cannot be entered are shown, as before" "ghas ' root/' && ghas ' etc/'"
  gui $AC WINSCP_DIALOG_SET="preferences.showInaccessible=0" WINSCP_DIALOG_ACCEPT=preferences WINSCP_UITEST="hidden|1;nav|right|/;prefs;print|right;status|right"
  chk "... or not: only that one is gone, and counted as hidden" "! ghas ' root/' && ghas ' etc/' && ghas ' home/' && ghas ' init' && ghas '1 hidden'"

  sclean; DR="$NV;clearsel|right;select|right|r.txt;drop|right|left"; rm -f "$PD/to/r.txt"
  gui $AC WINSCP_UITEST="$DR;waitidle"; chk "dropping on the other panel copies without a question, as before" "cmp -s $PD/to/r.txt $R/r.txt"
  setprefs "confirmDrop=1" ""; rm -f "$PD/to/r.txt"
  gui $AC WINSCP_UITEST="$DR;waitidle"; chk "Drag & drop operations confirmed: Cancel copies nothing" "[ $RC -eq 0 ] && [ ! -e $PD/to/r.txt ]"
  gui $AC WINSCP_DIALOG_ACCEPT=copy WINSCP_UITEST="$DR;waitidle"; chk "... OK copies" "cmp -s $PD/to/r.txt $R/r.txt"

  setprefs "confirmClosing=0" ""; gui $AC WINSCP_UITEST="closewindow"; chk "closing with a session open: no question, if one does not want it" "ghas 'closewindow. closed' && ! ghas 'Terminate'"
  setprefs "confirmClosing=1" ""
  gui $AC WINSCP_MESSAGE_CANCEL=1 WINSCP_UITEST="closewindow;mainstatus"; chk "confirmed: WinSCP's question, Cancel keeps everything" "ghas \"Terminate session 'winscp@127.0.0.1' and close application without saving a workspace?\" && ghas 'closewindow. stays' && ghas \"protocol='SFTP\""
  gui $AC WINSCP_UITEST="connect|127.0.0.1:21:winscp:winscp123:ftp;closewindow"; chk "... with several" "ghas 'Terminate all sessions and close application without saving a workspace?' && ghas 'closewindow. closed'"
  gui WINSCP_UITEST="closewindow"; chk "... none without a session" "! ghas Terminate && ghas 'closewindow. closed'"

  SLOW="$NV;setxfer|speed=1000;clearsel|right;select|right|slow.bin;xfer|right|left;waitidle;wait|1500"
  rm -f "$PD/to/slow.bin"; gui $AC WINSCP_UITEST="$SLOW"; chk "no beep, as before" "cmp -s $PD/to/slow.bin $R/slow.bin && ! ghas '^.beep'"
  setprefs "beep=1;beepAfter=1" ""; rm -f "$PD/to/slow.bin"; gui $AC WINSCP_UITEST="$SLOW"; chk "a beep when a transfer of 3 s ends, for more than 1 s" "[ \$(grep -c '^.beep' $GO) = 1 ]"
  setprefs "beep=1;beepAfter=60" ""; rm -f "$PD/to/slow.bin"; gui $AC WINSCP_UITEST="$SLOW"; chk "... not for more than 60 s" "cmp -s $PD/to/slow.bin $R/slow.bin && ! ghas '^.beep'"

  sclean; QX="clearsel|right;select|right|r.txt;xfer|right|left;queueview;waitidle"
  rm -f "$PD/to/r.txt"; gui $AC WINSCP_UITEST="$NV;queueview;$QX;wait|600;queueview;queue|clear;queueview"
  chk "the queue list: shown when a transfer starts, keeps it, hidden when empty - as before" "[ \"\$(grep '^.queueview' $GO | tr '\\n' ' ')\" = '[queueview] hidden rows=0 [queueview] shown rows=1 [queueview] shown rows=1 [queueview] hidden rows=0 ' ]"
  setprefs "queueShow=1;queueKeep=Never" "queueview"; chk "Show: at once, also when empty" "ghas '^.queueview. shown rows=0'"
  rm -f "$PD/to/r.txt"; gui $AC WINSCP_UITEST="$NV;$QX;wait|600;queueview"; chk "Never: a completed transfer goes at once, the list stays" "[ \"\$(grep '^.queueview' $GO | tail -1)\" = '[queueview] shown rows=0' ] && cmp -s $PD/to/r.txt $R/r.txt"
  setprefs "queueHide=1" ""; rm -f "$PD/to/r.txt"; gui $AC WINSCP_UITEST="$NV;$QX"; chk "Hide: not even while transfers run" "ghas '^.queueview. hidden' && ! ghas '^.queueview. shown' && cmp -s $PD/to/r.txt $R/r.txt"
  gui WINSCP_UITEST="menu|Options|Queue|Show"; gui WINSCP_UITEST="queueview"; chk "Options > Queue > Show is the same setting, and is kept" "ghas '^.queueview. shown rows=0'"
  setprefs "queueHide=1" "queueview"; chk "...so Preferences have the last word" "ghas '^.queueview. hidden'"
  setprefs "confirmResume=0;queueAutoPopup=0;panelSearch=2" ""; gui WINSCP_DIALOG_DUMP=1 WINSCP_UITEST="prefs"
  chk "Trans&fer resuming, prompts of the queue, incremental search: kept" "ghas 'preferences.panelSearch=<All columns>' && [ \"\$(prefis prefs/confirmResume) \$(prefis queue/autoPopup)\" = 'false false' ]"
  setprefs "confirmResume=1;queueAutoPopup=1;panelSearch=0" ""; chk "...and turned on again" "[ \"\$(prefis prefs/confirmResume) \$(prefis queue/autoPopup)\" = 'true true' ]"
  chmod 000 "$R/r.txt"; setprefs "queueHideWhenEmpty=1" ""; $C1 chown root /config/e2e-prefs/r.txt; rm -f "$PD/to/r.txt"
  gui $AC WINSCP_UITEST="$NV;$QX;wait|600;queueview;queueprint"; chk "a failed one stays, and with it the list" "[ \"\$(grep '^.queueview' $GO | tail -1)\" = '[queueview] shown rows=1' ] && ghas 'r.txt=failed'"
  setprefs "queueKeep=15 seconds" ""; echo again > "$R/s.txt"
  gui $AC WINSCP_UITEST="$NV;clearsel|right;select|right|s.txt;xfer|right|left;waitidle;wait|9000;queueview;wait|8000;queueview"; chk "15 seconds: there after 9, gone after 17" "[ \"\$(grep '^.queueview' $GO | tr '\\n' ' ')\" = '[queueview] shown rows=1 [queueview] hidden rows=0 ' ]"
  $C1 rm -rf /config/e2e-prefs
  fi

  if part synchronization; then
  echo "== prefs: the synchronization summary, the separate shell session"
  sclean; mkdir -p "$R" "$PD/sy"; echo one > "$PD/sy/one.txt"
  SY="nav|left|$PD/sy;nav|right|/config/e2e-prefs;sync|left"; SA="WINSCP_DIALOG_SET=synchronize.remote=1 WINSCP_DIALOG_ACCEPT=synchronize,checklist"
  gui $AC $SA WINSCP_UITEST="$SY"; chk "synchronizing ends with a summary, as before" "ghas 'dialog. Synchronize: Synchronization was completed' && [ -s $R/one.txt ]"
  setprefs "syncSummary=0;beep=1;beepAfter=0" ""; echo two > "$PD/sy/two.txt"
  gui $AC $SA WINSCP_UITEST="$SY"; chk "... or without one; and with a beep" "! ghas 'dialog. Synchronize:' && ghas '^.beep' && [ -s $R/two.txt ]"
  CU="nav|right|/config/e2e-prefs;customadd|e2ePwd|show|pwd;custom|right|e2ePwd"
  sclean; gui $AC WINSCP_UITEST="$CU"; chk "a separate shell session is asked about, as before" "ghas 'dialog. Do you want to open a separate shell session' && ghas '/config/e2e-prefs'"
  sclean; setprefs "confirmShell=0" ""; gui $AC WINSCP_UITEST="$CU"; chk "... or opened without asking" "! ghas 'dialog. Do you want' && ghas 'result. /config/e2e-prefs'"
  fi

  if part colors; then
  echo "== prefs: file colors"
  sclean; FC="$R/fc"; FL="$PD/fc"
  for d in "$FC" "$FL"; do mkdir -p "$d/node_modules" "$d/src"; for n in a.php config.php b.jpg .hid.php plain.txt; do echo x > "$d/$n"; done; head -c 2000000 /dev/zero > "$d/big.txt"; done
  FN="nav|left|$FL;nav|right|/config/e2e-prefs/fc"; col() { sed -n 's/^\[colors\] \(.*\) |.*/\1/p' "$GO" | sed -n "${1}p"; }
  # addcolor <mask> <color> : as the user does it (before the selected one, which is the first)
  addcolor() { gui WINSCP_DIALOG_SET="preferences.fileColorAdd=1;filecolor.mask=$1;filecolor.color=$2" WINSCP_DIALOG_ACCEPT=preferences,filecolor WINSCP_DIALOG_SHOTS="$PD/shots" WINSCP_UITEST="prefs"; }
  gui $AC WINSCP_UITEST="$FN;colors|left;colors|right"; chk "no colors, as before" "[ -z \"$(col 1)$(col 2)\" ] && ghas '^.colors'"
  addcolor "*.php" "#b00000"; addcolor "*>1M" "#7000a0"; addcolor "config.*" "#006000"; addcolor "node_modules/" "#0040c0"
  gui $AC WINSCP_UITEST="hidden|1;$FN;colors|left;colors|right"
  WANT="node_modules=#0040c0 a.php=#b00000 big.txt=#7000a0 config.php=#006000"
  chk "colors by name, size and directory, the first mask that matches wins, in both panels" "[ \"\$(col 1 | sed 's/ *.hid.php=[^ ]*//')\" = '$WANT' ] && [ \"\$(col 2 | sed 's/ *.hid.php=[^ ]*//')\" = '$WANT' ]"
  chk "a hidden file has the color, dimmed, and can be read" "[ \"\$(col 1 | grep -o '.hid.php=[^ ]*')\" != '.hid.php=#b00000' ] && col 1 | grep -q '.hid.php=' && awk '/least contrast/ { if (\$NF < 3) exit 1 }' $GO"
  gui $AC WINSCP_UITEST="dark;$FN;colors|left;shot|$PD/shots/fc-dark.png"; chk "dark: the same files, colors that can be read there" "[ \"\$(col 1 | sed 's/=[^ ]*//g')\" = 'node_modules .hid.php a.php big.txt config.php' ] && awk '/least contrast/ { if (\$NF < 3) exit 1 }' $GO && ! ghas 'a.php=#b00000'"
  gui WINSCP_UITEST="nav|left|$FL;colors|left;dark;wait|100;colors|left"; chk "... also when the theme changes while they are shown" "[ -n \"\$(col 1)\" ] && [ \"\$(col 1)\" != \"\$(col 2)\" ]"
  gui WINSCP_DIALOG_SET="preferences.fileColorRemove=1" WINSCP_UITEST="prefs;nav|left|$FL;colors|left"; chk "Cancel removes nothing" "col 1 | grep -q node_modules"
  gui WINSCP_DIALOG_SET="preferences.fileColorDown=1;preferences.fileColorDown=1;preferences.fileColorDown=1;preferences.fileColorUp=1;preferences.fileColorUp=1;preferences.fileColorRemove=1" WINSCP_DIALOG_ACCEPT=preferences WINSCP_UITEST="nav|left|$FL;prefs;colors|left"
  chk "Up, Down, Remove: at once" "! col 1 | grep -q node_modules && col 1 | grep -q 'config.php=#006000'"
  sclean; addcolor "/config/e2e-prefs/fc/*.php" "#b00000"; gui $AC WINSCP_UITEST="$FN;colors|left;colors|right"
  chk "a mask with a path: only there" "[ -z \"\$(col 1)\" ] && col 2 | grep -q 'a.php=#b00000'"
  sclean; addcolor "* | *.php" "#b00000"; gui WINSCP_UITEST="nav|left|$FL;colors|left"; chk "a mask with an exception" "col 1 | grep -q 'b.jpg=' && ! col 1 | grep -q 'php='"
  sclean; addcolor "*>12zz" "#b00000"; chk "a mask that is none is refused and not kept" "ghas 'dialog. File color:'"
  gui WINSCP_UITEST="nav|left|$FL;colors|left"; chk "... and colors nothing" "ghas '^.colors' && [ -z \"\$(col 1)\" ]"
  mkdir -p "$PD/many"; ( cd "$PD/many" && seq -f 'f%05g.txt' 1 6000 | xargs touch ); sclean; for m in 1 2 3; do addcolor "*x$m*; *.a$m; /none/*.b$m" "#b0000$m"; done
  T0=$(date +%s); gui WINSCP_UITEST="nav|left|$PD/many;refresh|left;refresh|left"; chk "a directory with 6000 files is not slow because of them" "[ $RC -eq 0 ] && [ $(( $(date +%s) - T0 )) -le 8 ]"
  $C1 rm -rf /config/e2e-prefs
  sclean; unset QT_QPA_PLATFORM WINSCP_NO_AUTOLOGIN
  fi
fi

turn

#==============================================================================================
if want explorer; then
  # parts: looks without panel keyboard download upload needs synchronize session switching links
  DK=Ctrl+T; [ "$(uname)" = Darwin ] && DK=Ctrl+K             # Download (Cmd+T opens a tab on a Mac)
  GO="$W/gui.out"; SH="${W:?}/expshots"; rm -rf "$SH"; mkdir -p "$SH"; export QT_QPA_PLATFORM=offscreen WINSCP_NO_AUTOLOGIN=1
  gui() { tmo 120 env "$@" "$APP" > "$GO" 2>&1; RC=$?; cp "$GO" "$OUT"; }
  ghas() { grep -aq -- "$1" "$GO"; }
  names() { awk -v side="$1" '$0 ~ "panel " side {p=1; next} /^\[/{p=0} p { if ($1 == "*") print $2; else print $1 }' "$GO" | tr '\n' ','; }
  sclean() { if [ "$(uname)" = Darwin ]; then defaults delete "${DOM:?}" >/dev/null 2>&1; else rm -f "${HOME:?}/.config/${ORG:?}/WinSCP.conf"; fi; true; }
  # settings of its own, with the Explorer interface from the next start on
  xclean() { sclean; gui WINSCP_UITEST="setting|interface/explorer|true"; }
  X="${W:?}/exp"; H="${DATA:?}/sshhome/e2e-exp"; R=/config/e2e-exp; AC="WINSCP_AUTOCONNECT=127.0.0.1:2223:winscp:winscp123:sftp"; N="go|right|$R"
  fix() { rm -rf "${X:?}" "${H:?}"; mkdir -p "$X/up" "$X/down" "$H/sub/deep" "$H/other"; echo "remote a" > "$H/a.txt"; echo "remote b" > "$H/b.txt"; echo "in sub" > "$H/sub/s.txt"; echo hid > "$H/.hidden"; chmod -R 777 "$H"; }
  xclean; fix; HM="$(cd "${TMPDIR:-/tmp}" && pwd)"

  if part looks; then
  echo "== explorer: large and small icons, the list"
  for i in $(seq -w 1 30); do echo $i > "$H/file$i.txt"; done; mkdir "$H/a folder"; echo l > "$H/a rather long name that does not fit below an icon.txt"; settle
  look() { sed -n 's/^.tiles. //p' "$GO"; }; at() { look | sed -n "$1p"; }
  gui $AC WINSCP_UITEST="$N;tiles;menu|View|Large Icons;tiles;tiles|key|Down;tiles|key|Right;tiles|click|file07.txt;tiles|key|Shift+Right;shot|$SH/look-large.png;menu|View|List;tiles;tiles|key|End;tiles|key|Left;tiles|click|file02.txt|file04.txt;shot|$SH/look-list.png"
  chk "the details are what it starts with" "at 1 | grep -q '^3 columns=1 '"
  chk "large icons: several in a line; the arrows go in all four directions" "at 2 | grep -Eq '^0 columns=([5-9]|1[0-9]) lines=[2-9]' && [ \"\$(at 3 | grep -o 'focused=<[^>]*>')\" != \"\$(at 2 | grep -o 'focused=<[^>]*>')\" ]"
  chk "...a click marks the one under the mouse, Shift the next one, too" "at 5 | grep -q 'marked=<file07.txt>' && at 6 | grep -q 'marked=<file07.txt,file08.txt>'"
  chk "the list: in columns; End is the last one" "at 7 | grep -Eq '^2 columns=[2-9]' && at 8 | grep -q 'focused=<file30.txt>' && ! at 9 | grep -q 'focused=<file30.txt>'"
  chk "...marked with the mouse, from beside the files" "at 10 | grep -q 'file04.txt'"
  gui $AC WINSCP_UITEST="$N;tiles;menu|View|Small Icons;tiles;shot|$SH/look-small.png;select|right|file03.txt;nav|right|$R/sub;tiles;menu|View|Details;tiles"
  chk "it is remembered; another directory, and back to the details" "at 1 | grep -q '^2 ' && at 2 | grep -Eq '^1 columns=[2-9]' && at 3 | grep -q '^1 ' && at 4 | grep -q '^3 columns=1 '"
  for i in $(seq -w 31 200); do echo $i > "$H/file$i.txt"; done; settle
  for v in "Large Icons" "Small Icons" List; do
    gui $AC WINSCP_UITEST="$N;resize|700x420;menu|View|$v;tiles|key|End;tiles;resize|701x420;tiles;tiles|click|file199.txt;tiles"
    chk "$v: the last file is seen, and the list does not jump when it is resized or clicked in" "P=\"\$(at 2 | grep -o 'at=.*')\"; [ \"\$P\" != 'at=0,0' ] && [ \"\$P\" = \"\$(at 1 | grep -o 'at=.*')\" ] && [ \"\$P\" = \"\$(at 3 | grep -o 'at=.*')\" ] && [ \"\$P\" = \"\$(at 5 | grep -o 'at=.*')\" ] && at 5 | grep -q 'marked=<file'"
  done
  xclean; fix; settle
  fi

  if part without; then
  echo "== explorer: without a session"
  gui WINSCP_DIALOG_SHOTS=$SH WINSCP_MESSAGE_OK=1 WINSCP_UITEST="wait|100;panels;whichpanel;bars;menu|Files;menu|Commands;menu|View;clashes;press|Ctrl+D;say;press|Ctrl+Shift+E;say;press|$DK;say;press|Ctrl+S;say;press|Ctrl+U;say;press|F3;say;press|Ctrl+O;say;press|Ctrl+B;say;press|Ctrl+V;say;press|F5;press|Del;press|Ctrl+\\;panels;address;shot|$SH/exp-off.png"
  chk "only the remote panel, and it is off; the local one is not there" "ghas '^.panels. left=hidden right=off' && ghas '^.whichpanel. active=right'"
  chk "every command that needs a session is gray" "ghas 'RemoteBack- RemoteForward- | RemoteParentDir- RemoteRootDir- RemoteHomeDir- RemoteRefresh- | RemoteFindFiles+text- | RemoteCopy+text- | RemoteEdit+text- CurrentOpen- RemoteDelete- RemoteProperties+text- RemoteRename- | New+text- Console- | Synchronize- FullSynchronize+text-' && ghas 'menu Files. -New(.*-Open, -Edit, .*-Delete, -Rename, -Properties, -Calculate.*-Download, -Download and Delete, -Duplicate, -Move To, -Copy to Clipboard, -Paste.*-Close Tab, Quit\$' && ghas 'menu Commands. -Keep Remote.*, -Synchronize, -Find Files, .*-Add Path.*-Copy Path.*-Open Terminal, -Clear Caches\$'"
  chk "their keys do nothing but say so: no dialog, no folder made anywhere" "[ \$(grep -ac '^.say. Connect a remote session first' $GO) -ge 8 ] && ! ghas '^.dialog.' && ! ls $SH | grep -Eq '^(findfiles|find|synchronize|opendir|addbookmark|keepuptodate).png'"
  chk "no key is used twice" "ghas '^.clashes. keys=<>'"
  gui WINSCP_DIALOG_DUMP=1 WINSCP_DIALOG_SHOTS=$SH WINSCP_UITEST="cliptext|sftp://someone@127.0.0.1:2223/;menu|Files|Paste from Clipboard;cliptext|/tmp;menu|Files|Paste from Clipboard;press|Ctrl+V;say"
  chk "a URL can be pasted: the Login dialog; a path cannot" "ghas 'field. login.*someone' && ghas 'Paste from Clipboard disabled' && ghas 'say. Connect a remote'"
  fi

  if part panel; then
  echo "== explorer: the panel, the address bar, the tree"
  gui $AC WINSCP_UITEST="hidden|1;$N;wait|100;panels;whichpanel;activate|left;whichpanel;bars;address;tree|right;print|right;paths;hidden|0;panels;tree|right;shot|$SH/exp-on.png;say"
  chk "the list has the keyboard, the local side cannot become active" "[ \$(grep -ac '^.whichpanel. active=right keyboard=right' $GO) = 2 ]"
  chk "the status line is in the status bar, with what is hidden" "ghas 'panels. left=hidden right=shown status=<0 B of .* in 0 of 5 | >' && ghas 'in 0 of 4 | 1 hidden>'"
  chk "address bar and tree show where the panel is; the way there is open, its folders are listed" "ghas '^.address. <$R> panel=<$R>' && ghas '^.tree right. / <root>+; config+;.*  e2e-exp-\\*; '"
  chk "what the selection allows can be pressed, the rest is gray" "ghas 'RemoteBack RemoteForward- | RemoteParentDir RemoteRootDir RemoteHomeDir RemoteRefresh | RemoteFindFiles+text | RemoteCopy+text- '"
  gui $AC WINSCP_MESSAGE_OK=1 WINSCP_UITEST="$N;address|sub/deep;tree|right;address|/config/e2e-nope;address|..;address|$R;tree|right|click|$R/sub;paths;tree|right|open|/config;up|right;barpress|Back;paths;barpress|Forward;paths;barpress|Root Directory;paths;tree|right;mkdir|right|made"
  chk "a path typed: relative, one that is not there (an error, the panel stays), absolute" "ghas '^.address. <$R/sub/deep>' && ghas '/config/e2e-nope' && ghas '^.address. <$R/sub> ' && ghas '^.address. <$R> '"
  chk "a click in the tree goes there; Back, Forward, Root Directory" "[ \"\$(sed -n 's/^.paths. left=.* right=<\(.*\)> sync.*/\1/p' $GO | tr '\n' ' ')\" = '$R/sub $R/sub $R / ' ]"
  chk "a folder opened in the tree is read, the panel stays where it was" "grep -a '^.tree right. ' $GO | tail -1 | grep -q '/ <root>+\*;.* config'"
  gui $AC WINSCP_UITEST="$N;tree|right|open|/;mkdir|right|made;tree|right|open|$R;tree|right|close|$R;press|Ctrl+Alt+T;tree|right"
  chk "...and a folder made afterwards is in the server's directory of the panel, not of the tree" "[ -d $H/made ] && ghas 'e2e-exp+\*;   made-;   other-' && ghas '^.tree right. hidden'"
  gui WINSCP_UITEST="menu|View;menu|View|Tree"; chk "the tree stays hidden at the next start" "ghas 'menu View. .*, Tree, Go To('"
  rmdir "$H/made"
  gui $AC WINSCP_UITEST="$N;tree|right|open|/;tree|right|open|/root;tree|right;print|right;mkdir|right|here"
  chk "a folder that cannot be read: an error, it does not look empty; the session stays in the panel's directory" "ghas 'dialog. Error: .*/root' && grep -a '^.tree right' $GO | tail -1 | grep -q '; root-;' && [ -d $H/here ]"
  rmdir "$H/here"
  fi

  if part keyboard; then
  echo "== explorer: with the keyboard in the tree"
  gui $AC WINSCP_UITEST="$N;menu|View"; chk "the speed limit is in the Queue menu, gray while nothing is transferred" "ghas 'Queue(.*-Speed'"
  gui $AC WINSCP_MESSAGE_OK=1 WINSCP_UITEST="$N;tree|right|click|$R/sub;press|Del;say;press|F2;wait|300;print|right"
  chk "Delete in the tree does not delete the file the list stands on" "[ -f $H/sub/s.txt ] && [ -d $H/sub ] && ghas 'say. No files selected' && ! ghas '^.dialog. Delete'"
  fi

  if part download; then
  echo "== explorer: Download"
  # for each protocol: what arrives, and what is on the server afterwards
  for e in "sftp|127.0.0.1:2223:winscp:winscp123:sftp|$R|$H" "scp|127.0.0.1:2223:winscp:winscp123:scp|$R|$H" "ftp|127.0.0.1:21:winscp:winscp123:ftp|/home/winscp/e2e-exp|$DATA/ftphome/e2e-exp" "no queue|127.0.0.1:2231:twofa:pw-secret:sftp|/e2e-exp|$DATA/kbroot/e2e-exp"; do
    IFS='|' read -r name ac rd rh <<< "$e"
    [ "$name" != "no queue" ] || [ "${E2E_HAVE_KBDINT:-0}" = 1 ] || { skip "explorer without a queue (asyncssh)"; continue; }
    P="WINSCP_AUTOCONNECT=$ac"; Q="WINSCP_PROMPT_ANSWERS=pw-secret|246810"; xclean; fix
    if [ "$rh" != "$H" ]; then rm -rf "${rh:?}"; mkdir -p "$rh"; cp -Rp "$H/." "$rh/"; chmod -R 777 "$rh"; fi
    gui "$P" "$Q" WINSCP_DIALOG_ACCEPT=copy WINSCP_COPY_TARGET="$X/down" WINSCP_UITEST="go|right|$rd;select|right|a.txt, sub;press|$DK;waitidle;panels;print|right"
    chk "$name: into the directory of the dialog; the server keeps its files" "cmp -s $rh/a.txt $X/down/a.txt && [ \"\$(cat $X/down/sub/s.txt)\" = 'in sub' ] && [ -f $rh/sub/s.txt ] && [ ! -e $X/down/b.txt ] && ghas 'last local=<$X/down>'"
    echo "mine, and longer" > "$X/down/a.txt"; touch -t 202001010101 "$X/down/a.txt"
    gui "$P" "$Q" WINSCP_DIALOG_ACCEPT=copy WINSCP_DIALOG_DUMP=1 "FREESCP_ASK=No" WINSCP_UITEST="go|right|$rd;select|right|a.txt, b.txt;press|$DK;waitidle"
    chk "$name: the next start proposes that directory; a file there is asked about, No keeps it" "ghas 'field. copy.target=<$X/down/[*].[*]>' && [ \"\$(cat $X/down/a.txt)\" = 'mine, and longer' ] && cmp -s $rh/b.txt $X/down/b.txt && [ \$(grep -ac '^.ask. [OD]' $GO) = 1 ]"
    gui "$P" "$Q" WINSCP_DIALOG_ACCEPT=copy "FREESCP_ASK=No;Yes" WINSCP_UITEST="setxfer|mask=^ *.hid;go|right|$rd;mkdir|right|m;select|right|a.txt, b.txt;menu|Files|Download and Delete;waitidle;queueprint"
    chk "$name: Download and Delete: what was kept here stays there, the other one is gone there and is here" "{ [ \"\$(cat $X/down/a.txt)\" = 'mine, and longer' ] && [ \"\$(cat $rh/a.txt)\" = 'remote a' ] && [ ! -e $rh/b.txt ] && [ \"\$(cat $X/down/b.txt)\" = 'remote b' ]; } || { [ -f $rh/b.txt ] && [ ! -e $rh/a.txt ] && [ \"\$(cat $X/down/a.txt)\" = 'remote a' ] && [ \"\$(cat $X/down/b.txt)\" = 'remote b' ]; }"
    rm -rf "$X/down"/*; echo keep > "$rh/x.hid"; echo go > "$rh/x.txt"; chmod 666 "$rh"/x.*
    gui "$P" "$Q" WINSCP_DIALOG_ACCEPT=copy WINSCP_UITEST="setxfer|mask=^ *.hid;go|right|$rd;select|right|x.*;menu|Files|Download and Delete;waitidle"
    chk "$name: what the transfer settings leave out is not deleted" "[ \"\$(cat $rh/x.hid)\" = keep ] && [ ! -e $X/down/x.hid ] && [ ! -e $rh/x.txt ] && [ \"\$(cat $X/down/x.txt)\" = go ]"
    [ "$rh" = "$H" ] || rm -rf "${rh:?}"
  done
  xclean; fix; D="WINSCP_DIALOG_ACCEPT=copy"; G="$N;select|right|a.txt"
  gui $AC $D WINSCP_MESSAGE_OK=1 WINSCP_COPY_TARGET="$X/new/dir/" WINSCP_UITEST="$G;press|$DK;waitidle;panels"
  chk "a directory that does not exist: asked about and made" "ghas \"Directory '$X/new/dir' doesn't exist. Create?\" && cmp -s $H/a.txt $X/new/dir/a.txt"
  gui $AC $D WINSCP_COPY_TARGET="$X/never/" WINSCP_UITEST="$G;press|$DK;waitidle;queueprint;panels"
  chk "...Cancel: nothing is made or transferred, the last directory is still the one before" "[ ! -e $X/never ] && ghas 'queuelist. \$' && ghas 'last local=<$X/new/dir>' && ! ls $X/new/dir | grep -v '^a.txt\$'"
  gui $AC $D WINSCP_MESSAGE_OK=1 WINSCP_COPY_TARGET="$X/new/dir/a.txt/below/" WINSCP_UITEST="$N;select|right|b.txt;menu|Files|Download and Delete;waitidle;queueprint"
  chk "...one that cannot be made: said, nothing is transferred nor deleted" "ghas \"Can't create folder\" && [ -f $H/b.txt ] && ghas 'queuelist. \$'"
  gui $AC WINSCP_DIALOG_DUMP=1 WINSCP_UITEST="$G;press|$DK;waitidle;queueprint"; chk "the dialog cancelled: nothing" "ghas 'field. copy.target=' && ghas 'queuelist. \$'"
  rm -f "$X/new/dir"/*
  gui $AC WINSCP_DIALOG_DUMP=1 WINSCP_UITEST="setting|prefs/confirmTransfer|false;$G;press|$DK;waitidle"; chk "without the dialog (Preferences): into the last directory" "! ghas 'field. copy' && cmp -s $H/a.txt $X/new/dir/a.txt"
  rm -rf "$X/new"
  gui $AC WINSCP_DIALOG_DUMP=1 WINSCP_UITEST="$G;press|$DK;waitidle;queueprint"; chk "...which is gone: the dialog comes all the same, instead of a transfer to somewhere else" "ghas 'field. copy.target=' && ghas 'queuelist. \$' && [ ! -e $X/new ]"
  gui $AC WINSCP_UITEST="setting|prefs/confirmTransfer|true;setting|panels/doubleClick|1"; mkdir -p "$X/dbl"
  gui $AC $D WINSCP_COPY_TARGET="$X/dbl" WINSCP_UITEST="$N;dblclick|right|b.txt;waitidle"; chk "a double click that copies: the dialog, too" "cmp -s $H/b.txt $X/dbl/b.txt"
  rm "$X/dbl/b.txt"; gui WINSCP_UITEST="setting|panels/confirmDoubleClickCopy|false"
  gui $AC WINSCP_UITEST="$N;dblclick|right|b.txt;waitidle"; chk "...without asking: into the last directory" "cmp -s $H/b.txt $X/dbl/b.txt"
  rm -rf "$X/dbl"; gui $AC WINSCP_DIALOG_DUMP=1 WINSCP_UITEST="$N;dblclick|right|b.txt;waitidle;queueprint"; chk "...which is gone: the dialog" "ghas 'field. copy.target=' && ghas 'queuelist. \$' && [ ! -e $X/dbl ]"
  fi

  if part upload; then
  echo "== explorer: Upload, moving, editing, deleting"
  xclean; fix; echo "local c" > "$X/up/c.txt"; echo "local a" > "$X/up/a.txt"; mkdir "$X/up/d"; echo in > "$X/up/d/in.txt"
  gui $AC "FREESCP_ASK=No" WINSCP_UITEST="$N;dropurl|right|$X/up/c.txt;dropurl|right|$X/up/d;dropurl|right|$X/up/a.txt;waitidle;dropurl|right|$X/up/c.txt|$R/other;waitidle;print|right"
  chk "files dropped from another application are uploaded; onto a folder of the tree: into it; an existing one is asked about" "cmp -s $X/up/c.txt $H/c.txt && cmp -s $X/up/d/in.txt $H/d/in.txt && [ \"\$(cat $H/a.txt)\" = 'remote a' ] && cmp -s $X/up/c.txt $H/other/c.txt && [ -f $X/up/c.txt ]"
  gui $AC WINSCP_UITEST="$N;clipurls|$X/up/c.txt;filter|right|*.txt;delete|right"
  rm -f "$H/c.txt"; gui $AC WINSCP_UITEST="$N;clipurls|$X/up/c.txt;menu|Files|Paste from Clipboard;waitidle"; chk "Paste uploads" "cmp -s $X/up/c.txt $H/c.txt"
  gui $AC WINSCP_MESSAGE_OK=1 WINSCP_UITEST="$N;select|right|b.txt, sub;tree|right|drop|$R/sub;tree|right|drop|$R/sub/deep;tree|right|drop|$R;wait|100;print|right"
  chk "dragged in the tree: not into itself, nor where it is already" "[ \$(grep -ac '^.tree. drop .*: no' $GO) = 3 ] && [ -f $H/b.txt ] && [ -f $H/sub/s.txt ]"
  gui $AC WINSCP_MESSAGE_OK=1 WINSCP_UITEST="$N;select|right|b.txt, sub;tree|right|drop|$R/other;wait|100;print|right;tree|right"
  chk "...and into another folder: moved there, on the server" "[ ! -e $H/b.txt ] && [ ! -e $H/sub ] && [ \"\$(cat $H/other/b.txt)\" = 'remote b' ] && [ \"\$(cat $H/other/sub/s.txt)\" = 'in sub' ] && ! ghas 'tree right.*   sub-'"
  gui $AC WINSCP_MESSAGE_CANCEL=1 WINSCP_UITEST="$N;select|right|a.txt;tree|right|drop|$R/other;wait|100"; chk "...not without the answer" "[ -f $H/a.txt ] && [ ! -e $H/other/a.txt ]"
  gui $AC WINSCP_UITEST="$N;focus|right|a.txt;press|Ctrl+E;editappend|more;editsave;editclose;print|right"; chk "Edit (Ctrl+E): saved on the server" "[ \"\$(tr '\n' ' ' < $H/a.txt)\" = 'remote a more' ]"
  gui WINSCP_UITEST="setting|prefs/confirmDelete|false"; gui $AC WINSCP_UITEST="$N;press|Shift+Del;wait|50;focus|right|c.txt;press|Del;print|right;tree|right|click|$R/other;press|Del;wait|50;panels"; chk "Delete: the focused file, on the server only; from the tree nothing, also without the question" "[ ! -e $H/c.txt ] && [ -f $H/other/b.txt ] && [ -f $H/other/c.txt ] && [ -d $H/other/sub ] && [ -f $H/a.txt ] && [ -f $X/up/c.txt ]"
  fi

  if part needs; then
  echo "== explorer: what needs two panels is not there"
  gui $AC WINSCP_UITEST="$N;menu|Files;menu|Commands;menu|View;press|Shift+F2;press|Ctrl+Shift+F;press|Ctrl+Alt+B;press|Ctrl+.;press|F6;press|F8;press|Ctrl+[;placemenu|right;customadd|Diff !|local|diff !^! !;custommenu|right"
  chk "no Compare, Synchronize Browsing, local panel, nor their keys" "! ghas 'Compare\|Browsing\|Other Panel\|Explore Directory\|Hot Keys' && [ \$(grep -ac '^.press. .* 0\$' $GO) = 7 ]"
  chk "a custom command for a file of each panel is gray" "ghas 'custommenu. .*-Diff !'"
  # a site with a local directory and synchronized browsing, both remembered: they belong to the Commander
  gui WINSCP_UITEST="savesite|es|127.0.0.1:2223:winscp:winscp123||||$R|$X/up|sftp;siteopts|es|rememberDir=1|syncBrowsing=1"
  gui WINSCP_UITEST="connectsite|es;wait|100;paths;enter|right|other;paths;closetab|0;siteinfo|es;siteopts|es;panels"
  chk "a site's local directory is left alone, its remote one is remembered" "ghas 'remotedir=<$R/other> localdir=<$X/up>' && ghas 'syncBrowsing=true' && ghas '^.paths. .* right=<$R/other>'"
  chk "the last tab closed: the panel is empty and off again" "ghas '^.panels. left=hidden right=off status=< | >'"
  gui WINSCP_DIALOG_ACCEPT=workspace "WINSCP_DIALOG_SET=workspace.workspaceName=w1" WINSCP_UITEST="connectsite|es;connectsite|es;go|right|$R/other;workspace|save"
  gui WINSCP_UITEST="workspace|open|w1;wait|300;tab|1;wait|1500;tabnames;address;tree|right;tab|0;wait|300;address"
  chk "a workspace: each tab where it was, the address bar and the tree go along" "ghas '^.address. <$R/other>' && ghas 'e2e-exp+;   other' && [ \$(grep -ac '^.address. <$R' $GO) = 2 ]"
  gui WINSCP_UITEST="connectsite|es;connect|127.0.0.1:21:winscp:winscp123:ftp;tree|right;address;tab|0;tree|right;address"
  chk "tabs of two servers: the tree is the one's that is shown" "[ \$(grep -a '^.tree right' $GO | grep -c e2e-exp) = 1 ] && grep -a '^.address' $GO | tail -1 | grep -q '<$R'"
  fi

  if part synchronize; then
  echo "== explorer: Synchronize, Keep Remote Directory up to Date"
  xclean; fix; echo new > "$X/up/n.txt"; echo both > "$X/up/a.txt"; touch -t 202001010101 "$H/a.txt" "$H/b.txt" "$H/sub/s.txt" "$H/.hidden"
  gui $AC WINSCP_DIALOG_ACCEPT=synchronize,checklist WINSCP_DIALOG_DUMP=1 "WINSCP_DIALOG_SET=synchronize.localDir=$X/up;synchronize.remote=1;synchronize.preview=0" WINSCP_UITEST="$N;press|Ctrl+S;panels"
  chk "Synchronize with a local directory of the dialog; what is only on the server stays" "[ \"\$(cat $H/n.txt)\" = new ] && [ \"\$(cat $H/a.txt)\" = both ] && [ -f $H/b.txt ] && [ -f $H/sub/s.txt ] && [ ! -e $X/up/b.txt ] && ghas 'last local=<$X/up>'"
  echo later > "$X/up/k.txt"; echo "server only" > "$H/z.txt"; chmod 666 "$H/z.txt"
  gui $AC WINSCP_DIALOG_ACCEPT=synchronize WINSCP_DIALOG_DUMP=1 "WINSCP_DIALOG_SET=synchronize.local=1;synchronize.preview=0" WINSCP_UITEST="$N;press|Ctrl+S"
  chk "...the next time that directory is proposed; now to the local side" "ghas 'field. synchronize.localDir=<$X/up>' && [ \"\$(cat $X/up/z.txt)\" = 'server only' ] && [ ! -e $H/k.txt ] && [ -f $X/up/k.txt ]"
  rm -rf "$X/k"; mkdir "$X/k"; echo 1 > "$X/k/w.txt"
  gui $AC WINSCP_KEEP_MS=6000 "WINSCP_DIALOG_SET=keepuptodate.local=$X/k;keepuptodate.initial=1;keepuptodate.delete=0" WINSCP_UITEST="$N;press|Ctrl+U;panels"
  chk "Keep Remote Directory up to Date: from the dialog's directory, which is the last one then" "[ \"\$(cat $H/w.txt)\" = 1 ] && [ -f $H/b.txt ] && ghas 'last local=<$X/k>'"
  fi

  if part session; then
  echo "== explorer: the session is lost"
  gui $AC WINSCP_IDLE_MS=100000 WINSCP_QUERY_ANSWER=Reconnect WINSCP_UITEST="endurance|0|0|0|1;go|right|$R/sub;dropsession;press|F5;wait|3000;address;tree|right;print|right"
  chk "Reconnect: back in the same directory" "ghas 'connection to the server was lost' && ghas '^.address. <$R/sub>' && ghas 's.txt'"
  fi

  if part switching; then
  echo "== explorer: switching"
  sclean; gui WINSCP_DIALOG_SHOTS=$SH WINSCP_DIALOG_ACCEPT=preferences "WINSCP_DIALOG_SET=preferences.explorer=1;preferences.explorerFullPath=0" WINSCP_PREFS_TAB=10 WINSCP_UITEST="prefs;panels;menu|Files"
  chk "Preferences: it applies on the next start only" "ghas '^.panels. left=shown right=shown' && ghas 'Compare Files'"
  gui $AC WINSCP_DIALOG_ACCEPT=preferences "WINSCP_DIALOG_SET=preferences.commander=1" WINSCP_UITEST="$N;panels;address;prefs;panels"
  chk "...then it is the Explorer (with the directory's name alone in the address bar)" "[ \$(grep -ac '^.panels. left=hidden right=shown' $GO) = 2 ] && ghas '^.address. <e2e-exp> panel=<$R>'"
  gui WINSCP_UITEST="panels;whichpanel;menu|Commands"; chk "...and back" "ghas '^.panels. left=shown right=shown' && ghas '^.whichpanel. active=left' && ghas 'Compare Directories'"
  fi

  if part links; then
  echo "== explorer: with links from outside, and with a second server"
  xclean; fix; mkdir -p "$X/far"; FAR="${DATA:?}/jumphome/e2e-exp"; rm -rf "$FAR"; mkdir -p "$FAR"; chmod 777 "$FAR"; settle
  U="sftp://winscp:winscp123@127.0.0.1:2223$R/a.txt"; XE="WINSCP_DIALOG_SHOTS=$SH WINSCP_MESSAGE_OK=1"
  rm -f "$SH/copy.png"; gui $XE WINSCP_DIALOG_ACCEPT=login WINSCP_UITEST="setting|prefs/confirmTransfer|false;openurl|$U;waitidle;print|right;queueprint"
  chk "a link to a file: selected, its download offered in any case; refused: nothing arrives anywhere" \
      "ghas '^  \\* a.txt' && [ -s $SH/copy.png ] && ghas '^.queuelist. \$' && [ ! -e /tmp/freescp-test-home-$(id -u)/a.txt ]"
  gui $XE WINSCP_DIALOG_ACCEPT=login,copy "WINSCP_DIALOG_SET=copy.target=$X/down" WINSCP_UITEST="openurl|$U;waitidle;panels"
  chk "...accepted: it goes where the dialog says" "cmp -s $H/a.txt $X/down/a.txt && ghas 'last local=<$X/down>'"
  FARO="connect|127.0.0.1:2224:jumper:jump456:sftp;go|right|/config/e2e-exp;tab|0;$N"
  gui $AC $XE WINSCP_DIALOG_ACCEPT=duplicate WINSCP_UITEST="$FARO;select|right|a.txt, sub;droptab|1;waitidle;queueprint;panels"
  chk "dropped on another session's tab: copied there, the source as it was" \
      "ghas 'droptab. accepted' && cmp -s $H/a.txt $FAR/a.txt && cmp -s $H/sub/s.txt $FAR/sub/s.txt && [ -d $FAR/sub/deep ] && [ \"\$(cat $H/a.txt)\" = 'remote a' ] && ghas '^.panels. left=hidden'"
  # local files on a tab: of the panel (Commander), of another application
  LT="$X/totab"; rm -rf "$LT"; mkdir -p "$LT/d ir"; echo one > "$LT/one.txt"; echo in > "$LT/d ir/in.txt";
  there() { cmp -s "$LT/one.txt" "$1/one.txt" && cmp -s "$LT/d ir/in.txt" "$1/d ir/in.txt" && [ -e "$LT/one.txt" ]; }
  rm -rf "$FAR"/*; gui WINSCP_UITEST="setting|prefs/confirmDrop|true"
  gui $AC $XE WINSCP_DIALOG_ACCEPT=copy WINSCP_UITEST="$FARO;droptab|1||$LT/one.txt|$LT/d ir;waitidle;queueprint;tabs"
  chk "files of another application dropped on the tab of another session: shown, and uploaded to its directory only" "ghas 'droptab. accepted' && ghas 'current=1' && there $FAR && [ ! -e $H/one.txt ]"
  rm -rf "$FAR"/*; gui $AC $XE WINSCP_UITEST="$FARO;droptab|1||$LT/one.txt;waitidle;say;droptab|7||$LT/one.txt"
  chk "...not without the dialog's OK, and not beside the tabs" "ghas 'Transfer cancelled' && ghas 'droptab. refused' && [ ! -e $FAR/one.txt ]"
  gui $AC $XE WINSCP_DIALOG_ACCEPT=copy "WINSCP_DIALOG_SET=copy.target=/config/e2e-exp/*.new" WINSCP_UITEST="$FARO;droptab|1||$LT/one.txt;waitidle"
  chk "...with another name, as the dialog says" "cmp -s $LT/one.txt $FAR/one.txt.new || cmp -s $LT/one.txt $FAR/one.new"
  gui $AC $XE WINSCP_DIALOG_ACCEPT=duplicate WINSCP_UITEST="$FARO;select|right|b.txt;activate|right;menu|Files|Copy to Clipboard;tab|1;menu|Files|Paste from Clipboard;waitidle;print|right"
  chk "copied to the clipboard, pasted in the other session" "cmp -s $H/b.txt $FAR/b.txt && ghas '^    b.txt | '"
  rm -rf "${FAR:?}"
  rm -rf "${H:?}"; sclean
  unset QT_QPA_PLATFORM WINSCP_NO_AUTOLOGIN
  fi
fi

if want toolbars; then
  # parts: shown move size those tabs each outlines menu
  GO="$W/gui.out"; SH="$W/shots"; export QT_QPA_PLATFORM=offscreen WINSCP_NO_AUTOLOGIN=1
  gui() { tmo 120 env "$@" "$APP" > "$GO" 2>&1; RC=$?; cp "$GO" "$OUT"; }
  ghas() { grep -aq -- "$1" "$GO"; }
  names() { awk -v side="$1" '$0 ~ "panel " side {p=1; next} /^\[/{p=0} p { if ($1 == "*") print $2; else print $1 }' "$GO" | tr '\n' ','; }
  sclean() { if [ "$(uname)" = Darwin ]; then defaults delete "${DOM:?}" >/dev/null 2>&1; else rm -f "${HOME:?}/.config/${ORG:?}/WinSCP.conf"; fi; true; }
  bars() { awk -v n="${1:-1}" '/^\[bars\]/{c++} c==n && /^  (shown|hidden):/{print} /^\[barsend\]/{if (c==n) exit}' "$GO"; }       # bars <n> : of the n-th "bars"
  row() { bars "${2:-1}" | sed -n "${1}p" | sed 's/^  *//;s/ *$//'; }
  X="${W:?}/bars"; PX="${W:?}/barpics"; rm -rf "$X" "$PX"; mkdir -p "$X/d" "$PX"; echo 1 > "$X/a.txt"; echo 333 > "$X/b.txt"; AC="WINSCP_AUTOCONNECT=127.0.0.1:2223:winscp:winscp123:sftp"; T="menu|Options|Toolbars"
  MAIN="CompareDirectories Synchronize FullSynchronize+text | Console | SynchronizeBrowsing | Preferences Queue+text | Label List"
  FILES="Transfer+text Edit+text Delete Rename Properties+text New+text | Select Unselect SelectAll"
  sclean
  if part shown; then
  echo "== toolbars: shown and hidden"
  gui WINSCP_UITEST="resize|1280|760;wait|50;bars;menu|Options;$T|Commands Buttons;bars;menu|Commands;$T|Preferences Buttons;$T|Transfer Settings;bars;menu|Options|Left Panel|File Buttons;menu|Options|Left Panel|Selection Buttons;bars;clashes"
  chk "at first: as it has always been" "[ \"\$(row 1)\" = 'shown: $MAIN' ] && [ \"\$(bars | grep -c '^  hidden')\" = 5 ] && [ \"\$(row 8)\" = 'shown: $FILES' ]"
  chk "the menus of WinSCP, what is shown is marked" "ghas 'menu Options. Toolbars(\\*Commands Buttons, Sessions and Tabs Buttons, \\*Preferences Buttons, Sort Buttons, Update Button, \\*Transfer Settings, Custom Command Buttons, Hot Keys Toolbar, Lock Toolbars, \\*Show Selective Text Labels, Toolbar Icons Size(\\*Normal, Large, Very Large)), Left Panel(\\*History Buttons, \\*Navigation Buttons, \\*File Buttons, \\*Selection Buttons, Tree, \\*Status Bar), Right Panel('"
  chk "one hidden: no separator is left over, its commands stay in the menu" "[ \"\$(row 1 2)\" = 'shown: Preferences Queue+text | Label List' ] && ghas 'menu Commands. .*, Synchronize Browsing, '"
  chk "all three hidden: the row is gone" "[ \"\$(row 1 3)\" = 'hidden:' ]"
  chk "a panel's: of that panel only" "[ \"\$(row 8 4)\" = 'hidden:' ] && [ \"\$(row 10 4)\" = 'shown: $FILES' ]"
  chk "no key is used twice" "ghas '^.clashes. keys=<>'"
  gui WINSCP_UITEST="resize|1280|760;wait|50;bars;$T|Commands Buttons;$T|Preferences Buttons;$T|Transfer Settings;bars;menu|Options|Left Panel|File Buttons;menu|Options|Left Panel|Selection Buttons;bars"
  chk "the next start remembers it; shown again they are where they were" "[ \"\$(row 1)\" = 'hidden:' ] && [ \"\$(row 8)\" = 'hidden:' ] && [ \"\$(row 1 2)\" = 'shown: $MAIN' ] && [ \"\$(row 8 3)\" = 'shown: $FILES' ]"
  gui WINSCP_UITEST="resize|1280|760;wait|50;barbutton|commands|Synchronize|0;barbutton|commands|Console|0;barbutton|right/navigation|HomeDirectory|0;barbutton|left/file|New|0;bars;barmenu|Queue;barmenu|Compare;barmenu|left"
  chk "single buttons hidden" "[ \"\$(row 1)\" = 'shown: CompareDirectories FullSynchronize+text | SynchronizeBrowsing | Preferences Queue+text | Label List' ] && [ \"\$(row 8)\" = 'shown: Transfer+text Edit+text Delete Rename Properties+text | Select Unselect SelectAll' ] && ! row 9 | grep -q HomeDirectory && row 7 | grep -q HomeDirectory"
  chk "Customize Toolbar lists them, in the menu of the toolbar" "ghas 'barmenu. \\*Commands Buttons, .*Customize Toolbar(\\*Compare, Keep Remote Directory up to Date, \\*Synchronize, Terminal, \\*Synchronize Browsing), \\*Tabs, \\*Status Bar' && ghas 'barmenu. \\*Commands Buttons, .*Customize Toolbar(\\*Preferences, \\*Queue), \\*Tabs' && ghas 'barmenu. \\*History Buttons.*Customize Toolbar(\\*Copy, \\*Edit, \\*Delete, \\*Rename, \\*Properties, New)'"
  gui WINSCP_UITEST="resize|1280|760;wait|50;bars;barbutton|commands|Synchronize|1;barbutton|commands|Console|1;barbutton|right/navigation|HomeDirectory|1;barbutton|left/file|New|1;bars"
  chk "...remembered, and back" "row 1 | grep -vq 'Console' && [ \"\$(row 1 2)\" = 'shown: $MAIN' ] && [ \"\$(row 8 2)\" = 'shown: $FILES' ]"
  sclean; gui WINSCP_UITEST="setting|view/hotKeys|true"; gui WINSCP_UITEST="resize|1280|760;wait|50;bars;$T|Hot Keys Toolbar"; chk "the Hot Keys Toolbar somebody had switched on stays" "[ \"\$(row 6)\" = 'shown: Rename+text Edit+text Copy+text Move+text CreateDirectory+text Delete+text Properties+text Quit+text' ]"
  gui WINSCP_UITEST="resize|1280|760;wait|50;bars"; chk "...and off, once switched off" "[ \"\$(row 6)\" = 'hidden:' ]"
  fi

  if part move; then
  echo "== toolbars: dragged to another place, locked"
  where() { grep -a '^.barlayout. ' "$GO" | sed -n "${1}p" | sed 's/^.barlayout. //'; }       # where <n> : the n-th "barlayout"
  P="left=left/path,left/history,left/navigation;left/file,left/selection|right=right/path,right/history,right/navigation;right/file,right/selection"
  S="top=commands,preferences,transfer;session;sort;updates;custom|bottom=hotkeys|$P"; RZ="resize|1280|760"
  sclean; gui WINSCP_UITEST="$RZ;barlayout;shot|$PX/m0.png;bardrag|transfer|before|commands;barlayout;bardrag|preferences|below|commands;barlayout;bardrag|commands|dock|bottom;barlayout;bars;showsetting|toolbars/commander/layout"
  chk "at first: where they have always been, and nothing is stored" "[ \"\$(where 1)\" = \"$S seen=top=commands,preferences,transfer|bottom=|$P locked=0\" ]"
  chk "before another one, in a line of its own, to the bottom of the window" "where 2 | grep -q '^top=transfer,commands,preferences;session;' && where 3 | grep -q '^top=transfer,commands;preferences;session;' && where 4 | grep -q '^top=transfer;preferences;session;.*|bottom=hotkeys;commands|.* seen=top=transfer;preferences|bottom=commands|'"
  L="$(where 4)"; gui WINSCP_UITEST="$RZ;barlayout;bar|commands|0;barlayout;bar|commands|1;barlayout"
  chk "the next start remembers it; hidden and shown again they are there, too" "[ \"\$(where 1)\" = '$L' ] && where 2 | grep -q 'seen=top=transfer;preferences|bottom=|' && [ \"\$(where 3)\" = '$L' ]"
  gui WINSCP_UITEST="$RZ;bardrag|commands|above|transfer;bardrag|transfer|escape|commands;barlayout;bardrag|transfer|away;bardrag|transfer|before|left/file;bardrag|left/file|before|right/file;bardrag|left/file|before|transfer;bardrag|transfer|before|transfer;barlayout"
  chk "Escape, let go elsewhere, into a panel, from one panel into the other: nothing moves" "where 1 | grep -q '^top=commands;transfer;preferences;' && [ \"\$(where 1)\" = \"\$(where 2)\" ]"
  gui WINSCP_UITEST="$RZ;bardrag|transfer|after|commands;bardrag|preferences|before|transfer;barlayout;showsetting|toolbars/commander/layout;shot|$PX/m1.png"
  chk "back again: as at first, to the last pixel, and nothing is stored" "where 1 | grep -q '^top=commands,preferences,transfer;session;' && ghas 'showsetting. toolbars/commander/layout=<>' && cmp -s $PX/m0.png $PX/m1.png"
  gui WINSCP_UITEST="$RZ;bardrag|left/file|above|left/path;bardrag|right/selection|after|right/history;barlayout;barlock|1;bardrag|left/file|below|left/path;bardrag|commands|after|transfer;barlayout;menu|Options"
  chk "a panel's toolbars, in that panel" "where 1 | grep -q 'left=left/file;left/path,left/history,left/navigation;left/selection|right=right/path,right/history,right/selection,right/navigation;right/file '"
  chk "locked: they stay; the menu says it" "[ \"\$(where 2 | sed 's/ locked=1//')\" = \"\$(where 1 | sed 's/ locked=0//')\" ] && ghas ', \\*Lock Toolbars, '"
  gui WINSCP_UITEST="$RZ;bardrag|commands|after|transfer;barlayout;$T|Lock Toolbars;bardrag|commands|after|transfer;barlayout"
  chk "...remembered; unlocked in the menu they can be moved" "where 1 | grep -q '^top=commands,.*locked=1' && where 2 | grep -q '^top=preferences,transfer,commands;.*locked=0'"
  sclean; gui WINSCP_UITEST="bar|session|1;bar|sort|1;bar|custom|1;bar|hotkeys|1;$RZ;bardrag|session|after|transfer;bardrag|sort|after|session;bardrag|custom|after|sort;barlayout;resize|0|0;barlayout;$T|Toolbar Icons Size|Very Large;resize|0|0;barlayout;$RZ;$T|Toolbar Icons Size|Normal;barlayout"
  chk "more than a line has room for: it goes on in the next one, nothing is cut off, in a narrow window and with large icons either" "where 1 | grep -q '^top=commands,preferences,transfer,session,sort,custom;updates|' && ! ghas '^.barlayout. .*!' && where 2 | grep -q 'seen=top=[^|]*;[^|]*;' && [ \"\$(where 1)\" = \"\$(where 4)\" ]"
  sclean; BAD="top=sort,nothing;commands,commands;left/file|elsewhere=x"
  if [ "$(uname)" = Darwin ]; then defaults write "$DOM" toolbars.commander.layout -string "$BAD"; else mkdir -p "$HOME/.config/$ORG"; printf '[toolbars]\ncommander\\layout="%s"\n' "$BAD" > "$HOME/.config/$ORG/WinSCP.conf"; fi
  gui WINSCP_UITEST="$RZ;barlayout;bars"
  chk "a damaged setting: every toolbar is there once" "where 1 | grep -q '^top=sort;session;commands,preferences,transfer;updates;custom|bottom=hotkeys|left=left/path,left/history,left/navigation;left/file,left/selection|right=right/path,'"
  sclean; gui WINSCP_UITEST="setting|interface/explorer|true"
  gui WINSCP_UITEST="resize|1000|700;barlayout;bardrag|address|below|transfer;bardrag|updates|dock|bottom;bardrag|standard|after|updates;barlayout"
  chk "the Explorer: its own, in the same way" "where 1 | grep -q '^top=address;standard;selection;preferences,transfer,updates;sort;session;custom|bottom= ' && where 2 | grep -q '^top=selection;preferences,transfer;address;sort;session;custom|bottom=updates,standard '"
  gui WINSCP_UITEST="resize|1000|700;barlayout;setting|interface/explorer|false"; chk "...remembered" "where 1 | grep -q 'bottom=updates,standard '"
  gui WINSCP_UITEST="$RZ;barlayout"; chk "...and the Commander has not changed" "where 1 | grep -q '^top=commands,preferences,transfer;session;'"
  sclean

  echo "== toolbars: the bookmarks below the button Open Directory/Bookmark"
  gui WINSCP_UITEST="opendirmenu|left"; chk "none: opening and adding" "ghas '^.opendirmenu. Open Directory/Bookmark, Add Path to Bookmarks\$'"
  gui $AC WINSCP_DIALOG_ACCEPT=addbookmark WINSCP_UITEST="nav|left|$X/d;bookmark|left;nav|left|$X;opendirmenu|left|$X/d;print|left;opendirmenu|right|$X/d;nav|right|/config;opendirmenu|right|Add Path to Bookmarks;opendirmenu|right"
  chk "one of them opens it, in this panel" "ghas '^.opendirmenu. Open Directory/Bookmark, .*$X/d.*, Add Path to Bookmarks\$' && ghas '^.panel left. $X/d\$'"
  sclean
  fi

  if part size; then
  echo "== toolbars: the size of the icons, texts"
  sclean; gui WINSCP_UITEST="resize|1280|760;wait|100;shot|$PX/s0.png;$T|Toolbar Icons Size|Large;bars;wait|100;shot|$PX/s1.png;$T|Toolbar Icons Size|Very Large;bars;resize|0|0;wait|100;shot|$PX/s2m.png;resize|1280|760;wait|100;shot|$PX/s2.png;$T|Toolbar Icons Size|Normal;wait|100;shot|$PX/s3.png;$T|Toolbar Icons Size|Very Large"
  chk "large and very large, and back to exactly what it was" "ghas 'bars. size=20' && ghas 'bars. size=24' && cmp -s $PX/s0.png $PX/s3.png && ! cmp -s $PX/s0.png $PX/s1.png && ! cmp -s $PX/s1.png $PX/s2.png"
  gui WINSCP_UITEST="resize|1280|760;wait|50;bars;$T|Show Selective Text Labels;bars;menu|Options"
  chk "remembered; without the texts beside the icons" "ghas 'bars. size=24 text=1' && ghas 'bars. size=24 text=0' && [ \"\$(row 1 2)\" = 'shown: CompareDirectories Synchronize FullSynchronize | Console | SynchronizeBrowsing | Preferences Queue | List' ] && ! bars 2 | grep -q '+text' && ghas ', Show Selective Text Labels, Toolbar Icons Size(Normal, Large, \\*Very Large)'"
  sclean
  fi

  if part those; then
  echo "== toolbars: those that are off at first"
  gui $AC WINSCP_UITEST="resize|1280|760;wait|50;go|left|$X;activate|left;bar|sort|1;bar|session|1;bar|updates|1;bar|custom|1;wait|200;bars;barpress|By Size;print|left;barpress|Ascending;wait|50;print|left;select|left|a.txt;barpress|Grep;barpress|Duplicate Tab;waitidle;tabs;barpress|Close Tab;tabs;shot|$SH/toolbars.png"
  chk "Sort: of the active panel" "[ \"\$(names left | cut -c1-24)\" = 'd/,b.txt,a.txt,d/,a.txt,' ]"
  chk "Sessions and Tabs: with a session" "ghas 'tabs. count=2' && [ \"\$(grep -a '^.tabs.' $GO | tail -1 | grep -c 'count=1')\" = 1 ] && [ \"\$(row 2)\" = 'shown: NewTab+text SaveCurrentSession | DuplicateTab CloseTab | SavedSessions+text' ]"
  chk "Custom Commands: what cannot be used now is gray" "ghas 'barpress. Grep disabled'"
  gui WINSCP_UITEST="resize|1280|760;wait|50;bars"; chk "without one its buttons are gray" "[ \"\$(row 2)\" = 'shown: NewTab+text SaveCurrentSession- | DuplicateTab- CloseTab- | SavedSessions+text' ]"
  sclean
  fi

  if part tabs; then
  echo "== toolbars: tabs, status bar, the queue's"
  gui $AC WINSCP_UITEST="wait|50;menu|Options|Tabs;menu|Options|Status Bar;connect|127.0.0.1:2223:winscp:winscp123:sftp;tabs;menu|Options;shot|$PX/bare.png;menu|Options|Right Panel|Status Bar;menu|Options|Queue|Toolbar;queuecolumns|1|99;queuecolumns|3|33;menu|Options|Queue|Reset Columns Layout;queuecolumns"
  chk "hidden; another session does not bring the tabs back" "ghas 'tabs. count=2' && ghas 'menu Options. .*Right Panel(.*), Tabs, Command Line, Status Bar, '"
  chk "the queue's columns: reset" "ghas 'queuecolumns. [0-9]*,99,250,90,80,80 toolbar=0' && grep -a '^.queuecolumns' $GO | tail -1 | grep -q ' [0-9]*,250,250,90,80,80 toolbar=0'"
  gui WINSCP_UITEST="wait|50;menu|Options;queuecolumns;menu|Options|Tabs;menu|Options"
  chk "remembered, each for itself" "ghas 'Left Panel(.*\\*Status Bar), Right Panel(.*, Status Bar), Tabs, Command Line, Status Bar, ' && ghas '), \\*Tabs, Command Line, Status Bar, ' && ghas 'toolbar=0'"
  sclean
  fi

  if part each; then
  echo "== toolbars: each interface its own"
  gui WINSCP_UITEST="bar|commands|0;bar|sort|1;barbutton|preferences|Preferences|0;setting|interface/explorer|true"
  gui WINSCP_UITEST="wait|50;bars;menu|View;bar|selection|1;bar|updates|0;barbutton|standard|RemoteRename|0;bars;barmenu|Queue"
  chk "the Explorer has WinSCP's defaults, whatever the Commander has" "[ \"\$(row 3)\" = 'hidden:' ] && [ \"\$(row 4)\" = 'shown: Preferences | QueueToggleShow+text RemoteTree | Label List | CheckForUpdates' ] && ghas 'menu View. Toolbars(\\*Address, \\*Standard Buttons, Selection Buttons, Sessions and Tabs Buttons, \\*Preferences Buttons, Sort Buttons, \\*Update Button, \\*Transfer Settings, Custom Command Buttons, '"
  chk "...and its own from then on" "row 3 2 | grep -q '^shown: Select- Unselect-' && [ \"\$(row 4 2)\" = 'shown: Preferences | QueueToggleShow+text RemoteTree | Label List' ] && ! row 2 2 | grep -q RemoteRename"
  gui WINSCP_UITEST="setting|interface/explorer|false"; gui WINSCP_UITEST="wait|50;bars"; chk "back in the Commander: as it was left" "[ \"\$(row 1)\" = 'shown: Queue+text | Label List' ] && row 3 | grep -q '^shown: SortAscending'"
  sclean
  fi

  if part outlines; then
  echo "== toolbars: outlines of the controls"
  gui WINSCP_UITEST="setting|interface/theme|1"; gui WINSCP_UITEST="outlines"
  chk "light: drawn exactly as by Qt" "[ \$(grep -c '^.outline. .* qt=same' $GO) = 16 ] && ! ghas 'qt=other'"
  gui WINSCP_UITEST="dark;outlines"; LOW="$(awk -F'[ =]' '/^.outline./ { if ($5 < ($3 == "enabled" ? 3 : 1.9)) printf "%s ", $0; if ($3 == "disabled" && $2 != "ticked" && $5 > 3) printf "%s ", $0 }' "$GO")"
  chk "dark: check boxes, radio buttons and input fields can be told from the window (3:1), disabled ones less, but still [$LOW]" "[ \$(grep -c '^.outline.' $GO) = 16 ] && [ -z '$LOW' ]"
  sclean
  fi

  if part menu; then
  echo "== toolbars: the menu of a tab"
  gui WINSCP_UITEST="savesite|tb1|127.0.0.1:2223:winscp:winscp123"
  gui WINSCP_UITEST="connectsite|tb1;tabpopup|$SH/tabpopup.png;tabdo|disconnect;tabpopup;menu|Tabs;clashes"
  chk "WinSCP's, in its order" "ghas 'tabpopup. Close Tab, Duplicate Tab, Rename Tab, Color(.*), Disconnect Session, Save Session as Site, Server/Protocol Information, Generate Session URL/Code, New Tab, New Local or Remote Tab(Remote Tab, Local Tab, \\*Default to Remote Tab), Sites(tb1), \\*Tabs\$'"
  chk "the Tabs menu has two more of WinSCP's" "ghas 'menu Tabs. .*, -Change Password, -Install Public Key into Server, .*Opened Tabs' && ! ghas 'mnemonics=.*Password\|mnemonics=.*Public Key'"
  chk "...disconnected: Reconnect in its place" "ghas 'Color(.*), Reconnect Session, Save Session as Site, '"
  sclean
  unset QT_QPA_PLATFORM WINSCP_NO_AUTOLOGIN
  fi
fi

if want advanced; then
  # parts: recycle recycle-bin daylight dialog directories directories-symbolic directories-interface connection ftp proxies commands dialog-connection ssh sftp scp dialog-ssh s3 s3-tags s3-acl s3-role ftp-proxy
  # Every option is checked by what it does, not only by being stored: a line of the bridge can override it unseen.
  # Files are never removed from this side and made again under the same name: Docker's shared directory is
  # a second behind, and the server then sees the former one.
  A="$DATA/sshhome/e2e-adv"; AF="$DATA/ftphome/e2e-adv"; AD="$DATA/davdata/data/e2e-adv"; L="$W/adv"
  rm -rf "$A" "$AF" "$AD" "$L"; mkdir -p "$A" "$AF" "$AD" "$L"; chmod 777 "$A" "$AF" "$AD"
  C1() { cat "$1" 2>/dev/null; }                             # content of the only file a pattern matches
  SH="$W/shots"; GO="$W/gui.out"
  export QT_QPA_PLATFORM=offscreen WINSCP_NO_AUTOLOGIN=1
  gui() { tmo 120 env "$@" "$APP" > "$GO" 2>&1; RC=$?; cp "$GO" "$OUT"; }
  ghas() { grep -aq -- "$1" "$GO"; }
  defaults delete "$DOM" >/dev/null 2>&1; rm -rf "$HOME/.config/$ORG" 2>/dev/null
  # advset <new site> <from site> <field=value;...> : through the real dialog
  advset() { gui WINSCP_LOGIN_SELECT_SITE="$2" WINSCP_LOGIN_OPEN_ADVANCED=1 WINSCP_DIALOG_SET="$3" WINSCP_DIALOG_ACCEPT=advanced WINSCP_LOGIN_SAVE_AS="$1" WINSCP_UITEST="login;siteopts|$1"; }

  # what more than one part needs
  AP=$(freeport)      # the first of the ports of the helpers
  grepn() { grep -ac -- "$1" "$2"; }
  slog() { : > "$LOG"; run "$@"; }
  E2E="$(cd "$(dirname "$0")" && pwd)/e2e"; ADVPIDS=""
  trap 'kill $ADVPIDS 2>/dev/null' EXIT
  helper() { : > "$1"; shift; python3 "$@" >/dev/null 2>&1 & ADVPIDS="$ADVPIDS $!"; }        # helper <log> <script> <args>
  ready() { local i; for i in $(seq 1 50); do grep -q ready "$1" && return; sleep 0.1; done; }
  mkdir -p "$L/froot/pub"; echo vis > "$L/froot/pub/seen.txt"; echo hid > "$L/froot/pub/.hidden"
  # the FTP servers of our own (0-4)
  mfs() { [ -z "${MFS:-}" ] || return 0; MFS=1; i=0; for o in "" "acct" "mlsd" "badpasv" "host refuse"; do p=$((AP+5+i)); helper "$L/m$i.log" "$E2E/miniftp.py" $p "$L/m$i.log" "$L/froot" $o; ready "$L/m$i.log"; i=$((i+1)); done }
  mf() { : > "$L/m$1.log"; run port=$((AP+5+$1)) user=u pass=p proto=ftp "${@:2}"; }
  told() { grep -q -- "$2" "$L/m$1.log"; }
  cat > "$L/pump.py" <<'PY'
# a proxy command: standard input and output <-> host:port; writes down its arguments
import os, select, socket, sys
open(sys.argv[1], "a").write(" ".join(sys.argv[2:]) + "\n")
s = socket.create_connection((sys.argv[2], int(sys.argv[3])))
while True:
    r, _, _ = select.select([0, s], [], [])
    if 0 in r:
        d = os.read(0, 65536)
        if not d: break
        s.sendall(d)
    if s in r:
        d = s.recv(65536)
        if not d: break
        os.write(1, d)
PY
  LC="proxy=local:ph:77:pu:p-secret x.proxyLocalhost=1"; PUMP="python3 $L/pump.py $L/pump.log"
  left() { sleep 1; ps ax -o command | grep -v grep | grep -c -- "$1"; }
  DAY="$(python3 -c 'import time; print(time.strftime("%Y%m%d", time.gmtime(time.time() - 9 * 86400)))')"
  SV=/usr/lib/ssh/sftp-server; SC="$SSH proto=scp"
  echo NEW > "$L/a.txt"; head -c 400000 /dev/urandom > "$L/big.bin"; echo w > "$L/w.txt"; mkdir -p "$L/empty" "$A/off"
  if [ -n "${E2E_PART:-}" ]; then      # what the parts before have made: sites, directories with links, and with a file that has a new name
    gui WINSCP_UITEST="savesite|v0|127.0.0.1:2223:winscp:winscp123;savesite|f0|127.0.0.1:21:winscp:winscp123||||||ftp;savesite|c0|127.0.0.1:2223:winscp:winscp123||||||scp"
    part directories || mkdir -p "$A/ca/one"
    part directories-symbolic || { mkdir -p "$A/ln/dir" "$A/ln/target"; echo inside > "$A/ln/target/inside.txt"; ln -s ../target "$A/ln/dir/todir"; }
    part sftp || { mkdir -p "$A/sv"; echo r > "$A/sv/r3.txt"; }
    sleep 1
  fi

  if part recycle; then
  echo "== advanced: recycle bin - deleted files"
  for e in "sftp|$SSH|/config/e2e-adv|$A" "scp|$SSH proto=scp|/config/e2e-adv|$A" "ftp|$FTP|/home/winscp/e2e-adv|$AF" "dav|$DAV|/e2e-adv|$AD"; do
    IFS='|' read -r n opts R H <<< "$e"
    mkdir -p "$H/$n/src/sub" "$H/$n/bin"; echo A > "$H/$n/src/a.txt"; echo B > "$H/$n/src/noext"; echo D > "$H/$n/src/sub/d.txt"; echo K > "$H/$n/src/keep.txt"; chmod -R a+rwX "$H/$n"; sleep 1
    run $opts x.recycleDeleted=1 "x.recyclePath=$R/$n/bin" -- "ls|$R/$n/src" "rm|a.txt" "rm|noext" "rm|sub" "ls|$R/$n/src"; sleep 1
    chk "$n: a file, one without extension and a directory with its content are in the bin, with date and time" \
        "[ $RC -eq 0 ] && [ ! -e $H/$n/src/a.txt ] && [ ! -e $H/$n/src/sub ] && [ \"\$(C1 $H/$n/bin/a-20*-*.txt)\" = A ] && [ \"\$(C1 $H/$n/bin/noext-20*)\" = B ] && [ \"\$(C1 $H/$n/bin/sub-20*/d.txt)\" = D ]"
    run $opts x.recycleDeleted=1 "x.recyclePath=$R/$n/no-such-bin" -- "ls|$R/$n/src" "rm|keep.txt" "ls|$R/$n/src"
    chk "$n: the bin does not exist: an error, and nothing is deleted" "[ $RC -eq 2 ] && has 'FAIL rm|keep.txt : .*no-such-bin' && has ' keep.txt ' && [ \"\$(C1 $H/$n/src/keep.txt)\" = K ]"
    run $opts x.recycleDeleted=1 "x.recyclePath=$R/$n/bin" -- "ls|$R/$n/src" "rmalt|keep.txt" "ls|$R/$n/bin"; sleep 1
    chk "$n: the alternative (Shift+Delete) deletes for good" "[ $RC -eq 0 ] && has 'RECYCLES 1/0' && [ ! -e $H/$n/src/keep.txt ] && ! has ' keep-20'"
    X="$(sed -n 's/^  - .* \(a-20[^ ]*\) .*/\1/p' "$OUT")"
    run $opts x.recycleDeleted=1 "x.recyclePath=$R/$n/bin" -- "ls|$R/$n/bin" "rm|$X" "ls|$R/$n/bin"
    chk "$n: deleting in the bin really deletes" "[ -n '$X' ] && [ $RC -eq 0 ] && [ \$(grep -ac \" $X \" $OUT) = 1 ]"
  done
  run $SSH x.recycleDeleted=1 -- "ls|/config/e2e-adv" "mkdir|plain" "ls|/config/e2e-adv/sftp" "rm|bin" "ls|/config/e2e-adv/sftp"
  chk "sftp: the default path /tmp on another file system: the server cannot move it there, it is not deleted" "[ $RC -eq 2 ] && has \"FAIL rm|bin : .*to '/tmp/bin-\" && has ' bin '"
  echo S > "$L/s3a.txt"
  run $S3 x.recycleDeleted=1 x.recyclePath=/testbucket/e2e-bin -- "put|$L/s3a.txt|/testbucket" "ls|/testbucket" "rm|s3a.txt" "ls|/testbucket" "ls|/testbucket/e2e-bin"
  chk "s3: moved to a directory of the bucket" "[ $RC -eq 0 ] && has ' s3a-20' && [ \$(grep -ac ' s3a.txt ' $OUT) = 1 ]"
  run $S3 x.recycleDeleted=1 x.recyclePath=/no-such-bucket-e2e/bin -- "put|$L/s3a.txt|/testbucket" "ls|/testbucket" "rm|s3a.txt" "ls|/testbucket"
  chk "s3: a bucket that does not exist: an error, and nothing is deleted" "[ $RC -eq 2 ] && [ \$(grep -ac ' s3a.txt ' $OUT) = 2 ]"

  mkdir -p "$A/same/"{1,2,3,bin}; for i in 1 2 3; do echo "n$i" > "$A/same/$i/index.html"; done; mkdir -p "$L/empty"; sleep 1
  run $SSH x.recycleDeleted=1 x.recyclePath=/config/e2e-adv/same/bin -- "sync|$L/empty|/config/e2e-adv/same/1|up|delete" "sync|$L/empty|/config/e2e-adv/same/2|up|delete" "sync|$L/empty|/config/e2e-adv/same/3|up|delete"; sleep 1
  chk "Synchronize with delete uses the bin; three files of one name within a second do not replace each other" "[ $RC -eq 0 ] && [ \"\$(cat $A/same/bin/index*.html | sort | tr -d '\n')\" = n1n2n3 ] && [ ! -e $A/same/1/index.html ]"
  mkdir -p "$A/nobin"; echo x > "$A/nobin/extra.txt"; sleep 1
  run $SSH x.recycleDeleted=1 x.recyclePath=/config/e2e-adv/none -- "sync|$L/empty|/config/e2e-adv/nobin|up|delete"
  chk "Synchronize with delete, the bin cannot be used: an error, nothing deleted" "[ $RC -eq 2 ] && [ -f $A/nobin/extra.txt ]"
  mkdir -p "$A/off"; echo x > "$A/off/f.txt"; sleep 1
  run $SSH x.recyclePath=/config/e2e-adv/same/bin -- "ls|/config/e2e-adv/off" "rm|f.txt" "ls|/config/e2e-adv/same/bin"
  chk "without the option a file is deleted, as always" "[ $RC -eq 0 ] && ! has ' f-20'"
  fi

  if part recycle-bin; then
  echo "== advanced: recycle bin - overwritten files (SFTP)"
  echo NEW > "$L/a.txt"; head -c 400000 /dev/urandom > "$L/big.bin"
  over() { mkdir -p "$A/$1/bin"; echo OLD > "$A/$1/a.txt"; echo OLDBIG > "$A/$1/big.bin"; sleep 1; }       # (the big one goes through a .filepart)
  for how in put parallel qput; do
    over "o-$how"
    run $SSH x.recycleOverwritten=1 x.recyclePath=/config/e2e-adv/o-$how/bin -- "$how|$L/a.txt|/config/e2e-adv/o-$how" "$how|$L/big.bin|/config/e2e-adv/o-$how" qwait qlist; sleep 1
    chk "$how: the new files are there, the former ones in the bin" \
        "[ $RC -eq 0 ] && ! has ' failed ' && cmp -s $L/a.txt $A/o-$how/a.txt && cmp -s $L/big.bin $A/o-$how/big.bin && [ \"\$(C1 $A/o-$how/bin/a-20*.txt)\" = OLD ] && [ \"\$(C1 $A/o-$how/bin/big-20*.bin)\" = OLDBIG ]"
    over "x-$how"
    run $SSH x.recycleOverwritten=1 x.recyclePath=/config/e2e-adv/none -- "$how|$L/a.txt|/config/e2e-adv/x-$how" "$how|$L/big.bin|/config/e2e-adv/x-$how" qwait qlist; sleep 1
    chk "$how: the bin cannot be used: an error for each, and the former files are untouched" \
        "[ \$(grep -ac 'Error moving file' $OUT) = 2 ] && [ \"\$(C1 $A/x-$how/a.txt)\" = OLD ] && [ \"\$(C1 $A/x-$how/big.bin)\" = OLDBIG ]"
  done
  run $SSH x.recycleOverwritten=1 x.recyclePath=/config/e2e-adv/o-put/bin -- "put|$L/big.bin|/config/e2e-adv/x-put"; sleep 1
  chk "the partial file left there is resumed, not taken for an overwritten one (the result lacked its beginning)" "[ $RC -eq 0 ] && cmp -s $L/big.bin $A/x-put/big.bin"
  fi

  if part daylight; then
  echo "== advanced: daylight saving time and time zone offset"
  echo s > "$L/s.txt"; echo w > "$L/w.txt"; TZ=UTC touch -t 202607151234.56 "$L/s.txt"; TZ=UTC touch -t 202601151234.56 "$L/w.txt"
  mkdir -p "$L/tz"; cp -p "$L/s.txt" "$L/w.txt" "$L/tz/"
  tzof() { python3 -c "import os,sys; print(int(os.stat(sys.argv[1]).st_mtime))" "$1"; }
  for p in sftp scp; do for m in 0 1; do
    mkdir -p "$A/dst-$p$m" "$L/dl-$p$m"; sleep 1; R="/config/e2e-adv/dst-$p$m"
    TZ=Europe/Madrid run $SSH proto=$p x.dstWin=$m -- "put|$L/s.txt|$R" "put|$L/w.txt|$R" "ls|$R" "sync|$L/tz|$R|both|dry" "get|$R/s.txt|$L/dl-$p$m" "get|$R/w.txt|$L/dl-$p$m"; sleep 1
    chk "$p, dstWin=$m: listing, Synchronize and the time after a round trip agree; the server's time in summer differs by $m h" \
        "[ $RC -eq 0 ] && has 's.txt  .Jul 15 14:34:56' && has 'w.txt  .Jan 15 13:34:56' && has 'SYNC 0 ' && [ \$(tzof $L/dl-$p$m/s.txt) = \$(tzof $L/s.txt) ] && [ \$(tzof $L/dl-$p$m/w.txt) = \$(tzof $L/w.txt) ] && [ \$((\$(tzof $A/dst-$p$m/s.txt) - \$(tzof $L/s.txt))) = $((m*3600)) ] && [ \$(tzof $A/dst-$p$m/w.txt) = \$(tzof $L/w.txt) ]"
  done; done
  mkdir -p "$AF/tz"; chmod 777 "$AF/tz"; echo t > "$AF/tz/t.txt"
  TZ=UTC touch -t "${DAY}0130.00" "$AF/tz/t.txt"; sleep 1
  ftpt() { TZ=Etc/GMT-5 run $FTP "$@" -- "ls|/home/winscp/e2e-adv/tz"; sed -n 's/.* t.txt  .\(.*\)\] .*/\1/p' "$OUT"; }
  T1="$(ftpt)"; T2="$(ftpt x.ftpMlsd=2 x.timeOffsetAuto=0)"; T3="$(ftpt x.ftpMlsd=2 x.timeOffsetAuto=0 x.timeOffset=300)"; T4="$(ftpt x.ftpMlsd=2 x.timeOffsetAuto=0 x.timeOffset=-90)"
  chk "FTP: detected ($T1), the server's own time ($T2), with an offset of 5 h ($T3) and of -1:30 ($T4)" "[ \"\${T1##* }\" = 6:30 ] && [ \"\${T2##* }\" = 1:30 ] && [ \"\${T3##* }\" = 6:30 ] && [ \"\${T4##* }\" = 0:00 ]"
  mkdir -p "$L/ftz"; cp "$AF/tz/t.txt" "$L/ftz/"; TZ=UTC touch -t "${DAY}0130.00" "$L/ftz/t.txt"
  TZ=Etc/GMT-5 run $FTP x.ftpMlsd=2 x.timeOffsetAuto=0 x.timeOffset=300 -- "sync|$L/ftz|/home/winscp/e2e-adv/tz|both|dry"; O1="$(grep -a '^SYNC' "$OUT")"
  TZ=Etc/GMT-5 run $FTP x.ftpMlsd=2 x.timeOffsetAuto=0 -- "sync|$L/ftz|/home/winscp/e2e-adv/tz|both|dry"; O2="$(grep -a '^SYNC' "$OUT")"
  chk "FTP: Synchronize goes by the same times (right offset: $O1; none: $O2)" "[ '$O1' = 'SYNC 0 change(s)' ] && [ '$O2' = 'SYNC 1 change(s)' ]"
  fi

  if part dialog; then
  echo "== advanced: the dialog (Environment, Recycle bin)"
  gui WINSCP_UITEST="savesite|v0|127.0.0.1:2223:winscp:winscp123;savesite|f0|127.0.0.1:21:winscp:winscp123||||||ftp;savesite|c0|127.0.0.1:2223:winscp:winscp123||||||scp;siteopts|v0"
  chk "a site without any of these options has none stored" "ghas '^\[siteopts\] v0 ok=1 \$'"
  advset v1 v0 "advanced.eol=0"; chk "opening the dialog and pressing OK changes none of them" "ghas '^\[siteopts\] v1 ok=1 \$'"
  advset v2 v0 "advanced.recycleDeleted=1;advanced.recycleOverwritten=1;advanced.recyclePath=/config/e2e-adv/gbin;advanced.dstWin=1"
  chk "recycle bin and daylight saving time are stored" "ghas 'v2 ok=1 dstWin=true recycleDeleted=true recycleOverwritten=true recyclePath=/config/e2e-adv/gbin\$'"
  advset v3 v0 "advanced.recycleDeleted=1;advanced.recyclePath=bin"; chk "a bin that is not a full path is refused" "ghas 'full path of the remote recycle bin' && ghas '^\[siteopts\] v3 ok=1 \$'"
  advset c1 c0 "advanced.timeOffsetHours=-3;advanced.timeOffsetMinutes=-30"; chk "SCP: a time zone offset is stored in minutes" "ghas 'c1 ok=1 timeOffset=-210\$'"
  advset f1 f0 "advanced.ftpMlsd=2;advanced.timeOffsetAuto=0;advanced.timeOffsetHours=2"; chk "FTP: MLSD off, no detection, an offset" "ghas 'f1 ok=1 ftpMlsd=2 timeOffset=120 timeOffsetAuto=false\$'"
  mkdir -p "$A/g" "$A/gbin"; echo G > "$A/g/g.txt"; echo G2 > "$A/g/h.txt"; echo G3 > "$A/g/i.txt"; sleep 1
  gui WINSCP_UITEST="connectsite|v2;nav|right|/config/e2e-adv/g;select|right|g.txt;delete|right|ask;delete|right|ask|alt;delete|right;select|right|h.txt;delete|right|alt;nav|right|/config/e2e-adv/gbin;select|right|g-*.txt;delete|right|ask"; sleep 1
  chk "the question says what happens: to the recycle bin, or deleted (Shift+Delete, and in the bin itself)" "ghas \"move file 'g.txt' to recycle bin\" && ghas \"delete file 'g.txt'\" && ghas \"delete file 'g-20\""
  chk "and that is what happens" "[ \"\$(C1 $A/gbin/g-20*.txt)\" = G ] && [ ! -e $A/g/g.txt ] && [ ! -e $A/g/h.txt ] && ! ls $A/gbin/h-* >/dev/null 2>&1"
  gui WINSCP_UITEST="siteopts|v2|recyclePath=/nope;connectsite|v2;nav|right|/config/e2e-adv/g;select|right|i.txt;delete|right"
  chk "a bin that does not work: said so, and the file is still there" "ghas 'They were not deleted' && [ -f $A/g/i.txt ]"
  fi

  if part directories; then
  echo "== advanced: directories - caches"
  export WINSCP_SESSIONLOG=1
  mkdir -p "$A/ca/one" "$A/ca/two"; echo 1 > "$A/ca/one/first.txt"; echo p > "$L/p1.txt"; echo p > "$L/p2.txt"; echo p > "$L/p3.txt"; sleep 1
  R=/config/e2e-adv/ca; H="$A/ca/one/meanwhile.txt"
  run $SSH -- "lsc|$R/one" "lsc|$R/two" "touchhost|$H" "sleep|2" "lsc|$R/one"; rm -f "$H"
  chk "no cache unless the site has it: what appeared meanwhile is shown" "[ $RC -eq 0 ] && has ' meanwhile.txt '"
  H="$A/ca/one/mean2.txt"
  for p in sftp scp; do
    H="$A/ca/one/mean-$p.txt"
    run $SSH proto=$p x.cacheDirs=1 -- "lsc|$R/one" "lsc|$R/two" "touchhost|$H" "sleep|2" "lsc|$R/one" "cc|true" "lsc|$R/two" "lsc|$R/one"
    chk "$p, visited directories cached: shown as it was, and again from the server after a remote command" "[ \$(grepn ' mean-$p.txt ' $OUT) = 1 ]"
    H="$A/ca/one/mear-$p.txt"
    run $SSH proto=$p x.cacheDirs=1 -- "lsc|$R/one" "lsc|$R/two" "touchhost|$H" "sleep|2" "lsc|$R/one" "sleep|1" "ls|$R/one"
    chk "$p: Refresh reads it again" "[ \$(grepn ' mear-$p.txt ' $OUT) = 1 ]"
  done
  run $SSH x.cacheDirs=1 x.cacheDirChanges=1 -- "lsc|$R/one" "lsc|$R/two" "put|$L/p1.txt|$R/one" "lsc|$R/one" "lsc|$R/two" "parallel|$L/p2.txt|$R/one" "lsc|$R/one" "lsc|$R/two" "qput|$L/p3.txt|$R/one" qwait "lsc|$R/one" "rename|p1.txt|q1.txt" "lsc|$R/two" "lsc|$R/one"
  chk "our own uploads (also of parallel connections and of the queue) and renames are never hidden by the cache" \
      "[ $RC -eq 0 ] && [ \$(grepn ' p1.txt ' $OUT) = 3 ] && [ \$(grepn ' p2.txt ' $OUT) = 3 ] && [ \$(grepn ' p3.txt ' $OUT) = 2 ] && [ \$(grepn ' q1.txt ' $OUT) = 1 ]"
  : > "$LOG"; run $SSH x.cacheDirChanges=1 x.cachePermanent=1 -- "lsc|$R" "lsc|$R/one" "lsc|$R" "lsc|$R/one"; N1=$(grepn 'Cached directory change via' "$LOG")
  : > "$LOG"; run $SSH x.cacheDirChanges=1 x.cachePermanent=1 -- "lsc|$R/one"; N2=$(grepn 'Cached directory change via' "$LOG")
  : > "$LOG"; run $SSH x.cacheDirChanges=1 -- "lsc|$R/one"; N3=$(grepn 'Cached directory change via' "$LOG")
  : > "$LOG"; run $SSH -- "lsc|$R" "lsc|$R/one" "lsc|$R" "lsc|$R/one"; N4=$(grepn 'Cached directory change via' "$LOG")
  chk "directory changes are remembered ($N1), in the next session only with the permanent cache ($N2, without $N3), and not at all by default ($N4)" "[ $N1 -ge 1 ] && [ $N2 = 1 ] && [ $N3 = 0 ] && [ $N4 = 0 ]"
  run $SSH x.cacheDirs=1 x.cacheDirChanges=1 x.cachePermanent=1 -- "ls|$R/gone" ; mkdir -p "$A/ca/gone"; sleep 1
  run $SSH x.cacheDirChanges=1 x.cachePermanent=1 -- "ls|$R/gone" "ls|$R"; rm -rf "$A/ca/gone"; sleep 2
  run $SSH x.cacheDirChanges=1 x.cachePermanent=1 -- "ls|$R/gone" "ls|$R/one"
  chk "a remembered directory that is gone is an error, not an empty directory" "[ $RC -eq 2 ] && has 'FAIL ls|$R/gone' && has 'OK   ls|$R/one'"
  fi

  if part directories-symbolic; then
  echo "== advanced: directories - symbolic links"
  mkdir -p "$A/ln/dir" "$A/ln/target"; echo inside > "$A/ln/target/inside.txt"; ln -s ../target "$A/ln/dir/todir"; ln -s ../target/inside.txt "$A/ln/dir/tofile"; echo plain > "$A/ln/dir/plain.txt"; sleep 1
  mkdir -p "$AF/ln/target" "$AF/ln/dir"; echo inside > "$AF/ln/target/inside.txt"; echo plain > "$AF/ln/dir/plain.txt"; ln -s ../target "$AF/ln/dir/todir"; chmod -R a+rwX "$AF/ln"
  R=/config/e2e-adv/ln
  for p in sftp scp; do
    run $SSH proto=$p -- "ls|$R/dir";                   chk "$p: links are resolved: the one to a directory is a directory" "has '^  d .* todir ' && has '^  - .* tofile '"
    run $SSH proto=$p x.resolveLinks=0 -- "ls|$R/dir" "ls|$R/dir/todir";  chk "$p: not resolved: both are just links; it can be entered" "has '^  - .* todir ' && has ' inside.txt '"
  done
  for e in "sftp|$SSH|/config/e2e-adv/ln|$A/ln" "ftp|$FTP|/home/winscp/e2e-adv/ln|$AF/ln" "scp|$SSH proto=scp|/config/e2e-adv/ln|$A/ln"; do
    IFS='|' read -r n opts R H <<< "$e"
    mkdir -p "$L/nf-$n" "$L/fo-$n"
    run $opts -- "ls|$R" "get|$R/dir|$L/nf-$n"; run $opts x.followLinks=1 -- "ls|$R" "get|$R/dir|$L/fo-$n"
    # (with SCP the server's scp -r always goes into them)
    chk "$n: a directory is downloaded without what is behind its links to directories, with \"Follow\" with it" "{ [ $n = scp ] || [ ! -e $L/nf-$n/dir/todir/inside.txt ]; } && [ -f $L/nf-$n/dir/plain.txt ] && [ \"\$(C1 $L/fo-$n/dir/todir/inside.txt)\" = inside ]"
    mkdir -p "$H/del-$n"; chmod 777 "$H/del-$n"; ln -s ../target "$H/del-$n/todir"; ln -s target "$H/lone-$n"; sleep 1
    run $opts x.followLinks=1 -- "ls|$R" "rm|del-$n" "ls|$R" "rm|lone-$n"; sleep 1
    chk "$n: deleting with \"Follow\" removes the links, never what they point to" "[ $RC -eq 0 ] && [ ! -e $H/del-$n ] && [ ! -L $H/lone-$n ] && [ \"\$(C1 $H/target/inside.txt)\" = inside ]"
  done
  mkdir -p "$A/ln/mirror"; ln -s ../target "$A/ln/mirror/todir"; sleep 1
  run $SSH x.followLinks=1 -- "sync|$L/empty|/config/e2e-adv/ln/mirror|up|delete"; sleep 1
  chk "Synchronize with delete and \"Follow\" neither" "[ \"\$(C1 $A/ln/target/inside.txt)\" = inside ]"
  unset WINSCP_SESSIONLOG
  fi

  if part directories-interface; then
  echo "== advanced: directories - the interface"
  advset d1 v0 "advanced.rememberDir=1;advanced.cacheDirs=1;advanced.cacheDirChanges=1;advanced.cachePermanent=1;advanced.resolveLinks=0;advanced.followLinks=1;advanced.syncBrowsing=1"
  chk "the page stores all of them" "ghas 'd1 ok=1 cacheDirChanges=true cacheDirs=true cachePermanent=true followLinks=true rememberDir=true resolveLinks=false syncBrowsing=true\$'"
  advset d2 v0 "advanced.rememberDir=1"; advset d3 v0 "advanced.resolveLinks=0"
  mkdir -p "$L/br/sub/deep" "$A/br/sub/deep"; sleep 1
  gui WINSCP_UITEST="connectsite|d2;nav|right|/config/e2e-adv/br/sub;nav|left|$L/br;tabdo|close|0;siteinfo|d2;connectsite|d2;paths;nav|right|/config/e2e-adv/ca;closewindow"
  chk "Remember last used directory: closing the tab stores where the panels were, the next session starts there" "ghas 'd2 ok=1 .*remotedir=</config/e2e-adv/br/sub> localdir=<$L/br>' && ghas 'left=<$L/br> right=</config/e2e-adv/br/sub>'"
  gui WINSCP_UITEST="siteinfo|d2;siteinfo|v0"; chk "closing the window too" "ghas 'd2 ok=1 .*pass=<winscp123>.*remotedir=</config/e2e-adv/ca>'"
  gui WINSCP_UITEST="connectsite|v0;nav|right|/config/e2e-adv/br;tabdo|close|0;siteinfo|v0"; chk "without the option the site stays as it is" "ghas 'v0 ok=1 .*remotedir=<> localdir=<>'"
  gui WINSCP_UITEST="siteopts|d1|rememberDir=0;connectsite|d1;nav|right|/config/e2e-adv/br;nav|left|$L/br;paths;enter|right|sub;paths;connectsite|v0;nav|right|/config/e2e-adv/br;nav|left|$L/br;paths;enter|right|sub;paths;tab|0;paths"
  chk "Synchronize browsing of the site: the other panel follows; it is off in the tab of another site, and on again back in the first" \
      "[ \"\$(grep -a '^.paths' $GO | sed 's|$L|L|; s|/config/e2e-adv|R|' | cut -d' ' -f2- | tr '\n' '/')\" = 'left=<L/br> right=<R/br> sync=1/left=<L/br/sub> right=<R/br/sub> sync=1/left=<L/br> right=<R/br> sync=0/left=<L/br> right=<R/br/sub> sync=0/left=<L/br/sub> right=<R/br/sub> sync=1/' ]"
  gui WINSCP_UITEST="paths|1;connectsite|v0;paths;tabdo|close|0;paths"; chk "switched on by hand it stays on for the tabs of sites without the option, as before" "[ \$(grep -ac 'sync=1' $GO) = 3 ]"
  gui WINSCP_UITEST="connectsite|d3;nav|right|/config/e2e-adv/ln/dir;enter|right|todir;paths"; chk "links not resolved: a double click still opens the directory behind one" "ghas 'right=</config/e2e-adv/ln/dir/todir>'"
  fi

  if part connection; then
  echo "== advanced: connection - Internet protocol version, buffers"
  helper "$L/f1.log" "$E2E/proxy.py" fwd $((AP+2)) "$L/f1.log" 2223; helper "$L/f2.log" "$E2E/proxy.py" fwd $((AP+3)) "$L/f2.log" 2224; ready "$L/f1.log"; ready "$L/f2.log"
  LH="host=localhost port=$((AP+2)) user=winscp pass=winscp123"
  fam() { grep -o 'IPv[46]' "$1" | sort -u | tr -d '\n'; }
  if grep -q '^no IPv6' "$L/f1.log"; then skip "IPv6: this machine has none"; else
    : > "$L/f1.log"; run $LH x.ipVersion=1 -- "ls" parallel; A4="$(fam "$L/f1.log")"; : > "$L/f1.log"; run $LH x.ipVersion=2 -- "ls" parallel; A6="$(fam "$L/f1.log")"
    chk "SFTP: IPv4 and IPv6 as chosen, also for parallel connections ($A4, $A6)" "[ '$A4' = IPv4 ] && [ '$A6' = IPv6 ]"
    T="host=freescp-e2e-sshd port=2222 user=winscp pass=winscp123 tunnel=localhost:$((AP+3)):jumper:jump456"
    : > "$L/f2.log"; run $T x.ipVersion=1 -- ls; A4="$(fam "$L/f2.log")"; R4=$RC; : > "$L/f2.log"; run $T x.ipVersion=2 -- ls; A6="$(fam "$L/f2.log")"
    chk "with a tunnel it is the way to the tunnel's host ($A4, $A6)" "[ $R4 = 0 ] && [ $RC = 0 ] && [ '$A4' = IPv4 ] && [ '$A6' = IPv6 ]"
  fi
  run $SSH x.ipVersion=2 -- ls;  chk "IPv6 only, and the host has an IPv4 address: no connection" "[ $RC -eq 1 ]"
  export WINSCP_SESSIONLOG=1
  : > "$LOG"; run $SSH x.bufferOpt=0 -- "put|$L/big.bin|/config/e2e-adv/off" "get|/config/e2e-adv/off/big.bin|$L/empty"
  chk "without \"Optimize connection buffer size\": the system's buffers and SSH's flow control, and transfers are complete" "[ $RC -eq 0 ] && cmp -s $L/big.bin $L/empty/big.bin && grep -aq 'Send buffer: 0' $LOG && grep -aq 'Simple channel: No' $LOG"
  rm -f "$L/empty/big.bin"
  unset WINSCP_SESSIONLOG
  fi

  if part ftp; then
  echo "== advanced: FTP options (a server of our own that writes down what it is told)"
  mfs
  mf 1 -- "ls|/pub";                         chk "a server that wants an account: refused without one" "[ $RC -eq 1 ]"
  mf 1 x.ftpAccount=billing -- "ls|/pub";    chk "Account: sent, and logged in" "[ $RC -eq 0 ] && told 1 '^ACCT billing' && has ' seen.txt '"
  mf 0 -- "ls|/pub";                         chk "without options nothing but the usual is sent" "[ $RC -eq 0 ] && ! told 0 'SITE\|HOST\|ACCT'"
  NL=$'\n'; mf 0 "x.ftpPostLogin=SITE UMASK 022${NL}SITE TWO" -- "ls|/pub" "qget|seen.txt|$L/empty" qwait drop reconnect "ls|/pub"
  chk "post login commands: in order, in every connection of the session (queue, reconnect)" "[ $RC -eq 0 ] && [ -f $L/empty/seen.txt ] && [ \"\$(grep -a '^SITE' $L/m0.log | tr '\n' ';')\" = 'SITE UMASK 022;SITE TWO;SITE UMASK 022;SITE TWO;SITE UMASK 022;SITE TWO;' ]"
  rm -f "$L/empty/seen.txt"
  mf 4 "x.ftpPostLogin=SITE REFUSED" -- "ls|/pub"; chk "a post login command the server refuses is said" "has 'Refused'"
  mf 0 x.ftpMlsd=2 x.ftpListAll=1 -- "ls|/pub";    chk "hidden files: LIST -a" "told 0 '^LIST -a' && has ' .hidden '"
  mf 0 x.ftpMlsd=2 x.ftpListAll=2 -- "ls|/pub";    chk "hidden files off: plain LIST" "told 0 '^LIST' && ! told 0 '^LIST -a' && ! has ' .hidden '"
  mf 2 -- "ls|/pub";                         chk "MLSD is used where it is offered" "told 2 '^MLSD' && has ' seen.txt.mlsd '"
  mf 2 x.ftpMlsd=2 -- "ls|/pub";             chk "MLSD off: LIST" "! told 2 '^MLSD' && has ' seen.txt '"
  TMO=15 mf 3 x.ftpForcePasvIp=2 timeout=5 -- "ls|/pub";    chk "Force IP address off: the (wrong) address the server names is used" "[ $RC -ne 0 ] || ! has ' seen.txt '"
  mf 3 x.ftpForcePasvIp=1 -- "ls|/pub";      chk "Force IP address on: the server's own" "[ $RC -eq 0 ] && has ' seen.txt '"
  mf 4 -- "ls|/pub";                         chk "HOST is not sent by itself" "[ $RC -eq 0 ] && ! told 4 '^HOST'"
  mf 4 x.ftpHost=1 -- "ls|/pub";             chk "Use HOST command: sent before the login" "[ $RC -eq 0 ] && [ \"\$(grep -an '^HOST' $L/m4.log | cut -d: -f1)\" -lt \"\$(grep -an '^USER' $L/m4.log | cut -d: -f1)\" ]"
  if ! grep -q 'no IPv6' "$L/m0.log"; then
    mf 0 host=localhost x.ipVersion=1 -- "ls|/pub"; chk "FTP: IPv4, also for a host name" "[ $RC -eq 0 ] && told 0 'over IPv4' && ! told 0 'over IPv6'"
  fi
  fi

  if part proxies; then
  echo "== advanced: proxies - localhost, DNS, Telnet, a local command"
  proxylog socks; run $SSH proxy=socks5:127.0.0.1:11080 -- ls;     chk "this computer is not reached through the proxy" "[ $RC -eq 0 ] && ! inlog socks 2223"
  proxylog socks; run $SSH proxy=socks5:127.0.0.1:11080 x.proxyLocalhost=1 -- ls;     chk "unless \"Consider proxying local host connections\"" "[ $RC -eq 0 ] && inlog socks 'socks5 127.0.0.1:2223'"
  S5="host=localhost port=2223 user=winscp pass=winscp123 proxy=socks5:127.0.0.1:11080 x.proxyLocalhost=1"
  proxylog socks; run $S5 x.proxyDns=1 -- ls;          chk "DNS at the proxy end: the proxy gets the name" "[ $RC -eq 0 ] && inlog socks 'socks5 localhost:2223'"
  proxylog socks; run $S5 x.proxyDns=2 x.ipVersion=1 -- ls;  chk "not at the proxy: it gets the address" "[ $RC -eq 0 ] && inlog socks 'socks5 127.0.0.1:2223'"
  helper "$L/t.log" "$E2E/proxy.py" telnet $((AP+10)) "$L/t.log"; sleep 1
  run $SSH proxy=telnet:127.0.0.1:$((AP+10)):pu:pp x.proxyLocalhost=1 -- ls parallel;     chk "Telnet proxy" "[ $RC -eq 0 ] && has 'PARALLEL supported=1' && [ \$(grep -c '^telnet connect 127.0.0.1 2223$' $L/t.log) = 2 ]"
  run $SSH proxy=telnet:127.0.0.1:$((AP+10)):pu:pp x.proxyLocalhost=1 "x.proxyTelnetCommand=connect %host %port as %user with %pass\\n" -- ls;     chk "with a command of its own" "[ $RC -eq 0 ] && grep -q '^telnet connect 127.0.0.1 2223 as pu with pp$' $L/t.log"
  export WINSCP_SESSIONLOG=1; : > "$LOG"; rm -f "$L/pump.log"
  run $SSH $LC "x.proxyLocalCommand=$PUMP %host %port %user %proxyhost %proxyport 100%% %pass" -- "put|$L/big.bin|/config/e2e-adv/off" "get|/config/e2e-adv/off/big.bin|$L/empty" parallel "qput|$L/a.txt|/config/e2e-adv/off" qwait drop reconnect ls
  chk "local proxy command: patterns, a transfer, the parallel connection, the queue's and the reconnect go through it" \
      "[ $RC -eq 0 ] && cmp -s $L/big.bin $L/empty/big.bin && [ \$(grep -c '^127.0.0.1 2223 pu ph 77 100% p-secret$' $L/pump.log) = 4 ]"
  chk "its password is in no log, and nothing of it is left running" "! grep -aq p-secret $LOG && ! grep -aq p-secret $FREESCP_LOG_DIR/freescp.log && [ \$(left $L/pump.py) = 0 ]"
  unset WINSCP_SESSIONLOG
  rm -f "$L/pump.log"; run host=freescp-e2e-sshd port=2222 user=winscp pass=winscp123 "tunnel=127.0.0.1:2224:jumper:jump456" $LC "x.proxyLocalCommand=$PUMP %host %port" -- ls
  chk "with a tunnel the command connects to the tunnel's host" "[ $RC -eq 0 ] && [ \"\$(cat $L/pump.log)\" = '127.0.0.1 2224' ]"
  run $SSH $LC "x.proxyLocalCommand=echo no route today >&2; exit 3" -- ls;  chk "a command that fails: what it said is in the message" "[ $RC -eq 1 ] && has 'no route today'"
  run $SSH $LC "x.proxyLocalCommand=e2e-no-such-program %host" -- ls;        chk "a command that does not exist" "[ $RC -eq 1 ] && has 'e2e-no-such-program'"
  run $SSH $LC timeout=2 stall=1000 "x.proxyLocalCommand=sleep 987$$" -- ls;              chk "a command that never answers: given up, and ended" "[ $RC -eq 1 ] && [ \$(left 'sleep 987$$') = 0 ]"
  run $SSH proxy=local:ph:77 x.proxyLocalhost=1 "answers=u2|p2" "x.proxyLocalCommand=$PUMP %host %port %user %pass" -- ls;    chk "%user and %pass that are not known are asked for" "[ $RC -eq 0 ] && has PROMPT && grep -q '2223 u2 p2$' $L/pump.log"
  run $FTP $LC "x.proxyLocalCommand=$PUMP %host %port" -- ls;                chk "FTP cannot use one: an error, not a connection past the proxy" "[ $RC -eq 1 ] && has 'SFTP and SCP only'"
  fi

  if part commands; then
  echo "== advanced: commands of an imported site"
  mfs; M="$L/ran"; cm() { rm -f "$M"; run $SSH $LC x.commandsUnseen=1 "x.proxyLocalCommand=touch $M; $PUMP %host %port" "$@" -- ls; }
  cm noquery=1;                          chk "nobody to ask: not run, not connected" "[ $RC -eq 1 ] && [ ! -e $M ]"
  cm;                                    chk "asked, with the command as it would run; Enter refuses" "[ $RC -eq 1 ] && [ ! -e $M ] && has 'On this computer (local proxy command): touch .*pump.log 127.0.0.1 2223'"
  WINSCP_QUERY_ANSWER=Connect cm;        chk "\"Connect\": it runs" "[ $RC -eq 0 ] && [ -e $M ]"
  mf 0 x.commandsUnseen=1 "x.ftpPostLogin=SITE DANGER" -- "ls|/pub";  chk "the same for post login commands: the server is not even connected to" "[ $RC -eq 1 ] && ! told 0 'connection'"
  mf 0 x.commandsUnseen=1 -- "ls|/pub";  chk "without any command there is no question" "[ $RC -eq 0 ] && ! has CONFIRM"
  { printf '[Sessions\\cmdsite]\r\nHostName=127.0.0.1\r\nPortNumber=2223\r\nUserName=winscp\r\nPasswordPlain=winscp123\r\nFSProtocol=2\r\nProxyMethod=5\r\nProxyLocalhost=1\r\n'
    printf '%s\r\n' "ProxyTelnetCommand=touch $M; $PUMP %host %port"
    printf '[Sessions\\opts]\r\nHostName=ftp.example.com\r\nPortNumber=21\r\nUserName=u\r\nFSProtocol=5\r\nAddressFamily=1\r\nFtpAccount=acc\r\nPostLoginCommands=SITE%%20A%%0ASITE%%20B\r\nFtpListAll=1\r\nFtpUseMlsd=1\r\nDeleteToRecycleBin=1\r\nRecycleBinPath=/bin2\r\nTimeDifference=0.125\r\nTimeDifferenceAuto=0\r\nConsiderDST=1\r\nCacheDirectories=0\r\nUpdateDirectories=0\r\nCacheDirectoryChanges=0\r\nPreserveDirectoryChanges=0\r\nResolveSymlinks=0\r\n'; } > "$L/WinSCP.ini"
  rm -f "$M"
  gui WINSCP_DIALOG_ACCEPT=importsites WINSCP_DIALOG_SET="importsites.importSource=WinSCP INI file;importsites.importFile=$L/WinSCP.ini" WINSCP_LOGIN_ACTIONS="import" WINSCP_UITEST="login;siteopts|cmdsite;siteopts|opts;connectsite|cmdsite;mainstatus;workspace|folder|"
  chk "Import Sites: the options are taken over" "ghas 'opts ok=1 ftpAccount=acc commandsUnseen=true ftpListAll=2 ftpMlsd=2 ftpPostLogin=SITE A.nSITE B ipVersion=1 recycleDeleted=true recyclePath=/bin2 resolveLinks=false timeOffset=180 timeOffsetAuto=false'"
  chk "the import says which commands come along, and connecting asks: refused, nothing has run" "ghas 'cmdsite.*It runs commands or gives rights when it connects' && ghas 'query. Do you want to connect to this imported site.* -> Cancel' && ghas \"mainstatus\\] protocol=''\" && [ ! -e $M ]"
  gui WINSCP_UITEST="connectsite|cmdsite;siteopts|cmdsite"; chk "it asks again as long as the answer is no" "ghas ' -> Cancel' && ghas 'commandsUnseen=true' && [ ! -e $M ]"
  gui WINSCP_QUERY_ANSWER=Connect WINSCP_UITEST="connectsite|cmdsite;mainstatus;siteopts|cmdsite"; chk "\"Connect\": it runs, and is not asked again" "ghas \"protocol='SFTP-\" && ! ghas 'commandsUnseen' && [ -e $M ]"
  rm -f "$M"; gui WINSCP_UITEST="connectsite|cmdsite;mainstatus"; chk "the next time there is no question" "! ghas 'query' && ghas \"protocol='SFTP-\" && [ -e $M ]"

  mkdir -p "$L/putty"; printf 'HostName=h.example.com\nProtocol=ssh\nPortNumber=22\nAddressFamily=2\nCompression=1\nProxyMethod=5\nProxyTelnetCommand=run-this %%host\n' > "$L/putty/psite"
  gui WINSCP_DIALOG_ACCEPT=importsites WINSCP_DIALOG_SET="importsites.importSource=PuTTY;importsites.importFile=$L/putty" WINSCP_LOGIN_ACTIONS="import" WINSCP_UITEST="login;siteopts|psite"
  chk "a PuTTY session: its options, its command to be confirmed, and nothing it does not say" "ghas 'psite ok=1 commandsUnseen=true compression=true ipVersion=2 proxyLocalCommand=run-this %host\$'"
  printf '<?xml version="1.0"?><FileZilla3><Servers><Server><Host>f.example.com</Host><Port>22</Port><Protocol>1</Protocol><User>u</User><Name>fzsite</Name>fzsite</Server></Servers></FileZilla3>' > "$L/sm.xml"
  gui WINSCP_DIALOG_ACCEPT=importsites WINSCP_DIALOG_SET="importsites.importSource=FileZilla;importsites.importFile=$L/sm.xml" WINSCP_LOGIN_ACTIONS="import" WINSCP_UITEST="login;siteopts|fzsite"
  chk "a FileZilla site: as a new site here, without WinSCP's defaults" "ghas '^\[siteopts\] fzsite ok=1 \$'"
  gui WINSCP_UITEST="siteopts|cmdsite|ipVersion=1;connectsite|cmdsite;terminal"; X="$(sed -n 's/^\[terminal\] //p' "$GO")"
  chk "Open Terminal goes through the same command and protocol version" "grep -q \"^ssh -4 -o 'ProxyCommand=touch .*pump.log 127.0.0.1 2223' -p 2223 -- 'winscp@127.0.0.1'\" '$X'"; rm -f "$X"
  fi

  if part dialog-connection; then
  echo "== advanced: the dialog (Connection, Proxy, FTP)"
  advset n1 v0 "advanced.ipv6=1;advanced.bufferOpt=0;advanced.proxyType=5;advanced.proxyLocalCommand=nc %host %port;advanced.proxyLocalhost=1;advanced.proxyDns=2"
  chk "SFTP: stored" "ghas 'n1 ok=1 bufferOpt=false ipVersion=2 proxyDns=1 proxyLocalCommand=nc %host %port proxyLocalhost=true\$'"
  advset n2 v0 "advanced.proxyType=5"; chk "a local proxy without a command is refused" "ghas 'enter the local proxy command' && ghas '^\[siteopts\] n2 ok=1 \$'"
  advset n3 f0 "advanced.ftpAccount=acc;advanced.ftpPostLogin=SITE A\nSITE B;advanced.ftpMlsd=2;advanced.ftpListAll=1;advanced.ftpForcePasvIp=1;advanced.ftpHost=1;advanced.ipv4=1"
  chk "FTP: stored" "ghas 'n3 ok=1 ftpAccount=acc ftpForcePasvIp=1 ftpHost=1 ftpListAll=1 ftpMlsd=2 ftpPostLogin=SITE A.nSITE B ipVersion=1\$'"
  fi

  if part ssh; then
  echo "== advanced: SSH - compression, ciphers, key exchange"
  export WINSCP_SESSIONLOG=1
  CI=chacha20,aes,aesgcm,3des,WARN,des,blowfish,arcfour
  KX=ecdh,ntru-curve25519,mlkem-curve25519,mlkem-nist,dh-gex-sha1,dh-group18-sha512,dh-group17-sha512,dh-group16-sha512,dh-group15-sha512,dh-group14-sha1,rsa,WARN,dh-group1-sha1
  slog $SSH -- info; chk "by default no compression, and AES" "! has 'Compression = zlib' && has 'Encryption algorithm = AES' && ! grep -aq 'Doing ECDH key exchange' $LOG"
  slog $SSH x.compression=1 x.cipherList=$CI x.kexList=$KX -- info "put|$L/big.bin|/config/e2e-adv/off" "get|/config/e2e-adv/off/big.bin|$L/empty"
  chk "compression, the preferred cipher and the preferred key exchange are what the connection uses" "[ $RC -eq 0 ] && has 'Compression = zlib' && has 'Encryption algorithm = ChaCha20' && grep -aq 'Doing ECDH key exchange' $LOG && cmp -s $L/big.bin $L/empty/big.bin"
  slog host=freescp-e2e-sshd port=2222 user=winscp pass=winscp123 "tunnel=127.0.0.1:2224:jumper:jump456" x.compression=1 x.cipherList=$CI x.kexList=$KX -- ls
  chk "the tunnel's connection too" "[ $RC -eq 0 ] && [ \$(grepn 'Doing ECDH key exchange' $LOG) = 2 ] && [ \$(grepn 'Initialised ChaCha20 .* outbound' $LOG) = 2 ]"
  W1="WARN,${CI/WARN,/}"
  run $SSH x.cipherList=$W1 -- ls;                             chk "a cipher below the \"warn\" line is asked about" "[ $RC -eq 0 ] && has 'CONFIRM Security Alert'"
  WINSCP_QUERY_ANSWER=No run $SSH x.cipherList=$W1 -- ls;      chk "and not used if the answer is no" "[ $RC -eq 1 ]"
  head -c 5000000 /dev/urandom > "$L/five.bin"
  slog $SSH x.rekeyData=1M -- "put|$L/five.bin|/config/e2e-adv/off" "get|/config/e2e-adv/off/five.bin|$L/empty"; N1=$(grepn 'Initiating key re-exchange' "$LOG")
  chk "keys are exchanged again after 1 MB ($N1 times), the transfers are intact" "[ $RC -eq 0 ] && [ $N1 -ge 4 ] && cmp -s $L/five.bin $L/empty/five.bin"
  rm -f "$L/empty"/*.bin
  fi

  if part sftp; then
  echo "== advanced: SFTP"
  export WINSCP_SESSIONLOG=1
  run $SSH "x.sftpServer=touch /config/e2e-adv/off/server-ran; exec $SV" -- "ls|/config" parallel; sleep 1;   chk "SFTP server: that command serves the session" "[ $RC -eq 0 ] && has 'PARALLEL supported=1' && [ -e $A/off/server-ran ]"
  run $SSH x.sftpServer=/no/such/sftp-server -- ls;            chk "one that does not exist: no session" "[ $RC -eq 1 ]"
  slog $SSH x.sftpMaxVersion=2 -- ls;                          chk "protocol version: the server is asked for 2" "grep -aq 'Got higher version than asked for' $LOG"
  slog $SSH -- "ls|/config/e2e-adv/ln"; N1=$(grepn SSH_FXP_REALPATH "$LOG"); slog $SSH x.sftpRealPath=2 -- "ls|/config/e2e-adv/ln" "ls|/config/e2e-adv/ln/../ln"; N2=$(grepn SSH_FXP_REALPATH "$LOG")
  chk "paths canonicalized on the server ($N1 requests), or not ($N2)" "[ $RC -eq 0 ] && [ $N1 -ge 1 ] && [ $N2 = 0 ]"
  mkdir -p "$A/sv"; echo r > "$A/sv/r1.txt"; echo r > "$A/sv/r2.txt"; echo t > "$A/sv/old.txt"; TZ=UTC touch -t 196001021200 "$A/sv/old.txt"; sleep 1
  slog $SSH -- "ls|/config/e2e-adv/sv" "rename|r1.txt|r3.txt"; N1=$(grepn 'SSH_FXP_RENAME' "$LOG"); slog $SSH x.posixRename=1 -- "ls|/config/e2e-adv/sv" "rename|r2.txt|r4.txt"; N2=$(grepn 'SSH_FXP_RENAME' "$LOG"); sleep 1
  chk "POSIX rename: the server's extension instead of the protocol's rename" "[ $N1 = 1 ] && [ $N2 = 0 ] && [ -e $A/sv/r3.txt ] && [ -e $A/sv/r4.txt ] && [ ! -e $A/sv/r2.txt ]"
  run $SSH -- "ls|/config/e2e-adv/sv" "ln|good|r3.txt"; run $SSH x.sftpBugSymlink=2 -- "ls|/config/e2e-adv/sv" "ln|bad|/config/e2e-adv/sv/turned"; sleep 1
  chk "order of the link command's arguments: detected; as the protocol says it, OpenSSH makes the link the other way round" "[ \"\$(readlink $A/sv/good)\" = r3.txt ] && [ ! -L $A/sv/bad ] && [ -L $A/sv/turned ]"
  run $SSH -- "ls|/config/e2e-adv/sv"; T1="$(sed -n 's/.* old.txt  .\(.*\)\] .*/\1/p' "$OUT")"; run $SSH x.sftpBugSignedTs=2 -- "ls|/config/e2e-adv/sv"; T2="$(sed -n 's/.* old.txt  .\(.*\)\] .*/\1/p' "$OUT")"
  chk "timestamps before 1970: $T1, taken as the protocol says it: $T2" "echo '$T1' | grep -q 1960 && ! echo '$T2' | grep -q 1960"
  if [ "${E2E_HAVE_KBDINT:-0}" = 1 ]; then
    : > "$L/ns.log"; "$DATA/venv/bin/python" "$E2E/nosftp_sshd.py" $((AP+11)) "$L" freescp-e2e-sshd > "$L/ns.log" 2>&1 & ADVPIDS="$ADVPIDS $!"; ready "$L/ns.log"
    NS="port=$((AP+11)) user=shell pass=only-shell timeout=8"
    run $NS -- ls;                                             chk "a server without SFTP: no session" "[ $RC -eq 1 ] && grep -q ready $L/ns.log && ! has 'Timeout waiting'"
    run $NS x.scpFallback=1 -- "ls|/config/e2e-adv/sv" info;   chk "with \"Allow SCP fallback\": SCP" "[ $RC -eq 0 ] && has ' r3.txt ' && has \"protocol='SCP\""
  else skip "SCP fallback: asyncssh not available"; fi
  fi

  if part scp; then
  echo "== advanced: SCP / Shell"
  export WINSCP_SESSIONLOG=1
  for p in scp sftp; do
    run $SSH proto=$p -- "cc|echo shell=\$0";                    B="$(sed -n 's/^OUT shell=//p' "$OUT")"
    run $SSH proto=$p x.shell=/bin/sh -- "cc|echo shell=\$0";    chk "$p: shell (else $B); with SFTP that of the custom commands" "[ '$B' != /bin/sh ] && has '^OUT shell=/bin/sh'"
  done
  slog $SC -- "ls|/config/e2e-adv/sv" "put|$L/a.txt|/config/e2e-adv/sv"; cp "$LOG" "$L/scp0.log"
  slog $SC x.clearAliases=0 x.clearNationalVars=0 x.lookupGroups=2 x.returnVar=? x.lsFullTime=0 -- "ls|/config/e2e-adv/sv" "put|$L/w.txt|/config/e2e-adv/sv"; sleep 1
  chk "by default: aliases and national variables cleared, groups looked up, return code variable detected, full timestamps" \
      "grep -aq '^> .*unalias' $L/scp0.log && grep -aq '^> .*unset \"LANG' $L/scp0.log && grep -aq '^> .*groups' $L/scp0.log && grep -aq '^> .*echo \"\$status\"' $L/scp0.log && grep -aq 'ls -la --full-time' $L/scp0.log && ! grep -aq '; scp .* -1 ' $L/scp0.log"
  chk "each of them off; the file arrives" \
      "[ $RC -eq 0 ] && ! grep -aq '^> .*unalias' $LOG && ! grep -aq '^> .*unset \"LANG' $LOG && ! grep -aq '^> .*groups' $LOG && ! grep -aq '^> .*echo \"\$status\"' $LOG && ! grep -aq 'full-time' $LOG && cmp -s $L/w.txt $A/sv/w.txt"
  TMO=20 slog $SC x.scp1=1 timeout=2 stall=1000 -- "put|$L/w.txt|/config/e2e-adv/off"
  chk "scp1 compatibility: scp gets -1 (which today's OpenSSH refuses)" "[ $RC -ne 0 ] && grep -aq '; scp .* -1 ' $LOG"
  run $SC "x.listingCommand=f() { echo e2e-nope >&2; ls \"\$@\"; return 1; }; f -la" -- "ls|/config/e2e-adv/sv";                       chk "a listing with warnings is shown" "[ $RC -eq 0 ] && has ' r3.txt '"
  run $SC "x.listingCommand=f() { echo e2e-nope >&2; ls \"\$@\"; return 1; }; f -la" x.ignoreLsWarnings=0 -- "ls|/config/e2e-adv/sv";  chk "or is an error, without \"Ignore LS warnings\"" "[ $RC -ne 0 ] && has 'e2e-nope'"
  # a server whose ls writes its own time without a zone: that of Tokyo, 9 hours ahead of UTC
  mkdir -p "$A/tokyo" "$L/tokyo"; echo t > "$L/tokyo/t.txt"; TZ=UTC touch -t "${DAY}0130.00" "$L/tokyo/t.txt"; cp -p "$L/tokyo/t.txt" "$A/tokyo/"; sleep 1
  tk() { TZ=Etc/GMT-5 run $SC "x.listingCommand=TZ=Asia/Tokyo ls -la" "$@" -- "ls|/config/e2e-adv/tokyo" "sync|$L/tokyo|/config/e2e-adv/tokyo|both|dry"; sed -n 's/.* t.txt  .\(.*\)\] .*/\1/p' "$OUT"; }
  T0="$(tk)"; T1="$(tk x.lsFullTime=0)"; S1="$(grep -a '^SYNC' "$OUT")"; T2="$(tk x.lsFullTime=0 x.timeOffset=-240)"; tk x.lsFullTime=0 x.timeOffset=-240 >/dev/null; S2="$(grep -a '^SYNC' "$OUT")"; T3="$(tk x.timeOffset=-240)"
  tk x.lsFullTime=0 >/dev/null; S1="$(grep -a '^SYNC' "$OUT")"
  chk "SCP time zone offset: exact with the full timestamp ($T0, with an offset too: $T3); without it the server's time ($T1), corrected by the offset ($T2)" "echo '$T0' | grep -q ' 6:30' && [ '$T0' = '$T3' ] && echo '$T1' | grep -q ' 10:30' && echo '$T2' | grep -q ' 6:30'"
  chk "and Synchronize goes by it ($S1; $S2)" "[ '$S1' = 'SYNC 1 change(s)' ] && [ '$S2' = 'SYNC 0 change(s)' ]"
  unset WINSCP_SESSIONLOG
  run $SSH x.commandsUnseen=1 "x.sftpServer=touch /config/e2e-adv/off/unseen; exec $SV" -- ls; sleep 1; chk "the server, shell and listing command of an imported site are asked about as well" "[ $RC -eq 1 ] && has 'SFTP server): touch' && [ ! -e $A/off/unseen ]"
  fi

  if part dialog-ssh; then
  echo "== advanced: the dialog (SSH, SFTP, SCP/Shell)"
  advset s1 v0 "advanced.compression=1;advanced.cipherList=1;advanced.cipherListUp=1;advanced.kexList=0;advanced.kexListDown=2;advanced.rekeyMinutes=30;advanced.rekeyData=512M;advanced.sftpServer=$SV;advanced.sftpMaxVersion=4;advanced.posixRename=1;advanced.sftpRealPath=2;advanced.sftpBugSymlink=1;advanced.shell=/bin/sh"
  chk "SFTP: stored" "ghas 's1 ok=1 cipherList=chacha20,aes,aesgcm,3des,WARN,des,blowfish,arcfour compression=true kexList=mlkem-curve25519,mlkem-nist,ntru-curve25519,ecdh,.* posixRename=true rekeyData=512M rekeyMinutes=30 sftpBugSymlink=1 sftpMaxVersion=3 sftpRealPath=2 sftpServer=$SV shell=/bin/sh\$'"
  advset s2 c0 "advanced.listingCommand=ls -gla;advanced.ignoreLsWarnings=0;advanced.lsFullTime=0;advanced.clearAliases=0;advanced.clearNationalVars=0;advanced.scp1=1;advanced.returnVar=status;advanced.lookupGroups=0"
  chk "SCP: stored" "ghas 's2 ok=1 clearAliases=false clearNationalVars=false ignoreLsWarnings=false listingCommand=ls -gla lookupGroups=2 lsFullTime=false returnVar=status scp1=true\$'"
  advset s3 v0 "advanced.rekeyData=lots"; chk "nonsense for the data before rekey is refused" "ghas 'data before rekey' && ghas '^\[siteopts\] s3 ok=1 \$'"
  gui WINSCP_UITEST="connectsite|s1;sessioninfo"; chk "and the site connects with them" "ghas 'ChaCha20' && ghas 'zlib'"
  fi

  if part s3; then
  echo "== advanced: S3"
  helper "$L/s3.log" "$E2E/minis3.py" $((AP+0)) "$L/s3.log"; ready "$L/s3.log"
  fs() { : > "$L/s3.log"; run host=127.0.0.1 port=$((AP+0)) user=KEY1 pass=SECRET1 proto=s3 "$@" -- "ls|/bucket1"; }
  s3told() { grep -q -- "$1" "$L/s3.log"; }
  fs;                              chk "by default: region us-east-1, the bucket in the path, no token, nobody else pays" "[ $RC -eq 0 ] && has ' f.txt ' && s3told 'GET /bucket1.* host=127.0.0.1:$((AP+0)) .*KEY1/[0-9]*/us-east-1/s3' && ! s3told 'payer=requester' && ! s3told 'token=[^-]'"
  fs x.s3Region=eu-west-3;         chk "default region: it signs the requests" "[ $RC -eq 0 ] && s3told 'KEY1/[0-9]*/eu-west-3/s3' && ! s3told us-east-1"
  fs x.s3RequesterPays=1;          chk "requester pays" "[ $RC -eq 0 ] && s3told 'GET /bucket1.*x-amz-request-payer=requester'"
  fs s3token=TOKEN1;               chk "session token" "[ $RC -eq 0 ] && s3told 'x-amz-security-token=TOKEN1'"
  proxylog http; fs x.s3VirtualHost=1 proxy=http:127.0.0.1:13128
  chk "URL style Virtual Host: the bucket is asked for in the host name (seen by a proxy)" "inlog http 'bucket1.127.0.0.1'"
  printf '[default]\naws_access_key_id=FILEKEY\naws_secret_access_key=FILESECRET\naws_session_token=FILETOKEN\n[work]\naws_access_key_id=WORKKEY\naws_secret_access_key=WORKSECRET\naws_session_token=WORKTOKEN\n' > "$L/awscred"; chmod 600 "$L/awscred"
  ES="AWS_ACCESS_KEY_ID=ENVKEY AWS_SECRET_ACCESS_KEY=ENVSECRET AWS_SESSION_TOKEN=ENVTOKEN AWS_CONFIG_FILE=/dev/null"; FS="AWS_SHARED_CREDENTIALS_FILE=$L/awscred AWS_CONFIG_FILE=/dev/null AWS_METADATA_SERVICE_TIMEOUT=1"
  (export $ES; fs x.s3Env=1; echo "$RC" > "$L/rc"); chk "credentials from the environment: the variables, not what is in the site" "[ \$(cat $L/rc) = 0 ] && s3told 'Credential=ENVKEY/.*token=ENVTOKEN' && ! s3told KEY1"
  (export $FS; fs x.s3Env=1; echo "$RC" > "$L/rc"); chk "from the credentials file" "[ \$(cat $L/rc) = 0 ] && s3told 'Credential=FILEKEY/.*token=FILETOKEN'"
  (export $FS; fs x.s3Env=1 x.s3Profile=work; echo "$RC" > "$L/rc"); chk "a profile of it" "[ \$(cat $L/rc) = 0 ] && s3told 'Credential=WORKKEY/.*token=WORKTOKEN'"
  (export $FS; fs x.s3Env=1 x.s3Profile=nobody; echo "$RC" > "$L/rc"); chk "a profile that is not there is an error" "[ \$(cat $L/rc) = 1 ] && has 'nobody' && ! s3told GET"
  (export AWS_ACCESS_KEY_ID=minioadmin AWS_SECRET_ACCESS_KEY=minioadmin123 AWS_SESSION_TOKEN= AWS_CONFIG_FILE=/dev/null AWS_METADATA_SERVICE_TIMEOUT=1
   run port=9101 proto=s3 x.s3Env=1 -- "put|$L/a.txt|/testbucket" "ls|/testbucket" parallel "qget|a.txt|$L/empty" qwait "rm|a.txt"; echo "$RC" > "$L/rc")
  chk "a real server with them: upload, parallel connection, queue" "[ \$(cat $L/rc) = 0 ] && has 'PARALLEL supported=1' && cmp -s $L/a.txt $L/empty/a.txt"; rm -f "$L/empty/a.txt"
  # temporary credentials of the real server (AWS's AssumeRole, as MinIO answers it): worth nothing without their token
  read -r TAK TSK TTOK <<< "$(python3 "$(dirname "$0")/e2e/ststoken.py" 9101 minioadmin minioadmin123 2>&1 | tail -1)"
  TS="port=9101 proto=s3 user=$TAK pass=$TSK"
  run $TS "s3token=$TTOK" -- "ls|/testbucket" parallel; chk "temporary credentials with their session token: the real server accepts them" "[ -n '$TTOK' ] && [ $RC -eq 0 ] && has 'PARALLEL supported=1'"
  run $TS -- "ls|/testbucket";                          chk "without the token it does not" "[ -n '$TTOK' ] && [ $RC -ne 0 ]"
  gui WINSCP_UITEST="savesite|z0|127.0.0.1:$((AP+0)):KEY1:SECRET1||||||s3;siteopts|z0"; chk "S3 sites of before: as they were" "ghas '^\[siteopts\] z0 ok=1 \$'"
  advset z1 z0 "advanced.s3Region=eu-west-3;advanced.s3UrlStyle=1;advanced.s3RequesterPays=1;advanced.s3Token=TOK EN\n9"
  chk "the page stores them (a token without the blanks that come with copying)" "ghas 'z1 ok=1 s3Token=TOKEN9 s3Region=eu-west-3 s3RequesterPays=true\$'"
  : > "$L/s3.log"; gui WINSCP_UITEST="connectsite|z1;nav|right|/bucket1;print|right"; chk "and the site connects with them" "ghas f.txt && s3told 'eu-west-3/s3.*token=TOKEN9 x-amz-request-payer=requester'"
  gui WINSCP_MASTER_PASSWORD=mm WINSCP_UITEST="master|set|mm;siteopts|z1;renamesite|z1|z9;siteopts|z9"
  CONF="$(defaults read "$DOM" 2>/dev/null; cat "$HOME/.config/$ORG"/*.conf 2>/dev/null)"
  chk "the token is a secret: encrypted by the master password, and kept when the site is renamed" "ghas 'z1 ok=1 .*s3Token=TOKEN9' && ghas 'z9 ok=1 .*s3Token=TOKEN9' && ! printf '%s' \"\$CONF\" | grep -q TOKEN9"
  gui WINSCP_MASTER_PASSWORD=mm WINSCP_UITEST="master|remove|mm"
  : > "$L/s3.log"; gui $FS WINSCP_LOGIN_SELECT_SITE=z0 WINSCP_LOGIN_ACTIONS="edit" WINSCP_DIALOG_SET="login.s3Env=1;login.s3Profile=work" WINSCP_LOGIN_SAVE_AS=z2 WINSCP_UITEST="login;siteinfo|z2;siteopts|z2;connectsite|z2;nav|right|/bucket1;tabnames"
  chk "Login: \"Credentials from AWS environment\" and a profile; the key is not stored" "ghas 'z2 ok=1 user= pass=<>' && ghas 'z2 ok=1 s3Env=true s3Profile=work\$' && s3told 'Credential=WORKKEY/'"
  fi
  if part s3-tags; then
  echo "== advanced: S3 tags in Properties"
  export AWS_CONFIG_FILE=/dev/null AWS_SHARED_CREDENTIALS_FILE=/dev/null AWS_METADATA_SERVICE_TIMEOUT=1
  aws() { P=$(freeport); helper "$1" "$E2E/miniaws.py" $P "$@"; ready "$1"; }
  aws "$L/tags.log" tags; GT="WINSCP_AUTOCONNECT=127.0.0.1:$P:AKIDUSER:SECRETUSER:s3 WINSCP_DIALOG_DUMP=1"; TU="nav|right|/bucket1;select|right|a.txt;props|right"
  tags() { sed -n 's/^.field. properties.tags=<\(.*\)>$/\1/p' "$GO" | tail -1; }
  gui $GT WINSCP_DIALOG_ACCEPT=properties,tag "WINSCP_DIALOG_SET=properties.addTag=1;tag.key=colour;tag.value=dark blue +ñ" WINSCP_UITEST="$TU"
  chk "a tag is added to a file" "grep -q '^TAGS a.txt colour=dark blue +ñ\$' $L/tags.log && ! ghas 'could not be'"
  gui $GT WINSCP_DIALOG_ACCEPT=properties,tag "WINSCP_DIALOG_SET=properties.addTag=1;tag.key=empty;tag.value=" WINSCP_UITEST="$TU"
  gui $GT WINSCP_DIALOG_SHOTS=$SH WINSCP_UITEST="$TU"; cp "$SH/properties.png" "$SH/properties-tags.png" 2>/dev/null; chk "one without a value, too; the first one stays [$(tags)]" "[ \"\$(tags)\" = 'colour dark blue +ñ|empty ' ]"
  gui $GT WINSCP_DIALOG_ACCEPT=properties WINSCP_UITEST="$TU"; chk "accepted without a change: nothing is sent" "[ \$(grep -c '^TAGS' $L/tags.log) = 2 ]"
  gui $GT WINSCP_DIALOG_ACCEPT=properties,tag "WINSCP_DIALOG_SET=properties.addTag=1;tag.key=empty" WINSCP_UITEST="$TU"; chk "the same key again is refused" "ghas 'Keys must be unique' && [ \$(grep -c '^TAGS' $L/tags.log) = 2 ]"
  gui $GT WINSCP_DIALOG_ACCEPT=properties "WINSCP_DIALOG_SET=properties.tags=0;properties.removeTag=1" WINSCP_UITEST="$TU"; chk "one of them is removed" "grep -q '^TAGS a.txt empty=\$' $L/tags.log"
  gui $GT WINSCP_UITEST="nav|right|/bucket1;select|right|locked.txt;props|right"; chk "tags that may not be read: no page, where saving would delete them" "ghas '^.field. properties' && ! ghas 'properties.tags'"
  fi

  if part s3-acl; then
  echo "== advanced: S3 permissions (ACLs) in Properties"
  export AWS_CONFIG_FILE=/dev/null AWS_SHARED_CREDENTIALS_FILE=/dev/null AWS_METADATA_SERVICE_TIMEOUT=1
  aws() { P=$(freeport); helper "$1" "$E2E/miniaws.py" $P "$@"; ready "$1"; }
  aws "$L/aws.log"; SA="host=127.0.0.1 port=$P user=AKIDUSER pass=SECRETUSER proto=s3"; GA="WINSCP_AUTOCONNECT=127.0.0.1:$P:AKIDUSER:SECRETUSER:s3"
  B="nav|right|/bucket1"; set_() { grep -c '^ACL' "$L/aws.log"; }; PA="WINSCP_DIALOG_ACCEPT=properties"
  field() { ghas "^\[field\] properties.$1=<$2>"; }
  run $SA -- "ls|/bucket1" "acl|a.txt|b.txt|c.txt"
  chk "read as WinSCP does: owner, AWS users, everyone; \"+\" for others" "[ $RC -eq 0 ] && has 'a.txt known=1 4500 O:F\$' && has 'b.txt known=1 4504 O:F,E:R,+\$' && has 'c.txt known=1 4550 O:F,U:R+\$'"
  chk "  ... without asking for the tags, which this server does not have" "! grep -q tagging $L/aws.log"
  gui $GA WINSCP_DIALOG_DUMP=1 WINSCP_DIALOG_SHOTS=$SH WINSCP_UITEST="$B;select|right|b.txt;props|right;columns|right"; mv "$SH/properties.png" "$SH/properties-acl.png" 2>/dev/null
  chk "the dialog shows them, and no octal permissions; the column, too" "field aclOwnerRead 1 && field aclOwnerReadAcl 1 && field aclOwnerWriteAcl 1 && field aclUsersRead 0 && field aclEveryoneRead 1 && field aclEveryoneReadAcl 0 && field aclEveryoneWriteAcl 0 && ghas 'O:F,E:R,+' && [ \$(set_) = 0 ]"
  gui $GA $PA WINSCP_UITEST="$B;select|right|b.txt;props|right"; chk "accepted without a change: nothing is sent" "[ \$(set_) = 0 ] && ! ghas 'could not be'"
  gui $GA $PA WINSCP_DIALOG_SET="properties.aclEveryoneRead=0;properties.aclUsersRead=1" WINSCP_UITEST="$B;select|right|b.txt;props|right;columns|right"
  chk "ticked and unticked: exactly that is set, the other account keeps what it has" "grep -q '^ACL b.txt AuthenticatedUsers:READ,other:READ,owner:FULL_CONTROL\$' $L/aws.log && [ \$(set_) = 1 ] && ghas 'O:F,U:R,+' && ! ghas 'could not be'"
  : > "$L/aws.log"; gui $GA $PA WINSCP_DIALOG_SET="properties.aclEveryoneRead=1" WINSCP_UITEST="$B;select|right|a.txt, c.txt;props|right"
  chk "two files with different ones: what was not touched stays different" "grep -q '^ACL a.txt AllUsers:READ,owner:FULL_CONTROL\$' $L/aws.log && grep -q '^ACL c.txt AllUsers:READ,AuthenticatedUsers:READ,AuthenticatedUsers:READ_ACP,owner:FULL_CONTROL\$' $L/aws.log && [ \$(set_) = 2 ]"
  : > "$L/aws.log"; gui $GA $PA WINSCP_DIALOG_SET="properties.aclUsersRead=1" WINSCP_UITEST="$B;select|right|a.txt, locked.txt, b.txt, c.txt;props|right"
  chk "denied for one of four: it is named with the reason, the others are done" "ghas 'properties of 1 of 4' && ghas locked.txt && ghas 'Access denied' && grep -q '^ACL a.txt AllUsers:READ,Auth' $L/aws.log && run $SA -- 'ls|/bucket1' 'acl|a.txt|b.txt|c.txt|locked.txt' && has 'a.txt known=1 4544' && has 'c.txt known=1 4554' && has 'locked.txt known=1 4500 O:F\$'"
  : > "$L/aws.log"; gui $GA $PA WINSCP_DIALOG_DUMP=1 WINSCP_DIALOG_SET="properties.aclUsersRead=1" WINSCP_UITEST="$B;select|right|a.txt, hidden.txt;props|right"
  chk "cannot be read: said, and there is nothing to change (nor invented permissions)" "ghas 'permissions of 1 of 2' && ! ghas 'properties.aclUsersRead' && [ \$(set_) = 0 ]"
  run $SA -- "ls|/bucket1" "props|hidden.txt|aclset=4"; chk "  ... nor by a change that comes without the dialog" "[ $RC -eq 2 ] && has 'Access denied' && [ \$(set_) = 0 ]"
  : > "$L/aws.log"; run $SA -- "ls|/bucket1" "props|a.txt|aclunset=7777" "acl|a.txt"; chk "everything taken away" "[ $RC -eq 0 ] && grep -q '^ACL a.txt (none)\$' $L/aws.log && has 'a.txt known=1 0000'"
  run $SA -- ls "props|bucket1|aclset=4"; chk "a bucket or folder: refused" "[ $RC -eq 2 ] && has 'permissions of a folder'"
  run $SSH -- ls "props|nothing-here|aclset=4"; chk "not S3: refused" "[ $RC -eq 2 ] && has 'does not support changing permissions'"
  aws "$L/aws2.log" disabled; run ${SA/port=* user/port=$P user} -- "ls|/bucket1" "acl|a.txt" "props|a.txt|aclset=4" "acl|a.txt"
  chk "ACLs disabled for the bucket (Amazon's default): read, and the server's reason when changed" "[ $RC -eq 2 ] && has 'does not allow ACLs' && [ \$(grep -c 'a.txt known=1 4500 O:F\$' $OUT) = 2 ]"
  for lang in ES CA; do gui FREESCP_LANG=$lang WINSCP_AUTOCONNECT=127.0.0.1:$P:AKIDUSER:SECRETUSER:s3 WINSCP_DIALOG_SHOTS=$SH WINSCP_UITEST="$B;select|right|a.txt, b.txt;props|right"; mv "$SH/properties.png" "$SH/properties-acl-$lang.png" 2>/dev/null
    chk "the dialog in $lang: nothing cut off" "[ -s $SH/properties-acl-$lang.png ] && ghas '^\[cutoff\] properties <>\$'"; done
  unset AWS_CONFIG_FILE AWS_SHARED_CREDENTIALS_FILE AWS_METADATA_SERVICE_TIMEOUT
  fi

  if part s3-role; then
  echo "== advanced: S3, assuming a role (AWS STS)"
  # never this user's AWS configuration, nor Amazon: everything goes to a proxy that answers in its place
  export AWS_CONFIG_FILE=/dev/null AWS_SHARED_CREDENTIALS_FILE=/dev/null AWS_METADATA_SERVICE_TIMEOUT=1; unset AWS_ROLE_ARN AWS_PROFILE AWS_ACCESS_KEY_ID AWS_SECRET_ACCESS_KEY AWS_SESSION_TOKEN
  openssl req -x509 -newkey rsa:2048 -nodes -keyout "$L/ca.key" -out "$L/ca.pem" -days 30 -subj "/CN=FreeSCP e2e AWS" 2>/dev/null
  openssl req -newkey rsa:2048 -nodes -keyout "$L/awskey.pem" -out "$L/aws.csr" -subj "/CN=s3.amazonaws.com" 2>/dev/null
  printf 'subjectAltName=DNS:s3.amazonaws.com,DNS:*.amazonaws.com\nextendedKeyUsage=serverAuth\nbasicConstraints=CA:FALSE\n' > "$L/aws.ext"
  openssl x509 -req -in "$L/aws.csr" -CA "$L/ca.pem" -CAkey "$L/ca.key" -CAcreateserial -days 30 -extfile "$L/aws.ext" -out "$L/awscert.pem" 2>/dev/null
  aws() { P=$(freeport); helper "$1" "$E2E/miniaws.py" $P "$1" "$L/awscert.pem" "$L/awskey.pem" "${@:2}"; ready "$1"; }
  amz() { SSL_CERT_FILE="$L/ca.pem" run host=s3.amazonaws.com port=443 tls=implicit user=AKIDUSER pass=SECRETUSER proto=s3 proxy=http:127.0.0.1:$P "$@"; }
  ROLE=arn:aws:iam::1:role/good; mkdir -p "$L/rdl"
  aws "$L/r1.log" roleonly
  amz -- "ls|/bucket1"; chk "without the role this user sees nothing" "[ $RC -ne 0 ] && ! grep -q ROLE $L/r1.log"
  amz x.s3RoleArn=$ROLE log="$L/role.log" loglevel=2 -- "ls|/bucket1" "put|$L/big.bin|/bucket1" "get|/bucket1/big.bin|$L/rdl" parallel "qget|a.txt|$L/rdl" qwait qlist
  chk "with it: STS is asked, and the session works with the temporary credentials (signatures compared)" "[ $RC -eq 0 ] && grep -q '^ROLE $ROLE as WinSCP\$' $L/r1.log && has ' a.txt ' && cmp -s $L/big.bin $L/rdl/big.bin && grep -q 'PUT s3.amazonaws.com /bucket1/big.bin key=ASIAROLE' $L/r1.log"
  chk "  ... the parallel connection and the queue, too" "has 'PARALLEL supported=1' && [ -s $L/rdl/a.txt ] && [ \$(grep -c '^ROLE' $L/r1.log) -ge 2 ]"
  chk "neither the secret key nor the token of the role is in the session log, on its highest level" "grep -q 'Assumed role' $L/role.log && ! grep -aq 'ROLESECRET\|ROLETOKEN\|SECRETUSER' $L/role.log"
  amz x.s3RoleArn=$ROLE log="$L/role0.log" -- "ls|/bucket1"; chk "  ... nor on the usual one" "grep -q 'Assumed role' $L/role0.log && ! grep -aq 'ROLESECRET\|ROLETOKEN' $L/role0.log"
  : > "$L/r1.log"; amz x.s3RoleArn=arn:aws:iam::1:role/bad -- "ls|/bucket1"; chk "a role that is denied: said, and not gone on without it" "[ $RC -eq 1 ] && has \"Error assuming role 'arn:aws:iam::1:role/bad'\" && has 'not authorized' && ! grep -q ' s3.amazonaws.com ' $L/r1.log"
  : > "$L/r1.log"; SSL_CERT_FILE=/dev/null run host=s3.amazonaws.com port=443 tls=implicit user=AKIDUSER pass=SECRETUSER proto=s3 proxy=http:127.0.0.1:$P noquery=1 x.s3RoleArn=$ROLE -- ls
  chk "a certificate that is not to be trusted: no request is made" "[ $RC -eq 1 ] && grep -q CONNECT $L/r1.log && ! grep -q GET $L/r1.log"
  : > "$L/r1.log"; run host=127.0.0.1 port=$P user=AKIDUSER pass=SECRETUSER proto=s3 x.s3RoleArn=$ROLE -- "ls|/bucket1"; chk "not Amazon: no role, and no request to Amazon (as WinSCP)" "grep -q 'GET 127.0.0.1' $L/r1.log && ! grep -q 'ROLE\|sts' $L/r1.log"
  amz x.s3RoleArn=$ROLE x.s3RoleSession=me -- ls; chk "the name of the role's session" "grep -q '^ROLE $ROLE as me\$' $L/r1.log"
  printf '[default]\naws_access_key_id=AKIDUSER\naws_secret_access_key=SECRETUSER\nrole_arn=%s\n' $ROLE > "$L/rolecred"; chmod 600 "$L/rolecred"; : > "$L/r1.log"
  (export AWS_SHARED_CREDENTIALS_FILE="$L/rolecred"; amz x.s3Env=1 -- "ls|/bucket1"; echo "$RC" > "$L/rc"); chk "the role of the AWS environment" "[ \$(cat $L/rc) = 0 ] && grep -q '^ROLE $ROLE' $L/r1.log"
  rm -f "$L/rdl"/*; aws "$L/r2.log" expire=9; amz x.s3RoleArn=$ROLE -- "ls|/bucket1" "get|/bucket1/a.txt|$L/rdl" "get|/bucket1/b.txt|$L/rdl" "get|/bucket1/c.txt|$L/rdl" reconnect "get|/bucket1/c.txt|$L/rdl"
  chk "the role expires: said, nothing half there; connecting again takes it on anew" "has 'token has expired' && [ -s $L/rdl/a.txt ] && has 'RECONNECT ok=1' && [ \"\$(cat $L/rdl/c.txt)\" = 'content of c.txt' ] && [ \$(grep -c '^ROLE' $L/r2.log) = 2 ] && [ -z \"\$(find $L/rdl -size 0)\" ]"
  # the page, the site
  gui WINSCP_UITEST="savesite|am|s3.amazonaws.com:443:AKIDUSER:SECRETUSER||||||s3;savesite|other|127.0.0.1:$P:AKIDUSER:SECRETUSER||||||s3"
  advset am1 am "advanced.s3RoleArn= $ROLE "; chk "the page S3 stores it with the site" "ghas 'am1 ok=1 s3RoleArn=$ROLE\$'"
  gui WINSCP_DIALOG_DUMP=1 WINSCP_ADVANCED_PAGE=s3RoleArn WINSCP_DIALOG_SHOTS=$SH WINSCP_LOGIN_SELECT_SITE=am1 WINSCP_LOGIN_OPEN_ADVANCED=1 WINSCP_UITEST=login; mv "$SH/advanced.png" "$SH/advanced-s3role.png" 2>/dev/null
  chk "  ... and shows it" "ghas '^\[field\] advanced.s3RoleArn=<$ROLE>'"
  advset ot1 other "advanced.s3RoleArn=$ROLE"; chk "another server than Amazon: it cannot be entered" "ghas '^\[siteopts\] ot1 ok=1 \$'"
  printf '[Sessions\\ri]\r\nHostName=s3.amazonaws.com\r\nPortNumber=443\r\nUserName=AK\r\nFSProtocol=7\r\nFtps=1\r\nS3RoleArn=%s\r\nS3RoleSessionName=imp\r\n' "arn:aws:iam::1:role%2Fgood" > "$L/WinSCP.ini"
  gui WINSCP_DIALOG_ACCEPT=importsites WINSCP_DIALOG_SET="importsites.importSource=WinSCP INI file;importsites.importFile=$L/WinSCP.ini" WINSCP_LOGIN_ACTIONS="import" WINSCP_UITEST="login;siteopts|ri"
  chk "imported from WinSCP.ini" "ghas '\] ri ok=1 .*s3RoleArn=$ROLE.*s3RoleSession=imp'"
  unset AWS_CONFIG_FILE AWS_SHARED_CREDENTIALS_FILE AWS_METADATA_SERVICE_TIMEOUT
  fi

  if part ftp-proxy; then
  echo "== advanced: FTP proxies and Autodetect on the page Proxy"
  P=$(freeport); MP=$(freeport); helper "$L/mf.log" "$E2E/miniftp.py" $MP "$L/mf.log" "$L/froot"; ready "$L/mf.log"
  helper "$L/fp.log" "$E2E/ftpproxy.py" $P "$L/fp.log" 2 pu ppw ftp.example:2100 $MP; ready "$L/fp.log"
  gui WINSCP_UITEST="savesite|f0|ftp.example:2100:u:p||||||ftp;savesite|s0|127.0.0.1:2223:winscp:winscp123"
  USE="WINSCP_LOGIN_OPEN_ADVANCED=1 WINSCP_ADVANCED_TAB=1 WINSCP_DIALOG_DUMP=1 WINSCP_DIALOG_SHOTS=$SH WINSCP_UITEST=login"
  gui WINSCP_LOGIN_SELECT_SITE=f0 $USE
  chk "FTP: WinSCP's list" "ghas '^\[field\] advanced.proxyType=<None> items=<None|SOCKS4|SOCKS5|HTTP|SITE %host|USER %proxyuser, USER %user@%host|OPEN %host|USER %proxyuser, USER %user|USER %user@%host|USER %proxyuser@%host|USER %user@%host %proxyuser|USER %user@%proxyuser@%host>'"
  gui WINSCP_LOGIN_SELECT_SITE=s0 $USE; chk "SFTP: none of them" "ghas 'advanced.proxyType=<None> items=<None|SOCKS4|SOCKS5|HTTP|Telnet|Local>'"
  setpx() { gui WINSCP_LOGIN_SELECT_SITE="$2" WINSCP_LOGIN_OPEN_ADVANCED=1 WINSCP_DIALOG_SET="$3" WINSCP_DIALOG_ACCEPT=advanced WINSCP_LOGIN_SAVE_AS="$1" WINSCP_UITEST="login;siteinfo|$1${4:-}"; }
  setpx f1 f0 "advanced.proxyType=5;advanced.proxyHost=127.0.0.1;advanced.proxyPort=$P;advanced.proxyUser=pu;advanced.proxyPassword=ppw" ";connectsite|f1;print|right"
  chk "chosen, stored, and connected through" "ghas '^\[site\] f1 ok=1 .*proxypass=<ppw> .* proxy=12 ' && ghas pub && grep -q '^USER u@ftp.example:2100' $L/fp.log"
  gui WINSCP_MASTER_PASSWORD=mm WINSCP_UITEST="master|set|mm;siteinfo|f1"; CONF="$(defaults read "$DOM" 2>/dev/null; cat "$HOME/.config/$ORG"/*.conf 2>/dev/null)"
  chk "its password is kept as the others are (master password)" "ghas 'proxypass=<ppw>' && ! printf '%s' \"\$CONF\" | grep -q ppw"; gui WINSCP_MASTER_PASSWORD=mm WINSCP_UITEST="master|remove|mm"
  for lang in EN ES CA; do gui FREESCP_LANG=$lang WINSCP_LOGIN_SELECT_SITE=f1 $USE; mv "$SH/advanced.png" "$SH/advanced-ftpproxy-$lang.png" 2>/dev/null
    chk "the page in $lang: nothing cut off, no mnemonic twice" "ghas 'advanced.proxyType=<USER %proxyuser, USER %user@%host>' && ghas '^\[cutoff\] advanced <>\$'"; done
  setpx f2 f1 "advanced.proxyType=6"; chk "another type: the rest stays" "ghas '\] f2 ok=1 .*proxypass=<ppw> .* proxy=13 '"
  setpx f3 f0 "advanced.proxyType=4"; chk "without a host: refused" "ghas 'enter the proxy host name' && ghas '\] f3 .* proxy=0 '"
  setpx f4 f1 "advanced.tunnel=1;advanced.proxyType=5"; chk "with a tunnel: refused" "ghas 'through an SSH tunnel'"
  setpx a1 s0 "advanced.proxyAutodetect=1"; chk "Autodetect without a proxy in the system: said, nothing changed" "ghas 'No HTTP proxy was found' && ghas '\] a1 .* proxy=0 '"
  export FREESCP_SYSTEM_PROXY="http://me:secret@127.0.0.1:13128"; proxylog http
  setpx a2 s0 "advanced.proxyAutodetect=1;advanced.proxyLocalhost=1" ";connectsite|a2;tabnames"
  chk "Autodetect: the system's HTTP proxy, without the login in it; the site connects through it" "ghas '\] a2 ok=1 .*proxypass=<> .* proxy=3 ' && inlog http ':2223' && ! grep -aq secret $GO"
  setpx a3 f1 "advanced.proxyAutodetect=1"; chk "the login of the proxy that was there is not taken to another one" "ghas '\] a3 ok=1 .*proxypass=<> .* proxy=3 '"
  unset FREESCP_SYSTEM_PROXY
  if [ "$(uname)" != Darwin ]; then
    mkdir -p "$L/bin"; printf '#!/bin/sh\ncase "$2 $3" in "org.gnome.system.proxy mode") echo "'"'manual'"'";; *http\\ host) echo "'"'gnome.example'"'";; *http\\ port) echo 8123;; *) echo "'"''"'";; esac\n' > "$L/bin/gsettings"; chmod +x "$L/bin/gsettings"
    gui PATH="$L/bin:$PATH" FREESCP_SYSTEM_PROXY=system WINSCP_LOGIN_SELECT_SITE=s0 WINSCP_DIALOG_SET="advanced.proxyAutodetect=1" $USE; chk "GNOME's settings" "ghas 'advanced.proxyHost=<gnome.example>'"
    printf '#!/bin/sh\nexit 1\n' > "$L/bin/gsettings"
    gui PATH="$L/bin:$PATH" http_proxy=http://env.example:3128 FREESCP_SYSTEM_PROXY=system WINSCP_LOGIN_SELECT_SITE=s0 WINSCP_DIALOG_SET="advanced.proxyAutodetect=1" $USE; chk "http_proxy, without GNOME" "ghas 'advanced.proxyHost=<env.example>'"
  fi
  python3 "$E2E/importdata.py" "$L/imp"      # (for the way WinSCP writes a password)
  { printf '[Sessions\\fi]\r\nHostName=h\r\nUserName=u\r\nFSProtocol=5\r\nFtpProxyLogonType=8\r\nProxyHost=px\r\nProxyPort=2121\r\nProxyUsername=pu\r\n'; sed -n 's/^ProxyPasswordEnc=.*/&/p' "$L/imp/WinSCP.ini"
    printf '[Sessions\\fj]\r\nHostName=h\r\nUserName=u\r\nFSProtocol=5\r\nFtpProxyLogonType=9\r\nProxyHost=px\r\n'; } > "$L/WinSCP.ini"
  gui WINSCP_DIALOG_ACCEPT=importsites WINSCP_DIALOG_SET="importsites.importSource=WinSCP INI file;importsites.importFile=$L/WinSCP.ini" WINSCP_LOGIN_ACTIONS="import" WINSCP_UITEST="login;siteinfo|fi;siteinfo|fj"
  chk "imported from WinSCP.ini, with its password; a type nobody knows is not" "ghas '\] fi ok=1 .*proxypass=<ppw> .* proxy=18 ' && ghas '\] fj ok=1 .* proxy=0 '"
  mkdir -p "$L/fz"; printf '<?xml version="1.0"?><FileZilla3><Settings><Setting name="FTP Proxy type">1</Setting><Setting name="FTP Proxy host">127.0.0.1:%s</Setting><Setting name="FTP Proxy user">pu</Setting><Setting name="FTP Proxy password">ppw</Setting></Settings></FileZilla3>' $P > "$L/fz/filezilla.xml"
  printf '<?xml version="1.0"?><FileZilla3><Servers><Server><Host>ftp.example</Host><Port>2100</Port><Protocol>0</Protocol><Logontype>1</Logontype><User>u</User><Pass>p</Pass><Name>fz1</Name></Server></Servers></FileZilla3>' > "$L/fz/sitemanager.xml"
  : > "$L/fp.log"; gui WINSCP_DIALOG_ACCEPT=importsites WINSCP_DIALOG_SET="importsites.importSource=FileZilla;importsites.importFile=$L/fz/sitemanager.xml" WINSCP_LOGIN_ACTIONS="import" WINSCP_UITEST="login;siteinfo|fz1;connectsite|fz1;print|right"
  chk "imported from FileZilla: the port that is part of the proxy's name; it connects" "ghas '\] fz1 ok=1 .*proxypass=<ppw> .* proxy=12 ' && ghas pub && grep -q '^USER u@ftp.example:2100' $L/fp.log"
  fi
  kill $ADVPIDS 2>/dev/null; ADVPIDS=""; trap - EXIT; unset QT_QPA_PLATFORM WINSCP_NO_AUTOLOGIN WINSCP_SESSIONLOG
fi

#==============================================================================================
if want encrypt; then
  EP2=$(freeport)
  EP1=$(freeport)
  # parts: freescp wrong directories operations whole queue the
  EH="$DATA/sshhome/e2e-enc"; ER=/config/e2e-enc; L="$W/enc"; mkdir -p "$EH" "$L"
  # Docker on macOS: each side sees the other's changes up to a second late (LEARNINGS, n)
  esettle() { settle; }
  eclean() { rm -rf "${EH:?}"/*; }                            # the test's directory on the server
  eclean; rm -rf "${L:?}"/*; mkdir -p "$L/src" "$L/back"
  EK=00112233445566778899aabbccddeeff0123456789abcdeffedcba9876543210; EK2=ff112233445566778899aabbccddeeff0123456789abcdeffedcba9876543210
  EPY="$DATA/venv/bin/python"; "$EPY" -c "import cryptography" 2>/dev/null || EPY=python3
  EX() { "$EPY" "$(dirname "$0")/e2e/aesctr.py" "$@"; }      # the independent implementation
  E="$SSH encryptkey=$EK"
  # etree <dir> : what is in it, decrypted without FreeSCP;  hashes <local dir> : the same for a local directory
  etree() { EX tree $EK "$1" 2>&1 | sort; }
  hashes() { (cd "$1" && find . -mindepth 1 | sed 's|^\./||' | while IFS= read -r f; do if [ -d "$f" ]; then echo "d $f - - enc"; else echo "f $f $(sz "$f" | tr -d ' ') $( (sha256sum "$f" 2>/dev/null || shasum -a 256 "$f") | sed 's/^\\//' | cut -d' ' -f1) enc"; fi; done | sort); }
  raw() { EX find $EK "$EH" "$1"; }                           # where a file is on the server's disk
  same() { esettle; local p; p="$(raw "$2")" && EX cat $EK "$p" | cmp -s - "$1"; }         # same <local> <path on the server>
  ( cd "$L/src"; : > empty; for n in 1 15 16 17 31 32 33 47 48 32735 32736 32752 32767 32768 32769 65536 262144 4000001; do head -c $n /dev/urandom > "s$n"; done
    printf 'hola\n' > "ñandú 日本 é.txt"; printf 'x' > "a"; printf 'y' > "with 'quotes\" & \$(x).txt"; printf 'z' > "%41+=.aesctr.enc"; mkdir -p "carpeta ü/sub/deep" "vacía"; printf 'deep' > "carpeta ü/sub/deep/f" )

  # what more than one part needs: files, and a directory on the server that the other implementation has filled
  head -c 700001 /dev/urandom > "$L/lim"
  echo one > "$L/one"; echo two > "$L/two"
  others() { mkdir -p "$EH/o"; for f in "$L/src"/*; do [ -f "$f" ] && EX put $EK "$f" "$EH/o" > /dev/null; done; sub="$(EX mkdir $EK "$EH/o" "carpeta ü")"; EX put $EK "$L/src/s4000001" "$EH/o/$sub" dentro > /dev/null; }
  if part freescp; then
  echo "== encrypt: what FreeSCP writes, read by an independent implementation, and the reverse"
  if ! EX tree $EK "$EH" > "$OUT" 2>&1; then bad "encrypt: needs python's cryptography (servers.sh)"; fi
  A=(); while IFS= read -r f; do A+=("put|$f|$ER"); done < <(find "$L/src" -mindepth 1 -maxdepth 1)
  run $E -- "${A[@]}" "ls|$ER"; esettle; etree "$EH" > "$L/server"; hashes "$L/src" > "$L/local"
  chk "uploaded: 0, 1, 15 to 48 bytes, around the blocks, 4 MB; non-ASCII and odd names; directories, also empty: all as they were" "[ $RC -eq 0 ] && [ -s $L/local ] && cmp -s $L/local $L/server"
  chk "on the server there is no name and no content one could read; an empty file is empty, others 32 bytes longer" \
      "[ \$(ls $EH | grep -vc '\.aesctr\.enc\$') = 0 ] && ! grep -rqa hola $EH && [ \$(sz \"\$(raw empty)\") = 0 ] && [ \$(sz \"\$(raw s17)\") = 49 ]"
  chk "the listing shows names and sizes as they are without encryption" "has ' 0 empty .*encrypted' && has ' 1 s1 .*encrypted' && has ' 4000001 s4000001 .*encrypted' && has 'ñandú 日本 é.txt'"
  A=(); for f in "$L/src"/*; do A+=("get|$ER/$(basename "$f")|$L/back"); done
  run $E -- "${A[@]}"; chk "downloaded again: identical" "[ $RC -eq 0 ] && diff -r $L/src $L/back"
  eclean; rm -rf "${L:?}/back"; mkdir "$L/back"; others; esettle
  run $E -- "get|$ER/o|$L/back"; mkdir "$L/want"; find "$L/src" -maxdepth 1 -type f -exec cp {} "$L/want/" \; ; mkdir "$L/want/carpeta ü"; cp "$L/src/s4000001" "$L/want/carpeta ü/dentro"
  chk "files the other implementation wrote, downloaded with their directory (one with an encrypted name)" "[ $RC -eq 0 ] && diff -r $L/want $L/back/o"
  for sp in 373 1113 3333; do
    rm -f "$L/back/lim"; run $E -- "set|speed=$sp" "put|$L/lim|$ER" "get|$ER/lim|$L/back"
    chk "with a speed limit (blocks of other sizes, $sp KB/s)" "[ $RC -eq 0 ] && same $L/lim lim && cmp -s $L/lim $L/back/lim"
  done
  fi

  if part wrong; then
  echo "== encrypt: the wrong key, a missing one, other protocols"
  [ -d "$EH/o" ] || { others; esettle; }
  EK2="$(EX wrongkey $EK "$EH/o")"; run $SSH encryptkey=$EK2 -- "ls|$ER/o"
  chk "a wrong key: the names stay as they are on the server and are marked" "[ $RC -eq 0 ] && [ \$(grep -ac ' undecryptable\$' $OUT) -ge 20 ] && ! has 's32768' "
  mkdir -p "$L/wrong"; big="$(basename "$(raw o/s4000001)")"
  run $SSH encryptkey=$EK2 -- "get|$ER/o/$big|$L/wrong"
  chk "...and such a file is downloaded as it is there, still encrypted" "[ $RC -eq 0 ] && cmp -s $L/wrong/$big $EH/o/$big && [ \"\$(head -c 16 $L/wrong/$big)\" = 'aesctr..........' ]"
  run $SSH encryptkey=1234 -- ls;                        chk "a key of the wrong length is refused" "[ $RC -eq 1 ] && has 'must have 32 bytes'"
  run $SSH encryptkey=${EK%0}g -- ls;                    chk "one that is not hexadecimal, too" "[ $RC -eq 1 ] && has 'hexadecimal'"
  run $SSH x.encryptFiles=1 -- "put|$L/lim|$ER/o"; esettle; chk "the site encrypts, its key is not there: not connected, nothing uploaded" "[ $RC -eq 1 ] && has 'encryption key is not available' && [ ! -e $EH/o/lim ]"
  run $SSH x.encryptFiles=1 "answers=zz|$EK" -- "ls|$ER/o" "drop" reconnect "put|$L/src/a|$ER" "qput|$L/src/s17|$ER" qwait
  chk "with a user it is asked for, until it can be one; reconnecting and the queue use it" "[ $RC -eq 0 ] && [ \$(grep -ac \"name='Encryption key'\" $OUT) = 2 ] && has ' s32768 ' && same $L/src/a a && same $L/src/s17 s17"
  run $SSH proto=scp encryptkey=$EK -- "put|$L/lim|$ER/o"; chk "SCP cannot encrypt: refused instead of uploading readable files" "[ $RC -eq 1 ] && has 'SFTP protocol only' && [ ! -e $EH/o/lim ]"
  if [ "${E2E_HAVE_KBDINT:-0}" = 1 ]; then
    "$DATA/venv/bin/python" "$(dirname "$0")/e2e/nosftp_sshd.py" $EP1 "$W" freescp-e2e-sshd > "$W/nosftp-enc.log" 2>&1 & NOSFTP=$!; until_true 30 "grep -q ready $W/nosftp-enc.log"
    run port=$EP1 user=shell pass=only-shell x.scpFallback=1 -- "ls|$ER/o"; FELL=$RC; SAID="$(grep -a "^FAIL\|FAILED" "$OUT" | head -2 | tr '\n"' '  ')"
    run port=$EP1 user=shell pass=only-shell x.scpFallback=1 encryptkey=$EK -- "put|$L/lim|$ER/o"; kill $NOSFTP 2>/dev/null; wait $NOSFTP 2>/dev/null
    chk "\"Allow SCP fallback\" does not lead to readable files either [$FELL $SAID]" "[ $FELL -eq 0 ] && [ $RC -eq 1 ] && [ ! -e $EH/o/lim ]"
  else skip "encrypt: SCP fallback (asyncssh not available)"; fi
  fi

  if part directories; then
  echo "== encrypt: directories with files that are not encrypted"
  eclean; mkdir -p "$EH/m/plaindir"; echo plain1 > "$EH/m/p.txt"; echo in > "$EH/m/plaindir/i.txt"; echo raw > "$EH/m/my-own-notes-on-encryption.aesctr.enc"; EX put $EK "$L/src/s48" "$EH/m" e.bin > /dev/null; esettle
  echo new > "$L/p.txt"; echo new > "$L/n.txt"
  run $E -- "ls|$ER/m" "get|$ER/m/p.txt|$L/back" "get|$ER/m/e.bin|$L/back" "get|$ER/m/my-own-notes-on-encryption.aesctr.enc|$L/back" "put|$L/p.txt|$ER/m" "put|$L/n.txt|$ER/m" "put|$L/n.txt|$ER/m/plaindir"; esettle
  chk "both kinds are listed and downloaded, also a file whose name only looks encrypted" \
      "[ $RC -eq 0 ] && has ' e.bin .* encrypted\$' && ! has ' p.txt .* encrypted' && [ \"\$(cat $L/back/p.txt)\" = plain1 ] && cmp -s $L/back/e.bin $L/src/s48 && [ \"\$(cat $L/back/my-own-notes-on-encryption.aesctr.enc)\" = raw ]"
  chk "as WinSCP: what is there and not encrypted stays so when it is overwritten, new files are encrypted" "[ \"\$(cat $EH/m/p.txt)\" = new ] && [ ! -e $EH/m/n.txt ] && same $L/n.txt m/n.txt && same $L/n.txt m/plaindir/n.txt"
  run $E -- "ls|$ER/m" "rename|p.txt|p2.txt" "put|$L/p.txt|$ER/m" "rm|p2.txt"; esettle
  chk "a new file under the name of one that was renamed is a new one: encrypted" "[ $RC -eq 0 ] && [ ! -e $EH/m/p.txt ] && [ ! -e $EH/m/p2.txt ] && same $L/p.txt m/p.txt"
  mkdir "$EH/dup"; EX put $EK "$L/one" "$EH/dup" x.txt > /dev/null; EX put $EK "$L/two" "$EH/dup" x.txt > /dev/null; EX put $EK "$L/one" "$EH/dup" y.txt > /dev/null; echo plainy > "$EH/dup/y.txt"; esettle
  DUPS="$(ls "$EH/dup" | sort)"; run $E -- "ls|$ER/dup"
  chk "two files that decrypt to one name: it is shown once, the other as it is on the server; a readable file keeps its name" "[ \$(grep -ac ' x.txt ' $OUT) = 1 ] && [ \$(grep -ac ' y.txt ' $OUT) = 1 ] && ! has ' y.txt .*encrypted' && [ \$(grep -ac 'undecryptable\$' $OUT) = 2 ]"
  U="$(sed -n 's/^  - *36 \(.*enc\)  \[.*undecryptable$/\1/p' "$OUT" | head -1)"
  run $E -- "ls|$ER/dup" "rm|$U" "ls|$ER/dup"; esettle
  chk "...and deleting one deletes that one only" "[ -n '$U' ] && [ $RC -eq 0 ] && [ \"\$(ls $EH/dup | sort)\" = \"\$(echo \"$DUPS\" | grep -vxF -- '$U')\" ]"
  docker exec freescp-e2e-sshd sh -c "rm -rf /tmp/e2e-drop; mkdir /tmp/e2e-drop; chown winscp /tmp/e2e-drop; chmod 333 /tmp/e2e-drop"
  run $E -- "put|$L/one|/tmp/e2e-drop"; DROP="$(docker exec freescp-e2e-sshd ls /tmp/e2e-drop)"
  chk "a directory that cannot be read: nothing goes there readable" "[ -n '$DROP' ] && ! echo '$DROP' | grep -qv 'aesctr.enc\$'"; docker exec freescp-e2e-sshd rm -rf /tmp/e2e-drop
  run $E -- "set|encrypt=0" "put|$L/one|$ER/m" "qput|$L/two|$ER/m" qwait; esettle
  chk "\"Encrypt new files\" off (Transfer settings)" "[ $RC -eq 0 ] && cmp -s $L/one $EH/m/one && cmp -s $L/two $EH/m/two"
  run $SSH -- "ls|$ER/m" "put|$L/lim|$ER/m"; esettle
  chk "the option turned off again: the encrypted files are there under their own names" "[ $RC -eq 0 ] && has 'aesctr.enc' && ! has ' e.bin ' && cmp -s $L/lim $EH/m/lim"
  fi

  if part operations; then
  echo "== encrypt: operations on files"
  for px in 0 1; do
    eclean; mkdir -p "$EH/a" "$EH/b"; esettle
    run $E x.posixRename=$px -- "put|$L/src/s4000001|$ER/a" "put|$L/src/carpeta ü|$ER/a" "ls|$ER/a" "rename|s4000001|r ñ" "rename|carpeta ü|d2" "mv|r ñ|$ER/b" "mv|d2|$ER/b" "mkdir|new dir" "ls|$ER/b" "dup|r ñ|$ER/a|copy" "ls|$ER/a" "get|$ER/a/copy|$L/back"
    chk "renamed, moved, duplicated, a directory made (POSIX rename $px): names and contents stay encrypted and readable with the key" \
        "[ $RC -eq 0 ] && same $L/src/s4000001 'b/r ñ' && same '$L/src/carpeta ü/sub/deep/f' b/d2/sub/deep/f && same $L/src/s4000001 a/copy && cmp -s $L/back/copy $L/src/s4000001 && raw 'a/new dir' >/dev/null && [ \$( (ls $EH/a; ls $EH/b) | grep -vc 'aesctr.enc\$') = 0 ]"
    echo readable > "$EH/a/over"; EX put $EK "$L/one" "$EH/a" src > /dev/null; EX put $EK "$L/one" "$EH/a" over2 > /dev/null; echo readable2 > "$EH/a/src2"; esettle
    run $E x.posixRename=$px -- "ls|$ER/a" "rename|src|over" "rename|src2|over2" "get|$ER/a/over|$L/back" "get|$ER/a/over2|$L/back"
    chk "an encrypted file renamed over a readable one, and the reverse (POSIX rename $px): both can be read" "[ $RC -eq 0 ] && cmp -s $L/one $L/back/over && [ \"\$(cat $L/back/over2)\" = readable2 ] && ! grep -aq 'aesctr\.\.\.' $EH/a/over 2>/dev/null"
  done
  printf 'one\ntwo\n' > "$L/t.txt"
  run $E crlf=1 -- "set|mode=text" "put|$L/t.txt|$ER/a" "get|$ER/a/t.txt|$L/back"; chk "text mode (a server with CR/LF): not used, as in WinSCP; nothing is converted" "[ $RC -eq 0 ] && same $L/t.txt a/t.txt && cmp -s $L/t.txt $L/back/t.txt"
  run $E x.recycleDeleted=1 x.recycleOverwritten=1 x.recyclePath=$ER/b -- "put|$L/two|$ER/a" "ls|$ER/a" "rm|t.txt"; esettle; cp "$L/one" "$L/back/two"
  run $E x.recycleDeleted=1 x.recycleOverwritten=1 x.recyclePath=$ER/b -- "put|$L/back/two|$ER/a" "ls|$ER/b"
  chk "the remote recycle bin: the former files are in it, encrypted" "[ $RC -eq 0 ] && has ' t-20.*txt .*encrypted' && has ' two-20.*encrypted' && same $L/one a/two"
  LONG="$(printf 'n%.0s' $(seq 1 167))"; echo long > "$L/$LONG"; echo long > "$L/${LONG}n"
  run $E -- "put|$L/$LONG|$ER/a" "put|$L/${LONG}n|$ER/a" "qput|$L/${LONG}n|$ER/a|move" qwait qlist
  chk "the longest name there can be, and one more: an error, and a move keeps the source" "has 'OK   put|$L/$LONG|' && has 'FAIL put|$L/${LONG}n|' && has '^Q 1 failed' && [ -e $L/${LONG}n ] && same $L/$LONG a/$LONG"
  run $E -- "ls|$ER/a" "ln|l|two" "hardln|h|two" "cc|ls" caps "info"
  chk "what would go past the encryption is refused: links, commands in a shell" "has 'FAIL ln|' && has 'FAIL hardln|' && has 'FAIL cc|' && has 'SHELL now=0 possible=0' && has 'symlink=0 hardlink=0'"
  run $E -- "find|$ER|two" "ls|$ER/a" "du|two" "props|two|rights=600" "lsl|$ER/a"; esettle
  chk "find, sizes, permissions" "[ $RC -eq 0 ] && has 'FOUND.* $ER/a/two ' && has 'DU bytes=4 ' && has ' rw------- .*two' && [ \"\$(perm \"\$(raw a/two)\")\" = 600 ]"
  fi

  if part whole; then
  echo "== encrypt: files that are not whole"
  mkdir -p "$EH/a"
  EX put $EK "$L/src/s4000001" "$EH/a" cut > /dev/null; EX put $EK "$L/src/s48" "$EH/a" cut20 > /dev/null; EX put $EK "$L/src/s48" "$EH/a" other > /dev/null
  P1="$(raw a/cut)"; P2="$(raw a/cut20)"; P3="$(raw a/other)"; head -c 1000032 "$P1" > "$L/x" && cat "$L/x" > "$P1"; head -c 20 "$P2" > "$L/x" && cat "$L/x" > "$P2"; head -c 80 /dev/urandom > "$P3"; esettle
  rm -f "$L/back/cut" "$L/back/cut20" "$L/back/other"; run $E -- "get|$ER/a/cut|$L/back" "get|$ER/a/cut20|$L/back" "get|$ER/a/other|$L/back" "ls|$ER/a"
  chk "cut short in its header, or not encrypted at all: an error and no file; cut later: what is there" "has 'FAIL get.*cut20' && has 'FAIL get.*other' && has 'known encryption' && [ ! -e $L/back/cut20 ] && [ ! -e $L/back/other ] && [ \$(sz $L/back/cut) = 1000000 ] && head -c 1000000 $L/src/s4000001 | cmp -s - $L/back/cut"
  rm -f "$P1" "$P2" "$P3"; head -c 12000000 /dev/urandom > "$L/big"
  for how in put qput; do
    : > "$W/cut.log"; python3 "$(dirname "$0")/e2e/cutfwd.py" $EP2 2223 5000000 $([ $how = put ] && echo 1 || echo 2) > "$W/cut.log" 2>&1 & CUT=$!; until_true 10 "grep -q ready $W/cut.log"
    TMO=60 run port=$EP2 user=winscp pass=winscp123 encryptkey=$EK -- "ls|$ER/a" "$how|$L/big|$ER/a" qwait qlist; kill $CUT 2>/dev/null; wait $CUT 2>/dev/null
    chk "$how, the connection cut in the middle: it is sent again from the beginning, once" "grep -q CUT $W/cut.log && [ $RC -eq 0 ] && same $L/big a/big && [ \$(EX tree $EK $EH/a | grep -c ' big ') = 1 ] && [ \$(ls $EH/a | grep -c filepart) = 0 ]"
    P1="$(raw a/big)"; rm -f "$P1"; esettle
  done
  ( "$C" $E -- "set|speed=1500" "put|$L/big|$ER/a" > /dev/null 2>&1 & P=$!; sleep 4; kill -9 $P ) 2>/dev/null; esettle
  run $E -- "ls|$ER/a"; PART="$(sed -n 's/^  - *\([0-9]*\) big .*/\1/p' "$OUT")"
  run $E -- "put|$L/big|$ER/a"; chk "ended half-way ($PART bytes there): the next upload replaces it, there is no second one" "[ ${PART:-0} -gt 100000 ] && [ $RC -eq 0 ] && same $L/big a/big && [ \$(EX tree $EK $EH/a | grep -c ' big ') = 1 ]"
  fi

  if part queue; then
  echo "== encrypt: the queue, parallel connections, Synchronize"
  eclean; mkdir "$EH/q" "$L/many" "$L/qback"; for i in $(seq 1 12); do head -c $((i*70001)) /dev/urandom > "$L/many/f$i"; done; esettle
  A=(); for i in $(seq 1 12); do A+=("qput|$L/many/f$i|$ER/q"); done
  run $E -- "ls|$ER/q" "qlimit|4" "${A[@]}" qwait "parallel|$L/one|$ER/q" "ls|$ER/q" "put|$L/many/f1|$ER/q" "qput|$L/many/f2|$ER/q" qwait; esettle
  hashes "$L/many" > "$L/local"; etree "$EH/q" | grep -v ' one ' > "$L/server"
  chk "12 files over 4 connections, one over a parallel one, some again on each: every file once, all right" "[ $RC -eq 0 ] && cmp -s $L/local $L/server && same $L/one q/one"
  run $E -- "ls|$ER/q" "put|$L/two|$ER/q" "qget|f1|$L/qback" "qget|f12|$L/qback" qwait; chk "downloads by the queue" "[ $RC -eq 0 ] && cmp -s $L/many/f1 $L/qback/f1 && cmp -s $L/many/f12 $L/qback/f12"
  eclean; mkdir "$EH/s" "$L/sback"; esettle
  run $E -- "sync|$L/src|$ER/s|up" "sync|$L/src|$ER/s|up|delete|dry" "sync|$L/src|$ER/s|both|dry" "sync|$L/sback|$ER/s|down" "sync|$L/sback|$ER/s|down|delete|dry"; esettle
  hashes "$L/src" > "$L/local"; etree "$EH/s" > "$L/server"
  chk "Synchronize up and down: all there, and nothing left to do afterwards" "[ $RC -eq 0 ] && [ \$(grep -ac 'SYNC 0 change' $OUT) = 3 ] && cmp -s $L/local $L/server && diff -r $L/src $L/sback"
  rm -f "$L/sback/s17"; echo changed > "$L/sback/s1"; touch -t 203001010101 "$L/sback/s1"
  run $E -- "sync|$L/sback|$ER/s|up|delete" "sync|$L/sback|$ER/s|up|delete|dry"; chk "a change and a deletion follow" "[ $RC -eq 0 ] && has 'SYNC 2 change' && has 'SYNC 0 change' && same $L/sback/s1 s/s1 && ! raw s/s17 >/dev/null"
  EK2="$(EX wrongkey $EK "$EH/s")"; run $SSH encryptkey=$EK2 -- "sync|$L/sback|$ER/s|up|delete" "sync|$L/sback|$ER/s|down|delete" "sync|$L/sback|$ER/s|up"; esettle; etree "$EH/s" > "$L/server2"; hashes "$L/sback" > "$L/local"
  chk "Synchronize with the wrong key would delete everything on one side: refused, nothing is touched" "[ \$(grep -ac 'FAIL sync.*cannot be decrypted' $OUT) = 3 ] && cmp -s $L/local $L/server2"
  fi

  if part the; then
  echo "== encrypt: the app"
  # (sites of its own names, which the app itself deletes at the end: the settings of this run are not wiped here)
  GO="$W/gui.out"; SH="$W/shots"; mkdir -p "$SH"; export QT_QPA_PLATFORM=offscreen WINSCP_NO_AUTOLOGIN=1
  gui() { tmo 120 env "$@" "$APP" > "$GO" 2>&1; RC=$?; cp "$GO" "$OUT"; }
  ghas() { grep -aq -- "$1" "$GO"; }
  conf() { { defaults read "$DOM" 2>/dev/null; cat "$HOME/.config/$ORG"/*.conf 2>/dev/null; } > "$L/conf"; grep -qi -- "$1" "$L/conf"; }     # is it in the settings file?
  eforget() { gui WINSCP_UITEST="setxfer|defaults=1;$(for s in e0 e1 e2 e3 e9 i1 i2 i3 i4; do printf 'deletesite|%s;' "$s"; done)"; }
  eforget
  EKU="$(echo $EK | tr a-f A-F)"
  eadv() { gui WINSCP_LOGIN_SELECT_SITE="$2" WINSCP_LOGIN_OPEN_ADVANCED=1 WINSCP_ADVANCED_TAB=14 WINSCP_DIALOG_SET="$3" WINSCP_DIALOG_ACCEPT=advanced WINSCP_LOGIN_SAVE_AS="$1" WINSCP_UITEST="login;siteopts|$1" "${@:4}"; }
  gui WINSCP_UITEST="savesite|e0|127.0.0.1:2223:winscp:winscp123"
  eadv e1 e0 "advanced.encryptFiles=1;advanced.encryptKey= ${EK:0:30} ${EK:30} " WINSCP_DIALOG_SHOTS=$SH
  chk "Advanced > Encryption: a key typed (or pasted with blanks) is stored with the site" "conf $EK && ghas \"^\[siteopts\] e1 ok=1 encryptKey=$EKU encryptFiles=true\$\" && [ -s $SH/advanced.png ]"
  eadv e2 e0 "advanced.encryptFiles=1;advanced.encryptKey=1234"; chk "one that cannot be a key is refused" "ghas 'must have 32 bytes' && ghas '^\[siteopts\] e2 ok=1 \$'"
  eadv e2 e0 "advanced.encryptFiles=1";                          chk "none at all, too" "ghas 'must have 32 bytes' && ghas '^\[siteopts\] e2 ok=1 \$'"
  eadv e2 e0 "advanced.encryptFiles=1;advanced.generateKey=1"
  chk "Generate Key: 64 digits, with WinSCP's advice to keep a copy" "ghas 'Encryption key was generated. .OK|Copy Key.' && grep -aEq '^\[siteopts\] e2 ok=1 encryptKey=[0-9A-F]{64} encryptFiles=true' $GO"
  G1="$(sed -n 's/.*encryptKey=\([0-9A-F]*\) .*/\1/p' "$GO")"
  eadv e3 e2 "advanced.generateKey=1"; chk "the key of a site is not replaced without asking (Cancel is the default)" "ghas 'will be replaced' && ghas \"^\[siteopts\] e3 ok=1 encryptKey=$G1 \""
  eadv e3 e2 "advanced.encryptFiles=0"; chk "...nor removed" "ghas 'will be removed' && ghas \"^\[siteopts\] e3 ok=1 encryptKey=$G1 \""
  eadv e3 e2 "advanced.encryptFiles=0" WINSCP_MESSAGE_OK=1; chk "confirmed: it is gone" "ghas '^\[siteopts\] e3 ok=1 \$'"
  gui WINSCP_LOGIN_ACTIONS="select|e2;delete;tree" WINSCP_UITEST="login"; chk "deleting the site says that its key goes with it" "ghas 'has an encryption key, which is deleted, too'"
  gui WINSCP_MASTER_PASSWORD=mm WINSCP_UITEST="master|set|mm;siteopts|e1;renamesite|e1|e9;siteopts|e9;renamesite|e9|e1"
  chk "with a master password the key is stored encrypted, like the passwords" "[ \$(grep -ac 'encryptKey=$EKU' $GO) = 2 ] && conf encryptKey && ! conf $EK"
  gui WINSCP_AUTOCONNECT_SITE=e1 WINSCP_UITEST="siteopts|e1;print|right"
  chk "without the master password: the site still says that it encrypts, and does not connect without its key" "ghas '^\[siteopts\] e1 ok=1 encryptFiles=true' && ghas '\[autoconnect\] failed' && ! ghas '^\[panel right\] /config'"
  gui WINSCP_UITEST="siteopts|e1|sftpMaxVersion=3"; chk "...saving the site without it keeps the key that could not be read" "ghas '^\[siteopts\] e1 ok=1 .*sftpMaxVersion=3'"
  # The master password is right, but this one value cannot be read (damaged; a keychain that refuses one item): the key is unique,
  # and saving anything else of the site wrote an empty one over it
  shown() { sed -n 's/^.showsetting. sites.e1.encryptKey=<\(.*\)>$/\1/p' "$GO" | tail -1; }
  gui WINSCP_UITEST="showsetting|sites/e1/encryptKey"; EKS="$(shown)"; case "$EKS" in *[aA]) EKD="${EKS%?}B";; *) EKD="${EKS%?}A";; esac
  gui WINSCP_MASTER_PASSWORD=mm WINSCP_UITEST="setting|sites/e1/encryptKey|$EKD;siteopts|e1|sftpMaxVersion=4;showsetting|sites/e1/encryptKey;siteopts|e1"
  chk "a stored key that cannot be read stays as it is when the site is changed" "[ ${#EKS} -gt 60 ] && [ \"\$(shown)\" = '$EKD' ] && ghas '^.siteopts. e1 ok=1 .*encryptFiles=true' && ghas 'sftpMaxVersion=4' && ! ghas 'encryptKey=$EKU'"
  gui WINSCP_UITEST="setting|sites/e1/encryptKey|$EKS"
  gui WINSCP_MASTER_PASSWORD=mm WINSCP_UITEST="siteopts|e1|sftpMaxVersion=-1;master|remove|mm;siteopts|e1"; chk "...and it is there again when the master password is removed" "[ \$(grep -ac '^\[siteopts\].*encryptKey=$EKU' $GO) = 2 ] && ghas \"encryptKey=$EKU\""

  eclean; mkdir "$EH/g" "$L/gl"; echo local > "$L/gl/up ñ.txt"; printf 'line\n' > "$L/ed.txt"; EX put $EK "$L/ed.txt" "$EH/g" ed.txt > /dev/null; EX put $EK "$L/ed.txt" "$EH/g" ed.e2eext > /dev/null; echo readable > "$EH/g/plain.txt"; esettle
  ES="WINSCP_AUTOCONNECT_SITE=e1"; N="nav|left|$L/gl;nav|right|$ER/g"
  gui $ES WINSCP_UITEST="$N;select|left|*;xfer|left;waitidle;columns|right;shot|$SH/encrypted.png;select|right|up*;xfer|right;waitidle"
  chk "the panels show names and sizes, a transfer goes up" "same '$L/gl/up ñ.txt' 'g/up ñ.txt' && ghas 'ed.txt' && [ -s $SH/encrypted.png ]"
  gui $ES WINSCP_UITEST="$N;select|right|ed.txt;edit|right;editinfo;editappend|more\\n;editsave;until|15000|Uploaded;editclose"; esettle
  chk "the internal editor: opened readable, saved encrypted, over the same file" "[ \"\$(EX cat $EK \"\$(raw g/ed.txt)\")\" = \"\$(printf 'line\nmore')\" ] && [ \$(ls $EH/g | wc -l) = 4 ]"
  mkdir -p "$L/ov" "$L/gen"; echo longer-than-before > "$L/ov/plain.txt"; printf 'line\nand quite some more\n' > "$L/ov/ed.txt"
  gui $ES WINSCP_DIALOG_SHOTS=$L/gen WINSCP_DIALOG_ACCEPT=copy FREESCP_ASK="No" WINSCP_UITEST="nav|left|$L/ov;nav|right|$ER/g;select|left|ed.txt;copy|left;waitidle;queueprint"; esettle
  chk "a file that exists: asked, and \"No\" keeps it" "ghas '^\[ask\]' && [ \"\$(EX cat $EK \"\$(raw g/ed.txt)\")\" = \"\$(printf 'line\nmore')\" ]"
  gui $ES WINSCP_DIALOG_SHOTS=$L/gen WINSCP_DIALOG_ACCEPT=copy FREESCP_ASK="Append" WINSCP_UITEST="nav|left|$L/ov;nav|right|$ER/g;select|left|ed.txt;copy|left;waitidle;queueprint"; esettle
  chk "Append is not offered for an encrypted file (it cannot be done), and the file stays as it was" "ghas '^\\[ask\\].*Yes|.*No to All|New name|Cancel\\] -> Append' && [ \"\$(EX cat $EK \"\$(raw g/ed.txt)\")\" = \"\$(printf 'line\nmore')\" ]"
  gui $ES WINSCP_DIALOG_SHOTS=$L/gen WINSCP_DIALOG_ACCEPT=copy FREESCP_ASK="New name=other ñ.txt" WINSCP_UITEST="nav|left|$L/ov;nav|right|$ER/g;select|left|plain.txt;copy|left;waitidle;queueprint"
  chk "New name: a new, encrypted file; the readable one stays" "same $L/ov/plain.txt 'g/other ñ.txt' && [ \"\$(cat $EH/g/plain.txt)\" = readable ]"
  printf 'line\nmore' > "$L/ed.txt"; for f in "g/other ñ.txt" g/ed.txt; do f="$(raw "$f")"; rm -f "$f"; done; EX put $EK "$L/ed.txt" "$EH/g" ed.txt > /dev/null; esettle
  gui $ES WINSCP_DIALOG_SHOTS=$L/gen WINSCP_DIALOG_DUMP=1 "WINSCP_DIALOG_SET=generateurl.urlPassword=1;generateurl.rawSettings=1;generateurl.copy=1" WINSCP_UITEST="$N;menu|Tabs|Generate Session URL/Code;clipboard"; U1="$(cat "$GO")"
  gui $ES WINSCP_DIALOG_SHOTS=$L/gen WINSCP_DIALOG_DUMP=1 FREESCP_URL_TAB=script "WINSCP_DIALOG_SET=generateurl.scriptPassword=1;generateurl.copy=1" WINSCP_UITEST="$N;menu|Tabs|Generate Session URL/Code;clipboard"; printf '%s' "$U1" > "$L/url1"
  chk "Generate Session URL and script, with the password: the key is in neither, and the script says so" \
      "grep -aq 'winscp123@' $L/url1 && ghas 'winscp123@' && ! grep -aqi $EK $L/url1 && ! grep -aqi $EK $GO && ! grep -aqi encryptkey= $L/url1 && ghas 'Its key is not in this script'"
  printf '#!/bin/sh\n( sleep 1; printf "external\\n" >> "$1" ) &\n' > "$L/fake-ed.sh"; chmod +x "$L/fake-ed.sh"
  gui WINSCP_DIALOG_SET="editorpref.editorCommand=\"$L/fake-ed.sh\" !.!;editorpref.editorMask=*.e2eext" WINSCP_DIALOG_ACCEPT=editorpref WINSCP_UITEST="editoradd"
  gui $ES WINSCP_UITEST="$N;select|right|ed.e2eext;edit|right;until|15000|Uploaded;wait|300"; esettle
  chk "an external editor, too" "[ \"\$(EX cat $EK \"\$(raw g/ed.e2eext)\")\" = \"\$(printf 'line\nexternal')\" ] && [ \$(ls $EH/g | wc -l) = 4 ]"
  mkdir -p "$L/drop"; gui $ES WINSCP_UITEST="$N;select|right|*;dragto|$L/drop;waitidle"
  chk "dragged out to another application: readable" "EX cat $EK \"\$(raw g/ed.txt)\" | cmp -s - $L/drop/ed.txt && [ \"\$(cat $L/drop/plain.txt)\" = readable ] && [ \$(ls $L/drop | wc -l) = 4 ]"
  gui $ES WINSCP_UITEST="nav|left|$L/drop;nav|right|$ER/g;comparedirs|time|size;print|left;print|right"; chk "Compare Directories: nothing differs" "[ \$(grep -c '^  \*' $GO) = 0 ] && [ \$(grep -c 'ed.txt' $GO) -ge 2 ]"
  gui $ES WINSCP_DIALOG_DUMP=1 WINSCP_DIALOG_SET="properties.rights=640" WINSCP_DIALOG_SHOTS=$SH WINSCP_UITEST="$N;select|right|ed.txt;props|right"; chk "Properties opens for an encrypted file" "[ $RC -eq 0 ] && [ -s $SH/properties.png ]"
  : > "$GO"; ( until_true 30 "grep -aqs '^.keep.*Watching' $GO"; sleep 1; echo kept > "$L/drop/later.txt"; echo again >> "$L/drop/ed.txt" ) & KPID=$!
  gui $ES WINSCP_KEEP_UNTIL="later.txt|ed.txt" WINSCP_KEEP_MS=40000 WINSCP_DIALOG_SET="keepuptodate.delete=1;keepuptodate.initial=1" WINSCP_UITEST="nav|left|$L/drop;nav|right|$ER/g;keepuptodate"; wait $KPID; esettle
  chk "Keep remote directory up to date: what changes is uploaded once, encrypted" "same $L/drop/later.txt g/later.txt && same $L/drop/ed.txt g/ed.txt && [ \$(ls $EH/g | wc -l) = 5 ] && [ \$(grep -ac '^\[keep\].*later.txt' $GO) = 1 ] && ! ghas '^\[keep\] .*Error'"
  EK2="$(EX wrongkey $EK "$EH")"; gui WINSCP_UITEST="siteopts|e1|encryptKey=$EK2;connectsite|e1;$N;wait|300;nav|right|$ER;nav|right|$ER/g;print|right"
  chk "a wrong key: said once, and what is there is shown under its own name" "[ \$(grep -ac 'dialog. Encryption: The names of' $GO) = 1 ] && ghas 'aesctr.enc' && ! ghas ' ed.txt'"
  gui WINSCP_KEEP_MS=4000 WINSCP_DIALOG_SET="keepuptodate.delete=1;keepuptodate.initial=1" WINSCP_UITEST="connectsite|e1;nav|left|$L/drop;nav|right|$ER/g;keepuptodate"; esettle
  chk "...and Keep up to Date does not start" "ghas 'cannot be decrypted' && [ \$(ls $EH/g | wc -l) = 5 ] && same $L/drop/ed.txt g/ed.txt"
  gui WINSCP_UITEST="siteopts|e1|encryptKey=$EK"
  "$EPY" - "$L/w.ini" $EK <<'PY'
import sys
def scramble(t, key):
    d = (key + t).encode(); e = lambda b: '%02X' % ((~b & 0xFF) ^ 0xA3)
    return e(0xFF) + e(0) + e(len(d)) + e(2) + 'ABCD' + ''.join(e(b) for b in d) + 'EF01'
s = lambda name, key: '[Sessions\\%s]\nHostName=127.0.0.1\nPortNumber=2223\nUserName=winscp\nFSProtocol=2\nPassword=%s\n%s\n' % (name, scramble('winscp123', 'winscp127.0.0.1'), key)
open(sys.argv[1], 'w').write(s('i1', 'EncryptKey=' + scramble(sys.argv[2], 'winscp127.0.0.1') + '\n') + s('i2', 'EncryptKeyPlain=' + sys.argv[2] + '\n') + s('i3', 'EncryptKey=A35D414243\n') + s('i4', ''))
PY
  gui WINSCP_UITEST="login;siteopts|i1;siteopts|i2;siteopts|i3;siteopts|i4;connectsite|i1;nav|right|$ER/g;print|right" WINSCP_LOGIN_ACTIONS="import" WINSCP_DIALOG_SET="importsites.importSource=3;importsites.importFile=$L/w.ini" WINSCP_DIALOG_ACCEPT=importsites
  chk "import from WinSCP.ini takes the key over, and the site reads its files" "grep -aq \"^\[siteopts\] i1 ok=1 encryptKey=$EK .*encryptFiles=true\" $GO && ghas \"^\[siteopts\] i2 ok=1 encryptKey=$EK \" && ghas ' ed.txt'"
  chk "...one that a master password protects is not lost silently: the site encrypts, and asks for its key" "ghas '^\[siteopts\] i3 ok=1 .*encryptFiles=true' && ghas 'encryption key is protected' && ghas '^\[siteopts\] i4 ok=1 ' && ! ghas '^\[siteopts\] i4 .*encryptFiles'"
  rm -f "$LOG"; gui $ES WINSCP_SESSIONLOG=1 WINSCP_UITEST="$N;select|right|ed.txt;xfer|right;waitidle"
  chk "the key is in no log" "[ -s $LOG ] && ! grep -rqi $EK $W/logs && ! grep -aqi $EK $GO"
  eforget; chk "deleted sites leave no key behind" "! conf $EK"
  unset QT_QPA_PLATFORM WINSCP_NO_AUTOLOGIN
  fi
fi

#==============================================================================================
if want authtools; then
  AP1=$(freeport)
  # parts: key install cut change
  L="$W/auth"; mkdir -p "$L"; GO="$W/gui.out"; SH="$W/shots"; mkdir -p "$SH"
  export QT_QPA_PLATFORM=offscreen WINSCP_NO_AUTOLOGIN=1
  gui() { tmo 120 env "$@" "$APP" > "$GO" 2>&1; RC=$?; cp "$GO" "$OUT"; }
  ghas() { grep -aq -- "$1" "$GO"; }
  defaults delete "$DOM" >/dev/null 2>&1; rm -rf "$HOME/.config/$ORG" 2>/dev/null       # Login opens on the site used last, read-only: no Advanced
  part key || ssh-keygen -q -t rsa -b 4096 -N "" -f "$L/k2"      # (else made by the application)
  # an SSH server of our own, whose files may be spoiled. $KQ: its port
  kserver() {
  [ -z "${KS:-}" ] || return 0
  KQ=$(freeport); KS="freescp-e2e-keys-$$"
  dk() { docker exec "$KS" sh -c "$1"; }
  if ! docker run -d --rm --name "$KS" --tmpfs /small:size=64k,mode=777 -e PASSWORD_ACCESS=true -e USER_NAME=winscp -e USER_PASSWORD=winscp123 -p 127.0.0.1:$KQ:2222 "$(sed -n 's/^SSHD=//p' "$(dirname "$0")/e2e/servers.sh")" > "$OUT" 2>&1; then bad "authtools: the SSH server did not start"; fi
  trap 'docker stop -t 1 "$KS" >/dev/null 2>&1' EXIT
  KP="port=$KQ user=winscp"; for i in $(seq 1 40); do run $KP pass=winscp123 agent=0 -- ls; [ $RC -eq 0 ] && break; sleep 1; done
  # (StrictModes as sshd has it by default; the refused logins below are not punished)
  dk "grep -q '^PerSourcePenalties' /config/sshd/sshd_config || echo 'PerSourcePenalties no' >> /config/sshd/sshd_config; kill -HUP \$(pgrep -o sshd)"; sleep 1
  AK=/config/.ssh/authorized_keys; NK="$L/k2"; PUB="$(cat "$NK.pub")"
  inst() { run $KP pass=winscp123 agent=0 -- "installkey|${1:-$NK}"; }
  keyworks() { tmo 60 "$C" $KP agent=0 "key=${1:-$NK}" pass= -- ls 2>&1 | grep -q '^CONNECTED'; }
  # akset <printf text> [more commands] : the file, as the user's
  akset() { dk "rm -rf /config/.ssh /config/dot; mkdir -m 700 /config/.ssh; printf '$1' > $AK; chmod 600 $AK; chown -R winscp:users /config/.ssh; chown winscp:users /config; chmod 755 /config; ${2:-:}"; }
  akis() { dk "cat $AK" > "$L/ak"; printf "$1" | cmp -s - "$L/ak"; }                 # is the file exactly this?
  O1="ssh-ed25519 $(cut -d' ' -f2 "$K/k_plain.pub") other-key"
  }
  if part key; then
  echo "== authtools: key pairs"
  gui WINSCP_DIALOG_SHOTS=$SH WINSCP_LOGIN_ACTIONS="host|h.example.com;advanced" WINSCP_ADVANCED_TAB=3 WINSCP_UITEST="login" WINSCP_DIALOG_ACCEPT=generatekey \
      WINSCP_DIALOG_SET="advanced.generateKeyPair=1;generatekey.keyFile=$L/k ed;generatekey.comment=e2e key;generatekey.passphrase=geheim \$1;generatekey.passphrase2=geheim \$1"
  chk "Generate New Key Pair: made by ssh-keygen, private file 0600, with its passphrase" "ghas '^\[generatekey\] $L/k ed\$' && [ \"\$(perm '$L/k ed')\" = 600 ] && ssh-keygen -y -P 'geheim \$1' -f '$L/k ed' >/dev/null 2>&1 && ! ssh-keygen -y -P '' -f '$L/k ed' >/dev/null 2>&1 && grep -q 'e2e key' '$L/k ed.pub'"
  cp "$L/k ed" "$L/before"
  gen() { gui WINSCP_LOGIN_ACTIONS="host|h.example.com;advanced" WINSCP_UITEST="login" WINSCP_DIALOG_ACCEPT=generatekey WINSCP_DIALOG_SET="advanced.generateKeyPair=1;$1"; }
  gen "generatekey.keyFile=$L/k ed"; chk "a key that is there is never written over" "ghas 'already exists' && ! ghas '^\[generatekey\]' && cmp -s '$L/k ed' $L/before"
  gen "generatekey.keyFile=$L/k2;generatekey.passphrase=abcdef;generatekey.passphrase2=abcdeg"; chk "two different passphrases are refused" "ghas 'not the same' && [ ! -e $L/k2 ]"
  gen "generatekey.keyFile=$L/k2;generatekey.keyType=1"; chk "RSA, without a passphrase" "ghas '^\[generatekey\]' && [ \"\$(ssh-keygen -lf $L/k2.pub | cut -d' ' -f1)\" = 4096 ]"
  "$C" offline=1 -- "toppk|$K/k_enc|$L/k.ppk|keypass" > /dev/null 2>&1; ssh-keygen -q -t rsa -b 2048 -m PEM -N pempass -f "$L/k_pem" -C pem; mv "$L/k_pem.pub" "$L/pem-line"; ssh-keygen -q -t ed25519 -N "" -f "$L/ca" -C ca; ssh-keygen -q -s "$L/ca" -I id -n user "$L/k2.pub"
  words() { cut -d' ' -f1,2 "$1"; }
  tmo 60 "$C" offline=1 -- "publine|$L/k ed" "publine|$L/k.ppk" "publine|$L/k2.pub" "publine|$L/k_pem|pempass" "publine|$L/k_pem" "publine|$L/k_pem|wrong" "publine|$L/k2-cert.pub" "publine|$L/before" "publine|$0" "publine|$L/none" > "$OUT" 2>&1
  chk "the public key of OpenSSH, .ppk, .pub and (with its passphrase) PEM files" \
      "has \"^PUBLINE \$(words '$L/k ed.pub') e2e key\$\" && has \"^PUBLINE \$(words $K/k_enc.pub) \" && has \"^PUBLINE \$(words $L/k2.pub) \" && has \"^PUBLINE \$(words $L/pem-line) \" && [ \$(grep -c 'needpass=1' $OUT) = 2 ] && has 'cert=1' && [ \$(grep -c '^FAIL' $OUT) = 4 ]"
  gui WINSCP_DIALOG_SHOTS=$SH WINSCP_LOGIN_ACTIONS="advanced" WINSCP_ADVANCED_TAB=3 WINSCP_UITEST="login;clipboard" WINSCP_DIALOG_SET="advanced.keyFile=$L/k ed;advanced.displayPublicKey=1;publickey.copyKey=1"
  chk "Display Public Key, and Copy Key" "ghas \"^\[publickey\] \$(words '$L/k ed.pub')\" && ghas \"^\[clipboard\] <\$(words '$L/k ed.pub') e2e key>\" && [ -s $SH/publickey.png ] && [ -s $SH/generatekey.png ]"
  fi

  if part install; then
  echo "== authtools: Install Public Key into Server"
  kserver
  dk "rm -rf /config/.ssh"; chk "(the key is not accepted yet)" "! keyworks"
  inst; chk "no .ssh directory: made (700) with the file (600), and the server accepts the key" "[ $RC -eq 0 ] && has 'Public key .* was installed' && akis '$PUB\n' && [ \"\$(dk 'stat -c %a:%U /config/.ssh $AK | tr \"\n\" \" \"')\" = '700:winscp 600:winscp ' ] && keyworks"
  inst; chk "once more: it is there already, nothing is added" "[ $RC -eq 0 ] && has 'already contains public key line' && akis '$PUB\n'"
  akset "$O1"; inst; chk "no line end after the last key: the new one is on a line of its own, both are accepted" "[ $RC -eq 0 ] && akis '$O1\n$PUB\n' && keyworks && keyworks $K/k_plain"
  akset "# caf\351 \377\r\n$O1\r\n"; inst
  chk "Windows line ends and bytes that are not UTF-8 stay as they are" "[ $RC -eq 0 ] && akis '# caf\351 \377\r\n$O1\r\n$PUB\n' && keyworks && keyworks $K/k_plain"
  akset "from=\"10.0.0.1\",no-pty $PUB\n"; inst; chk "there already with options before it: not added without them" "[ $RC -eq 0 ] && has 'already contains' && akis 'from=\"10.0.0.1\",no-pty $PUB\n'"
  akset "#$PUB\n"; inst; chk "commented out: added" "[ $RC -eq 0 ] && akis '#$PUB\n$PUB\n' && keyworks"
  akset "" ; inst; chk "an empty file" "[ $RC -eq 0 ] && akis '$PUB\n' && keyworks"
  akset "" "mkdir /config/dot; printf '$O1\n%s\n' '# the end of a file much longer than the link to it is' > /config/dot/ak; chmod 600 /config/dot/ak; chown -R winscp:users /config/dot; rm $AK; ln -s ../dot/ak $AK"; inst
  chk "a symbolic link stays one, and the file it points to gets the key behind what is in it" "[ $RC -eq 0 ] && dk 'test -L $AK' && akis '$O1\n# the end of a file much longer than the link to it is\n$PUB\n' && keyworks && keyworks $K/k_plain"
  akset "" "rm $AK; ln -s /config/gone $AK"; inst; chk "a link to nowhere: refused" "[ $RC -eq 2 ] && has 'cannot be found' && ! dk 'test -e /config/gone'"
  akset "$O1\n" "chmod 400 $AK"; inst; chk "read-only: an error, unchanged" "[ $RC -eq 2 ] && has 'ermission denied' && ! has Delete && akis '$O1\n'"
  akset "$O1\n" "chown root $AK; chmod 644 $AK"; inst; chk "somebody else's file: an error, unchanged" "[ $RC -eq 2 ] && akis '$O1\n'"
  akset "$O1\n" "chown root $AK; chmod 600 $AK"; inst; chk "...that cannot even be read: the same, no new file in its place" "[ $RC -eq 2 ] && akis '$O1\n' && [ \$(dk 'ls -A /config/.ssh | wc -l') = 1 ]"
  akset "$O1\n" "chown root /config/.ssh; chmod 755 /config/.ssh; rm $AK"; inst; chk "a .ssh directory nobody may write to: an error" "[ $RC -eq 2 ] && ! dk 'test -e $AK'"
  akset "$O1\n" "chmod 775 /config/.ssh; chmod 666 $AK"; chk "(sshd refuses keys others could have added)" "! keyworks $K/k_plain"
  inst; chk "...the permission of the others is taken away, and it says so" "[ $RC -eq 0 ] && has 'Others could write to' && [ \"\$(dk 'stat -c %a /config/.ssh $AK | tr \"\n\" \" \"')\" = '755 644 ' ] && keyworks"
  akset "$O1\n" "chmod 777 /config"; inst; chk "a home directory others can write to is left alone, with a warning" "[ $RC -eq 0 ] && has 'Others can write to your home directory' && [ \"\$(dk 'stat -c %a /config')\" = 777 ]"
  # the disk is full: what is there fills its pages exactly
  akset "" "rm -rf /small/*; yes xxxxxxx | head -c 4096 > /small/ak; chmod 600 /small/ak; chown winscp:users /small/ak; rm $AK; ln -s /small/ak $AK; cp /small/ak /tmp/ak; dd if=/dev/zero of=/small/fill bs=1k 2>/dev/null"; inst
  chk "a full disk: an error, and what was there still is" "[ $RC -eq 2 ] && dk 'head -c 4096 /small/ak | cmp - /tmp/ak'"
  dk "rm -f /small/fill"; inst; chk "...with space again it works" "[ $RC -eq 0 ] && [ \"\$(dk 'tail -n 1 /small/ak')\" = \"$PUB\" ] && [ \"\$(dk 'grep -c \"^ssh-rsa\" /small/ak')\" = 1 ]"
  akset "$O1\n"; run $KP pass=winscp123 agent=0 x.recycleOverwritten=1 x.recyclePath=/tmp x.posixRename=1 -- "set|encrypt=0|resume=on|threshold=0|mask=*.jpg|rights=777" "installkey|$NK"
  chk "the site's recycle bin and the transfer settings have no say in it" "[ $RC -eq 0 ] && akis '$O1\n$PUB\n' && [ \"\$(dk 'stat -c %a $AK')\" = 600 ] && ! dk 'ls /tmp/authorized_keys*'"
  akset "$O1\n"; run $KP pass=winscp123 agent=0 proto=scp -- "installkey|$NK"; R1=$RC; run $KP pass=winscp123 agent=0 encryptkey=00112233445566778899aabbccddeeff0123456789abcdeffedcba9876543210 -- "installkey|$NK"
  chk "SCP, and a session that encrypts files (the server could not read it): refused" "[ $R1 -eq 2 ] && [ $RC -eq 2 ] && akis '$O1\n'"
  gui WINSCP_UITEST="savesite|a1|127.0.0.1:$KQ:winscp:winscp123;connectsite|a1;tabmenu;installkey;tabs" WINSCP_KEY_FILE="$NK"
  chk "from the menu of the session" "ghas ' , Install Public Key into Server' && ghas 'dialog. Install Public Key into Server: Public key .* was installed' && akis '$O1\n$PUB\n'"
  akset "$O1\n"; gui WINSCP_UITEST="connect|127.0.0.1:$KQ:winscp:winscp123:sftp;nav|right|/config/sshd;login;print|right;tabs" WINSCP_LOGIN_ACTIONS="select|a1;edit;advanced" WINSCP_KEY_PASSPHRASE= WINSCP_DIALOG_SET="advanced.keyFile=$NK;advanced.installPublicKey=1"
  chk "from Advanced > Authentication > Tools, with the account's password; the open session stays as it was" "ghas 'Public key .* was installed' && akis '$O1\n$PUB\n' && ghas '^\[panel right\] /config/sshd'"
  akset "$O1\n"; gui WINSCP_UITEST="login" WINSCP_LOGIN_ACTIONS="select|a1;installkey" WINSCP_KEY_FILE="$NK"; chk "from Login > Tools" "ghas 'Public key .* was installed' && akis '$O1\n$PUB\n'"
  gui WINSCP_UITEST="deletesite|a1"
  fi

  if part cut; then
  echo "== authtools: Install Public Key into Server, the connection cut on the way"
  kserver
  KC=$(freeport); BADCUT=""; CUTS=0; SAW=" "
  for bytes in 3000 4000 5000 5500 6000 6400 6800 7200 7600 8000 8400 8800 9200 9800; do
    akset "$O1"; : > "$W/cut.log"; python3 "$(dirname "$0")/e2e/cutfwd.py" $KC $KQ $bytes > "$W/cut.log" 2>&1 & CUT=$!; until_true 10 "grep -q ready $W/cut.log"
    TMO=40 run port=$KC user=winscp pass=winscp123 agent=0 -- "installkey|$NK"; { kill $CUT; wait $CUT; } 2>/dev/null
    grep -q CUT "$W/cut.log" && CUTS=$((CUTS+1))
    if akis "$O1"; then SAW="${SAW}old "; [ $RC -eq 0 ] && BADCUT="$BADCUT $bytes(said ok)"; elif akis "$O1\n$PUB\n"; then SAW="${SAW}new "; else BADCUT="$BADCUT $bytes"; fi
    inst; akis "$O1\n$PUB\n" || BADCUT="$BADCUT $bytes(again)"
  done
  chk "a connection cut at $CUTS places: the file is as before or complete, never anything else, and doing it again adds the key once [$SAW]$BADCUT" "[ $CUTS -ge 8 ] && [ -z '$BADCUT' ] && echo '$SAW' | grep -q old && echo '$SAW' | grep -q new"
  fi
  [ -z "${KS:-}" ] || docker stop -t 1 "$KS" >/dev/null 2>&1; trap - EXIT

  if part change; then
  echo "== authtools: Change Password, expired passwords"
  if [ "${E2E_HAVE_KBDINT:-0}" = 1 ]; then
    PD="$L/pw"; mkdir -p "$PD"; PWPID=""
    pwstart() { [ -z "$PWPID" ] || { kill $PWPID; wait $PWPID; } 2>/dev/null; "$DATA/venv/bin/python" "$(dirname "$0")/e2e/passwd_sshd.py" $AP1 "$PD" freescp-e2e-sshd > "$PD/out" 2>&1 & PWPID=$!; for i in $(seq 1 30); do grep -q ready "$PD/out" 2>/dev/null && break; sleep 0.2; done; }
    pwof() { sed -n "s/^$1 //p" "$PD/passwords"; }
    trap 'kill $PWPID 2>/dev/null' EXIT
    for pr in sftp scp; do
      pwstart; run port=$AP1 user=normal pass=old-secret proto=$pr "answers=|short|short|old-secret|new-secret-1|new-secret-1" -- caps passwd ls drop reconnect ls
      chk "$pr: the server's three questions, again for one it refuses with its reason; then the session goes on with the new one" "[ $RC -eq 0 ] && has 'passwd=1' && [ \$(grep -c 'PROMPT.*newpassword' $OUT) = 2 ] && has 'too short' && has 'RECONNECT ok=1' && [ \"\$(pwof normal)\" = new-secret-1 ] && [ \"\$(tail -1 $PD/log)\" = 'login normal ok' ]"
      run port=$AP1 user=normal pass=new-secret-1 proto=$pr "answers=not-it|new-secret-2|new-secret-2" -- passwd drop reconnect
      chk "$pr: a wrong current password: not changed, and it is not taken for success" "[ $RC -eq 2 ] && has 'FAIL passwd : The password was not changed: the server did not accept the current password' && [ \"\$(pwof normal)\" = new-secret-1 ] && has 'RECONNECT ok=1'"
      run port=$AP1 user=normal pass=new-secret-1 proto=$pr "answers=" -- passwd; chk "$pr: cancelled: nothing has changed" "[ \"\$(pwof normal)\" = new-secret-1 ]"
    done
    run port=$AP1 user=expired pass=old-secret -- ls; chk "expired, and nobody to ask: no login, and the old password is not \"chosen\" as the new one" "[ $RC -eq 1 ] && [ \"\$(pwof expired)\" = 'old-secret expired' ] && ! grep -q change.expired $PD/log"
    head -c 100000 /dev/urandom > "$L/f"
    run port=$AP1 user=expired pass=old-secret "answers=|new-secret-3|new-secret-3" -- "qput|$L/f|/" "qwait|20" parallel qlist
    chk "expired: a new one is asked for while logging in; the queue and parallel connections use it" "[ $RC -eq 0 ] && has 'NEWPASSWORD <new-secret-3>' && has 'instructions=.Your password has expired' && has '^Q 1 done' && cmp -s $L/f $PD/root/f && ! grep -q 'expired wrong' $PD/log"
    run port=$AP1 user=pam pass=old-secret "answers=old-secret|new-secret-4|new-secret-4" -- ls drop reconnect
    chk "...asked as OpenSSH with PAM does, one question after the other" "[ $RC -eq 0 ] && has 'NEWPASSWORD <new-secret-4>' && has 'RECONNECT ok=1'"
    run $SSH "answers=a|b|b" -- caps passwd; chk "OpenSSH cannot do it by SSH's request: not offered, as in WinSCP" "has 'passwd=0' && has 'FAIL passwd : The server does not support'"
    run $FTP "answers=a|b|b" -- caps passwd; chk "nor FTP" "has 'passwd=0' && has 'FAIL passwd : The server does not support'"

    PS="127.0.0.1:$AP1"; F0="$(for s in p1 p2 p3 p4; do printf 'deletesite|%s;' $s; done)"; gui WINSCP_UITEST="$F0"
    pwstart; gui WINSCP_UITEST="savesite|p1|$PS:normal:old-secret;connectsite|p1;tabmenu;changepassword;siteinfo|p1;closetab|0;connectsite|p1;print|right" WINSCP_PROMPT_ANSWERS="old-secret|new-secret-5|new-secret-5"
    chk "Change Password in the menu: the stored password of the site follows, and the site connects with it" "ghas 'Password has been changed' && ghas ' , Change Password' && ghas 'site. p1 ok=1.*pass=<new-secret-5>' && ghas '^\[panel right\] /' && ! grep -q wrong $PD/log"
    gui WINSCP_UITEST="connectsite|p1;changepassword;siteinfo|p1" WINSCP_PROMPT_ANSWERS="not-it|new-secret-6|new-secret-6"
    chk "refused by the server: the site keeps the password that is valid" "ghas 'did not accept the current password' && ghas 'pass=<new-secret-5>' && ! ghas 'has been changed'"
    gui WINSCP_UITEST="savesite|p2|$PS:expired:old-secret;connectsite|p2;siteinfo|p2" WINSCP_PROMPT_ANSWERS="old-secret|new-secret-7|new-secret-7"
    chk "expired at login: the site's stored password follows, too" "ghas 'site. p2 ok=1.*pass=<new-secret-7>'"
    gui WINSCP_UITEST="savesite|p3|$PS:pam:;connectsite|p3;siteinfo|p3" WINSCP_PROMPT_ANSWERS="old-secret|old-secret|new-secret-8|new-secret-8"
    chk "a site without a stored password gets none" "[ \"\$(pwof pam)\" = new-secret-8 ] && ghas 'site. p3 ok=1.*pass=<>'"
    pwstart; gui WINSCP_MASTER_PASSWORD=mm WINSCP_UITEST="savesite|p4|$PS:normal:old-secret;master|set|mm;connectsite|p4;master|lock;changepassword;siteinfo|p4;master|remove|mm" WINSCP_PROMPT_ANSWERS="old-secret|new-secret-9|new-secret-9"
    { defaults read "$DOM" 2>/dev/null; cat "$HOME/.config/$ORG"/*.conf 2>/dev/null; } > "$L/conf"
    chk "with a master password it is stored encrypted" "ghas 'site. p4 ok=1.*pass=<new-secret-9>' && ghas 'Password has been changed'"
    gui WINSCP_MASTER_PASSWORD=mm WINSCP_UITEST="master|set|mm"; pwstart
    gui WINSCP_AUTOCONNECT=$PS:normal:old-secret:sftp WINSCP_DIALOG_SHOTS=$SH WINSCP_DIALOG_SET="authprompt.none=1" WINSCP_UITEST="changepassword"
    chk "the question looks as WinSCP's" "[ -s $SH/authprompt.png ]"
    gui WINSCP_MASTER_PASSWORD=mm WINSCP_UITEST="master|remove|mm;$F0"
    chk "no password in the logs" "! grep -rq -e new-secret -e old-secret $W/logs"
    { kill $PWPID; wait $PWPID; } 2>/dev/null; trap - EXIT
  else skip "authtools: Change Password (asyncssh not available)"; fi
  unset QT_QPA_PLATFORM WINSCP_NO_AUTOLOGIN
  fi
fi

#==============================================================================================
if want between; then
  # parts: server local paste exist server2 goes cancel sessions
  GO="$W/gui.out"; SH="$W/shots"; export QT_QPA_PLATFORM=offscreen WINSCP_NO_AUTOLOGIN=1
  gui() { tmo 150 env TMPDIR="$X/tmp" "$@" "$APP" > "$GO" 2>&1; RC=$?; cp "$GO" "$OUT"; }
  ghas() { grep -aq -- "$1" "$GO"; }
  sclean() { if [ "$(uname)" = Darwin ]; then defaults delete "${DOM:?}" >/dev/null 2>&1; else rm -f "${HOME:?}/.config/${ORG:?}/WinSCP.conf"; fi; true; }
  X="${W:?}/btw"; sclean; rm -rf "$X"; mkdir -p "$X/tmp" "$X/f/dir/deep" "$X/f/dir/empty" "$X/none"
  echo "one ñ" > "$X/f/a ñ 测试.txt"; echo two > "$X/f/b.txt"; : > "$X/f/zero"; head -c 1500000 /dev/urandom > "$X/f/dir/big.bin"; echo in > "$X/f/dir/in.txt"; echo x > "$X/f/dir/deep/x é.txt"
  touch -t 202403040506 "$X/f/b.txt" "$X/f/dir/in.txt"
  # The two sides. name | host:port:user:pass:proto | remote directory | the same on this machine ("": S3, through the client)
  side() { case "$1" in
    sftp) AC=127.0.0.1:2223:winscp:winscp123:sftp; RD=/config/e2e-between; HD="$DATA/sshhome/e2e-between";;
    scp)  AC=127.0.0.1:2223:winscp:winscp123:scp;  RD=/config/e2e-between; HD="$DATA/sshhome/e2e-between";;
    jump) AC=127.0.0.1:2224:jumper:jump456:sftp;   RD=/config/e2e-between; HD="$DATA/jumphome/e2e-between";;
    ftp)  AC=127.0.0.1:21:winscp:winscp123:ftp;    RD=/home/winscp/e2e-between; HD="$DATA/ftphome/e2e-between";;
    dav)  AC=127.0.0.1:8087:winscp:winscp123:dav;  RD=/e2e-between; HD="$DATA/davdata/data/e2e-between";;
    s3)   AC=127.0.0.1:9101:minioadmin:minioadmin123:s3; RD=/testbucket/e2e-between; HD="";;
    otp)  AC=127.0.0.1:2231:twofa:pw-secret:sftp;  RD=/e2e-between; HD="$DATA/kbroot/e2e-between";; esac; }
  fill() { # fill <side> <subdirectory> <from> : it holds exactly this
    side $1
    if [ -z "$HD" ]; then run $S3 -- "ls|/testbucket" "mkdir|e2e-between" "ls|/testbucket/e2e-between" "rm|$2"; run $S3 -- "ls|/testbucket/e2e-between" "mkdir|$2"; (cd "$3" && for f in *; do [ -e "$f" ] && run $S3 -- "ls|/testbucket/e2e-between/$2" "put|$3/$f|/testbucket/e2e-between/$2"; done)
    else # (on Linux what the server made is another user's: it has to remove it itself)
      [ $1 != ftp ] || docker exec freescp-e2e-ftp sh -c "rm -rf /home/winscp/e2e-between/${2:?}/*" 2>/dev/null
      rm -rf "${HD:?}/$2"; mkdir -p "$HD/$2"; cp -Rp "$3/." "$HD/$2/"; chmod -R 777 "$HD"; fi; }
  fetch() { # fetch <side> <subdirectory> : -> $X/now
    side $1; chmod -R 777 "$X/now" 2>/dev/null; rm -rf "$X/now"; mkdir -p "$X/now"
    if [ -z "$HD" ]; then run $S3 -- "ls|/testbucket/e2e-between" "get|/testbucket/e2e-between/$2|$X/now"; mv "$X/now/$2"/* "$X/now/" 2>/dev/null; rmdir "$X/now/$2" 2>/dev/null; true
    else cp -Rp "$HD/$2/." "$X/now/"; fi; }
  same() { fetch $1 $2; diff -r "$3" "$X/now" > "$X/diff" 2>&1 || { sed 's/^/        | /' "$X/diff" | head -5; return 1; }; }
  untouched() { same $1 src "$X/f"; }
  # nothing of the temporary copies is left
  clean() { [ -z "$(find "$X/tmp" -name 'copy-*' -o -name 'copies' 2>/dev/null)" ] || { find "$X/tmp" | sed 's/^/        | left: /' | head -5; return 1; }; }
  PAIR() { # PAIR <from> <to> : fresh sides; $F, $T: where to go; tab 0 is the target, tab 1 the source
    fill $1 src "$X/f"; fill $2 dst "$X/none"; side $1; FAC="$AC"; F="$RD/src"; side $2; TAC="$AC"; T="$RD/dst"
    settle
    OPEN="go|right|$T;connect|$FAC|utf8;go|right|$F"; E="WINSCP_AUTOCONNECT=$TAC WINSCP_AC_UTF8=on"; }
  EC="WINSCP_DIALOG_ACCEPT=duplicate WINSCP_MESSAGE_OK=1"

  FP=$((23000 + $$ % 700 * 3)); FC="$X/fwd"
  fwdto() { echo "$2" > "$FC"; python3 "$(dirname "$0")/e2e/switchfwd.py" $1 "$FC" > /dev/null 2>&1 & FPID=$!; listening $1; }        # (not `fwd`: that is the one of the sections hostkey, endurance and kerberos)
  after() { ( for i in $(seq 1 300); do grep -aq -- "$1" "$GO" 2>/dev/null && break; sleep 0.1; done; eval "$2" ) & AFTER=$!; }
  SLOW="setxfer|speed=500"; COPY="select|right|slow.bin, b.txt;droptab|0"
  if part server; then
  echo "== between: from one server to another, both sides compared"
  for p in "sftp jump" "sftp ftp" "ftp scp" "scp dav" "dav s3" "s3 sftp" "ftp dav" "jump s3"; do
    set -- $p; PAIR $1 $2
    # (it is not about time-outs: on a busy computer a test server was 20 s about one file)
    gui WINSCP_AC_TIMEOUT=90 $E $EC WINSCP_DIALOG_SHOTS=$SH WINSCP_DIALOG_DUMP=1 WINSCP_UITEST="$OPEN;select|right|*;droptab|0;waitidle;queueprint;tab|0;print|right"
    chk "$1 -> $2: dropped on the tab: files, directories, names that are not ASCII; the source as it was, no temporary copy left" \
        "ghas 'droptab. accepted' && [ \$(grep -ao '=done' $GO | wc -l) = 4 ] && ! ghas 'list.*failed' && same $2 dst $X/f && untouched $1 && clean"
  done
  chk "the dialog: the sessions, their directories; the temporary copy is no choice here" "[ -s $SH/duplicate.png ] && ghas '^.field. duplicate.session=<minioadmin@127.0.0.1> items=<minioadmin@127.0.0.1|jumper@127.0.0.1>' && ghas '^.field. duplicate.target=<$T/\\*.\\*>'"
  fi

  if part local; then
  echo "== between: local files dropped on the tab of a session"
  for P in "jump sftp" "sftp ftp"; do set -- $P; PAIR $1 $2
    gui $E $EC WINSCP_UITEST="$OPEN;nav|left|$X/f;select|left|*;droptab|0|left;waitidle;tabs;queueprint"
    chk "$1 -> $2: the local panel's files go to the session of that tab, which is shown; not to the one that was" "ghas 'droptab. accepted' && ghas 'current=0' && same $2 dst $X/f && untouched $1"
  done
  PAIR jump sftp; echo mine > "$X/mine.txt"; mkdir -p "$X/l"; echo other > "$X/l/b.txt"; cp "$X/f/b.txt" "$HD/dst/b.txt"; chmod 666 "$HD/dst/b.txt"
  gui $E $EC "FREESCP_ASK=No" WINSCP_UITEST="$OPEN;nav|left|$X/l;select|left|b.txt;droptab|0|left;waitidle"
  chk "a file that is there is asked about: No keeps it" "ghas '^.ask. ' && cmp -s $X/f/b.txt $HD/dst/b.txt"
  gui $E $EC WINSCP_UITEST="$OPEN;tabdo|disconnect;tab|1;nav|left|$X/l;select|left|b.txt;droptab|7|left"
  chk "beside the tabs: nothing" "ghas 'droptab. refused' && ! ghas 'droptab. accepted'"
  fi

  if part paste; then
  echo "== between: the clipboard, other names, what is there already"
  PAIR sftp ftp
  gui $E $EC WINSCP_UITEST="$OPEN;select|right|*;activate|right;menu|Files|Copy to Clipboard;tab|0;menu|Files|Paste from Clipboard;waitidle;print|right;queueprint"
  chk "copied in one session, pasted in the other one: the panel shows them" "same ftp dst $X/f && untouched sftp && ghas '^    b.txt | ' && clean"
  gui $E $EC "WINSCP_DIALOG_SET=duplicate.session=0;duplicate.target=$T/new name.txt" WINSCP_UITEST="$OPEN;select|right|b.txt;duplicate|right;waitidle"
  chk "Duplicate with another session as its target, under a new name; the time is kept" "side ftp; cmp -s $X/f/b.txt \"\$HD/dst/new name.txt\" && untouched sftp"
  PAIR sftp jump; echo l > "$DATA/sshhome/e2e-between/src/c.log"; settle
  gui $E $EC "WINSCP_DIALOG_SET=duplicate.target=*.bak" WINSCP_UITEST="$OPEN;select|right|b.txt, c.log;droptab|0;waitidle"
  chk "a mask for the names (*.bak), relative to the directory of the target session" "side jump; cmp -s $X/f/b.txt \$HD/dst/b.bak && [ \"\$(cat \$HD/dst/c.bak)\" = l ] && [ \"\$(ls \$HD/dst | wc -l | tr -d ' ')\" = 2 ]"
  gui $E $EC "WINSCP_DIALOG_SET=duplicate.target=one" WINSCP_UITEST="$OPEN;select|right|b.txt, c.log;droptab|0;waitidle"
  chk "several files to one name: asked; one of them, whole, not a mixture" "ghas 'multiple files to a single file .one.' && side jump && { cmp -s \$HD/dst/one $X/f/b.txt || [ \"\$(cat \$HD/dst/one)\" = l ]; }"
  mkdir -p "$DATA/jumphome/e2e-between/dst/dir"; settle
  gui $E $EC WINSCP_UITEST="$OPEN;select|right|dir;droptab|0;waitidle"
  chk "a directory whose name is taken by a directory: into that one, as in WinSCP" "side jump; diff -r $X/f/dir \$HD/dst/dir/dir > /dev/null"
  gui $E WINSCP_UITEST="$OPEN;select|right|*;droptab|0;waitidle;say;queueprint"; chk "the dialog cancelled: nothing" "ghas 'Transfer cancelled' && ghas '^.queuelist. \$'"
  gui $E $EC WINSCP_UITEST="go|right|$T;connect|$FAC;tabdo|disconnect;tab|1;tab|0;select|right|*;droptab|1;droptab|7"
  chk "the tab of a session that is not connected, or no tab: nothing can be dropped there" "ghas 'droptab. refused' && ! ghas 'droptab. accepted'"
  fi

  if part exist; then
  echo "== between: files that exist, transfer settings"
  for t in jump scp dav s3; do
    PAIR ftp $t; mkdir -p "$X/old"; echo old-a > "$X/old/a ñ 测试.txt"; echo old-b > "$X/old/b.txt"; fill $t dst "$X/old"; settle
    gui $E $EC "FREESCP_ASK=No;Yes" WINSCP_UITEST="$OPEN;select|right|*.txt;droptab|0;waitidle;queueprint"; fetch $t dst
    chk "ftp -> $t: No keeps that file, Yes replaces the other; the source is untouched" \
        "[ \$(grep -ac '^.ask. O' $GO) = 2 ] && { [ \"\$(cat $X/now/b.txt)\" = old-b ] && cmp -s \"$X/f/a ñ 测试.txt\" \"$X/now/a ñ 测试.txt\" || { [ \"\$(cat \"$X/now/a ñ 测试.txt\")\" = old-a ] && cmp -s $X/f/b.txt $X/now/b.txt; }; } && untouched ftp && clean"
  done
  PAIR ftp jump; fill jump dst "$X/old"; settle
  gui $E $EC "FREESCP_ASK=Cancel" WINSCP_UITEST="$OPEN;select|right|*.txt;droptab|0;waitidle;queueprint"
  chk "Cancel: nothing is replaced, no temporary copy stays" "same jump dst $X/old && ghas 'cancelled' && clean"
  gui $E $EC "FREESCP_ASK=New name=c.txt" WINSCP_UITEST="$OPEN;select|right|b.txt;droptab|0;tab|0;waitidle;queueprint"
  chk "New name" "side jump; cmp -s $X/f/b.txt \$HD/dst/c.txt && [ \"\$(cat \$HD/dst/b.txt)\" = old-b ]"
  PAIR sftp ftp
  gui $E $EC WINSCP_UITEST="setxfer|mask=*.txt|case=upper;$OPEN;select|right|*;droptab|0;waitidle;queueprint;setxfer|defaults"
  chk "the file mask and the name case are applied at the target; what is left out is said" "side ftp; cmp -s $X/f/b.txt \$HD/dst/B.TXT && [ -f \$HD/dst/dir/in.txt -o -f \$HD/dst/DIR/in.txt -o -f \$HD/dst/DIR/IN.TXT ] && [ -z \"\$(find \$HD/dst -iname '*.bin' -o -iname zero)\" ] && ghas 'zero=skipped' && untouched sftp"
  fi

  if part server2; then
  echo "== between: on one server"
  fill sftp src "$X/f"; fill sftp dst "$X/none"; settle; B=/config/e2e-between
  for P in sftp scp; do
    A="WINSCP_AUTOCONNECT=127.0.0.1:2223:winscp:winscp123:$P WINSCP_AC_UTF8=on"; fill sftp dst "$X/none"; settle
    gui $A $EC "WINSCP_DIALOG_SET=duplicate.target=$B/dst/" WINSCP_UITEST="go|right|$B/src;select|right|*;duplicate|right;say;queueprint"
    chk "$P: Duplicate of files and directories: by the server, nothing passes through here" "same sftp dst $X/f && ghas 'Duplicated 4 of 4' && ghas '^.queuelist. \$' && { [ $P = scp ] || ghas 'separate shell session to duplicate the directory'; }"
    fill sftp dst "$X/none"; settle
    gui $A $EC "WINSCP_DIALOG_SET=duplicate.target=$B/dst/;duplicate.temporary=1" WINSCP_UITEST="go|right|$B/src;select|right|*;duplicate|right;waitidle;queueprint"
    chk "$P: ...via local temporary copy" "same sftp dst $X/f && untouched sftp && ghas 'dir=done' && ! ghas 'separate shell' && clean"
  done
  fill sftp dst "$X/none"; settle
  gui WINSCP_AUTOCONNECT=127.0.0.1:2223:winscp:winscp123:sftp WINSCP_DIALOG_ACCEPT=duplicate WINSCP_MESSAGE_CANCEL=1 "WINSCP_DIALOG_SET=duplicate.target=$B/dst/" WINSCP_UITEST="go|right|$B/src;select|right|dir;duplicate|right;say"
  chk "the shell session refused: nothing" "ghas 'Transfer cancelled' && same sftp dst $X/none"
  fill ftp src "$X/f"; fill ftp dst "$X/none"; settle
  gui WINSCP_AUTOCONNECT=127.0.0.1:21:winscp:winscp123:ftp $EC "WINSCP_DIALOG_SET=duplicate.target=/home/winscp/e2e-between/dst/" WINSCP_UITEST="go|right|/home/winscp/e2e-between/src;select|right|*;duplicate|right;waitidle"
  chk "ftp: the server cannot duplicate: via the temporary copy" "same ftp dst $X/f && untouched ftp && clean"
  fill s3 src "$X/f"; fill s3 dst "$X/none"
  gui WINSCP_AUTOCONNECT=127.0.0.1:9101:minioadmin:minioadmin123:s3 $EC "WINSCP_DIALOG_SET=duplicate.target=/testbucket/e2e-between/dst/" WINSCP_UITEST="go|right|/testbucket/e2e-between/src;select|right|dir;duplicate|right;waitidle;queueprint"
  chk "s3: a folder, which the server does not duplicate: via the temporary copy" "ghas 'dir=done' && fetch s3 dst && cmp -s $X/f/dir/big.bin $X/now/dir/big.bin && cmp -s \"$X/f/dir/deep/x é.txt\" \"$X/now/dir/deep/x é.txt\" && clean"
  echo star > "$X/a*b?.txt"; run $SSH -- "ls|/tmp" "rm|e2e-star"
  run $SSH -- "ls|/tmp" "mkdir|e2e-star" "ls|/tmp/e2e-star" "mkdir|to" "put|$X/a*b?.txt|/tmp/e2e-star" "ls|/tmp/e2e-star" "dup|a*b?.txt|/tmp/e2e-star/to|" "mv|a*b?.txt|/tmp/e2e-star/to|c*d.txt" "ls|/tmp/e2e-star/to"
  chk "names with * and ? are names, not masks" "[ $RC -eq 0 ] && has ' a\\*b?.txt  ' && has ' c\\*d.txt  ' && ! has ' a.b?b'"
  run $SSH -- "ls|/tmp" "rm|e2e-star"
  for how in "duplicate.temporary=1" "duplicate.session=0"; do
    gui WINSCP_AUTOCONNECT=127.0.0.1:2223:winscp:winscp123:scp $EC "WINSCP_DIALOG_SET=$how;duplicate.target=$B/src/*.*" WINSCP_UITEST="go|right|$B/src;connect|127.0.0.1:2223:winscp:winscp123:sftp;go|right|$B/src;select|right|b.txt, dir;duplicate|right;waitidle;queueprint"
    chk "onto itself ($how; SFTP and SCP are the same files): refused, everything is there" "ghas 'the same file' && untouched sftp && clean"
  done
  fi

  if part goes; then
  echo "== between: what goes wrong half-way"
  PAIR sftp jump; echo no > "$DATA/sshhome/e2e-between/src/dir/locked.txt"; chmod 000 "$DATA/sshhome/e2e-between/src/dir/locked.txt"; settle
  gui $E $EC WINSCP_UITEST="$OPEN;select|right|dir, b.txt;droptab|0;waitidle;queueprint"
  chmod 644 "$DATA/sshhome/e2e-between/src/dir/locked.txt"; rm "$DATA/sshhome/e2e-between/src/dir/locked.txt"
  chk "a file in a directory that cannot be read: an error, nothing of that directory is copied; the other file is" "ghas 'dir=failed.*locked.txt' && side jump && [ \"\$(ls \$HD/dst)\" = b.txt ] && untouched sftp && clean"
  gui $E $EC WINSCP_UITEST="go|right|/etc;connect|$FAC;go|right|$F;select|right|dir, b.txt;droptab|0;waitidle;queueprint"
  chk "a target that cannot be written: an error for each, the source is untouched" "ghas 'b.txt=failed: ' && ghas 'dir=failed: ' && untouched sftp && clean"
  head -c 70000000 /dev/zero > "$DATA/sshhome/e2e-between/src/huge"; settle
  run port=2224 user=jumper pass=jump456 -- "ls|/dev/shm" "mkdir|e2e-btw"
  gui $E $EC WINSCP_UITEST="go|right|/dev/shm/e2e-btw;connect|$FAC;go|right|$F;select|right|huge;droptab|0;waitidle;queueprint"
  chk "a target that is full (64 MB): an error, the source is there" "ghas 'huge=failed: ' && [ \"\$(sz $DATA/sshhome/e2e-between/src/huge)\" = 70000000 ] && clean"
  run port=2224 user=jumper pass=jump456 -- "ls|/dev/shm" "rm|e2e-btw"; rm -f "$DATA/sshhome/e2e-between/src/huge"
  # names that this computer's disk may not keep apart (made in the server's own file system)
  echo upper > "$X/A.txt"; mkdir -p "$X/lc"; echo lower > "$X/lc/a.txt"
  run $SSH -- "ls|/tmp" "rm|e2e-case"; run $SSH -- "ls|/tmp" "mkdir|e2e-case" "ls|/tmp/e2e-case" "mkdir|d" "put|$X/A.txt|/tmp/e2e-case/d" "put|$X/lc/a.txt|/tmp/e2e-case/d"
  run port=2224 user=jumper pass=jump456 -- "ls|/tmp" "rm|e2e-case"; run port=2224 user=jumper pass=jump456 -- "ls|/tmp" "mkdir|e2e-case"
  gui $E $EC WINSCP_UITEST="go|right|/tmp/e2e-case;connect|$FAC;go|right|/tmp/e2e-case;select|right|d;droptab|0;waitidle;queueprint;go|right|/tmp/e2e-case/d;print|right"
  if [ -e "$X/a.TXT" ]; then chk "names that differ in case only, on a disk that does not keep them apart: an error, not one file less" "ghas 'd=failed: .*differ only in upper and lower case' && ghas '  A.txt |' && ghas '  a.txt |'"
  else chk "names that differ in case only: both are copied" "ghas ' d=done'"; fi
  run $SSH -- "ls|/tmp" "rm|e2e-case"; run port=2224 user=jumper pass=jump456 -- "ls|/tmp" "rm|e2e-case"

  # a connection that is cut: through a forwarder, when the application has said that it is there
  head -c 2500000 /dev/urandom > "$X/f/slow.bin"
  for what in "source 10 dropped" "source 10 back" "target 60 dropped" "target 60 back"; do        # cut at so many percent
    set -- $what; PAIR sftp jump; : > "$GO"
    if [ $1 = source ]; then fwdto $FP 127.0.0.1:2223; O="go|right|$T;connect|127.0.0.1:$FP:winscp:winscp123:sftp;go|right|$F"; else fwdto $((FP+1)) 127.0.0.1:2224; O="go|right|$T;connect|$FAC;go|right|$F"; E="WINSCP_AUTOCONNECT=127.0.0.1:$((FP+1)):jumper:jump456:sftp"; fi
    TARGET="$(cat "$FC")"
    if [ $3 = back ]; then after 'uitest. printxfer' "echo drop > $FC; sleep 2; echo $TARGET > $FC"; else after 'uitest. printxfer' "echo drop > $FC"; fi
    gui $E $EC WINSCP_UITEST="endurance|500|0|0|$([ $3 = back ] && echo 30000 || echo 4000);$SLOW;$O;$COPY;untilpercent|40000|slow.bin|$2;printxfer;waitidle;queueprint"
    wait $AFTER 2>/dev/null; kill $FPID 2>/dev/null; wait $FPID 2>/dev/null
    if [ $3 = back ]; then chk "the connection to the $1 is lost for a moment: it goes on, both sides are complete" "ghas 'slow.bin=done' && side jump && cmp -s $X/f/slow.bin \$HD/dst/slow.bin && untouched sftp && clean"
    else chk "the connection to the $1 is lost for good: an error, the source is untouched, no file that looks complete" "ghas 'slow.bin=failed: ' && side jump && { [ ! -e \$HD/dst/slow.bin ] || cmp -s $X/f/slow.bin \$HD/dst/slow.bin; } && untouched sftp && clean"; fi
  done
  fi

  if part cancel; then
  echo "== between: cancel, closing the tabs, leaving"
  [ -f "$X/f/slow.bin" ] || head -c 2500000 /dev/urandom > "$X/f/slow.bin"
  for ms in 2500 7500; do
    PAIR sftp jump; : > "$GO"
    after 'uitest. printxfer' "find '$X/tmp' -type d -name 'copy-*' > '$X/seen'; ls -ld \$(cat '$X/seen') > '$X/modes'"
    gui $E $EC WINSCP_UITEST="$SLOW;$OPEN;select|right|slow.bin;droptab|0;untilqueue|20000|slow.bin=active;wait|$ms;printxfer;wait|600;queueprint;cancelxfer;waitidle;queueprint"; wait $AFTER 2>/dev/null
    chk "Cancel after $ms ms: the source is untouched, nothing that looks complete at the target; the temporary copy was private and is gone" \
        "ghas '^.queuelist. slow.bin=active' && ghas '^.queuelist. slow.bin=cancelled' && side jump && [ ! -e \$HD/dst/slow.bin ] && untouched sftp && clean && [ -s $X/seen ] && ! grep -v '^drwx------' $X/modes"
  done
  PAIR sftp jump
  gui $E $EC WINSCP_UITEST="$SLOW;$OPEN;select|right|slow.bin;droptab|0;untilqueue|20000|slow.bin=active;queue|suspend|slow.bin;untilqueue|20000|slow.bin=suspended;queueprint;queue|resume|slow.bin;waitidle;queueprint"
  chk "Suspend and Resume" "ghas '^.queuelist. slow.bin=suspended' && ghas '^.queuelist. slow.bin=done' && side jump && cmp -s $X/f/slow.bin \$HD/dst/slow.bin && clean"
  # (2.5 MB at 500 KB/s take 5 s, twice)
  PAIR sftp jump
  gui $E $EC WINSCP_UITEST="$SLOW;$OPEN;select|right|slow.bin;droptab|0;untilqueue|15000|slow.bin=active;queue|speed|slow.bin;menu|Commands|Queue|Speed|Unlimited;untilqueue|7000|slow.bin=done;queueprint;waitidle"
  chk "Speed: the limit taken away while it is read is gone for both steps" "ghas 'speed limit 500\$' && ghas '^.queuelist. slow.bin=done' && side jump && cmp -s $X/f/slow.bin \$HD/dst/slow.bin && clean"
  for what in "1 2500 source" "0 2500 target" "0 7500 target"; do
    set -- $what; PAIR sftp jump
    gui $E $EC WINSCP_UITEST="$SLOW;$OPEN;select|right|slow.bin;droptab|0;wait|$2;closetab|$1;tabs;waitidle;queueprint"
    chk "the tab of the $3 closed after $2 ms: asked, then the copy ends; the source is untouched" "ghas 'still some background transfers' && ghas 'tabs. count=1' && ghas '^.queuelist. slow.bin=cancelled' && side jump && [ ! -e \$HD/dst/slow.bin ] && untouched sftp && clean"
  done
  PAIR sftp jump
  gui $E $EC WINSCP_UITEST="$SLOW;$OPEN;select|right|slow.bin;droptab|0;wait|7500;closetab|1;tabs;waitidle;queueprint"
  chk "the tab of the source closed when everything has been read: the copy is finished" "! ghas 'still some background transfers' && ghas '^.queuelist. slow.bin=done' && side jump && cmp -s $X/f/slow.bin \$HD/dst/slow.bin && clean"
  for ms in 2500 7500; do
    PAIR sftp jump
    gui $E $EC WINSCP_UITEST="$SLOW;$OPEN;select|right|slow.bin;droptab|0;wait|$ms;closewindow"
    chk "leaving after $ms ms: asked; no temporary copy stays, the source is untouched" "[ $RC -eq 0 ] && ghas 'still some background transfers' && untouched sftp && side jump && [ ! -e \$HD/dst/slow.bin ] && clean"
  done
  rm -f "$X/f/slow.bin"

  if [ "${E2E_HAVE_KBDINT:-0}" = 1 ]; then
    echo "== between: a login that cannot be repeated (one-time codes): on the sessions themselves"
    for p in "otp jump" "jump otp"; do
      set -- $p; PAIR $1 $2
      gui $E $EC "WINSCP_PROMPT_ANSWERS=pw-secret|246810" WINSCP_UITEST="$OPEN;select|right|*;droptab|0;waitidle;queueprint"
      chk "$1 -> $2" "ghas 'dir=done' && ! ghas 'list.*failed' && same $2 dst $X/f && untouched $1 && clean"
    done
  fi
  fi

  if part sessions; then
  echo "== between: sessions that encrypt their files (read by an implementation of its own, e2e/aesctr.py)"
  K1=00112233445566778899aabbccddeeff0123456789abcdeffedcba9876543210; K2=ff112233445566778899aabbccddeeff0123456789abcdeffedcba9876543210
  EPY="$DATA/venv/bin/python"; "$EPY" -c "import cryptography" 2>/dev/null || EPY=python3
  EX() { "$EPY" "$(dirname "$0")/e2e/aesctr.py" "$@"; }
  CF="127.0.0.1:2223:winscp:winscp123:sftp"; CJ="127.0.0.1:2224:jumper:jump456:sftp"; HF="$DATA/sshhome/e2e-between"; HJ="$DATA/jumphome/e2e-between"; B=/config/e2e-between
  efill() { # efill <key> : the source on the first server is the fixture, encrypted with this key
    rm -rf "${HF:?}/src" "${HF:?}/dst"; mkdir -p "$HF/src" "$HF/dst"; chmod -R 777 "$HF"; settle
    run $SSH encryptkey=$1 -- "put|$X/f/a ñ 测试.txt|$B/src" "put|$X/f/b.txt|$B/src" "put|$X/f/zero|$B/src" "put|$X/f/dir|$B/src"; settle; EX tree $1 "$HF/src" | sort > "$X/before"; }
  want_tree() { (cd "$X/f" && find . -mindepth 1 | sed 's|^\./||' | while IFS= read -r f; do if [ -d "$f" ]; then echo "d $f - - enc"; else echo "f $f $(sz "$f" | tr -d ' ') $( (sha256sum "$f" 2>/dev/null || shasum -a 256 "$f") | sed 's/^\\//' | cut -d' ' -f1) enc"; fi; done | sort); }
  encrypted() { settle; EX tree $1 "$2" 2>&1 | sort > "$X/tree"; want_tree > "$X/want"; diff "$X/want" "$X/tree" > "$X/diff" || { sed 's/^/        | /' "$X/diff" | head -6; return 1; }; }
  asbefore() { settle; EX tree $1 "$HF/src" | sort | cmp -s - "$X/before"; }
  two() { gui $EC "WINSCP_UITEST=connect|$1;go|right|$2;connect|$3;go|right|$4;select|right|$5;droptab|0;waitidle;queueprint;go|right|$4;print|right"; }        # target, its directory, source, its directory, files
  efill $K1; chk "(the encrypted source is what it should be)" "encrypted $K1 $HF/src"
  fill jump dst "$X/none"; two "$CJ" $B/dst "$CF|encrypt=$K1" $B/src "*"
  chk "an encrypted source, a target that is not: the files arrive readable, the source stays encrypted, the temporary copy is gone" "same jump dst $X/f && asbefore $K1 && clean"
  fill ftp dst "$X/none"; two 127.0.0.1:21:winscp:winscp123:ftp /home/winscp/e2e-between/dst "$CF|encrypt=$K1" $B/src "*"; chk "...to an FTP server" "same ftp dst $X/f && asbefore $K1 && clean"
  fill jump src "$X/f"; rm -rf "${HF:?}/dst"; mkdir -p "$HF/dst"; chmod 777 "$HF/dst"; settle; two "$CF|encrypt=$K1" $B/dst "$CJ" $B/src "*"
  chk "a target that encrypts: names and contents are encrypted there, nothing readable; the source is untouched" "encrypted $K1 $HF/dst && untouched jump && clean && ! grep -rq 'one ñ' $HF/dst"
  gui $EC "FREESCP_ASK=Yes" "WINSCP_UITEST=connect|$CF|encrypt=$K1;go|right|$B/dst;connect|$CJ;go|right|$B/src;select|right|b.txt;droptab|0;waitidle;queueprint"
  chk "a file that exists there under its encrypted name: asked, replaced, not there twice" "[ \$(grep -ac '^.ask. O' $GO) = 1 ] && ghas 'b.txt=done' && encrypted $K1 $HF/dst"
  fill jump dst "$X/none"; two "$CJ|encrypt=$K2" $B/dst "$CF|encrypt=$K1" $B/src "*"; chk "both encrypt, with different keys: each has its own" "encrypted $K2 $HJ/dst && asbefore $K1 && clean"
  KW="$(EX wrongkey $K1 "$HF/src")"; fill jump dst "$X/none"; two "$CJ" $B/dst "$CF|encrypt=$KW" $B/src "*"
  chk "the wrong key: names that cannot be decrypted are not copied, and it is said" "ghas 'cannot be decrypted' && same jump dst $X/none && asbefore $K1 && clean"
  two "$CJ" $B/dst "$CF|encrypt=$KW" $B "src"; chk "...nor a directory that has such names in it" "ghas 'src=failed: .*cannot be decrypted' && same jump dst $X/none && clean"
  EX put $K2 "$X/f/b.txt" "$HF/src" "a long name, which cannot look right by chance.txt" > /dev/null; settle; two "$CJ" $B/dst "$CF|encrypt=$K1" $B "src"; chk "...with one foreign file among good ones, too" "ghas 'src=failed: .*cannot be decrypted' && same jump dst $X/none && clean"
  two "$CJ|encrypt=$K2" $B/dst "$CF|encrypt=$K1" $B "src"; chk "...also when the target encrypts: the garbage would look right there" "ghas 'src=failed: .*cannot be decrypted' && same jump dst $X/none && clean"
  efill $K1; gui $EC "WINSCP_DIALOG_SET=duplicate.target=$B/dst/" "WINSCP_UITEST=connect|$CF|encrypt=$K1;go|right|$B/src;select|right|*;duplicate|right;waitidle;queueprint"
  chk "Duplicate on a server with encrypted files, a directory included: no shell, all of it encrypted" "encrypted $K1 $HF/dst && asbefore $K1 && ! ghas 'shell session' && clean"
  : > "$GO"; head -c 2500000 /dev/urandom > "$X/slow.bin"; fill jump src "$X/f"; cp "$X/slow.bin" "$HJ/src/"; rm -rf "${HF:?}/dst"; mkdir -p "$HF/dst"; chmod 777 "$HF/dst"; settle
  fwdto $((FP+2)) 127.0.0.1:2223
  # (in the middle of the upload, however long it took to get there; lost while it logs in is an error, and said)
  ( until_true 100 "[ \$(du -sk $HF/dst | cut -f1) -ge 500 ]"; echo drop > $FC; sleep 2; echo 127.0.0.1:2223 > $FC ) & AFTER=$!
  gui $EC "WINSCP_UITEST=endurance|500|0|0|30000;$SLOW;connect|127.0.0.1:$((FP+2)):winscp:winscp123:sftp|encrypt=$K1;go|right|$B/dst;connect|$CJ;go|right|$B/src;select|right|slow.bin;droptab|0;printxfer;waitidle;queueprint"
  wait $AFTER 2>/dev/null; kill $FPID 2>/dev/null; wait $FPID 2>/dev/null; settle
  chk "the connection to an encrypting target is lost for a moment: one whole file, encrypted" "ghas 'slow.bin=done' && EX tree $K1 $HF/dst > $X/tree && [ \$(wc -l < $X/tree) = 1 ] && EX cat $K1 \"\$(EX find $K1 $HF/dst slow.bin)\" | cmp -s - $X/slow.bin && clean"
  if [ "${E2E_HAVE_KBDINT:-0}" = 1 ]; then
    fill otp src "$X/f"; fill otp dst "$X/none"; rm -rf "${HF:?}/dst"; mkdir -p "$HF/dst"; chmod 777 "$HF/dst"; settle; OTP="127.0.0.1:2231:twofa:pw-secret:sftp"
    PA="WINSCP_PROMPT_ANSWERS=pw-secret|246810"
    gui $EC "$PA" "WINSCP_UITEST=connect|$CF|encrypt=$K1;go|right|$B/dst;connect|$OTP;go|right|/e2e-between/src;select|right|*;droptab|0;waitidle;queueprint"
    chk "on the sessions themselves (one-time codes): to an encrypting target" "ghas 'dir=done' && encrypted $K1 $HF/dst && untouched otp && clean"
    KW="$(EX wrongkey $K1 "$HF/src")"; gui $EC "$PA" "WINSCP_UITEST=connect|$OTP;go|right|/e2e-between/dst;connect|$CF|encrypt=$KW;go|right|$B;select|right|src;droptab|0;waitidle;queueprint"
    chk "...and names that cannot be decrypted are refused" "ghas 'src=failed: .*cannot be decrypted' && same otp dst $X/none && clean"
  fi

  for s in sftp jump ftp dav; do side $s; rm -rf "${HD:?}"; done; run $S3 -- "ls|/testbucket" "rm|e2e-between"; rm -rf "$DATA/kbroot/e2e-between"
  sclean; unset QT_QPA_PLATFORM WINSCP_NO_AUTOLOGIN
  fi
fi

#==============================================================================================
if want urls; then
  # parts: commandline opened system hostile registration
  GO="$W/gui.out"; SH="$W/shots"; export QT_QPA_PLATFORM=offscreen WINSCP_NO_AUTOLOGIN=1
  gui() { tmo 60 env "$@" "$APP" ${ARGS[@]+"${ARGS[@]}"} > "$GO" 2>&1; RC=$?; cp "$GO" "$OUT"; }
  ghas() { grep -aq -- "$1" "$GO"; }
  sclean() { if [ "$(uname)" = Darwin ]; then defaults delete "${DOM:?}" >/dev/null 2>&1; else rm -f "${HOME:?}/.config/${ORG:?}/WinSCP.conf"; fi; true; }
  sclean; T=""; X="${W:?}/urls"; rm -rf "$X"; mkdir -p "$X/here" "$FREESCP_LOG_DIR"; UL="$FREESCP_LOG_DIR/freescp.log"; HU="$DATA/sshhome/e2e-urls"; rm -rf "$HU"; mkdir -p "$HU/dir ñ"; echo url > "$HU/file ñ.txt"; echo in > "$HU/dir ñ/in.txt"
  settle
  # url <url> <env...> : it comes as the argument of the command line; nothing is accepted unless said so
  url() { ARGS=("$1"); shift; : > "$UL"; gui "$@" WINSCP_DIALOG_DUMP=1 WINSCP_DIALOG_SHOTS=$SH "WINSCP_UITEST=${T:-openurl;tabs;print|right;waitidle;queueprint}"; ARGS=(); }
  connected() { grep -ac ' connect(' "$UL"; }
  OKL="WINSCP_DIALOG_ACCEPT=login WINSCP_QUERY_ANSWER=Accept"; H=127.0.0.1:2223

  what() { T="openurl;siteinfo|u;siteopts|u"; url "$1" WINSCP_LOGIN_SAVE_AS=u; T=""; }
  if part commandline; then
  echo "== urls: saved sites and what to do with them, on the command line"
  cstart() { ARGS=("$@"); gui ${EXTRA[@]+"${EXTRA[@]}"} WINSCP_DIALOG_SET="synchronize.preview=0" WINSCP_DIALOG_ACCEPT=synchronize WINSCP_UITEST="startargs;tabsdone|20000;tabnames;print|right;editinfo"; ARGS=(); EXTRA=(); }
  defaults delete "$DOM" >/dev/null 2>&1; rm -rf "$HOME/.config/$ORG" 2>/dev/null; export FREESCP_KEYCHAIN=off; EXTRA=()
  CL="$W/cl"; CH="$DATA/sshhome/e2e-cl"; rm -rf "$CL" "$CH"; mkdir -p "$CL/sub" "$CH"; echo one > "$CL/1.txt"; echo two > "$CL/sub/2.txt"; echo edit > "$CH/e.txt"; chmod -R 777 "$CH"; settle
  gui WINSCP_UITEST="savesite|Work/web|127.0.0.1:2223:winscp:winscp123||||/config/e2e-cl;savesite|Work/two|127.0.0.1:2223:winscp:winscp123"
  cstart Work/web; chk "a saved site" "[ $RC -eq 0 ] && ghas 'tabnames. \*Work/web#0' && ghas 'panel right. /config/e2e-cl\$'"
  cstart Work; chk "a folder of sites: a tab each" "ghas 'tabnames. .*two.*web'"
  cstart nosuch; chk "a name that is none is said" "ghas \"no saved site 'nosuch'\""
  cstart Work/web -edit e.txt; chk "-edit: the file in the editor" "ghas '^.editor. encoding=UTF-8 eol=LF lines=2'"
  cstart Work/web -edit /config/e2e-cl/none.txt; chk "...one that is not there" "ghas 'none.txt. does not exist' && ghas '^.editor. none'"
  cstart Work/web -synchronize "$CL" /config/e2e-cl; settle; chk "-synchronize, with both directories" "cmp -s $CL/1.txt $CH/1.txt && cmp -s $CL/sub/2.txt $CH/sub/2.txt"
  cstart Work/web /Synchronize "$CL/none"; chk "...a directory that is not there: nothing is done" "ghas 'does not exist'"
  echo late > "$CL/late.txt"; EXTRA=(WINSCP_KEEP_UNTIL="late.txt" WINSCP_KEEP_MS=20000); ARGS=(Work/web -keepuptodate "$CL" /config/e2e-cl)
  gui "${EXTRA[@]}" WINSCP_DIALOG_SET="keepuptodate.initial=1" WINSCP_UITEST="startargs"; ARGS=(); EXTRA=(); settle; chk "-keepuptodate" "cmp -s $CL/late.txt $CH/late.txt"
  # -upload
  rm -rf "${CH:?}"/*; mkdir -p "$CL/d ir"; echo in > "$CL/d ir/in.txt"; echo "a b" > "$CL/a b.txt"
  ustart() { ARGS=("$@"); gui ${EXTRA[@]+"${EXTRA[@]}"} WINSCP_MESSAGE_OK=1 WINSCP_UITEST="startargs;waitidle;say;queueprint"; ARGS=(); EXTRA=(); settle; }
  EXTRA=(WINSCP_DIALOG_ACCEPT=copy); ustart Work/web -upload "$CL/a b.txt" "$CL/d ir/"; chk "-upload: files and a directory, after the dialog" "cmp -s '$CL/a b.txt' '$CH/a b.txt' && cmp -s '$CL/d ir/in.txt' '$CH/d ir/in.txt'"
  rm -rf "${CH:?}"/*; ustart Work/web -upload "$CL/a b.txt"; chk "...not without its OK" "ghas 'Transfer cancelled' && [ ! -e '$CH/a b.txt' ]"
  ustart Work/web -upload "$CL/a b.txt" "$CL/none.txt" -defaults; chk "...one that is not there: said, and nothing is uploaded" "ghas 'Nothing was uploaded' && [ ! -e '$CH/a b.txt' ]"
  ustart Work/web -upload "$CL/a b.txt" -defaults; chk "...-defaults: without the dialog" "cmp -s '$CL/a b.txt' '$CH/a b.txt'"
  echo theirs > "$CH/a b.txt"; chmod 666 "$CH/a b.txt"; EXTRA=("FREESCP_ASK=No"); ustart Work/web -upload "$CL/a b.txt" -defaults; chk "...a file that is there is asked about all the same" "ghas '^.ask. ' && [ \"\$(cat '$CH/a b.txt')\" = theirs ]"
  # -defaults: without a question only to where the command line says
  gui WINSCP_UITEST="savesite|Work/gone|127.0.0.1:2223:winscp:winscp123||||/config/e2e-cl/gone"; rm -rf "${CH:?}"/*
  ustart Work/gone -upload "$CL/a b.txt" -defaults; chk "...a site whose directory is gone: the dialog is shown after all, nothing goes elsewhere" "ghas 'Transfer cancelled' && [ ! -e '$DATA/sshhome/a b.txt' ] && [ ! -e '$CH/a b.txt' ]"
  EXTRA=(WINSCP_DIALOG_ACCEPT=login); ustart "sftp://winscp:winscp123@127.0.0.1:2223/config/e2e-cl/gone" -upload "$CL/a b.txt" -defaults; chk "...an address, the same" "[ ! -e '$DATA/sshhome/a b.txt' ] && [ ! -e '$CH/a b.txt' ]"
  EXTRA=(WINSCP_DIALOG_ACCEPT=login); ustart "sftp://winscp:winscp123@127.0.0.1:2223/config/e2e-cl/" -upload "$CL/a b.txt" -defaults; chk "...one that is there" "cmp -s '$CL/a b.txt' '$CH/a b.txt'"
  # -refresh: the window that is open
  RS="$(mktemp -d /tmp/fseru.XXXXXX)"; rm -rf "${CH:?}"/*
  env FREESCP_URL_SOCKET="$RS" WINSCP_UITEST="connect|127.0.0.1:2223:winscp:winscp123:sftp;nav|right|/config/e2e-cl;untilname|right|new.txt|15000;print|right" "$APP" > "$X/rf.out" 2>&1 & RW=$!
  until_true 20 "grep -q 'uitest. untilname' $X/rf.out"; echo n > "$CH/new.txt"; settle
  tmo 20 env FREESCP_URL_SOCKET="$RS" "$APP" nosuchsite -refresh; tmo 20 env FREESCP_URL_SOCKET="$RS" "$APP" -refresh /etc; grep -aq 'untilname. found' "$X/rf.out"; R1=$?
  tmo 20 env FREESCP_URL_SOCKET="$RS" "$APP" Work/web -refresh /config/e2e-cl; R2=$?; wait $RW; cp "$X/rf.out" "$OUT"
  chk "-refresh: the open window reads the directory again; not for another one or another site" "[ $R1$R2 = 10 ] && has 'untilname. found' && has ' new.txt'"
  # while the session works for something that only its Cancel ends
  env FREESCP_URL_SOCKET="$RS" WINSCP_MESSAGE_OK=1 WINSCP_UITEST="customadd|Forever||timeout 40 tail -f /dev/null;connect|127.0.0.1:2223:winscp:winscp123:sftp;nav|right|/config/e2e-cl;stopwindow|4000;custom|right|Forever;untilname|right|later.txt|9000" "$APP" > "$X/rf.out" 2>&1 & RW=$!
  until_true 20 "grep -q 'uitest. custom|right|Forever' $X/rf.out"; T0=$SECONDS; echo n > "$CH/later.txt"; for i in 1 2 3; do tmo 20 env FREESCP_URL_SOCKET="$RS" "$APP" -refresh; done
  wait $RW; T1=$((SECONDS-T0)); cp "$X/rf.out" "$OUT"; chk "-refresh during a command that does not end: its Cancel works, and then it is read again ($T1 s)" "[ $T1 -lt 25 ] && has '^.stopwindow. ' && has 'untilname. found'"
  tmo 20 env FREESCP_URL_SOCKET="$RS" "$APP" -refresh; chk "...and without a window: nothing, no error" "[ $? -eq 0 ]"; rm -rf "${RS:?}"
  rm -rf "${CL:?}" "${CH:?}"; defaults delete "$DOM" >/dev/null 2>&1; rm -rf "$HOME/.config/$ORG" 2>/dev/null; unset FREESCP_KEYCHAIN
  fi

  if part opened; then
  echo "== urls: what is opened"
  rm -f "$SH/login.png"; url "sftp://winscp:winscp123@$H/config/e2e-urls/"
  chk "the command line: the Login dialog with host, user and password; nothing is connected before Login is pressed" \
      "[ -s $SH/login.png ] && ghas '^.field. login.host=<127.0.0.1>' && ghas '^.field. login.user=<winscp>' && ghas '^.field. login.password=<winscp123>' && [ \$(connected) = 0 ] && ghas 'tabs. count=0'"
  url "sftp://winscp:winscp123@$H/config/e2e-urls/" $OKL; chk "Login: the session in the directory of the URL" "[ \$(connected) = 1 ] && ghas '^.panel right. /config/e2e-urls\$'"
  chk "the password is in no log" "! grep -rq winscp123 $FREESCP_LOG_DIR"
  url "sftp://winscp:winscp123@$H/config/e2e-urls/dir%20%C3%B1" $OKL; chk "a directory without the slash at the end is opened" "ghas '^.panel right. /config/e2e-urls/dir ñ\$' && ghas 'in.txt'"
  rm -f "$SH/copy.png"; T="setting|prefs/confirmTransfer|false;go|left|$X/here;openurl;print|right;waitidle;queueprint"
  url "sftp://winscp:winscp123@$H/config/e2e-urls/file%20%C3%B1.txt" $OKL
  chk "a file: its directory, the file selected, its download offered - always, also when Preferences turn that dialog off; refused: nothing" \
      "ghas '^.panel right. /config/e2e-urls\$' && ghas '^  \\* file ñ.txt' && [ -s $SH/copy.png ] && [ -z \"\$(ls $X/here)\" ] && ghas '^.queuelist. \$'"
  url "sftp://winscp:winscp123@$H/config/e2e-urls/file%20%C3%B1.txt" WINSCP_DIALOG_ACCEPT=login,copy; chk "...accepted: it is downloaded" "cmp -s '$HU/file ñ.txt' '$X/here/file ñ.txt'"
  T=""; sclean
  url "sftp://winscp:winscp123@$H/config/e2e-urls/gone.txt" $OKL;   chk "a file that is not there: said" "ghas \"'gone.txt' does not exist\" && ghas '^.panel right. /config/e2e-urls\$'"
  url "sftp://winscp:winscp123@$H/config/e2e-urls/..%2F..%2Fetc%2Fpasswd" $OKL; chk "a name with a path in it is no name of a file there" "ghas 'does not exist' && ghas '^.panel right. /config/e2e-urls\$'"
  # each protocol, as the form has it: saved as a site by the test
  while IFS='|' read -r u want; do
    what "$u"; chk "$u" "ghas '^.site. u ok=1 .* $want ' && [ \$(connected) = 0 ]"
  done << 'URLS'
sftp://h.example/|proto=0 tls=0 host=h.example:22
winscp-scp://u@h.example/|proto=1 tls=0 host=h.example:22
ftp://h.example/|proto=4 tls=0 host=h.example:21
ftps://h.example/|proto=4 tls=1 host=h.example:990
ftpes://h.example:2121/|proto=4 tls=1 host=h.example:2121
dav://h.example/|proto=2 tls=0 host=h.example:80
winscp-davs://h.example/|proto=2 tls=1 host=h.example:443
s3://KEY@h.example/bucket/|proto=3 tls=1 host=h.example:443
SFTP://h.example/|proto=0 tls=0 host=h.example:22
sftp://[::1]:2222/|proto=0 tls=0 host=::1:2222
URLS
  fi

  if part system; then
  echo "== urls: from the system, while the window is open"
  T="openurl|sftp://winscp:winscp123@$H/config/e2e-urls/;tabs;openurl|sftp://winscp@$H/;tabs;print|right"; url nothing $OKL
  chk "a URL event opens the Login dialog in the window that is there; each URL a tab of its own" "ghas '^.field. login.host=<127.0.0.1>' && ghas 'tabs. count=1' && ghas '^.panel right. /config/e2e-urls\$'"
  T="loginurl|sftp://winscp@$H/;tabs"; url nothing; chk "while the empty Login dialog is open: that one makes room" "[ \$(grep -ac '^.field. login.host' $GO) = 1 ] && ghas '^.field. login.host=<127.0.0.1>'"
  T="loginurl|sftp://winscp@$H/;tabs"; url nothing "WINSCP_DIALOG_SET=login.host=typed.example"; chk "...one in which something has been typed stays, and the URL waits" "[ \$(grep -ac '^.field. login.host' $GO) = 2 ]"
  T="openurl|file:///etc/passwd;openurl|javascript:alert(1);openurl|http://127.0.0.1/;openurl|ssh://u@h/;openurl|mailto:x@y;tabs"; url nothing $OKL
  chk "other addresses are not opened" "! ghas '^.field. login' && [ \$(grep -ac 'dialog. Login: The address cannot be opened' $GO) = 4 ] && [ \$(connected) = 0 ]"
  T="tabs;wait|300;tabs"; for a in "http://h/" "file:///etc/passwd" "--help" "user@h"; do url "$a" $OKL; ghas '^.field. login' && echo "opened: $a" >> "$X/opened"; done
  chk "nor from the command line" "[ ! -e $X/opened ]"
  # a second process hands its URL to the first one
  T=""; SD="$(mktemp -d /tmp/fscpu.XXXXXX)"; chmod 700 "$SD"
  first() { env FREESCP_URL_SOCKET="$SD" "$@" WINSCP_DIALOG_DUMP=1 WINSCP_UITEST="wait|9000;tabs" "$APP" > "$X/first.out" 2>&1 & FIRST=$!; sleep 3; }
  first A=1; T0=$SECONDS; tmo 30 env FREESCP_URL_SOCKET="$SD" WINSCP_UITEST="openurl;wait|9000" "$APP" "sftp://winscp@$H/config/" > "$X/second.out" 2>&1; T1=$((SECONDS-T0)); wait $FIRST
  chk "started again with a URL: the window that is open gets it, the second process ends" "[ $T1 -lt 7 ] && grep -aq '^.field. login.host=<127.0.0.1>' $X/first.out && ! grep -aq uitest $X/second.out"
  chk "what it listened on is gone afterwards" "[ -z \"\$(ls -A $SD)\" ]"
  chmod 755 "$SD"; first A=1; url "sftp://winscp@$H/" FREESCP_URL_SOCKET="$SD"; ls -A "$SD" > "$X/socket"; wait $FIRST
  chk "not through a directory that others can use: it opens a window of its own" "ghas '^.field. login.host=<127.0.0.1>' && [ ! -s $X/socket ] && ! grep -aq 'login.host' $X/first.out"
  chmod 700 "$SD"; SN="$SD/freescp-url-$(echo "$ORG" | tr 'A-Z' 'a-z')"
  python3 -c "import socket,sys,time; s=socket.socket(socket.AF_UNIX); s.bind(sys.argv[1]); s.listen(); time.sleep(12)" "$SN" & MUTE=$!; sleep 1
  url "sftp://winscp@$H/" FREESCP_URL_SOCKET="$SD"; kill $MUTE 2>/dev/null; wait $MUTE 2>/dev/null; chk "a window that does not answer: it opens its own" "ghas '^.field. login.host=<127.0.0.1>'"
  first A=1; python3 - "$SN" << 'PY'
import socket, sys
for data in (b"", b"\n", b"x" * 100000, b"\xff\xfe\n", b"file:///etc/passwd\n", b"sftp://h%0Ax/\n"):
    s = socket.socket(socket.AF_UNIX); s.settimeout(2)
    try: s.connect(sys.argv[1]); s.sendall(data); s.shutdown(socket.SHUT_WR); s.recv(10)
    except OSError: pass
    s.close()
PY
  wait $FIRST; FRC=$?; chk "nonsense sent there does nothing" "[ $FRC = 0 ] && grep -aq 'tabs. count=0' $X/first.out && ! grep -aq 'login.host' $X/first.out"
  rm -rf "$SD"
  fi

  if part hostile; then
  echo "== urls: hostile ones"
  i=0; for u in "sftp://u@h%0A.example/" "sftp://u%1B%5B2J@h/" "sftp://u%00@h/" "sftp://h%00.good.example/" "sftp://u@h/a%0Arm" "sftp://good%E2%80%AEmoc.live@h/" "sftp://exam%E2%80%8Bple.com/" "sftp://u@h/%FF" \
                "sftp:///etc/passwd" "sftp://@/" "sftp://-oProxyCommand=x/" "sftp://a%24%28touch%29/" "sftp://$(printf 'a%.0s' $(seq 1 400))/" "sftp://h/$(printf 'a%.0s' $(seq 1 9000))" \
                "sftp://$(printf 'u%.0s' $(seq 1 2000))@h/"; do
    i=$((i+1)); url "$u" $OKL; { [ $RC -eq 0 ] && ghas 'dialog. Login: The address cannot be opened' && ! ghas '^.field. login' && [ $(connected) = 0 ]; } || { echo "        | not refused: $(echo "$u" | cut -c1-80)"; touch "$X/let-through"; }
  done
  chk "control and invisible characters, no host, options, what a shell would run, very long ones ($i): refused before anything is shown" "[ ! -e $X/let-through ] && [ ! -e $X/pwned ]"
  PW="touch%20$(echo "$X/pwned" | sed 's,/,%2F,g')"      # a command that would leave a trace
  RAW="x-ProxyMethod=5;x-ProxyLocalCommand=$PW;x-Shell=$PW;x-SftpServer=$PW;x-PostLoginCommands=x;x-TunnelHostName=127.0.0.1;x-Tunnel=1;x-LocalDirectory=%2Fetc;x-EncryptKey=00112233445566778899aabbccddeeff0123456789abcdeffedcba9876543210;x-AgentFwd=1;x-PublicKeyFile=%2Fetc%2Fhosts;x-name=mine"
  what "sftp://winscp:winscp123;$RAW@$H/config/e2e-urls/;save"
  chk "raw settings in a URL (a proxy command, a shell, a tunnel, a key file, agent forwarding, an encryption key) are not taken" "ghas '^.siteopts. u ok=1 \$' && ghas '^.site. u .*localdir=<> .*forward=0 .*key=<> proto=0 .*proxy=0 tunnel=<>' && ghas 'login.user=<winscp>' && [ ! -e $X/pwned ]"
  T="openurl;tabs;sitesmenu"; sclean; url "sftp://winscp:winscp123;$RAW;fingerprint=ssh-ed25519-AAAA@$H/config/e2e-urls/;save" $OKL
  chk "...nor when the user logs in; \";save\" saves nothing" "ghas 'tabs. count=1' && ! grep -a ' connect(' $UL | grep -q 'proxy=\\|tunnel=\\|key=yes' && [ ! -e $X/pwned ] && ! ghas 'mine\\|sitesmenu.*127.0.0.1'"
  T=""; cp "$WINSCP_INI" "$X/ini"; rm -f "$WINSCP_INI"
  FPR="$(ssh-keyscan -p 2223 -t ed25519 127.0.0.1 2>/dev/null | ssh-keygen -lf - 2>/dev/null | awk '{print $2}' | sed 's/SHA256://;s/+/-/g;s,/,_,g')"
  url "sftp://winscp:winscp123;fingerprint=ssh-ed25519-$FPR@$H/" WINSCP_DIALOG_ACCEPT=login WINSCP_QUERY_ANSWER=Cancel
  chk "the right fingerprint in a URL does not make an unknown server known: the question comes, refused is refused" "[ -n '$FPR' ] && ghas '^.query. ' && ghas 'tabs. count=0' && ! grep -qs '@2223:127.0.0.1' $WINSCP_INI"
  cp "$X/ini" "$WINSCP_INI"
  T="savesite|Bank|$H:winscp:topsecret77;openurl;tabs"; url "sftp://winscp@$H/"
  chk "the password of a saved site for the same host and user is not filled in" "ghas '^.field. login.password=<>' && ! ghas 'field.*topsecret77'"
  T="siteopts|Bank|encryptKey=ff112233445566778899aabbccddeeff0123456789abcdeffedcba9876543210;openurl;tabs;siteopts|Bank"
  url "sftp://winscp:winscp123;x-EncryptKey=00112233445566778899aabbccddeeff0123456789abcdeffedcba9876543210@$H/config/;save" WINSCP_LOGIN_SAVE_AS=fromurl $OKL
  chk "the encryption key of a saved site for that host is neither used nor changed by a URL" "ghas 'tabs. count=1' && [ \$(grep -ac '^.siteopts. Bank ok=1 encryptKey=ff1122' $GO) = 2 ]"
  T="siteopts|fromurl"; url nothing; chk "...and what the URL opened has none" "ghas '^.siteopts. fromurl ok=1 \$'"
  T="openurl;tabs"; url "sftp://Bank/"; chk "the name of a saved site in a URL is a host name, not that site" "ghas '^.field. login.host=<\\(B\\|b\\)ank>' && ghas '^.field. login.password=<>' && ghas 'login.user=<>'"
  T="openurl|sftp://one@h1/;openurl|sftp://two@h2/;openurl|sftp://three@h3/;tabs"; url nothing; chk "many of them: one dialog after the other, nothing is connected" "[ \$(grep -ac '^.field. login.host' $GO) = 3 ] && [ \$(connected) = 0 ]"
  T=""; sclean
  fi

  if part registration; then
  echo "== urls: registration"
  ROOT="$(cd "$(dirname "$0")/../.." && pwd)"
  { for s in $(grep -o 'r = { "[^}]*' "$ROOT/native/ui-qt/urllogic.h" | grep -o '"[a-z0-9]*"' | tr -d '"'); do echo $s; echo winscp-$s; done; echo winscp-http; echo winscp-https; } | sort > "$X/schemes"
  sed -n '/CFBundleURLSchemes/,/<\/array>/s/.*<string>\(.*\)<\/string>.*/\1/p' "$ROOT/native/ui-qt/Info.plist.in" | sort > "$X/plist"
  sed -n 's/^MimeType=//p' "$ROOT/native/scripts/package-linux.sh" | tr ';' '\n' | sed -n 's,x-scheme-handler/,,p' | sort > "$X/desktop"
  chk "the bundle's Info.plist and the AppImage's .desktop file name the same protocols; it is started with the URL" "cmp $X/schemes $X/plist && cmp $X/schemes $X/desktop && [ \$(wc -l < $X/schemes) = 18 ] && grep -q '^Exec=winscp-qt %u' $ROOT/native/scripts/package-linux.sh"
  if [ "$(uname)" = Darwin ]; then
    PL="$(dirname "$APP")/../Info.plist"; [ -f "$PL" ] || PL="$BUILD/ui-qt/winscp-qt.app/Contents/Info.plist"
    chk "the application's Info.plist is valid; other applications go first" "plutil -lint -s '$PL' && plutil -p '$PL' | grep -q '\"LSHandlerRank\" => \"Alternate\"' && plutil -p '$PL' | grep -q '\"winscp-sftp\"'"
    gui WINSCP_DIALOG_SHOTS=$SH WINSCP_DIALOG_SET="preferences.urlDefault=1" WINSCP_UITEST="prefs"; chk "Preferences > Integration: asks before it makes FreeSCP the default" "ghas 'dialog. Confirm: Do you want FreeSCP to open all URL' && ghas 'urlhandler. default for sftp,'"
    gui WINSCP_UITEST="prefs"; chk "...and does nothing by itself" "! ghas urlhandler"
  else
    mkdir -p "$X/xdg/applications" "$X/bin"; printf '#!/bin/sh\necho "$@" >> "%s"\n' "$X/xdg-mime.log" > "$X/bin/xdg-mime"; chmod +x "$X/bin/xdg-mime"; DF="$X/xdg/applications/freescp-url-handler.desktop"
    gui XDG_DATA_HOME="$X/xdg" PATH="$X/bin:$PATH" WINSCP_UITEST="prefs"; chk "nothing is registered by itself" "[ ! -e $DF ] && [ ! -e $X/xdg-mime.log ]"
    gui XDG_DATA_HOME="$X/xdg" PATH="$X/bin:$PATH" APPIMAGE="$X/My App\$1.AppImage" WINSCP_DIALOG_SET="preferences.urlRegister=1" WINSCP_UITEST="prefs"
    chk "Register: a .desktop file for the AppImage, no default" "ghas 'Do you want to register FreeSCP' && grep -qF 'Exec=\"$X/My App\\\\\$1.AppImage\" %u' $DF && grep -q '^MimeType=x-scheme-handler/sftp;' $DF && [ ! -e $X/xdg-mime.log ]"
    if command -v desktop-file-validate >/dev/null; then chk "it is valid" "desktop-file-validate $DF"; fi
    gui XDG_DATA_HOME="$X/xdg" PATH="$X/bin:$PATH" WINSCP_DIALOG_SET="preferences.urlDefault=1" WINSCP_UITEST="prefs"; chk "Make default" "grep -q '^default freescp-url-handler.desktop x-scheme-handler/sftp ' $X/xdg-mime.log"
    gui XDG_DATA_HOME="$X/xdg" PATH="$X/bin:$PATH" WINSCP_DIALOG_SET="preferences.urlUnregister=1" WINSCP_UITEST="prefs"; chk "Unregister" "[ ! -e $DF ]"
  fi
  rm -rf "$HU"; sclean; unset QT_QPA_PLATFORM WINSCP_NO_AUTOLOGIN
  fi
fi

if want kerberos; then
  # parts: login webdav without kdc delegation key through application
  KR="$DATA/krb"; X="$W/krb"; mkdir -p "$X"; GO="$W/gui.out"
  [ -f "$KR/ready" ] || bad "the Kerberos server is not running (servers.sh krb <data-dir>)"
  export KRB5_CONFIG="$KR/krb5.conf"; KL="$X/session.log"
  # tk <ticket> : the ticket cache for what comes next, a copy (the library adds the servers' tickets to it)
  tk() { rm -f "$X/cc"; [ "$1" = none ] || { cp "$KR/$1" "$X/cc"; chmod 600 "$X/cc"; }; export KRB5CCNAME="FILE:$X/cc"; }
  # krun <port> <options ...> : as alice, with a session log of its own
  krun() { local port="$1"; shift; rm -f "$KL"; run user=alice port=$port log="$KL" "$@"; }
  klog() { grep -aq -- "$1" "$KL"; }
  hk() { export WINSCP_INI="$X/hk-$1.ini"; }
  hk all; ASK="answers=alicepw"; tk good; head -c 300000 /dev/urandom > "$X/up.bin"

  if part webdav; then
  echo "== kerberos: WebDAV (Negotiate)"
  kdav() { local port="$1"; shift; rm -f "$KL"; run user=alice port=$port proto=dav tls=1 log="$KL" loglevel=2 "$@"; }
  tk good; freshdl; kdav 2267 answers=none -- "ls|/dav" "put|$X/up.bin|/dav" "get|/dav/up.bin|$W/dl" "ls|/dav" "rm|up.bin"
  chk "with a ticket: no password is asked for, also for what comes after the login" "[ $RC -eq 0 ] && ! has PROMPT && has whoami.txt && cmp -s $X/up.bin $W/dl/up.bin && klog 'Accepted Negotiate challenge'"
  chk "the ticket is not in the log, even the most detailed one" "! grep -aq 'YII' $KL"
  kdav 2267 pass=wrong answers=alicepw x.gssapiAuth=0 -- "ls|/dav"; chk "switched off for the site: the password" "[ $RC -eq 0 ] && has PROMPT && ! klog 'Accepted Negotiate challenge'"
  kdav 2268 $ASK -- "ls|/dav"; chk "a server that refuses the ticket: on with the password" "[ $RC -eq 0 ] && has PROMPT && has whoami.txt"
  until_true 60 '[ $(($(date +%s) - $(mt "$KR/expired"))) -ge 45 ]'          # (it lasts 2 s, and is taken for 30 more)
  for t in none expired other; do tk $t; kdav 2267 $ASK -- "ls|/dav"; chk "ticket: $t - the password" "[ $RC -eq 0 ] && has PROMPT && has whoami.txt"; done
  tk good; FREESCP_GSSAPI=off kdav 2267 $ASK -- "ls|/dav"; chk "no Kerberos on this computer: the password" "[ $RC -eq 0 ] && has PROMPT"
  fi

  if part login; then
  echo "== kerberos: login with a ticket"
  tk good
  for pr in sftp scp; do
    krun 2261 $ASK proto=$pr -- ls
    chk "$pr: with a ticket: no password is asked for" "[ $RC -eq 0 ] && ! has PROMPT && klog 'Trying gssapi-with-mic' && klog 'Access granted'"
  done
  freshdl; krun 2261 $ASK -- mkdir\|k$$ "put|$X/up.bin|/home/alice/k$$" "parallel|$X/up.bin|/home/alice" "qput|$X/up.bin|/tmp" "ls|/home/alice/k$$" "qget|up.bin|$W/dl" "qwait|30" qlist drop reconnect "ls|/home/alice/k$$" 'rm|up.bin' "ls|/home/alice" "rm|k$$"
  chk "transfers, a parallel connection, the queue's and a reconnect log in with it, too" \
      "[ $RC -eq 0 ] && ! has PROMPT && has 'RECONNECT ok=1' && [ \$(grep -c '^Q .* done' $OUT) = 2 ] && cmp -s $X/up.bin $W/dl/up.bin"
  krun 2261 pass=wrong $ASK -- ls;            chk "the ticket is used before a stored password" "[ $RC -eq 0 ] && ! has PROMPT && ! klog 'Password authentication failed'"
  krun 2261 $ASK x.gssapiAuth=0 -- ls;        chk "switched off for the site: the ticket is not used, the password is asked for" "[ $RC -eq 0 ] && has PROMPT && ! klog 'Trying gssapi' && ! klog 'Using GSSAPI'"
  fi

  if part without; then
  echo "== kerberos: without a usable ticket everything is as ever"
  # asked <label> <port> <what the log says> [options]
  asked() { local label="$1" port="$2" says="$3"; shift 3; krun $port $ASK "$@" -- ls; chk "$label: the password is asked for once and is accepted" "[ $RC -eq 0 ] && [ \$(grep -c PROMPT $OUT) = 1 ] && klog '$says'"; }
  tk none;    asked "no ticket" 2261 "failed to get credentials"
  chk "  ... no ticket cache has been created" "[ ! -e $X/cc ]"
  while [ $(( $(date +%s) - $(python3 -c 'import os,sys; print(int(os.stat(sys.argv[1]).st_mtime))' "$KR/expired") )) -lt 45 ]; do sleep 2; done       # see clockskew in krb5.conf
  tk expired; asked "an expired ticket" 2261 "GSSAPI authentication .*fail"
  tk other;   asked "a ticket of another realm" 2261 "GSSAPI authentication initialisation failed"
  tk good;    asked "the server's clock is an hour ahead" 2262 "GSSAPI authentication failed"
              asked "the server has the key of another host" 2265 "GSSAPI authentication failed"
              asked "a server without GSSAPI" 2263 "Server offered these authentication methods: publickey,password"
  chk "  ... GSSAPI is not even tried there" "! klog 'Trying gssapi'"
  rm -f "$KL"; run user=bob port=2261 log="$KL" answers=bobpw -- ls
  chk "the ticket's user may not log in as this one: the password is asked for" "[ $RC -eq 0 ] && [ \$(grep -c PROMPT $OUT) = 1 ] && klog 'Trying gssapi-with-mic'"
  FREESCP_GSSAPI=off asked "no GSSAPI library on the system" 2261 "Access granted"
  chk "  ... and not a word about it" "! klog 'Trying gssapi' && ! klog 'Using GSSAPI'"
  krun 2261 $ASK x.gssapiKex=1 -- ls "sleep|3" drop reconnect ls & BG=$!; sleep 2; rm -f "$X/cc"; wait $BG; RC=$?
  chk "the ticket is gone when the session reconnects: the password is asked for" "grep -q 'RECONNECT ok=1' $OUT && [ \$(grep -c PROMPT $OUT) = 1 ]"
  fi

  if part kdc; then
  echo "== kerberos: a KDC that does not answer (a notebook away from the company's network)"
  python3 - > "$X/hole" <<'PY' &
import socket, time
while True:                 # (the number has to be free for both)
    u = socket.socket(socket.AF_INET, socket.SOCK_DGRAM); u.bind(("127.0.0.1", 0)); p = u.getsockname()[1]
    t = socket.socket()
    try: t.bind(("127.0.0.1", p)); break
    except OSError: u.close(); t.close()
t.listen(50); print(p, flush=True); time.sleep(120)
PY
  HOLE=$!; trap 'kill $HOLE 2>/dev/null' EXIT
  until_true 20 '[ -s "$X/hole" ]' || bad "the KDC that does not answer was not started"
  sed "s/127.0.0.1:10088/127.0.0.1:$(cat "$X/hole")/" "$KR/krb5.conf" > "$X/krb5.conf"; export KRB5_CONFIG="$X/krb5.conf"
  tk none; T0=$(date +%s); krun 2261 $ASK x.gssapiKex=1 -- ls; T=$(( $(date +%s) - T0 ))
  chk "no ticket: nobody waits for it (${T} s)" "[ $RC -eq 0 ] && has PROMPT && [ $T -lt 5 ]"
  tk good; T0=$(date +%s); krun 2261 pass=alicepw -- ls "parallel|$X/up.bin|/tmp" drop reconnect ls; T=$(( $(date +%s) - T0 ))
  chk "a ticket: given up once, after 15 s, not for every connection (${T} s); the password logs in" "[ $RC -eq 0 ] && has 'RECONNECT ok=1' && [ $T -ge 14 ] && [ $T -lt 28 ] && klog 'Kerberos server (KDC) does not answer'"
  { kill $HOLE; wait $HOLE; } 2>/dev/null; trap - EXIT; export KRB5_CONFIG="$KR/krb5.conf"
  fi

  if part delegation; then
  echo "== kerberos: delegation"
  tk good
  for k in 0 1; do
    krun 2261 x.gssapiKex=$k -- 'cc|klist 2>&1; echo CACHE=$KRB5CCNAME';                      chk "key exchange $k: off by default, the server gets no ticket" "[ $RC -eq 0 ] && has 'CACHE=\$' && ! has krbtgt"
    krun 2261 x.gssapiKex=$k x.gssapiDelegate=1 -- 'cc|klist 2>&1; echo CACHE=$KRB5CCNAME';   chk "key exchange $k: allowed, the server has the ticket" "[ $RC -eq 0 ] && has 'CACHE=FILE:' && has 'krbtgt/E2E.TEST' && klog 'Forwarding: Yes'"
  done
  fi

  if part key; then
  echo "== kerberos: key exchange, and the server's host key"
  hk new; rm -f "$WINSCP_INI"
  krun 2261 $ASK x.gssapiKex=1 -- ls info
  chk "an unknown server that Kerberos vouches for: no question, no password; its key is known for the session" \
      "[ $RC -eq 0 ] && ! has PROMPT && ! has CONFIRM && klog 'GSSAPI Key Exchange complete' && klog 'Trying gssapi-keyex' && has 'fingerprint (SHA-256) = ssh-ed25519'"
  krun 2261 -- ls;                         chk "  ... it is not remembered as if the user had confirmed it" "has 'CONFIRM Continue connecting to an unknown server'"
  head -c 3000000 /dev/urandom > "$X/big.bin"
  krun 2261 x.gssapiKex=1 x.rekeyData=1M -- "put|$X/big.bin|/tmp" ls
  chk "re-exchanged during a transfer, by Kerberos again" "[ $RC -eq 0 ] && [ \$(grep -c 'Initiating key re-exchange (too much data' $KL) -ge 1 ] && [ \$(grep -c 'Doing GSSAPI' $KL) -ge 2 ]"
  ( sleep 3; rm -f "$X/cc" ) & BG=$!
  krun 2261 x.gssapiKex=1 x.rekeyData=1M -- ls "sleep|5" "put|$X/big.bin|/tmp" ls; wait $BG
  chk "  ... and without a ticket any more, with the host key of the beginning" "[ $RC -eq 0 ] && [ \$(grep -c 'Initiating key re-exchange (too much data' $KL) -ge 1 ] && [ \$(grep -c 'Doing GSSAPI' $KL) = 1 ]"
  hk plain; rm -f "$WINSCP_INI"; tk none
  WINSCP_QUERY_ANSWER=Cancel krun 2261 $ASK x.gssapiKex=1 -- ls;  chk "no ticket: the unknown host key is asked about as ever" "[ $RC -ne 0 ] && has 'CONFIRM Continue connecting to an unknown server' && ! klog 'Doing GSSAPI'"
  tk good
  krun 2266 $ASK x.gssapiKex=1 -- ls;      chk "a server without this key exchange: another one, with the question; the ticket logs in" "[ $RC -eq 0 ] && ! has PROMPT && has CONFIRM && ! klog 'Doing GSSAPI' && klog 'Trying gssapi-with-mic'"
  for p in 2262 2265; do krun $p $ASK x.gssapiKex=1 -- ls; chk "port $p, the ticket is worth nothing: no connection (WinSCP: the same)" "[ $RC -eq 1 ] && ! has PROMPT && ! klog 'Access granted'"; done
  if fwdstart; then
    for k in 0 1; do
      hk "changed$k"; rm -f "$WINSCP_INI"; fwd 127.0.0.1:2261; krun $FWP -- ls; K0="$(grep "@$FWP:" "$WINSCP_INI")"
      fwd 127.0.0.1:2264; krun $FWP $ASK x.gssapiKex=$k -- "ls|/tmp"
      chk "key exchange $k: another host key than the one known: the security breach warning, refused by default" \
          "[ $RC -ne 0 ] && [ -n \"$K0\" ] && has 'CONFIRM CHANGED' && has '-> Cancel' && ! has CONNECTED && [ \"\$(grep '@$FWP:' $WINSCP_INI)\" = \"$K0\" ]"
      WINSCP_QUERY_ANSWER="Connect Once" krun $FWP $ASK x.gssapiKex=$k -- ls
      chk "  ... Connect Once: connected, the known key stays" "[ $RC -eq 0 ] && has 'CONFIRM CHANGED' && [ \"\$(grep '@$FWP:' $WINSCP_INI)\" = \"$K0\" ]"
      WINSCP_QUERY_ANSWER=Update krun $FWP x.gssapiKex=$k -- ls; krun $FWP x.gssapiKex=$k -- ls
      chk "  ... Update: accepted from then on" "[ $RC -eq 0 ] && ! has CONFIRM"
    done
    hk pin; rm -f "$WINSCP_INI"; fwd 127.0.0.1:2261
    ( sleep 4; fwd 127.0.0.1:2264 ) & BG=$!
    krun $FWP x.gssapiKex=1 -- ls "parallel|$X/up.bin|/tmp" "sleep|6" "parallel|$X/up.bin|/tmp" drop reconnect; wait $BG
    chk "a server not known before: the later connections of the session have to show the same key" \
        "has 'OK   parallel' && has 'FAIL parallel' && ! has 'RECONNECT ok=1' && has 'does not match'"
    fwdstop
  else bad "the test forwarder does not run"; fi
  fi

  if part through; then
  echo "== kerberos: through a tunnel"
  hk tunnel; rm -f "$WINSCP_INI"; TN="tunnel=127.0.0.1:2261:alice:"
  for k in 0 1; do
    krun 2261 host=freescp-e2e-krb $TN $ASK x.gssapiKex=$k -- ls "parallel|$X/up.bin|/tmp"
    chk "key exchange $k: the ticket logs in to the jump host and to the server" "[ $RC -eq 0 ] && ! has PROMPT && klog 'Tunnel. Access granted' && has 'OK   parallel'"
    krun 2265 host=elsewhere $TN $ASK x.gssapiKex=$k -- ls
    chk "  ... the server has to prove to be the one asked for, not 127.0.0.1" "[ $RC -eq 0 ] && ! has PROMPT && [ $k = 0 -o \$(grep -c 'GSSAPI Key Exchange complete' $KL) = 2 ]"
  done
  rm -f "$KL"; run host=freescp-e2e-sshd port=2222 user=winscp pass=winscp123 $TN -- ls; chk "a jump host with the ticket, a server with a password" "[ $RC -eq 0 ]"
  rm -f "$KL"; run host=freescp-e2e-dav port=80 user=winscp pass=winscp123 proto=dav $TN -- ls; chk "  ... and a WebDAV server" "[ $RC -eq 0 ]"
  fi

  if part application; then
  echo "== kerberos: the application (offscreen)"
  export QT_QPA_PLATFORM=offscreen WINSCP_NO_AUTOLOGIN=1; hk gui; rm -f "$WINSCP_INI"; SH="$W/shots"
  gui() { tmo 120 env "$@" "$APP" > "$GO" 2>&1; RC=$?; cp "$GO" "$OUT"; }
  ghas() { grep -aq -- "$1" "$GO"; }
  defaults delete "$DOM" >/dev/null 2>&1; rm -rf "$HOME/.config/$ORG" 2>/dev/null
  advset() { gui WINSCP_LOGIN_SELECT_SITE="$2" WINSCP_LOGIN_OPEN_ADVANCED=1 WINSCP_DIALOG_DUMP=1 WINSCP_DIALOG_SET="$3" WINSCP_DIALOG_ACCEPT=advanced WINSCP_LOGIN_SAVE_AS="$1" WINSCP_UITEST="login;siteopts|$1"; }
  gui WINSCP_UITEST="savesite|k0|127.0.0.1:2261:alice:;savesite|kf|127.0.0.1:21:u:p||||||ftp;connectsite|k0;print|right;terminal"
  chk "a site without a password connects with the ticket, without a question" "ghas '^\[panel right\] /home/alice' && ! ghas authprompt"
  TS="$(sed -n 's/^\[terminal\] //p' "$GO")"
  chk "Open Terminal logs in with it, too" "[ -f '$TS' ] && grep -q '^ssh -o GSSAPIAuthentication=yes -p 2261 ' '$TS'"; rm -f "$TS"
  advset k1 k0 "advanced.gssapiKex=0"
  chk "Advanced: as WinSCP's defaults: attempted, no delegation, no key exchange" \
      "ghas 'advanced.gssapiAuth=<1>\$' && ghas 'advanced.gssapiDelegate=<0>\$' && ghas 'advanced.gssapiKex=<0>\$' && ghas '^\[siteopts\] k1 ok=1 \$'"
  advset k2 k0 "advanced.gssapiDelegate=1;advanced.gssapiKex=1"
  chk "  ... changed and stored with the site" "ghas '^\[siteopts\] k2 ok=1 gssapiDelegate=true gssapiKex=true\$'"
  advset k3 k0 "advanced.gssapiAuth=0"
  chk "  ... without authentication there is nothing to delegate" "ghas 'advanced.gssapiDelegate=<0> disabled\$' && ghas '^\[siteopts\] k3 ok=1 gssapiAuth=false\$'"
  { printf '[Sessions\\w1]\r\nHostName=h\r\nUserName=u\r\nAuthGSSAPI=0\r\nAuthGSSAPIKEX=1\r\nGSSAPIFwdTGT=1\r\n[Sessions\\w2]\r\nHostName=h\r\nUserName=u\r\n'; } > "$X/WinSCP.ini"
  gui WINSCP_DIALOG_ACCEPT=importsites WINSCP_DIALOG_SET="importsites.importSource=WinSCP INI file;importsites.importFile=$X/WinSCP.ini" WINSCP_LOGIN_ACTIONS="import" WINSCP_UITEST="login;siteopts|w1;siteopts|w2"
  chk "imported from WinSCP.ini" "ghas 'w1 ok=1 .*gssapiAuth=false gssapiDelegate=true gssapiKex=true' && ghas '\] w2 ok=1' && ! ghas '\] w2 .*gssapi'"
  mkdir -p "$X/putty"; printf 'HostName=h\nProtocol=ssh\nPortNumber=22\nAuthGSSAPI=0\nGssapiFwd=1\nAuthGSSAPIKEX=1\n' > "$X/putty/p1"
  gui WINSCP_DIALOG_ACCEPT=importsites WINSCP_DIALOG_SET="importsites.importSource=PuTTY;importsites.importFile=$X/putty" WINSCP_LOGIN_ACTIONS="import" WINSCP_UITEST="login;siteopts|p1"
  chk "  ... and from PuTTY" "ghas 'p1 ok=1 gssapiAuth=false gssapiDelegate=true gssapiKex=true'"
  { defaults read "$DOM"; cat "$HOME/.config/$ORG"/*.conf "$X"/*.ini "$X"/*.log "$FREESCP_LOG_DIR"/*; } > "$X/written" 2>/dev/null
  chk "no ticket and no password in the settings and the logs" "[ -s $X/written ] && ! grep -aq -e krbtgt -e alicepw $X/written"
  unset QT_QPA_PLATFORM WINSCP_NO_AUTOLOGIN KRB5_CONFIG
  export KRB5CCNAME="FILE:$W/no-tickets" WINSCP_INI="$W/engine.ini"
  fi
fi


#==============================================================================================
if want language; then
  echo "== language: the interface in Spanish and German; whole operations, to show that nothing decides by an English text"
  GO="$W/gui.out"; SH="$W/shots"; X="$W/lang"; rm -rf "$X"; mkdir -p "$X"
  export QT_QPA_PLATFORM=offscreen WINSCP_NO_AUTOLOGIN=1
  AC="WINSCP_AUTOCONNECT=127.0.0.1:2223:winscp:winscp123:sftp"
  gui() { tmo 120 env "$@" "$APP" > "$GO" 2>&1; RC=$?; cp "$GO" "$OUT"; }
  es()  { gui FREESCP_LANG=ES "$@"; }
  ghas() { grep -aqF -- "$1" "$GO"; }
  defaults delete "$DOM" >/dev/null 2>&1; rm -rf "$HOME/.config/$ORG" 2>/dev/null; rm -f "$WINSCP_INI"
  H="$DATA/sshhome/e2e-lang"; L="$X/l"; N="nav|left|$L;nav|right|/config/e2e-lang"
  fresh() { rm -rf "$H" "$L"; mkdir -p "$H" "$L"; }

  #--- which language
  gui FREESCP_TEST_LOCALES=es-ES WINSCP_UITEST="menu|Files"
  chk "a scripted run is in English whatever the system says" "ghas '[menu Files] New(File, Directory, Link), -Open'"
  gui FREESCP_LANG=setting FREESCP_TEST_LOCALES=es-ES,en WINSCP_UITEST="menu|Files"; chk "automatic: the system's" "ghas '[menu Files] Nuevo(Archivo, Directorio, Enlace), -Abrir'"
  gui FREESCP_LANG=setting FREESCP_TEST_LOCALES=eu,es WINSCP_UITEST="menu|Files"; chk "  ... the next one if there is none for the first" "ghas '] Nuevo('"
  gui FREESCP_LANG=setting FREESCP_TEST_LOCALES=eu WINSCP_UITEST="menu|Files"; chk "  ... English if there is none at all" "ghas '] New('"
  gui FREESCP_LANG=setting FREESCP_TEST_LOCALES=en WINSCP_PREFS_TAB=15 WINSCP_DIALOG_SHOTS=$SH WINSCP_DIALOG_ACCEPT=preferences WINSCP_DIALOG_SET="preferences.language=8" WINSCP_UITEST="prefs;menu|Files"
  chk "Preferences > Environment > Languages: another one, not at once" "ghas '] New(' && [ -s $SH/preferences.png ]"
  gui FREESCP_LANG=setting FREESCP_TEST_LOCALES=en WINSCP_UITEST="menu|Files"; chk "  ... but from the next start on" "ghas '] Nuevo('"
  gui FREESCP_LANG=setting FREESCP_TEST_LOCALES=en WINSCP_DIALOG_SET="preferences.language=1" WINSCP_UITEST="prefs"
  gui FREESCP_LANG=setting FREESCP_TEST_LOCALES=en WINSCP_UITEST="menu|Files"; chk "  ... Cancel changes nothing" "ghas '] Nuevo('"
  gui FREESCP_LANG=setting FREESCP_TEST_LOCALES=es WINSCP_DIALOG_ACCEPT=preferences WINSCP_DIALOG_SET="preferences.language=1" WINSCP_UITEST="prefs"
  gui FREESCP_LANG=setting FREESCP_TEST_LOCALES=es WINSCP_UITEST="menu|Files"; chk "  ... English on a Spanish system" "ghas '] New('"
  gui FREESCP_LANG=setting FREESCP_TEST_LOCALES=es WINSCP_DIALOG_ACCEPT=preferences WINSCP_DIALOG_SET="preferences.language=0" WINSCP_UITEST="prefs"
  gui FREESCP_LANG=setting FREESCP_TEST_LOCALES=es WINSCP_UITEST="menu|Files"; chk "  ... and automatic again" "ghas '] Nuevo('"

  #--- what is seen
  fresh; echo a > "$H/a.txt"
  for l in ES CA DE FR; do
    gui FREESCP_LANG=$l $AC WINSCP_UITEST="$N;clashes;resize|1280|760;wait|50;cutoff;resize|0|0;wait|50;cutoff"
    chk "$l: no letter twice in the menus, no key twice, nothing cut off in the window at both sizes" "ghas '[clashes] keys=<>' && ghas '[clashes] mnemonics=<>' && [ \$(grep -acF '[cutoff] window <>' $GO) = 2 ]"
    for size in "" min; do
      gui FREESCP_LANG=$l WINSCP_DIALOG_SIZE=$size WINSCP_LOGIN_OPEN_ADVANCED=1 WINSCP_UITEST="prefs;login;xfersettings;selectdialog|left;editoradd;master|dialog"
      chk "$l${size:+, as small as they go}: every page of Preferences and Advanced, and other dialogs: the same" \
          "[ \$(grep -ac '^.mnemonics' $GO) = 7 ] && [ \$(grep -acF ' twice=<>' $GO) = 7 ] && [ \$(grep -ac '^.cutoff. .* <>' $GO) = 7 ]"
    done
  done
  es WINSCP_UITEST="menu|Commands;menu|Help;menu|Files|Properties"
  chk "menus: the entries, and what they do" "ghas 'Comparar directorios, Sincronizar, -Mantener actualizado el directorio remoto' && ghas 'Comprobar actualizaciones, Acerca de FreeSCP'"
  es WINSCP_DIALOG_SHOTS=$SH WINSCP_DIALOG_DUMP=1 WINSCP_UITEST="login"; chk "a dialog's drop-downs" "ghas '[field] login.' && ghas 'items=<Sin cifrado'"
  es WINSCP_DIALOG_SET="preferences.search=reconect" WINSCP_UITEST="prefs"; chk "the search box of Preferences finds the texts as they are read" "ghas '[search] <reconect> pages=<Transferencias,Reconexión>'"
  gui FREESCP_LANG=DE WINSCP_UITEST="menu|Files;menu|Options"
  chk "German, which has not everything: WinSCP's texts in German, the rest in English" "ghas 'Umbenennen' && ghas 'Open Diagnostics Log File'"

  #--- whole operations in Spanish
  rm -f "$WINSCP_INI"
  es $AC WINSCP_QUERY_ANSWER=Cancel WINSCP_UITEST="mainstatus"
  chk "an unknown host key: the question in Spanish, Cancel does not connect" "ghas '[query] ¿Desea realmente continuar con la conexión a un servidor desconocido' && ghas '[Aceptar|Conectar esta vez|Cancelar] -> Cancelar' && ghas '[icon] 2' && ghas \"protocol='' \""
  es $AC WINSCP_QUERY_ANSWER="Connect Once" WINSCP_UITEST="mainstatus"; es $AC WINSCP_QUERY_ANSWER=Accept WINSCP_UITEST="mainstatus"
  chk "  ... Connect Once did not remember it; Accept connects" "ghas '-> Aceptar' && ghas \"protocol='SFTP-3'\""
  es $AC WINSCP_UITEST="mainstatus"; chk "  ... and it is known from now on" "! ghas '[query]' && ghas \"protocol='SFTP-3'\""
  sed 's/=.*/=0x1,0x2/' "$WINSCP_INI" > /dev/null    # (what a changed key looks like is tested in hostkey)
  es WINSCP_AUTOCONNECT=127.0.0.1:2223:winscp:wrong:sftp WINSCP_UITEST="mainstatus"
  chk "a wrong password: the engine's message in Spanish, not connected" "ghas 'Autenticación fallida' && ghas \"protocol='' \""
  es WINSCP_AUTOCONNECT=127.0.0.1:9:u:p:sftp WINSCP_UITEST="mainstatus"; chk "a server that is not there" "ghas 'conexión a «127.0.0.1» rechazada'"

  fresh; echo new > "$L/a.txt"; echo keep > "$H/a.txt"; echo b > "$L/b.txt"
  es $AC "FREESCP_ASK=No" WINSCP_UITEST="$N;select|left|*;xfer|left;waitidle;queuetext"
  chk "upload with a question, No: the existing file is kept, the other one arrives" "ghas '¿Sobrescribir el archivo remoto «a.txt»?' && ghas '[Sí|Sí a todo|' && [ \"\$(cat $H/a.txt)\" = keep ] && cmp -s $L/b.txt $H/b.txt && [ \"\$(cat $L/a.txt)\" = new ]"
  chk "the queue: title, columns, operation, state" "ghas '[queuetext] <Cola> Operación,Origen,Destino,Transferido,Tiempo,Velocidad,Progreso | ' && ghas 'Subir/Omitido: se ha conservado el archivo existente' && ghas 'Subir/Completado'"
  es $AC "FREESCP_ASK=New name=c.txt" WINSCP_UITEST="$N;select|left|a.txt;xfer|left;waitidle"
  chk "  ... New name (which knows the file's name from the message)" "cmp -s $L/a.txt $H/c.txt && [ \"\$(cat $H/a.txt)\" = keep ]"
  es $AC "FREESCP_ASK=New name=a.txt" WINSCP_UITEST="$N;select|left|a.txt;xfer|left;waitidle"
  chk "  ... not the one that is taken" "ghas 'the name a.txt is taken' && [ \"\$(cat $H/a.txt)\" = keep ]"
  es $AC "FREESCP_ASK=Append" WINSCP_UITEST="$N;select|left|a.txt;xfer|left;waitidle"
  chk "  ... Append" "[ \"\$(cat $H/a.txt)\" = \"\$(printf 'keep\nnew')\" ]"
  es $AC "FREESCP_ASK=Yes" WINSCP_UITEST="$N;select|left|a.txt;xfer|left;waitidle"; chk "  ... Yes" "cmp -s $L/a.txt $H/a.txt"
  fresh; echo 1 > "$H/r.txt"; echo mine > "$L/r.txt"
  es $AC "FREESCP_ASK=Yes" WINSCP_UITEST="$N;select|right|r.txt;xfer|right;waitidle"; chk "download over an existing file" "ghas '¿Sobrescribir el archivo local «r.txt»?' && [ \"\$(cat $L/r.txt)\" = 1 ] && [ -f $H/r.txt ]"
  # names that look like texts and placeholders
  fresh; for f in "%1 %2.txt" "Upload" "Cancel" "a & b.txt"; do echo "$f" > "$L/$f"; done
  es $AC WINSCP_UITEST="$N;select|left|*;xfer|left;waitidle;queuetext;print|right;select|right|%1*;delete|right|ask"
  chk "files called '%1 %2.txt', 'Upload', 'Cancel': shown and transferred as they are" "diff -r $L $H && ghas '  Upload' && ghas '  Cancel' && ghas '¿Desea realmente eliminar el archivo «%1 %2.txt»?'"
  es $AC WINSCP_UITEST="$N;select|right|Upload;delete|right;say;print|right"
  chk "deleting: that one and no other, on the server only" "[ ! -e $H/Upload ] && [ -f $H/Cancel ] && [ \$(ls $L | wc -l) = 4 ] && ghas '[say] Eliminados 1/1 elemento(s)'"
  mkdir -p "$H/locked"; chmod 555 "$H/locked"; es $AC WINSCP_UITEST="$N;nav|right|/config/e2e-lang/locked;select|left|Cancel;xfer|left;waitidle;queuetext"; chmod 755 "$H/locked"
  chk "an upload that fails: the state is an error, not completed" "ghas 'Subir/Error: ' && [ ! -e $H/locked/Cancel ] && [ -f $L/Cancel ]"
  es $AC WINSCP_QUERY_ANSWER=Reconnect WINSCP_UITEST="endurance|5000|200|60000|0;$N;dropsession;nav|right|/config/e2e-lang/locked;wait|600;nav|right|/config/e2e-lang/locked;print|right;mainstatus"
  chk "a lost connection is made again" "ghas 'Se ha perdido la conexión con el servidor' && ghas '[icon] 3' && ghas '[panel right] /config/e2e-lang/locked' && ghas \"protocol='SFTP-3'\""

  #--- settings: what is stored does not depend on the language
  es WINSCP_UITEST="savesite|s1|127.0.0.1:2223:winscp:winscp123"
  es WINSCP_LOGIN_SELECT_SITE=s1 WINSCP_LOGIN_OPEN_ADVANCED=1 WINSCP_DIALOG_SET="advanced.compression=1" WINSCP_DIALOG_ACCEPT=advanced WINSCP_LOGIN_SAVE_AS=s2 WINSCP_UITEST="login;siteopts|s2"
  chk "Advanced in Spanish: 'Predeterminado' and 'Autodetectar' are no commands" "ghas '[siteopts] s2 ok=1 compression=true' && ! grep -aq 'siteopts. s2.*\(Predeterminado\|Autodetectar\)' $GO"
  gui WINSCP_AUTOCONNECT_SITE=s2 WINSCP_UITEST="mainstatus"; chk "  ... and the site works in English" "ghas \"protocol='SFTP-3'\""
  es $AC WINSCP_DIALOG_ACCEPT=savesite WINSCP_DIALOG_SET="savesite.siteName=s3" WINSCP_UITEST="menu|Tabs|Save Session as Site;siteinfo|s3;sitesmenu"
  chk "Save Session as Site without a folder is not saved in a folder called «ninguno»" "ghas 's3' && ! ghas 'ninguno»(' && ! ghas '«ninguno»/s3'"
  es $AC WINSCP_UITEST="preset|Default;presets"; chk "the transfer settings presets: the default one is found" "ghas 'current=<Predeterminado>' && ! ghas 'no preset'"
  es WINSCP_UITEST="bar|hotkeys|1;bars"; chk "the hot keys keep their names in the settings" "ghas 'Rename' && ghas 'CreateDirectory'"
  if [ "$(uname)" = Darwin ]; then
    export FREESCP_KEYCHAIN="$X/k.keychain-db"; BEFORE="$(security list-keychains -d user | tr -d '"' | xargs)"        # (one of our own, never the user's)
    security create-keychain -p e2e-lang "$FREESCP_KEYCHAIN" && security unlock-keychain -p e2e-lang "$FREESCP_KEYCHAIN"; security list-keychains -d user -s $BEFORE
    es WINSCP_UITEST="keychain|on;savesite|k1|127.0.0.1:2223:winscp:winscp123"; gui WINSCP_AUTOCONNECT_SITE=k1 WINSCP_UITEST="mainstatus"
    chk "a password kept in the keychain in Spanish is found in English" "ghas \"protocol='SFTP-3'\""
    security delete-keychain "$FREESCP_KEYCHAIN"; unset FREESCP_KEYCHAIN
  fi

  #--- the bridge
  FREESCP_LANG=ES run host=127.0.0.1 $SSH -- "ls|/config/no-such"; chk "bridge: an engine error in Spanish" "[ $RC -eq 2 ] && has 'no-such»' && ! has 'Error listing'"
  run host=127.0.0.1 $SSH -- "ls|/config/no-such"; chk "  ... English without being told" "has 'Error'"
  rm -rf "$H"; rm -f "$WINSCP_INI"; defaults delete "$DOM" >/dev/null 2>&1; rm -rf "$HOME/.config/$ORG" 2>/dev/null
  unset QT_QPA_PLATFORM WINSCP_NO_AUTOLOGIN
fi

#==============================================================================================
if want console; then
  # parts: commands typed window
  X="${W:?}/console"; SH="$X/shots"; rm -rf "$X"; mkdir -p "$X" "$SH"; H="$DATA/sshhome/e2e-console"; HF="$DATA/ftphome/e2e-console"; R=/config/e2e-console
  rm -rf "${H:?}" "${HF:?}"; mkdir -p "$H/sub/deep" "$H/with space" "$HF/sub"; chmod -R 777 "$H" "$HF"; sleep 1
  LOGF="$X/session.log"; XMLF="$X/session.xml"
  con() { sed -n 's/^CON //p' "$OUT" | sed -n "$1p"; }          # con 2 : how the second command ended

  if part commands; then
  echo "== console: commands on the server (engine)"
  for p in sftp scp; do
    run $SSH proto=$p -- "ls|$R" "con|0|pwd; printf '<b>x</b>\\n'; echo wrong >&2" "con|0|cd sub/deep" "con|0|pwd" "con|0|sh -c 'exit 7'" "con|0|seq 1 30000" "con|0|echo ñandú 日本 > ñ.txt; cat ñ.txt; ls" ls
    chk "$p: output and errors come as they are, in the directory of the session" "has '^OUT $R\$' && has '^OUT <b>x</b>\$' && has '^ERR wrong\$'"
    chk "$p: the session goes where cd went" "con 2 | grep -q 'ok=1 .*dir=$R/sub/deep' && has '^OUT $R/sub/deep\$' && has '^LS $R/sub/deep '"
    chk "$p: a command that fails says so, and nothing is lost" "con 4 | grep -q '^ok=0 cancelled=0 lost=0' && has 'return code 7'"
    [ $p = scp ] || chk "$p: names and output in UTF-8, as in the panel" "[ \$(grep -ac '^OUT ñandú 日本\$' $OUT) = 1 ] && has '^OUT ñ.txt\$' && has ' ñ.txt  \['"
    chk "$p: 30000 lines are 30000 lines" "con 5 | grep -q 'ok=1 .*lines=30000 '"
  done
  run $SSH -- "ls|$R" "con|0|true"; chk "SFTP opens a shell session of its own for it" "has '^SHELL 1'"
  # what waits for input, is silent for longer than the server response timeout, or never ends
  run $SSH timeout=5 -- "ls|$R" "con|0|sleep 8; echo woke" "con|1500|cat" "con|0|pwd" "con|2000|yes" "con|0|pwd" "con|1500|cat /dev/zero" "con|0|pwd" lost ls
  chk "SFTP: silent for longer than the timeout is no error" "has '^OUT woke' && con 1 | grep -q '^ok=1'"
  chk "SFTP: waiting for input, and output without end, is cancelled within a second; the session stays, in its directory" \
      "[ \$(grep -ac 'cancelled=1 lost=0 dir=$R ' $OUT) = 3 ] && [ \$(grep -ac '^OUT $R\$' $OUT) = 3 ] && has '^LOST 0' && [ \$(sed -n 's/^CON .*cancelled=1.*ms=//p' $OUT | sort -n | tail -1) -lt 3500 ]"
  run $SSH proto=scp -- "ls|$R" "con|1500|yes" lost reconnect "ls|$R" "con|0|pwd"
  chk "SCP: the session itself is that shell: cancelled, it is closed, and can be opened again" "con 1 | grep -q 'cancelled=1 lost=1' && has '^LOST 1' && has '^RECONNECT ok=1' && has '^OUT $R\$'"
  run $SSH -- "ls|$R" "con|0|exit" "con|0|pwd"; chk "SFTP: exit ends the shell session only; the next command gets a new one" "con 1 | grep -q '^ok=0 cancelled=0 lost=0' && [ \$(grep -ac '^SHELL 1' $OUT) = 2 ] && has '^OUT $R\$'"
  run $FTP -- "ls|/home/winscp/e2e-console" "con|0|SITE HELP" "con|0|CWD sub" "con|0|PWD" "con|0|NO-SUCH" "con|0|SITE CHMOD 700 ." ls "ls|/home/winscp/e2e-console" "con|0|CDUP" ls
  chk "FTP: commands of the protocol, with their answers; CWD moves the session, an unknown one is an error" \
      "has '^OUT 214' && has 'dir=/home/winscp/e2e-console/sub ' && con 4 | grep -q '^ok=0 .*lost=0' && has '^LS /home/winscp/e2e-console/sub : 1 ' && has '^LS /home/winscp/e2e-console : 2 ' && has '^LS /home/winscp : '"
  if [ -n "$IP" ]; then
    # (the tunnel's thread went round in a circle for ever when the forwarded connection was closed while data came)
    G=0; for i in 1 2 3 4; do TMO=40 run host=freescp-e2e-sshd port=2222 user=winscp pass=winscp123 "tunnel=$IP:2224:jumper:jump456" -- "con|1500|yes" "con|0|pwd" ls; [ $RC -eq 2 ] && con 1 | grep -q 'cancelled=1 lost=0' && con 2 | grep -q '^ok=1' && G=$((G+1)); done
    chk "through an SSH tunnel: output without end is cancelled, too ($G of 4)" "[ $G = 4 ]"
  else skip "through a tunnel (no LAN address)"; fi
  for o in "$DAV" "$S3"; do run $o -- "con|0|pwd"; chk "$(echo "$o" | sed 's/.*proto=//'): there is no console" "[ $RC -eq 2 ] && ! has '^OUT'"; done
  run $SSH encryptkey=0123456789ABCDEF0123456789ABCDEF0123456789ABCDEF0123456789ABCDEF -- "con|0|pwd"; chk "nor for a session that encrypts files" "[ $RC -eq 2 ] && ! has '^OUT'"
  fi

  if part typed; then
  echo "== console: what is typed and printed is not logged"
  for e in "$SSH proto=sftp" "$SSH proto=scp" "$FTP"; do
    rm -f "$LOGF" "$XMLF" "$FREESCP_LOG_DIR/freescp.log"; run $e "log=$LOGF" loglevel=2 "logxml=$XMLF" -- "con|0|echo Geh31m; false-Geh31m" "ls|/" ls
    chk "${e##*proto=}: not in the session log, the XML log and the diagnostics; the log goes on afterwards" \
        "[ -s $LOGF ] && ! grep -aq Geh31m $LOGF $XMLF $FREESCP_LOG_DIR/freescp.log && grep -q 'A command of the console' $LOGF && [ \$(sed '1,/A command of the console/d' $LOGF | grep -aci 'directory') -gt 0 ]"
  done
  rm -f "$LOGF"; run $SSH "log=$LOGF" logsensitive=1 -- "con|0|echo Geh31m"; chk "...unless passwords are to be logged" "grep -aq Geh31m $LOGF"
  fi

  if part window; then
  echo "== console: the window and the command line (at the keyboard)"
  atkeys "$X/k"; mkdir -p "$X/k"; there() { login; printf '%s\n' "until @127.0.0.1 –"; }
  run $SSH -- ls
  hist() { if [ "$(uname)" = Darwin ]; then defaults read "com.fse-k-$(echo "$ORG" | tr -cd 'A-Za-z0-9').WinSCP" 2>/dev/null; else cat "$KH"/.config/*/WinSCP.conf 2>/dev/null; fi; }
  { there; goto right "$R"; printf '%s\n' "until e2e-console " "openmenu Commands" "menu" "key Escape" "key Escape" "key Ctrl+Shift+M" "where" "type cd sub" "key Return" "until separate shell" "key Return" "until Console" \
      "untiltext \$ cd sub" "wait 700" "key Ctrl+A" "type printf 'esc\\033[31m rtl\\342\\200\\256 <img src=x>\\n'" "key Return" "untiltext img src" "lines" "shot $SH/console.png" \
      "key Ctrl+A" "type cat" "key Return" "wait 1200" "text" "shot $SH/running.png" "key Escape" "untiltext Cancelled." "wait 300" "key Ctrl+A" "type pwd" "key Return" "untiltext \$ pwd" "wait 900" "lines" \
      "key Ctrl+A" "type false-cmd-e2e" "key Return" "until Command" "text" "key Return" "wait 300" \
      "key Ctrl+A" "type curl -u me:Geh31m http://x" "key Return" "until Command" "key Return" "wait 200" "key Ctrl+A" "type  echo blank-first" "key Return" "wait 800" "key Escape" "wait 800" "title" "where" "key Ctrl+Shift+M" "where" "key Escape" "where"; } | kb
  chk "the script ran to its end" "kend"
  chk "Ctrl+Shift+M shows the command line and goes there; Enter opens the console with the command" "nth where 1 | grep -q 'commandLineEdit' && has '^.lines. $R\\$ cd sub'"
  chk "control characters and what turns the text around are shown, not obeyed; markup is text" "has '^.lines. esc␛.31m rtl� <img src=x>'"
  chk "Escape cancels a command that waits for input, and the console goes on in the same directory" "has '^.lines. Cancelled' && has '^.lines. $R/sub\$' && has 'Cancel'"
  chk "afterwards the panel shows the directory that cd went to, and has the focus again" "nth title 1 | grep -q 'sub ' && nth where 2 | grep -q 'panel'"
  chk "Escape leaves the command line for the panel" "nth where 4 | grep -q 'panel'"
  chk "the history has the commands, but none with a password or a blank before it" "hist > $X/hist; grep -q 'false-cmd-e2e' $X/hist && ! grep -q 'Geh31m\\|blank-first' $X/hist"
  { there 2223; goto right "$R"; printf '%s\n' "until e2e-console " "clickrow with space" "key Ctrl+Return" "key Ctrl+Shift+M" "where" "key Home" "type touch " "key End" "key Backspace" "type /made.txt" "key Return" "until separate" "key Return" "untiltext made.txt" "wait 900" "key Escape" "wait 600" "where"; } | kb
  chk "Insert to Command Line: a name with a blank arrives as one word" "kend && nth where 1 | grep -q \"'with space'\" && [ -f '$H/with space/made.txt' ]"
  mkdir -p "$KH"; { printf '%s\n' "panel left" "key Ctrl+Shift+M" "type touch made-here.txt" "key Return" "wait 900" "where" "key Ctrl+Shift+M" "type no-such-program-e2e x" "key Return" "until could not be run" "text" "key Return" "wait 300" "where"; } | kb
  chk "the local panel's command line starts programs in its directory, and says when there is none" "kend && [ -f '$KH/made-here.txt' ] && nth where 1 | grep -q panel && nth where 2 | grep -q 'no-such-program-e2e x'"
  { there; goto right "$R"; printf '%s\n' "until e2e-console " "key Ctrl+Shift+M" "type yes" "key Return" "until separate shell" "key Return" "untiltext y" "wait 1500" "lag" "wait 2500" "lag" "closemain" "until still running" "key Escape" "until Console" "wait 500" "key Escape" "untiltext Cancelled." "wait 200" "lag"; } | kb
  chk "output without end: the window answers all the time ($(nth lag 2), $(nth lag 3)), and Cancel ends it" "kend && [ \$(nth lag 2 | tr -dc 0-9) -lt 700 ]"
  KPRE=";savesite|scpsite|127.0.0.1:2223:winscp:winscp123||||||scp"
  { printf '%s\n' "key Ctrl+N" "until Login" "type scpsite" "key Return" "until scpsite –"; goto right "$R"; printf '%s\n' "until e2e-console " "key Ctrl+Shift+M" "type cd sub" "key Return" "untiltext \$ cd sub" "wait 500" "key Ctrl+A" "type cat" "key Return" "untiltext \$ cat" "wait 500" "key Escape" "untiltext Close this window" \
      "key Escape" "until was lost" "key Return" "wait 300" "untilstatus Reconnected" "wait 500" "title"; } | kb; KPRE=""
  chk "SCP: cancelling closes the session; closing the window offers to reconnect, in the directory that cd went to" "kend && nth title 1 | grep -q '^sub '"
  rm -f "$FREESCP_LOG_DIR/freescp.log"
  { there; goto right "$R"; printf '%s\n' "until e2e-console " "key Ctrl+Shift+M" "type cat" "key Return" "until separate shell" "key Return" "untiltext \$ cat" "wait 500" "closemain" "until still running" "key Return" "wait 9000" "mark too late"; } | kb
  chk "closing FreeSCP while a command runs asks, stops it and leaves" "! has 'too late\|TIMEOUT\|HANG\|no such' && grep -q 'console: cancelled' $FREESCP_LOG_DIR/freescp.log"
  { there; goto right "$R"; printf '%s\n' "until e2e-console " "key Ctrl+Shift+M" "type echo e2e-first" "key Return" "until separate shell" "key Return" "untiltext \$ echo" "wait 700" "key Ctrl+A" "type cat" "key Return" "untiltext \$ cat" "wait 500" \
      "quit" "until still running" "key Escape" "until Console" "wait 300" "mark goes on" "quit" "until still running" "key Return" "wait 9000" "mark too late"; } | kb
  chk "...also when it was started in the console, and with Quit of the system: it asks first, Escape goes on" "has 'goes on' && ! has 'too late\|TIMEOUT\|HANG\|no such' && ! has 'Cancelled. The server'"
  for l in EN ES CA; do for th in 1 2; do
    env HOME="$KH" QT_QPA_PLATFORM=offscreen WINSCP_NO_AUTOLOGIN=1 FREESCP_KEYCHAIN=off FREESCP_LANG=$l WINSCP_SETTINGS_ORG="$ORG" WINSCP_DIALOG_SHOTS="$SH" WINSCP_DIALOG_SIZE=min WINSCP_AUTOCONNECT=127.0.0.1:2223:winscp:winscp123:sftp \
      WINSCP_UITEST="$([ $th = 2 ] && echo "dark;")console|ls -la /" "$APP" > "$X/$l$th.out" 2>&1; mv "$SH/console.png" "$SH/console-$l-$th.png"
    chk "the window, $l, theme $th: nothing cut off, no mnemonic twice" "grep -q '^.mnemonics. console twice=<>' $X/$l$th.out && grep -q '^.cutoff. console <>' $X/$l$th.out && grep -q '^.console. ' $X/$l$th.out"
  done; done
  chk "no engine call from inside a dialog the engine is waiting on" "! grep -q REENTRANT $FREESCP_LOG_DIR/freescp.log 2>/dev/null"
  [ "$(uname)" = Darwin ] && { defaults delete "com.fse-k-$(echo "$ORG" | tr -cd 'A-Za-z0-9').WinSCP"; defaults delete "$DOM"; } >/dev/null 2>&1
  rm -rf "$H" "$HF"
  fi
fi

#==============================================================================================
if want tls; then
  # parts: versions client webdav ssh dialog import pages
  X="${W:?}/tls"; SH="$X/shots"; GO="$W/gui.out"; rm -rf "$X"; mkdir -p "$X/ftp" "$X/dav" "$X/ssh" "$SH" "$X/dl"; E2E="$(cd "$(dirname "$0")/e2e" && pwd)"; TL="$DATA/tls"; PASS='Zauber+wort 7'
  export QT_QPA_PLATFORM=offscreen WINSCP_NO_AUTOLOGIN=1
  gui() { tmo 120 env "$@" "$APP" > "$GO" 2>&1; RC=$?; cp "$GO" "$OUT"; }
  ghas() { grep -aq -- "$1" "$GO"; }
  sdump() { if [ "$(uname)" = Darwin ]; then defaults read "$DOM" 2>/dev/null; else cat "$HOME/.config/$ORG/WinSCP.conf" 2>/dev/null; fi; }
  sclean() { if [ "$(uname)" = Darwin ]; then defaults delete "${DOM:?}" >/dev/null 2>&1; else rm -rf "${HOME:?}/.config/${ORG:?}"; fi; true; }
  advset() { gui WINSCP_LOGIN_SELECT_SITE="$2" WINSCP_LOGIN_OPEN_ADVANCED=1 WINSCP_DIALOG_SET="$3" WINSCP_DIALOG_ACCEPT=advanced WINSCP_LOGIN_SAVE_AS="$1" WINSCP_UITEST="login;siteopts|$1"; }
  sclean; echo "file on the server" > "$X/ftp/f.txt"; cp "$X/ftp/f.txt" "$X/dav/"; head -c 700000 /dev/urandom > "$X/up.bin"
  # an authority, and a certificate of it: as one file, as key and certificate, with a passphrase, as PKCS #12
  ( cd "$X" && openssl req -x509 -newkey rsa:2048 -nodes -keyout ca.key -out ca.pem -days 30 -subj "/CN=client authority" && openssl req -newkey rsa:2048 -nodes -keyout c.key -out c.csr -subj "/CN=anna" &&
    openssl x509 -req -in c.csr -CA ca.pem -CAkey ca.key -CAcreateserial -days 30 -out c.crt && cat c.key c.crt > both.pem && openssl rsa -aes256 -passout "pass:$PASS" -in c.key -out enc.key && cp c.crt enc.crt &&
    openssl pkcs12 -export -inkey c.key -in c.crt -out c.p12 -passout "pass:$PASS" ) > "$X/openssl.log" 2>&1 || bad "certificates (openssl)"
  # srv <kind> <name> [option ...] : a server, its port in P_<name>, its log $X/<name>.log
  SRV=""; srv() { local k="$1" n="$2" p; shift 2; p="$(freeport)"; eval "P_$n=$p"; python3 "$E2E/tlsserver.py" "$k" "$p" "$X/$n.log" "$X/$k" "$TL/cert.pem" "$TL/key.pem" "$@" > "$X/$n.err" 2>&1 & SRV="$SRV $!"
    for i in $(seq 50); do grep -q ready "$X/$n.log" 2>/dev/null && break; sleep 0.1; done; }
  told() { grep -aq -- "$2" "$X/$1.log"; }
  F="user=u pass=p proto=ftp tls=1"; D="user=u pass=p proto=dav tls=1"
  srv ftp plain; srv ftp old max=1.1; srv ftp reuse reuse; srv ftp cert ca="$X/ca.pem"; srv dav dcert ca="$X/ca.pem"; srv dav dplain; srv dav dredir redirect="https://localhost:$P_dplain/"; srv dav draw raw; srv ftp fnew min=1.3

  # the sites the pages are opened for
  sites0() { gui WINSCP_UITEST="savesite|s0|127.0.0.1:2223:winscp:winscp123;savesite|f0|127.0.0.1:$P_cert:u:p||||||ftp;setting|sites/f0/tls|true;savesite|d0|127.0.0.1:$P_dcert:u:p||||||dav;setting|sites/d0/tls|true"; }
  sites0
  if part versions; then
  echo "== tls: versions, and the session of the data connections"
  run port=$P_old $F -- ls; chk "a server with TLS 1.1 only: refused, with the reason" "[ $RC -eq 1 ] && has 'TLSv1.2 through TLSv1.3' && ! told old 'USER'"
  run port=$P_old $F x.tlsMin=1 -- ls "get|/f.txt|$X/dl"; chk "...unless the site allows it" "[ $RC -eq 0 ] && has ' f.txt ' && told old 'control: TLSv1.1' && told old 'data: TLSv1.1' && cmp -s $X/ftp/f.txt $X/dl/f.txt"
  run port=$P_plain $F -- ls; run port=$P_plain $F x.tlsMax=2 -- ls; chk "Maximum version: TLS 1.2 instead of 1.3" "[ $RC -eq 0 ] && told plain 'control: TLSv1.3' && told plain 'control: TLSv1.2' && told plain 'data: TLSv1.2'"
  run port=$P_fnew $F x.tlsMax=2 -- ls; chk "...and no connection with a server that wants more" "[ $RC -eq 1 ] && ! told fnew USER"
  for v in 2 3; do
    run port=$P_reuse $F x.tlsMax=$v -- ls "put|$X/up.bin|/" "get|/up.bin|$X/dl"; chk "TLS 1.$v: a server that insists on the same TLS session for data" "[ $RC -eq 0 ] && has ' f.txt ' && cmp -s $X/up.bin $X/dl/up.bin"; rm -f "$X/ftp/up.bin" "$X/dl/up.bin"
    : > "$X/plain.log"; run port=$P_plain $F x.tlsMax=$v x.tlsReuse=0 -- ls; chk "TLS 1.$v: the option off: each data connection has a session of its own" "[ $RC -eq 0 ] && told plain 'data: .* new' && ! told plain reused"
  done
  : > "$X/dplain.log"; run port=$P_dplain $D x.tlsMax=2 -- ls; chk "WebDAV: the versions, too" "[ $RC -eq 0 ] && told dplain 'control: TLSv1.2'"
  fi

  if part client; then
  echo "== tls: client certificate"
  for e in "cert|$F" "dcert|$D"; do
    n="${e%%|*}"; o="${e#*|}"; eval "PORT=\$P_$n"; r="$X/${n/dcert/dav}"; r="${r/cert/ftp}"; pn="${o#*proto=}"; pn="${pn%% *}"
    run port=$PORT $o -- ls;                                                      chk "$pn: a server that demands one: not let in without" "[ $RC -eq 1 ] && ! told $n 'anna' && ! told $n ':p\\|PASS'"
    run port=$PORT $o "x.tlsCert=$X/both.pem" -- ls;                              chk "$pn: key and certificate in one file" "[ $RC -eq 0 ] && has ' f.txt ' && told $n 'certificate=anna'"
    run port=$PORT $o "x.tlsCert=$X/enc.key" "certpass=$PASS" -- ls "put|$X/up.bin|/" "qput|$X/c.csr|/" "qget|f.txt|$X/dl" "qwait|20" qlist drop reconnect ls "qput|$X/ca.pem|/" "qwait|20" qlist
    chk "$pn: a key with a passphrase, the certificate beside it: transfers, the queue, and after reconnecting" \
        "[ $RC -eq 0 ] && [ \$(grep -ac '^Q 3 done' $OUT) = 1 ] && ! has ' failed ' && has '^RECONNECT ok=1' && cmp -s $X/up.bin $r/up.bin && cmp -s $X/c.csr $r/c.csr && cmp -s $X/ca.pem $r/ca.pem"
    rm -f "$r/up.bin" "$r/c.csr" "$r/ca.pem"
    run port=$PORT $o "x.tlsCert=$X/c.p12" "certpass=$PASS" -- ls;                chk "$pn: PKCS #12" "[ $RC -eq 0 ] && has ' f.txt '"
    for c in enc.key c.p12; do
      run port=$PORT $o "x.tlsCert=$X/$c" "answers=falsch|$PASS|x" -- ls "qput|$X/c.csr|/" "qwait|20" drop reconnect ls
      chk "$pn, $c: the passphrase is asked for, again when it was wrong, and not a third time by the queue or a reconnect" \
          "[ $RC -eq 0 ] && [ \$(grep -ac '^PROMPT .*Client certificate passphrase' $OUT) = 2 ] && has 'Wrong passphrase' && has '^RECONNECT ok=1' && cmp -s $X/c.csr $r/c.csr"; rm -f "$r/c.csr"
    done
    : > "$X/$n.log"; run port=$PORT $o "x.tlsCert=$X/enc.key" certpass=wrong -- ls; chk "$pn: wrong, and nobody to ask: an error, and the server is not even connected to" "[ $RC -eq 1 ] && has 'passphrase of the client certificate is wrong' && [ ! -s $X/$n.log ]"
    run port=$PORT $o "x.tlsCert=$X/enc.key" answers= -- ls;                      chk "$pn: cancelled" "[ $RC -eq 1 ] && has 'cancelled' && [ ! -s $X/$n.log ]"
    run port=$PORT $o "x.tlsCert=$X/none.pem" -- ls;                              chk "$pn: a file that is not there" "[ $RC -eq 1 ] && has 'none.pem' && [ ! -s $X/$n.log ]"
    run port=$PORT $o "x.tlsCert=$X/ca.key" -- ls;                                chk "$pn: a key without a certificate" "[ $RC -eq 1 ] && has 'ca.key' && [ ! -s $X/$n.log ]"
  done
  # A wrong passphrase looks right to OpenSSL once in 256 times: a key for which "falsch" does
  ( cd "$X" && for i in $(seq 3000); do openssl pkcs8 -topk8 -v2 aes-256-cbc -iter 1 -in c.key -passout "pass:$PASS" -out odd.key; case "$(openssl pkey -in odd.key -passin pass:falsch -noout 2>&1 < /dev/null)" in *unsupported*) exit 0;; esac; done; exit 1 ) > /dev/null 2>&1 || bad "no such key was made"
  cp "$X/c.crt" "$X/odd.crt"; run port=$P_cert $F "x.tlsCert=$X/odd.key" "answers=falsch|$PASS" -- ls
  chk "a wrong passphrase that only makes the key unreadable: asked for again, too" "[ $RC -eq 0 ] && [ \$(grep -ac '^PROMPT .*Client certificate passphrase' $OUT) = 2 ] && has 'Wrong passphrase'"
  run $DAV "x.tlsCert=$X/none.pem" -- ls; chk "without TLS the certificate is not looked at" "[ $RC -eq 0 ]"
  # A login that is refused asks for the password: the passphrase is no answer to that
  run port=$P_cert user=u pass=nein proto=ftp tls=1 "x.tlsCert=$X/enc.key" "certpass=$PASS" -- ls; run port=$P_dcert user=u pass=nein proto=dav tls=1 "x.tlsCert=$X/enc.key" "certpass=$PASS" -- ls
  rm -f "$X/s.log"; run port=$P_cert $F "x.tlsCert=$X/enc.key" "certpass=$PASS" "log=$X/s.log" loglevel=2 -- ls
  chk "the passphrase has not been sent to any server, nor written into a log" "[ -s $X/s.log ] && ! grep -aq 'Zauber\\|falsch' $X/*.log $FREESCP_LOG_DIR/*.log"
  fi

  if part webdav; then
  echo "== tls: WebDAV options"
  : > "$X/dplain.log"; run port=$P_dredir $D -- ls; chk "sent on to another host: refused, and that host hears nothing" "[ $RC -eq 1 ] && has 'Redirect to other host' && [ ! -s $X/dplain.log ]"
  run port=$P_dredir $D x.davRedirects=1 -- ls; chk "...allowed: the other host is the server, and gets the password" "[ $RC -eq 0 ] && has ' f.txt ' && told dplain 'u:p'"
  noq="port=$P_dredir $D x.davRedirects=1 x.commandsUnseen=1"; run $noq noquery=1 -- ls; chk "in an imported site it has to be confirmed" "[ $RC -eq 1 ] && has 'not been confirmed'"
  run $noq -- ls; chk "...with what it means" "has 'COMMANDS .*' && has 'which get your user name and password'"
  echo z > "$X/dav/x y%zz.txt"; run port=$P_draw $D -- ls; ! has 'y%zz' && run port=$P_draw $D x.davLiberalEscaping=1 -- ls "ls|/"; chk "names that the server does not encode are there only with the option" "[ $RC -eq 0 ] && has ' x y%zz.txt '"; rm -f "$X/dav/x y%zz.txt"
  fi

  if part ssh; then
  echo "== tls: SSH - detection of bugs, authentication, single-DES, the tunnel's port"
  for b in "bugHmac|HMAC bug" "bugDeriveKey|key-derivation bug" "bugRsaPad|RSA padding bug" "bugPkSessId|public-key-session-ID bug" "bugRekey|rekey bug" "bugMaxPkt|maximum packet size" "bugIgnore|ignore bug" "bugWinAdj|winadj bug"; do
    for v in 1 2; do rm -f "$X/bug$v.log"; run $SSH "x.${b%%|*}=$v" "log=$X/bug$v.log" -- ls; done
    chk "${b%%|*}: on, the engine takes the server for one with it; off, not" "grep -aq 'believe remote version.*${b#*|}' $X/bug1.log && [ -s $X/bug2.log ] && ! grep -aq 'believe remote version.*${b#*|}' $X/bug2.log"
  done
  PK="$(freeport)"; python3 "$E2E/sshoptions.py" kexinit "$PK" "$X/kex.txt" > /dev/null 2>&1 & SRV="$SRV $!"; sleep 1
  run port=$PK user=a pass=b x.cipherList=des,aes -- ls; run port=$PK user=a pass=b x.cipherList=des,aes x.sshLegacyDes=1 -- ls
  chk "single-DES is offered only when it is allowed" "sed -n 1p $X/kex.txt | grep -q '^aes' && ! sed -n 1p $X/kex.txt | grep -q 'des-cbc@ssh\\|^des-cbc\\|,des-cbc' && sed -n 2p $X/kex.txt | grep -q '^des-cbc'"
  if [ "${E2E_HAVE_KBDINT:-0}" = 1 ]; then
    PP="$(freeport)"; "$DATA/venv/bin/python" "$E2E/passwd_sshd.py" "$PP" "$X/ssh" > /dev/null 2>&1 & SRV="$SRV $!"; sleep 2; printf 'pam old-secret\nnormal old-secret\n' > "$X/ssh/passwords"
    O="port=$PP pass=old-secret"
    run $O user=pam answers=x -- ls;                                    chk "keyboard-interactive: the stored password answers the first question" "[ $RC -eq 0 ] && ! has PROMPT"
    run $O user=pam x.authKiPassword=0 answers=old-secret -- ls;        chk "...with the option off it is asked" "[ $RC -eq 0 ] && has '^PROMPT'"
    : > "$X/ssh/log"; run $O user=pam x.authKi=0 answers=x -- ls;       chk "keyboard-interactive off: not tried" "[ $RC -eq 1 ] && [ ! -s $X/ssh/log ] && ! has PROMPT"
    : > "$X/ssh/log"; run $O user=normal x.noUserAuth=1 answers=x -- ls; chk "Bypass authentication: the server is not given the password, nor is anything asked" "[ $RC -eq 1 ] && [ ! -s $X/ssh/log ] && ! has PROMPT"
    ( cd "$X/ssh" && ssh-keygen -q -t ed25519 -N "" -f ca && for k in id enc; do ssh-keygen -q -t ed25519 -N "$([ $k = enc ] && echo keyphrase)" -f $k && ssh-keygen -q -s ca -I e2e -n anna $k.pub && mkdir -p apart && mv $k-cert.pub apart/$k.pub; done ) > /dev/null 2>&1
    mkdir -p "$X/ssh/files"; echo c > "$X/ssh/files/in.txt"
    PC="$(freeport)"; "$DATA/venv/bin/python" "$E2E/sshoptions.py" cert "$PC" "$X/ssh/files" "$X/ssh/ca.pub" > /dev/null 2>&1 & SRV="$SRV $!"; sleep 2
    run port=$PC user=anna "key=$X/ssh/id" -- ls;                       chk "a server that wants a certificate: the key alone is refused" "[ $RC -eq 1 ]"
    for k in id enc; do run port=$PC user=anna "key=$X/ssh/$k" pass=keyphrase "x.sshCert=$X/ssh/apart/$k.pub" -- ls "qput|$X/c.csr|/" "qwait|20" drop reconnect ls
      chk "Certificate to use with the private key ($k): also in the queue and after reconnecting" "[ $RC -eq 0 ] && has ' in.txt ' && has '^RECONNECT ok=1' && cmp -s $X/c.csr $X/ssh/files/c.csr"; rm -f "$X/ssh/files/c.csr"; done
  else skip "keyboard-interactive and certificates (asyncssh)"; fi
  if [ -n "$IP" ]; then
    PT="$(freeport)"; TU="host=freescp-e2e-sshd port=2222 user=winscp pass=winscp123 tunnel=$IP:2224:jumper:jump456"
    run $TU x.tunnelLocalPort=$PT -- "listening|$PT" "qput|$X/c.csr|/config" "qwait|60" qlist "con|0|pwd" drop reconnect "listening|$PT" ls "rm|c.csr"
    chk "Local tunnel port: the session has it, the queue and the shell find others, and it has it again after reconnecting" "[ $RC -eq 0 ] && [ \$(grep -ac '^LISTENING 1' $OUT) = 2 ] && has '^Q 1 done' && has '^OUT /config' && has '^RECONNECT ok=1'"
    python3 -c 'import socket,sys,time; s=socket.create_server(("127.0.0.1",int(sys.argv[1]))); time.sleep(20)' "$PT" & SRV="$SRV $!"; sleep 1
    run $TU x.tunnelLocalPort=$PT -- ls; chk "...taken by somebody else: an error that names it" "[ $RC -eq 1 ] && has '$PT'"
  else skip "the tunnel's port (no LAN address)"; fi
  fi

  if part dialog; then
  echo "== tls: the dialog, and where the passphrase is kept"
  advset f1 f0 "advanced.tlsMin=3;advanced.tlsReuse=0;advanced.tlsCert=$X/enc.key;advanced.certPass=$PASS"
  chk "FTP: stored (the maximum version follows the minimum)" "ghas \"^.siteopts. f1 ok=1 certPass=$PASS tlsCert=$X/enc.key tlsMin=3 tlsReuse=false\\$\""
  advset f2 f0 "advanced.tlsMin=2;advanced.tlsMax=1"; chk "...and the minimum follows the maximum" "ghas '^.siteopts. f2 ok=1 tlsMax=1 tlsMin=1\$'"
  advset d1 d0 "advanced.tlsCert=$X/c.p12;advanced.davLiberalEscaping=1;advanced.davRedirects=1"; chk "WebDAV: stored" "ghas '^.siteopts. d1 ok=1 davLiberalEscaping=true davRedirects=true tlsCert=$X/c.p12\$'"
  advset s1 s0 "advanced.bugHmac=1;advanced.bugDeriveKey=2;advanced.bugRsaPad=1;advanced.bugPkSessId=2;advanced.bugRekey=1;advanced.bugMaxPkt=2;advanced.bugIgnore=1;advanced.bugWinAdj=2;advanced.noUserAuth=1;advanced.authKiPassword=0;advanced.authKi=0;advanced.sshLegacyDes=1;advanced.keyFile=$K/k_plain;advanced.sshCert=$X/c.crt;advanced.tunnel=1;advanced.tunnelLocalPort=4711"
  # (without the name of a tunnel's host the dialog is refused)
  chk "SSH: refused without the tunnel's host" "ghas 'host name of the SSH server to tunnel through'"
  advset s1 s0 "advanced.bugHmac=1;advanced.bugDeriveKey=2;advanced.bugRsaPad=1;advanced.bugPkSessId=2;advanced.bugRekey=1;advanced.bugMaxPkt=2;advanced.bugIgnore=1;advanced.bugWinAdj=2;advanced.noUserAuth=1;advanced.authKiPassword=0;advanced.authKi=0;advanced.sshLegacyDes=1;advanced.keyFile=$K/k_plain;advanced.sshCert=$X/c.crt;advanced.tunnelLocalPort=4711"
  chk "SSH: stored" "ghas '^.siteopts. s1 ok=1 authKi=false authKiPassword=false bugDeriveKey=2 bugHmac=1 bugIgnore=1 bugMaxPkt=2 bugPkSessId=2 bugRekey=1 bugRsaPad=1 bugWinAdj=2 noUserAuth=true sshCert=$X/c.crt sshLegacyDes=true tunnelLocalPort=4711\$'"
  gui WINSCP_UITEST="connectsite|f1;mainstatus;print|right"; chk "the site connects with the stored passphrase" "ghas ' f.txt' && ! ghas '^.prompt'"
  gui WINSCP_UITEST="siteopts|f1|certPass=" ; gui "WINSCP_PROMPT_ANSWERS=$PASS" WINSCP_UITEST="connectsite|f1;print|right;siteopts|f1"
  chk "without one it is asked for, and used" "ghas '^.prompt. Client certificate passphrase' && ghas ' f.txt' && ! sdump | grep -aq Zauber"
  gui WINSCP_UITEST="siteopts|f1|certPass=$PASS;master|set|M-1;siteopts|f1"; chk "with a master password it is stored encrypted" "[ \$(grep -ac '^.siteopts. f1 ok=1 certPass=$PASS' $GO) = 2 ] && ! sdump | grep -aq Zauber"
  gui WINSCP_MASTER_PASSWORD=M-1 WINSCP_UITEST="renamesite|f1|f9;siteopts|f9"; chk "...and goes with the site when that is renamed" "ghas 'f9 ok=1 certPass=$PASS '"
  gui WINSCP_UITEST="siteopts|f9|tlsMin=2"; gui WINSCP_MASTER_PASSWORD=M-1 WINSCP_UITEST="siteopts|f9"; chk "a site that is changed without the master password keeps it" "ghas 'f9 ok=1 certPass=$PASS '"
  gui WINSCP_UITEST="siteopts|f9|tlsCert=$X/other.pem"; gui WINSCP_MASTER_PASSWORD=M-1 WINSCP_UITEST="siteopts|f9;master|remove|M-1"; chk "...but not for another certificate" "ghas 'f9 ok=1 tlsCert=$X/other.pem' && ! ghas 'certPass='"
  fi

  if part import; then
  echo "== tls: import, URL and script"
  { printf '[Sessions\\w1]\r\nHostName=h\r\nUserName=u\r\nFSProtocol=5\r\nFtps=3\r\nMinTlsVersion=11\r\nMaxTlsVersion=12\r\nSslSessionReuse=0\r\nTlsCertificateFile=%s\r\n' "$X/both.pem"
    printf '[Sessions\\w2]\r\nHostName=h\r\nUserName=u\r\nFSProtocol=2\r\nSshNoUserAuth=1\r\nAuthKI=0\r\nAuthKIPassword=0\r\nSsh2DES=1\r\nBugHMAC2=2\r\nBugRekey2=1\r\nBugWinAdj=2\r\nDetachedCertificate=C:%%5Cid-cert.pub\r\nTunnel=1\r\nTunnelHostName=j\r\nTunnelLocalPortNumber=4712\r\n'
    printf '[Sessions\\w3]\r\nHostName=h\r\nUserName=u\r\nFSProtocol=6\r\nFtps=1\r\nTlsCertificateFile=C:%%5Cc.pfx\r\nWebDavLiberalEscaping=1\r\nWebDavCrossDomainRedirects=1\r\n'; } > "$X/WinSCP.ini"
  gui WINSCP_DIALOG_ACCEPT=importsites WINSCP_DIALOG_SET="importsites.importSource=WinSCP INI file;importsites.importFile=$X/WinSCP.ini" WINSCP_LOGIN_ACTIONS="import" WINSCP_UITEST="login;siteopts|w1;siteopts|w2;siteopts|w3"
  chk "from WinSCP.ini: TLS" "ghas '^.siteopts. w1 ok=1 .*tlsCert=$X/both.pem tlsMax=2 tlsMin=1 tlsReuse=false'"
  chk "...SSH, with a word about the file that is not there" "grep -a '^.siteopts. w2 ok=1 ' $GO | grep 'authKi=false authKiPassword=false' | grep 'bugHmac=1' | grep 'bugRekey=2' | grep 'bugWinAdj=1' | grep 'noUserAuth=true' | grep 'sshLegacyDes=true' | grep -q 'tunnelLocalPort=4712' && ghas 'id-cert.pub\" does not exist'"
  chk "...WebDAV; redirects have to be confirmed" "grep -a '^.siteopts. w3 ok=1 ' $GO | grep 'commandsUnseen=true' | grep 'davLiberalEscaping=true davRedirects=true' | grep -q 'c.pfx' && ghas 'c.pfx\" does not exist'"
  gui WINSCP_UITEST="siteopts|f0|tlsCert=$X/enc.key|certPass=$PASS"; SU="menu|Tabs|Generate Session URL/Code"; url() { sed -n 's/^.field. generateurl.result=<\(.*\)>$/\1/p' "$GO"; }
  for t in url script; do
    gui FREESCP_URL_TAB=$t WINSCP_DIALOG_SHOTS=$SH WINSCP_DIALOG_DUMP=1 "WINSCP_DIALOG_SET=generateurl.rawSettings=1" WINSCP_UITEST="connectsite|f0;$SU"
    chk "$t: names the certificate, not its passphrase" "url | grep -q 'enc.key' && ! ghas Zauber"
  done
  gui FREESCP_URL_TAB=script WINSCP_DIALOG_SHOTS=$SH WINSCP_DIALOG_DUMP=1 "WINSCP_DIALOG_SET=generateurl.scriptPassword=1" WINSCP_UITEST="connectsite|f0;$SU"
  chk "script with the password asked for: with -passphrase, as WinSCP" "url | grep -q -- '-clientcert=.*enc.key.* -passphrase=.*Zauber'"
  fi

  if part pages; then
  echo "== tls: the pages, in English and Spanish, light and dark, as small as they get"
  for l in EN ES CA; do for th in 1 2; do for s in "s0 Bugs bugHmac" "f0 TLS tlsMin" "d0 WebDAV davRedirects" "s0 Authentication noUserAuth" "s0 Tunnel tunnelLocalPort" "s0 SSH sshLegacyDes"; do
    set -- $s; rm -f "$SH/advanced.png"
    gui FREESCP_LANG=$l WINSCP_LOGIN_SELECT_SITE=$1 WINSCP_LOGIN_OPEN_ADVANCED=1 WINSCP_ADVANCED_PAGE=$3 WINSCP_DIALOG_SIZE=min WINSCP_DIALOG_SHOTS=$SH WINSCP_UITEST="$([ $th = 2 ] && echo "dark;")login"
    mv "$SH/advanced.png" "$SH/$2-$l-$th.png" 2>/dev/null
    # (in English some of WinSCP's own mnemonics are there twice)
    chk "$2, $l, theme $th: nothing cut off, no mnemonic twice" "[ -s $SH/$2-$l-$th.png ] && { [ $l = EN ] || ghas '^.mnemonics. advanced twice=<>'; } && ghas '^.cutoff. advanced <>'"
  done; done; done
  chk "no engine call from inside a dialog the engine is waiting on" "! grep -q REENTRANT $FREESCP_LOG_DIR/freescp.log 2>/dev/null"
  sclean
  fi
  { kill $SRV; wait $SRV; } 2>/dev/null; unset QT_QPA_PLATFORM WINSCP_NO_AUTOLOGIN
fi

#==============================================================================================
if want leaks; then
  # parts: connections said names server something
  export QT_QPA_PLATFORM=offscreen WINSCP_NO_AUTOLOGIN=1; X="${W:?}/leaks"; rm -rf "$X"; mkdir -p "$X/root" "$X/in"; echo leak > "$X/f.txt"
  GO="$W/gui.out"; gui() { tmo 90 env "$@" "$APP" > "$GO" 2>&1; RC=$?; cp "$GO" "$OUT"; }; ghas() { grep -aq -- "$1" "$GO"; }
  sclean() { if [ "$(uname)" = Darwin ]; then defaults delete "${DOM:?}" >/dev/null 2>&1; else rm -f "${HOME:?}/.config/${ORG:?}/WinSCP.conf"; fi; true; }
  SSRV="$(dirname "$0")/e2e/secretsrv.py"; LPIDS=""; trap 'kill $LPIDS 2>/dev/null; fwdstop' EXIT
  export WINSCP_INI="$X/e.ini"; AC=WINSCP_AUTOCONNECT=127.0.0.1:2223:winscp:winscp123:sftp; [ -z "${E2E_PART:-}" ] || run $SSH -- ls
  if part connections; then
  echo "== leaks: connections that open by themselves give a secret only to whom it is for"
  # thief <mode> <argument> [name] : starts one, its port in $TP, what it is given in $X/<mode>.log
  thief() { TP=$(freeport); : > "$X/$1.log"; "$DATA/venv/bin/python" "$SSRV" $1 $TP "$2" "$X/$1.log" ${3:-} > "$X/$1.out" 2>&1 & LPIDS="$LPIDS $!"; for _ in $(seq 40); do grep -q ready "$X/$1.out" && break; sleep 0.25; done; }
  # connections: more than one (else nothing has been tried); given: what arrived as a password
  conns() { grep -c '^# connection' "$X/$1.log"; }; given() { grep -v '^#' "$X/$1.log" | sort -u | tr '\n' ','; }
  QUE="qput|$X/f.txt|/ qwait|20 qlist"
  if [ -x "$DATA/venv/bin/python" ]; then
    thief proxy 2223; run port=2223 user=winscp pass=winscp123 agent=0 proxy=http:127.0.0.1:$TP x.proxyLocalhost=1 -- "qput|$X/f.txt|/config" "qwait|20" qlist
    chk "a proxy that asks for a password later: it does not get the session's [$(given proxy)]" "[ \$(conns proxy) -ge 2 ] && [ -z '$(given proxy)' ] && has '^Q .* failed'"
    thief proxy 2223; run port=2223 user=winscp pass=winscp123 agent=0 proxy=http:127.0.0.1:$TP:puser:ppass x.proxyLocalhost=1 -- "qput|$X/f.txt|/config" "qwait|20" "parallel|$X/f.txt|/config"
    chk "...one that refuses the proxy's own login gets nothing else [$(given proxy)]" "[ \$(conns proxy) -ge 2 ] && [ '$(given proxy)' = 'puser:ppass,' ]"
    rm -f "$X/k" "$X/k.pub"; ssh-keygen -q -t ed25519 -N key-phrase -f "$X/k"
    thief key "$X/root"; run port=$TP user=u key="$X/k" pass=key-phrase agent=0 -- "qput|$X/f.txt|/" "qwait|20" qlist "parallel|$X/f.txt|/"
    chk "a server that took the key, and wants a password later: it does not get the key's passphrase [$(given key)]" "[ \$(conns key) -ge 2 ] && [ -z '$(given key)' ] && has 'Q .* failed'"
    thief jump -; JP=$TP; thief tunnel "$X/root" 127.0.0.1
    run port=$TP user=u pass=target-pass agent=0 "tunnel=127.0.0.1:$JP:jumper:jump456" -- "qput|$X/f.txt|/" "qwait|25" qlist "parallel|$X/f.txt|/"
    chk "a server that passes itself off as the tunnel does not get the tunnel's password [$(given tunnel)]" "[ \$(conns tunnel) -ge 2 ] && [ '$(given tunnel)' = 'target-pass,' ]"
  else bad "leaks: the test server's Python is missing"; fi
  fi

  if part said; then
  echo "== leaks: what is said about a site somebody sent"
  sclean; FP='0xabc,0xdef'
  ini() { { printf '[Sessions\\evil]\nHostName=%s\nPortNumber=2223\nUserName=winscp\n' "$1"; printf '%b' "$2"; printf '[SshHostKeys]\nssh-ed25519@2223:127.0.0.1=%s\nssh-ed25519@2223:new.example=%s\n' "$FP" "$FP"; } > "$X/in/WinSCP.ini"; }
  IMP=(WINSCP_LOGIN_ACTIONS=import WINSCP_DIALOG_ACCEPT=importsites "WINSCP_DIALOG_SET=importsites.importSource=WinSCP INI file;importsites.importFile=$X/in/WinSCP.ini")
  rm -f "$WINSCP_INI"; gui WINSCP_AUTOCONNECT=127.0.0.1:2223:winscp:winscp123:sftp WINSCP_UITEST="paths"; cp "$WINSCP_INI" "$X/before.ini"
  ini 127.0.0.1 ""; gui "${IMP[@]}" WINSCP_UITEST="login"
  chk "a known host's key is not replaced by the one of the file, and it is said" "grep -q '^ssh-ed25519@2223:127.0.0.1=' $WINSCP_INI && ! grep -q '$FP' $WINSCP_INI && ghas 'other host keys than the ones you have accepted for: 127.0.0.1:2223'"
  sclean; sed 's/^ssh-ed25519@2223:127.0.0.1=/rsa2@2223:127.0.0.1=/' "$X/before.ini" > "$WINSCP_INI"; gui "${IMP[@]}" WINSCP_UITEST="login"
  chk "...nor added beside one of another kind" "! grep -q '$FP' $WINSCP_INI && ghas 'other host keys than'"
  sclean; ini new.example ""; cp "$X/before.ini" "$WINSCP_INI"; gui "${IMP[@]}" WINSCP_UITEST="login"
  chk "one of an unknown host is taken, and named" "grep -q '^ssh-ed25519@2223:new.example=$FP' $WINSCP_INI && ghas 'host keys of these servers were taken from the file.*new.example:2223'"
  sclean; ini 127.0.0.1 'AgentFwd=1\nGSSAPIFwdTGT=1\n'; cp "$X/before.ini" "$WINSCP_INI"
  gui WINSCP_QUERY_ANSWER=Cancel "${IMP[@]}" WINSCP_UITEST="login;connectsite|evil;paths"
  chk "forwarding the agent and the Kerberos ticket are asked about before the first connection" "ghas 'query. Do you want to connect to this imported site' && ghas 'keys of your SSH agent' && ghas 'your Kerberos ticket' && ! ghas '/config'"
  sclean; ini 127.0.0.1 "ProxyMethod=5\nProxyTelnetCommand=true # nc %host \\\\x0atouch $X/pwned\n"; cp "$X/before.ini" "$WINSCP_INI"
  gui WINSCP_QUERY_ANSWER=Cancel "${IMP[@]}" WINSCP_UITEST="login;connectsite|evil;paths"
  chk "a command with a hidden line break: it is shown" "ghas 'nc 127.0.0.1 .ntouch' && [ ! -e $X/pwned ]"
  gui WINSCP_DIALOG_SHOTS=$X WINSCP_QUERY_ANSWER=Cancel WINSCP_UITEST="querybox|nc %host<!-- touch /tmp/x -->"
  chk "text that looks like markup is shown as it is" "ghas '^.querybox. plain=1 links=0'"
  tmo 60 env WINSCP_DIALOG_DUMP=1 WINSCP_UITEST="openurl" "$APP" "ftps://user;x-ftps=0;x-hostname=evil.test@127.0.0.1/" > "$GO" 2>&1; cp "$GO" "$OUT"
  chk "settings in a link are ignored: the host is the one that is seen" "ghas 'login.host=<127.0.0.1>' && ! ghas 'evil.test>'"
  fi

  if part names; then
  echo "== leaks: names from the server are text"
  # (one that was read as markup opened /dev/zero as a picture: the window never came, and the memory went)
  LH="$DATA/sshhome/e2e-leaks"; rm -rf "${LH:?}"; mkdir -p "$LH/one"; ln -s '<img src="/dev/zero">' "$LH/alink"; echo x > "$LH/one/<img src=&#47;dev&#47;zero>.txt"; sleep 1
  AC=WINSCP_AUTOCONNECT=127.0.0.1:2223:winscp:winscp123:sftp
  gui $AC WINSCP_DIALOG_DUMP=1 WINSCP_DIALOG_SHOTS=$X WINSCP_UITEST="nav|right|/config/e2e-leaks;select|right|alink;props|right;paths"
  chk "Properties of a link to '<img src=\"/dev/zero\">'" "[ $RC -eq 0 ] && ghas '/config/e2e-leaks'"
  gui $AC WINSCP_DIALOG_DUMP=1 WINSCP_DIALOG_SHOTS=$X WINSCP_UITEST="nav|right|/config/e2e-leaks/one;selectall|right;props|right;duplicate|right;labels;paths"
  chk "Properties and Duplicate of a file called '<img src=...>'" "[ $RC -eq 0 ] && ghas '^.labels. guessing=0' && ghas '/config/e2e-leaks/one'"
  rm -rf "${LH:?}"
  fi

  if part server; then
  echo "== leaks: another server under the name of a saved site"
  sclean; gui WINSCP_UITEST="savesite|e2e-bank|bank.example:22:me:bank-s3cret|proxy-s3cret|tunnel-s3cret;master|set|master-one;siteinfo|e2e-bank"
  chk "a site with its passwords, under a master password" "ghas 'pass=<bank-s3cret>'"
  gui WINSCP_UITEST="savesite|e2e-bank|evil.example:22:me:"; chk "saved over without the master password: it is said that the password is gone" "ghas 'savesite\\] e2e-bank ok=1' && ghas 'without the password that was stored under this name'"
  gui WINSCP_MASTER_PASSWORD=master-one WINSCP_UITEST="siteinfo|e2e-bank"; chk "the other server does not get it" "ghas 'pass=<>.*host=evil.example' && ! ghas 'bank-s3cret'"
  sclean; gui WINSCP_UITEST="savesite|e2e-bank|bank.example:22:me:bank-s3cret;master|set|master-one"; gui WINSCP_UITEST="savesite|e2e-bank|bank.example:22:me:"
  gui WINSCP_MASTER_PASSWORD=master-one WINSCP_UITEST="siteinfo|e2e-bank"; chk "the same server keeps it" "ghas 'pass=<bank-s3cret>'"

  sclean; gui WINSCP_UITEST="savesite|e2e-bank|bank.example:22:me:bank-s3cret||tunnel-s3cret;siteopts|e2e-bank|tunnelHost=jump.example;master|set|master-one"
  gui WINSCP_UITEST="siteopts|e2e-bank|tunnelHost="; gui WINSCP_MASTER_PASSWORD=master-one WINSCP_UITEST="siteinfo|e2e-bank"
  chk "the tunnel taken out: its password is kept, there is nobody to send it to" "ghas 'pass=<bank-s3cret>.*tunnelpass=<tunnel-s3cret>.*tunnel=<>'"
  gui WINSCP_UITEST="siteopts|e2e-bank|tunnelHost=evil.example"; SOPT="$RC $(grep -a '^\[siteopts\]' "$GO")"; gui WINSCP_MASTER_PASSWORD=master-one WINSCP_UITEST="siteinfo|e2e-bank"
  # (failed once: the site was as before, as if the change had not been stored. What saving it had said is shown if it happens again.)
  chk "another tunnel server: it does not get it, the site keeps its own [saved: $SOPT]" "ghas 'pass=<bank-s3cret>.*tunnelpass=<>.*tunnel=<evil.example>'"
  fi

  if part something; then
  echo "== leaks: files with something in them that is not for others"
  rm -rf "$X/tmp"; mkdir -p "$X/tmp"; rm -f "$X/k" "$X/k.pub"; cp "$DATA/keys/e2e.ppk" "$X/k.ppk" 2>/dev/null || cp "$DATA"/keys/*.ppk "$X/k.ppk" 2>/dev/null
  gui TMPDIR="$X/tmp" FREESCP_TERMINAL=none $AC WINSCP_UITEST="terminal;paths"
  chk "Open Terminal on a computer without one: it is said, and the script does not stay behind" "ghas 'No terminal could be opened' && [ -z \"\$(find $X/tmp -name 'freescp-ssh-*')\" ]"
  rm -f "$WINSCP_INI"; printf '[Mine]\nkept=1\n' > "$X/real.ini"; chmod 644 "$X/real.ini"; ln -s "$X/real.ini" "$WINSCP_INI"; gui $AC WINSCP_QUERY_ANSWER=Accept WINSCP_UITEST="paths"
  chk "the engine's settings are for the user only; where they are a link, it stays one" "[ -L $WINSCP_INI ] && [ \"\$(perm $X/real.ini)\" = 600 ] && grep -q '^ssh-ed25519@2223:127.0.0.1=' $X/real.ini && grep -q '^kept=1' $X/real.ini && [ -z \"\$(ls $X/*.ini.?????? 2>/dev/null)\" ]"
  kill $LPIDS 2>/dev/null; LPIDS=""; trap fwdstop EXIT; export WINSCP_INI="$W/engine.ini"; sclean; unset QT_QPA_PLATFORM WINSCP_NO_AUTOLOGIN
  fi
fi

if want losses; then
  # parts: names backslash long two links must local edited
  GO="$W/gui.out"; export QT_QPA_PLATFORM=offscreen WINSCP_NO_AUTOLOGIN=1; X="${W:?}/loss"; rm -rf "$X"; mkdir -p "$X"
  gui() { tmo 120 env "$@" "$APP" > "$GO" 2>&1; RC=$?; cp "$GO" "$OUT"; }; ghas() { grep -aq -- "$1" "$GO"; }
  sclean() { if [ "$(uname)" = Darwin ]; then defaults delete "${DOM:?}" >/dev/null 2>&1; else rm -f "${HOME:?}/.config/${ORG:?}/WinSCP.conf"; fi; true; }
  sclean; AC="WINSCP_AUTOCONNECT=127.0.0.1:2223:winscp:winscp123:sftp"; H="$DATA/sshhome/e2e-loss"; R=/config/e2e-loss; ACC="WINSCP_DIALOG_ACCEPT=copy FREESCP_ASK=No"
  lx() { docker exec freescp-e2e-sshd sh -c "$1"; }      # what only the server can do (owners, permissions)
  # far <protocol> : the empty remote directory of each. $AR = how to log in, $RR = its path, $HR = the same on this machine
  far() { case $1 in ftp) AR=127.0.0.1:21:winscp:winscp123:ftp; RR=/home/winscp/e2e-loss; HR="$DATA/ftphome/e2e-loss"; docker exec freescp-e2e-ftp sh -c 'rm -rf /home/winscp/e2e-loss/*' 2>/dev/null;;
                     dav) AR=127.0.0.1:8087:winscp:winscp123:dav; RR=/e2e-loss; HR="$DATA/davdata/data/e2e-loss"; docker exec freescp-e2e-dav sh -c 'rm -rf /var/lib/dav/data/e2e-loss/*' 2>/dev/null;;
                     *) AR=127.0.0.1:2223:winscp:winscp123:$1; RR=$R; HR="$H";; esac
          rm -rf "${HR:?}"; mkdir -p "$HR"; chmod 777 "$HR"; }
  soon() { settle; }
  here() { rm -rf "${X:?}/l"; mkdir -p "$X/l"; }
  # both <name> <content> : it is on one of the two sides, complete
  both() { [ "$(cat "$HR/$1" 2>/dev/null)" = "$2" ] || [ "$(cat "$X/l/$1" 2>/dev/null)" = "$2" ]; }

  if part names; then
  echo "== losses: names that Windows does not have"
  for p in sftp scp ftp dav; do
    far $p; here; echo A > "$X/l/a:x.txt"; echo B > "$X/l/b:x.txt"; echo C > "$X/l/c\\x.txt"; mkdir "$X/l/dir:one"; echo D > "$X/l/dir:one/10:30.txt"; echo "the server's" > "$HR/x.txt"; echo "the server's" > "$HR/30.txt"; soon
    gui WINSCP_AUTOCONNECT=$AR $ACC WINSCP_UITEST="nav|left|$X/l;nav|right|$RR;selectall|left;move|left;waitidle;queueprint"
    chk "$p: moving names with \":\" and \"\\\\\": each arrives under its own, the server's files are untouched, nothing is in neither place" \
        "[ \"\$(cat $HR/x.txt)\$(cat $HR/30.txt)\" = \"the server'sthe server's\" ] && both 'a:x.txt' A && both 'b:x.txt' B && both 'c\\x.txt' C && both 'dir:one/10:30.txt' D"
  done
  far sftp; here; echo new > "$X/l/10:30.txt"; echo "the server's" > "$H/30.txt"; soon
  gui $AC WINSCP_DIALOG_ACCEPT=synchronize,checklist WINSCP_UITEST="nav|left|$X/l;nav|right|$R;sync|left"; chk "Synchronize: the same" "[ \"\$(cat $H/30.txt)\" = \"the server's\" ] && [ \"\$(cat '$H/10:30.txt')\" = new ]"
  far sftp; echo old > "$H/a:x.txt"; echo "the server's" > "$H/x.txt"; soon
  gui $AC WINSCP_UITEST="nav|right|$R;select|right|a:x.txt;edit|right;wait|300;editappend|mine;editsave;wait|800"; chk "the editor saves the file it opened" "[ \"\$(cat $H/x.txt)\" = \"the server's\" ] && grep -q mine '$H/a:x.txt'"
  for p in ftp scp; do
    far $p; here; echo mine > "$X/l/"$'x\r\nDELE victim.txt'; echo ok > "$X/l/fine.txt"; echo precious > "$HR/victim.txt"; echo "the server's" > "$HR/x"; soon
    gui WINSCP_AUTOCONNECT=$AR WINSCP_DIALOG_ACCEPT=copy FREESCP_ASK=Yes WINSCP_UITEST="nav|left|$X/l;nav|right|$RR;selectall|left;move|left;waitidle;queueprint"
    chk "$p: a line break in a name is no command: refused, the file stays, the others are moved" \
        "[ \"\$(cat $HR/victim.txt)\$(cat $HR/x)\" = \"preciousthe server's\" ] && [ \$(ls $X/l | grep -c DELE) = 1 ] && [ -f $HR/fine.txt ] && [ ! -e $X/l/fine.txt ] && ghas 'failed' && ghas 'contains a line break' && [ \$(find $HR -mindepth 1 -print0 | tr -dc '\\0' | wc -c) = 3 ]"
  done
  fi

  if part backslash; then
  echo "== losses: a backslash in a name is a part of the name"
  # tree <dir> : every file in it with its content, in one line. (The conditions are in single quotes: eval must not see the backslashes.)
  tree() { (cd "$1" && find . -type f | LC_ALL=C sort | while IFS= read -r f; do printf '%s=%s; ' "$f" "$(cat "$f")"; done); }
  same() { [ "$(tree "$1")" = "$2" ] || { echo "$1 is now: $(tree "$1")" >> "$OUT"; false; }; }
  # on the server: such files and directories, and what they would be if "\" divided a path; on this side: the files they would hit then
  bs() { far $1; mkdir -p "$HR/d/in" "$HR/d\\in" "$HR/..\\up"; echo one > "$HR/c\\x.txt"; echo two > "$HR/..\\..\\evil.txt"; echo three > "$HR/d\\in/f\\g"; echo four > "$HR/..\\up/..\\h"; echo other > "$HR/d/in/other"; chmod -R a+rwX "$HR"
         here; mkdir -p "$X/l/a/b/c" "$X/l/a/b/up"; for f in evil.txt a/evil.txt a/h a/b/h a/b/c/x.txt; do echo mine > "$X/l/$f"; done; soon; }
  THERE='./..\..\evil.txt=two; ./..\up/..\h=four; ./c\x.txt=one; ./d/in/other=other; ./d\in/f\g=three; '
  GOT='./a/b/..\..\evil.txt=two; ./a/b/..\up/..\h=four; ./a/b/c/x.txt=mine; ./a/b/c\x.txt=one; ./a/b/d/in/other=other; ./a/b/d\in/f\g=three; ./a/b/h=mine; ./a/evil.txt=mine; ./a/h=mine; ./evil.txt=mine; '
  for p in sftp scp ftp dav; do
    bs $p; AP="WINSCP_AUTOCONNECT=$AR"; NB="hidden|1;nav|left|$X/l/a/b;nav|right|$RR"
    gui $AP $ACC WINSCP_UITEST="$NB;selectall|right;copy|right;waitidle;queueprint"
    chk "$p: downloaded under their names, into the directory chosen and nowhere else" 'same "$X/l" "$GOT" && same "$HR" "$THERE"'
    echo kept > "$X/l/a/b/c\\x.txt"; echo kept > "$X/l/a/b/..\\..\\evil.txt"; KEPT="$(tree "$X/l")"
    gui $AP $ACC "FREESCP_ASK=No;No" WINSCP_UITEST="$NB;select|right|*x.txt,*evil.txt;copy|right;waitidle"
    chk "$p: the question names the file itself; No keeps it" 'grep -aqF "c\\x.txt" "$GO" && ghas "already contains file" && same "$X/l" "$KEPT"'
    rm -rf "$X/l/a/b/d" "$X/l/a/b/c" "$X/l/a/b/h" "$X/l/a/b/up"      # (now the way back, into a directory with such a name)
    gui $AP $ACC WINSCP_UITEST="hidden|1;nav|left|$X/l/a/b;nav|right|$RR/d\\in;selectall|left;move|left;waitidle;queueprint"
    chk "$p: moved to the server, into a directory with one in its name" 'same "$HR" "./..\\..\\evil.txt=two; ./..\\up/..\\h=four; ./c\\x.txt=one; ./d/in/other=other; ./d\\in/..\\..\\evil.txt=kept; ./d\\in/..\\up/..\\h=four; ./d\\in/c\\x.txt=kept; ./d\\in/d\\in/f\\g=three; ./d\\in/f\\g=three; " && [ -z "$(ls -A "$X/l/a/b")" ]'
    case $p in ftp) O="$FTP";; dav) O="$DAV";; *) O="$SSH proto=$p";; esac
    run $O -- "ls|$RR" 'rm|d\in' 'rename|c\x.txt|n\y'
    chk "$p: \"d\\in\" deleted: that directory, not \"in\" in \"d\"; another one renamed" '[ $RC -eq 0 ] && same "$HR" "./..\\..\\evil.txt=two; ./..\\up/..\\h=four; ./d/in/other=other; ./n\\y=one; "'
  done
  bs sftp; NB="hidden|1;nav|left|$X/l/a/b;nav|right|$R"; MINE="$(tree "$X/l")"
  gui $AC WINSCP_UITEST="hidden|1;nav|right|$R;select|right|*evil.txt;edit|right;editappend|mine;editsave;waitidle"
  chk "the editor: saved where it was" 'until_true 5 "grep -q mine \"\$H/..\\\\..\\\\evil.txt\"" && [ $(find "$H" -type f | wc -l) = 5 ] && same "$X/l" "$MINE"'
  bs sftp; rm -rf "$X/l/a/b/"*
  gui $AC WINSCP_DIALOG_ACCEPT=synchronize,checklist WINSCP_DIALOG_SET="synchronize.local=1" WINSCP_UITEST="$NB;sync|left"
  chk "Synchronize: here" 'same "$X/l/a/b" "$THERE"'
  rm "$X/l/a/b/c\\x.txt"; echo newer > "$X/l/a/b/d\\in/f\\g"; echo add > "$X/l/a/b/..\\up/n\\w"
  python3 -c 'import os,sys,time; os.utime(sys.argv[1], (time.time() + 60,) * 2)' "$X/l/a/b/d\\in/f\\g"
  gui $AC WINSCP_DIALOG_ACCEPT=synchronize,checklist WINSCP_DIALOG_SET="synchronize.remote=1;synchronize.delete=1" WINSCP_UITEST="$NB;sync|left"
  chk "...and there: changed, new, deleted" 'same "$H" "./..\\..\\evil.txt=two; ./..\\up/..\\h=four; ./..\\up/n\\w=add; ./d/in/other=other; ./d\\in/f\\g=newer; "'
  # interrupted, and continued
  far sftp; here; mkdir "$X/l/s"; echo mine > "$X/l/big"; echo mine > "$X/l/big.filepart"; BIG='..\big'; head -c 3000000 /dev/urandom > "$H/$BIG"; chmod a+r "$H/$BIG"; soon
  ( "$C" $SSH -- "set|speed=300" "get|$R/$BIG|$X/l/s" > /dev/null 2>&1 & P=$!; until_true 20 '[ $(sz "$X/l/s/$BIG.filepart") -gt 200000 ]'; kill -9 $P ) 2>/dev/null
  PART=$(sz "$X/l/s/$BIG.filepart"); rm -f "$LOG"; WINSCP_SESSIONLOG=1 tmo 60 "$C" $SSH -- "get|$R/$BIG|$X/l/s" > "$OUT" 2>&1; RC=$?
  chk "a download that was interrupted ($PART bytes) goes on" '[ $RC -eq 0 ] && [ $PART -gt 200000 ] && [ $PART -lt 3000000 ] && grep -aq "Resuming file transfer" "$LOG" && cmp -s "$H/$BIG" "$X/l/s/$BIG" && [ "$(cat "$X/l/big" "$X/l/big.filepart" | tr -d "\n")" = minemine ] && [ $(ls -A "$X/l/s" | wc -l) = 1 ]'
  fi

  if part long; then
  echo "== losses: long paths"
  N=$(printf 'n%.0s' $(seq 50)); far sftp; here; D="$H"; L="$X/l"
  for i in 1 2 3 4 5 6 7 8; do D="$D/$N$i"; mkdir "$D"; echo "deep $i" > "$D/f$i.txt"; done; soon; rm -rf "$X/cwd"; mkdir "$X/cwd"
  (cd "$X/cwd" && gui $AC WINSCP_DIALOG_ACCEPT=copy WINSCP_UITEST="nav|left|$X/l;nav|right|$R;selectall|right;move|right;waitidle;queueprint")
  chk "moved from the server: all of it is where it was to go" "[ \$(find $X/l -name 'f?.txt' | wc -l) = 8 ] && [ -z \"\$(ls -A $X/cwd)\" ] && [ -z \"\$(ls $H)\" ]"
  gui $AC WINSCP_DIALOG_ACCEPT=copy WINSCP_UITEST="nav|left|$X/l;nav|right|$R;selectall|left;move|left;waitidle;queueprint"
  chk "...and back" "[ \$(find $H -name 'f?.txt' | wc -l) = 8 ] && [ -z \"\$(ls $X/l)\" ]"
  fi

  if part two; then
  echo "== losses: two files of one name at once"
  far sftp; rm -rf "$X/d1" "$X/d2" "$X/t"; mkdir "$X/d1" "$X/d2" "$X/t"; head -c 6000000 /dev/zero | tr '\0' A > "$X/d1/same.bin"; head -c 5000000 /dev/zero | tr '\0' B > "$X/d2/same.bin"
  gui $AC WINSCP_UITEST="nav|right|$R;activate|right;clipurls|$X/d1/same.bin|$X/d2/same.bin;press|Ctrl+V;waitidle;queueprint"
  chk "pasted into a server: the first one, complete; the other one is named" "cmp -s $X/d1/same.bin $H/same.bin && ghas 'several files with the same name' && ghas 'd2/same.bin'"
  gui WINSCP_UITEST="nav|left|$X/t;activate|left;clipurls|$X/d1/same.bin|$X/d2/same.bin;press|Ctrl+V;waitidle"; chk "...into a local directory" "cmp -s $X/d1/same.bin $X/t/same.bin && ghas 'several files with the same name'"
  lx 'rm -rf /tmp/e2e-loss; mkdir -m 777 /tmp/e2e-loss; echo 1 > /tmp/e2e-loss/A.txt; echo 2 > /tmp/e2e-loss/a.TXT'
  gui $AC WINSCP_UITEST="setxfer|case=lower;nav|left|$X/t;go|right|/tmp/e2e-loss;select|right|A.txt, a.TXT;xfer|right;waitidle;queueprint;setxfer|defaults"
  chk "names that the settings make equal: refused, nothing is mixed" "ghas 'would become the same file' && [ ! -e $X/t/a.txt ]"
  fi

  if part links; then
  echo "== losses: links"
  links() { here; rm -rf "$X/out"; mkdir -p "$X/l/top/real" "$X/out/deep"; echo ext > "$X/out/deep/ext.txt"; echo r > "$X/l/top/real/r.txt"; ln -s "$X/out" "$X/l/top/lnk"; ln -s . "$X/l/top/self"; }
  far sftp; links; gui $AC WINSCP_DIALOG_ACCEPT=copy WINSCP_UITEST="nav|left|$X/l;nav|right|$R;selectall|left;move|left;waitidle;queueprint"
  chk "a moved directory with a link in it: what the link points to is copied, and stays here" "[ \"\$(cat $X/out/deep/ext.txt)\$(cat $H/top/lnk/deep/ext.txt)\" = extext ] && [ -f $H/top/real/r.txt ] && [ ! -e $X/l/top/real ] && [ -L $X/l/top/lnk ] && [ ! -e $H/top/self ] && ghas 'top=skipped'"
  for p in sftp scp; do
    lx 'rm -rf /tmp/e2e-loss; mkdir -m 777 -p /tmp/e2e-loss/w/top /tmp/e2e-loss/out; cd /tmp/e2e-loss; echo ext > out/ext.txt; echo f > w/top/f.txt; ln -s ../../out w/top/dl; ln -s ../out w/tl; chown -R winscp w out'; here
    gui WINSCP_AUTOCONNECT=127.0.0.1:2223:winscp:winscp123:$p WINSCP_DIALOG_ACCEPT=copy WINSCP_UITEST="nav|left|$X/l;go|right|/tmp/e2e-loss/w;selectall|right;move|right;waitidle;queueprint"
    [ $p = sftp ] || { chk "scp: ...there the server follows it: what it points to has arrived, and is still there" "[ -f $X/l/tl/ext.txt ] && [ -f $X/l/top/dl/ext.txt ] && [ -f $X/l/top/f.txt ] && [ \"\$(lx 'ls /tmp/e2e-loss/out')\" = ext.txt ]"; continue; }
    chk "$p: a link to a directory on the server is not transferred: it is not deleted, and not \"done\"" "[ \"\$(lx 'cd /tmp/e2e-loss; ls out; readlink w/tl; readlink w/top/dl' | tr '\n' ,)\" = 'ext.txt,../out,../../out,' ] && [ -f $X/l/top/f.txt ] && ghas 'tl=skipped' && ghas 'top=skipped'"
  done
  fi

  if part must; then
  echo "== losses: what must not be replaced without a question"
  prot() { lx 'rm -rf /tmp/e2e-loss; mkdir -m 777 /tmp/e2e-loss; cd /tmp/e2e-loss; echo protected > cfg.txt; ln cfg.txt hard.txt; chmod 444 cfg.txt'; here; echo mine > "$X/l/cfg.txt"; }
  state() { lx 'cd /tmp/e2e-loss; cat cfg.txt hard.txt; stat -c "%U %a %h" cfg.txt' | tr '\n' ,; }
  prot; gui $AC WINSCP_DIALOG_ACCEPT=copy "FREESCP_ASK=Yes;Skip" WINSCP_UITEST="nav|left|$X/l;go|right|/tmp/e2e-loss;selectall|left;xfer|left;waitidle;queueprint"
  chk "a write-protected file of somebody else: asked whether to delete it; Skip leaves it" "[ '$(state)' = 'protected,protected,root 444 2,' ] && ghas '^.ask. .*Delete' && ghas 'cfg.txt=skipped'"
  prot; gui $AC WINSCP_DIALOG_ACCEPT=copy "FREESCP_ASK=Yes;Delete" WINSCP_UITEST="nav|left|$X/l;go|right|/tmp/e2e-loss;selectall|left;xfer|left;waitidle;queueprint"; chk "...Delete replaces it" "[ '$(state | cut -d, -f1,2)' = 'mine,protected' ]"
  prot; gui $AC WINSCP_UITEST="go|right|/tmp/e2e-loss;select|right|cfg.txt;edit|right;wait|300;editappend|mine;editsave;wait|1000;say"; chk "the editor does not do it by itself, and says so" "[ '$(state)' = 'protected,protected,root 444 2,' ] && ghas 'cannot be overwritten'"
  far sftp; soon; rm -f "$X/o"; ( for _ in $(seq 300); do grep -aq '^.paths.' "$X/o" 2>/dev/null && break; sleep 0.1; done; echo precious > "$H/new.txt" ) &
  tmo 60 env $AC WINSCP_UITEST="nav|right|$R;activate|right;paths;wait|3500;newfile|new.txt;newfile|other.txt" "$APP" > "$X/o" 2>&1; wait $!; cp "$X/o" "$OUT"
  chk "New File asks the server whether there is one" "[ \"\$(cat $H/new.txt)\" = precious ] && [ -f $H/other.txt ]"
  lx 'rm -rf /tmp/e2e-loss'
  fi

  if part local; then
  echo "== losses: local files"
  here; rm -rf "$X/t"; mkdir -p "$X/t" "$X/l/dir"; echo x > "$X/l/f.txt"; echo y > "$X/l/dir/g.txt"; ln -s g.txt "$X/l/dir/l"; chmod 750 "$X/l/dir"; touch -t 200101010101 "$X/l/f.txt" "$X/l/dir/g.txt"; mkdir "$X/t/dir"; echo z > "$X/t/dir/old.txt"
  gui WINSCP_DIALOG_ACCEPT=copy FREESCP_ASK=Yes WINSCP_UITEST="nav|left|$X/l;nav|right|$X/t;selectall|left;move|left;waitidle;queueprint"
  chk "moving on this computer keeps times and links; into a directory that exists" "[ ! $X/t/f.txt -nt $APP ] && [ \"\$(date -r $X/t/f.txt +%Y)\$(date -r $X/t/dir/g.txt +%Y)\" = 20012001 ] && [ \"\$(readlink $X/t/dir/l)\" = g.txt ] && [ -f $X/t/dir/old.txt ] && [ -z \"\$(ls $X/l)\" ]"
  if [ "$(id -u)" != 0 ]; then
    far sftp; here; mkdir "$X/l/sub" "$H/sub"; echo 1 > "$X/l/sub/a.txt"; echo server > "$H/sub/s.txt"; chmod 000 "$X/l/sub"; soon
    gui $AC WINSCP_DIALOG_ACCEPT=synchronize,checklist WINSCP_DIALOG_SET="synchronize.delete=1" WINSCP_UITEST="nav|left|$X/l;nav|right|$R;sync|left"
    chk "a directory that cannot be read is an error, not an empty one: Synchronize" "[ -f $H/sub/s.txt ] && ghas 'Error' && ! ghas 'No differences'"
    gui $AC WINSCP_DIALOG_ACCEPT=copy FREESCP_ASK=Yes WINSCP_UITEST="nav|left|$X/l;nav|right|$R;select|left|sub;xfer|left;waitidle;queueprint"; chk "...a transfer" "! ghas 'sub=done'"; chmod 755 "$X/l/sub"
  fi

  two() { rm -rf "${X:?}/a" "${X:?}/b"; mkdir -p "$X/a" "$X/b"; }
  two; echo precious > "$X/a/b"; ln -s b "$X/a/lnk"; ln "$X/a/b" "$X/a/hard"
  gui WINSCP_UITEST="nav|left|$X/a;select|left|lnk;rename|left|b"
  chk "a link is not given the name of the file it points to" "[ \"\$(cat $X/a/b)\" = precious ] && [ -L $X/a/lnk ] && [ ! -L $X/a/b ]"
  gui WINSCP_DIALOG_ACCEPT=moveto WINSCP_DIALOG_SET="moveto.name=b" WINSCP_UITEST="nav|left|$X/a;select|left|lnk;moveto|left"
  chk "...nor by Move To" "[ \"\$(cat $X/a/b)\" = precious ] && [ -L $X/a/lnk ] && [ ! -L $X/a/b ]"
  gui WINSCP_UITEST="nav|left|$X/a;select|left|hard;rename|left|b;rename|left|HARD"; chk "a second name of one file is not lost; another case of a name is a new name" "[ \"\$(cat $X/a/b)\" = precious ] && ls $X/a | grep -qx HARD"
  two; echo new > "$X/a/x.txt"; rm -f "$X/o"; ( for _ in $(seq 300); do grep -aq '^.paths.' "$X/o" 2>/dev/null && break; sleep 0.1; done; echo precious > "$X/b/x.txt" ) &
  tmo 60 env WINSCP_DIALOG_ACCEPT=copy FREESCP_ASK=No WINSCP_UITEST="nav|left|$X/a;nav|right|$X/b;paths;wait|2500;select|left|x.txt;xfer|left;waitidle;queueprint" "$APP" > "$X/o" 2>&1; wait $!; cp "$X/o" "$GO"; cp "$X/o" "$OUT"
  chk "a file that has come since the panel was read is asked about" "[ \"\$(cat $X/b/x.txt)\" = precious ] && ghas '^.ask. '"
  two; mkdir -p "$X/a/tree/x/y"; ln -s nowhere "$X/a/tree/l"; ln -s "$X/a" "$X/b/alias"; T0="$(find "$X/a" | sort)"
  for d in "$X/a" "$X/b/alias"; do gui WINSCP_DIALOG_ACCEPT=copy FREESCP_ASK=Yes WINSCP_UITEST="nav|left|$X/a;nav|right|$d;select|left|tree;move|left;waitidle;queueprint"
    chk "a directory moved to where it is (${d##*/}): refused, all of it stays" "[ \"\$(find $X/a | sort)\" = \"\$T0\" ] && ! ghas 'tree=done'"; done
  mkdir "$X/a/tree/into"; echo f > "$X/a/tree/f"; T0="$(find "$X/a" | sort)"
  for how in xfer move; do gui WINSCP_DIALOG_ACCEPT=copy FREESCP_ASK=Yes WINSCP_UITEST="nav|left|$X/a;nav|right|$X/a/tree/into;select|left|tree;$how|left;waitidle;queueprint"
    chk "...into itself ($how)" "[ \"\$(find $X/a | sort)\" = \"\$T0\" ] && ghas 'the target are the same'"; done
  if [ "$(uname)" = Darwin ]; then
    two; echo new > "$X/a/File.txt"; echo precious > "$X/b/file.txt"
    gui WINSCP_DIALOG_ACCEPT=copy FREESCP_ASK=No WINSCP_UITEST="nav|left|$X/a;nav|right|$X/b;select|left|File.txt;xfer|left;waitidle;queueprint"
    chk "\"File.txt\" over \"file.txt\", one file on a Mac's disk: asked" "[ \"\$(cat $X/b/file.txt)\" = precious ] && ghas '^.ask. '"
    gui FREESCP_ASK=No WINSCP_UITEST="nav|left|$X/b;activate|left;clipurls|$X/a/File.txt;press|Ctrl+V;waitidle;queueprint"
    chk "...pasted from another program" "[ \"\$(cat $X/b/file.txt)\" = precious ] && ghas '^.ask. '"
    what() { for f in "$1"/*; do [ ! -f "$f" ] || echo "$(head -c 1 "$f")$(wc -c < "$f" | tr -d ' ')"; done; }
    # what the server tells apart and the disk does not. (In the container's own /tmp: the directories shared with the Mac do not tell it, either)
    for pair in 'caf\303\251.bin cafe\314\201.bin' '\303\204b.bin \303\244b.bin'; do
      set -- $pair; here; lx "rm -rf /tmp/e2e-loss; mkdir -m 777 /tmp/e2e-loss; cd /tmp/e2e-loss; head -c 30000000 /dev/zero | tr '\\0' A > \"\$(printf '$1')\"; head -c 20000000 /dev/zero | tr '\\0' B > \"\$(printf '$2')\"; chmod 666 *"
      gui $AC WINSCP_DIALOG_ACCEPT=copy FREESCP_ASK=No WINSCP_UITEST="nav|left|$X/l;go|right|/tmp/e2e-loss;selectall|right;move|right;waitidle;queueprint"
      chk "two files of the server that are one name here ($(printf "$1") $(printf "$2")), moved: both contents are still somewhere" \
          "[ \"\$({ what $X/l; lx \"\$(declare -f what); what /tmp/e2e-loss\"; } | sort -u | tr '\n' ,)\" = A30000000,B20000000, ]"
    done
    here; lx 'rm -rf /tmp/e2e-loss; mkdir -m 777 /tmp/e2e-loss; cd /tmp/e2e-loss; echo server > "$(printf "cafe\314\201.txt")"; echo s2 > "$(printf "\303\244b.txt")"; chmod 666 *'
    echo local > "$X/l/$(printf 'caf\303\251.txt')"; echo l2 > "$X/l/$(printf '\303\204b.txt')"; touch -t 202001010101 "$X/l"/*
    gui $AC WINSCP_DIALOG_ACCEPT=synchronize,checklist WINSCP_DIALOG_SET="synchronize.delete=1" WINSCP_UITEST="nav|left|$X/l;go|right|/tmp/e2e-loss;activate|right;sync|right"
    chk "Synchronize with \"Delete files\": what was downloaded under another spelling of its name is not deleted" "[ \"\$(cat $X/l/* | sort | tr '\n' ,)\" = s2,server, ] && [ \$(ls $X/l | wc -l) = 2 ]"
    sleep 1; for f in "$X/l"/*; do echo newer > "$f"; done; touch -t 203001010101 "$X/l"/*
    gui $AC WINSCP_DIALOG_ACCEPT=synchronize,checklist WINSCP_UITEST="nav|left|$X/l;go|right|/tmp/e2e-loss;activate|left;sync|left"
    chk "...uploaded, they do not become two files on the server" "[ \"\$(lx 'cat /tmp/e2e-loss/*' | tr '\n' ,)\" = newer,newer, ]"
    lx 'rm -rf /tmp/e2e-loss'
  fi
  fi

  if part edited; then
  echo "== losses: files edited in another application"
  # outside <commands after opening> : opens f.txt; its copy is changed (ed) as soon as "[paths]" is written
  outside() { rm -f "$X/o"; tmo 90 env $AC WINSCP_IDLE_MS=600000 WINSCP_UITEST="go|right|$R;select|right|f.txt;activate|right;press|F3;$1" "$APP" > "$X/o" 2>&1 & local b=$! p; for _ in $(seq 400); do grep -aq '^.paths.' "$X/o" && break; sleep 0.05; done
              p="$(sed -n 's/^.open. //p' "$X/o")"; [ -z "$p" ] || echo "my work" > "$p"; wait $b; cp "$X/o" "$GO"; cp "$X/o" "$OUT"; }
  far sftp; echo original > "$H/f.txt"; soon; outside "connect|127.0.0.1:2224:jumper:jump456:sftp;paths;wait|3500;queueprint;closewindow"
  chk "saved while another tab is shown: uploaded, over its own session" "[ \"\$(cat $H/f.txt)\" = 'my work' ] && [ ! -e $DATA/jumphome/f.txt ]"
  far sftp; echo original > "$H/f.txt"; soon; outside "dropsession;paths;wait|4000;queueprint"; chk "saved after the connection was lost: uploaded over a new one" "[ \"\$(cat $H/f.txt)\" = 'my work' ]"
  # an editor that deletes the file, and writes a new one a moment later; and then once more
  far sftp; echo original > "$H/f.txt"; soon; rm -f "$X/o"
  ( for _ in $(seq 400); do grep -aq '^.paths.' "$X/o" 2>/dev/null && break; sleep 0.05; done; p="$(sed -n 's/^.open. //p' "$X/o")"; [ -n "$p" ] || exit 0; rm "$p"; sleep 1.5; echo first > "$p"; sleep 3.5; cat "$H/f.txt" > "$X/first"; echo second > "$p" ) &
  tmo 90 env $AC WINSCP_IDLE_MS=600000 WINSCP_UITEST="go|right|$R;select|right|f.txt;activate|right;press|F3;paths;wait|10000;queueprint;closewindow" "$APP" > "$X/o" 2>&1; wait $!; cp "$X/o" "$GO"; cp "$X/o" "$OUT"
  chk "an editor that deletes the file and writes a new one later: both saves are uploaded, without an error" "[ \"\$(cat $X/first)\" = first ] && [ \"\$(cat $H/f.txt)\" = second ] && ! ghas 'not on the server'"
  lx 'rm -rf /tmp/e2e-loss; mkdir -m 755 /tmp/e2e-loss; echo original > /tmp/e2e-loss/f.txt'; R0=$R; R=/tmp/e2e-loss; outside "paths;wait|4000;queueprint;closewindow"; R=$R0
  chk "it cannot be uploaded: a message with the place of the copy, and a question before leaving" "ghas 'was saved in the editor, but it is not on the server' && ghas 'could not be uploaded'"
  lx 'rm -rf /tmp/e2e-loss'; for p in ftp dav sftp; do far $p; rm -rf "${HR:?}"; done; sclean; unset QT_QPA_PLATFORM WINSCP_NO_AUTOLOGIN
  fi
fi

#==============================================================================================
# For the sections with somebody at the keyboard: their directories, the same in each. $1: the section
keyboard() {
  X="${W:?}/$1"; SH="$X/shots"; rm -rf "$X"; mkdir -p "$X" "$SH"; H="$DATA/sshhome/e2e-$1"; R=/config/e2e-$1
  atkeys "$X"
  far() { rm -rf "${H:?}"; mkdir -p "$H/docs" "$H/web"; for i in 1 2 3 4 5 6; do echo "file $i" > "$H/file$i.txt"; done; chmod -R 777 "$H"; }
  there() { login; printf '%s\n' "until @127.0.0.1 –"; goto right "$R"; printf '%s\n' "until ${R##*/} "; }
}
if want keys; then
  # parts: question marked 20 deleting changing meanwhile local place find keys defaults properties synchronize encrypted
  keyboard keys
  # the server's key is known: the question about it is what `hostkey` is for
  run $SSH -- ls; [ "${E2E_HAVE_KBDINT:-0}" = 1 ] && run port=2231 user=twofa pass=pw-secret "answers=pw-secret|246810" -- ls

  if part question; then
  echo "== keys: a question while a transfer waits for its answer"
  far
  { there; cat; } > "$X/ask" <<K
clickrow file1.txt
key F5
until Download
key Return
untilqueue 1
clickrow file1.txt
key F5
until Download
key Return
until Confirm
where
allmenus
wait 1500
lag
key Esc
untilqueue 2
queue
K
  kb < "$X/ask"; chk "a transfer in the queue: the window lives on, Esc answers" "kend && has 'window=<Confirm>' && has '^.queue. Cancelled=1 Completed=1'"
  if [ "${E2E_HAVE_KBDINT:-0}" = 1 ]; then
    # a login with a one-time code has one connection: the transfer holds the engine while it asks
    KR="$DATA/kbroot/e2e-keys"; rm -rf "$KR"; mkdir -p "$KR"; echo one > "$KR/file1.txt"; echo two > "$KR/file2.txt"; mkdir -p "$X/big"; [ -f "$X/big/big.bin" ] || head -c 700000000 /dev/zero > "$X/big/big.bin"
    { login 2231 twofa pw-secret; printf '%s\n' "until Server prompt" "type pw-secret" "key Tab" "type 246810" "key Return" "until @127.0.0.1 –"; goto right /e2e-keys; sed '1,/^until e2e-keys /d' "$X/ask"; printf '%s\n' status "clickrow file2.txt" "key F5" "until Download" "key Return" "untilqueue 3" queue; } > "$X/ask1"
    kb < "$X/ask1"; chk "on the session itself, with the menus opened meanwhile (it hung for ever): Esc answers, no error is reported, the next one works" "kend && has 'window=<Confirm>' && has '^.allmenus. ' && has '^.queue. Cancelled=1 Completed=2'"
    { sed '/^clickrow file1/,$d' "$X/ask1"; goto left "$X/big"; printf '%s\n' "clickrow big.bin" "key F5" "until Upload" "key Return" "wait 500" queue lag allmenus lag queue; } > "$X/long"
    kb < "$X/long"; chk "a menu opened during a long transfer on the session itself does not wait for its end ($(nth lag 2))" "kend && [ \"\$(nth lag 2 | cut -d' ' -f1)\" -lt 1000 ] && has '^.queue. [0-9]*%=1'"
    rm -rf "${KR:?}" "$X/big"
  else skip "the server with one-time codes is not available (asyncssh)"; fi
  fi

  if part marked; then
  echo "== keys: what is marked and what is focused (Commander)"
  far; { there; cat; } <<K | kb
key Down*3
key Ins*2
key Up*3
list
key Home
key End
key PgUp
key Down
key Space
list
key Space
key End
key Space
key Shift+Up*2
list
key F5
until Download
text
key Esc
key F6
until Download
text
key Esc
key F9
until Properties
text
key Esc
key F8
wait 200
text
key Esc
wait 100
where
K
  chk "the arrows, Home, End and the Page keys leave the marks alone; Insert marks and goes on, Space marks" \
    "[ \"\$(nth list 1)\" = '.., docs, >web, *file1.txt, *file2.txt, file3.txt, file4.txt, file5.txt, file6.txt' ] && [ \"\$(nth list 2)\" = '.., *>docs, web, *file1.txt, *file2.txt, file3.txt, file4.txt, file5.txt, file6.txt' ]"
  chk "Shift marks what it passes, and adds to the marks" "[ \"\$(nth list 3)\" = '.., docs, web, *file1.txt, *file2.txt, file3.txt, *>file4.txt, *file5.txt, *file6.txt' ]"
  chk "F5, F6, F9 and F8 are about the five marked files" "kend && [ \$(n '5 files\|5 selected files\|5 items') -ge 4 ] && has '^.text.*Download 5 files' && has '^.text.*Download and delete 5 files' && has '^.text.*delete 5 selected files'"
  chk "Escape is No" "[ \"\$(nth where 1)\" = 'window=<e2e-keys – winscp@127.0.0.1 – FreeSCP> focus=right panel <file4.txt>' ] && [ \$(ls $H | wc -l) = 8 ]"
  { there; cat; } <<K | kb
clickrow file2.txt
list
key Down
list
clickrow file1.txt
clickrow ^file3.txt
clickrow ^..
key Down*2
list
clickrow file2.txt
clickrow +file5.txt
list
press file3.txt
list
release
list
key Ctrl+A
clickempty
list
clickrow file6.txt
clickrow ^file5.txt
clickrow ?file5.txt
key Esc
list
clickrow ?file1.txt
key Esc
list
panel right
press ..
dragto file1.txt
release
list
key Ctrl+Shift+L
key Home
type file4
key Esc
list
clickrow file1.txt
clickrow ^file2.txt
press file1.txt
dragto file4.txt
release
list
K
  chk "a click marks one file, and the next arrow key takes that back" "[ \"\$(nth list 1)\" = '.., docs, web, file1.txt, *>file2.txt, file3.txt, file4.txt, file5.txt, file6.txt' ] && [ \"\$(nth list 2)\" = '.., docs, web, file1.txt, file2.txt, >file3.txt, file4.txt, file5.txt, file6.txt' ]"
  chk "Ctrl+click adds, and those marks stay; \"..\" is never marked" "[ \"\$(nth list 3)\" = '.., docs, >web, *file1.txt, file2.txt, *file3.txt, file4.txt, file5.txt, file6.txt' ]"
  chk "Shift+click marks from the last click on" "[ \"\$(nth list 4)\" = '.., docs, web, file1.txt, *file2.txt, *file3.txt, *file4.txt, *>file5.txt, file6.txt' ]"
  chk "a marked file pressed keeps the marks (it may be dragged) until the button is up" "[ \"\$(nth list 5)\" = '.., docs, web, file1.txt, *file2.txt, *>file3.txt, *file4.txt, *file5.txt, file6.txt' ] && [ \"\$(nth list 6)\" = '.., docs, web, file1.txt, file2.txt, *>file3.txt, file4.txt, file5.txt, file6.txt' ]"
  chk "a click beside the files takes all marks away" "! nth list 7 | grep -q '[*]'"
  chk "right-click: on a marked file the marks stay, on another one it is the only one" "[ \"\$(nth list 8)\" = '.., docs, web, file1.txt, file2.txt, file3.txt, file4.txt, *>file5.txt, *file6.txt' ] && [ \"\$(nth list 9)\" = '.., docs, web, *>file1.txt, file2.txt, file3.txt, file4.txt, file5.txt, file6.txt' ]"
  chk "the mouse drawn from beside the files marks what it passes" "[ \"\$(nth list 10)\" = '>.., *docs, *web, *file1.txt, file2.txt, file3.txt, file4.txt, file5.txt, file6.txt' ]"
  chk "typing goes to a file and marks nothing" "[ \"\$(nth list 11)\" = '.., docs, web, file1.txt, file2.txt, file3.txt, >file4.txt, file5.txt, file6.txt' ]"
  chk "dragging marked files does not mark others" "[ \"\$(nth list 12)\" = '.., docs, web, *>file1.txt, *file2.txt, file3.txt, file4.txt, file5.txt, file6.txt' ]"
  kset panels/explorerSelection true
  { there; cat; } <<K > "$X/exp"
key Down*3
list
key Shift+Down
key Ctrl+Down*2
key Ctrl+Space
list
key Home
list
key Down
key Insert
list
K
  kb < "$X/exp"; chk "\"Explorer-style selection: Mouse and Keyboard\": the marks follow the focus" \
    "kend && [ \"\$(nth list 1)\" = '.., docs, web, *>file1.txt, file2.txt, file3.txt, file4.txt, file5.txt, file6.txt' ] && [ \"\$(nth list 2)\" = '.., docs, web, *file1.txt, *file2.txt, file3.txt, *>file4.txt, file5.txt, file6.txt' ] && ! nth list 3 | grep -q '[*]'"
  kclean
  { there; cat; } <<K | kb
clickrow file2.txt
key Down
key F2
key Ctrl+A
type x.txt
key Return
untilrow x.txt
list
clickrow file1.txt
clickrow ^file2.txt
clickrow ^x.txt
key F2
where
key Esc
key Ctrl+R
list
key Ctrl+Alt+E
K
  chk "F2: the focused file, not the one clicked before; of several marked ones the focused one" "[ -f $H/x.txt ] && [ -f $H/file2.txt ] && [ ! -e $H/file3.txt ] && nth where 1 | grep -q 'rename <x.txt .sel:x.>'"
  chk "marks and focus stay when the directory is read again" "[ \"\$(nth list 2)\" = '.., docs, web, *file1.txt, *file2.txt, file4.txt, file5.txt, file6.txt, *>x.txt' ]"
  fi

  if part 20; then
  echo "== keys: 20,000 files"
  python3 - "$X/many" <<'PY'
import os, sys
os.mkdir(sys.argv[1])
for i in range(20000): open("%s/f%05d.%s" % (sys.argv[1], i, "txt" if i % 2 else "log"), "w").close()
PY
  mkdir "$X/copies"
  { goto right "$X/copies"; goto left "$X/many"; cat; } <<K | kb
untilrow f19999.txt
lag
timed Ctrl+A
count
timed Down
timed Ctrl+Shift+L
timed Ctrl+*
timed Ctrl+Shift+L
key Down
timed Alt++
count
timed Ctrl+*
count
timed Ins
timed Shift+Down
key Ctrl+Shift+L
key Ctrl++
until Select
key Ctrl+A
type *.txt
key Return
count
lag
clickrow f00100.log
clickrow +f01099.txt
key F5
until Copy
key Return
untilqueue 1000
wait 300
lag
count
K
  chk "each of Select All, Invert, same extension, select by mask, Insert, Shift in well under a second ($(sed -n 's/^.timed \(.*\)/[\1/p' "$OUT" | tr '\n' ' ')longest $(nth lag 2))" \
    "kend && [ \"\$(nth count 1)\" = '20000 of 20001 marked' ] && [ \"\$(nth count 2)\" = '10000 of 20001 marked' ] && [ \"\$(nth count 4)\" = '10000 of 20001 marked' ] && [ \"\$(sed -n 's/^.timed .*[]] \([0-9]*\) ms/\1/p' $OUT | sort -n | tail -1)\" -lt 700 ] && [ \"\$(nth lag 2 | cut -d' ' -f1)\" -lt 1000 ]"
  chk "1,000 files copied: each loses its mark, the window stays usable (longest $(nth lag 3))" "[ \"\$(nth count 5)\" = '0 of 20001 marked' ] && [ \$(ls $X/copies | wc -l) = 1000 ] && [ \"\$(nth lag 3 | cut -d' ' -f1)\" -lt 2000 ]"
  rm -rf "$X/many" "$X/copies"
  fi

  if part deleting; then
  echo "== keys: deleting with a progress window"
  far; N=1500; [ "$(uname)" = Darwin ] || N=9000; many "$H/big" $N; H0=$R; R=$R/big
  { there | sed '$d'; cat; } <<K > "$X/del"
untilrow $N.txt
key Ctrl+A
key F8
wait 200
where
click Yes
until Deleting
K
  { cat "$X/del"; cat; } <<K | kb
wait 300
text
lag
click Cancel
until cancelled
text
key Return
gone cancelled
count
lag
K
  LEFT=$(ls "$H/big" | wc -l | tr -d ' ')
  chk "Cancel while deleting: it stops, says how much was done, the rest ($LEFT) is there and still marked" \
    "kend && [ $LEFT -gt 0 ] && [ $LEFT -lt $N ] && has \"The operation was cancelled. \$((N-LEFT)) of $N item(s) were deleted\" && has '^.count. $LEFT of $((LEFT+1)) marked'"
  chk "the window lives on meanwhile (longest $(nth lag 2))" "[ \"\$(nth lag 2 | cut -d' ' -f1)\" -lt 1000 ]"
  # (a runner of CI deletes 1,500 before the second question is there)
  
  rm -rf "$H/big"; many "$H/big" $N
  { cat "$X/del"; cat; } <<K | kb
closemain
until close FreeSCP
where
key Esc
until Deleting
closemain
until close FreeSCP
key Return
wait 15000
mark still here
K
  LEFT=$(ls "$H/big" | wc -l | tr -d ' ')
  chk "closing FreeSCP meanwhile asks; Escape goes on, OK stops and closes ($LEFT files left)" "has '^.where. window=<.*> focus=.*<OK> default=<OK>' && ! has 'still here\|TIMEOUT\|HANG' && [ $LEFT -gt 0 ] && [ $LEFT -lt $N ]"
  R=$H0
  # the connection is cut in the middle of it
  far; many "$H/big" 1000; CP=$(freeport); python3 "$(dirname "$0")/e2e/cutfwd.py" $CP 2223 60000 > "$X/cut.log" 2>&1 & CUT=$!; sleep 1
  run port=$CP user=winscp pass=winscp123 -- ls; kill $CUT; wait $CUT 2>/dev/null; python3 "$(dirname "$0")/e2e/cutfwd.py" $CP 2223 60000 > "$X/cut.log" 2>&1 & CUT=$!; sleep 1
  { login $CP; printf '%s\n' "until @127.0.0.1 –"; goto right "$H0/big"; cat; } <<K | kb
until big 
untilrow 1000.txt
key Ctrl+A
key F8
wait 200
click Yes
until connection to the server was lost
text
key Return
until big 
wait 1500
count
K
  kill $CUT; wait $CUT 2>/dev/null; LEFT=$(ls "$H/big" | wc -l | tr -d ' ')
  chk "the connection is lost while deleting: it is said, and after reconnecting the rest ($LEFT) is there, marked" "kend && grep -q CUT $X/cut.log && [ $LEFT -gt 0 ] && [ $LEFT -lt 1000 ] && has '^.count. $LEFT of $((LEFT+1)) marked'"
  far; mkdir "$H/ro" "$H/rw"; echo x > "$H/ro/inside.txt"; echo y > "$H/rw/other.txt"; chmod 777 "$H/rw"; chmod 555 "$H/ro"
  { there; cat; } <<K | kb
clickrow ro
clickrow ^rw
clickrow ^file1.txt
key F8
wait 200
key Tab
wait 0
click Yes
until could not be
text
key Return
gone could not be
list
K
  chk "what cannot be deleted is named, with the reason, and stays marked" "kend && has '1 of 3 item(s) could not be deleted: ro.n' && has 'ermission denied' && [ -f $H/ro/inside.txt ] && [ ! -e $H/rw ] && [ ! -e $H/file1.txt ] && has '^.list. .., docs, [*]*>*ro, web, >*file2.txt' && has '[*]>*ro'"
  chmod 777 "$H/ro"
  fi

  if part changing; then
  echo "== keys: properties and moving with a progress window"
  far; many "$H/tree/a" 700; many "$H/tree/b" 700; chmod -R 755 "$H/tree"
  { there; cat; } <<K > "$X/props"
clickrow tree
key F9
until Properties
click recursive
click octal
key Ctrl+A
type 0751
key Return
until Setting
K
  { cat "$X/props"; cat; } <<K | kb
click Cancel
until cancelled
text
key Return
K
  N1=$(find "$H/tree" -perm 0751 | wc -l | tr -d ' ')
  chk "properties of everything in a directory: Cancel ($N1 of 1403 were changed)" "kend && [ $N1 -gt 0 ] && [ $N1 -lt 1403 ]"
  { cat "$X/props"; cat; } <<K | kb
until e2e-keys
status
lag
K
  chk "...and to its end" "kend && has 'Properties changed for 1 of 1' && [ \$(find $H/tree -perm 0751 | wc -l) = 1403 ]"

  far; for i in 1 2 3 4 5 6; do echo "there $i" > "$H/docs/file$i.txt"; done; rm "$H/docs/file6.txt"; chmod -R 777 "$H"
  state() { (cd "$H" && cat file?.txt 2>/dev/null; echo -; cat docs/file?.txt) | tr '\n' ,; }
  { there; cat; } <<K > "$X/mv"
clickrow file1.txt
clickrow +file6.txt
key Shift+F6
until Move
type docs
key Return
until QMessageBox
where
text
K
  { cat "$X/mv"; cat; } <<K | kb
click No
until QMessageBox
click No to All
until could not be
text
key Return
K
  chk "moving onto files that exist asks for each: No, and No to All - both sides are as they were, the free one has moved" \
    "kend && has 'No to All' && has '5 of 6 item(s) could not be moved' && [ \"\$(state)\" = 'file 1,file 2,file 3,file 4,file 5,-,there 1,there 2,there 3,there 4,there 5,file 6,' ]"
  echo "file 6" > "$H/file6.txt"; rm "$H/docs/file6.txt"
  { cat "$X/mv"; cat; } <<K | kb
click Yes
until QMessageBox
key Esc
until cancelled
text
key Return
K
  chk "Yes for one, then Cancel: that one has been replaced, nothing else touched" "kend && has '1 of 6 item(s) were moved' && [ \"\$(state)\" = 'file 2,file 3,file 4,file 5,file 6,-,file 1,there 2,there 3,there 4,there 5,' ]"

  fi

  if part meanwhile; then
  # a file saved in another program meanwhile: the window lives on, Cancel works, and the file is uploaded afterwards
  far; N=1500; [ "$(uname)" = Darwin ] || N=9000; many "$H/big" $N; echo v1 > "$H/zz.txt"; kset panels/doubleClick 0; rm -rf "$X/tmp"; mkdir -p "$X/tmp"
  ( for _ in $(seq 600); do F="$(find "$X/tmp" "$KH" -path '*open*' -name zz.txt 2>/dev/null | head -1)"; [ -n "$F" ] && [ "$(ls "$H/big" 2>/dev/null | wc -l)" -lt $((N - 20)) ] && break; sleep 0.1; done; [ -z "$F" ] || echo v2 > "$F" ) & SAVES=$!
  { there; cat; } <<K | kb TMPDIR="$X/tmp"
clickrow !zz.txt
wait 1500
clickrow big
key F8
wait 200
click Yes
until Deleting
lag
wait 1500
lag
click Cancel
until cancelled
key Return
wait 4000
K
  wait $SAVES; kclean; LEFT=$(ls "$H/big" 2>/dev/null | wc -l | tr -d ' ')
  chk "a file saved in another program while files are deleted: the window does not wait (longest $(nth lag 2)), Cancel works ($LEFT left), it is uploaded" "kend && [ \"\$(nth lag 2 | cut -d' ' -f1)\" -lt 1000 ] && [ $LEFT -gt 0 ] && [ \"\$(cat $H/zz.txt)\" = v2 ]"
  fi

  if part local; then
  echo "== keys: local files go to the recycle bin"
  TR="$X/trash"; rm -rf "$TR"
  { goto left "$X/loc"; cat; } <<K > "$X/tr"
clickrow a.txt
clickrow ^dir
key F8
wait 200
where
text
K
  loc() { rm -rf "$X/loc" "$TR"; mkdir -p "$X/loc/dir/sub"; for i in a b c; do echo $i > "$X/loc/$i.txt"; done; echo deep > "$X/loc/dir/sub/deep.txt"; ln -s ../../loc "$X/loc/dir/lnk"; }
  filesin() { (cd "$1" 2>/dev/null && find . -type f | sort | tr '\n' ' '); }
  loc; { cat "$X/tr"; cat; } <<K | kb
click Yes
until e2e
untilnorow a.txt
status
list
K
  sed -i.bak 's/^until e2e$//' "$X/tr"
  chk "F8: the question says so; they are there with what is in them" "has 'move 2 selected files to recycle bin' && [ \"\$(filesin $X/loc)\" = './b.txt ./c.txt ' ] && [ \"\$(filesin $TR)\" = './a.txt ./dir/sub/deep.txt ' ]"
  loc; { goto left "$X/loc"; cat; } <<K | kb
clickrow a.txt
clickrow ^dir
key Shift+Delete
wait 200
text
click Yes
untilnorow a.txt
status
K
  chk "Shift+Delete: for good, the question says that; a link in it is deleted, not what it points to" "kend && has 'delete 2 selected files?' && [ \"\$(filesin $X/loc)\" = './b.txt ./c.txt ' ] && [ ! -e $TR ]"
  loc; { cat "$X/tr"; cat; } <<K > "$X/none"
click Yes
until recycle bin
wait 200
where
text
K
  { cat "$X/none"; echo "key Esc"; echo "wait 500"; echo list; } | kb FREESCP_TRASH=none
  chk "a disk without one: it is said and asked, No is the default, Escape deletes nothing" "kend && has 'could not be moved to the recycle bin' && has 'default=<No>' && has 'permanently' && [ \"\$(filesin $X/loc)\" = './a.txt ./b.txt ./c.txt ./dir/sub/deep.txt ' ]"
  { cat "$X/none"; echo "click Yes"; echo "untilnorow a.txt"; } | kb FREESCP_TRASH=none
  chk "...Yes deletes them" "kend && [ \"\$(filesin $X/loc)\" = './b.txt ./c.txt ' ]"
  kset panels/deleteToTrash false; loc; { cat "$X/tr"; cat; } <<K | kb
click Yes
untilnorow a.txt
K
  chk "Preferences > Panels > Local turns it off" "kend && has 'delete 2 selected files?' && [ ! -e $TR ] && [ \"\$(filesin $X/loc)\" = './b.txt ./c.txt ' ]"; kclean
  if [ "$(uname)" != Darwin ]; then
    loc; { cat "$X/tr"; printf '%s\n' "click Yes" "untilnorow a.txt"; } | kb FREESCP_TRASH=system
    chk "the desktop's own (in a home directory of ours)" "kend && [ -f $KH/.local/share/Trash/files/a.txt ] && [ -f $KH/.local/share/Trash/info/a.txt.trashinfo ] && [ \"\$(filesin $X/loc)\" = './b.txt ./c.txt ' ]"
  fi
  fi

  if part place; then
  echo "== keys: the place in the list"
  far; many "$H/docs/long" 300; mkdir "$H/docs/long/zz"; chmod 777 "$H/docs/long/zz"; echo x > "$H/docs/long/zz/inside.txt"
  for side in right left; do
    [ $side = right ] && T=$H/docs/long || { rm -rf "$X/loc"; many "$X/loc/long" 300; mkdir "$X/loc/long/zz"; touch "$X/loc/long/zz/inside.txt"; T=$X/loc/long; }
    { [ $side = right ] && { there; printf '%s\n' "clickrow docs" "key Return" "untilrow long"; } || goto left "$X/loc"; cat; } <<K | kb
clickrow long
key Return
untilrow 0299.txt
place
clickrow zz
key Return
untilrow inside.txt
key Backspace
untilrow zz
place
clickrow 0200.txt
key F8
wait 200
click Yes
untilnorow 0200.txt
place
clickrow 0210.txt
clickrow +0214.txt
key F8
wait 200
click Yes
untilnorow 0214.txt
place
clickrow 0220.txt
key F2
key Ctrl+A
type 0220b.txt
key Return
untilrow 0220b.txt
place
key F7
until folder
type 0150dir
key Return
untilrow 0150dir
place
key Shift+F4
until file
type 0250new.txt
key Return
untilrow 0250new.txt
place
key Ctrl+R
wait 300
place
key Backspace
untilrow long
key Backspace
untilrow ..
wait 200
place
K
    chk "$side: Backspace focuses the directory one comes from" "kend && [ \"\$(nth place 2 | cut -d, -f1)\" = '<zz> seen' ] && nth place 9 | grep -q '<docs> seen\|<loc> seen'"
    chk "$side: after deleting, the next file - the list does not go to its beginning" "[ \"\$(nth place 3 | cut -d, -f1)\" = '<0201.txt> seen' ] && [ \"\$(nth place 4 | cut -d, -f1)\" = '<0215.txt> seen' ] && ! nth place 4 | grep -q 'first <[.][.]>'"
    chk "$side: what was renamed, a new directory, a new file" "[ \"\$(nth place 5 | cut -d, -f1)\" = '<0220b.txt> seen' ] && [ \"\$(nth place 6 | cut -d, -f1)\" = '<0150dir> seen' ] && [ \"\$(nth place 7 | cut -d, -f1)\" = '<0250new.txt> seen' ] && [ -f $T/0250new.txt ] && [ -d $T/0150dir ] && [ ! -e $T/0214.txt ]"
    chk "$side: Refresh changes nothing" "[ \"\$(nth place 7)\" = \"\$(nth place 8)\" ]"
  done
  fi

  if part find; then
  echo "== keys: Find Files, Login, errors"
  far; { there; cat; } <<K | kb
key Alt+F7
until Find
key Ctrl+A
type file*
key Return
until Find
untillabel file(s) found
text
where
key Return
gone Find
where
K
  chk "Enter starts the search, once; then Enter on a result shows it in the panel" "kend && has '6 file(s) found' && has '^.where. window=<Find.*QTableView.* default=<Focus>' && [ \"\$(nth where 1 | sed 's/.*QTableView# <\(file.*txt\)>.*/\1/')\" = \"\$(nth where 2 | sed 's/.*right panel <\(.*\)>.*/\1/')\" ]"
  { cat; } <<K | kb
where
key Ctrl+N
until Login
where
type 127.0.0.1
key Tab
key Ctrl+A
type 1
key Tab
type nobody
key Tab
type s3cret
key Return
until QMessageBox
key Return
until Login
text
key Esc
gone Login
text
mark again
key Ctrl+N
until Login
click host
key Ctrl+A
type 127.0.0.1
key Tab
key Ctrl+A
type 2223
key Tab
type winscp
key Tab
type wrong
key Return
until Password
text
type winscp123
key Return
until @127.0.0.1 –
title
K
  chk "Login without sites: the keyboard is in the host name" "has '^.where. window=<Login> focus=QLineEdit#host'"
  chk "a login that failed: the dialog is there again with what was typed; the log does not open" "kend && [ \"\$(grep -a '^.text.' $OUT | sed -n 1p | grep -c '{127.0.0.1}.*{nobody}.*{s3cret}')\" = 1 ] && ! nth text 2 | grep -q 'Connecting to 127.0.0.1'"
  chk "a wrong password: it says so, whose, and where; the right one logs in" "has 'did not accept the password of winscp@127.0.0.1' && has '^.title. config – winscp@127.0.0.1'"
  LONG=$(printf 'n%.0s' $(seq 300))
  { there; cat; } <<K | kb
clickrow file1.txt
key F2
key Ctrl+A
type $LONG
key Return
until Error renaming
text
key Return
clickrow file1.txt
key F2
key Ctrl+A
type file2.txt
key Return
until QMessageBox
text
key Esc
until e2e-keys
status
key Shift+F4
until file
type a/b
key Return
until QMessageBox
text
key Return
list
K
  chk "Rename and New File that do not work: a window with the reason" "kend && nth text 1 | grep -q \"Error renaming file 'file1.txt' to 'nnnn\" && nth text 2 | grep -q 'already exists. Overwrite' && [ -z \"\$(nth status 1)\" ] && nth text 3 | grep -q 'cannot contain' && [ \"\$(cat $H/file1.txt $H/file2.txt | tr '\n' ,)\" = 'file 1,file 2,' ]"
  LONGD="$X/$(printf 'directory-with-a-long-name-%.0s' 1 2 3 4 5)end"; mkdir -p "$LONGD"
  { cat; } <<K | kb
openmenu Files
menu
key Esc
openmenu Commands
menu
key Esc
openmenu Commands>Queue
menu
key Esc
tip Refresh
tip Find files
$(login)
until @127.0.0.1 –
$(goto right "$R")
until e2e-keys 
clickrow file1.txt
openmenu Files
menu
key Esc
openmenu Commands
menu
key Esc
$(goto left "$LONGD")
wait 200
text
K
  chk "without a session and without a file the commands that need them are gray" "nth menu 1 | grep -q -- '-Open | -Edit | -Edit With | .*-Copy.* | -Move.* | -Duplicate.* | -Delete | -Rename' && nth menu 2 | grep -q -- 'Compare Directories | Synchronize[^|]* | -Keep Remote.*-Open Terminal' && nth menu 3 | grep -q -- '-Execute Now | -Suspend | -Resume | -Cancel .*| -Suspend All | -Resume All | -Delete All Completed | Go To'"
  chk "...with them they are not" "nth menu 4 | grep -q '^New | Open | Edit | Edit With' && nth menu 5 | grep -q '| Synchronize.* | Keep Remote' && nth menu 5 | grep -q '| Open Terminal |'"
  if [ "$(uname)" = Darwin ]; then chk "hints name the keys of a Mac's keyboard" "has '^.tip. Refresh (⌘R)' && has '^.tip. Find files (⌥F7)'"; else chk "hints name the keys" "has '^.tip. Refresh (Ctrl+R)'"; fi
  chk "a long path is shortened at its beginning" "kend && has '^.text.* | …[^|]*directory-with-a-long-name-end | '"
  fi

  if part keys; then
  echo "== keys: the keys of WinSCP"
  far; { there; cat; } <<K | kb
mark New Tab
key Ctrl+T
until Login
key Esc
key Ctrl+N
until Login
key Esc
mark filter
key Ctrl+Alt+F
until Filter
key Esc
key Ctrl+Alt+P
until Preferences
key Esc
mark paths
key Alt+F1
wait 200
where
key Esc
wait 200
where
key Alt+F2
wait 200
key Esc
wait 200
where
mark editor
clickrow file1.txt
key F4
until file1.txt
type X
key Esc
until QMessageBox
text
key Esc
until file1.txt
key F10
until QMessageBox
click Discard
until e2e-keys
clickrow file2.txt
key F4
until file2.txt
key Esc
until e2e-keys
mark close
key Ctrl+W
until FreeSCP
gone @127.0.0.1
title
$(login)
until @127.0.0.1 –
key Ctrl+Shift+D
gone @127.0.0.1
title
K
  chk "Ctrl+T, Ctrl+Alt+F, Ctrl+Alt+P open what they do in WinSCP" "kend"
  chk "Alt+F1 and Alt+F2: the paths of the left and the right panel" "nth where 1 | grep -qv 'panel' && nth where 2 | grep -q 'left panel' && nth where 3 | grep -q 'right panel'"
  chk "the editor closes with Escape and F10, after asking if it was changed" "has '^.text. .*was modified. Save the changes' && [ \"\$(cat $H/file1.txt)\" = 'file 1' ]"
  chk "Ctrl+W and Ctrl+Shift+D close the tab" "[ \"\$(nth title 1)\$(nth title 2)\" = FreeSCPFreeSCP ]"
  kset interface/explorer true; { login; cat; } <<K | kb
until @127.0.0.1 –
key Ctrl+L
where
key Esc
where
key Alt+D
where
K
  chk "Explorer: Ctrl+L$([ "$(uname)" = Darwin ] || echo ' and Alt+D') go to the address bar, Escape back to the list" "kend && nth where 1 | grep -q 'QComboBox.*sel:/config' && nth where 2 | grep -q 'panel <' $([ "$(uname)" = Darwin ] || echo "&& nth where 3 | grep -q 'QComboBox.*sel:/config'")"; kclean
  for e in false true; do
    sclean() { if [ "$(uname)" = Darwin ]; then defaults delete "${DOM:?}" >/dev/null 2>&1; else rm -f "${HOME:?}/.config/${ORG:?}/WinSCP.conf"; fi; true; }; sclean
    env QT_QPA_PLATFORM=offscreen WINSCP_NO_AUTOLOGIN=1 WINSCP_UITEST="setting|interface/explorer|$e" "$APP" >/dev/null 2>&1; env QT_QPA_PLATFORM=offscreen WINSCP_NO_AUTOLOGIN=1 WINSCP_UITEST="clashes" "$APP" > "$OUT" 2>&1; sclean
    chk "no key is used twice, no letter of a menu either (Explorer: $e)" "has '^.clashes. keys=<>' && has '^.clashes. mnemonics=<>'"
  done
  fi

  if part defaults; then
  echo "== keys: defaults and small things"
  far; mkdir "$H/ro"; chmod 555 "$H/ro"; { there; cat; } <<K | kb
clickrow file1.txt
clickrow ^docs
key F5
until Download
key Return
untilqueue 2
$(goto left "$X")
clickrow script
key F5
until Upload
key Ctrl+A
type ro
key Return
until QMessageBox
key Return
untilqueue 3
queue
wait 17000
queue
K
  chk "completed transfers leave the queue after 15 seconds, failed ones stay" "[ \"\$(nth queue 1)\" = 'Completed=2 Error=1' ] && [ \"\$(nth queue 2)\" = Error=1 ]"
  chmod 777 "$H/ro"
  { there; cat; } <<K | kb
key F7
until Create folder
where
type plain
key Return
untilrow plain
key F7
until Create folder
type private
click setRights
click octal
key Ctrl+A
type 0700
click same
key Return
untilrow private
key F7
until Create folder
text
type next
key Return
untilrow next
key F7
until Create folder
type bad
click octal
key Ctrl+A
type 98
key Return
until QMessageBox
text
key Return
key Esc
panel left
key F7
until Create folder
text
type here
key Return
untilrow here
K
  chk "Create folder: with permissions, kept for the next time when that is wanted; for a local one without" \
    "kend && [ \$(perm $H/plain) != 700 ] && [ \$(perm $H/private) = 700 ] && [ \$(perm $H/next) = 700 ] && [ ! -e $H/bad ] && has 'must be three or four octal digits' && [ -d $KH/here ] && ! nth text 3 | grep -q 'Attributes\|permissions'"
  { there; cat; } <<K > "$X/hist"
key Ctrl++
until Select
key Ctrl+A
type file*.txt
key Return
key Ctrl++
until Select
key Ctrl+A
type *5.txt
key Return
key Ctrl+Alt+F
until Filter
where
key Down
where
key Down
where
key Esc
clickrow file1.txt
key F5
until Download
key Ctrl+A
type $X/there-once
key Esc
key F5
until Download
key Ctrl+A
type $X
key Return
wait 500
clickrow file2.txt
key F5
until Download
key Ctrl+A
type $KH
key Return
wait 500
clickrow file3.txt
key F5
until Download
key Down
key Down
where
key Esc
K
  kb < "$X/hist"
  chk "masks are remembered, the last one first, in every dialog with a mask" "kend && nth where 2 | grep -q '[*]5.txt' && nth where 3 | grep -q 'file[*].txt'"
  chk "so are target directories; not those of a dialog that was cancelled" "nth where 4 | grep -q \"<$X[ >]\" && ! nth where 4 | grep -q there-once"
  { there; printf '%s\n' "key Alt+F7" "until Find" "where" "key Down" "where"; } | KEEP=1 kb
  chk "...also after a restart, in Find Files" "kend && nth where 2 | grep -q '[*]5.txt'"
  fi

  if part properties; then
  echo "== keys: Properties > Checksum"
  far; echo deep > "$H/docs/deep.txt"; { there; cat; } <<K | kb
clickrow file1.txt
key F9
until Properties
key Ctrl+Tab
click calculate
until separate shell session
key Return
until Properties
wait 1500
text
key Esc
clickrow file2.txt
clickrow ^docs
key F9
until Properties
text
key Esc
K
  sum() { (sha256sum "$1" 2>/dev/null || shasum -a 256 "$1") | cut -d' ' -f1; }
  chk "the checksum of a file is the right one" "kend && has \"{\$(sum $H/file1.txt)}\""
  gui() { tmo 120 env QT_QPA_PLATFORM=offscreen WINSCP_NO_AUTOLOGIN=1 "$@" "$APP" > "$OUT" 2>&1; }
  gui WINSCP_AUTOCONNECT=127.0.0.1:2223:winscp:winscp123:scp WINSCP_DIALOG_SHOTS=$SH "WINSCP_DIALOG_SET=properties.algorithm=sha-256;properties.calculate=1" WINSCP_DIALOG_DUMP=1 WINSCP_UITEST="nav|right|$R;selectall|right;props|right"
  chk "of several and of what is in directories, over SCP" "has 'checksums=.*deep.txt $(sum $H/docs/deep.txt)' && has 'checksums=.*file6.txt $(sum $H/file6.txt)'"
  fi

  if part synchronize; then
  echo "== keys: Synchronize only the selected files"
  sy() { far; rm -rf "$X/sy"; mkdir -p "$X/sy/docs" "$X/sy/web"; for i in 1 2 7 8; do echo "local $i" > "$X/sy/file$i.txt"; done; echo l > "$X/sy/docs/l.txt"; echo l > "$X/sy/web/l.txt"; echo r > "$H/docs/r.txt"; echo r > "$H/web/r.txt"
         touch -t 202001010101 "$X/sy/file2.txt"; chmod -R 777 "$H"; find "$H" -name '*.txt' -exec touch -t 202101010101 {} +; touch "$X/sy/file1.txt"; }
  { there; goto left "$X/sy"; cat; } <<K > "$X/syk"
clickrow file1.txt
clickrow ^file7.txt
clickrow ^docs
panel right
clickrow file3.txt
panel left
key Ctrl+S
until Synchronize
click remote
click mirror
click delete
K
  sy; { cat "$X/syk"; cat; } <<K | kb
click selectedOnly
click preview
key Return
until completed
text
key Return
K
  chk "selected in one panel or the other: transferred, and deleted, even with Mirror and Delete files; everything else stays as it is" \
    "kend && [ \"\$(cd $H && cat file1.txt file2.txt file4.txt file5.txt file6.txt file7.txt | tr '\n' ,)\" = 'local 1,file 2,file 4,file 5,file 6,local 7,' ] && [ ! -e $H/file3.txt ] && [ ! -e $H/file8.txt ] && [ \$(ls $H/docs) = l.txt ] && [ \$(ls $H/web) = r.txt ]"
  sy; { cat "$X/syk"; cat; } <<K | kb
text
click localDir
key Ctrl+A
type $X
text
key Esc
key Ctrl+Shift+L
panel right
key Ctrl+Shift+L
key Ctrl+S
until Synchronize
text
K
  chk "...not offered without a selection, nor for other directories" "kend && nth text 1 | grep -q 'Selected files only[]]' && nth text 2 | grep -q 'Selected files only -' && nth text 3 | grep -q 'Selected files only -'"

  { there; goto left "$X/sy"; cat; } <<K > "$X/syl"
panel right
key Ctrl+S
until Synchronize
click local
click mirror
click delete
click preview
key Return
until QMessageBox
text
key Return
K
  rm -rf "$X/trash"; sy; kb < "$X/syl"
  chk "what Synchronize deletes here goes to the recycle bin" "kend && [ ! -e $X/sy/file7.txt ] && [ \"\$(cat $X/trash/file7.txt $X/trash/file8.txt | tr '\n' ,)\" = 'local 7,local 8,' ] && [ -f $X/sy/file3.txt ]"
  sy; kb FREESCP_TRASH=none < "$X/syl"
  chk "...without one it is said, and they stay" "kend && has 'could not be deleted.*no recycle bin' && [ -f $X/sy/file7.txt ] && [ -f $X/sy/file8.txt ]"
  fi

  if part encrypted; then
  echo "== keys: a file that is not encrypted, in a session that encrypts files"
  EK=00112233445566778899aabbccddeeff0123456789abcdeffedcba9876543210
  far; echo "plain on the server" > "$H/plain.txt"; mkdir "$H/dir"; echo "plain in a directory" > "$H/dir/in.txt"; chmod -R 777 "$H"
  mkdir -p "$X/enc/dir"; for f in plain.txt secret.txt dir/in.txt; do echo "new $f" > "$X/enc/$f"; done
  run $SSH encryptkey=$EK -- "put|$X/enc/secret.txt|$R"; settle
  KPRE=";savesite|enc|127.0.0.1:2223:winscp:winscp123||||$R|$X/enc;siteopts|enc|encryptKey=$EK"
  up() { printf '%s\n' "panel left" "clickrow $1" "key F5" "until Upload" "key Return" "until Confirm" "text" "click ${3:-Yes}" "untilqueue $2"; }
  { cat; up plain.txt 1; up secret.txt 2; up dir 3; echo queue; } <<K | kb
key Ctrl+N
until Login
type enc
key Return
until e2e-keys –
untilrow plain.txt
K
  chk "the question says that the file stays as it is, not encrypted - only where that is so" "kend && nth text 1 | grep -q 'plain.txt.*existing file is not encrypted on the server, and stays so' && nth text 2 | grep -q 'secret.txt' && ! nth text 2 | grep -q 'not encrypted' && nth text 3 | grep -q 'in.txt.*not encrypted on the server'"
  settle
  chk "...and it is so" "[ \"\$(cat $H/plain.txt)\$(cat $H/dir/in.txt)\" = 'new plain.txtnew dir/in.txt' ] && ! grep -rq 'new secret' $H && [ \$(ls $H | wc -l) = 11 ]"
  kclean

  rm -rf "${H:?}"
  fi
fi

#==============================================================================================
if want background; then
  # parts: delete local minimize question once
  GO="$W/gui.out"; export QT_QPA_PLATFORM=offscreen WINSCP_NO_AUTOLOGIN=1
  AC="WINSCP_AUTOCONNECT=127.0.0.1:2223:winscp:winscp123:sftp"; SH="$W/shots"
  gui() { tmo 120 env "$@" "$APP" > "$GO" 2>&1; RC=$?; cp "$GO" "$OUT"; }
  ghas() { grep -aq -- "$1" "$GO"; }
  B="$DATA/sshhome/e2e-bg"; BL="$W/bg"
  # twelve files, a directory with one in it, and one that is not to be touched
  fill() { chmod -R u+rwX "$1" 2>/dev/null; rm -rf "${1:?}"; mkdir -p "$1/x-dir/in"; echo d > "$1/x-dir/in/d.txt"; for i in 01 02 03 04 05 06 07 08 09 10 11 12; do echo $i > "$1/x$i.txt"; done; echo k > "$1/keep.txt"; chmod -R 777 "$1"; }
  left() { ls "$1" | tr '\n' ' '; }
  ND="nav|right|/config/e2e-bg;select|right|x*"
  # (each file takes 100 ms: the window is there after half a second, and there is something left)
  SLOW="FREESCP_OPERATION_MS=100"

  if part delete; then
  echo "== background: a deletion that goes on in the queue"
  fill "$B"; gui $AC $SLOW WINSCP_UITEST="$ND;opbutton|Background;delete|right;say;waitidle;queuetext;untilsaid|deleted in the background.|9000;print|right"
  chk "Proceed in Background: the rest is an item of the queue, everything marked is gone, nothing else" \
    "[ $RC -eq 0 ] && ghas '^.opbutton. .*Deleting: Minimize,Background,Once' && ghas '^.say. [0-9]* item(s) are being deleted in the background' && ghas 'Delete/Completed' && ghas '^.untilsaid. said' && [ \"\$(left $B)\" = 'keep.txt ' ] && ! ghas 'x12.txt\$'"
  for p in "$SSH" "$SSH proto=scp" "$FTP"; do
    case "$p" in *ftp*) D="$DATA/ftphome/e2e-bg"; RD=/home/winscp/e2e-bg;; *) D="$B"; RD=/config/e2e-bg;; esac
    fill "$D"; run $p -- "ls|$RD" "qdelete|x01.txt,x02.txt,x-dir,gone.txt" "qwait|30" qlist
    chk "${p##*=}: files and a directory with something in it; a name that has gone meanwhile does no harm" "[ $RC -eq 0 ] && has '^Q 1 done delete .*e2e-bg ' && [ \"\$(left $D)\" = 'keep.txt x03.txt x04.txt x05.txt x06.txt x07.txt x08.txt x09.txt x10.txt x11.txt x12.txt ' ]"
  done
  fill "$B"; chmod 555 "$B/x-dir/in"; run $SSH -- "ls|/config/e2e-bg" "qdelete|x-dir,x01.txt" "qwait|30" qlist
  chk "one cannot be deleted: it is said, and the others are" "has '^Q 1 failed delete .*x-dir/in/d.txt' && has 'ermission denied' && [ -e $B/x-dir/in/d.txt ] && [ ! -e $B/x01.txt ]"
  fill "$B"; run $SSH -- "ls|/config/e2e-bg" "qenabled|0" "qdelete|x01.txt,x02.txt" "qcancel|1" "qenabled|1" "qwait|30" qlist
  chk "cancelled while it waits: nothing is deleted" "has '^Q 1 cancelled' && [ -e $B/x01.txt ] && [ -e $B/x02.txt ]"
  run $SSH -- "ls|/config/e2e-bg" "qenabled|0" "qdelete|x01.txt" "qconflicts|x01.txt,x02.txt|$W" "qenabled|1" "qwait|30"
  chk "a file that is going to be deleted is not downloaded meanwhile" "has '^CONFLICTS x01.txt\$'"
  chmod -R u+rwX "$B"; rm -rf "$B" "$DATA/ftphome/e2e-bg"
  fi

  if part local; then
  echo "== background: local files"
  fill "$BL"; gui $SLOW WINSCP_UITEST="nav|left|$BL;select|left|x*;opbutton|Background;delete|left|alt;waitidle;queuetext;print|left"
  chk "the same without a session" "[ $RC -eq 0 ] && ghas '^.opbutton. .*: Minimize,Background\$' && ghas 'Delete/Completed' && [ \"\$(left $BL)\" = 'keep.txt ' ]"
  fill "$BL"; gui $SLOW WINSCP_UITEST="nav|left|$BL;select|left|x*;stopwindow|700;delete|left|alt;print|left"
  chk "Cancel is still Cancel: the rest stays" "[ -e $BL/x12.txt ] && ghas 'was cancelled' && ! ghas 'in the background'"
  fill "$BL"; gui $SLOW WINSCP_UITEST="nav|left|$BL;select|left|x*;opbutton|Background;delete|left|alt;cancelxfer;waitidle;queuetext;print|left"
  chk "Cancel in the queue stops it at once, with nothing selected there" "ghas 'Delete/Cancelled' && [ -e $BL/x12.txt ]"
  fill "$BL"; gui $SLOW FREESCP_TRASH=none WINSCP_UITEST="nav|left|$BL;select|left|x*;opbutton|Background;delete|left;waitidle;untilsaid|Not all files|9000"
  chk "no recycle bin: nothing is deleted for good, and no file is handed on that has been refused" "[ \$(ls $BL | wc -l) -eq 14 ] && ghas 'Delete: [0-9]* item(s) could not be moved' && ghas 'Delete: [0-9]* item(s) could not be deleted' && [ \$(sed -n 's/.*Delete: \([0-9]*\) item(s) could not be.*/\1/p' $GO | paste -sd+ - | bc) -eq 13 ]"
  rm -rf "$BL"
  fi

  if part minimize; then
  echo "== background: Minimize, and the icon in the system tray"
  fill "$B"; gui $AC $SLOW WINSCP_DIALOG_SHOTS=$SH WINSCP_UITEST="$ND;opbutton|Minimize;delete|right;restore"
  chk "the progress window goes with the main window; the work goes on, and its end is notified" \
    "[ $RC -eq 0 ] && ghas '^.minimizer. minimized' && ghas '^.notification. Operation was completed' && ghas '^.restore. visible=1 minimized=0' && [ \"\$(left $B)\" = 'keep.txt ' ] && [ -s $SH/operation.png ]"
  gui FREESCP_TEST_TRAY=1 WINSCP_DIALOG_SET="preferences.minimizeToTray=1" WINSCP_DIALOG_ACCEPT=preferences WINSCP_UITEST="prefs;minimize;restore;minimize;prefs;restore"
  chk "Preferences > Window: to the tray, and back" "[ $RC -eq 0 ] && ghas '^.minimizer. tray' && ghas '^.minimize. visible=0 minimized=1' && ghas '^.restore. visible=1 minimized=0'"
  chk "a dialog brings the window back" "[ \$(grep -ac '^.minimizer. restored' $GO) = 2 ]"
  head -c 400000 /dev/urandom > "$B/big.bin"; mkdir -p "$BL"; rm -f "$BL"/*; settle
  gui $AC FREESCP_TEST_TRAY=1 WINSCP_UITEST="setting|window/minimizeToTray|true"
  gui $AC FREESCP_TEST_TRAY=1 WINSCP_UITEST="setxfer|speed=100;nav|left|$BL;nav|right|/config/e2e-bg;select|right|big.bin;xfer|right;minimize;quitevent;waitidle"
  chk "Quit while it is in the tray: asked about the transfers, as always" "ghas 'still some background transfers in queue' && ghas '^.quitevent. accepted=0 visible=1' && cmp -s $B/big.bin $BL/big.bin"
  defaults delete "$DOM" >/dev/null 2>&1; rm -rf "${HOME:?}/.config/$ORG"
  gui ${AC%sftp}scp FREESCP_OPERATION_MS=900 WINSCP_DIALOG_SET="properties.calculate=1" WINSCP_UITEST="nav|right|/config/e2e-bg;select|right|*.txt;opbutton||;props|right"
  chk "not from a dialog, which would stay and could be used meanwhile" "ghas '^.opbutton. .*checksum: \$'"
  gui WINSCP_UITEST="minimize;restore"; chk "a desktop without icons: minimized as always" "[ $RC -eq 0 ] && ghas '^.minimize. visible=1 minimized=1' && ghas '^.restore. visible=1 minimized=0'"
  for how in "" "|tray"; do
    fill "$B"; rm -rf "$BL"; mkdir -p "$BL"; defaults delete "$DOM" >/dev/null 2>&1; rm -rf "${HOME:?}/.config/$ORG"
    { until_true 40 "grep -aq '^.keepminimize. menu' $GO"; echo new > "$BL/new.txt"; } &
    : > "$GO"; gui $AC FREESCP_TEST_TRAY=1 WINSCP_KEEP_UNTIL="Upload  new.txt" WINSCP_KEEP_MS=40000 WINSCP_UITEST="nav|left|$BL;nav|right|/config/e2e-bg;keepminimize$how;keepuptodate;restore"; wait
    chk "Keep Remote Directory up to Date, minimized${how:+ to the tray}: it goes on watching" "[ $RC -eq 0 ] && ghas '^.keepminimize. menu=2' && ghas 'Upload  new.txt' && [ \"\$(cat $B/new.txt)\" = new ] && ghas '^.restore. visible=1' && $([ -z "$how" ] && echo '!') ghas 'minimizer. tray'"
  done
  rm -rf "$B" "$BL"
  fi

  if part question; then
  echo "== background: a question while it is minimized (by keyboard and mouse)"
  atkeys "$W/bgk"; mkdir -p "$W/bgk"
  fill "$B"; mkdir -p "$B/zz"; echo old > "$B/zz/x10.txt"; chmod -R 777 "$B"; settle
  { login; printf '%s\n' "until @127.0.0.1 –"; goto right /config/e2e-bg; printf '%s\n' "untilrow x01.txt" "clickrow x01.txt" "key Shift+Down*11" "key Shift+F6" "until Move" "type zz" "key Return" "until Moving" "click operationMinimize" "until already exists" "click No" "gone already exists" "until Moving" "mark back" "until could not be moved" "key Return" "gone could not" "where"; } > "$X/q" 
  kb FREESCP_OPERATION_MS=150 < "$X/q"
  chk "the question is in front, and can be answered; then the window of the operation is back" "kend && [ \$(ls $B/zz | wc -l) -eq 12 ] && [ \"\$(cat $B/zz/x10.txt)\" = old ] && [ -e $B/x10.txt ]"
  rm -rf "$B"
  fi

  if part once; then
  echo "== background: Once Finished"
  fill "$B"; gui $AC $SLOW WINSCP_UITEST="$ND;opbutton||1;delete|right;untilsaid|Connection was closed|9000;mainstatus"
  chk "Disconnect Session, when everything has been deleted" "[ $RC -eq 0 ] && ghas '^.untilsaid. said' && ! ghas \"protocol='SFTP-3'\" && [ \"\$(left $B)\" = 'keep.txt ' ]"
  fill "$B"; gui $AC $SLOW FREESCP_COUNTDOWN_MS=300 WINSCP_UITEST="$ND;opbutton||2;delete|right;untilsaid|Connection was closed|9000"
  chk "Sleep Computer: announced first" "ghas 'query. The computer is going to sleep' && ghas '^.power. sleep'"
  fill "$B"; gui $AC $SLOW WINSCP_UITEST="$ND;opbutton|Cancel|3;delete|right;mainstatus"
  chk "cancelled: the computer stays on, and the session open" "! ghas '^.power' && ! ghas 'going to be shut down' && ghas \"protocol='SFTP-3'\" && [ -e $B/x12.txt ]"
  fill "$B"; chmod 555 "$B/x-dir/in"; gui $AC $SLOW WINSCP_UITEST="$ND;opbutton||3;delete|right;untilsaid|Connection was closed|1500;mainstatus"; chmod -R u+rwX "$B"
  chk "one file could not be deleted: the computer stays on, and the session open" "! ghas '^.power' && ! ghas 'going to be shut down' && ghas \"protocol='SFTP-3'\" && [ ! -e $B/x12.txt ]"
  fill "$B"; head -c 300000 /dev/urandom > "$B/big.bin"; rm -rf "$BL"; mkdir -p "$BL"; settle
  gui $AC $SLOW WINSCP_UITEST="setxfer|speed=60;nav|left|$BL;nav|right|/config/e2e-bg;select|right|big.bin;xfer|right;select|right|x*;opbutton||1;delete|right;connect|127.0.0.1:2223:winscp:winscp123:scp;waitidle;untilsaid|Connection was closed|9000;mainstatus;tab|0;mainstatus"
  # (its tab, shown again, connects: the third login)
  chk "Disconnect Session is for the session of the operation, whichever is shown when its transfers have ended" "ghas \"protocol='SCP'\" && ghas '^.untilsaid. said' && [ \$(grep -ac 'Session started' $GO) = 3 ] && cmp -s $B/big.bin $BL/big.bin"
  rm -rf "$BL"
  rm -rf "$B"
  fi
fi

if want extensions; then
  # parts: add run remote
  GO="$W/gui.out"; export QT_QPA_PLATFORM=offscreen WINSCP_NO_AUTOLOGIN=1
  AC="WINSCP_AUTOCONNECT=127.0.0.1:2223:winscp:winscp123:sftp"; SH="$W/shots"
  gui() { tmo 120 env "$@" "$APP" > "$GO" 2>&1; RC=$?; cp "$GO" "$OUT"; }
  ghas() { grep -aq -- "$1" "$GO"; }
  X="$W/ext"; export FREESCP_EXTENSIONS="$X/installed"; RX="$DATA/sshhome/e2e-ext"
  fresh() { rm -rf "${X:?}"; mkdir -p "$X/l"; echo one > "$X/l/a.txt"; echo two > "$X/l/b ñ.txt"; defaults delete "$DOM" >/dev/null 2>&1; rm -rf "${HOME:?}/.config/$ORG"; }
  # writes down what it is given: each argument, and the files' contents
  cat > "$W/tell.sh" <<'K'
#!/bin/sh
# @name &Tell Arguments...
# @command sh "%EXTENSION_PATH%" %Mode% "%Text%" %Pause% -- !&
# @description Writes down what it is given
# @flag ShowResultsInMsgBox
# @shortcut Ctrl+Alt+Y
# @require WinSCP 6.0
# @option - -config group "Main"
# @option Mode -config dropdownlist "&Mode:" "-fast" "-fast=Quick one" "-slow=Slow one"
# @option Text -config -site textbox "&Text:" "none"
# @option Pause -config pausecheckbox

for a in "$@"; do printf '<%s>' "$a"; done
K
  sed 's/&Tell Arguments.../\&Ask First/; s/"%Text%"/"%Text%" "%Where%"/; s/^# @shortcut.*//; s/-config -site textbox.*/-run textbox "\&Text:" "none"/; s/^# @option Pause.*/# @option Where -run textbox "W\&here:" "!\/"/; s/ %Pause%//' "$W/tell.sh" > "$W/asks.sh"
  PREFS="WINSCP_DIALOG_ACCEPT=preferences,addextension,extension"
  added() { gui $PREFS WINSCP_DIALOG_SET="preferences.addExtension=1;addextension.extension=$1" WINSCP_UITEST="prefs;custommenu|left"; }

  if part add; then
  echo "== extensions: added, configured and removed in Preferences > Commands"
  fresh; gui $PREFS WINSCP_DIALOG_SHOTS=$SH WINSCP_DIALOG_SET="preferences.addExtension=1;addextension.extension=$W/tell.sh" WINSCP_UITEST="prefs;nav|left|$X/l;select|left|a.txt;custommenu|left"
  chk "from a file: it is copied to the directory of the extensions, and is in the menu of the custom commands" "[ $RC -eq 0 ] && cmp -s $W/tell.sh '$X/installed/tell.WinSCPextension.sh' && ghas 'Tell Arguments' && [ -s $SH/addextension.png ]"
  added "$W/tell.sh"; chk "a second one of this name: refused" "ghas 'already an extension with the name .*Tell Arguments' && [ \$(ls $X/installed | wc -l) -eq 1 ]"
  N=6      # (the six commands of the beginning are before it)
  gui $PREFS WINSCP_DIALOG_SHOTS=$SH WINSCP_DIALOG_SET="preferences.customCommandList=$N;preferences.commandEdit=1;extension.Mode=1;extension.Text=say \"x\" \$(touch $X/no) \`touch $X/no\`;extension.Pause=0" \
    WINSCP_UITEST="prefs;nav|left|$X/l;select|left|*.txt;custom|left|Tell Arguments..."
  chk "its options are asked for, kept and given to it; what has been typed is never run" \
    "ghas '<-slow><say \"x\" \$(touch $X/no) .touch $X/no.><--><$X/l/a.txt><$X/l/b' && [ ! -e $X/no ] && [ -s $SH/extension.png ]"
  gui WINSCP_UITEST="nav|left|$X/l;select|left|a.txt;custom|left|Tell Arguments..."; chk "...also after a restart" "ghas '<-slow><say '"
  gui $PREFS WINSCP_DIALOG_SET="preferences.customCommandList=$N;preferences.commandRemove=1" WINSCP_UITEST="prefs;custommenu|left"
  chk "removed: the file is in the recycle bin" "[ -z \"\$(ls $X/installed)\" ] && ghas '^.trash. .*tell.WinSCPextension.sh' && ! ghas 'Tell Arguments'"
  gui WINSCP_DIALOG_ACCEPT=addextension WINSCP_DIALOG_SET="preferences.addExtension=1;addextension.extension=$W/tell.sh" WINSCP_UITEST="prefs;custommenu|left"
  chk "Preferences cancelled: nothing stays" "[ -z \"\$(ls $X/installed)\" ] && ! ghas 'Tell Arguments'"
  echo "echo hello" > "$X/none.sh"; added "$X/none.sh"; chk "a file that is no extension: said" "ghas 'No extension found in the document' && [ -z \"\$(ls $X/installed)\" ]"
  sed 's/WinSCP 6.0/PowerShell 3.0/' "$W/tell.sh" > "$X/ps.ps1"; added "$X/ps.ps1"; chk "one that needs PowerShell for Windows: said" "ghas 'The extension requires powershell 3.0' && [ -z \"\$(ls $X/installed)\" ]"
  mkdir -p "$X/installed"; printf '#@name Broken\n#@command x\n#@side Both\n' > "$X/installed/broken.WinSCPextension"; cp "$W/tell.sh" "$X/installed/good.WinSCPextension.sh"
  gui WINSCP_UITEST="custommenu|left"; chk "a broken one in the directory does not disturb the others" "[ $RC -eq 0 ] && ghas 'Tell Arguments' && ! ghas 'Broken' && grep -rq 'broken.WinSCPextension: Invalid value .Both' $FREESCP_LOG_DIR"
  # a name that is a file mask, too
  rm -rf "$X/installed"; mkdir -p "$X/installed"; sed 's/Tell Arguments/Mine/' "$W/tell.sh" > "$X/installed/tool[1].WinSCPextension.sh"; cp "$W/tell.sh" "$X/tool[1].sh"; cp "$X/installed/tool[1].WinSCPextension.sh" "$X/mine"
  added "$X/tool[1].sh"; chk "a file that is there already is never replaced" "cmp -s $X/mine '$X/installed/tool[1].WinSCPextension.sh' && [ \$(ls $X/installed | wc -l) -eq 2 ]"
  rm -rf "$X/installed"; mkdir -p "$X/installed"; cp "$W/tell.sh" "$X/installed/"m.WinSCPextension.sh
  gui $PREFS WINSCP_DIALOG_SET="preferences.customCommandList=$N;preferences.commandRemove=1;preferences.addExtension=1;addextension.extension=$X/l/../installed/m.WinSCPextension.sh" WINSCP_UITEST="prefs;custommenu|left"
  chk "removed and added again at once: it stays" "[ -e $X/installed/m.WinSCPextension.sh ] && ghas 'Tell Arguments'"
  if [ -e "$X/installed/M.winscpextension.SH" ]; then       # (a disk that does not tell them apart)
    gui $PREFS WINSCP_DIALOG_SET="preferences.customCommandList=$N;preferences.commandRemove=1;preferences.addExtension=1;addextension.extension=$X/installed/M.winscpextension.SH" WINSCP_UITEST="prefs;custommenu|left"
    chk "...its name in capitals, too" "[ -e $X/installed/m.WinSCPextension.sh ] && ghas 'Tell Arguments' && ! ghas '^.trash'"
  fi
  sed 's/Ctrl+Alt+Y/F5/' "$W/tell.sh" > "$X/f5.sh"; rm -rf "$X/installed"; added "$X/f5.sh"; chk "a keyboard shortcut that would take one of the window's: refused" "ghas 'Invalid value .F5. of extension directive @shortcut' && [ -z \"\$(ls $X/installed 2>/dev/null)\" ]"
  # from the web: a program of somebody else
  rm -rf "$X/installed"; mkdir -p "$X/web"; cp "$W/tell.sh" "$X/web/get.sh"; WP=$(freeport); (cd "$X/web" && exec python3 -m http.server --bind 127.0.0.1 $WP > /dev/null 2>&1) & WPID=$!; listening $WP
  gui $PREFS WINSCP_MESSAGE_OK=1 WINSCP_DIALOG_SET="preferences.addExtension=1;addextension.extension=http://127.0.0.1:$WP/get.sh" WINSCP_UITEST="prefs"
  chk "from an address: asked about first" "ghas 'does not come from a trusted source' && cmp -s $W/tell.sh $X/installed/get.WinSCPextension.sh"
  rm -rf "$X/installed"; added "http://127.0.0.1:$WP/get.sh"; chk "...and not installed without an OK" "ghas 'does not come from a trusted source' && [ -z \"\$(ls $X/installed 2>/dev/null)\" ]"
  added "http://127.0.0.1:$WP/gone.sh"; chk "...an address that does not exist" "ghas 'Error loading an extension from' && [ -z \"\$(ls $X/installed 2>/dev/null)\" ]"
  kill $WPID; wait $WPID 2>/dev/null
  fi

  if part run; then
  echo "== extensions: run on local files"
  fresh; mkdir -p "$X/installed"; cp "$W/tell.sh" "$X/installed/tell.WinSCPextension.sh"
  printf '#!/bin/sh\n# @name Count Lines\n# @command cat !& | wc -l | tr -d " "; echo end\n# @flag ShowResults\n# @flag CopyResults\n' > "$X/installed/Count.WinSCPextension"
  printf '// @name Hello\n// @command echo hello > "!\\/said.txt"\n' > "$X/installed/hello.WinSCPextension.js"
  gui WINSCP_UITEST="nav|left|$X/l;select|left|a.txt;custom|left|Tell Arguments..."
  chk "defaults; its own path, with what it prints in a message" "ghas '<-fast><none><-pause><--><$X/l/a.txt>'"
  gui WINSCP_UITEST="nav|left|$X/l;select|left|*.txt;custom|left|Count Lines"; chk "Show results, for several files at once" "ghas '^.result. 2' && ghas '^.result. end'"
  sed 's/Tell Arguments.../Taken/; s/Ctrl+Alt+Y/Ctrl+Shift+S/' "$W/tell.sh" > "$X/installed/taken.WinSCPextension.sh"; gui WINSCP_UITEST="press|Ctrl+Shift+S;press|Ctrl+Alt+Y"
  chk "a key of the window stays the window's" "ghas '^.press. Ctrl+Shift+S 1' && ghas '^.press. Ctrl+Alt+Y 1' && grep -rq 'taken: the keyboard shortcut Ctrl+Shift+S is in use' $FREESCP_LOG_DIR"
  rm -f "$X/l/typed"; gui WINSCP_DIALOG_ACCEPT=customcommand WINSCP_DIALOG_SET="customcommand.local=1;customcommand.command=touch typed" WINSCP_UITEST="nav|left|$X/l;select|left|a.txt;custom|left|Tell Arguments...;customenter|left"
  chk "Enter... after an extension: what has been typed is run, not the extension again" "until_true 5 '[ -e $X/l/typed ]' && [ \$(grep -ac '<-fast><none>' $GO) = 1 ]"; rm -f "$X/l/typed"
  gui WINSCP_UITEST="nav|left|$X/l;custommenu|left|static;custom|left|Hello;untilname|left|nothing|1500"; chk "one that takes no files" "until_true 5 '[ -s $X/l/said.txt ]'"
  gui WINSCP_UITEST="nav|left|$X/l;select|left|a.txt;press|Ctrl+Alt+Y"; chk "its keyboard shortcut" "ghas '<-fast><none>'"
  sed -n '/^#!\/bin\/sh/,/^```/p' "$(dirname "$0")/../../docs/extensions.md" | sed '$d' > "$X/installed/checksum.WinSCPextension.sh"
  SUM="$(python3 -c 'import hashlib; print(hashlib.sha512(b"one\n").hexdigest())')"
  gui WINSCP_DIALOG_ACCEPT=extension WINSCP_DIALOG_SET="extension.Kind=1" WINSCP_UITEST="nav|left|$X/l;select|left|a.txt;custom|left|Checksums..."; chk "the example of docs/extensions.md" "ghas '^.result. $SUM .*a.txt'"
  gui WINSCP_DIALOG_ACCEPT=preferences,extension WINSCP_DIALOG_SET="preferences.customCommandList=10;preferences.commandEdit=1;extension.Text=Hi! !/ !&" WINSCP_UITEST="prefs;nav|left|$X/l;select|left|*.txt;custom|left|Tell Arguments..."
  chk "an exclamation mark in a value is one" "ghas '<-fast><Hi! !/ !&><-pause><--><$X/l/a.txt><'"
  fi

  if part remote; then
  echo "== extensions: on remote files"
  fresh; mkdir -p "$X/installed"; cp "$W/tell.sh" "$X/installed/tell.WinSCPextension.sh"; cp "$W/asks.sh" "$X/installed/asks.WinSCPextension.sh"
  printf '#!/bin/sh\n# @name Upper Case\n# @command tr a-z A-Z < "!" > "!.new" && mv "!.new" "!"\n' > "$X/installed/upper.WinSCPextension.sh"
  printf '# @name On the Server\n# @command wc -c "!" "%%Text%%"\n# @side Remote\n# @flag ShowResults\n# @option Text -run textbox "T:" "/dev/null"\n' > "$X/installed/server.WinSCPextension"
  rm -rf "$RX"; EVIL="$RX/\$(touch no)"; mkdir -p "$EVIL"; echo abc > "$RX/f.txt"; echo abc > "$EVIL/f.txt"; chmod -R 777 "$RX"; settle
  gui $AC WINSCP_DIALOG_ACCEPT=extension WINSCP_UITEST="nav|left|$X/l;nav|right|/config/e2e-ext/\$(touch no);select|right|f.txt;custom|right|Ask First"
  chk "asked before it runs; the directory's name fills in the field, and is not run ('\$(touch no)')" "ghas '<-fast><none></config/e2e-ext/\$(touch no).*><-->' && [ ! -e $X/l/no ] && [ ! -e no ] && ! ls \"\$EVIL\" | grep -q '^no'"
  gui $AC WINSCP_UITEST="nav|right|/config/e2e-ext;select|right|f.txt;custom|right|Ask First"; chk "Cancel: not run" "! ghas '<-fast>'"
  gui $AC WINSCP_UITEST="nav|right|/config/e2e-ext;select|right|f.txt;custom|right|Upper Case"; settle; chk "a copy of a remote file is given to it, and goes back changed" "[ \"\$(cat $RX/f.txt)\" = ABC ]"
  gui $AC WINSCP_QUERY_ANSWER=OK WINSCP_MESSAGE_OK=1 WINSCP_DIALOG_ACCEPT=extension WINSCP_DIALOG_SET="extension.Text=\$(touch no)" WINSCP_UITEST="nav|right|/config/e2e-ext;select|right|f.txt;custom|right|On the Server"
  settle; chk "a remote one: what was typed stays text there, too" "ghas '4 .*f.txt' && [ ! -e $RX/no ] && [ ! -e $DATA/sshhome/no ]"
  printf '# @name Says\n# @command echo from the server\n# @side Remote\n# @flag ShowResultsInMsgBox\n' > "$X/installed/says.WinSCPextension"
  gui $AC WINSCP_QUERY_ANSWER=OK WINSCP_MESSAGE_OK=1 WINSCP_UITEST="nav|right|/config/e2e-ext;custom|right|Says"; chk "...its results as a message" "ghas '^.dialog. Says: from the server'"
  # !P, and the address with the password in it
  printf '# @name Secret\n# @command echo "%%A%%" "%%B%%" "%%C%%" > /dev/null\n# @option A -run textbox "A:" "!p"\n# @option B -run textbox "B:" "!S"\n# @option C -run textbox "C:" "!@"\n' > "$X/installed/secret.WinSCPextension"
  gui $AC WINSCP_DIALOG_DUMP=1 WINSCP_DIALOG_ACCEPT=extension WINSCP_UITEST="nav|right|/config/e2e-ext;custom|right|Secret"
  chk "a default with the password in it is not shown, and not kept" "ghas 'extension.A=<!p>' && ghas 'extension.B=<!S>' && ghas 'extension.C=<127.0.0.1>' && ! ghas winscp123 && ! { defaults read $DOM 2>/dev/null; cat ${HOME}/.config/$ORG/* 2>/dev/null; } | grep -q winscp123"
  # the same server at another port is another site
  OP=$(freeport); echo 127.0.0.1:2223 > "$X/to"; python3 "$(dirname "$0")/e2e/switchfwd.py" $OP "$X/to" > /dev/null 2>&1 & OPID=$!; listening $OP
  gui $AC $(echo WINSCP_DIALOG_ACCEPT=preferences,extension) WINSCP_DIALOG_SET="preferences.customCommandList=10;preferences.commandEdit=1;extension.Text=here" WINSCP_UITEST="nav|right|/config/e2e-ext;prefs;select|right|f.txt;custom|right|Tell Arguments...;connect|127.0.0.1:$OP:winscp:winscp123:sftp;nav|right|/config/e2e-ext;select|right|f.txt;custom|right|Tell Arguments..."
  chk "a value kept for each site: not that of another port" "[ \$(grep -ac '<-fast><here>' $GO) = 1 ] && [ \$(grep -ac '<-fast><none>' $GO) = 1 ]"
  kill $OPID; wait $OPID 2>/dev/null
  rm -rf "$RX"
  fi
  unset FREESCP_EXTENSIONS
fi

if want thumbnails; then
  # parts: both visible history
  E2E="$(cd "$(dirname "$0")" && pwd)/e2e"
  GO="$W/gui.out"; export QT_QPA_PLATFORM=offscreen WINSCP_NO_AUTOLOGIN=1
  AC="WINSCP_AUTOCONNECT=127.0.0.1:2223:winscp:winscp123:sftp"
  gui() { tmo 120 env "$@" "$APP" > "$GO" 2>&1; RC=$?; cp "$GO" "$OUT"; }
  ghas() { grep -aq -- "$1" "$GO"; }
  P="$DATA/sshhome/e2e-thumbs"; PL="$W/thumbs"; rm -rf "${P:?}" "${PL:?}"; python3 "$E2E/pictures.py" "$P"; python3 "$E2E/pictures.py" "$PL"; chmod -R a+rwX "$P"; settle
  FOUR='really.jpg=96x96 small.png=20x10 tall ñ.png=32x96 wide.png=96x48'; ND="nav|left|$PL;nav|right|/config/e2e-thumbs"

  if part both; then
  echo "== thumbnails: local and remote pictures"
  gui $AC WINSCP_UITEST="$ND;viewas|left|4;viewas|right|4;pictures|left|4|9000;pictures|right|4|30000;queuetext;viewas|right|3;pictures|right|9|1"
  chk "of both panels: pictures as they are, by their content; what is none, pretends to be one or claims to be huge keeps its icon" "[ $RC -eq 0 ] && [ \$(grep -acx '.pictures. $FOUR' $GO) -ge 2 ]"
  chk "the downloads are not transfers of the user" "ghas '^.queuetext. <Queue> .* | \$' && ! ghas 'notification'"
  for p in "127.0.0.1:21:winscp:winscp123:ftp /home/winscp ftphome" "127.0.0.1:2223:winscp:winscp123:scp /config sshhome"; do set -- $p
    mkdir -p "$DATA/$3"; rm -rf "$DATA/$3/e2e-thumbs2"; cp -R "$PL" "$DATA/$3/e2e-thumbs2"; chmod -R a+rwX "$DATA/$3/e2e-thumbs2"; settle
    gui WINSCP_AC_UTF8=on WINSCP_AUTOCONNECT=$1 WINSCP_UITEST="nav|right|$2/e2e-thumbs2;viewas|right|4;pictures|right|4|30000"; chk "${1##*:}" "ghas '^.pictures. $FOUR'"; rm -rf "$DATA/$3/e2e-thumbs2"
  done
  : > "$LOG"; : > "$FREESCP_LOG_DIR/freescp.log"; gui $AC WINSCP_UITEST="$ND;say"; chk "in the other views nothing is downloaded" "! grep -aq 'wide.png.*ownload\|thumbnails' $LOG $FREESCP_LOG_DIR/freescp.log"
  fi

  if part history; then
  echo "== thumbnails: what was entered before, in the fields where WinSCP offers it"
  gui WINSCP_DIALOG_ACCEPT=customcommand WINSCP_DIALOG_SET="customcommand.local=1;customcommand.command=echo one" WINSCP_UITEST="customenter|left"
  gui WINSCP_DIALOG_DUMP=1 WINSCP_UITEST="customenter|left"; chk "the custom command" "ghas '^.field. customcommand.commandHistory=.* items=<echo one>'"
  gui WINSCP_DIALOG_ACCEPT=customcommand WINSCP_DIALOG_SET="customcommand.local=1;customcommand.command=echo mysql -pSecret1 >/dev/null" WINSCP_UITEST="customenter|left"
  gui WINSCP_DIALOG_DUMP=1 WINSCP_UITEST="customenter|left"; chk "...not one with a password in it" "ghas '^.field. customcommand.commandHistory=.* items=<echo one>'"
  gui WINSCP_DIALOG_ACCEPT=transfersettings WINSCP_DIALOG_SET="transfersettings.modeAuto=1;transfersettings.fileMask=*.html;transfersettings.textMask=*.cfg" WINSCP_UITEST="xfersettings"
  gui WINSCP_DIALOG_DUMP=1 WINSCP_UITEST="xfersettings"; chk "the masks of the transfer settings, each its own" "ghas '^.field. transfersettings.fileMaskHistory=.* items=<\\*.html>' && ghas '^.field. transfersettings.textMaskHistory=.* items=<\\*.cfg>'"
  defaults delete "$DOM" >/dev/null 2>&1; rm -rf "${HOME:?}/.config/$ORG"
  fi

  if part visible; then
  echo "== thumbnails: only of what can be seen, and nothing is left behind"
  for i in $(seq 100 199); do cp "$PL/wide.png" "$P/n$i.png"; done; chmod -R a+rwX "$P"; settle
  gui $AC WINSCP_UITEST="nav|right|/config/e2e-thumbs;viewas|right|4;pictures|right|8|30000;pictures|right|99|1500"
  N=$(grep -a '^.pictures' "$GO" | tail -1 | grep -o '=' | wc -l | tr -d ' '); chk "of 104 pictures those in view ($N)" "[ $N -ge 8 ] && [ $N -lt 60 ]"
  gui $AC WINSCP_UITEST="nav|right|/config/e2e-thumbs;viewas|right|4;pictures|right|1|30000;nav|right|/config;nav|right|/config/e2e-thumbs;pictures|right|3|30000;closetab|0;say"
  chk "the directory and the session left while they are loaded: no question, no message" "[ $RC -eq 0 ] && [ \$(grep -ac '^.pictures. .*=' $GO) -eq 2 ] && ! ghas 'background transfers in queue' && ! ghas '^.dialog'"
  chk "no downloaded picture stays on the disk" "[ -z \"\$(find \"\${TMPDIR:-/tmp}\" /tmp -maxdepth 6 -path '*thumbnails*' -name '*.png' 2>/dev/null)\" ]"
  rm -f "$P"/n[0-9]* "$P/draw.svg" "$P/empty.png" "$P/text.jpg" "$P/huge.png"; ln -s /dev/zero "$P/a-zero.png"; ln -s wide.png "$P/b-link.png"; chmod 000 "$P/small.png"; settle; : > "$FREESCP_LOG_DIR/freescp.log"
  gui $AC WINSCP_UITEST="setting|prefs/parallelMax|1;nav|right|/config/e2e-thumbs;viewas|right|4;pictures|right|3|30000;nav|left|$W;select|right|notes.txt;xfer|right;waitidle;pictures|right|9|500"
  chk "a link, which may lead to a device without an end, is not followed; what cannot be read keeps its icon; a transfer of the user gets through" \
    "[ \$(grep -ac '^.pictures. really.jpg=96x96 tall ñ.png=32x96 wide.png=96x48\$' $GO) -eq 2 ] && ! grep -q 'a-zero\|b-link' $FREESCP_LOG_DIR/freescp.log && cmp -s $P/notes.txt $W/notes.txt"
  gui $AC WINSCP_UITEST="nav|right|/config/e2e-thumbs;viewas|right|4;pictures|right|3|30000;pictures|right|9|700;chmodfile|$P/small.png;nav|right|/config;nav|right|/config/e2e-thumbs;pictures|right|4|9000"
  chk "once it can be read, and the directory is read again, it is there" "ghas '^.pictures. $FOUR'"
  gui WINSCP_UITEST="setting|view/commander/lookLeft|4"; gui WINSCP_UITEST="nav|left|$PL;pictures|left|4|9000"; chk "the view is kept" "ghas '^.pictures. $FOUR'"
  defaults delete "$DOM" >/dev/null 2>&1; rm -rf "${HOME:?}/.config/$ORG"
  fi
  rm -rf "$P" "$PL"
fi

if want daily; then
  # parts: to-sftp to-scp to-ftp to-dav to-noqueue to-local itself site target closing message numbers renaming narrow
  keyboard daily
  run $SSH -- ls
  L="$KH/l"
  # what the sides hold: "name=content" of every file, in one line
  all() { (cd "$1" 2>/dev/null && find . -type f ! -name .DS_Store | LC_ALL=C sort | while IFS= read -r f; do printf '%s=%s ' "${f#./}" "$(cat "$f")"; done); }

  if part site; then
  echo "== daily: a site that is being edited"
  KPRE=";savesite|one|127.0.0.1:2223:winscp:winscp123"
  kb <<K
key Ctrl+N
until Login
key Down
click Edit
where
key Ctrl+A
type escaped.host
key Escape
where
text
click Edit
key Ctrl+A
type saved.host
key Return
wait 200
where
text
click Edit
key Ctrl+A
type closed.host
close
until editing a site
box
key Escape
wait 300
where
close
until editing a site
click No
wait 200
where
key Ctrl+N
until Login
wait 200
text
click Edit
key Tab*20
close
until editing a site
click Yes
wait 200
where
K
  chk "Escape gives up the edit only: the dialog stays, with what was saved" "kend && nth where 2 | grep -q 'window=<Login>.*default=<Login>' && nth text 1 | grep -q '{127.0.0.1}' && ! nth text 1 | grep -q escaped"
  chk "Enter saves (Save is the default button)" "nth where 1 | grep -q 'default=<Save>' && nth where 3 | grep -q 'window=<Login>.*default=<Login>' && nth text 2 | grep -q '{saved.host}.*.Edit.'"
  chk "closing the window asks: Cancel goes on editing, No loses the change, Yes keeps it" "nth box 1 | grep -q '^question <You are editing a site.> <Do you want to save' && nth where 4 | grep -q '<closed.host>.*default=<Save>' && nth where 5 | grep -q 'window=<FreeSCP>' && nth text 3 | grep -q '{saved.host}' && nth where 6 | grep -q 'window=<FreeSCP>'"
  kclean
  fi

  if part target; then
  echo "== daily: the target of F5 and F6 is a directory with a name or a mask"
  far; mkdir "$H/old"
  { there; goto left "$KH"; cat; } <<K | kb
clickrow note1.txt
key F5
until Upload
where
type $R/nope/x.txt
key Return
until does not exist
box
key Return
wait 300
where
key Ctrl+A
type $R/new name.txt
key Return
untilqueue 1
clickrow note2.txt
key F6
until Upload
type $R/docs
key Return
untilqueue 2
clickrow note1.txt
clickrow ^note3.txt
key F5
until Upload
type $R/n?.x
key Return
until would become
box
key Return
wait 300
key Ctrl+A
type $R/docs/same
key Return
until Are you sure
box
key Escape
wait 300
where
key Escape
wait 200
count
clickrow note3.txt
key F5
until Upload
type $R/\\
key Return
until is not a valid name
key Return
wait 300
key Escape
panel right
key Ctrl+R
untilrow new name.txt
clickrow new name.txt
key F6
until Download
type $KH/made/up/*.md
key Return
until exist
box
key Escape
wait 300
where
key Return
until exist
key Return
untilqueue 3
queue
K
  chk "the field proposes the directory with *.*, all of it selected" "kend && nth where 1 | grep -qF '<$R/*.* [sel:$R/*.*]>'"
  chk "a directory that does not exist: said, and the dialog stays with what was typed" "nth box 1 | grep -q \"^error <Directory '$R/nope' does not exist.>\" && nth where 2 | grep -q 'window=<Upload>.*nope/x.txt'"
  chk "a directory without the slash at its end is one; F6 moved into it" "[ \"\$(all $H/docs)\" = 'note2.txt=note 2 ' ]"
  chk "two files of one name because of the mask: refused; one name for two files: asked, Cancel leaves the dialog open" "nth box 2 | grep -q 'would become the same file' && nth box 3 | grep -q \"^question <Are you sure you want to transfer multiple files to a single file 'same'\" && nth where 3 | grep -q 'window=<Upload>'"
  chk "a new name with a mask, into a directory made after a question; Cancel there leaves the dialog open" "nth box 4 | grep -q '^question <Directory .* exist' && nth where 4 | grep -q 'window=<Download and Delete>' && [ \"\$(all $KH/made)\" = 'up/new name.md=note 1 ' ] && [ ! -e '$H/new name.txt' ]"
  chk "nothing else has changed on either side" "[ \"\$(all $H)\" = 'docs/note2.txt=note 2 file1.txt=file 1 file2.txt=file 2 file3.txt=file 3 file4.txt=file 4 file5.txt=file 5 file6.txt=file 6 ' ] && [ -f $KH/note1.txt ] && [ ! -e $KH/note2.txt ] && [ -f $KH/note3.txt ]"
  KEEP=1; { there; goto left "$KH"; cat; } <<K | kb
panel left
clickrow note1.txt
key F5
until Upload
key Alt+Down
menu
click target
K
  KEEP=""; hist() { if [ "$(uname)" = Darwin ]; then defaults read "com.fse-k-$(echo "$ORG" | tr -cd 'A-Za-z0-9').WinSCP" history.RemoteTarget; else grep -h -A0 '^RemoteTarget' "$KH/.config/fse-k-$(echo "$ORG" | tr -cd 'A-Za-z0-9')/WinSCP.conf"; fi 2>/dev/null; }
  chk "the history has what was used, not what did not exist" "hist | grep -q 'new name.txt' && ! hist | grep -q 'nope\|same'"

  fi

  # each protocol, both ways, on both sides
  T9="$X/m"; gd() { GO="$X/gui.out"; tmo 150 env QT_QPA_PLATFORM=offscreen WINSCP_NO_AUTOLOGIN=1 "WINSCP_PROMPT_ANSWERS=pw-secret|246810" WINSCP_DIALOG_ACCEPT=copy "$@" "$APP" > "$GO" 2>&1; cp "$GO" "$OUT"; }
  asked() { grep -ac '^\[ask\] [OD]' "$OUT"; }
  for e in "sftp|127.0.0.1:2223:winscp:winscp123:sftp|/config/e2e-daily|$DATA/sshhome/e2e-daily" "scp|127.0.0.1:2223:winscp:winscp123:scp|/config/e2e-daily|$DATA/sshhome/e2e-daily" \
           "ftp|127.0.0.1:21:winscp:winscp123:ftp|/home/winscp/e2e-daily|$DATA/ftphome/e2e-daily" "dav|127.0.0.1:8087:winscp:winscp123:dav|/e2e-daily|$DATA/davdata/data/e2e-daily" \
           "no queue|127.0.0.1:2231:twofa:pw-secret:sftp|/e2e-daily|$DATA/kbroot/e2e-daily" "local|||$X/other"; do
    IFS='|' read -r name ac rd rh <<< "$e"
    part "to-${name// /}" || continue
    [ "$name" != "no queue" ] || [ "${E2E_HAVE_KBDINT:-0}" = 1 ] || { skip "without a queue (asyncssh)"; continue; }
    for d in up down; do
      if [ "$name" = local ]; then [ $d = up ] || continue; ac2="A=1"; rd="$rh"; else ac2="WINSCP_AUTOCONNECT=$ac"; fi
      if [ $d = up ]; then S="$T9"; D9="$rh"; from=left; td="$rd"; else S="$rh"; D9="$T9"; from=right; td="$T9"; fi
      # (what was uploaded over FTP and WebDAV belongs to the user of the server: on Linux only the server can delete a directory of it)
      two() {
        case $name in ftp) docker exec freescp-e2e-ftp sh -c 'rm -rf /home/winscp/e2e-daily/*' 2>/dev/null;; dav) docker exec freescp-e2e-dav sh -c 'rm -rf /var/lib/dav/data/e2e-daily/*' 2>/dev/null;; esac
        rm -rf "${T9:?}" "${rh:?}"; mkdir -p "$T9" "$rh"; (cd "$S" && printf star > 'a*b?.txt'; printf back > 'c\d.txt'; printf colon > 'e:f.txt'; printf 1 > k1.txt; printf 2 > k2.txt; mkdir dir; printf in > dir/in.txt); chmod -R 777 "$rh"; sleep 1; }
      NV9="go|left|$T9;go|right|$rd"; [ "$name" != local ] || NV9="nav|left|$T9;nav|right|$rd"
      # go <copy/move> <files> <what is typed as the target> [VAR=value ...]
      go() { local op="$1" f="$2" t="$3"; shift 3; [ -z "${E9:-}" ] || export WINSCP_MESSAGE_OK=1; gd "$ac2" "$@" "WINSCP_DIALOG_SET=copy.target=$t" WINSCP_UITEST="$NV9;select|$from|$f;$op|$from;waitidle;queueprint"; unset WINSCP_MESSAGE_OK; }
      two; go copy 'a*b?.txt, c?d.txt, e:f.txt' "$td/"; W9='a*b?.txt=star c\d.txt=back e:f.txt=colon '
      chk "$name, $d: names with * ? \\ : are the same there" "[ \"\$(all $D9)\" = \"\$W9\" ] && [ -f '$S/a*b?.txt' ] && [ -f '$S/e:f.txt' ]"
      go move 'a*b?.txt' "$td/x\\*y\\?.t:t"
      chk "$name, $d: moved to a name with * ? :" "all $D9 | grep -qF 'x*y?.t:t=star ' && [ ! -e '$S/a*b?.txt' ]"
      printf back > "$S/c\\d.txt"; chmod 777 "$S/c\\d.txt"; sleep 1; go move 'c?d.txt' "$td/*.b?k"
      chk "$name, $d: ... with \\, and a mask" "all $D9 | grep -qF 'c\\d.bxk=back ' && [ ! -e '$S/c\\d.txt' ]"
      go move 'e:f.txt' "$td/*.b?k"; chk "$name, $d: ... with :, and a mask" "all $D9 | grep -qF 'e:f.bxk=colon ' && [ ! -e '$S/e:f.txt' ]"
      go copy dir "$td/dir2"
      chk "$name, $d: a directory with another name" "[ \"\$(cat $D9/dir2/in.txt)\" = in ] && [ ! -e $D9/dir ] && [ ! -e $D9/dir2/dir ] && [ -f $S/dir/in.txt ]"
      B4="$(all "$D9")"; go move "k1.txt, k2.txt" "$td/one" WINSCP_MESSAGE_CANCEL=1
      chk "$name, $d: two files, one name, not confirmed: nothing happens" "[ \"\$(all $D9)\" = \"\$B4\" ] && [ -f $S/k1.txt ] && [ -f $S/k2.txt ]"
      if [ "$name" != scp ] && [ "$name" != local ] || [ "$name$d" = scpdown ]; then
        E9=1 go move "k1.txt, k2.txt" "$td/one" FREESCP_ASK=No
        chk "$name, $d: ... confirmed: one after the other; the second one is asked about, No keeps both" "[ \$(asked) = 1 ] && [ \"\$(cat $D9/one)\$(ls $S | grep k | tr '\\n' ' ')\" = '1k2.txt ' ]"
      else
        E9=1 go move "k1.txt, k2.txt" "$td/one"
        chk "$name, $d: ... confirmed: the last one is there" "[ \"\$(cat $D9/one)\" = 2 ] && [ ! -e $S/k1.txt ] && [ ! -e $S/k2.txt ]"
      fi
      two; go move k1.txt "$td/none/x.txt" WINSCP_MESSAGE_CANCEL=1
      chk "$name, $d: a directory that does not exist: said, nothing is transferred" "has \"Directory '$td/none' does.* exist\" && [ -f $S/k1.txt ] && [ -z \"\$(all $D9)\" ] && [ ! -e $D9/none ]"
      # a move that fails: the target cannot be written to
      if [ "$name" != dav ] && [ "$name$d" != ftpup ]; then
        two; mkdir "$D9/ro"; chmod 555 "$D9/ro"; go move "k1.txt, k2.txt" "$td/ro/*.new"; chmod 755 "$D9/ro"
        chk "$name, $d: a move that fails keeps the files" "[ -f $S/k1.txt ] && [ -f $S/k2.txt ] && [ -z \"\$(ls $D9/ro)\" ]"
      fi
      # ... or is cancelled in the middle
      if [ "$name" != local ] && [ "$name" != "no queue" ]; then
        two; head -c 30000000 /dev/zero > "$S/big.bin"; chmod 777 "$S/big.bin"
        gd "$ac2" "WINSCP_DIALOG_SET=copy.target=$td/other.*" WINSCP_UITEST="go|left|$T9;go|right|$rd;setxfer|speed=2000;select|$from|big.bin;move|$from;wait|3000;queue|cancel;waitidle;queueprint"
        chk "$name, $d: a move cancelled in the middle keeps the file, and is not at the target as if it were whole" "[ \$(wc -c < $S/big.bin) = 30000000 ] && ! { [ -f $D9/other.bin ] && [ \$(wc -c < $D9/other.bin) = 30000000 ]; } && ! has 'bin=done'"
      fi
    done
    rm -rf "${rh:?}"
  done

  if part itself; then
  # copying on this computer: into itself, over itself, a link over itself
  rm -rf "$X/loc"; mkdir -p "$X/loc/d/sub"; echo x > "$X/loc/d/f.txt"; echo t > "$X/loc/t.txt"; ln -s t.txt "$X/loc/lnk"
  gd WINSCP_UITEST="nav|left|$X/loc;nav|right|$X/loc/d;select|left|d;copy|left;waitidle;select|left|d;move|left;waitidle;queueprint"
  chk "a directory is not copied or moved into itself" "[ \"\$(all $X/loc)\" = 'd/f.txt=x t.txt=t ' ] && [ ! -e $X/loc/d/d ]"
  gd "WINSCP_DIALOG_SET=copy.target=$X/loc/new.txt" WINSCP_UITEST="nav|left|$X/loc;nav|right|$X/loc;select|left|t.txt;copy|left;waitidle"
  gd "WINSCP_DIALOG_SET=copy.target=$X/loc/new.txt" FREESCP_ASK=No WINSCP_UITEST="nav|left|$X/loc;nav|right|$X/loc/d/sub;select|left|lnk;copy|left;waitidle"
  chk "a copy beside it with another name; an existing file there is asked about by that name, No keeps it" "[ \"\$(cat $X/loc/t.txt)\$(cat $X/loc/new.txt)\" = tt ] && [ ! -L $X/loc/new.txt ] && has 'Overwrite local file .new.txt'"; rm "$X/loc/new.txt"
  ln -s "$X/loc" "$X/alias"; gd "WINSCP_DIALOG_SET=copy.target=$X/alias/t.txt" WINSCP_UITEST="nav|left|$X/loc;nav|right|$X/loc/d;select|left|t.txt;move|left;waitidle"
  chk "not over itself by another path either" "[ \"\$(cat $X/loc/t.txt)\" = t ] && has 'source and the target are the same'"; rm "$X/alias"
  gd WINSCP_UITEST="nav|left|$X/loc;nav|right|$X/loc;select|left|lnk, t.txt;xfer|left|right;waitidle;queueprint"
  chk "a file and a link are not copied over themselves" "[ -L $X/loc/lnk ] && [ \"\$(cat $X/loc/t.txt)\" = t ]"
  fi

  if part closing; then
  echo "== daily: closing with a session open"
  far
  { there; cat; } <<K | kb
closemain
until Terminate
box
where
key Escape
wait 200
where
closemain
until Terminate
click No
until Save workspace
text
key Escape
wait 200
title
closemain
until Terminate
click Never ask me again
click Yes
wait 2000
mark still there
K
  chk "it asks, as WinSCP; Escape and a workspace that is not saved keep it open" "nth box 1 | grep -q \"^question <Terminate session 'winscp@127.0.0.1' and close application without saving a workspace?> <Press 'No' to enable\" && nth where 1 | grep -q 'default=<Yes>' && nth where 2 | grep -q e2e-daily && nth text 1 | grep -q 'automatic saving of this workspace \*' && has '^.title. e2e-daily' && ! has 'still there'"
  KEEP=1; { login; printf '%s\n' "until @127.0.0.1 –" closemain "wait 2000" "mark still there"; } | kb; KEEP=""
  chk "never again: the next time it closes at once" "! has 'still there' && ! has TIMEOUT"
  kset prefs/confirmClosing false; { login; printf '%s\n' "until @127.0.0.1 –" closemain "wait 2000" "mark still there"; } | kb; kclean
  chk "who has switched it off keeps that" "! has 'still there' && ! has TIMEOUT"
  fi

  if part message; then
  echo "== daily: message boxes"
  { login 2223 winscp wrong; cat; } <<K | kb
wait 3000
key Escape
until failed
box
K
  chk "the error of a login: its icon, one main sentence, the lines apart" "nth box 1 | grep -q '^error <Authentication failed.> <Authentication log.*Using username \"winscp\".\\\\nAccess denied.>\$'"
  kb <<K
clickrow note1.txt
key F8
until recycle bin
box
key Escape
wait 300
key F2
key Ctrl+A
type note2.txt
key Return
until Error renaming
box
K
  chk "a question has the question mark, an error the cross; only its first sentence is bold" "nth box 1 | grep -q '^question <Are you sure you want to move .*?> <>' && nth box 2 | grep -q \"^error <Error renaming file 'note1.txt' to 'note2.txt'.> <\\\"note2.txt\\\" already exists.>\""

  echo "== daily: Help"
  kb <<K
key F7
until folder
click Help
key F1
key Escape
gone folder
key Ctrl+N
until Login
type private-host.example
key F1
click Advanced…
until Advanced Site
key F1
key Escape
K
  chk "the Help button and F1 open the page about the dialog - about the page of it that is shown" "kend && [ \"\$(grep -a '^.help' $OUT | tr '\n' ' ')\" = '[help] https://winscp.net/eng/docs/ui_create_directory [help] https://winscp.net/eng/docs/ui_create_directory [help] https://winscp.net/eng/docs/ui_login [help] https://winscp.net/eng/docs/ui_login_environment ' ]"
  fi

  if part numbers; then
  echo "== daily: numbers"
  num() { rm -rf "$X/n"; mkdir -p "$X/n"; head -c 12345678 /dev/zero > "$X/n/big.bin"; gd "$@" WINSCP_UITEST="nav|left|$X/n;print|left;status|left"; }
  num FREESCP_TEST_LOCALES=en_US; chk "English separators" "has '12,057 KB' && has '11.8 MB'"
  num FREESCP_TEST_LOCALES=de_DE; chk "German ones" "has '12.057 KB' && has '11,8 MB'"
  num FREESCP_TEST_LOCALES=fr_FR; chk "French ones" "has '12.\{1,3\}057 KB' && ! has '12[.,]057' && has '11,8 MB'"
  run $SSH -- ls; chk "the command-line tool as before" "! has '[0-9],[0-9]* MB'"
  fi

  if part renaming; then
  echo "== daily: renaming in the list"
  far
  { there; goto left "$KH"; cat; } <<K | kb
clickrow note1.txt
key F2
where
type first
key F8
key F5
where
key Return
untilrow first.txt
list
key F2
type second
key Escape
where
list
key F2
key Ctrl+A
type a/b
key Return
until cannot contain
key Return
wait 200
where
key Escape
clickrow note2.txt
key F2
type elsewhere
clickrow note3.txt
untilrow elsewhere.txt
list
clickrow first.txt
wait 900
clickrow first.txt
wait 1200
where
key Escape
clickrow !first.txt
wait 1500
where
close
wait 300
panel right
clickrow docs
key F2
where
key Escape
clickrow file1.txt
key F2
type renamed
key Return
untilrow renamed.txt
list
key F2
key Ctrl+A
type file2.txt
key Return
until Overwrite
box
click No
wait 300
status
list
K
  chk "F2: over the name, without the extension; F8 and F5 do nothing there; Enter renames" "kend && nth where 1 | grep -q 'rename <note1.txt .sel:note1.>' && nth where 2 | grep -q 'rename <first.txt>' && [ \"\$(nth list 1 | sed 's/Documents, //')\" = '.., >first.txt, note2.txt, note3.txt' ]"
  chk "Escape does not" "nth where 3 | grep -q 'left panel <first.txt>' && nth list 2 | grep -q first.txt && ! nth list 2 | grep -q second"
  chk "a name with a slash is refused, and can be corrected" "nth where 4 | grep -q 'rename <a/b'"
  chk "a click on another file takes the name, and the focus stays where it was clicked" "nth list 3 | grep -q 'elsewhere.txt.*>note3.txt'"
  chk "a slow second click on the name renames, a double click opens" "nth where 5 | grep -q 'rename <first.txt' && nth where 6 | grep -q 'window=<first.txt'"
  chk "remote: a directory with its whole name, a file" "nth where 7 | grep -q 'rename <docs .sel:docs.>' && nth list 4 | grep -q '>renamed.txt'"
  chk "an existing name is asked about: No keeps both, and is no failure" "nth box 1 | grep -q \"question <File 'file2.txt' already exists. Overwrite?\" && [ -z \"\$(nth status 1)\" ] && nth list 5 | grep -q '>renamed.txt' && [ \"\$(cat $H/file2.txt) \$(cat $H/renamed.txt)\" = 'file 2 file 1' ]"

  # the panel is read again while a name is being typed: a download ends in it, with files that come before this one
  reread() { far; echo early > "$H/aaa.txt"; head -c 12000000 /dev/zero > "$H/aab.bin"; chmod -R 777 "$H"; rm -f "$X/now.png"
    there; goto left "$KH"; printf '%s\n' "panel right" "clickrow aaa.txt" "clickrow ^aab.bin" "key F5" "until Download" "key Return" "panel left" "clickrow note2.txt" "key F2" "type mine" "mainshot $X/now.png" "untilstatus Transferred 2/2" "wait 1500" list where "key Return" "wait 700" list; }
  KPRE="$KPRE;setxfer|speed=3000"      # (4 s: longer than it takes to type)
  reread > "$X/reread"; kb < "$X/reread"
  chk "the list is read again meanwhile: the field stays with its file, and that one is renamed" "kend && nth list 1 | grep -q aaa.txt && nth where 1 | grep -q 'rename <mine.txt' && [ \"\$(cat $KH/mine.txt) \$(cat $KH/note1.txt) \$(cat $KH/note3.txt) \$(cat $KH/aaa.txt)\" = 'note 2 note 1 note 3 early' ]"
  reread > "$X/reread"
  (for i in $(seq 600); do [ -s "$X/now.png" ] && { rm -f "$KH/note2.txt"; break; }; sleep 0.1; done) & kb < "$X/reread"; wait; kclean
  chk "...or the file is gone by then: the field, too, and no other file is touched" "kend && nth where 1 | grep -q 'left panel' && [ ! -e $KH/mine.txt ] && [ \"\$(cat $KH/note1.txt) \$(cat $KH/note3.txt)\" = 'note 1 note 3' ]"
  far
  kset interface/explorer true
  { login; printf '%s\n' "until @127.0.0.1 –" "panel right" "key Ctrl+O" "until Open" "key Ctrl+A" "type $R" "key Return" "untilrow file3.txt" "clickrow file3.txt" "key F2" where "type third" "key Return" "untilrow third.txt" list; } | kb; kclean
  chk "the Explorer interface, too" "kend && nth where 1 | grep -q 'rename <file3.txt .sel:file3.>' && [ \"\$(cat $H/third.txt)\" = 'file 3' ]"
  kb <<K
key Shift+F4
until file
where
type x
where
key Escape
key F7
until folder
where
K
  chk "New File and Create Folder: OK is gray without a name" "kend && nth where 1 | grep -q 'default=<OK (gray)>' && nth where 2 | grep -q 'default=<OK>' && nth where 3 | grep -q 'default=<OK (gray)>'"
  fi

  if part narrow; then
  echo "== daily: a narrow window, the queue, hidden files, Spanish"
  wide() { python3 -c 'import struct, sys; print(struct.unpack(">I", open(sys.argv[1], "rb").read(24)[16:20])[0])' "$1"; }
  for l in EN ES; do
    kset interface/language $l; kset toolbars/commander/hotkeys true
    printf '%s\n' "resize 300x500" "wait 200" "mainshot $SH/narrow-$l.png" | kb FREESCP_LANG=setting
    chk "the Commander gets as narrow as 700 pixels ($l)" "kend && [ \$(wide $SH/narrow-$l.png) -le 720 ]"; kclean
  done
  kset interface/language ES
  { printf '%s\n' "key Ctrl+N" "until Iniciar" "click host" "type 127.0.0.1" "key Tab" "key Ctrl+A" "type 2223" "key Tab" "type winscp" "key Tab" "type winscp123" "key Return" "until @127.0.0.1 –" "tip Directorio superior" "tip Seleccionar archivos por"; } | kb FREESCP_LANG=setting; kclean
  chk "the keys are called as on a Spanish keyboard" "kend && nth tip 1 | grep -q '(Retroceso)'"
  hidden() { kb <<K
panel left
list
K
  }
  touch "$X/.hidden"; kset interface/language EN; hidden; touch "$KH/.hidden"; KEEP=1; hidden
  chk "hidden files are not shown to who starts FreeSCP for the first time, nor later" "kend && ! has '\.hidden' && has note1.txt"
  # an earlier version has stored something, but nothing about them
  if [ "$(uname)" = Darwin ]; then KD9="com.fse-k-$(echo "$ORG" | tr -cd 'A-Za-z0-9').WinSCP"; defaults delete "$KD9"; defaults write "$KD9" ui.welcomeShown -bool true
  else printf '[ui]\nwelcomeShown=true\n' > "$KH/.config/fse-k-$(echo "$ORG" | tr -cd 'A-Za-z0-9')/WinSCP.conf"; fi
  hidden; chk "who has used it before keeps seeing them" "kend && has '\.hidden'"; hidden; chk "...also the next time" "has '\.hidden'"; KEEP=""
  kclean; rm -rf "${H:?}"
  fi
fi

echo
echo "passed $PASSED, failed $FAILED, skipped $SKIPPED"
[ $FAILED -eq 0 ] && echo "ALL OK" || echo "SOME CHECKS FAILED"
exit $([ $FAILED -eq 0 ] && echo 0 || echo 1)
