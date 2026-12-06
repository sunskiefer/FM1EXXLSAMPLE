/* FM1EXXLSAMPLE - the FM1 engines of FM1EXXL as a firmware for the Akai MPC Sample (stock firmware 1.3.0.12, card autorun).
 * One engine at a time, picked at start-up. GPL-3.0 (see LICENSE): the engine driver fw.h is FM1EXXL's, after EFM Rack
 * (slimtome-svg/efm-rack, GPL-3.0-or-later); every engine keeps its own licence.
 *
 *   fm1exxlsample <FM1EXXLSAMPLE folder>      (engines in <folder>/engines/ as .fm1x files, saves in <folder>/saves/)
 *
 * Controls (approved layout, see layout.txt):
 *   PICKER: encoder = scroll, PLAY = load.
 *   ENGINE: encoder = SELECT, fader = MASTER, K1-K3 = bank 1 KNOB 1/2/3 or bank 2 KNOB 4/PRESET/ALGO,
 *           SHIFT + pad 13/14 = bank 1/2, SHIFT + pad 15 = BUTTONS/KEYS, SHIFT + pad 16 = back to PICKER,
 *           BUTTONS pads 1-16: OCT- OCT+ - - / FX SEL ENV LFO / EDIT GLO HOME SAVE / ARP SEQ PLAY REC,
 *           KEYS pads 1-16: chromatic, SHIFT + pad 1/2 = keys down/up (all 27 FM-1 keys). */
#include <algorithm>
#include <dirent.h>
#include <math.h>
#include <signal.h>
#include <string>
#include <sys/stat.h>
#include <vector>
#include "hw.h"
#include "fw.h"
#include "font5x7.h"

#define VERSION "0.0.4-test"

/* ---------------------------------------------------------------------------------------------- layout */
static const int PADNOTE[16] = {37, 36, 42, 82, 40, 38, 46, 44, 48, 47, 45, 43, 49, 55, 51, 53};   /* pad 1 (bottom left) .. 16 */
enum { N_SHIFT = 49, N_PLAY = 82, CC_K1 = 16, CC_FADER = 20, CC_ENC = 100 };
/* FM-1 buttons (fw.h ids): 0 OCT- 1 OCT+ 2 FX 3 SEL 4 ENV 5 LFO 6 EDIT 7 GLO 8 HOME 9 SAVE 10 ARP 11 SEQ 12 PLAY 13 REC */
static const int BTN_OF_PAD[16] = {0, 1, -1, -1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 11, 12, 13};

/* encoder roles (fw.h turn()): 0 SELECT 1 ALGO 2 PRESET 3-6 KNOB 1-4 */
static const int BANK_ROLE[2][3] = {{3, 4, 5}, {6, 2, 1}};
static const char *const ROLE_FALLBACK[7] = {"SELECT", "ALGO", "PRESET", "KNOB 1", "KNOB 2", "KNOB 3", "KNOB 4"};
enum { SH_BANK1 = 12, SH_BANK2 = 13, SH_MODE = 14, SH_PICKER = 15, SH_KEYDN = 0, SH_KEYUP = 1 };
enum { KEY_OFS_MAX = 11, KEY_LOW = 53 };   /* pads 1-16 play the FM1 keyboard's notes F3 (MIDI 53) + ofs .. +15; ofs 0 and 11 reach all 27 (F3..G5) */
/* KEYS sends MIDI notes on channel 1 with the pad's velocity, as FM1EXXL's pads do on the Force: in the QEMU test of all
 * 190 engines, 168 answer MIDI notes and 75 answer the FM1's keyboard keys (one, SPELLBOX, only the keys). */

/* ---------------------------------------------------------------------------------------------- drawing */
static uint32_t rgb(int r, int g, int b) { return (uint32_t)(r << 16 | g << 8 | b); }
static const uint32_t C_BG = 0x101014, C_TXT = 0xF0F0F0, C_DIM = 0x8A8A96, C_ACC = 0xA070FF, C_SEL = 0x3A2A66;

static void fill(Screen &s, int x, int y, int w, int h, uint32_t c) {
    for (int j = std::max(0, y); j < std::min(SH, y + h); j++)
        for (int i = std::max(0, x); i < std::min(SW, x + w); i++) s.px[j * SW + i] = c;
}
/* text from the left at (x, y) top, scale sc (5x7 glyphs: 6*sc px advance, 7*sc px high); unknown signs = space */
static int text(Screen &s, int x, int y, const std::string &t, int sc, uint32_t c, int max_chars = 999) {
    int n = 0;
    for (char ch : t) {
        if (n >= max_chars) break;
        char u = (char)toupper((unsigned char)ch);
        const char *at = strchr(FONT_CHARS, u);
        if (u && at) {
            const uint8_t *g = FONT_ROWS[at - FONT_CHARS];
            for (int r = 0; r < 7; r++)
                for (int k = 0; k < 5; k++)
                    if (g[r] >> (4 - k) & 1) fill(s, x + n * 6 * sc + k * sc, y + r * sc, sc, sc, c);
        }
        n++;
    }
    return x + n * 6 * sc;
}

