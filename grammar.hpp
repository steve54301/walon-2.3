// grammar.hpp — Walloon (rifondou) morphology and simple sentence translation for walon.
// Included by walon.cpp after the dictionary code. Data: grammar.tsv (compiled in as kGrammarData).
//
// What it does
//   * conjugates verbs: irregular tables from grammar.tsv; regular classes -er, -î, -i, -e generated
//   * analyses Walloon verb forms back to the dictionary infinitive (+ tense, person)
//   * English -> Walloon for simple clauses: subject pronoun, auxiliaries (will, did, do, have, be -ing,
//     can, want, going to), negation, object pronouns, articles/possessives/demonstratives with
//     contraction (å, al, ås, do, del, des), adjectives before the noun, feminine agreement, prepositions,
//     yes/no and wh-questions, verb idioms (be hungry -> awè fwin)
//   * Walloon -> English: splits elisions (dj', t', l', n'...), recognises pronouns, clitics, negation
//     (n' ... nén), conjugated verbs, passé composé (awè + participle), aler + infinitive, idioms
//   * reference forms from Lorint Hendschel's grammar Li Croejhete Walone (croejhete.walon.org): imperfect and
//     conditional plurals -ins/-int, -î verbs in -îve, "mete" model (dji met), netyî model (dji neteye),
//     present subjunctive (ki nos tchantanxhe) and passé simple tables, object pronouns (djel voe,
//     dji m' voe, i nel voet nén, i mel dene, dji lî dene, nos lzî dnans), stressed pronouns after a
//     preposition (avou lu, po leye, a zels), c' est da mi, negation with rén / måy / pus / nolu and
//     nén d' + noun, questions with "ç' ki" (cwand ç' ki vos vnoz ?), i fåt ki + subjunctive
//   Limits: one clause at a time works best; relative clauses (who, which, that, whose, where) and "I know that ..."
//   are handled for simple sentences, one per sentence; no word-order changes beyond the above.

#pragma once

enum Tense { T_PRES = 0, T_IMPF = 1, T_FUT = 2, T_COND = 3, T_PP = 4, T_GER = 5, T_INF = 6, T_PAST = 7, T_SUBJ = 9 };

struct Verb {
    std::string lemma, en, cls;
    std::vector<std::string> f[4];   // pres, impf, fut, cond (6 persons each)
    std::string pp, ger;
    std::vector<std::string> subj, ps; // present subjunctive, passé simple (empty if unknown)
};

// Present subjunctive and passé simple, following the reference forms of the
// online Walloon grammar (croejhete.walon.org): ki dji tchante, ki nos tchantanxhe,
// ki vos tchantoxhe, k' i tchantèxhe; dji tchanta, nos tchantîs, i tchantît.
static void addSubjPs(Verb& v) {
    if (v.f[0].size() < 6) return;
    auto cut = [](const std::string& w, const std::string& e) { return w.size() > e.size() && w.compare(w.size() - e.size(), e.size(), e) == 0 ? w.substr(0, w.size() - e.size()) : std::string(); };
    std::string p1 = v.f[0][3], p2 = v.f[0][4], p3 = v.f[0][5];
    std::string st = cut(p1, "ans");
    if (st.empty()) return;
    std::string s2 = cut(p2, "ez"); if (s2.empty()) s2 = cut(p2, "îz"); if (s2.empty()) s2 = cut(p2, "oz");
    std::string s3 = cut(p3, "èt");
    if (s2.empty() || s3.empty()) return;
    bool iStem = !st.empty() && st.back() == 'i';                   // net-ians: singular stays net-eye
    if (iStem) v.subj = {v.f[0][0], v.f[0][1], v.f[0][2]};
    else v.subj = {st + "e", st + "es", st + "e"};
    v.subj.push_back(st + "anxhe"); v.subj.push_back(s2 + "oxhe"); v.subj.push_back(s3 + "èxhe");
    std::string ps = st;
    if (!ps.empty() && ps.back() == 'y') ps.back() = 'i';          // netyî -> ele netia
    v.ps = {ps + "a", ps + "as", ps + "a", st + "îs", st + "îz", st + "ît"};
}

struct VForm { std::string lemma; int tense; int person; };   // person 0..5, -1 = any

static std::map<std::string, Verb> gIrr;                       // irregular verbs by lemma
static std::multimap<std::string, VForm> gIrrForms;            // form -> analyses
static std::map<std::string, std::pair<std::string, std::string>> gFunc;   // wa -> (en, role) (first wins)
static std::multimap<std::string, std::pair<std::string, std::string>> gFuncAll;
static std::map<std::string, std::string> gEnFunc;             // en -> wa
static std::map<std::string, std::string> gEnPhrase;           // ENPHRASE: a whole short sentence, lower case, no punctuation -> wa
static std::vector<std::pair<std::string, std::string>> gIdioms;  // wa phrase (lemma + words) -> en
static std::map<std::string, std::string> gEnPast, gEnPP, gEnBaseOf;   // base->past, base->pp, past/pp->base
static std::set<std::string> gWaVerbs;                         // dictionary words glossed "to ..."
static std::map<std::string, std::string> gWaVerbEn;           // wa infinitive -> English base
// gEnVerb, gNames, gEnWord (learned from the parallel text) are declared in walon.cpp

#ifndef WALON_NO_EMBED
#include "grammar_data.inc"   // static const unsigned char kGrammarData[]; static const size_t kGrammarDataLen;
#endif

// ───────────── Namur (Feller) sentence output ─────────────
// Sentences are built in rifondou. In Namur mode each verb form and noun carries a mark
// "\x01<n>\x02" naming its Namur form in gNamurOut; namurSentence() puts it in place.
struct NamurVerb { std::string inf, pp; std::vector<std::string> f[4], subj; };
static std::map<std::string, NamurVerb> gNamurVerbs;           // NVERB: irregular Namur verbs by rifondou lemma
static std::map<std::string, std::string> gNamurWords;         // NWORD: rifondou function word -> Namur
static bool gNamurMode = false;
static std::vector<std::string> gNamurOut;

static std::string namurMark(const std::string& rif, const std::string& nam) {
    if (!gNamurMode || rif.empty() || rif[0] == '[' || nam.empty()) return rif;
    gNamurOut.push_back(nam);
    return rif + "\x01" + std::to_string(gNamurOut.size() - 1) + "\x02";
}
static std::string unmark(const std::string& s) { return s.substr(0, s.find('\x01')); }

static std::vector<std::string> csv6(const std::string& s) {
    auto v = split(s, ",");
    for (auto& x : v) x = trim(x);
    return v;
}

static void loadGrammar(std::istream& in) {
    std::string line;
    while (std::getline(in, line)) {
        if (!line.empty() && line.back() == '\r') line.pop_back();
        if (line.empty() || line[0] == '#') continue;
        auto f = split(line, "\t");
        if (f[0] == "VERB" && f.size() >= 10) {
            Verb v;
            v.lemma = f[1]; v.en = f[2]; v.cls = f[3];
            for (int t = 0; t < 4; ++t) v.f[t] = csv6(f[4 + t]);
            v.pp = f[8]; v.ger = f[9];
            if (f.size() > 10 && !f[10].empty()) v.subj = csv6(f[10]);
            if (f.size() > 11 && !f[11].empty()) v.ps = csv6(f[11]);
            for (int p = 0; p < (int)v.subj.size(); ++p) gIrrForms.insert({v.subj[p], {v.lemma, T_SUBJ, p}});
            for (int p = 0; p < (int)v.ps.size(); ++p) gIrrForms.insert({v.ps[p], {v.lemma, T_PAST, p}});
            for (int t = 0; t < 4; ++t)
                for (int p = 0; p < (int)v.f[t].size(); ++p) {
                    auto alts = split(v.f[t][p], "|");
                    for (auto& a : alts) gIrrForms.insert({a, {v.lemma, t, p}});
                    v.f[t][p] = alts[0];       // the first spelling is used when generating
                }
            for (auto& ppf : split(v.pp, "|")) gIrrForms.insert({ppf, {v.lemma, T_PP, -1}});
            v.pp = split(v.pp, "|")[0];
            gIrrForms.insert({v.ger, {v.lemma, T_GER, -1}});
            gIrrForms.insert({v.lemma, {v.lemma, T_INF, -1}});
            gIrr[v.lemma] = v;
        } else if (f[0] == "FUNC" && f.size() >= 4) {
            gFunc.insert({f[1], {f[2], f[3]}});
            gFuncAll.insert({f[1], {f[2], f[3]}});
        } else if (f[0] == "ENFUNC" && f.size() >= 3) {
            gEnFunc[f[1]] = f[2];
        } else if (f[0] == "ENPHRASE" && f.size() >= 3) {
            gEnPhrase[f[1]] = f[2];
        } else if (f[0] == "IDIOM" && f.size() >= 3) {
            gIdioms.push_back({f[1], f[2]});
        } else if (f[0] == "ENVERB" && f.size() >= 3) {
            gEnVerb[f[1]] = f[2];
        } else if (f[0] == "ENWORD" && f.size() >= 4) {
            gEnWord[f[1]] = {f[2], f[3]};
        } else if (f[0] == "ENPICK" && f.size() >= 5) {
            gPick[f[1] + ":" + f[2]] = {f[3], f[4]};
            static const std::set<std::string> twoSenses = {"feye", "veye", "må", "måjhon", "tere", "bwès", "tchamp", "part", "may"};
            if (f[1] == "n" && !twoSenses.count(f[3])) gWaPick.emplace(f[3], f[2]);
        } else if (f[0] == "WAWORD" && f.size() >= 4) {
            gWaWord.insert({f[1], {f[2], f[3]}});
        } else if (f[0] == "WAPHRASE" && f.size() >= 4) {
            gWaPhrase[f[1]] = {f[2], f[3]};
        } else if (f[0] == "WAVERB" && f.size() >= 3) {
            gWaVerbPick[f[1]] = f[2];
        } else if (f[0] == "WAREFL" && f.size() >= 3) {
            gReflEn[f[1]] = f[2];
        } else if (f[0] == "WAFORM" && f.size() >= 5) {
            gIrrForms.insert({f[1], {f[2], f[3] == "pres" ? T_PRES : f[3] == "impf" ? T_IMPF : f[3] == "fut" ? T_FUT : f[3] == "cond" ? T_COND : f[3] == "pp" ? T_PP : f[3] == "ger" ? T_GER : f[3] == "past" ? T_PAST : f[3] == "subj" ? T_SUBJ : T_INF, std::atoi(f[4].c_str())}});
        } else if (f[0] == "WAFEM" && f.size() >= 3) {
            gWaFem[f[1]] = f[2];
        } else if (f[0] == "NVERB" && f.size() >= 9) {
            NamurVerb v;
            v.inf = f[2]; v.pp = f[3];
            for (int t = 0; t < 4; ++t) v.f[t] = csv6(f[4 + t]);
            v.subj = csv6(f[8]);
            gNamurVerbs[f[1]] = v;
        } else if (f[0] == "NWORD" && f.size() >= 3) {
            gNamurWords[f[1]] = f[2];
        } else if (f[0] == "NAME" && f.size() >= 3) {
            gNames[f[1]] = f[2];
        } else if (f[0] == "ENIRR" && f.size() >= 4) {
            if (!gEnPast.count(f[3])) gEnPast[f[3]] = f[1];
            if (!gEnPP.count(f[3])) gEnPP[f[3]] = f[2];
            gEnBaseOf[f[1]] = f[3];
            gEnBaseOf[f[2]] = f[3];
        }
    }
    // verbs known to the dictionary
    for (auto& r : gRows) {
        if (r.flag) continue;
        for (auto& t : split(r.en, "; ")) {
            if (t.rfind("to ", 0) != 0) continue;
            std::string base = t.substr(3);
            static const std::set<std::string> notVerb = {"which", "whom", "the", "me", "him", "her", "us", "them", "you", "a", "an", "this", "that", "my", "your", "his", "our", "their", "it", "and", "or", "at"};
            if (r.pos != "v" && notVerb.count(split(base, " ")[0])) break;
            size_t par = base.find(" (");
            if (par != std::string::npos) base = base.substr(0, par);
            if (r.wa.find(' ') == std::string::npos && r.wa.find('\'') == std::string::npos && toU32(r.wa).size() >= 3) {
                gWaVerbs.insert(lower(r.wa));
                if (!gWaVerbEn.count(lower(r.wa))) gWaVerbEn[lower(r.wa)] = base;
            }
            break;
        }
    }
    // a hand-picked English verb also reads back: låver -> wash (unless the dictionary already gives an English verb)
    for (auto& kv : gEnVerb)
        if (kv.first.find(' ') == std::string::npos && kv.second.find(' ') == std::string::npos && !gWaVerbEn.count(kv.second)) { gWaVerbEn[kv.second] = kv.first; gWaVerbs.insert(kv.second); }
    for (auto& kv : gIrr) gWaVerbs.insert(kv.first);
    for (auto& kv : gWaVerbPick) if (kv.first.find(' ') == std::string::npos) gWaVerbs.insert(kv.first);
}

// ───────────── helpers ─────────────

static bool endsWith(const std::string& s, const std::string& suf) {
    return s.size() >= suf.size() && s.compare(s.size() - suf.size(), suf.size(), suf) == 0;
}

static bool startsVowel(const std::string& w) {
    if (w.empty()) return false;
    std::string f = fold(toU8(std::u32string(1, toU32(w)[0])));
    return !f.empty() && std::strchr("aeiouy", f[0]) != nullptr;
}

static bool isVowelCp(char32_t c) {
    char32_t b = baseCp(lowerCp(c));
    return b == 'a' || b == 'e' || b == 'i' || b == 'o' || b == 'u' || b == 'y';
}

// ───────────── conjugation ─────────────

static std::string verbClass(const std::string& inf) {
    if (gIrr.count(inf)) return "irr";
    if (endsWith(inf, "er")) return "er";
    if (endsWith(inf, "î")) return "î";
    if (endsWith(inf, "i")) return "i";
    if (endsWith(inf, "e")) return "e";
    return "";
}

static std::string futStem(const std::string& stem) {
    // tchant+rè; but a stem ending in consonant + r/l takes -erè (ovr-erè)
    std::u32string s = toU32(stem);
    if (s.size() >= 2 && (s.back() == 'r' || s.back() == 'l') && !isVowelCp(s[s.size() - 2])) return stem + "e";
    return stem;
}

static Verb conjugate(const std::string& inf) {
    auto it = gIrr.find(inf);
    if (it != gIrr.end()) return it->second;
    for (const char* base : {"prinde", "vini", "vni", "mete", "drovi"}) {
        std::string b = base;
        if (inf.size() > b.size() && inf.size() <= b.size() + 3 && endsWith(inf, b)) {
            auto bi = gIrr.find(b == "vni" ? "vini" : b);
            if (bi == gIrr.end()) continue;
            std::string pre = inf.substr(0, inf.size() - b.size());
            Verb v = bi->second;
            std::string strip = b == "vni" ? "" : "";
            auto px = [&](std::string f) { return pre + f; };
            v.lemma = inf; v.en = gWaVerbEn.count(inf) ? gWaVerbEn[inf] : "";
            for (int t = 0; t < 4; ++t) for (auto& f : v.f[t]) f = px(f);
            for (auto& f : v.subj) f = px(f);
            for (auto& f : v.ps) f = px(f);
            v.pp = px(v.pp); v.ger = px(v.ger);
            (void)strip;
            return v;
        }
    }
    Verb v;
    v.lemma = inf;
    v.cls = verbClass(inf);
    v.en = gWaVerbEn.count(inf) ? gWaVerbEn[inf] : "";
    auto mk = [](const std::string& st, std::initializer_list<const char*> e) {
        std::vector<std::string> o;
        for (auto x : e) o.push_back(st + x);
        return o;
    };
    if (v.cls == "er") {
        std::string s = inf.substr(0, inf.size() - 2), fs = futStem(s);
        v.f[0] = mk(s, {"e", "es", "e", "ans", "ez", "èt"});
        v.f[1] = mk(s, {"éve", "éves", "éve", "ins", "îz", "int"});
        v.f[2] = mk(fs, {"rè", "rès", "rè", "rans", "roz", "ront"});
        v.f[3] = mk(fs, {"reu", "reus", "reut", "rins", "rîz", "rint"});
        v.pp = s + "é"; v.ger = s + "ant";
    } else if (v.cls == "î") {
        std::string s = inf.substr(0, inf.size() - std::string("î").size()), fs = futStem(s);
        if (endsWith(s, "y") && s.size() > 1) {                    // netyî: dji neteye, nos netians, vos netyîz
            std::string b = s.substr(0, s.size() - 1);
            v.f[0] = {b + "eye", b + "eyes", b + "eye", b + "ians", s + "îz", b + "ièt"};
            v.f[2] = mk(b, {"eyerè", "eyerès", "eyerè", "eyerans", "eyeroz", "eyeront"});
            v.f[3] = mk(b, {"eyereu", "eyereus", "eyereut", "eyerins", "eyerîz", "eyerint"});
            v.f[1] = {b + "îve", b + "îves", b + "îve", b + "ins", b + "îz", b + "int"};
        } else {
            v.f[0] = mk(s, {"e", "es", "e", "ans", "îz", "èt"});
            v.f[1] = mk(s, {"îve", "îves", "îve", "ins", "îz", "int"});
            v.f[2] = mk(fs, {"rè", "rès", "rè", "rans", "roz", "ront"});
            v.f[3] = mk(fs, {"reu", "reus", "reut", "rins", "rîz", "rint"});
        }
        v.pp = s + "î"; v.ger = s + "ant";
    } else if (v.cls == "i") {
        std::string s = inf.substr(0, inf.size() - 1);
        v.f[0] = mk(s, {"i", "is", "it", "ixhans", "ixhoz", "ixhèt"});
        v.f[1] = mk(s, {"ixheu", "ixheus", "ixheut", "ixhins", "ixhîz", "ixhint"});
        v.f[2] = mk(s, {"irè", "irès", "irè", "irans", "iroz", "iront"});
        v.f[3] = mk(s, {"ireu", "ireus", "ireut", "irins", "irîz", "irint"});
        v.pp = s + "i"; v.ger = s + "ixhant";
    } else if (v.cls == "e") {
        std::string s = inf.substr(0, inf.size() - 1);          // vind-, met-, kinoxh-
        // reference model "mete": dji met, ti mets, i met (bare stem after a single t/d)
        bool bare = (endsWith(s, "d") || endsWith(s, "t")) && s.size() >= 2 && isVowelCp(toU32(s)[toU32(s).size() - 2]);
        bare = bare || endsWith(s, "nd") || endsWith(s, "rd") || endsWith(s, "nt");
        std::string sg = bare ? s : inf;                          // dji vind, dji met / dji kinoxhe
        v.f[0] = {sg, sg + "s", sg, s + "ans", s + "oz", s + "èt"};
        v.f[1] = mk(s, {"eu", "eus", "eut", "ins", "îz", "int"});
        v.f[2] = mk(s, {"rè", "rès", "rè", "rans", "roz", "ront"});
        v.f[3] = mk(s, {"reu", "reus", "reut", "rins", "rîz", "rint"});
        v.pp = s + "ou"; v.ger = s + "ant";
    }
    addSubjPs(v);
    return v;
}

static std::string toNamur(const std::string& rif) { return lower(toU8(fellerForms(rif, D_NAMUR).front())); }

// The Namur column of Ch. Denis's conjugation tables (pp. 531-544): tchantenut, tchanteûve,
// tchantin.n', tchanterè, tchantereûve, tchantanche. Irregular verbs: NVERB rows.
static NamurVerb namurConjugate(const std::string& lemma) {
    auto it = gNamurVerbs.find(lemma);
    if (it != gNamurVerbs.end()) return it->second;
    for (const char* base : {"prinde", "vini", "mete"}) {           // comprinde, rivni ...
        std::string b = base, tail = b == "vini" ? "vni" : b;
        if (lemma.size() <= tail.size() || lemma.size() > tail.size() + 4 || !endsWith(lemma, tail) || !gNamurVerbs.count(b)) continue;
        std::string pre = toNamur(lemma.substr(0, lemma.size() - tail.size()));
        NamurVerb v = gNamurVerbs[b];
        v.inf = pre + v.inf; v.pp = pre + v.pp;
        for (auto& t : v.f) for (auto& x : t) x = pre + x;
        for (auto& x : v.subj) x = pre + x;
        return v;
    }
    Verb r = conjugate(lemma);
    NamurVerb v;
    v.inf = toNamur(lemma);
    if (r.f[0].size() < 6) return v;
    auto mk = [](const std::string& st, std::initializer_list<const char*> e) {
        std::vector<std::string> o; for (auto x : e) o.push_back(st + x); return o; };
    auto cut = [](const std::string& w, const std::string& e) { return endsWith(w, e) ? w.substr(0, w.size() - e.size()) : w; };
    std::string st = toNamur(cut(r.f[0][3], "ans"));               // stem of "nos ...ans"
    std::string p3 = toNamur(cut(r.f[0][5], "èt")), fut;
    bool rovi = r.cls == "î" && endsWith(r.f[0][0], "eye");        // third group: dji rovîye, nos rovians
    if (rovi) {
        std::string b = cut(st, "i");
        v.f[0] = {b + "îye", b + "îyes", b + "îye", b + "ians", b + "yîz", b + "îyenut"};
        v.f[1] = {b + "ieûve", b + "ieûves", b + "ieûve", b + "yin.n'", b + "yîz", b + "yin.n'"};
        v.subj = {b + "îye", b + "îyes", b + "îye", b + "ianche", b + "ioche", b + "îyenuche"};
        fut = b + "îye"; v.pp = b + "yî";
    } else {
        for (int p = 0; p < 5; ++p) v.f[0].push_back(toNamur(r.f[0][p]));
        v.f[0].push_back(p3 + "enut");
        v.f[1] = mk(st, {"eûve", "eûves", "eûve", "in.n'", "îz", "in.n'"});
        v.subj = mk(st, {"e", "es", "e", "anche", r.cls == "î" ? "îche" : r.cls == "er" ? "éche" : "oche", "enuche"});
        std::string fs = toNamur(cut(r.f[2][0], "rè"));
        fut = r.cls == "irr" || r.cls == "i" ? fs : cut(st, "e") + "e";
        v.pp = r.cls == "e" ? st + "u" : toNamur(r.pp);
        if (r.cls == "irr" && endsWith(r.pp, "ou")) v.pp = toNamur(cut(r.pp, "ou")) + "u";
    }
    v.f[2] = mk(fut, {"rè", "rès", "rè", "rans", "roz", "ront"});
    v.f[3] = mk(fut, {"reûve", "reûves", "reûve", "rin.n'", "rîz", "rin.n'"});
    return v;
}

