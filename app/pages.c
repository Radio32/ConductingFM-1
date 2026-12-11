/* SPDX-License-Identifier: MIT
 * Copyright 2026 Kolbjørn Lyslo */
/* Conducting FM-1's pages: each a page button's, a track's (or every track's), its four knobs K1 .. K4 and what they turn
 * with OCT- held. A button pressed again steps through its pages for the track SELECT chose; another button, its first.
 * A knob is a sound setting (sound.c S_*) or one of the controls here (KC + C_*: the playlist, the tracks, their
 * patterns, the drums, the LFOs). Part of the unity build (app.c), after sound.c, lfo.c and play.c. */

enum { TR_DRONE, TR_SYNTH, TR_BASS, TR_MELODY, TR_DRUMS, NTR, TR_ANY = 0xFF };
static const char *const TRACK_NAME[NTR] = {"DRONE", "SYNTH", "BASS", "MELODY", "DRUMS"};

/* the controls past the sound's settings */
enum { C_SLOT, C_ROOT, C_TYPE, C_LEN, C_SLOTS, C_PLAYS, C_KEY, C_TEMPO,
       C_LIBK, C_ENTRY, C_LOAD,
       C_VOIC, C_COLOUR, C_JUMP, C_TRANS, C_DEGREE,
       C_AMODE, C_AOCTS, C_APATT, C_ACHANCE,
       C_DVOICE, C_DTUNE, C_DDECAY, C_DLEVEL, C_DSNAP, C_DCHANCE, C_DMUTE, C_DSWING, C_DSTEP, C_DHIT, C_DSTEPS,
       C_MCH,
       C_SCENE, C_SLOAD, C_SSAVE, C_MORPH, C_PRESET, C_PLOAD, C_PSAVE, C_NPOS, C_NCHAR, C_NSTORE,
       C_KCH, C_CLKIN, C_XPORT, C_CLKOUT, C_PC, C_SAVER, C_IDLE, C_METRO, C_NOUT,
       C_TR0,                            /* a track's eight (0 SYNTH, 1 BASS, 2 MELODY): C_TR0 + 8 t + TF_* */
       C_SQ0 = C_TR0 + 24,               /* a pattern's eight (0 SYNTH, 1 BASS, 2 MELODY): C_SQ0 + 8 t + SF_* */
       C_LF0 = C_SQ0 + 24,               /* an LFO's (lfo.c LF_*): C_LF0 + LF_N i + LF_* */
       C_N = C_LF0 + NLFO * LF_N };
enum { TF_FOLLOW, TF_OCTAVE, TF_DENSITY, TF_SPREAD, TF_CLOCK, TF_FEEL, TF_SWING, TF_GATE };
enum { SF_ON, SF_STEPS, SF_ROTATE, SF_OFFSET, SF_STEP, SF_NOTE, SF_LEN, SF_VEL };
#define KC 0x200u                        /* (a knob past the sound's settings) */
#define K_(c) ((uint16_t)(KC + (c)))
#define K_TR(t, f) K_(C_TR0 + 8 * (t) + (f))
#define K_SQ(t, f) K_(C_SQ0 + 8 * (t) + (f))
#define K_LF(i, f) K_(C_LF0 + LF_N * (i) + (f))
#define KN 0xFFFFu                       /* (no knob) */
_Static_assert(SND_N < KC, "the sound's settings below the controls");

/* what the screen shows above the knobs */
enum { V_NONE, V_PLAYLIST, V_LIBRARY, V_STEPS, V_DRUMS, V_ADSR, V_LFO, V_METERS, V_SCENES, V_PRESETS, V_NAME, V_ABOUT, V_LAYERS };

