/* SPDX-License-Identifier: MIT
 * Copyright 2026 Kolbjørn Lyslo */
/* CONDUCTOR: a chord conductor for the FM-1. A playlist of chords plays the drones, an arpeggio, a bass line, a melody
 * (out over MIDI) and drums, all following it. Built on fm1-base (the platform), the audio engine (engine/dsp) and the
 * conductor (conductor/). One unity build, after the platform (device/unity.c, host/plat_host.c): gfx.c and announce.c
 * are in scope.
 *   sound.c   the sound's settings, and the engine's from them      lfo.c    the LFOs
 *   play.c    the clock, PLAY, the conductor's notes to the voices  pages.c  the pages, their knobs
 *   ui.c      the screen                                            here     the controls, the contract
 * The controls:
 *   PLAY            the conductor started, stopped (lit while it plays)
 *   HOME EDIT ENV ARP SEQ LFO SEL FX GLO   a button's first page, again its next (pages.c)
 *   SELECT          the track: DRONE, SYNTH, BASS, MELODY, DRUMS
 *   K1 .. K4        the page's four; OCT- held, its others (MIXER's pans, the LFOs' AMOUNTs)
 *   ALGO            the button's pages, either way (round at the ends)
 *   SAVE            its pages: SCENES (PLAY there: the scene chosen, started), NAME
 *   PRESETS         the selected track's library: the progressions (DRONE; SYNTH's arpeggio), the patterns (BASS,
 *                   MELODY, DRUMS; SYNTH's with its pattern on);
 *                   OCT- held, the track's sound presets
 *   REC             live recording into the selected track (rec.c), OCT- held REPLACE
 *   SEL             after a question (replace a scene, a preset?): yes; anything else, no
 *   the keys        DRUMS: the lowest eight play the drums; DRUM SEQ: x0x, the lowest 16 the steps of the voice
 *                   (OCT- held: accents), the next 8 the voice; REC on: into the track; else nothing yet */
#include "fastmath.h"
#include "frasil.h"                      /* the audio engine (engine/dsp, MPL-2.0): compiled apart (fm1.toml o2) */
#include "drums.h"
#include "bass.h"
#include "conductor.h"
#include "conductor.c"
#include "cn_harmony.c"

static void text_cat(char *d, const char *s)
{
    while (*d)
        d++;
    while (*s)
        *d++ = *s++;
    *d = 0;
}

static void int_text(int32_t v, char *b)
{
    char t[12];
    int n = 0;
    uint32_t u = (uint32_t)(v < 0 ? -v : v);
    do
        t[n++] = (char)('0' + u % 10u);
    while ((u /= 10u) && n < 11);
    if (v < 0)
        *b++ = '-';
    while (n)
        *b++ = t[--n];
    *b = 0;
}

static int text_len(const char *s)
{
    int n = 0;
    while (s[n])
        n++;
    return n;
}

static void upper(char *d, const char *s, uint32_t max)
{
    uint32_t i;
    for (i = 0; s[i] && i + 1u < max; i++)
        d[i] = s[i] >= 'a' && s[i] <= 'z' ? (char)(s[i] - 32) : s[i];
    d[i] = 0;
}

static const char *const NOTE_NAME[12] = {"C", "Db", "D", "Eb", "E", "F", "F#", "G", "Ab", "A", "Bb", "B"};

#include "sound.c"
#include "lfo.c"
#include "play.c"
#include "presets.c"
#include "store.c"
#include "pages.c"
#include "midi.c"
#include "rec.c"
#include "help.c"
#include "ui.c"

/* ------------------------------------------------------------ the audio --- */
void app_render(int32_t *lr, uint32_t n, uint32_t master_q12)
{
    frasil_render(lr, n, (float)master_q12 * (1.0f / 4096.0f));
}

void app_panic(void) { frasil_panic(); }

/* the render ran over 90 % of its time (the audio interrupt): one step lighter at once (fewer partials, then fewer
 * voices); a step given back after 4 s without one (engine_tick) */
static volatile uint32_t over_at;
void app_overload(void)
{
    over_at = plat_ms() | 1u;
    if (frasil_shed_level() < FR_SHED_TOP)
        frasil_shed(frasil_shed_level() + 1);
}
static void shed_calm(uint32_t now)
{
    static uint32_t back_at;
    if (frasil_shed_level() > 0 && now - over_at >= 4000u && now - back_at >= 4000u) {
        back_at = now;
        frasil_shed(frasil_shed_level() - 1);
    }
}