// a rifondou verb form, marked with its Namur form when Namur output is wanted
static std::string vform(const std::string& rif, const std::string& lemma, int tense, int person = 0) {
    if (!gNamurMode) return rif;
    NamurVerb n = namurConjugate(lemma);
    std::string f;
    if (tense == T_INF) f = n.inf;
    else if (tense == T_PP) f = n.pp;
    else if (tense == T_SUBJ) f = n.subj.size() == 6 ? n.subj[person] : "";
    else if (tense >= 0 && tense < 4 && n.f[tense].size() == 6) f = n.f[tense][person];
    return namurMark(rif, f);
}

// past participle used with esse (or as an adjective): agrees with the subject
static std::string ppAgree(const std::string& pp, bool fem, bool plural, bool namur) {
    std::string s = pp;
    if (fem) {
        if (endsWith(s, "é")) s = namur ? s + "ye" : s.substr(0, s.size() - std::string("é").size()) + "êye";
        else if (endsWith(s, "î")) s = namur ? s + "ye" : s.substr(0, s.size() - std::string("î").size()) + "eye";
        else if (endsWith(s, "ou") && !namur) s = s.substr(0, s.size() - 2) + "owe";
        else if (endsWith(s, "u")) s = s.substr(0, s.size() - 1) + (namur ? "ûwe" : "owe");
        else if (endsWith(s, "is")) s = s.substr(0, s.size() - 1) + (namur ? "je" : "jhe");
        else if (endsWith(s, "i")) s = namur ? s.substr(0, s.size() - 1) + "îye" : s.substr(0, s.size() - 1) + "eye";
        else if (!endsWith(s, "e")) s += "e";
    }
    if (plural && !endsWith(s, "s")) s += "s";
    return s;
}

// analyse a (lowercase) Walloon word as a verb form
static std::vector<VForm> analyseVerb(const std::string& w) {
    std::vector<VForm> out;
    auto r = gIrrForms.equal_range(w);
    for (auto it = r.first; it != r.second; ++it) out.push_back(it->second);
    if (!out.empty()) return out;
    if (gWaVerbs.count(w)) { out.push_back({w, T_INF, -1}); return out; }
    // regular classes: try every ending, longest first
    struct E { const char* end; const char* inf; int tense; int person; };
    static const E ends[] = {
        // -er
        {"anxhe", "er", 9, 3}, {"oxhe", "er", 9, 4}, {"èxhe", "er", 9, 5},
        {"rins", "er", 3, 3}, {"rint", "er", 3, 5},
        {"éves", "er", 1, 1}, {"éve", "er", 1, 0}, {"ins", "er", 1, 3}, {"int", "er", 1, 5}, {"éns", "er", 1, 3}, {"ént", "er", 1, 5},
        {"rans", "er", 2, 3}, {"ront", "er", 2, 5}, {"rès", "er", 2, 1}, {"roz", "er", 2, 4}, {"rè", "er", 2, 0},
        {"reus", "er", 3, 1}, {"reut", "er", 3, 2}, {"réns", "er", 3, 3}, {"rîz", "er", 3, 4}, {"rént", "er", 3, 5}, {"reu", "er", 3, 0},
        {"ans", "er", 0, 3}, {"ez", "er", 0, 4}, {"èt", "er", 0, 5}, {"nut", "er", 0, 5}, {"es", "er", 0, 1}, {"e", "er", 0, 0},
        {"îz", "er", 1, 4}, {"é", "er", 4, -1}, {"eye", "er", 4, -1}, {"ant", "er", 5, -1},
        // -î
        {"anxhe", "î", 9, 3}, {"oxhe", "î", 9, 4}, {"èxhe", "î", 9, 5},
        {"îves", "î", 1, 1}, {"îve", "î", 1, 0}, {"rins", "î", 3, 3}, {"rint", "î", 3, 5}, {"ins", "î", 1, 3}, {"int", "î", 1, 5},
        {"îz", "î", 0, 4}, {"ans", "î", 0, 3}, {"èt", "î", 0, 5}, {"es", "î", 0, 1}, {"e", "î", 0, 0},
        {"éve", "î", 1, 0}, {"éves", "î", 1, 1}, {"éns", "î", 1, 3}, {"ént", "î", 1, 5}, {"ive", "î", 1, 0},
        {"rè", "î", 2, 0}, {"rès", "î", 2, 1}, {"rans", "î", 2, 3}, {"roz", "î", 2, 4}, {"ront", "î", 2, 5},
        {"reu", "î", 3, 0}, {"reut", "î", 3, 2}, {"ant", "î", 5, -1}, {"îye", "î", 4, -1},
        {"erè", "î", 2, 0}, {"erans", "î", 2, 3},
        // -i (fini)
        {"ixhanxhe", "i", 9, 3}, {"ixhoxhe", "i", 9, 4}, {"ixhèxhe", "i", 9, 5},
        {"ixhins", "i", 1, 3}, {"ixhint", "i", 1, 5}, {"irins", "i", 3, 3}, {"irint", "i", 3, 5},
        {"ixhans", "i", 0, 3}, {"ixhoz", "i", 0, 4}, {"ixhèt", "i", 0, 5}, {"ixhnut", "i", 0, 5}, {"is", "i", 0, 1}, {"it", "i", 0, 2},
        {"ixheu", "i", 1, 0}, {"ixheus", "i", 1, 1}, {"ixheut", "i", 1, 2}, {"ixhéns", "i", 1, 3}, {"ixhîz", "i", 1, 4}, {"ixhént", "i", 1, 5},
        {"irè", "i", 2, 0}, {"irès", "i", 2, 1}, {"irans", "i", 2, 3}, {"iroz", "i", 2, 4}, {"iront", "i", 2, 5},
        {"ireu", "i", 3, 0}, {"ireut", "i", 3, 2}, {"ixhant", "i", 5, -1}, {"iye", "i", 4, -1},
        // -e (vinde, mete)
        {"anxhe", "e", 9, 3}, {"oxhe", "e", 9, 4}, {"èxhe", "e", 9, 5},
        {"rins", "e", 3, 3}, {"rint", "e", 3, 5}, {"ins", "e", 1, 3}, {"int", "e", 1, 5},
        {"ans", "e", 0, 3}, {"oz", "e", 0, 4}, {"èt", "e", 0, 5}, {"s", "e", 0, 1}, {"", "e", 0, 0},
        {"eu", "e", 1, 0}, {"eut", "e", 1, 2}, {"éns", "e", 1, 3}, {"îz", "e", 1, 4}, {"ént", "e", 1, 5},
        {"rè", "e", 2, 0}, {"rans", "e", 2, 3}, {"reu", "e", 3, 0}, {"reut", "e", 3, 2},
        {"ou", "e", 4, -1}, {"owe", "e", 4, -1}, {"ant", "e", 5, -1},
        // passé simple, the tense of written stories: i dimanda, i rodjixha, dji responda (2.3)
        {"ixha", "i", T_PAST, 2}, {"ixhît", "i", T_PAST, 5},
        {"a", "er", T_PAST, 2}, {"a", "î", T_PAST, 2}, {"a", "e", T_PAST, 2}, {"a", "i", T_PAST, 2},
        {"ît", "er", T_PAST, 5}, {"ît", "î", T_PAST, 5}, {"ît", "e", T_PAST, 5}, {"îs", "er", T_PAST, 3}, {"îs", "î", T_PAST, 3}, {"îs", "e", T_PAST, 3},
    };
    for (const E& e : ends) {
        std::string end = e.end;
        if (!endsWith(w, end) || w.size() <= end.size() + 1) continue;
        std::string stem = w.substr(0, w.size() - end.size());
        std::vector<std::string> cands;
        std::string inf = e.inf;
        if (inf == "e") { cands = {stem + "e", stem.size() > 1 && stem.back() == 'e' ? stem : stem + "e"}; }
        else cands = {stem + inf};
        if (inf == "er" || inf == "î") {   // stems that lost an -e- before -rè (ovr-erè -> ovr-er)
            if (endsWith(stem, "e")) cands.push_back(stem.substr(0, stem.size() - 1) + inf);
        }
        for (auto& c : cands)
            if (gWaVerbs.count(c)) { out.push_back({c, e.tense, e.person}); break; }
        if (!out.empty()) break;
    }
    return out;
}

// ───────────── English morphology ─────────────

static std::string enBaseOfVerb(const std::string& lemma) {
    auto it = gIrr.find(lemma);
    if (it != gIrr.end()) return it->second.en;
    auto jt = gWaVerbEn.find(lemma);
    return jt != gWaVerbEn.end() ? jt->second : lemma;
}

// stop -> stopp-: the last consonant is doubled
static std::string enStem(const std::string& b) {
    static const std::set<std::string> dbl = {"stop", "slam", "drop", "grab", "nod", "pat", "tap", "rub", "beg", "hug", "plan", "step", "trip", "slip", "drag", "hop", "wrap", "clap", "chat", "stir", "scrub", "grip", "spot", "trap", "hum",
        "skip", "snap", "strip", "swap", "tug", "whip", "wag", "let", "put", "run", "sit", "get", "cut", "hit", "set", "win", "dig", "swim", "spin", "shut", "begin", "forget", "admit", "regret", "bet", "rob", "jam", "pin", "sob", "tan", "fit", "quit", "split", "spit", "rip", "dip", "sip", "zip", "flap", "slap", "knit", "mop", "pop", "tip", "chop", "plug", "shrug", "ram", "refer", "prefer", "occur", "control", "travel"};
    return dbl.count(b) ? b + b.back() : b;
}
static std::string enPast(const std::string& base) {
    if (!base.empty() && base[0] == '[') return base;                    // unknown word
    // multi-word base ("come back"): inflect the first word
    size_t sp = base.find(' ');
    if (sp != std::string::npos) return enPast(base.substr(0, sp)) + base.substr(sp);
    auto it = gEnPast.find(base);
    if (it != gEnPast.end()) return it->second;
    if (endsWith(base, "e")) return base + "d";
    if (endsWith(base, "y") && base.size() > 2 && !std::strchr("aeiou", base[base.size() - 2])) return base.substr(0, base.size() - 1) + "ied";
    return enStem(base) + "ed";
}

static std::string enPPart(const std::string& base) {
    if (!base.empty() && base[0] == '[') return base;                    // unknown word
    size_t sp = base.find(' ');
    if (sp != std::string::npos) return enPPart(base.substr(0, sp)) + base.substr(sp);
    auto it = gEnPP.find(base);
    return it != gEnPP.end() ? it->second : enPast(base);
}

static std::string en3sg(const std::string& base) {
    if (!base.empty() && base[0] == '[') return base;                    // unknown word
    size_t sp = base.find(' ');
    if (sp != std::string::npos) return en3sg(base.substr(0, sp)) + base.substr(sp);
    if (base == "be") return "is";
    if (base == "have") return "has";
    if (base == "can") return "can";
    if (endsWith(base, "s") || endsWith(base, "sh") || endsWith(base, "ch") || endsWith(base, "x") || endsWith(base, "o")) return base + "es";
    if (endsWith(base, "y") && base.size() > 2 && !std::strchr("aeiou", base[base.size() - 2])) return base.substr(0, base.size() - 1) + "ies";
    return base + "s";
}

static std::string enIng(const std::string& base) {
    if (!base.empty() && base[0] == '[') return base;                    // unknown word
    size_t sp = base.find(' ');
    if (sp != std::string::npos) return enIng(base.substr(0, sp)) + base.substr(sp);
    if (base == "be") return "being";
    if (endsWith(base, "ie")) return base.substr(0, base.size() - 2) + "ying";
    if (endsWith(base, "e") && !endsWith(base, "ee")) return base.substr(0, base.size() - 1) + "ing";
    return enStem(base) + "ing";
}


static std::string enBeForm(int person, int tense) {
    if (tense == T_PAST || tense == T_IMPF) return (person == 0 || person == 2) ? "was" : "were";
    if (person == 0) return "am";
    if (person == 2) return "is";
    return "are";
}

// conjugate an English verb phrase for a person / tense / negation
static std::string enVerbPhrase(std::string base, int person, int tense, bool neg) {
    if (base.empty()) base = "do";
    bool third = person == 2;
    if (base == "be") {
        if (tense == T_FUT) return neg ? "will not be" : "will be";
        if (tense == T_COND) return neg ? "would not be" : "would be";
        return enBeForm(person, tense) + (neg ? " not" : "");
    }
    if (base == "can") {
        if (tense == T_PAST || tense == T_IMPF || tense == T_COND) return neg ? "could not" : "could";
        if (tense == T_FUT) return neg ? "will not be able to" : "will be able to";
        return neg ? "cannot" : "can";
    }
    switch (tense) {
        case T_FUT: return (neg ? "will not " : "will ") + base;
        case T_COND: return (neg ? "would not " : "would ") + base;
        case T_PAST: case T_IMPF: return neg ? "did not " + base : enPast(base);
        default: return neg ? std::string(third ? "does not " : "do not ") + base : (third ? en3sg(base) : base);
    }
}

// English verb lemmatiser: returns base and detected tense (T_PRES/T_PAST/T_GER/T_PP)
static const std::map<std::string, std::string>& enVerbOverride();
static std::string enLemma(const std::string& w, int& tense) {
    tense = T_PRES;
    auto it = gEnBaseOf.find(w);
    if (it != gEnBaseOf.end()) {
        if (it->second == w) { tense = T_PRES; return w; }             // come, put, cut: the base form itself
        tense = (gEnPast.count(it->second) && gEnPast[it->second] == w) ? T_PAST : T_PP; return it->second;
    }
    static const std::map<std::string, std::string> irr3 = {{"is", "be"}, {"am", "be"}, {"are", "be"}, {"has", "have"}, {"does", "do"}, {"goes", "go"}};
    auto i3 = irr3.find(w);
    if (i3 != irr3.end()) return i3->second;
    auto known = [&](const std::string& b) {   // is b an English verb we can translate?
        for (auto& kv : gWaVerbEn) if (kv.second == b) return true;
        for (auto& kv : gIrr) if (kv.second.en == b) return true;
        return enVerbOverride().count(b) > 0 || gEnVerb.count(b) > 0;
    };
    if (known(w)) return w;
    auto tryForms = [&](std::vector<std::string> c, int t) -> std::string {
        for (auto& x : c) if (!x.empty() && known(x)) { tense = t; return x; }
        return "";
    };
    std::string r;
    if (endsWith(w, "ying") && (r = tryForms({w.substr(0, w.size() - 4) + "ie"}, T_GER)) != "") return r;   // dying -> die
    if (endsWith(w, "ing")) {
        std::string s = w.substr(0, w.size() - 3);
        if ((r = tryForms({s, s + "e", s.size() > 2 && s[s.size() - 1] == s[s.size() - 2] ? s.substr(0, s.size() - 1) : ""}, T_GER)) != "") return r;
    }
    if (endsWith(w, "ied") && (r = tryForms({w.substr(0, w.size() - 3) + "y"}, T_PAST)) != "") return r;
    if (endsWith(w, "ed")) {
        std::string s = w.substr(0, w.size() - 2);
        if ((r = tryForms({s, s + "e", w.substr(0, w.size() - 1), s.size() > 2 && s[s.size() - 1] == s[s.size() - 2] ? s.substr(0, s.size() - 1) : ""}, T_PAST)) != "") return r;
    }
    if (endsWith(w, "ies") && (r = tryForms({w.substr(0, w.size() - 3) + "y"}, T_PRES)) != "") return r;
    if (endsWith(w, "es") && (r = tryForms({w.substr(0, w.size() - 2), w.substr(0, w.size() - 1)}, T_PRES)) != "") return r;
    if (endsWith(w, "s") && (r = tryForms({w.substr(0, w.size() - 1)}, T_PRES)) != "") return r;
    return "";
}

// ───────────── dictionary helpers for the generator ─────────────

struct WaWord { std::string wa, pos; };

// best Walloon word for an English word, preferring a part of speech: "v", "n" (m/f), "a"
static WaWord bestWa(const std::string& en, const std::string& want) {
    std::string q = fold(en);
    auto pk = gPick.find((want.empty() ? "n" : want) + ":" + q);      // ENPICK: the everyday word, chosen by hand
    if (pk != gPick.end()) return {pk->second.first, pk->second.second};
    WaWord best{"", ""};
    int bestScore = -1;
    for (const Row& r : gRows) {
        if (r.flag || (r.wa.find(' ') != std::string::npos && want != "phrase")) continue;
        bool term = false;
        for (auto& t : (want == "v" ? r.enTermsTo : r.enTerms)) if (t == q) { term = true; break; }
        if (!term) continue;
        int s = 10;
        bool isN = r.pos == "m" || r.pos == "f" || r.pos == "fpl" || r.pos == "mpl";
        if (want == "v" && r.pos == "v") s += 5;
        if (want == "n" && isN) s += 5;
        if (want == "a" && r.pos == "a") s += 5;
        if (want == "n" && r.pos == "v") s -= 8;
        if (want != "v" && r.pos == "v") s -= 3;
        if (r.src == "fr-wa") s += 2;
        if (r.src == "moti") s -= 3;
        if (r.src == "hand") s -= 4;
        if (r.src == "denis") s -= 4;                               // the original dictionary has first say
        if (!r.ctx.empty()) s -= 1;
        s -= (int)r.enTerms.size() / 2;
        if (s > bestScore) { bestScore = s; best = {r.wa, r.pos}; }
    }
    if (best.wa.empty() && (want == "n" || want.empty())) {          // words learned from the parallel text
        auto it = gEnWord.find(q);
        if (it != gEnWord.end()) best = {it->second.first, it->second.second == "fpl" ? "f" : it->second.second == "mpl" ? "m" : it->second.second};
    }
    return best;
}

static const std::map<std::string, std::string>& enVerbOverride() {
    static const std::map<std::string, std::string> m = {
        {"be", "esse"}, {"have", "aveur"}, {"go", "aler"}, {"do", "fé"}, {"make", "fé"}, {"say", "dire"},
        {"see", "vey"}, {"can", "poleur"}, {"want", "voleur"}, {"know", "sawè"}, {"take", "prinde"},
        {"come", "vini"}, {"put", "mete"}, {"drink", "boere"}, {"eat", "magnî"}, {"sleep", "doirmi"},
        {"read", "lére"}, {"write", "scrire"}, {"love", "inmer"}, {"like", "inmer"}, {"give", "diner"},
        {"speak", "cåzer"}, {"talk", "cåzer"}, {"understand", "comprinde"}, {"stay", "dimani"},
        {"sing", "tchanter"}, {"work", "ovrer"}, {"live", "viker"}, {"find", "trover"}, {"sell", "vinde"},
        {"finish", "fini"}, {"think", "pinser"}, {"come back", "rivni"}, {"wait", "rawårder"}, {"leave", "endaler"},
    };
    return m;
}

static std::string waVerbFor(const std::string& enBase) {
    auto lv = gEnVerb.find(enBase);                  // the translator's choice in the parallel text comes first
    if (lv != gEnVerb.end()) return lv->second;
    auto& ov = enVerbOverride();
    auto it = ov.find(enBase);
    if (it != ov.end()) return it->second;
    WaWord w = bestWa("to " + enBase, "v");
    return w.wa;
}

// ───────────── English -> Walloon ─────────────

// Object pronouns placed before the verb are passed to elide() with a leading '@'
// (@el = le/la, @mi, @ti, @nos, @vos, @les, @lî = lui, @lzî = leur) so they can be
// written the reference way: dji m' voe, djel voe, dji l' a veyou, i nel voet nén,
// i mel dene (il me le donne), dji lî dene (je le lui donne), nos lzî dnans.
static void resolveClitics(std::vector<std::string>& out) {
    // dative absorbs a following direct 3rd-person pronoun: lî/lzî cover "le lui", "le leur"
    for (size_t i = 0; i + 1 < out.size(); ++i) {
        if ((out[i] == "@lî" || out[i] == "@lzî") && (out[i + 1] == "@el" || out[i + 1] == "@les")) out.erase(out.begin() + i + 1);
        if ((out[i] == "@el" || out[i] == "@les") && i + 1 < out.size() && (out[i + 1] == "@lî" || out[i + 1] == "@lzî")) { out.erase(out.begin() + i); }
    }
    for (size_t i = 0; i + 1 < out.size(); ++i)
        if ((out[i] == "@el" || out[i] == "@les") && (out[i + 1] == "@mi" || out[i + 1] == "@ti" || out[i + 1] == "@nos" || out[i + 1] == "@vos"))
            std::swap(out[i], out[i + 1]);                                 // i mel dene (il me le donne)
    for (size_t i = 0; i + 1 < out.size(); ++i)
        if ((out[i] == "@mi" || out[i] == "@ti") && out[i + 1] == "@el" && !(i + 2 < out.size() && startsVowel(out[i + 2]))) {
            out[i] = out[i].substr(1, 1) + "el"; out.erase(out.begin() + i + 1);
        }
    for (size_t i = 0; i < out.size(); ++i) {
        if (out[i].empty() || out[i][0] != '@') continue;
        std::string c = out[i].substr(1);
        std::string prev = i ? out[i - 1] : "", next = i + 1 < out.size() ? out[i + 1] : "";
        bool nextV = startsVowel(next);
        if (c == "el") {
            // me/te + le -> mel, tel (dative before direct)
            if (prev == "@mi" || prev == "@ti") { out[i - 1] = prev.substr(1, 1) + "el"; out[i] = ""; continue; }
            if (nextV) { out[i] = "l'"; continue; }                          // dji l' a veyou
            if (prev == "dji") { out[i - 1] = "djel"; out[i] = ""; continue; } // djel voe
            if (prev == "n'") { out[i - 1] = "nel"; out[i] = ""; continue; }   // i nel voet nén
            if (prev == "ki") { out[i - 1] = "kel"; out[i] = ""; continue; }
            out[i] = "l'";                                                     // i l' voet
            continue;
        }
        if (c == "mi" || c == "ti" || c == "si") {
            // after the subject (a vowel-final word) or before a vowel: m' / t'
            bool afterVowel = !prev.empty() && isVowelCp(toU32(prev).back());
            out[i] = (nextV || afterVowel) ? c.substr(0, 1) + "'" : c;
            continue;
        }
        if (c == "les") { out[i] = nextV ? "les" : "les"; continue; }
        if (c == "vos" && nextV) { out[i] = "vos"; continue; }
        out[i] = c;                                                            // nos, vos, lî, lzî
    }
    std::vector<std::string> o;
    for (auto& x : out) if (!x.empty()) o.push_back(x);
    out.swap(o);
}

