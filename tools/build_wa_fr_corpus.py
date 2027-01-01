#!/usr/bin/env python3
"""Build a sentence-aligned Walloon-French corpus for OPUS-MT / Marian training
from two editions of "Le Petit Prince":

  wa: https://wa.wikisource.org/wiki/Li_Ptit_Prince_(Hendschel,_2000)
  fr: https://gutenberg.net.au/ebooks03/0300771h.html

Needs Python 3.8+ and nothing else.

    python3 build_wa_fr_corpus.py                 # download, align, write ./wa-fr
    python3 build_wa_fr_corpus.py --tag '>>wln<<' # also prefix French sources with a
                                                  # target token (multi-target models)

Pages are cached in <out>/cache, so later runs are offline. If a download is
blocked, save the page from a browser under the cache name the script prints.
"""
import argparse
import collections
import difflib
import functools
import html
import html.parser
import math
import pathlib
import random
import re
import sys
import time
import unicodedata
import urllib.parse
import urllib.request

FR_URL = "https://gutenberg.net.au/ebooks03/0300771h.html"
WA_TITLE = "Li_Ptit_Prince_(Hendschel,_2000)"
WA_URL = "https://wa.wikisource.org/w/index.php?action=render&title="
NAME = "LePetitPrince.fr-wa"
ROMAN = ("I II III IV V VI VII VIII IX X XI XII XIII XIV XV XVI XVII XVIII XIX "
         "XX XXI XXII XXIII XXIV XXV XXVI XXVII").split()


# ---------------------------------------------------------------- download

def fetch(url, path):
    if not path.exists():
        print("downloading", url)
        req = urllib.request.Request(
            url, headers={"User-Agent": "wa-fr-corpus-builder/1.0 (personal use)"})
        try:
            with urllib.request.urlopen(req, timeout=60) as r:
                data = r.read()
        except OSError as e:
            sys.exit(f"Could not download {url}\n  {e}\n"
                     f"Save that page from a browser as {path} and run again.")
        path.write_bytes(data)
        time.sleep(1)
    data = path.read_bytes()
    try:
        return data.decode("utf-8")
    except UnicodeDecodeError:          # the French page declares no charset
        return data.decode("cp1252", "replace")


# ------------------------------------------------------------ HTML to blocks

class Blocks(html.parser.HTMLParser):
    """Flatten HTML into text blocks, one per paragraph-like element."""
    BREAK = {"p", "div", "br", "hr", "li", "ul", "ol", "dl", "dd", "dt", "table",
             "tr", "td", "th", "h1", "h2", "h3", "h4", "h5", "h6", "blockquote",
             "center", "section", "header", "footer"}
    SKIP = {"script", "style", "head"}

    def __init__(self):
        super().__init__(convert_charrefs=True)
        self.blocks, self.buf, self.skip = [], [], 0

    def flush(self):
        text = re.sub(r"\s+", " ", "".join(self.buf)).strip()
        if text:
            self.blocks.append(text)
        self.buf = []

    def handle_starttag(self, tag, attrs):
        if tag in self.SKIP:
            self.skip += 1
        if tag in self.BREAK:
            self.flush()

    def handle_endtag(self, tag):
        if tag in self.SKIP:
            self.skip = max(0, self.skip - 1)
        if tag in self.BREAK:
            self.flush()

    def handle_data(self, data):
        if not self.skip:
            self.buf.append(data)


def blocks_of(markup):
    p = Blocks()
    p.feed(markup)
    p.close()
    p.flush()
    return p.blocks


def french_chapters(markup):
    """{0: dedication, 1..27: chapters}. Chapter 27 includes the epilogue."""
    out, cur = {}, None
    for b in blocks_of(markup):
        m = re.fullmatch(r"CHAPITRE ([IVXL]+)\.?", b)   # upper case: skips the TOC
        if b == "DEDICACE" or b == "DÉDICACE":
            cur = 0
        elif b == "PREMIER CHAPITRE":
            cur = 1
        elif m and m.group(1) in ROMAN:
            cur = ROMAN.index(m.group(1)) + 1
        elif b == "THE END":
            break
        elif cur is not None:
            out.setdefault(cur, []).append(b)
            continue
        if cur is not None:
            out.setdefault(cur, [])
    return out


