/* SPDX-License-Identifier: MIT
 * Copyright 2026 Kolbjørn Lyslo */
/* Conducting FM-1's sound: every setting of the audio engine (engine/dsp: the drones, the SYNTH voice, the bass, the drums and
 * the effects), each a whole number in its own range, and what they make of the engine's settings (snd_push). A
 * scene keeps them all (phase 3). Part of the unity build (app.c). */

/* the settings: id, name (the pages'), low, high, default, kind. The defaults are the sound Conducting FM-1 had (its first
 * firmware, Soul Ballad, 2026-12-09), each rounded to its step */
enum { SK_PCT, SK_BIP, SK_LIST, SK_DB, SK_HDB, SK_CENT, SK_OCT, SK_ONOFF, SK_POS, SK_PAN,
       SK_RT60, SK_PREMS, SK_HZ };   /* (the reverb's: its decay time, its pre-delay, its low cut, as NUAGE maps them) */
#define SND_LIST(X)                                                                                                 \
    /* DRONE: its three layers, their shape, its envelope and motion */                                            \
    X(DR_CHOIR, "CHOIR", 0, 100, 66, SK_PCT)                                                                       \
    X(DR_PARTIALS, "PARTIALS", 0, 100, 39, SK_PCT)                                                                 \
    X(DR_BREATH, "BREATH", 0, 100, 29, SK_PCT)                                                                     \
    X(DR_TIMBRE, "TIMBRE", 0, 100, 44, SK_PCT)                                                                     \
    X(DR_DETUNE, "DETUNE", 0, 100, 39, SK_PCT)                                                                     \
    X(DR_CUTOFF, "CUTOFF", 0, 100, 36, SK_PCT)                                                                     \
    X(DR_TILT, "TILT", 0, 100, 47, SK_PCT)                                                                         \
    X(DR_ODD, "ODD", 0, 100, 16, SK_PCT)                                                                           \
    X(DR_STRETCH, "STRETCH", 0, 100, 0, SK_PCT)                                                                    \
    X(DR_RESONANCE, "RESONANCE", 0, 100, 47, SK_PCT)                                                               \
    X(DR_COLOR, "COLOR", 0, 100, 0, SK_PCT)                                                                        \
    X(DR_SPREAD, "SPREAD", 0, 100, 75, SK_PCT)                                                                     \
    X(DR_ATTACK, "ATTACK", 0, 100, 76, SK_PCT)                                                                     \
    X(DR_RELEASE, "RELEASE", 0, 100, 71, SK_PCT)                                                                   \
    X(DR_PRESSURE, "PRESSURE", 0, 100, 60, SK_PCT)                                                                 \
    X(DR_VELOCITY, "VELOCITY", 0, 100, 24, SK_PCT)                                                                 \
    X(DR_MOTION, "MOTION", 0, 100, 50, SK_PCT)                                                                     \
    X(DR_MOTION_RATE, "MOTION RATE", 0, 100, 28, SK_PCT)                                                           \
    X(DR_TIDE, "TIDE", 0, 100, 24, SK_PCT)                                                                         \
    X(DR_TIDE_RATE, "TIDE RATE", 0, 100, 30, SK_PCT)                                                               \
    X(DR_WARMTH, "WARMTH", 0, 100, 31, SK_PCT)                                                                     \
    X(DR_SEND, "DRONE SEND", 0, 100, 48, SK_PCT)                                                                   \
    X(DR_TUNE, "TUNE", -100, 100, 0, SK_CENT)                                                                      \
    X(DR_BODY, "BODY", 0, 100, 50, SK_PCT)                                                                         \
    X(CH_SHAPE, "SHAPE", 0, 100, 0, SK_PCT)                                                                        \
    X(CH_INTERVAL, "INTERVAL", 0, 3, 0, SK_LIST)                                                                   \
    X(CH_RESO, "FILTER PEAK", 0, 100, 0, SK_PCT)                                                                   \
    X(CH_TYPE, "FILTER", 0, 2, 0, SK_LIST)                                                                         \
    X(CH_SOFT, "SOFTEN", 0, 100, 0, SK_PCT)                                                                        \
    X(PA_EVOLVE, "EVOLVE", 0, 100, 0, SK_PCT)                                                                      \
    X(PA_BEAT, "BEAT", 0, 100, 0, SK_PCT)                                                                          \
    X(PA_FORMANT, "FORMANT", 0, 100, 67, SK_PCT)                                                                   \
    X(PA_PEAK, "FORMANT PEAK", 0, 100, 0, SK_PCT)                                                                  \
    X(BR_GRAIN, "GRAIN", 0, 100, 0, SK_PCT)                                                                        \
    X(BR_PITCH, "PITCH", 0, 4, 1, SK_LIST)                                                                         \
    X(BR_TONE, "NOISE TONE", -100, 100, -22, SK_BIP)                                                               \
    X(BR_AIR, "AIR", 0, 100, 0, SK_PCT)                                                                            \
    /* ARP: the voice the arpeggio plays (the engine's GLINT), and its own delay */                                \
    X(AR_RATIO, "RATIO", 0, 12, 1, SK_LIST)                                                                        \
    X(AR_OCTAVE, "OCTAVE", -2, 3, 1, SK_OCT)                                                                       \
    X(AR_BRIGHT, "BRIGHT", 0, 100, 37, SK_PCT)                                                                     \
    X(AR_ATTACK, "ATTACK", 0, 100, 8, SK_PCT)                                                                      \
    X(AR_DECAY, "DECAY", 0, 100, 71, SK_PCT)                                                                       \
    X(AR_SUSTAIN, "SUSTAIN", 0, 100, 0, SK_PCT)                                                                    \
    X(AR_RELEASE, "RELEASE", 0, 100, 66, SK_PCT)                                                                   \
    X(AR_PING, "PING", 0, 100, 0, SK_PCT)                                                                          \
    X(AR_VIBRATO, "VIBRATO", 0, 100, 39, SK_PCT)                                                                   \
    X(AR_AUTO_VIB, "AUTO VIB", 0, 100, 0, SK_PCT)                                                                  \
    X(AR_LEVEL, "LEVEL", 0, 100, 71, SK_PCT)                                                                       \
    X(AR_SEND, "SYNTH SEND", 0, 100, 71, SK_PCT)                                                                   \
    X(AR_DTIME, "ECHO TIME", 0, 11, 7, SK_LIST)                                                                    \
    X(AR_DFB, "ECHO FEEDBACK", 0, 100, 39, SK_PCT)                                                                 \
    X(AR_DMIX, "ECHO LEVEL", 0, 100, 31, SK_PCT)                                                                   \
    /* BASS */                                                                                                     \
    X(BS_MODEL, "MODEL", 0, 7, 5, SK_LIST)                                                                         \
    X(BS_OCTAVE, "OCTAVE", -2, 2, 0, SK_OCT)                                                                       \
    X(BS_DRIVE, "DRIVE", 0, 100, 13, SK_PCT)                                                                       \
    X(BS_CUTOFF, "CUTOFF", 0, 100, 39, SK_PCT)                                                                     \
    X(BS_RESO, "RESONANCE", 0, 100, 8, SK_PCT)                                                                     \
    X(BS_GLIDE, "GLIDE", 0, 100, 16, SK_PCT)                                                                       \
    X(BS_ATTACK, "ATTACK", 0, 100, 76, SK_PCT)                                                                     \
    X(BS_DECAY, "DECAY", 0, 100, 50, SK_PCT)                                                                       \
    X(BS_SUSTAIN, "SUSTAIN", 0, 100, 100, SK_PCT)                                                                  \
    X(BS_RELEASE, "RELEASE", 0, 100, 69, SK_PCT)                                                                   \
    X(BS_WEIGHT, "WEIGHT", 0, 100, 0, SK_PCT)                                                                      \
    X(BS_PUNCH, "PUNCH", 0, 100, 0, SK_PCT)                                                                        \
    X(BS_BITE, "BITE", 0, 100, 0, SK_PCT)                                                                          \
    X(BS_LEVEL, "LEVEL", 0, 100, 71, SK_PCT)                                                                       \
    X(BS_SEND, "BASS SEND", 0, 100, 0, SK_PCT)                                                                    \
    X(BS_FAMOUNT, "FILTER ENV", -100, 100, 0, SK_BIP)                                                              \
    X(BS_FATTACK, "ENV ATTACK", 0, 100, 0, SK_PCT)                                                                 \
    X(BS_FDECAY, "ENV DECAY", 0, 100, 35, SK_PCT)                                                                  \
    X(BS_FSUSTAIN, "ENV SUSTAIN", 0, 100, 0, SK_PCT)                                                               \
    /* REVERB: the hall every track sends to (the engine's NUAGE) */                                               \
    X(RV_SIZE, "SIZE", 0, 100, 75, SK_PCT)                                                                         \
    X(RV_DECAY, "DECAY", 0, 100, 86, SK_RT60)                                                                      \
    X(RV_TONE, "TONE", 0, 100, 50, SK_PCT)                                                                         \
    X(RV_FREEZE, "FREEZE", 0, 1, 0, SK_ONOFF)                                                                      \
    X(RV_DIFF, "DIFFUSION", 0, 100, 75, SK_PCT)                                                                    \
    X(RV_MOD, "MODULATION", 0, 100, 50, SK_PCT)                                                                    \
    X(RV_PRE, "PRE-DELAY", 0, 100, 10, SK_PREMS)                                                                   \
    X(RV_LOWCUT, "LOW CUT", 0, 100, 20, SK_HZ)                                                                     \
    X(RV_SHIMMER, "SHIMMER", 0, 100, 0, SK_PCT)                                                                    \
    X(RV_INTERVAL, "INTERVAL", 0, 4, 0, SK_LIST)                                                                   \
    X(RV_SHTONE, "SHIMMER TONE", 0, 100, 45, SK_PCT)                                                               \
    X(RV_WIDTH, "WIDTH", 0, 100, 100, SK_PCT)                                                                      \
    /* MIXER */                                                                                                    \
    X(MX_DRONE, "DRONE", 0, 127, 100, SK_PCT)                                                                      \
    X(MX_BASS, "BASS", 0, 127, 100, SK_PCT)                                                                        \
    X(MX_ARP, "SYNTH", 0, 127, 100, SK_PCT)                                                                          \
    X(MX_REVERB, "RETURN", 0, 100, 100, SK_PCT)                                                                      \
    X(PN_DRONE, "DRONE PAN", -100, 100, 0, SK_PAN)                                                                 \
    X(PN_BASS, "BASS PAN", -100, 100, 0, SK_PAN)                                                                   \
    X(PN_ARP, "SYNTH PAN", -100, 100, 0, SK_PAN)                                                                     \
    X(PN_REVERB, "REVERB PAN", -100, 100, 0, SK_PAN)                                                                 \
    /* MASTER FILTER */                                                                                            \
    X(FL_TYPE, "FILTER", 0, 2, 0, SK_LIST)                                                                         \
    X(FL_CUTOFF, "CUTOFF", 0, 100, 100, SK_POS)                                                                    \
    X(FL_RESO, "RESONANCE", 0, 100, 0, SK_PCT)                                                                     \
    X(FL_TRACKS, "TRACKS", 0, 9, 0, SK_LIST)                                                                       \
    X(FL_PRE, "BEFORE REVERB", 0, 1, 0, SK_ONOFF)                                                                   \
    /* LOFI TAPE */                                                                                                \
    X(TP_MEDIA, "MEDIA", 0, 4, 0, SK_LIST)                                                                         \
    X(TP_SAT, "SATURATION", 0, 100, 39, SK_PCT)                                                                    \
    X(TP_WOBBLE, "WOBBLE", 0, 100, 31, SK_PCT)                                                                     \
    X(TP_TRACKS, "TRACKS", 0, 9, 0, SK_LIST)                                                                       \
    X(TP_SPEED, "TAPE SPEED", 25, 200, 100, SK_PCT)                                                                \
    X(TP_TONE, "TONE", -64, 63, 10, SK_BIP)                                                                        \
    X(TP_NOISE, "NOISE", 0, 100, 0, SK_PCT)                                                                        \
    X(TP_DROPOUT, "DROPOUT", 0, 100, 0, SK_PCT)                                                                    \
    X(TP_PRE, "BEFORE REVERB", 0, 1, 0, SK_ONOFF)                                                                   \
    /* MASTER EQ */                                                                                                \
    X(EQ_ON, "EQ", 0, 1, 0, SK_ONOFF)                                                                              \
    X(EQ_LOW, "LOW", -24, 24, 0, SK_HDB)                                                                           \
    X(EQ_MID, "MID", -24, 24, 0, SK_HDB)                                                                           \
    X(EQ_HIGH, "HIGH", -24, 24, 0, SK_HDB)                                                                         \
    X(EQ_LOWF, "LOW FREQ", 0, 100, 46, SK_POS)                                                                     \
    X(EQ_MIDF, "MID FREQ", 0, 100, 50, SK_POS)                                                                     \
    X(EQ_Q, "MID WIDTH", 0, 100, 31, SK_POS)                                                                       \
    X(EQ_HIGHF, "HIGH FREQ", 0, 100, 71, SK_POS)                                                                   \
    /* MASTERING: the compressor */                                                                                \
    X(MS_THRESH, "THRESHOLD", -40, 0, -12, SK_DB)                                                                  \
    X(MS_RATIO, "RATIO", 0, 7, 0, SK_LIST)                                                                         \
    X(MS_RELEASE, "RELEASE", 0, 100, 49, SK_POS)                                                                   \
    X(MS_GAIN, "GAIN", 0, 24, 0, SK_DB)                                                                            \
    /* DRUMS: the kit's bus (each voice's own: drums.c below) */                                                   \
    X(DM_LEVEL, "LEVEL", 0, 100, 80, SK_PCT)                                                                       \
    X(DM_ACCENT, "ACCENT", 0, 100, 50, SK_PCT)                                                                     \
    X(DM_TONE, "TONE", 0, 100, 100, SK_PCT)                                                                        \
    X(DM_DRIVE, "DRIVE", 0, 100, 0, SK_PCT)                                                                        \
    X(DM_PAN, "DRUMS PAN", -100, 100, 0, SK_PAN)                                                                         \

