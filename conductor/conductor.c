/* SPDX-License-Identifier: MIT
 * Copyright 2017-2018 Simon Kallweit (PER|FORMER: the arpeggiator)
 * Copyright 2026 Kolbjørn Lyslo
 * The Conducting FM-1's brain (conductor.h). The musical rules are Conducting-Performer's (commit 6ff61cb):
 * the chord's placement and voicing (ConductorTrack, Harmony::voicing), the follow modes
 * (NoteTrackEngine::followHarmony, snapToChordTone), density / magnet (NoteTrackEngine's WeightContext), SPREAD
 * (NoteTrackEngine::spreadPitch), the arpeggiator (ArpeggiatorEngine) and each track's clock, feel, swing and gate. */
#include "conductor.h"

#include <stddef.h>                      /* (no C library: the FM-1 has none, only the compiler's memset and memcpy) */

static int cn_pc12(int v) { return ((v % 12) + 12) % 12; }
static int cn_clampi(int v, int lo, int hi) { return v < lo ? lo : v > hi ? hi : v; }
static int cn_floor_div(int a, int b) { return a >= 0 ? a / b : -((-a + b - 1) / b); }
static int cn_mod(int a, int b) { return ((a % b) + b) % b; }

/* ------------------------------------------------------------------ project --- */
void cn_project_default(cn_project_t *p)
{
    int i;
    static const cn_step_t cn_BASS[CN_STEPS] = {
        {1, 0, 3, 110}, {0}, {0}, {1, 0, 1, 80}, {0}, {0}, {1, 2, 2, 90}, {0},
        {1, 0, 3, 105}, {0}, {0}, {1, 1, 1, 80}, {0}, {1, 2, 1, 85}, {1, 3, 2, 95}, {0},
    };
    static const cn_step_t cn_MELODY[CN_STEPS] = {
        {1, 4, 2, 100}, {0}, {1, 2, 2, 85}, {0}, {1, 1, 4, 95}, {0}, {0}, {0},
        {1, 0, 2, 100}, {0}, {1, 2, 1, 80}, {1, 4, 1, 85}, {1, 5, 4, 95}, {0}, {0}, {0},
    };
    __builtin_memset(p, 0, sizeof *p);
    p->key = 9;                          /* A minor */
    p->mode = 5;
    p->bpm = 120.0f;
    p->arp_octave = 4;
    cn_load_progression(p, "Am | F | C | G", 1);
    for (i = 0; i < CN_SECTIONS; i++) {
        p->section[i].start = -1;
        p->section[i].length = 4;
    }
    p->track[CN_T_ARP].follow = CN_FOLLOW_CHORDTONES;   /* (its pattern's: the arpeggiator reads the chord itself) */
    p->track[CN_T_ARP].octave = 5;
    p->track[CN_T_ARP].steps = 16;
    __builtin_memcpy(p->track[CN_T_ARP].step, cn_MELODY, sizeof cn_MELODY);
    for (i = 0; i < CN_TRACKS; i++) {    /* CLOCK AND FEEL: 1/16, straight, no swing; the arp's notes 3/4 long */
        p->track[i].clock = 1;
        p->track[i].swing = 50;
        p->track[i].gate = i == CN_T_ARP ? 75 : 100;
    }
    p->arp.mode = CN_ARP_UP;
    p->arp.chance = 100;
    p->track[CN_T_BASS].follow = CN_FOLLOW_CHORD;
    p->track[CN_T_BASS].octave = 2;
    p->track[CN_T_BASS].steps = 16;
    __builtin_memcpy(p->track[CN_T_BASS].step, cn_BASS, sizeof cn_BASS);
    p->track[CN_T_MELODY].follow = CN_FOLLOW_CHORDTONES;
    p->track[CN_T_MELODY].octave = 5;
    p->track[CN_T_MELODY].steps = 16;
    __builtin_memcpy(p->track[CN_T_MELODY].step, cn_MELODY, sizeof cn_MELODY);
}

