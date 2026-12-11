/* SPDX-License-Identifier: MIT
 * Copyright (C) 2026 Kolbjørn Lyslo */
/* Conducting FM-1's DRUMS (drums.h): eight voices made as an analogue drum machine makes them, cheaply.
 *   BD   a sine falling in pitch from 3.5 times its own (30 ms), a click of noise (SNAP), soft-clipped
 *   SNR  two sines (its body, 60 ms) and noise high-passed (the wires: DECAY), SNAP the wires' share
 *   CLP  noise band-passed at 1.1 kHz, three bursts 10 ms apart, then its tail (DECAY)
 *   CHH  six square waves at a cymbal's odd ratios with noise (SNAP), high-passed at 7 kHz, short
 *   OHH  the same, long; a CHH cuts it (a hi-hat's pedal)
 *   P1   a rim: two sines, 1.7 kHz and 480 Hz, very short, a click
 *   P2   a tom: a sine falling from 1.6 times its pitch (80 ms)
 *   CYM  the squares higher with more noise, high-passed at 5 kHz, long
 * Only the voices sounding are computed. A voice's level the square of LEVEL; an accented hit at 1, another at
 * 1 - ACCENT / 2. */
#include "drums.h"
#include "dsp.h"

drums_params_t drums_p = {
    .tune = {0}, .decay = {0.4f, 0.4f, 0.4f, 0.3f, 0.4f, 0.3f, 0.4f, 0.5f},
    .level = {0.85f, 0.75f, 0.7f, 0.6f, 0.6f, 0.65f, 0.7f, 0.5f},
    .snap = {0.4f, 0.5f, 0.5f, 0.3f, 0.3f, 0.5f, 0.2f, 0.5f},
    .accent = 0.5f, .bus = 0.8f, .tone = 1.0f};

#define DQ 16u                           /* the hits queued (any context in, the render out) */
static volatile uint8_t q_ev[DQ];
static volatile uint32_t q_in, q_out;
static volatile uint8_t q_stop;

typedef struct {
    float env, kenv;                     /* the level's envelope and its fall a sample */
    float pe, kpe;                       /* the pitch's (or the body's, the bursts') */
    float ce, kce;                       /* the click's */
    float ph, ph2;                       /* the sines' phases, in turns */
    float f, f2;                         /* their frequencies, Hz */
    float z1, z2, z3;                    /* filter states */
    float vel, t;
    uint32_t sq[6];                      /* the squares' phases */
    uint32_t dq[6];
    uint8_t on;
} dv_t;

static dv_t V[DR_VOICES] BR_POOL;     /* (the pool: main RAM is nearly full; zeroed at start, every voice off) */
static uint32_t nz = 22222u, hits;
static float tl, tr;                     /* TONE's low-pass, each side */

static const float SQ_HZ[6] = {205.3f, 304.4f, 369.6f, 522.7f, 540.0f, 800.0f};   /* (a cymbal's ratios) */

void drums_hit(int voice, int accent)
{
    uint32_t i = q_in;
    if (voice < 0 || voice >= DR_VOICES || i - q_out >= DQ)
        return;
    q_ev[i % DQ] = (uint8_t)(voice | (accent ? 8 : 0));
    __asm__ volatile("" ::: "memory");
    q_in = i + 1u;
}

void drums_stop(void) { q_stop = 1; }
uint32_t drums_hits(void) { return hits; }
int drums_active(void)
{
    int v, n = 0;
    for (v = 0; v < DR_VOICES; v++)
        n += V[v].on;
    return n;
}

static inline float noise(void)
{
    nz ^= nz << 13;
    nz ^= nz >> 17;
    nz ^= nz << 5;
    return (float)(int32_t)nz * (1.0f / 2147483648.0f);
}

static float fall(float sec)             /* a sample's factor: to 1/1000 over sec */
{
    return fm_expf(-6.9f * BR_INV_FS / (sec > 0.001f ? sec : 0.001f));
}