typedef struct {
    const char *name;
    uint8_t button, track, view;
    uint16_t k[4], alt[4];               /* alt: with OCT- held (KN: as k) */
} page_t;
#define NOALT {KN, KN, KN, KN}
#define S(x) S_##x
static const page_t PAGES[] = {
    /* HOME: the piece */
    {"PROGRESSION", B_HOME, TR_ANY, V_PLAYLIST, {K_(C_SLOT), K_(C_ROOT), K_(C_TYPE), K_(C_LEN)}, NOALT},
    {"PROGRESSION II", B_HOME, TR_ANY, V_PLAYLIST, {K_(C_SLOTS), K_(C_PLAYS), K_(C_KEY), K_(C_TEMPO)}, NOALT},
    {"FOLLOW", B_HOME, TR_ANY, V_NONE, {K_TR(1, TF_FOLLOW), K_TR(2, TF_FOLLOW), K_TR(0, TF_FOLLOW), KN}, NOALT},
    {"LIBRARY", B_HOME, TR_ANY, V_LIBRARY, {K_(C_ENTRY), K_(C_LOAD), KN, KN}, NOALT},
    /* EDIT: each track's voice, its presets last */
    {"DRONE", B_EDIT, TR_DRONE, V_LAYERS, {S(DR_CHOIR), S(DR_PARTIALS), S(DR_BREATH), S(DR_TIMBRE)}, NOALT},
    {"DRONE TONE", B_EDIT, TR_DRONE, V_NONE, {S(DR_BODY), S(DR_WARMTH), S(DR_SEND), S(DR_TUNE)}, NOALT},
    {"DRONE MOTION", B_EDIT, TR_DRONE, V_NONE, {S(DR_MOTION), S(DR_MOTION_RATE), S(DR_TIDE), S(DR_TIDE_RATE)}, NOALT},
    {"CHOIR", B_EDIT, TR_DRONE, V_NONE, {S(CH_TYPE), S(CH_SHAPE), S(DR_DETUNE), S(DR_CUTOFF)}, NOALT},
    {"CHOIR II", B_EDIT, TR_DRONE, V_NONE, {S(CH_INTERVAL), S(CH_RESO), S(CH_SOFT), KN}, NOALT},
    {"PARTIALS", B_EDIT, TR_DRONE, V_NONE, {S(DR_TILT), S(DR_ODD), S(DR_STRETCH), S(PA_EVOLVE)}, NOALT},
    {"PARTIALS II", B_EDIT, TR_DRONE, V_NONE, {S(PA_BEAT), S(PA_FORMANT), S(PA_PEAK), KN}, NOALT},
    {"BREATH", B_EDIT, TR_DRONE, V_NONE, {S(DR_RESONANCE), S(DR_COLOR), S(DR_SPREAD), S(BR_GRAIN)}, NOALT},
    {"BREATH II", B_EDIT, TR_DRONE, V_NONE, {S(BR_PITCH), S(BR_TONE), S(BR_AIR), KN}, NOALT},
    {"DRONE PRESETS", B_EDIT, TR_DRONE, V_PRESETS, {K_(C_PRESET), K_(C_PLOAD), K_(C_PSAVE), KN}, NOALT},
    {"SYNTH VOICE", B_EDIT, TR_SYNTH, V_NONE, {S(AR_LEVEL), S(AR_BRIGHT), S(AR_RATIO), S(AR_OCTAVE)}, NOALT},
    {"SYNTH VOICE II", B_EDIT, TR_SYNTH, V_NONE, {S(AR_PING), S(AR_VIBRATO), S(AR_AUTO_VIB), KN}, NOALT},
    {"SYNTH ECHO", B_EDIT, TR_SYNTH, V_NONE, {S(AR_DTIME), S(AR_DFB), S(AR_DMIX), S(AR_SEND)}, NOALT},
    {"SYNTH PRESETS", B_EDIT, TR_SYNTH, V_PRESETS, {K_(C_PRESET), K_(C_PLOAD), K_(C_PSAVE), KN}, NOALT},
    {"BASS I", B_EDIT, TR_BASS, V_NONE, {S(BS_MODEL), S(BS_LEVEL), S(BS_CUTOFF), S(BS_RESO)}, NOALT},
    {"BASS II", B_EDIT, TR_BASS, V_NONE, {S(BS_OCTAVE), S(BS_GLIDE), S(BS_SEND), KN}, NOALT},
    {"BASS TONE", B_EDIT, TR_BASS, V_NONE, {S(BS_DRIVE), S(BS_WEIGHT), S(BS_PUNCH), S(BS_BITE)}, NOALT},
    {"BASS PRESETS", B_EDIT, TR_BASS, V_PRESETS, {K_(C_PRESET), K_(C_PLOAD), K_(C_PSAVE), KN}, NOALT},
    {"MELODY OUT", B_EDIT, TR_MELODY, V_NONE, {K_(C_MCH), KN, KN, KN}, NOALT},
    {"DRUM KIT", B_EDIT, TR_DRUMS, V_NONE, {K_(C_DVOICE), K_(C_DTUNE), K_(C_DDECAY), K_(C_DLEVEL)}, NOALT},
    {"DRUM MIXER", B_EDIT, TR_DRUMS, V_NONE, {K_(C_DVOICE), K_(C_DCHANCE), K_(C_DMUTE), K_(C_DSWING)}, NOALT},
    {"DRUM BUS", B_EDIT, TR_DRUMS, V_NONE, {S(DM_PAN), S(DM_DRIVE), S(DM_TONE), KN}, NOALT},
    {"DRUM PRESETS", B_EDIT, TR_DRUMS, V_PRESETS, {K_(C_PRESET), K_(C_PLOAD), K_(C_PSAVE), KN}, NOALT},
    /* ENV: their envelopes */
    {"DRONE SHAPE", B_ENV, TR_DRONE, V_ADSR, {S(DR_ATTACK), S(DR_RELEASE), S(DR_PRESSURE), S(DR_VELOCITY)}, NOALT},
    {"SYNTH ADSR", B_ENV, TR_SYNTH, V_ADSR, {S(AR_ATTACK), S(AR_DECAY), S(AR_SUSTAIN), S(AR_RELEASE)}, NOALT},
    {"BASS ADSR", B_ENV, TR_BASS, V_ADSR, {S(BS_ATTACK), S(BS_DECAY), S(BS_SUSTAIN), S(BS_RELEASE)}, NOALT},
    {"BASS FILTER", B_ENV, TR_BASS, V_ADSR, {S(BS_FAMOUNT), S(BS_FATTACK), S(BS_FDECAY), S(BS_FSUSTAIN)}, NOALT},
    {"DRUM ENV", B_ENV, TR_DRUMS, V_NONE, {K_(C_DVOICE), K_(C_DDECAY), K_(C_DSNAP), S(DM_ACCENT)}, NOALT},
    /* ARP: how each track plays */
    {"ARP", B_ARP, TR_SYNTH, V_NONE, {K_(C_AMODE), K_(C_AOCTS), K_TR(0, TF_GATE), K_(C_ACHANCE)}, NOALT},
    {"SYNTH CLOCK", B_ARP, TR_SYNTH, V_NONE, {K_TR(0, TF_CLOCK), K_TR(0, TF_FEEL), K_TR(0, TF_SWING), K_(C_APATT)}, NOALT},
    {"SYNTH TRACK", B_ARP, TR_SYNTH, V_NONE, {K_TR(0, TF_OCTAVE), K_TR(0, TF_DENSITY), K_TR(0, TF_SPREAD), KN}, NOALT},
    {"BASS TRACK", B_ARP, TR_BASS, V_NONE, {K_TR(1, TF_OCTAVE), K_TR(1, TF_DENSITY), K_TR(1, TF_SPREAD), KN}, NOALT},
    {"BASS CLOCK", B_ARP, TR_BASS, V_NONE, {K_TR(1, TF_CLOCK), K_TR(1, TF_FEEL), K_TR(1, TF_SWING), K_TR(1, TF_GATE)}, NOALT},
    {"MELODY TRACK", B_ARP, TR_MELODY, V_NONE, {K_TR(2, TF_OCTAVE), K_TR(2, TF_DENSITY), K_TR(2, TF_SPREAD), KN}, NOALT},
    {"MELODY CLOCK", B_ARP, TR_MELODY, V_NONE, {K_TR(2, TF_CLOCK), K_TR(2, TF_FEEL), K_TR(2, TF_SWING), K_TR(2, TF_GATE)}, NOALT},
    /* SEQ: the patterns, and each track's library of them (SYNTH's: the melodies; its pattern plays with ARP's MODE OFF) */
    {"SYNTH SEQ", B_SEQ, TR_SYNTH, V_STEPS, {K_SQ(0, SF_ON), K_SQ(0, SF_STEPS), K_SQ(0, SF_ROTATE), K_SQ(0, SF_OFFSET)}, NOALT},
    {"SYNTH SEQ II", B_SEQ, TR_SYNTH, V_STEPS, {K_SQ(0, SF_STEP), K_SQ(0, SF_NOTE), K_SQ(0, SF_LEN), K_SQ(0, SF_VEL)}, NOALT},
    {"SYNTH LIBRARY", B_SEQ, TR_SYNTH, V_LIBRARY, {K_(C_ENTRY), K_(C_LOAD), KN, KN}, NOALT},
    {"BASS SEQ", B_SEQ, TR_BASS, V_STEPS, {K_SQ(1, SF_ON), K_SQ(1, SF_STEPS), K_SQ(1, SF_ROTATE), K_SQ(1, SF_OFFSET)}, NOALT},
    {"BASS SEQ II", B_SEQ, TR_BASS, V_STEPS, {K_SQ(1, SF_STEP), K_SQ(1, SF_NOTE), K_SQ(1, SF_LEN), K_SQ(1, SF_VEL)}, NOALT},
    {"BASS LIBRARY", B_SEQ, TR_BASS, V_LIBRARY, {K_(C_ENTRY), K_(C_LOAD), KN, KN}, NOALT},
    {"MELODY SEQ", B_SEQ, TR_MELODY, V_STEPS, {K_SQ(2, SF_ON), K_SQ(2, SF_STEPS), K_SQ(2, SF_ROTATE), K_SQ(2, SF_OFFSET)}, NOALT},
    {"MELODY SEQ II", B_SEQ, TR_MELODY, V_STEPS, {K_SQ(2, SF_STEP), K_SQ(2, SF_NOTE), K_SQ(2, SF_LEN), K_SQ(2, SF_VEL)}, NOALT},
    {"MELODY LIBRARY", B_SEQ, TR_MELODY, V_LIBRARY, {K_(C_ENTRY), K_(C_LOAD), KN, KN}, NOALT},
    {"DRUM SEQ", B_SEQ, TR_DRUMS, V_DRUMS, {K_(C_DVOICE), K_(C_DSTEP), K_(C_DHIT), K_(C_DSTEPS)}, NOALT},
    {"DRUM LIBRARY", B_SEQ, TR_DRUMS, V_LIBRARY, {K_(C_ENTRY), K_(C_LOAD), KN, KN}, NOALT},
    /* LFO */
    {"LFO 1", B_LFO, TR_ANY, V_LFO, {K_LF(0, LF_SHAPE), K_LF(0, LF_RATE), K_LF(0, LF_DEPTH), K_LF(0, LF_POL)}, NOALT},
    {"LFO 1 TARGETS", B_LFO, TR_ANY, V_LFO, {K_LF(0, LF_T1), K_LF(0, LF_T2), K_LF(0, LF_T3), K_LF(0, LF_T4)},
     {K_LF(0, LF_A1), K_LF(0, LF_A2), K_LF(0, LF_A3), K_LF(0, LF_A4)}},
    {"LFO 2", B_LFO, TR_ANY, V_LFO, {K_LF(1, LF_SHAPE), K_LF(1, LF_RATE), K_LF(1, LF_DEPTH), K_LF(1, LF_POL)}, NOALT},
    {"LFO 2 TARGETS", B_LFO, TR_ANY, V_LFO, {K_LF(1, LF_T1), K_LF(1, LF_T2), K_LF(1, LF_T3), K_LF(1, LF_T4)},
     {K_LF(1, LF_A1), K_LF(1, LF_A2), K_LF(1, LF_A3), K_LF(1, LF_A4)}},
    {"LFO 3", B_LFO, TR_ANY, V_LFO, {K_LF(2, LF_SHAPE), K_LF(2, LF_RATE), K_LF(2, LF_DEPTH), K_LF(2, LF_POL)}, NOALT},
    {"LFO 3 TARGETS", B_LFO, TR_ANY, V_LFO, {K_LF(2, LF_T1), K_LF(2, LF_T2), K_LF(2, LF_T3), K_LF(2, LF_T4)},
     {K_LF(2, LF_A1), K_LF(2, LF_A2), K_LF(2, LF_A3), K_LF(2, LF_A4)}},
    /* SEL: the harmony of the slot PROGRESSION edits (by the knobs) */
    {"HARMONY", B_SEL, TR_ANY, V_PLAYLIST, {K_(C_ROOT), K_(C_TYPE), K_(C_VOIC), K_(C_LEN)}, NOALT},
    {"HARMONY II", B_SEL, TR_ANY, V_PLAYLIST, {K_(C_COLOUR), K_(C_JUMP), K_(C_TRANS), K_(C_DEGREE)}, NOALT},
    /* FX */
    {"REVERB", B_FX, TR_ANY, V_NONE, {S(RV_SIZE), S(RV_DECAY), S(RV_TONE), S(RV_FREEZE)}, NOALT},
    {"REVERB II", B_FX, TR_ANY, V_NONE, {S(RV_DIFF), S(RV_MOD), S(RV_PRE), S(RV_LOWCUT)}, NOALT},
    {"SHIMMER", B_FX, TR_ANY, V_NONE, {S(RV_SHIMMER), S(RV_INTERVAL), S(RV_SHTONE), S(RV_WIDTH)}, NOALT},
    {"REVERB SEND", B_FX, TR_ANY, V_NONE, {S(DR_SEND), S(AR_SEND), S(BS_SEND), S(MX_REVERB)}, {KN, KN, KN, S(PN_REVERB)}},
    {"MASTER FILTER", B_FX, TR_ANY, V_NONE, {S(FL_TYPE), S(FL_CUTOFF), S(FL_RESO), S(FL_TRACKS)}, NOALT},
    {"LOFI TAPE", B_FX, TR_ANY, V_NONE, {S(TP_MEDIA), S(TP_SAT), S(TP_WOBBLE), S(TP_TRACKS)}, NOALT},
    {"LOFI TAPE II", B_FX, TR_ANY, V_NONE, {S(TP_SPEED), S(TP_TONE), S(TP_NOISE), S(TP_DROPOUT)}, NOALT},
    /* GLO */
    {"MIXER", B_GLO, TR_ANY, V_METERS, {S(MX_DRONE), S(MX_BASS), S(MX_ARP), S(DM_LEVEL)},
     {S(PN_DRONE), S(PN_BASS), S(PN_ARP), S(DM_PAN)}},
    {"MASTERING", B_GLO, TR_ANY, V_NONE, {S(MS_THRESH), S(MS_RATIO), S(MS_RELEASE), S(MS_GAIN)}, NOALT},
    {"MASTER EQ", B_GLO, TR_ANY, V_NONE, {S(EQ_ON), S(EQ_LOW), S(EQ_MID), S(EQ_HIGH)}, NOALT},
    {"MASTER EQ II", B_GLO, TR_ANY, V_NONE, {S(EQ_LOWF), S(EQ_MIDF), S(EQ_Q), S(EQ_HIGHF)}, NOALT},
    {"ROUTING", B_GLO, TR_ANY, V_NONE, {S(FL_PRE), S(TP_PRE), KN, KN}, NOALT},
    {"GLOBAL", B_GLO, TR_ANY, V_ABOUT, {K_(C_TEMPO), S(DR_TUNE), K_(C_METRO), KN}, NOALT},
    /* SAVE: the scenes, a name (a scene's, or a user preset's: EDIT's PRESETS pages) */
    {"SCENES", B_SAVE, TR_ANY, V_SCENES, {K_(C_SCENE), K_(C_SLOAD), K_(C_SSAVE), K_(C_MORPH)}, NOALT},
    {"NAME", B_SAVE, TR_ANY, V_NAME, {K_(C_NPOS), K_(C_NCHAR), K_(C_NSTORE), KN}, NOALT},
    /* GLO's last: MIDI (midi.c), the screen */
    {"MIDI", B_GLO, TR_ANY, V_NONE, {K_(C_KCH), K_(C_MCH), K_(C_CLKIN), K_(C_XPORT)}, NOALT},
    {"MIDI II", B_GLO, TR_ANY, V_NONE, {K_(C_CLKOUT), K_(C_PC), K_(C_NOUT), KN}, NOALT},
    {"SCREEN", B_GLO, TR_ANY, V_NONE, {K_(C_SAVER), K_(C_IDLE), KN, KN}, NOALT},
};
#undef S
#define NPAGES ((int)(sizeof PAGES / sizeof PAGES[0]))
static const uint8_t PAGE_BUTTONS[] = {B_HOME, B_EDIT, B_ENV, B_ARP, B_SEQ, B_LFO, B_SEL, B_FX, B_GLO, B_SAVE};
static const char *const BUTTON_NAME[NB] = {"FX", "SEL", "ENV", "LFO", "EDIT", "GLO", "HOME", "SAVE", "ARP", "SEQ",
                                            "PLAY", "REC", "OCT-", "OCT+"
#if PLAT_SMK37
                                            , "KBANK", "FBANK", "<", ">"
#endif
};

