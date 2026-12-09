/* SPDX-License-Identifier: MPL-2.0
 * Copyright (C) 2026 Kolbjørn Lyslo
 * CONDUCTOR in FRASIL's app (included by app.c after core.c, with FMC_CONDUCTOR): the conductor
 * (conductor/conductor.c) runs on FRASIL's grid (its MIDI clocks, 6 a 1/16: TEMPO or an incoming clock), and plays
 *   the PAD   FRASIL's drones, moved into each chord by CHORD PADS (frs_chord_go_notes: common tones held, glided)
 *   T1 ARP    the chord's tones latched into GLINT's arpeggiator (ARP SNAP takes a new chord on its point)
 *   T2 BASS   FRASIL's bass, a note at a time
 *   T3 MELODY MIDI out to an external synth, on FMC_T3_CH (USB, as FRASIL's MIDI track and NOTES OUT)
 * PLAY (off the SCENES page) starts and stops it. First device build: no pages of its own yet, the default project. */
#include "chords.c"                      /* CHORD PADS (card #208), with FRS_CHORDS: chords.h came before core.c */
#include "cn_harmony.c"
#include "conductor.c"

#define FMC_START "Soul Ballad"          /* the playlist at start (fmc_init): LIBRARY's, by name (Misc); none such: the first */
static cn_project_t fmc_proj;
static uint32_t fmc_g0;                  /* the grid's clocks at the start */
static uint8_t fmc_armed = 1;            /* PLAY off the SCENES page is the conductor's (0: FRASIL's own transport; until
                                          * the CONDUCTOR page, the simulator's "fmc 0|1" alone sets it) */
static uint32_t fmc_nchords, fmc_nmel, fmc_narp, fmc_nbass;
static int fmc_arplast = -1;            /* (the tests': the arpeggiator's last note) */   /* (the tests' counts: chords played, melody and arp notes struck) */

/* T3: the melody's notes out over MIDI to an external synth. Channel 1 (0 here) until the T3 page sets it; FRASIL's
 * NOTES OUT has 14 .. 16. Each note held out is remembered, so a stop (or FRASIL's all-off) lets every one go. */
#ifndef FMC_T3_CH
#define FMC_T3_CH 0u
#endif
static void mout_put(uint32_t status, uint32_t d1, uint32_t d2);   /* (app.c, after this file) */
static int mout_room(uint32_t keep);
static uint32_t fmc_t3_held[4];          /* the notes out, a bit each */
static uint32_t fmc_t3_on, fmc_t3_off;   /* (the tests: note ons and offs sent) */

static void fmc_t3_note(int note, int vel, int on)
{
    uint32_t w = (uint32_t)note >> 5, b = 1u << ((uint32_t)note & 31u);
    if (note < 0 || note > 127)
        return;
    if (fmc_t3_held[w] & b) {            /* (its own note again, or let go: off first) */
        mout_put(0x80u | FMC_T3_CH, (uint32_t)note, 0);
        fmc_t3_held[w] &= ~b;
        fmc_t3_off++;
    }
    if (!on || !mout_room(8u))
        return;
    mout_put(0x90u | FMC_T3_CH, (uint32_t)note, (uint32_t)(vel < 1 ? 1 : vel > 127 ? 127 : vel));
    fmc_t3_held[w] |= b;
    fmc_t3_on++;
}

static void fmc_t3_all_off(void)         /* every T3 note out let go (the conductor stopped; FRASIL's mout_all_off) */
{
    int n;
    for (n = 0; n < 128; n++)
        if (fmc_t3_held[n >> 5] >> (n & 31) & 1u)
            fmc_t3_note(n, 0, 0);
}

/* ---------------------------------------------------------------- the CONDUCTOR pages --- */
/* HOME's first three (pages.c PG_CN, PG_CN2, PG_CNLIB), drawn by ui.c fmc_cell, fmc_grid and fmc_lib, said by speak.c:
 *   CONDUCTOR  K1 SLOT (1 .. 16)  K2 ROOT  K3 TYPE (the 27 chord types)  K4 LENGTH (OFF, 1/16 .. 16 BARS)
 *   SECTIONS   K1 SECTION (A .. D)  K2 START (AUTO: where the one before ends; a slot)  K3 SLOTS (1 .. 16)  K4 TEMPO
 *   LIBRARY    K1 STYLE  K2 PROGRESSION (assets/PROGS.LIB's, each chord its own length)  K4 LOAD (turned right)
 * The chords come from here alone: FRASIL's HARMONY, KEYS and TRACKS LINK pages are hidden while the conductor has
 * PLAY (app.c page_hidden), and THE KEYS' HARMONY held off (fmc_tick: a key plays its note, never FRASIL's chord)
 * An edit plays at once: a chord edited while it sounds is taken again (cn_refresh), a length from its next 1/16, a
 * section from its next pass. Not kept over a power cycle yet (the scenes keep FRASIL's settings alone) */
#include "progs_lib.h"                   /* (generated from assets/PROGS.LIB, tools/gen_progs_lib.py: flash, no RAM) */
#include "pattern_lib.h"                 /* (step 5: assets/BASS.LIB and MELODY.LIB, tools/gen_pattern_lib.py: 16 each) */
#include "drum_lib.h"                    /* (step 6: assets/DRUMS.LIB and twelve more, tools/gen_drum_lib.py: 16) */
#include "drums.h"                       /* (step 6: the drum voices, engine/dsp/drums.c) */
#include "bass.h"                        /* (step 6: BASS FILTER, bass_fenv) */

static struct {
    uint8_t slot, sec;                   /* the slot and the section edited */
    uint8_t lib;                         /* LIBRARY's progression */
    uint8_t k;                           /* the knob turned last (CK_*), */
    uint32_t at, loaded;                 /* when (plat_ms | 1); LOAD's last */
    uint8_t cur[CN_TRACKS];              /* SEQ II's STEP: each track's step edited (step 3b) */
    int8_t rot[CN_TRACKS], off[CN_TRACKS];   /* SEQ's ROTATE and OFFSET: how far turned (the pattern moved, not kept) */
    uint8_t libk;                        /* LIBRARY's library: 0 PROGRESSIONS, 1 BASS, 2 MELODY, 3 DRUMS (step 5) */
    uint8_t pat[3];                      /* its BASS, MELODY and DRUMS entries (PROGRESSIONS': lib) */
    uint8_t dv, dstep;                   /* the drum voice edited (every drum page's K1), DRUM SEQ's step */
    int8_t dpos;                         /* the drums' step playing (-1: stopped) */
    uint8_t rec;                         /* HARMONY's step recording (REC on its pages, step 4): a chord on the keys
                                          * into the slot edited, then the next */
} fu;

/* step 6: the DRUMS track (SELECT one past MELODY: fmc_drsel) and the bass's filter envelope; kept in the record
 * (version 6) and with each scene */
static uint8_t fmc_drsel;                /* DRUMS selected (app.c kb_ui: T_DRUMS) */
#define FMC_DRSEL() (fmc_drsel != 0)
#define FMC_IS_DRUMS(t) ((t) == T_DRUMS)
typedef struct {
    uint8_t steps, swing;                /* 1 .. 16; 50 .. 75 % */
    uint16_t gate[DR_VOICES], acc[DR_VOICES];   /* each voice's hits and accents, bit i step i */
    int8_t tune[DR_VOICES];              /* -12 .. 12 semitones */
    uint8_t decay[DR_VOICES], level[DR_VOICES], snap[DR_VOICES], chance[DR_VOICES];   /* 0 .. 100 */
    uint8_t mute;                        /* a bit a voice */
    uint8_t accent, bus, tone;           /* 0 .. 100: ACCENT, the drums' LEVEL (MIXER), TONE (ALGORITHM) */
    uint8_t drive, pan, send;            /* 0 .. 100: DRUM BUS's DRIVE, PAN (50 the centre), DELAY SEND */
} fmc_drums_t;
static fmc_drums_t fmc_dr;
static int8_t fmc_bf[4];                 /* BASS FILTER: AMOUNT -100 .. 100, ATTACK, DECAY, SUSTAIN 0 .. 100 */
static uint32_t fmc_dn;                  /* the drums' next step, counted from PLAY */
static uint32_t fmc_drnd = 0x1234567u;   /* (CHANCE's dice) */
static const char *const FMC_DRV[DR_VOICES] = {"BD", "SNR", "CLP", "CHH", "OHH", "RIM", "TOM", "CYM"};
static const char *const FMC_DRV_SAY[DR_VOICES] = {"BASS DRUM", "SNARE", "CLAP", "CLOSED HAT", "OPEN HAT", "RIM",
                                                   "TOM", "CYMBAL"};

static void fmc_dr_load(int32_t i)       /* a library drum pattern: its hits, its swing; 16 steps (the kit kept) */
{
    const dpat_t *q = &DRUM_LIB[i < 0 ? 0 : i >= DRUM_LIB_N ? DRUM_LIB_N - 1 : i];
    uint32_t v;
    for (v = 0; v < DR_VOICES; v++) {
        fmc_dr.gate[v] = q->gate[v];
        fmc_dr.acc[v] = q->acc[v];
    }
    fmc_dr.steps = 16;
    fmc_dr.swing = q->swing;
}

static int32_t fmc_dr_find(const char *name)   /* (the start's: a library pattern by name, 0 none) */
{
    int32_t i;
    for (i = 0; i < DRUM_LIB_N; i++)
        if (hm_streq(DRUM_LIB[i].name, name))
            return i;
    return 0;
}

static void fmc_dr_default(void)         /* the kit at start, Soul Groove playing (the start progression's style) */
{
    static const uint8_t DEC[DR_VOICES] = {40, 40, 40, 30, 40, 30, 40, 50}, LEV[DR_VOICES] = {85, 75, 70, 60, 60, 65, 70, 50},
                         SNAP[DR_VOICES] = {40, 50, 50, 30, 30, 50, 20, 50};
    uint32_t v;
    for (v = 0; v < DR_VOICES; v++) {
        fmc_dr.tune[v] = 0;
        fmc_dr.decay[v] = DEC[v];
        fmc_dr.level[v] = LEV[v];
        fmc_dr.snap[v] = SNAP[v];
        fmc_dr.chance[v] = 100;
    }
    fmc_dr.mute = 0;
    fmc_dr.accent = 50;
    fmc_dr.bus = 80;
    fmc_dr.tone = 100;
    fmc_dr.drive = 0;
    fmc_dr.pan = 50;
    fmc_dr.send = 0;
    fu.pat[2] = (uint8_t)fmc_dr_find("Soul Groove");
    fmc_dr_load(fu.pat[2]);
}

static void fmc_bf_default(void)         /* BASS FILTER: none (AMOUNT 0), a quick sweep ready */
{
    fmc_bf[0] = 0;
    fmc_bf[1] = 0;
    fmc_bf[2] = 35;
    fmc_bf[3] = 0;
}

static void fmc_dr_apply(void)           /* the kit and BASS FILTER into the engine (read at its next block) */
{
    uint32_t v;
    for (v = 0; v < DR_VOICES; v++) {
        drums_p.tune[v] = (float)fmc_dr.tune[v] * (1.0f / 12.0f);
        drums_p.decay[v] = (float)fmc_dr.decay[v] * 0.01f;
        drums_p.level[v] = (float)fmc_dr.level[v] * 0.01f;
        drums_p.snap[v] = (float)fmc_dr.snap[v] * 0.01f;
    }
    drums_p.accent = (float)fmc_dr.accent * 0.01f;
    drums_p.bus = (float)fmc_dr.bus * 0.01f;
    drums_p.tone = (float)fmc_dr.tone * 0.01f;
    drums_p.drive = (float)fmc_dr.drive * 0.01f;
    drums_p.pan = ((float)fmc_dr.pan - 50.0f) * 0.02f;
    drums_p.send = (float)fmc_dr.send * 0.01f;
    bass_fenv[0] = (float)fmc_bf[0] * 0.01f;
    bass_fenv[1] = (float)fmc_bf[1] * 0.01f;
    bass_fenv[2] = (float)fmc_bf[2] * 0.01f;
    bass_fenv[3] = (float)fmc_bf[3] * 0.01f;
}

static int32_t fmc_dr_due(uint32_t n)    /* step n's clock from PLAY (the odd steps late by SWING, as the tracks') */
{
    int32_t at = (int32_t)n * CN_CPS;
    if ((n & 1u) && fmc_dr.swing > 50u)
        at += (int32_t)(((2 * (int)fmc_dr.swing - 100) * CN_CPS + 50) / 100);
    return at;
}

static void fmc_dr_step(uint32_t n)      /* a step played: each voice's hit there (not MUTEd, its CHANCE) */
{
    uint32_t s = n % (fmc_dr.steps ? fmc_dr.steps : 16u), v;
    fu.dpos = (int8_t)s;
    for (v = 0; v < DR_VOICES; v++) {
        if ((fmc_dr.mute >> v & 1u) || !(fmc_dr.gate[v] >> s & 1u))
            continue;
        if (fmc_dr.chance[v] < 100u) {
            fmc_drnd = fmc_drnd * 1664525u + 1013904223u;
            if ((fmc_drnd >> 16) % 100u >= fmc_dr.chance[v])
                continue;
        }
        drums_hit((int)v, (int)(fmc_dr.acc[v] >> s & 1u));
    }
}

