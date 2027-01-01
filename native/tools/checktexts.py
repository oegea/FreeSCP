#!/usr/bin/env python3
"""Is every text a person sees translated? (ctest and CI)

 1. No visible literal in native/ui-qt without T() or TN() (translate.h). What is not for people is in NOT_SHOWN and EXCEPTIONS, with the reason.
 2. Spanish and Catalan are complete: every text has an entry in i18n/ES.json (WinSCP's) or i18n/own_ES.json (ours), and in CA.json or
    own_CA.json. A text that is the same in that language is in own_*.json, too: somebody has looked at it.
 3. Placeholders (%1, %L2, and %s of the engine's messages, in this order) are the same in every translation, and so are the patterns
    like !S and \\n that a text explains. A mnemonic is there where the English text has one.
 4. Nothing in own_*.json that is not used (or that WinSCP's own translation says as well).

Usage: native/tools/checktexts.py [--coverage | --missing | --list]
"""
import collections, glob, json, os, re, sys

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import gentranslations as gen

UI = os.path.join(gen.ROOT, 'native', 'ui-qt')
I18N = os.path.join(UI, 'i18n')

# calls whose texts nobody reads in the interface
NOT_SHOWN = {
    'output of scripted runs and the diagnostics log, English in every language': 'fprintf printf log note logLine LogLine FCtx.log',
    'names: of objects, icons, settings, environment variables, programs': 'setObjectName appIcon value setValue beginGroup remove contains startsWith endsWith find findText findChild inherits property setProperty '
        'qEnvironmentVariable qEnvironmentVariableIsEmpty qEnvironmentVariableIntValue qputenv getenv qgetenv hook execDialog QSettings QKeySequence QFontInfo compare num v arrange sectionEntry QStandardPaths setOrganizationName setApplicationName',
    'markup and patterns': 'setStyleSheet QRegularExpression QRegularExpressionMatch snprintf',
    'D-Bus and URL headers': 'secretCall createSignal createMethodCall connect disconnect setRawHeader call',
    'styles of Qt': 'QProxyStyle create',
    'compile time': 'static_assert',
}
COMPLETE = {'ES': 'Spanish', 'CA': 'Catalan'}          # the languages every text has to be in
QUIET = {name for names in NOT_SHOWN.values() for name in names.split()}

# (call, which argument): a name in the settings of the toolbars; what is shown is beside it
IDENTIFIERS = {('bars.add', 1), ('button', 2)}