static float pushed_bpm;
void app_init(void)
{
    frasil_init(44100.0f);
    frasil_profile(plat_ticks24);          /* the render times its parts: on the FM-1, room made before a drone voice */
#if !defined(PLAT_HOST) && !defined(PLAT_WEB)
    frasil_budget((float)PLAT_TICKS_PER_US * 1e6f / 44100.0f);   /* rather than a render run over */
#endif
    snd_defaults();
    pl_init();
    pages_init();
    rec_init();
    store_boot();                        /* what played at power-off, the scenes' and presets' names */
    pushed_bpm = pl_bpm();
    snd_push(pushed_bpm);
}

/* ------------------------------------------------------------ the controls --- */
static struct {
    uint32_t keys, btn;                  /* held at the last input */
    uint32_t enc_at[NE];                 /* each encoder turned last (its acceleration) */
    int8_t pg;                           /* the page last seen */
    uint32_t act_at;                     /* the panel last touched (the screensaver) */
    uint32_t down_at[NB];                /* each button's press */
    uint8_t used[NB];                    /* ENV, SAVE: held for something else (SWELL, a key), no page on release */
    uint8_t both, both_done, oct_lock;   /* OCT- and OCT+ together (ANCHOR); a hold's jump done; OCT+ held since */
    uint32_t both_at;
    uint8_t swelling;                    /* ENV held: SWELL */
} in;

/* ANCHOR (OCT- and OCT+ together): the sound kept; together again, the sound glides back to it over 8 s (held a
 * second: back at once), the anchor then let go */
#define ANCHOR_MS 8000u
#define ANCHOR_HOLD 1000u
static struct {
    uint8_t set;
    sound_t snd;
} anc;

static void anchor_back(uint32_t ms, uint32_t now)
{
    uint32_t i;
    for (i = 0; i < SND_N; i++) {
        int16_t was = snd.v[i];
        snd.v[i] = anc.snd.v[i];
        snd_from[i] = !ms || SND[i].kind == SK_LIST || SND[i].kind == SK_ONOFF ? 0.0f : (float)(was - snd.v[i]);
    }
    __builtin_memcpy(snd.kit, anc.snd.kit, sizeof snd.kit);
    __builtin_memcpy(snd.lfo, anc.snd.lfo, sizeof snd.lfo);
    snd_mf = ms ? 1.0f : 0.0f;
    snd_m0 = now;
    snd_mdur = ms;
    snd_dirty = 1;
    anc.set = 0;
    app_say("BACK TO ANCHOR", ms ? "8 SECONDS" : "AT ONCE");
}

static void anchor_tap(uint32_t now)
{
    if (anc.set)
        anchor_back(ANCHOR_MS, now);
    else {
        anc.snd = snd;
        anc.set = 1;
        app_say("ANCHOR SET", "OCT- OCT+ AGAIN: BACK");
    }
}

/* SWELL (ENV held): every drone voice swells (the engine's pressure, as DRONE SHAPE's PRESSURE lets it), in and
 * out over SWELL_MS */
#define SWELL_HOLD 350u
#define SWELL_MS 1200.0f
static void swell_run(uint32_t now)
{
    static float lv;
    static uint32_t at;
    float t = in.swelling ? 1.0f : 0.0f, step = (float)(now - at) / SWELL_MS;
    at = now;
    if (lv == t)
        return;
    lv = lv < t ? (lv + step > t ? t : lv + step) : (lv - step < t ? t : lv - step);
    frasil_swell(lv);
}

#define HELP_HOLD 300u                   /* OCT+ held so long: the page's help card */
static float free_clocks;                /* the LFOs' clock while stopped */
static uint32_t free_at;