#define SND_ID(id, name, lo, hi, def, kind) S_##id,
enum { SND_LIST(SND_ID) SND_N };
#undef SND_ID

typedef struct {
    const char *name;
    int16_t lo, hi, def;
    uint8_t kind;
} snd_def_t;
#define SND_DEF(id, name, lo, hi, def, kind) {name, lo, hi, def, kind},
static const snd_def_t SND[SND_N] = {SND_LIST(SND_DEF)};
#undef SND_DEF

/* the drum kit, a voice at a time (BD SNR CLP CHH OHH RIM TOM CYM) */
enum { DK_TUNE, DK_DECAY, DK_LEVEL, DK_SNAP, DK_N };
static const int8_t DK_LO[DK_N] = {-12, 0, 0, 0}, DK_HI[DK_N] = {12, 100, 100, 100};

/* the LFOs (lfo.c): three, each its SHAPE, RATE, DEPTH, POLARITY, four TARGETs (a setting + 1, 0 none) and their
 * AMOUNTs (0 .. 200: x0 .. x2, 100 as DEPTH has it) */
#define NLFO 3
enum { LF_SHAPE, LF_RATE, LF_DEPTH, LF_POL, LF_T1, LF_T2, LF_T3, LF_T4, LF_A1, LF_A2, LF_A3, LF_A4, LF_N };
typedef struct {
    int16_t v[SND_N];
    int8_t kit[DR_VOICES][DK_N];
    int16_t lfo[NLFO][LF_N];
} sound_t;
static sound_t snd;
static uint8_t snd_dirty;                /* changed since the engine last heard it */