# (file, pattern of the text, reason)
EXCEPTIONS = [
    ('scriptcode.h', r'^-log=|^\n\nresult=', 'code'),
    ('scriptrunner.cpp', r'^ (-|\[site)|^(KeyGen|Output|Comment|ChangePassphrase|Certificate|FingerprintScan)$|^(SSH|TLS/SSL) |^Cannot (read|write)', 'the syntax of the command line; -info as in WinSCP, which has it in English only'),
    ('*', r'^[ \u2013-]*(FreeSCP|WinSCP|PuTTY|OpenSSH|FileZilla|Amazon|Google (Cloud|Drive API|Drive|Photos|Cloud Storage)|google cloud storage|Dropbox|Box|iCloud Drive|Proton Drive|Windows / SMB|Backblaze B2|Azure Blob Storage|Kerberos|Qt|Fusion|Terminal|Finder)$', 'names'),
    ('*', r'^(</?[a-z][^>]*>|%\d|[^A-Za-z<%])*$', 'markup without words'),
    ('cloudstorage.cpp', r'^(Name|Sensitive|Description|Hide|Help|Required|Advanced|Type|Exclusive|Provider|Examples|Value|Options|State|Error|Option|google photos)$', "members of rclone's answers, a type of it"),
    ('cloudstorage.cpp', r'</(h1|p|main)>|^<!DOCTYPE', 'markup of the page the browser shows'),
    ('rclonefs.cpp', r'^(Inplace|Features|Precision|About|Name|Size|rclone \(|rclone: %s|Trying to open directory "%s"\.|not found)$', "members of rclone's answers, the session log"),
    ('enginebridge.cpp', r'^REENTRANT|native port \(engine|^A command of the console\.', 'diagnostics log'),
    ('enginebridge.cpp', r'^find $| -type d|&& find |^Protocol$|OPENSSH PRIVATE KEY|^Default Settings$|^Too many authentication failures$|^PRIVATE KEY$|^master password$', 'commands, file formats, what the server says, an exception that is caught here'),
    ('enginebridge.cpp', r'^(SITE|USER|OPEN) %', 'what FTP proxies are told, as WinSCP shows it'),
    ('enginebridge.cpp', r'# Your command', 'part of a script for WinSCP'),
    ('enginebridge.h', r'^connect %host|^ls -la$', 'commands'),
    ('main.cpp', r'^Network error: No route to host', "a test's error"),
    ('main.cpp', r'^command -v|^#!/bin/bash|^trap |EXIT HUP INT TERM', 'a shell script'),
    ('main.cpp', r'\(incomplete\)', 'the name of a directory'), ('main.cpp', r'^%1 at %2%$', 'for scripted runs'),
    ('filepanel.h', r'^(Filter|Back|Forward|Refresh|Tree|Transfer|Edit|Delete|Rename|Properties|New|Select|Unselect)$', 'identifiers of toolbar buttons; what is shown is beside them'),
    ('locations.cpp', r'^(Add|Remove|Rename|Move|Up|Down|Keys)$', 'parts of object names; what is shown is beside them'),
    ('siteadvanced.cpp', r'^((Environment|Connection|SSH)(/[A-Z].*)?|Note|Label)$', 'pages by their identifiers (NavPages::arrange), part of an object name'),
    ('helppages.h', r'.', 'pages by their identifiers (NavPages::arrange), and those of the documentation'),
    ('transferdialog.cpp', r'^Default$', 'part of an object name'), ('overwrite.cpp', r'^Yes$', "a scripted run's answer"),
    ('main.cpp', r'^<div align', 'markup, and the names of protocols'),
    ('customcommands.cpp', r'^(touch|lpr|grep|tar) |archive.tgz', 'commands'),
    ('editwith.cpp', r'^gedit ', 'a command'), ('preferences.cpp', r'^gedit ', 'a command'),
    ('*', r'^((Ctrl|Shift|Alt)\+)+\w+$', 'keys'), ('textcheck.cpp', r'.', 'for scripted runs'),
    ('siteadvanced.cpp', r'^[a-z]{2}(-[a-z]+)+-\d$', 'regions of S3'),
    ('siteadvanced.cpp', r'^(nc -X|sudo su|ls -)', 'commands'),
    ('prefpages.cpp', r'^(Helvetica|Menlo|DejaVu|Courier|AaBbCc|index\.html|Arial)', 'fonts and their sample'),
    ('secrets.cpp', r'^ ?-? ?(proxy|SSH tunnel|session token|encryption key|FTP account|client certificate)$|^FreeSCP saved site password$|^((FreeSCP:? )?master password)$', 'names of keychain items that are there already'),
    ('history.h', r'^Mask$', 'the name of a list in the settings'), ('console.cpp', r'^Commands$', 'the name of a list in the settings'),
    ('siteadvanced.cpp', r'^TLS 1\.\d$', 'versions'),
    ('power.cpp', r'^(shut down|tell application)', 'a command'),
    ('sessionurl.cpp', r'^\[Desktop Entry\]', 'a .desktop file'),
    ('editor.cpp', r'^\(mixed\)$', 'for scripted runs'),
    ('updateinstall.cpp', r'anchor apple|field\.1\.2|CFBundleShortVersionString', "codesign's requirement"),
    ('updatesign.h', r'^FreeSCP update 1', 'what is signed'),
    ('toolbars.cpp', r'QToolButton \{', 'a style'),
    ('toolbars.h', r'QToolButton\[', 'a style'),
    ('translate.cpp', r'.', 'the languages in their own language'),
    ('editorlogic.h', r'^UTF-8 with BOM$', 'TN is not needed: the same everywhere'),
]

TOKEN = re.compile(r'''//[^\n]*|/\*.*?\*/|R"(\w*)\(.*?\)\1"|(?:u8|u|U|L)?"(?:[^"\\\n]|\\.)*"|'(?:[^'\\\n]|\\.)+'|[A-Za-z_]\w*(?:(?:::|\.|->)[A-Za-z_]\w*)*|\d[\w.']*|\n|\s+|.''', re.S)
LITERAL = re.compile(r'(?:R|u8|u|U|L)?"')
SIMPLE = {'n': b'\n', 't': b'\t', 'r': b'\r'}


