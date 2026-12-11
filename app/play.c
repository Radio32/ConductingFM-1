/* SPDX-License-Identifier: MIT
 * Copyright 2026 Kolbjørn Lyslo */
/* Conducting FM-1 playing: the clock, PLAY, and what the conductor plays sent to the voices.
 *   the clock    24 clocks a beat at the piece's tempo, counted from PLAY (the conductor's, the drums', the LFOs')
 *   PAD          the drones: every chord voiced near where the last one sat, glided into (the notes both have stay,
 *                the others swapped one at a time over up to a second, never more than half the chord)
 *   T1 SYNTH     the GLINT voice: the arpeggio, or its own pattern (ARP's MODE OFF)
 *   T2 BASS      the bass voice, one note, gliding
 *   T3 MELODY    out over USB MIDI, channel 1, to an external synth
 *   DRUMS        a 16-step pattern on the same clock, each voice's hits and accents
 *   NOTES OUT    (MIDI II) what the FM-1's own voices play, out over USB MIDI too: DRONE channel 2, SYNTH 3, BASS 4,
 *                DRUMS 10 (General MIDI's notes)
 * Part of the unity build (app.c). */

#include "progs_lib.h"
#include "pattern_lib.h"
#include "drum_lib.h"

#define PL_START "Soul Ballad"            /* the piece at power-on: the library's progression */
static uint8_t pl_mel_ch;                 /* the melody's MIDI channel, 0: channel 1 (MELODY OUT) */

static cn_project_t proj;

static struct {
    uint8_t playing;
    uint32_t t0;                          /* PLAY's time, ms */
    float clocks;                         /* clocks since PLAY */
    uint32_t last_ms;
    uint32_t dnext;                       /* the drums' next step, counted from PLAY */
    int8_t dpos;                          /* their step playing, -1 stopped */
    uint32_t chords, arps, basses, melodies, seqs;   /* counted (the tests; seqs: SYNTH's pattern's notes) */
    /* a MIDI clock followed (midi.c): its pulses since PLAY or Start, the last one's time, the time between them */
    uint8_t ext;
    uint32_t ext_pulses, ext_last;
    float ext_iv;
} pl = {.dpos = -1};

/* the drums' pattern (a piece's) */
static struct {
    uint16_t gate[DR_VOICES], acc[DR_VOICES];
    uint8_t steps, swing;
    uint8_t chance[DR_VOICES];            /* 0 .. 100 % */
    uint8_t mute;                         /* a voice's bit: muted */
    uint8_t lib;                          /* the library's pattern it came from */
} drm;
static uint32_t drm_rnd = 0x1234567u;

/* ------------------------------------------------------------ NOTES OUT --- */
static uint8_t nout_on;                    /* NOTES OUT (store.c keeps it) */
static uint32_t nout_held[3][4];           /* the notes out sounding: DRONE, SYNTH, BASS */
static const uint8_t NOUT_CH[3] = {1, 2, 3};   /* channels 2, 3, 4 */
enum { NO_DRONE, NO_SYNTH, NO_BASS };

static void nout_send(uint32_t st, int note, int vel)
{
    plat_midi_send((st >> 4) | st << 8 | (uint32_t)note << 16 | (uint32_t)vel << 24, TO_USB);
}

static void nout(uint32_t w, int note, int vel)   /* a voice's note on (vel 0: off) */
{
    uint32_t *h = nout_held[w % 3u];
    if (note < 0 || note > 127)
        return;
    if (h[note >> 5] >> (note & 31) & 1u) {     /* (a note off only for one sent on) */
        nout_send(0x80u | NOUT_CH[w % 3u], note, 0);
        h[note >> 5] &= ~(1u << (note & 31));
    }
    if (!vel || !nout_on)
        return;
    nout_send(0x90u | NOUT_CH[w % 3u], note, vel < 1 ? 1 : vel > 127 ? 127 : vel);
    h[note >> 5] |= 1u << (note & 31);
}

static void nout_all_off(uint32_t w)
{
    int n;
    for (n = 0; n < 128; n++)
        nout(w, n, 0);
}

static void drum_hit(int v, int acc)       /* a drum voice played, and its note out */
{
    static const uint8_t GM[DR_VOICES] = {36, 38, 39, 42, 46, 37, 45, 49};
    drums_hit(v, acc);
    if (nout_on && v >= 0 && v < DR_VOICES) {
        nout_send(0x99u, GM[v], acc ? 127 : 100);
        nout_send(0x89u, GM[v], 0);
    }
}

static void syn_on(int note, int vel)      /* the synth voice's notes, and theirs out */
{
    frasil_glint_on(note, (float)vel * (1.0f / 127.0f));
    nout(NO_SYNTH, note, vel);
}
static void syn_off(int note)              /* note -1: all */
{
    frasil_glint_off(note);
    if (note < 0)
        nout_all_off(NO_SYNTH);
    else
        nout(NO_SYNTH, note, 0);
}