/* what the pages edit, and where they are */
static struct {
    int8_t pg;                           /* the page shown, -1: none for this button and track (NOT AVAILABLE) */
    uint8_t button, track;
    uint8_t slot;                        /* the slot PROGRESSION and HARMONY edit */
    uint8_t dv, dstep;                   /* the drum voice edited, DRUM SEQ's step */
    uint8_t cur[CN_TRACKS];              /* SEQ II's step, each track's */
    int8_t rot[CN_TRACKS], off[CN_TRACKS];   /* ROTATE and OFFSET, how far turned (not kept) */
    uint8_t pick[4];                     /* LIBRARY's entry in each list: PROGRESSIONS, BASS, MELODY, DRUMS */
    uint8_t alt;                         /* OCT- held: the pages' other knobs */
    uint8_t ask, ask_pt, ask_i;          /* a question SEL answers: 1 replace a scene, 2 a user preset (store.c) */
} ed;

/* NAME: what it names (what SCENES or a PRESETS page chose last), the name as edited */
#define NM_CHARS " ABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789-.'&#+"
static struct {
    uint8_t kind;                        /* 0 nothing, 1 a scene, 2 a user preset */
    uint8_t pt, i;                       /* the preset's track (store.c pt), the scene or the user slot */
    char t[SC_NAME + 1];
    uint8_t pos, dirty;
    uint8_t sc_touched;                  /* a SCENES knob turned since SCENES was shown (else NAME keeps a preset) */
} nm;

/* --------------------------------------------------------------- the lists --- */
static const char *const TYPE_N[HM_TYPES] = {
    "MAJ", "MIN", "DIM", "AUG", "SUS2", "SUS4", "6", "MIN6", "6/9", "MAJ7", "7", "MIN7", "MIN7B5", "DIM7", "MINMAJ7",
    "7SUS4", "MAJ7#11", "7B9", "7#9", "ADD9", "MINADD9", "9", "MAJ9", "MIN9", "9SUS4", "MIN11", "13"};
static const char *const AMODE_N[CN_ARP_MODES] = {"ORDER", "UP", "DOWN", "UP DN", "DN UP", "UP&DN", "DN&UP",
                                                  "CONVERGE", "DIVERGE", "RANDOM"};
static const char *const FOLLOW_N[CN_FOLLOWS] = {"OFF", "SCALE", "HOME", "SNAP", "CHORD"};
static const char *const CLOCK_N[CN_CLOCKS] = {"1/32", "1/16", "1/8", "1/4", "1/2", "1 BAR", "2 BARS"};
static const char *const FEEL_N[3] = {"STRAIGHT", "TRIPLET", "DOTTED"};
static const char *const COLOUR_N[4] = {"TRIADS", "AS WRITTEN", "SEVENTHS", "NINTHS"};
static const char *const ROMAN_N[7] = {"I", "II", "III", "IV", "V", "VI", "VII"};
static const char *const DRV_N[DR_VOICES] = {"BD", "SNR", "CLP", "CHH", "OHH", "RIM", "TOM", "CYM"};
static const char *const LIB_N[4] = {"PROGRESSIONS", "BASS", "MELODY", "DRUMS"};
static const uint16_t LENS[] = {0, 1, 2, 3, 4, 6, 8, 12, 16, 24, 32, 48, 64, 96, 128, 192, 256};
#define NLENS ((int32_t)(sizeof LENS / sizeof LENS[0]))
#define VMIN (-14)                       /* a pattern step's value, through its FOLLOW */
#define VMAX 21

static int32_t len_at(uint32_t len)
{
    int32_t i = 0;
    while (i < NLENS - 1 && LENS[i] < len)
        i++;
    return i;
}

static void len_cat(char *t, uint32_t len)
{
    if (!len)
        text_cat(t, "OFF");
    else if (len % 16u == 0u) {
        cat_int(t, (int32_t)(len / 16u));
        text_cat(t, len == 16u ? " BAR" : " BARS");
    } else if (len % 4u == 0u) {
        cat_int(t, (int32_t)(len / 4u));
        text_cat(t, len == 4u ? " BEAT" : " BEATS");
    } else {
        cat_int(t, (int32_t)len);
        text_cat(t, "/16");
    }
}

static uint32_t lib_of(uint32_t track)   /* a track's library (DRONE's: the progressions; SYNTH's: the melodies) */
{
    return track == TR_DRUMS ? 3u : track == TR_MELODY || track == TR_SYNTH ? 2u : track == TR_BASS ? 1u : 0u;
}
static uint32_t lib_k(void)              /* LIBRARY's list: HOME's the progressions, SEQ's the track's */
{
    return ed.pg >= 0 && PAGES[ed.pg].button == B_HOME ? 0u : lib_of(ed.track);
}
static int32_t lib_n(uint32_t k) { return k == 0u ? PROGS_N : k == 1u ? BASS_LIB_N : k == 2u ? MEL_LIB_N : DRUM_LIB_N; }
static const char *lib_name(uint32_t k, int32_t i)
{
    return k == 0u ? PROGS[i].name : k == 1u ? BASS_LIB[i].name : k == 2u ? MEL_LIB[i].name : DRUM_LIB[i].name;
}