def walloon_page(markup, heading):
    """Body of one Wikisource page: after its heading, before notes and links."""
    blocks = blocks_of(markup)
    starts = [i for i, b in enumerate(blocks) if b.rstrip(" .") == heading]
    if not starts:
        sys.exit(f"Heading '{heading}' not found: the Walloon page layout changed.")
    body = []
    for b in blocks[starts[-1] + 1:]:
        if re.match(r"(Hårdêyes? difoûtrinnes?|Note Wikisourd|Categoreyes)\b", b):
            break
        body.append(b)
    return body


# ----------------------------------------------------- cleaning and splitting

def clean(s):
    s = unicodedata.normalize("NFC", html.unescape(s))
    s = s.replace("\u00ad", "").replace("\u200b", "")
    s = re.sub(r"[\u00a0\u202f\u2009]", " ", s)
    s = re.sub(r"[’‘ʼ]", "'", s)
    s = re.sub(r"«\s*|\s*»|[“”]", '"', s)
    s = s.replace("…", "...")
    s = re.sub(r"^[-–—]\s*", "- ", s)                 # dialogue dash
    s = re.sub(r"\.\.\.(?=[^\W\d_])", "... ", s)      # "ça...Tiens" -> "ça... Tiens"
    s = re.sub(r"\s+([,.!?;:])", r"\1", s)            # same spacing on both sides
    return re.sub(r"\s+", " ", s).strip()


SPLIT = re.compile(r'(?<=[.!?])("?)\s+(?=["(\-]*\s?[^\W\d_a-zà-ÿœ])')


def sentences(paragraph):
    s = SPLIT.sub(lambda m: m.group(1) + "\n", clean(paragraph))
    return [x.strip() for x in s.split("\n") if re.search(r"\w", x)]


def chapter_sentences(blocks):
    """[(sentence, paragraph number)]"""
    return [(s, n) for n, b in enumerate(blocks) for s in sentences(b)]


# ------------------------------------------------------------------ alignment

# Share of each group type expected in literary translation: (fr, wa) -> prior.
BEADS = {(1, 1): .84, (1, 2): .05, (2, 1): .05, (2, 2): .012, (1, 3): .008,
         (3, 1): .008, (1, 0): .008, (0, 1): .008}


@functools.lru_cache(None)
def words(s):
    s = s.lower().replace("å", "a").replace("œ", "oe")
    s = "".join(c for c in unicodedata.normalize("NFD", s)
                if not unicodedata.combining(c))
    return tuple(re.findall(r"[a-z]{3,}|\d+", s))


@functools.lru_cache(None)
def similar(a, b):
    """Spelling similarity of two words (Walloon and French share many roots)."""
    if a == b:
        return 1.0
    if a.isdigit() or b.isdigit() or min(len(a), len(b)) < 4:
        return 0.0
    m = difflib.SequenceMatcher(None, a, b, autojunk=False)
    if m.real_quick_ratio() <= .55 or m.quick_ratio() <= .55:
        return 0.0
    return max(0.0, (m.ratio() - .55) / .45)


class Scorer:
    def __init__(self, ratio, lexicon=None):
        self.ratio, self.lexicon = ratio, lexicon or {}
        self.cache = {}

    def word(self, f, w):
        return max(similar(f, w), self.lexicon.get((f, w), 0.0))

    def overlap(self, fs, ws):
        """0..1, how much of each side has a counterpart on the other."""
        key = (fs, ws)
        if key not in self.cache:
            f, w = words(fs), words(ws)
            if not f or not w:
                v = 0.0
            else:
                v = (sum(max(self.word(x, y) for y in w) for x in f) / len(f)
                     + sum(max(self.word(x, y) for x in f) for y in w) / len(w)) / 2
            self.cache[key] = v
        return self.cache[key]

    def length_cost(self, lf, lw):
        """Gale-Church: -log probability of this length difference."""
        mean = (lf + lw / self.ratio) / 2
        d = (lw - lf * self.ratio) / math.sqrt(6.8 * max(mean, 1))
        return -math.log(max(math.erfc(abs(d) / math.sqrt(2)), 1e-9))


