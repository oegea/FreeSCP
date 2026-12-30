#!/usr/bin/env python3
"""Temporary credentials of the MinIO test server (AWS's AssumeRole): prints "<access key> <secret key> <session token>".

Usage: ststoken.py <port> <user> <password>      (standard library only: the curl of older systems signs this wrongly)
"""
import datetime, hashlib, hmac, re, sys, urllib.request

port, user, password = sys.argv[1:4]
host, region, service = '127.0.0.1:' + port, 'us-east-1', 'sts'
body = 'Action=AssumeRole&Version=2011-06-15&DurationSeconds=3600'
now = datetime.datetime.now(datetime.timezone.utc).strftime('%Y%m%dT%H%M%SZ')
sha = lambda t: hashlib.sha256(t.encode()).hexdigest()
mac = lambda key, t: hmac.new(key, t.encode(), hashlib.sha256).digest()
names = 'content-type;host;x-amz-date'
request = f'POST\n/\n\ncontent-type:application/x-www-form-urlencoded\nhost:{host}\nx-amz-date:{now}\n\n{names}\n{sha(body)}'
scope = f'{now[:8]}/{region}/{service}/aws4_request'
key = mac(mac(mac(mac(('AWS4' + password).encode(), now[:8]), region), service), 'aws4_request')
signature = hmac.new(key, f'AWS4-HMAC-SHA256\n{now}\n{scope}\n{sha(request)}'.encode(), hashlib.sha256).hexdigest()
r = urllib.request.Request(f'http://{host}/', body.encode(), {
    'Content-Type': 'application/x-www-form-urlencoded', 'X-Amz-Date': now,
    'Authorization': f'AWS4-HMAC-SHA256 Credential={user}/{scope}, SignedHeaders={names}, Signature={signature}'})
answer = urllib.request.build_opener(urllib.request.ProxyHandler({})).open(r, timeout=20).read().decode()
print(*(re.search(f'<{t}>([^<]+)<', answer).group(1) for t in ('AccessKeyId', 'SecretAccessKey', 'SessionToken')))