def value(token):
    """what the compiler makes of a literal"""
    raw = re.match(r'R"(\w*)\((.*)\)\1"', token, re.S)
    if raw:
        return raw.group(2)
    out, i, x = bytearray(), 0, token[token.index('"') + 1:-1]
    while i < len(x):
        if x[i] != '\\':
            out += x[i].encode()
            i += 1
        elif m := re.match(r'\\x([0-9A-Fa-f]+)', x[i:]):
            out.append(int(m.group(1), 16) & 255)
            i += len(m.group(0))
        elif m := re.match(r'\\([0-7]{1,3})', x[i:]):
            out.append(int(m.group(1), 8))
            i += len(m.group(0))
        elif m := re.match(r'\\u([0-9A-Fa-f]{4})', x[i:]):
            out += chr(int(m.group(1), 16)).encode()
            i += 6
        else:
            out += SIMPLE.get(x[i + 1], x[i + 1].encode())
            i += 2
    return out.decode('utf-8', 'replace')


# here every word counts, also a single one in small letters ("seconds")
SHOWN = {'QLabel', 'setText', 'setTitle', 'setToolTip', 'setSuffix', 'setPrefix', 'setSpecialValueText', 'setPlaceholderText', 'setWindowTitle', 'showMessage', 'addItem', 'addItems', 'addRow',
         'QCheckBox', 'QRadioButton', 'QPushButton', 'QGroupBox', 'addAction', 'addMenu', 'addTab', 'appMessage', 'setInformativeText', 'setLabelText', 'setHeaderLabels', 'setHorizontalHeaderLabels'}


def literals(source):
    """(line, text, the calls it is an argument of, compared?, looked up?, [innermost call, which argument]); literals written one after the other are one text"""
    tokens, line = [], 1
    for m in TOKEN.finditer(source):
        t = m.group(0)
        if not (t.isspace() or t.startswith('//') or t.startswith('/*')):
            tokens.append((t, line))
        line += t.count('\n')
    stack, i = [], 0
    while i < len(tokens):
        t, line = tokens[i]
        before = tokens[i - 1][0] if i else ''
        if LITERAL.match(t):
            text, first = '', i
            while i < len(tokens) and LITERAL.match(tokens[i][0]):
                text += value(tokens[i][0])
                i += 1
            near = [x[0] for x in tokens[max(0, first - 2):first]], [x[0] for x in tokens[i:i + 2]]
            compared = near[0][-1:] == ['='] and near[0][:1] in (['='], ['!']) or near[1] in (['=', '='], ['!', '='])
            yield line, text, [s[0] for s in stack if s[0]], compared, bool(stack) and stack[-1][0] in ('T', 'TN', 'said') and stack[-1][1] == 0, (stack[-1] if stack else ['', 0])
            continue
        if t in '([{':
            stack.append([before if t == '(' and re.match(r'[A-Za-z_]', before) else '', 0])
        elif t in ')]}' and stack:
            stack.pop()
        elif t == ',' and stack:
            stack[-1][1] += 1
        i += 1


def visible(text, call=''):
    """does it look like something to be read?"""
    if call in SHOWN and re.search(r'[a-z]{3}', text) and not re.search(r'[/<#.*]', text):
        return True
    t = text.replace('&&', '\0').replace('&', '').replace('\0', '&').split('\t')[0]
    if not re.search(r'[A-Za-z]{2}', t):
        return False
    if re.match(r'(Q[A-Z]\w+[ {:#]|<[a-z]+ style|\*\.|application/|text/|(color|padding|margin|border)[:-])', t):
        return False
    if ' ' in t.strip() and re.search(r'[A-Za-z]{2,}[ \u2026.:!?]|(^| )[A-Z]?[a-z]{2,}$', t):
        return True
    return t.strip() == 'OK' or bool(re.match(r'\([a-z ]+\)$|[A-Z][a-z]+(-[a-z]+)?(/[A-Z]?[a-z]+)*[\u2026.:]*$', t.strip()))


