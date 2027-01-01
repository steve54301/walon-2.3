// walon — English / French / Walloon (rifondou or Feller) dictionary tool.
//
//
// Build (Linux/macOS):  g++ -std=c++17 -O2 -o walon walon.cpp
// Build (Windows/MSVC): cl /std:c++17 /O2 /EHsc /utf-8 walon.cpp
// Build (MinGW):        x86_64-w64-mingw32-g++ -std=c++17 -O2 -static -o walon.exe walon.cpp
//
// The dictionary is compiled in from walon_data.inc. Use --data FILE to load a
// different TSV with the same columns instead.

#include <algorithm>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <fstream>
#include <iostream>
#include <deque>
#include <map>
#include <set>
#include <sstream>
#include <string>
#include <unordered_map>
#include <tuple>
#include <vector>

#ifdef _WIN32
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>
#include <shellapi.h>
#endif

#ifndef WALON_NO_EMBED
#include "variants_data.inc"  // kVariantData: other spelling -> rifondou (written by tools/import_moti.py)
#include "walon_data.inc"   // defines: static const unsigned char kWalonData[]; static const size_t kWalonDataLen;
#include "corpus_data.inc"  // defines: kCorpusData, kCorpusDataLen (French/Walloon sentence pairs)
#endif

static const char* kVersion = "2.3";

// ───────────────────────── UTF-8 helpers ─────────────────────────

static std::u32string toU32(const std::string& s) {
    std::u32string out;
    out.reserve(s.size());
    for (size_t i = 0; i < s.size();) {
        unsigned char c = (unsigned char)s[i];
        char32_t cp;
        int n;
        if (c < 0x80) { cp = c; n = 1; }
        else if ((c >> 5) == 6) { cp = c & 0x1F; n = 2; }
        else if ((c >> 4) == 14) { cp = c & 0x0F; n = 3; }
        else if ((c >> 3) == 30) { cp = c & 0x07; n = 4; }
        else { ++i; continue; }
        if (i + n > s.size()) break;
        for (int k = 1; k < n; ++k) cp = (cp << 6) | ((unsigned char)s[i + k] & 0x3F);
        out.push_back(cp);
        i += n;
    }
    return out;
}

static std::string toU8(const std::u32string& s) {
    std::string out;
    for (char32_t cp : s) {
        if (cp < 0x80) out += (char)cp;
        else if (cp < 0x800) { out += (char)(0xC0 | (cp >> 6)); out += (char)(0x80 | (cp & 0x3F)); }
        else if (cp < 0x10000) { out += (char)(0xE0 | (cp >> 12)); out += (char)(0x80 | ((cp >> 6) & 0x3F)); out += (char)(0x80 | (cp & 0x3F)); }
        else { out += (char)(0xF0 | (cp >> 18)); out += (char)(0x80 | ((cp >> 12) & 0x3F)); out += (char)(0x80 | ((cp >> 6) & 0x3F)); out += (char)(0x80 | (cp & 0x3F)); }
    }
    return out;
}

static char32_t lowerCp(char32_t c) {
    if (c >= 'A' && c <= 'Z') return c + 32;
    if ((c >= 0xC0 && c <= 0xDE) && c != 0xD7) return c + 32;   // Latin-1 capitals
    if (c == 0x152) return 0x153;                               // Œ
    return c;
}

// Base letter without accent (for accent-insensitive matching).
static char32_t baseCp(char32_t c) {
    switch (c) {
        case U'à': case U'á': case U'â': case U'ã': case U'ä': case U'å': return 'a';
        case U'è': case U'é': case U'ê': case U'ë': return 'e';
        case U'ì': case U'í': case U'î': case U'ï': return 'i';
        case U'ò': case U'ó': case U'ô': case U'õ': case U'ö': return 'o';
        case U'ù': case U'ú': case U'û': case U'ü': return 'u';
        case U'ÿ': return 'y';
        case U'ç': return 'c';
        case U'ñ': return 'n';
        case U'’': case U'‘': case U'`': return '\'';
        default: return c;
    }
}

static std::u32string lowerU(const std::u32string& s) {
    std::u32string o(s);
    for (auto& c : o) { c = lowerCp(c); if (c == U'’' || c == U'‘') c = '\''; }
    return o;
}

static std::string lower(const std::string& s) { return toU8(lowerU(toU32(s))); }

// lowercase + strip accents + squeeze spaces
static std::string fold(const std::string& s) {
    std::u32string u = lowerU(toU32(s)), o;
    for (char32_t c : u) {
        if (c == U'œ') { o += U"oe"; continue; }
        if (c == U'æ') { o += U"ae"; continue; }
        o.push_back(baseCp(c));
    }
    std::string r = toU8(o), out;
    bool sp = false;
    for (char ch : r) {
        if (ch == ' ' || ch == '\t') { if (!out.empty()) sp = true; continue; }
        if (sp) { out += ' '; sp = false; }
        out += ch;
    }
    return out;
}

static void replaceAll(std::u32string& s, const std::u32string& a, const std::u32string& b) {
    if (a.empty()) return;
    size_t p = 0;
    while ((p = s.find(a, p)) != std::u32string::npos) { s.replace(p, a.size(), b); p += b.size(); }
}

static std::vector<std::string> split(const std::string& s, const std::string& sep) {
    std::vector<std::string> out;
    size_t a = 0, b;
    while ((b = s.find(sep, a)) != std::string::npos) { out.push_back(s.substr(a, b - a)); a = b + sep.size(); }
    out.push_back(s.substr(a));
    return out;
}

static std::string trim(const std::string& s) {
    size_t a = s.find_first_not_of(" \t\r\n"), b = s.find_last_not_of(" \t\r\n");
    return a == std::string::npos ? "" : s.substr(a, b - a + 1);
}

static size_t levenshtein(const std::u32string& a, const std::u32string& b) {
    std::vector<size_t> prev(b.size() + 1), cur(b.size() + 1);
    for (size_t j = 0; j <= b.size(); ++j) prev[j] = j;
    for (size_t i = 1; i <= a.size(); ++i) {
        cur[0] = i;
        for (size_t j = 1; j <= b.size(); ++j)
            cur[j] = std::min({prev[j] + 1, cur[j - 1] + 1, prev[j - 1] + (a[i - 1] == b[j - 1] ? 0 : 1)});
        std::swap(prev, cur);
    }
    return prev[b.size()];
}

// ───────────────────────── Rifondou → Feller ─────────────────────────
// Diasystemic graphemes of rifondou walon and their usual Feller spellings
// per region (after the Walloon orthography tables: Liège, Namur, Charleroi,
// and the south/Bastogne area). Each rule may give several alternatives.

enum Dialect { D_LIEGE, D_NAMUR, D_CHARLEROI, D_SOUTH, D_COUNT };
static const char* kDialectName[D_COUNT] = {"liege", "namur", "charleroi", "south"};
static const char* kDialectLabel[D_COUNT] = {"Liège (east)", "Namur (centre)", "Charleroi (west)", "Bastogne (south)"};

struct Rule { const char* rif; const char* alt[D_COUNT]; };   // alternatives separated by '|'
// Order matters: longer graphemes first.
static const Rule kRules[] = {
    {"exh", {"èh", "èch", "èch", "èch"}},
    {"esch", {"èh", "èch", "èsk", "èch"}},
    {"sch", {"h", "ch", "sk|esk", "ch"}},
    {"xh",  {"h", "ch", "ch", "ch"}},
    {"jh",  {"h", "j", "j", "j"}},
    {"sh",  {"s", "ch", "ch", "ch"}},
    {"aedje", {"èdje", "adje", "âdje", "èdje"}},
    {"ae",  {"è", "a", "a", "è"}},
    {"ea",  {"ê", "ia", "ia", "ê|é"}},
    {"oe",  {"eû", "wè", "wè", "wa"}},
    {"oi",  {"ô|oû", "wa", "è|é", "a"}},
    {"ai",  {"ê", "ê", "é", "ê"}},
    {"én",  {"in", "in", "in|é", "in"}},
    {"åcion", {"åcion|âcion", "âcion|aucion", "âcion", "âcion"}},
    {"å",   {"å|â|ô", "au|ô|â", "â|ô", "â|ô"}},
};

