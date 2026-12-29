#!/bin/bash
# Runs in the container freescp-e2e-krb. Users alice (password alicepw) and bob (bobpw); only alice@E2E.TEST has a
# ticket, which lets her in as alice and as nobody else.
#   KDC   10088 E2E.TEST, 10089 OTHER.TEST (no trust between them)
#   sshd  2261 GSSAPI: login and key exchange        2262 the same, its clock an hour ahead
#         2263 no GSSAPI                             2264 as 2261, with another host key
#         2265 as 2261, but its key is that of another host (a ticket for this one is worth nothing there)
#         2266 GSSAPI login, no GSSAPI key exchange
# Written to /out for the client: krb5.conf and the ticket caches good, expired, other (alice@OTHER.TEST).
set -euo pipefail
for u in alice bob; do id $u >/dev/null 2>&1 || useradd -m -s /bin/bash $u; echo "$u:${u}pw" | chpasswd; done
rm -rf /srv/kdc; mkdir -p /srv/kdc /run/sshd
cat > /srv/kdc/kdc.conf <<CONF
[logging]
  kdc = STDERR
[realms]
  E2E.TEST = {
    database_name = /srv/kdc/e2e
    key_stash_file = /srv/kdc/e2e.stash
    kdc_listen = 10088
    kdc_tcp_listen = 10088
    max_life = 365d
    max_renewable_life = 365d
  }
  OTHER.TEST = {
    database_name = /srv/kdc/other
    key_stash_file = /srv/kdc/other.stash
    kdc_listen = 10089
    kdc_tcp_listen = 10089
    max_life = 365d
  }
CONF
export KRB5_KDC_PROFILE=/srv/kdc/kdc.conf
for r in E2E.TEST OTHER.TEST; do
  kdb5_util create -s -r $r -P "throw-away" >/dev/null
  kadmin.local -r $r -q "modprinc -maxlife 365d krbtgt/$r@$r" >/dev/null
  kadmin.local -r $r -q "addprinc -maxlife 365d -pw alicepw alice@$r" >/dev/null
done
for h in localhost 127.0.0.1 freescp-e2e-krb elsewhere; do
  kadmin.local -r E2E.TEST -q "addprinc -maxlife 365d -randkey host/$h@E2E.TEST" >/dev/null
  f=/srv/kdc/host.keytab; [ $h = elsewhere ] && f=/srv/kdc/elsewhere.keytab
  kadmin.local -r E2E.TEST -q "ktadd -k $f host/$h@E2E.TEST" >/dev/null
done
krb5kdc -n -r E2E.TEST -r OTHER.TEST &       # (-n: its log goes to `docker logs`)
for i in $(seq 50); do (: < /dev/tcp/127.0.0.1/10089) 2>/dev/null && break; sleep 0.1; done
[ -f /srv/hostkey2 ] || ssh-keygen -q -t ed25519 -N "" -f /srv/hostkey2

mkdir -p /out
echo alicepw | kinit -f -l 300d -c FILE:/out/good.tmp alice@E2E.TEST >/dev/null
echo alicepw | kinit -f -l 300d -c FILE:/out/other.tmp alice@OTHER.TEST >/dev/null
echo alicepw | kinit -f -l 2s -c FILE:/out/expired.tmp alice@E2E.TEST >/dev/null
chmod 644 /out/*.tmp; for t in good other expired; do mv -f /out/$t.tmp /out/$t; done
cp /etc/krb5.conf /out/krb5.conf; chmod 644 /out/krb5.conf

serve() {   # serve <port> <keytab> <host key> <GSSAPI login> <GSSAPI key exchange> [command to run it with]
  local port=$1 keytab=$2 key=$3 login=$4 kex=$5; shift 5
  KRB5_KTNAME=FILE:/srv/kdc/$keytab.keytab "$@" /usr/sbin/sshd -D -e -f /dev/null -p $port -h $key -o PidFile=none -o UsePAM=no \
    -o PasswordAuthentication=yes -o KbdInteractiveAuthentication=no -o "Subsystem=sftp internal-sftp" -o PerSourcePenalties=no -o MaxStartups=100 \
    -o GSSAPIAuthentication=$login -o GSSAPIKeyExchange=$kex -o GSSAPIStrictAcceptorCheck=no -o LogLevel=VERBOSE &
}
K=/etc/ssh/ssh_host_ed25519_key
serve 2261 host $K yes yes env
serve 2262 host $K yes yes faketime -f +3600s
serve 2263 host $K no no env
serve 2264 host /srv/hostkey2 yes yes env
serve 2265 elsewhere $K yes yes env
serve 2266 host $K yes no env
touch /out/ready
wait -n
