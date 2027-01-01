// Walloon -> English sentences. Included by walon.cpp after grammar.hpp.
//
// A line is cut into segments at punctuation (which is kept). In each segment the words are normalised (a-t i dit -> i a dit,
// dmorer -> dimorer), set phrases are looked up (WAPHRASE), and the rest is read from left to right as
//   clause = [subject] clitics verb-group, noun phrase = determiner number adjectives noun, or a small word (WAWORD, FUNC).
// Data in grammar.tsv:  WAWORD wa en pos   WAPHRASE wa en kind   WAVERB lemma en   WAFORM form lemma tense person

struct WTok { std::string w, raw; };                     // w: normalised lower case; raw: as written (for names)

static bool isFinite(const VForm& a) { return a.tense == T_PRES || a.tense == T_IMPF || a.tense == T_FUT || a.tense == T_COND || a.tense == T_SUBJ || a.tense == T_PAST || a.tense == T_SUBJ; }

static std::string enPlural(const std::string& en) {
    static const std::map<std::string, std::string> ip = {{"child", "children"}, {"man", "men"}, {"woman", "women"}, {"foot", "feet"}, {"tooth", "teeth"},
        {"mouse", "mice"}, {"potato", "potatoes"}, {"tomato", "tomatoes"}, {"hero", "heroes"}, {"person", "people"}, {"wife", "wives"}, {"leaf", "leaves"}, {"knife", "knives"}, {"life", "lives"}, {"shelf", "shelves"}, {"half", "halves"},
        {"wolf", "wolves"}, {"thief", "thieves"}, {"goose", "geese"}, {"ox", "oxen"}, {"sheep", "sheep"}, {"hair", "hair"}, {"gravel", "gravel"}, {"news", "news"},
        {"grass", "grass"}, {"money", "money"}, {"stairs", "stairs"}, {"goggles", "goggles"}, {"glasses", "glasses"}, {"scissors", "scissors"}, {"trousers", "trousers"}, {"furniture", "furniture"}, {"people", "people"}, {"livestock", "livestock"}};
    size_t sp = en.rfind(' ');
    std::string head = sp == std::string::npos ? "" : en.substr(0, sp + 1), last = sp == std::string::npos ? en : en.substr(sp + 1);
    size_t of = en.find(" of ");
    if (of != std::string::npos) return enPlural(en.substr(0, of)) + en.substr(of);
    if (ip.count(last)) return head + ip.at(last);
    if (last.size() > 3 && endsWith(last, "man")) return head + last.substr(0, last.size() - 3) + "men";
    if (endsWith(last, "y") && last.size() > 1 && !std::strchr("aeiou", last[last.size() - 2])) return head + last.substr(0, last.size() - 1) + "ies";
    if (endsWith(last, "s") && !endsWith(last, "ss") && !endsWith(last, "us") && !endsWith(last, "is")) return en;          // steps, braces: already plural
    if (endsWith(last, "s") || endsWith(last, "sh") || endsWith(last, "ch") || endsWith(last, "x")) return head + last + "es";
    return head + last + "s";
}

// dropped i: dmorer -> dimorer, rprind -> riprind, cmincî -> kimincî
static std::vector<std::string> withI(const std::string& w) {
    std::vector<std::string> v;
    if (w.size() < 3 || startsVowel(w.substr(1)) || !std::strchr("dcrkstvm", w[0])) return v;
    v.push_back(w.substr(0, 1) + "i" + w.substr(1));
    if (w[0] == 'c') v.push_back("ki" + w.substr(1));
    if (w[0] == 'r') v.push_back("ris" + w.substr(1));
    if (w[0] == 'd') v.push_back("dis" + w.substr(1));
    return v;
}
static std::vector<VForm> verbForms(const std::string& w) {
    static std::map<std::string, std::vector<VForm>> memo;
    auto it = memo.find(w);
    if (it != memo.end()) return it->second;
    auto an = analyseVerb(w);
    if (an.empty() || (an.size() == 1 && an[0].tense == T_INF && conjugate(an[0].lemma).pp == w)) {
        if (!an.empty()) an.push_back({an[0].lemma, T_PP, -1});              // mete, magnî: infinitive and participle look alike
    }
    if (an.empty())
        for (auto& f : withI(w)) { an = analyseVerb(f); if (!an.empty()) { if (an.size() == 1 && an[0].tense == T_INF && conjugate(an[0].lemma).pp == f) an.push_back({an[0].lemma, T_PP, -1}); break; } }
    if (an.empty()) {                                                         // agreeing participles: fwaites, vnowe, tcherdjeyes
        std::string b = endsWith(w, "s") ? w.substr(0, w.size() - 1) : w;
        std::vector<std::string> c = {b};
        auto sw = [&](const char* e, const char* r) { if (endsWith(b, e)) c.push_back(b.substr(0, b.size() - std::strlen(e)) + r); };
        sw("êye", "é"); sw("eye", "î"); sw("eye", "i"); sw("owe", "ou"); sw("te", "t"); sw("jhe", "s"); sw("rte", "rt");
        for (auto& f : c) {
            std::vector<std::string> all = {f};
            for (auto& g : withI(f)) all.push_back(g);
            for (auto& g : all) for (auto& a : analyseVerb(g)) if (a.tense == T_PP || conjugate(a.lemma).pp == g) { an.push_back({a.lemma, T_PP, -1}); break; }
            if (!an.empty()) break;
        }
    }
    if (an.empty()) for (const char* e : {"eye", "eyes", "eyèt"}) if (endsWith(w, e) && w.size() > std::strlen(e) + 2) {
        std::string l = w.substr(0, w.size() - std::strlen(e)) + "yî";
        if (gWaVerbs.count(l)) { bool pl = std::string(e) == "eyèt"; for (int p : pl ? std::vector<int>{5} : std::vector<int>{2, 0}) an.push_back({l, T_PRES, p}); }
    }
    if (an.empty() && w.size() > 5 && w[0] == 'r') {                          // r- + verb: again
        std::string s = w.substr(w.compare(0, 2, "ri") == 0 ? 2 : 1);
        for (auto a : analyseVerb(s)) { a.lemma = "+" + a.lemma; an.push_back(a); }
    }
    memo[w] = an;
    return an;
}
static bool hasInf(const std::string& w) { for (auto& a : verbForms(w)) if (a.tense == T_INF) return true; return false; }
static bool hasPP(const std::string& w) { for (auto& a : verbForms(w)) if (a.tense == T_PP || (a.tense == T_INF && conjugate(a.lemma).pp == w)) return true; return false; }
static bool hasFinite(const std::string& w) { for (auto& a : verbForms(w)) if (isFinite(a)) return true; return false; }

static std::string verbEn(std::string lemma) {
    if (lemma[0] == '?') return "[" + lemma.substr(1) + "]";
    bool again = lemma[0] == '+';
    if (again) lemma = lemma.substr(1);
    auto o = gWaVerbPick.find(lemma);
    std::string b = o != gWaVerbPick.end() ? o->second : enBaseOfVerb(lemma);
    if (b == lemma && b != "fini") b = "[" + b + "]";
    return again ? b + " again" : b;
}

static bool gFromFeller = false;                                   // the sentence is in a regional spelling

// regional form -> rifondou, for small words and irregular verb forms: vèyu -> veyou, dji so -> dji so
static std::string fellerToRif(const std::string& w) {
    static std::map<std::string, std::string> back, backFold;
    if (back.empty()) {
        std::set<std::string> keys;
        for (auto& kv : gWaWord) keys.insert(kv.first);
        for (auto& kv : gIrrForms) keys.insert(kv.first);
        for (auto& kv : gFunc) keys.insert(kv.first);
        for (auto& k : keys) {
            if (k.empty() || k.find(' ') != std::string::npos) continue;
            for (int d = 0; d < D_COUNT; ++d) for (auto& f : fellerForms(k, d)) { std::string s = lower(toU8(f)); back.insert({s, k}); if (s.size() > 3) backFold.insert({fold(s), k}); }
        }
        std::set<std::string> lem;
        for (auto& kv : gWaVerbPick) lem.insert(kv.first);
        for (auto& kv : gIrr) lem.insert(kv.first);
        for (auto& l : lem) {                                                // every form of the everyday verbs, in every region
            Verb v = conjugate(l);
            std::vector<std::pair<std::string, std::string>> f = {{l, ""}};
            if (!v.pp.empty()) for (int k = 0; k < 4; ++k) f.push_back({ppAgree(v.pp, k & 1, k & 2, false), v.pp == l ? "" : vform(ppAgree(v.pp, k & 1, k & 2, false), l, T_PP)});
            for (int tn = 0; tn < 4; ++tn) for (int p = 0; p < (int)v.f[tn].size(); ++p) f.push_back({v.f[tn][p], ""});
            for (auto& x : f) for (int d = 0; d < D_COUNT; ++d) for (auto& y : fellerForms(x.first, d)) { std::string s = lower(toU8(y)); back.insert({s, x.first}); if (s.size() > 3) backFold.insert({fold(s), x.first}); }
            NamurVerb n = namurConjugate(l);
            if (!n.inf.empty()) back.insert({lower(n.inf), l});
            if (!n.pp.empty() && !v.pp.empty()) back[lower(n.pp)] = v.pp;
            for (int tn = 0; tn < 4; ++tn) for (size_t p = 0; p < n.f[tn].size() && p < v.f[tn].size(); ++p) if (!n.f[tn][p].empty()) { back.insert({lower(n.f[tn][p]), v.f[tn][p]}); if (n.f[tn][p].size() > 3) backFold.insert({fold(n.f[tn][p]), v.f[tn][p]}); }
        }
        for (auto& kv : gNamurWords) back[lower(kv.second)] = kv.first;
    }
    auto it = back.find(w);
    if (it != back.end()) return it->second;
    it = backFold.find(fold(w));
    return it != backFold.end() ? it->second : "";
}

struct Gloss { std::string en, pos; bool plural = false, known = true; };