/* "Am | F | C | G" (PROGS.LIB's chord row): one slot a chord, bars_per_chord bars each; section A over them */
int cn_load_progression(cn_project_t *p, const char *line, int bars_per_chord)
{
    char tok[16];
    int n = 0, i;
    const char *s = line;
    for (i = 0; i < CN_SLOTS; i++)
        p->slot[i].len = 0;
    while (*s && n < CN_SLOTS) {
        size_t k = 0;
        while (*s == ' ' || *s == '|')
            s++;
        while (*s && *s != ' ' && *s != '|' && k < sizeof tok - 1)
            tok[k++] = *s++;
        tok[k] = 0;
        if (!k)
            break;
        {
            int root, bass, v = 0;
            hm_type_t t;
            uint8_t iv[HM_MAX_TONES];
            if (hm_parse_symbol(tok, &root, &t, &bass) < 0)
                return -1;
            if (bass >= 0) {             /* a slash chord: the inversion that puts that tone in the bass */
                int c = hm_type_tones(t, iv), j;
                for (j = 0; j < c; j++)
                    if (cn_pc12(root + iv[j]) == bass)
                        v = j;
            }
            p->slot[n].root = (uint8_t)root;
            p->slot[n].type = (uint8_t)t;
            p->slot[n].voicing = (int8_t)cn_clampi(v, HM_MIN_VOICING, HM_MAX_VOICING);
            p->slot[n].len = (uint16_t)cn_clampi(bars_per_chord * 16, 1, CN_MAX_LEN);
            n++;
        }
    }
    p->section[0].start = 0;
    p->section[0].length = (uint8_t)(n ? n : 1);
    return n;
}

/* ------------------------------------------------------------------- state --- */
static const cn_project_t *cn_P;
static cn_out_t cn_O;
static uint32_t cn_rng = 0x9E3779B9u;

static struct {
    int playing;
    uint32_t t0;
    int32_t step;                        /* the next 1/16 to run */
    int slot, pos;                       /* the slot playing, its 1/16s played */
    int section, pass, entry, cue;       /* the section playing, its passes, the song's entry, a cue (-1) */
    int first_in_section;                /* slots of the section played this pass */
    cn_chord_t chord;
    int has_chord;
    int ended;                           /* PLAYS done: stopped at the end of its last pass */
    int32_t clk;                         /* the next clock to run */
    int off_note[CN_TRACKS];             /* the note sounding, -1 */
    int32_t off_at[CN_TRACKS];           /* when it ends, clocks */
    int pend_note[CN_TRACKS], pend_vel[CN_TRACKS];   /* a note swung late: struck at pend_at, -1 none */
    int32_t pend_at[CN_TRACKS], pend_len[CN_TRACKS];
    int arp_step, arp_note, arp_oct, arp_odir;   /* the arpeggiator's (ArpeggiatorEngine's _stepIndex .. ) */
} cn_S;

static uint32_t cn_rnd(void)
{
    cn_rng ^= cn_rng << 13;
    cn_rng ^= cn_rng >> 17;
    cn_rng ^= cn_rng << 5;
    return cn_rng;
}
static float cn_rnd01(void) { return (float)(cn_rnd() >> 8) * (1.0f / 16777216.0f); }

static double cn_ms16(void) { return 60000.0 / (double)cn_P->bpm / 4.0; }

int cn_playing(void) { return cn_S.playing; }
int cn_ended(void) { return cn_S.ended; }
int cn_track_near(int ti, int *frac)    /* the step nearest now (REC into a pattern: a note a little early goes on the
                                          * step coming), -1 stopped; frac: clocks since that step's start (- early) */
{
    const cn_track_t *t;
    int div, s;
    if (!cn_S.playing || cn_S.clk <= 0 || ti < 0 || ti >= CN_TRACKS)
        return -1;
    t = &cn_P->track[ti];
    div = cn_track_div(t);
    if (!t->steps)
        return -1;
    s = (int)((cn_S.clk - 1 + div / 2) / div);
    if (frac)
        *frac = (int)(cn_S.clk - 1) - s * div;
    return s % t->steps;
}

int cn_track_pos(int ti)                 /* the step a track played last (0 .. steps - 1), -1 stopped */
{
    const cn_track_t *t;
    int div;
    if (!cn_S.playing || cn_S.clk <= 0 || ti < 0 || ti >= CN_TRACKS)
        return -1;
    t = &cn_P->track[ti];
    div = cn_track_div(t);
    return t->steps ? (int)(((cn_S.clk - 1) / div) % t->steps) : -1;
}
const cn_chord_t *cn_current(void) { return cn_S.has_chord ? &cn_S.chord : 0; }

double cn_beat(uint32_t now)
{
    return cn_S.playing ? (double)(uint32_t)(now - cn_S.t0) / (cn_ms16() * 4.0) : 0.0;
}

/* ------------------------------------------------------------------- chords --- */
static int cn_home_slot(void)            /* COLOUR's home: section A's first slot that plays, -1 none */
{
    int st = cn_P->section[0].start < 0 ? 0 : cn_P->section[0].start, k;
    for (k = 0; k < CN_SLOTS; k++)
        if (cn_P->slot[(st + k) % CN_SLOTS].len)
            return (st + k) % CN_SLOTS;
    return -1;
}