// Namur spelling of one rifondou word. Rules measured on 1,366 words found both in the
// dictionary and in Ch. Denis's Namur dictionary (tools/namur_pairs.tsv, tools/check_namur.py).
static std::u32string namurSpell(std::u32string w) {
    auto isV = [](char32_t ch) { return ch && std::u32string(U"aeiouyåâàéèêëîïôûœ").find(ch) != std::u32string::npos; };
    auto ends = [&](const std::u32string& e) { return w.size() >= e.size() && w.compare(w.size() - e.size(), e.size(), e) == 0; };
    auto swapEnd = [&](const std::u32string& a, const std::u32string& b) {   // also before a plural -s
        for (std::u32string s : {std::u32string(), std::u32string(U"s")})
            if (ends(a + s)) { w = w.substr(0, w.size() - a.size() - s.size()) + b + s; return true; }
        return false;
    };
    auto all = [&](const std::u32string& a, const std::u32string& b) {
        for (size_t p = 0; (p = w.find(a, p)) != std::u32string::npos; p += b.size()) w.replace(p, a.size(), b);
    };
    if (!swapEnd(U"êye", U"éye") && !swapEnd(U"oye", U"ôye") && !ends(U"aeye") && !ends(U"eeye") && !ends(U"oeye") && !ends(U"ueye")) swapEnd(U"eye", U"îye");
    if (!swapEnd(U"eu", U"eû") && !swapEnd(U"eur", U"eûr")) swapEnd(U"eure", U"eûre");
    all(U"inn", U"in.n"); all(U"onn", U"on.n");
    for (size_t p = 0; (p = w.find(U"oir", p)) != std::u32string::npos; p += 3)
        if (p + 3 < w.size() && !isV(w[p + 3])) w.replace(p, 3, U"wâr");
    if (ends(U"oere")) w.replace(w.size() - 4, 4, U"wêre");
    all(U"air", U"aîr"); all(U"aijh", U"aîj"); all(U"åcion", U"âcion");
    for (std::u32string e : {std::u32string(U"åde"), std::u32string(U"åve"), std::u32string(U"åle")})
        if (w.size() > 5) swapEnd(e, U"â" + e.substr(1));
    if (w.size() > 2 && w[0] == U'å' && w[1] == U'r' && !isV(w[2])) w[0] = U'â';
    all(U"å", U"au");
    // an e that is pronounced is written è; a silent one stays e
    std::u32string o;
    int vowels = 0;
    for (size_t i = 0; i < w.size(); ++i) {
        char32_t ch = w[i], nx = i + 1 < w.size() ? w[i + 1] : 0, pv = i ? w[i - 1] : 0;
        if (ch == U'e') {
            std::u32string rest = w.substr(i + 1);
            bool mute = rest.empty() || rest == U"s" || rest == U"z" || nx == U'u' || nx == U'û' || nx == U'a' || pv == U'o' || pv == U'a' ||
                        (rest == U"r" && vowels > 0) || !(nx >= 128 || std::isalpha((int)nx));
            if (rest == U"re" || rest == U"res") { o += U'ê'; ++vowels; continue; }
            if (!mute && !isV(nx)) { o += U'è'; ++vowels; continue; }
        }
        if (isV(ch)) ++vowels;
        o += ch;
    }
    w = o;
    static const std::pair<const char32_t*, const char32_t*> R[] = {
        {U"exh", U"èch"}, {U"èxh", U"èch"}, {U"esch", U"èch"}, {U"èsch", U"èch"}, {U"sch", U"ch"}, {U"xh", U"ch"}, {U"jh", U"j"}, {U"sh", U"ch"},
        {U"aedje", U"adje"}, {U"ae", U"a"}, {U"ea", U"ia"}, {U"oe", U"wè"}, {U"oi", U"wa"}, {U"ai", U"ê"}, {U"én", U"in"}};
    o.clear();
    for (size_t i = 0; i < w.size();) {
        bool hit = false;
        for (auto& r : R) {
            std::u32string a = r.first;
            if (w.compare(i, a.size(), a) == 0) { o += r.second; i += a.size(); hit = true; break; }
        }
        if (!hit) o += w[i++];
    }
    return o;
}

static std::vector<std::u32string> fellerRules(const std::string& rif, int d, size_t cap);

static std::vector<std::u32string> fellerForms(const std::string& rif, int d, size_t cap = 8) {
    if (d != D_NAMUR) return fellerRules(rif, d, cap);
    std::u32string src = lowerU(toU32(rif)), out, word;                      // word by word, keeping spaces and marks
    for (char32_t ch : src + U" ") {
        bool letter = ch >= 128 ? (ch != U'’' && ch != U'«' && ch != U'»') : std::isalpha((int)ch) != 0;
        if (letter) { word += ch; continue; }
        if (!word.empty()) out += word.size() > 1 ? namurSpell(word) : word;
        word.clear(); out += ch;
    }
    out.pop_back();
    return {out};
}

static std::vector<std::u32string> fellerRules(const std::string& rif, int d, size_t cap) {
    std::u32string src = lowerU(toU32(rif));
    std::vector<std::u32string> forms{U""};
    size_t i = 0;
    while (i < src.size()) {
        bool hit = false;
        for (const Rule& r : kRules) {
            std::u32string g = toU32(r.rif);
            if (src.compare(i, g.size(), g) == 0) {
                // "ea" inside "-eant"/"-ean" stays (rare); only treat word-final or before consonant/space
                std::vector<std::string> alts = split(r.alt[d], "|");
                std::vector<std::u32string> next;
                for (auto& f : forms)
                    for (auto& a : alts) {
                        if (next.size() >= cap) break;
                        next.push_back(f + toU32(a));
                    }
                forms.swap(next);
                i += g.size();
                hit = true;
                break;
            }
        }
        if (!hit) { for (auto& f : forms) f.push_back(src[i]); ++i; }
    }
    return forms;
}

// Spelling skeleton: collapses the regional differences above so that a Feller
// spelling from any region and its rifondou form give (nearly) the same key.
static std::u32string skeleton(const std::string& s) {
    std::u32string u = lowerU(toU32(s));
    // multigraphs first
    const std::pair<const char32_t*, const char32_t*> M[] = {
        {U"tch", U"T"}, {U"dj", U"D"}, {U"sch", U"H"}, {U"xh", U"H"}, {U"jh", U"H"}, {U"sh", U"H"},
        {U"ch", U"H"}, {U"hy", U"H"}, {U"sk", U"H"},
        {U"aedje", U"AD"}, {U"èdje", U"AD"}, {U"adje", U"AD"}, {U"âdje", U"AD"},
        {U"oe", U"W"}, {U"oi", U"W"}, {U"eû", U"W"}, {U"wè", U"W"}, {U"wê", U"W"}, {U"wa", U"W"}, {U"wâ", U"W"},
        {U"ea", U"E"}, {U"ia", U"E"}, {U"ae", U"A"}, {U"ai", U"E"}, {U"aî", U"E"},
        {U"én", U"N"}, {U"in", U"N"}, {U"în", U"N"},
        {U"oû", U"U"}, {U"ou", U"U"},
    };
    for (auto& m : M) replaceAll(u, m.first, m.second);
    std::u32string o;
    for (char32_t c : u) {
        switch (c) {
            case U'h': case U'j': o += U'H'; break;
            case U'å': case U'â': case U'ô': case U'o': case U'ò': o += U'O'; break;
            case U'à': case U'a': o += U'A'; break;
            case U'è': case U'ê': case U'é': case U'e': case U'ë': o += U'E'; break;
            case U'î': case U'i': case U'ì': o += U'I'; break;
            case U'û': case U'u': case U'ù': o += U'Y'; break;
            case '\'': case U'’': case ' ': case '-': break;
            default: o += c;
        }
    }
    // collapse doubled letters
    std::u32string r;
    for (char32_t c : o) if (r.empty() || r.back() != c) r.push_back(c);
    return r;
}