static Gloss glossWord(const std::string& w, const std::string& raw, const std::string& want) {
    auto pick = [&](const std::string& k) -> const std::pair<std::string, std::string>* {
        auto r = gWaWord.equal_range(k);
        const std::pair<std::string, std::string>* first = nullptr;
        for (auto it = r.first; it != r.second; ++it) { if (!first) first = &it->second; if (!want.empty() && it->second.second[0] == want[0]) return &it->second; }
        return first;
    };
    static std::map<std::string, std::string> names;
    if (names.empty()) for (auto& kv : gNames) names[lower(kv.second)] = kv.first;
    auto nm = names.find(w);
    if (nm != names.end()) return {nm->second, "name"};
    if (raw.size() > 1 && raw[0] == '^') {                                      // ^ marks a capital that is not at the start
        std::string r = raw.substr(1);
        auto p0 = pick(w);
        if (p0 && std::isupper((unsigned char)p0->first[0])) return {p0->first, "name"};
        Opts oc; oc.from = L_WA; oc.to = L_EN; oc.fuzzy = false; oc.all = false;
        for (auto& h : lookup(w, oc)) if (h.score >= 95 && std::isupper((unsigned char)h.r->en[0])) return {split(split(h.r->en, "; ").front(), " (").front(), h.r->pos == "a" ? "a" : "name"};
        return {r, "name"};
    }
    if (auto p = pick(w)) return {p->first, p->second, false, true};
    std::vector<std::pair<std::string, bool>> forms = {{w, false}};            // form, plural
    auto add = [&](const std::string& f, bool pl) { if (f.size() > 1) forms.push_back({f, pl}); };
    std::string sg = endsWith(w, "s") ? w.substr(0, w.size() - 1) : "";
    add(sg, true);
    auto fem = [&](const std::string& x, bool pl) {
        for (auto e : {std::pair<const char*, const char*>{"êye", "é"}, {"eye", "î"}, {"owe", "ou"}, {"ouse", "ous"}, {"euse", "eus"}, {"ete", "et"}, {"inne", "in"}, {"ene", "en"}, {"ire", "î"}, {"ve", "f"}, {"tche", "c"}, {"che", "c"}})
            if (endsWith(x, e.first)) add(x.substr(0, x.size() - std::strlen(e.first)) + e.second, pl);
        if (endsWith(x, "è") ) {                                            // sérieusès, ptitès: before a noun
            std::string st = x.substr(0, x.size() - std::string("è").size());
            add(st + "e", pl); add(st, pl);
            if (endsWith(st, "eus") || endsWith(st, "ous")) add(st, pl);
        }
        if (endsWith(x, "e")) add(x.substr(0, x.size() - 1), pl);
        for (auto& f : withI(x)) add(f, pl);
    };
    fem(w, false);
    if (!sg.empty()) fem(sg, true);
    for (auto& f : forms) if (auto p = pick(f.first)) return {p->first, p->second, f.second, true};
    if (!raw.empty() && (std::isupper((unsigned char)raw[0]) || (unsigned char)raw[0] == 0xC3 ) && raw != w && want == "name") return {raw, "name"};
    Opts oo; oo.from = L_WA; oo.to = L_EN; oo.fuzzy = false; oo.all = false;
    std::vector<Hit> near;
    for (auto& f : forms) {
        auto hits = lookup(f.first, oo);
        if (gFromFeller && (hits.empty() || hits.front().score < 90)) { Opts of = oo; of.from = L_FELLER; auto h2 = lookup(f.first, of); if (!h2.empty() && h2.front().score >= 80) { hits = h2; for (auto& h : hits) if (h.score == h2.front().score) h.score = 95; } }
        if (hits.empty() || hits.front().score < 80) continue;
        if (hits.front().score < 90) { if (near.empty()) near = hits; continue; }
        size_t best = SIZE_MAX; const Hit* b = nullptr;
        for (auto& h : hits) {
            if (h.score < hits.front().score || h.r->en.empty() || h.r->pos == "phrase") continue;
            std::string fr = fold(h.r->fr);
            size_t par = fr.find(" (");
            if (par != std::string::npos) fr = fr.substr(0, par);
            size_t d = levenshtein(toU32(fold(h.r->wa)), toU32(fr)) * 2 + (h.r->src == "fr-wa" ? 0 : 1) + (h.r->src == "moti" ? 200 : 0);
            bool isN = h.r->pos == "m" || h.r->pos == "f", isA = h.r->pos == "a";
            if (want == "n" && !isN) d += 1000;
            if (want == "a" && !isA) d += 1000;
            if (d < best) { best = d; b = &h; }
        }
        if (!b) continue;
        std::string en = split(b->r->en, "; ").front();
        size_t par = en.find(" (");
        if (par != std::string::npos) en = en.substr(0, par);
        std::string pos = b->r->pos == "m" || b->r->pos == "f" ? "n" : b->r->pos;
        if (en.rfind("to ", 0) == 0) { en = en.substr(3); pos = "v"; }
        if (pos == "n" || pos.empty()) { auto wp = gWaPick.find(lower(b->r->wa)); if (wp != gWaPick.end()) { en = wp->second; pos = "n"; } }
        return {en, pos, f.second && pos != "v", true};
    }
    if (!near.empty()) {
        std::string en = split(near.front().r->en, "; ").front();
        size_t par = en.find(" (");
        if (par != std::string::npos) en = en.substr(0, par);
        if (en.rfind("to ", 0) == 0) en = en.substr(3);
        return {en + "(?)", near.front().r->pos == "a" ? "a" : "n", false, true};
    }
    if (!raw.empty() && raw != w) return {raw, "name"};
    return {"[" + w + "]", "n", false, false};
}

struct WaEn {
    std::vector<WTok> t;
    std::vector<std::string> out;
    bool question = false, exclaim = false;
    // clause state
    bool verbDone = false, relative = false, wh = false, qmark = false, npPlural = false, lastNoun = false, haveNP = false, motion = false, than = false, lastPrep = false, negClause = false;
    bool inverted = false;
    std::string tail;                                                // "again" waits for the object: took his hand again
    std::string must;                                                // i fåt ki dji ... -> I must ...

    const std::string& at(size_t k) const { static const std::string e; return k < t.size() ? t[k].w : e; }
    static bool in(const std::string& x, std::initializer_list<const char*> l) { for (auto s : l) if (x == s) return true; return false; }
    void put(const std::string& s, bool noun = false) { if (!s.empty()) out.push_back(s); lastNoun = noun; lastPrep = false; }
    void reset() { verbDone = relative = wh = haveNP = motion = lastNoun = negClause = lastPrep = false; }

    static int subjPerson(const std::string& x) {
        if (x == "dji" || x == "dj'") return 0;
        if (x == "ti" || x == "t'" || x == "to") return 1;
        if (x == "i" || x == "il" || x == "ele" || x == "elle" || x == "on" || x == "ça" || x == "çoula" || x == "el") return 2;
        if (x == "nos") return 3;
        if (x == "vos" || x == "vs") return 4;
        return -1;
    }
    static bool clitic(const std::string& x) {
        return in(x, {"m'", "mi", "t'", "ti", "l'", "el", "les", "lyi", "lî", "lzî", "lzès", "elzî", "elzès", "vs", "vos", "nos", "n'", "ni", "s'", "si", "î", "nd", "ndè", "end", "nn'", "nnè", "@m'", "@t'", "ès"});
    }
    size_t skipClitics(size_t k) const { while (k < t.size() && clitic(t[k].w)) ++k; return k; }
    static bool smallWord(const std::string& x) { return in(x, {"di", "d'", "so", "on", "pa", "e", "po", "co", "rén", "ni", "pus", "pas", "lon", "bén", "tins", "tot", "tote", "sins", "avou", "come", "la", "vo", "ça", "mins"}); }
    static bool f0(const std::string& x) { return in(x, {"fåt", "faleut", "fårè", "fåreut"}); }
    bool verbAhead(size_t k) const { k = skipClitics(k); if (k < t.size() && smallWord(t[k].w) && !(k > 0 && in(t[k - 1].w, {"dji", "n'"}) && t[k].w == "so")) return false;
        if (k + 1 < t.size() && t[k].w == "a") {                                   // a: "has" or "to"
            if (hasInf(at(k + 1)) && !hasPP(at(k + 1))) return false;
            if (in(at(k + 1), {"lu", "leye", "zels", "zeles", "mi", "vos-ôtes"})) return false;
            if (isNounWord(at(k + 1)) && !hasPP(at(k + 1)) && !in(at(k + 1), {"fwin", "soe", "peu", "froed", "frèd", "tchôd", "må", "sogne", "bon", "dandjî", "mezåjhe", "raezon", "råjhon", "toirt", "tchance", "inveye", "bråmint", "trop", "cint", "meye", "deus", "troes", "cwate", "cénk", "shijh", "set", "ût", "noûf", "dijh", "vint", "trinte", "cwarante", "céncwante", "swessante", "septante"})) return false;
        } return k < t.size() && hasFinite(t[k].w); }

    bool reflVerb(size_t i) const {                                  // s' / si + word: a reflexive verb, not "his ..."
        if (!in(at(i), {"s'", "si"}) || i + 1 >= t.size()) return false;
        size_t k = skipClitics(i + 1);
        if (k >= t.size() || !hasFinite(at(k)) || smallWord(at(k))) return false;
        auto g = gWaWord.equal_range(at(k));
        for (auto it = g.first; it != g.second; ++it) if (it->second.second == "n") return false;
        for (auto& a : verbForms(at(k))) if (isFinite(a) && gReflEn.count(a.lemma)) return true;
        return !isNounWord(at(k));
    }
    static std::string comparative(const std::string& a, bool most) {
        static const std::map<std::string, std::pair<const char*, const char*>> ir = {{"good", {"better", "best"}}, {"bad", {"worse", "worst"}}, {"far", {"further", "furthest"}}, {"little", {"smaller", "smallest"}}, {"well", {"better", "best"}}, {"beautiful", {"more beautiful", "most beautiful"}}};
        auto it = ir.find(a);
        if (it != ir.end()) return most ? it->second.second : it->second.first;
        if (a.size() > 6 || a.find(' ') != std::string::npos || endsWith(a, "ed") || endsWith(a, "id")) return (most ? "most " : "more ") + a;
        std::string s = a;
        if (endsWith(s, "y")) s = s.substr(0, s.size() - 1) + "i";
        else if (endsWith(s, "e")) s.pop_back();
        else if (in(s, {"big", "thin", "hot", "wet", "sad", "fat"})) s += s.back();
        return s + (most ? "est" : "er");
    }
    static std::string objEn(const std::string& x) {
        static const std::map<std::string, std::string> m = {{"m'", "me"}, {"mi", "me"}, {"@m'", "^me"}, {"t'", "you"}, {"ti", "you"}, {"@t'", "^you"}, {"l'", "it"}, {"el", "it"}, {"les", "them"}, {"lzès", "them"}, {"elzès", "them"},
            {"lyi", "^him"}, {"lî", "^him"}, {"lzî", "^them"}, {"elzî", "^them"}, {"vs", "you"}, {"vos", "you"}, {"nos", "us"}, {"s'", "~"}, {"si", "~"}, {"ès", "~"}, {"î", ""}, {"nd", ""}, {"ndè", ""}, {"end", ""}, {"nn'", ""}, {"nnè", ""}};
        auto it = m.find(x);
        return it == m.end() ? "" : it->second;
    }
    static std::string conjEn(const std::string& base, int p, int tense, bool neg) {
        if (base[0] == '[' && !neg && tense != T_FUT && tense != T_COND) return base;
        size_t sp = base.find(' ');
        return sp == std::string::npos ? enVerbPhrase(base, p, tense, neg) : enVerbPhrase(base.substr(0, sp), p, tense, neg) + base.substr(sp);
    }
    std::string particle(std::string b, size_t k, bool obj) const {
        static const std::set<std::string> np = {"li", "l'", "les", "on", "ene", "des", "do", "del", "mi", "m'", "mes", "ti", "tes", "si", "s'", "ses", "nosse", "nos", "vosse", "vos", "leu", "leus", "ci", "cisse", "ces", "zande", "monsieu", "tos", "totes", "deus", "troes", "ké", "kéne", "wice", "ewou", "eyu"};
        bool next = obj || (k < t.size() && np.count(t[k].w)) || (k < t.size() && glossWord(t[k].w, t[k].raw, "").pos == "name");
        if (next && (b == "look" || b == "stare")) return b + " at";
        if (!next) for (const char* s : {"look at", "wait for", "listen to", "look for"}) if (b == s) return b.substr(0, b.find(' '));
        return b;
    }
    static bool startsAux(const std::string& vp) {
        std::string f = vp.substr(0, vp.find(' '));
        return in(f, {"am", "is", "are", "was", "were", "will", "would", "can", "cannot", "could", "had", "must", "should", "did", "do", "does", "has"});
    }