static void play_button(void)
{
    if (ed.pg >= 0 && PAGES[ed.pg].view == V_SCENES) {   /* SCENES: the scene chosen, playing (again: stopped) */
        uint32_t i = sto.sc_sel;
        if (!pl.playing || sto.scene != (int)i || sto.pending >= 0) {
            if (!(sto.sc_used >> i & 1u)) {
                scene_go(i);
                return;
            }
            if (pl.playing) {
                scene_go(i);
                return;
            }
            if (sc_load(i) == 0) {
                pl_start();
                app_say("PLAYING", sto.sc_name[i]);
            }
            scr.head = scr.view = scr.cells = 1;
            return;
        }
    }
    if (pl.playing) {
        pl_halt();
        app_say("CONDUCTOR", "STOPPED");
    } else {
        pl_start();
        app_say("CONDUCTOR", "PLAYING");
    }
    scr.head = 1;
}

static void preset_step(int32_t d)       /* PRESETS: the selected track's library, its next entry, loaded */
{
    static const char *const WHAT[4] = {"PROGRESSION", "BASS PATTERN", "MELODY PATTERN", "DRUM PATTERN"};
    uint32_t k = ed.track == TR_SYNTH && !proj.t1_seq ? 0u : lib_of(ed.track);   /* (SYNTH's arpeggio: the piece's) */
    int32_t n = lib_n(k);
    char t[32];
    ed.pick[k] = (uint8_t)(((int32_t)ed.pick[k] + (d > 0 ? 1 : -1) + n) % n);
    lib_load(k);
    upper(t, lib_name(k, ed.pick[k]), sizeof t);
    app_say(ed.track == TR_SYNTH && k == 2u ? "SYNTH PATTERN" : WHAT[k], t);
    scr.view = scr.cells = 1;
}

/* DRUM SEQ's keys, x0x: the lowest 16 the steps of the voice K1 chose (a hit on, or off; OCT- held, an accent on or
 * off), the next 8 the voice */
static void drum_keys(uint32_t k)
{
    uint32_t v = ed.dv % DR_VOICES, b = 1u << k;
    if (k >= 16u) {
        if (k - 16u < DR_VOICES) {
            ed.dv = (uint8_t)(k - 16u);
            app_say("VOICE", DRV_N[ed.dv]);
        }
    } else if (ed.alt) {
        drm.gate[v] |= b;
        drm.acc[v] ^= b;
    } else {
        drm.gate[v] ^= b;
        if (!(drm.gate[v] & b))
            drm.acc[v] &= (uint16_t)~b;
    }
    if (k < (drm.steps ? drm.steps : 16u))
        ed.dstep = (uint8_t)k;
    scr.view = scr.cells = 1;
}

static void keys_in(uint32_t keys, uint32_t btn)
{
    uint32_t k, down = keys & ~in.keys;
    if (btn >> B_SAVE & 1u) {            /* SAVE held: a key 1 .. 16 loads that scene (playing: at the next bar) */
        for (k = 0; k < 16u; k++)
            if (down >> k & 1u) {
                in.used[B_SAVE] = 1;
                sto.sc_sel = (uint8_t)k;
                scene_go(k);
                scr.view = scr.cells = 1;
            }
        return;
    }
    if (rec_keys(keys, in.keys))         /* REC: into the track */
        return;
    for (k = 0; k < NKEYS; k++) {
        if (!(down >> k & 1u))
            continue;
        if (ed.pg >= 0 && PAGES[ed.pg].view == V_DRUMS) {
            drum_keys(k);
        } else if (ed.track == TR_DRUMS && k < DR_VOICES) {   /* DRUMS: the lowest eight keys play them */
            uint32_t v = key_vel(k);
            drum_hit((int)k, v >= 110u);
        }                                /* (elsewhere nothing yet: what the keys do is to be decided) */
    }
}