/* a slot's chord as it plays: TRANSPOSE's semitones on it (exactly: no jump at the octave), COLOUR's type, DEGREE's
 * scale (Conducting-Performer's ConductorTrackEngine::applyChord) */
static void cn_chord_of(int slot, cn_chord_t *c)
{
    const cn_slot_t *s = &cn_P->slot[slot];
    int off = cn_P->transpose, root = cn_pc12(s->root + off);
    hm_type_t type = (hm_type_t)s->type;
    hm_voicing_t v;
    int root_note = 60 + (cn_pc12(s->root + 5) - 5) + off, k, j, t;
    if (cn_P->colour) {
        int h = cn_home_slot();
        const cn_slot_t *home = h >= 0 ? &cn_P->slot[h] : s;
        uint8_t iv[HM_MAX_TONES];
        hm_type_tones((hm_type_t)home->type, iv);
        type = hm_colourise(type, cn_P->colour, (int)s->root - (int)home->root, iv[1] == 3);
    }
    v = hm_voicing(root, type, s->voicing);
    int out[HM_MAX_TONES];
    for (k = 0; k < v.count; k++)        /* right: the tones under the inversion up; left: the top ones down */
        out[k] = root_note + v.intervals[k] + 12 * (k < v.inversion ? v.octave + 1 : v.octave);
    for (k = 1; k < v.count; k++)
        for (j = k; j > 0 && out[j - 1] > out[j]; j--) {
            t = out[j];
            out[j] = out[j - 1];
            out[j - 1] = t;
        }
    c->slot = slot;
    c->root = (uint8_t)root;
    c->type = (uint8_t)type;
    c->voicing = s->voicing;
    c->n = v.count;
    for (k = 0; k < v.count; k++)
        c->notes[k] = (int8_t)cn_clampi(out[k], 0, 127);
    c->bass = (int8_t)cn_clampi(48 + cn_pc12(s->root + v.intervals[v.inversion]) + off, 0, 127);
    c->scale_mode = (uint8_t)(cn_P->degree ? cn_P->degree - 1 : hm_type_scale(type));
}

int cn_resolve(const cn_track_t *t, const cn_chord_t *c, int value)
{
    int base = 12 * (t->octave + 1), note;
    const uint8_t *sc;
    uint8_t iv[HM_MAX_TONES];
    int n;
    switch (t->follow) {
    case CN_FOLLOW_CHORD:
        n = hm_type_tones((hm_type_t)c->type, iv);
        note = base + c->root + iv[cn_mod(value, n)] + 12 * cn_floor_div(value, n);
        break;
    case CN_FOLLOW_HOME:
        sc = hm_mode_intervals(cn_P->mode);
        note = base + cn_P->key + cn_P->transpose + sc[cn_mod(value, 7)] + 12 * cn_floor_div(value, 7);
        break;
    case CN_FOLLOW_KEY:
    case CN_FOLLOW_CHORDTONES:
        sc = hm_mode_intervals(c->scale_mode);
        note = base + c->root + sc[cn_mod(value, 7)] + 12 * cn_floor_div(value, 7);
        if (t->follow == CN_FOLLOW_CHORDTONES) {   /* the nearest chord tone, the lower one on a tie */
            uint16_t pcs = 0;
            int d, k;
            n = hm_type_tones((hm_type_t)c->type, iv);
            for (k = 0; k < n; k++)
                pcs |= (uint16_t)(1u << cn_pc12(c->root + iv[k]));
            for (d = 0; d < 12; d++) {
                if (pcs >> cn_pc12(note - d) & 1u) {
                    note -= d;
                    break;
                }
                if (pcs >> cn_pc12(note + d) & 1u) {
                    note += d;
                    break;
                }
            }
        }
        break;
    default:
        note = base + value;
        break;
    }
    return cn_clampi(note, 0, 127);
}

/* ----------------------------------------------------- density and magnet --- */
static const uint8_t cn_BAR_WEIGHTS[16] = {10, 2, 4, 2, 6, 2, 4, 2, 8, 2, 4, 2, 6, 2, 4, 2};

static int cn_gated(const cn_track_t *t, int i) { return i >= 0 && i < t->steps && t->step[i].gate; }

static int cn_weight(const cn_track_t *t, int i, int bass)
{
    int last = t->steps - 1, pos = i & 15, next = i + 1 > last ? 0 : i + 1, prev = i - 1 < 0 ? last : i - 1;
    int w = cn_BAR_WEIGHTS[pos] * 2;
    if (cn_BAR_WEIGHTS[next & 15] > cn_BAR_WEIGHTS[pos] && !cn_gated(t, next))
        w = cn_BAR_WEIGHTS[next & 15] * 2 - 1;   /* syncopation: the push carries the beat it anticipates */
    if (!cn_gated(t, prev))
        w += 2;                              /* first note after a rest */
    if (t->step[i].len >= 4)
        w += 1;                              /* long notes */
    if (bass && cn_mod(t->step[i].value, 4) == 0)
        w += 1;                              /* bass roots */
    return w;
}