static void lib_load(uint32_t k)         /* LIBRARY's entry into the piece (playing: on from it) */
{
    int32_t i = ed.pick[k & 3u];
    if (k == 0u) {
        pl_fill(&PROGS[i % PROGS_N]);
        name_set(sto.cur, PROGS[i % PROGS_N].name, SC_NAME);
        proj.transpose = 0;
        ed.slot = 0;
        if (cn_current())
            cn_refresh(cn_current()->slot);
    } else if (k == 3u) {
        drm_load((uint32_t)i);
    } else {                             /* (a melody into SYNTH: its pattern on, the arpeggio off) */
        uint32_t ti = k == 1u ? CN_T_BASS : ed.track == TR_SYNTH ? CN_T_ARP : CN_T_MELODY;
        pl_pat_load(ti, i);
        if (ti == CN_T_ARP)
            proj.t1_seq = 1;
        ed.cur[ti] = 0;
        ed.rot[ti] = ed.off[ti] = 0;
    }
}

static int pl_minor(void) { return proj.mode == 5u; }

static int sq_tones(void)                /* the chord's tones (the one playing, else the slot edited's) */
{
    const cn_chord_t *c = cn_current();
    uint8_t iv[HM_MAX_TONES];
    return hm_type_tones((hm_type_t)(c ? c->type : proj.slot[ed.slot].type), iv);
}

static void note_cat(char *t, const cn_track_t *r, int32_t v)   /* a step's NOTE, through its FOLLOW */
{
    int32_t n, d, o;
    if (r->follow == CN_FOLLOW_OFF) {
        n = 12 * ((int32_t)r->octave + 1) + v;
        n = n < 0 ? 0 : n > 127 ? 127 : n;
        text_cat(t, NOTE_NAME[n % 12]);
        cat_int(t, n / 12 - 1);
        return;
    }
    n = r->follow == CN_FOLLOW_CHORD ? sq_tones() : 7;
    d = ((v % n) + n) % n;
    o = (v - d) / n;
    text_cat(t, r->follow == CN_FOLLOW_CHORD ? "TONE " : "DEG ");
    cat_int(t, d + 1);
    if (o) {
        text_cat(t, " ");
        cat_signed(t, o);
    }
}

/* SYNTH: its pattern or the arpeggio (one switch: ARP's MODE OFF is SYNTH SEQ ON); the note sounding let go */
static void synth_seq(int on)
{
    if (!on == !proj.t1_seq)
        return;
    proj.t1_seq = (uint8_t)(on != 0);
    syn_off(-1);
}
static int sq_off(uint32_t ti)            /* a pattern not playing: muted, SYNTH's with the arpeggio on */
{
    return ti == CN_T_ARP ? !proj.t1_seq : proj.track[ti % CN_TRACKS].mute;
}

/* ------------------------------------------------------------- a control --- */
static const char *ctl_name(uint32_t k)
{
    static const char *const N[C_TR0] = {"SLOT", "ROOT", "TYPE", "LENGTH", "SLOTS USED", "PLAYS", "KEY", "TEMPO",
                                         "LIBRARY", "ENTRY", "LOAD", "VOICING", "COLOUR", "JUMP", "TRANSPOSE",
                                         "DEGREE", "MODE", "OCTAVES", "PATTERN", "CHANCE", "VOICE", "TUNE", "DECAY",
                                         "LEVEL", "SNAP", "CHANCE", "MUTE", "SWING", "STEP", "HIT", "STEPS",
                                         "MELODY CH", "SCENE", "LOAD", "SAVE", "MORPH", "PRESET", "LOAD", "SAVE",
                                         "POSITION", "LETTER", "STORE", "KEYS IN", "CLOCK", "TRANSPORT",
                                         "CLOCK OUT", "PROGRAM", "SCREENSAVER", "AFTER", "METRONOME",
                                         "NOTES OUT"};
    static const char *const TF[8] = {"FOLLOW", "OCTAVE", "DENSITY", "SPREAD", "CLOCK", "FEEL", "SWING", "GATE"};
    static const char *const SF[8] = {"SEQ", "STEPS", "ROTATE", "OFFSET", "STEP", "NOTE", "LENGTH", "VELOCITY"};
    static const char *const LF[LF_N] = {"SHAPE", "RATE", "DEPTH", "POLARITY", "TARGET 1", "TARGET 2", "TARGET 3",
                                         "TARGET 4", "AMOUNT 1", "AMOUNT 2", "AMOUNT 3", "AMOUNT 4"};
    if (k < SND_N)
        return SND[k].name;
    if (k < KC || k - KC >= C_N)
        return "";
    k -= KC;
    if (k == C_TR0 + 8 + TF_FOLLOW)
        return "BASS FOLLOW";
    if (k == C_TR0 + 16 + TF_FOLLOW)
        return "MELODY FOLLOW";
    if (k == C_TR0 + TF_FOLLOW)
        return "SYNTH FOLLOW";
    return k < C_TR0 ? N[k] : k < C_SQ0 ? TF[(k - C_TR0) % 8u] : k < C_LF0 ? SF[(k - C_SQ0) % 8u]
                                                                           : LF[(k - C_LF0) % LF_N];
}

static int16_t *lfo_field(uint32_t c) { return &snd.lfo[(c - C_LF0) / LF_N % NLFO][(c - C_LF0) % LF_N]; }