static std::string elide(std::vector<std::string>& out) {
    // join words, applying Walloon elision: dji/li/ti/ni/ki/si/mi/di before a vowel -> dj'/l'/t'/n'/k'/s'/m'/d'
    resolveClitics(out);
    static const std::map<std::string, std::string> el = {
        {"dji", "dj'"}, {"li", "l'"}, {"ti", "t'"}, {"ni", "n'"}, {"ki", "k'"}, {"si", "s'"}, {"mi", "m'"}, {"di", "d'"}, {"el", "l'"}};
    std::string s;
    for (size_t i = 0; i < out.size(); ++i) {
        std::string w = out[i];
        if (w.empty()) continue;
        if (i + 1 < out.size()) {
            auto it = el.find(w);
            if (it != el.end() && startsVowel(out[i + 1])) { s += (s.empty() ? "" : " ") + it->second; continue; }
            if (w == "ele" && startsVowel(out[i + 1])) { s += (s.empty() ? "" : " ") + std::string("elle"); continue; }
            if (w == "i" && startsVowel(out[i + 1]) && (s.empty() || s.back() != '\'')) { s += (s.empty() ? "" : " ") + std::string("il"); continue; }
            std::string nx = unmark(out[i + 1]);
            if (w == "ci" && (nx == "est" || nx == "esteut" || nx == "estént" || nx == "estint")) { s += (s.empty() ? "" : " ") + std::string("c'"); continue; }
            if (w == "ç'" && i + 2 < out.size() && out[i + 1] == "ki" && startsVowel(out[i + 2])) {}   // ç' k' i
        }
        s += (s.empty() ? "" : " ") + w;
    }
    // tidy: "l' " keeps its space in rifondou; collapse double spaces
    return s;
}

static std::string feminise(const std::string& adj) {
    auto wf = gWaFem.find(adj);                       // bon -> boune, blanc -> blanke, noû -> nouve ...
    if (wf != gWaFem.end()) return wf->second;
    if (endsWith(adj, "e")) return adj;
    if (endsWith(adj, "eus")) return adj + "e";
    if (endsWith(adj, "é")) return adj.substr(0, adj.size() - std::string("é").size()) + "êye";
    if (endsWith(adj, "ou")) return adj.substr(0, adj.size() - 2) + "owe";                 // pierdou -> pierdowe
    if (endsWith(adj, "î") || endsWith(adj, "i")) return adj + "ye";
    if (endsWith(adj, "ea")) return adj.substr(0, adj.size() - 2) + "ele";   // bea -> bele
    return adj + "e";
}

static std::string pluralWa(const std::string& n) {
    size_t sp = n.find(' ');
    if (sp != std::string::npos && n[0] != '[') {                       // esprindeu d' lampes -> esprindeus d' lampes;  grande djin -> grandès djins
        std::string a = n.substr(0, sp), b = n.substr(sp + 1);
        for (const char* p : {"d' ", "di ", "do ", "del ", "a ", "ås ", "al ", "å "}) if (b.rfind(p, 0) == 0) return pluralWa(a) + " " + b;
        return (endsWith(a, "e") ? a.substr(0, a.size() - 1) + "ès" : pluralWa(a)) + " " + pluralWa(b);
    }
    if (endsWith(n, "s") || endsWith(n, "x") || endsWith(n, "z")) return n;
    return n + "s";
}

static const std::map<std::string, std::string>& enIrrPlural() {
    static const std::map<std::string, std::string> m = {
        {"children", "child"}, {"men", "man"}, {"women", "woman"}, {"people", "person"}, {"feet", "foot"},
        {"teeth", "tooth"}, {"mice", "mouse"}, {"geese", "goose"}, {"sheep", "sheep"}, {"fish", "fish"}};
    return m;
}

struct NP { std::string text; bool fem = false; bool plural = false; bool pronoun = false; };

// build a Walloon noun phrase from English words [i, j)
static NP buildNP(const std::vector<std::string>& w, size_t i, size_t j, const std::string& prep, std::vector<std::string>& notes, bool subject = false) {
    NP np;
    // "one of the horses" -> onk des tchvås (ene des … for a feminine noun)
    if (j > i + 2 && w[i] == "one" && w[i + 1] == "of") {
        NP rest = buildNP(w, i + 2, j, "di", notes);
        np.fem = rest.fem;
        std::vector<std::string> o;
        if (!prep.empty()) o.push_back(prep);
        o.push_back(rest.fem ? "ene" : "onk");
        o.push_back(rest.text);
        np.text = elide(o);
        return np;
    }
    // a name (marked zzn<k> by englishToWalloon): no article — Zande, a Zande, avou Monsieu
    if (j == i + 1 && w[i].rfind("zzn", 0) == 0) {
        std::vector<std::string> o;
        if (!prep.empty()) o.push_back(prep);
        o.push_back(w[i]);
        np.text = elide(o);
        return np;
    }
    // many / much / few ... : bråmint des pemes, trop di pwin, sacwants efants
    if (j > i + 1 && (w[i] == "many" || w[i] == "much" || w[i] == "few" || w[i] == "several" || w[i] == "toomany" || w[i] == "enough")) {
        NP rest = buildNP(w, i + 1, j, "", notes);
        std::vector<std::string> q;
        if (!prep.empty()) q.push_back(prep);
        if (w[i] == "few" || w[i] == "several") {
            for (const char* d : {"des ", "do ", "del "}) if (rest.text.rfind(d, 0) == 0) { rest.text = rest.text.substr(std::strlen(d)); break; }
            q.push_back(rest.fem ? "sacwantès" : "sacwants");
        } else if (w[i] == "toomany" || w[i] == "enough") {
            for (const char* d : {"des ", "do ", "del "}) if (rest.text.rfind(d, 0) == 0) { rest.text = rest.text.substr(std::strlen(d)); break; }
            q.push_back(w[i] == "enough" ? "assez" : "trop"); q.push_back("di");
        } else q.push_back("bråmint");
        q.push_back(rest.text);
        rest.text = elide(q);
        rest.plural = rest.plural || w[i] == "many" || w[i] == "few" || w[i] == "several";
        return rest;
    }
    std::string possessor;                       // Alex's hat -> li tchapea da Zande
    std::string det, detWord;
    std::vector<std::string> adjs;
    std::string noun;
    for (size_t k = i; k < j; ++k) {
        const std::string& x = w[k];
        if (x.size() > 2 && endsWith(x, "'s") && possessor.empty()) {
            std::string who = x.substr(0, x.size() - 2);
            possessor = who.rfind("zzn", 0) == 0 ? who : bestWa(who, "n").wa;
            if (!possessor.empty()) { det = "the"; continue; }
        }
        if (x == "the" || x == "a" || x == "an" || x == "this" || x == "that" || x == "these" || x == "those" || x == "my" ||
            x == "your" || x == "his" || x == "her" || x == "its" || x == "our" || x == "their" || x == "some" || x == "no" || x == "any") { det = x; continue; }
        if (x == "another" && k + 1 < j) { det = "a"; adjs.push_back("other"); continue; }
        if (k + 1 < j) adjs.push_back(x); else noun = x;
    }
    if (noun.empty() && !adjs.empty()) { noun = adjs.back(); adjs.pop_back(); }
    // noun
    std::string sg = noun;
    auto ip = enIrrPlural().find(noun);
    if (ip != enIrrPlural().end()) { sg = ip->second; np.plural = true; }
    WaWord nw = bestWa(sg, "n");
    if (nw.wa.empty() && endsWith(noun, "s")) {
        std::string s1 = noun.substr(0, noun.size() - 1), s2 = endsWith(noun, "ies") ? noun.substr(0, noun.size() - 3) + "y" : "",
                    s3 = endsWith(noun, "es") ? noun.substr(0, noun.size() - 2) : "";
        for (auto& c : {s1, s2, s3}) if (!c.empty() && (nw = bestWa(c, "n")).wa.size()) { np.plural = true; break; }
    }
    if (nw.wa.empty()) { nw.wa = "[" + noun + "]"; notes.push_back("no Walloon word for '" + noun + "'"); }
    np.fem = nw.pos == "f" || nw.pos == "fpl";
    if (nw.pos == "mpl" || nw.pos == "fpl" || noun == "people") np.plural = true;           // hair -> les tchveas
    if (det == "these" || det == "those") np.plural = true;
    std::string nWa = np.plural ? pluralWa(nw.wa) : nw.wa;
    static const std::map<std::string, std::string> number = {{"two", "deus"}, {"three", "troes"}, {"four", "cwate"}, {"five", "cénk"}, {"six", "shijh"},
        {"seven", "set"}, {"eight", "ût"}, {"nine", "noûf"}, {"ten", "dijh"}, {"eleven", "onze"}, {"twelve", "doze"}, {"twenty", "vint"}, {"hundred", "cint"}};
    std::string numWa;                                        // two cows -> deus vatches, the two cows -> les deus vatches
    static const std::map<std::string, std::string> tens = {{"twenty", "vint"}, {"thirty", "trinte"}, {"forty", "cwarante"}, {"fifty", "céncwante"}, {"sixty", "swessante"}, {"seventy", "septante"}, {"thousand", "meye"}, {"fifteen", "cwénze"}};
    auto numOf = [&](const std::string& x) -> std::string {                // fifty-three -> céncwante troes
        auto a = number.find(x); if (a != number.end()) return a->second;
        auto b = tens.find(x); if (b != tens.end()) return b->second;
        size_t h = x.find('-');
        if (h == std::string::npos) return "";
        auto t = tens.find(x.substr(0, h)); std::string u = x.substr(h + 1);
        if (t == tens.end()) return "";
        if (u == "one") return t->second + (t->second == "vint" ? " et onk" : " onk");
        auto v = number.find(u); return v == number.end() ? "" : t->second + " " + v->second;
    };
    if (!adjs.empty() && !numOf(adjs[0]).empty()) {
        while (!adjs.empty() && !numOf(adjs[0]).empty()) { numWa += (numWa.empty() ? "" : " ") + numOf(adjs[0]); adjs.erase(adjs.begin()); }
        if ((det == "a" || det == "an") && numWa.rfind("cint", 0) == 0) det.clear();
        if (!np.plural) { np.plural = true; if (nw.wa[0] != '[') nWa = pluralWa(nw.wa); }
    }
    // adjectives (Walloon puts them before the noun, like English)
    std::vector<std::string> aWa;
    for (auto& a0 : adjs) {
        if (a0 == "most" || a0 == "more") { aWa.push_back("pus"); continue; }
        if (a0 == "very") { aWa.push_back("foirt"); continue; }
        std::string a = a0;
        WaWord aw = bestWa(a, "a");
        for (const char* e : {"est", "er"}) if (aw.wa.empty() && endsWith(a0, e) && a0.size() > std::strlen(e) + 2) {        // smallest -> li pus ptite
            std::string b = a0.substr(0, a0.size() - std::strlen(e));
            for (auto& c : {b, b + "e", b.size() > 2 && b.back() == b[b.size() - 2] ? b.substr(0, b.size() - 1) : std::string(), b.back() == 'i' ? b.substr(0, b.size() - 1) + "y" : std::string()})
                if (!c.empty() && aw.wa.empty() && !(aw = bestWa(c, "a")).wa.empty()) { a = c; aWa.push_back("pus"); }
        }
        std::string s = aw.wa.empty() ? "[" + a + "]" : aw.wa;
        if (!aw.wa.empty() && np.fem) s = feminise(s);
        if (!aw.wa.empty() && np.plural) s = np.fem ? (endsWith(s, "e") ? s.substr(0, s.size() - 1) + "ès" : s) : pluralWa(s);
        aWa.push_back(s);
    }
    std::vector<std::string> out;
    std::string first = !numWa.empty() ? numWa : aWa.empty() ? nWa : aWa.front();
    // determiner (+ contraction with a/di)
    std::string art;
    if (det == "the") art = np.plural ? "les" : "li";
    else if (det == "a" || det == "an") art = np.fem ? "ene" : (startsVowel(first) && first[0] != 'y' ? "èn" : "on");   // èn ome, on tchén
    else if (det == "my") art = np.plural ? "mes" : "mi";
    else if (det == "your") art = np.plural ? "vos" : "vosse";
    else if (det == "his" || det == "her" || det == "its") art = np.plural ? "ses" : "si";
    else if (det == "our") art = np.plural ? "nos" : "nosse";
    else if (det == "their") art = np.plural ? "leus" : "leu";
    else if (det == "this" || det == "that" || det == "these" || det == "those") art = np.plural ? "ces" : (np.fem ? "cisse" : (startsVowel(first) ? "cist" : "ci"));
    else if (det == "no" || det == "any") art = "d'";                  // nén d' pwin, pont d' aiwe
    else if (det.empty() && subject) art = np.plural ? "les" : "li";   // generic subject: "dogs bark" -> les tchéns
    else if (det == "some" || det.empty()) {
        if (!prep.empty() && det.empty()) art = "";             // "in Liège", "with bread"
        else art = np.plural ? "des" : (np.fem ? "del" : (startsVowel(first) ? "del" : "do"));
    }
    if (!numWa.empty() && det.empty()) art.clear();
    std::string p = prep;
    if (p == "a" && art == "li") { art = np.fem || startsVowel(first) ? "al" : "å"; p = ""; }
    else if (p == "a" && art == "les") { art = "ås"; p = ""; }
    else if (p == "di" && art == "li") { art = np.fem || startsVowel(first) ? "del" : "do"; p = ""; }
    else if (p == "di" && art == "les") { art = "des"; p = ""; }
    else if (p == "di" && (art == "do" || art == "del" || art == "des")) { p = "di"; art = ""; }
    if (!p.empty()) out.push_back(p);
    if (!art.empty()) out.push_back(art);
    if (!numWa.empty()) out.push_back(numWa);
    for (auto& a : aWa) out.push_back(a);
    out.push_back(nWa);
    if (det == "this" || det == "these") out.push_back("ci");
    if (det == "that" || det == "those") out.push_back("la");
    if (!possessor.empty()) { out.push_back("da"); out.push_back(possessor); }
    np.text = elide(out);
    return np;
}

struct GenResult { std::string text; std::vector<std::string> notes; };

static const std::map<std::string, std::string>& enPreps() {
    static const std::map<std::string, std::string> m = {
        {"to", "a"}, {"at", "a"}, {"of", "di"}, {"from", "di"}, {"in", "dins"}, {"into", "dins"}, {"with", "avou"},
        {"for", "po"}, {"on", "so"}, {"without", "sins"}, {"under", "dizo"}, {"near", "dilé"}, {"after", "après"}, {"before", "divant"},
        {"like", "come"}, {"behind", "podrî"}, {"towards", "viè"}, {"toward", "viè"}, {"through", "houte di"}, {"around", "åtoû di"}, {"against", "conte"}, {"by", "pa"}};
    return m;
}

// set time expressions: "in the morning", "at night", "in January". lits holds the Walloon; the words become one token "@t<k>"
static std::vector<std::string> gLits;
static size_t timePhrase(const std::vector<std::string>& w, size_t k, std::string& wa) {
    static const std::map<std::string, std::string> three = {{"in the morning", "å matén"}, {"in the evening", "al vesprêye"},
        {"in the night", "al nute"}, {"during the night", "al nute"}};
    static const std::map<std::string, std::string> two = {{"at night", "al nute"}, {"every day", "tos les djoûs"}};
    static const std::map<std::string, std::string> month = {{"january", "d' djanvî"}, {"february", "d' fevrî"}, {"march", "d' måss"}, {"april", "d' avri"},
        {"may", "d' may"}, {"june", "d' djun"}, {"july", "d' djulete"}, {"august", "d' awousse"}, {"september", "d' setimbe"}, {"october", "d' octôbe"},
        {"november", "d' nôvimbe"}, {"december", "d' decimbe"}};
    if (k + 2 < w.size()) { auto it = three.find(w[k] + " " + w[k + 1] + " " + w[k + 2]); if (it != three.end()) { wa = it->second; return 3; } }
    if (k + 1 < w.size()) {
        auto it = two.find(w[k] + " " + w[k + 1]); if (it != two.end()) { wa = it->second; return 2; }
        if (w[k] == "in" && month.count(w[k + 1])) { wa = "å moes " + month.at(w[k + 1]); return 2; }
    }
    return 0;
}
static bool isLit(const std::string& x) { return x.rfind("@t", 0) == 0; }
static const std::string& litOf(const std::string& x) { return gLits[std::stoul(x.substr(2))]; }

// is w[k] a noun in the plural (dogs, children)?
static bool isPluralNoun(const std::string& x) {
    if (enIrrPlural().count(x)) return true;
    if (!endsWith(x, "s") || endsWith(x, "ss")) return false;
    for (auto& c : {x.substr(0, x.size() - 1), endsWith(x, "ies") ? x.substr(0, x.size() - 3) + "y" : std::string(), endsWith(x, "es") ? x.substr(0, x.size() - 2) : std::string()})
        if (!c.empty()) { WaWord n = bestWa(c, "n"); if (!n.wa.empty() && n.pos != "v" && n.pos != "a" && n.pos != "adv") return true; }
    return false;
}
// does the verb of the sentence start at w[k]?  "the dogs | run": a base form right after a plural noun is the verb,
// even though the dictionary also has the word as a noun or an adjective
static bool verbStarts(const std::vector<std::string>& w, size_t from, size_t k) {
    int tt;
    if (k == from || enLemma(w[k], tt).empty() || enPreps().count(w[k])) return false;
    if (bestWa(w[k], "a").wa.empty()) return true;
    bool nounBefore = false;
    for (size_t j = from + 1; j + 1 < k; ++j) if (w[j] == "and") nounBefore = true;
    static const std::set<std::string> after = {"the", "a", "an", "this", "that", "my", "your", "his", "her", "its", "our", "their", "some", "me", "him", "it", "us", "them", "very", "well"};
    static const std::set<std::string> dets = {"the", "a", "an", "this", "that", "my", "your", "his", "her", "its", "our", "their", "some"};
    if (tt == T_PAST && k + 1 < w.size() && dets.count(w[k + 1]) && !bestWa(w[k - 1], "n").wa.empty()) return true;                              // the old man | lost his hat
    if (tt == T_PRES && endsWith(w[k], "s") && !isPluralNoun(w[k - 1]) && !bestWa(w[k - 1], "n").wa.empty() && bestWa(w[k - 1], "a").pos != "a" &&
        (k + 1 == w.size() || after.count(w[k + 1]) || enPreps().count(w[k + 1]) || isLit(w[k + 1]) || gEnFunc.count(w[k + 1]))) return true;   // my sister | works in ...
    return tt == T_PRES && !endsWith(w[k], "s") && (isPluralNoun(w[k - 1]) || (nounBefore && w[k - 1] != "and"));
}

// a noun phrase with what hangs on it: "the end of the story", "the dog and the cat", "the bread on the table"
static NP phraseChain(const std::vector<std::string>& w, size_t i, size_t j, std::string prep, std::vector<std::string>& notes, bool subject) {
    NP first;
    bool have = false, both = false;
    std::vector<std::string> out;
    size_t a = i;
    auto flush = [&](size_t k) {
        if (k > a) {
            NP np = buildNP(w, a, k, prep, notes, subject && prep.empty());
            if (!have) { first = np; have = true; }
            out.push_back(np.text);
        } else if (!prep.empty()) out.push_back(prep);
        prep.clear();
    };
    for (size_t k = i; k < j; ++k) {
        const std::string& x = w[k];
        bool conj = (x == "and" || x == "or") && k > i;
        bool adv = gEnFunc.count(x) && x != "the" && x != "some" && x != "all" && x != "no" && !enPreps().count(x) && bestWa(x, "a").wa.empty() && bestWa(x, "n").wa.empty();
        if (enPreps().count(x) && k + 1 < j && !(x == "of" && k > i && w[k - 1] == "one")) { flush(k); prep = enPreps().at(x); a = k + 1; }
        else if (conj) { flush(k); out.push_back(x == "and" ? "et" : "ou"); if (x == "and" && out.size() == 2) both = true; a = k + 1; }
        else if (isLit(x)) { flush(k); out.push_back(litOf(x)); a = k + 1; }
        else if (adv && k == a) { flush(k); out.push_back(gEnFunc.at(x)); a = k + 1; }
    }
    flush(j);
    if (both) { first.plural = true; first.fem = false; }
    first.text = elide(out);
    return first;
}

static GenResult englishToWalloonCore(const std::string& sentence);

static GenResult finish0(GenResult g, const std::vector<std::string>& nameWa) {
    for (size_t k = nameWa.size(); k-- > 0;) {
        std::string tag = "zzn" + std::to_string(k);
        for (std::string t : {tag, std::string("Z") + tag.substr(1)}) {
            size_t p;
            while ((p = g.text.find(t)) != std::string::npos) g.text.replace(p, t.size(), nameWa[k]);
        }
    }
    if (!g.text.empty() && std::islower((unsigned char)g.text[0])) g.text[0] = (char)std::toupper((unsigned char)g.text[0]);
    return g;
}

static GenResult englishToWalloon(const std::string& sentenceIn);
static GenResult englishText(const std::string& line);
static bool gRelFem = false;      // the subject of a relative clause is feminine plural