    static bool says(const std::string& l) { return in(l, {"dire", "dimander", "responde", "criyî", "braire", "fé", "ataker", "continouwer", "atôchî", "replikî", "sospirer", "grûcî", "sussiner", "acertiner", "siclamer", "radjouter", "esplikî", "espliker", "repeter"}); }
    // verb group starting at the clitics; returns the index after it
    size_t verbGroup(size_t k, int person, std::string subj, bool nounPlural) {
        std::vector<std::string> obj;
        bool neg = false, refl = false;
        while (k < t.size() && clitic(t[k].w) && (skipClitics(k + 1) < t.size() || k + 1 < t.size())) {
            const std::string& x = t[k].w;
            if (!hasFinite(at(skipClitics(k)))) break;
            if (x == "n'" || x == "ni") neg = true;
            else { std::string e = objEn(x); if (e == "~") refl = true; else if (!e.empty()) obj.push_back(e); }
            ++k;
        }
        {
            static const char* own[] = {"me", "you", "", "us", "you", ""};
            if (person >= 0 && own[person][0]) for (size_t j = 0; j < obj.size(); ++j) if (obj[j] == own[person] || obj[j] == std::string("^") + own[person]) { obj.erase(obj.begin() + j); refl = true; break; }
        }
        auto an = verbForms(at(k));
        VForm vf = an.front();
        bool got = false;
        int wantP = person >= 0 ? person : nounPlural ? 5 : 2;
        for (auto& a : an) if (isFinite(a) && a.person == wantP) { vf = a; got = true; break; }
        if (!must.empty()) for (auto& a : an) if (a.tense == T_SUBJ) { vf = a; got = true; break; }
        if (!got && person == 2) for (auto& a : an) if (isFinite(a) && a.person == 5) { vf = a; got = true; if (subj == "he" || subj == "she") subj = "they"; person = 5; break; }
        if (!got) for (auto& a : an) if (isFinite(a)) { vf = a; break; }
        int p = person >= 0 ? person : nounPlural ? 5 : 2;
        if (person == 2 && vf.person == 5 && (subj == "he" || subj == "she" || subj.empty())) { p = 5; if (!subj.empty()) subj = "they"; }
        if (person < 0 && vf.person == 5) p = 5;
        int tense = vf.tense == T_SUBJ || vf.tense == 9 ? T_PRES : vf.tense > T_COND ? T_PAST : vf.tense;
        std::string lemma = vf.lemma;
        ++k;
        if (!out.empty() && in(split(out.back(), " ").back(), {"nothing", "nobody"}) && subj.empty()) neg = false;
        std::string post, mid;                                  // never / no longer / always between the verbs
        bool nobodyRen = false, only = false;
        auto particles = [&]() {
            for (; k < t.size(); ++k) {
                const std::string& x = t[k].w;
                if (x == "nén" || x == "nin") { neg = true; if (at(k + 1) == "co") { mid = "yet"; ++k; } }
                else if (neg && x == "pus") mid = "no longer";
                else if (x == "måy") { mid = neg ? "never" : "ever"; }
                else if (neg && x == "rén") { nobodyRen = true; }
                else if (neg && x == "waire") mid = "hardly";
                else if (in(x, {"todi", "ddja", "dedja", "sovint", "djusse", "bén", "co", "eco", "vormint", "cåzu", "cåzumint", "seurmint", "seulmint", "todi", "télmint", "tofer", "ossi", "eto", "trop"}) && k + 1 < t.size() && (hasPP(at(k + 1)) || hasInf(at(skipClitics(k + 1))))) {
                    static const std::map<std::string, std::string> adv = {{"todi", "always"}, {"tofer", "always"}, {"ddja", "already"}, {"dedja", "already"}, {"sovint", "often"}, {"djusse", "just"}, {"bén", "well"}, {"co", "still"}, {"eco", "still"}, {"vormint", "really"},
                        {"cåzu", "almost"}, {"cåzumint", "almost"}, {"seurmint", "surely"}, {"seulmint", "only"}, {"télmint", "so"}, {"ossi", "also"}, {"eto", "also"}, {"trop", "too much"}};
                    mid = x == "bén" ? "" : adv.at(x);
                } else break;
            }
        };
        particles();
        bool isHave = lemma == "aveur" || lemma == "awè", isBe = lemma == "esse";
        std::string vp, main = lemma;
        int shown = tense;                                       // tense for the main verb; 100+x = perfect
        bool passive = false;
        if (isHave && k < t.size() && hasPP(at(k)) && !(in(at(k), {"fwin", "soe", "peu", "bon"}) && !hasInf(at(k + 1)))) {
            for (auto& a : verbForms(at(k))) if (a.tense == T_PP || (a.tense == T_INF && conjugate(a.lemma).pp == at(k))) { main = a.lemma; break; }
            shown = tense == T_PRES ? T_PAST : 100 + tense;
            ++k;
            particles();
            if (main == "esse") isBe = true;
        }
        if (isHave && main == lemma && k < t.size() && endsWith(at(k), "é") && !isNounWord(at(k)) && !gWaWord.count(at(k)) && !gFunc.count(at(k)) && verbForms(at(k)).empty()) { main = "?" + at(k); shown = tense == T_PRES ? T_PAST : 100 + tense; ++k; }
        std::string beTail;
        if (isBe && k < t.size()) {
            Opts oa; oa.from = L_WA; oa.to = L_EN; oa.fuzzy = false; oa.all = false;
            const std::string& w0 = at(k);
            bool adj = false;
            auto ww = gWaWord.equal_range(w0);
            for (auto it = ww.first; it != ww.second; ++it) if (it->second.second != "v") adj = true;
            if (!adj && hasPP(w0)) for (auto& h : lookup(w0, oa)) if (h.score >= 95 && h.r->pos == "a" && h.r->src != "denis" && h.r->src != "moti") adj = true;
            if (!adj && !gFunc.count(w0) && hasPP(w0)) {
                for (auto& a : verbForms(w0)) if (a.tense == T_PP || conjugate(a.lemma).pp == w0) {
                    std::string b = verbEn(a.lemma);
                    beTail = (a.lemma == "fé" && in(at(k + 1), {"di", "d'", "avou", "pa"})) ? "made" : enPPart(b);
                    passive = true; ++k; break;
                }
            }
        }
        // verb + infinitive
        std::string inf, link;
        std::vector<std::string> infObj;
        auto takeInf = [&](size_t j) {
            size_t s = j;
            std::vector<std::string> ob; bool rf = false;
            while (s < t.size() && clitic(t[s].w) && t[s].w != "n'") { std::string e = objEn(t[s].w); if (e == "~") rf = true; else if (!e.empty()) ob.push_back(e); ++s; }
            if (s >= t.size() || !hasInf(t[s].w) || (s > j && in(t[j].w, {"les", "l'"}) && !gWaVerbs.count(t[s].w) && false)) return false;
            std::string l2;
            for (auto& a : verbForms(t[s].w)) if (a.tense == T_INF) { l2 = a.lemma; break; }
            std::string b = particle(verbEn(l2), s + 1, !ob.empty());
            if (rf && gReflEn.count(l2)) b = gReflEn.at(l2);
            // idioms after an infinitive
            size_t e = s + 1;
            for (auto& id : gIdioms) {
                auto parts = split(id.first, " ");
                if (parts[0] != l2 || parts.size() < 2) continue;
                size_t m = 1, q = s + 1;
                while (m < parts.size() && q < t.size() && fold(t[q].w) == fold(parts[m])) { ++q; ++m; }
                if (m == parts.size()) { b = id.second; e = q; break; }
            }
            inf = b; infObj = ob; k = e;
            return true;
        };
        std::string age;
        if (isHave && main == lemma && in(at(k + 1), {"ans", "an"}) ) { Gloss n = {"", ""}; static const std::map<std::string, std::string> num = {{"set", "seven"}, {"hût", "eight"}, {"ût", "eight"}, {"noûf", "nine"}, {"dijh", "ten"}, {"onze", "eleven"}, {"doze", "twelve"}, {"vint", "twenty"}, {"cénk", "five"}, {"shijh", "six"}, {"catoize", "fourteen"}, {"cwénze", "fifteen"}, {"saze", "sixteen"}, {"trinte", "thirty"}, {"cwarante", "forty"}, {"cincwante", "fifty"}, {"swessante", "sixty"}};
            if (num.count(at(k))) { age = num.at(at(k)) + " years old"; k += 2; } }
        std::string base;
        auto finish = [&](const std::string& s) { vp = s; };
        std::string m0 = main[0] == '+' ? main.substr(1) : main;
        bool handled = false;
        int modT = shown >= 100 ? T_PAST : shown;
        if (in(m0, {"poleur", "voleur", "diveur", "aler", "leyî", "fé", "saveur", "sawè", "vini", "oizeur", "måker", "fali"}) && k < t.size() && takeInf(k)) {
            handled = true;
            bool past = modT == T_PAST || modT == T_IMPF;
            if (m0 == "poleur") finish(conjEn("can", p, modT, neg) + " " + inf);
            else if (m0 == "voleur") finish(modT == T_COND ? std::string(neg ? "would not" : "would") + " like to " + inf : conjEn("want", p, modT, neg) + " to " + inf);
            else if (m0 == "diveur") finish(past ? (neg ? "did not have to " : "had to ") + inf : modT == T_COND ? (neg ? "should not " : "should ") + inf : modT == T_FUT ? (neg ? "will not have to " : "will have to ") + inf : (neg ? "must not " : "must ") + inf);
            else if (m0 == "aler" && (modT == T_PRES || modT == T_IMPF)) finish(enBeForm(p, modT) + (neg ? " not" : "") + " going to " + inf);
            else if (m0 == "aler" || m0 == "vini") finish(conjEn(m0 == "aler" ? "go" : "come", p, modT, neg) + (past ? " and " + enPast(inf) : " and " + inf));
            else if (m0 == "saveur" || m0 == "sawè") finish(conjEn("can", p, modT, neg) + " " + inf);
            else if (m0 == "leyî") finish(conjEn("let", p, modT, neg) + " @OBJ " + inf);
            else if (m0 == "fé") finish(conjEn("make", p, modT, neg) + " @OBJ " + inf);
            else finish(conjEn(verbEn(m0), p, modT, neg) + " to " + inf);
        }
        if (!handled && k < t.size() && in(at(k), {"di", "d'", "a", "po", "do"})) {
            static const std::map<std::string, std::string> semi = {{"waitî", "try"}, {"riwaitî", "try"}, {"sayî", "try"}, {"ataker", "begin"}, {"cominci", "begin"}, {"kimincî", "begin"}, {"cmincî", "begin"}, {"dimander", "ask"}, {"rovyî", "forget"}, {"decider", "decide"}, {"oizeur", "dare"}, {"si mete", "begin"}, {"manker", "@"}, {"måker", "@"}};
            std::string key = refl && (m0 == "mete" || m0 == "rimete") ? "si mete" : m0;
            auto se = semi.find(key);
            size_t save = k;
            if (se != semi.end() && (++k, takeInf(k))) { handled = true; finish(se->second == "@" ? "nearly " + enPast(inf) : conjEn(se->second, p, modT, neg) + " to " + inf); if (key == "si mete") refl = false; }
            else k = save;
        }
        // only: n' ... k'
        if (neg && !handled && k < t.size() && in(at(k), {"ki", "k'"}) && t[k - 1].w != "nén" && mid.empty() && !nobodyRen) { neg = false; only = true; ++k; }
        std::string idiom;
        if (!handled) {
            for (auto& id : gIdioms) {
                auto parts = split(id.first, " ");
                if (parts[0] != m0 || parts.size() < 2) continue;
                size_t q = k, m = 1;
                while (m < parts.size() && q < t.size() && fold(t[q].w) == fold(parts[m])) { ++q; ++m; }
                if (m == parts.size()) { idiom = id.second; k = q; break; }
            }
            base = !age.empty() ? "be " + age : !idiom.empty() ? idiom : verbEn(main);
            if (refl && idiom.empty() && gReflEn.count(m0)) base = gReflEn.at(m0);
            else if (idiom.empty() && age.empty()) base = particle(base, k, !obj.empty());
            if (m0 == "fé" && idiom.empty() && obj.empty() && person == 2 && k < t.size() && !gFunc.count(at(k)) && !isNounWord(at(k)) && !hasPP(at(k)) && glossWord(at(k), at(k), "a").pos == "a") { base = "be"; isBe = true; if (subj == "he") subj = "it"; }
            if (mid == "never" || mid == "hardly" || mid == "no longer") neg = false;
            if (nobodyRen) neg = false;
            std::string b0 = base[0] == '[' ? base : base.substr(0, base.find(' ')), tail = base.size() > b0.size() ? base.substr(b0.size()) : "";
            if (shown >= 100) {
                int a = shown - 100;
                std::string aux = a == T_IMPF ? "had" : a == T_FUT ? "will have" : "would have";
                if (neg) aux = a == T_IMPF ? "had not" : a == T_FUT ? "will not have" : "would not have";
                if (mid == "yet") { aux += ""; post = "yet"; mid.clear(); }
                if (!mid.empty()) { aux += " " + mid; mid.clear(); }
                finish(aux + " " + enPPart(b0) + tail);
            } else if (shown == T_IMPF && !in(b0, {"be", "have", "can", "want", "know", "seem", "love", "think", "need", "stay", "say", "live", "see", "hear", "feel", "make", "do", "remain", "like", "look", "come", "give", "take", "hold", "begin", "must", "believe", "smell", "belong", "stand", "contain"}) && k >= t.size() && out.empty()) {
                finish(enBeForm(p, T_IMPF) + (neg ? " not " : " ") + enIng(b0) + tail);          // dji tchantéve -> I was singing
            } else {
                std::string v = enVerbPhrase(b0, p, shown, neg);
                if (!mid.empty() && mid != "yet") {
                    if (startsAux(v) && b0 != "do") { size_t sp = v.find(' '); v = sp == std::string::npos ? v + " " + mid : v.substr(0, sp) + " " + mid + v.substr(sp); }
                    else v = mid + " " + v;
                    mid.clear();
                }
                finish(v + tail);
            }
            if (passive) vp += " " + beTail;
            if (only) vp += b0 == "be" ? " only" : " only";
            if (nobodyRen) vp += " nothing";
        }
        if (!must.empty() && !handled) { vp = (must == "had to" || must == "must" || p != 2 || must.rfind("have", 0) != 0 ? must : "has to") + " " + base; must.clear(); }
        if (mid == "yet" || post == "yet") post = "yet"; else if (!mid.empty()) { size_t sp = vp.find(' '); vp = startsAux(vp) && sp != std::string::npos ? vp.substr(0, sp) + " " + mid + vp.substr(sp) : mid + " " + vp; }
        // objects
        for (auto& o : infObj) obj.push_back(o);
        std::vector<std::string> dir, ind;
        for (auto& o : obj) (o[0] == '^' ? ind : dir).push_back(o[0] == '^' ? o.substr(1) : o);
        size_t ph = vp.find("@OBJ ");
        if (ph != std::string::npos) { std::string o = dir.empty() ? "" : dir[0] + " "; if (!dir.empty()) dir.erase(dir.begin()); vp = vp.substr(0, ph) + o + vp.substr(ph + 5); }
        if (subj == "he" && in(m0, {"ploure", "nivî", "nîver", "djaler", "tonirer", "tounî", "ploviner"})) subj = "it";
        // subject and order
        bool q = question && (qmark || wh) && !relative;
        if (q && !subj.empty()) {
            if (startsAux(vp)) {
                size_t sp = vp.find(' ');
                put(vp.substr(0, sp)); put(subj); if (sp != std::string::npos) put(vp.substr(sp + 1));
            } else {
                std::string aux = shown == T_PAST || shown == T_IMPF ? "did" : p == 2 ? "does" : "do";
                std::string b = handled && m0 == "voleur" ? "want to " + inf : handled ? vp : base;
                put(aux); put(subj); put(b);
            }
        } else {
            if (inverted && says(m0) && (subj == "he" || subj == "she") && k < t.size() && (glossWord(at(k), t[k].raw, "").pos == "name" || (in(at(k), {"li", "l'", "ene", "on"}) && k + 1 < t.size()))) subj.clear();   // a-t i dit Zande: said Alex
            if (endsWith(vp, " again") && k < t.size() && in(at(k), {"li", "l'", "les", "on", "ene", "mi", "ti", "si", "s'", "m'", "ses", "mes", "nosse", "vosse", "leu", "leus", "des"})) { vp = vp.substr(0, vp.size() - 6); tail = "again"; }
            put(subj); put(vp);
        }
        inverted = false;
        if (!passive && !(isBe && dir.size() == 1 && dir[0] == "it")) for (auto& d : dir) put(d);
        if (isBe && in(at(k), {"tins", "timpe", "tård"}) && !out.empty()) for (auto& o : out) if (o == "he" && &o + 3 > &out.back()) o = "it";
        bool more = k < t.size() && !in(at(k), {"et", "mins", "ki", "k'", "cwand"});
        for (auto& d : ind) put(dir.empty() && more ? d : "to " + d);
        put(post);
        motion = in(m0, {"aler", "vini", "rivni", "raler", "moenner", "moussî", "monter", "dischinde", "ariver", "cori", "diner", "dire", "djåzer", "rintrer", "apoirter", "poirter", "evoyî"});
        verbDone = true; negClause = neg; qmark = false; wh = false; relative = false; lastNoun = false; haveNP = false;
        return k;
    }