/* the lists' values */
static const float CH_IV[4] = {1.0f, 0.5f, 1.4983071f, 2.0f};
static const float BR_IV[5] = {0.5f, 1.0f, 2.0f, 2.9966142f, 4.0f};
static const float AR_RATIO_X[13] = {0.5f, 1.0f, 1.414f, 2.0f, 2.756f, 3.0f, 3.5f, 4.0f, 5.0f, 7.0f, 9.0f, 11.0f, 13.6f};
static const uint8_t DIV_CLOCKS[12] = {3, 4, 6, 8, 9, 12, 16, 18, 24, 32, 36, 48};   /* the ARP echo's times, in clocks */
static const float RV_INTERVALS[5] = {12.0f, 7.0f, 5.0f, 19.0f, -12.0f};   /* the shimmer's, in semitones */
#define RV_RT60_TOP 37.5f                 /* DECAY at its top: 0.4 s x 37.5 = 15 s */
#define RV_DECAY_K 0.72339f                /* ln 37.5 / ln 150: DECAY into NUAGE's range */
static const char *const RV_INTERVAL_N[5] = {"+12", "+7", "+5", "+19", "-12"};
static const float MS_RATIO_X[8] = {1.0f, 1.5f, 2.0f, 3.0f, 4.0f, 6.0f, 10.0f, 20.0f};
static const uint8_t TRACK_BITS[10] = {15, 7, 8, 1, 2, 4, 3, 5, 6, 12};   /* the engine's: 1 drone, 2 arp, 4 bass, 8 drums */