def join(items):
    return " ".join(s for s, _ in items)


def align(fr, wa, scorer):
    n, m = len(fr), len(wa)
    band = 15 + .15 * m         # stay near the diagonal of the chapter
    best = {(0, 0): (0.0, None)}
    for i in range(n + 1):
        for j in range(m + 1):
            if (i, j) not in best:
                continue
            base = best[i, j][0]
            for (a, b), prior in BEADS.items():
                x, y = i + a, j + b
                if x > n or y > m or (abs(y - x * m / max(n, 1)) > band
                                      and (x, y) != (n, m)):
                    continue
                f, w = fr[i:x], wa[j:y]
                cost = -math.log(prior)
                if a and b:
                    fs, ws = join(f), join(w)
                    length = scorer.length_cost(len(fs), len(ws))
                    cost += length
                    # Weighted by the sentences covered, so that merging
                    # sentences does not pay off by itself.
                    cost += 5 * (a + b) / 2 * (
                        1 - 2 * (scorer.overlap(fs, ws) if length < 12 else 0))
                    # Merging over a paragraph break is less likely.
                    cost += .7 * (f[-1][1] - f[0][1] + w[-1][1] - w[0][1])
                else:
                    cost += 2.5
                if (x, y) not in best or base + cost < best[x, y][0]:
                    best[x, y] = (base + cost, (i, j))
    path, at = [], (n, m)
    while best[at][1] is not None:
        prev = best[at][1]
        path.append((fr[prev[0]:at[0]], wa[prev[1]:at[1]]))
        at = prev
    return path[::-1]


def learn_lexicon(groups, rounds=8):
    """IBM Model 1 in both directions; keeps word pairs both directions like."""
    pairs = [(words(join(f)), words(join(w))) for f, w in groups if f and w]
    pairs = [(f, w) for f, w in pairs if f and w]

    def model(data):
        t = collections.defaultdict(lambda: 1.0)
        for _ in range(rounds):
            count, total = collections.Counter(), collections.Counter()
            for src, tgt in data:
                for y in tgt:
                    z = sum(t[x, y] for x in src)
                    if not z:
                        continue
                    for x in src:
                        c = t[x, y] / z
                        count[x, y] += c
                        total[x] += c
            t = collections.defaultdict(
                float, {k: v / total[k[0]] for k, v in count.items()})
        return t

    fw, wf = model(pairs), model([(w, f) for f, w in pairs])
    seen = collections.Counter()
    for f, w in pairs:
        seen.update((x, y) for x in set(f) for y in set(w))
    return {k: min(1.0, 2 * math.sqrt(fw[k] * wf[k[1], k[0]]))
            for k, c in seen.items() if c >= 2 and fw[k] * wf[k[1], k[0]] > .01}


# --------------------------------------------------------------------- output

def write_lines(path, lines):
    path.write_text("".join(x + "\n" for x in lines), encoding="utf-8", newline="\n")


def write_tmx(path, rows):
    esc = functools.partial(html.escape, quote=False)
    out = ['<?xml version="1.0" encoding="UTF-8"?>', '<tmx version="1.4">',
           '<header creationtool="build_wa_fr_corpus" creationtoolversion="1.0" '
           'segtype="sentence" o-tmf="plain" adminlang="en" srclang="fr" '
           'datatype="plaintext"/>', "<body>"]
    out += [f'<tu><tuv xml:lang="fr"><seg>{esc(r["fr"])}</seg></tuv>'
            f'<tuv xml:lang="wa"><seg>{esc(r["wa"])}</seg></tuv></tu>' for r in rows]
    write_lines(path, out + ["</body>", "</tmx>"])