def scan():
    """the texts of T() and TN(): text -> places; the visible literals without"""
    texts, bare = collections.defaultdict(list), []
    for path in sorted(p for e in ('cpp', 'h', 'mm') for p in glob.glob(os.path.join(UI, '*.' + e))):
        name, scripted = os.path.basename(path), 0
        source = open(path, encoding='utf-8').read()
        if name == 'main.cpp':              # the commands of scripted runs, up to the end
            scripted = source.count('\n', 0, source.index('// WINSCP_UITEST="cmd;cmd;..."')) + 1
        lines = source.split('\n')
        for line, text, calls, compared, marked, place in literals(source):
            call = calls[-1] if calls else ''
            if marked:
                texts[text].append(f'{name}:{line}')
                continue
            if scripted and line > scripted or not visible(text, re.split(r'::|\.|->', call)[-1]) or compared or lines[line - 1].lstrip().startswith('#'):
                continue
            if any(re.split(r'::|\.|->', c)[-1] in QUIET or c in QUIET for c in calls):
                continue
            if tuple(place) in IDENTIFIERS:
                continue
            if any(f in ('*', name) and re.search(p, text) for f, p, _ in EXCEPTIONS):
                continue
            bare.append((name, line, text))
    return texts, bare


def words(text):
    """what is looked up: without the shortcut after a tab, as in translate.cpp"""
    return gen.key(text if '\n' in text else text.split('\t')[0])


def loose(key):
    """as in translate.cpp"""
    return key[:1] + key[1:].lower()


class Language:
    def __init__(self, code):
        def read(name):
            path = os.path.join(I18N, name + '.json')
            return json.load(open(path, encoding='utf-8')) if os.path.exists(path) else {}
        self.winscp, self.own = read(code), read('own_' + code)
        self.ui = {**self.winscp.get('ui', {}), **self.own.get('ui', {})}
        self.loose = {loose(k): v for k, v in self.ui.items()}

    def find(self, text):
        k = words(text)
        return self.ui.get(k) or self.loose.get(loose(k))


def slots(text):
    return sorted(re.findall(r'%L?[1-9]', text))


def explained(text):
    """patterns a text is about: !S, !?prompt?, %host, \\n written out"""
    return sorted(set(re.findall(r'(?<![\w!])!(?:[A-Z@#&/^`!](?![a-z]))|%(?:proxy)?(?:host|port|user|pass)\b|\\[nrt]\b', text)))


def main():
    texts, bare = scan()
    complete = {code: Language(code) for code in COMPLETE}
    spanish = complete['ES']
    if '--list' in sys.argv:
        print('\n'.join(sorted(texts)))
        return
    if '--missing' in sys.argv:
        print(json.dumps({words(t): '' for t in sorted(texts, key=lambda t: texts[t]) if not spanish.find(t)}, ensure_ascii=False, indent=0))
        return
    if '--coverage' in sys.argv:
        for path in sorted(glob.glob(os.path.join(I18N, '*.json'))):
            code = os.path.basename(path)[:-5]
            if not code.startswith('own_'):
                n = sum(1 for t in texts if Language(code).find(t)) if (lang := Language(code)) is None else sum(1 for t in texts if lang.find(t))
                print(f'{code}: {n} of {len(texts)} texts of the interface ({100 * n // len(texts)} %), {len(lang.winscp["engine"])} messages of the engine')
        return
    wrong = [f'{f}:{n}: not in T(): {t!r}' for f, n, t in bare]
    for code, language in complete.items():
        for t, places in texts.items():
            found = language.find(t)
            if found is None:
                wrong.append(f'{places[0]}: no {COMPLETE[code]}: {t!r}')
            elif explained(t) != explained(found):
                wrong.append(f'{places[0]}: {explained(t)} but {explained(found)} in {COMPLETE[code]}: {t!r}')
    for path in sorted(glob.glob(os.path.join(I18N, '*.json'))):
        for k, v in json.load(open(path, encoding='utf-8')).get('ui', {}).items():
            if slots(k) != slots(v):
                wrong.append(f'{os.path.basename(path)}: other placeholders: {k!r} -> {v!r}')
    used = {words(t) for t in texts}
    ids, english = gen.resource_ids()
    messages = {str(ids[n]): t for n, t in english.items() if n in ids}
    for code, language in complete.items():
        for k, v in language.own.get('ui', {}).items():
            if k not in used:
                wrong.append(f'own_{code}.json: not used: {k!r}')
            if language.winscp['ui'].get(k) == v:
                wrong.append(f"own_{code}.json: WinSCP's translation is the same: {k!r}")
        for k, v in language.own.get('engine', {}).items():
            if k not in messages or gen.placeholders(messages[k]) != gen.placeholders(v):
                wrong.append(f'own_{code}.json: message {k}: not one of the engine, or with other arguments')
    print('\n'.join(wrong))
    print(f'{len(texts)} texts, {len(wrong)} problems')
    sys.exit(1 if wrong else 0)


if __name__ == '__main__':
    main()