/* each setting's key in a saved record: its name in the list above (S_ less), hashed, so that a record keeps its
 * values when settings are added or moved (store.c); and the track whose sound presets hold it (pages.c TR_*: 0
 * DRONE, 1 SYNTH, 2 BASS, 4 DRUMS; -1 none: the mixer, the effects, TUNE) */
#define SND_KEYNAME(id, name, lo, hi, def, kind) #id,
static const char *const SND_KEYS[SND_N] = {SND_LIST(SND_KEYNAME)};
#undef SND_KEYNAME
static uint16_t snd_key(uint32_t id)
{
    const char *s = SND_KEYS[id % SND_N];
    uint32_t h = 2166136261u;
    while (*s)
        h = (h ^ (uint8_t)*s++) * 16777619u;
    h = (h >> 16) ^ (h & 0xFFFFu);
    return (uint16_t)(h ? h : 1u);
}
static int32_t snd_of_key(uint16_t k)    /* the setting with that key, -1 none */
{
    uint32_t i;
    for (i = 0; i < SND_N; i++)
        if (snd_key(i) == k)
            return (int32_t)i;
    return -1;
}
static int snd_track(uint32_t id)
{
    if (id >= S_DR_CHOIR && id <= S_BR_AIR)
        return id == S_DR_TUNE ? -1 : 0;
    if (id >= S_AR_RATIO && id <= S_AR_DMIX)
        return 1;
    if (id >= S_BS_MODEL && id <= S_BS_FSUSTAIN)
        return 2;
    if (id == S_DM_ACCENT || id == S_DM_TONE || id == S_DM_DRIVE)
        return 4;
    return -1;
}

static void snd_kit_default(void)
{
    static const uint8_t DEC[DR_VOICES] = {40, 40, 40, 30, 40, 30, 40, 50},
                         LEV[DR_VOICES] = {85, 75, 70, 60, 60, 65, 70, 50},
                         SNAP[DR_VOICES] = {40, 50, 50, 30, 30, 50, 20, 50};
    uint32_t i;
    for (i = 0; i < DR_VOICES; i++) {
        snd.kit[i][DK_TUNE] = 0;
        snd.kit[i][DK_DECAY] = (int8_t)DEC[i];
        snd.kit[i][DK_LEVEL] = (int8_t)LEV[i];
        snd.kit[i][DK_SNAP] = (int8_t)SNAP[i];
    }
    snd_dirty = 1;
}

static void snd_defaults(void)
{
    uint32_t i;
    for (i = 0; i < SND_N; i++)
        snd.v[i] = SND[i].def;
    snd_kit_default();
    for (i = 0; i < NLFO; i++) {
        uint32_t k;
        for (k = 0; k < LF_N; k++)
            snd.lfo[i][k] = k >= LF_A1 ? 100 : 0;
        snd.lfo[i][LF_RATE] = 32;
        snd.lfo[i][LF_DEPTH] = 50;
    }
    snd_dirty = 1;
}

static int32_t snd_clamp(int32_t v, int32_t lo, int32_t hi) { return v < lo ? lo : v > hi ? hi : v; }

