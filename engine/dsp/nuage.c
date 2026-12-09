/* SPDX-License-Identifier: MPL-2.0
 * Copyright (C) 2026 Styves Goupil
 * Copyright (C) 2026 Kolbjørn Lyslo */
/* NUAGE in CONDUCTOR: the STEREO DELAY (nuage.h), in CLOUD's place.
 *
 * in L, R -> low cut -> to half the rate (a pair's mean) -> two lines, 16-bit, a write each half-rate sample
 *
 * WIDTH 0: a stereo echo, each side its own line, its own repeats. WIDTH 1: ping-pong, the input (both sides) into the
 * left line, the left's repeats into the right, the right's back into the left. Between, a blend of the two.
 * The feedback through a low-pass (TONE) and a high-pass (~100 Hz): the repeats darker each time round, never muddy.
 * The time glides to its target (a tape's bend, no click), and WOW sways it a little. FREEZE: the input shut, the
 * repeats fed back whole and unfiltered: they hold.
 * Back to the full rate: a step between each pair (the mean of the last and this), then the sample. */
#include "dsp.h"
#include "nuage.h"

/* a line's samples at the rate: the longest time, WOW's sway and a few to spare, at half the rate */
#define WOW_S 0.0025f
#define DN(fs) ((uint32_t)((float)(fs) * 0.5f * (NUAGE_TIME_MAX + WOW_S) + 0.5f) + 8u)
#define DQ 16384.0f                      /* a line's int16 is DQ x: +-2.0 of headroom */
#define IDQ (1.0f / 16384.0f)

static int16_t dl[2][DN(BR_FS_MAX)] BR_POOL;
#if BR_FS_CONST
#define dn DN(44100)
#else
static uint32_t dn = DN(44100);          /* (nuage_init: at the rate) */
#endif

static struct {
    uint32_t w;                          /* the write position, half-rate samples */
    uint32_t zrun;                       /* half-rate samples the lines were written nothing but 0 (dn on: empty) */
    float d, d_t;                        /* the time now and its target, half-rate samples */
    float fb, fb_t;                      /* FEEDBACK */
    float tla;                           /* TONE: the low-pass's coefficient (half rate) */
    float wid, wid_t;                    /* WIDTH */
    float frz, frz_t;                    /* FREEZE, 0..1 */
    float depth, depth_t;                /* WOW's depth, half-rate samples */
    float ph;                            /* WOW's phase, 0..1 */
    float hpa;                           /* the low cut's coefficient (full rate) */
    float hpl, hpr;                      /* the low cut's states */
    float lp[2], hp[2];                  /* the feedback's filters, a line each */
    float prev[2];                       /* the last output, for the step between */
} nd;

static void lines_clear(void)
{
    uint32_t i;
    for (i = 0; i < DN(BR_FS_MAX); i++)
        dl[0][i] = dl[1][i] = 0;
    nd.zrun = dn;
}

static void states_clear(void)
{
    nd.hpl = nd.hpr = 0.0f;
    nd.lp[0] = nd.lp[1] = nd.hp[0] = nd.hp[1] = nd.prev[0] = nd.prev[1] = 0.0f;
}

void nuage_init(void)
{
#if !BR_FS_CONST
    dn = DN(br_fs);
#endif
    nd.w = 0;
    lines_clear();
    states_clear();
    nd.d = nd.d_t = 0.375f * BR_FS * 0.5f;
    nd.fb = nd.fb_t = 0.4f;
    nd.tla = 0.5f;
    nd.wid = nd.wid_t = 1.0f;
    nd.frz = nd.frz_t = 0.0f;
    nd.depth = nd.depth_t = 0.0f;
    nd.ph = 0.0f;
    nd.hpa = 0.0f;
}

void nuage_hush(void)
{
    lines_clear();
    states_clear();
}

void nuage_clear(void)
{
    lines_clear();
    nd.prev[0] = nd.prev[1] = 0.0f;
}

/* Perform LIVE's (frasil_lv): WOW's phase; then eight fields CLOUD told (its lines' sways and its shimmer's phase),
 * kept so that a state saved before reads the same way */
void nuage_lv(br_live *c)
{
    float dummy = 0.0f;
    uint32_t j;
    c->f32(c, &nd.ph);
    for (j = 0; j < 8u; j++)
        c->f32(c, &dummy);
}

void nuage_set(const nuage_params_t *p)
{
    float hs = BR_FS * 0.5f, fc, t = br_clampf(p->time_s, 0.02f, NUAGE_TIME_MAX), m = br_clampf(p->mod, 0.0f, 1.0f);
    nd.d_t = t * hs;
    nd.fb_t = 0.92f * br_clampf(p->decay, 0.0f, 1.0f);
    fc = 1200.0f * fm_powf(10000.0f / 1200.0f, br_clampf(p->damp, 0.0f, 1.0f));
    nd.tla = 1.0f - fm_expf(-6.2831853f * fc / hs);
    nd.wid_t = br_clampf(p->width, 0.0f, 1.0f);
    nd.frz_t = p->freeze ? 1.0f : 0.0f;
    nd.depth_t = WOW_S * hs * m * m;
    nd.hpa = 6.2831853f * 20.0f * fm_powf(25.0f, br_clampf(p->lowcut, 0.0f, 1.0f)) * BR_INV_FS;
}