/* a control's value as the screen writes it; t: 32 bytes */
static void ctl_text(uint32_t k, char *t)
{
    const cn_slot_t *s = &proj.slot[ed.slot % CN_SLOTS];
    uint32_t c;
    t[0] = 0;
    if (k < SND_N) {
        snd_text(k, snd.v[k], t);
        return;
    }
    c = k - KC;
    switch (c) {
    case C_SLOT: cat_int(t, ed.slot + 1); return;
    case C_ROOT: text_cat(t, NOTE_NAME[s->root % 12]); return;
    case C_TYPE: text_cat(t, TYPE_N[s->type % HM_TYPES]); return;
    case C_LEN: len_cat(t, s->len); return;
    case C_SLOTS: cat_int(t, proj.section[0].length); return;
    case C_PLAYS:
        if (!proj.plays)
            text_cat(t, "ENDLESS");
        else
            cat_int(t, proj.plays);
        return;
    case C_KEY:
        text_cat(t, NOTE_NAME[proj.key % 12u]);
        text_cat(t, pl_minor() ? " MIN" : " MAJ");
        return;
    case C_TEMPO: cat_int(t, (int32_t)(proj.bpm + 0.5f)); text_cat(t, " BPM"); return;
    case C_LIBK: text_cat(t, LIB_N[lib_k()]); return;
    case C_ENTRY: upper(t, lib_name(lib_k(), ed.pick[lib_k()] % lib_n(lib_k())), 32u); return;
    case C_LOAD: text_cat(t, "TURN >"); return;
    case C_VOIC: cat_signed(t, s->voicing); return;
    case C_COLOUR: text_cat(t, COLOUR_N[(proj.colour + 1) & 3]); return;
    case C_JUMP: cat_int(t, proj.jump); text_cat(t, " %"); return;
    case C_TRANS: cat_signed(t, proj.transpose); return;
    case C_DEGREE: text_cat(t, proj.degree ? ROMAN_N[(proj.degree - 1u) % 7u] : "AUTO"); return;
    case C_AMODE: text_cat(t, proj.t1_seq ? "OFF: SEQ" : AMODE_N[proj.arp.mode % CN_ARP_MODES]); return;
    case C_AOCTS: {
        int32_t o = proj.arp.octaves, a = o < 0 ? -o : o;
        if (!o) {
            text_cat(t, "NONE");
            return;
        }
        text_cat(t, a > 5 ? (o > 0 ? "UP DN " : "DN UP ") : (o > 0 ? "UP " : "DOWN "));
        cat_int(t, a > 5 ? a - 5 : a);
        return;
    }
    case C_APATT:
        if (!proj.arp.pattern)
            text_cat(t, "ALL");
        else
            cat_int(t, proj.arp.pattern);
        return;
    case C_ACHANCE: cat_int(t, proj.arp.chance); text_cat(t, " %"); return;
    case C_DVOICE: text_cat(t, DRV_N[ed.dv % DR_VOICES]); return;
    case C_DTUNE: cat_signed(t, snd.kit[ed.dv % DR_VOICES][DK_TUNE]); return;
    case C_DDECAY: cat_int(t, snd.kit[ed.dv % DR_VOICES][DK_DECAY]); return;
    case C_DLEVEL: cat_int(t, snd.kit[ed.dv % DR_VOICES][DK_LEVEL]); return;
    case C_DSNAP: cat_int(t, snd.kit[ed.dv % DR_VOICES][DK_SNAP]); return;
    case C_DCHANCE: cat_int(t, drm.chance[ed.dv % DR_VOICES]); text_cat(t, " %"); return;
    case C_DMUTE: text_cat(t, drm.mute >> (ed.dv % DR_VOICES) & 1u ? "MUTED" : "PLAYS"); return;
    case C_DSWING: cat_int(t, drm.swing); text_cat(t, " %"); return;
    case C_DSTEP: cat_int(t, ed.dstep + 1); return;
    case C_DHIT: {
        uint32_t v = ed.dv % DR_VOICES, b = 1u << ed.dstep;
        text_cat(t, !(drm.gate[v] & b) ? "-" : (drm.acc[v] & b) ? "ACCENT" : "HIT");
        return;
    }
    case C_DSTEPS: cat_int(t, drm.steps); return;
    case C_MCH: cat_int(t, pl_mel_ch + 1); return;
    case C_SCENE:
        cat_int(t, sto.sc_sel + 1);
        return;
    case C_SLOAD: text_cat(t, "TURN >"); return;
    case C_SSAVE:
    case C_PSAVE: text_cat(t, "TURN >"); return;
    case C_PLOAD: text_cat(t, "TURN >"); return;
    case C_NSTORE: text_cat(t, "TURN >"); return;
    case C_MORPH: text_cat(t, MORPH_N[sto.morph % 7u]); return;
    case C_PRESET: {
        uint32_t pt = pt_of(ed.track), i = sto.pr_sel[pt] % pr_n(pt);
        pr_name(pt, i, t);
        return;
    }
    case C_NPOS: cat_int(t, nm.pos + 1); return;
    case C_KCH:
        if (!cfg.keys_ch || cfg.keys_ch > 16u)
            text_cat(t, cfg.keys_ch ? "OMNI" : "OFF");
        else
            cat_int(t, cfg.keys_ch);
        return;
    case C_CLKIN: text_cat(t, cfg.clock_in ? "FOLLOW" : "INTERNAL"); return;
    case C_XPORT: text_cat(t, cfg.transport ? "FOLLOW" : "OFF"); return;
    case C_CLKOUT: text_cat(t, cfg.clock_out ? "ON" : "OFF"); return;
    case C_PC: text_cat(t, cfg.pc_in ? "SCENES" : "OFF"); return;
    case C_SAVER: text_cat(t, cfg.saver ? "ON" : "OFF"); return;
    case C_IDLE:
        cat_int(t, cfg.idle);
        text_cat(t, " MIN");
        return;
    case C_METRO: text_cat(t, cfg.metro == 2u ? "ALWAYS" : cfg.metro ? "REC" : "OFF"); return;
    case C_NOUT: text_cat(t, nout_on ? "ON" : "OFF"); return;
    case C_NCHAR: {
        char c = nm.t[nm.pos] ? nm.t[nm.pos] : ' ';
        if (!nm.kind)
            text_cat(t, "-");
        else if (c == ' ')
            text_cat(t, "_");
        else {
            char o[2] = {c, 0};
            text_cat(t, o);
        }
        return;
    }
    }
    if (c >= C_TR0 && c < C_SQ0) {
        const cn_track_t *r = &proj.track[(c - C_TR0) / 8u];
        switch ((c - C_TR0) % 8u) {
        case TF_FOLLOW: text_cat(t, FOLLOW_N[r->follow % CN_FOLLOWS]); break;
        case TF_OCTAVE: cat_int(t, r->octave); break;
        case TF_DENSITY: cat_signed(t, r->density); break;
        case TF_SPREAD: cat_int(t, r->spread); break;
        case TF_CLOCK: text_cat(t, CLOCK_N[r->clock % CN_CLOCKS]); break;
        case TF_FEEL: text_cat(t, FEEL_N[r->feel % 3u]); break;
        case TF_SWING: cat_int(t, r->swing); text_cat(t, " %"); break;
        case TF_GATE:
            if (r->gate >= CN_GATE_LEGATO)
                text_cat(t, "LEGATO");
            else {
                cat_int(t, r->gate);
                text_cat(t, " %");
            }
            break;
        }
        return;
    }
    if (c >= C_SQ0 && c < C_LF0) {
        uint32_t ti = (c - C_SQ0) / 8u % CN_TRACKS;
        const cn_track_t *r = &proj.track[ti];
        const cn_step_t *p = &r->step[ed.cur[ti] % CN_STEPS];
        switch ((c - C_SQ0) % 8u) {
        case SF_ON: text_cat(t, sq_off(ti) ? (ti == CN_T_ARP ? "OFF: ARP" : "OFF") : "ON"); break;
        case SF_STEPS: cat_int(t, r->steps); break;
        case SF_ROTATE: cat_signed(t, ed.rot[ti]); break;
        case SF_OFFSET: cat_signed(t, ed.off[ti]); break;
        case SF_STEP: cat_int(t, ed.cur[ti] + 1); break;
        case SF_NOTE:
            if (!p->gate)
                text_cat(t, "REST");
            else
                note_cat(t, r, p->value);
            break;
        case SF_LEN:
            cat_int(t, p->len ? p->len : 1);
            text_cat(t, p->len > 1u ? " STEPS" : " STEP");
            break;
        case SF_VEL: cat_int(t, p->vel ? p->vel : 100); break;
        }
        return;
    }
    if (c >= C_LF0 && c < C_N) {
        uint32_t f = (c - C_LF0) % LF_N;
        int32_t v = *lfo_field(c);
        if (f == LF_SHAPE)
            text_cat(t, LFO_SHAPE_N[v % LS_N]);
        else if (f == LF_RATE) {
            if (v >= LFO_FREE)
                text_cat(t, LFO_SYNC_N[(v - LFO_FREE) % 9]);
            else {
                float hz = lfo_hz(v);
                if (hz < 1.0f)
                    time_cat(t, 1.0f / hz);
                else {
                    int32_t d = (int32_t)(hz * 10.0f + 0.5f);
                    cat_int(t, d / 10);
                    text_cat(t, ".");
                    cat_int(t, d % 10);
                    text_cat(t, " HZ");
                }
            }
        } else if (f == LF_DEPTH)
            cat_int(t, v);
        else if (f == LF_POL)
            text_cat(t, LFO_POL_N[v % 3]);
        else if (f >= LF_T1 && f <= LF_T4) {
            if (v <= 0)
                text_cat(t, "-");
            else
                text_cat(t, SND[(v - 1) % SND_N].name);
        } else {
            text_cat(t, "X");
            cat_int(t, v / 100);
            text_cat(t, v % 100 < 10 ? ".0" : ".");
            cat_int(t, v % 100);
        }
    }
}

/* where a control sits in its range, for the gauge: 0..1, bipolar (from the middle), -1 none */
static float ctl_gauge(uint32_t k, int *bip_out)
{
    *bip_out = 0;
    if (k < SND_N) {
        const snd_def_t *d = &SND[k];
        if (d->kind == SK_LIST || d->kind == SK_ONOFF || d->hi == d->lo)
            return -1.0f;
        *bip_out = d->lo < 0;
        return (float)(snd.v[k] - d->lo) / (float)(d->hi - d->lo);
    }
    switch (k - KC) {
    case C_SLOT: return (float)ed.slot / 15.0f;
    case C_LEN: return (float)len_at(proj.slot[ed.slot % CN_SLOTS].len) / (float)(NLENS - 1);
    case C_TEMPO: return (proj.bpm - 30.0f) / 210.0f;
    case C_JUMP: return (float)proj.jump * 0.01f;
    case C_ACHANCE: return (float)proj.arp.chance * 0.01f;
    case C_DTUNE: *bip_out = 1; return (float)(snd.kit[ed.dv % DR_VOICES][DK_TUNE] + 12) / 24.0f;
    case C_DDECAY: return (float)snd.kit[ed.dv % DR_VOICES][DK_DECAY] * 0.01f;
    case C_DLEVEL: return (float)snd.kit[ed.dv % DR_VOICES][DK_LEVEL] * 0.01f;
    case C_DSNAP: return (float)snd.kit[ed.dv % DR_VOICES][DK_SNAP] * 0.01f;
    case C_DCHANCE: return (float)drm.chance[ed.dv % DR_VOICES] * 0.01f;
    }
    if (k - KC >= C_TR0 && k - KC < C_SQ0) {
        const cn_track_t *r = &proj.track[(k - KC - C_TR0) / 8u];
        switch ((k - KC - C_TR0) % 8u) {
        case TF_DENSITY: *bip_out = 1; return (float)(r->density + 100) / 200.0f;
        case TF_SWING: return (float)(r->swing - 50) / 25.0f;
        case TF_GATE: return (float)r->gate / (float)CN_GATE_LEGATO;
        }
    }
    if (k - KC >= C_LF0 && k - KC < C_N) {
        uint32_t f = (k - KC - C_LF0) % LF_N;
        int32_t v = *lfo_field(k - KC);
        if (f == LF_RATE)
            return (float)v / (float)LFO_RATE_MAX;
        if (f == LF_DEPTH)
            return (float)v * 0.01f;
        if (f >= LF_A1)
            return (float)v * 0.005f;
    }
    return -1.0f;
}

