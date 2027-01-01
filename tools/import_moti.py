#!/usr/bin/env python3
"""Import the Esplicant motî (moti.walon.org, L. Mahin / P. Saratxaga) as supplementary data.

  python3 tools/import_moti.py               download the 25 pages once (into moti-cache/), then import
  python3 tools/import_moti.py --from DIR    import pages you saved yourself
  python3 tools/import_moti.py --apply       also use it to correct rows taken from Ch. Denis's book
  then: make && sh tests.sh

Writes, in the program's folder:
  moti.tsv       new rifondou words and senses, same columns as lexicon.tsv, source "moti"
  variants.tsv   other spelling -> rifondou spelling ("Disfondowes" lists and "rl a" references)
  source-check/moti_fixes.tsv    book rows whose spelling the motî confirms or corrects
  source-check/moti_gender.tsv   words whose gender differs between the motî and lexicon.tsv
  moti_examples.tsv              (only with --examples) example sentences, Walloon only; not compiled in
lexicon.tsv is never changed without --apply, and then only rows with source "denis".

Reuse: the site allows republishing, also revised, if the source is credited, and asks to be told beforehand.
"""
import argparse, collections, csv, glob, html.parser, os, re, sys, time, unicodedata, urllib.request

SITE = "https://moti.walon.org/"
PAGES = ["A_AA", "A_AN", "B_BA", "B_BL", "C_CA", "C_CO", "D_DA", "D_DJ", "E", "F", "G", "H", "IK", "L", "M", "NO", "P", "R",
         "S_SA", "S_SI", "S_SIT", "T_TA", "T_TE", "UW", "XZ"]
COLS = ["english", "walloon", "french", "pos", "context", "page", "source", "needs_review"]


def fold(s):
    s = s.lower().replace("œ", "oe").replace("æ", "ae").replace("’", "'")
    return " ".join("".join(c for c in unicodedata.normalize("NFD", s) if not unicodedata.combining(c)).split())


class Blocks(html.parser.HTMLParser):
    """Page -> list of paragraphs; italics are kept between \\x02 and \\x03."""
    BREAK = {"p", "table", "tr", "td", "hr", "h1", "h2", "h3", "h4", "div", "ul", "ol", "li", "body"}

    def __init__(self):
        super().__init__(convert_charrefs=True)
        self.out, self.cur, self.skip = [], [], 0

    def flush(self):
        t = re.sub(r"\s+", " ", "".join(self.cur)).strip()
        if t:
            self.out.append(t)
        self.cur = []

    def handle_starttag(self, tag, attrs):
        if tag in ("script", "style", "s", "strike", "del", "title"):      # struck-out headwords are superseded spellings
            self.skip += 1
        elif tag in self.BREAK:
            self.flush()
        elif tag in ("i", "em"):
            self.cur.append("\x02")
        elif tag == "br":
            self.cur.append(" ")

    def handle_endtag(self, tag):
        if tag in ("script", "style", "s", "strike", "del", "title"):
            self.skip = max(0, self.skip - 1)
        elif tag in self.BREAK:
            self.flush()
        elif tag in ("i", "em"):
            self.cur.append("\x03")

    def handle_data(self, d):
        if not self.skip:
            self.cur.append(d)


def decode(raw):
    m = re.search(rb"charset=[\"']?([\w-]+)", raw[:3000], re.I)
    for enc in ([m.group(1).decode()] if m else []) + ["utf-8", "cp1252"]:
        try:
            return raw.decode(enc)
        except (UnicodeDecodeError, LookupError):
            pass
    return raw.decode("latin-1")