// Relative clauses: "the man who lives here is my brother" -> l' ome ki vike chal est mi fré.
// ki for who / which / that / whom (and when English leaves it out), ewou ç' ki for where,
// li ci ki for "the one who"; after mi, vos ... the verb is 3rd person (Denis p. 527: c'èst mi qu'èst maîsse).
static bool relativeSentence(const std::string& sentence, GenResult& g) {
    bool quest = sentence.find('?') != std::string::npos;
    std::string s = sentence;
    static const std::vector<std::pair<std::string, std::string>> con = {
        {"’", "'"}, {"won't", "will not"}, {"can't", "can not"}, {"n't", " not"}, {"who's", "who is"}, {"who've", "who have"}, {"who'd", "who would"}, {"who'll", "who will"},
        {"I'm", "I am"}, {"'re", " are"}, {"'ve", " have"}, {"'ll", " will"}, {"it's", "it is"}, {"It's", "It is"}, {"he's", "he is"}, {"she's", "she is"}, {"that's", "that is"}};
    for (auto& c : con) { size_t p; while ((p = s.find(c.first)) != std::string::npos) s.replace(p, c.first.size(), c.second); }
    std::vector<std::string> o, w;            // original and lower-case words
    std::vector<bool> comma;                  // a comma follows the word
    {
        std::string cur;
        auto flush = [&]() { if (!cur.empty()) { o.push_back(cur); w.push_back(lower(cur)); comma.push_back(false); cur.clear(); } };
        for (char ch : s) {
            if (std::isalnum((unsigned char)ch) || (unsigned char)ch >= 0x80 || ch == '-' || ch == '\'') { cur += ch; continue; }
            flush();
            if (ch == ',' && !comma.empty()) comma.back() = true;
            if (ch == ';' || ch == ':') return false;
        }
        flush();
    }
    if (w.size() < 4) return false;
    static const std::set<std::string> qAux = {"do", "does", "did", "have", "has", "can", "will", "is", "are", "was", "were"};
    if (quest && !qAux.count(w[0])) return false;                                             // only "do you know the man who ...?"
    static const std::set<std::string> dets = {"the", "a", "an", "this", "that", "these", "those", "my", "your", "his", "her", "its", "our", "their", "some", "no", "any"};
    static const std::set<std::string> pron = {"i", "you", "he", "she", "it", "we", "they"};
    static const std::set<std::string> prep = {"to", "at", "of", "from", "in", "into", "with", "for", "on", "without", "under", "near", "after", "before", "like", "behind", "by", "through", "around", "against", "about"};
    static const std::set<std::string> aux = {"am", "is", "are", "was", "were", "will", "would", "can", "could", "has", "have", "had", "does", "do", "did", "must", "should"};
    static const std::set<std::string> adv = {"not", "never", "always", "often", "still", "also", "now"};
    static const std::map<std::string, std::string> tonic = {{"me", "mi"}, {"you", "vos"}, {"him", "lu"}, {"he", "lu"}, {"her", "leye"}, {"she", "leye"}, {"us", "nozôtes"}, {"we", "nozôtes"}, {"them", "zels"}, {"they", "zels"}, {"i", "mi"}};
    auto nounish = [&](const std::string& x) {
        if (x.rfind("zzn", 0) == 0 || enIrrPlural().count(x) || !bestWa(x, "n").wa.empty()) return true;
        if (endsWith(x, "ies") && !bestWa(x.substr(0, x.size() - 3) + "y", "n").wa.empty()) return true;
        if (endsWith(x, "es") && !bestWa(x.substr(0, x.size() - 2), "n").wa.empty()) return true;
        return endsWith(x, "s") && x.size() > 3 && !bestWa(x.substr(0, x.size() - 1), "n").wa.empty();
    };
    auto isVerb = [&](const std::string& x) { int t; return aux.count(x) || (!dets.count(x) && !prep.count(x) && !pron.count(x) && !enLemma(x, t).empty()); };
    // how sure are we that w[k] is a finite verb? 2 = sure, 1 = could also be a noun, 0 = no
    auto finite = [&](size_t k) -> int {
        const std::string &x = w[k], p = k ? w[k - 1] : "";
        if (aux.count(x)) return 2;
        int t = T_PRES;
        std::string l = isVerb(x) ? enLemma(x, t) : "";
        if (l.empty() || t == T_GER || dets.count(p) || prep.count(p)) return 0;
        if (!nounish(x)) return bestWa(x, "a").wa.empty() || t != T_PRES || x != l ? 2 : 1;
        return 1;
    };
    // the noun phrase that ends just before word e
    auto headStart = [&](size_t e) -> size_t {
        for (size_t k = e; k-- > 0 && e - k <= 4;) { if (dets.count(w[k])) return k; if (k + 1 < e && (isVerb(w[k]) && !nounish(w[k]) && bestWa(w[k], "a").wa.empty())) break; }
        return e - 1;
    };
    // "I know that he sings", "he told me that ...", "I know who sings", "I know where he lives"
    for (size_t k = 1; k + 1 < w.size() && !quest; ++k) {
        static const std::set<std::string> say = {"know", "knows", "knew", "think", "thinks", "thought", "say", "says", "said", "believe", "believes", "believed",
                                                  "hope", "hopes", "hoped", "see", "sees", "saw", "hear", "heard"};
        static const std::set<std::string> tell = {"tell", "tells", "told"}, who = {"me", "you", "him", "her", "us", "them"};
        if (!(say.count(w[k - 1]) || (k >= 2 && who.count(w[k - 1]) && tell.count(w[k - 2])))) continue;
        bool full = pron.count(w[k + 1]) || dets.count(w[k + 1]) || w[k + 1].rfind("zzn", 0) == 0;
        std::string link, first;
        if (w[k] == "that" && full) link = "";
        else if (w[k] == "where" && full) link = "ewou ç' ";
        else if (w[k] == "who" && !full && finite(k + 1)) { link = "kî ç' "; first = "he "; }   // vey kî ç' ki s' aveut vnou
        else continue;
        auto part = [&](size_t a, size_t b) { std::string x; for (size_t j = a; j < b; ++j) x += (x.empty() ? "" : " ") + o[j]; return x; };
        GenResult m = englishToWalloon(part(0, k) + "."), c = englishToWalloon(first + part(k + 1, w.size()) + ".");
        std::string a = m.text, b = c.text;
        while (!a.empty() && (a.back() == '.' || a.back() == ' ')) a.pop_back();
        if (a.empty() || b.empty()) return false;
        if (!first.empty()) {
            if (b.rfind("I ", 0) == 0) b = b.substr(2);
            else if (b.rfind("Il ", 0) == 0) b = b.substr(3);
            else return false;
        }
        std::u32string u = toU32(b); u[0] = lowerCp(u[0]); b = toU8(u);
        g.text = a + " " + link + (startsVowel(b) ? "k' " : "ki ") + b;
        g.notes = m.notes; g.notes.insert(g.notes.end(), c.notes.begin(), c.notes.end());
        return true;
    }
    size_t r = 0, relAt = 0;                  // r = first word of the clause, relAt = end of the noun phrase
    std::string rel;
    for (size_t k = 1; k + 1 < w.size() && rel.empty(); ++k) {
        const std::string &x = w[k], &p = w[k - 1], &n = w[k + 1];
        bool detNear = (k >= 2 && dets.count(w[k - 2])) || (k >= 3 && dets.count(w[k - 3]));
        bool pronHead = tonic.count(p) || p == "those" || ((p == "one" || p == "ones") && k >= 2 && w[k - 2] == "the");
        bool nounHead = !dets.count(p) && !prep.count(p) && !aux.count(p) && ((nounish(p) && !(k >= 2 && pron.count(w[k - 2]))) || detNear);
        if (!pronHead && !nounHead) continue;
        if (x == "who" || x == "which" || x == "whom" || (x == "where" && nounHead) || (x == "whose" && nounHead && nounish(n))) { rel = x; r = k + 1; relAt = k; }
        else if (x == "that" && (aux.count(n) || pron.count(n) || dets.count(n) || n.rfind("zzn", 0) == 0 || (isVerb(n) && (!nounish(n) || endsWith(n, "s"))))) {
            if (pronHead && p != "those" && p != "one" && p != "ones") { if (k < 3 || !aux.count(w[k - 2])) continue; }   // "tell me that ..." is not a relative
            rel = x; r = k + 1; relAt = k;
        }
        else if (pron.count(x) && x != "it" && nounHead && detNear && !comma[k - 1] && isVerb(n) && !(k >= 2 && prep.count(w[headStart(k)]))) {   // the man I saw
            size_t h = headStart(k);
            bool verbBefore = false;
            for (size_t j = 0; j < h; ++j) if (finite(j)) verbBefore = true;
            if (h > 0 && !verbBefore) continue;                                  // "in the morning I eat"
            rel = "that"; r = k; relAt = k;
        }
    }
    if (rel.empty()) return false;
    auto headWord = [&](size_t e) { return w[e - 1]; };
    size_t h = headStart(relAt);
    std::string headLast = w[relAt - 1];
    bool pronHead = tonic.count(headLast) || headLast == "those" || headLast == "one" || headLast == "ones";
    if (headLast == "one" || headLast == "ones") h = relAt - 2;
    bool verbBefore = false;
    for (size_t j = 0; j < h; ++j) if (finite(j) == 2 || (finite(j) && j && pron.count(w[j - 1]))) verbBefore = true;
    if (!verbBefore && h != 0) return false;

    bool whose = rel == "whose";              // whose wall is high -> ki li meur est hôt (as in the parallel text)
    bool objGap = whose || rel == "where" || !(aux.count(w[r]) || adv.count(w[r]) || (isVerb(w[r]) && w[r].rfind("zzn", 0) != 0));
    size_t end = w.size();
    if (!verbBefore) {                        // the clause sits between the subject and the main verb
        size_t k = r;
        if (objGap) { if (whose) ++k; if (pron.count(w[k])) { if (whose) return false; ++k; } else while (k < w.size() && finite(k) != 2 && !(k > r && finite(k))) ++k; }
        while (k < w.size() && (aux.count(w[k]) || adv.count(w[k]) || w[k] == "be" || w[k] == "been")) ++k;
        int t;
        if (k < w.size() && !dets.count(w[k]) && !prep.count(w[k]) && isVerb(w[k]) && !enLemma(w[k], t).empty()) ++k;
        size_t sure = 0, maybe = 0;
        for (size_t j = k; j < w.size() && !sure; ++j) {
            if (w[j] == "and" || w[j] == "but") return false;
            int f = finite(j);
            if (!f || (j > r && pron.count(w[j - 1]) && w[j - 1] != "it" && w[j - 1] != "you")) continue;
            if (comma[j - 1] || f == 2) sure = j;
            else if (!maybe) {
                enLemma(w[j], t);
                bool many = endsWith(headWord(relAt), "s") || enIrrPlural().count(headWord(relAt)) || headWord(relAt) == "people" || headWord(relAt) == "those";
                if (endsWith(w[j], "s") || t != T_PRES || many) maybe = j;                    // the girls who are tired sleep
            }
        }
        end = sure ? sure : maybe;
        if (!end || end <= r) return false;
    }
    if (w[r] == "must" || (r + 1 < w.size() && w[r + 1] == "must")) return false;           // i fåt ki ...: another construction
    bool nearIn = false, toWhom = false;
    if (objGap && rel != "where" && prep.count(w[end - 1])) {                                 // the house I live in
        if (w[end - 1] == "to") toWhom = true;                                               // the boy I gave the bread to -> ki dji lî a diné li pwin
        else if (w[end - 1] == "in" || w[end - 1] == "at") nearIn = true;
        else return false;
    }

    // the head
    std::vector<std::string> notes;
    NP np;
    if (!pronHead) np = buildNP(w, h, relAt, "", notes, true);
    else { np.plural = headLast == "those" || headLast == "ones" || headLast == "them" || headLast == "they"; np.fem = headLast == "her" || headLast == "she"; }

    // the clause itself, translated as a sentence of its own
    auto join = [&](size_t a, size_t b) { std::string x; for (size_t k = a; k < b; ++k) x += (x.empty() ? "" : " ") + o[k]; return x; };
    std::string clause;
    if (!objGap) {
        gRelFem = np.fem;
        GenResult c = englishToWalloonCore((np.plural ? "they " : np.fem ? "she " : "he ") + join(r, end) + ".");
        gRelFem = false;
        clause = c.text;
        bool cut = false;
        for (std::string p : {"I ", "Il ", "Ele ", "Elle "}) if (clause.rfind(p, 0) == 0) { clause = clause.substr(p.size()); cut = true; break; }
        if (!cut) for (std::string p : {"Inel ", "Nel "}) if (clause.rfind(p, 0) == 0) { clause = "nel " + clause.substr(p.size()); cut = true; break; }
        if (!cut) return false;
        g.notes.insert(g.notes.end(), c.notes.begin(), c.notes.end());
    } else {
        GenResult c = englishToWalloonCore((whose ? std::string("the ") : std::string()) + join(r, end - (nearIn ? 1 : 0)) + (toWhom ? (np.plural ? " them" : " him") : "") + ".");
        clause = c.text;
        if (clause.empty()) return false;
        std::u32string u = toU32(clause); u[0] = lowerCp(u[0]); clause = toU8(u);
        g.notes.insert(g.notes.end(), c.notes.begin(), c.notes.end());
    }
    while (!clause.empty() && (clause.back() == '.' || clause.back() == '!' || clause.back() == ' ')) clause.pop_back();
    if (clause.empty()) return false;
    std::string link = rel == "where" || nearIn ? "ewou ç' " : "";
    if (clause.rfind("l' ", 0) == 0 && !startsVowel(clause.substr(3)) && !objGap) clause = "kel " + clause.substr(3);
    else clause = (startsVowel(clause) ? "k' " : "ki ") + clause;
    clause = link + clause;
    bool aside = comma[relAt - 1];
    clause = (aside ? ", " : " ") + clause;

    std::string stop = quest ? " ?" : sentence.find('!') != std::string::npos ? " !" : ".";
    if (quest && !verbBefore) return false;
    if (verbBefore) {
        std::string main;
        if (pronHead && relAt == 3 && (w[0] == "it" || w[0] == "that" || w[0] == "this") && (w[1] == "is" || w[1] == "was") && tonic.count(headLast))
            main = std::string("C' ") + (w[1] == "is" ? "est " : "esteut ") + tonic.at(headLast);         // it is me who ...
        else if (pronHead && !tonic.count(headLast)) return false;
        else {
            GenResult m = englishToWalloon(join(0, relAt) + (quest ? "?" : "."));
            main = m.text;
            g.notes.insert(g.notes.end(), m.notes.begin(), m.notes.end());
        }
        while (!main.empty() && (main.back() == '.' || main.back() == ' ' || main.back() == '?')) main.pop_back();
        if (main.empty()) return false;
        g.text = main + clause + stop;
        return true;
    }
    if (pronHead && headLast != "he" && headLast != "she" && headLast != "they" && headLast != "those" && headLast != "one" && headLast != "ones") return false;
    if (aside || comma[end - 1]) clause += ",";
    std::string subjEn = pronHead ? (np.plural ? "They" : np.fem ? "She" : "He") : join(h, relAt);
    GenResult m = englishToWalloon(subjEn + " " + join(end, w.size()) + ".");
    std::vector<std::string> t = split(m.text, " ");
    size_t n = 1;
    if (pronHead) {
        std::string first = t[0];
        if ((first != "I" && first != "Il" && first != "Ele" && first != "Elle") || (t.size() > 1 && (t[1] == "fåt" || t[1] == "n'") && m.text.find(" fåt ") != std::string::npos)) return false;
        t[0] = np.plural ? "Les cis" : np.fem ? "Li cene" : "Li ci";
    } else {
        std::vector<std::string> ht = split(np.text, " ");
        n = ht.size();
        if (n >= t.size()) return false;
        for (size_t k = 0; k < n; ++k) if (lower(unmark(ht[k])) != lower(unmark(t[k]))) return false;
    }
    std::string text;
    for (size_t k = 0; k < t.size(); ++k) { text += (k ? " " : "") + t[k]; if (k + 1 == n) text += clause; }
    while (!text.empty() && (text.back() == '.' || text.back() == ' ')) text.pop_back();
    g.text = text + stop;
    g.notes.insert(g.notes.end(), m.notes.begin(), m.notes.end());
    return true;
}

// Names, sentence-opening words and "there is" are handled here, the clause itself by the core.
// a capital at the start of the sentence only marks a name when a verb (or "and") follows: "Paul eats", not "Absolutely certain"
static bool nameBeforeVerb(const std::string& s, size_t end) {
    size_t a = end;
    while (a < s.size() && s[a] == ' ') ++a;
    size_t b = a;
    while (b < s.size() && std::isalpha((unsigned char)s[b])) ++b;
    std::string n = lower(s.substr(a, b - a)), first = lower(s.substr(0, end));
    static const std::set<std::string> notName = {"oh", "ah", "would", "could", "will", "can", "do", "does", "did", "is", "are", "was", "were", "am", "have", "has", "had", "anyway", "somewhere", "down", "up", "eh", "hey", "well"};
    if (a == end || n.empty() || notName.count(first) || endsWith(first, "ly")) return false;
    static const std::set<std::string> aux = {"is", "was", "will", "would", "can", "could", "has", "had", "does", "did", "must", "and"};
    int t = T_PRES;
    return aux.count(n) || (!enLemma(n, t).empty() && t != T_GER && (t != T_PRES || endsWith(n, "s")));
}