static const uint16_t FMC_LENS[] = {0, 1, 2, 3, 4, 6, 8, 12, 16, 24, 32, 48, 64, 96, 128, 192, 256};
#define FMC_NLENS ((int32_t)(sizeof FMC_LENS / sizeof FMC_LENS[0]))
static const char *const FMC_TYPE[HM_TYPES] = {   /* (a cell's value, FONT_M: capitals) */
    "MAJ", "MIN", "DIM", "AUG", "SUS2", "SUS4", "6", "MIN6", "6/9", "MAJ7", "7", "MIN7", "MIN7B5", "DIM7", "MINMAJ7",
    "7SUS4", "MAJ7#11", "7B9", "7#9", "ADD9", "MINADD9", "9", "MAJ9", "MIN9", "9SUS4", "MIN11", "13"};
static const char *const FMC_TYPE_SAY[HM_TYPES] = {
    "MAJOR", "MINOR", "DIMINISHED", "AUGMENTED", "SUS 2", "SUS 4", "SIX", "MINOR SIX", "SIX NINE", "MAJOR SEVEN",
    "SEVEN", "MINOR SEVEN", "MINOR SEVEN FLAT FIVE", "DIMINISHED SEVEN", "MINOR MAJOR SEVEN", "SEVEN SUS 4",
    "MAJOR SEVEN SHARP ELEVEN", "SEVEN FLAT NINE", "SEVEN SHARP NINE", "ADD NINE", "MINOR ADD NINE", "NINE",
    "MAJOR NINE", "MINOR NINE", "NINE SUS 4", "MINOR ELEVEN", "THIRTEEN"};
static const char *const FMC_SHORT[HM_TYPES] = {   /* (the slots' grid, FONT_XS: as chords are written) */
    "", "m", "dim", "aug", "sus2", "sus4", "6", "m6", "6/9", "maj7", "7", "m7", "m7b5", "dim7", "mMaj7", "7sus4",
    "maj7#11", "7b9", "7#9", "add9", "madd9", "9", "maj9", "m9", "9sus4", "m11", "13"};

static const char *const FMC_NOTE[12] = {"C", "Db", "D", "Eb", "E", "F", "F#", "G", "Ab", "A", "Bb", "B"};   /* (as
                                          * chords are written; ui.c draws the flat's b small: FONT_M has capitals) */
static int32_t fmc_clamp(int32_t v, int32_t lo, int32_t hi) { return v < lo ? lo : v > hi ? hi : v; }
static const char *const FMC_AMODE[CN_ARP_MODES] = {"ORDER", "UP", "DOWN", "UP DN", "DN UP", "UP&DN", "DN&UP",
                                                    "CONVERGE", "DIVERGE", "RANDOM"};
static const char *const FMC_AMODE_SAY[CN_ARP_MODES] = {"PLAY ORDER", "UP", "DOWN", "UP DOWN", "DOWN UP", "UP AND DOWN",
                                                        "DOWN AND UP", "CONVERGE", "DIVERGE", "RANDOM"};
static const char *const FMC_FOLLOW[CN_FOLLOWS] = {"OFF", "SCALE", "HOME", "SNAP", "CHORD"};
static const char *const FMC_FOLLOW_SAY[CN_FOLLOWS] = {"OFF", "CHORD SCALE", "HOME KEY", "CHORD SCALE SNAPPED TO CHORD TONES",
                                                       "CHORD TONES"};
static const char *const FMC_CLOCK[CN_CLOCKS] = {"1/32", "1/16", "1/8", "1/4", "1/2", "1 BAR", "2 BARS"};
static const char *const FMC_FEEL[3] = {"STRAIGHT", "TRIPLET", "DOTTED"};
static const char *const FMC_COLOUR[4] = {"TRIADS", "AS WRITTEN", "SEVENTHS", "NINTHS"};
static const char *const FMC_ROMAN[7] = {"I", "II", "III", "IV", "V", "VI", "VII"};
static int fmc_home_root(void)           /* the home chord's root as written: section A's first slot that plays */
{
    int st = fmc_proj.section[0].start < 0 ? 0 : fmc_proj.section[0].start, k;
    for (k = 0; k < CN_SLOTS; k++)
        if (fmc_proj.slot[(st + k) % CN_SLOTS].len)
            return fmc_proj.slot[(st + k) % CN_SLOTS].root % 12;
    return fmc_proj.key % 12;
}
static void fmc_again(void)              /* HARMONY II turned: the chord playing taken again, as it now is */
{
    if (cn_current())
        cn_refresh(cn_current()->slot);
}
static int fmc_minor(void)               /* the key's mode minor (AEOLIAN, DORIAN, PHRYGIAN, LOCRIAN, the minors) */
{
    uint32_t m = fmc_proj.mode;
    return !(m == 0u || m == 3u || m == 4u);
}
static int fmc_hot(uint32_t k) { return fu.at && fu.k == k && plat_ms() - fu.at < 900u; }
static int fmc_slot_on(uint32_t i) { return fmc_proj.slot[i % CN_SLOTS].len != 0; }
static int fmc_sec_start(uint32_t s) { return cn_section_start((int)s); }   /* (its first slot, AUTO's worked out) */
static int fmc_len_at(uint32_t len)      /* FMC_LENS' place of a length (the first not shorter) */
{
    int32_t i = 0;
    while (i < FMC_NLENS - 1 && FMC_LENS[i] < len)
        i++;
    return i;
}

/* LIBRARY's four (step 5): PROGRESSIONS (PROGS.LIB), BASS and MELODY (16 patterns each), DRUMS (step 6). Each one
 * list, in the file's order (its styles, Conducting-Performer's categories, not shown since 2026-12-09) */
static const char *const FMC_LIBS[4] = {"PROGRESSIONS", "BASS", "MELODY", "DRUMS"};
static int32_t fmc_lib_n(uint32_t k)
{
    return k == 0u ? PROGS_N : k == 1u ? BASS_LIB_N : k == 2u ? MEL_LIB_N : k == 3u ? DRUM_LIB_N : 0;
}
static const char *fmc_lib_style(uint32_t k, int32_t i)
{
    return k == 0u ? PROGS[i].style : k == 1u ? BASS_LIB[i].style : k == 2u ? MEL_LIB[i].style : DRUM_LIB[i].style;
}
static const char *fmc_lib_name(uint32_t k, int32_t i)
{
    return k == 0u ? PROGS[i].name : k == 1u ? BASS_LIB[i].name : k == 2u ? MEL_LIB[i].name : DRUM_LIB[i].name;
}
static int32_t fmc_lib_at(uint32_t k) { return k == 0u ? fu.lib : k <= 3u ? fu.pat[k - 1u] : 0; }   /* its pick */
static void fmc_lib_set(uint32_t k, int32_t i)
{
    if (k == 0u)
        fu.lib = (uint8_t)i;
    else if (k <= 3u)
        fu.pat[k - 1u] = (uint8_t)i;
}
static void fmc_len_text(uint32_t len, char *t)
{
    t[0] = 0;
    if (!len)
        text_cat(t, "OFF");
    else if (len % 16u == 0u) {
        int_text((int32_t)(len / 16u), t);
        text_cat(t, len == 16u ? " BAR" : " BARS");
    } else if (len % 4u == 0u) {
        int_text((int32_t)(len / 4u), t);
        text_cat(t, len == 4u ? " BEAT" : " BEATS");
    } else {
        int_text((int32_t)len, t);
        text_cat(t, "/16");
    }
}

static void fmc_upper(char *t, const char *s, uint32_t n)
{
    uint32_t i;
    for (i = 0; s[i] && i + 1u < n; i++)
        t[i] = s[i] >= 'a' && s[i] <= 'z' ? (char)(s[i] - 32) : s[i];
    t[i] = 0;
}

static const char *fmc_k_name(uint32_t k)
{
    static const char *const N[CK_TR0] = {"SLOT", "ROOT", "TYPE", "LENGTH", "SECTION", "START", "SLOTS USED",
                                          "STYLE", "ENTRY", "LOAD", "PLAYS", "KEY",
                                          "MODE", "OCTAVES", "PATTERN", "STEPS", "CHANCE",
                                          "VOICING", "COLOUR", "JUMP", "TRANSPOSE", "DEGREE", "LIBRARY",
                                          "AMOUNT", "ATTACK", "DECAY", "FLT SUSTAIN",
                                          "VOICE", "TUNE", "DECAY", "LEVEL", "SNAP", "ACCENT",
                                          "CHANCE", "MUTE", "SWING", "STEP", "HIT", "STEPS", "TONE", "DRUMS",
                                          "DRIVE", "PAN", "DELAY SEND"};
    static const char *const TF[8] = {"FOLLOW", "OCTAVE", "DENSITY", "SPREAD", "CLOCK", "FEEL", "SWING", "GATE"};
    static const char *const SF[8] = {"SEQ", "STEPS", "ROTATE", "OFFSET", "STEP", "NOTE", "LENGTH", "VELOCITY"};
    return k < CK_TR0 ? N[k] : k < CK_SQ0 ? TF[(k - CK_TR0) % 8u] : k < CK_N ? SF[(k - CK_SQ0) % 8u] : "";
}

/* ---------------------------------------------------------------- the patterns (SEQ, step 3b) --- */
/* BASS SEQ / MELODY SEQ: SEQ (the track ON, OFF), STEPS (its length), ROTATE (the steps moved later or earlier, round),
 * OFFSET (every note up or down a step of its FOLLOW). Their II: STEP (the one edited), NOTE (REST below the lowest),
 * LENGTH (1 .. 16 steps), VELOCITY. A NOTE is read through the track's FOLLOW: OFF semitones over C in its OCTAVE, a
 * note's name; the scales' a DEGREE (1 .. 7, an octave's 7 apart); CHORD a chord TONE (the chord playing's count) */
#define FMC_VMIN (-14)
#define FMC_VMAX 21
static int fmc_sq_tones(void)            /* the chord's tones (the one playing, else the slot edited's) */
{
    const cn_chord_t *c = cn_current();
    uint8_t iv[HM_MAX_TONES];
    return hm_type_tones((hm_type_t)(c ? c->type : fmc_proj.slot[fu.slot].type), iv);
}
static void fmc_int_cat(int32_t v, char *t)   /* (int_text writes from t: this after what t has) */
{
    while (*t)
        t++;
    int_text(v, t);
}
static void fmc_signed(int32_t v, char *t)
{
    if (v > 0)
        text_cat(t, "+");
    fmc_int_cat(v, t);
}
static void fmc_note_text(const cn_track_t *r, int32_t v, char *t, int say)   /* a step's NOTE, through its FOLLOW */
{
    int32_t n, d, o;
    if (r->follow == CN_FOLLOW_OFF) {
        n = 12 * ((int32_t)r->octave + 1) + v;
        n = n < 0 ? 0 : n > 127 ? 127 : n;
        text_cat(t, FMC_NOTE[n % 12]);
        if (say)
            text_cat(t, " ");
        fmc_int_cat(n / 12 - 1, t);
        return;
    }
    n = r->follow == CN_FOLLOW_CHORD ? fmc_sq_tones() : 7;
    d = ((v % n) + n) % n;
    o = (v - d) / n;
    text_cat(t, r->follow == CN_FOLLOW_CHORD ? "TONE " : say ? "DEGREE " : "DEG ");
    fmc_int_cat(d + 1, t);
    if (o) {
        text_cat(t, say ? (o > 0 ? ", OCTAVE UP" : ", OCTAVE DOWN") : " ");
        if (!say)
            fmc_signed(o, t);
        else if (o > 1 || o < -1) {
            text_cat(t, " ");
            fmc_int_cat(o < 0 ? -o : o, t);
        }
    }
}
static const char *fmc_sq_text(uint32_t k, char *t, int say)
{
    uint32_t ti = (k - CK_SQ0) / 8u % CN_TRACKS;
    const cn_track_t *r = &fmc_proj.track[ti];
    const cn_step_t *p = &r->step[fu.cur[ti] % CN_STEPS];
    t[0] = 0;
    switch ((k - CK_SQ0) % 8u) {
    case SF_ON:
        text_cat(t, r->mute ? "OFF" : "ON");
        break;
    case SF_STEPS:
        int_text(r->steps, t);
        break;
    case SF_ROTATE:
        fmc_signed(fu.rot[ti], t);
        break;
    case SF_OFFSET:
        fmc_signed(fu.off[ti], t);
        break;
    case SF_STEP:
        int_text((int32_t)fu.cur[ti] + 1, t);
        break;
    case SF_NOTE:
        if (!p->gate)
            text_cat(t, "REST");
        else
            fmc_note_text(r, p->value, t, say);
        break;
    case SF_LEN:
        int_text(p->len ? p->len : 1, t);
        text_cat(t, p->len > 1u ? " STEPS" : " STEP");
        break;
    case SF_VEL:
        int_text(p->vel ? p->vel : 100, t);
        break;
    }
    return t;
}
static void fmc_sq_turn(uint32_t k, int32_t d, int32_t a)
{
    uint32_t ti = (k - CK_SQ0) / 8u % CN_TRACKS;
    cn_track_t *r = &fmc_proj.track[ti];
    int32_t n = r->steps ? r->steps : 1, i;
    cn_step_t *p = &r->step[fu.cur[ti] % CN_STEPS];
    switch ((k - CK_SQ0) % 8u) {
    case SF_ON:
        r->mute = d < 0;
        break;
    case SF_STEPS:
        r->steps = (uint8_t)fmc_clamp((int32_t)r->steps + d, 1, CN_STEPS);
        if (fu.cur[ti] >= r->steps)
            fu.cur[ti] = (uint8_t)(r->steps - 1u);
        break;
    case SF_ROTATE: {                    /* the steps played moved later (right) or earlier, round; their length kept */
        int32_t m = ((d % n) + n) % n;
        cn_step_t tmp[CN_STEPS];
        for (i = 0; i < n; i++)
            tmp[(i + m) % n] = r->step[i];
        for (i = 0; i < n; i++)
            r->step[i] = tmp[i];
        fu.rot[ti] = (int8_t)((((int32_t)fu.rot[ti] + d) % n + n) % n);
        if (fu.rot[ti] > n / 2)
            fu.rot[ti] = (int8_t)(fu.rot[ti] - n);
        break;
    }
    case SF_OFFSET:                      /* every note (the rests' too, for when they come back) a step of FOLLOW */
        for (i = 0; i < CN_STEPS; i++)
            r->step[i].value = (int8_t)fmc_clamp((int32_t)r->step[i].value + d, FMC_VMIN, FMC_VMAX);
        fu.off[ti] = (int8_t)fmc_clamp((int32_t)fu.off[ti] + d, -99, 99);
        break;
    case SF_STEP:
        fu.cur[ti] = (uint8_t)fmc_clamp((int32_t)fu.cur[ti] + d, 0, n - 1);
        break;
    case SF_NOTE:                        /* a REST below the lowest; up from a REST, the note it had */
        if (!p->gate) {
            if (d > 0) {
                p->gate = 1;
                if (!p->len)
                    p->len = 1;
                if (!p->vel)
                    p->vel = 100;
            }
        } else if ((int32_t)p->value + d < FMC_VMIN)
            p->gate = 0;
        else
            p->value = (int8_t)fmc_clamp((int32_t)p->value + d, FMC_VMIN, FMC_VMAX);
        break;
    case SF_LEN:
        p->len = (uint8_t)fmc_clamp((int32_t)(p->len ? p->len : 1) + d, 1, CN_STEPS);
        break;
    case SF_VEL:
        p->vel = (uint8_t)fmc_clamp((int32_t)(p->vel ? p->vel : 100) + a, 1, 127);
        break;
    }
}
static int fmc_sq_clear(uint32_t ti)     /* OCT- held, REC, on its SEQ page: every step a REST -> 0 if none to clear */
{
    cn_track_t *r = &fmc_proj.track[ti % CN_TRACKS];
    int i, had = 0;
    for (i = 0; i < CN_STEPS; i++) {
        had |= r->step[i].gate;
        r->step[i].gate = 0;
    }
    return had;
}

