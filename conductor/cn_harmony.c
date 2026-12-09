/* SPDX-License-Identifier: MIT
 * Copyright 2017-2018 Simon Kallweit, Copyright 2026 Kolbjørn Lyslo
 * C port of Conducting-Performer's model/Harmony.cpp (commit 6ff61cb). Tables and rules unchanged. */
#include "cn_harmony.h"

#include <stddef.h>

/* (no C library: the FM-1 has none, only the compiler's memset and memcpy) */
static size_t hm_strlen(const char *s) { size_t n = 0; while (s[n]) n++; return n; }
static int hm_streq(const char *a, const char *b) { while (*a && *a == *b) a++, b++; return *a == *b; }
static const char *hm_strchr(const char *s, char c) { for (; *s; s++) if (*s == c) return s; return 0; }
static void hm_strlcat(char *d, const char *s, size_t size)   /* s after d, cut to fit size with its NUL */
{
    size_t n = hm_strlen(d);
    while (*s && n + 1 < size)
        d[n++] = *s++;
    d[n] = 0;
}
static void hm_strlcpy(char *d, const char *s, size_t size) { d[0] = 0; hm_strlcat(d, s, size); }

static int hm_clampi(int v, int lo, int hi) { return v < lo ? lo : v > hi ? hi : v; }
static int hm_pc12(int v) { return ((v % 12) + 12) % 12; }

static const uint8_t hm_MODE_TABLE[HM_CHORD_SCALES][7] = {
    {0, 2, 4, 5, 7, 9, 11},   /* ION */
    {0, 2, 3, 5, 7, 9, 10},   /* DOR */
    {0, 1, 3, 5, 7, 8, 10},   /* PHR */
    {0, 2, 4, 6, 7, 9, 11},   /* LYD */
    {0, 2, 4, 5, 7, 9, 10},   /* MIX */
    {0, 2, 3, 5, 7, 8, 10},   /* AEO */
    {0, 1, 3, 5, 6, 8, 10},   /* LOC */
    {0, 2, 3, 5, 7, 8, 11},   /* HMIN */
    {0, 2, 3, 5, 7, 9, 11},   /* MMIN */
    {0, 1, 4, 5, 7, 8, 10},   /* PDOM phrygian dominant (7b9) */
    {0, 1, 3, 4, 6, 8, 10},   /* ALT altered (7#9) */
};
static const char *const hm_MODE_NAME[HM_CHORD_SCALES] = {"ION", "DOR", "PHR", "LYD", "MIX", "AEO",
                                                       "LOC", "HMIN", "MMIN", "PDOM", "ALT"};

typedef struct {
    uint8_t offset, third, fifth, seventh;
    const char *roman;
} hm_borrowed_t;

static const hm_borrowed_t hm_BORROWED_MAJOR[5] = {   /* from the parallel minor */
    {10, 4, 7, 10, "bVII"}, {8, 4, 7, 11, "bVI"}, {5, 3, 7, 10, "iv"}, {3, 4, 7, 11, "bIII"}, {1, 4, 7, 11, "bII"},
};
static const hm_borrowed_t hm_BORROWED_MINOR[5] = {   /* from the parallel major, plus the Neapolitan */
    {0, 4, 7, 11, "I"}, {5, 4, 7, 10, "IV"}, {7, 4, 7, 10, "V"}, {2, 3, 7, 10, "ii"}, {1, 4, 7, 11, "bII"},
};
static const int hm_SECONDARY_TARGETS[4] = {4, 3, 5, 1};   /* V/V, V/IV, V/vi, V/ii */
static const char *const hm_ROMAN_UP[7] = {"I", "II", "III", "IV", "V", "VI", "VII"};
static const char *const hm_ROMAN_LO[7] = {"i", "ii", "iii", "iv", "v", "vi", "vii"};

static hm_list_t hm_list;               /* the last mode's chords, built when the mode changes (one, not seven:
                                          * the FM-1's RAM) */
static int hm_list_mode = -1;

static int hm_list_has(const hm_list_t *l, int off, int third, int fifth)
{
    int i;
    for (i = 0; i < l->count; i++)
        if (l->chords[i].offset == off && l->chords[i].third == third && l->chords[i].fifth == fifth)
            return 1;
    return 0;
}