static GenResult englishToWalloon(const std::string& sentenceIn) {
    // drop quotation marks and dashes that open or close dialogue
    std::string sentence;
    {
        std::u32string u = toU32(sentenceIn), o;
        for (char32_t c : u) {
            if (c == U'"' || c == U'“' || c == U'”' || c == U'«' || c == U'»' || c == U'—' || c == U'–' || c == U'…') { o += U' '; continue; }
            o += c;
        }
        sentence = trim(toU8(o));
    }
    // names: known ones (NAME rows, learned from the parallel text) and other capitalised words
    std::vector<std::string> nameWa;
    {
        std::string out, cur;
        bool first = true;
        size_t pos = 0;
        auto flush = [&]() {
            if (cur.empty()) return;
            std::string poss;
            std::string base = cur;
            if (endsWith(base, "'s") || endsWith(base, "’s")) { poss = "'s"; base = base.substr(0, base.size() - (endsWith(base, "'s") ? 2 : 4)); }
            auto nm = gNames.find(base);
            bool cap = std::isupper((unsigned char)base[0]) && base != "I" && base.find('\'') == std::string::npos;
            auto knownWord = [&](const std::string& x) {
                std::string l = lower(x);
                int tt;
                if (!bestWa(l, "n").wa.empty() || !bestWa(l, "a").wa.empty() || !enLemma(l, tt).empty() || gEnFunc.count(l)) return true;
                if (endsWith(l, "s") && !bestWa(l.substr(0, l.size() - 1), "n").wa.empty()) return true;
                return false;
            };
            static const std::set<std::string> closed = {"the", "a", "an", "this", "that", "these", "those", "my", "your", "his", "her", "its", "our", "their", "some", "no", "any",
                "you", "he", "she", "it", "we", "they", "what", "where", "when", "how", "why", "who", "which", "whose", "to", "at", "of", "from", "in", "into", "with", "for", "on", "without",
                "under", "near", "after", "before", "like", "behind", "towards", "toward", "through", "around", "against", "by", "and", "but", "or", "if", "because", "while", "there", "here", "let",
                "nobody", "nothing", "everybody", "everyone", "everything", "somebody", "someone", "something", "never", "must", "should", "might", "may", "shall", "yes", "not", "please",
                "one", "two", "three", "four", "five", "six", "seven", "eight", "nine", "ten", "many", "much", "few", "several", "both", "each", "every", "all", "most", "another", "other", "such",
                "as", "since", "until", "during", "than", "so", "too", "very", "then", "now", "once", "again", "mine", "yours", "ours", "theirs", "him", "them", "us", "me"};
            bool unknownCap = cap && !knownWord(base) && !(first && (closed.count(lower(base)) || isPluralNoun(lower(base)) || !nameBeforeVerb(sentence, pos)));
            if (nm != gNames.end() || unknownCap) {
                nameWa.push_back(nm != gNames.end() ? nm->second : base);
                out += "zzn" + std::to_string(nameWa.size() - 1) + poss;
            } else out += cur;
            cur.clear();
            first = false;
        };
        for (size_t k = 0; k < sentence.size(); ++k) {
            unsigned char ch = sentence[k];
            if (std::isalnum(ch) || ch >= 0x80 || ch == '\'') cur += (char)ch;
            else { pos = k; flush(); out += (char)ch; }
        }
        flush();
        sentence = out;
    }
    // dialogue tag: "It's clean," he said.  /  "Is it?" asked Monsieur.  ->  …, a-t i dit Monsieu
    {
        static const std::map<std::string, std::string> tagVerb = {
            {"said", "dit"}, {"says", "dit"}, {"asked", "dimandé"}, {"asks", "dimandé"}, {"answered", "respondou"}, {"replied", "respondou"},
            {"whispered", "dit tot bas"}, {"shouted", "brait"}, {"cried", "brait"}, {"called", "houkî"}, {"sighed", "sospiré"}, {"repeated", "repeté"}, {"thought", "pinsé"}, {"went on", "dit co"}, {"began", "ataké"}, {"added", "radjouté"}};
        std::string L = lower(sentence);
        for (auto& tv : tagVerb) {
            for (int order = 0; order < 2; ++order) {
                // order 0: ", said X" at the end;  order 1: ", X said" at the end
                size_t comma = L.find_last_of(",?!", L.size() >= 2 ? L.size() - 2 : 0);
                if (comma == std::string::npos || comma + 2 >= L.size()) continue;
                std::string tail = trim(L.substr(comma + 1));
                while (!tail.empty() && std::strchr(".!?", tail.back())) tail.pop_back();
                std::string who;
                if (order == 0 && tail.rfind(tv.first + " ", 0) == 0) who = trim(tail.substr(tv.first.size()));
                else if (order == 1 && endsWith(tail, " " + tv.first)) who = trim(tail.substr(0, tail.size() - tv.first.size()));
                else continue;
                // extra words after the subject ("he said again", "all smiles") are dropped
                std::string extra;
                size_t sp = who.find(' ');
                if (sp != std::string::npos && (endsWith(who, " again") || endsWith(who, " finally"))) { extra = endsWith(who, " again") ? " co" : ""; who = who.substr(0, who.rfind(' ')); }
                for (auto& x : {std::pair<const char*, const char*>{" to himself", " a lu minme"}, {" to herself", " a leye minme"}, {" to him", " a lu"}, {" to her", " a leye"}, {" politely", " polimint"}, {" softly", " doûçmint"}, {" at last", " po fini"}})
                    if (endsWith(who, x.first)) { extra += x.second; who = who.substr(0, who.size() - std::strlen(x.first)); break; }
                if (who.empty() || std::count(who.begin(), who.end(), ' ') > 2) continue;
                std::string main = trim(sentence.substr(0, comma + (L[comma] == ',' ? 0 : 1)));
                if (main.empty()) continue;
                GenResult m = englishText(main);
                std::string t = m.text;
                if (!t.empty() && t.back() == '.') t.pop_back();
                bool qm = !t.empty() && (t.back() == '?' || t.back() == '!');
                if (qm) { if (t.size() > 1 && t[t.size() - 2] == ' ') t.erase(t.size() - 2, 1); }
                std::string pron = who == "she" ? "ele" : "i";
                std::string subjNP;
                if (who != "he" && who != "she") {
                    std::vector<std::string> ww = split(who, " ");
                    for (auto& x : ww) {   // names were already replaced by markers
                        (void)x;
                    }
                    subjNP = " " + buildNP(ww, 0, ww.size(), "", m.notes, true).text;
                }
                m.text = t + (qm ? " " : ", ") + "a-t " + pron + " " + tv.second + extra + subjNP + ".";
                return finish0(m, nameWa);
            }
        }
    }
    std::string low = lower(sentence);
    {
        GenResult rg;
        static const std::set<std::string> opening = {"and", "but", "then", "so", "now", "yes", "well", "maybe", "perhaps", "suddenly", "finally"};
        if (!opening.count(low.substr(0, low.find_first_of(" ,"))) && relativeSentence(sentence, rg)) return finish0(rg, nameWa);
    }
    auto finish = [&](GenResult g) {
        for (size_t k = nameWa.size(); k-- > 0;) {
            std::string tag = "zzn" + std::to_string(k);
            for (std::string t : {tag, std::string("Z") + tag.substr(1)}) {
                size_t p;
                while ((p = g.text.find(t)) != std::string::npos) g.text.replace(p, t.size(), nameWa[k]);
            }
        }
        for (auto& n : g.notes) for (size_t k = 0; k < nameWa.size(); ++k) {
            std::string tag = "zzn" + std::to_string(k); size_t p;
            while ((p = n.find(tag)) != std::string::npos) n.replace(p, tag.size(), nameWa[k]);
        }
        return g;
    };
    // sentence-opening words: "And ...", "Now ...", "Then ...", "Yes, ..." -> translated in front
    static const std::vector<std::pair<std::string, std::string>> lead = {
        {"and then ", "et adon"}, {"and ", "et"}, {"but ", "mins"}, {"then ", "adon"}, {"so ", "ça fwait k'"}, {"now ", "asteure,"},
        {"always ", "todi"}, {"yes ", "oyi,"}, {"yes, ", "oyi,"}, {"no, ", "nonna,"}, {"oh ", "o,"}, {"oh, ", "o,"}, {"ah ", "a,"}, {"ah, ", "a,"},
        {"well ", "bén,"}, {"well, ", "bén,"}, {"maybe ", "motoit"}, {"perhaps ", "motoit"}, {"suddenly ", "tot d' on côp"},
        {"sometimes ", "des feyes"}, {"of course ", "bén seur"}, {"of course, ", "bén seur,"}, {"still ", "portant"}, {"besides ", "d' ôte pårt"},
        {"meanwhile ", "e môman"}, {"luckily ", "ureuzmint"}, {"at last ", "al fin"}, {"at last, ", "al fin,"}, {"finally ", "al fin"},
        {"me, ", "mi,"}, {"you, ", "vos,"}, {"him, ", "lu,"}, {"her, ", "leye,"}, {"moreover ", "d' ôte pårt"}, {"moreover, ", "d' ôte pårt,"}, {"anyway ", "dimeure"}, {"anyway, ", "dimeure,"}, {"there, ", "vola,"}};
    // here is / here it is -> voci
    if (low == "here it is" || low == "here it is!" || low == "here it is." || low == "here is the situation" || low == "here is the situation.") {
        GenResult r; r.text = low.find("situation") != std::string::npos ? "Voci l' sitouwåcion." : "Voci."; return finish(r);
    }
    if (low.rfind("here is ", 0) == 0 || low.rfind("here are ", 0) == 0) {
        std::string rest = low.substr(low.find(' ', 5) + 1);
        std::vector<std::string> w = split(rest, " ");
        for (auto& x : w) while (!x.empty() && std::strchr(".!?,", x.back())) x.pop_back();
        GenResult r; r.text = "Voci " + buildNP(w, 0, w.size(), "", r.notes).text + ".";
        return finish(r);
    }
    for (auto& l : lead) {
        if (low.rfind(l.first, 0) == 0 && low.size() > l.first.size() + 2) {
            std::string rest = trim(sentence.substr(l.first.size()));
            if (!rest.empty() && rest[0] == ',') rest = trim(rest.substr(1));
            GenResult r = englishToWalloon(rest);
            std::string t = r.text;
            if (!t.empty() && std::isupper((unsigned char)t[0]) && !(t.size() > 1 && t[0] == 'I' && (t[1] == ' ' || t[1] == '\''))) t[0] = (char)std::tolower((unsigned char)t[0]);
            if (!t.empty() && t[0] == 'I' && t.size() > 1 && t[1] == ' ') t[0] = 'i';
            std::string head = l.second;
            head[0] = (char)std::toupper((unsigned char)head[0]);
            r.text = head + " " + t;
            if (endsWith(l.second, "k'") && !startsVowel(t)) r.text = head.substr(0, head.size() - 2) + "ki " + t;
            return finish(r);
        }
    }
    // there is / there are / there was / there were + noun phrase -> i gn a / i gn aveut
    {
        static const std::vector<std::pair<std::string, std::string>> th = {
            {"there is ", "a"}, {"there are ", "a"}, {"there was ", "aveut"}, {"there were ", "aveut"}, {"there will be ", "årè"}, {"there would be ", "åreut"}};
        for (auto& t : th) {
            if (low.rfind(t.first, 0) != 0) continue;
            std::string rest = low.substr(t.first.size());
            std::vector<std::string> w;
            { std::string cur; for (char ch : rest) { if (std::isalnum((unsigned char)ch) || (unsigned char)ch >= 0x80 || ch == '\'' || ch == '-') cur += ch; else { if (!cur.empty()) w.push_back(cur); cur.clear(); } } if (!cur.empty()) w.push_back(cur); }
            if (w.empty()) break;
            bool neg = false;
            if (w[0] == "no") { neg = true; w[0] = "any"; }
            if (w[0] == "not") { neg = true; w.erase(w.begin()); }
            GenResult g;
            // "carrots to clean" -> des carotes a rnetyî
            std::string tail;
            for (size_t k = 1; k + 1 < w.size(); ++k) {
                int tt;
                if (w[k] == "to" && !enLemma(w[k + 1], tt).empty()) {
                    std::string v = waVerbFor(enLemma(w[k + 1], tt));
                    if (!v.empty()) {
                        tail = " a " + v;
                        if (k + 2 < w.size()) tail += " " + buildNP(w, k + 2, w.size(), "", g.notes).text;
                        w.resize(k);
                    }
                    break;
                }
            }
            std::string np;
            {   // "a dog on the table": the phrase code splits at the preposition
                static const std::set<std::string> pr = {"on", "in", "under", "near", "with", "behind", "at", "after", "before", "without"};
                bool hasPrep = false;
                for (size_t k = 2; k + 1 < w.size(); ++k) if (pr.count(w[k])) hasPrep = true;
                if (hasPrep && !neg && (w[0] == "a" || w[0] == "an" || w[0] == "some")) {
                    std::string ph;
                    for (auto& x : w) ph += (ph.empty() ? "" : " ") + x;
                    np = englishToWalloonCore(ph).text;
                    if (!np.empty() && (np.back() == '.' || std::isupper((unsigned char)np[0]))) np.clear();   // not read as a phrase
                }
            }
            if (np.empty()) np = buildNP(w, 0, w.size(), "", g.notes).text;
            np += tail;
            g.text = std::string("I gn ") + (neg ? "a pont " : t.second + " ") + np;
            if (neg && t.second != "a") g.text = std::string("I gn ") + t.second + " pont " + np;
            if (neg) { size_t p = g.text.find("pont d' "); if (p == std::string::npos) { p = g.text.find("pont "); g.text.insert(p + 5, "d' "); } }
            g.text += low.find('?') != std::string::npos ? " ?" : ".";
            return finish(g);
        }
    }
    {
        static const std::set<std::string> pron = {"i", "you", "he", "she", "we", "they"};
        size_t sp = low.find(' '), at = low.find(" and ");
        if (sp != std::string::npos && at != std::string::npos && at > sp && pron.count(low.substr(0, sp)) && low.find('?') == std::string::npos) {
            std::string l1 = low.substr(sp + 1, at - sp - 1), r1 = low.substr(at + 5);
            std::string v1 = l1.substr(0, l1.find(' ')), v2 = r1.substr(0, r1.find_first_of(" .!,"));
            int t1 = T_PRES, t2 = T_PRES;
            static const std::set<std::string> aux = {"am", "is", "are", "was", "were", "will", "would", "can", "could", "have", "has", "had", "do", "does", "did", "must", "should"};
            bool ok = !aux.count(v1) && !aux.count(v2) && !enLemma(v1, t1).empty() && !enLemma(v2, t2).empty() && t1 == t2 && t1 != T_GER;
            if (ok && t2 == T_PRES && !bestWa(v2, "n").wa.empty() && l1.find(' ') != std::string::npos) ok = false;   // "eats bread and drinks"
            if (ok) {
                GenResult a = englishToWalloonCore(sentence.substr(0, at) + ".");
                GenResult b = englishToWalloonCore(sentence.substr(0, sp) + " " + sentence.substr(at + 5));
                if (!a.text.empty() && !b.text.empty()) {
                    if (a.text.back() == '.') a.text.pop_back();
                    b.text[0] = (char)std::tolower((unsigned char)b.text[0]);
                    a.text += " et " + b.text;
                    a.notes.insert(a.notes.end(), b.notes.begin(), b.notes.end());
                    return finish(a);
                }
            }
        }
    }
    return finish(englishToWalloonCore(sentence));
}

// A line with several sentences ("No! That one is sick.") is translated one sentence at a time; whole short answers and
// greetings come from the ENPHRASE rows; a final ":" or "…" is kept.
static GenResult englishText(const std::string& line) {
    std::u32string u = toU32(line), cur;
    struct Part { std::string text; std::string mark; };
    std::vector<Part> parts;
    auto isMark = [](char32_t c) { return c == U'.' || c == U'!' || c == U'?' || c == U'…' || c == U':' || c == U';'; };
    auto flush = [&](const std::string& m) { std::string t = trim(toU8(cur)); bool word = false; for (char32_t c : cur) if (isVowelCp(c) || (c >= U'a' && c <= U'z') || (c >= U'A' && c <= U'Z') || (c >= U'0' && c <= U'9')) word = true; if (word) parts.push_back({t, m}); cur.clear(); };
    for (size_t i = 0; i < u.size(); ++i) {
        if (!isMark(u[i])) { cur += u[i]; continue; }
        size_t e = i;
        std::u32string m;
        while (e < u.size() && isMark(u[e])) m += u[e++];
        size_t n = e;
        while (n < u.size() && (u[n] == U'"' || u[n] == U'”' || u[n] == U'»' || u[n] == U')')) ++n;
        size_t q = n;
        while (q < u.size() && (u[q] == U' ' || u[q] == U'—' || u[q] == U'–' || u[q] == U'"' || u[q] == U'“' || u[q] == U'«' || u[q] == U'(')) ++q;
        std::u32string word;                                            // Mr. Smith, J. Smith: not the end of a sentence
        for (size_t k = i; k-- > 0 && ((u[k] >= U'a' && u[k] <= U'z') || (u[k] >= U'A' && u[k] <= U'Z'));) word.insert(word.begin(), u[k]);
        bool abbr = m == U"." && (word == U"Mr" || word == U"Mrs" || word == U"Dr" || word == U"St" || (word.size() == 1 && word != U"I"));
        bool upper = q < u.size() && ((u[q] >= U'A' && u[q] <= U'Z') || (u[q] >= 0xC0 && u[q] <= 0xDE));
        bool dots = m.find(U"...") != std::u32string::npos || m.find(U'…') != std::u32string::npos;
        bool end = q >= u.size() || (dots && q > e) || (q > e && upper && !abbr) || m == U":" || m == U";";
        if (q < u.size() && u[i] == U':' && e == i + 1 && i > 0 && u[i - 1] >= U'0' && u[i - 1] <= U'9') end = false;     // 7:40
        cur += m;
        if (end) { flush(toU8(m)); i = (q >= u.size() ? u.size() : n) - 1; }
        else i = e - 1;
    }
    flush("");
    // two sentences joined by a comma ("it's not a sheep, it's a ram", "he blushed, and I ..."): one after the other
    for (size_t k = 0; k < parts.size(); ++k) {
        static const std::set<std::string> pron = {"i", "it", "he", "she", "we", "they", "you", "it's", "i'm", "he's", "she's", "you're", "they're", "we're", "i'll", "i've"},
            sub = {"if", "when", "as", "since", "because", "where", "while", "after", "before", "once", "until", "although", "in", "on", "at", "for", "like", "without", "with", "whoever", "whether", "who", "what", "how", "why"},
            tags = {"said", "says", "asked", "answered", "replied", "cried", "thought", "added", "repeated", "went", "shouted", "whispered", "called", "began", "told"};
        std::string t = parts[k].text, L = lower(t);
        if (parts[k].mark.find('?') != std::string::npos) continue;
        for (size_t c = L.find(", "); c != std::string::npos; c = L.find(", ", c + 2)) {
            std::string a = L.substr(0, c), b = L.substr(c + 2);
            auto aw = split(a, " "), bw = split(b, " ");
            size_t n = !bw.empty() && (bw[0] == "and" || bw[0] == "but") ? 1 : 0;
            std::string first = aw.empty() ? "" : aw[0];
            while (!first.empty() && !std::isalpha((unsigned char)first[0])) first.erase(0, 1);
            if (bw.size() < n + 2 || !pron.count(bw[n]) || tags.count(bw[n + 1]) || sub.count(first) || aw.size() < 3 || a.find(" if ") != std::string::npos || (aw.size() > 1 && sub.count(aw[1]))) continue;
            parts.insert(parts.begin() + k + 1, Part{trim(t.substr(c + 2)), parts[k].mark});
            parts[k] = Part{t.substr(0, c), ","};
            break;
        }
    }
    GenResult all;
    for (auto& p : parts) {
        std::string k;
        for (char32_t c : toU32(lower(p.text))) if (!(isMark(c) || c == U'"' || c == U'“' || c == U'”' || c == U'«' || c == U'»' || c == U'—' || c == U'–' || c == U',' || c == U'(' || c == U')')) k += toU8(std::u32string(1, c));
        for (size_t x; (x = k.find("’")) != std::string::npos;) k.replace(x, std::string("’").size(), "'");
        k = trim(k);
        GenResult g;
        auto ph = gEnPhrase.find(k);
        if (ph != gEnPhrase.end()) { g.text = ph->second + (p.mark.empty() ? "." : p.mark[0] == '!' || p.mark[0] == '?' ? " " + p.mark : p.mark); g.text = toU8([&] { auto f = toU32(g.text); if (f[0] < 128) f[0] = std::toupper((int)f[0]); else if (f[0] >= 0xE0 && f[0] <= 0xFE) f[0] -= 0x20; return f; }()); }
        else {
            bool keep = p.mark == ":" || p.mark == ";" || p.mark == "…" || p.mark == "...";
            std::string t = p.text;
            if (keep) t = t.substr(0, t.size() - p.mark.size());
            g = englishToWalloon(t);
            if (keep) { while (!g.text.empty() && (g.text.back() == '.' || g.text.back() == ' ')) g.text.pop_back(); g.text += p.mark == ":" || p.mark == ";" ? " " + p.mark : p.mark; }
        }
        if (g.text.empty()) continue;
        if (p.mark == ",") { while (!g.text.empty() && (g.text.back() == '.' || g.text.back() == ' ' || g.text.back() == '!')) g.text.pop_back(); g.text += ","; }
        if (!all.text.empty() && (all.text.back() == ',' || all.text.back() == ';') && g.text.rfind("Zande", 0) != 0) {
            auto f = toU32(g.text); if (f[0] < 128) f[0] = std::tolower((int)f[0]); else if (f[0] >= 0xC0 && f[0] <= 0xDE) f[0] += 0x20; g.text = toU8(f);
        }
        all.text += (all.text.empty() ? "" : " ") + g.text;
        all.notes.insert(all.notes.end(), g.notes.begin(), g.notes.end());
    }
    return all;
}

// rifondou sentence (with marks) -> Namur spelling: function words, hyphen links
// (nos-avans, lès-èfants, c'è-st-on) and closed-up apostrophes (dj'a, l'abîye).
static std::string namurSentence(const std::string& raw) {
    // there is: i gn a / aveut / årè / åreut -> i-gn-a, i-gn-aveûve, i-gn-aurè, i-gn-aureûve
    std::string text = raw;
    static const std::vector<std::pair<std::string, std::string>> gn = {
        {"I gn aveut ", "aveûve"}, {"I gn a ", "a"}, {"I gn årè ", "aurè"}, {"I gn åreut ", "aureûve"}};
    for (auto& p : gn) if (text.rfind(p.first, 0) == 0) { text = namurMark("i", "i-gn-" + p.second) + " " + text.substr(p.first.size()); break; }
    std::vector<std::string> t = split(text, " "), o;
    bool cap = !raw.empty() && std::isupper((unsigned char)raw[0]);
    for (size_t i = 0; i < t.size(); ++i) {
        std::string x = t[i], tail, y;
        if (x.empty()) continue;
        size_t m = x.find('\x01');
        if (m != std::string::npos) {
            size_t e = x.find('\x02', m);
            y = gNamurOut[std::stoul(x.substr(m + 1, e - m - 1))];
            tail = x.substr(e + 1);
        } else {
            while (!x.empty() && std::strchr(".?!,;:", x.back())) { tail.insert(tail.begin(), x.back()); x.pop_back(); }
            std::string l = lower(x);
            if (x.empty()) y = "";
            else if (x[0] == '[') y = x;
            else if (l == "est" && i + 1 < t.size() && t[i + 1] == "ç'") y = "est";
            else if (gNamurWords.count(l)) y = gNamurWords.at(l);
            else if (l.size() > 2 && l.back() == 's' && gNamurWords.count(l.substr(0, l.size() - 1))) y = pluralWa(gNamurWords.at(l.substr(0, l.size() - 1)));
            else if (i && std::isupper((unsigned char)x[0])) y = x;               // a name
            else y = toNamur(x);
        }
        if (i && (y == "ci" || y == "la" || y == "là") && m == std::string::npos && !o.empty() &&
            (tail.size() || i + 1 == t.size() || (t[i - 1].find('\x01') != std::string::npos))) {   // ci tchin-ci
            if (o.size() > 1) { o.back() += "-" + (y == "la" ? std::string("là") : y) + tail; continue; }
        }
        for (auto& p : split(y, " ")) o.push_back(p);
        if (o.empty()) o.push_back("");
        o.back() += tail;
    }
    static const std::set<std::string> link = {"nos", "vos", "lès", "dès", "mès", "tès", "sès", "cès", "aus", "deûs", "leûs"};
    std::string s;
    for (size_t i = 0; i < o.size(); ++i) {
        std::string x = o[i];
        std::string nx = i + 1 < o.size() ? o[i + 1] : "";
        bool v = !nx.empty() && startsVowel(nx) && nx[0] != 'y' && nx[0] != 'Y';
        std::string sep = i + 1 < o.size() ? " " : "";
        if (v && link.count(x)) sep = "-";
        else if (v && x == "èst") { x = "è-st"; sep = "-"; }
        else if (v && (x == "on" || x == "one")) x = "on'";
        else if (v && x == "ci") { x = "ç'"; sep = "-t-"; }
        else if (v && x.back() == '\'' && !endsWith(x, "n.n'")) sep = "";
        s += x + sep;
    }
    if (cap && !s.empty()) {
        std::u32string u = toU32(s);
        if (u[0] >= 0xE0 && u[0] <= 0xFE) u[0] -= 0x20; else if (u[0] < 128) u[0] = (char32_t)std::toupper((int)u[0]);
        s = toU8(u);
    }
    return s;
}