static void snd_set(uint32_t id, int32_t v)
{
    if (id >= SND_N)
        return;
    v = snd_clamp(v, SND[id].lo, SND[id].hi);
    if (snd.v[id] != v) {
        snd.v[id] = (int16_t)v;
        snd_dirty = 1;
    }
}

static float snd_mod[SND_N];             /* what the LFOs add to each setting now, in its steps (lfo.c) */

/* MORPH: a scene loaded with a MORPH time glides there: each setting heard from where it was (snd_from: the old value
 * less the new), the difference shrinking to nothing over the time (snd_mf: 1 .. 0). The lists and switches change
 * at once */
static float snd_from[SND_N], snd_mf;
static uint32_t snd_m0, snd_mdur;

static void snd_morph_from(const sound_t *old, uint32_t ms, uint32_t now)   /* snd holds the new sound already */
{
    uint32_t i;
    for (i = 0; i < SND_N; i++)
        snd_from[i] = SND[i].kind == SK_LIST || SND[i].kind == SK_ONOFF ? 0.0f : (float)(old->v[i] - snd.v[i]);
    snd_mf = ms ? 1.0f : 0.0f;
    snd_m0 = now;
    snd_mdur = ms;
    snd_dirty = 1;
}

static void snd_morph_run(uint32_t now)  /* the main loop's: the glide on, the engine told every 10 ms */
{
    static uint32_t told;
    float f;
    if (snd_mf <= 0.0f)
        return;
    f = now - snd_m0 >= snd_mdur ? 0.0f : 1.0f - (float)(now - snd_m0) / (float)snd_mdur;
    if (f <= 0.0f || now - told >= 10u) {
        told = now;
        snd_mf = f;
        snd_dirty = 1;
    }
}

static float sv(uint32_t id)             /* a setting as it sounds: its value, a MORPH's way, the LFOs', in its range */
{
    float x = (float)snd.v[id] + snd_mod[id] + snd_from[id] * snd_mf;
    return x < (float)SND[id].lo ? (float)SND[id].lo : x > (float)SND[id].hi ? (float)SND[id].hi : x;
}
static float pct(uint32_t id) { return sv(id) * 0.01f; }
static float bip(uint32_t id) { return sv(id) * 0.01f; }

/* a delay's time from its division and the tempo, halved until the engine holds it */
static float snd_div_s(uint32_t div, float bpm, float max)
{
    float s = (float)DIV_CLOCKS[div % 12u] * 2.5f / bpm;
    while (s > max)
        s *= 0.5f;
    return s;
}

