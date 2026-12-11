/* SPDX-License-Identifier: MIT
 * Copyright 2026 Kolbjørn Lyslo */
/* Conducting FM-1's live REC: REC (OCT- held: REPLACE) arms the keys to play into the selected track while the conductor
 * plays.
 *   OVERDUB    what is played goes in over what is there
 *   REPLACE    each step is cleared just before the playhead reaches it, what is played kept
 *   BASS, MELODY   a key's note into the pattern's nearest step: the value that, read through the track's FOLLOW,
 *                  sounds nearest the key (C4 the track's OCTAVE), its velocity, its LENGTH as long as it is held;
 *                  heard at once as the pattern will play it
 *   DRUMS      a hit into the grid's nearest step (velocity 100 and over: an ACCENT), heard at once
 *   SYNTH      its SEQ on: as BASS and MELODY, into its pattern; the arpeggio playing: the arpeggio moved in the key
 *              toward the key played, live: nothing kept, REC off puts it back
 *   DRONE      the keys transpose the playlist, as outside REC
 * Part of the unity build (app.c), after pages.c. */

static struct {
    uint8_t mode;                        /* 0 off, 1 OVERDUB, 2 REPLACE */
    struct {
        int8_t ti, step, note;           /* the track (-1 none), the step written (-1 none), the note sounding */
        int32_t t0;                      /* its clock at the down */
    } k[32];
    uint16_t writ[4];                    /* REPLACE: the steps played into this pass (BASS, MELODY, DRUMS, SYNTH) */
    int8_t next[4];                      /* REPLACE: the step cleared last, ahead of the playhead */
} rec;

static void rec_init(void)
{
    uint32_t i;
    __builtin_memset(&rec, 0, sizeof rec);
    for (i = 0; i < 32u; i++)
        rec.k[i].ti = -1;
    rec.next[0] = rec.next[1] = rec.next[2] = rec.next[3] = -1;
}

static void rec_set(int mode)            /* REC pressed (mode 1), with OCT- held (2): on in that mode, off if it was on */
{
    rec.mode = (uint8_t)(rec.mode ? 0 : mode);
    rec.writ[0] = rec.writ[1] = rec.writ[2] = rec.writ[3] = 0;
    rec.next[0] = rec.next[1] = rec.next[2] = rec.next[3] = -1;
    if (!rec.mode)
        cn_arp_target(-1);
    app_say(rec.mode ? "RECORD ON" : "RECORD OFF", rec.mode == 2u ? "REPLACE" : rec.mode ? "OVERDUB" : "");
}

static int32_t rec_now(void) { return (int32_t)pl.clocks; }

static int rec_value(const cn_track_t *t, const cn_chord_t *c, int target)   /* the step value sounding nearest */
{
    int v, best = 0, bd = 999;
    for (v = VMIN; v <= VMAX; v++) {
        int d = cn_resolve(t, c, v) - target;
        d = d < 0 ? -d : d;
        if (d < bd || (d == bd && (v < 0 ? -v : v) < (best < 0 ? -best : best))) {
            bd = d;
            best = v;
        }
    }
    return best;
}

static int rec_w(int ti) { return ti == CN_T_ARP ? 3 : ti - 1; }   /* a pattern's place in writ, next */

static void rec_hear(int ti, int note, int vel)   /* a key's note on the track's voice (vel 0: let go) */
{
    if (ti == CN_T_BASS) {
        if (vel)
            bass_note(note, vel);
        else if (bass_now == note)
            bass_stop();
    } else if (ti == CN_T_ARP) {
        if (vel)
            syn_on(note, vel);
        else
            syn_off(note);
    } else
        mel_note(note, vel, vel != 0);
}

/* a key on BASS, MELODY or SYNTH's pattern (ti CN_T_*): heard, and into the pattern while the conductor plays */
static void rec_key(int ti, uint32_t k, int note, int vel, int down)
{
    cn_track_t *t = &proj.track[ti];
    const cn_chord_t *c = cn_current();
    if (k >= 32u)
        return;
    if (!down) {
        if (rec.k[k].ti != ti)
            return;
        if (rec.k[k].step >= 0 && cn_playing()) {   /* its LENGTH: as held, in the track's steps */
            int div = cn_track_div(t), n = (rec_now() - rec.k[k].t0 + div / 2) / div;
            t->step[rec.k[k].step].len = (uint8_t)clampi(n, 1, CN_STEPS);
        }
        rec_hear(ti, rec.k[k].note, 0);
        rec.k[k].ti = -1;
        return;
    }
    {
        int target = note - 60 + 12 * (t->octave + 1), v = 0, heard = target, s = -1;
        if (c) {
            v = rec_value(t, c, target);
            heard = cn_resolve(t, c, v);
        }
        heard = heard < 0 ? 0 : heard > 127 ? 127 : heard;
        vel = vel < 1 ? 1 : vel > 127 ? 127 : vel;
        if (c && t->steps && (s = cn_track_near(ti, 0)) >= 0) {
            cn_step_t *p = &t->step[s];
            p->gate = 1;
            p->value = (int8_t)v;
            p->len = 1;
            p->vel = (uint8_t)vel;
            rec.writ[rec_w(ti)] |= (uint16_t)(1u << s);
        }
        rec.k[k].ti = (int8_t)ti;
        rec.k[k].step = (int8_t)s;
        rec.k[k].note = (int8_t)heard;
        rec.k[k].t0 = rec_now();
        rec_hear(ti, heard, vel);
    }
}