// ───────────────────────── Dictionary ─────────────────────────

struct Row {
    std::string en, wa, fr, pos, ctx, page, src;
    bool flag = false;
    std::vector<std::string> enTerms, enTermsTo;   // folded, "to " stripped / kept
    std::string fen, ffr, fwa;                     // folded fields
    std::u32string skel;
    std::vector<std::string> feller[D_COUNT];     // folded generated Feller forms
};

static std::vector<Row> gRows;

static std::vector<std::string> enTerms(const std::string& en, bool keepTo) {
    std::vector<std::string> out;
    for (auto t : split(en, "; ")) {
        // drop parenthetical notes
        std::string o;
        int depth = 0;
        for (char c : t) { if (c == '(') depth++; else if (c == ')') { if (depth) depth--; } else if (!depth) o += c; }
        o = fold(trim(o));
        if (!keepTo && o.rfind("to ", 0) == 0) o = o.substr(3);
        if (!o.empty()) out.push_back(o);
    }
    return out;
}

static void parseData(std::istream& in) {
    std::string line;
    bool first = true;
    while (std::getline(in, line)) {
        if (!line.empty() && line.back() == '\r') line.pop_back();
        if (first) { first = false; if (line.rfind("english\t", 0) == 0) continue; }
        auto f = split(line, "\t");
        if (f.size() < 8) continue;
        Row r;
        r.en = f[0]; r.wa = f[1]; r.fr = f[2]; r.pos = f[3]; r.ctx = f[4]; r.page = f[5]; r.src = f[6];
        r.flag = f[7] == "yes";
        if (r.wa.empty()) continue;
        r.enTerms = enTerms(r.en, false);
        r.enTermsTo = enTerms(r.en, true);
        r.fen = fold(r.en); r.ffr = fold(r.fr); r.fwa = fold(r.wa);
        r.skel = skeleton(r.wa);
        gRows.push_back(std::move(r));
    }
}

static std::map<std::string, std::string> gGender;            // variants.tsv, kind "gender": ouxh -> m
// other spellings (old, regional, Feller) that point to a rifondou word; only used to read input
static std::multimap<std::string, std::string> gVariants;
static void parseVariants(std::istream& in) {
    std::string line;
    bool first = true;
    while (std::getline(in, line)) {
        if (!line.empty() && line.back() == '\r') line.pop_back();
        if (first) { first = false; continue; }
        auto f = split(line, "\t");
        if (f.size() >= 3 && f[2] == "gender") gGender[lower(f[0])] = f[1];
        else if (f.size() >= 2 && !f[0].empty() && !f[1].empty()) gVariants.emplace(fold(f[0]), f[1]);
    }
}

// nouns take the gender the Esplicant motî gives; words still without one take it from a moti row
static void fillGender() {
    std::map<std::string, std::set<std::string>> g;
    for (auto& r : gRows) if (r.src == "moti" && !r.flag && (r.pos == "m" || r.pos == "f")) g[lower(r.wa)].insert(r.pos);
    for (auto& r : gRows) {
        if ((!r.pos.empty() && r.pos != "m" && r.pos != "f") || r.wa.find(' ') != std::string::npos) continue;
        auto s = gGender.find(lower(r.wa));
        if (s != gGender.end()) { r.pos = s->second; continue; }
        auto it = g.find(lower(r.wa));
        if (r.pos.empty() && it != g.end() && it->second.size() == 1) r.pos = *it->second.begin();
    }
}

static void buildFeller(bool input) {
    for (auto& r : gRows)
        for (int d = 0; d < D_COUNT; ++d) {
            for (auto& f : fellerForms(r.wa, d)) r.feller[d].push_back(lower(toU8(f)));
            if (d == D_NAMUR && input)      // when reading Feller, still accept the looser spellings
                for (auto& f : fellerRules(r.wa, d, 8)) r.feller[d].push_back(lower(toU8(f)));
        }
}

// ───────────────────────── Options ─────────────────────────

enum Lang { L_EN, L_FR, L_WA, L_FELLER, L_NONE };

struct Opts {
    Lang from = L_EN, to = L_WA;
    int dialect = -1;            // -1 = any
    bool all = false;            // show every match, not just the best tier
    bool unchecked = false;      // include rows flagged for review
    bool verbose = false;        // show French/English, context, page
    bool tsv = false, json = false;
    bool gloss = false;          // sentence translation (grammar-aware for en<->wa)
    bool conj = false;           // print conjugation tables
    bool analyze = false;        // analyse Walloon verb forms
    bool fuzzy = true;
    int maxDist = -1;            // edit distance for fuzzy (auto when -1)
    int limit = 12;
    int examples = 0;            // -x: example sentences per word from the parallel text
    bool corpus = false;         // --corpus: search the parallel text only
    std::string dataFile, grammarFile, corpusFile;
    std::vector<std::string> words;
};

static Lang parseLang(std::string s) {
    s = lower(s);
    if (s == "en" || s == "english" || s == "eng") return L_EN;
    if (s == "fr" || s == "french" || s == "fra" || s == "francais" || s == "français") return L_FR;
    if (s == "wa" || s == "rif" || s == "rifondou" || s == "walloon" || s == "walon" || s == "wln") return L_WA;
    if (s == "feller" || s == "fel" || s == "dialect") return L_FELLER;
    return L_NONE;
}
static const char* langName(Lang l) {
    switch (l) { case L_EN: return "English"; case L_FR: return "French"; case L_WA: return "rifondou"; case L_FELLER: return "Feller"; default: return "?"; }
}

static int parseDialect(std::string s) {
    s = fold(s);
    if (s == "any" || s == "all") return -1;
    if (s == "liege" || s == "lg" || s == "east" || s == "liegeois") return D_LIEGE;
    if (s == "namur" || s == "na" || s == "centre" || s == "center" || s == "namurois") return D_NAMUR;
    if (s == "charleroi" || s == "ch" || s == "west" || s == "carolo") return D_CHARLEROI;
    if (s == "south" || s == "bastogne" || s == "sud" || s == "ba") return D_SOUTH;
    return -2;
}

// ───────────────────────── Matching ─────────────────────────

struct Hit { const Row* r; int score; std::string via; };   // via: the matched form (for Feller input)

static bool wordIn(const std::string& hay, const std::string& needle) {
    size_t p = 0;
    auto isW = [](unsigned char c) { return std::isalnum(c) || c >= 0x80; };
    while ((p = hay.find(needle, p)) != std::string::npos) {
        bool a = p == 0 || !isW((unsigned char)hay[p - 1]);
        size_t e = p + needle.size();
        bool b = e >= hay.size() || !isW((unsigned char)hay[e]);
        if (a && b) return true;
        ++p;
    }
    return false;
}