static void snd_push(float bpm)          /* main loop: the settings to the engine (it glides between them) */
{
    static frasil_params_t b;
    __builtin_memset(&b, 0, sizeof b);
    /* DRONE */
    b.choir = pct(S_DR_CHOIR);
    b.partials = pct(S_DR_PARTIALS);
    b.souffle = pct(S_DR_BREATH);
    b.timbre = pct(S_DR_TIMBRE);
    b.detune = pct(S_DR_DETUNE);
    b.cutoff = pct(S_DR_CUTOFF);
    b.tilt = pct(S_DR_TILT);
    b.odd = pct(S_DR_ODD);
    b.stretch = pct(S_DR_STRETCH);
    b.resonance = pct(S_DR_RESONANCE);
    b.color = pct(S_DR_COLOR);
    b.spread = pct(S_DR_SPREAD);
    b.attack = pct(S_DR_ATTACK);
    b.release = pct(S_DR_RELEASE);
    b.pressure = pct(S_DR_PRESSURE);
    b.velocity = pct(S_DR_VELOCITY);
    b.motion = pct(S_DR_MOTION);
    b.motion_rate = pct(S_DR_MOTION_RATE);
    b.tide = pct(S_DR_TIDE);
    b.tide_rate = pct(S_DR_TIDE_RATE);
    b.drive = pct(S_DR_WARMTH);
    b.mix = pct(S_DR_SEND);
    b.tune = sv(S_DR_TUNE) * 0.01f;
    b.fullness = pct(S_DR_BODY);
    b.ch_shape = pct(S_CH_SHAPE);
    b.ch_interval = CH_IV[snd.v[S_CH_INTERVAL] & 3];
    b.ch_reso = pct(S_CH_RESO);
    b.ch_type = snd.v[S_CH_TYPE];
    b.ch_soft = pct(S_CH_SOFT);
    b.pa_evolve = pct(S_PA_EVOLVE);
    b.pa_beat = pct(S_PA_BEAT);
    b.pa_formant = 3.0f * pct(S_PA_FORMANT);
    b.pa_peak = pct(S_PA_PEAK);
    b.br_grain = pct(S_BR_GRAIN);
    b.br_pitch = BR_IV[snd.v[S_BR_PITCH] % 5];
    b.br_tone = bip(S_BR_TONE);
    b.br_air = pct(S_BR_AIR);
    /* SYNTH (the GLINT voice) */
    b.glint.ratio = AR_RATIO_X[snd.v[S_AR_RATIO] % 13];
    b.glint.octave = snd.v[S_AR_OCTAVE];
    b.glint.bright = pct(S_AR_BRIGHT);
    b.glint.attack = pct(S_AR_ATTACK);
    b.glint.decay = pct(S_AR_DECAY);
    b.glint.sustain = pct(S_AR_SUSTAIN);
    b.glint.release = pct(S_AR_RELEASE);
    b.glint.ping = pct(S_AR_PING);
    b.glint.vibrato = pct(S_AR_VIBRATO);
    b.glint.vib_auto = pct(S_AR_AUTO_VIB);
    b.glint.level = pct(S_AR_LEVEL);
    b.glint.space = pct(S_AR_SEND);
    b.glint.delay_s = snd_div_s((uint32_t)snd.v[S_AR_DTIME], bpm, GLINT_DELAY_MAX);
    b.glint.delay_fb = pct(S_AR_DFB);
    b.glint.delay_mix = pct(S_AR_DMIX);
    b.glint.delay_pp = 1;
    /* BASS */
    b.bass.model = snd.v[S_BS_MODEL];
    b.bass.octave = snd.v[S_BS_OCTAVE];
    b.bass.drive = pct(S_BS_DRIVE);
    b.bass.filter = pct(S_BS_CUTOFF);
    b.bass.resonance = pct(S_BS_RESO);
    b.bass.glide = pct(S_BS_GLIDE);
    b.bass.attack = pct(S_BS_ATTACK);
    b.bass.decay = pct(S_BS_DECAY);
    b.bass.sustain = pct(S_BS_SUSTAIN);
    b.bass.release = pct(S_BS_RELEASE);
    b.bass.weight = pct(S_BS_WEIGHT);
    b.bass.punch = pct(S_BS_PUNCH);
    b.bass.bite = pct(S_BS_BITE);
    b.bass.level = pct(S_BS_LEVEL);
    b.bass.space = pct(S_BS_SEND);
    bass_fenv[0] = bip(S_BS_FAMOUNT);
    bass_fenv[1] = pct(S_BS_FATTACK);
    bass_fenv[2] = pct(S_BS_FDECAY);
    bass_fenv[3] = pct(S_BS_FSUSTAIN);
    /* REVERB */
    b.rev.size = pct(S_RV_SIZE);
    b.rev.decay = pct(S_RV_DECAY) * RV_DECAY_K;   /* (NUAGE's 0.4 x 150^u, its top 60 s; Conducting FM-1's 15 s) */
    b.rev.damp = pct(S_RV_TONE);
    b.rev.diffusion = pct(S_RV_DIFF);
    b.rev.mod = pct(S_RV_MOD);
    b.rev.predelay = pct(S_RV_PRE);
    b.rev.lowcut = pct(S_RV_LOWCUT);
    b.rev.shimmer = pct(S_RV_SHIMMER);
    b.rev.shimmer_tone = pct(S_RV_SHTONE);
    b.rev.interval = RV_INTERVALS[snd.v[S_RV_INTERVAL] % 5];
    b.rev.width = pct(S_RV_WIDTH);
    b.rev.freeze = snd.v[S_RV_FREEZE];
    /* MIXER */
    b.mx_drone = pct(S_MX_DRONE);
    b.mx_bass = pct(S_MX_BASS);
    b.mx_glint = pct(S_MX_ARP);
    b.mx_cloud = pct(S_MX_REVERB);
    b.pan[0] = bip(S_PN_DRONE);
    b.pan[1] = bip(S_PN_ARP);
    b.pan[2] = bip(S_PN_BASS);
    b.pan[3] = bip(S_PN_REVERB);
    /* MASTER FILTER, LOFI TAPE */
    b.fl_type = snd.v[S_FL_TYPE];
    b.fl_cut = 20.0f * fm_powf(1000.0f, pct(S_FL_CUTOFF));
    b.fl_q = 0.7071f * fm_powf(17.0f, pct(S_FL_RESO));
    b.fl_tracks = TRACK_BITS[snd.v[S_FL_TRACKS] % 10];
    b.fl_pre = snd.v[S_FL_PRE];
    b.tp_on = snd.v[S_TP_MEDIA];
    b.tp_sat = pct(S_TP_SAT);
    b.tp_wobble = pct(S_TP_WOBBLE);
    b.tp_tracks = TRACK_BITS[snd.v[S_TP_TRACKS] % 10];
    b.tp_flutter = 5.0f;
    b.tp_tone = fm_exp2f(sv(S_TP_TONE) * (1.0f / 32.0f));
    b.tp_noise = pct(S_TP_NOISE);
    b.tp_dropout = pct(S_TP_DROPOUT);
    b.tp_pre = snd.v[S_TP_PRE];
    b.tape_l2 = b.time_l2 = sv(S_TP_SPEED) == 100.0f ? 0.0f : fm_log2f(pct(S_TP_SPEED));
    /* MASTER EQ */
    b.eq_on = snd.v[S_EQ_ON] && (snd.v[S_EQ_LOW] || snd.v[S_EQ_MID] || snd.v[S_EQ_HIGH]);
    b.eq_low = 0.5f * sv(S_EQ_LOW);
    b.eq_mid = 0.5f * sv(S_EQ_MID);
    b.eq_high = 0.5f * sv(S_EQ_HIGH);
    b.eq_lowf = 30.0f * fm_powf(20.0f, pct(S_EQ_LOWF));
    b.eq_midf = 80.0f * fm_powf(150.0f, pct(S_EQ_MIDF));
    b.eq_q = 0.4f * fm_powf(20.0f, pct(S_EQ_Q));
    b.eq_highf = 1500.0f * fm_powf(10.6667f, pct(S_EQ_HIGHF));
    /* MASTERING */
    b.comp_thr = sv(S_MS_THRESH);
    b.comp_ratio = MS_RATIO_X[snd.v[S_MS_RATIO] & 7];
    b.comp_rel = 0.03f * fm_powf(50.0f, pct(S_MS_RELEASE));
    b.comp_gain = snd.v[S_MS_RATIO] ? fm_exp2f(sv(S_MS_GAIN) * 0.166096405f) : 1.0f;
    /* DRUMS */
    {
        uint32_t v;
        for (v = 0; v < DR_VOICES; v++) {
            drums_p.tune[v] = (float)snd.kit[v][DK_TUNE] * (1.0f / 12.0f);
            drums_p.decay[v] = (float)snd.kit[v][DK_DECAY] * 0.01f;
            drums_p.level[v] = (float)snd.kit[v][DK_LEVEL] * 0.01f;
            drums_p.snap[v] = (float)snd.kit[v][DK_SNAP] * 0.01f;
        }
        drums_p.bus = pct(S_DM_LEVEL);
        drums_p.accent = pct(S_DM_ACCENT);
        drums_p.tone = pct(S_DM_TONE);
        drums_p.drive = pct(S_DM_DRIVE);
        drums_p.pan = bip(S_DM_PAN);
    }
    b.a4_l2 = 0.0f;
    frasil_set(&b);
    snd_dirty = 0;
}