# French words that are only pieces of a sentence or of "-eur, -trice"
NOGLOSS = set("""elle il lui le la les un une de des et ou y en ce cela ceci je tu nous vous ils elles se son sa ses au aux du etc que qui dont
trice euse ive ière rice eresse ante ente ale elle-même pour dans sur avec""".split())
# same spelling, another word (or the parallel text says otherwise): the motî's gender is not carried over to lexicon.tsv
OTHERWORD = set("""a air si tour hiket djaene vere bleu cope fa hé live måye pronne pinte poes påle påte pele rate rôze taye trî cour fond laxhe
roye faxhe cråxhe potea pratike lisse cousse machine vinte vôte panse soû dragon djin gripe årt flote raedje octåve sôte campagne eclipe
cazake iyode mofe caisse colebale vene tour air pré sinteu amonucion avizance pårt sovronde gobeye""".split())

WORD = re.compile(r"^[^\W\d_][^\W\d_'’ -]*(?:[ '’-]+[^\W\d_]+)*'?$")


def clean_head(h):
    h = re.sub(r"\([^)]*\)", " ", h.replace("’", "'"))
    h = re.sub(r"^\s*(\S+)\s+(?:si |s' ?)\1\s*$", r"\1", h)                 # "abohner s' abohner"
    return " ".join(re.sub(r"[\d°\x02\x03\"«»]", " ", h).split()).strip(" .,;:")


def expand(v):
    """s(i)potchî -> spotchî, sipotchî"""
    m = re.search(r"\(([^)]*)\)", v)
    if not m:
        return [v]
    return [x for mid in ("", m.group(1)) for x in expand(v[:m.start()] + mid + v[m.end():])]


def pos_of(tag):
    t = tag.strip().lower().replace(" ", "")
    if t.startswith("n.pl") or t.startswith("n.dj"):
        return "name"
    if t.startswith("v"):
        return "v"
    if "addj" in t:                                 # "o.f.n. & addj.": noun and adjective
        return "a"
    if t.startswith("o.f.n"):
        return "m"
    if t.startswith("o.n"):
        return "m"
    if t.startswith("f.n"):
        return "f"
    if t.startswith("addj"):
        return "a"
    if t.startswith("adv"):
        return "adv"
    return ""


def glosses(chunk):
    out = []
    for m in re.finditer(r"(?:^|[\s.])F\.(?:\s?\(B\)\.?)?\s+([^.|]+)", chunk):
        for g in re.split(r"[,;](?![^(]*\))", m.group(1)):
            g = re.sub(r"\([^)]*\)", "", g)
            g = " ".join(re.sub(r"[\x02\x03\"«»°]", " ", g).split()).strip(" :!?'")
            if g and len(g.split()) <= 5 and not re.search(r"[\d()|]", g) and g.lower() not in NOGLOSS and not re.fullmatch(r"-?\w{1,2}", g):
                out.append(g)
    return out