/* ---------------------------------------------------------------------------------------------- files */
static std::string g_dir;
static bool read_file(const std::string &p, std::vector<uint8_t> &out) {
    FILE *f = fopen(p.c_str(), "rb"); if (!f) return false;
    uint8_t b[65536]; size_t n; out.clear();
    while ((n = fread(b, 1, sizeof b, f)) > 0) out.insert(out.end(), b, b + n);
    fclose(f); return true;
}
static bool write_file(const std::string &p, const void *d, size_t n) {   /* tmp + rename: a power-off never leaves half a file */
    std::string t = p + ".tmp";
    FILE *f = fopen(t.c_str(), "wb"); if (!f) return false;
    bool ok = fwrite(d, 1, n, f) == n; ok = fflush(f) == 0 && ok; fsync(fileno(f)); fclose(f);
    return ok && rename(t.c_str(), p.c_str()) == 0;
}
static std::string display_name(const std::string &slug) {   /* "dub-1.5.0" -> "DUB 1.5.0" */
    std::string s = slug;
    size_t v = std::string::npos;
    for (size_t i = 0; i + 1 < s.size(); i++) if (s[i] == '-' && isdigit((unsigned char)s[i + 1])) { v = i; break; }
    std::string name = v == std::string::npos ? s : s.substr(0, v), ver = v == std::string::npos ? "" : s.substr(v + 1);
    for (auto &c : name) c = c == '-' ? ' ' : (char)toupper((unsigned char)c);
    for (auto &c : ver) c = (char)toupper((unsigned char)c);
    return ver.empty() ? name : name + " " + ver;
}
struct Engine { std::string slug, file, name, info; };
/* covers/<slug>.txt from the engines pack: name=, version=, author= (the firmware's own spelling) */
static void read_info(Engine &e) {
    std::vector<uint8_t> b;
    if (!read_file(g_dir + "/covers/" + e.slug + ".txt", b)) return;
    std::string t(b.begin(), b.end()), name, ver, author;
    size_t p = 0;
    while (p < t.size()) {
        size_t q = t.find('\n', p); if (q == std::string::npos) q = t.size();
        std::string l = t.substr(p, q - p); if (!l.empty() && l.back() == '\r') l.pop_back();
        if (!l.compare(0, 5, "name=")) name = l.substr(5);
        else if (!l.compare(0, 8, "version=")) ver = l.substr(8);
        else if (!l.compare(0, 7, "author=")) author = l.substr(7);
        p = q + 1;
    }
    if (!name.empty()) { for (auto &c : name) c = (char)toupper((unsigned char)c); e.name = name; }
    e.info = ver.empty() ? author : (author.empty() ? "V" + ver : "V" + ver + "  " + author);
}
static std::vector<Engine> list_engines() {
    std::vector<Engine> v;
    std::string d = g_dir + "/engines";
    DIR *dp = opendir(d.c_str());
    while (dp) {
        dirent *e = readdir(dp); if (!e) break;
        std::string n = e->d_name;
        if (n.size() > 5 && n.compare(n.size() - 5, 5, ".fm1x") == 0 && n[0] != '.') {
            std::string slug = n.substr(0, n.size() - 5);
            v.push_back({slug, d + "/" + n, display_name(slug), ""}); read_info(v.back());
        }
    }
    if (dp) closedir(dp);
    std::sort(v.begin(), v.end(), [](const Engine &a, const Engine &b) { return a.name < b.name; });
    return v;
}


/* ---------------------------------------------------------------------------------------------- knob names */
/* a knob name on two lines of 6 letters: words too long are shortened (SUSTAIN -> SUS, REVERB -> VERB ...), then the words
 * go on the lines whole; nothing is cut in the middle of a word */