    // a / an, doubled words, spacing
    static std::string join(std::vector<std::string> o) {
        std::string s;
        std::vector<std::string> w;
        for (auto& x : o) for (auto& y : split(x, " ")) if (!y.empty()) w.push_back(y);
        for (size_t i = 0; i + 1 < w.size(); ++i) if ((w[i] == "a" || w[i] == "an") && w[i + 1] == "such") std::swap(w[i], w[i + 1]);
        for (size_t i = 0; i < w.size(); ++i) {
            if ((w[i] == "a" || w[i] == "an") && i + 1 < w.size()) {
                std::string n = w[i + 1][0] == '[' ? w[i + 1].substr(1) : w[i + 1];
                bool v = std::strchr("aeiouAEIOU", n[0]) && n.rfind("one", 0) != 0 && n.rfind("uni", 0) != 0 && n.rfind("use", 0) != 0 && n.rfind("eu", 0) != 0;
                if (n == "hour" || n == "honest") v = true;
                w[i] = v ? "an" : "a";
            }
            static const std::set<std::string> nums = {"two", "three", "four", "five", "six", "seven", "eight", "nine", "ten", "hundred", "thousand", "twenty", "thirty", "forty", "fifty", "sixty", "seventy"};
            if (w[i] == "a" && i && i + 1 < w.size() && (w[i + 1] == "hundred" || w[i + 1] == "thousand") && nums.count(w[i - 1])) continue;     // cint meye: a hundred thousand
            if (i && w[i] == w[i - 1] && in(w[i], {"the", "of", "to", "a", "at"})) continue;
            if (w[i] == "nothing" && i && (w[i - 1] == "without" || (i > 1 && w[i - 2] == "not"))) w[i] = "anything";
            if (w[i] == "of" && i + 1 < w.size() && w[i + 1] == "some") { s += " of"; ++i; continue; }
            s += (s.empty() ? "" : " ") + w[i];
        }
        return s;
    }