static void input(void)
{
    uint32_t keys, btn = plat_buttons(), k, now = plat_ms();
    int32_t e;
    midi_in();
    touch_poll();
    keys = touch_keys();
    if ((btn & ~in.btn) || (keys & ~in.keys))
        in.act_at = now;
    if (scr.saver) {                     /* the screensaver: a button or a knob wakes the screen and does nothing
                                          * else; a key wakes it and plays */
        int any = (btn & ~in.btn) != 0;
        for (k = 0; k < NE; k++)
            any |= plat_enc((int)k) != 0;
        if (any || (keys & ~in.keys)) {
            scr.saver = 0;
            in.act_at = now;
            lcd_fill(0, 0, 240, 240, U_BG);
            app_redraw();
        }
        in.btn |= btn;                   /* (the buttons held: not pressed now) */
    }
    keys |= mi.keys;                     /* (MIDI's notes: as the keys) */
    keys_in(keys, btn);
    for (k = 0; k < NB; k++) {
        uint32_t bit = 1u << k, j;
        if (!(btn & bit) || (in.btn & bit))
            continue;
        if (ed.ask) {                    /* a question: SEL yes, another button no (and on to what it does) */
            ask_answer(k == B_SEL);
            scr.head = scr.view = 1;
            if (k == B_SEL)
                continue;
        }
        in.down_at[k] = now;
        in.used[k] = 0;
        if (k == B_ENV || k == B_SAVE)   /* (their page on release: held, SWELL or a scene by a key) */
            continue;
        if (k == B_PLAY)
            play_button();
        else if (k == B_REC) {
            rec_set(ed.alt ? 2 : 1);
            scr.head = 1;
        }
        for (j = 0; j < sizeof PAGE_BUTTONS; j++)
            if (k == PAGE_BUTTONS[j])
                nav_button(k);
    }
    for (k = B_ENV; ; k = B_SAVE) {      /* ENV, SAVE let go: their page, if held for nothing else */
        uint32_t bit = 1u << k;
        if ((in.btn & bit) && !(btn & bit) && !in.used[k])
            nav_button(k);
        if (k == B_SAVE)
            break;
    }
    if ((btn >> B_ENV & 1u) && !in.used[B_ENV] && now - in.down_at[B_ENV] >= SWELL_HOLD) {
        in.used[B_ENV] = 1;
        in.swelling = 1;
        app_say("SWELL", "");
    }
    if (!(btn >> B_ENV & 1u))
        in.swelling = 0;
    {                                    /* OCT- and OCT+: ANCHOR; OCT+ alone held: the help card */
        uint32_t both = (btn >> B_OCTDN & 1u) && (btn >> B_OCTUP & 1u), up = btn >> B_OCTUP & 1u;
        int help;
        if (both && !in.both) {          /* (armed: on the first let go, a tap; held a second, back at once) */
            in.both = 1;
            in.both_at = now;
            in.both_done = 0;
            in.oct_lock = 1;
        }
        if (both && !in.both_done && anc.set && now - in.both_at >= ANCHOR_HOLD) {
            in.both_done = 1;
            anchor_back(0, now);
        }
        if (!both && in.both) {
            if (!in.both_done)
                anchor_tap(now);
            in.both = 0;
        }
        if (!up)
            in.oct_lock = 0;             /* (OCT+ let go after ANCHOR: no help card on the way) */
        help = up && !in.oct_lock && now - in.down_at[B_OCTUP] >= HELP_HOLD;
        if (help != scr.help) {
            scr.help = (uint8_t)help;
            app_redraw();
        }
    }
    if (((btn >> B_OCTDN) & 1u) != ed.alt) {   /* OCT- held: the pages' other knobs */
        ed.alt = (uint8_t)((btn >> B_OCTDN) & 1u);
        scr.cells = 1;
    }
    if ((e = plat_enc(EN_SELECT)) != 0) {
        nav_track(e);
        scr.head = scr.view = scr.cells = 1;
    }
    if ((e = plat_enc(EN_PRESET)) != 0) {
        if (ed.alt)
            sound_step(e);                 /* OCT- held: the track's sound presets */
        else
            preset_step(e);
        scr.view = scr.cells = 1;
    }
    if ((e = plat_enc(EN_ALGO)) != 0 && ed.pg >= 0) {   /* ALGO: the button's pages, back and forth (round) */
        int n = page_count(ed.button), at = page_index(ed.pg);
        if (n > 1) {
            ed.pg = (int8_t)page_nth(ed.button, ed.track, ((at + e) % n + n) % n);
            page_shown();
        }
    }
    for (k = 0; k < 4u; k++) {
        uint32_t en = EN_K1 + k;
        uint16_t kn = page_knob(ed.pg, k);
        int32_t a;
        if ((e = plat_enc((int)en)) == 0)
            continue;
        in.act_at = now;
        a = now - in.enc_at[en] < 60u ? e * 4 : e;   /* (turned quickly: four steps a detent, a wide range) */
        in.enc_at[en] = now;
        if (ed.ask)
            ask_answer(0);
        if (kn == KN)
            continue;
        ctl_turn(kn, e, a);
        scr.turned_at[k] = now | 1u;
        scr.view = scr.cells = 1;
    }
    in.keys = keys;
    in.btn = btn;
    if (ed.pg != in.pg) {                /* another page: NAME's name kept, what it names */
        page_moved(in.pg, ed.pg);
        in.pg = ed.pg;
    }
    plat_glow(1);
    {
        uint32_t blink = now / 250u & 1u, l = (pl.playing ? 1u << B_PLAY : 0u) | 1u << ed.button;
        if (rec.mode && (rec.mode == 1u || blink))
            l |= 1u << B_REC;
        if (ed.ask && blink)
            l |= 1u << B_SEL;
        plat_leds(l, keys);
    }
}