static void hm_list_add(hm_list_t *l, int off, int third, int fifth, int seventh, int secondary, const char *roman)
{
    hm_chord_t *c;
    if (l->count >= HM_MAX_CHORDS)
        return;
    c = &l->chords[l->count++];
    c->offset = (uint8_t)off;
    c->third = (uint8_t)third;
    c->fifth = (uint8_t)fifth;
    c->seventh = (uint8_t)seventh;
    c->secondary = (uint8_t)secondary;
    hm_strlcpy(c->roman, roman, sizeof c->roman);
}

static void hm_build(int mode, hm_list_t *l)
{
    const uint8_t *s = hm_MODE_TABLE[mode];
    const hm_borrowed_t *b;
    int d, i;
    l->count = 0;
    for (d = 0; d < 7; d++) {
        int third = hm_pc12(s[(d + 2) % 7] - s[d]), fifth = hm_pc12(s[(d + 4) % 7] - s[d]);
        int seventh = hm_pc12(s[(d + 6) % 7] - s[d]);
        char roman[8];
        hm_strlcpy(roman, third == 3 ? hm_ROMAN_LO[d] : hm_ROMAN_UP[d], sizeof roman);
        if (third == 3 && fifth == 6)
            hm_strlcat(roman, "o", sizeof roman);
        if (third == 4 && fifth == 8)
            hm_strlcat(roman, "+", sizeof roman);
        hm_list_add(l, s[d], third, fifth, seventh, 0, roman);
    }
    b = s[2] == 4 ? hm_BORROWED_MAJOR : hm_BORROWED_MINOR;
    for (i = 0; i < 5; i++)
        if (!hm_list_has(l, b[i].offset, b[i].third, b[i].fifth))
            hm_list_add(l, b[i].offset, b[i].third, b[i].fifth, b[i].seventh, 0, b[i].roman);
    for (i = 0; i < 4; i++) {
        const hm_chord_t *t = &l->chords[hm_SECONDARY_TARGETS[i]];
        int off;
        char roman[8] = "V/";
        if (t->third == 3 && t->fifth == 6)
            continue;                    /* a diminished chord is not tonicised */
        off = (s[hm_SECONDARY_TARGETS[i]] + 7) % 12;
        if (!hm_list_has(l, off, 4, 7)) {
            hm_strlcat(roman, t->roman, sizeof roman);
            hm_list_add(l, off, 4, 7, 10, 1, roman);
        }
    }
}

static void hm_ensure(int mode)
{
    if (hm_list_mode != mode) {
        hm_build(mode, &hm_list);
        hm_list_mode = mode;
    }
}

const uint8_t *hm_mode_intervals(int mode) { return hm_MODE_TABLE[hm_clampi(mode, 0, HM_CHORD_SCALES - 1)]; }
const char *hm_mode_name(int mode) { return hm_MODE_NAME[hm_clampi(mode, 0, HM_CHORD_SCALES - 1)]; }

const hm_list_t *hm_chord_list(int mode)
{
    mode = hm_clampi(mode, 0, HM_MODES - 1);
    hm_ensure(mode);
    return &hm_list;
}

const hm_chord_t *hm_chord(int mode, int index)
{
    const hm_list_t *l = hm_chord_list(mode);
    return &l->chords[hm_clampi(index, 0, l->count - 1)];
}

/* ---------------------------------------------------------------- chord types --- */
typedef struct {
    const char *name;
    uint8_t tones[HM_MAX_TONES];
    uint8_t count;
    uint8_t scale;
} hm_type_info_t;

static const hm_type_info_t hm_TYPES[HM_TYPES] = {
    {"", {0, 4, 7}, 3, 0},            {"m", {0, 3, 7}, 3, 5},           {"dim", {0, 3, 6}, 3, 6},
    {"+", {0, 4, 8}, 3, 8},           {"sus2", {0, 2, 7}, 3, 0},        {"sus4", {0, 5, 7}, 3, 4},
    {"6", {0, 4, 7, 9}, 4, 0},        {"m6", {0, 3, 7, 9}, 4, 1},       {"69", {0, 4, 7, 9, 14}, 5, 0},
    {"maj7", {0, 4, 7, 11}, 4, 0},    {"7", {0, 4, 7, 10}, 4, 4},       {"m7", {0, 3, 7, 10}, 4, 1},
    {"m7b5", {0, 3, 6, 10}, 4, 6},    {"dim7", {0, 3, 6, 9}, 4, 6},     {"mmaj7", {0, 3, 7, 11}, 4, 8},
    {"7sus", {0, 5, 7, 10}, 4, 4},    {"maj7#11", {0, 4, 7, 11, 18}, 5, 3},
    {"7b9", {0, 4, 7, 10, 13}, 5, 9}, {"7#9", {0, 4, 7, 10, 15}, 5, 10},
    {"add9", {0, 4, 7, 14}, 4, 0},    {"madd9", {0, 3, 7, 14}, 4, 5},   {"9", {0, 4, 7, 10, 14}, 5, 4},
    {"maj9", {0, 4, 7, 11, 14}, 5, 0}, {"m9", {0, 3, 7, 10, 14}, 5, 1}, {"9sus", {0, 5, 7, 10, 14}, 5, 4},
    {"m11", {0, 3, 7, 10, 17}, 5, 1}, {"13", {0, 4, 7, 10, 21}, 5, 4},
};