    void run() {
        for (size_t i = 0; i < t.size();) {
            const std::string x = t[i].w;
            // pus hôt ki: higher than;  li pus hôt: the highest
            if (x == "pus" && i + 1 < t.size() && !negClause && !gWaPhrase.count("pus " + at(i + 1))) {
                Gloss a = gFunc.count(at(i + 1)) ? Gloss{"", ""} : glossWord(at(i + 1), at(i + 1), "a");
                if (a.pos == "a" || (a.pos == "adv" && a.en.size() < 9)) {
                    bool most = i > 0 && in(at(i - 1), {"li", "l'", "les"});
                    put(comparative(a.en, most)); than = !most; i += 2;
                    if (i < t.size() && !gFunc.count(at(i)) && !clitic(at(i)) && isNounWord(at(i))) i = nounPhrase(i);
                    continue;
                }
            }
            if (than && in(x, {"ki", "k'", "di", "d'"})) { than = false; put("than"); verbDone = false; haveNP = false; ++i; continue; }
            // set phrases, longest first
            {
                size_t n = std::min<size_t>(6, t.size() - i);
                bool hit = false;
                for (; n >= 1 && !hit; --n) {
                    std::string key;
                    for (size_t j = 0; j < n; ++j) key += (j ? " " : "") + t[i + j].w;
                    auto it = gWaPhrase.find(key);
                    if (it == gWaPhrase.end()) continue;
                    const std::string& kind = it->second.second;
                    if (in(key, {"bén ki", "bén k'"}) && i > 0 && hasFinite(at(i - 1)) && !smallWord(at(i - 1))) continue;         // dji sai bén ki
                    if (in(key, {"li pus", "l' pus", "les pus"}) && i + n < t.size() && !gFunc.count(at(i + n)) && glossWord(at(i + n), at(i + n), "a").pos == "a") { put("the"); hit = true; ++i; break; }
                    if (kind == "advp" && i + n < t.size() && hasFinite(at(i + n)) && n == 1) continue;
                    hit = true;
                    i += n;
                    if (kind == "conj" && it->second.first == "where" && verbAhead(i) && subjPerson(at(i)) < 0 && !in(at(i), {"l'", "les", "s'", "si"})) { put("there"); put("who"); relative = true; verbDone = false; haveNP = false; }
                    else if (kind == "conj") { if (in(it->second.first, {"and", "or", "but"})) {} reset(); put(it->second.first); }
                    else if (kind == "prep") {                          // å dzeu d' / do / des ...
                        std::string pe = it->second.first;
                        if (endsWith(pe, " of") && !in(at(i), {"di", "d'", "do", "del", "des"}) && !in(at(i - 1), {"di", "d'"})) pe = pe.substr(0, pe.size() - 3);
                        put(pe);
                        if (in(at(i), {"di", "d'"})) ++i;
                        else if (in(at(i), {"do", "del", "des"})) { put("the"); npPlural = at(i) == "des"; ++i; }
                        lastPrep = true;
                    } else if (kind == "of") {                          // al copete do -> at the top of the
                        put(it->second.first, true);
                    } else if (kind == "n" || kind == "npl") { put(it->second.first, true); haveNP = true; npPlural = kind == "npl"; }
                    else put(it->second.first);
                    break;
                }
                if (hit) continue;
            }
            // there is: i gn a, gn aveut, i n' gn a pus
            {
                size_t k = i;
                if (in(x, {"i", "il"})) ++k;
                bool neg = false;
                if (in(at(k), {"n'", "ni"})) { neg = true; ++k; }
                if (at(k) == "gn" || at(k) == "ngn") {
                    ++k;
                    if (in(at(k), {"end", "nd"})) ++k;
                    auto an = verbForms(at(k));
                    bool have = false; int ten = T_PRES;
                    for (auto& a : an) if (a.lemma == "aveur" || a.lemma == "awè") { have = true; ten = a.tense; if (isFinite(a)) break; }
                    if (have) {
                        ++k;
                        std::string ex;
                        if (in(at(k), {"nén"})) { neg = true; ++k; }
                        else if (at(k) == "pus") { ex = "no longer"; neg = false; ++k; }
                        else if (at(k) == "måy") { ex = "never"; neg = false; ++k; }
                        if (at(k) == "yeu") { ten = ten == T_PRES ? T_PAST : 100 + ten; ++k; }
                        bool pl = in(at(k), {"des", "les", "deus", "troes", "cwate", "bråmint", "sacwants", "sacwantès", "kékes", "tos", "totes"}) || (at(k) == "co" && at(k + 1) == "des");
                        std::string be = ten >= 100 ? (ten - 100 == T_COND ? "would have been" : "had been") : enVerbPhrase("be", pl ? 5 : 2, ten, neg);
                        if (neg && in(at(k), {"nouk", "nole", "rén"})) be = enVerbPhrase("be", pl ? 5 : 2, ten >= 100 ? T_PAST : ten, false);
                        bool q = question && (qmark || wh);
                        std::string sv = q ? be + " there" : "there " + be;
                        if (!ex.empty()) sv += " " + ex;
                        put(sv);
                        verbDone = true; negClause = neg || !ex.empty(); qmark = wh = false; i = k;
                        continue;
                    }
                }
            }
            // il faut + infinitive (with ki: handled before)
            if (in(x, {"i", "il"}) || in(x, {"fåt", "faleut", "fårè", "fåreut"})) {
                size_t k = in(x, {"i", "il"}) ? i + 1 : i;
                bool neg = false;
                if (in(at(k), {"n'", "ni"})) { neg = true; ++k; }
                std::string ob, them;
                if (in(at(k), {"les", "l'", "el"}) && f0(at(k + 1))) { them = objEn(at(k)); ++k; }                 // i les fåt rwaitî: you have to look at them
                if (in(at(k), {"m'", "vos", "vs", "nos", "lyi", "lî", "s'", "lzî", "elzî"})) { ob = at(k); ++k; }
                static const std::map<std::string, std::string> f = {{"fåt", "have to"}, {"faleut", "had to"}, {"fårè", "will have to"}, {"fåreut", "should"}};
                auto it = f.find(at(k));
                if (it != f.end()) {
                    ++k;
                    if (at(k) == "nén") { neg = true; ++k; }
                    std::string who = ob == "m'" ? "I" : ob == "nos" ? "we" : ob == "lyi" || ob == "lî" ? "he" : in(ob, {"s'", "lzî", "elzî"}) ? "they" : "you";
                    size_t s = skipClitics(k);
                    if (s < t.size() && hasInf(at(s)) && !hasPP(at(s) + "@")) {
                        std::string v = neg ? (it->first == "faleut" ? "should not have to" : it->first == "fåreut" ? "should not" : "must not") : it->second;
                        if (who == "he" && v == "have to") v = "has to";
                        put(who + " " + v);
                        std::vector<std::string> ob2;
                        for (size_t j = k; j < s; ++j) { std::string e = objEn(at(j)); if (!e.empty() && e != "~") ob2.push_back(e[0] == '^' ? e.substr(1) : e); }
                        std::string l2; for (auto& a : verbForms(at(s))) if (a.tense == T_INF) { l2 = a.lemma; break; }
                        if (!them.empty()) ob2.push_back(them);
                        put(particle(verbEn(l2), s + 1, !ob2.empty())); for (auto& e : ob2) put(e);
                        verbDone = true; i = s + 1;
                    } else {
                        bool ki = in(at(k), {"ki", "k'"});
                        std::string be = it->first == "fåt" ? "is" : it->first == "faleut" ? "was" : it->first == "fårè" ? "will be" : "would be";
                        if (ki) { must = neg ? (it->first == "faleut" ? "should not have to" : "must not") : it->first == "fåt" ? "must" : it->second; ++k; reset(); }
                        else { put(who + " " + (neg ? (it->first == "faleut" ? "did not need" : "do not need") : it->first == "faleut" ? "needed" : it->first == "fårè" ? "will need" : it->first == "fåreut" ? "would need" : who == "he" ? "needs" : "need")); verbDone = true; }
                        i = k;
                    }
                    continue;
                }
            }
            // ç' ki, çou ki -> what; est ç' ki -> question
            if (x == "est" && in(at(i + 1), {"ç'", "ci"}) && in(at(i + 2), {"ki", "k'"})) { question = true; qmark = true; i += 3; continue; }
            if (in(x, {"cwè", "ewou", "eyu", "wice", "wou", "cwand", "comint", "kimint", "douvént", "poccwè", "pocwè", "kî", "kéne", "kibén"})) {
                static const std::map<std::string, std::string> q = {{"cwè", "what"}, {"ewou", "where"}, {"eyu", "where"}, {"wice", "where"}, {"wou", "where"}, {"cwand", "when"}, {"comint", "how"}, {"kimint", "how"}, {"douvént", "why"}, {"poccwè", "why"}, {"pocwè", "why"}, {"kî", "who"}, {"kibén", "how many"}};
                auto it = q.find(x);
                if (it != q.end()) {
                    size_t k = i + 1;
                    if (in(at(k), {"ç'", "ci"}) && in(at(k + 1), {"ki", "k'"})) k += 2;
                    else if (at(k) == "est" && in(at(k + 1), {"ç'"}) && in(at(k + 2), {"ki", "k'"})) k += 3;
                    else if (in(at(k), {"ki", "k'"})) ++k;
                    bool first = out.empty();
                    reset(); put(x == "kibén" && k < t.size() && !in(at(k), {"di", "d'"}) ? "how much" : it->second); wh = first && question; i = k;
                    if (x == "kibén" && in(at(i), {"di", "d'"})) { ++i; npPlural = true; i = nounPhrase(i); }
                    continue;
                }
            }
            if (in(x, {"ç'", "çou", "ci"}) && in(at(i + 1), {"ki", "k'"})) { bool all = !out.empty() && out.back() == "all"; if (all) { out.back() = "everything"; } else put("what"); verbDone = false; haveNP = false; relative = true; i += 2; continue; }
            // c' est, ci n' est nén, ç' a stî
            if (in(x, {"c'", "ç'", "ci"})) {
                size_t k = i + 1;
                if (in(at(k), {"n'", "ni"})) ++k;
                bool v = false;
                for (auto& a : verbForms(at(k))) if (isFinite(a) && (a.lemma == "esse" || ((a.lemma == "aveur" || a.lemma == "awè") && at(k + 1) == "stî"))) v = true;
                if (v) { i = verbGroup(i + 1, 2, "it", false); continue; }
            }
            // subject pronoun + verb
            int sp = subjPerson(x);
            if (sp >= 0 && !(verbDone && in(x, {"vos", "nos", "ti", "el", "t'"}) && !verbAhead(i + 1)) && verbAhead(i + 1)) {
                bool ok = true;
                // nos/vos + noun: "nos vatches"
                if (in(x, {"nos", "vos"})) { bool pers = false; for (auto& a : verbForms(at(skipClitics(i + 1)))) if (isFinite(a) && a.person == sp) pers = true; ok = pers; }
                if (x == "t'" || x == "ti") { bool pers = false; for (auto& a : verbForms(at(skipClitics(i + 1)))) if (isFinite(a) && a.person == 1) pers = true; ok = pers; }
                if (x == "el") { bool pers = false; for (auto& a : verbForms(at(skipClitics(i + 1)))) if (isFinite(a) && a.person == 2) pers = true; ok = pers && !(!verbDone && haveNP); }
                if (ok) {
                    static const char* en[] = {"I", "you", "he", "we", "you"};
                    std::string s = in(x, {"ele", "elle", "el"}) ? "she" : x == "on" ? "one" : in(x, {"ça", "çoula"}) ? "that" : en[sp];
                    if (verbDone) reset();
                    haveNP = false; inverted = t[i].raw == "~";
                    i = verbGroup(i + 1, sp, s, false);
                    continue;
                }
            }
            if (in(x, {"n'", "ni"}) && verbAhead(i + 1) && !out.empty() && hasFinite(at(skipClitics(i + 1)))) { i = verbGroup(i, -1, "", npPlural); continue; }
            if (!verbDone && reflVerb(i)) { i = verbGroup(i, -1, "", npPlural); continue; }
            // noun subject + verb, or a clause without a subject after "ki"
            if ((haveNP || relative) && !verbDone && verbAhead(i) && !(clitic(x) && in(x, {"les", "l'", "mi", "si", "nos", "vos", "s'", "m'"}) && glossWord(at(i + 1), t[i + 1].raw, "n").pos == "n" && !relative && !haveNP)) {
                i = verbGroup(i, -1, "", npPlural);
                continue;
            }
            if (in(x, {"a", "ont", "aveut", "avént", "a-st"}) && hasPP(at(i + 1)) && !hasInf(at(i + 1) + "@") && (out.empty() || verbDone || haveNP) && !isNounWord(at(i + 1)) && (endsWith(at(i + 1), "é") || endsWith(at(i + 1), "ou") || endsWith(at(i + 1), "î"))
                && !(x == "a" && verbDone && motion)) {
                i = verbGroup(i, x == "ont" || x == "avént" ? 5 : 2, "", false);
                continue;
            }
            if (question && !verbDone) {
                size_t k = skipClitics(i);
                bool you = false;
                if (!smallWord(at(k)) && !isNounWord(at(k))) for (auto& a : verbForms(at(k))) if (isFinite(a) && (a.person == 4 || a.person == 1)) you = true;
                if (you) { qmark = true; i = verbGroup(i, 4, "you", false); continue; }
            }
            // command
            if (!verbDone && out.empty() && !question) {
                size_t k = i; bool neg = false;
                std::vector<std::string> before;
                if (in(at(k), {"n'", "ni"})) { neg = true; ++k; while (k + 1 < t.size() && clitic(at(k)) && hasFinite(at(skipClitics(k)))) { std::string e = objEn(at(k)); if (!e.empty() && e != "~" && !in(at(k), {"vs", "vos"})) before.push_back(e[0] == '^' ? e.substr(1) : e); ++k; } }
                VForm c{"", 0, -1};
                for (auto& a : verbForms(at(k))) if (a.tense == T_PRES && (a.person == 3 || a.person == 4)) { c = a; break; }
                bool other = false;
                if (!c.lemma.empty()) { auto g = gWaWord.equal_range(at(k)); if (g.first != g.second) other = true; }
                if (!c.lemma.empty() && !other) {
                    ++k;
                    std::vector<std::string> ob = before;
                    while (k < t.size() && in(at(k), {"el", "les", "mi", "m'", "mu", "@m'", "@t'", "lyi", "lî", "vos", "vs", "nos", "l'"}) && !(in(at(k), {"les", "vos", "nos", "l'"}) && k + 1 < t.size() && glossWord(at(k + 1), t[k + 1].raw, "n").pos == "n" && !in(at(k + 1), {"nén"}))) {
                        std::string e = objEn(at(k)); if (at(k) == "mu") e = "me";
                        if (!e.empty() && !(c.person == 4 && in(at(k), {"vos", "vs"})) && !(c.person == 3 && at(k) == "nos")) ob.push_back(e[0] == '^' ? e.substr(1) : e);
                        ++k;
                    }
                    if (at(k) == "nén") { neg = true; ++k; }
                    std::string cb = verbEn(c.lemma);
                    for (auto& id : gIdioms) {
                        auto parts = split(id.first, " ");
                        if (parts[0] != c.lemma || parts.size() < 2) continue;
                        size_t m = 1, q = k;
                        while (m < parts.size() && q < t.size() && fold(t[q].w) == fold(parts[m])) { ++q; ++m; }
                        if (m == parts.size()) { cb = id.second; k = q; break; }
                    }
                    put((c.person == 3 ? std::string("let's ") : std::string("")) + (neg ? (c.person == 3 ? "not " : "don't ") : "") + particle(cb, k, !ob.empty()));
                    for (auto& e : ob) put(e);
                    verbDone = true; exclaim = true; i = k;
                    continue;
                }
            }
            // conjunctions and ki
            if (in(x, {"et", "eyet", "mins", "ou", "oudonbén", "paski", "pask'", "ca", "cwand", "puski", "dismetant"})) {
                static const std::map<std::string, std::string> c = {{"et", "and"}, {"eyet", "and"}, {"mins", "but"}, {"ou", "or"}, {"oudonbén", "or else"}, {"paski", "because"}, {"pask'", "because"}, {"ca", "because"}, {"cwand", "when"}, {"puski", "since"}, {"dismetant", "while"}};
                bool pl = npPlural, hv = haveNP && !verbDone;
                bool vd = verbDone;
                put(c.at(x));
                if (x == "et" && !vd && hv) { npPlural = true; (void)pl; }           // the dog and the cat ...
                else if (x == "et" || x == "ou") {
                    auto nn = gWaWord.equal_range(at(i + 1)); bool isN = false; for (auto q = nn.first; q != nn.second; ++q) if (q->second.second == "n") isN = true;
                    if (reflVerb(i + 1) || (!isN && verbAhead(i + 1) && !in(at(i + 1), {"les", "l'", "si", "s'", "nos", "vos", "mi"}))) { verbDone = false; relative = true; } else { verbDone = false; haveNP = false; } }
                else reset();
                if (at(i + 1) == "ki" && x == "dismetant") ++i;
                ++i;
                continue;
            }
            if (in(x, {"ki", "k'"})) {
                bool rel = verbAhead(i + 1) && subjPerson(at(i + 1)) < 0;
                if (rel && in(at(i + 1), {"les", "l'", "nos", "vos", "si", "s'", "mi", "m'"}) && skipClitics(i + 1) < t.size()) {
                    // ki l' ouxh aveut ... : l' + noun, not a clitic
                    if (glossWord(at(i + 2), t[i + 2].raw, "n").pos == "n" && isNounWord(at(i + 2)) && !hasFinite(at(i + 2))) rel = false;
                }
                bool person = false;
                static const std::set<std::string> human = {"man", "woman", "boy", "girl", "child", "person", "people", "men", "women", "children", "farmer", "baron", "Monsieur", "Alex", "valet", "someone", "workmen", "workman", "father", "mother", "professor", "one", "those", "friend", "neighbour", "neighbours", "soldiers", "king", "teacher", "everyone", "nobody"};
                if (!out.empty()) { auto last = split(out.back(), " ").back(); person = human.count(last) > 0; }
                bool pl = npPlural, afterNoun = lastNoun;
                std::string e = rel && person && afterNoun ? "who" : "that";
                put(e);
                verbDone = false; haveNP = false; relative = rel; npPlural = rel ? pl : false; wh = false;
                ++i;
                continue;
            }
            // tot + gerund
            if (x == "tot" && i + 1 < t.size()) {
                size_t s = skipClitics(i + 1);
                bool ger = false; std::string l;
                for (auto& a : verbForms(at(s))) if (a.tense == T_GER) { ger = true; l = a.lemma; }
                if (ger) {
                    put(enIng(verbEn(l)));
                    for (size_t j = i + 1; j < s; ++j) { std::string e = objEn(at(j)); if (!e.empty() && e != "~") put(e[0] == '^' ? e.substr(1) : e); }
                    i = s + 1; continue;
                }
            }
            // preposition + infinitive
            if (in(x, {"po", "di", "d'", "a", "do", "sins", "divant", "dvant", "pa"})) {
                size_t j = i + 1;
                if (in(x, {"divant", "dvant"})) { if (in(at(j), {"di", "d'"})) ++j; else j = t.size(); }
                bool neg = false;
                if (in(at(j), {"nén"})) { neg = true; ++j; }
                size_t s = j;
                while (s < t.size() && clitic(t[s].w)) ++s;
                auto isInf = [&](size_t q) {
                    if (q >= t.size() || !hasInf(at(q))) return false;
                    auto g = gWaWord.equal_range(at(q));
                    if (g.first != g.second && s == j) return false;
                    if (g.first != g.second && (g.first->second.second == "n" || g.first->second.second == "name")) return false;
                    if (s > j && in(at(s - 1), {"l'", "les", "si", "mi", "m'"}) && isNounWord(at(q)) && !endsWith(at(q), "er")) return false;
                    if (s == j && x != "po" && isNounWord(at(q)) && !endsWith(at(q), "er") && !(gWaVerbPick.count(at(q)) && x != "a")) return false;
                    return true;
                };
                if (isInf(s)) {
                    std::string l2; for (auto& a : verbForms(at(s))) if (a.tense == T_INF) { l2 = a.lemma; break; }
                    std::string b = particle(verbEn(l2), s + 1, s > j);
                    if (s > j && in(at(s - 1), {"s'", "si"}) && gReflEn.count(l2)) b = gReflEn.at(l2);
                    size_t e = s + 1;
                    // modal inside: po poleur fé
                    if (in(l2, {"poleur", "aler", "vini", "fé", "leyî"}) && hasInf(at(skipClitics(e))) && !isNounWord(at(e))) {
                        size_t s2 = skipClitics(e);
                        std::string l3; for (auto& a : verbForms(at(s2))) if (a.tense == T_INF) { l3 = a.lemma; break; }
                        b = (l2 == "poleur" ? "be able to " : l2 == "aler" ? "go and " : l2 == "vini" ? "come and " : l2 == "fé" ? "make " : "let ") + verbEn(l3);
                        e = s2 + 1;
                    }
                    for (auto& id : gIdioms) {
                        auto parts = split(id.first, " ");
                        if (parts[0] != l2 || parts.size() < 2) continue;
                        size_t m = 1, q = s + 1;
                        while (m < parts.size() && q < t.size() && fold(t[q].w) == fold(parts[m])) { ++q; ++m; }
                        if (m == parts.size()) { b = id.second; e = q; break; }
                    }
                    if (x == "pa") put("by " + enIng(b));
                    else if (in(x, {"sins"})) put("without " + enIng(b));
                    else if (in(x, {"divant", "dvant"})) put("before " + enIng(b));
                    else put((neg ? "not to " : "to ") + b);
                    for (size_t q = j; q < s; ++q) { std::string o = objEn(at(q)); if (!o.empty() && o != "~") put(o[0] == '^' ? "to " + o.substr(1) : o); }
                    if (!verbDone) verbDone = true;
                    motion = in(l2, {"aler", "vini", "rivni"});
                    i = e; continue;
                }
            }
            if (x == "a" && in(at(i + 2), {"eures", "eure"})) {
                size_t j = out.size();
                nounPhrase(i + 1);
                std::string n = j < out.size() ? out[j] : ""; out.resize(j);
                if (!n.empty() && n[0] != '[') { put("at " + n + " o'clock"); i += 3; continue; }
            }
            // da: Alex's hand
            if (x == "da" && i + 1 == t.size()) { put("of course"); ++i; continue; }
            if (in(x, {"da", "då", "d'a"})) {
                static const std::map<std::string, std::string> pp = {{"mi", "mine"}, {"vos", "yours"}, {"ti", "yours"}, {"lu", "his"}, {"leye", "hers"}, {"nos", "ours"}, {"zels", "theirs"}, {"zeles", "theirs"}};
                if (pp.count(at(i + 1))) { put(pp.at(at(i + 1))); i += 2; continue; }
                Gloss g = i + 1 < t.size() ? glossWord(at(i + 1), t[i + 1].raw, "") : Gloss{"", ""};
                size_t d = out.size();
                while (d > 0 && !(out[d - 1] == "the" || out[d - 1].size() > 4 ? out[d - 1] == "the" || endsWith(out[d - 1], " the") : false)) --d;
                if (g.known && !g.en.empty() && lastNoun && d > 0 && out.size() - d <= 4) {
                    std::string own = (x == "då" ? "the " : "") + g.en + (endsWith(g.en, "s") ? "'" : "'s");
                    std::string& a = out[d - 1];
                    a = a == "the" ? own : a.substr(0, a.size() - 3) + own;
                    if (!tail.empty()) { put(tail); tail.clear(); }
                    lastNoun = true; i += 2; continue;
                }
                put(x == "då" ? "of the" : "of"); ++i; lastPrep = true; continue;
            }
            // demonstrative ... la
            if (in(x, {"ci", "ç'", "cisse", "cist", "ces"}) && i + 1 < t.size()) {
                bool far = false; size_t drop = 0;
                for (size_t j = i + 2; j < std::min(t.size(), i + 6); ++j) if (at(j) == "la") { far = true; drop = j; break; } else if (in(at(j), {"ci", "cial", "chal"})) { drop = j; break; } else if (hasFinite(at(j)) && !isNounWord(at(j))) break;
                npPlural = x == "ces";
                put(x == "ces" ? (far ? "those" : "these") : (far ? "that" : "this"));
                if (drop) t.erase(t.begin() + drop);
                haveNP = false; ++i;
                i = nounPhrase(i); continue;
            }
            // articles
            if (in(x, {"li", "l'", "les", "on", "ene", "des"}) && i + 1 < t.size()) {
                npPlural = in(x, {"les", "des"});
                std::string e = in(x, {"li", "l'", "les"}) ? "the" : in(x, {"on", "ene"}) ? "a" : "";
                bool prev = !out.empty() && !out.back().empty();
                if (x == "des" && lastNoun && prev) e = "of the";
                if (e == "the" && glossWord(at(i + 1), t[i + 1].raw, "").pos == "name" && !in(at(i + 1), {"mouze", "sambe", "meuze"})) e = "";
                put(e); ++i; i = nounPhrase(i); continue;
            }
            if (in(x, {"do", "del"}) && !(x == "do" && i + 1 < t.size() && hasInf(at(i + 1)) && !isNounWord(at(i + 1)))) {
                npPlural = false;
                put(lastNoun ? "of the" : lastPrep ? "" : verbDone ? "some" : "of the"); ++i; i = nounPhrase(i); continue;
            }
            if (in(x, {"å", "al", "ås"})) {
                npPlural = x == "ås";
                put(motion || lastNoun ? "to the" : "at the"); ++i; i = nounPhrase(i); continue;
            }
            // if / his
            if (x == "si" || x == "s'") {
                if (subjPerson(at(i + 1)) >= 0 && !in(at(i + 1), {"ti", "t'"}) ) { reset(); put("if"); ++i; continue; }
                if (in(at(i + 1), {"li", "les", "l'", "on", "ene", "zande"})) { reset(); put("if"); ++i; continue; }
                if (x == "si" && i > 0 && at(i - 1) == "nén") { Gloss g = i + 1 < t.size() ? glossWord(at(i + 1), "", "a") : Gloss{"", ""}; if (g.pos == "a" && i + 2 >= t.size()) { put("so " + g.en); i += 2; continue; } }
                if (x == "si") { Gloss g = i + 1 < t.size() ? glossWord(at(i + 1), t[i + 1].raw, "") : Gloss{"", ""}; if (g.pos == "a" && (i + 2 >= t.size() || gFunc.count(at(i + 2)) || gWaPhrase.count(at(i + 2)) || !isNounWord(at(i + 2)))) { put("so"); ++i; continue; } }
            }
            // possessives
            {
                static const std::map<std::string, std::string> poss = {{"mi", "my"}, {"m'", "my"}, {"mes", "my"}, {"ti", "your"}, {"t'", "your"}, {"tes", "your"}, {"si", "his"}, {"s'", "his"}, {"ses", "his"},
                    {"nosse", "our"}, {"nos", "our"}, {"no", "our"}, {"vosse", "your"}, {"vos", "your"}, {"vo", "your"}, {"leu", "their"}, {"leus", "their"}};
                auto it = poss.find(x);
                if (it != poss.end() && i + 1 < t.size() && !gFunc.count(at(i + 1))) {
                    npPlural = in(x, {"mes", "tes", "ses", "nos", "vos", "leus"});
                    put(it->second); ++i; i = nounPhrase(i); continue;
                }
            }
            // stressed pronouns
            {
                static const std::map<std::string, std::string> str = {{"lu", "him"}, {"leye", "her"}, {"zels", "them"}, {"zeles", "them"}, {"mi", "me"}, {"ti", "you"}, {"nos", "us"}, {"vos", "you"}, {"vs", "you"}, {"v'", "you"}, {"nozôtes", "us"}, {"vozôtes", "you"}, {"nos-ôtes", "us"}, {"vos-ôtes", "you"}};
                auto it = str.find(x);
                if (it != str.end()) {
                    std::string e = it->second;
                    if (out.empty()) e = x == "lu" ? "he" : x == "leye" ? "she" : x == "zels" ? "they" : e;
                    put(e); ++i; continue;
                }
            }
            if (in(x, {"nén", "nin"})) { put(verbDone && negClause ? "" : "not"); ++i; continue; }
            if (in(x, {"n'", "ni"})) { put(at(i + 1) == "nén" ? "" : "nor"); ++i; continue; }
            if (in(x, {"pont", "nole", "nou", "nouk"}) && i + 1 < t.size() && at(i) != "nouk") { put(negClause ? "any" : "no"); ++i; if (in(at(i), {"di", "d'"})) ++i; i = nounPhrase(i); continue; }
            if (in(x, {"di", "d'"})) {
                if (i > 0 && in(at(i - 1), {"nén", "pus", "pont", "waire"}) && verbDone) put(negClause && at(i - 1) != "pus" ? "any" : "");
                else if (lastNoun || (!out.empty() && !verbDone)) put("of");
                else put(verbDone && !lastPrep ? "of" : "from");
                ++i; lastPrep = true; npPlural = false;
                if (!gFunc.count(at(i)) && subjPerson(at(i)) < 0 && !gWaPhrase.count(at(i))) i = nounPhrase(i);
                continue;
            }
            if (in(x, {"dispu", "dispoy"}) && (in(at(i + 1), {"deus", "troes", "cwate", "cénk", "shijh", "set", "ût", "hût", "dijh", "lontins", "bråmint"}))) { put("for"); lastPrep = true; ++i; if (at(i) == "lontins") { put("a long time"); ++i; } continue; }
            // everything else: small words, then a noun phrase without a determiner
            {
                auto w = gWaWord.equal_range(x);
                if (w.first != w.second) {
                    auto best = w.first;
                    const std::string& pos = best->second.second;
                    if (pos == "n" || pos == "a" || pos == "name") { i = nounPhrase(i); continue; }
                    put(best->second.first); if (pos == "pron") haveNP = true; if (pos == "prep") lastPrep = true; if (pos == "conj") reset();
                    ++i; continue;
                }
                auto f = gFunc.find(x);
                if (f != gFunc.end()) { put(f->second.first); if (f->second.second == "prep") lastPrep = true; ++i; continue; }
            }
            i = nounPhrase(i);
        }
        if (!tail.empty()) { put(tail); tail.clear(); }
    }