static char *fmc_k_text(uint32_t k, char *t)   /* a knob's value as the screen writes it (t: 28 bytes) */
{
    const cn_slot_t *s = &fmc_proj.slot[fu.slot];
    const cn_section_t *c = &fmc_proj.section[fu.sec];
    t[0] = 0;
    switch (k) {
    case CK_SLOT:
        int_text((int32_t)fu.slot + 1, t);
        break;
    case CK_ROOT:
        text_cat(t, FMC_NOTE[s->root % 12u]);
        break;
    case CK_TYPE:
        text_cat(t, FMC_TYPE[s->type % HM_TYPES]);
        break;
    case CK_LEN:
        fmc_len_text(s->len, t);
        break;
    case CK_SEC:
        t[0] = (char)('A' + fu.sec);
        t[1] = 0;
        break;
    case CK_START:
        if (c->start < 0)
            text_cat(t, "AUTO");
        else
            int_text(c->start + 1, t);
        break;
    case CK_SLOTS:
        int_text(c->length, t);
        break;
    case CK_LIBK:
        text_cat(t, FMC_LIBS[fu.libk & 3u]);
        break;
    case CK_BFAMT:
        fmc_signed(fmc_bf[0], t);
        text_cat(t, "%");
        break;
    case CK_BFATK:
    case CK_BFDEC: {                     /* 1 ms .. 2 s; 10 ms .. 5 s (bass.c) */
        float sec = k == CK_BFATK ? 0.001f * fm_powf(2000.0f, (float)fmc_bf[1] * 0.01f)
                                  : 0.01f * fm_powf(500.0f, (float)fmc_bf[2] * 0.01f);
        if (sec < 1.0f) {
            int_text((int32_t)(sec * 1000.0f + 0.5f), t);
            text_cat(t, " MS");
        } else {
            int32_t c = (int32_t)(sec * 10.0f + 0.5f);
            int_text(c / 10, t);
            text_cat(t, ".");
            fmc_int_cat(c % 10, t);
            text_cat(t, " S");
        }
        break;
    }
    case CK_BFSUS:
        int_text(fmc_bf[3], t);
        text_cat(t, "%");
        break;
    case CK_DVOICE:
        text_cat(t, FMC_DRV[fu.dv % DR_VOICES]);
        break;
    case CK_DTUNE:
        fmc_signed(fmc_dr.tune[fu.dv % DR_VOICES], t);
        break;
    case CK_DDECAY:
    case CK_DLEVEL:
    case CK_DSNAP:
    case CK_DCHANCE:
        int_text(k == CK_DDECAY ? fmc_dr.decay[fu.dv % DR_VOICES] : k == CK_DLEVEL ? fmc_dr.level[fu.dv % DR_VOICES]
                 : k == CK_DSNAP ? fmc_dr.snap[fu.dv % DR_VOICES] : fmc_dr.chance[fu.dv % DR_VOICES], t);
        if (k == CK_DCHANCE)
            text_cat(t, "%");
        break;
    case CK_DACCENT:
    case CK_DTONE:
    case CK_DBUS:
    case CK_DDRIVE:
    case CK_DSEND:
        int_text(k == CK_DACCENT ? fmc_dr.accent : k == CK_DTONE ? fmc_dr.tone : k == CK_DDRIVE ? fmc_dr.drive
                 : k == CK_DSEND ? fmc_dr.send : fmc_dr.bus, t);
        break;
    case CK_DPAN:                        /* L50 .. C .. R50, as FRASIL's PANs */
        if (fmc_dr.pan == 50u)
            text_cat(t, "C");
        else {
            text_cat(t, fmc_dr.pan < 50u ? "L" : "R");
            fmc_int_cat(fmc_dr.pan < 50u ? 50 - (int32_t)fmc_dr.pan : (int32_t)fmc_dr.pan - 50, t);
        }
        break;
    case CK_DMUTE:
        text_cat(t, fmc_dr.mute >> (fu.dv % DR_VOICES) & 1u ? "MUTED" : "PLAYS");
        break;
    case CK_DSWING:
        int_text(fmc_dr.swing, t);
        text_cat(t, "%");
        break;
    case CK_DSTEP:
        int_text((int32_t)fu.dstep + 1, t);
        break;
    case CK_DHIT: {
        uint32_t v = fu.dv % DR_VOICES;
        text_cat(t, !(fmc_dr.gate[v] >> fu.dstep & 1u) ? "OFF" : fmc_dr.acc[v] >> fu.dstep & 1u ? "ACCENT" : "ON");
        break;
    }
    case CK_DSTEPS:
        int_text(fmc_dr.steps, t);
        break;
    case CK_STYLE:
    case CK_PROG:
        if (!fmc_lib_n(fu.libk))         /* (DRUMS: with the drum engine, step 6) */
            text_cat(t, "NONE YET");
        else
            fmc_upper(t, k == CK_STYLE ? fmc_lib_style(fu.libk, fmc_lib_at(fu.libk))
                                       : fmc_lib_name(fu.libk, fmc_lib_at(fu.libk)), 28u);
        break;
    case CK_LOAD:
        text_cat(t, !fmc_lib_n(fu.libk) ? "-" : fu.loaded && plat_ms() - fu.loaded < 1500u ? "LOADED" : "TURN >");
        break;
    case CK_PLAYS:
        if (fmc_proj.plays)
            int_text(fmc_proj.plays, t);
        else
            text_cat(t, "ENDLESS");
        break;
    case CK_KEY:
        text_cat(t, FMC_NOTE[fmc_proj.key % 12u]);
        text_cat(t, fmc_minor() ? " MIN" : " MAJ");
        break;
    case CK_AMODE:
        text_cat(t, FMC_AMODE[fmc_proj.arp.mode % CN_ARP_MODES]);
        break;
    case CK_AOCTS: {
        int32_t o = fmc_proj.arp.octaves, m = o < 0 ? -o : o;
        if (!o) {
            text_cat(t, "OFF");
            break;
        }
        int_text(m > 5 ? m - 5 : m, t);
        text_cat(t, m > 5 ? (o > 0 ? " UP-DN" : " DN-UP") : (o > 0 ? " UP" : " DOWN"));
        break;
    }
    case CK_APATT:
        if (fmc_proj.arp.pattern)
            int_text(fmc_proj.arp.pattern, t);
        else
            text_cat(t, "EVERY");
        break;
    case CK_ASTEPS:
        if (fmc_proj.arp.steps)
            int_text(fmc_proj.arp.steps, t);
        else
            text_cat(t, "OFF");
        break;
    case CK_ACHANCE:
        int_text(fmc_proj.arp.chance, t);
        text_cat(t, "%");
        break;
    case CK_VOIC:
        fmc_signed(s->voicing, t);
        break;
    case CK_COLOUR:
        text_cat(t, FMC_COLOUR[(fmc_proj.colour + 1) & 3]);
        break;
    case CK_JUMP:
        int_text(fmc_proj.jump, t);
        text_cat(t, "%");
        break;
    case CK_TRANS:                       /* its semitones, and where it takes the home chord's root */
        fmc_signed(fmc_proj.transpose, t);
        text_cat(t, " ");
        text_cat(t, FMC_NOTE[(fmc_home_root() + fmc_proj.transpose % 12 + 12) % 12]);
        break;
    case CK_DEGREE:
        if (!fmc_proj.degree)
            text_cat(t, "AUTO");
        else {
            text_cat(t, FMC_ROMAN[(fmc_proj.degree - 1u) % 7u]);
            text_cat(t, " ");
            text_cat(t, hm_mode_name(fmc_proj.degree - 1));
        }
        break;
    default:
        if (k >= CK_SQ0 && k < CK_N)       /* a track's pattern (step 3b) */
            fmc_sq_text(k, t, 0);
        else if (k >= CK_TR0 && k < CK_SQ0) {   /* a track's (step 3) */
            const cn_track_t *r = &fmc_proj.track[(k - CK_TR0) / 8u];
            switch ((k - CK_TR0) % 8u) {
            case TF_FOLLOW:
                text_cat(t, FMC_FOLLOW[r->follow % CN_FOLLOWS]);
                break;
            case TF_OCTAVE:
                int_text(r->octave, t);
                break;
            case TF_DENSITY:
                fmc_signed(r->density, t);
                text_cat(t, "%");
                break;
            case TF_SPREAD:
                if (r->spread)
                    int_text(r->spread, t);
                else
                    text_cat(t, "OFF");
                break;
            case TF_CLOCK:
                text_cat(t, FMC_CLOCK[r->clock % CN_CLOCKS]);
                break;
            case TF_FEEL:
                text_cat(t, FMC_FEEL[r->feel % 3u]);
                break;
            case TF_SWING:
                int_text(r->swing, t);
                text_cat(t, "%");
                break;
            case TF_GATE:
                if (r->gate >= CN_GATE_LEGATO)
                    text_cat(t, "LEGATO");
                else {
                    int_text(r->gate, t);
                    text_cat(t, "%");
                }
                break;
            }
        }
        break;
    }
    return t;
}

static const char *fmc_k_say(uint32_t k, char *t)    /* as the reader says it */
{
    const cn_slot_t *s = &fmc_proj.slot[fu.slot];
    if (k == CK_TYPE) {
        return FMC_TYPE_SAY[s->type % HM_TYPES];
    }
    if (k == CK_LOAD) {
        t[0] = 0;
        text_cat(t, fu.loaded && plat_ms() - fu.loaded < 1500u ? "LOADED" : "TURN RIGHT TO LOAD");
        return t;
    }
    if (k >= CK_SQ0 && k < CK_N)
        return fmc_sq_text(k, t, 1);
    if (k == CK_DVOICE)
        return FMC_DRV_SAY[fu.dv % DR_VOICES];
    if (k == CK_DPAN) {                  /* (L20 as LEFT 20) */
        t[0] = 0;
        if (fmc_dr.pan == 50u)
            text_cat(t, "CENTRE");
        else {
            text_cat(t, fmc_dr.pan < 50u ? "LEFT " : "RIGHT ");
            fmc_int_cat(fmc_dr.pan < 50u ? 50 - (int32_t)fmc_dr.pan : (int32_t)fmc_dr.pan - 50, t);
        }
        return t;
    }
    fmc_k_text(k, t);
    if (k == CK_BFAMT || k == CK_DTUNE) {   /* (+20% as PLUS 20 PERCENT) */
        int32_t v = k == CK_BFAMT ? fmc_bf[0] : fmc_dr.tune[fu.dv % DR_VOICES];
        t[0] = 0;
        text_cat(t, v > 0 ? "PLUS " : v < 0 ? "MINUS " : "");
        fmc_int_cat(v < 0 ? -v : v, t);
        if (k == CK_BFAMT)
            text_cat(t, " PERCENT");
    }
    if (k == CK_KEY) {
        t[0] = 0;
        text_cat(t, FMC_NOTE[fmc_proj.key % 12u]);
    }
    if (k == CK_AMODE) {
        return FMC_AMODE_SAY[fmc_proj.arp.mode % CN_ARP_MODES];   /* (constants: longer than t) */
    }
    if (k >= CK_TR0 && k < CK_SQ0 && (k - CK_TR0) % 8u == TF_FOLLOW) {
        return FMC_FOLLOW_SAY[fmc_proj.track[(k - CK_TR0) / 8u].follow % CN_FOLLOWS];
    }
    if ((k == CK_ROOT || k == CK_KEY) && t[1]) {   /* (F# as F SHARP, Eb as E FLAT) */
        int flat = t[1] == 'b';
        t[1] = 0;
        text_cat(t, flat ? " FLAT" : " SHARP");
    }
    if (k == CK_KEY)
        text_cat(t, fmc_minor() ? " MINOR" : " MAJOR");
    if (k == CK_DEGREE && fmc_proj.degree) {   /* (IV LYD as FOUR, LYDIAN) */
        static const char *const R[7] = {"ONE", "TWO", "THREE", "FOUR", "FIVE", "SIX", "SEVEN"};
        static const char *const M[7] = {"IONIAN", "DORIAN", "PHRYGIAN", "LYDIAN", "MIXOLYDIAN", "AEOLIAN", "LOCRIAN"};
        t[0] = 0;
        text_cat(t, R[(fmc_proj.degree - 1u) % 7u]);
        text_cat(t, ", ");
        text_cat(t, M[(fmc_proj.degree - 1u) % 7u]);
    }
    if (k == CK_TRANS) {                 /* (+2 D as PLUS 2, D) */
        t[0] = 0;
        if (fmc_proj.transpose > 0)
            text_cat(t, "PLUS ");
        if (fmc_proj.transpose < 0)
            text_cat(t, "MINUS ");
        fmc_int_cat(fmc_proj.transpose < 0 ? -fmc_proj.transpose : fmc_proj.transpose, t);
        text_cat(t, ", ");
        text_cat(t, FMC_NOTE[(fmc_home_root() + fmc_proj.transpose % 12 + 12) % 12]);
    }
    if (k == CK_PLAYS && fmc_proj.plays)
        text_cat(t, fmc_proj.plays == 1u ? " TIME" : " TIMES");
    return t;
}