static void engine_tick(void)            /* the main loop's: the conductor, the LFOs, the sound's settings */
{
    uint32_t now = plat_ms();
    pl_tick();
    free_clocks += (float)(now - free_at) / pl_ms_clock();
    free_at = now;
    {                                    /* a scene asked for while playing: loaded at the next bar, from its top */
        static int32_t bar_seen;
        int32_t bar = pl.playing ? (int32_t)pl.clocks / (4 * 24) : -1;
        if (sto.pending >= 0 && (!pl.playing || bar != bar_seen)) {
            uint32_t i = (uint32_t)sto.pending;
            sto.pending = -1;
            if (sc_load(i) == 0 && pl.playing)
                pl_restart();
            scr.head = scr.view = scr.cells = 1;
            bar = 0;
        }
        bar_seen = bar;
    }
    rec_tick();
    metro_tick();
    swell_run(now);
    midi_out_tick();
    snd_morph_run(now);
    lfo_run(now, pl.playing ? pl.clocks : free_clocks, pl_ms_clock());
    if (snd_dirty || pl_bpm() != pushed_bpm) {
        pushed_bpm = pl_bpm();
        snd_push(pushed_bpm);
    }
    shed_calm(now);
    {
        static uint32_t stored_at;
        if (now - stored_at >= 250u) {
            stored_at = now;
            store_tick(now, 0);
        }
    }
}

void app_input_only(void)
{
    input();
    engine_tick();
}

void app_ui_init(void)
{
    touch_on(1);
    lcd_fill(0, 0, 240, 240, U_BG);
    free_at = plat_ms();
    in.act_at = plat_ms();
    scr.saver = 0;
    scr.head = scr.view = scr.cells = 1;
}

void app_frame(void)
{
    input();
    engine_tick();
    if (!scr.saver && cfg.saver && plat_ms() - in.act_at > (uint32_t)cfg.idle * 60000u)
        saver_on();
    if (scr.saver)
        saver_step(plat_ms());
    else
        ui_draw();
}

