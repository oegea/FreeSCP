#!/usr/bin/env python3
"""Amazon S3 and its Security Token Service, as far as permissions (ACLs) and roles need them. Standard library only.

  miniaws.py <port> <logfile> [<cert.pem> <key.pem>] [option ...]

Plain HTTP on 127.0.0.1:<port> is an S3 server (path style). It is an HTTP proxy, too: CONNECT <name>.amazonaws.com:443 is answered by itself, with
that certificate, so that the client believes to be at Amazon; anything else is refused. The user is AKIDUSER / SECRETUSER. Signatures (SigV4) are
calculated and compared: a wrong key, region, service or token does not get in.
Files of the bucket "bucket1": a.txt, b.txt, locked.txt (its ACL cannot be changed), c.txt, hidden.txt (its ACL cannot be read), and those uploaded.
Roles: arn:aws:iam::1:role/good, and any other is denied.
Options:  expire=<n>   the credentials of a role are good for n requests, those of the next time it is taken on again
          disabled     ACLs are disabled for the bucket: they can be read, not changed (Amazon's default for new buckets)
          roleonly     the user can take on the role and nothing else
A line of <logfile> for every request: method, host, path, access key; "ACL <file> <grants>" for what was set. Tags are asked for in vain (501).
"""
import datetime, hashlib, hmac, socket, ssl, sys, threading, urllib.parse
import xml.etree.ElementTree as ET
from xml.sax.saxutils import escape

port, logfile = int(sys.argv[1]), sys.argv[2]
pem = [a for a in sys.argv[3:] if a.endswith(".pem")]
opts = dict(a.partition("=")[::2] for a in sys.argv[3:] if not a.endswith(".pem"))
S3NS, XSI, GROUPS = "http://s3.amazonaws.com/doc/2006-03-01/", "http://www.w3.org/2001/XMLSchema-instance", "http://acs.amazonaws.com/groups/"
OWNER = "a" * 64; OTHER = "b" * 64
lock = threading.Lock()
users = {"AKIDUSER": {"secret": "SECRETUSER", "token": None, "left": None}}
files = {n: b"content of " + n.encode() for n in ("a.txt", "b.txt", "c.txt", "hidden.txt", "locked.txt")}
acls = {n: [("id", OWNER, "FULL_CONTROL")] for n in files}
acls["b.txt"] += [("group", "global/AllUsers", "READ"), ("id", OTHER, "READ")]      # (another account: it is not shown, and has to stay)
acls["c.txt"] += [("group", "global/AuthenticatedUsers", "READ"), ("group", "global/AuthenticatedUsers", "READ_ACP")]
if pem:
    context = ssl.SSLContext(ssl.PROTOCOL_TLS_SERVER); context.load_cert_chain(*pem)


def log(line):
    with lock, open(logfile, "a") as f:
        f.write(line + "\n")


class Refused(Exception):
    def __init__(self, status, code, message):
        super().__init__(code); self.status, self.code, self.message = status, code, message


def mac(key, t):
    return hmac.new(key, t.encode(), hashlib.sha256).digest()


def who(method, path, query, headers, body, service):
    """The access key of a request, if its signature is right"""
    given = headers.get("authorization", "")
    if not given.startswith("AWS4-HMAC-SHA256 "): raise Refused(403, "AccessDenied", "Access Denied")
    part = dict(p.strip().split("=", 1) for p in given[17:].split(","))
    key, day, region, svc, _ = part["Credential"].split("/")
    u = users.get(key)
    if u is None: raise Refused(403, "InvalidAccessKeyId", "The AWS Access Key Id you provided does not exist in our records.")
    if (svc, region) != (service, "us-east-1"): raise Refused(400, "AuthorizationHeaderMalformed", "wrong service or region: %s %s" % (svc, region))
    names = part["SignedHeaders"].split(";")
    pairs = sorted(urllib.parse.parse_qsl(query, keep_blank_values=True))
    q = lambda s: urllib.parse.quote(s, safe="-_.~")
    payload = headers.get("x-amz-content-sha256") or hashlib.sha256(body).hexdigest()
    request = "\n".join([method, path, "&".join(q(a) + "=" + q(b) for a, b in pairs), "".join("%s:%s\n" % (n, " ".join(headers[n].split())) for n in names), ";".join(names), payload])
    text = "AWS4-HMAC-SHA256\n%s\n%s\n%s" % (headers["x-amz-date"], "/".join((day, region, svc, "aws4_request")), hashlib.sha256(request.encode()).hexdigest())
    k = mac(mac(mac(mac(("AWS4" + u["secret"]).encode(), day), region), svc), "aws4_request")
    if hmac.new(k, text.encode(), hashlib.sha256).hexdigest() != part["Signature"]: raise Refused(403, "SignatureDoesNotMatch", "The request signature we calculated does not match")
    if payload not in ("UNSIGNED-PAYLOAD", hashlib.sha256(body).hexdigest()): raise Refused(400, "XAmzContentSHA256Mismatch", "body")
    if headers.get("x-amz-security-token") != u["token"]: raise Refused(403, "InvalidToken", "The provided token is malformed or otherwise invalid.")
    if u["left"] is not None:
        if u["left"] <= 0: raise Refused(400, "ExpiredToken", "The provided token has expired.")
        u["left"] -= 1
    return key


