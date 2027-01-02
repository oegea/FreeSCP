#!/usr/bin/env bash
# Test servers for native/scripts/e2e-features.sh.
#
#   servers.sh up   <data-dir>     start everything, write <data-dir>/env.sh
#   servers.sh down <data-dir>     stop everything (the data directory is kept)
#   servers.sh krb  <data-dir>     (re)start only the Kerberos server; the others keep running
#
# Docker containers (data bind-mounted under <data-dir>, so the Docker VM disk is not used):
#   freescp-e2e-sshd    OpenSSH, user winscp/winscp123, port 2223 (TCP forwarding OFF)
#                       and a second sshd in it for root/rootpw789 on port 2225 (changing owners needs root)
#   freescp-e2e-jump    OpenSSH, user jumper/jump456,   port 2224 (TCP forwarding ON: the jump host)
#   freescp-e2e-ftp     vsftpd,  user winscp/winscp123, port 21  (passive 21000-21010)
#   freescp-e2e-ftps    vsftpd,  explicit TLS, port 2121 (passive 21100-21110)
#   freescp-e2e-ftpsi   vsftpd,  implicit TLS, port 2990 (passive 21200-21210)
#   freescp-e2e-ftpsca  vsftpd,  explicit TLS, port 2122 (passive 21300-21310), certificate for
#                       "localhost" signed by a test CA (<data-dir>/tlsca/ca.pem): trusted when
#                       SSL_CERT_FILE names that CA, as a public certificate is by the system
#   freescp-e2e-dav     Apache mod_dav, winscp/winscp123, port 8087
#   freescp-e2e-s3      MinIO, minioadmin/minioadmin123, port 9101, bucket "testbucket"
#   freescp-e2e-krb     Kerberos: a KDC (two realms, ports 10088 and 10089) and OpenSSH with GSSAPI on 2261-2266, WebDAV on 2267-2268, see
#                       kerberos/start.sh; user alice/alicepw. Built here (kerberos/Dockerfile), on 127.0.0.1 only.
#                       Tickets and the krb5.conf to use them with: <data-dir>/krb
# All on the Docker network "freescp-e2e": the jump host reaches the others by container name,
# which is what the SSH tunnel tests use (the targets are then NOT reachable directly by that name).
#
# Host processes (Python 3):
#   proxy.py          SOCKS4/5 on 11080, SOCKS5 with auth (puser/ppass) on 11081, HTTP CONNECT on
#                     13128, HTTP with Basic auth on 13129 (keep-alive) and 13130 (closes after 407)
#   kbdint_sshd.py    keyboard-interactive / 2FA SSH servers on 2231 (two fields), 2232 (two
#                     rounds), 2233 (one-time code only). Needs `asyncssh` (a venv is created in
#                     <data-dir>/venv; without network access these tests are skipped).
#
# E2E_STACK=<n> (1-40): another set of the same servers beside the first one, with containers, a network, ports and a data directory of its own
# (without the Kerberos server). Inside its network the hosts have the same names. e2e-features.sh reads which one a data directory belongs to
# from its env.sh and uses these ports; native/scripts/test.sh starts as many as it needs.
set -uo pipefail
CMD="${1:-}"; D="${2:-}"
[ -n "$CMD" ] && [ -n "$D" ] || { echo "usage: $0 up|down|krb <data-dir>"; exit 2; }
HERE="$(cd "$(dirname "$0")" && pwd)"
# (a version, not "latest": a new one came out on 2027-01-01 and a check failed that had passed an hour before. To be raised on purpose.)
SSHD=linuxserver/openssh-server:10.6_p2-r0-ls251
STACK="${E2E_STACK:-0}"; E=freescp-e2e; [ "$STACK" = 0 ] || E="freescp-e2e$STACK"
NAMES="$E-sshd $E-jump $E-ftp $E-ftps $E-ftpsi $E-ftpsca $E-dav $E-s3"; [ "$STACK" != 0 ] || NAMES="$NAMES $E-krb"
# port <the one of the first stack> : ...of this one. 200 for each stack, from 40000 on: above FreeSCP's tunnels (30000-32700), below the system's own (49152)
PORTS="21 2121 2122 2990 2223 2224 2225 2231 2232 2233 8087 9101 11080 11081 13128 13129 13130"
port() {
  [ "$STACK" != 0 ] || { echo "$1"; return; }
  local i=0 q; for q in $PORTS; do [ "$q" != "$1" ] || { echo $((40000 + STACK * 200 + i)); return; }; i=$((i+1)); done
  case $1 in 21[0-3]??) echo $((40000 + STACK * 200 + 20 + ($1 - 21000) / 100 * 20 + ($1 - 21000) % 100));; *) echo "no port for $1" >&2; exit 1;; esac      # (the passive ones of the FTP servers)
}

