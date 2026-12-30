#!/usr/bin/env python3
"""The translations of the interface, taken from WinSCP's own (translations/*.ini).

WinSCP's files name each text by its place (form, component, property; or the id of a resource string). FreeSCP looks texts up by
their English original, so this pairs both: "ui" = English text of a form or resource string -> translation; "engine" = id of a resource
string -> translation (what LoadStr() returns to the engine). In "ui" the arguments are those of T() (%1, %2; WinSCP's are %s, %d), and
texts made of parts ("caption|hint", "**question**, blank line, explanation") are there in parts, too.
Texts that only FreeSCP has are in i18n/own_<LANG>.json, by hand (checktexts.py).

Usage: native/tools/gentranslations.py [--check]      writes native/ui-qt/i18n/<LANG>.json; --check only compares (CI)
"""
import collections, glob, json, os, re, sys

ROOT = os.path.normpath(os.path.join(os.path.dirname(os.path.abspath(__file__)), '..', '..'))
OUT = os.path.join(ROOT, 'native', 'ui-qt', 'i18n')
MIN_ENGINE = 0.90            # languages WinSCP itself no longer keeps up are left out


def read(path):
    data = open(path, 'rb').read()
    for enc in ('utf-8-sig', 'utf-16'):
        try:
            return data.decode(enc).replace('\r', '')
        except UnicodeError:
            pass
    return data.decode('cp1252').replace('\r', '')


def key(text):
    """What is compared: without the mnemonic and what follows the words. Same rule in translate.h."""
    text = re.sub(r'&(?=\S)', '', text.replace('&&', '\0')).replace('\0', '&')
    return re.sub(r'(\s*(\.\.\.|\u2026|:))+$', '', text).strip()


def dfm_string(v):
    return ''.join(m.group(1).replace("''", "'") if m.group(1) is not None else ''.join(chr(int(c)) for c in re.findall(r'\d+', m.group(2)))
                   for m in re.finditer(r"'((?:[^']|'')*)'|((?:#\d+)+)", v))


def form_texts(path):
    """component path + property -> English text"""
    out, stack, lines, i = {}, [], read(path).split('\n'), 0
    while i < len(lines):
        line = lines[i].strip()
        m = re.match(r'(?:object|inherited|inline) (?:(\w+): )?(\w+)', line)
        if m:
            stack.append(m.group(1) or m.group(2))
        elif line == 'item':
            stack.append('<item>')
        elif line in ('end', 'end>'):
            if stack:
                stack.pop()
        else:
            m = re.match(r'([\w.]+) = ?(.*)$', line)
            if m:
                v = m.group(2)
                if v == '(':                                       # a list: Items.Strings = ( 'a' 'b' )
                    n = 0
                    while i + 1 < len(lines) and not v.endswith(')'):
                        i += 1
                        v = lines[i].strip()
                        out['.'.join(stack[1:] + [m.group(1), str(n)])] = dfm_string(v)
                        n += 1
                else:
                    while (v == '' or v.endswith('+')) and i + 1 < len(lines) and re.match(r"\s*['#]", lines[i + 1]):
                        i += 1
                        v = v.rstrip('+').rstrip() + ' ' + lines[i].strip()       # ('a' + 'b' is not 'a''b')
                    if re.match(r"['#]", v):
                        out['.'.join(stack[1:] + [m.group(1)])] = dfm_string(v)
        i += 1
    return out


def resource_ids():
    """name -> id, name -> English text"""
    ids, texts = {}, {}
    for h in glob.glob(os.path.join(ROOT, 'source', 'resource', '*.h')):
        for m in re.finditer(r'#define\s+(\w+)\s+(\d+)', read(h)):
            ids[m.group(1)] = int(m.group(2))
    for rc in glob.glob(os.path.join(ROOT, 'source', 'resource', 'Texts*.rc')):
        for m in re.finditer(r'^[ \t]+(\w+)\s*,((?:\s*"(?:[^"\\]|\\.|"")*")+)', read(rc), re.M):
            texts[m.group(1)] = unescape(''.join(re.findall(r'"((?:[^"\\]|\\.|"")*)"', m.group(2))).replace('""', '"'))
    return ids, texts


def unescape(t):
    return re.sub(r'\\(x[0-9A-Fa-f]{1,4}|.)', lambda m: {'n': '\n', 'r': '', 't': '\t'}.get(m.group(1), chr(int(m.group(1)[1:], 16)) if m.group(1)[0] == 'x' and len(m.group(1)) > 1 else m.group(1)), t)