def main():
    ap = argparse.ArgumentParser(description=__doc__.split("\n\n")[0])
    ap.add_argument("--out", default="wa-fr", type=pathlib.Path)
    ap.add_argument("--min-score", type=float, default=.25,
                    help="pairs below this go to review.tsv only (default .25)")
    ap.add_argument("--heldout", type=float, default=.05,
                    help="share for valid and for test, each (default .05)")
    ap.add_argument("--tag", default="",
                    help="target token put before French sources in the split files")
    ap.add_argument("--seed", type=int, default=1)
    a = ap.parse_args()
    cache = a.out / "cache"
    cache.mkdir(parents=True, exist_ok=True)

    fr = french_chapters(fetch(FR_URL, cache / "fr.html"))
    if sorted(fr) != list(range(28)):
        sys.exit(f"Expected a dedication and 27 French chapters, got {sorted(fr)}")

    def wa_page(sub, heading):
        title = WA_TITLE + ("/" + sub if sub else "")
        return walloon_page(fetch(WA_URL + urllib.parse.quote(title),
                                  cache / f"wa_{sub or 'main'}.html"), heading)

    wa = {0: wa_page("", "Divanzouve")}
    for n, r in enumerate(ROMAN, 1):
        wa[n] = wa_page(r, r)
    wa[27] += wa_page("Cloyaedje", "Cloyaedje")   # French has it inside chapter 27

    chapters = [(chapter_sentences(fr[n]), chapter_sentences(wa[n])) for n in range(28)]
    ratio = (sum(len(s) for _, w in chapters for s, _ in w)
             / sum(len(s) for f, _ in chapters for s, _ in f))

    lexicon = {}
    for step in range(3):       # align, learn word pairs, align again
        print(f"alignment pass {step + 1} of 3")
        scorer = Scorer(ratio, lexicon)
        groups = [align(f, w, scorer) for f, w in chapters]
        lexicon = learn_lexicon([g for ch in groups for g in ch])

    rows, kept = [], []
    for n, ch in enumerate(groups):
        for f, w in ch:
            fs, ws = join(f), join(w)
            score = 0.0
            if f and w:
                score = scorer.overlap(fs, ws) * math.exp(
                    -.1 * scorer.length_cost(len(fs), len(ws)))
            row = dict(ch=n, kind=f"{len(f)}-{len(w)}", score=score, fr=fs, wa=ws)
            # Very short lines ("- Oh!") have too few words to be scored.
            short = f and w and min(len(words(fs)), len(words(ws))) < 3
            row["keep"] = bool(f and w and (short or score >= a.min_score))
            rows.append(row)
            if row["keep"]:
                kept.append(row)

    write_lines(a.out / f"{NAME}.fr", [r["fr"] for r in kept])
    write_lines(a.out / f"{NAME}.wa", [r["wa"] for r in kept])
    write_tmx(a.out / f"{NAME}.tmx", kept)
    write_lines(a.out / "review.tsv", ["chapter\ttype\tscore\tkept\tfr\twa"] + [
        f'{r["ch"]}\t{r["kind"]}\t{r["score"]:.2f}\t{"yes" if r["keep"] else "NO"}'
        f'\t{r["fr"]}\t{r["wa"]}' for r in rows])

    # Split by French sentence, so a repeated line never lands in two sets.
    sources = sorted({r["fr"] for r in kept})
    random.Random(a.seed).shuffle(sources)
    k = int(len(sources) * a.heldout)
    where = {s: "valid" if i < k else "test" if i < 2 * k else "train"
             for i, s in enumerate(sources)}
    prefix = a.tag + " " if a.tag else ""
    for part in ("train", "valid", "test"):
        uniq = list(dict.fromkeys((r["fr"], r["wa"]) for r in kept
                                  if where[r["fr"]] == part))
        write_lines(a.out / f"{part}.fr", [prefix + f for f, _ in uniq])
        write_lines(a.out / f"{part}.wa", [w for _, w in uniq])
        print(f"{part}: {len(uniq)} pairs")
    print(f"kept {len(kept)} of {len(rows)} groups; files are in {a.out}/")
    print("Check review.tsv: sort by score, and fix or drop the lowest rows.")


if __name__ == "__main__":
    main()