/* ------------------------------------------------------- the simulator --- */
#ifdef PLAT_HOST
#include <stdio.h>
#include <string.h>
int app_expect(const char *what, int *got)
{
    const cn_chord_t *c = cn_current();
    if (!strncmp(what, "msg:", 4)) {     /* 1 the screen's message (its two lines, a space between) has the words
                                            after "msg:" in it, "_" for a space */
        char m[64], w[64];
        uint32_t i;
        snprintf(m, sizeof m, "%s %s", scr.msg[0], scr.msg[1]);
        snprintf(w, sizeof w, "%s", what + 4);
        for (i = 0; w[i]; i++)
            if (w[i] == '_')
                w[i] = ' ';
        *got = strstr(m, w) != 0;
    } else if (!strcmp(what, "play"))    /* 1 playing */
        *got = pl.playing;
    else if (!strcmp(what, "slot"))      /* the chord's slot, -1 none */
        *got = c ? c->slot : -1;
    else if (!strcmp(what, "root"))      /* the chord's root (TRANSPOSE on it), -1 none */
        *got = c ? c->root : -1;
    else if (!strcmp(what, "transpose"))
        *got = proj.transpose;
    else if (!strcmp(what, "bpm"))
        *got = (int)(pl_bpm() + 0.5f);
    else if (!strcmp(what, "chords"))    /* counted since power-on: chords, arp notes, bass notes, melody notes */
        *got = (int)pl.chords;
    else if (!strcmp(what, "arps"))
        *got = (int)pl.arps;
    else if (!strcmp(what, "basses"))
        *got = (int)pl.basses;
    else if (!strcmp(what, "mels"))
        *got = (int)pl.melodies;
    else if (!strcmp(what, "dpos"))
        *got = pl.dpos;
    else if (!strcmp(what, "dhits"))
        *got = (int)drums_hits();
    else if (!strcmp(what, "padn")) {    /* the drone notes sounding */
        int n, k = 0;
        for (n = 0; n < 128; n++)
            k += bit_get(pad.snd, n);
        *got = k;
    } else if (!strcmp(what, "padpcs")) {   /* 1: the drones hold the chord's pitch classes, glided all the way */
        int n, i, ok = c && pad.g_done >= pad.g_n;
        for (n = 0; ok && n < 128; n++)
            if (bit_get(pad.snd, n)) {
                int inc = 0;
                for (i = 0; i < c->n; i++)
                    inc |= (c->notes[i] % 12 + 12) % 12 == n % 12;
                ok = inc;
            }
        *got = ok;
    } else if (!strncmp(what, "meter", 5)) {   /* meterN x 100: 0 drones, 1 bass, 2 arp, 3 reverb; 4 drums; meterNon */
        float m[4];
        int i = atoi(what + 5);
        frasil_meters(m);
        *got = (int)((i == 4 ? frasil_drums_meter() : m[i & 3]) * 100.0f + 0.5f);
        if (!strcmp(what + 6, "on"))
            *got = *got > 1;
    } else if (!strcmp(what, "lib"))     /* LIBRARY's progression picked */
        *got = ed.pick[0];
    else if (!strcmp(what, "shed"))
        *got = frasil_shed_level();
    else if (!strcmp(what, "page"))      /* the page shown (PAGES' index), -1 NOT AVAILABLE */
        *got = ed.pg;
    else if (!strcmp(what, "track"))
        *got = ed.track;
    else if (!strcmp(what, "edslot"))    /* the slot PROGRESSION and HARMONY edit */
        *got = ed.slot;
    else if (!strncmp(what, "sv", 2))    /* svN: sound setting N's value */
        *got = snd.v[atoi(what + 2) % SND_N];
    else if (!strncmp(what, "mod", 3))   /* modN: what the LFOs add to setting N now, x 10 */
        *got = (int)(snd_mod[atoi(what + 3) % SND_N] * 10.0f);
    else if (!strncmp(what, "slotroot", 8))   /* slotrootN, slottypeN, slotlenN: slot N as written */
        *got = proj.slot[atoi(what + 8) % CN_SLOTS].root;
    else if (!strncmp(what, "slottype", 8))
        *got = proj.slot[atoi(what + 8) % CN_SLOTS].type;
    else if (!strncmp(what, "slotlen", 7))
        *got = proj.slot[atoi(what + 7) % CN_SLOTS].len;
    else if (!strcmp(what, "bsteps"))    /* the bass's pattern: its STEPS */
        *got = proj.track[CN_T_BASS].steps;
    else if (!strncmp(what, "kv", 2)) {  /* kvN: knob N's sound setting on the page shown (OCT- as held), -999 none */
        uint16_t k = page_knob(ed.pg, (uint32_t)atoi(what + 2) & 3u);
        *got = k < SND_N ? snd.v[k] : -999;
    } else if (!strncmp(what, "lfoon", 5))   /* lfoonN: 1 an LFO moves setting N now */
        *got = snd_mod[atoi(what + 5) % SND_N] != 0.0f;
    else if (!strcmp(what, "drumlib"))
        *got = drm.lib;
    else if (!strcmp(what, "scene"))     /* the scene loaded last, -1 none */
        *got = sto.scene;
    else if (!strcmp(what, "scsel"))
        *got = sto.sc_sel;
    else if (!strcmp(what, "scused"))    /* a bit each scene saved */
        *got = sto.sc_used;
    else if (!strncmp(what, "prused", 6))   /* prusedN: a bit each user preset saved, track N (0 DRONE 1 SYNTH 2 BASS 3 DRUMS) */
        *got = sto.pr_used[atoi(what + 6) & 3];
    else if (!strncmp(what, "prsel", 5))
        *got = sto.pr_sel[atoi(what + 5) & 3];
    else if (!strcmp(what, "pending"))
        *got = sto.pending;
    else if (!strcmp(what, "morph"))     /* MORPH's way to go x 100: 100 just loaded, 0 there */
        *got = (int)(snd_mf * 100.0f + 0.5f);
    else if (!strcmp(what, "rec"))       /* 0 off, 1 OVERDUB, 2 REPLACE */
        *got = rec.mode;
    else if (!strcmp(what, "saves"))     /* the store's writes, counted; its failures */
        *got = (int)sto.saves;
    else if (!strcmp(what, "fails"))
        *got = (int)sto.fails;
    else if (!strcmp(what, "ask"))
        *got = ed.ask;
    else if (!strcmp(what, "nmkind"))
        *got = nm.kind;
    else if (!strcmp(what, "mch"))
        *got = pl_mel_ch;
    else if (!strcmp(what, "anchor"))    /* 1 an ANCHOR set */
        *got = anc.set;
    else if (!strcmp(what, "swell"))     /* 1 SWELL on (ENV held) */
        *got = in.swelling;
    else if (!strcmp(what, "help"))      /* 1 the help card shown */
        *got = scr.help;
    else if (!strcmp(what, "nout"))      /* 1 NOTES OUT on */
        *got = nout_on;
    else if (!strcmp(what, "t1seq"))     /* 1 SYNTH plays its pattern (ARP's MODE OFF) */
        *got = proj.t1_seq;
    else if (!strcmp(what, "seqnotes"))  /* SYNTH's pattern's notes, counted since power-on */
        *got = (int32_t)pl.seqs;
    else if (!strcmp(what, "dv"))        /* the drum voice edited */
        *got = ed.dv;
    else if (!strncmp(what, "dacc", 4))  /* daccN: drum voice N's accents, a bit a step */
        *got = drm.acc[atoi(what + 4) % DR_VOICES];
    else if (!strncmp(what, "dgate", 5))   /* dgateN: drum voice N's hits, a bit a step */
        *got = drm.gate[atoi(what + 5) % DR_VOICES];
    else if (!strncmp(what, "bgate", 5))   /* bgateN, mgateN: the bass's, the melody's step N: 1 a note */
        *got = proj.track[CN_T_BASS].step[atoi(what + 5) % CN_STEPS].gate;
    else if (!strncmp(what, "sgate", 5))   /* sgateN: SYNTH's pattern's step N: 1 a note */
        *got = proj.track[CN_T_ARP].step[atoi(what + 5) % CN_STEPS].gate;
    else if (!strncmp(what, "mgate", 5))
        *got = proj.track[CN_T_MELODY].step[atoi(what + 5) % CN_STEPS].gate;
    else if (!strcmp(what, "bcount") || !strcmp(what, "mcount")) {   /* the bass's, the melody's steps that play */
        const cn_track_t *r = &proj.track[what[0] == 'b' ? CN_T_BASS : CN_T_MELODY];
        int i, n = 0;
        for (i = 0; i < r->steps; i++)
            n += r->step[i].gate != 0;
        *got = n;
    } else if (!strcmp(what, "saver"))   /* 1 the screensaver on */
        *got = scr.saver;
    else if (!strcmp(what, "ext"))       /* 1 following a MIDI clock */
        *got = pl.ext;
    else if (!strcmp(what, "pulses"))    /* MIDI clocks in, counted */
        *got = (int)mi.pulses_in;
    else if (!strcmp(what, "clocks"))    /* the conductor's clocks since PLAY */
        *got = (int)pl.clocks;
    else if (!strcmp(what, "mkeys"))     /* the keys MIDI holds */
        *got = (int)mi.keys;
    else if (!strcmp(what, "keysch"))
        *got = cfg.keys_ch;
    else if (!strcmp(what, "arpshift"))
        *got = cn_arp_shift();
    else if (!strcmp(what, "keysok"))    /* 1: every setting's key is its own (sound.c snd_key) */
    {
        uint32_t i, j;
        *got = 1;
        for (i = 0; i < SND_N; i++)
            for (j = i + 1u; j < SND_N; j++)
                if (snd_key(i) == snd_key(j))
                    *got = 0;
    }
    else
        return 0;
    return 1;
}
#endif