static inline float dl_get(uint32_t c, float age)   /* (1 <= age < dn - 1: no modulo, the FM-1's division is slow) */
{
    uint32_t k = (uint32_t)age, i = nd.w + dn - k, j;
    float f = age - (float)k;
    i -= i >= dn ? dn : 0u;
    j = i ? i - 1u : dn - 1u;
    return ((float)dl[c][i] + ((float)dl[c][j] - (float)dl[c][i]) * f) * IDQ;
}

static inline int dl_put(uint32_t c, float x)   /* 1: it wrote 0 */
{
    x = br_clampf(x * DQ, -32767.0f, 32767.0f);
    dl[c][nd.w] = (int16_t)x;
    return dl[c][nd.w] == 0;
}

void nuage_process(const float *in_l, const float *in_r, float *out_l, float *out_r, uint32_t n)
{
    uint32_t i, c;
    int quiet = 1;
    float kd = br_k(0.0015f), kp = br_k(0.004f), khp = 1.0f - fm_expf(-6.2831853f * 100.0f / (BR_FS * 0.5f));
    float dph = 0.55f * 2.0f * BR_INV_FS, hpa = nd.hpa;
    for (i = 0; i < n && quiet; i++)
        quiet = in_l[i] == 0.0f && in_r[i] == 0.0f;
    if (quiet && nd.zrun >= dn && nd.lp[0] == 0.0f && nd.lp[1] == 0.0f && nd.hp[0] == 0.0f && nd.hp[1] == 0.0f &&
        nd.prev[0] == 0.0f && nd.prev[1] == 0.0f) {
        for (i = 0; i < n; i++)          /* (nothing in, nothing in the lines: nothing out, the settings gliding on) */
            out_l[i] = out_r[i] = 0.0f;
        for (i = 0; i + 1u < n; i += 2u) {
            nd.d += (nd.d_t - nd.d) * kd;
            nd.fb += (nd.fb_t - nd.fb) * kp;
            nd.wid += (nd.wid_t - nd.wid) * kp;
            nd.frz += (nd.frz_t - nd.frz) * kp;
            nd.depth += (nd.depth_t - nd.depth) * kp;
        }
        nd.hpl = nd.hpr = 0.0f;
        return;
    }
    for (i = 0; i + 1u < n; i += 2u) {
        float xl, xr, mono, y[2], f[2], g, inp, wd, dd, sway;
        nd.hpl += hpa * (in_l[i] - nd.hpl);   /* the low cut, a pair at full rate, then their mean */
        nd.hpr += hpa * (in_r[i] - nd.hpr);
        xl = in_l[i] - nd.hpl;
        xr = in_r[i] - nd.hpr;
        nd.hpl += hpa * (in_l[i + 1u] - nd.hpl);
        nd.hpr += hpa * (in_r[i + 1u] - nd.hpr);
        xl = (xl + in_l[i + 1u] - nd.hpl) * 0.5f;
        xr = (xr + in_r[i + 1u] - nd.hpr) * 0.5f;
        mono = (xl + xr) * 0.5f;
        nd.d += (nd.d_t - nd.d) * kd;
        nd.fb += (nd.fb_t - nd.fb) * kp;
        nd.wid += (nd.wid_t - nd.wid) * kp;
        nd.frz += (nd.frz_t - nd.frz) * kp;
        nd.depth += (nd.depth_t - nd.depth) * kp;
        nd.ph += dph;
        if (nd.ph >= 1.0f)
            nd.ph -= 1.0f;
        sway = nd.depth > 0.001f ? nd.depth * (1.0f + fm_sin_turns(nd.ph)) * 0.5f : 0.0f;
        dd = br_clampf(nd.d + sway, 1.0f, (float)dn - 2.0f);
        y[0] = dl_get(0, dd);
        y[1] = dl_get(1, dd);
        for (c = 0; c < 2u; c++) {       /* the feedback's filters; FREEZE: the repeats whole */
            nd.lp[c] += nd.tla * (y[c] - nd.lp[c]);
            nd.hp[c] += khp * (nd.lp[c] - nd.hp[c]);
            f[c] = br_lerp(nd.lp[c] - nd.hp[c], y[c], nd.frz);
        }
        g = br_lerp(nd.fb, 1.0f, nd.frz);
        inp = 1.0f - nd.frz;
        wd = nd.wid;
        {
            int z = dl_put(0, inp * br_lerp(xl, mono, wd) + g * br_lerp(f[0], f[1], wd));
            z &= dl_put(1, inp * (1.0f - wd) * xr + g * br_lerp(f[1], f[0], wd));
            nd.zrun = z ? nd.zrun + (nd.zrun < dn) : 0u;
        }
        nd.w = nd.w + 1u < dn ? nd.w + 1u : 0u;
        for (c = 0; c < 2u; c++) {       /* back to the full rate: a step between, then the sample */
            float *o = c ? out_r : out_l;
            o[i] = (nd.prev[c] + y[c]) * 0.5f;
            o[i + 1u] = y[c];
            nd.prev[c] = y[c];
        }
    }
    for (c = 0; c < 2u; c++) {
        if (nd.hp[c] > -1e-15f && nd.hp[c] < 1e-15f && nd.lp[c] > -1e-15f && nd.lp[c] < 1e-15f)
            nd.hp[c] = nd.lp[c] = 0.0f;
        if (nd.prev[c] > -1e-15f && nd.prev[c] < 1e-15f)
            nd.prev[c] = 0.0f;
    }
    if (nd.hpl > -1e-15f && nd.hpl < 1e-15f)
        nd.hpl = 0.0f;
    if (nd.hpr > -1e-15f && nd.hpr < 1e-15f)
        nd.hpr = 0.0f;
}