static const hm_type_info_t *hm_info(hm_type_t t) { return &hm_TYPES[hm_clampi((int)t, 0, HM_TYPES - 1)]; }

const char *hm_type_name(hm_type_t t) { return hm_info(t)->name; }

int hm_type_tones(hm_type_t t, uint8_t *iv)
{
    const hm_type_info_t *i = hm_info(t);
    __builtin_memcpy(iv, i->tones, i->count);
    return i->count;
}

int hm_type_scale(hm_type_t t) { return hm_info(t)->scale; }

enum { hm_Q_MAJ, hm_Q_MIN, hm_Q_DIM, hm_Q_AUG, hm_Q_FLAT5, hm_Q_OTHER };
static int hm_quality(int third, int fifth)
{
    if (third == 4 && fifth == 7) return hm_Q_MAJ;
    if (third == 3 && fifth == 7) return hm_Q_MIN;
    if (third == 3 && fifth == 6) return hm_Q_DIM;
    if (third == 4 && fifth == 8) return hm_Q_AUG;
    if (third == 4 && fifth == 6) return hm_Q_FLAT5;
    return hm_Q_OTHER;
}

hm_type_t hm_chord_type(int mode, int index, hm_ext_t ext)
{
    const hm_chord_t *c = hm_chord(mode, index);
    int q = hm_quality(c->third, c->fifth);
    switch (ext) {
    case HM_EXT_SEVENTH:
        if (q == hm_Q_MIN)
            return c->seventh == 11 ? HM_MINMAJ7 : HM_MIN7;
        if (q == hm_Q_DIM)
            return c->seventh == 9 ? HM_DIM7 : HM_HDIM7;
        return c->seventh == 11 ? HM_MAJ7 : HM_DOM7;
    case HM_EXT_SUS2: return HM_SUS2;
    case HM_EXT_SUS4: return HM_SUS4;
    case HM_EXT_ADD9: return q == hm_Q_MIN ? HM_MINADD9 : HM_ADD9;
    default:
        if (q == hm_Q_MIN) return HM_MIN;
        if (q == hm_Q_DIM) return HM_DIM;
        if (q == hm_Q_AUG) return HM_AUG;
        return HM_MAJ;
    }
}

hm_type_t hm_colourise(hm_type_t t, int colour, int above, int home_minor)
{
    int dominant;
    if (colour == 0)
        return t;
    if (colour < 0) {
        switch (t) {
        case HM_SIX: case HM_SIX9: case HM_MAJ7: case HM_DOM7: case HM_MAJ7S11: case HM_DOM7B9:
        case HM_DOM7S9: case HM_ADD9: case HM_DOM9: case HM_MAJ9: case HM_DOM13:
            return HM_MAJ;
        case HM_MIN6: case HM_MIN7: case HM_MINMAJ7: case HM_MINADD9: case HM_MIN9: case HM_MIN11:
            return HM_MIN;
        case HM_HDIM7: case HM_DIM7:
            return HM_DIM;
        case HM_DOM7SUS4: case HM_DOM9SUS4:
            return HM_SUS4;
        default:
            return t;
        }
    }
    above = hm_pc12(above);
    dominant = home_minor ? (above == 7 || above == 10 || above == 2)
                          : (above == 7 || above == 2 || above == 4 || above == 9);
    switch (t) {
    case HM_MAJ: t = dominant ? HM_DOM7 : HM_MAJ7; break;
    case HM_MIN: t = HM_MIN7; break;
    case HM_DIM: t = HM_HDIM7; break;
    case HM_SUS4: t = HM_DOM7SUS4; break;
    default: break;
    }
    if (colour >= 2) {
        switch (t) {
        case HM_MAJ7: return HM_MAJ9;
        case HM_MIN7: return HM_MIN9;
        case HM_DOM7: return HM_DOM9;
        case HM_DOM7SUS4: return HM_DOM9SUS4;
        default: break;
        }
    }
    return t;
}