static float cn_rank(const cn_track_t *t, int i, int bass)   /* near 0 the strongest, near 1 the weakest */
{
    int wi = cn_weight(t, i, bass), heavier = 0, count = 0, j;
    for (j = 0; j < t->steps; j++) {
        int wj;
        if (!cn_gated(t, j))
            continue;
        count++;
        wj = cn_weight(t, j, bass);
        if (j != i && (wj > wi || (wj == wi && j < i)))
            heavier++;
    }
    return count ? ((float)heavier + 0.5f) / (float)count : 0.0f;
}

static int cn_step_plays(const cn_track_t *t, int i, int bass)
{
    float m, e;
    if (!t->step[i].gate)
        return 0;
    if (!t->density && !t->magnet)
        return 1;
    m = (float)t->magnet * 0.01f;
    e = m * cn_rank(t, i, bass) + (1.0f - m) * cn_rnd01();
    if (t->density < 0 && e > 1.0f + (float)t->density * 0.01f)
        return 0;
    return 1;                            /* (FILL brings back gates a probability left out: none here) */
}

/* ----------------------------------------------------------------- the song --- */
static int cn_section_start(int s)
{
    if (s <= 0)
        return cn_P->section[0].start < 0 ? 0 : cn_P->section[0].start;
    return cn_P->section[s].start >= 0 ? cn_P->section[s].start
                                     : (cn_section_start(s - 1) + cn_P->section[s - 1].length) % CN_SLOTS;
}

/* the first active slot of section s at or after offset k (of its length), -1 none */
static int cn_section_slot(int s, int k)
{
    int st = cn_section_start(s), len = cn_P->section[s].length;
    for (; k < len; k++)
        if (cn_P->slot[(st + k) % CN_SLOTS].len)
            return k;
    return -1;
}

static void cn_section_begin(int s)
{
    cn_S.section = s;
    cn_S.first_in_section = cn_section_slot(s, 0);
    if (cn_O.section)
        cn_O.section(cn_O.user, s);
}

static void cn_next_section(void)
{
    cn_S.pass++;
    if (cn_S.cue >= 0) {                    /* a cue: that section, held */
        int s = cn_S.cue;
        cn_S.cue = -1;
        cn_S.pass = 0;
        cn_S.entry = -1;
        cn_section_begin(s);
        return;
    }
    if (!cn_P->song_len && cn_P->plays && cn_S.pass >= cn_P->plays) {   /* PLAYS done: stopped here, the last chord
                                                                       * left to the caller (cn_ended) */
        cn_stop();
        cn_S.ended = 1;
        return;
    }
    if (cn_P->song_len && cn_S.entry >= 0) {
        const cn_entry_t *e = &cn_P->song[cn_S.entry];
        if (e->repeats && cn_S.pass >= e->repeats) {
            cn_S.entry = (cn_S.entry + 1) % cn_P->song_len;
            cn_S.pass = 0;
            cn_section_begin(cn_P->song[cn_S.entry].section % CN_SECTIONS);
            return;
        }
    }
    cn_section_begin(cn_S.section);           /* again */
}

static void cn_enter_slot(int k)          /* offset k of the section playing */
{
    int slot = (cn_section_start(cn_S.section) + k) % CN_SLOTS;
    cn_S.slot = k;
    cn_S.pos = 0;
    cn_chord_of(slot, &cn_S.chord);
    cn_S.has_chord = 1;
    if (cn_O.chord)
        cn_O.chord(cn_O.user, &cn_S.chord);
}

/* JUMP: sometimes another of the section's chords than the next (not the one playing, not the next) */
static int cn_jump(int next)
{
    int act[CN_SLOTS], n = 0, k, len = cn_P->section[cn_S.section].length;
    if (!cn_P->jump || (int)(cn_rnd() % 100u) >= cn_P->jump)
        return next;
    for (k = 0; k < len && k < CN_SLOTS; k++)
        if (k != cn_S.slot && k != next && cn_P->slot[(cn_section_start(cn_S.section) + k) % CN_SLOTS].len)
            act[n++] = k;
    return n ? act[cn_rnd() % (uint32_t)n] : next;
}