    // number, adjectives, noun; stops at the first noun
    size_t nounPhrase(size_t i) {
        static const std::map<std::string, std::string> num = {{"deus", "two"}, {"troes", "three"}, {"cwate", "four"}, {"cénk", "five"}, {"cinc", "five"}, {"shijh", "six"}, {"shîj", "six"}, {"set", "seven"}, {"ût", "eight"}, {"hût", "eight"}, {"noûf", "nine"},
            {"dijh", "ten"}, {"onze", "eleven"}, {"doze", "twelve"}, {"traze", "thirteen"}, {"catoize", "fourteen"}, {"cwénze", "fifteen"}, {"saze", "sixteen"}, {"vint", "twenty"}, {"trinte", "thirty"}, {"cwarante", "forty"}, {"céncwante", "fifty"}, {"cincwante", "fifty"}, {"swessante", "sixty"}, {"septante", "seventy"}, {"cint", "a hundred"}, {"cints", "a hundred"}, {"meye", "a thousand"}};
        size_t start = i;
        for (size_t n = 3; n >= 2; --n) {                                    // a set noun phrase after an article: ås Hôtès Duves
            if (i + n > t.size()) continue;
            std::string key = at(i);
            for (size_t j = 1; j < n; ++j) key += " " + at(i + j);
            auto it = gWaPhrase.find(key);
            if (it != gWaPhrase.end() && it->second.second[0] == 'n') { put(it->second.first, true); haveNP = true; return i + n; }
        }
        for (; i < t.size(); ++i) {
            const std::string& x = t[i].w;
            if (std::isdigit((unsigned char)x[0])) { put(x, true); npPlural = x != "1"; haveNP = true; continue; }
            if (num.count(x) && !(x == "vint" && i > 0 && in(at(i - 1), {"li", "l'", "do", "å", "on"}) && (i + 1 >= t.size() || gFunc.count(at(i + 1)) || !isNounWord(at(i + 1))))) { put(num.at(x), true); npPlural = true; haveNP = true; continue; }
            if (i > start) {
                if (gFunc.count(x) && !gWaWord.count(x)) break;
                std::string key = x + (i + 1 < t.size() ? " " + at(i + 1) : "");
                if (gWaPhrase.count(key) || gWaPhrase.count(x) || clitic(x)) break;
            }
            bool nextIsNoun = i + 1 < t.size() && !gFunc.count(at(i + 1)) && !clitic(at(i + 1)) && !gWaPhrase.count(at(i + 1))
                && !(isNounWord(endsWith(x, "s") ? x.substr(0, x.size() - 1) : x) && !verbDone && hasFinite(at(i + 1)) && !isNounWord(at(i + 1)));
            // a verb where a noun would be: infinitive, participle or finite form on its own
            auto forms = verbForms(x);
            auto ww = gWaWord.equal_range(x);
            bool picked = ww.first != ww.second;
            bool exactNoun = picked || isNounWord(x) || (endsWith(x, "s") && isNounWord(x.substr(0, x.size() - 1)));
            if (!forms.empty() && !exactNoun) {
                Opts oa; oa.from = L_WA; oa.to = L_EN; oa.fuzzy = false; oa.all = false;
                bool adj = false;
                for (auto& h : lookup(x, oa)) if (h.score >= 95 && h.r->pos != "v" && h.r->en.rfind("to ", 0) != 0 && h.r->pos != "phrase") adj = true;
                if (!adj) {
                    std::string l; int tn = -1;
                    for (auto& a : forms) if (a.tense == T_PP || a.tense == T_INF || a.tense == T_GER) { l = a.lemma; tn = a.tense; break; }
                    if (tn == T_INF && !lastPrep && lastNoun && hasPP(x)) tn = T_PP;           // on tchén loyî: a tied dog
                    if (i > start || start == 0 || t.size()) {
                        if (tn == T_INF && (lastPrep || out.empty() || verbDone)) { bool to = verbDone && !lastPrep; put((to ? "to " : "") + verbEn(l)); verbDone = true; return i + 1; }
                        if (tn == T_PP || tn == T_INF) { put(enPPart(verbEn(l))); if (nextIsNoun && i == start) continue; return i + 1; }
                        if (tn == T_GER) { put(enIng(verbEn(l))); return i + 1; }
                        if ((haveNP || relative) && !verbDone) return i;                         // the main loop reads it as the verb
                        VForm a = forms.front();
                        if (!verbDone && i > start) return i;
                        put(conjEn(verbEn(a.lemma), a.person == 5 ? 5 : 2, isFinite(a) && a.tense <= T_COND ? a.tense : T_PRES, false)); verbDone = true;
                        return i + 1;
                    }
                }
            }
            if (x == "feye" && i > 0 && in(at(i - 1), {"mi", "m'", "ti", "t'", "si", "s'", "nosse", "vosse", "leu"}) && !(i + 1 < t.size() && in(at(i + 1), {"ki", "k'"}))) { put("daughter", true); haveNP = true; npPlural = false; return i + 1; }
            Gloss g = glossWord(x, t[i].raw, nextIsNoun && i + 1 < t.size() ? "a" : "n");
            if (g.pos == "a" || g.pos == "adv" || g.pos == "prep" || g.pos == "conj" || g.pos == "v") {
                put(g.en, false);
                if (g.pos == "prep") lastPrep = true;
                if (g.pos != "a" && g.pos != "adv") return i + 1;
                if (!nextIsNoun) {
                    if (in(x, {"vî", "viye"}) && i > 0 && in(at(i - 1), {"li", "l'", "on", "les", "del", "do", "å", "al", "ene"})) { put(x == "viye" ? "woman" : npPlural ? "people" : "man", true); haveNP = true; }
                    return i + 1;
                }
                Gloss n = glossWord(at(i + 1), t[i + 1].raw, "n");
                if (verbDone && n.pos != "n" && n.pos != "a" && n.pos != "name") return i + 1;
                if (!haveNP && verbForms(at(i + 1)).empty() == false && !isNounWord(at(i + 1)) && !gWaWord.count(at(i + 1))) return i + 1;
                continue;
            }
            bool pl = npPlural || (g.plural && g.pos == "n");
            std::string en = g.en;
            if (g.pos == "n" && pl && en[0] != '[') en = endsWith(en, "(?)") ? enPlural(en.substr(0, en.size() - 3)) + "(?)" : enPlural(en);
            npPlural = pl && g.pos != "name";
            put(en, true); haveNP = true;
            if (!tail.empty() && !in(at(i + 1), {"di", "d'", "do", "del", "des", "da", "då"})) { put(tail); tail.clear(); }
            return i + 1;
        }
        return i == start ? i + 1 : i;
    }
};

