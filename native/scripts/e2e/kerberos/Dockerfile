# The Kerberos server of the section `kerberos` of e2e-features.sh: a KDC with two realms and Debian's OpenSSH,
# which has the GSSAPI key exchange (upstream's and Alpine's have not). Built by e2e/servers.sh.
FROM debian:trixie-slim@sha256:faa19aad47c2bab02ff384beff2e98af8a452d6a089015a639b502e123d48979
RUN apt-get update -o Acquire::Retries=5 && DEBIAN_FRONTEND=noninteractive apt-get install -y --no-install-recommends -o Acquire::Retries=5 \
      openssh-server krb5-kdc krb5-admin-server krb5-user faketime \
      apache2 libapache2-mod-auth-gssapi openssl \
    && rm -rf /var/lib/apt/lists/*
COPY krb5.conf /etc/krb5.conf
COPY start.sh /start.sh
CMD ["bash", "/start.sh"]
