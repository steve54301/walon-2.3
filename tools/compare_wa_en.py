#!/usr/bin/env python3
"""Walloon -> English on the parallel text, without the stored translations.
usage: compare_wa_en.py ./walon [out.tsv]     prints mean chrF, [unknown] and guessed (?) words"""
import collections, csv, os, subprocess, sys
W = sys.argv[1]
here = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
R = list(csv.reader(open(os.path.join(here, 'corpus.tsv'), encoding='utf-8'), delimiter='\t', quoting=csv.QUOTE_NONE))[1:]
S = [r for r in R if len(r) > 2 and r[2] and 12 < len(r[1]) < 90]


def chrf(h, r, n=6):
    P = Q = k = 0
    h, r = ' '.join(h.lower().split()), ' '.join(r.lower().split())
    for i in range(1, n + 1):
        x = collections.Counter(h[j:j + i] for j in range(len(h) - i + 1))
        y = collections.Counter(r[j:j + i] for j in range(len(r) - i + 1))
        if x and y:
            o = sum((x & y).values()); P += o / sum(x.values()); Q += o / sum(y.values()); k += 1
    P /= max(k, 1); Q /= max(k, 1)
    return 500 * P * Q / (4 * P + Q) if P + Q else 0


o = subprocess.run([W, '-g', '-f', 'wa', '-t', 'en', '--corpus-file', '/dev/null'], input='\n'.join(r[1] for r in S) + '\n', capture_output=True, text=True).stdout.split('\n')
assert len(o) >= len(S), (len(o), len(S))
sc = [chrf(a, r[2]) for a, r in zip(o, S)]
print('sentences %d  mean chrF %.1f  unknown words %d  guesses %d' % (len(S), sum(sc) / len(S), sum(a.count('[') - a.count('[—]') for a in o), sum(a.count('(?)') for a in o)))
if len(sys.argv) > 2:
    with open(sys.argv[2], 'w', encoding='utf-8') as f:
        for a, r, s in zip(o, S, sc):
            f.write('%.1f\t%s\t%s\t%s\n' % (s, r[1], a, r[2]))