static std::string short_word(const std::string &w) {
    static const char *const AB[][2] = {
        {"SUSTAIN", "SUS"}, {"RELEASE", "REL"}, {"ATTACK", "ATK"}, {"DECAY", "DEC"}, {"REVERB", "VERB"},
        {"RESONANCE", "RES"}, {"FEEDBACK", "FDBACK"}, {"VIBRATO", "VIB"}, {"DISTORTION", "DIST"}, {"VOLUME", "VOL"},
        {"OCTAVE", "OCT"}, {"TRANSPOSE", "TRANSP"}, {"PORTAMENTO", "PORTA"}, {"AMOUNT", "AMT"}, {"FREQUENCY", "FREQ"},
        {"ENVELOPE", "ENV"}, {"PATTERN", "PATT"}, {"BALANCE", "BAL"}, {"MODULATION", "MOD"}, {"DENSITY", "DENS"},
        {"POSITION", "POS"}, {"MATERIAL", "MATER"}, {"HARDNESS", "HARD"}, {"SHUFFLE", "SHUF"}, {"CUTOFF", "CUTOFF"}, {"FILTER", "FILTER"}, {"CHORUS", "CHORUS"},
        {"PRESET", "PRESET"}, {"SELECT", "SELECT"}, {"TREMOLO", "TREM"}, {"OVERDRIVE", "DRIVE"}, {"PHASER", "PHASER"},
        {"FLANGER", "FLANGE"}, {"SPACING", "SPACE"}, {"VELOCITY", "VEL"}, {"PROBABILITY", "PROB"}, {"VARIATION", "VAR"},
        {"HARMONICS", "HARM"}, {"SPREAD", "SPREAD"}, {"CHORD", "CHORD"}, {"PITCH", "PITCH"}, {"TEMPO", "TEMPO"}};
    for (auto &p : AB) if (w == p[0]) return p[1];
    if (w.size() <= 6) return w;
    std::string r = w;   /* not in the list: drop vowels from the end (the first letter stays), then keep 6 */
    for (size_t i = r.size(); i-- > 1 && r.size() > 6;)
        if (strchr("AEIOU", r[i])) r.erase(i, 1);
    return r.substr(0, 6);
}
static void fit_name(const std::string &n, std::string &a, std::string &b) {
    std::vector<std::string> w;
    size_t p = 0;
    while (p < n.size()) {
        size_t q = n.find(' ', p); if (q == std::string::npos) q = n.size();
        if (q > p) w.push_back(short_word(n.substr(p, q - p)));
        p = q + 1;
    }
    a.clear(); b.clear();
    for (auto &x : w) {
        if (a.empty()) a = x;
        else if (b.empty() && a.size() + 1 + x.size() <= 6) a += " " + x;
        else if (b.empty()) b = x;
        else if (b.size() + 1 + x.size() <= 6) b += " " + x;
    }
}

/* ---------------------------------------------------------------------------------------------- state */
static volatile sig_atomic_t g_stop = 0;
static void on_sig(int) { g_stop = 1; }
static Screen S;
static Surface SF;
static Audio AU;
static bool g_shift = false;
static int g_k[3] = {-1, -1, -1};   /* last K1-K3 positions (absolute 0-127), -1 = not known yet */
static float g_master = 1.0f;

/* a press that must last at least a few firmware ticks, so a fast tap is never missed */
struct Pending { bool key; int idx; double at; };

/* ---------------------------------------------------------------------------------------------- PICKER */
/* the loader: COVERS (each firmware's own start-up screen, Cover Flow) or LIST, favourites, both kept on the card */
static const int COV = 140;   /* covers/<slug>.cov: 140 x 140 RGB, made from the pack's covers by tools/pack_card.py */
static const char *const STAR[9] = {"....#....", "....#....", "...###...", "#########", ".#######.", "..#####..", "..##.##..",
                                    ".##...##.", ".#.....#."};