// words of one segment, with the forms of running speech put back in order
static std::vector<WTok> waWords(const std::string& seg, bool& question) {
    std::string s = seg;
    for (size_t p; (p = s.find("’")) != std::string::npos;) s.replace(p, std::string("’").size(), "'");
    if (gFromFeller) for (const char* h : {"os-", "ès-", "es-", "Os-", "on-", "On-", "one-", "ins-", "nn-"})        // Nos-avans, lès-èfants: the hyphen only marks the liaison
        for (size_t p = 0; (p = s.find(h, p)) != std::string::npos; ++p) { size_t e = p + std::strlen(h); if (e < s.size() && startsVowel(s.substr(e))) s[e - 1] = ' '; }
    if (gFromFeller) {                                                                                        // v'nu, r'waîtî: one word
        std::string n;
        for (auto& x : split(s, " ")) { std::string r = x.find('\'') != std::string::npos && x.back() != '\'' ? fellerToRif(lower(x)) : ""; n += (n.empty() ? "" : " ") + (r.empty() ? x : r); }
        s = n;
    }
    std::vector<WTok> t;
    std::string cur;
    auto flush = [&]() { if (!cur.empty()) t.push_back({lower(cur), cur}); cur.clear(); };
    for (char c : s) { if (c == ' ' || c == '\t') flush(); else { cur += c; if (c == '\'') flush(); } }
    flush();
    for (size_t k = 0; k + 1 < t.size(); ++k) if (t[k].w == "inn'" && t[k + 1].w == "mis") { t[k] = {"inmis", "inmis"}; t.erase(t.begin() + k + 1); }
    static const std::map<std::string, std::vector<std::string>> split1 = {
        {"djel", {"dji", "l'"}}, {"nel", {"n'", "l'"}}, {"mel", {"@m'", "l'"}}, {"tel", {"@t'", "l'"}}, {"kel", {"k'", "l'"}}, {"sel", {"s'", "l'"}}, {"vel", {"vs", "l'"}}, {"djelzès", {"dji", "les"}}, {"nelzès", {"n'", "les"}}, {"djè", {"dji"}}, {"djenn'", {"dji", "nd"}},
        {"kiel", {"k'", "l'"}}, {"djelz", {"dji", "les"}}, {"nelz", {"n'", "les"}}, {"melz", {"@m'", "les"}}, {"kelz", {"k'", "les"}}, {"kelzî", {"k'", "elzî"}}, {"cwè-ç'", {"cwè", "ç'"}}, {"va-rz", {"va"}},
        {"çki", {"ç'", "ki"}}, {"çk'", {"ç'", "k'"}}, {"djels", {"dji", "les"}}, {"nels", {"n'", "les"}}};
    static const std::map<std::string, std::string> same = {{"è", "e"}, {"èn", "ene"}, {"inn'", "ene"}, {"ne", "ene"}, {"'ne", "ene"}, {"ciste", "cisse"}, {"cist'", "cisse"}, {"po-z", "po"}, {"on-z", "on"}, {"et-z", "et"}, {"e-z", "e"}, {"è-z", "e"}, {"a-z", "a"},
        {"eyet-z", "et"}, {"e-st", "est"}, {"di-st", "dit"}, {"v'", "vos"}, {"ls", "les"}, {"ns", "nos"}, {"lzi", "lzî"}, {"elzi", "elzî"}, {"ds", "des"}, {"tt", "tot"}, {"p'", "po"}, {"voste", "vosse"}, {"ttafwait", "totafwait"}, {"eyu", "ewou"}, {"lès", "les"}, {"dj'", "dji"}, {"pol", "pol"}, {"in", "in"}, {"ene", "ene"}, {"nin", "nén"}, {"dit-st", "dit"}, {"sont-st", "sont"}, {"dins-n", "dins"}, {"end", "nd"}, {"ndè", "nd"}, {"nn'", "nd"}, {"inte", "inte"}};
    std::vector<WTok> o;
    std::vector<bool> inv;                                                  // the token carried -t / -st: an inverted pronoun follows
    for (auto& x : t) {
        std::string w = x.w; bool iv = false;
        auto sp = split1.find(w);
        if (sp != split1.end()) { for (auto& y : sp->second) { o.push_back({y, y}); inv.push_back(false); } continue; }
        auto sm = same.find(w);
        if (sm != same.end()) { iv = w == "di-st"; w = sm->second; }
        else for (const char* suf : {"-st", "-t", "-z"}) if (endsWith(w, suf) && w.size() > std::strlen(suf)) { w = w.substr(0, w.size() - std::strlen(suf)); iv = std::string(suf) != "-z"; break; }
        for (const char* suf : {"-dj'", "-dju", "-dji", "-v'", "-vos", "-i", "-ele", "-elle", "-tu", "-m'", "-mu", "-lu", "-nos", "-el", "-les", "-lyi", "-me"})
            if (endsWith(w, suf) && w.size() > std::strlen(suf) + 1 && hasFinite(w.substr(0, w.size() - std::strlen(suf)))) {
                std::string pr = std::string(suf).substr(1);
                w = w.substr(0, w.size() - std::strlen(suf));
                static const std::map<std::string, std::string> f = {{"dj'", "dji"}, {"dju", "dji"}, {"v'", "vos"}, {"tu", "ti"}, {"m'", "mi"}, {"mu", "mi"}, {"me", "mi"}, {"lu", "el"}};
                o.push_back({w, w}); inv.push_back(true);
                std::string q = f.count(pr) ? f.at(pr) : pr;
                o.push_back({q, q}); inv.push_back(false);
                w.clear(); break;
            }
        if (gFromFeller && !w.empty() && !gFunc.count(w) && !gWaWord.count(w) && !gWaPhrase.count(w) && !gIrrForms.count(w)) {
            std::string r = fellerToRif(w);
            if (r.empty() && endsWith(w, "s")) { r = fellerToRif(w.substr(0, w.size() - 1)); if (!r.empty()) r += "s"; }
            if (!r.empty()) w = r;
        }
        if (w.empty() || w == "'") continue;
        if (!o.empty() && x.raw.size() > 1 && (std::isupper((unsigned char)x.raw[0]) || ((unsigned char)x.raw[0] == 0xC3 && (unsigned char)x.raw[1] < 0xA0)) && w != "dji") { o.push_back({w, "^" + x.raw}); inv.push_back(iv); continue; }
        if (x.w == "è" && !o.empty() && WaEn::in(o.back().w, {"s'", "m'", "t'", "vs", "nos", "si"})) continue;      // s' è sovni: s' end
        if (w == "dji" && x.w == "dj'") x.raw = "dji";
        if (x.w == "è") o.push_back({w, "è"}); else if (w != x.w) o.push_back({w, std::isupper((unsigned char)x.raw[0]) ? x.raw : w}); else o.push_back({w, x.raw});
        inv.push_back(iv);
    }
    for (size_t k = 1; k + 1 < o.size(); ++k) {
        static const std::set<std::string> who = {"dji", "ti", "i", "il", "ele", "elle", "on", "nos", "vos", "vs", "n'", "ni"};
        if (!who.count(o[k - 1].w)) continue;
        bool have = WaEn::in(o[k + 1].w, {"a", "a-st", "aveut", "ont", "avént", "åreut", "årè"});
        if (o[k].w == "li" && have) { o[k].w = "lyi"; continue; }
        bool verb = hasFinite(o[k + 1].w) && !WaEn::smallWord(o[k + 1].w);
        if (o[k].w == "li" && verb && !(isNounWord(o[k + 1].w) && !gIrrForms.count(o[k + 1].w) && o[k - 1].w != "dji" && o[k - 1].w != "n'")) o[k].w = "lyi";          // dji li dmande: to him
        else if (o[k].w == "e" && o[k].raw == "è" && verb) o[k].w = "nd";                                                  // dji n' è vou pus: of it
    }
    // told in the passé simple: derit i li ptit prince, responda-t ele li fleur -> said the little prince
    for (size_t k = 0; k + 1 < o.size(); ++k) {
        if (!WaEn::in(o[k + 1].w, {"i", "il", "ele", "elle", "dju"})) continue;
        bool past = false;
        for (auto& a : verbForms(o[k].w)) if (a.tense == T_PAST && (WaEn::says(a.lemma) || a.lemma == "pinser" || a.lemma == "sondjî")) past = true;
        if (past) inv[k] = true;
        if (past && WaEn::in(o[k].w, {"fijha", "fjha"})) o[k].w = "derit";                                                  // "Oh!" fijha-t i: he said
        if (o[k + 1].w == "dju") o[k + 1].w = "dji";
    }
    // a-t i dit -> i a dit; sait i -> i sait
    for (size_t k = 0; k + 1 < o.size(); ++k) {
        static const std::set<std::string> pr = {"i", "il", "ele", "elle", "on", "dji", "vos", "ti", "nos", "ç'"};
        if (!pr.count(o[k + 1].w) || !hasFinite(o[k].w) || gWaPhrase.count(o[k].w)) continue;
        bool sure = inv[k];
        if (!sure && !question && WaEn::in(o[k].w, {"a", "aveut", "ont", "avént", "åreut"}) && k + 2 < o.size() && hasPP(o[k + 2].w) && !WaEn::in(o[k + 1].w, {"on", "ç'", "nos", "vos"})) sure = true;
        if (o[k + 1].w == "on" && !sure) continue;
        size_t n = k + 2; while (n < o.size() && WaEn::clitic(o[n].w)) ++n;
        bool finiteAfter = n < o.size() && hasFinite(o[n].w);
        if (!sure && (finiteAfter || !question)) continue;
        if (!sure && k > 0 && WaEn::in(o[k].w, {"est"}) && o[k + 1].w == "ç'") continue;
        if (o[k + 1].w == "ç'" && o[k].w == "est") continue;
        size_t s = k; while (s > 0 && WaEn::clitic(o[s - 1].w) ) --s;
        bool hasSubj = s > 0 && !(WaEn::in(o[k + 1].w, {"dji", "ti", "vos", "nos"}) && WaEn::subjPerson(o[s - 1].w) < 0) && (WaEn::subjPerson(o[s - 1].w) >= 0 || (!gFunc.count(o[s - 1].w) && !gWaPhrase.count(o[s - 1].w) && !WaEn::in(o[s - 1].w, {"adon", "et", "la"})));
        WTok p = o[k + 1];
        o.erase(o.begin() + k + 1); inv.erase(inv.begin() + k + 1);
        if (question) { o.insert(o.begin() + s, {"?", "?"}); inv.insert(inv.begin() + s, false); ++k; ++s; }
        if (!hasSubj) { if (sure && !question) p.raw = "~"; o.insert(o.begin() + s, p); inv.insert(inv.begin() + s, false); }
    }
    return o;
}

