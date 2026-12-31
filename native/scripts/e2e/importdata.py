#!/usr/bin/env python3
"""Site lists of other programs, for the import tests: importdata.py <dir>
  fz/sitemanager.xml, fz/filezilla.xml   FileZilla
  putty/                                  PuTTY for Unix, a file per session
  home/.ssh/config (and an included file) OpenSSH
  WinSCP.ini                              WinSCP: passwords as WinSCP obfuscates them, a host key, a workspace
"""
import base64, os, sys
from urllib.parse import quote
PORT = os.environ.get('E2E_SSH_PORT', '2223')
d = sys.argv[1]
def put(name, text):
    p = os.path.join(d, name); os.makedirs(os.path.dirname(p), exist_ok=True); open(p, 'w', encoding='utf-8').write(text)

def server(name, extra): return '<Server>' + ''.join('<%s>%s</%s>' % (k.split()[0], v, k.split()[0]) if ' ' not in k else '<%s>%s</%s>' % (k, v, k.split()[0]) for k, v in extra) + '<Name>%s</Name></Server>' % name
b64 = lambda t: base64.b64encode(t.encode()).decode()
put('fz/sitemanager.xml', '<?xml version="1.0" encoding="UTF-8"?><FileZilla3 version="3.60"><Servers>'
    + server('fz &amp; root', [('Host', '127.0.0.1'), ('Port', PORT), ('Protocol', '1'), ('Logontype', '1'), ('User', 'winscp'), ('Pass encoding="base64"', b64('winscp123')), ('Comments', 'from FileZilla'), ('RemoteDir', '1 0 6 config 6 e2e-si')])
    + '<Folder expanded="1">Work<Folder expanded="1">Deep\u00f1'
    + server('ftps', [('Host', 'ftp.example.com'), ('Port', '990'), ('Protocol', '3'), ('Logontype', '1'), ('User', 'u'), ('Pass encoding="base64"', b64('p\u00e4ss')), ('PasvMode', 'MODE_ACTIVE')])
    + '</Folder></Folder></Servers></FileZilla3>')
put('fz/filezilla.xml', '<?xml version="1.0"?><FileZilla3><Settings></Settings></FileZilla3>')

put('putty/' + quote('my box', safe=''), 'HostName=root@box.example.com\nPortNumber=2200\nProtocol=ssh\nPublicKeyFile=/no/such.ppk\nProxyMethod=2\nProxyHost=px\nProxyPort=1081\n')
put('putty/serial', 'HostName=\nProtocol=serial\n')
put('putty/Default%20Settings', 'HostName=\nProtocol=ssh\n')

put('home/.ssh/config', 'Include extra.conf\nHost web db\n  User deploy\n  Port 2201\nHost web\n  HostName web.example.com\n  ProxyJump jump@gate.example.com:2222\nHost *\n  Compression yes\n')
put('home/.ssh/extra.conf', 'Host included\n  HostName inc.example.com\n  IdentityFile ~/.ssh/id_inc\n')
put('home/.ssh/id_inc', 'x')

def scramble(password, key):
    data = (key + password).encode()
    enc = lambda b: '%02X' % ((~b & 0xFF) ^ 0xA3)
    return enc(0xFF) + enc(0) + enc(len(data)) + enc(2) + 'ABCD' + ''.join(enc(b) for b in data) + 'EF01'
def section(name, values): return '[Sessions\\%s]\n' % name + ''.join('%s=%s\n' % kv for kv in values) + '\n'
hostkey = sys.argv[2] if len(sys.argv) > 2 else ''
put('WinSCP.ini', '[Configuration\\Interface]\nRandomSeedFile=x\n\n'
    + section('Default%20Settings', [('HostName', '')])
    + section('Clients/ini%20one', [('HostName', '127.0.0.1'), ('PortNumber', PORT), ('UserName', 'winscp'), ('Password', scramble('winscp123', 'winscp127.0.0.1')), ('FSProtocol', '1'), ('Color', '16764057'), ('Note', 'line%201'), ('LocalDirectory', 'C:%5CUsers%5Cme')])
    + section('tunnel', [('HostName', 'in.example.com'), ('UserName', 'u'), ('Password', scramble('A35C', 'uin.example.com')), ('Tunnel', '1'), ('TunnelHostName', 'gate'), ('TunnelUserName', 'j'), ('TunnelPassword', scramble('gäte', 'jgate')), ('ProxyMethod', '2'), ('ProxyHost', 'px'), ('ProxyUsername', 'pu'), ('ProxyPasswordEnc', scramble('ppw', 'pupx'))])
    + section('master', [('HostName', 'm.example.com'), ('UserName', 'u'), ('Password', 'A35D414243')])
    + section('old%20ftp', [('HostName', 'ftp.example.com'), ('PortNumber', '21'), ('UserName', 'u'), ('Password', scramble('x', 'uftp.example.com')), ('FSProtocol', '5'), ('Ftps', '3'), ('PublicKeyFile', '')])
    + section('My%20Workspace/0000', [('HostName', 'hidden'), ('IsWorkspace', '1')])
    + ('[SshHostKeys]\n%s\n' % hostkey if hostkey else ''))