static void rec_drum(uint32_t v, int vel)   /* DRUMS: a hit into the grid's nearest step (playing) */
{
    uint32_t n = drm.steps ? drm.steps : 16u, s;
    if (!pl.playing || v >= DR_VOICES)
        return;
    s = (uint32_t)((rec_now() + CN_CPS / 2) / CN_CPS) % n;
    drm.gate[v] |= (uint16_t)(1u << s);
    if (vel >= 100)
        drm.acc[v] |= (uint16_t)(1u << s);
    else
        drm.acc[v] &= (uint16_t)~(1u << s);
    rec.writ[2] |= (uint16_t)(1u << s);
}

/* the keys' ups and downs with REC on: 1 taken (else they do what they do outside REC) */
static int rec_keys(uint32_t keys, uint32_t was)
{
    uint32_t k, down = keys & ~was, up = was & ~keys;
    int ti = ed.track == TR_BASS ? CN_T_BASS : ed.track == TR_MELODY ? CN_T_MELODY
           : ed.track == TR_SYNTH && proj.t1_seq ? CN_T_ARP : -1;
    if (!rec.mode || ed.track == TR_DRONE)
        return 0;
    for (k = 0; k < NKEYS && k < 32u; k++) {
        int note = 53 + (int)k;
        if (up >> k & 1u && rec.k[k].ti >= 0)
            rec_key(rec.k[k].ti, k, note, 0, 0);
        if (!(down >> k & 1u))
            continue;
        if (ed.track == TR_SYNTH && !proj.t1_seq)
            cn_arp_target(note);
        else if (ed.track == TR_DRUMS) {
            if (k < DR_VOICES) {
                int vel = (int)key_vel(k);
                drum_hit((int)k, vel >= 110);
                rec_drum(k, vel);
            }
        } else if (ti >= 0)
            rec_key(ti, k, note, (int)key_vel(k), 1);
    }
    return 1;
}

static void rec_tick(void)               /* REPLACE: the step ahead of the selected track's playhead cleared (what was
                                          * played into it this pass kept) */
{
    int w = ed.track == TR_BASS ? 0 : ed.track == TR_MELODY ? 1 : ed.track == TR_DRUMS ? 2
          : ed.track == TR_SYNTH && proj.t1_seq ? 3 : -1, ti = w == 3 ? CN_T_ARP : w + 1, cur, nx, n;
    if (rec.mode != 2u || !pl.playing || w < 0)
        return;
    if (w != 2) {
        const cn_track_t *t = &proj.track[ti];
        if (!t->steps || (cur = cn_track_pos(ti)) < 0)
            return;
        n = t->steps;
    } else {
        if (pl.dpos < 0)
            return;
        cur = pl.dpos;
        n = drm.steps ? drm.steps : 16;
    }
    nx = (cur + 1) % n;
    if (nx == rec.next[w])
        return;
    rec.next[w] = (int8_t)nx;
    if (rec.writ[w] >> nx & 1u) {        /* (played into this pass: kept, cleared on the next) */
        rec.writ[w] &= (uint16_t)~(1u << nx);
        return;
    }
    if (w != 2)
        proj.track[ti].step[nx].gate = 0;
    else {
        uint32_t v;
        for (v = 0; v < DR_VOICES; v++) {
            drm.gate[v] &= (uint16_t)~(1u << nx);
            drm.acc[v] &= (uint16_t)~(1u << nx);
        }
    }
}

/* the metronome (GLOBAL's METRONOME: while REC is on, or always): the rim on every beat, accented on the bar's first */
static void metro_tick(void)
{
    static int32_t seen = -1;
    int32_t b;
    if (!pl.playing) {
        seen = -1;
        return;
    }
    b = (int32_t)pl.clocks / 24;
    if (b == seen)
        return;
    seen = b;
    if (cfg.metro == 2u || (cfg.metro == 1u && rec.mode))
        drums_hit(5, b % 4 == 0);
}