def ini(path):
    out, section = collections.defaultdict(dict), None
    for line in read(path).split('\n'):
        m = re.match(r'\[(.+)\]$', line)
        if m:
            section = m.group(1)
            continue
        m = re.match(r'([^;=][^=]*)="(.*)"$', line)
        if m and section:
            out[section][m.group(1)] = unescape(m.group(2))
    return out


def placeholders(t):
    """the arguments a text takes: they must be the same, in the same order (Format reads them by type)"""
    return re.findall(r'%(?:\d+:)?[-+ 0-9.]*[a-zA-Z]', t.replace('%%', ''))


def arguments(t):
    """'%s of %d' -> '%1 of %2'; None if there are too many"""
    n = 0
    def number(m):
        nonlocal n
        if m.group(0) == '%%':
            return '%'
        n += 1
        at = int(m.group(1)) + 1 if m.group(1) else n
        return f'%{at}' if at < 10 else '%0'
    t = re.sub(r'%%|%(?:(\d+):)?[-+ 0-9.]*[a-zA-Z]', number, t)
    return None if '%0' in t else t


def parts(original, text):
    """the pairs a text is made of: caption|hint, main question / explanation"""
    out = []
    for split in (lambda t: t.split('|'), lambda t: [p.strip('*') for p in re.split(r'\n *\n', t)]):
        a, b = split(original), split(text)
        if len(a) > 1 and len(a) == len(b):
            out += [(x.strip(), y.strip()) for x, y in zip(a, b)]
    if original.startswith('**') and text.startswith('**'):
        out.append((original.replace('**', ''), text.replace('**', '').strip()))
    return [(a, b) for a, b in out if b and re.search(r'[A-Za-z]{2}', a) and placeholders(a) == placeholders(b)]


def generate():
    forms = {os.path.basename(p): form_texts(p) for p in glob.glob(os.path.join(ROOT, 'source', '**', '*.dfm'), recursive=True)}
    ids, english = resource_ids()
    result, report = {}, []
    for path in sorted(glob.glob(os.path.join(ROOT, 'translations', '*.ini'))):
        lang = os.path.basename(path)[:-4]
        if lang in ('version', 'XXE', 'XXK'):
            continue
        votes, lesser, engine, refused = collections.defaultdict(collections.Counter), collections.defaultdict(collections.Counter), {}, 0
        def vote(to, a, b):
            a, b = arguments(a), arguments(b)
            if a and b and key(a):
                to[key(a)][b] += 1
        for section, entries in ini(path).items():
            source = forms.get(section) if section.endswith('.dfm') else english if section.startswith('Texts') else None
            if source is None:
                continue
            for name, text in entries.items():
                original = source.get(name)
                if not original or not text or not re.search(r'[A-Za-z]{2}', original):
                    continue
                if placeholders(original) != placeholders(text):
                    refused += 1
                    continue
                vote(votes, original, text)
                for a, b in parts(original, text):
                    vote(lesser, a, b)
                if source is english and name in ids:
                    engine[str(ids[name])] = text
        if len(engine) < MIN_ENGINE * len([n for n in english if n in ids and re.search('[A-Za-z]{2}', english[n])]):
            report.append(f'{lang}: left out ({len(engine)} messages)')
            continue
        for k, c in lesser.items():
            if k not in votes:
                votes[k] = c
        ui = {k: c.most_common(1)[0][0] for k, c in votes.items() if c.most_common(1)[0][0] != k}
        result[lang] = {'engine': dict(sorted(engine.items(), key=lambda x: int(x[0]))), 'ui': dict(sorted(ui.items()))}
        report.append(f'{lang}: {len(ui)} texts, {len(engine)} messages, {refused} refused (arguments differ)')
    return result, report


def main():
    result, report = generate()
    check, stale = '--check' in sys.argv, []
    os.makedirs(OUT, exist_ok=True)
    for lang, data in result.items():
        path, text = os.path.join(OUT, lang + '.json'), json.dumps(data, ensure_ascii=False, indent=0) + '\n'
        if check:
            if not os.path.exists(path) or open(path, encoding='utf-8').read() != text:
                stale.append(lang)
        else:
            open(path, 'w', encoding='utf-8').write(text)
    print('\n'.join(report))
    if stale:
        sys.exit('not up to date (run native/tools/gentranslations.py): ' + ' '.join(stale))


if __name__ == '__main__':
    main()