static std::vector<Hit> lookupOnce(const std::string& query, const Opts& o);

// English inflections: eats -> eat, houses -> house, walked -> walk, singing -> sing, cities -> city
static std::vector<std::string> enLemmas(const std::string& w) {
    std::vector<std::string> v;
    auto ends = [&](const char* suf) { size_t n = std::strlen(suf); return w.size() > n + 1 && w.compare(w.size() - n, n, suf) == 0; };
    if (ends("ies")) v.push_back(w.substr(0, w.size() - 3) + "y");
    if (ends("es")) v.push_back(w.substr(0, w.size() - 2));
    if (ends("s") && !ends("ss")) v.push_back(w.substr(0, w.size() - 1));
    if (ends("ied")) v.push_back(w.substr(0, w.size() - 3) + "y");
    if (ends("ed")) { v.push_back(w.substr(0, w.size() - 2)); v.push_back(w.substr(0, w.size() - 1)); }
    if (ends("ing")) { v.push_back(w.substr(0, w.size() - 3)); v.push_back(w.substr(0, w.size() - 3) + "e"); }
    return v;
}

static std::vector<Hit> lookup(const std::string& query, const Opts& o) {
    auto hits = lookupOnce(query, o);
    if (o.from == L_EN && (hits.empty() || hits.front().score < 90) && query.find(' ') == std::string::npos) {
        for (auto& l : enLemmas(fold(trim(query)))) {
            auto h2 = lookupOnce(l, o);
            if (!h2.empty() && h2.front().score >= 90) return h2;
        }
    }
    // a spelling the dictionary does not have, but which is known to stand for a rifondou word: chamia -> xhamea
    if ((o.from == L_WA || o.from == L_FELLER) && (hits.empty() || hits.front().score < 90 || hits.front().via == "~")) {
        auto range = gVariants.equal_range(fold(trim(query)));
        std::vector<Hit> v;
        Opts o2 = o;
        o2.from = L_WA; o2.fuzzy = false;
        static std::deque<Row> bare;                       // the word is known but has no French or English here
        for (auto it = range.first; it != range.second; ++it) {
            bool found = false;
            for (auto& h : lookupOnce(it->second, o2)) if (h.score >= 95) { v.push_back({h.r, 92, lower(trim(query))}); found = true; }
            if (!found && (o.to == L_WA || o.to == L_FELLER)) {
                Row r;
                r.wa = it->second; r.src = "moti"; r.fwa = fold(r.wa); r.flag = false;
                for (int d = 0; d < D_COUNT; ++d) for (auto& f : fellerForms(r.wa, d)) r.feller[d].push_back(lower(toU8(f)));
                bare.push_back(r);
                v.push_back({&bare.back(), 92, lower(trim(query))});
            }
        }
        if (!v.empty()) return v;
    }
    return hits;
}

static std::vector<Hit> lookupOnce(const std::string& query, const Opts& o) {
    std::vector<Hit> hits;
    std::string q = fold(trim(query));
    if (q.empty()) return hits;
    std::string qNoTo = q.rfind("to ", 0) == 0 ? q.substr(3) : q;
    std::string ql = lower(trim(query));
    std::u32string qs = skeleton(query);

    for (const Row& r : gRows) {
        if (r.flag && !o.unchecked) continue;
        if (o.to == L_EN && r.en.empty()) continue;                 // no English for this word yet
        int s = 0;
        std::string via;
        switch (o.from) {
            case L_EN:
                if (std::find(r.enTermsTo.begin(), r.enTermsTo.end(), q) != r.enTermsTo.end()) s = 100;
                else if (std::find(r.enTerms.begin(), r.enTerms.end(), qNoTo) != r.enTerms.end()) s = 90;
                else if (wordIn(r.fen, q)) s = 50;
                break;
            case L_FR:
                if (r.ffr == q) s = lower(r.fr) == ql ? 100 : 95;             // côte is not coté
                else if (wordIn(r.ffr, q)) s = 50;
                break;
            case L_WA:
                if (lower(r.wa) == ql) s = 100;
                else if (r.fwa == q) s = 95;
                else if (r.skel == qs) s = 80;
                else if (wordIn(r.fwa, q)) s = 50;
                break;
            case L_FELLER: {
                int d0 = o.dialect < 0 ? 0 : o.dialect, d1 = o.dialect < 0 ? D_COUNT - 1 : o.dialect;
                for (int d = d0; d <= d1 && s < 100; ++d)
                    for (auto& f : r.feller[d]) {
                        if (f == ql) { s = 100; via = f; break; }
                        if (s < 92 && fold(f) == q) { s = 92; via = f; }
                    }
                if (!s && lower(r.wa) == ql) s = 90;          // already rifondou
                if (!s && r.skel == qs) s = 80;
                if (!s && wordIn(r.fwa, q)) s = 40;
                break;
            }
            default: break;
        }
        if (s) hits.push_back({&r, s, via});
    }

    // fuzzy fallback for Walloon input (also when only phrase-substring matches were found)
    int topScore = 0;
    for (auto& h : hits) topScore = std::max(topScore, h.score);
    if (topScore < 80 && o.fuzzy && (o.from == L_WA || o.from == L_FELLER) && qs.size() >= 3) {
        size_t maxd = o.maxDist >= 0 ? (size_t)o.maxDist : (qs.size() <= 7 ? 1 : 2);     // two letters off in a short word is another word
        size_t best = maxd + 1;
        std::vector<Hit> fz;
        for (const Row& r : gRows) {
            if ((r.flag && !o.unchecked) || (o.to == L_EN && r.en.empty())) continue;
            if (r.skel.size() + maxd < qs.size() || qs.size() + maxd < r.skel.size()) continue;
            size_t d = levenshtein(qs, r.skel);
            if (d > maxd) continue;
            if (d < best) { best = d; fz.clear(); }
            if (d == best) {
                // tie-break on the plain (accent-folded) spelling distance
                size_t raw = levenshtein(toU32(q), toU32(r.fwa));
                fz.push_back({&r, (int)(30 - d * 10 - std::min<size_t>(9, raw)), "~"});
            }
        }
        if (!fz.empty()) {
            for (auto& h : fz) h.score += 30;   // fuzzy (≈51-60) beats phrase-substring (40-50)
            hits = fz;
        }
    }
    auto rank = [](const Hit& h) {
        // prefer: higher score, French->Walloon half (cleaner), plain words over phrases, short glosses
        return std::make_tuple(-h.score, h.r->src == "fr-wa" ? 0 : h.r->src == "denis" || h.r->src == "moti" || h.r->src == "hand" ? 2 : 1, h.r->pos == "phrase" ? 1 : 0,
                               (int)h.r->en.size() / 12);
    };
    std::stable_sort(hits.begin(), hits.end(), [&](const Hit& a, const Hit& b) { return rank(a) < rank(b); });
    if (!o.all && !hits.empty()) {
        int top = hits.front().score;
        int floor = top >= 90 ? 90 : top;   // keep the best tier (exact forms together)
        if (top == 100 && o.from != L_EN) floor = 100;   // cou is not coû or çou: an exact spelling, accents included, stands alone
        hits.erase(std::remove_if(hits.begin(), hits.end(), [&](const Hit& h) { return h.score < floor; }), hits.end());
    }
    return hits;
}