static void cn_conductor_step(void)
{
    int k;
    if (cn_S.slot >= 0) {
        int slot = (cn_section_start(cn_S.section) + cn_S.slot) % CN_SLOTS;
        if (++cn_S.pos < cn_P->slot[slot].len)
            return;
        k = cn_section_slot(cn_S.section, cn_S.slot + 1);
        if (k >= 0) {
            cn_enter_slot(cn_jump(k));
            return;
        }
        cn_next_section();
        if (cn_S.ended)
            return;
    }
    k = cn_section_slot(cn_S.section, 0);
    if (k < 0) {                         /* an empty section: silence, tried again each 1/16 */
        cn_S.slot = -1;
        cn_S.has_chord = 0;
        return;
    }
    cn_enter_slot(k);
}

/* ------------------------------------------------------- clock, feel, swing --- */
static const uint8_t cn_CLOCK_CLK[CN_CLOCKS] = {3, 6, 12, 24, 48, 96, 192};   /* a step's clocks, straight */

int cn_track_div(const cn_track_t *t)
{
    int c = cn_CLOCK_CLK[t->clock < CN_CLOCKS ? t->clock : 1];
    if (t->feel == 1 && c * 2 % 3 == 0)
        return c * 2 / 3;
    if (t->feel == 2 && c * 3 % 2 == 0)
        return c * 3 / 2;
    return c;
}

/* a note of track ti from clock at (later than now: swung), len clocks (0: legato, till the next) */
static void cn_strike(int ti, int note, int vel, int32_t at, int32_t len)
{
    if (at > cn_S.clk - 1) {             /* (swung: struck when its clock comes) */
        cn_S.pend_note[ti] = note;
        cn_S.pend_vel[ti] = vel;
        cn_S.pend_at[ti] = at;
        cn_S.pend_len[ti] = len;
        return;
    }
    if (cn_S.off_note[ti] >= 0)
        cn_O.note(cn_O.user, ti, cn_S.off_note[ti], 0, 0);
    cn_O.note(cn_O.user, ti, note, vel, 1);
    cn_S.off_note[ti] = note;
    cn_S.off_at[ti] = len > 0 ? at + len : 0x7FFFFFFF;
}

static int32_t cn_swung(const cn_track_t *t, int32_t s, int div)   /* step s's clock: the second of a pair late */
{
    int32_t at = s * div;
    if ((s & 1) && t->swing > 50)
        at += (int32_t)(((2 * (int)t->swing - 100) * div + 50) / 100);
    return at;
}

static int32_t cn_gate_len(const cn_track_t *t, int32_t full)
{
    int32_t n;
    if (t->gate >= CN_GATE_LEGATO)
        return 0;
    n = (full * (t->gate ? t->gate : 100) + 50) / 100;
    return n < 1 ? 1 : n;
}

/* ---------------------------------------------------------------- spread --- */
/* a ladder of pitch classes (bits, C = bit 0) over every octave: its index-th note, and the index of a pitch on it
 * (off the ladder: the note below, rest how far above that) */
static int cn_ladder_pitch(uint16_t mask, int count, int index)
{
    int octave = cn_floor_div(index, count), rank = index - octave * count, pc;
    for (pc = 0; pc < 12; pc++)
        if (mask & (1u << pc))
            if (rank-- == 0)
                return octave * 12 + pc;
    return octave * 12;
}

static int cn_ladder_index(uint16_t mask, int count, int pitch, int *rest)
{
    int octave = cn_floor_div(pitch, 12), pc = pitch - octave * 12, below = 0, i, index;
    for (i = 0; i < pc; i++)
        below += (mask >> i) & 1;
    index = octave * count + below - ((mask >> pc) & 1 ? 0 : 1);
    *rest = pitch - cn_ladder_pitch(mask, count, index);
    return index;
}

static int cn_spread(const cn_track_t *t, int note, int chord_ladder)
{
    const cn_chord_t *c = &cn_S.chord;
    uint16_t mask = 0;
    int count = 0, i, rest, crest, ip, ic, centre;
    if (!t->spread || !c->n)
        return note;
    if (chord_ladder) {
        uint8_t iv[HM_MAX_TONES];
        int n = hm_type_tones((hm_type_t)c->type, iv);
        for (i = 0; i < n; i++)
            mask |= (uint16_t)(1u << cn_pc12(c->root + iv[i]));
    } else {
        const uint8_t *sc = hm_mode_intervals(c->scale_mode);
        for (i = 0; i < 7; i++)
            mask |= (uint16_t)(1u << cn_pc12(c->root + sc[i]));
    }
    for (i = 0; i < 12; i++)
        count += (mask >> i) & 1;
    if (!count)
        return note;
    centre = c->notes[(c->n - 1) / 2];
    ip = cn_ladder_index(mask, count, note, &rest);
    ic = cn_ladder_index(mask, count, centre, &crest);
    note = cn_ladder_pitch(mask, count, ic + (ip - ic) * (1 + t->spread)) + rest;
    while (note < 24)                    /* (outside C1 .. B5: round from the other side, five octaves on) */
        note += 60;
    while (note > 83)
        note -= 60;
    return note;
}