/* ------------------------------------------------------------------ the pad --- */
static struct {
    uint32_t snd[4];                      /* the drone notes sounding (a bit each) */
    int8_t chord[HM_MAX_TONES];           /* the chord as voiced */
    uint8_t n;
    int8_t center;                        /* where the voicing sits: the lowest note of the first chord, -1 none */
    int8_t g_off[16], g_on[16];           /* the glide's steps: a note let go, one struck */
    uint8_t g_n, g_done;
    uint32_t g_t0, g_dur;
} pad = {.center = -1};

static int bit_get(const uint32_t *b, int n) { return (int)(b[n >> 5] >> (n & 31) & 1u); }
static void bit_put(uint32_t *b, int n, int on)
{
    if (on)
        b[n >> 5] |= 1u << (n & 31);
    else
        b[n >> 5] &= ~(1u << (n & 31));
}

static void pad_step(uint32_t j)
{
    if (pad.g_off[j] >= 0) {
        frasil_note_off(pad.g_off[j]);
        nout(NO_DRONE, pad.g_off[j], 0);
        bit_put(pad.snd, pad.g_off[j], 0);
    }
    if (pad.g_on[j] >= 0) {
        frasil_note_on(pad.g_on[j], 100.0f / 127.0f);
        nout(NO_DRONE, pad.g_on[j], 100);
        bit_put(pad.snd, pad.g_on[j], 1);
    }
}

/* the step's time, its 64-bit multiplies out of line (felucca-bsp docs/CPU.md: inlined beside loads they may leave a
 * register a bit off on the FM-1) */
static __attribute__((noinline)) int pad_due(uint32_t elapsed, uint32_t n, uint32_t dur, uint32_t done)
{
    return (uint64_t)elapsed * n >= (uint64_t)dur * done;
}

static void pad_run(uint32_t now)
{
    while (pad.g_done < pad.g_n && pad_due(now - pad.g_t0, pad.g_n, pad.g_dur, pad.g_done))
        pad_step(pad.g_done++);
}

static void pad_chord(const int8_t *notes, uint32_t n, uint32_t glide_ms, uint32_t now)
{
    uint32_t want[4] = {0, 0, 0, 0}, i, k, nr = 0, nn = 0;
    int off;
    if (!n)
        return;
    if (pad.center < 0)
        pad.center = notes[0];
    off = pad.center - notes[0];          /* (the chord moved by octaves, its lowest note nearest the centre) */
    off = 12 * (off >= 0 ? (off + 6) / 12 : -((-off + 5) / 12));
    pad.n = 0;
    for (i = 0; i < n && i < HM_MAX_TONES; i++) {
        int x = notes[i] + off;
        if (x >= 1 && x <= 126 && (!pad.n || pad.chord[pad.n - 1u] != x))
            pad.chord[pad.n++] = (int8_t)x;
    }
    for (i = 0; i < pad.n; i++)
        bit_put(want, pad.chord[i], 1);
    for (k = 0; k < 128u; k++) {
        int s = bit_get(pad.snd, (int)k), w = bit_get(want, (int)k);
        if (s && !w) {
            if (nr < 16u) {
                pad.g_off[nr++] = (int8_t)k;
            } else {
                frasil_note_off((int)k);
                nout(NO_DRONE, (int)k, 0);
                bit_put(pad.snd, (int)k, 0);
            }
        } else if (w && !s && nn < 16u) {
            pad.g_on[nn++] = (int8_t)k;
        }
    }
    pad.g_n = (uint8_t)(nr > nn ? nr : nn);
    for (i = nr; i < pad.g_n; i++)
        pad.g_off[i] = -1;
    for (i = nn; i < pad.g_n; i++)
        pad.g_on[i] = -1;
    pad.g_done = 0;
    pad.g_t0 = now;
    pad.g_dur = glide_ms;
    pad_run(now);
}

static void pad_off(void)
{
    uint32_t k;
    for (k = 0; k < 128u; k++)
        if (bit_get(pad.snd, (int)k))
            frasil_note_off((int)k);
    nout_all_off(NO_DRONE);
    __builtin_memset(pad.snd, 0, sizeof pad.snd);
    pad.g_n = pad.g_done = 0;
    pad.center = -1;
}

/* ---------------------------------------------------------- T2, T3 out --- */
static int8_t bass_now = -1;
static void bass_note(int note, int vel)
{
    note = note < 0 ? 0 : note > 127 ? 127 : note;
    if (bass_now >= 0 && note != bass_now)
        frasil_bass_pressure(0.0f);
    if (bass_now >= 0)
        nout(NO_BASS, bass_now, 0);
    bass_now = (int8_t)note;
    frasil_bass_on(note, (float)vel * (1.0f / 127.0f));
    nout(NO_BASS, note, vel);
}
static void bass_stop(void)
{
    if (bass_now >= 0) {
        frasil_bass_off();
        nout(NO_BASS, bass_now, 0);
    }
    bass_now = -1;
}

