#!/usr/bin/env python3
"""Score walon on ptitprince.tsv without letting it look the sentences up.
usage: compare_book.py ./walon [train|heldout|all] [out.tsv]

Source ids end in :train, :valid or :test. The rules were learned from the train rows only, so "heldout" (valid + test)
shows how well they carry over to sentences they were not made from.
Prints mean chrF (0-100, higher = closer to the translation) and the number of unknown [words] per direction."""
import collections, csv, os, re, subprocess, sys
W = sys.argv[1]
part = sys.argv[2] if len(sys.argv) > 2 else 'heldout'
here = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
R = list(csv.reader(open(os.path.join(here, 'ptitprince.tsv'), encoding='utf-8'), delimiter='\t', quoting=csv.QUOTE_NONE))[1:]
R = [r for r in R if part == 'all' or (r[3].endswith(':train')) == (part == 'train')]


def norm(s):
    return re.sub(r'\s+', ' ', re.sub(r'[«»—–"!?.,;:…()]', ' ', s.lower().replace('’', "'"))).strip()


def chrf(h, r, n=6):
    P = Q = k = 0
    h, r = norm(h), norm(r)
    for i in range(1, n + 1):
        x = collections.Counter(h[j:j + i] for j in range(len(h) - i + 1))
        y = collections.Counter(r[j:j + i] for j in range(len(r) - i + 1))
        if x and y:
            o = sum((x & y).values()); P += o / sum(x.values()); Q += o / sum(y.values()); k += 1
    P /= max(k, 1); Q /= max(k, 1)
    return 500 * P * Q / (4 * P + Q) if P + Q else 0


rows = []
for name, f, t, a, b in (('Walloon -> English', 'wa', 'en', 1, 2), ('English -> Walloon', 'en', 'wa', 2, 1)):
    o = subprocess.run([W, '-g', '-f', f, '-t', t, '--corpus-file', '/dev/null'], input='\n'.join(r[a] for r in R) + '\n',
                       capture_output=True, text=True).stdout.split('\n')
    assert len(o) >= len(R), (len(o), len(R))
    sc = [chrf(x, r[b]) for x, r in zip(o, R)]
    unk = sum(len(re.findall(r'\[[^\]]+\]', x)) for x in o)
    print('%s: %d sentences  mean chrF %.1f  unknown words %d' % (name, len(R), sum(sc) / len(sc), unk))
    rows += [(name, '%.1f' % s, r[a], x, r[b]) for s, x, r in zip(sc, o, R)]
if len(sys.argv) > 3:
    with open(sys.argv[3], 'w', encoding='utf-8') as g:
        g.write('direction\tscore\tinput\twalon\ttranslation\n' + ''.join('\t'.join(x) + '\n' for x in rows))