def parse_block(text):
    """-> list of ("entry", {...}) and ("ref", other spelling, rifondou)"""
    res = []
    for part in re.split(r"\s\|\s?|\|$", text):
        part = part.strip()
        if not part:
            continue
        plain = part.replace("\x02", "").replace("\x03", "")
        ref = re.match(r"^([^\[\]]{1,120}?)\s+(?:rl a|Loukîz a)\s*:\s*([^\[\]]+?)\.?$", plain)
        if ref:
            hs = [clean_head(x) for x in re.split(r",| u ", ref.group(1))]
            ts = [clean_head(x.split("\\")[-1]) for x in ref.group(2).split(",")]
            hs, ts = [h for h in hs if h], [t for t in ts if t]
            pairs = list(zip(hs, ts)) if len(hs) == len(ts) else [(h, ts[0]) for h in hs] if len(ts) == 1 else []
            res += [("ref", h, t) for h, t in pairs if WORD.match(h) and WORD.match(t) and h != t]
            continue
        m = re.match(r"^([^\[\]]{1,140}?)\s*(?:\bI\.\s*)?\[([^\]]+)\](.*)$", part, re.S)
        if not m:
            continue
        pos = pos_of(m.group(2).replace("\x02", "").replace("\x03", ""))
        raw = re.sub(r"\([^)]*\)", " ", m.group(1))
        alts, fems = [], []
        for n, grp in enumerate(raw.split(",")):
            for a in re.split(r"\su\s|/", grp):
                a = clean_head(a)
                if a and WORD.match(a):
                    (alts if n == 0 else fems).append(a)
        if not alts or pos == "name":
            continue
        head, rest = alts[0], m.group(3)
        cut = re.search(r"Etimolodjeye\s*:", rest)
        body = rest[:cut.start()] if cut else rest
        dis = []
        d = re.search(r"Disfondowes?\s*:(.*)$", body.replace("\x02", "").replace("\x03", ""), re.S)
        if d:
            lst = re.split(r"miersipepi|v[îi]s? scrijha|Coinrece|Pondants|\b(?:Pc|Gm|Tch)\b|;|\.(?:\s|$)", d.group(1))[0]
            for v in lst.split(","):
                v = v.strip().strip(".")
                if not v or v.startswith("("):
                    if not re.match(r"^\([^)]{1,3}\)\w", v):               # "(e)scamia" is a word, "(talnê" a theoretical form
                        continue
                v = re.sub(r"\s+\([^)]*\)", "", v)
                dis += [x for x in expand(v) if WORD.match(x) and len(x) > 3]     # 3 letters clash with small words
            body = re.split(r"Disfondowes?\s*:", body)[0]
        fr, phrases = [], []
        for ch in re.split(r"(?=>>)|(?<![\w.])(?=\d{1,2}\.\s)|(?<!\w)(?=[IV]{1,3}\.\s)", body):
            g = glosses(ch.replace("\x02", "").replace("\x03", ""))
            if ch.startswith(">>"):
                p = clean_head(ch[2:].replace("\x02", "").split(":")[0])
                if g and p and len(p.split()) <= 7 and WORD.match(p):
                    phrases.append((p, g[0]))
            else:
                fr += [x for x in g if x not in fr]
        ex = [(" ".join(a.split()), b) for a, b in re.findall(r"\x02([^\x02\x03]{12,220})\x03\s*(?:\(([^)]{3,60})\))?", part) if len(a.split()) > 3]
        res.append(("entry", dict(head=head, alts=alts[1:], pos=pos, fr=fr, dis=dis, phrases=phrases, examples=ex)))
    return res


def parse_page(raw):
    b = Blocks()
    b.feed(decode(raw))
    b.flush()
    return [x for t in b.out for x in parse_block(t)]


def get_pages(folder, download):
    if download:
        os.makedirs(folder, exist_ok=True)
        for p in PAGES:
            name = "dicc_esplicant%s.html" % p
            path = os.path.join(folder, name)
            if os.path.exists(path) and os.path.getsize(path) > 1000:
                continue
            print("downloading", name, flush=True)
            req = urllib.request.Request(SITE + name, headers={"User-Agent": "walon-cli importer (personal use; one visit per page)"})
            with urllib.request.urlopen(req, timeout=60) as r:
                data = r.read()
            with open(path, "wb") as f:
                f.write(data)
            time.sleep(1.5)
    files = sorted(glob.glob(os.path.join(folder, "*.htm*")))
    if not files:
        sys.exit("no .html pages in " + folder)
    return files


def read_tsv(p):
    with open(p, encoding="utf-8", newline="") as f:
        return list(csv.DictReader(f, delimiter="\t", quoting=csv.QUOTE_NONE))


def write_tsv(p, cols, rows):
    with open(p, "w", encoding="utf-8", newline="\n") as f:
        f.write("\t".join(cols) + "\n")
        for r in rows:
            f.write("\t".join(str(x).replace("\t", " ") for x in r) + "\n")


def rows_once(lex):
    """drop a book row that, once corrected, repeats another row"""
    out, seen = [], set()
    for r in lex:
        k = (r["walloon"], r["french"])
        if r["source"] == "denis" and k in seen:
            continue
        seen.add(k)
        out.append([r[c] for c in COLS])
    return out