static uint32_t mel_held[4];               /* the melody's notes out */
static void mel_note(int note, int vel, int on)
{
    if (note < 0 || note > 127)
        return;
    if (bit_get(mel_held, note)) {
        plat_midi_send(0x08u | (0x80u | pl_mel_ch) << 8 | (uint32_t)note << 16, TO_USB);
        bit_put(mel_held, note, 0);
    }
    if (!on)
        return;
    vel = vel < 1 ? 1 : vel > 127 ? 127 : vel;
    plat_midi_send(0x09u | (0x90u | pl_mel_ch) << 8 | (uint32_t)note << 16 | (uint32_t)vel << 24, TO_USB);
    bit_put(mel_held, note, 1);
}
static void mel_all_off(void)
{
    int n;
    for (n = 0; n < 128; n++)
        if (bit_get(mel_held, n))
            mel_note(n, 0, 0);
}

/* ----------------------------------------------------------- the clock --- */
static float pl_bpm(void)                  /* the piece's tempo, or the MIDI clock's it follows */
{
    float b = pl.ext && pl.ext_iv > 0.0f ? 2500.0f / pl.ext_iv : proj.bpm;
    return b < 20.0f ? 20.0f : b > 300.0f ? 300.0f : b;
}
static float pl_ms_clock(void) { return 2500.0f / pl_bpm(); }   /* ms a clock: 60000 / (bpm x 24) */

/* ------------------------------------------------- the conductor's out --- */
static void on_chord(void *u, const cn_chord_t *c)
{
    float half = (float)proj.slot[c->slot].len * (float)CN_CPS * pl_ms_clock() * 0.5f;
    (void)u;
    pl.chords++;
    pad_chord(c->notes, c->n, (uint32_t)(half < 1000.0f ? half : 1000.0f), plat_ms());
}

static void on_note(void *u, int track, int note, int vel, int on)
{
    (void)u;
    if (track == CN_T_ARP) {
        if (on) {
            pl.arps++;
            pl.seqs += proj.t1_seq;
            syn_on(note, vel);
        } else {
            syn_off(note);
        }
    } else if (track == CN_T_BASS) {
        if (on) {
            pl.basses++;
            bass_note(note, vel);
        } else if (bass_now == note) {
            bass_stop();
        }
    } else if (track == CN_T_MELODY) {
        pl.melodies += on != 0;
        mel_note(note, vel, on);
    }
}

/* ------------------------------------------------------------ the drums --- */
static void drm_load(uint32_t i)            /* a library pattern: its hits, its swing (the kit kept) */
{
    const dpat_t *q = &DRUM_LIB[i < DRUM_LIB_N ? i : 0];
    uint32_t v;
    for (v = 0; v < DR_VOICES; v++) {
        drm.gate[v] = q->gate[v];
        drm.acc[v] = q->acc[v];
        drm.chance[v] = 100;
    }
    drm.steps = 16;
    drm.swing = q->swing;
    drm.lib = (uint8_t)i;
}

static int32_t drm_due(uint32_t n)          /* step n's clock (the odd steps late by SWING) */
{
    int32_t at = (int32_t)n * CN_CPS;
    if ((n & 1u) && drm.swing > 50u)
        at += (int32_t)(((2 * (int)drm.swing - 100) * CN_CPS + 50) / 100);
    return at;
}

static void drm_step(uint32_t n)
{
    uint32_t s = n % (drm.steps ? drm.steps : 16u), v;
    pl.dpos = (int8_t)s;
    for (v = 0; v < DR_VOICES; v++) {
        if ((drm.mute >> v & 1u) || !(drm.gate[v] >> s & 1u))
            continue;
        if (drm.chance[v] < 100u) {
            drm_rnd = drm_rnd * 1664525u + 1013904223u;
            if ((drm_rnd >> 16) % 100u >= drm.chance[v])
                continue;
        }
        drum_hit((int)v, (int)(drm.acc[v] >> s & 1u));
    }
}

/* ------------------------------------------------------------- the piece --- */
static int pl_streq(const char *a, const char *b)
{
    while (*a && *a == *b) {
        a++;
        b++;
    }
    return *a == *b;
}