static void fmc_fill(const prog_t *g)    /* a library progression into the playlist: its chords (each its length, its
                                          * voicing), its key, section A over it (no tempo, nothing told: fmc_init's too) */
{
    int i, n = g->n < CN_SLOTS ? g->n : CN_SLOTS;
    for (i = 0; i < CN_SLOTS; i++) {
        const unsigned char *s = g->slot + 4 * i;
        cn_slot_t *d = &fmc_proj.slot[i];
        d->root = (uint8_t)(i < n ? s[0] % 12u : 0u);
        d->type = (uint8_t)(i < n && s[1] < HM_TYPES ? s[1] : 0u);
        d->voicing = (int8_t)(i < n ? fmc_clamp((int32_t)s[2] - 3, HM_MIN_VOICING, HM_MAX_VOICING) : 0);
        d->len = (uint16_t)(i < n ? s[3] + 1u : 0u);
    }
    fmc_proj.section[0].start = 0;
    fmc_proj.section[0].length = (uint8_t)n;
    fmc_proj.key = g->key;
    fmc_proj.mode = g->minor ? 5u : 0u;
    fmc_proj.bpm = g->bpm;
    for (i = 1; i < CN_SECTIONS; i++) {  /* (B .. D: after A, as at the start) */
        fmc_proj.section[i].start = -1;
        fmc_proj.section[i].length = 4;
    }
}

static int fmc_start_lib(void)           /* FMC_START's place in the library (0: not there) */
{
    int i;
    for (i = 0; i < (int)PROGS_N; i++) {
        const char *a = PROGS[i].name, *b = FMC_START;
        while (*a && *a == *b) {
            a++;
            b++;
        }
        if (!*a && !*b)
            return i;
    }
    return 0;
}

static void fmc_load(void)               /* LIBRARY's progression into the playlist, its tempo too */
{
    const prog_t *g = &PROGS[fu.lib % PROGS_N];
    fmc_fill(g);
    param_set(P_TEMPO, (uint32_t)fmc_clamp((int32_t)g->bpm - 30, 0, (int32_t)PD[P_TEMPO].max));
    fu.slot = 0;
    fu.sec = 0;
    fu.loaded = plat_ms() | 1u;
    if (cn_current())                    /* (playing: the new chord in its place at once) */
        cn_refresh(cn_current()->slot);
}

/* a library pattern (step 5) into a track: its 16 steps, read as the library wrote them (the bass FOLLOW CHORD, the
 * melody FOLLOW HOME: Conducting-Performer's applyNotes), its swing; the track's other settings as they were */
static void fmc_pat_load(uint32_t ti, int32_t i)
{
    const pat_t *p = ti == CN_T_BASS ? &BASS_LIB[fmc_clamp(i, 0, BASS_LIB_N - 1)] : &MEL_LIB[fmc_clamp(i, 0, MEL_LIB_N - 1)];
    cn_track_t *r = &fmc_proj.track[ti % CN_TRACKS];
    uint32_t j;
    for (j = 0; j < CN_STEPS; j++) {
        cn_step_t *q = &r->step[j];
        q->gate = p->step[3u * j];
        q->value = (int8_t)fmc_clamp((int32_t)p->step[3u * j + 1u] - 64, FMC_VMIN, FMC_VMAX);
        q->len = p->step[3u * j + 2u];
        q->vel = q->gate ? 100u : 0u;
    }
    r->steps = CN_STEPS;
    r->follow = ti == CN_T_BASS ? CN_FOLLOW_CHORD : CN_FOLLOW_HOME;
    r->swing = p->swing;
    fu.cur[ti % CN_TRACKS] = 0;
    fu.rot[ti % CN_TRACKS] = fu.off[ti % CN_TRACKS] = 0;
    fu.loaded = plat_ms() | 1u;
}

/* PRESETS with BASS or MELODY selected (step 5, the review's alternative): its library's next pattern, loaded (OCT-
 * held: the sound's preset, FRASIL's) */
static void fmc_pat_preset(uint32_t ti, int32_t d)
{
    uint32_t lk = ti == CN_T_BASS ? 1u : 2u;
    char t[48];
    fmc_lib_set(lk, (fmc_lib_at(lk) + (d > 0 ? 1 : -1) + fmc_lib_n(lk)) % fmc_lib_n(lk));   /* (round, as HOME's) */
    fmc_pat_load(ti, fmc_lib_at(lk));
    t[0] = 0;
    fmc_upper(t, fmc_lib_name(lk, fmc_lib_at(lk)), 40u);
    app_say(ti == CN_T_BASS ? "BASS PATTERN" : "MELODY PATTERN", t);
}

static void fmc_dr_preset(int32_t d)     /* PRESETS with DRUMS selected (step 6): the library's next drum pattern */
{
    char t[48];
    fu.pat[2] = (uint8_t)(((int32_t)fu.pat[2] + (d > 0 ? 1 : -1) + DRUM_LIB_N) % DRUM_LIB_N);   /* (round) */
    fmc_dr_load(fu.pat[2]);
    fu.loaded = plat_ms() | 1u;
    t[0] = 0;
    fmc_upper(t, DRUM_LIB[fu.pat[2]].name, 40u);
    app_say("DRUM PATTERN", t);
}

static void fmc_preset(int32_t d)        /* PRESETS on HOME's pages: the library's next progression (any style), loaded */
{
    fu.lib = (uint8_t)(((int32_t)fu.lib + (d > 0 ? 1 : -1) + PROGS_N) % PROGS_N);   /* (round: the start one, Soul
                                          * Ballad, is the last; a clamp held PRESETS there, the user's, 2026-12-09) */
    fmc_load();
    {
        char t[48];
        t[0] = 0;
        fmc_upper(t, PROGS[fu.lib].name, 40u);
        app_say("PROGRESSION", t);
    }
}

/* the keys, OCT+ held: CHORD PADS (step 4). A key moves the progression live: TRANSPOSE so its home chord's root is
 * the key's note (the nearest way, -5 .. +6), the rest with it */
static void fmc_pad(int note)
{
    char t[28];
    int d = ((note - fmc_home_root()) % 12 + 12) % 12;
    fmc_proj.transpose = (int8_t)(d > 6 ? d - 12 : d);
    fmc_again();
    fu.k = CK_TRANS;
    fu.at = plat_ms() | 1u;
    app_say("TRANSPOSE", fmc_k_say(CK_TRANS, t));
}

/* HARMONY's step recording (step 4): the chord the keys held, once all are up, into the slot edited (its root, its
 * type; a lone note its root, the type as it was), then the next slot (round). A slot that was OFF takes the length of
 * the one before it (a bar, none); section A grows over it */
static void fmc_harm_write(uint16_t pcs, int low)
{
    cn_slot_t *s = &fmc_proj.slot[fu.slot % CN_SLOTS];
    int root = low % 12;
    hm_type_t type = (hm_type_t)s->type;
    char t[28], c[48];
    if (hm_detect(pcs, low, &root, &type) < 0)
        root = low % 12;
    s->root = (uint8_t)root;
    s->type = (uint8_t)type;
    if (!s->len) {
        const cn_slot_t *b = fu.slot ? &fmc_proj.slot[fu.slot - 1u] : 0;
        s->len = b && b->len ? b->len : 16u;
    }
    if (fmc_proj.section[0].start <= 0 && fmc_proj.section[0].length <= fu.slot) {
        fmc_proj.section[0].start = 0;
        fmc_proj.section[0].length = (uint8_t)(fu.slot + 1u);
    }
    cn_refresh(fu.slot);
    t[0] = 0;
    text_cat(t, "SLOT ");
    fmc_int_cat((int32_t)fu.slot + 1, t);
    c[0] = 0;
    text_cat(c, FMC_NOTE[root % 12]);
    text_cat(c, " ");
    text_cat(c, FMC_TYPE_SAY[type % HM_TYPES]);
    app_say(t, c);
    fu.slot = (uint8_t)((fu.slot + 1u) % CN_SLOTS);
}