def acl_xml(name):
    out = ""
    for kind, who_, right in acls[name]:
        g = '<ID>%s</ID><DisplayName>n%s</DisplayName>' % (who_, who_[0]) if kind == "id" else "<URI>%s%s</URI>" % (GROUPS, who_)
        out += '<Grant><Grantee xmlns:xsi="%s" xsi:type="%s">%s</Grantee><Permission>%s</Permission></Grant>' % (XSI, "CanonicalUser" if kind == "id" else "Group", g, right)
    return '<AccessControlPolicy xmlns="%s"><Owner><ID>%s</ID><DisplayName>na</DisplayName></Owner><AccessControlList>%s</AccessControlList></AccessControlPolicy>' % (S3NS, OWNER, out)


tags = {}


def set_acl(name, body):
    grants = []
    tree = ET.fromstring(body); strip = lambda t: t.rpartition("}")[2]
    for g in tree.iter():
        if strip(g.tag) != "Grant": continue
        v = {strip(x.tag): (x.text or "") for x in g.iter()}
        grants.append(("id", v["ID"], v["Permission"]) if "ID" in v else ("group", v["URI"].replace(GROUPS, ""), v["Permission"]))
    short = lambda k, w: {OWNER: "owner", OTHER: "other"}.get(w, w.rpartition("/")[2])
    log("ACL %s %s" % (name, ",".join(sorted("%s:%s" % (short(k, w), r) for k, w, r in grants)) or "(none)"))
    if name.startswith("locked"): raise Refused(403, "AccessDenied", "Access Denied")
    if "disabled" in opts: raise Refused(400, "AccessControlListNotSupported", "The bucket does not allow ACLs")
    acls[name] = grants


def sts(method, path, query, headers, body):
    who(method, path, query, headers, body, "sts")
    q = dict(urllib.parse.parse_qsl(query))
    if q.get("Action") != "AssumeRole" or q.get("Version") != "2011-06-15": raise Refused(400, "InvalidAction", "InvalidAction")
    log("ROLE %s as %s" % (q["RoleArn"], q["RoleSessionName"]))
    if q["RoleArn"] != "arn:aws:iam::1:role/good": raise Refused(403, "AccessDenied", "User is not authorized to perform: sts:AssumeRole on resource: " + q["RoleArn"])
    with lock:
        n = len(users); key = "ASIAROLE%d" % n
        users[key] = {"secret": "ROLESECRET%d" % n, "token": "ROLETOKEN/%d+==" % n, "left": int(opts["expire"]) if "expire" in opts else None}
    until = (datetime.datetime.now(datetime.timezone.utc) + datetime.timedelta(hours=1)).strftime("%Y-%m-%dT%H:%M:%SZ")
    return ('<AssumeRoleResponse xmlns="https://sts.amazonaws.com/doc/2011-06-15/"><AssumeRoleResult><AssumedRoleUser><AssumedRoleId>x:y</AssumedRoleId><Arn>z</Arn></AssumedRoleUser>'
            '<Credentials><AccessKeyId>%s</AccessKeyId><SecretAccessKey>%s</SecretAccessKey><SessionToken>%s</SessionToken><Expiration>%s</Expiration></Credentials></AssumeRoleResult>'
            '<ResponseMetadata><RequestId>r</RequestId></ResponseMetadata></AssumeRoleResponse>' % (key, users[key]["secret"], users[key]["token"], until)).encode()