static std::vector<std::string> outputsFor(const Hit& h, const Opts& o) {
    const Row& r = *h.r;
    switch (o.to) {
        case L_EN: { std::vector<std::string> v; for (auto& t : split(r.en, "; ")) if (!t.empty()) v.push_back(t); return v; }
        case L_FR: return {r.fr};
        case L_WA: return {r.wa};
        case L_FELLER: {
            std::vector<std::string> v;
            int d0 = o.dialect < 0 ? 0 : o.dialect, d1 = o.dialect < 0 ? D_COUNT - 1 : o.dialect;
            for (int d = d0; d <= d1; ++d)
                for (auto& f : r.feller[d]) {
                    std::string s = o.dialect < 0 ? f + " (" + kDialectName[d] + ")" : f;
                    if (std::find(v.begin(), v.end(), s) == v.end()) v.push_back(s);
                }
            return v;
        }
        default: return {};
    }
}

// ───────────────────────── Output ─────────────────────────

static std::string lower(const std::string& s);
#include "corpus.hpp"

static std::map<std::string, std::string> gEnVerb;             // ENVERB: English verb (phrase) -> Walloon, learned from the parallel text
static std::map<std::string, std::string> gNames;              // NAME: English name -> Walloon spelling
static std::map<std::string, std::pair<std::string, std::string>> gPick;     // ENPICK: "n:window" -> (finiesse, f)
static std::map<std::string, std::string> gWaPick;            // Walloon noun -> its everyday English word
static std::multimap<std::string, std::pair<std::string, std::string>> gWaWord;   // WAWORD: wa -> (en, pos), Walloon -> English only
static std::map<std::string, std::pair<std::string, std::string>> gWaPhrase;      // WAPHRASE: wa words -> (en, kind)
static std::map<std::string, std::string> gWaVerbPick, gReflEn;                   // WAVERB lemma en; WAREFL lemma en (s' drovi -> open)
static std::map<std::string, std::string> gWaFem;             // WAFEM: masculine adjective -> feminine
static std::map<std::string, std::pair<std::string, std::string>> gEnWord;   // ENWORD: english -> (walloon, gender)


// Walloon spellings in a row, without notes in brackets: "måjhon (f), cinse" -> {måjhon, cinse}
static std::vector<std::string> plainForms(const std::string& s) {
    std::vector<std::string> v;
    for (auto t : split(s, ",")) {
        for (auto u : split(t, ";")) {
            size_t b = u.find('(');
            if (b != std::string::npos) u = u.substr(0, b);
            u = trim(u);
            if (u.size() > 1 && std::find(v.begin(), v.end(), u) == v.end()) v.push_back(u);
        }
    }
    return v;
}

// What to look for in the parallel text: the input on its own side, plus the
// Walloon forms of the dictionary answers (and their French forms for French input).
static void examplesFor(const std::string& input, const std::vector<std::pair<std::string, const Hit*>>& outs, const Opts& o,
                        std::vector<std::string> s[3]) {
    auto add = [](std::vector<std::string>& v, const std::string& x) { if (std::find(v.begin(), v.end(), x) == v.end()) v.push_back(x); };
    if (o.from == L_WA || o.from == L_FELLER) add(s[CS_WA], input);
    if (o.from == L_FR) add(s[CS_FR], input);
    if (o.from == L_EN) add(s[CS_EN], input);
    for (auto& p : outs) {
        for (auto& w : plainForms(p.second->r->wa)) add(s[CS_WA], w);
        if (o.from == L_FR) for (auto& f : plainForms(p.second->r->fr)) add(s[CS_FR], f);
    }
}

static int sideOf(int lang) { return lang == L_FR ? CS_FR : lang == L_EN ? CS_EN : CS_WA; }

static std::string jsonEsc(const std::string& s) {
    std::string o;
    for (char c : s) {
        if (c == '"' || c == '\\') { o += '\\'; o += c; }
        else if (c == '\n') o += "\\n";
        else if ((unsigned char)c < 0x20) { char b[8]; std::snprintf(b, sizeof b, "\\u%04x", c); o += b; }
        else o += c;
    }
    return o;
}

static void printResult(const std::string& word, const std::vector<Hit>& hits, const Opts& o, bool& firstJson) {
    // unique outputs in order
    std::vector<std::pair<std::string, const Hit*>> outs;
    std::set<std::string> seen;
    for (auto& h : hits)
        for (auto& s : outputsFor(h, o))
            if (seen.insert(s + "\x1f" + (o.verbose ? h.r->fr + h.r->ctx : "")).second) outs.push_back({s, &h});
    if ((int)outs.size() > o.limit && !o.all) outs.resize(o.limit);

    if (o.json) {
        std::cout << (firstJson ? "" : ",\n") << "  {\"input\":\"" << jsonEsc(word) << "\",\"results\":[";
        firstJson = false;
        for (size_t i = 0; i < outs.size(); ++i) {
            const Row& r = *outs[i].second->r;
            std::cout << (i ? "," : "") << "\n    {\"output\":\"" << jsonEsc(outs[i].first) << "\",\"rifondou\":\"" << jsonEsc(r.wa)
                      << "\",\"english\":\"" << jsonEsc(r.en) << "\",\"french\":\"" << jsonEsc(r.fr) << "\",\"pos\":\"" << jsonEsc(r.pos)
                      << "\",\"context\":\"" << jsonEsc(r.ctx) << "\",\"page\":" << (r.page.empty() ? "null" : r.page)
                      << ",\"fuzzy\":" << (outs[i].second->via == "~" ? "true" : "false") << ",\"checked\":" << (r.flag ? "false" : "true") << "}";
        }
        std::cout << (outs.empty() ? "]" : "\n  ]");
        if (o.examples > 0) {
            std::vector<std::string> s[3];
            examplesFor(word, outs, o, s);
            auto ex = collectExamples(s, (size_t)o.examples);
            std::cout << ",\"examples\":[";
            for (size_t i = 0; i < ex.size(); ++i)
                std::cout << (i ? "," : "") << "{\"walloon\":\"" << jsonEsc(ex[i]->wa) << "\",\"english\":\"" << jsonEsc(ex[i]->en)
                          << "\",\"french\":\"" << jsonEsc(ex[i]->fr) << "\"}";
            std::cout << "]";
        }
        std::cout << "}";
        return;
    }
    if (o.tsv) {
        if (outs.empty()) std::cout << word << "\t\t\t\t\t\n";
        for (auto& p : outs) {
            const Row& r = *p.second->r;
            std::cout << word << '\t' << p.first << '\t' << r.wa << '\t' << r.en << '\t' << r.fr << '\t' << r.page
                      << (p.second->via == "~" ? "\tfuzzy" : "\t") << '\n';
        }
        return;
    }
    if (outs.empty() && o.from == L_EN && (o.to == L_WA || o.to == L_FELLER)) {
        // words, verbs and names learned from the parallel text (grammar.tsv ENWORD / ENVERB / NAME)
        std::string lw = lower(word), found, kind;
        if (gEnWord.count(lw)) { found = gEnWord.at(lw).first; kind = gEnWord.at(lw).second; }
        else if (gEnVerb.count(lw)) { found = gEnVerb.at(lw); kind = "verb"; }
        else for (auto& kv : gNames) if (lower(kv.first) == lw) { found = kv.second; kind = "name"; }
        if (!found.empty() && o.to == L_FELLER && kind != "name") {
            std::string conv;
            for (auto& tok : split(found, " ")) conv += (conv.empty() ? "" : " ") + lower(toU8(fellerForms(tok, o.dialect < 0 ? D_NAMUR : o.dialect).front()));
            found = conv;
        }
        if (!found.empty()) {
            if (o.json) {
                std::cout << (firstJson ? "" : ",\n") << "  {\"input\":\"" << jsonEsc(word) << "\",\"results\":[{\"output\":\"" << jsonEsc(found)
                          << "\",\"source\":\"parallel text\",\"pos\":\"" << jsonEsc(kind) << "\"}]}";
                firstJson = false;
            } else std::cout << word << "  →  " << found << "   (" << kind << "; from the parallel text, not in the dictionary)\n";
            return;
        }
    }
    if (outs.empty()) {
        std::cout << word << "  →  (no match)\n";
        if (o.examples > 0) {
            size_t n = corpusCount(word, sideOf(o.from));
            if (n) {
                std::cout << "  not in the dictionary, but used in " << n << " sentence" << (n > 1 ? "s" : "") << " of the parallel text:\n";
                std::vector<std::string> s[3];
                s[sideOf(o.from)].push_back(word);
                printExamples(s, o.examples, "    ");
            }
        }
        return;
    }
    auto showExamples = [&] {
        if (o.examples <= 0) return;
        std::vector<std::string> s[3];
        examplesFor(word, outs, o, s);
        std::ostringstream buf;
        auto* old = std::cout.rdbuf(buf.rdbuf());
        printExamples(s, o.examples, "    ");
        std::cout.rdbuf(old);
        if (!buf.str().empty()) std::cout << "  examples:\n" << buf.str();
    };
    bool fuzzy = outs.front().second->via == "~";
    if (fuzzy && !o.verbose) {                                  // near spellings are suggestions, not translations
        std::cout << word << "  →  (no match)   did you mean: ";
        std::set<std::string> w;
        for (auto& p : outs) {
            if (w.size() == 5) break;
            if (!w.insert(p.second->r->wa).second) continue;
            std::cout << (w.size() > 1 ? ", " : "") << p.second->r->wa;
            if (o.to == L_EN || o.to == L_FR) std::cout << " (" << split(p.first, ";").front() << ")";
        }
        std::cout << '\n';
        return;
    }
    if (!o.verbose) {
        std::cout << word << "  →  ";
        for (size_t i = 0; i < outs.size(); ++i) std::cout << (i ? ", " : "") << outs[i].first;
        if (fuzzy) std::cout << "   (closest spelling match)";
        std::cout << '\n';
        if (o.from != L_EN && hits.front().score == 100) {          // words that differ only by their accents
            Opts oa = o; oa.all = true; oa.fuzzy = false;
            std::set<std::string> done;
            std::string other;
            for (auto& h : lookupOnce(word, oa)) {
                if (h.score < 91 || h.score > 99) continue;
                std::string w = o.from == L_FR ? lower(h.r->fr) : lower(h.r->wa);
                auto ou = outputsFor(h, o);
                bool shown = false;                                // already in the answer
                for (auto& p : outs) if (!ou.empty() && p.first == ou.front()) shown = true;
                if (ou.empty() || shown || done.size() >= 5 || !done.insert(w).second) continue;
                other += (other.empty() ? "" : "; ") + w + " = " + split(ou.front(), ";").front();
            }
            if (!other.empty()) std::cout << "  (with other accents: " << other << ")\n";
        }
        showExamples();
        return;
    }
    std::cout << word << (fuzzy ? "   (closest spelling match)" : "") << '\n';
    for (auto& p : outs) {
        const Row& r = *p.second->r;
        std::cout << "  " << p.first;
        std::string info;
        if (o.to != L_WA) info += "rifondou: " + r.wa;
        if (o.to != L_EN) info += std::string(info.empty() ? "" : "; ") + "English: " + r.en;
        if (o.to != L_FR) info += std::string(info.empty() ? "" : "; ") + "French: " + r.fr;
        if (!r.ctx.empty()) info += "; context: " + r.ctx;
        if (!r.pos.empty()) info += "; " + r.pos;
        if (!r.page.empty()) info += "; p. " + r.page;
        if (r.flag) info += "; UNCHECKED";
        std::cout << "    [" << info << "]\n";
    }
    showExamples();
}