static void fmc_turn(uint32_t k, int32_t d, int32_t a)   /* a CONDUCTOR knob turned: d its detents, a accelerated */
{
    cn_slot_t *s = &fmc_proj.slot[fu.slot];
    cn_section_t *c = &fmc_proj.section[fu.sec];
    int32_t i;
    fu.k = (uint8_t)k;
    fu.at = plat_ms() | 1u;
    switch (k) {
    case CK_SLOT:
        fu.slot = (uint8_t)fmc_clamp((int32_t)fu.slot + d, 0, CN_SLOTS - 1);
        break;
    case CK_ROOT:
        s->root = (uint8_t)(((int32_t)s->root + d % 12 + 12) % 12);
        cn_refresh(fu.slot);
        break;
    case CK_TYPE:
        s->type = (uint8_t)fmc_clamp((int32_t)s->type + d, 0, HM_TYPES - 1);
        cn_refresh(fu.slot);
        break;
    case CK_LEN:
        s->len = FMC_LENS[fmc_clamp(fmc_len_at(s->len) + d, 0, FMC_NLENS - 1)];
        break;
    case CK_SEC:
        fu.sec = (uint8_t)fmc_clamp((int32_t)fu.sec + d, 0, CN_SECTIONS - 1);
        break;
    case CK_START:
        c->start = (int8_t)fmc_clamp(c->start + d, -1, CN_SLOTS - 1);
        break;
    case CK_SLOTS:                       /* (PROGRESSION II: section A's, from slot 1; SECTIONS gone) */
        c->length = (uint8_t)fmc_clamp((int32_t)c->length + d, 1, CN_SLOTS);
        if (fu.sec == 0u)
            c->start = 0;
        break;
    case CK_PLAYS:                       /* ENDLESS, 1 .. 16 */
        fmc_proj.plays = (uint8_t)fmc_clamp((int32_t)fmc_proj.plays + d, 0, 16);
        break;
    case CK_KEY: {                       /* C MAJ, C MIN, Db MAJ .. B MIN: the key the tracks read (no transpose) */
        int32_t at = (int32_t)(fmc_proj.key % 12u) * 2 + fmc_minor();
        at = fmc_clamp(at + d, 0, 23);
        fmc_proj.key = (uint8_t)(at / 2);
        fmc_proj.mode = (uint8_t)(at % 2 ? 5u : 0u);
        break;
    }
    case CK_LIBK:                        /* PROGRESSIONS, BASS, MELODY, DRUMS */
        fu.libk = (uint8_t)fmc_clamp((int32_t)fu.libk + d, 0, 3);
        break;
    case CK_PROG: {                      /* ENTRY: the library's next (left: before), one list, its ends the ends (no
                                          * categories since 2026-12-09: the user's) */
        int32_t n = fmc_lib_n(fu.libk);
        if (n)
            fmc_lib_set(fu.libk, fmc_clamp(fmc_lib_at(fu.libk) + a, 0, n - 1));
        break;
    }
    case CK_LOAD:
        if (d > 0 && fmc_lib_n(fu.libk)) {
            if (fu.libk == 0u)
                fmc_load();
            else if (fu.libk == 3u) {
                fmc_dr_load(fmc_lib_at(3u));
                fu.loaded = plat_ms() | 1u;
            } else
                fmc_pat_load(fu.libk == 1u ? CN_T_BASS : CN_T_MELODY, fmc_lib_at(fu.libk));
        }
        break;
    case CK_BFAMT:
        fmc_bf[0] = (int8_t)fmc_clamp(fmc_bf[0] + a, -100, 100);
        break;
    case CK_BFATK:
    case CK_BFDEC:
    case CK_BFSUS:
        fmc_bf[k - CK_BFAMT] = (int8_t)fmc_clamp(fmc_bf[k - CK_BFAMT] + a, 0, 100);
        break;
    case CK_DVOICE:
        fu.dv = (uint8_t)fmc_clamp((int32_t)fu.dv + d, 0, DR_VOICES - 1);
        break;
    case CK_DTUNE:
        fmc_dr.tune[fu.dv % DR_VOICES] = (int8_t)fmc_clamp(fmc_dr.tune[fu.dv % DR_VOICES] + d, -12, 12);
        break;
    case CK_DDECAY:
        fmc_dr.decay[fu.dv % DR_VOICES] = (uint8_t)fmc_clamp((int32_t)fmc_dr.decay[fu.dv % DR_VOICES] + a, 0, 100);
        break;
    case CK_DLEVEL:
        fmc_dr.level[fu.dv % DR_VOICES] = (uint8_t)fmc_clamp((int32_t)fmc_dr.level[fu.dv % DR_VOICES] + a, 0, 100);
        break;
    case CK_DSNAP:
        fmc_dr.snap[fu.dv % DR_VOICES] = (uint8_t)fmc_clamp((int32_t)fmc_dr.snap[fu.dv % DR_VOICES] + a, 0, 100);
        break;
    case CK_DCHANCE:
        fmc_dr.chance[fu.dv % DR_VOICES] = (uint8_t)fmc_clamp((int32_t)fmc_dr.chance[fu.dv % DR_VOICES] + a, 0, 100);
        break;
    case CK_DACCENT:
        fmc_dr.accent = (uint8_t)fmc_clamp((int32_t)fmc_dr.accent + a, 0, 100);
        break;
    case CK_DTONE:
        fmc_dr.tone = (uint8_t)fmc_clamp((int32_t)fmc_dr.tone + a, 0, 100);
        break;
    case CK_DBUS:
        fmc_dr.bus = (uint8_t)fmc_clamp((int32_t)fmc_dr.bus + a, 0, 100);
        break;
    case CK_DDRIVE:
        fmc_dr.drive = (uint8_t)fmc_clamp((int32_t)fmc_dr.drive + a, 0, 100);
        break;
    case CK_DPAN:
        fmc_dr.pan = (uint8_t)fmc_clamp((int32_t)fmc_dr.pan + a, 0, 100);
        break;
    case CK_DSEND:
        fmc_dr.send = (uint8_t)fmc_clamp((int32_t)fmc_dr.send + a, 0, 100);
        break;
    case CK_DMUTE:                       /* right MUTED, left PLAYS */
        if (d > 0)
            fmc_dr.mute |= (uint8_t)(1u << (fu.dv % DR_VOICES));
        else
            fmc_dr.mute &= (uint8_t)~(1u << (fu.dv % DR_VOICES));
        break;
    case CK_DSWING:
        fmc_dr.swing = (uint8_t)fmc_clamp((int32_t)fmc_dr.swing + d, 50, 75);
        break;
    case CK_DSTEP:
        fu.dstep = (uint8_t)fmc_clamp((int32_t)fu.dstep + d, 0, (int32_t)(fmc_dr.steps ? fmc_dr.steps : 16u) - 1);
        break;
    case CK_DHIT: {                      /* - , HIT, ACCENT */
        uint32_t v = fu.dv % DR_VOICES, b = 1u << fu.dstep;
        int32_t h = !(fmc_dr.gate[v] & b) ? 0 : (fmc_dr.acc[v] & b) ? 2 : 1;
        h = fmc_clamp(h + d, 0, 2);
        fmc_dr.gate[v] = (uint16_t)(h ? fmc_dr.gate[v] | b : fmc_dr.gate[v] & ~b);
        fmc_dr.acc[v] = (uint16_t)(h == 2 ? fmc_dr.acc[v] | b : fmc_dr.acc[v] & ~b);
        break;
    }
    case CK_DSTEPS:
        fmc_dr.steps = (uint8_t)fmc_clamp((int32_t)fmc_dr.steps + d, 1, 16);
        if (fu.dstep >= fmc_dr.steps)
            fu.dstep = (uint8_t)(fmc_dr.steps - 1u);
        break;
    case CK_AMODE:
        fmc_proj.arp.mode = (uint8_t)fmc_clamp((int32_t)fmc_proj.arp.mode + d, 0, CN_ARP_MODES - 1);
        break;
    case CK_AOCTS:
        fmc_proj.arp.octaves = (int8_t)fmc_clamp((int32_t)fmc_proj.arp.octaves + d, -10, 10);
        break;
    case CK_APATT:
        fmc_proj.arp.pattern = (uint8_t)fmc_clamp((int32_t)fmc_proj.arp.pattern + d, 0, CN_ARP_PATTERNS);
        break;
    case CK_ASTEPS:                      /* OFF, 2 .. 16 */
        i = fmc_clamp((int32_t)fmc_proj.arp.steps + d, 0, 16);
        fmc_proj.arp.steps = (uint8_t)(i == 1 ? (d > 0 ? 2 : 0) : i);
        break;
    case CK_ACHANCE:
        fmc_proj.arp.chance = (uint8_t)fmc_clamp((int32_t)fmc_proj.arp.chance + a, 0, 100);
        break;
    case CK_VOIC:
        s->voicing = (int8_t)fmc_clamp((int32_t)s->voicing + d, HM_MIN_VOICING, HM_MAX_VOICING);
        cn_refresh(fu.slot);
        break;
    case CK_COLOUR:
        fmc_proj.colour = (int8_t)fmc_clamp((int32_t)fmc_proj.colour + d, -1, 2);
        fmc_again();
        break;
    case CK_JUMP:
        fmc_proj.jump = (uint8_t)fmc_clamp((int32_t)fmc_proj.jump + a, 0, 100);
        break;
    case CK_TRANS:
        fmc_proj.transpose = (int8_t)fmc_clamp((int32_t)fmc_proj.transpose + d, -24, 24);
        fmc_again();
        break;
    case CK_DEGREE:
        fmc_proj.degree = (uint8_t)fmc_clamp((int32_t)fmc_proj.degree + d, 0, 7);
        fmc_again();
        break;
    default:
        if (k >= CK_SQ0 && k < CK_N)
            fmc_sq_turn(k, d, a);
        else if (k >= CK_TR0 && k < CK_SQ0) {
            cn_track_t *r = &fmc_proj.track[(k - CK_TR0) / 8u];
            switch ((k - CK_TR0) % 8u) {
            case TF_FOLLOW:
                r->follow = (uint8_t)fmc_clamp((int32_t)r->follow + d, 0, CN_FOLLOWS - 1);
                break;
            case TF_OCTAVE:
                r->octave = (int8_t)fmc_clamp((int32_t)r->octave + d, 0, 8);
                break;
            case TF_DENSITY:
                r->density = (int8_t)fmc_clamp((int32_t)r->density + a, -100, 100);
                break;
            case TF_SPREAD:
                r->spread = (uint8_t)fmc_clamp((int32_t)r->spread + d, 0, 8);
                break;
            case TF_CLOCK:
                r->clock = (uint8_t)fmc_clamp((int32_t)r->clock + d, 0, CN_CLOCKS - 1);
                break;
            case TF_FEEL:
                r->feel = (uint8_t)fmc_clamp((int32_t)r->feel + d, 0, 2);
                break;
            case TF_SWING:
                r->swing = (uint8_t)fmc_clamp((int32_t)r->swing + d, 50, 75);
                break;
            case TF_GATE:
                r->gate = (uint8_t)fmc_clamp((int32_t)r->gate + a, 1, CN_GATE_LEGATO);
                break;
            }
        }
        break;
    }
}

/* ------------------------------------------------------------------ the playlist kept --- */
/* OBJ_COND (app.h; backed up with the rest): what the pages edit, kept over a power cycle. Asked through FRASIL's
 * prefs_due (app.c, after an edit), written by prefs_save once nothing sounds (a flash write stops the render a moment),
 * only when it changed. Its record: "FMC1", a version, the key, the mode, the song's length; the 16 slots (root, type,
 * voicing, length lo, hi); the 4 sections (start, slots); the song's 16 entries (section, repeats); LIBRARY's pick, its
 * BARS, the arpeggio's octave, a spare; an FNV-1a of all before it. A record not whole, not this one's, or not
 * summing: the playlist at start (FMC_START). A later version reads what it knows and keeps its own past FMC_V1 */
#define FMC_MAGIC 0x31434D46u            /* "FMC1" */
#define FMC_VERSION 7u                   /* (3, step 3: the arpeggiator's five and each track's eight after the rest;
                                          * 4, step 3b: the bass's and the melody's patterns after those, each its SEQ,
                                          * its STEPS, its 16 steps of three (NOTE; GATE << 7 | LENGTH - 1; VELOCITY).
                                          * Version 2's and 3's read, what they lack at its default; version 1's, kept
                                          * before step 1, refused: the start playlist, FMC_START) */
#define FMC_BODY_V2 (8u + CN_SLOTS * 5u + CN_SECTIONS * 2u + CN_SONG * 2u + 4u)
#define FMC_BODY_V3 (FMC_BODY_V2 + 5u + CN_TRACKS * 8u)
#define FMC_PATT (2u + CN_STEPS * 3u)    /* a pattern's bytes (version 4) */
#define FMC_BODY_V4 (FMC_BODY_V3 + 2u * FMC_PATT)
#define FMC_BODY_V5 (FMC_BODY_V4 + 4u)   /* (5, step 4: HARMONY II's TRANSPOSE, COLOUR, DEGREE, JUMP) */
#define FMC_DRB (3u + DR_VOICES * 9u + 7u)   /* (6, step 6: the drums: STEPS, SWING, LIBRARY's pick; each voice's hits,
                                          * accents (two bytes each), TUNE, DECAY, LEVEL, SNAP, CHANCE; MUTE, ACCENT,
                                          * LEVEL, TONE; 7, after step 6: DRUM BUS's DRIVE, PAN, DELAY SEND. A version
                                          * 6 record refused: "forget about old presets", the user's) */
#define FMC_BODY (FMC_BODY_V5 + 4u + FMC_DRB)   /* (6: BASS FILTER's four, then the drums) */
#define FMC_BYTES (FMC_BODY + 4u)
static uint32_t fmc_saved;               /* the sum of the record as the flash has it (0: none yet) */
static uint8_t fmc_tempo;                /* TEMPO as the record has it, + 1 (0: none) */

static uint32_t fmc_fnv(const uint8_t *b, uint32_t n)
{
    uint32_t h = 2166136261u, i;
    for (i = 0; i < n; i++)
        h = (h ^ b[i]) * 16777619u;
    return h | 1u;                       /* (never 0: fmc_saved's none) */
}
static void fmc_put32(uint8_t *b, uint32_t v)
{
    b[0] = (uint8_t)v;
    b[1] = (uint8_t)(v >> 8);
    b[2] = (uint8_t)(v >> 16);
    b[3] = (uint8_t)(v >> 24);
}
static uint32_t fmc_get32(const uint8_t *b) { return b[0] | (uint32_t)b[1] << 8 | (uint32_t)b[2] << 16 | (uint32_t)b[3] << 24; }

static uint32_t fmc_record(uint8_t *b)   /* the playlist into its record (FMC_BYTES) -> its sum */
{
    uint32_t i, o = 8u;
    fmc_put32(b, FMC_MAGIC);
    b[4] = FMC_VERSION;
    b[5] = fmc_proj.key;
    b[6] = fmc_proj.mode;
    b[7] = fmc_proj.song_len;
    for (i = 0; i < CN_SLOTS; i++, o += 5u) {
        b[o] = fmc_proj.slot[i].root;
        b[o + 1u] = fmc_proj.slot[i].type;
        b[o + 2u] = (uint8_t)fmc_proj.slot[i].voicing;
        b[o + 3u] = (uint8_t)fmc_proj.slot[i].len;
        b[o + 4u] = (uint8_t)(fmc_proj.slot[i].len >> 8);
    }
    for (i = 0; i < CN_SECTIONS; i++, o += 2u) {
        b[o] = (uint8_t)fmc_proj.section[i].start;
        b[o + 1u] = fmc_proj.section[i].length;
    }
    for (i = 0; i < CN_SONG; i++, o += 2u) {
        b[o] = fmc_proj.song[i].section;
        b[o + 1u] = fmc_proj.song[i].repeats;
    }
    b[o] = fu.lib;
    b[o + 1u] = fmc_proj.plays;          /* PLAYS (step 2; version 1's LIBRARY BARS before, 0 since PROGS.LIB: ENDLESS) */
    b[o + 2u] = (uint8_t)fmc_proj.arp_octave;
    b[o + 3u] = (uint8_t)(st.v[P_TEMPO] + 1u);   /* TEMPO (FRASIL's, the grid's), + 1: 0 none (an earlier record) */
    o += 4u;
    b[o++] = fmc_proj.arp.mode;          /* (version 3) */
    b[o++] = (uint8_t)fmc_proj.arp.octaves;
    b[o++] = fmc_proj.arp.pattern;
    b[o++] = fmc_proj.arp.steps;
    b[o++] = fmc_proj.arp.chance;
    for (i = 0; i < CN_TRACKS; i++) {
        const cn_track_t *r = &fmc_proj.track[i];
        b[o++] = r->follow;
        b[o++] = (uint8_t)r->octave;
        b[o++] = (uint8_t)r->density;
        b[o++] = r->spread;
        b[o++] = r->clock;
        b[o++] = r->feel;
        b[o++] = r->swing;
        b[o++] = r->gate;
    }
    for (i = CN_T_BASS; i <= CN_T_MELODY; i++) {   /* (version 4) */
        const cn_track_t *r = &fmc_proj.track[i];
        uint32_t j;
        b[o++] = r->mute;
        b[o++] = r->steps;
        for (j = 0; j < CN_STEPS; j++) {
            const cn_step_t *p = &r->step[j];
            b[o++] = (uint8_t)p->value;
            b[o++] = (uint8_t)((p->gate ? 0x80u : 0u) | ((p->len ? p->len - 1u : 0u) & 15u));
            b[o++] = p->vel;
        }
    }
    b[o++] = (uint8_t)fmc_proj.transpose;   /* (version 5) */
    b[o++] = (uint8_t)fmc_proj.colour;
    b[o++] = fmc_proj.degree;
    b[o++] = fmc_proj.jump;
    for (i = 0; i < 4u; i++)             /* (version 6) */
        b[o++] = (uint8_t)fmc_bf[i];
    b[o++] = fmc_dr.steps;
    b[o++] = fmc_dr.swing;
    b[o++] = fu.pat[2];
    for (i = 0; i < DR_VOICES; i++) {
        b[o++] = (uint8_t)fmc_dr.gate[i];
        b[o++] = (uint8_t)(fmc_dr.gate[i] >> 8);
        b[o++] = (uint8_t)fmc_dr.acc[i];
        b[o++] = (uint8_t)(fmc_dr.acc[i] >> 8);
        b[o++] = (uint8_t)fmc_dr.tune[i];
        b[o++] = fmc_dr.decay[i];
        b[o++] = fmc_dr.level[i];
        b[o++] = fmc_dr.snap[i];
        b[o++] = fmc_dr.chance[i];
    }
    b[o++] = fmc_dr.mute;
    b[o++] = fmc_dr.accent;
    b[o++] = fmc_dr.bus;
    b[o++] = fmc_dr.tone;
    b[o++] = fmc_dr.drive;
    b[o++] = fmc_dr.pan;
    b[o++] = fmc_dr.send;
    fmc_put32(b + FMC_BODY, fmc_fnv(b, FMC_BODY));
    return fmc_get32(b + FMC_BODY);
}

