# 13. Kerberos: the system's library, on by default, and the host key still counts

- Status: accepted
- Date: 2026-12-29

## Context

PuTTY's code for GSSAPI (Kerberos) was in the tree and switched off. WinSCP attempts the login by default, delegates nothing and leaves the
key exchange off. Three things are different here: a library may be missing, a notebook has a valid ticket away from its company's network,
and with the key exchange PuTTY does not look at the known host keys at all.

## Decision

- The system's library is loaded when an SSH connection first wants it (GSS.framework; MIT's `libgssapi_krb5.so.2`, else Heimdal's
  `libgssapi.so.3`), never linked. Without one, nothing is attempted and nothing is said. FreeSCP does not get tickets and does not store them.
- **The login is attempted by default, as in WinSCP.** Without a ticket it costs reading the ticket cache: no DNS, no KDC.
  With a ticket the KDC has to be asked, and one that does not answer kept Apple's library for 132 seconds, longer than a server waits
  for a login. So this is given up after 15 seconds, and not tried again for a minute; the login goes on with the password.
- **A host key that is known has to match, also with the GSSAPI key exchange**: the same warning as ever, Cancel by default. A host that is not
  known causes no question, as in WinSCP: Kerberos has vouched for it. Its key is then required of the other connections of the session.
- Delegation and the key exchange are off by default.
- **WebDAV, since 2027-01-01** (*Negotiate*): as WinSCP, over TLS only, with the same library and the same limit of 15 seconds. neon's own code for it is used. A server that refuses the ticket is
  offered the password next; the ticket is in no log. FTP stays without: WinSCP has switched it off (`MPEXT_NO_GSS`).

## Consequences

This is stricter than WinSCP, by two guarded changes in PuTTY ([UPSTREAM-PATCHES](../porting/UPSTREAM-PATCHES.md)). OpenSSH sends its host key only after
the login, so with the key exchange and delegation the ticket is with the server - one that Kerberos has identified - before
the warning comes. A key exchange that fails half-way (a wrong clock) ends the connection, as in WinSCP. A ticket and a mute KDC cost 15 seconds
once; "Attempt GSSAPI authentication" can be switched off for the site.