#include "grammar.hpp"
#include "wa2en.hpp"

// Word-by-word gloss of a sentence: tries 3-, 2- and 1-word chunks.
static void glossSentence(const std::string& line, const Opts& o) {
    std::vector<std::string> toks;
    {
        std::string cur;
        for (char c : line) {
            if (c == ' ' || c == ',' || c == '.' || c == '!' || c == '?' || c == ';' || c == ':' || c == '"') {
                if (!cur.empty()) { toks.push_back(cur); cur.clear(); }
            } else cur += c;
        }
        if (!cur.empty()) toks.push_back(cur);
    }
    Opts o2 = o; o2.all = false;
    std::string outLine;
    for (size_t i = 0; i < toks.size();) {
        bool done = false;
        for (size_t n = std::min<size_t>(3, toks.size() - i); n >= 1 && !done; --n) {
            std::string chunk;
            for (size_t k = 0; k < n; ++k) chunk += (k ? " " : "") + toks[i + k];
            o2.fuzzy = (n == 1) && o.fuzzy;
            auto hits = lookup(chunk, o2);
            if (!hits.empty() && (hits.front().score >= 90 || (n == 1 && hits.front().via == "~"))) {
                auto outs = outputsFor(hits.front(), o2);
                std::string best = outs.empty() ? chunk : outs.front();
                if (o.to == L_EN) best = split(best, "; ").front();
                outLine += (outLine.empty() ? "" : " ") + best;
                if (o.verbose) std::cout << "  " << chunk << "  →  " << best << (hits.front().via == "~" ? "  (closest)" : "") << '\n';
                i += n; done = true;
            }
            if (n == 1 && !done && !hits.empty()) {
                auto outs = outputsFor(hits.front(), o2);
                std::string best = outs.empty() ? chunk : outs.front();
                if (o.to == L_EN) best = split(best, "; ").front();
                outLine += (outLine.empty() ? "" : " ") + best + "?";
                if (o.verbose) std::cout << "  " << chunk << "  →  " << best << "  (partial match)\n";
                ++i; done = true;
            }
            if (n == 1 && !done) {
                outLine += (outLine.empty() ? "" : " ") + std::string("[") + chunk + "]";
                if (o.verbose) std::cout << "  " << chunk << "  →  ?\n";
                ++i; done = true;
            }
        }
    }
    std::cout << outLine << '\n';
}

// ───────────────────────── Main ─────────────────────────

static void usage() {
    std::cout <<
R"(walon )" << kVersion << R"( — English / French / Walloon dictionary tool

USAGE
  walon [options] WORD...          look up each word (or phrase in quotes)
  walon [options] < words.txt      one word or phrase per line
  walon [options] -i               interactive prompt

LANGUAGES (-f from, -t to)
  en        English
  fr        French
  wa        Walloon, rifondou (standard) spelling   [aliases: rif, rifondou, walloon]
  feller    Walloon, Feller (regional) spelling — needs or accepts -d

OPTIONS
  -f, --from LANG      input language            (default: en)
  -t, --to LANG        output language           (default: wa)
  -d, --dialect NAME   Feller region: liege, namur, charleroi, south, any (default: any)
  -v, --verbose        show the other languages, context, word type and page
  -a, --all            show every match, not just the best ones
  -n, --limit N        max results per word      (default: 12)
  -u, --unchecked      include rows flagged for review (scan errors possible)
  -g, --gloss          treat each input as a sentence: word-by-word gloss
                       (a sentence that is in the parallel text gets its
                       human translation, in any of en / fr / wa)
  -x, --examples [N]   add N example sentences (default 3) from the
                       French/Walloon parallel text under each answer
      --corpus         search the parallel text only (input in -f en, fr or wa)
      --corpus-file F  use this sentence TSV (french, walloon, english) instead
      --no-fuzzy       no closest-spelling fallback for Walloon input
      --dist N         max spelling distance for the fallback (default: auto)
      --tsv            tab-separated output
      --json           JSON output
      --data FILE      use this lexicon TSV instead of the built-in one
      --dialects       list Feller regions and the spelling rules used
      --stats          show dictionary statistics
  -h, --help           this help
      --version        version and source

EXAMPLES
  walon house                          English → rifondou
  walon -f en -t feller -d liege house English → Liège Feller spelling
  walon -f feller -d liege mohon       Liège Feller → rifondou   (måjhon)
  walon -f feller -t en pèchon         any Feller → English
  walon -f wa -t feller -d namur tchapea   rifondou → Namur Feller (tchapia)
  walon -f fr -t wa -v maison          French → rifondou, with details
  walon -f wa -t en -g "dji vos voe voltî"   word-by-word gloss
  walon -x castle                      castle → tchestea, with example sentences
  walon -f wa --corpus tchestea        every use of "tchestea" in the parallel text
  walon -f fr -t wa -g "Alex entra."   sentence from the parallel text
  walon -f en --corpus castle          every "castle" sentence, in wa / en / fr

NOTES
  Feller spellings are produced from rifondou by rule (xh, jh, sch, sh, å,
  ea, ae, oe, oi, ai, én) and are approximate: real Feller spellings vary by
  village and writer. Input in Feller is matched exactly first, then by a
  spelling skeleton, then by closest spelling.
  Data: Y. Bauthière, Motî d' potche (© Yoran Embanner 2009); English added.
  Example sentences: "Le jour où Monsieur est revenu" / "Li djoû k' Monsieu
  a rivnou", aligned sentence by sentence, with an added English translation.
)";
}