static void start(int v, int acc)
{
    dv_t *d = &V[v];
    const float t = fm_exp2f(drums_p.tune[v]), dc = drums_p.decay[v] < 0.0f ? 0.0f : drums_p.decay[v] > 1.0f ? 1.0f : drums_p.decay[v];
    uint32_t i;
    d->vel = acc ? 1.0f : 1.0f - 0.5f * drums_p.accent;
    d->env = 1.0f;
    d->pe = 1.0f;
    d->ce = 1.0f;
    d->ph = d->ph2 = 0.0f;
    d->t = 0.0f;
    d->kce = fall(0.004f);
    switch (v) {
    case 0:                              /* BD: 0.12 .. 1.4 s */
        d->f = 50.0f * t;
        d->kenv = fall(0.12f * fm_powf(11.0f, dc));
        d->kpe = fall(0.03f);
        break;
    case 1:                              /* SNR: the wires 0.08 .. 0.6 s, the body 60 ms */
        d->f = 185.0f * t;
        d->f2 = 330.0f * t;
        d->kenv = fall(0.08f * fm_powf(7.5f, dc));
        d->kpe = fall(0.06f);
        d->z1 = d->z2 = 0.0f;
        break;
    case 2:                              /* CLP: its tail 0.1 .. 0.8 s */
        d->f = 1100.0f * t;
        d->kenv = fall(0.1f * fm_powf(8.0f, dc));
        d->kpe = fall(0.0025f);
        break;
    case 3:                              /* CHH: 0.02 .. 0.3 s; OHH cut */
    case 4:                              /* OHH: 0.15 .. 1.5 s */
    case 7:                              /* CYM: 0.4 .. 3 s */
        if (v == 3)
            V[4].on = 0;
        d->kenv = v == 3 ? fall(0.02f * fm_powf(15.0f, dc)) : v == 4 ? fall(0.15f * fm_powf(10.0f, dc))
                                                                     : fall(0.4f * fm_powf(7.5f, dc));
        for (i = 0; i < 6u; i++) {
            float hz = SQ_HZ[i] * t * (v == 7 ? 1.5f : 1.0f);
            d->dq[i] = (uint32_t)(hz * BR_INV_FS * 4294967296.0f);
        }
        d->z1 = d->z2 = d->z3 = 0.0f;
        break;
    case 5:                              /* P1, a rim: 0.01 .. 0.12 s */
        d->f = 1700.0f * t;
        d->f2 = 480.0f * t;
        d->kenv = fall(0.01f * fm_powf(12.0f, dc));
        break;
    default:                             /* P2, a tom: 0.1 .. 1 s */
        d->f = 120.0f * t;
        d->kenv = fall(0.1f * fm_powf(10.0f, dc));
        d->kpe = fall(0.08f);
        break;
    }
    d->on = 1;
    hits++;
}

