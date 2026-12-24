#!/usr/bin/env python3
"""Are the app's translations whole? python3 tools/check-lang.py
Every line the code shows (tr("...") and N_("...") in src/) must be in every assets/lang/*.tsv, and nothing else; {1}, {2},
the buttons' names and the spaces that set a hint's parts apart must be the same in both."""
import glob, os, re, sys
os.chdir(os.path.dirname(os.path.dirname(os.path.abspath(__file__))))
lines = {}
for p in sorted(glob.glob('src/*.cpp')):
    for m in re.finditer(r'\b(?:tr|N_)\(("(?:[^"\\]|\\.)*")', open(p, encoding='utf-8').read()):
        lines[m[1][1:-1].replace('\\"', '"')] = None
# (the keys' own names go through tr() as they're drawn: src/keyboard.cpp)
for k in ('Shift', 'del', 'space', '🌐 Language'): lines[k] = None
if '--list' in sys.argv: print('\n'.join(lines)); sys.exit()
TOKEN = re.compile(r'\{[12]\}|\bF\+|(?<![\w])(?:L/R|[ABXYLR])(?![\w\'])(?! category)|\bStart\b(?! of)|480p|720p30|RG DS Plus|RG DS|▼|🌐|  ·  | · |https?://\S+|dev\.twitch\.tv/console|\S*client_id\.txt|Client ID|minecraft')
bad = 0
for p in sorted(glob.glob('assets/lang/*.tsv')):
    have = {}
    for n, l in enumerate(open(p, encoding='utf-8').read().split('\n'), 1):
        if not l or l[0] == '#': continue
        en, tab, to = l.partition('\t')
        why = 'no tab' if not tab else 'twice' if en in have else 'not in the code' if en not in lines else 'empty' if not to else None
        if not why and sorted(TOKEN.findall(en)) != sorted(TOKEN.findall(to)): why = f'{sorted(TOKEN.findall(en))} became {sorted(TOKEN.findall(to))}'
        if not why and (to != to.strip() or en.count('   ') != to.count('   ') or '\t' in to): why = 'the spaces differ'
        if why: print(f'{p}:{n}: {why}: {en!r} -> {to!r}'); bad += 1
        have[en] = to
    for en in lines:
        if en not in have: print(f'{p}: missing: {en!r}'); bad += 1
print(len(lines), 'lines,', len(glob.glob('assets/lang/*.tsv')), 'languages,', bad, 'wrong')
sys.exit(bad > 0)
