/* SPDX-License-Identifier: MIT
 * Copyright 2026 Kolbjørn Lyslo */
/* The LFOs: three, each moving up to four sound settings (its TARGETs). SHAPE's value (-1 .. 1, or 0 .. 1 one way) times
 * DEPTH times the TARGET's AMOUNT times the setting's whole range is added to it (sound.c snd_mod), a hundred times a
 * second; the engine glides between. RATE free (0.01 .. 20 Hz) or on the conductor's clock (16 BARS .. 1/16).
 * Part of the unity build (app.c), after sound.c. */

enum { LS_SINE, LS_TRIANGLE, LS_SAW, LS_RAMP, LS_SQUARE, LS_RANDOM, LS_DRIFT, LS_N };
static const char *const LFO_SHAPE_N[LS_N] = {"SINE", "TRIANGLE", "SAW DOWN", "SAW UP", "SQUARE", "RANDOM", "DRIFT"};
static const char *const LFO_POL_N[3] = {"BIPOLAR", "UP", "DOWN"};
#define LFO_FREE 64                      /* RATE 0 .. 63: free, 0.01 Hz .. 20 Hz; then on the clock */
static const uint16_t LFO_SYNC[9] = {1536, 768, 384, 192, 96, 48, 24, 12, 6};   /* clocks a turn: 16 BARS .. 1/16 */
static const char *const LFO_SYNC_N[9] = {"16 BARS", "8 BARS", "4 BARS", "2 BARS", "1 BAR", "1/2", "1/4", "1/8", "1/16"};
#define LFO_RATE_MAX (LFO_FREE + 8)

static struct {
    float ph;                            /* where in its turn, 0..1 */
    uint32_t turn;                       /* turns gone by (RANDOM, DRIFT: a value each) */
    float out;                           /* its value now, -1..1 (the screen) */
} lfo_st[NLFO];
static uint32_t lfo_at;

/* the targets an LFO may move: every setting that is a number (not a list, not ON / OFF) */
static int lfo_can(uint32_t id)
{
    return id < SND_N && SND[id].kind != SK_LIST && SND[id].kind != SK_ONOFF;
}

static float lfo_hz(int32_t r) { return 0.01f * fm_powf(2000.0f, (float)r * (1.0f / 63.0f)); }

static float lfo_rnd(uint32_t i, uint32_t c)   /* a turn's random value, -1..1 (a hash of the LFO and the turn) */
{
    uint32_t x = (c + 1u) * 0x9E3779B1u ^ (i + 1u) * 0x85EBCA77u;
    x ^= x >> 15;
    x *= 0x2C1B3C6Du;
    x ^= x >> 12;
    return (float)(x & 0xFFFFu) * (2.0f / 65535.0f) - 1.0f;
}

static float lfo_shape(uint32_t i, uint32_t s, float x, uint32_t c)
{
    switch (s) {
    case LS_SINE: return fm_sinf(x * 6.2831853f);
    case LS_TRIANGLE: return x < 0.5f ? 4.0f * x - 1.0f : 3.0f - 4.0f * x;
    case LS_SAW: return 1.0f - 2.0f * x;
    case LS_RAMP: return 2.0f * x - 1.0f;
    case LS_SQUARE: return x < 0.5f ? 1.0f : -1.0f;
    case LS_RANDOM: return lfo_rnd(i, c);
    default: {                           /* DRIFT: from one turn's value to the next, smoothly */
        float a = lfo_rnd(i, c), b = lfo_rnd(i, c + 1u), k = x * x * (3.0f - 2.0f * x);
        return a + (b - a) * k;
    }
    }
}

static int lfo_on(uint32_t i)
{
    uint32_t k;
    if (!snd.lfo[i][LF_DEPTH])
        return 0;
    for (k = 0; k < 4u; k++)
        if (snd.lfo[i][LF_T1 + k])
            return 1;
    return 0;
}

/* the main loop: a hundred times a second, the LFOs on and what they add (clocks: the conductor's, ms_clock its pace) */
static void lfo_run(uint32_t now, float clocks, float ms_clock)
{
    uint32_t i, k, any = 0;
    float dt;
    if (now - lfo_at < 10u)
        return;
    dt = (float)(now - lfo_at) * 0.001f;
    lfo_at = now;
    if (dt > 0.1f)
        dt = 0.1f;
    for (k = 0; k < SND_N; k++)
        if (snd_mod[k] != 0.0f) {
            snd_mod[k] = 0.0f;
            snd_dirty = 1;
        }
    for (i = 0; i < NLFO; i++) {
        int32_t r = snd.lfo[i][LF_RATE];
        float x, depth;
        if (!lfo_on(i)) {
            lfo_st[i].out = 0.0f;
            continue;
        }
        if (r < LFO_FREE) {
            lfo_st[i].ph += lfo_hz(r) * dt;
            while (lfo_st[i].ph >= 1.0f) {
                lfo_st[i].ph -= 1.0f;
                lfo_st[i].turn++;
            }
        } else {                         /* on the clock: where the conductor's clock is in its turn */
            float per = (float)LFO_SYNC[(r - LFO_FREE) % 9], q = clocks / per;
            (void)ms_clock;
            lfo_st[i].turn = (uint32_t)q;
            lfo_st[i].ph = q - fm_floorf(q);
        }
        x = lfo_shape(i, (uint32_t)snd.lfo[i][LF_SHAPE] % LS_N, lfo_st[i].ph, lfo_st[i].turn);
        if (snd.lfo[i][LF_POL] == 1)
            x = 0.5f * (x + 1.0f);
        else if (snd.lfo[i][LF_POL] == 2)
            x = -0.5f * (x + 1.0f);
        lfo_st[i].out = x;
        depth = (float)snd.lfo[i][LF_DEPTH] * 0.01f;
        for (k = 0; k < 4u; k++) {
            int32_t t = snd.lfo[i][LF_T1 + k] - 1;
            if (t < 0 || !lfo_can((uint32_t)t))
                continue;
            snd_mod[t] += x * depth * (float)snd.lfo[i][LF_A1 + k] * 0.01f * (float)(SND[t].hi - SND[t].lo);
            any = 1;
        }
    }
    if (any)
        snd_dirty = 1;
}