static void showDialects() {
    std::cout << "Feller regions and the rifondou → Feller rules used (alternatives separated by |)\n\n";
    std::printf("  %-8s", "rif.");
    for (int d = 0; d < D_COUNT; ++d) std::printf("%-18s", kDialectLabel[d]);
    std::cout << '\n';
    for (const Rule& r : kRules) {
        std::cout << "  " << r.rif;
        for (int pad = (int)toU32(r.rif).size(); pad < 8; ++pad) std::cout << ' ';
        for (int d = 0; d < D_COUNT; ++d) {
            std::string a = r.alt[d];
            std::cout << a;
            for (int pad = (int)toU32(a).size(); pad < 18; ++pad) std::cout << ' ';
        }
        std::cout << '\n';
    }
    std::cout << "\n  -d names: liege (lg, east), namur (na, centre), charleroi (ch, west), south (bastogne), any\n";
}

int main(int argc, char** argv) {
    std::vector<std::string> args;
#ifdef _WIN32
    SetConsoleOutputCP(CP_UTF8);
    SetConsoleCP(CP_UTF8);
    {
        int wargc = 0;
        LPWSTR* wargv = CommandLineToArgvW(GetCommandLineW(), &wargc);
        for (int i = 1; i < wargc; ++i) {
            int n = WideCharToMultiByte(CP_UTF8, 0, wargv[i], -1, nullptr, 0, nullptr, nullptr);
            std::string s(n > 0 ? n - 1 : 0, '\0');
            WideCharToMultiByte(CP_UTF8, 0, wargv[i], -1, &s[0], n, nullptr, nullptr);
            args.push_back(s);
        }
        LocalFree(wargv);
    }
#else
    for (int i = 1; i < argc; ++i) args.push_back(argv[i]);
#endif
    (void)argc; (void)argv;

    Opts o;
    bool interactive = false, stats = false, dialects = false;
    auto need = [&](size_t& i) -> std::string {
        if (i + 1 >= args.size()) { std::cerr << "walon: " << args[i] << " needs a value\n"; std::exit(2); }
        return args[++i];
    };
    for (size_t i = 0; i < args.size(); ++i) {
        const std::string& a = args[i];
        if (a == "-h" || a == "--help" || a == "/?") { usage(); return 0; }
        else if (a == "--version") { std::cout << "walon " << kVersion << "\nData: Lucien Mahin's Les 3000 mots walons. Esplicant motî do walon (Lucyin Mahin, Pablo Saratxaga), https://moti.walon.org, adapted. Ch. Denis, Dictionnaire français-wallon (Namur), adapted. English glosses added.\nExample sentences: Le jour où Monsieur est revenu / Li djoû k' Monsieu a rivnou (2,704 aligned French/Walloon sentences, with English translations added).\nLi Ptit Prince, Lorint Hendschel's Walloon translation (2000) of Le Petit Prince, A. de Saint-Exupéry (1,484 aligned sentences, English added; left out if built without ptitprince.tsv).\n"; return 0; }
        else if (a == "-f" || a == "--from") { o.from = parseLang(need(i)); if (o.from == L_NONE) { std::cerr << "walon: unknown language '" << args[i] << "' (en, fr, wa, feller)\n"; return 2; } }
        else if (a == "-t" || a == "--to") { o.to = parseLang(need(i)); if (o.to == L_NONE) { std::cerr << "walon: unknown language '" << args[i] << "' (en, fr, wa, feller)\n"; return 2; } }
        else if (a == "-d" || a == "--dialect") { o.dialect = parseDialect(need(i)); if (o.dialect == -2) { std::cerr << "walon: unknown dialect '" << args[i] << "' (liege, namur, charleroi, south, any)\n"; return 2; } }
        else if (a == "-v" || a == "--verbose") o.verbose = true;
        else if (a == "-a" || a == "--all") o.all = true;
        else if (a == "-u" || a == "--unchecked") o.unchecked = true;
        else if (a == "-g" || a == "--gloss") o.gloss = true;
        else if (a == "-i" || a == "--interactive") interactive = true;
        else if (a == "-c" || a == "--conj") o.conj = true;
        else if (a == "--analyze" || a == "--analyse") o.analyze = true;
        else if (a == "-n" || a == "--limit") o.limit = std::max(1, std::atoi(need(i).c_str()));
        else if (a == "--no-fuzzy") o.fuzzy = false;
        else if (a == "--dist") o.maxDist = std::atoi(need(i).c_str());
        else if (a == "--tsv") o.tsv = true;
        else if (a == "--json") o.json = true;
        else if (a == "--data") o.dataFile = need(i);
        else if (a == "--grammar") o.grammarFile = need(i);
        else if (a == "--stats") stats = true;
        else if (a == "-x" || a == "--examples") {
            o.examples = 3;
            if (i + 1 < args.size() && !args[i + 1].empty() && std::all_of(args[i + 1].begin(), args[i + 1].end(), ::isdigit))
                o.examples = std::max(1, std::atoi(args[++i].c_str()));
        }
        else if (a == "--corpus") o.corpus = true;
        else if (a == "--corpus-file") o.corpusFile = need(i);
        else if (a == "--dialects") dialects = true;
        else if (a.size() > 1 && a[0] == '-' && a != "-") { std::cerr << "walon: unknown option " << a << " (try --help)\n"; return 2; }
        else o.words.push_back(a);
    }
    if (dialects) { showDialects(); return 0; }

    if (!o.dataFile.empty()) {
        std::ifstream f(o.dataFile, std::ios::binary);
        if (!f) { std::cerr << "walon: cannot open " << o.dataFile << '\n'; return 1; }
        parseData(f);
    } else {
#ifndef WALON_NO_EMBED
        std::string s(reinterpret_cast<const char*>(kWalonData), kWalonDataLen);
        std::istringstream in(s);
        parseData(in);
#else
        std::cerr << "walon: built without data; use --data lexicon.tsv\n";
        return 1;
#endif
    }
#ifndef WALON_NO_EMBED
    {
        std::string vs(reinterpret_cast<const char*>(kVariantData), kVariantDataLen);
        std::istringstream vin(vs);
        parseVariants(vin);
    }
#endif
    fillGender();
    if (o.from == L_FELLER || o.to == L_FELLER) {
        buildFeller(o.from == L_FELLER);
        gNamurMode = o.to == L_FELLER && o.dialect == D_NAMUR;
    }
#ifndef WALON_NO_EMBED
    {
        std::string gs(reinterpret_cast<const char*>(kGrammarData), kGrammarDataLen);
        std::istringstream gin(gs);
        loadGrammar(gin);
    }
#endif
    if (!o.grammarFile.empty()) {
        std::ifstream gf(o.grammarFile, std::ios::binary);
        if (!gf) { std::cerr << "walon: cannot open " << o.grammarFile << '\n'; return 1; }
        gIrr.clear(); gIrrForms.clear(); gFunc.clear(); gFuncAll.clear(); gEnFunc.clear(); gIdioms.clear(); gPick.clear(); gWaFem.clear(); gWaPick.clear(); gWaWord.clear(); gWaPhrase.clear(); gWaVerbPick.clear(); gReflEn.clear(); gNamurVerbs.clear(); gNamurWords.clear();
        loadGrammar(gf);
    }

    if (!o.corpusFile.empty()) {
        std::ifstream cf(o.corpusFile, std::ios::binary);
        if (!cf) { std::cerr << "walon: cannot open " << o.corpusFile << '\n'; return 1; }
        loadCorpus(cf);
    }
#ifndef WALON_NO_EMBED
    else {
        std::string cs(reinterpret_cast<const char*>(kCorpusData), kCorpusDataLen);
        std::istringstream cin2(cs);
        loadCorpus(cin2);
    }
#endif

    if (stats) {
        size_t checked = 0; std::set<std::string> wa, en, fr;
        for (auto& r : gRows) { if (!r.flag) checked++; wa.insert(r.wa); en.insert(r.en); fr.insert(r.fr); }
        std::cout << "rows: " << gRows.size() << " (" << checked << " checked)\n"
                  << "distinct rifondou forms: " << wa.size() << "\ndistinct English glosses: " << en.size()
                  << "\ndistinct French forms: " << fr.size()
                  << "\nother spellings (variants.tsv): " << gVariants.size()
                  << "\nparallel sentences (French/Walloon/English): " << gCorpus.size() << '\n';
        return 0;
    }
    if (!o.conj && !o.analyze && !o.corpus && o.from == o.to && o.from != L_FELLER && o.from != L_WA) { std::cerr << "walon: input and output language are the same\n"; return 2; }

    bool firstJson = true;
    if (o.json) std::cout << "[\n";
    auto handle = [&](const std::string& w) {
        std::string t = trim(w);
        if (t.empty()) return;
        if (o.corpus) {
            std::vector<std::string> s[3];
            s[sideOf(o.from)].push_back(t);
            size_t total = corpusCount(t, sideOf(o.from));
            std::cout << t << "  →  " << total << " sentence" << (total == 1 ? "" : "s") << '\n';
            printExamples(s, o.all ? gCorpus.size() : (size_t)o.limit, "  ");
            return;
        }
        if (o.gloss && o.from != o.to && o.from != L_FELLER && o.to != L_FELLER) {
            TMHit tm = corpusSentence(t, sideOf(o.from));
            const std::string* out = tm.p ? &tm.p->text(sideOf(o.to)) : nullptr;
            // a close (not exact) match only counts for longer sentences, so short
            // grammar sentences ("I had sung") still go to the grammar engine
            if (tm.p && tm.pct < 100 && toU32(t).size() < 25) out = nullptr;
            if (out && !out->empty()) {
                std::cout << *out << '\n';
                if (tm.pct < 100)
                    std::cout << "  (closest sentence in the parallel text, " << tm.pct << "% similar: "
                              << tm.p->text(sideOf(o.from)) << ")\n";
                else if (o.verbose) std::cout << "  (human translation from the parallel text)\n";
                return;
            }
        }
        if (o.gloss && o.from == L_EN && (o.to == L_WA || o.to == L_FELLER)) {
            GenResult g = englishText(t);
            std::string outText = gNamurMode ? namurSentence(g.text) : g.text;
            if (o.to == L_FELLER && !gNamurMode) {   // convert word by word to the chosen Feller region
                std::string conv;
                for (auto& tok : split(g.text, " ")) {
                    auto ff = fellerForms(tok, o.dialect < 0 ? D_LIEGE : o.dialect);
                    conv += (conv.empty() ? "" : " ") + lower(toU8(ff.front()));
                }
                outText = conv;
                if (!outText.empty()) outText[0] = (char)std::toupper((unsigned char)outText[0]);
            }
            std::cout << outText << '\n';
            if (o.verbose) for (auto& n : g.notes) std::cout << "  note: " << n << '\n';
        } else if (o.gloss && (o.from == L_WA || o.from == L_FELLER) && o.to == L_EN) {
            W2E r = walloonToEnglish(t, o);
            std::cout << r.text << '\n';
        } else if (o.gloss) glossSentence(t, o);
        else if (o.analyze) {
            auto an = analyseVerb(lower(t));
            static const char* tn[] = {"present", "imperfect", "future", "conditional", "past participle", "gerund", "infinitive", "past"};
            static const char* pn[] = {"dji", "ti", "i/ele", "nos", "vos", "i (pl.)"};
            if (an.empty()) std::cout << t << "  →  not recognised as a verb form\n";
            for (auto& a : an)
                std::cout << t << "  →  " << a.lemma << " (to " << enBaseOfVerb(a.lemma) << "), " << tn[a.tense]
                          << (a.person >= 0 ? std::string(", ") + pn[a.person] : "") << '\n';
        } else if (o.conj) printConjugation(lower(t));
        else if (o.from == L_EN && (o.to == L_WA || o.to == L_FELLER) && !o.json && !o.tsv && t.find(' ') == std::string::npos &&
                 [&] { int tt = T_PRES; std::string b = enLemma(lower(t), tt); return !b.empty() && (tt == T_PAST || tt == T_PP); }()) {
            // English past tense / participle: show the Walloon perfect (died -> a morou)
            int tt = T_PRES;
            std::string base = enLemma(lower(t), tt);
            std::string inf = waVerbFor(base);
            Verb v = conjugate(inf);
            std::string pp = v.pp.empty() ? inf : v.pp;
            std::cout << t << "  →  dj' a " << pp << " (I " << t << ") · il a " << pp << " (he " << t << ")"
                      << "    [verb " << inf << " = to " << base << ", past participle " << pp << "]\n";
            if (o.verbose) printResult("to " + base, lookup("to " + base, o), o, firstJson);
        }
        else if (!printInflected(t, o, firstJson)) printResult(t, lookup(t, o), o, firstJson);
    };

    if (interactive) {
        std::cerr << "walon: " << langName(o.from) << " → " << langName(o.to)
                  << (o.dialect >= 0 ? std::string(" (") + kDialectName[o.dialect] + ")" : "")
                  << ". Type a word, or :q to quit.\n";
        std::string line;
        while (std::cerr << "> " << std::flush, std::getline(std::cin, line)) {
            if (trim(line) == ":q" || trim(line) == ":quit") break;
            handle(line);
        }
    } else if (!o.words.empty()) {
        if (o.gloss) {   // all words form one sentence
            std::string s;
            for (auto& w : o.words) s += (s.empty() ? "" : " ") + w;
            handle(s);
        } else for (auto& w : o.words) handle(w);
    } else {
        std::string line;
        while (std::getline(std::cin, line)) handle(line);
    }
    if (o.json) std::cout << "\n]\n";
    return 0;
}