static const uint32_t C_GOLD = 0xFFC83C;
static void star(Screen &s, int x, int y, int sc, uint32_t c) {
    for (int r = 0; r < 9; r++)
        for (int k = 0; k < 9; k++)
            if (STAR[r][k] == '#') fill(s, x + k * sc, y + r * sc, sc, sc, c);
}
struct Cover { std::string slug; std::vector<uint8_t> px; bool ok = false; };
static void cover_load(Cover &c, const std::string &slug) {
    if (c.slug == slug) return;
    c.slug = slug;
    c.ok = read_file(g_dir + "/covers/" + slug + ".cov", c.px) && c.px.size() == (size_t)COV * COV * 3;
}
/* a cover at (x, y), size n x n (scaled from 140), its brightness 0..256; no cover: the name on a plain card */
static void cover_draw(Screen &s, const Cover &c, const Engine &e, int x, int y, int n, int bright) {
    if (!c.ok) {
        fill(s, x, y, n, n, 0x24243A);
        const int sc = n >= 120 ? 2 : 1;
        std::string nm = e.name;
        for (int line = 0; line < 4 && !nm.empty(); line++) {
            const int per = (n - 8) / (6 * sc);
            text(s, x + 4, y + 8 + line * 10 * sc, nm.substr(0, per), sc, C_TXT);
            nm = nm.size() > (size_t)per ? nm.substr(per) : "";
        }
        return;
    }
    for (int j = 0; j < n; j++) {
        const int sy = j * COV / n, yy = y + j;
        if (yy < 0 || yy >= SH) continue;
        for (int i = 0; i < n; i++) {
            const int xx = x + i;
            if (xx < 0 || xx >= SW) continue;
            const uint8_t *p = &c.px[(sy * COV + i * COV / n) * 3];
            s.px[yy * SW + xx] = rgb(p[0] * bright >> 8, p[1] * bright >> 8, p[2] * bright >> 8);
        }
    }
}
static int picker(const std::vector<Engine> &E) {
    /* what is kept on the card: the last engine (last.txt), the view and favourites-only (loader.txt), the stars (favourites.txt) */
    std::string last_slug;
    std::vector<uint8_t> b;
    if (read_file(g_dir + "/last.txt", b)) { last_slug.assign(b.begin(), b.end()); while (!last_slug.empty() && isspace((unsigned char)last_slug.back())) last_slug.pop_back(); }
    bool covers = true, favonly = false;
    if (read_file(g_dir + "/loader.txt", b)) { std::string t(b.begin(), b.end()); covers = t.find("view=list") == std::string::npos; favonly = t.find("fav=1") != std::string::npos; }
    std::vector<bool> fav(E.size(), false);
    if (read_file(g_dir + "/favourites.txt", b)) {
        std::string t(b.begin(), b.end()); size_t p = 0;
        while (p < t.size()) { size_t q = t.find('\n', p); if (q == std::string::npos) q = t.size(); std::string l = t.substr(p, q - p); while (!l.empty() && isspace((unsigned char)l.back())) l.pop_back();
            for (size_t i = 0; i < E.size(); i++) if (E[i].slug == l) fav[i] = true; p = q + 1; }
    }
    auto save_state = [&]() {
        std::string t = std::string("view=") + (covers ? "covers" : "list") + "\nfav=" + (favonly ? "1" : "0") + "\n";
        write_file(g_dir + "/loader.txt", t.data(), t.size());
        std::string f; for (size_t i = 0; i < E.size(); i++) if (fav[i]) f += E[i].slug + "\n";
        write_file(g_dir + "/favourites.txt", f.data(), f.size());
    };
    /* the engines shown: all, or the starred ones; cur = the engine (index in E) under the cursor */
    std::vector<int> shown;
    int cur = 0;
    for (size_t i = 0; i < E.size(); i++) if (E[i].slug == last_slug) cur = (int)i;
    auto rebuild = [&]() {
        shown.clear();
        for (size_t i = 0; i < E.size(); i++) if (!favonly || fav[i]) shown.push_back((int)i);
    };
    rebuild();
    auto pos = [&]() { for (size_t k = 0; k < shown.size(); k++) if (shown[k] == cur) return (int)k; return 0; };
    int sel = pos();
    if (!shown.empty()) cur = shown[sel];

    for (int p = 0; p < 16; p++) SF.pad_rgb(p, 0, 0, 0);
    SF.button_light(N_PLAY, 2);
    const int SC = 3, ROW = 28, TOP = 30, ROWS = 6;   /* LIST: 6 rows of 21 px letters, the selected one's version and author below */
    int top = 0; bool dirty = true, go = false, lit_shift = false;
    Cover cv[5];
    std::vector<int32_t> silence(AU.period * 2, 0);
    while (!g_stop && !go) {
        SF.poll_in([&](uint8_t st, uint8_t d1, uint8_t d2) {
            const uint8_t hi = st & 0xF0;
            if (hi == 0xB0 && d1 == CC_ENC && !shown.empty()) {
                int d = d2 < 64 ? d2 : (int)d2 - 128;
                sel = std::max(0, std::min((int)shown.size() - 1, sel + d));
                cur = shown[sel]; dirty = true;
            } else if (st == 0x90 && d1 == N_PLAY && d2 > 0 && !shown.empty()) go = true;
            else if ((st == 0x90 || st == 0x80) && d1 == N_SHIFT) g_shift = st == 0x90 && d2 > 0;   /* also SHIFT let go here after SHIFT + pad 16 */
            else if (hi == 0xB0 && d1 == CC_FADER) g_master = d2 / 127.0f;
            else if (st == 0x99 && d2 > 0 && g_shift) {   /* SHIFT + pad 1 / 2 / 3 */
                int p = -1; for (int i = 0; i < 16; i++) if (PADNOTE[i] == d1) p = i;
                if (p == 0 && !E.empty()) {
                    fav[cur] = !fav[cur];
                    if (favonly) { rebuild(); if (shown.empty()) sel = 0; else { sel = std::min(sel, (int)shown.size() - 1); cur = shown[sel]; } }
                } else if (p == 1) {
                    favonly = !favonly; rebuild();
                    if (!shown.empty()) { sel = pos(); if (shown[sel] != cur) cur = shown[sel]; }
                } else if (p == 2) covers = !covers;
                else return;
                save_state(); dirty = true;
            }
        });
        if (g_shift != lit_shift) {   /* SHIFT held: pads 1-3 show what they do */
            lit_shift = g_shift;
            SF.pad_rgb(0, g_shift ? 127 : 0, g_shift ? 100 : 0, g_shift ? 20 : 0);
            SF.pad_rgb(1, g_shift ? 110 : 0, g_shift ? 60 : 0, 0);
            SF.pad_rgb(2, g_shift ? 90 : 0, g_shift ? 60 : 0, g_shift ? 127 : 0);
        }
        if (dirty) {
            dirty = false;
            fill(S, 0, 0, SW, SH, C_BG);
            char n[32]; snprintf(n, sizeof n, "%d/%d", shown.empty() ? 0 : sel + 1, (int)shown.size());
            if (shown.empty()) {
                text(S, 4, 4, covers ? "COVERS" : "LIST", 2, C_ACC);
                star(S, 4, 60, 3, C_GOLD);
                text(S, 40, 64, favonly ? "NO FAVOURITES" : "NO ENGINES", 2, C_TXT);
                if (favonly) { text(S, 40, 90, "SHIFT + PAD 2:", 2, C_DIM); text(S, 40, 110, "ALL ENGINES", 2, C_DIM); }
            } else if (covers) {
                int x = text(S, 4, 4, "COVERS", 2, C_ACC);
                if (favonly) { star(S, x + 8, 3, 2, C_GOLD); text(S, x + 30, 4, "FAV", 2, C_GOLD); }
                text(S, SW - 2 - (int)strlen(n) * 12, 4, n, 2, C_DIM);
                /* neighbours (dimmed, smaller), then the selected one in the middle */
                static const int OFF[4] = {-2, 2, -1, 1}, SIZE[4] = {60, 60, 84, 84}, X[4] = {-18, 278, 22, 214};
                for (int k = 0; k < 4; k++) {
                    const int q = sel + OFF[k];
                    if (q < 0 || q >= (int)shown.size()) continue;
                    cover_load(cv[k + 1], E[shown[q]].slug);
                    cover_draw(S, cv[k + 1], E[shown[q]], X[k], 26 + (COV - SIZE[k]) / 2, SIZE[k], 115);
                }
                cover_load(cv[0], E[cur].slug);
                fill(S, 88, 24, COV + 4, COV + 4, C_ACC);
                cover_draw(S, cv[0], E[cur], 90, 26, COV, 256);
                if (fav[cur]) star(S, 90 + COV - 24, 32, 2, C_GOLD);
                const std::string &nm = E[cur].name;
                text(S, (SW - (int)std::min<size_t>(nm.size(), 17) * 18 + 3) / 2, 176, nm, 3, C_TXT, 17);
                const std::string &in = E[cur].info;
                text(S, (SW - (int)std::min<size_t>(in.size(), 26) * 12 + 2) / 2, 206, in, 2, C_DIM, 26);
            } else {
                text(S, text(S, text(S, 2, 4, "FM1E", SC, C_TXT), 4, "XXL", SC, C_ACC), 4, "SAMPLE", SC, C_TXT);   /* as on the posters */
                if (sel < top) top = sel;
                if (sel >= top + ROWS) top = sel - ROWS + 1;
                for (int r = 0; r < ROWS && top + r < (int)shown.size(); r++) {
                    const int i = shown[top + r], y = TOP + r * ROW;
                    if (top + r == sel) fill(S, 0, y - 3, SW, ROW, C_SEL);
                    text(S, 4, y, E[i].name, SC, top + r == sel ? C_TXT : C_DIM, 16);
                    if (fav[i]) star(S, SW - 22, y + 2, 2, C_GOLD);
                }
                fill(S, 0, 200, SW, 2, C_SEL);
                std::string full = E[cur].name.size() > 16 ? E[cur].name : E[cur].info;
                text(S, 4, 206, full, 2, C_ACC, 26);
                if (E[cur].name.size() > 16) text(S, 4, 224, E[cur].info, 2, C_DIM, 18);
                text(S, SW - 2 - (int)strlen(n) * 12, 224, n, 2, C_DIM);
            }
            S.show();
        }
        AU.write_frames(silence.data(), AU.period);   /* keeps the card running (no click at the engine's start) and paces the loop */
        if (AU.fd < 0) usleep(10000);
    }
    SF.button_light(N_PLAY, 0);
    for (int p = 0; p < 3; p++) SF.pad_rgb(p, 0, 0, 0);
    if (go) { std::string t = E[cur].slug + "\n"; write_file(g_dir + "/last.txt", t.data(), t.size()); }
    return go ? cur : -1;
}