void drums_render(float *l, float *r, uint32_t n)
{
    float bus = drums_p.bus * drums_p.bus, tn = drums_p.tone, kt, dv = drums_p.drive, pn = drums_p.pan;
    float dk = 1.0f + 15.0f * dv * dv, dmk = 1.0f / fm_sqrtf(dk);   /* DRIVE: into tanh, x1 .. x16, its level kept
                                                                     * near (the quiet parts up: a drive's) */
    float gl = pn > 0.0f ? fm_sin_turns(0.25f - 0.25f * pn) : 1.0f, gr = pn < 0.0f ? fm_sin_turns(0.25f + 0.25f * pn) : 1.0f;
    uint32_t i;
    int v;
    if (q_stop) {
        q_stop = 0;
        q_out = q_in;
        for (v = 0; v < DR_VOICES; v++)
            V[v].on = 0;
    }
    while (q_out != q_in) {
        uint8_t e = q_ev[q_out % DQ];
        start(e & 7, e & 8);
        q_out++;
    }
    kt = tn >= 0.999f ? 1.0f : 1.0f - fm_expf(-6.2831853f * 800.0f * fm_exp2f(4.6f * tn) * BR_INV_FS);
    for (i = 0; i < n; i++) {
        float s = 0.0f, sl = 0.0f, sr = 0.0f;
        for (v = 0; v < DR_VOICES; v++) {
            dv_t *d = &V[v];
            float y, g;
            uint32_t k;
            if (!d->on)
                continue;
            g = drums_p.level[v] * drums_p.level[v] * d->vel;
            switch (v) {
            case 0: {
                float f = d->f * (1.0f + 2.5f * d->pe);
                y = fm_sin_turns(d->ph) * d->env;
                d->ph += f * BR_INV_FS;
                d->ph -= d->ph >= 1.0f ? 1.0f : 0.0f;
                y += noise() * d->ce * 0.6f * drums_p.snap[v];
                y = br_soft(1.6f * y) * 0.8f;
                d->pe *= d->kpe;
                break;
            }
            case 1: {
                float x = noise(), body = (fm_sin_turns(d->ph) + 0.6f * fm_sin_turns(d->ph2)) * d->pe;
                d->ph += d->f * BR_INV_FS;
                d->ph -= d->ph >= 1.0f ? 1.0f : 0.0f;
                d->ph2 += d->f2 * BR_INV_FS;
                d->ph2 -= d->ph2 >= 1.0f ? 1.0f : 0.0f;
                d->z1 += 0.25f * (x - d->z1);   /* (the wires: the noise's highs) */
                y = body * (0.55f - 0.3f * drums_p.snap[v]) + (x - d->z1) * d->env * (0.35f + 0.45f * drums_p.snap[v]);
                d->pe *= d->kpe;
                break;
            }
            case 2: {
                float x = noise(), fc = 2.0f * fm_sin_turns(0.5f * d->f * BR_INV_FS), bp, burst;
                d->z2 += fc * d->z1;     /* (Chamberlin's state variable: its band-pass) */
                bp = x - d->z2 - 0.7f * d->z1;
                d->z1 += fc * bp;
                d->t += BR_INV_FS;
                if (d->t < 0.03f) {      /* the three bursts, then the tail */
                    float ph = d->t - (float)(int)(d->t * 100.0f) * 0.01f;
                    burst = fm_expf(-ph * 400.0f);
                } else
                    burst = d->env;
                y = d->z1 * burst * (1.1f + 0.6f * drums_p.snap[v]);
                if (d->t >= 0.03f)
                    d->env *= d->kenv;
                d->env = d->t < 0.03f ? 1.0f : d->env;
                break;
            }
            case 3:
            case 4:
            case 7: {
                float m = 0.0f, x, hp;
                for (k = 0; k < 6u; k++) {
                    d->sq[k] += d->dq[k];
                    m += (int32_t)d->sq[k] < 0 ? 1.0f : -1.0f;
                }
                x = m * (1.0f / 6.0f) * (1.0f - 0.6f * drums_p.snap[v]) + noise() * (0.3f + 0.6f * drums_p.snap[v]);
                d->z1 += (v == 7 ? 0.5f : 0.63f) * (x - d->z1);   /* two high-passes: ~5 kHz, ~7 kHz */
                hp = x - d->z1;
                d->z2 += (v == 7 ? 0.5f : 0.63f) * (hp - d->z2);
                y = (hp - d->z2) * d->env * 1.4f;
                break;
            }
            case 5: {
                y = (fm_sin_turns(d->ph) + 0.8f * fm_sin_turns(d->ph2)) * d->env * 0.6f + noise() * d->ce * 0.5f * drums_p.snap[v];
                d->ph += d->f * BR_INV_FS;
                d->ph -= d->ph >= 1.0f ? 1.0f : 0.0f;
                d->ph2 += d->f2 * BR_INV_FS;
                d->ph2 -= d->ph2 >= 1.0f ? 1.0f : 0.0f;
                break;
            }
            default: {
                float f = d->f * (1.0f + 0.6f * d->pe);
                y = fm_sin_turns(d->ph) * d->env + noise() * d->ce * 0.3f * drums_p.snap[v];
                d->ph += f * BR_INV_FS;
                d->ph -= d->ph >= 1.0f ? 1.0f : 0.0f;
                d->pe *= d->kpe;
                break;
            }
            }
            if (v != 2)
                d->env *= d->kenv;
            d->ce *= d->kce;
            y *= g;
            if (v == 3 || v == 4 || v == 7) {   /* (the metal a little right, the rim and the tom a little left) */
                sl += 0.85f * y;
                sr += 1.15f * y;
            } else if (v == 5 || v == 6) {
                sl += 1.15f * y;
                sr += 0.85f * y;
            } else
                s += y;
            if (d->env < 0.0005f && (v != 2 || d->t >= 0.03f))
                d->on = 0;
        }
        sl = (sl + s) * bus * 1.0f;
        sr = (sr + s) * bus * 1.0f;
        tl += (sl - tl) * kt;
        tr += (sr - tr) * kt;
        if (dv > 0.001f) {
            l[i] += fm_tanhf(tl * dk) * dmk * gl;
            r[i] += fm_tanhf(tr * dk) * dmk * gr;
        } else {
            l[i] += tl * gl;
            r[i] += tr * gr;
        }
    }
    tl = fm_flush(tl);
    tr = fm_flush(tr);
    for (v = 0; v < DR_VOICES; v++) {
        V[v].z1 = fm_flush(V[v].z1);
        V[v].z2 = fm_flush(V[v].z2);
    }
}