static GenResult englishToWalloonCore(const std::string& sentence) {
    GenResult g;
    // tokenise + expand contractions
    std::string s = lower(sentence);
    bool question = s.find('?') != std::string::npos;
    std::vector<std::pair<std::string, std::string>> con = {
        {"won't", "will not"}, {"can't", "can not"}, {"cannot", "can not"}, {"n't", " not"}, {"i'm", "i am"},
        {"you're", "you are"}, {"we're", "we are"}, {"they're", "they are"}, {"it's", "it is"}, {"he's", "he is"},
        {"she's", "she is"}, {"how's", "how is"}, {"what's", "what is"}, {"where's", "where is"}, {"that's", "that is"},
        {"who's", "who is"}, {"here's", "here is"}, {"'ll", " will"}, {"'ve", " have"}, {"'d", " would"}, {"’", "'"}};
    for (auto& c : con) { size_t p; while ((p = s.find(c.first)) != std::string::npos) s.replace(p, c.first.size(), c.second); }
    std::vector<std::string> w;
    {
        std::string cur;
        for (char ch : s) {
            if (std::isalnum((unsigned char)ch) || (unsigned char)ch >= 0x80 || ch == '-' || ch == '\'') cur += ch;
            else { if (!cur.empty()) w.push_back(cur); cur.clear(); }
        }
        if (!cur.empty()) w.push_back(cur);
    }
    if (w.empty()) return g;
    // "a lot of", "a few", "too much"
    for (size_t k = 0; k < w.size(); ++k) {
        if (k + 2 < w.size() && w[k] == "a" && w[k + 1] == "lot" && w[k + 2] == "of") { w[k] = "many"; w.erase(w.begin() + k + 1, w.begin() + k + 3); }
        else if (k + 1 < w.size() && (w[k] == "lots" && w[k + 1] == "of")) { w[k] = "many"; w.erase(w.begin() + k + 1); }
        else if (k + 1 < w.size() && w[k] == "a" && w[k + 1] == "few") w.erase(w.begin() + k);
        else if (k + 1 < w.size() && w[k] == "too" && (w[k + 1] == "much" || w[k + 1] == "many")) { w[k] = k + 2 < w.size() ? "toomany" : "toomuch"; w.erase(w.begin() + k + 1); }
    }

    if (!question && w.size() >= 3) {
        static const std::set<std::string> times = {"yesterday", "today", "tomorrow", "tonight", "often"};
        static const std::set<std::string> pron = {"i", "he", "she", "we", "they"};
        std::string front;
        size_t cut = timePhrase(w, 0, front);
        if (!cut && times.count(w[0]) && gEnFunc.count(w[0])) { cut = 1; front = gEnFunc[w[0]]; }
        if (!cut && enPreps().count(w[0]) && w[0] != "like") {
            size_t comma = s.find(','), n = 0;
            if (comma != std::string::npos) { bool in = false; for (size_t k = 0; k < comma; ++k) { bool sp = s[k] == ' '; if (!sp && !in) ++n; in = !sp; } }
            for (size_t k = 2; k < w.size() && !n; ++k) if (pron.count(w[k])) n = k;
            bool verbIn = n < 2 || n + 1 >= w.size();
            int tt;
            for (size_t k = 1; k < n && k < w.size(); ++k) if (verbStarts(w, 0, k) && bestWa(w[k], "n").wa.empty()) verbIn = true;
            if (!verbIn) { front = phraseChain(w, 1, n, enPreps().at(w[0]), g.notes, false).text; cut = n; }
            (void)tt;
        }
        if (cut && cut + 1 < w.size()) {
            std::string rest;
            for (size_t k = cut; k < w.size(); ++k) rest += (rest.empty() ? "" : " ") + w[k];
            if (sentence.find('!') != std::string::npos) rest += "!";
            GenResult r = englishToWalloonCore(rest);
            if (!r.text.empty()) {
                if (r.text[0] < 0x7f && r.text.rfind("Zzn", 0) != 0) r.text[0] = (char)std::tolower((unsigned char)r.text[0]);
                std::u32string fu = toU32(front);
                if (!fu.empty()) fu[0] = (fu[0] >= 0xE0 && fu[0] <= 0xFE) ? fu[0] - 0x20 : fu[0] < 128 ? (char32_t)std::toupper((int)fu[0]) : fu[0];
                r.text = toU8(fu) + ", " + r.text;
                r.notes.insert(r.notes.begin(), g.notes.begin(), g.notes.end());
                return r;
            }
        }
    }
    // "the dog barks and the cat sleeps", "he ate but I slept": two clauses, translated one by one
    for (size_t k = 2; !question && k + 2 < w.size(); ++k) {
        static const std::map<std::string, std::string> joint = {{"and", " et "}, {"but", ", mins "}, {"while", " dismetant ki "}, {"because", " paski "}, {"when", " cwand "}};
        if (!joint.count(w[k])) continue;
        static const std::set<std::string> pron = {"i", "he", "she", "we", "they", "you", "it"};
        static const std::set<std::string> det = {"the", "a", "an", "this", "that", "these", "those", "my", "your", "his", "her", "its", "our", "their", "some"};
        static const std::set<std::string> aux = {"am", "is", "are", "was", "were", "will", "would", "can", "could", "have", "has", "had", "do", "does", "did", "must"};
        auto hasVerb = [&](size_t a, size_t b) {
            int tt;
            for (size_t m = a + 1; m < b; ++m)
                if (aux.count(w[m]) || (verbStarts(w, a, m) && !enLemma(w[m], tt).empty() && tt != T_GER) || (m == a + 1 && pron.count(w[a]) && !enLemma(w[m], tt).empty())) return true;
            return false;
        };
        bool start = pron.count(w[k + 1]) || det.count(w[k + 1]) || w[k + 1].rfind("zzn", 0) == 0 || isPluralNoun(w[k + 1]);
        if (!start || !hasVerb(0, k) || !hasVerb(k + 1, w.size())) continue;
        std::string l, r;
        for (size_t m = 0; m < k; ++m) l += (m ? " " : "") + w[m];
        for (size_t m = k + 1; m < w.size(); ++m) r += (r.empty() ? "" : " ") + w[m];
        GenResult a = englishToWalloonCore(l), b = englishToWalloonCore(r);
        if (a.text.empty() || b.text.empty()) break;
        while (!a.text.empty() && (a.text.back() == '.' || a.text.back() == ' ')) a.text.pop_back();
        if ((unsigned char)b.text[0] < 0x80 && b.text.rfind("Zzn", 0) != 0) b.text[0] = (char)std::tolower((unsigned char)b.text[0]);
        if (b.text.back() != '.' && b.text.back() != '!') b.text += ".";
        std::string j = joint.at(w[k]);
        if (endsWith(j, "ki ") && startsVowel(b.text)) j = j.substr(0, j.size() - 2) + "' ";       // dismetant k' il ...
        a.text += j + b.text;
        a.notes.insert(a.notes.end(), b.notes.begin(), b.notes.end());
        return a;
    }
    for (size_t k = 1; k < w.size(); ++k) {
        std::string t;
        size_t n = timePhrase(w, k, t);
        if (n) { gLits.push_back(t); w[k] = "@t" + std::to_string(gLits.size() - 1); w.erase(w.begin() + k + 1, w.begin() + k + n); }
    }

    static const std::map<std::string, std::pair<int, std::string>> subj = {
        {"i", {0, "dji"}}, {"you", {4, "vos"}}, {"he", {2, "i"}}, {"she", {2, "ele"}}, {"it", {2, "i"}},
        {"we", {3, "nos"}}, {"they", {5, "i"}}};
    if (w.size() >= 4 && w[0] == "what" && (w[1] == "does" || w[1] == "do") && w.back() == "mean") {          // what does X mean -> cwè çki X vout dire
        std::vector<std::string> m(w.begin() + 2, w.end() - 1);
        std::string who = m.size() == 1 && subj.count(m[0]) ? subj.at(m[0]).second : m.size() == 1 && m[0] == "that" ? "ça" : m.size() == 1 && m[0] == "this" ? "çouci" : "";
        int p = m.size() == 1 && subj.count(m[0]) ? subj.at(m[0]).first : 2;
        if (who.empty()) { NP np = phraseChain(m, 0, m.size(), "", g.notes, true); who = np.text; if (np.plural) p = 5; }
        std::vector<std::string> q = {"cwè", "ç'", "ki", who, conjugate("voleur").f[0][p], "dire"};
        g.text = elide(q) + " ?";
        g.text[0] = 'C';
        return g;
    }
    // object pronouns before the verb ('@' = clitic, resolved in elide: djel voe, dji m' voe)
    static const std::map<std::string, std::string> objPro = {
        {"me", "@mi"}, {"you", "@vos"}, {"him", "@el"}, {"her", "@el"}, {"it", "@el"}, {"us", "@nos"}, {"them", "@les"}};
    static const std::map<std::string, std::string> datPro = {
        {"me", "@mi"}, {"you", "@vos"}, {"him", "@lî"}, {"her", "@lî"}, {"it", "@lî"}, {"us", "@nos"}, {"them", "@lzî"}};
    // stressed forms after a preposition: avou mi, po lu, avou leye, a zels
    static const std::map<std::string, std::string> tonic = {
        {"me", "mi"}, {"you", "vos"}, {"him", "lu"}, {"her", "leye"}, {"it", "lu"}, {"us", "nos"}, {"them", "zels"},
        {"myself", "mi minme"}, {"himself", "lu minme"}, {"herself", "leye minme"}, {"yourself", "vos minme"}, {"themselves", "zels minmes"}, {"ourselves", "nos minmes"}};
    static const std::map<std::string, std::string> possPro = {
        {"mine", "da mi"}, {"yours", "da vos"}, {"his", "da lu"}, {"hers", "da leye"}, {"ours", "da nos"}, {"theirs", "da zels"}};
    static const std::set<std::string> dativeVerbs = {
        "give", "tell", "say", "send", "show", "write", "bring", "lend", "sell", "offer", "ask", "talk", "speak", "answer",
        "explain", "pay", "read", "sing", "promise", "teach", "buy", "make"};
    static const std::map<std::string, std::string> whWords = {
        {"what", "cwè"}, {"where", "wice"}, {"when", "cwand"}, {"how", "comint"}, {"why", "pocwè"}, {"who", "kî"}};
    const auto& preps = enPreps();
    static const std::set<std::string> dets = {"the", "a", "an", "this", "that", "these", "those", "my", "your", "his", "her", "its", "our", "their", "some", "no", "any"};

    // ── "What happiness!" / "What a mess!" -> Ké bouneur ! / Kéne pagaye !
    if (w.size() >= 2 && w.size() <= 4 && w[0] == "what" && sentence.find('!') != std::string::npos) {
        size_t a = (w[1] == "a" || w[1] == "an") ? 2 : 1;
        bool verbless = true;
        int tt;
        for (size_t k = a; k < w.size(); ++k) if (!enLemma(w[k], tt).empty() && bestWa(w[k], "n").wa.empty()) verbless = false;
        if (verbless && a < w.size()) {
            NP np = buildNP(w, a, w.size(), "", g.notes);
            std::string t = np.text;
            for (const char* d : {"do ", "del ", "des ", "on ", "èn ", "ene "}) if (t.rfind(d, 0) == 0) { t = t.substr(std::strlen(d)); break; }
            if (t.rfind("di l' ", 0) == 0) t = t.substr(6);
            g.text = std::string(np.fem ? "Kéne " : "Ké ") + t + " !";
            return g;
        }
    }
    // ── age: "my son is six" -> mi fi a shijh ans
    {
        static const std::map<std::string, std::string> num = {{"two", "deus"}, {"three", "troes"}, {"four", "cwate"}, {"five", "cénk"}, {"six", "shijh"},
            {"seven", "set"}, {"eight", "ût"}, {"nine", "noûf"}, {"ten", "dijh"}, {"eleven", "onze"}, {"twelve", "doze"}, {"fourteen", "cwatoize"}, {"twenty", "vint"}};
        for (size_t k = 1; k + 1 < w.size(); ++k) {
            if ((w[k] == "is" || w[k] == "was" || w[k] == "am" || w[k] == "are") && num.count(w[k + 1]) &&
                (k + 2 == w.size() || (k + 4 == w.size() && w[k + 2] == "years" && w[k + 3] == "old"))) {
                std::vector<std::string> head(w.begin(), w.begin() + k);
                head.push_back(w[k] == "was" ? "had" : (w[k] == "am" ? "have" : (w[k] == "are" ? "have" : "has")));
                std::string l2;
                for (auto& x : head) l2 += (l2.empty() ? "" : " ") + x;
                GenResult r = englishToWalloonCore(l2 + (sentence.find('!') != std::string::npos ? "!" : ""));
                std::string t = r.text;
                char end = t.empty() ? '.' : t.back();
                while (!t.empty() && (t.back() == '.' || t.back() == '!' || t.back() == ' ')) t.pop_back();
                r.text = t + " " + num.at(w[k + 1]) + " ans" + (end == '!' ? " !" : ".");
                return r;
            }
        }
    }
    // ── phrases without a verb: "the dogs", "some bread", "with me", "for him"
    {
        static const std::set<std::string> auxes = {"do", "does", "did", "will", "would", "can", "could", "am", "is", "are", "was", "were",
                                                    "have", "has", "had", "must", "should", "let", "let's"};
        bool anyAux = false, anySubj = false;
        for (auto& x : w) { if (auxes.count(x)) anyAux = true; if (subj.count(x) && x != "you" && x != "it") anySubj = true; }
        if (!anyAux && !anySubj && preps.count(w[0])) {
            std::string pr = preps.at(w[0]);
            if (w.size() == 2 && tonic.count(w[1])) { g.text = pr + " " + tonic.at(w[1]); return g; }
            int tt;
            bool verbAfter = false;
            for (size_t k = 1; k < w.size(); ++k) if (!dets.count(w[k]) && !enLemma(w[k], tt).empty() && bestWa(w[k], "n").wa.empty() && bestWa(w[k], "a").wa.empty()) verbAfter = true;
            if (!verbAfter) { g.text = phraseChain(w, 1, w.size(), pr, g.notes, false).text; return g; }
        }
        if (!anyAux && !anySubj && dets.count(w[0]) && w[0] != "no") {
            int tt;
            bool verbAfter = false;
            for (size_t k = 1; k < w.size(); ++k)
                if (k > 1 && ((!enLemma(w[k], tt).empty() && bestWa(w[k], "a").wa.empty()) || verbStarts(w, 0, k))) { verbAfter = true; break; }
            if (!verbAfter) {
                // split at prepositions: "the children of the village" -> les efants do viyaedje
                std::vector<std::string> parts;
                size_t a = 0;
                std::string pr;
                for (size_t k = 0; k <= w.size(); ++k) {
                    if (k == w.size() || (k > a && preps.count(w[k]))) {
                        if (k > a) parts.push_back(buildNP(w, a, k, pr, g.notes).text);
                        if (k < w.size()) { pr = preps.at(w[k]); a = k + 1; }
                    }
                }
                std::string t;
                for (auto& p : parts) t += (t.empty() ? "" : " ") + p;
                g.text = t;
                return g;
            }
        }
    }

    // ── "X wants Y to sing" -> X vout ki Y tchantèxhe;  "I must sing" / "I have to sing" -> i fåt ki dji tchante
    {
        auto subjFormOf = [&](const std::string& x, int& p) -> std::string {
            static const std::map<std::string, std::pair<int, std::string>> as = {
                {"me", {0, "dji"}}, {"you", {4, "vos"}}, {"him", {2, "i"}}, {"her", {2, "ele"}}, {"it", {2, "i"}}, {"us", {3, "nos"}}, {"them", {5, "i"}}};
            auto it = as.find(x); if (it == as.end()) return ""; p = it->second.first; return it->second.second;
        };
        auto subjunctiveClause = [&](const std::string& subjWaX, int px, size_t vpos, bool negX) -> std::string {
            int tt;
            std::string base = enLemma(w[vpos], tt);
            std::string inf = waVerbFor(base);
            if (inf.empty()) return "";
            bool away = base == "leave" && (vpos + 1 >= w.size() || preps.count(w[vpos + 1]) || isLit(w[vpos + 1]) || gEnFunc.count(w[vpos + 1]));
            if (away) inf = "aler";                                        // I must leave -> i fåt ki dji m' end våye
            bool refl = inf.rfind("si ", 0) == 0;
            if (refl) inf = inf.substr(3);
            static const char* rf[6] = {"@mi", "@ti", "@si", "@nos", "@vos", "@si"};
            Verb v = conjugate(inf);
            std::string form = v.subj.size() == 6 ? v.subj[px] : (v.f[0].size() == 6 ? v.f[0][px] : inf);
            std::vector<std::string> o = {"ki", subjWaX};
            if (away || refl) o.push_back(rf[px]);
            if (away) o.push_back("end");
            size_t k = vpos + 1;
            std::vector<std::string> cl;
            if (k < w.size() && objPro.count(w[k])) { o.push_back(objPro.at(w[k])); ++k; }
            if (negX) o.push_back("n'");
            o.push_back(vform(form, inf, T_SUBJ, px));
            if (negX) o.push_back("nén");
            if (k < w.size()) {
                size_t j = k; std::string pr;
                if (preps.count(w[j])) { pr = preps.at(w[j]); ++j; }
                if (j < w.size()) o.push_back(j + 1 == w.size() && tonic.count(w[j]) && !pr.empty() ? pr + " " + tonic.at(w[j]) : phraseChain(w, j, w.size(), pr, g.notes, false).text);
            }
            return elide(o);
        };
        if (w.size() >= 3 && subj.count(w[0])) {
            int p0 = subj.at(w[0]).first;
            std::string s0 = subj.at(w[0]).second;
            size_t k = 1;
            bool negM = false;
            // must / have to / has to
            bool must = false;
            if (w[k] == "must") { must = true; ++k; }
            else if ((w[k] == "have" || w[k] == "has") && k + 1 < w.size() && w[k + 1] == "to") { must = true; k += 2; }
            if (must && k < w.size() && w[k] == "not") { negM = true; ++k; }
            int tt;
            if (must && k < w.size() && !enLemma(w[k], tt).empty()) {
                std::string cl = subjunctiveClause(s0, p0, k, false);
                if (!cl.empty()) {
                    g.text = std::string(negM ? "I n' fåt nén " : "I fåt ") + cl + (question ? " ?" : ".");
                    return g;
                }
            }
            // want(s) + object + to + verb
            k = 1;
            if (w[k] == "do" || w[k] == "does") { if (k + 1 < w.size() && w[k + 1] == "not") { negM = true; k += 2; } }
            if (k < w.size() && (w[k] == "want" || w[k] == "wants" || w[k] == "wanted")) {
                bool past = w[k] == "wanted";
                size_t to = k + 1;
                while (to < w.size() && w[to] != "to") ++to;
                if (to > k + 1 && to + 1 < w.size() && !enLemma(w[to + 1], tt).empty()) {
                    int px = 2;
                    std::string sx = subjFormOf(w[k + 1], px);
                    if (sx.empty()) { NP np = buildNP(w, k + 1, to, "", g.notes, true); sx = np.text; px = np.plural ? 5 : 2; }
                    std::string cl = subjunctiveClause(sx, px, to + 1, false);
                    if (!cl.empty()) {
                        Verb vol = conjugate("voleur");
                        std::vector<std::string> o = {s0};
                        if (negM) o.push_back("n'");
                        o.push_back(vform(past ? vol.f[1][p0] : vol.f[0][p0], "voleur", past ? T_IMPF : T_PRES, p0));
                        if (negM) o.push_back("nén");
                        g.text = elide(o) + " " + cl + (question ? " ?" : ".");
                        g.text[0] = (char)std::toupper((unsigned char)g.text[0]);
                        return g;
                    }
                }
            }
        }
    }

    // "the children must sleep" / "Marie has to sleep" -> i fåt ki les efants doirmexhe
    for (size_t k = 1; !question && k + 1 < w.size(); ++k) {
        bool hasTo = (w[k] == "has" || w[k] == "have") && w[k + 1] == "to";
        if (w[k] != "must" && !hasTo) continue;
        if (k == 1 && (subj.count(w[0]) || w[0] == "nobody")) break;
        size_t v = k + (hasTo ? 2 : 1);
        bool negM = v < w.size() && w[v] == "not";
        if (negM) ++v;
        int tt;
        if (v >= w.size() || enLemma(w[v], tt).empty() || w[v] == "be" || w[v] == "have") break;
        std::string inf = waVerbFor(enLemma(w[v], tt));
        if (inf.empty() || inf.find(' ') != std::string::npos) break;
        NP np = w[0].rfind("zzn", 0) == 0 && k == 1 ? NP() : phraseChain(w, 0, k, "", g.notes, true);
        if (np.text.empty()) np.text = w[0];
        int p = np.plural ? 5 : 2;
        Verb vb = conjugate(inf);
        std::vector<std::string> o = {"ki", np.text};
        size_t r = v + 1;
        if (r < w.size() && objPro.count(w[r])) { o.push_back(objPro.at(w[r])); ++r; }
        o.push_back(vform(vb.subj.size() == 6 ? vb.subj[p] : inf, inf, T_SUBJ, p));
        if (r < w.size()) o.push_back(phraseChain(w, r, w.size(), "", g.notes, false).text);
        g.text = std::string(negM ? "I n' fåt nén " : "I fåt ") + elide(o) + ".";
        return g;
    }

    // imperative: "sing!", "don't sing", "let's sing"
    {
        size_t k = 0;
        bool negI = false, letUs = false;
        if (w.size() >= 2 && w[0] == "do" && w[1] == "not") { negI = true; k = 2; }
        if (w.size() >= 2 && w[0] == "let" && (w[1] == "us" || w[1] == "'s" || w[1] == "s")) { letUs = true; k = 2; }
        if (w.size() >= 1 && w[0] == "let's") { letUs = true; k = 1; }
        int tt;
        bool exclaim = sentence.find('!') != std::string::npos;
        auto nounPos = [&](const std::string& x) { std::string p = bestWa(x, "n").pos; return p == "m" || p == "f"; };
        static const std::set<std::string> afterImp = {"at", "here", "there", "in", "out", "up", "down", "back", "me", "him", "her", "it", "us", "them",
                                                       "the", "a", "an", "this", "that", "my", "your", "to", "on", "off", "away", "over"};
        static const std::set<std::string> notImp = {"is", "are", "am", "was", "were", "do", "does", "did", "have", "has", "had", "will", "would",
                                                     "can", "could", "shall", "should", "must", "may", "might", "be"};
        bool impShape = k == 0 && w.size() >= 2 && afterImp.count(w[1]) && !(subj.count(w[0])) && !notImp.count(w[0]);
        if (k < w.size() && !subj.count(w[k]) && !enLemma(w[k], tt).empty() && tt == T_PRES && (exclaim || negI || letUs || impShape) &&
            (!nounPos(w[k]) || impShape)) {
            std::string ib = enLemma(w[k], tt);
            if (k + 1 < w.size() && gEnVerb.count(ib + " " + w[k + 1])) { ib += " " + w[k + 1]; w.erase(w.begin() + k + 1); }   // look at, come back
            std::string inf = waVerbFor(ib);
            std::string impRest;
            if (inf.find(' ') != std::string::npos && inf.rfind("si ", 0) != 0) { impRest = inf.substr(inf.find(' ') + 1); inf = inf.substr(0, inf.find(' ')); }
            bool refl = inf.rfind("si ", 0) == 0;
            if (refl) inf = inf.substr(3);
            if (!inf.empty()) {
                Verb v = conjugate(inf);
                int p = letUs ? 3 : 4;
                std::vector<std::string> out;
                if (negI) out.push_back("ni");
                size_t verbAt = out.size();
                out.push_back(v.f[0].size() == 6 ? vform(v.f[0][p], inf, T_PRES, p) : inf);
                if (negI) out.push_back("nén");
                size_t r = k + 1;
                // pronouns follow the imperative: dinez mel (give it to me), dinez mi li pwin, tchantez l'
                static const std::map<std::string, std::string> postDat = {{"me", "mi"}, {"him", "lî"}, {"her", "lî"}, {"us", "nos"}, {"them", "lzî"}};
                static const std::map<std::string, std::string> postDir = {{"me", "mi"}, {"him", "l'"}, {"her", "l'"}, {"it", "l'"}, {"us", "nos"}, {"them", "les"}};
                if (r < w.size() && postDir.count(w[r])) {
                    std::string base = enLemma(w[k], tt);
                    if ((w[r] == "it" || w[r] == "them") && r + 2 < w.size() + 0 && r + 2 <= w.size() - 1 && w[r + 1] == "to" && postDat.count(w[r + 2])) {
                        std::string d = postDat.at(w[r + 2]);
                        out.push_back(d == "mi" ? "mel" : d == "nos" ? "nos l'" : d);   // dinez mel, dijhoz nos l', dinez lî
                        r += 3;
                    } else if (r + 1 < w.size() && dativeVerbs.count(base) && postDat.count(w[r])) {
                        out.push_back(postDat.at(w[r])); ++r;
                    } else { out.push_back(postDir.at(w[r])); ++r; }
                }
                // negative command: the pronoun goes back before the verb (ni lî dinez nén)
                if (negI && out.size() > verbAt + 2) { std::string pr = out[verbAt + 2]; out.erase(out.begin() + verbAt + 2); out.insert(out.begin() + verbAt, pr == "mel" ? "mel" : pr); }
                if (refl) { if (negI) out.insert(out.begin() + verbAt, letUs ? "nos" : "vos"); else out.push_back(letUs ? "nos" : "vos"); }
                if (!impRest.empty()) out.push_back(impRest);
                if (r < w.size() && (w[r] == "that" || w[r] == "this") && r + 1 == w.size()) { out.push_back(w[r] == "that" ? "çoula" : "çouci"); r = w.size(); }
                if (r < w.size() && w[r] == "here" && r + 1 == w.size()) { out.push_back("vaici"); r = w.size(); }
                if (r < w.size()) out.push_back(phraseChain(w, r, w.size(), "", g.notes, false).text);
                g.text = elide(out);
                if (!g.text.empty()) g.text[0] = (char)std::toupper((unsigned char)g.text[0]);
                g.text += " !";
                return g;
            }
        }
    }
    // negative words (reference negation: ni ... nén / rén / måy / pus; nén d' + noun)
    std::string negWord = "nén";
    bool negPre = false;
    for (size_t k = 0; k < w.size(); ++k) {
        if (w[k] == "never") { negPre = true; negWord = "måy"; w.erase(w.begin() + k); --k; continue; }
        if (w[k] == "nothing" || (w[k] == "anything" && negWord == "nén")) { if (w[k] == "nothing") negPre = true; negWord = "rén"; w.erase(w.begin() + k); --k; continue; }
        if (w[k] == "anymore") { negWord = "pus"; w.erase(w.begin() + k); --k; continue; }
        if (k + 1 < w.size() && ((w[k] == "any" && w[k + 1] == "more") || (w[k] == "no" && w[k + 1] == "longer"))) {
            if (w[k] == "no") negPre = true;
            negWord = "pus"; w.erase(w.begin() + k, w.begin() + k + 2); --k; continue;
        }
        if (w[k] == "no" && k > 0) negPre = true;                     // "I have no bread" -> nén d' pwin
        if (w[k] == "yet" && k > 0) { negWord = "nén co"; w.erase(w.begin() + k); --k; continue; }   // not yet -> nén co
    }
    if (w.empty()) return g;
    bool nobody = false;
    if (w[0] == "nobody" || w[0] == "nothing" || (w.size() > 1 && w[0] == "no" && w[1] == "one")) {
        nobody = true; w.erase(w.begin(), w.begin() + (w[0] == "no" ? 2 : 1)); negPre = true; negWord = "";
    }
    size_t i = 0;
    std::string wh;
    if (whWords.count(w[0])) { wh = whWords.at(w[0]); ++i; }
    bool inverted = false;
    // question inversion: (do|does|did|will|can|is|are|am|was|were) + subject ...
    int tense = T_PRES, person = 2;
    bool neg = false, progressive = false, modalCan = false, modalWant = false, goingTo = false, perfect = false;
    std::string beComplementMode;   // "be" + adjective / noun / idiom
    auto isAux = [](const std::string& x) {
        return x == "do" || x == "does" || x == "did" || x == "will" || x == "would" || x == "can" || x == "could" || x == "am" ||
               x == "is" || x == "are" || x == "was" || x == "were" || x == "have" || x == "has" || x == "had";
    };
    std::string auxFront;
    bool negAux = false;
    if (i < w.size() && isAux(w[i]) && i + 1 < w.size() && (subj.count(w[i + 1]) || dets.count(w[i + 1]) || w[i + 1].rfind("zzn", 0) == 0)) { auxFront = w[i]; ++i; inverted = true; }
    else if (i + 2 < w.size() && isAux(w[i]) && w[i + 1] == "not" && (subj.count(w[i + 2]) || dets.count(w[i + 2]))) {
        auxFront = w[i]; i += 2; inverted = true; negAux = true;                // why don't you go …?
    }

    // subject
    std::string subjWa;
    bool subjFem = false;
    if (nobody) { person = 2; subjWa = "nolu"; }
    else if (i < w.size() && w[i].rfind("zzn", 0) == 0 && w[i].find('\'') == std::string::npos && !(i + 2 < w.size() && w[i + 1] == "and")) { person = 2; subjWa = w[i]; ++i; }
    else if (i + 2 < w.size() && w[i] == "it" && (w[i + 1] == "is" || w[i + 1] == "was") &&
             (w[i + 2] == "cold" || w[i + 2] == "hot" || w[i + 2] == "warm")) {
        // weather: i fwait froed / tchôd
        Verb fe = conjugate("fé");
        g.text = std::string("I ") + (w[i + 1] == "was" ? vform(fe.f[1][2], "fé", T_IMPF, 2) : vform(fe.f[0][2], "fé", T_PRES, 2)) + " " + (w[i + 2] == "cold" ? "froed" : "tchôd") + (question ? " ?" : ".");
        return g;
    }
    else if (i + 1 < w.size() && (w[i] == "it" || w[i] == "this" || w[i] == "that") && (w[i + 1] == "is" || w[i + 1] == "was")) {
        person = 2; subjWa = "ci"; ++i;                                // c' est, c' esteut
    }
    else if (i < w.size() && subj.count(w[i])) { person = subj.at(w[i]).first; subjWa = subj.at(w[i]).second; subjFem = w[i] == "she"; ++i; }
    else {
        // noun-phrase subject: up to the first auxiliary or verb
        size_t j = i;
        while (j < w.size()) {
            if (isAux(w[j]) || w[j] == "must") break;
            if (j > i && !dets.count(w[j]) && verbStarts(w, i, j)) break;
            if (j > i && gEnFunc.count(w[j]) && j + 1 < w.size() && !dets.count(w[j]) && !preps.count(w[j]) && w[j] != "and" && verbStarts(w, i, j + 1)) break;   // the dog often sleeps
            ++j;
        }
        if (j > i) {
            NP np = phraseChain(w, i, j, "", g.notes, true);
            subjWa = np.text; person = np.plural ? 5 : 2; subjFem = np.fem;
            i = j;
        }
    }
    if (gRelFem) subjFem = true;
    tense = T_PRES;
    if (negAux) neg = true;
    std::string aux = auxFront, midAdv;
    static const std::set<std::string> midAdvs = {"always", "often", "also", "only", "already", "sometimes", "still", "now", "really", "usually", "soon", "quickly", "slowly", "almost"};
    auto takeAdv = [&]() {                                             // I often see him -> dji l' voe sovint
        int tt;
        if (midAdv.empty() && i + 1 < w.size() && midAdvs.count(w[i]) && gEnFunc.count(w[i]) && (isAux(w[i + 1]) || !enLemma(w[i + 1], tt).empty())) { midAdv = gEnFunc[w[i]]; ++i; }
    };
    takeAdv();
    if (aux.empty() && i < w.size() && isAux(w[i])) { aux = w[i]; ++i; }
    if (i < w.size() && w[i] == "not") { neg = true; ++i; }
    if (!aux.empty()) takeAdv();
    // future perfect / conditional perfect: will have + pp, would have + pp
    if ((aux == "will" || aux == "would") && i < w.size() && w[i] == "have" && i + 1 < w.size()) {
        int tt; if (!enLemma(w[i + 1], tt).empty() && (tt == T_PP || tt == T_PAST)) { perfect = true; ++i; }
    }
    if (aux == "will") tense = T_FUT;
    else if (aux == "would") tense = T_COND;
    else if (aux == "did") tense = T_PAST;
    else if (aux == "can") modalCan = true;
    else if (aux == "could") { modalCan = true; tense = T_COND; }
    else if (aux == "have" || aux == "has") perfect = true;
    else if (aux == "had") { perfect = true; tense = T_IMPF; }
    else if (aux == "was" || aux == "were") tense = T_IMPF;
    // "going to" + verb
    if ((aux == "am" || aux == "is" || aux == "are") && i + 1 < w.size() && w[i] == "going" && w[i + 1] == "to") {
        int tt;
        bool verbNext = i + 2 < w.size() && !enLemma(w[i + 2], tt).empty() && w[i + 2] != "the";
        if (verbNext) { goingTo = true; i += 2; }
        else { w[i] = "go"; }      // "going to Liège" -> aler a Lidje
    }
    if (i + 1 < w.size() && w[i] == "used" && w[i + 1] == "to") { tense = T_IMPF; i += 2; }
    if (i < w.size() && w[i] == "want" && i + 1 < w.size() && w[i + 1] == "to") { modalWant = true; i += 2; }
    if (i < w.size() && (w[i] == "wants" || w[i] == "wanted") && i + 1 < w.size() && w[i + 1] == "to") { modalWant = true; if (w[i] == "wanted") tense = T_PAST; i += 2; }
    if (i < w.size() && w[i] == "not") { neg = true; ++i; }

    // object pronouns placed before the verb
    std::vector<std::string> clitics;
    // main verb
    std::string vBase;
    int vt = T_PRES;
    bool beMain = false;
    if (i < w.size() && objPro.count(w[i]) && aux.empty()) { /* "you me"? ignore */ }
    if (i < w.size()) {
        std::string l = enLemma(w[i], vt);
        bool beAux = aux == "am" || aux == "is" || aux == "are" || aux == "was" || aux == "were";
        if (!l.empty() && beAux && vt != T_GER && !(goingTo || modalCan || modalWant) && w[i] != "go" && !bestWa(w[i], "a").wa.empty() &&
            !(vt != T_PRES && conjugate(waVerbFor(l)).pp == bestWa(w[i], "a").wa)) l.clear();   // "is clean" = esse + adjective
        if (!l.empty()) { vBase = l; ++i; }
    }
    // phrasal verbs: go in, come back, get up, look at, pick up (learned list first, then the dictionary)
    {
        static const std::set<std::string> particles = {"in", "out", "up", "down", "back", "off", "away", "over", "at", "on", "for", "to", "round", "around", "inside"};
        if (!vBase.empty() && i < w.size() && !particles.count(w[i]) && gEnVerb.count(vBase + " " + w[i])) { vBase += " " + w[i]; ++i; }
        else if (!vBase.empty() && i < w.size() && particles.count(w[i])) {
            std::string ph = vBase + " " + w[i];
            bool known = gEnVerb.count(ph) > 0;
            if (!known && !(w[i] == "in" && i + 1 < w.size()) && w[i] != "to" && w[i] != "for" && w[i] != "at" && w[i] != "on") known = !bestWa("to " + ph, "v").wa.empty();
            if (known) { vBase = ph; ++i; }
        }
    }
    if (vBase.empty() && (aux == "am" || aux == "is" || aux == "are" || aux == "was" || aux == "were")) { vBase = "be"; beMain = true; }
    if (vBase.empty() && (aux == "have" || aux == "has" || aux == "had") && !perfect) vBase = "have";
    if (vBase.empty() && perfect) { vBase = "have"; perfect = false; }
    if (vBase.empty() && aux.empty() && wh.empty() && !nobody && !neg && i >= w.size() && !subj.count(w[0])) {     // "Thirty minutes." "Flies?"
        NP np = phraseChain(w, 0, w.size(), "", g.notes, false);
        g.text = np.text + (question ? " ?" : sentence.find('!') != std::string::npos ? " !" : ".");
        g.text[0] = (char)std::toupper((unsigned char)g.text[0]);
        return g;
    }
    if (vBase.empty()) { vBase = "be"; beMain = true; }
    // passive: "is made", "was written", "has been eaten", "will be sold", "can be eaten"
    // -> esse + participle agreeing with the subject (Denis pp. 527-528: il ont stî agnîs)
    bool passive = false;
    {
        static const std::set<std::string> motion = {"go", "come", "arrive", "leave", "fall", "die", "become", "stay", "be", "have"};
        auto isPP = [&](const std::string& x, int t) {
            std::string b = enLemma(x, t);
            return !b.empty() && (t == T_PP || t == T_PAST || (gEnPP.count(b) && gEnPP.at(b) == x));
        };
        bool beA = aux == "am" || aux == "is" || aux == "are" || aux == "was" || aux == "were";
        bool wasA = aux == "was" || aux == "were";
        int t3 = T_PRES;
        if (beA && !goingTo && !beMain && !vBase.empty() && vt != T_GER && i > 0) {
            if (motion.count(vBase)) { if (vBase != "be" && vBase != "have" && vt != T_PRES) { perfect = true; tense = wasA ? T_IMPF : T_PRES; } }   // is gone -> a stî
            else if (vt != T_PRES || isPP(w[i - 1], t3)) {
                passive = true;
                if (wasA && !(i < w.size() && w[i] == "of")) { perfect = true; tense = T_PRES; }                 // was written -> a stî scrît
            }
        } else if (vBase == "be" && !beMain && i < w.size() && isPP(w[i], t3) && bestWa(w[i], "a").wa.empty() && !motion.count(enLemma(w[i], t3))) {
            vBase = enLemma(w[i], t3); ++i; passive = true;
        }
        if (passive) vt = T_PRES;
    }
    if (vt == T_PRES && aux.empty() && person == 2 && !inverted && !passive && i > 0 && [&] { std::string b = vBase.substr(0, vBase.find(' ')); return gEnPast.count(b) && gEnPast[b] == b && (w[i - 1] == b || (i > 1 && w[i - 2] == b)); }()) vt = T_PAST;   // he put, she cut
    if (vt == T_PAST && aux.empty()) tense = T_PAST;
    if (vt == T_GER && (aux == "am" || aux == "is" || aux == "are")) progressive = true;
    if (vt == T_GER && (aux == "was" || aux == "were")) tense = T_IMPF;
    if (vBase == "be" && aux.empty() && vt == T_PAST) tense = T_IMPF;   // was/were -> esteu
    if (vBase == "be" && !aux.empty() && !beMain) {}                     // "is being"
    // objects (pronoun)
    if (i < w.size() && objPro.count(w[i]) && !(vBase == "be")) {
        // "give him the bread": a pronoun followed by a noun phrase is the indirect object (lî)
        bool dat = dativeVerbs.count(vBase) && i + 1 < w.size() && !preps.count(w[i + 1]) && !objPro.count(w[i + 1]);
        clitics.push_back(dat ? datPro.at(w[i]) : objPro.at(w[i]));
        ++i;
    }
    if (negPre) neg = true;

    // idioms with be: be hungry/thirsty/afraid/cold/hot
    std::string idiomRest;
    if (vBase == "be" && i < w.size()) {
        static const std::map<std::string, std::string> beIdiom = {
            {"hungry", "fwin"}, {"thirsty", "soe"}, {"afraid", "peu"}, {"scared", "peu"}, {"cold", "frèd"}, {"hot", "tchôd"}};
        auto bi = beIdiom.find(w[i]);
        if (bi != beIdiom.end() && w.size() == i + 1) { vBase = "have"; idiomRest = bi->second; ++i; }
    }

    // Walloon verb
    std::string inf = waVerbFor(vBase);
    if (vBase == "know") {                                                 // know a person or a place: kinoxhe; know a thing: sawè
        static const std::set<std::string> who = {"man", "woman", "boy", "girl", "child", "person", "friend", "father", "mother", "brother", "sister", "son", "daughter", "husband",
            "wife", "uncle", "aunt", "cousin", "king", "queen", "priest", "teacher", "doctor", "farmer", "neighbour", "people", "men", "women", "children", "family", "village", "town", "city", "house", "country"};
        for (size_t k = i; k < w.size(); ++k) if (who.count(w[k]) || (endsWith(w[k], "s") && who.count(w[k].substr(0, w[k].size() - 1))) || w[k].rfind("zzn", 0) == 0) inf = "kinoxhe";
        for (auto& c : clitics) if (c != "@el") inf = "kinoxhe";
        if (i > 0 && (w[i - 1] == "him" || w[i - 1] == "her")) inf = "kinoxhe";
    }
    bool noObject = clitics.empty() && (i >= w.size() || preps.count(w[i]) || isLit(w[i]) || (gEnFunc.count(w[i]) && !dets.count(w[i])));
    if (noObject && !passive && (vBase == "wake" || vBase == "wake up" || vBase == "dress" || vBase == "wash") && inf.rfind("si ", 0) != 0) inf = "si " + inf;   // I woke up -> dji m' a dispierté
    if (vBase == "feel" && clitics.empty() && i < w.size() && !dets.count(w[i]) && !preps.count(w[i]) && bestWa(w[i], "a").pos == "a") inf = "si sinti";   // I feel sick -> dji m' sint malåde
    if (vBase == "leave" && noObject && !passive) {                         // he left -> il est evoye; he leaves -> i s' end va
        if ((perfect || tense == T_PAST) && !goingTo && !modalCan && !modalWant) {
            inf = "esse"; idiomRest = "evoye"; vBase = "be";
            tense = tense == T_PAST ? T_PRES : tense;
            perfect = false;
        } else {
            static const char* rf[6] = {"@mi", "@ti", "@si", "@nos", "@vos", "@si"};
            clitics.push_back(rf[person]); clitics.push_back("end");
            inf = "aler";
        }
    }
    if (inf.empty()) { g.notes.push_back("no Walloon verb for '" + vBase + "'"); inf = "[" + vBase + "]"; }
    if (inf.rfind("si ", 0) == 0 || inf.rfind("s' ", 0) == 0) {          // reflexive: si lever -> dji m' lieve, i s' lieve
        inf = inf.substr(3);
        static const char* rf[6] = {"@mi", "@ti", "@si", "@nos", "@vos", "@si"};
        clitics.insert(clitics.begin(), rf[person]);
    }
    if (inf.find(' ') != std::string::npos && inf[0] != '[') {             // moussî foû: verb + adverb
        size_t sp = inf.find(' ');
        std::string tail = inf.substr(sp + 1);
        if (inf.rfind("esse ", 0) == 0 && tail.find(' ') == std::string::npos) {   // she is standing -> elle est astampêye
            bool pl = person == 3 || person == 5;
            tail = gNamurMode ? namurMark(ppAgree(tail, subjFem, pl, false), ppAgree(toNamur(tail), subjFem, pl, true)) : ppAgree(tail, subjFem, pl, false);
        }
        idiomRest = tail + (idiomRest.empty() ? "" : " " + idiomRest);
        inf = inf.substr(0, sp);
    }
    std::string passPP;
    if (passive) {
        clitics.clear();
        Verb pv = conjugate(inf);
        bool pl = person == 3 || person == 5;
        passPP = pv.pp.empty() ? inf : ppAgree(pv.pp, subjFem, pl, false);
        if (gNamurMode && !pv.pp.empty()) passPP = namurMark(passPP, ppAgree(namurConjugate(inf).pp, subjFem, pl, true));
    }
    int wTense = tense;
    std::vector<std::string> out;
    bool whBe = !wh.empty() && vBase == "be" && !perfect && !goingTo;
    if (!wh.empty() && !whBe) { out.push_back(wh); out.push_back("ç'"); out.push_back("ki"); }   // cwand ç' ki vos vnoz ?
    else if (whBe) out.push_back(wh);
    // yes/no questions with "vos", "i" or "ele" as subject invert, as in the parallel text:
    // Avoz veyou ? (the pronoun vos is dropped), N' alez v' nén ?, Aveut i … ?, A-t ele … ?, E-st i … ?
    bool invQ = (question || inverted) && wh.empty() && inverted && (subjWa == "vos" || subjWa == "i" || subjWa == "ele");
    if ((question || inverted) && wh.empty() && !invQ && !whBe) { out.push_back("est"); out.push_back("ç'"); out.push_back("ki"); }
    if (!whBe && !invQ) out.push_back(subjWa);
    if (neg) out.push_back("n'");
    for (auto& c : clitics) out.push_back(c);
    size_t clPos = out.size();                                         // later pronouns go here, before the verb

    auto finite = [&](const std::string& lemma, int t) -> std::string {
        Verb v = conjugate(lemma);
        int tt = (t == T_PAST) ? T_PRES : t;
        if (tt < 0 || tt > 3 || v.f[tt].size() < 6) return lemma;
        return vform(v.f[tt][person], lemma, tt, person);
    };
    auto infin = [&](const std::string& x) { return x[0] == '[' ? x : vform(x, x, T_INF); };
    std::string nonFinite;
    if (goingTo) { out.push_back(finite("aler", T_PRES)); nonFinite = passive ? infin("esse") + " " + passPP : infin(inf); }
    else if (modalCan) { out.push_back(finite("poleur", tense == T_COND ? T_COND : T_PRES)); nonFinite = passive ? infin("esse") + " " + passPP : infin(inf); }
    else if (modalWant) {
        if (tense == T_PAST) { out.push_back(finite("aveur", T_PRES)); nonFinite = vform(conjugate("voleur").pp, "voleur", T_PP) + " " + infin(inf); }
        else { out.push_back(finite("voleur", T_PRES)); nonFinite = infin(inf); }
    }
    else if (perfect || (tense == T_PAST && !(vBase == "be"))) {
        Verb v = conjugate(inf);
        int at = tense == T_IMPF ? T_IMPF : tense == T_FUT ? T_FUT : tense == T_COND ? T_COND : T_PRES;
        out.push_back(finite("aveur", at));
        nonFinite = v.pp.empty() ? inf : vform(v.pp, inf, T_PP);
        if (passive) nonFinite = vform("stî", "esse", T_PP) + " " + passPP;
    } else {
        out.push_back(finite(passive ? "esse" : inf, wTense == T_PAST ? T_IMPF : wTense));
        if (passive) nonFinite = passPP;
    }
    if (whBe) out.push_back(subjWa);
    if (invQ) {
        size_t fp = clPos;                                               // the finite verb follows the clitics
        if (fp < out.size()) {
            std::string fv = out[fp];
            if (subjWa == "vos") { if (neg) out.insert(out.begin() + fp + 1, "v'"); }
            else {
                std::string bare = unmark(fv);
                char32_t last = toU32(bare).empty() ? U' ' : toU32(bare).back();
                if (bare == "est") out[fp] = "e-st";
                else if (isVowelCp(last)) out[fp] = fv + "-t";
                out.insert(out.begin() + fp + 1, subjWa);
            }
        }
    }
    if (neg && !negWord.empty()) out.push_back(negWord);
    if (!midAdv.empty()) out.push_back(midAdv);
    if (!nonFinite.empty()) out.push_back(nonFinite);
    if (!idiomRest.empty()) for (auto& piece : split(idiomRest, " ")) if (!piece.empty()) out.push_back(piece);

    // rest of the sentence: objects, prepositional phrases, adverbs
    while (i < w.size()) {
        const std::string& x = w[i];
        if (x == "not") { ++i; continue; }
        if (isLit(x)) { out.push_back(litOf(x)); ++i; continue; }
        if (objPro.count(x) && (x != "you" || !subjWa.empty())) {
            bool dat = dativeVerbs.count(vBase) && i + 1 < w.size() && !preps.count(w[i + 1]) && !objPro.count(w[i + 1]);
            out.insert(out.begin() + clPos, dat ? datPro.at(x) : objPro.at(x)); ++clPos; ++i; continue;
        }
        if (possPro.count(x) && !(x == "his" && i + 1 < w.size() && !preps.count(w[i + 1]) && !gEnFunc.count(w[i + 1]))) { out.push_back(possPro.at(x)); ++i; continue; }   // c' est da mi
        {
            int t2;
            // "to clean" after a noun -> a rnetyî; "(in order) to make" after a clause -> po fé
            if (x == "to" && i + 1 < w.size() && !dets.count(w[i + 1]) && !enLemma(w[i + 1], t2).empty() && t2 == T_PRES &&
                (bestWa(w[i + 1], "n").wa.empty() || i + 2 == w.size() || dets.count(w[i + 2]) || objPro.count(w[i + 2]))) {
                std::string v2 = waVerbFor(enLemma(w[i + 1], t2));
                if (!v2.empty()) {
                    bool afterNoun = i > 0 && (!bestWa(w[i - 1], "n").wa.empty() || w[i - 1] == "nothing" || w[i - 1] == "something");
                    out.push_back(afterNoun ? "a" : "po");
                    if (v2.rfind("si ", 0) == 0) { out.push_back("si"); v2 = v2.substr(3); }
                    out.push_back(infin(v2));
                    i += 2;
                    continue;
                }
            }
            // without knowing -> sins sawè; for getting -> po aveur
            if (preps.count(x) && x != "to" && i + 1 < w.size() && !enLemma(w[i + 1], t2).empty() && t2 == T_GER) {
                std::string v2 = waVerbFor(enLemma(w[i + 1], t2));
                if (!v2.empty()) { out.push_back(preps.at(x)); out.push_back(infin(v2)); i += 2; continue; }
            }
        }
        auto ef = gEnFunc.find(x);
        std::string prep;
        if (preps.count(x) && i + 1 < w.size() && (tonic.count(w[i + 1]) || objPro.count(w[i + 1]))) {
            // "give it to him" -> dji lî dene; "with him" -> avou lu
            if (x == "to" && dativeVerbs.count(vBase) && datPro.count(w[i + 1])) {
                out.insert(out.begin() + clPos, datPro.at(w[i + 1])); ++clPos; i += 2; continue;
            }
            out.push_back(preps.at(x));
            out.push_back(tonic.count(w[i + 1]) ? tonic.at(w[i + 1]) : w[i + 1]);
            i += 2; continue;
        }
        if (preps.count(x)) { prep = preps.at(x); ++i; }
        // noun phrase?
        size_t j = i;
        while (j < w.size() && !preps.count(w[j]) && !(gEnFunc.count(w[j]) && !dets.count(w[j])) && w[j] != "and" && !isLit(w[j])) ++j;
        if (j > i) {
            // adjective after be with no determiner: predicate adjective
            static const std::map<std::string, std::string> intens = {
                {"very", "foirt"}, {"completely", "tot"}, {"quite", "pår"}, {"too", "trop"}, {"so", "si"}, {"all", "tot"}, {"really", "vormint"}, {"rather", "pus vite"}};
            if ((vBase == "be" || vBase == "feel" || vBase == "seem" || vBase == "become" || vBase == "stay") && prep.empty() && !dets.count(w[i]) && (!bestWa(w[i], "a").wa.empty() || intens.count(w[i]))) {
                bool allAdj = true;
                for (size_t k = i; k < j; ++k) if (bestWa(w[k], "a").wa.empty() && !intens.count(w[k])) { allAdj = false; break; }
                if (allAdj) {
                    for (size_t k = i; k < j; ++k) {
                        if (intens.count(w[k])) { out.push_back(intens.at(w[k])); continue; }
                        std::string a = bestWa(w[k], "a").wa;
                        if (subjFem) a = feminise(a);                           // mi måjhon est grande
                        if (person == 3 || person == 5) a = subjFem && endsWith(a, "e") ? a.substr(0, a.size() - 1) + "es" : pluralWa(a);
                        out.push_back(a);
                    }
                    i = j;
                    continue;
                }
            }
            // proper noun / place name: keep as is when unknown
            if (j == i + 1 && prep != "" && bestWa(w[i], "n").wa.empty()) {
                if (!prep.empty()) out.push_back(prep);
                std::string nm = w[i]; nm[0] = (char)std::toupper((unsigned char)nm[0]);
                auto hits = std::vector<Hit>();
                out.push_back(nm);
                i = j;
                continue;
            }
            NP np = buildNP(w, i, j, prep, g.notes);
            out.push_back(np.text);
            i = j;
            continue;
        }
        if (!prep.empty()) { out.push_back(prep); continue; }
        if (ef != gEnFunc.end()) { out.push_back(ef->second); ++i; continue; }
        out.push_back("[" + x + "]");
        ++i;
    }
    // predicate adjective agreement with a feminine subject
    g.text = elide(out);
    if (!g.text.empty()) g.text[0] = (char)std::toupper((unsigned char)g.text[0]);
    g.text += question || !wh.empty() || inverted ? " ?" : ".";
    if (progressive) g.notes.push_back("progressive rendered with the simple present (Walloon has no -ing tense)");
    return g;
}