static int32_t clampi(int32_t v, int32_t lo, int32_t hi) { return v < lo ? lo : v > hi ? hi : v; }

static void again(void)                  /* the chord playing taken again (a harmony setting changed) */
{
    if (cn_current())
        cn_refresh(cn_current()->slot);
}

static int lfo_target_step(int32_t v, int32_t d)   /* the next setting an LFO may move, d ways (0: none) */
{
    while (d) {
        int32_t s = d > 0 ? 1 : -1;
        do
            v += s;
        while (v > 0 && v <= (int32_t)SND_N && !lfo_can((uint32_t)(v - 1)));
        if (v <= 0)
            return 0;
        if (v > (int32_t)SND_N)
            return v - s;
        d -= s;
    }
    return v;
}

/* the scenes, the presets and NAME (below) */
static void scene_go(uint32_t i);
static void scene_save_ask(uint32_t i);
static void preset_go(uint32_t pt, uint32_t i);
static void preset_save_ask(uint32_t pt);
static void name_store(void);

/* a control turned: d detents, a the same accelerated (wide ranges) */
static void ctl_turn(uint32_t k, int32_t d, int32_t a)
{
    cn_slot_t *s = &proj.slot[ed.slot % CN_SLOTS];
    uint32_t c, v = ed.dv % DR_VOICES;
    if (k < SND_N) {
        snd_set(k, snd.v[k] + (SND[k].hi - SND[k].lo > 24 ? a : d));
        return;
    }
    c = k - KC;
    switch (c) {
    case C_SLOT: ed.slot = (uint8_t)clampi(ed.slot + d, 0, CN_SLOTS - 1); return;
    case C_ROOT: s->root = (uint8_t)(((int32_t)s->root + d % 12 + 12) % 12); cn_refresh(ed.slot); return;
    case C_TYPE: s->type = (uint8_t)clampi(s->type + d, 0, HM_TYPES - 1); cn_refresh(ed.slot); return;
    case C_LEN: s->len = LENS[clampi(len_at(s->len) + d, 0, NLENS - 1)]; return;
    case C_SLOTS:
        proj.section[0].length = (uint8_t)clampi(proj.section[0].length + d, 1, CN_SLOTS);
        proj.section[0].start = 0;
        return;
    case C_PLAYS: proj.plays = (uint8_t)clampi(proj.plays + d, 0, 16); return;
    case C_KEY: {
        int32_t at = clampi((int32_t)(proj.key % 12u) * 2 + pl_minor() + d, 0, 23);
        proj.key = (uint8_t)(at / 2);
        proj.mode = (uint8_t)(at % 2 ? 5u : 0u);
        return;
    }
    case C_TEMPO: proj.bpm = (float)clampi((int32_t)(proj.bpm + 0.5f) + d, 30, 240); return;
    case C_LIBK: app_say(LIB_N[lib_k()], "SELECT A TRACK FOR ANOTHER"); return;
    case C_ENTRY: ed.pick[lib_k()] = (uint8_t)clampi(ed.pick[lib_k()] + d, 0, lib_n(lib_k()) - 1); return;
    case C_LOAD:
        if (d > 0) {
            char t[32];
            lib_load(lib_k());
            upper(t, lib_name(lib_k(), ed.pick[lib_k()]), sizeof t);
            app_say("LOADED", t);
        }
        return;
    case C_VOIC: s->voicing = (int8_t)clampi(s->voicing + d, HM_MIN_VOICING, HM_MAX_VOICING); cn_refresh(ed.slot); return;
    case C_COLOUR: proj.colour = (int8_t)clampi(proj.colour + d, -1, 2); again(); return;
    case C_JUMP: proj.jump = (uint8_t)clampi(proj.jump + a, 0, 100); return;
    case C_TRANS: proj.transpose = (int8_t)clampi(proj.transpose + d, -24, 24); again(); return;
    case C_DEGREE: proj.degree = (uint8_t)clampi(proj.degree + d, 0, 7); again(); return;
    case C_AMODE: {                      /* OFF below the first: SYNTH plays its SEQ pattern instead */
        int32_t m = clampi((proj.t1_seq ? -1 : (int32_t)proj.arp.mode) + d, -1, CN_ARP_MODES - 1);
        synth_seq(m < 0);
        if (m >= 0)
            proj.arp.mode = (uint8_t)m;
        return;
    }
    case C_AOCTS: proj.arp.octaves = (int8_t)clampi(proj.arp.octaves + d, -10, 10); return;
    case C_APATT: proj.arp.pattern = (uint8_t)clampi(proj.arp.pattern + d, 0, CN_ARP_PATTERNS); return;
    case C_ACHANCE: proj.arp.chance = (uint8_t)clampi(proj.arp.chance + a, 0, 100); return;
    case C_DVOICE: ed.dv = (uint8_t)clampi(ed.dv + d, 0, DR_VOICES - 1); return;
    case C_DTUNE: snd.kit[v][DK_TUNE] = (int8_t)clampi(snd.kit[v][DK_TUNE] + d, -12, 12); snd_dirty = 1; return;
    case C_DDECAY:
    case C_DLEVEL:
    case C_DSNAP: {
        uint32_t f = c == C_DDECAY ? DK_DECAY : c == C_DLEVEL ? DK_LEVEL : DK_SNAP;
        snd.kit[v][f] = (int8_t)clampi(snd.kit[v][f] + a, 0, 100);
        snd_dirty = 1;
        return;
    }
    case C_DCHANCE: drm.chance[v] = (uint8_t)clampi(drm.chance[v] + a, 0, 100); return;
    case C_DMUTE:
        drm.mute = (uint8_t)(d > 0 ? drm.mute | 1u << v : drm.mute & ~(1u << v));
        return;
    case C_DSWING: drm.swing = (uint8_t)clampi(drm.swing + d, 50, 75); return;
    case C_DSTEP: ed.dstep = (uint8_t)clampi(ed.dstep + d, 0, (drm.steps ? drm.steps : 16) - 1); return;
    case C_DHIT: {
        uint32_t b = 1u << ed.dstep;
        int32_t h = !(drm.gate[v] & b) ? 0 : (drm.acc[v] & b) ? 2 : 1;
        h = clampi(h + d, 0, 2);
        drm.gate[v] = (uint16_t)(h ? drm.gate[v] | b : drm.gate[v] & ~b);
        drm.acc[v] = (uint16_t)(h == 2 ? drm.acc[v] | b : drm.acc[v] & ~b);
        return;
    }
    case C_DSTEPS:
        drm.steps = (uint8_t)clampi(drm.steps + d, 1, 16);
        if (ed.dstep >= drm.steps)
            ed.dstep = (uint8_t)(drm.steps - 1u);
        return;
    case C_MCH:
        mel_all_off();
        pl_mel_ch = (uint8_t)clampi(pl_mel_ch + d, 0, 15);
        return;
    case C_SCENE: sto.sc_sel = (uint8_t)clampi(sto.sc_sel + d, 0, NSCENES - 1); nm.sc_touched = 1; return;
    case C_SLOAD:
        nm.sc_touched = 1;
        if (d > 0)
            scene_go(sto.sc_sel);
        return;
    case C_SSAVE:
        nm.sc_touched = 1;
        if (d > 0)
            scene_save_ask(sto.sc_sel);
        return;
    case C_MORPH: sto.morph = (uint8_t)clampi(sto.morph + d, 0, 6); return;
    case C_PRESET: {
        uint32_t pt = pt_of(ed.track);
        sto.pr_sel[pt] = (uint8_t)clampi(sto.pr_sel[pt] + d, 0, (int32_t)pr_n(pt) - 1);
        return;
    }
    case C_PLOAD:
        if (d > 0)
            preset_go(pt_of(ed.track), sto.pr_sel[pt_of(ed.track)]);
        return;
    case C_PSAVE:
        if (d > 0)
            preset_save_ask(pt_of(ed.track));
        return;
    case C_KCH: cfg.keys_ch = (uint8_t)clampi(cfg.keys_ch + d, 0, 17); return;
    case C_CLKIN: cfg.clock_in = d > 0; if (!cfg.clock_in) pl.ext = 0; return;
    case C_XPORT: cfg.transport = d > 0; return;
    case C_CLKOUT: cfg.clock_out = d > 0; return;
    case C_PC: cfg.pc_in = d > 0; return;
    case C_SAVER: cfg.saver = d > 0; return;
    case C_IDLE: cfg.idle = (uint8_t)clampi(cfg.idle + d, 1, 60); return;
    case C_METRO: cfg.metro = (uint8_t)clampi(cfg.metro + d, 0, 2); return;
    case C_NOUT:                         /* (off: the notes out sounding let go) */
        nout_on = d > 0;
        if (!nout_on) {
            nout_all_off(NO_DRONE);
            nout_all_off(NO_SYNTH);
            nout_all_off(NO_BASS);
        }
        return;
    case C_NPOS:
        nm.pos = (uint8_t)clampi(nm.pos + d, 0, (nm.kind == 2u ? PR_NAME : SC_NAME) - 1);
        return;
    case C_NCHAR: {
        static const char CH[] = NM_CHARS;
        int32_t n = (int32_t)sizeof CH - 1, at = 0, j;
        if (!nm.kind)
            return;
        for (j = 0; j < nm.pos; j++)     /* (a name shorter than the position: spaces to it) */
            if (!nm.t[j])
                nm.t[j] = ' ';
        while (at < n && CH[at] != (nm.t[nm.pos] ? nm.t[nm.pos] : ' '))
            at++;
        nm.t[nm.pos] = CH[((at + d) % n + n) % n];
        if (!nm.t[nm.pos + 1u] && nm.pos + 1u < sizeof nm.t)
            nm.t[nm.pos + 1u] = 0;
        nm.dirty = 1;
        return;
    }
    case C_NSTORE:
        if (d > 0)
            name_store();
        return;
    }
    if (c >= C_TR0 && c < C_SQ0) {
        cn_track_t *r = &proj.track[(c - C_TR0) / 8u];
        switch ((c - C_TR0) % 8u) {
        case TF_FOLLOW: r->follow = (uint8_t)clampi(r->follow + d, 0, CN_FOLLOWS - 1); break;
        case TF_OCTAVE: r->octave = (int8_t)clampi(r->octave + d, 0, 8); break;
        case TF_DENSITY: r->density = (int8_t)clampi(r->density + a, -100, 100); break;
        case TF_SPREAD: r->spread = (uint8_t)clampi(r->spread + d, 0, 8); break;
        case TF_CLOCK: r->clock = (uint8_t)clampi(r->clock + d, 0, CN_CLOCKS - 1); break;
        case TF_FEEL: r->feel = (uint8_t)clampi(r->feel + d, 0, 2); break;
        case TF_SWING: r->swing = (uint8_t)clampi(r->swing + d, 50, 75); break;
        case TF_GATE: r->gate = (uint8_t)clampi(r->gate + a, 1, CN_GATE_LEGATO); break;
        }
        return;
    }
    if (c >= C_SQ0 && c < C_LF0) {
        uint32_t ti = (c - C_SQ0) / 8u % CN_TRACKS;
        cn_track_t *r = &proj.track[ti];
        int32_t n = r->steps ? r->steps : 1, i;
        cn_step_t *p = &r->step[ed.cur[ti] % CN_STEPS];
        switch ((c - C_SQ0) % 8u) {
        case SF_ON:
            if (ti == CN_T_ARP)
                synth_seq(d > 0);
            else
                r->mute = d < 0;
            break;
        case SF_STEPS:
            r->steps = (uint8_t)clampi(r->steps + d, 1, CN_STEPS);
            if (ed.cur[ti] >= r->steps)
                ed.cur[ti] = (uint8_t)(r->steps - 1u);
            break;
        case SF_ROTATE: {                /* the steps moved later (right) or earlier, round */
            int32_t m = ((d % n) + n) % n;
            cn_step_t tmp[CN_STEPS];
            for (i = 0; i < n; i++)
                tmp[(i + m) % n] = r->step[i];
            for (i = 0; i < n; i++)
                r->step[i] = tmp[i];
            ed.rot[ti] = (int8_t)((((int32_t)ed.rot[ti] + d) % n + n) % n);
            if (ed.rot[ti] > n / 2)
                ed.rot[ti] = (int8_t)(ed.rot[ti] - n);
            break;
        }
        case SF_OFFSET:                  /* every note a step of FOLLOW up or down */
            for (i = 0; i < CN_STEPS; i++)
                r->step[i].value = (int8_t)clampi(r->step[i].value + d, VMIN, VMAX);
            ed.off[ti] = (int8_t)clampi(ed.off[ti] + d, -99, 99);
            break;
        case SF_STEP: ed.cur[ti] = (uint8_t)clampi(ed.cur[ti] + d, 0, n - 1); break;
        case SF_NOTE:                    /* a REST below the lowest; up from a REST, the note it had */
            if (!p->gate) {
                if (d > 0) {
                    p->gate = 1;
                    if (!p->len)
                        p->len = 1;
                    if (!p->vel)
                        p->vel = 100;
                }
            } else if (p->value + d < VMIN)
                p->gate = 0;
            else
                p->value = (int8_t)clampi(p->value + d, VMIN, VMAX);
            break;
        case SF_LEN: p->len = (uint8_t)clampi((p->len ? p->len : 1) + d, 1, CN_STEPS); break;
        case SF_VEL: p->vel = (uint8_t)clampi((p->vel ? p->vel : 100) + a, 1, 127); break;
        }
        return;
    }
    if (c >= C_LF0 && c < C_N) {
        uint32_t f = (c - C_LF0) % LF_N;
        int16_t *x = lfo_field(c);
        if (f == LF_SHAPE)
            *x = (int16_t)clampi(*x + d, 0, LS_N - 1);
        else if (f == LF_RATE)
            *x = (int16_t)clampi(*x + d, 0, LFO_RATE_MAX);
        else if (f == LF_DEPTH)
            *x = (int16_t)clampi(*x + a, 0, 100);
        else if (f == LF_POL)
            *x = (int16_t)clampi(*x + d, 0, 2);
        else if (f <= LF_T4)
            *x = (int16_t)lfo_target_step(*x, d);
        else
            *x = (int16_t)clampi(*x + a, 0, 200);
        snd_dirty = 1;
    }
}

