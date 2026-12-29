#!/usr/bin/env python3
"""Answers the requests of an S3 client without checking anything, and writes them down (standard library only).

  minis3.py <port> <logfile>

A line for each request: method, path, then "name=value" for the headers host, authorization, x-amz-security-token and
x-amz-request-payer. There is one bucket, "bucket1", with one file, "f.txt". Listens on 127.0.0.1.
"""
import http.server, sys

NS = 'xmlns="http://s3.amazonaws.com/doc/2006-03-01/"'
BUCKETS = '<?xml version="1.0"?><ListAllMyBucketsResult %s><Owner><ID>o</ID></Owner><Buckets><Bucket><Name>bucket1</Name><CreationDate>2026-01-01T00:00:00.000Z</CreationDate></Bucket></Buckets></ListAllMyBucketsResult>' % NS
FILES = ('<?xml version="1.0"?><ListBucketResult %s><Name>bucket1</Name><Prefix></Prefix><MaxKeys>1000</MaxKeys><IsTruncated>false</IsTruncated><Contents><Key>f.txt</Key>'
         '<LastModified>2026-01-01T00:00:00.000Z</LastModified><ETag>"x"</ETag><Size>1</Size><StorageClass>STANDARD</StorageClass><Owner><ID>o</ID></Owner></Contents></ListBucketResult>' % NS)


class H(http.server.BaseHTTPRequestHandler):
    protocol_version = "HTTP/1.1"

    def log_message(self, *a):
        pass

    def do_GET(self):
        h = " ".join("%s=%s" % (n, self.headers.get(n, "-").replace(" ", "")) for n in ("host", "authorization", "x-amz-security-token", "x-amz-request-payer"))
        with open(sys.argv[2], "a") as f:
            f.write("%s %s %s\n" % (self.command, self.path, h))
        body = (BUCKETS if self.path.split("?")[0] == "/" and not self.headers.get("host", "").startswith("bucket1.") else FILES).encode()
        self.send_response(200)
        self.send_header("Content-Type", "application/xml")
        self.send_header("Content-Length", str(len(body)))
        self.end_headers()
        if self.command != "HEAD":
            self.wfile.write(body)

    do_HEAD = do_GET


s = http.server.ThreadingHTTPServer(("127.0.0.1", int(sys.argv[1])), H)
with open(sys.argv[2], "a") as f:
    f.write("ready\n")
s.serve_forever()