static int fmc_changed(void)             /* the playlist not as the flash has it */
{
    uint8_t b[FMC_BYTES];
    return fmc_record(b) != fmc_saved;
}

static void fmc_save(void)               /* (app.c prefs_save: nothing sounds) */
{
    uint8_t b[FMC_BYTES];
    uint32_t h = fmc_record(b);
    if (h != fmc_saved && plat_store_save(OBJ_COND, b, FMC_BYTES) == 0)
        fmc_saved = h;
}

/* a record (b, n bytes) into the playlist: its body's length (FMC_BODY: this version's), or 0 not one (nothing changed) */
static uint32_t fmc_parse(const uint8_t *b, int n)
{
    uint32_t i, o = 8u, body;
    if (n == (int)FMC_BYTES)             /* (version 6's; 5's .. 2's shorter: what they lack at its default) */
        body = FMC_BODY;
    else if (n == (int)(FMC_BODY_V5 + 4u))
        body = FMC_BODY_V5;
    else if (n == (int)(FMC_BODY_V4 + 4u))
        body = FMC_BODY_V4;
    else if (n == (int)(FMC_BODY_V3 + 4u))
        body = FMC_BODY_V3;
    else if (n == (int)(FMC_BODY_V2 + 4u))
        body = FMC_BODY_V2;
    else
        return 0;
    if (fmc_get32(b) != FMC_MAGIC ||
        b[4] != (body == FMC_BODY ? 7u : body == FMC_BODY_V5 ? 5u : body == FMC_BODY_V4 ? 4u : body == FMC_BODY_V3 ? 3u : 2u) || fmc_get32(b + body) != fmc_fnv(b, body))
        return 0;
    fmc_proj.key = (uint8_t)(b[5] % 12u);
    fmc_proj.mode = (uint8_t)(b[6] % HM_MODES);
    fmc_proj.song_len = (uint8_t)(b[7] <= CN_SONG ? b[7] : 0u);
    for (i = 0; i < CN_SLOTS; i++, o += 5u) {
        fmc_proj.slot[i].root = (uint8_t)(b[o] % 12u);
        fmc_proj.slot[i].type = (uint8_t)(b[o + 1u] < HM_TYPES ? b[o + 1u] : 0u);
        fmc_proj.slot[i].voicing = (int8_t)fmc_clamp((int8_t)b[o + 2u], HM_MIN_VOICING, HM_MAX_VOICING);
        fmc_proj.slot[i].len = (uint16_t)fmc_clamp(b[o + 3u] | b[o + 4u] << 8, 0, CN_MAX_LEN);
    }
    for (i = 0; i < CN_SECTIONS; i++, o += 2u) {
        fmc_proj.section[i].start = (int8_t)fmc_clamp((int8_t)b[o], -1, CN_SLOTS - 1);
        fmc_proj.section[i].length = (uint8_t)fmc_clamp(b[o + 1u], 1, CN_SLOTS);
    }
    for (i = 0; i < CN_SONG; i++, o += 2u) {
        fmc_proj.song[i].section = (uint8_t)(b[o] % CN_SECTIONS);
        fmc_proj.song[i].repeats = (uint8_t)fmc_clamp(b[o + 1u], 0, 16);
    }
    fu.lib = (uint8_t)(b[o] < PROGS_N ? b[o] : 0u);
    fmc_proj.plays = (uint8_t)(b[o + 1u] <= 16u ? b[o + 1u] : 0u);
    fmc_proj.arp_octave = (int8_t)fmc_clamp((int8_t)b[o + 2u], 1, 7);
    fmc_tempo = b[o + 3u];               /* (taken after FRASIL's state: fmc_tempo_take) */
    o += 4u;
    if (body != FMC_BODY_V2) {
        fmc_proj.arp.mode = (uint8_t)(b[o] % CN_ARP_MODES);
        fmc_proj.arp.octaves = (int8_t)fmc_clamp((int8_t)b[o + 1u], -10, 10);
        fmc_proj.arp.pattern = (uint8_t)fmc_clamp(b[o + 2u], 0, CN_ARP_PATTERNS);
        fmc_proj.arp.steps = (uint8_t)(b[o + 3u] <= 16u && b[o + 3u] != 1u ? b[o + 3u] : 0u);
        fmc_proj.arp.chance = (uint8_t)fmc_clamp(b[o + 4u], 0, 100);
        o += 5u;
        for (i = 0; i < CN_TRACKS; i++, o += 8u) {
            cn_track_t *r = &fmc_proj.track[i];
            r->follow = (uint8_t)(b[o] % CN_FOLLOWS);
            r->octave = (int8_t)fmc_clamp((int8_t)b[o + 1u], 0, 8);
            r->density = (int8_t)fmc_clamp((int8_t)b[o + 2u], -100, 100);
            r->spread = (uint8_t)fmc_clamp(b[o + 3u], 0, 8);
            r->clock = (uint8_t)(b[o + 4u] % CN_CLOCKS);
            r->feel = (uint8_t)(b[o + 5u] % 3u);
            r->swing = (uint8_t)fmc_clamp(b[o + 6u], 50, 75);
            r->gate = (uint8_t)fmc_clamp(b[o + 7u], 1, CN_GATE_LEGATO);
        }
    }
    if (body != FMC_BODY_V2 && body != FMC_BODY_V3)
        for (i = CN_T_BASS; i <= CN_T_MELODY; i++) {
            cn_track_t *r = &fmc_proj.track[i];
            uint32_t j;
            r->mute = b[o] != 0u;
            r->steps = (uint8_t)fmc_clamp(b[o + 1u], 1, CN_STEPS);
            o += 2u;
            for (j = 0; j < CN_STEPS; j++, o += 3u) {
                cn_step_t *p = &r->step[j];
                p->value = (int8_t)fmc_clamp((int8_t)b[o], FMC_VMIN, FMC_VMAX);
                p->gate = (uint8_t)(b[o + 1u] >> 7);
                p->len = (uint8_t)((b[o + 1u] & 15u) + 1u);
                p->vel = (uint8_t)(b[o + 2u] & 127u);   /* (0: a rest never played, 100 when it is) */
            }
        }
    if (body == FMC_BODY || body == FMC_BODY_V5) {
        fmc_proj.transpose = (int8_t)fmc_clamp((int8_t)b[o], -24, 24);
        fmc_proj.colour = (int8_t)fmc_clamp((int8_t)b[o + 1u], -1, 2);
        fmc_proj.degree = (uint8_t)fmc_clamp(b[o + 2u], 0, 7);
        fmc_proj.jump = (uint8_t)fmc_clamp(b[o + 3u], 0, 100);
        o += 4u;
    }
    fmc_bf_default();                    /* (an earlier version's: no BASS FILTER, the drums at start) */
    fmc_dr_default();
    if (body == FMC_BODY) {
        for (i = 0; i < 4u; i++)
            fmc_bf[i] = (int8_t)fmc_clamp((int8_t)b[o + i], i ? 0 : -100, 100);
        o += 4u;
        fmc_dr.steps = (uint8_t)fmc_clamp(b[o], 1, 16);
        fmc_dr.swing = (uint8_t)fmc_clamp(b[o + 1u], 50, 75);
        fu.pat[2] = (uint8_t)(b[o + 2u] < DRUM_LIB_N ? b[o + 2u] : 0u);
        o += 3u;
        for (i = 0; i < DR_VOICES; i++, o += 9u) {
            fmc_dr.gate[i] = (uint16_t)(b[o] | b[o + 1u] << 8);
            fmc_dr.acc[i] = (uint16_t)(b[o + 2u] | b[o + 3u] << 8);
            fmc_dr.tune[i] = (int8_t)fmc_clamp((int8_t)b[o + 4u], -12, 12);
            fmc_dr.decay[i] = (uint8_t)fmc_clamp(b[o + 5u], 0, 100);
            fmc_dr.level[i] = (uint8_t)fmc_clamp(b[o + 6u], 0, 100);
            fmc_dr.snap[i] = (uint8_t)fmc_clamp(b[o + 7u], 0, 100);
            fmc_dr.chance[i] = (uint8_t)fmc_clamp(b[o + 8u], 0, 100);
        }
        fmc_dr.mute = b[o];
        fmc_dr.accent = (uint8_t)fmc_clamp(b[o + 1u], 0, 100);
        fmc_dr.bus = (uint8_t)fmc_clamp(b[o + 2u], 0, 100);
        fmc_dr.tone = (uint8_t)fmc_clamp(b[o + 3u], 0, 100);
        fmc_dr.drive = (uint8_t)fmc_clamp(b[o + 4u], 0, 100);
        fmc_dr.pan = (uint8_t)fmc_clamp(b[o + 5u], 0, 100);
        fmc_dr.send = (uint8_t)fmc_clamp(b[o + 6u], 0, 100);
    }
    fmc_dr_apply();
    return body;
}

static int fmc_restore(void)             /* the playlist the flash keeps (fmc_init, a backup restored): 1, or 0 none */
{
    uint8_t b[FMC_BYTES];
    int n = plat_store_size(OBJ_COND);
    uint32_t body;
    if (n <= 0 || n > (int)FMC_BYTES || plat_store_load(OBJ_COND, b, (uint32_t)n) != n || !(body = fmc_parse(b, n)))
        return 0;
    fmc_saved = body == FMC_BODY ? fmc_fnv(b, FMC_BODY) : 0u;   /* (an earlier version's record: written again as 5) */
    return 1;
}

/* step 5, SAVE: each scene keeps the whole piece with its sound, the playlist's record (as OBJ_COND's) beside FRASIL's.
 * Eight scenes an object (OBJ_CSCN0: 1 .. 8, OBJ_CSCN1: 9 .. 16): "FMS1", then eight records, one all 0 a scene without
 * (a factory scene, one stored before step 5: LOAD leaves the playlist as it is). Made in the caller's buffer (app.c
 * raw: the scenes' records are written before) */
static void fmc_tempo_take(void);
#define FMC_SC_MAGIC 0x31534D46u         /* "FMS1" */
#define FMC_SC_PER 8u
#define FMC_SC_REC 384u                  /* a scene's room (FMC_BYTES and some to spare: a later version's in place) */
#define FMC_SC_REC5 (FMC_BODY_V5 + 4u)   /* (step 5's objects: version 5's records, one after another) */
#define FMC_SC_BYTES (4u + FMC_SC_PER * FMC_SC_REC)
_Static_assert(FMC_BYTES <= FMC_SC_REC, "a scene's record has room");
_Static_assert(FMC_SC_BYTES <= PLAT_STORE_MAX && NSCENES <= 2u * FMC_SC_PER, "two objects hold the scenes' playlists");

static int fmc_scene_save(uint32_t s, uint8_t *b)   /* the playlist into scene s's (b: FMC_SC_BYTES at least): 0 written */
{
    uint32_t obj = s / FMC_SC_PER ? OBJ_CSCN1 : OBJ_CSCN0;
    if (s >= NSCENES)
        return -1;
    int n = plat_store_load(obj, b, FMC_SC_BYTES);
    uint32_t i;
    if (n == (int)(4u + FMC_SC_PER * FMC_SC_REC5) && fmc_get32(b) == FMC_SC_MAGIC)   /* (step 5's: spread out) */
        for (i = FMC_SC_PER; i-- > 0u;) {
            uint32_t j;
            for (j = FMC_SC_REC5; j-- > 0u;)   /* (from the end: the record moves later, over itself; no memmove here) */
                b[4u + i * FMC_SC_REC + j] = b[4u + i * FMC_SC_REC5 + j];
            __builtin_memset(b + 4u + i * FMC_SC_REC + FMC_SC_REC5, 0, FMC_SC_REC - FMC_SC_REC5);
        }
    else if (n != (int)FMC_SC_BYTES || fmc_get32(b) != FMC_SC_MAGIC) {
        __builtin_memset(b, 0, FMC_SC_BYTES);   /* (none yet: every other scene's none) */
        fmc_put32(b, FMC_SC_MAGIC);
    }
    __builtin_memset(b + 4u + (s % FMC_SC_PER) * FMC_SC_REC, 0, FMC_SC_REC);
    fmc_record(b + 4u + (s % FMC_SC_PER) * FMC_SC_REC);
    return plat_store_save(obj, b, FMC_SC_BYTES);
}