/* ------------------------------------------------------------- navigation --- */
static int page_shows(int p)             /* for the track selected */
{
    return PAGES[p].track == TR_ANY || PAGES[p].track == ed.track;
}

static int page_nth(uint32_t button, uint32_t track, int n)   /* a button's n-th page for a track, -1 none */
{
    int p;
    for (p = 0; p < NPAGES; p++)
        if (PAGES[p].button == button && (PAGES[p].track == TR_ANY || PAGES[p].track == track) && n-- == 0)
            return p;
    return -1;
}

static int page_index(int pg)            /* its place among its button's pages for the track selected */
{
    int p, n = 0;
    for (p = 0; p < pg; p++)
        if (PAGES[p].button == PAGES[pg].button && page_shows(p))
            n++;
    return n;
}

static int page_count(uint32_t button)
{
    int p, n = 0;
    for (p = 0; p < NPAGES; p++)
        if (PAGES[p].button == button && page_shows(p))
            n++;
    return n;
}

static uint16_t page_knob(int pg, uint32_t i)   /* knob i of a page, as OCT- has it */
{
    if (pg < 0)
        return KN;
    if (ed.alt && PAGES[pg].alt[i] != KN)
        return PAGES[pg].alt[i];
    return PAGES[pg].k[i];
}

static void page_shown(void);            /* (ui.c: the new page drawn whole) */

static void nav_button(uint32_t b)       /* a page button: its first page, or (again) its next */
{
    int n = page_count(b);
    if (ed.pg >= 0 && ed.button == b && n)
        ed.pg = (int8_t)page_nth(b, ed.track, (page_index(ed.pg) + 1) % n);
    else
        ed.pg = (int8_t)page_nth(b, ed.track, 0);
    ed.button = (uint8_t)b;
    page_shown();
}

static void nav_track(int32_t d)         /* SELECT: another track; a track's page, the same place on the new one's */
{
    int at = ed.pg >= 0 ? page_index(ed.pg) : 0, keep = ed.pg >= 0 && PAGES[ed.pg].track == TR_ANY, n;
    ed.track = (uint8_t)clampi(ed.track + d, 0, NTR - 1);
    if (!keep) {
        n = page_count(ed.button);
        ed.pg = (int8_t)(n ? page_nth(ed.button, ed.track, at < n ? at : n - 1) : -1);
    }
    app_say("TRACK", TRACK_NAME[ed.track]);
}