def s3(method, path, query, headers, body):
    key = who(method, path, query, headers, body, "s3")
    if "roleonly" in opts and key == "AKIDUSER": raise Refused(403, "AccessDenied", "Access Denied")
    q = dict(urllib.parse.parse_qsl(query, keep_blank_values=True))
    bucket, _, name = urllib.parse.unquote(path).lstrip("/").partition("/")
    when = "2026-01-01T00:00:00.000Z"
    if not bucket:
        return ('<ListAllMyBucketsResult xmlns="%s"><Owner><ID>%s</ID></Owner><Buckets><Bucket><Name>bucket1</Name><CreationDate>%s</CreationDate></Bucket></Buckets></ListAllMyBucketsResult>' % (S3NS, OWNER, when)).encode()
    if bucket != "bucket1": raise Refused(404, "NoSuchBucket", "The specified bucket does not exist")
    if not name:
        found = [n for n in sorted(files) if n.startswith(q.get("prefix", ""))]
        rows = "".join('<Contents><Key>%s</Key><LastModified>%s</LastModified><ETag>"x"</ETag><Size>%d</Size><StorageClass>STANDARD</StorageClass><Owner><ID>%s</ID></Owner></Contents>' % (escape(n), when, len(files[n]), OWNER) for n in found)
        return ('<ListBucketResult xmlns="%s"><Name>bucket1</Name><Prefix>%s</Prefix><MaxKeys>1000</MaxKeys><IsTruncated>false</IsTruncated>%s</ListBucketResult>' % (S3NS, escape(q.get("prefix", "")), rows)).encode()
    if "tagging" in q and "tags" in opts and name in files:
        if method == "PUT":
            got = [[(x.text or "") for x in t] for t in ET.fromstring(body).iter() if t.tag.rpartition("}")[2] == "Tag"]
            tags[name] = got; log("TAGS %s %s" % (name, " ".join("%s=%s" % (k, v) for k, v in got))); return b""
        if name.startswith("locked"): raise Refused(403, "AccessDenied", "Access Denied")
        return ('<Tagging xmlns="%s"><TagSet>%s</TagSet></Tagging>' % (S3NS, "".join("<Tag><Key>%s</Key><Value>%s</Value></Tag>" % (escape(k), escape(v)) for k, v in tags.get(name, [])))).encode()
    if "tagging" in q: raise Refused(501, "NotImplemented", "A header you provided implies functionality that is not implemented")
    if method == "PUT" and "acl" not in q:
        files[name] = body; acls.setdefault(name, [("id", OWNER, "FULL_CONTROL")]); log("STORED %s %d" % (name, len(body))); return b""
    if name not in files: raise Refused(404, "NoSuchKey", "The specified key does not exist.")
    if "acl" in q:
        if method == "PUT": set_acl(name, body); return b""
        if name.startswith("hidden"): raise Refused(403, "AccessDenied", "Access Denied")
        return acl_xml(name).encode()
    if method == "DELETE": del files[name]; return b""
    return files[name]


def http(c, tunnelled):
    f = c.makefile("rb")
    while True:
        line = f.readline().decode("latin-1").split()
        if len(line) < 3: return
        method, target = line[0], line[1]; headers = {}
        while True:
            h = f.readline().decode("latin-1").rstrip("\r\n")
            if not h: break
            n, _, v = h.partition(":"); headers[n.strip().lower()] = v.strip()
        if method == "CONNECT":
            log("CONNECT " + target)
            host, _, p = target.partition(":")
            if tunnelled or not pem or not host.endswith(".amazonaws.com") or p != "443": c.sendall(b"HTTP/1.1 403 No\r\nContent-Length: 0\r\n\r\n"); return
            c.sendall(b"HTTP/1.1 200 Connection established\r\n\r\n")
            return http(context.wrap_socket(c, server_side=True), host)
        body = f.read(int(headers.get("content-length") or 0))
        path, _, query = target.partition("?")
        used = headers.get("authorization", "").partition("Credential=")[2].partition("/")[0]
        log("%s %s %s key=%s" % (method, headers.get("host", "-"), target.partition("&RoleArn")[0], used or "-"))
        try: status, answer = 200, (sts if str(tunnelled).startswith("sts.") else s3)(method, path, query, headers, body)
        except Refused as e:
            log("* refused: " + e.code); status = e.status
            answer = ("<Error><Code>%s</Code><Message>%s</Message><RequestId>r</RequestId></Error>" % (e.code, escape(e.message))).encode()
            if str(tunnelled).startswith("sts."): answer = b'<ErrorResponse xmlns="https://sts.amazonaws.com/doc/2011-06-15/">' + answer + b"</ErrorResponse>"
        c.sendall(("HTTP/1.1 %d X\r\nContent-Type: application/xml\r\nLast-Modified: Thu, 01 Jan 2026 00:00:00 GMT\r\nETag: \"x\"\r\nContent-Length: %d\r\n\r\n" % (status, len(answer))).encode() + (b"" if method == "HEAD" else answer))


def guarded(c):
    try: http(c, False)
    except (OSError, ssl.SSLError): pass
    finally: c.close()


s = socket.create_server(("127.0.0.1", port))
log("* ready")
while True:
    threading.Thread(target=guarded, args=(s.accept()[0],), daemon=True).start()