// ───────────── Walloon -> English ─────────────

static std::vector<std::string> waTokens(const std::string& line) {
    std::string s = lower(line);
    for (size_t p; (p = s.find("’")) != std::string::npos;) s.replace(p, std::string("’").size(), "'");
    std::vector<std::string> t;
    std::string cur;
    auto flush = [&]() { if (!cur.empty()) t.push_back(cur); cur.clear(); };
    for (size_t i = 0; i < s.size(); ++i) {
        char c = s[i];
        if (c == '\'') { cur += c; flush(); continue; }   // dj' t' l' n' ...
        if (c == ' ' || c == ',' || c == '.' || c == '!' || c == '?' || c == ';' || c == ':' || c == '"') { flush(); continue; }
        cur += c;
    }
    flush();
    // fused forms from the reference spelling: djel voe, i nel voet nén, i mel dene, kel
    static const std::map<std::string, std::pair<std::string, std::string>> fused = {
        {"djel", {"dj'", "el"}}, {"nel", {"n'", "el"}}, {"mel", {"@m'", "el"}}, {"tel", {"@t'", "el"}}, {"kel", {"k'", "el"}},
        {"djelzès", {"dj'", "les"}}, {"nelzès", {"n'", "les"}}};
    std::vector<std::string> o;
    for (auto& x : t) {
        auto it = fused.find(x);
        if (it != fused.end()) { o.push_back(it->second.first); o.push_back(it->second.second); }
        else o.push_back(x);
    }
    return o;
}