static void pages_init(void)
{
    uint32_t i;
    __builtin_memset(&ed, 0, sizeof ed);
    __builtin_memset(&nm, 0, sizeof nm);
    ed.button = B_HOME;
    ed.pg = (int8_t)page_nth(B_HOME, TR_DRONE, 0);
    for (i = 0; i < PROGS_N; i++)
        if (pl_streq(PROGS[i].name, PL_START))
            ed.pick[0] = (uint8_t)i;
    ed.pick[3] = drm.lib;
}

/* ------------------------------------------------- the scenes, the presets --- */
static void scene_cat(char *t, uint32_t i)   /* "SCENE n" */
{
    t[0] = 0;
    text_cat(t, "SCENE ");
    cat_int(t, (int32_t)i + 1);
}

static void sc_loaded(void)              /* a scene or the work loaded: the pages from its start */
{
    ed.slot = 0;
    __builtin_memset(ed.cur, 0, sizeof ed.cur);
    __builtin_memset(ed.rot, 0, sizeof ed.rot);
    __builtin_memset(ed.off, 0, sizeof ed.off);
    ed.pick[3] = drm.lib;
    if (ed.dstep >= drm.steps)
        ed.dstep = 0;
}

static void scene_go(uint32_t i)         /* SCENES' LOAD, PLAY on SCENES: now, or playing, at the next bar */
{
    char t[24];
    scene_cat(t, i);
    if (!(sto.sc_used >> i & 1u))
        app_say(t, "IS EMPTY");
    else if (pl.playing) {
        sto.pending = (int8_t)i;
        app_say(t, "AT THE NEXT BAR");
    } else if (sc_load(i))
        app_say(t, "COULD NOT BE READ");
    else
        app_say(t, sto.sc_name[i]);
}

static void scene_save(uint32_t i)       /* into scene i: a used one keeps its name, an empty one takes the piece's */
{
    char t[24], n[SC_NAME + 1];
    scene_cat(t, i);
    name_set(n, sto.sc_used >> i & 1u ? sto.sc_name[i] : sto.cur, SC_NAME);
    if (sc_save(i, n))
        app_say(t, "NOT SAVED");
    else {
        text_cat(t, " SAVED");
        app_say(t, n);
    }
}

static void scene_save_ask(uint32_t i)
{
    char t[32];
    if (!(sto.sc_used >> i & 1u)) {
        scene_save(i);
        return;
    }
    ed.ask = 1;
    ed.ask_i = (uint8_t)i;
    t[0] = 0;
    text_cat(t, "REPLACE SCENE ");
    cat_int(t, (int32_t)i + 1);
    text_cat(t, "?");
    app_say(t, "SEL: YES");
}

static void preset_go(uint32_t pt, uint32_t i)   /* PRESETS' LOAD: entry i into the track's sound */
{
    char t[24];
    int u = pr_user(pt, i);
    if (u >= 0 && !(sto.pr_used[pt] >> u & 1u)) {
        t[0] = 0;
        text_cat(t, "USER ");
        cat_int(t, u + 1);
        app_say(t, "IS EMPTY");
        return;
    }
    pr_load(pt, i);
    pr_name(pt, i, t);
    app_say("LOADED", t);
}

static void preset_save(uint32_t pt, uint32_t u)   /* into user slot u: a used one keeps its name, an empty one takes
                                                    * the name of the preset loaded last (else USER n) */
{
    char t[24], n[PR_NAME + 1];
    t[0] = 0;
    text_cat(t, "USER ");
    cat_int(t, (int32_t)u + 1);
    if (sto.pr_used[pt] >> u & 1u)
        name_set(n, sto.pr_name[pt][u], PR_NAME);
    else
        name_set(n, sto.pr_cur[pt][0] ? sto.pr_cur[pt] : t, PR_NAME);
    sto.pr_sel[pt] = (uint8_t)(1u + pr_factory_n(pt) + u);
    if (pr_save(pt, u, n))
        app_say(t, "NOT SAVED");
    else {
        text_cat(t, " SAVED");
        app_say(t, n);
    }
}

static void preset_save_ask(uint32_t pt)   /* PRESETS' SAVE: into the user preset K1 shows (on another, the first empty) */
{
    int u = pr_user(pt, sto.pr_sel[pt]);
    char t[32];
    if (u < 0) {
        for (u = 0; u < NUSER && (sto.pr_used[pt] >> u & 1u); u++)
            ;
        if (u >= NUSER) {
            app_say("NO EMPTY USER PRESET", "TURN K1 TO ONE TO REPLACE");
            return;
        }
    }
    if (!(sto.pr_used[pt] >> u & 1u)) {
        preset_save(pt, (uint32_t)u);
        return;
    }
    ed.ask = 2;
    ed.ask_pt = (uint8_t)pt;
    ed.ask_i = (uint8_t)u;
    t[0] = 0;
    text_cat(t, "REPLACE USER ");
    cat_int(t, u + 1);
    text_cat(t, "?");
    app_say(t, "SEL: YES");
}

static void ask_answer(int yes)          /* SEL (yes) or anything else (no) after a question */
{
    uint32_t a = ed.ask;
    ed.ask = 0;
    if (!yes)
        app_say("NOT SAVED", "");
    else if (a == 1u)
        scene_save(ed.ask_i);
    else if (a == 2u)
        preset_save(ed.ask_pt, ed.ask_i);
}

static void sound_step(int32_t d)        /* OCT- held, PRESETS: the track's next preset (the empty user ones passed) */
{
    uint32_t pt = pt_of(ed.track), n = pr_n(pt), i = sto.pr_sel[pt] % n, j;
    if (ed.track == TR_MELODY) {
        app_say("MELODY", "HAS NO SOUND PRESETS");
        return;
    }
    for (j = 0; j < n; j++) {
        int u;
        i = (i + (d > 0 ? 1u : n - 1u)) % n;
        u = pr_user(pt, i);
        if (u < 0 || (sto.pr_used[pt] >> u & 1u))
            break;
    }
    sto.pr_sel[pt] = (uint8_t)i;
    preset_go(pt, i);
}

/* ------------------------------------------------------------------ NAME --- */
static void name_store(void)
{
    char t[24];
    int n = text_len(nm.t), r;
    while (n > 0 && nm.t[n - 1] == ' ')
        nm.t[--n] = 0;
    if (!nm.kind)
        return;
    if (!n) {
        app_say("A NAME", "CANNOT BE EMPTY");
        return;
    }
    r = nm.kind == 1u ? sc_rename(nm.i, nm.t) : pr_rename(nm.pt, nm.i, nm.t);
    nm.dirty = 0;
    if (r)
        app_say("NAME", "NOT STORED");
    else {
        name_set(t, "NAME STORED", 23u);
        app_say(t, nm.t);
    }
}

static void page_moved(int from, int to) /* another page shown: NAME's name stored, what it names next */
{
    if (from >= 0 && PAGES[from].view == V_NAME && nm.dirty)
        name_store();
    if (from >= 0 && PAGES[from].view == V_SCENES && (nm.sc_touched || !nm.kind)) {   /* (else NAME keeps the preset
                                                                                         * an EDIT page chose) */
        nm.kind = (uint8_t)(sto.sc_used >> sto.sc_sel & 1u);
        nm.i = sto.sc_sel;
    } else if (from >= 0 && PAGES[from].view == V_PRESETS) {
        uint32_t pt = pt_of(PAGES[from].track);
        int u = pr_user(pt, sto.pr_sel[pt]);
        nm.kind = (uint8_t)(u >= 0 && (sto.pr_used[pt] >> u & 1u) ? 2u : 0u);
        nm.pt = (uint8_t)pt;
        nm.i = (uint8_t)(u < 0 ? 0 : u);
    }
    if (to >= 0 && PAGES[to].view == V_SCENES)
        nm.sc_touched = 0;
    if (to >= 0 && PAGES[to].view == V_NAME) {
        __builtin_memset(nm.t, 0, sizeof nm.t);
        if (nm.kind == 1u && (sto.sc_used >> nm.i & 1u))
            name_set(nm.t, sto.sc_name[nm.i], SC_NAME);
        else if (nm.kind == 2u && (sto.pr_used[nm.pt] >> nm.i & 1u))
            name_set(nm.t, sto.pr_name[nm.pt][nm.i], PR_NAME);
        else
            nm.kind = 0;
        nm.pos = 0;
        nm.dirty = 0;
    }
}