/* ------------------------------------------------------- the words --- */
static void text_cat(char *d, const char *s);   /* (app.c) */
static void int_text(int32_t v, char *b);

static void cat_int(char *t, int32_t v)
{
    while (*t)
        t++;
    int_text(v, t);
}
static void cat_signed(char *t, int32_t v)
{
    if (v > 0)
        text_cat(t, "+");
    cat_int(t, v);
}

/* a time in seconds: 12 MS, 340 MS, 1.4 S, 12 S, 2:30 */
static void time_cat(char *t, float s)
{
    if (s < 1.0f) {
        cat_int(t, (int32_t)(s * 1000.0f + 0.5f));
        text_cat(t, " MS");
    } else if (s < 10.0f) {
        int32_t d = (int32_t)(s * 10.0f + 0.5f);
        cat_int(t, d / 10);
        text_cat(t, ".");
        cat_int(t, d % 10);
        text_cat(t, " S");
    } else if (s < 100.0f) {
        cat_int(t, (int32_t)(s + 0.5f));
        text_cat(t, " S");
    } else {
        int32_t m = (int32_t)(s + 0.5f);
        cat_int(t, m / 60);
        text_cat(t, m % 60 < 10 ? ":0" : ":");
        cat_int(t, m % 60);
    }
}
static void hz_cat(char *t, float hz)
{
    if (hz < 1000.0f) {
        cat_int(t, (int32_t)(hz + 0.5f));
        text_cat(t, " HZ");
    } else {
        int32_t d = (int32_t)(hz * 0.01f + 0.5f);
        cat_int(t, d / 10);
        if (d < 100) {
            text_cat(t, ".");
            cat_int(t, d % 10);
        }
        text_cat(t, " KHZ");
    }
}

static const char *const DIV_NAME[12] = {"1/32", "1/16T", "1/16", "1/8T", "1/16D", "1/8", "1/4T", "1/8D", "1/4",
                                         "1/2T", "1/4D", "1/2"};
static const char *const TRACKS_NAME[10] = {"ALL", "ALL BUT DRUMS", "DRUMS", "DRONE", "SYNTH", "BASS", "DRONE+SYNTH",
                                            "DRONE+BASS", "SYNTH+BASS", "BASS+DRUMS"};

static const char *snd_list(uint32_t id, int32_t v)   /* a list's value, its name */
{
    static const char *const CH_IV_N[4] = {"UNISON", "OCT DOWN", "FIFTH", "OCT UP"};
    static const char *const CH_TY_N[3] = {"LOW PASS", "BAND PASS", "HIGH PASS"};
    static const char *const BR_IV_N[5] = {"X0.5", "X1", "X2", "X3", "X4"};
    static const char *const RATIO_N[13] = {"X0.5", "X1", "X1.41", "X2", "X2.76", "X3", "X3.5", "X4", "X5", "X7",
                                            "X9", "X11", "X13.6"};
    static const char *const MODEL_N[BASS_NMODEL] = {"SINE", "TRIANGLE", "SQUARE", "SAW", "REESE", "SUB", "ORGAN", "FM"};
    static const char *const FLT_N[3] = {"OFF", "LOW PASS", "HIGH PASS"};
    static const char *const MEDIA_N[5] = {"OFF", "TAPE", "VINYL", "AM", "PHONE"};
    static const char *const CR_N[8] = {"OFF", "1.5:1", "2:1", "3:1", "4:1", "6:1", "10:1", "20:1"};
    switch (id) {
    case S_CH_INTERVAL: return CH_IV_N[v & 3];
    case S_CH_TYPE: return CH_TY_N[v % 3];
    case S_BR_PITCH: return BR_IV_N[v % 5];
    case S_AR_RATIO: return RATIO_N[v % 13];
    case S_AR_DTIME: return DIV_NAME[v % 12];
    case S_RV_INTERVAL: return RV_INTERVAL_N[v % 5];
    case S_BS_MODEL: return MODEL_N[v % BASS_NMODEL];
    case S_FL_TYPE: return FLT_N[v % 3];
    case S_FL_TRACKS:
    case S_TP_TRACKS: return TRACKS_NAME[v % 10];
    case S_TP_MEDIA: return MEDIA_N[v % 5];
    case S_MS_RATIO: return CR_N[v & 7];
    }
    return "";
}

