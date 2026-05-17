#!/usr/bin/env python3
"""Convert legacy string-resource .txt files to flat JSON.

The legacy format was parsed by LexYacc/StrRes.l + StrRes.y. Each entry is

    IDENT   "quoted value"

with C-style block comments and // line comments allowed between entries.
A quoted value may not contain a double quote or a newline (the lexer rule
was [^"\\n]*), so no string escaping exists in the source format.

Output is a flat JSON object { "IDENT": "value", ... } that preserves the
order entries appear in the file. Run with no arguments to convert every
.txt file in Assets/Messages/Strings; pass explicit paths to convert a subset.
"""
import json
import sys
from pathlib import Path


def parse_str_res(text):
    """Return a list of (id, value) pairs from legacy string-resource text."""
    tokens = []
    i = 0
    n = len(text)
    line = 1
    while i < n:
        c = text[i]
        if c == '\n':
            line += 1
            i += 1
        elif text.startswith('/*', i):
            end = text.find('*/', i + 2)
            if end == -1:
                raise ValueError(f'unterminated block comment at line {line}')
            line += text.count('\n', i, end)
            i = end + 2
        elif text.startswith('//', i):
            end = text.find('\n', i)
            i = n if end == -1 else end
        elif c == '"':
            end = text.find('"', i + 1)
            newline = text.find('\n', i + 1)
            if end == -1 or (newline != -1 and newline < end):
                raise ValueError(f'unterminated string at line {line}')
            tokens.append(('STR', text[i + 1:end]))
            i = end + 1
        elif c.isalpha():
            j = i + 1
            while j < n and (text[j].isalnum() or text[j] in '-_'):
                j += 1
            tokens.append(('ID', text[i:j]))
            i = j
        elif c in ' \t\r':
            i += 1
        else:
            raise ValueError(f'unexpected character {c!r} at line {line}')

    pairs = []
    k = 0
    while k < len(tokens):
        kind, value = tokens[k]
        if kind != 'ID':
            raise ValueError(f'expected identifier, got {kind} {value!r}')
        if k + 1 >= len(tokens) or tokens[k + 1][0] != 'STR':
            raise ValueError(f'identifier {value!r} is not followed by a string')
        pairs.append((value, tokens[k + 1][1]))
        k += 2
    return pairs


def convert(src):
    src = Path(src)
    pairs = parse_str_res(src.read_text(encoding='latin-1'))

    data = {}
    for key, value in pairs:
        if key in data:
            print(f'  warning: duplicate id {key!r} in {src.name}', file=sys.stderr)
        data[key] = value

    dst = src.with_suffix('.json')
    dst.write_text(json.dumps(data, indent=2, ensure_ascii=True) + '\n', encoding='ascii')
    print(f'{src.name}: {len(pairs)} strings -> {dst.name}')


def main(argv):
    args = argv[1:]
    if not args:
        root = Path(__file__).resolve().parent.parent
        strings_dir = root / 'InterstellarOutpost' / 'Assets' / 'Messages' / 'Strings'
        args = sorted(str(p) for p in strings_dir.glob('*.txt'))
    for path in args:
        convert(path)
    return 0


if __name__ == '__main__':
    sys.exit(main(sys.argv))