# (only those of this data directory)
stop_host_helpers() { local f; for f in "$D"/run/*.pid; do [ -f "$f" ] || continue; kill "$(cat "$f")" 2>/dev/null; rm -f "$f"; done; true; }

if [ "$CMD" = down ]; then
  stop_host_helpers
  for c in $NAMES; do docker rm -f "$c" >/dev/null 2>&1; done
  docker network rm $E >/dev/null 2>&1
  echo "stopped"; exit 0
fi

krb_build() { docker build -q -t freescp-e2e-krb "$HERE/kerberos" > "$D/run/krb-build.log" 2>&1; }
krb_start() {     # new realms and new tickets every time
  local p ports=()
  docker rm -f freescp-e2e-krb >/dev/null 2>&1
  rm -rf "$D/krb"; mkdir -p "$D/krb"
  for p in 2261 2262 2263 2264 2265 2266 2267 2268 10088 10089 10088/udp 10089/udp; do ports+=(-p "127.0.0.1:${p%/udp}:$p"); done
  # (through the tunnel it is also the host "elsewhere")
  docker run -d --name freescp-e2e-krb --init --network freescp-e2e --network-alias elsewhere "${ports[@]}" -v "$D/krb:/out" freescp-e2e-krb >/dev/null
  for i in $(seq 1 40); do [ -f "$D/krb/ready" ] && return 0; sleep 0.5; done
  echo "the Kerberos server did not start:"; tail -5 "$D/run/krb-build.log"; docker logs --tail 20 freescp-e2e-krb 2>&1; return 1
}
if [ "$CMD" = krb ]; then
  mkdir -p "$D/run"; D="$(cd "$D" && pwd)"; docker network create freescp-e2e >/dev/null 2>&1
  krb_build || { cat "$D/run/krb-build.log"; exit 1; }
  krb_start; exit $?
fi
[ "$CMD" = up ] || { echo "usage: $0 up|down|krb <data-dir>"; exit 2; }

mkdir -p "$D"; D="$(cd "$D" && pwd)"
mkdir -p "$D"/{sshhome,jumphome,ftphome,ftpshome,ftpsihome,ftpscahome,tlsca,davdata,tls,keys,kbroot,run}
chmod -R 777 "$D/davdata" "$D/ftphome" "$D/ftpshome" "$D/ftpsihome" "$D/ftpscahome" 2>/dev/null

# keys + certificate
[ -f "$D/keys/k_plain" ]   || ssh-keygen -q -t ed25519 -N "" -f "$D/keys/k_plain" -C e2e-plain
[ -f "$D/keys/k_enc" ]     || ssh-keygen -q -t ed25519 -N "keypass" -f "$D/keys/k_enc" -C e2e-enc
[ -f "$D/keys/k_rsa_pem" ] || ssh-keygen -q -t rsa -b 2048 -m PEM -N "" -f "$D/keys/k_rsa_pem" -C e2e-rsa
# keys that the "agent" section loads into an ssh-agent: two the servers accept (authorized below with
# the others), and decoys they do not (in their own directory, so they are not authorized)
[ -f "$D/keys/k_agent" ]     || ssh-keygen -q -t ed25519 -N "" -f "$D/keys/k_agent" -C e2e-agent
[ -f "$D/keys/k_agent_rsa" ] || ssh-keygen -q -t rsa -b 3072 -N "" -f "$D/keys/k_agent_rsa" -C e2e-agent-rsa
mkdir -p "$D/agentkeys"
for i in $(seq 13); do [ -f "$D/agentkeys/decoy$i" ] || ssh-keygen -q -t ed25519 -N "" -f "$D/agentkeys/decoy$i" -C "e2e-decoy$i"; done
[ -f "$D/tls/cert.pem" ]   || openssl req -x509 -newkey rsa:2048 -nodes -keyout "$D/tls/key.pem" -out "$D/tls/cert.pem" -days 365 -subj "/CN=localhost" 2>/dev/null
if [ ! -f "$D/tlsca/cert.pem" ]; then
  openssl req -x509 -newkey rsa:2048 -nodes -keyout "$D/tlsca/ca.key" -out "$D/tlsca/ca.pem" -days 365 -subj "/CN=FreeSCP e2e root" \
    -addext "basicConstraints=critical,CA:TRUE" -addext "keyUsage=critical,keyCertSign,cRLSign" 2>/dev/null
  openssl req -newkey rsa:2048 -nodes -keyout "$D/tlsca/key.pem" -out "$D/tlsca/srv.csr" -subj "/CN=localhost" 2>/dev/null
  printf 'subjectAltName=DNS:localhost\nextendedKeyUsage=serverAuth\nbasicConstraints=CA:FALSE\n' > "$D/tlsca/ext.cnf"
  openssl x509 -req -in "$D/tlsca/srv.csr" -CA "$D/tlsca/ca.pem" -CAkey "$D/tlsca/ca.key" -CAcreateserial -days 300 \
    -extfile "$D/tlsca/ext.cnf" -out "$D/tlsca/cert.pem" 2>/dev/null
fi
for h in sshhome jumphome; do
  mkdir -p "$D/$h/.ssh"; cat "$D"/keys/*.pub > "$D/$h/.ssh/authorized_keys"
  chmod 700 "$D/$h/.ssh"; chmod 600 "$D/$h/.ssh/authorized_keys"
done

# (A small network of the addresses that are meant for testing networks, RFC 2544: Docker has room for some thirty if it chooses them itself, and
# other projects need those.)
docker network inspect $E >/dev/null 2>&1 || docker network create --subnet "198.18.$STACK.0/27" $E >/dev/null || { echo "no network for the test servers"; exit 1; }
[ "$STACK" != 0 ] || { krb_build & KRB_BUILD=$!; }           # meanwhile the others start
for c in $NAMES; do docker rm -f "$c" >/dev/null 2>&1; done
U="$(id -u)"; G="$(id -g)"
docker run -d --name $E-sshd --network $E --network-alias freescp-e2e-sshd -e PASSWORD_ACCESS=true -e USER_NAME=winscp -e USER_PASSWORD=winscp123 \
  -e PUID=$U -e PGID=$G -p $(port 2223):2222 -p $(port 2225):2225 -v "$D/sshhome:/config" $SSHD >/dev/null
docker run -d --name $E-jump --network $E --network-alias freescp-e2e-jump -e PASSWORD_ACCESS=true -e USER_NAME=jumper -e USER_PASSWORD=jump456 \
  -e PUID=$U -e PGID=$G -p $(port 2224):2222 -v "$D/jumphome:/config" $SSHD >/dev/null
docker run -d --name $E-ftp --network $E --network-alias freescp-e2e-ftp -e 'USERS=winscp|winscp123|/home/winscp' -e ADDRESS=127.0.0.1 -e MIN_PORT=$(port 21000) -e MAX_PORT=$(port 21010) \
  -p $(port 21):21 -p $(port 21000)-$(port 21010):$(port 21000)-$(port 21010) -v "$D/ftphome:/home/winscp" delfer/alpine-ftp-server >/dev/null
docker run -d --name $E-ftps -e 'USERS=winscp|winscp123|/home/winscp' -e ADDRESS=127.0.0.1 -e MIN_PORT=$(port 21100) -e MAX_PORT=$(port 21110) \
  -e TLS_CERT=/tls/cert.pem -e TLS_KEY=/tls/key.pem -p $(port 2121):21 -p $(port 21100)-$(port 21110):$(port 21100)-$(port 21110) \
  -v "$D/tls:/tls:ro" -v "$D/ftpshome:/home/winscp" delfer/alpine-ftp-server >/dev/null
docker run -d --name $E-ftpsca -e 'USERS=winscp|winscp123|/home/winscp' -e ADDRESS=127.0.0.1 -e MIN_PORT=$(port 21300) -e MAX_PORT=$(port 21310) \
  -e TLS_CERT=/tls/cert.pem -e TLS_KEY=/tls/key.pem -p $(port 2122):21 -p $(port 21300)-$(port 21310):$(port 21300)-$(port 21310) \
  -v "$D/tlsca:/tls:ro" -v "$D/ftpscahome:/home/winscp" delfer/alpine-ftp-server >/dev/null
docker run -d --name $E-ftpsi -e 'USERS=winscp|winscp123|/home/winscp' -p $(port 2990):990 -p $(port 21200)-$(port 21210):$(port 21200)-$(port 21210) \
  -v "$D/tls:/tls:ro" -v "$D/ftpsihome:/home/winscp" delfer/alpine-ftp-server \
  vsftpd /etc/vsftpd/vsftpd.conf -obackground=NO -olisten_port=990 -oimplicit_ssl=YES -opasv_min_port=$(port 21200) -opasv_max_port=$(port 21210) \
  -opasv_address=127.0.0.1 -orsa_cert_file=/tls/cert.pem -orsa_private_key_file=/tls/key.pem -ossl_enable=YES -oallow_anon_ssl=NO \
  -oforce_local_data_ssl=YES -oforce_local_logins_ssl=YES -ossl_ciphers=HIGH >/dev/null
docker run -d --name $E-dav --network $E --network-alias freescp-e2e-dav -e AUTH_TYPE=Basic -e USERNAME=winscp -e PASSWORD=winscp123 \
  -p $(port 8087):80 -v "$D/davdata:/var/lib/dav" bytemark/webdav >/dev/null
# MinIO: the upstream image was withdrawn from the registries; use it if it is still cached locally,
# otherwise the archived Bitnami build of the same server.
# Its files stay inside the container: on a Mac, a directory shared with Docker is behind under load. MinIO had stored "full/" (200), listed the
# directory without it a millisecond later, and FreeSCP rightly said that it did not exist.
if docker image inspect minio/minio >/dev/null 2>&1; then
  docker run -d --name $E-s3 --network $E --network-alias freescp-e2e-s3 -e MINIO_ROOT_USER=minioadmin -e MINIO_ROOT_PASSWORD=minioadmin123 \
    -p $(port 9101):9000 minio/minio server /data >/dev/null
else
  docker run -d --name $E-s3 --network $E --network-alias freescp-e2e-s3 -e MINIO_ROOT_USER=minioadmin -e MINIO_ROOT_PASSWORD=minioadmin123 \
    -e MINIO_DEFAULT_BUCKETS=testbucket -p $(port 9101):9000 bitnamilegacy/minio >/dev/null
fi

# the jump host must allow forwarding (the image ships with it off); its config appears after first start
# (edited inside the container: on a Linux host the file belongs to the container's user)
for i in $(seq 1 30); do docker exec $E-jump test -f /config/sshd/sshd_config 2>/dev/null && break; sleep 1; done
if docker exec $E-jump grep -q '^AllowTcpForwarding no' /config/sshd/sshd_config 2>/dev/null; then
  docker exec $E-jump sed -i 's/^AllowTcpForwarding no/AllowTcpForwarding yes/' /config/sshd/sshd_config
  docker restart $E-jump >/dev/null
fi

# StrictModes off: Docker Desktop shows a shared directory as owned by whoever looked at it last, for
# about a second. Another container reading the data directory was enough for sshd to refuse a good key
# ("bad ownership or modes for directory /config").
# MaxStartups: with ten logins going on at once sshd drops others by chance; many tests run at the same time.
for c in $E-sshd $E-jump; do
  for i in $(seq 1 30); do docker exec $c test -f /config/sshd/sshd_config 2>/dev/null && break; sleep 1; done
  docker exec $c sh -c 'f=/config/sshd/sshd_config; grep -q "^StrictModes no" $f && grep -q "^MaxStartups" $f && exit 0
    grep -v "^#*StrictModes\|^#*MaxStartups" $f > /tmp/c && { echo "StrictModes no"; echo "MaxStartups 500:30:1000"; cat /tmp/c; } > $f; exit 3' >/dev/null 2>&1
  [ $? -eq 3 ] && docker restart $c >/dev/null
done

# OpenSSH 9.8+ refuses a client for a while after a few failed logins ("penalty: failed
# authentication"); the suite fails logins on purpose, many in a row. Off, where sshd knows the option.
for c in $E-sshd $E-jump; do
  for i in $(seq 1 30); do docker exec $c test -f /config/sshd/sshd_config 2>/dev/null && break; sleep 1; done
  docker exec $c sh -c 'f=/config/sshd/sshd_config; grep -q "^PerSourcePenalties" $f && exit 0
    cp $f $f.bak && echo "PerSourcePenalties no" >> $f
    if /usr/sbin/sshd.pam -t -f $f -h /config/ssh_host_keys/ssh_host_ed25519_key >/dev/null 2>&1; then rm -f $f.bak; exit 3; else mv $f.bak $f; fi' >/dev/null 2>&1
  [ $? -eq 3 ] && docker restart $c >/dev/null
done

# WebDAV root: the tests create directories in it from the host (a Linux host honours the owner)
for i in $(seq 1 20); do docker exec $E-dav test -d /var/lib/dav/data 2>/dev/null && break; sleep 1; done
docker exec $E-dav chmod 777 /var/lib/dav/data 2>/dev/null

# host helpers
stop_host_helpers
PY="$(command -v python3)"
for spec in "socks 11080 socks.log" "socks 11081 socksauth.log puser ppass" "http 13128 http.log" \
            "http 13129 httpauth.log puser ppass" "http 13130 httpclose.log puser ppass close"; do
  set -- $spec; kind=$1; port=$(port $2); log=$3; shift 3
  : > "$D/run/$log"
  nohup "$PY" "$HERE/proxy.py" "$kind" "$port" "$D/run/$log" "$@" > "$D/run/proxy-$port.out" 2>&1 &
  echo $! > "$D/run/proxy-$port.pid"
done
KBD=0
if [ ! -x "$D/venv/bin/python" ]; then "$PY" -m venv "$D/venv" >/dev/null 2>&1 && "$D/venv/bin/pip" install -q asyncssh >/dev/null 2>&1; fi
if "$D/venv/bin/python" -c "import asyncssh" >/dev/null 2>&1; then
  echo "hello 2fa" > "$D/kbroot/hello.txt"
  # (once, on a runner of CI, nothing answered there, and only the tests that need them said so, much later)
  kbd() {   # kbd <port> <kind>
    nohup "$D/venv/bin/python" "$HERE/kbdint_sshd.py" $(port $1) "$D/kbroot" $2 > "$D/run/kbd-$1.out" 2>&1 & echo $! > "$D/run/kbd-$1.pid"; }
  kbd_answers() { local i; for i in $(seq 100); do (exec 3<>/dev/tcp/127.0.0.1/$(port $1)) 2>/dev/null && return 0; kill -0 "$(cat "$D/run/kbd-$1.pid")" 2>/dev/null || break; sleep 0.2; done; return 1; }
  kbd 2231 twostep; kbd 2232 rounds; kbd 2233 otponly
  for e in "2231 twostep" "2232 rounds" "2233 otponly"; do
    set -- $e; kbd_answers $1 && continue
    echo "the server for $2 does not answer; what it says:"; cat "$D/run/kbd-$1.out"
    kill "$(cat "$D/run/kbd-$1.pid")" 2>/dev/null; sleep 1; kbd $1 $2; kbd_answers $1 || { echo "nor when it is started again"; cat "$D/run/kbd-$1.out"; exit 1; }
  done
  KBD=1
fi

# an address of this machine that is not "localhost": SFTP/SCP never send localhost through a proxy
LAN="$( (ipconfig getifaddr en0 || ipconfig getifaddr en1) 2>/dev/null || hostname -I 2>/dev/null | awk '{print $1}')"

cat > "$D/env.sh" <<EOF
# written by servers.sh — sourced by e2e-features.sh
export E2E_DATA="$D"
export E2E_LAN_IP="$LAN"
export E2E_HAVE_KBDINT=$KBD
export E2E_STACK=$STACK
export E2E_SSH_PORT=$(port 2223)
EOF
# What e2e-features.sh and e2e-adversarial.sh make of the ports and containers it names
: > "$D/ports.sed"
if [ "$STACK" != 0 ]; then
  { for q in $PORTS; do [ $q = 21 ] && continue; for i in 1 2; do echo "s/(^|[^0-9.])$q([^0-9]|\$)/\\1$(port $q)\\2/g"; done; done
    # (21 is a number like any other; in the network of the containers it stays)
    echo "s/127\.0\.0\.1:21:/127.0.0.1:$(port 21):/g"; echo "s/(^|; )(FTP=.port=)21 /\\1\\2$(port 21) /"; echo "s/( port int )21;/\\1$(port 21);/g"
    echo "s/(nosftp_sshd\.py. [^ ]+ [^ ]+ )freescp-e2e-/\\1$E-/"          # (it runs docker itself)
    echo "s/(docker (exec|stop|start|restart|pause|unpause)( -u root| -d| -i| -t 0)? )freescp-e2e-/\\1$E-/g"; } > "$D/ports.sed"
fi
sleep 6
# A login that may change owners: a second sshd in the same container, for root, on port 2225.
# (as a script: who restarts the container has to start it again)
cat > "$D/sshhome/root-sshd.sh" <<'EOS'
#!/bin/sh
echo "root:rootpw789" | chpasswd
exec /usr/sbin/sshd.pam -D -e -p 2225 -f /config/sshd/sshd_config -h /config/ssh_host_keys/ssh_host_ed25519_key \
  -o PermitRootLogin=yes -o PasswordAuthentication=yes -o AllowUsers=root -o PidFile=/tmp/sshd-root.pid
EOS
chmod 755 "$D/sshhome/root-sshd.sh"
docker exec -d $E-sshd /config/root-sshd.sh >/dev/null 2>&1

# A read-only fixture for the Group column, in the sshd container's own file system (a bind mount
# shows every file as owned by whoever looks): /opt/e2e-grp, a.txt and c.txt group "users", b.txt group "root".
for i in $(seq 1 30); do
  docker exec $E-sshd sh -c 'id winscp >/dev/null 2>&1 && rm -rf /opt/e2e-grp && mkdir -p /opt/e2e-grp && cd /opt/e2e-grp &&
    for f in a b c; do echo $f > $f.txt; done && chown -R winscp:users . && chgrp root b.txt && chmod 755 . && chmod 644 *.txt' 2>/dev/null && break
  sleep 1
done
[ "$STACK" != 0 ] || { wait $KRB_BUILD; krb_start; }         # (without it only the section `kerberos` fails)
docker ps --format '{{.Names}}  {{.Status}}' | grep "$E-"
echo "data: $D   lan ip: ${LAN:-none}   2FA servers: $([ $KBD = 1 ] && echo yes || echo 'no (asyncssh not available)')"