/* a setting's value as the screen writes it (t: 24 bytes), v its value (with what an LFO adds, rounded) */
static void snd_text(uint32_t id, int32_t v, char *t)
{
    float u = (float)v * 0.01f;
    t[0] = 0;
    switch (id) {                        /* the times and frequencies, as the engine makes them */
    case S_DR_ATTACK: time_cat(t, 0.005f * fm_powf(6000.0f, u)); return;
    case S_DR_RELEASE: time_cat(t, 0.05f * fm_powf(1200.0f, u)); return;
    case S_DR_MOTION_RATE: time_cat(t, 20.0f * fm_powf(0.025f, u)); return;
    case S_DR_TIDE_RATE: time_cat(t, 300.0f * fm_powf(1.0f / 30.0f, u)); return;
    case S_AR_ATTACK: time_cat(t, 0.002f * fm_powf(750.0f, u)); return;
    case S_AR_DECAY: time_cat(t, 0.08f * fm_powf(75.0f, u)); return;
    case S_AR_RELEASE: time_cat(t, 0.02f * fm_powf(300.0f, u)); return;
    case S_BS_ATTACK: time_cat(t, 0.005f * fm_powf(1000.0f, u)); return;
    case S_BS_DECAY: time_cat(t, 0.01f * fm_powf(1000.0f, u)); return;
    case S_BS_RELEASE: time_cat(t, 0.03f * fm_powf(500.0f, u)); return;
    case S_BS_CUTOFF: hz_cat(t, 40.0f * fm_powf(125.0f, u)); return;
    case S_FL_CUTOFF: hz_cat(t, 20.0f * fm_powf(1000.0f, u)); return;
    case S_EQ_LOWF: hz_cat(t, 30.0f * fm_powf(20.0f, u)); return;
    case S_EQ_MIDF: hz_cat(t, 80.0f * fm_powf(150.0f, u)); return;
    case S_EQ_HIGHF: hz_cat(t, 1500.0f * fm_powf(10.6667f, u)); return;
    case S_MS_RELEASE: time_cat(t, 0.03f * fm_powf(50.0f, u)); return;
    case S_EQ_Q: {
        int32_t q = (int32_t)(0.4f * fm_powf(20.0f, u) * 10.0f + 0.5f);
        text_cat(t, "Q ");
        cat_int(t, q / 10);
        text_cat(t, ".");
        cat_int(t, q % 10);
        return;
    }
    case S_TP_SPEED:
        text_cat(t, "X");
        cat_int(t, v / 100);
        text_cat(t, v % 100 < 10 ? ".0" : ".");
        cat_int(t, v % 100);
        return;
    case S_FL_PRE:
    case S_TP_PRE:
        text_cat(t, v ? "BEFORE" : "AFTER");
        return;
    }
    switch (SND[id].kind) {
    case SK_LIST: text_cat(t, snd_list(id, v)); break;
    case SK_ONOFF: text_cat(t, v ? "ON" : "OFF"); break;
    case SK_BIP:
    case SK_OCT: cat_signed(t, v); break;
    case SK_CENT: cat_signed(t, v); text_cat(t, " CT"); break;
    case SK_RT60: time_cat(t, 0.4f * fm_powf(RV_RT60_TOP, (float)v * 0.01f)); break;   /* RT60 0.4 .. 15 S */
    case SK_PREMS: cat_int(t, v * 2); text_cat(t, " MS"); break;                    /* 0 .. 200 MS */
    case SK_HZ: cat_int(t, (int32_t)(20.0f * fm_powf(25.0f, (float)v * 0.01f) + 0.5f)); text_cat(t, " HZ"); break;
    case SK_PAN:                         /* L100 .. C .. R100 */
        if (!v)
            text_cat(t, "C");
        else {
            text_cat(t, v < 0 ? "L" : "R");
            cat_int(t, v < 0 ? -v : v);
        }
        break;
    case SK_DB: cat_signed(t, v); text_cat(t, " DB"); break;
    case SK_HDB:                         /* half a decibel a step */
        text_cat(t, v > 0 ? "+" : v < 0 ? "-" : "");
        cat_int(t, (v < 0 ? -v : v) / 2);
        if (v & 1)
            text_cat(t, ".5");
        text_cat(t, " DB");
        break;
    default: cat_int(t, v); break;
    }
}