static W2E walloonSentence(const std::string& line, bool feller) {
    gFromFeller = feller;
    struct Seg { std::string text, before; char end; };
    std::vector<Seg> segs;
    std::u32string u = toU32(line), cur, sep;
    std::string trail;
    static const std::u32string marks = U",;:.!?…«»“”\"()—–";
    auto flush = [&](char end) { if (cur.find_first_not_of(U" ") != std::u32string::npos) { segs.push_back({trim(toU8(cur)), toU8(sep), end}); sep.clear(); } cur.clear(); };
    for (size_t i = 0; i < u.size(); ++i) {
        if (u[i] == U'.' && i > 0 && u[i - 1] >= U'A' && u[i - 1] <= U'Z' && (i == 1 || u[i - 2] == U' ') && i + 1 < u.size()) { cur += u[i]; continue; }
        if (marks.find(u[i]) != std::u32string::npos) { flush(u[i] < 128 ? (char)u[i] : ' '); sep += u[i]; if (i + 1 < u.size() && u[i + 1] == U' ') { sep += U' '; ++i; } }
        else cur += u[i];
    }
    flush(' ');
    W2E res;
    std::string s;
    bool cap = true, any = false;
    auto tidySep = [](std::string x) {
        for (auto& p : {std::pair<const char*, const char*>{"« ", "\""}, {"«", "\""}, {" »", "\""}, {"»", "\""}, {"“", "\""}, {"”", "\""}})
            for (size_t q; (q = x.find(p.first)) != std::string::npos;) x.replace(q, std::strlen(p.first), p.second);
        return x;
    };
    for (size_t k = 0; k < segs.size(); ++k) {
        // the mark that closes this sentence decides whether it is a question
        bool q = false;
        for (size_t j = k; j < segs.size(); ++j) { if (segs[j].end == '?') { q = true; break; } if (segs[j].end == '.' || segs[j].end == '!') break; }
        if (k + 1 == segs.size() && sep.find(U'?') != std::u32string::npos) q = true;
        WaEn e;
        e.question = q;
        std::vector<WTok> w = waWords(segs[k].text, q);
        for (size_t j = 0; j < w.size(); ++j) if (w[j].w == "?") { w.erase(w.begin() + j); e.qmark = true; --j; }
        e.t = w;
        e.run();
        std::string x = WaEn::join(e.out);
        std::string b = tidySep(segs[k].before);
        if (b.find('.') != std::string::npos || b.find('!') != std::string::npos || b.find('?') != std::string::npos) cap = true;
        if (!any && b.empty() == false && b[0] == ' ') b = b.substr(1);
        while (!s.empty() && s.back() == ' ' && (b.empty() || std::strchr(",;:.!?", b[0]))) s.pop_back();
        if (!s.empty() && !b.empty() && ((unsigned char)b[0] >= 0x80 || b[0] == '"' || b[0] == '(') && s.back() != ' ' ) s += (unsigned char)b[0] >= 0x80 && b.compare(0, 3, "…") == 0 ? "" : " ";
        s += b;
        if (!s.empty() && s.back() != ' ' && s.back() != '"' && s.back() != '(' && !x.empty()) s += " ";
        if (!cap && !x.empty() && !segs[k].text.empty() && b.find('"') != std::string::npos) { std::u32string f = toU32(segs[k].text); if ((f[0] >= U'A' && f[0] <= U'Z') || (f[0] >= 0xC0 && f[0] <= 0xDE)) cap = true; }
        if (cap && !x.empty()) { x[0] = (char)std::toupper((unsigned char)x[0]); if (x[0] == '[') {} cap = false; }
        s += x; any = true;
        if (k + 1 == segs.size() && toU8(sep).empty()) { s += e.exclaim ? "!" : e.question && e.out.size() ? "?" : "."; }
    }
    if (!s.empty() && s.back() == '!' && sep.find(U'!') != std::u32string::npos) s.pop_back();
    std::string tail = tidySep(toU8(sep));
    while (!tail.empty() && tail.back() == ' ') tail.pop_back();
    if (!tail.empty()) { while (!s.empty() && s.back() == ' ') s.pop_back(); s += tail; }
    res.text = s;
    return res;
}