static int fmc_scene_load(uint32_t s, uint8_t *b)   /* scene s's playlist, if it has one: 1 taken (the conductor goes on
                                                     * from it: its first slot; its TEMPO over the scene's) */
{
    uint32_t obj = s / FMC_SC_PER ? OBJ_CSCN1 : OBJ_CSCN0;
    int n = s < NSCENES ? plat_store_load(obj, b, FMC_SC_BYTES) : -1, old = n == (int)(4u + FMC_SC_PER * FMC_SC_REC5);
    const uint8_t *e = b + 4u + (s % FMC_SC_PER) * (old ? FMC_SC_REC5 : FMC_SC_REC);
    if ((n != (int)FMC_SC_BYTES && !old) || fmc_get32(b) != FMC_SC_MAGIC || fmc_get32(e) != FMC_MAGIC ||
        !fmc_parse(e, old ? (int)FMC_SC_REC5 : e[4] == 5u ? (int)FMC_SC_REC5 : (int)FMC_BYTES))
        return 0;
    fu.slot = 0;
    fu.sec = 0;
    fu.loaded = plat_ms() | 1u;
    fmc_tempo_take();
    if (cn_current())                    /* (playing: the new chord in its place at once, as LIBRARY's LOAD) */
        cn_refresh(cn_current()->slot);
    return 1;
}

static void fmc_tempo_take(void)         /* the playlist's TEMPO, over FRASIL's state's (app.c: after state_load) */
{
    if (fmc_tempo && (uint32_t)fmc_tempo - 1u <= PD[P_TEMPO].max && st.v[P_TEMPO] != (uint32_t)fmc_tempo - 1u)
        param_set(P_TEMPO, (uint32_t)fmc_tempo - 1u);
    fmc_tempo = 0;
}

static uint32_t fmc_clocks(void) { return grid.wraps * 9600u + (uint32_t)grid.tick; }

static int32_t fmc_glide(const cn_chord_t *c)   /* the pad's glide: 1 s, never more than half the chord */
{
    float half = (float)fmc_proj.slot[c->slot].len * 6.0f * grid_ms_tick(eng_ms()) * 0.5f;
    return (int32_t)(half < 1000.0f ? half : 1000.0f);
}

static void fmc_chord(void *u, const cn_chord_t *c)
{
    int k;
    (void)u;
    fmc_nchords++;
    frs_chord_go_notes(c->notes, c->n, fmc_glide(c));
    (void)k;                             /* (step 3: GLINT's notes the conductor's arpeggiator's, fmc_note T1; FRASIL's
                                          * arpeggiator no longer latched the chord) */
}

static void fmc_note(void *u, int track, int note, int vel, int on)
{
    (void)u;
    (void)vel;
    if (track == CN_T_ARP) {             /* the arpeggiator's (step 3): GLINT */
        if (on) {
            fmc_narp++;
            fmc_arplast = note;
            gl_on(note, (float)vel * (1.0f / 127.0f));
        } else
            gl_off(note);
    } else if (track == CN_T_BASS) {
        /* (the bass voice puts BASS II's OCTAVE on every note, -2 .. +2: the pattern's pitch moved so; it was taken
         * off here till 2026-12-09, the knob then moving a held note alone, the next back where it was: the user's) */
        if (on) {
            fmc_nbass++;
            bass_play(note, (uint32_t)vel);
        }
        else if (bass_note == note)
            bass_stop();
    } else if (track == CN_T_MELODY) {
        fmc_nmel += on != 0;
        fmc_t3_note(note, vel, on);
    }
}

/* ---------------------------------------------------------------- the keys, live REC (after step 6) --- */
/* REC (not on HARMONY's pages) arms the keys to play into the selected track as the conductor plays: OVERDUB (REC),
 * REPLACE (OCT- held, REC: each step cleared just before the playhead reaches it, what is played kept). BASS and
 * MELODY: a key's note into the pattern's nearest step (C4 the track's OCTAVE, read back through its FOLLOW: the
 * value that sounds nearest), its VELOCITY, its LENGTH as held; heard at once as the pattern will play it. DRUMS: a
 * hit into the grid (a hard one, ACCENT). ARP: the arpeggio moved in the key (cn_arp_target), live, nothing kept.
 * Outside REC (or with DRONE) a key transposes the playlist (fmc_pad); DRUMS' keys play the drums */
static uint8_t fmc_lrec;                 /* 0 off, 1 OVERDUB, 2 REPLACE */
#define FMC_LREC() (fmc_lrec != 0)
static struct {
    int8_t ti, step, note;               /* the track (-1 none), the step written, the note sounding */
    int32_t t0;                          /* its clock at the down */
} fmc_rk[32];
static uint16_t fmc_rwrit[3];            /* REPLACE: the steps played into this pass (BASS, MELODY, DRUMS) */
static int8_t fmc_rnext[3] = {-1, -1, -1};   /* REPLACE: the step cleared last, ahead of the playhead */
static uint8_t fmc_rui;                  /* the track REC plays into (app.c sets it: 2 BASS, 3 MELODY, 4 DRUMS) */

static int fmc_rec_value(const cn_track_t *t, const cn_chord_t *c, int target)   /* the step value nearest target */
{
    int v, best = 0, bd = 999;
    for (v = FMC_VMIN; v <= FMC_VMAX; v++) {
        int d = cn_resolve(t, c, v) - target;
        d = d < 0 ? -d : d;
        if (d < bd || (d == bd && (v < 0 ? -v : v) < (best < 0 ? -best : best))) {
            bd = d;
            best = v;
        }
    }
    return best;
}

static void fmc_rec_set(int mode)        /* REC tapped (mode 1), OCT- held (2): on in that mode, off if it was on */
{
    fmc_lrec = (uint8_t)(fmc_lrec ? 0 : mode);
    fmc_rwrit[0] = fmc_rwrit[1] = fmc_rwrit[2] = 0;
    fmc_rnext[0] = fmc_rnext[1] = fmc_rnext[2] = -1;
    if (!fmc_lrec)
        cn_arp_target(-1);               /* (the arpeggio back as written) */
    app_say(fmc_lrec ? "RECORD ON" : "RECORD OFF", fmc_lrec == 2u ? "REPLACE" : fmc_lrec ? "OVERDUB" : "");
}

static int32_t fmc_rnow(void) { return (int32_t)(fmc_clocks() - fmc_g0); }

/* a key on BASS (ti CN_T_BASS) or MELODY: heard, and into the pattern if the conductor plays; 1 taken */
static int fmc_rec_key(int ti, uint32_t k, int note, int vel, int down)
{
    cn_track_t *t = &fmc_proj.track[ti];
    const cn_chord_t *c = cn_current();
    if (k >= 32u)
        return 0;
    if (!down) {
        if (fmc_rk[k].ti != ti)
            return 0;
        if (fmc_rk[k].step >= 0 && cn_playing()) {   /* its LENGTH: as held, in the track's steps */
            int div = cn_track_div(t), n = (int)((fmc_rnow() - fmc_rk[k].t0 + div / 2) / div);
            t->step[fmc_rk[k].step].len = (uint8_t)fmc_clamp(n, 1, CN_STEPS);
        }
        if (ti == CN_T_BASS) {
            if (bass_note == fmc_rk[k].note)
                bass_stop();
        } else
            fmc_t3_note(fmc_rk[k].note, 0, 0);
        fmc_rk[k].ti = -1;
        return 1;
    }
    {
        int target = note - 60 + 12 * (t->octave + 1), v = 0, heard = target, s = -1;
        if (c) {
            v = fmc_rec_value(t, c, target);
            heard = cn_resolve(t, c, v);
        }
        heard = heard < 0 ? 0 : heard > 127 ? 127 : heard;
        if (c && t->steps && (s = cn_track_near(ti, 0)) >= 0) {
            cn_step_t *p = &t->step[s];
            p->gate = 1;
            p->value = (int8_t)v;
            p->len = 1;
            p->vel = (uint8_t)(vel < 1 ? 1 : vel > 127 ? 127 : vel);
            fmc_rwrit[ti - 1] |= (uint16_t)(1u << s);
        }
        fmc_rk[k].ti = (int8_t)ti;
        fmc_rk[k].step = (int8_t)s;
        fmc_rk[k].note = (int8_t)heard;
        fmc_rk[k].t0 = fmc_rnow();
        if (ti == CN_T_BASS)
            bass_play(heard, (uint32_t)(vel < 1 ? 1 : vel));
        else
            fmc_t3_note(heard, vel, 1);
    }
    return 1;
}

static void fmc_rec_drum(uint32_t v, int vel)   /* DRUMS: a hit into the grid's nearest step (playing) */
{
    uint32_t n = fmc_dr.steps ? fmc_dr.steps : 16u, s;
    if (!cn_playing() || v >= DR_VOICES)
        return;
    s = (uint32_t)((fmc_rnow() + CN_CPS / 2) / CN_CPS) % n;
    fmc_dr.gate[v] |= (uint16_t)(1u << s);
    if (vel >= 100)
        fmc_dr.acc[v] |= (uint16_t)(1u << s);
    else
        fmc_dr.acc[v] &= (uint16_t)~(1u << s);
    fmc_rwrit[2] |= (uint16_t)(1u << s);
}

static void fmc_rec_tick(int ui)         /* REPLACE: the step ahead of the selected track's playhead cleared (what was
                                          * played into it this pass kept); ui: 2 BASS, 3 MELODY, 4 DRUMS, else none */
{
    int w = ui - 2, cur, nx, n;
    if (fmc_lrec != 2u || !cn_playing() || w < 0 || w > 2)
        return;
    if (w < 2) {
        const cn_track_t *t = &fmc_proj.track[w + 1];
        if (!t->steps || (cur = cn_track_pos(w + 1)) < 0)
            return;
        n = t->steps;
    } else {
        if (fu.dpos < 0)
            return;
        cur = fu.dpos;
        n = fmc_dr.steps ? fmc_dr.steps : 16;
    }
    nx = (cur + 1) % n;
    if (nx == fmc_rnext[w])
        return;
    fmc_rnext[w] = (int8_t)nx;
    if (fmc_rwrit[w] >> nx & 1u) {       /* (played into this pass: kept, cleared on the next) */
        fmc_rwrit[w] &= (uint16_t)~(1u << nx);
        return;
    }
    if (w < 2)
        fmc_proj.track[w + 1].step[nx].gate = 0;
    else {
        uint32_t v;
        for (v = 0; v < DR_VOICES; v++) {
            fmc_dr.gate[v] &= (uint16_t)~(1u << nx);
            fmc_dr.acc[v] &= (uint16_t)~(1u << nx);
        }
    }
}

static void fmc_init(void)               /* (app_init, after the engine's) */
{
    cn_out_t out = {fmc_chord, fmc_note, 0, 0};
    __builtin_memset(&fu, 0, sizeof fu); /* (as at power-on: the simulator's reboot keeps RAM) */
    {
        uint32_t k;
        for (k = 0; k < 32u; k++)
            fmc_rk[k].ti = -1;
        fmc_lrec = 0;
    }
    fmc_saved = 0;
    fmc_tempo = 0;
    cm_init();
    cm_follow = FRS_CM_DRONE;            /* FRASIL moves the drones alone: the conductor plays the rest */
    frs_kb_glint = "ARP";                /* (step 3: GLINT's track the arpeggiator's) */
    cn_project_default(&fmc_proj);
    fu.lib = (uint8_t)fmc_start_lib();   /* CONDUCTOR's at start: LIBRARY's Soul Ballad, as LOAD brings it, its tempo
                                          * over FRASIL's state's (fmc_tempo_take) */
    fmc_fill(&PROGS[fu.lib]);
    fmc_tempo = (uint8_t)(fmc_clamp((int32_t)PROGS[fu.lib].bpm - 30, 0, (int32_t)PD[P_TEMPO].max) + 1);
    fmc_bf_default();
    fmc_dr_default();
    fmc_restore();                       /* (the one kept, if the flash has one) */
    fmc_dr_apply();
    fu.dpos = -1;
    cn_init(&fmc_proj, &out, plat_ms() | 1u);
}

static void fmc_halt(const char *how);