/* ------------------------------------------------------------ the tracks --- */
static void cn_track_step(int ti, int32_t s, int div)
{
    const cn_track_t *t = &cn_P->track[ti];
    int i, note;
    if (!t->steps || t->mute || !cn_S.has_chord)
        return;
    i = (int)(s % t->steps);
    if (!cn_step_plays(t, i, ti == CN_T_BASS))
        return;
    note = cn_spread(t, cn_resolve(t, &cn_S.chord, t->step[i].value), ti == CN_T_BASS);
    cn_strike(ti, cn_clampi(note, 0, 127), t->step[i].vel ? t->step[i].vel : 100, cn_swung(t, s, div),
              cn_gate_len(t, (int32_t)(t->step[i].len ? t->step[i].len : 1) * div));
}

/* the arpeggiator (Conducting-Performer's ArpeggiatorEngine, its notes the chord's tones, low to high) */
static const uint16_t cn_ARP_MASKS[CN_ARP_PATTERNS] = {0xbbbb, 0x4949, 0x2929, 0x5249, 0x24a5, 0x1f1f, 0x1151, 0x454c,
                                                      0x9791, 0xb6db, 0x6f6f, 0xcfcf, 0x6db6, 0x5115, 0x6b6b, 0x4aad};

uint16_t cn_arp_mask(int pattern)
{
    return pattern <= 0 ? 0xffffu : cn_ARP_MASKS[(pattern - 1) % CN_ARP_PATTERNS];
}

static int cn_arp_notes(int *out)        /* the chord's tones, low to high, each once, eight at most */
{
    int n = 0, k, j;
    for (k = 0; k < cn_S.chord.n && n < 8; k++) {
        int v = cn_S.chord.notes[k];
        for (j = 0; j < n && out[j] != v; j++)
            ;
        if (j < n)
            continue;
        for (j = n; j > 0 && out[j - 1] > v; j--)
            out[j] = out[j - 1];
        out[j] = v;
        n++;
    }
    return n;
}

static void cn_arp_advance(int count)
{
    int mode = cn_P->arp.mode, i = 0;
    switch (mode) {
    case CN_ARP_UPDOWN:
    case CN_ARP_DOWNUP:
        if (count >= 2) {
            cn_S.arp_step = (cn_S.arp_step + 1) % ((count - 1) * 2);
            i = cn_S.arp_step % (count - 1);
            i = cn_S.arp_step < count - 1 ? i : count - i - 1;
        } else
            cn_S.arp_step = 0;
        break;
    case CN_ARP_UPANDDOWN:
    case CN_ARP_DOWNANDUP:
        cn_S.arp_step = (cn_S.arp_step + 1) % (count * 2);
        i = cn_S.arp_step % count;
        i = cn_S.arp_step < count ? i : count - i - 1;
        break;
    case CN_ARP_CONVERGE:
        cn_S.arp_step = (cn_S.arp_step + 1) % count;
        i = cn_S.arp_step / 2;
        if (cn_S.arp_step % 2 == 1)
            i = count - i - 1;
        break;
    case CN_ARP_DIVERGE:
        cn_S.arp_step = (cn_S.arp_step + 1) % count;
        i = cn_S.arp_step / 2;
        i = count / 2 + (cn_S.arp_step % 2 == 0 ? i : -i - 1);
        break;
    case CN_ARP_RANDOM:
        cn_S.arp_step = (cn_S.arp_step + 1) % count;
        i = (int)(cn_rnd() % (uint32_t)count);
        break;
    default:                             /* PLAY ORDER (the chord's: low to high), UP, DOWN */
        cn_S.arp_step = (cn_S.arp_step + 1) % count;
        i = cn_S.arp_step;
        break;
    }
    if (mode == CN_ARP_DOWN || mode == CN_ARP_DOWNUP || mode == CN_ARP_DOWNANDUP)
        i = count - i - 1;
    cn_S.arp_note = cn_clampi(i, 0, count - 1);
}