static int hm_floor_div(int a, int b) { return a >= 0 ? a / b : -((-a + b - 1) / b); }

hm_voicing_t hm_voicing(int root, hm_type_t t, int voicing)
{
    hm_voicing_t v;
    v.root = (uint8_t)hm_pc12(root);
    v.count = (uint8_t)hm_type_tones(t, v.intervals);
    voicing = hm_clampi(voicing, HM_MIN_VOICING, HM_MAX_VOICING);
    v.inversion = (uint8_t)(((voicing % v.count) + v.count) % v.count);
    v.octave = (int8_t)hm_floor_div(voicing, v.count);
    return v;
}

int hm_bass_offset(const hm_voicing_t *v) { return v->intervals[v->inversion] % 12 + 12 * v->octave; }

/* --------------------------------------------------------------- chord symbols --- */
static const char *const hm_ROOT_NAME[12] = {"C", "C#", "D", "Eb", "E", "F", "F#", "G", "Ab", "A", "Bb", "B"};

static int hm_parse_root(const char **p)
{
    static const int LETTER[7] = {9, 11, 0, 2, 4, 5, 7};   /* A .. G */
    int r;
    if (**p < 'A' || **p > 'G')
        return -1;
    r = LETTER[**p - 'A'];
    (*p)++;
    while (**p == '#' || **p == 'b') {
        r += **p == '#' ? 1 : -1;
        (*p)++;
    }
    return hm_pc12(r);
}

int hm_parse_symbol(const char *s, int *root, hm_type_t *type, int *bass)
{
    const char *p = s, *slash;
    char suffix[12];
    size_t n;
    int t;
    *bass = -1;
    if ((*root = hm_parse_root(&p)) < 0)
        return -1;
    slash = hm_strchr(p, '/');
    n = slash ? (size_t)(slash - p) : hm_strlen(p);
    if (n >= sizeof suffix)
        return -1;
    __builtin_memcpy(suffix, p, n);
    suffix[n] = 0;
    if (hm_streq(suffix, "maj") || hm_streq(suffix, "M"))
        suffix[0] = 0;
    for (t = 0; t < HM_TYPES; t++)
        if (hm_streq(suffix, hm_TYPES[t].name))
            break;
    if (t == HM_TYPES)
        return -1;
    *type = (hm_type_t)t;
    if (slash) {
        p = slash + 1;
        if ((*bass = hm_parse_root(&p)) < 0)
            return -1;
    }
    return 0;
}

void hm_chord_text(int root, hm_type_t t, char *out)
{
    hm_strlcpy(out, hm_ROOT_NAME[hm_pc12(root)], 12);
    hm_strlcat(out, hm_type_name(t), 12);
}

/* the chord the keys hold (HARMONY's step recording, step 4): each root and type scored by the tones it lacks and
 * those played outside it (an outsider twice a lack); on a tie the bass as root, then the plainer type (the list's
 * order). Two notes or more; a full match of a triad over a fuller chord that lacks nothing either */
int hm_detect(uint16_t pcs, int bass, int *root, hm_type_t *type)
{
    int r, t, best = 1 << 30, n = 0, i;
    for (i = 0; i < 12; i++)
        n += (pcs >> i) & 1u;
    if (n < 2)
        return -1;
    for (r = 0; r < 12; r++) {
        if (!((pcs >> r) & 1u))          /* (its root played) */
            continue;
        for (t = 0; t < HM_TYPES; t++) {
            uint8_t iv[HM_MAX_TONES];
            uint16_t m = 0;
            int c = hm_type_tones((hm_type_t)t, iv), lack = 0, out = 0, score;
            for (i = 0; i < c; i++)
                m |= (uint16_t)(1u << ((r + iv[i]) % 12));
            for (i = 0; i < 12; i++) {
                lack += ((m >> i) & 1u) && !((pcs >> i) & 1u);
                out += !((m >> i) & 1u) && ((pcs >> i) & 1u);
            }
            score = (lack + 2 * out) * 4 + (r != ((bass % 12) + 12) % 12) * 2;
            if (score < best) {
                best = score;
                *root = r;
                *type = (hm_type_t)t;
            }
        }
    }
    return 0;
}