// Tidy English produced from Walloon double negatives and "ki" clauses:
// "do not sing never" -> "never sing"; "want that you sing" -> "want you to sing"
static std::string tidyEnglish(std::string s) {
    auto words = split(s, " ");
    auto base = [](const std::string& v) { int tt; std::string b = enLemma(v, tt); return b.empty() ? v : b; };
    for (size_t i = 0; i + 2 < words.size(); ++i) {
        if ((words[i] == "do" || words[i] == "does" || words[i] == "did") && words[i + 1] == "not") {
            // look ahead for never / nothing / nobody in the same clause
            for (size_t k = i + 2; k < words.size() && k < i + 7; ++k) {
                std::string wk = words[k];
                std::string bare = wk; while (!bare.empty() && (bare.back() == '.' || bare.back() == '?' || bare.back() == '!')) bare.pop_back();
                if (bare == "never" || bare == "nothing") {
                    std::string v = words[i + 2], tail = wk.substr(bare.size());
                    std::string vf = words[i] == "does" ? en3sg(v) : words[i] == "did" ? enPast(v) : v;
                    if (bare == "never") { words[i] = "never"; words[i + 1] = vf; words.erase(words.begin() + i + 2); --k; words.erase(words.begin() + k); if (!tail.empty() && k > 0) words[k - 1] += tail; }
                    else { words[i] = vf; words.erase(words.begin() + i + 1, words.begin() + i + 3); }
                    break;
                }
                if (bare == "longer" && k > 0 && words[k - 1] == "no") { words[k - 1] = "any"; words[k] = "more" + wk.substr(bare.size()); break; }
                if (bare == "more" && words[k - 1] != "any") { words.insert(words.begin() + k, "any"); break; }
            }
        }
    }
    s.clear();
    for (auto& x : words) s += (s.empty() ? "" : " ") + x;
    // want that you sing -> want you to sing
    static const std::map<std::string, std::string> objOf = {{"I", "me"}, {"you", "you"}, {"he", "him"}, {"she", "her"}, {"it", "it"}, {"we", "us"}, {"they", "them"}};
    for (const char* wv : {"want that ", "wants that ", "wanted that "}) {
        size_t p = s.find(wv);
        if (p == std::string::npos) continue;
        size_t a = p + std::strlen(wv);
        size_t sp = s.find(' ', a);
        if (sp == std::string::npos) continue;
        std::string su = s.substr(a, sp - a);
        if (!objOf.count(su)) continue;
        size_t sp2 = s.find_first_of(" .?!", sp + 1);
        std::string v = s.substr(sp + 1, (sp2 == std::string::npos ? s.size() : sp2) - sp - 1);
        s = s.substr(0, p) + std::string(wv).substr(0, std::strlen(wv) - 5) + objOf.at(su) + " to " + base(v) + (sp2 == std::string::npos ? "" : s.substr(sp2));
    }
    return s;
}

struct W2E { std::string text; std::vector<std::string> notes; };

static bool isNounWord(const std::string& w) {
    static std::set<std::string> nouns;
    if (nouns.empty())
        for (auto& r : gRows) if (!r.flag && (r.pos == "m" || r.pos == "f")) nouns.insert(lower(r.wa));
    return nouns.count(w) > 0;
}

static W2E walloonSentence(const std::string& line, bool feller);            // wa2en.hpp

static W2E walloonToEnglish(const std::string& line, const Opts& o) {
    // i fåt ki dji tchante -> I must sing;  i n' fåt nén ki ... -> must not
    auto t = waTokens(line);
    size_t k = 0;
    bool negF = false;
    if (t.size() > 3 && (t[0] == "i" || t[0] == "il")) {
        k = 1;
        if (t[k] == "n'") { negF = true; ++k; }
        if (k < t.size() && t[k] == "fåt") {
            ++k;
            if (negF && k < t.size() && (t[k] == "nén" || t[k] == "nin")) ++k;
            if (k < t.size() && (t[k] == "ki" || t[k] == "k'")) {
                ++k;
                std::string rest;
                for (size_t j = k; j < t.size(); ++j) rest += (rest.empty() || rest.back() == '\'' ? "" : " ") + t[j];
                if (line.find('?') != std::string::npos) rest += " ?";
                W2E r = walloonSentence(rest, o.from == L_FELLER);
                auto ws = split(r.text, " ");
                if (ws.size() >= 2) {
                    int tt; std::string b = enLemma(ws[1], tt);
                    std::string tail;
                    while (!ws.back().empty() && std::strchr(".?!", ws.back().back())) { tail = ws.back().back() + tail; ws.back().pop_back(); }
                    if (!b.empty()) ws[1] = b;
                    std::string s = ws[0] + (negF ? " must not" : " must");
                    for (size_t j = 1; j < ws.size(); ++j) if (!ws[j].empty()) s += " " + ws[j];
                    r.text = s + (tail.empty() ? "." : tail);
                    return r;
                }
            }
        }
    }
    W2E r = walloonSentence(line, o.from == L_FELLER);
    r.text = tidyEnglish(r.text);
    return r;
}


// conjugation table for --conj
static void printConjugation(const std::string& inf) {
    Verb v = conjugate(inf);
    if (gNamurMode && v.f[0].size() == 6) {
        NamurVerb n = namurConjugate(inf);
        std::cout << n.inf << "  (Namur; rifondou " << inf << (v.en.empty() ? "" : ", to " + v.en) << ")\n";
        static const char* pr[6] = {"dji", "ti", "i/èle", "nos", "vos", "i"};
        static const char* hd[5] = {"present", "imperfect", "future", "conditional", "subjunctive"};
        auto cell = [](const std::string& x, int w) { std::cout << x; for (int k = (int)toU32(x).size(); k < w; ++k) std::cout << ' '; };
        cell("", 10); for (auto h : hd) cell(h, 15); std::cout << '\n';
        for (int p = 0; p < 6; ++p) {
            cell(std::string("  ") + pr[p], 10);
            for (auto& t : n.f) cell(t[p], 15);
            cell(n.subj.size() == 6 ? n.subj[p] : "", 15);
            std::cout << '\n';
        }
        std::cout << "  past participle: " << n.pp << " (f. " << ppAgree(n.pp, true, false, true) << ")   perfect: dj'a " << n.pp << '\n';
        return;
    }
    if (v.f[0].size() < 6) { std::cout << inf << ": not a verb I can conjugate (try the infinitive, e.g. tchanter)\n"; return; }
    static const char* pron[6] = {"dji", "ti", "i/ele", "nos", "vos", "i"};
    std::vector<std::pair<std::string, const std::vector<std::string>*>> cols = {
        {"present", &v.f[0]}, {"imperfect", &v.f[1]}, {"future", &v.f[2]}, {"conditional", &v.f[3]}};
    if (v.subj.size() == 6) cols.push_back({"subjunctive", &v.subj});
    if (v.ps.size() == 6) cols.push_back({"passé simple", &v.ps});
    std::cout << inf << "  (" << (v.cls == "irr" ? "irregular" : "class -" + v.cls) << (v.en.empty() ? "" : ", to " + v.en) << ")\n";
    const int W = 14;
    std::printf("  %-8s", "");
    for (auto& c : cols) { std::cout << c.first; for (int pad = (int)toU32(c.first).size(); pad < W; ++pad) std::cout << ' '; }
    std::cout << '\n';
    for (int p = 0; p < 6; ++p) {
        std::cout << "  " << pron[p];
        for (int pad = (int)toU32(pron[p]).size(); pad < 8; ++pad) std::cout << ' ';
        for (auto& c : cols) {
            std::string f = (*c.second)[p];
            std::cout << f;
            for (int pad = (int)toU32(f).size(); pad < W; ++pad) std::cout << ' ';
        }
        std::cout << '\n';
    }
    std::cout << "  past participle: " << v.pp << "   gerund: " << v.ger << "   perfect: dj' a " << v.pp << '\n';
    if (v.subj.size() == 6) std::cout << "  subjunctive after ki: ki dji " << v.subj[0] << ", ki nos " << v.subj[3] << '\n';
    if (v.ps.size() == 6) std::cout << "  (passé simple: written and East Walloon use; elsewhere the perfect replaces it)\n";
}

// ───────────── one inflected Walloon word: crevêye -> crevé, magnêye -> eaten (magnî), tchants -> tchant ─────────────

struct Inflected { std::string base, what; bool verb, pp; };

static std::vector<Inflected> baseForms(const std::string& word) {
    std::string q = fold(trim(word)), exact = lower(trim(word));
    std::vector<Inflected> close, same;                         // same: also the accents agree
    std::set<std::string> seen;
    auto hit = [&](const std::string& form, const std::string& base, const std::string& what, bool verb, bool pp) {
        if (form.empty() || fold(form) != q || form == base) return;
        if (!seen.insert(base + (verb ? "|v" + what : "|n")).second) return;
        (lower(form) == exact ? same : close).push_back({base, what, verb, pp});
    };
    for (const Row& r : gRows) {
        if (r.flag || r.wa.find(' ') != std::string::npos || q.empty() || r.fwa.empty() || r.fwa[0] != q[0]) continue;
        if (r.pos == "a") {
            std::string f = feminise(r.wa);
            hit(f, r.wa, "feminine", false, false);
            hit(endsWith(f, "s") ? f : f + "s", r.wa, "feminine plural", false, false);
        }
        if ((r.pos == "m" || r.pos == "f" || r.pos == "a") && !endsWith(r.wa, "s")) hit(pluralWa(r.wa), r.wa, "plural", false, false);
    }
    if (close.empty() && same.empty()) {
        static const char* tn[] = {"present", "imperfect", "future", "conditional"};
        for (const std::string& v : gWaVerbs) {
            if (v.find(' ') != std::string::npos || fold(v)[0] != q[0]) continue;
            Verb c = conjugate(v);
            if (!c.pp.empty())
                for (int k = 0; k < 4; ++k) hit(ppAgree(c.pp, k & 1, k & 2, false), v, "past participle", true, true);
            hit(c.ger, v, "present participle", true, false);
            for (int t = 0; t < 4; ++t) for (auto& s : c.f[t]) hit(s, v, tn[t], true, false);
            for (auto& s : c.subj) hit(s, v, "subjunctive", true, false);
            for (auto& s : c.ps) hit(s, v, "simple past", true, false);
        }
    }
    return same.empty() ? close : same;
}

static bool printInflected(const std::string& word, const Opts& o, bool& firstJson) {
    if ((o.from != L_WA && o.from != L_FELLER) || trim(word).find(' ') != std::string::npos) return false;
    auto direct = lookup(word, o);
    if (!direct.empty() && direct.front().score >= 90) return false;
    auto forms = baseForms(word);
    if (forms.empty() && (direct.empty() || direct.front().score < 80)) {     // dmorer = dimorer, rsouwer = rissouwer: the i drops after a vowel
        std::string w = lower(trim(word));
        if (w.size() > 4 && std::strchr("drks", w[0]) && !startsVowel(w.substr(1))) {
            Opts oe = o; oe.fuzzy = false;
            for (const std::string& full : {w.substr(0, 1) + "i" + w.substr(1), w.substr(0, 1) + "is" + w.substr(1)}) {
                auto h = lookup(full, oe);
                if (!h.empty() && h.front().score >= 95) { printResult(word + " (= " + full + ")", h, o, firstJson); return true; }
                forms = baseForms(full);
                if (!forms.empty()) break;
            }
        }
    }
    if (forms.empty()) return false;
    if (o.json || o.tsv || o.verbose || o.examples > 0 || o.to != L_EN) {     // the full record of the base word
        std::vector<Hit> hits;
        Opts o2 = o; o2.from = L_WA; o2.fuzzy = false;
        std::set<std::string> done;
        for (auto& f : forms) if (done.insert(f.base).second) for (auto& h : lookup(f.base, o2)) if (h.score >= 95) hits.push_back({h.r, h.score, f.base});
        if (hits.empty()) return false;
        printResult(word, hits, o, firstJson);
        return true;
    }
    std::vector<std::string> outs;
    std::map<std::string, std::string> notes;                   // base -> what
    std::vector<std::string> order;
    std::set<std::string> seen;
    for (auto& f : forms) {
        Opts o2 = o; o2.from = L_WA; o2.fuzzy = false;
        bool any = false;
        for (auto& h : lookup(f.base, o2)) {
            if (h.score < 95) continue;
            bool isVerb = h.r->pos == "v" || h.r->en.rfind("to ", 0) == 0;
            if (isVerb != f.verb) continue;
            for (std::string s : split(h.r->en, "; ")) {
                if (f.pp) { size_t par = s.find(" ("); s = enPPart((s.rfind("to ", 0) == 0 ? s.substr(3) : s).substr(0, par == std::string::npos ? std::string::npos : par - (s.rfind("to ", 0) == 0 ? 3 : 0))); }
                if (seen.insert(s).second) outs.push_back(s);
                any = true;
            }
        }
        if (any) { if (!notes.count(f.base)) order.push_back(f.base); std::string& n = notes[f.base]; if (n.find(f.what) == std::string::npos) n += (n.empty() ? "" : "/") + f.what; }
    }
    if (outs.empty()) return false;
    if ((int)outs.size() > o.limit && !o.all) outs.resize(o.limit);
    std::cout << word << "  →  ";
    for (size_t i = 0; i < outs.size(); ++i) std::cout << (i ? ", " : "") << outs[i];
    std::cout << "   (";
    for (size_t i = 0; i < order.size(); ++i) std::cout << (i ? "; " : "") << notes[order[i]] << " of " << order[i];
    std::cout << ")\n";
    return true;
}