static void cn_arp_octave(void)
{
    int octaves = cn_P->arp.octaves, both = 0;
    if (octaves > 5) {
        octaves -= 5;
        both = 1;
    }
    if (octaves < -5) {
        octaves += 5;
        both = 1;
    }
    if (octaves == 0) {
        cn_S.arp_oct = 0;
        cn_S.arp_odir = 0;
    } else if (octaves > 0) {
        if (cn_S.arp_odir == 0)
            cn_S.arp_odir = 1;
        else {
            cn_S.arp_oct += cn_S.arp_odir;
            if (cn_S.arp_oct > octaves) {
                cn_S.arp_oct = both ? octaves : 0;
                cn_S.arp_odir = both ? -1 : 1;
            } else if (cn_S.arp_oct < 0) {
                cn_S.arp_oct = 0;
                cn_S.arp_odir = 1;
            }
        }
    } else {
        if (cn_S.arp_odir == 0)
            cn_S.arp_odir = -1;
        else {
            cn_S.arp_oct += cn_S.arp_odir;
            if (cn_S.arp_oct < octaves) {
                cn_S.arp_oct = both ? octaves : 0;
                cn_S.arp_odir = both ? 1 : -1;
            } else if (cn_S.arp_oct > 0) {
                cn_S.arp_oct = 0;
                cn_S.arp_odir = -1;
            }
        }
    }
}

/* REC on ARP (the keys, live): the arpeggio moved by scale steps of the home key (KEY, its mode, TRANSPOSE on it): a
 * chord tone stays a note of the key; past the arpeggio's range (its OCTAVES), round in from the other end */
static int cn_arp_sh;                    /* scale steps, 0 none (cn_arp_target) */

static uint16_t cn_home_mask(void)
{
    const uint8_t *sc = hm_mode_intervals(cn_P->mode);
    uint16_t m = 0;
    int i;
    for (i = 0; i < 7; i++)
        m |= (uint16_t)(1u << cn_pc12(cn_P->key + cn_P->transpose + sc[i]));
    return m;
}

static int cn_mask_count(uint16_t m)
{
    int i, n = 0;
    for (i = 0; i < 12; i++)
        n += (m >> i) & 1;
    return n;
}

static int cn_arp_base(int *top)         /* the arpeggio's range as it plays now: its lowest note, its highest (OCTAVES) */
{
    int notes[8], count = cn_arp_notes(notes), o = cn_P->arp.octaves, lo, hi;
    if (!count)
        return -1;
    o = o > 5 ? o - 5 : o < -5 ? o + 5 : o;
    lo = notes[0] + 12 * (cn_P->arp_octave - 4) + (o < 0 ? 12 * o : 0);
    hi = notes[count - 1] + 12 * (cn_P->arp_octave - 4) + (o > 0 ? 12 * o : 0);
    *top = hi;
    return lo;
}

void cn_arp_target(int note)             /* a key: the arpeggio moved so its lowest note goes to it (scale steps of the
                                          * key: the note snapped down to one); -1 back as written */
{
    uint16_t m = cn_home_mask();
    int n = cn_mask_count(m), r, top, lo;
    if (note < 0 || !cn_S.has_chord || !n || (lo = cn_arp_base(&top)) < 0) {
        cn_arp_sh = 0;
        return;
    }
    cn_arp_sh = cn_ladder_index(m, n, note, &r) - cn_ladder_index(m, n, lo, &r);
}

int cn_arp_shift(void) { return cn_arp_sh; }

static int cn_arp_shifted(int note)
{
    uint16_t m;
    int n, r, i, top, lo, span;
    if (!cn_arp_sh || (lo = cn_arp_base(&top)) < 0)
        return note;
    m = cn_home_mask();
    n = cn_mask_count(m);
    i = cn_ladder_index(m, n, note, &r);
    note = cn_ladder_pitch(m, n, i + cn_arp_sh);   /* (a tone outside the key: snapped down into it) */
    span = 12 * ((top - lo) / 12 + 1);
    while (note > top)
        note -= span;
    while (note < lo)
        note += span;
    return note;
}

static void cn_arp_step(int32_t s, int div)
{
    const cn_arp_t *a = &cn_P->arp;
    const cn_track_t *t = &cn_P->track[CN_T_ARP];
    int notes[8], count, play, i, note;
    if (a->steps >= 2 && s % a->steps == 0) {   /* STEPS: the arpeggio over again */
        cn_S.arp_step = -1;
        cn_S.arp_oct = 0;
        cn_S.arp_odir = 0;
    }
    if (t->mute || !cn_S.has_chord)
        return;
    play = (cn_arp_mask(a->pattern) >> (s % 16)) & 1;
    if (play && a->chance < 100)
        play = (int)(cn_rnd() % 100u) < a->chance;
    count = cn_arp_notes(notes);
    if (!count || !play)
        return;
    if (cn_S.arp_step >= count * 2)      /* (a chord with fewer tones: back in range) */
        cn_S.arp_step = -1;
    cn_arp_advance(count);
    if (cn_S.arp_step == 0)
        cn_arp_octave();
    i = cn_S.arp_odir == -1 ? count - cn_S.arp_note - 1 : cn_S.arp_note;
    note = notes[i] + 12 * cn_S.arp_oct + 12 * (cn_P->arp_octave - 4);
    note = cn_arp_shifted(note);         /* (REC on ARP: moved in the key, cn_arp_target) */
    note = cn_spread(t, note, 1);
    cn_strike(CN_T_ARP, cn_clampi(note, 0, 127), 100, cn_swung(t, s, div), cn_gate_len(t, div));
}