static void fmc_tick(void)               /* (eng_steps: after the grid moves, before GLINT and the bass step) */
{
    uint32_t t;
    frs_kb_glint = fmc_armed ? "ARP" : 0;   /* (GLINT's track: the arpeggiator's in CONDUCTOR) */
    if (fmc_armed) {                     /* THE KEYS' HARMONY off (a scene may bring it on): the chords the playlist's */
        static const uint16_t OFF[] = {P_DQ_ON, P_SWELL, P_GX_SPARK, P_GX_BLUR, P_GX_SINK};   /* and what step 1 took
                                          * away (the drone's sequence, GENERATIVE FX), held off the same way */
        for (t = 0; t < 3u; t++)
            if (st.v[P_KY_DR_HARM + 4u * t])
                param_set(P_KY_DR_HARM + 4u * t, 0);
        for (t = 0; t < sizeof OFF / sizeof OFF[0]; t++)
            if (st.v[OFF[t]])
                param_set(OFF[t], 0);
        if (cn_playing() && st.v[P_SQ_TYPE])   /* (GLINT the conductor's arpeggiator's while it plays: FRASIL's off) */
            param_set(P_SQ_TYPE, 0);
    }
    cm_tick();
    fmc_dr_apply();
    if (fmc_drsel && !fmc_armed)
        fmc_drsel = 0;
    if (cn_playing()) {
        int32_t now = (int32_t)(fmc_clocks() - fmc_g0);
        fmc_rec_tick(fmc_rui);           /* (REC's REPLACE: the step ahead cleared) */
        if (now - fmc_dr_due(fmc_dn) > 4 * CN_CPS)   /* (far behind, a jump: on from here, not all at once) */
            fmc_dn = (uint32_t)(now / CN_CPS);
        while (fmc_armed && fmc_dr_due(fmc_dn) <= now)   /* (step 6: the drums' steps, on the conductor's clock) */
            fmc_dr_step(fmc_dn++);
        cn_tick_clock((int32_t)(fmc_clocks() - fmc_g0));
        if (cn_ended())                  /* PLAYS done: the last chord let go at the end of its pass */
            fmc_halt("ENDED");
    }
}

static void fmc_halt(const char *how)    /* the conductor stopped: its sound let go */
{
    cn_stop();
    fu.dpos = -1;
    eng_clear(1u);
    frs_chord_home();
    bass_stop();
    fmc_t3_all_off();
    app_say("CONDUCTOR", how);
}

static int fmc_play(void)                /* PLAY tapped off the SCENES page (app.c play_tap): started or stopped */
{
    if (cn_playing()) {
        fmc_halt("STOPPED");
        return 1;
    }
    param_set(P_SQ_TYPE, 0);             /* GLINT on its keys: the conductor's arpeggiator plays it (step 3) */
    grid_top(1);                         /* the grid's beat and bar begin here: the conductor's first 1/16 */
    fmc_g0 = fmc_clocks();
    fmc_dn = 0;
    cn_start(eng_ms());
    cn_tick_to(0);
    app_say("CONDUCTOR", "PLAYING");
    return 1;
}

#ifdef PLAT_HOST
/* the simulator's checks (app_expect):
 *   fmcplay   1 playing         fmcslot  the chord's slot        fmcsec  its section (0 A .. 3 D)
 *   fmcchords chords played since last asked    fmcmel  melody notes struck since last asked
 *   fmcpad    1 when the drones hold the chord's pitch classes, glided all the way
 *   fmct3on / fmct3off  T3's MIDI note ons / offs sent since last asked; fmct3held  its notes held out now
 *   (GLINT: the app's own arpplay, arpsound) */
static int page_hidden(uint32_t p);      /* (app.c) */
static int fmc_expect(const char *what, int *got)
{
    const cn_chord_t *c = cn_current();
    if (!strcmp(what, "fmcplay"))
        *got = cn_playing();
    else if (!strcmp(what, "fmcslot"))
        *got = c ? c->slot : -1;
    else if (!strcmp(what, "fmcsec"))
        *got = c ? cn_S.section : -1;
    else if (!strcmp(what, "fmcchords")) {
        static uint32_t was;
        *got = (int)(fmc_nchords - was);
        was = fmc_nchords;
    } else if (!strcmp(what, "fmcmel")) {
        static uint32_t was;
        *got = (int)(fmc_nmel - was);
        was = fmc_nmel;
    } else if (!strcmp(what, "fmcpad")) {
        uint16_t want = 0, have = 0;
        int k;
        for (k = 0; c && k < c->n; k++)
            want |= (uint16_t)(1u << (c->notes[k] % 12));
        for (k = 0; k < cm.n; k++)
            have |= (uint16_t)(1u << (cm.chord[k] % 12));
        *got = c && cm.hold && want == have && (cm.g_done >= cm.g_n || !cm.g_dur || eng_ms() - cm.g_t0 >= cm.g_dur);
    } else if (!strcmp(what, "fmct3on")) {
        static uint32_t was;
        *got = (int)(fmc_t3_on - was);
        was = fmc_t3_on;
    } else if (!strcmp(what, "fmct3off")) {
        static uint32_t was;
        *got = (int)(fmc_t3_off - was);
        was = fmc_t3_off;
    } else if (!strcmp(what, "fmct3held")) {
        int n;
        *got = 0;
        for (n = 0; n < 128; n++)
            *got += (int)(fmc_t3_held[n >> 5] >> (n & 31) & 1u);
    } else if (!strcmp(what, "fmcedit"))     /* the CONDUCTOR pages: the slot edited (0 ..), its root, type, length */
        *got = fu.slot;
    else if (!strcmp(what, "fmcroot"))
        *got = fmc_proj.slot[fu.slot].root;
    else if (!strcmp(what, "fmctype"))
        *got = fmc_proj.slot[fu.slot].type;
    else if (!strcmp(what, "fmclen"))
        *got = fmc_proj.slot[fu.slot].len;
    else if (!strcmp(what, "fmcused")) {     /* slots with a length */
        int i;
        *got = 0;
        for (i = 0; i < CN_SLOTS; i++)
            *got += fmc_slot_on((uint32_t)i);
    } else if (!strcmp(what, "fmcsecstart"))  /* the section edited: its first slot (AUTO's worked out), its slots */
        *got = fmc_sec_start(fu.sec);
    else if (!strcmp(what, "fmcseclen"))
        *got = fmc_proj.section[fu.sec].length;
    else if (!strcmp(what, "fmclib"))        /* LIBRARY's progression; the playlist's key (pitch class) */
        *got = fu.lib;
    else if (!strcmp(what, "fmclibk"))       /* (step 5) LIBRARY's library: 0 progressions .. 3 drums; BASS's, MELODY's pick */
        *got = fu.libk;
    else if (!strcmp(what, "fmcdhits"))      /* (step 6) drum hits rendered since power-on; drum voice, its step */
        *got = (int)drums_hits();
    else if (!strcmp(what, "fmcdsel"))
        *got = fmc_drsel;
    else if (!strcmp(what, "fmcdgates")) {   /* the voice edited's hits in its STEPS */
        uint32_t i, n = 0;
        for (i = 0; i < fmc_dr.steps; i++)
            n += fmc_dr.gate[fu.dv % DR_VOICES] >> i & 1u;
        *got = (int)n;
    } else if (!strcmp(what, "fmcdpat"))
        *got = fu.pat[2];
    else if (!strcmp(what, "fmcbfamt"))
        *got = fmc_bf[0];
    else if (!strcmp(what, "fmcdbus"))
        *got = fmc_dr.bus;
    else if (!strcmp(what, "fmclrec"))       /* live REC: 0 off, 1 OVERDUB, 2 REPLACE */
        *got = fmc_lrec;
    else if (!strcmp(what, "fmcashift"))     /* REC on ARP: the arpeggio's move, scale steps */
        *got = cn_arp_shift();
    else if (!strcmp(what, "fmcdtone"))
        *got = fmc_dr.tone;
    else if (!strcmp(what, "fmcddrive"))
        *got = fmc_dr.drive;
    else if (!strcmp(what, "fmcdpan"))
        *got = fmc_dr.pan;
    else if (!strcmp(what, "fmcdsend"))
        *got = fmc_dr.send;
    else if (!strcmp(what, "fmcdmeter"))     /* the drums' meter x 1000 (MIXER's K4) */
        *got = (int)(frasil_drums_meter() * 1000.0f);
    else if (!strcmp(what, "fmcbpat"))
        *got = fu.pat[0];
    else if (!strcmp(what, "fmcmpat"))
        *got = fu.pat[1];
    else if (!strcmp(what, "fmckey"))
        *got = fmc_proj.key;
    else if (!strcmp(what, "fmctempo"))      /* TEMPO, BPM */
        *got = (int)st.v[P_TEMPO] + 30;
    else if (!strcmp(what, "fmcharm"))       /* THE KEYS' HARMONY on, the tracks that have it (the conductor's: none) */
        *got = (st.v[P_KY_DR_HARM] != 0) + (st.v[P_KY_GL_HARM] != 0) + (st.v[P_KY_BS_HARM] != 0);
    else if (!strcmp(what, "fmcfrasilpages"))   /* FRASIL's chord pages shown: HARMONY, KEYS, TRACKS LINK (none) */
        *got = !page_hidden(PG_HARMONY) + !page_hidden(PG_KEYS) + !page_hidden(PG_LINK);
    else if (!strcmp(what, "fmcplays"))      /* PLAYS (0 ENDLESS); the key as 0 .. 23 (C MAJ, C MIN ..) */
        *got = fmc_proj.plays;
    else if (!strcmp(what, "fmckeyat"))
        *got = (int)(fmc_proj.key % 12u) * 2 + fmc_minor();
    else if (!strcmp(what, "fmcarp")) {      /* the arpeggiator's notes struck since last asked (step 3) */
        static uint32_t was;
        *got = (int)(fmc_narp - was);
        was = fmc_narp;
    } else if (!strcmp(what, "fmcarplast"))  /* its last note; the arpeggiator's MODE; the arp's CLOCK */
        *got = fmc_arplast;
    else if (!strcmp(what, "fmcamode"))
        *got = fmc_proj.arp.mode;
    else if (!strcmp(what, "fmcaclock"))
        *got = fmc_proj.track[CN_T_ARP].clock;
    else if (!strcmp(what, "fmctrans"))      /* HARMONY II (step 4): TRANSPOSE, COLOUR, DEGREE, JUMP; the chord playing's
                                              * root and type; the slot edited, its root and type; step recording */
        *got = fmc_proj.transpose;
    else if (!strcmp(what, "fmccolour"))
        *got = fmc_proj.colour;
    else if (!strcmp(what, "fmcdegree"))
        *got = fmc_proj.degree;
    else if (!strcmp(what, "fmcjump"))
        *got = fmc_proj.jump;
    else if (!strcmp(what, "fmcnowroot"))
        *got = cn_current() ? cn_current()->root : -1;
    else if (!strcmp(what, "fmcnowtype"))
        *got = cn_current() ? cn_current()->type : -1;
    else if (!strcmp(what, "fmcnowslot"))
        *got = cn_current() ? cn_current()->slot : -1;
    else if (!strcmp(what, "fmcedit"))       /* (the slot edited: fmcslot is the one playing) */
        *got = fu.slot;
    else if (!strcmp(what, "fmcslotroot"))
        *got = fmc_proj.slot[fu.slot].root;
    else if (!strcmp(what, "fmcslottype"))
        *got = fmc_proj.slot[fu.slot].type;
    else if (!strcmp(what, "fmcslotsused"))
        *got = fmc_proj.section[0].length;
    else if (!strcmp(what, "fmcrec"))
        *got = fu.rec;
    else if (!strcmp(what, "fmcdirty"))      /* the playlist not yet written (1) */
        *got = fmc_changed();
    else if (!strcmp(what, "fmcbass")) {     /* the bass's notes struck since last asked (step 3b) */
        static uint32_t was;
        *got = (int)(fmc_nbass - was);
        was = fmc_nbass;
    } else if (!strcmp(what, "fmcbgates") || !strcmp(what, "fmcmgates")) {   /* the steps that play, of STEPS */
        const cn_track_t *r = &fmc_proj.track[what[3] == 'b' ? CN_T_BASS : CN_T_MELODY];
        int i;
        *got = 0;
        for (i = 0; i < r->steps; i++)
            *got += r->step[i].gate != 0;
    } else if (!strcmp(what, "fmcbval"))     /* the bass's step edited: its NOTE (-99 a REST), its LENGTH, STEPS, SEQ */
        *got = fmc_proj.track[CN_T_BASS].step[fu.cur[CN_T_BASS]].gate ? fmc_proj.track[CN_T_BASS].step[fu.cur[CN_T_BASS]].value : -99;
    else if (!strcmp(what, "fmcblen"))
        *got = fmc_proj.track[CN_T_BASS].step[fu.cur[CN_T_BASS]].len;
    else if (!strcmp(what, "fmcbsteps"))
        *got = fmc_proj.track[CN_T_BASS].steps;
    else if (!strcmp(what, "fmcbon"))
        *got = !fmc_proj.track[CN_T_BASS].mute;
    else if (!strcmp(what, "fmcbspread"))
        *got = fmc_proj.track[CN_T_BASS].spread;
    else if (!strcmp(what, "fmcoff"))        /* step 1's held off and on: the drone's sequence, GENERATIVE FX (none) */
        *got = (st.v[P_DQ_ON] != 0) + (st.v[P_SWELL] != 0) + (st.v[P_GX_SPARK] != 0) + (st.v[P_GX_BLUR] != 0) +
               (st.v[P_GX_SINK] != 0);
    else if (!strcmp(what, "fmcgone"))       /* step 1's pages shown: CLOUD SEND, GENERATIVE FX, DRONE SEQ, the drones'
                                              * second and third (none) */
        *got = !page_hidden(PG_CSEND) + !page_hidden(PG_GENFX) + !page_hidden(PG_DSEQ) + !page_hidden(PG_CHOEUR2) +
               !page_hidden(PG_CHOEUR3) + !page_hidden(PG_PARTIELS2) + !page_hidden(PG_SOUFFLE2);
    else if (!strcmp(what, "rvdelayms"))     /* the STEREO DELAY's time, ms */
        *got = (int)(rv_delay_s * 1000.0f + 0.5f);
    else
        return 0;
    return 1;
}
#endif