static void pl_fill(const prog_t *g)        /* a library progression into the playlist: its chords, key, tempo */
{
    int i, n = g->n < CN_SLOTS ? g->n : CN_SLOTS;
    for (i = 0; i < CN_SLOTS; i++) {
        const unsigned char *s = g->slot + 4 * i;
        cn_slot_t *d = &proj.slot[i];
        d->root = (uint8_t)(i < n ? s[0] % 12u : 0u);
        d->type = (uint8_t)(i < n && s[1] < HM_TYPES ? s[1] : 0u);
        d->voicing = (int8_t)(i < n ? snd_clamp((int32_t)s[2] - 3, HM_MIN_VOICING, HM_MAX_VOICING) : 0);
        d->len = (uint16_t)(i < n ? s[3] + 1u : 0u);
    }
    proj.section[0].start = 0;
    proj.section[0].length = (uint8_t)n;
    for (i = 1; i < CN_SECTIONS; i++) {
        proj.section[i].start = -1;
        proj.section[i].length = 4;
    }
    proj.key = g->key;
    proj.mode = g->minor ? 5u : 0u;
    proj.bpm = g->bpm;
}

/* a library pattern into a track: its 16 steps (the bass FOLLOW CHORD, the melody FOLLOW HOME), its swing */
static void pl_pat_load(uint32_t ti, int32_t i)
{
    const pat_t *p = ti == CN_T_BASS ? &BASS_LIB[snd_clamp(i, 0, BASS_LIB_N - 1)] : &MEL_LIB[snd_clamp(i, 0, MEL_LIB_N - 1)];
    cn_track_t *r = &proj.track[ti % CN_TRACKS];
    uint32_t j;
    for (j = 0; j < CN_STEPS; j++) {
        cn_step_t *q = &r->step[j];
        q->gate = p->step[3u * j];
        q->value = (int8_t)snd_clamp((int32_t)p->step[3u * j + 1u] - 64, -14, 21);
        q->len = p->step[3u * j + 2u];
        q->vel = q->gate ? 100u : 0u;
    }
    r->steps = CN_STEPS;
    r->follow = ti == CN_T_BASS ? CN_FOLLOW_CHORD : CN_FOLLOW_HOME;
    r->swing = p->swing;
}

static void pl_init(void)
{
    static const cn_out_t out = {on_chord, on_note, 0, 0};
    uint32_t i;
    __builtin_memset(&pl, 0, sizeof pl);  /* (as at power-on: the simulator's reboot keeps RAM) */
    pl.dpos = -1;
    __builtin_memset(&pad, 0, sizeof pad);
    pad.center = -1;
    __builtin_memset(&drm, 0, sizeof drm);
    cn_project_default(&proj);
    for (i = 0; i < PROGS_N; i++)
        if (pl_streq(PROGS[i].name, PL_START))
            break;
    pl_fill(&PROGS[i < PROGS_N ? i : 0]);
    for (i = 0; i < DRUM_LIB_N; i++)
        if (pl_streq(DRUM_LIB[i].name, "Soul Groove"))
            break;
    drm_load(i < DRUM_LIB_N ? i : 0);
    cn_init(&proj, &out, plat_ms() | 1u);
}

/* ------------------------------------------------------------ transport --- */
static void pl_halt(void)                   /* stopped: its sound let go (the tails ring on) */
{
    cn_stop();
    pl.playing = 0;
    pl.dpos = -1;
    pad_off();
    syn_off(-1);
    bass_stop();
    mel_all_off();
}

static void pl_start(void)
{
    pl.playing = 1;
    pl.t0 = pl.last_ms = plat_ms();
    pl.clocks = 0.0f;
    pl.dnext = 0;
    pl.ext_pulses = 0;
    cn_start(pl.t0);
    cn_tick_to(0);
}

static void pl_restart(void)               /* playing: from the top of the piece now (a scene loaded at a bar), the
                                             * drones gliding into its first chord */
{
    cn_stop();
    pl_start();
}

static void pl_tick(void)                   /* the main loop, as often as it can (about every millisecond) */
{
    uint32_t now = plat_ms();
    if (pad.g_done < pad.g_n)
        pad_run(now);
    if (!pl.playing)
        return;
    if (pl.ext) {                           /* a MIDI clock: its pulses, and the way to the next as time says */
        float f = (float)(now - pl.ext_last) / pl.ext_iv, at;
        at = (float)pl.ext_pulses + (f < 0.95f ? f : 0.95f);
        if (at > pl.clocks)
            pl.clocks = at;
    } else
        pl.clocks += (float)(now - pl.last_ms) / pl_ms_clock();
    pl.last_ms = now;
    {
        int32_t c = (int32_t)pl.clocks;
        if (c - drm_due(pl.dnext) > 4 * CN_CPS)   /* (far behind, a jump: on from here, not all at once) */
            pl.dnext = (uint32_t)(c / CN_CPS);
        while (drm_due(pl.dnext) <= c)
            drm_step(pl.dnext++);
        cn_tick_clock(c);
    }
    if (cn_ended())
        pl_halt();
}
