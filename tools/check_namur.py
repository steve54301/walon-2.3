"""How often does walon spell a word the way the Namur dictionary does?
Run from the walon folder after building:  python3 tools/check_namur.py ./walon
tools/namur_pairs.tsv: rifondou word, spelling in Ch. Denis's dictionary, French."""
import subprocess, sys
W = sys.argv[1] if len(sys.argv) > 1 else './walon'
pairs = [l.rstrip('\n').split('\t')[:2] for l in open('tools/namur_pairs.tsv', encoding='utf-8')]
words = sorted({r for r, _ in pairs})
out = subprocess.run([W, '-f', 'wa', '-t', 'feller', '-d', 'namur', '--tsv'], input='\n'.join(words) + '\n', capture_output=True, text=True).stdout
got = {}
for l in out.splitlines():
    f = l.split('\t')
    if len(f) > 2 and f[2].lower() == f[0]: got.setdefault(f[0], []).append(f[1])
first = sum(bool(got.get(r)) and got[r][0] == n for r, n in pairs)
print('words', len(pairs), ' spelled as in the book', first, '= %.0f%%' % (100 * first / len(pairs)))