/* a clock: the conductor's step on each 1/16, then each track: its note's end, a swung note's start, its step */
static void cn_run_clock(int32_t clk)
{
    int ti;
    if (clk % CN_CPS == 0) {
        int32_t step = clk / CN_CPS;
        if (step == 0) {
            cn_S.slot = -1;
            if (cn_P->song_len) {
                cn_S.entry = 0;
                cn_section_begin(cn_P->song[0].section % CN_SECTIONS);
            } else {
                cn_S.entry = -1;
                cn_section_begin(0);
            }
        }
        cn_conductor_step();
        if (!cn_S.playing)               /* (PLAYS done: nothing more) */
            return;
    }
    for (ti = 0; ti < CN_TRACKS; ti++) {
        const cn_track_t *t = &cn_P->track[ti];
        int div = cn_track_div(t);
        if (cn_S.off_note[ti] >= 0 && clk >= cn_S.off_at[ti]) {
            cn_O.note(cn_O.user, ti, cn_S.off_note[ti], 0, 0);
            cn_S.off_note[ti] = -1;
        }
        if (cn_S.pend_note[ti] >= 0 && clk >= cn_S.pend_at[ti]) {
            int n = cn_S.pend_note[ti];
            cn_S.pend_note[ti] = -1;
            cn_strike(ti, n, cn_S.pend_vel[ti], clk, cn_S.pend_len[ti]);
        }
        if (clk % div)
            continue;
        if (ti == CN_T_ARP && !cn_P->t1_seq)
            cn_arp_step(clk / div, div);
        else
            cn_track_step(ti, clk / div, div);
    }
}

/* -------------------------------------------------------------------- public --- */
void cn_init(const cn_project_t *p, const cn_out_t *out, uint32_t seed)
{
    cn_P = p;
    cn_O = *out;
    cn_rng = seed ? seed : 0x9E3779B9u;
    __builtin_memset(&cn_S, 0, sizeof cn_S);
    cn_S.cue = -1;
    cn_S.slot = -1;
    cn_S.off_note[0] = cn_S.off_note[1] = cn_S.off_note[2] = -1;
    cn_S.pend_note[0] = cn_S.pend_note[1] = cn_S.pend_note[2] = -1;
}

void cn_start(uint32_t now)
{
    cn_S.playing = 1;
    cn_S.ended = 0;
    cn_S.t0 = now;
    cn_S.step = 0;
    cn_S.clk = 0;
    cn_S.pass = 0;
    cn_S.cue = -1;
    cn_S.has_chord = 0;
    cn_S.arp_step = -1;
    cn_S.arp_oct = cn_S.arp_odir = 0;
    cn_S.pend_note[0] = cn_S.pend_note[1] = cn_S.pend_note[2] = -1;
}

void cn_stop(void)
{
    int i;
    for (i = 0; i < CN_TRACKS; i++)
        if (cn_S.off_note[i] >= 0) {
            cn_O.note(cn_O.user, i, cn_S.off_note[i], 0, 0);
            cn_S.off_note[i] = -1;
        }
    for (i = 0; i < CN_TRACKS; i++)
        cn_S.pend_note[i] = -1;
    cn_S.playing = 0;
}

void cn_tick_clock(int32_t due)
{
    while (cn_S.playing && cn_S.clk <= due)
        cn_run_clock(cn_S.clk++);
}

void cn_tick_to(int32_t due) { cn_tick_clock(due * CN_CPS + CN_CPS - 1); }

void cn_tick_ms(uint32_t now)
{
    if (cn_S.playing)
        cn_tick_clock((int32_t)((double)(uint32_t)(now - cn_S.t0) * CN_CPS / cn_ms16()));
}

/* slot edited (its root, type or voicing) while it plays: its chord again, from where it is (its 1/16s go on) */
void cn_refresh(int slot)
{
    if (!cn_S.playing || !cn_S.has_chord || slot < 0 || cn_S.chord.slot != slot)
        return;
    cn_chord_of(slot, &cn_S.chord);
    if (cn_O.chord)
        cn_O.chord(cn_O.user, &cn_S.chord);
}

void cn_cue(int section) { cn_S.cue = cn_clampi(section, 0, CN_SECTIONS - 1); }