/* ---------------------------------------------------------------------------------------------- ENGINE */
static void pad_lights(bool keys, int bank, const bool *down) {
    for (int p = 0; p < 16; p++) {
        int r = 0, g = 0, b = 0;
        if (g_shift) {   /* the SHIFT functions */
            if (p == SH_BANK1 || p == SH_BANK2) { bool on = (p - SH_BANK1) == bank; r = on ? 120 : 20; g = on ? 80 : 12; b = on ? 127 : 30; }
            else if (p == SH_MODE) { r = 127; g = 127; b = 127; }
            else if (p == SH_PICKER) { r = 127; g = 20; b = 0; }
            else if (keys && (p == SH_KEYDN || p == SH_KEYUP)) { r = 0; g = 90; b = 127; }
        } else if (keys) { r = down[p] ? 127 : 10; g = down[p] ? 127 : 50; b = down[p] ? 127 : 70; }
        else if (BTN_OF_PAD[p] >= 0) { r = down[p] ? 127 : 40; g = down[p] ? 110 : 22; b = down[p] ? 127 : 80; }
        SF.pad_rgb(p, r, g, b);
    }
}

static void run_engine(const Engine &E) {
    LOG("engine: %s (%s)", E.name.c_str(), E.file.c_str());
    fill(S, 0, 0, SW, SH, C_BG);
    text(S, 4, 100, "LOADING", 3, C_TXT);
    text(S, 4, 130, E.name, 2, C_DIM, 26);
    S.show();
    mkdir((g_dir + "/saves").c_str(), 0755);
    const std::string save = g_dir + "/saves/" + E.slug + ".flash";
    std::vector<uint8_t> flash;
    bool have = read_file(save, flash) && !flash.empty();
    Fw *f = new Fw();
    if (!f->open(E.file.c_str()) || !f->boot(have ? flash.data() : nullptr, have ? (uint32_t)flash.size() : 0)) {
        LOG("engine: %s", f->err);
        fill(S, 0, 0, SW, SH, C_BG);
        text(S, 4, 90, "NOT STARTED", 3, C_TXT);
        text(S, 4, 125, f->err, 2, C_DIM, 26);
        S.show();
        delete f; sleep(3); return;
    }
    LOG("engine: running%s", have ? " (saved sounds loaded)" : "");

    int bank = 0, ofs = 0; bool keys = false;
    bool down[16] = {false};
    char lab[7][24]; int epoch = -999;
    std::vector<Pending> pend;   /* releases waiting for their minimum press time */
    bool back = false, strip_dirty = true, lights_dirty = true;
    const unsigned BL = 128, PER = AU.period, NB = PER / BL;
    std::vector<int32_t> out(PER * 2);
    std::vector<float> L(PER), R(PER);
    static uint16_t lcd[FW_LCD_PX], lcd_old[FW_LCD_PX];
    memset(lcd_old, 0xFF, sizeof lcd_old);
    double next_draw = 0, next_save = now_s() + 5;
    /* 48 kHz card: linear resampling of the engine's 44.1 kHz */
    const double step = 44100.0 / AU.rate; double rpos = 0; float pl = 0, pr = 0;
    std::vector<float> qL, qR;

    auto press = [&](bool key, int idx, bool dn) {
        if (dn) {
            if (key) f->key(idx, true); else f->button(idx, true);
            pend.erase(std::remove_if(pend.begin(), pend.end(), [&](const Pending &p) { return p.key == key && p.idx == idx; }), pend.end());
            pend.push_back({key, idx, -(now_s() + 0.03)});   /* negative: still down, may go up after that time */
        } else {
            for (auto &p : pend) if (p.key == key && p.idx == idx && p.at < 0) p.at = -p.at;   /* up asked */
        }
    };
    int sounding[16]; for (int &n : sounding) n = -1;
    auto note = [&](int p, int vel) {   /* pad p down (vel > 0) / up: MIDI note on channel 1 */
        if (vel > 0) {
            const int n = KEY_LOW + std::min(26, p + ofs);
            sounding[p] = n;
            f->midi_packet(0x9u | 0x90u << 8 | (uint32_t)n << 16 | (uint32_t)(vel & 127) << 24);
        } else if (sounding[p] >= 0) {
            f->midi_packet(0x8u | 0x80u << 8 | (uint32_t)sounding[p] << 16 | 64u << 24);
            sounding[p] = -1;
        }
    };
    auto all_up = [&]() {
        for (int p = 0; p < 16; p++) if (down[p]) {
            down[p] = false;
            if (keys) note(p, 0); else if (BTN_OF_PAD[p] >= 0) press(false, BTN_OF_PAD[p], false);
        }
    };

    while (!g_stop && !back && !f->dead()) {
        SF.poll_in([&](uint8_t st, uint8_t d1, uint8_t d2) {
            const uint8_t hi = st & 0xF0, ch = st & 0x0F;
            if (ch == 0 && (hi == 0x90 || hi == 0x80) && d1 == N_SHIFT) {
                g_shift = hi == 0x90 && d2 > 0; lights_dirty = true; return;
            }
            if (ch == 9 && (hi == 0x90 || hi == 0x80)) {   /* a pad */
                int p = -1; for (int i = 0; i < 16; i++) if (PADNOTE[i] == d1) p = i;
                if (p < 0) return;
                const bool dn = hi == 0x90 && d2 > 0;
                if (dn && g_shift) {
                    if (p == SH_BANK1 || p == SH_BANK2) { bank = p - SH_BANK1; strip_dirty = true; }
                    else if (p == SH_MODE) { all_up(); keys = !keys; strip_dirty = true; }
                    else if (p == SH_PICKER) { all_up(); back = true; }
                    else if (keys && p == SH_KEYDN) { all_up(); ofs = 0; strip_dirty = true; }
                    else if (keys && p == SH_KEYUP) { all_up(); ofs = KEY_OFS_MAX; strip_dirty = true; }
                    lights_dirty = true; return;
                }
                if (dn == down[p]) return;
                down[p] = dn; lights_dirty = true;
                if (keys) note(p, dn ? std::max(1, (int)d2) : 0);
                else if (BTN_OF_PAD[p] >= 0) press(false, BTN_OF_PAD[p], dn);
                return;
            }
            if (hi == 0xB0) {
                if (d1 >= CC_K1 && d1 < CC_K1 + 3) {
                    int k = d1 - CC_K1;
                    if (g_k[k] >= 0) f->turn(BANK_ROLE[bank][k], (int)d2 - g_k[k]);
                    g_k[k] = d2;
                } else if (d1 == CC_ENC) f->turn(0, d2 < 64 ? d2 : (int)d2 - 128);
                else if (d1 == CC_FADER) g_master = d2 / 127.0f;
            }
        });
        if (lights_dirty) { pad_lights(keys, bank, down); lights_dirty = false; }

        /* engine audio: NB blocks of 128 frames, releases that are due, then out */
        const double t = now_s();
        for (auto &p : pend) if (p.at > 0 && t >= p.at) { if (p.key) f->key(p.idx, false); else f->button(p.idx, false); p.idx = -1; }
        pend.erase(std::remove_if(pend.begin(), pend.end(), [](const Pending &p) { return p.idx < 0; }), pend.end());
        const float g = g_master / 32768.0f;
        if (AU.rate == 44100) {
            for (unsigned b = 0; b < NB; b++) {
                f->block();
                const int16_t *a = f->audio();
                for (unsigned i = 0; i < BL; i++) { L[b * BL + i] = a[2 * i] * g; R[b * BL + i] = a[2 * i + 1] * g; }
            }
        } else {
            for (unsigned i = 0; i < PER; i++) {
                while (rpos + 1 >= (double)qL.size()) {
                    f->block();
                    const int16_t *a = f->audio();
                    for (unsigned k = 0; k < BL; k++) { qL.push_back(a[2 * k] * g); qR.push_back(a[2 * k + 1] * g); }
                }
                const int i0 = (int)rpos; const float fr = (float)(rpos - i0);
                L[i] = qL[i0] + (qL[i0 + 1] - qL[i0]) * fr; R[i] = qR[i0] + (qR[i0 + 1] - qR[i0]) * fr;
                rpos += step;
            }
            const int used = (int)rpos; qL.erase(qL.begin(), qL.begin() + used); qR.erase(qR.begin(), qR.begin() + used); rpos -= used;
        }
        for (unsigned i = 0; i < PER; i++) {
            const float l = std::max(-1.0f, std::min(1.0f, L[i])), r = std::max(-1.0f, std::min(1.0f, R[i]));
            out[2 * i] = (int32_t)(l * 2147483520.0f); out[2 * i + 1] = (int32_t)(r * 2147483520.0f);
            pl = std::max(pl, fabsf(l)); pr = std::max(pr, fabsf(r));
        }
        AU.write_frames(out.data(), PER);
        if (AU.fd < 0) usleep(PER * 1000000u / 44100u);

        /* screen: the firmware's 240 x 240 at 1:1 on the left, the knob strip on the right (about 30 frames a second) */
        if (now_s() >= next_draw) {
            next_draw = now_s() + 1.0 / 30;
            f->lcd(lcd);
            bool lcd_changed = memcmp(lcd, lcd_old, sizeof lcd) != 0;
            if (lcd_changed) {
                memcpy(lcd_old, lcd, sizeof lcd);
                for (int y = 0; y < 240; y++)
                    for (int x = 0; x < 240; x++) {
                        const uint16_t c = lcd[y * 240 + x];
                        const int r = (c >> 11) & 31, gg = (c >> 5) & 63, b = c & 31;
                        S.px[y * SW + x] = rgb(r << 3 | r >> 2, gg << 2 | gg >> 4, b << 3 | b >> 2);
                    }
            }
            const int e = f->labels_epoch();
            if (e != epoch) {
                epoch = e; strip_dirty = true;
                /* engines that name their knobs: the names of the page shown, "-" for a knob unused there;
                 * engines that name none: the FM1's own control names */
                bool any = false;
                for (int q = 0; q < 7; q++) { f->label(q, lab[q], sizeof lab[q]); any |= lab[q][0] != 0; }
                for (int q = 0; q < 7; q++) if (!lab[q][0]) snprintf(lab[q], sizeof lab[q], "%s", any ? "-" : ROLE_FALLBACK[q]);
                LOG("knob names (page %d): %s / %s / %s / %s / %s / %s / %s", e, lab[0], lab[1], lab[2], lab[3], lab[4], lab[5], lab[6]);
            }
            if (strip_dirty) {
                strip_dirty = false;
                const int X = 240, W = 80;
                fill(S, X, 0, W, SH, C_BG);
                fill(S, X, 0, 2, SH, C_SEL);
                text(S, X + 6, 4, bank ? "BANK 2" : "BANK 1", 2, C_ACC);
                for (int k = 0; k < 3; k++) {
                    const int y = 34 + k * 56;
                    char kn[4]; snprintf(kn, sizeof kn, "K%d", k + 1);
                    text(S, X + 6, y, kn, 2, C_DIM);
                    /* the engine's own name for the knob, on up to two lines of 6: long words shortened, never cut */
                    std::string a, b;
                    fit_name(lab[BANK_ROLE[bank][k]], a, b);
                    text(S, X + 6, y + 18, a, 2, C_TXT, 6);
                    text(S, X + 6, y + 34, b, 2, C_TXT, 6);
                }
                text(S, X + 6, 206, keys ? "KEYS" : "BTNS", 2, keys ? 0x40C0FF : C_ACC);
                if (keys) text(S, X + 58, 206, ofs ? "2" : "1", 2, C_DIM);
                lcd_changed = true;
            }
            if (lcd_changed) S.show();
        }

        /* the engine's own memory (its sounds, patterns) to the card every few seconds when it changed */
        if (now_s() >= next_save) {
            next_save = now_s() + 5;
            if (!f->api->has(FN_FLASH_DIRTY) || f->call(FN_FLASH_DIRTY)) {
                uint8_t *b; uint32_t n;
                if (f->flash_copy(&b, &n)) {
                    std::vector<uint8_t> old;
                    if (!read_file(save, old) || old.size() != n || memcmp(old.data(), b, n)) {
                        if (write_file(save, b, n)) LOG("saved %s (%u bytes)", save.c_str(), n);
                    }
                    free(b);
                }
            }
        }
    }
    if (f->dead()) LOG("engine: the firmware stopped (fault)");
    uint8_t *b; uint32_t n;
    if (f->flash_copy(&b, &n)) { write_file(save, b, n); free(b); LOG("saved %s", save.c_str()); }
    delete f;
    (void)pl; (void)pr;
}

/* ---------------------------------------------------------------------------------------------- main */
int main(int argc, char **argv) {
    g_dir = argc > 1 ? argv[1] : env_or("FM1EXXLSAMPLE_DIR", ".");
    FILE *lf = fopen(env_or("FM1EXXLSAMPLE_LOG", (g_dir + "/fm1exxlsample.log").c_str()), "w");
    if (lf) g_log = lf;
    signal(SIGINT, on_sig); signal(SIGTERM, on_sig); signal(SIGPIPE, SIG_IGN);
    LOG("FM1EXXLSAMPLE %s, folder %s", VERSION, g_dir.c_str());
    S.open_(); SF.open_(); AU.open_();
    std::vector<Engine> E = list_engines();
    LOG("%d engines", (int)E.size());
    while (!g_stop) {
        int i = picker(E);
        if (i < 0) break;
        run_engine(E[i]);
    }
    SF.lights_off();
    LOG("stopped");
    return 0;
}