def main():
    ap = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    ap.add_argument("--from", dest="src", help="folder with saved pages (no download)")
    ap.add_argument("--out", default=os.path.dirname(os.path.dirname(os.path.abspath(__file__))), help="the program's folder")
    ap.add_argument("--apply", action="store_true", help="write the confirmed and corrected spellings into the denis rows of lexicon.tsv")
    ap.add_argument("--examples", action="store_true", help="also write moti_examples.tsv")
    a = ap.parse_args()
    out = a.out
    files = get_pages(a.src or os.path.join(out, "moti-cache"), not a.src)
    lex = read_tsv(os.path.join(out, "lexicon.tsv"))
    entries, refs = [], []
    for f in files:
        got = parse_page(open(f, "rb").read())
        for x in got:
            if x[0] == "entry":
                x[1]["page"] = re.sub(r"^dicc_esplicant|\.html?$", "", os.path.basename(f))
                entries.append(x[1])
            else:
                refs.append(x[1:])
    if not entries:
        sys.exit("no entries recognised: the page layout may have changed")

    # French -> English through the words already checked in lexicon.tsv
    f2e = collections.defaultdict(collections.Counter)
    for r in lex:
        if r["needs_review"] == "yes" or not r["english"]:
            continue
        kind = "v" if r["pos"] == "v" else "x"
        f2e[kind, fold(r["french"])][r["english"].split("; ")[0]] += 1 if r["source"] == "denis" else 2

    hand = {}                                           # words translated by hand
    p = os.path.join(os.path.dirname(os.path.abspath(__file__)), "moti_english.tsv")
    if os.path.exists(p):
        hand = {(r["walloon"].lower(), fold(r["french"])): r["english"] for r in read_tsv(p)}

    def last(fr):                                       # tâche/tache, ridé/ride, péché/pêche are different words
        return re.sub("[^éèêâô]", "", fr.lower())

    exact = collections.defaultdict(set)
    for r in lex:
        exact["v" if r["pos"] == "v" else "x", fold(r["french"])].add(last(r["french"]))

    def english(fr, pos):
        k = ("v" if pos == "v" else "x", fold(fr))
        if last(fr) not in exact[k]:
            return ""
        c = f2e.get(k)
        return c.most_common(1)[0][0] if c else ""

    have = {(r["walloon"].lower(), fold(r["french"])) for r in lex}
    rows, seen, noen = [], set(), 0
    for e in entries:
        for w, fr, pos, flag in [(e["head"], g, e["pos"], "") for g in e["fr"]] + [(p, g, "phrase", "yes") for p, g in e["phrases"]]:
            k = (w.lower(), fold(fr))
            if w == "so" and fold(fr) in ("derriere", "sous", "a cote de", "de tendance", "d'affilee"):      # only in fixed expressions
                continue
            if fold(fr) == "ere":                                # "-er, -ère" cut off
                continue
            if k in have or k in seen:
                continue
            seen.add(k)
            en = hand.get(k) or english(fr, pos)
            noen += not en
            rows.append([en, w, fr, pos, "", "", "moti", flag])
    write_tsv(os.path.join(out, "moti.tsv"), COLS, rows)

    # other spellings; never one that is itself a rifondou word
    std = {fold(e["head"]) for e in entries} | {fold(x) for e in entries for x in e["alts"]}
    known = std | {fold(r["walloon"]) for r in lex if r["source"] != "denis"}
    var = collections.OrderedDict()
    for h, t in refs:
        var.setdefault(fold(h), collections.OrderedDict()).setdefault(t, (h, "ref"))
    for e in entries:
        for v in e["dis"]:
            var.setdefault(fold(v), collections.OrderedDict()).setdefault(e["head"], (v, "variant"))
    vrows = [(v, t, k) for f, ts in var.items() if f not in known for t, (v, k) in list(ts.items())[:3]]
    # genders: the original list often has the French word's gender (ouxh "f" like porte)
    gend, frs = collections.defaultdict(set), collections.defaultdict(set)
    for e in entries:
        if " " not in e["head"] and e["pos"]:
            gend[e["head"].lower()].add(e["pos"])
            frs[e["head"].lower()] |= {fold(x) for x in e["fr"]}
    done = set()
    for r in lex:
        w = r["walloon"].lower()
        if w in done or w in OTHERWORD or len(gend.get(w, ())) != 1:
            continue
        sex = min(gend[w])
        if sex not in ("m", "f") or r["pos"] not in ("", "m", "f") or r["pos"] == sex:
            continue
        if r["source"] == "denis" and fold(r["french"]) not in frs[w]:
            continue
        done.add(w)
        vrows.append((r["walloon"], sex, "gender"))
    write_tsv(os.path.join(out, "variants.tsv"), ["spelling", "rifondou", "kind"], vrows)

    # book rows (source denis): confirmed or corrected spellings
    chk = os.path.join(out, "source-check")
    os.makedirs(chk, exist_ok=True)
    fr_of = collections.defaultdict(set)
    for e in entries:
        fr_of[e["head"].lower()] |= {fold(g) for g in e["fr"]}
    badenglish = set()
    p = os.path.join(chk, "denis_meaning_check.tsv")
    if os.path.exists(p):
        badenglish = {(r["french"], r["rifondou"]) for r in read_tsv(p) if r["action"].startswith("flagged")}
    fixes = []
    for r in lex:
        if r["source"] != "denis":
            continue
        w, f = r["walloon"], fold(r["french"])
        if w.lower() in fr_of and f in fr_of[w.lower()]:
            if r["needs_review"] == "yes" and (r["french"], w) not in badenglish:
                fixes.append([w, w, r["french"], "confirmed"])
                if a.apply:
                    r["needs_review"] = ""
        elif fold(w) in var and fold(w) not in std:
            ts = [t for t in var[fold(w)] if f in fr_of[t.lower()]]
            if len(ts) == 1 and ts[0] != w and " " not in ts[0]:
                fixes.append([w, ts[0], r["french"], "corrected"])
                if a.apply:
                    r["walloon"] = ts[0]
                    if (r["french"], w) not in badenglish:
                        r["needs_review"] = ""
    write_tsv(os.path.join(chk, "moti_fixes.tsv"), ["old", "new", "french", "action"], fixes)
    if a.apply and fixes:
        bak = os.path.join(out, "lexicon.before-moti.tsv")
        if not os.path.exists(bak):
            with open(os.path.join(out, "lexicon.tsv"), "rb") as f, open(bak, "wb") as g:
                g.write(f.read())
        write_tsv(os.path.join(out, "lexicon.tsv"), COLS, rows_once(lex))

    g = collections.defaultdict(set)
    for e in entries:
        if e["pos"] in "mf" and e["pos"]:
            g[e["head"].lower()].add(e["pos"])
    gen = sorted({(r["walloon"], r["pos"] or "-", min(g[r["walloon"].lower()]), r["french"], r["source"]) for r in lex
                  if len(g.get(r["walloon"].lower(), ())) == 1 and r["pos"] in ("", "m", "f") and r["pos"] not in g[r["walloon"].lower()]})
    write_tsv(os.path.join(chk, "moti_gender.tsv"), ["walloon", "lexicon", "moti", "french", "source"], gen)
    n = 0
    if a.examples:
        ex = [("", s, "", e["head"], who) for e in entries for s, who in e["examples"]]
        n = len(ex)
        write_tsv(os.path.join(out, "moti_examples.tsv"), ["french", "walloon", "english", "headword", "author"], ex)

    print("pages %d, entries %d, references %d" % (len(files), len(entries), len(refs)))
    print("moti.tsv: %d new rows (%d without an English word yet)" % (len(rows), noen))
    print("variants.tsv: %d other spellings, %d genders" % (sum(v[2] != "gender" for v in vrows), len(done)))
    c = collections.Counter(x[3] for x in fixes)
    print("book rows: %d confirmed, %d corrected%s" % (c["confirmed"], c["corrected"], "" if a.apply else " (reported only; add --apply to use them)"))
    print("gender differs or was missing: %d" % len(gen) + (", examples: %d" % n if a.examples else ""))


if __name__ == "__main__":
    main()
