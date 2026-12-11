/* SPDX-License-Identifier: MIT
 * Copyright 2026 Kolbjørn Lyslo */
/* Conducting FM-1's saving. What the flash keeps (the platform's store objects, app.h):
 *   OBJ_SETTINGS   the player's own: MORPH, the melody's MIDI channel, the scene SCENES points at
 *   OBJ_WORK       what plays now (the sound and the piece), saved a few seconds after a change while stopped: power
 *                  off and on, and it is all there
 *   OBJ_SC0 + n    the 16 scenes: each a name, the sound of every track (with the drums' kit and the LFOs) and the
 *                  piece (the playlist, the tracks' settings and patterns, the drums' pattern)
 *   OBJ_PR0 + t    the user's sound presets, 16 for each of DRONE, ARP, BASS and DRUMS: a name and the track's
 *                  settings (DRUMS: the kit too)
 * A sound is written as pairs (a setting's key, its value: sound.c snd_key), so a record keeps its values when
 * settings are added or moved; a setting it does not hold takes its default (a scene) or stays as it is (a preset).
 * The piece is written as the conductor holds it, with its size: a scene from a build where that changed loads its
 * sound alone. Backup and restore over USB take all of them (app.h APP_BACKUP_OBJS).
 * Part of the unity build (app.c), after play.c and presets.c, before pages.c. */

#define ST_SET_MAGIC 0x54534E43u         /* "CNST" */
#define ST_SC_MAGIC 0x43534E43u          /* "CNSC": a scene, and the work */
#define ST_PR_MAGIC 0x52504E43u          /* "CNPR": a track's presets */
#define ST_VERSION 1u
#define NSCENES 16
#define NUSER 16                         /* user presets a track */
#define NPT 4                            /* the tracks with presets: DRONE, ARP, BASS, DRUMS */
#define SC_NAME 16
#define PR_NAME 12
#define PR_PAIRS 40                      /* settings a preset holds at most */
#define PR_SLOT (1 + PR_NAME + 1 + 4 * PR_PAIRS + DR_VOICES * DK_N)
#define PR_HEAD 8
_Static_assert(PR_HEAD + NUSER * PR_SLOT <= PLAT_STORE_MAX, "a track's presets fit an object");
_Static_assert(S_BR_AIR - S_DR_CHOIR + 1 <= PR_PAIRS + 1, "the drone's settings fit a preset");

/* MORPH: OFF or so long (beats) */
static const uint8_t MORPH_BEATS[7] = {0, 1, 2, 4, 8, 16, 32};
static const char *const MORPH_N[7] = {"OFF", "1 BEAT", "2 BEATS", "1 BAR", "2 BARS", "4 BARS", "8 BARS"};

/* the player's settings past the sound (OBJ_SETTINGS, with MORPH and the scene chosen) */
typedef struct {
    uint8_t keys_ch;                     /* MIDI notes in, played as the keys: 0 OFF, 1 .. 16, 17 OMNI */
    uint8_t clock_in;                    /* 0 INTERNAL, 1 FOLLOW (a MIDI clock coming in sets the time) */
    uint8_t transport;                   /* 0 OFF, 1 FOLLOW (MIDI Start, Continue, Stop) */
    uint8_t clock_out;                   /* 0 OFF, 1 ON (MIDI clock, Start and Stop out over USB) */
    uint8_t pc_in;                       /* 0 OFF, 1 ON (Program Change 1 .. 16 on the keys' channel: that scene) */
    uint8_t saver;                       /* the screensaver: 0 OFF, 1 ON */
    uint8_t idle;                        /* its wait, minutes */
    uint8_t metro;                       /* the metronome: 0 OFF, 1 WHILE REC, 2 ALWAYS */
} cfg_t;
static const cfg_t CFG_DEF = {17, 1, 1, 0, 1, 1, 10, 0};
static cfg_t cfg;

/* the buffer a record is made and read in (lent to a restore: APP_BACKUP_BUF) */
uint8_t cn_io[PLAT_STORE_MAX] __attribute__((aligned(4)));

static struct {
    char sc_name[NSCENES][SC_NAME + 1];
    uint16_t sc_used;                    /* a bit each scene that holds one */
    char pr_name[NPT][NUSER][PR_NAME + 1];
    uint16_t pr_used[NPT];
    int8_t scene;                        /* the scene loaded last, -1 none */
    int8_t pending;                      /* playing: the scene to load at the next bar, -1 none */
    uint8_t sc_sel;                      /* SCENES' K1 */
    uint8_t morph;                       /* MORPH_N's */
    char cur[SC_NAME + 1];               /* what plays: the scene's name, or the library progression's */
    uint8_t pr_sel[NPT];                 /* each PRESETS page's K1: 0 DEFAULT, the factory's, then USER 1 .. 16 */
    char pr_cur[NPT][PR_NAME + 1];       /* the preset each track loaded last ("" none) */
    uint32_t work_sum, set_sum;          /* what the flash holds (a record's CRC), 0 unknown */
    uint32_t changed_at;                 /* when it last differed from the flash */
    uint8_t hold;                        /* a backup streams: nothing saved */
    uint32_t saves, fails;               /* counted (the tests) */
} sto = {.scene = -1, .pending = -1};

/* ---------------------------------------------------------- the bytes --- */
static uint8_t *io_p;
static uint32_t io_n, io_bad;

static void io_at(uint8_t *p, uint32_t n)
{
    io_p = p;
    io_n = n;
    io_bad = 0;
}
static void io_w8(uint32_t v)
{
    if (!io_n) {
        io_bad = 1;
        return;
    }
    *io_p++ = (uint8_t)v;
    io_n--;
}
static void io_w16(uint32_t v) { io_w8(v); io_w8(v >> 8); }
static void io_w32(uint32_t v) { io_w16(v); io_w16(v >> 16); }
static void io_wbytes(const void *s, uint32_t n)
{
    const uint8_t *b = s;
    while (n--)
        io_w8(*b++);
}
static void io_wname(const char *s, uint32_t n)    /* n bytes: the name, zeros after */
{
    uint32_t i, end = 0;
    for (i = 0; i < n; i++) {
        end |= !s[i];
        io_w8(end ? 0u : (uint8_t)s[i]);
    }
}
static uint32_t io_r8(void)
{
    if (!io_n) {
        io_bad = 1;
        return 0;
    }
    io_n--;
    return *io_p++;
}
static uint32_t io_r16(void) { uint32_t a = io_r8(); return a | io_r8() << 8; }
static uint32_t io_r32(void) { uint32_t a = io_r16(); return a | io_r16() << 16; }
static void io_rbytes(void *d, uint32_t n)
{
    uint8_t *b = d;
    while (n--)
        *b++ = (uint8_t)io_r8();
}
static void io_rname(char *d, uint32_t n)   /* n bytes into d (n + 1), upper case, printable */
{
    uint32_t i;
    for (i = 0; i < n; i++) {
        uint32_t c = io_r8();
        d[i] = (char)(c >= 'a' && c <= 'z' ? c - 32u : c >= 32u && c < 127u ? c : 0u);
    }
    d[n] = 0;
}
static void name_set(char *d, const char *s, uint32_t n)   /* a name, upper case, cut to n */
{
    upper(d, s, n + 1u);
}

static uint32_t cn_crc(const uint8_t *p, uint32_t n)
{
    uint32_t c = 0xFFFFFFFFu, k;
    while (n--) {
        c ^= *p++;
        for (k = 0; k < 8u; k++)
            c = c >> 1 ^ (0xEDB88320u & (0u - (c & 1u)));
    }
    return ~c;
}

/* --------------------------------------------------- a scene's record --- */
static uint32_t sc_write(const char *name, int scene)   /* the sound and the piece into cn_io: its length, 0 too long */
{
    uint32_t i, j;
    io_at(cn_io, sizeof cn_io);
    io_w32(ST_SC_MAGIC);
    io_w16(ST_VERSION);
    io_w8((uint32_t)(scene + 1));           /* (the work: the scene loaded) */
    io_w8(0);
    io_wname(name, SC_NAME);
    io_w16(SND_N);
    for (i = 0; i < SND_N; i++) {
        io_w16(snd_key(i));
        io_w16((uint32_t)(uint16_t)snd.v[i]);
    }
    io_w8(DR_VOICES);
    io_w8(DK_N);
    io_wbytes(snd.kit, sizeof snd.kit);
    io_w8(NLFO);
    io_w8(LF_N);
    for (i = 0; i < NLFO; i++)
        for (j = 0; j < LF_N; j++) {
            int32_t v = snd.lfo[i][j];
            if (j >= LF_T1 && j <= LF_T4)  /* a target by its key */
                v = v > 0 ? snd_key((uint32_t)(v - 1) % SND_N) : 0;
            io_w16((uint32_t)(uint16_t)v);
        }
    _Static_assert(sizeof proj == 384, "the piece as scenes hold it (a new field into its padding, else a scene's piece is lost)");
    io_w16(sizeof proj);
    io_wbytes(&proj, sizeof proj);
    io_w16(sizeof drm);
    io_wbytes(&drm, sizeof drm);
    return io_bad ? 0u : (uint32_t)(io_p - cn_io);
}

/* cn_io's n bytes, a scene's: its sound (snd: the defaults where it holds none) and, if it fits this build, its piece;
 * name (SC_NAME + 1) its name, *scene the scene the work was. 0 read, -1 not a scene (nothing changed) */
static int sc_read(uint32_t n, char *name, int *scene)
{
    static sound_t was;
    uint32_t i, j, k, m;
    io_at(cn_io, n);
    if (io_r32() != ST_SC_MAGIC || io_r16() != ST_VERSION)
        return -1;
    k = io_r8();
    (void)io_r8();
    io_rname(name, SC_NAME);
    if (scene)
        *scene = (int)k - 1;
    was = snd;
    snd_defaults();
    m = io_r16();
    for (i = 0; i < m && !io_bad; i++) {
        int32_t id = snd_of_key((uint16_t)io_r16()), v = (int16_t)io_r16();
        if (id >= 0)
            snd_set((uint32_t)id, v);
    }
    k = io_r8();
    m = io_r8();
    for (i = 0; i < k; i++)
        for (j = 0; j < m; j++) {
            int32_t v = (int8_t)io_r8();
            if (i < DR_VOICES && j < DK_N)
                snd.kit[i][j] = (int8_t)snd_clamp(v, DK_LO[j], DK_HI[j]);
        }
    k = io_r8();
    m = io_r8();
    for (i = 0; i < k; i++)
        for (j = 0; j < m; j++) {
            int32_t v = (int16_t)io_r16();
            if (i >= NLFO || j >= LF_N)
                continue;
            if (j >= LF_T1 && j <= LF_T4)
                v = v ? snd_of_key((uint16_t)v) + 1 : 0;
            snd.lfo[i][j] = (int16_t)v;
        }
    if (io_bad) {
        snd = was;
        return -1;
    }
    snd_dirty = 1;
    if (io_r16() == sizeof proj && io_n >= sizeof proj) {   /* the piece, as this build holds it */
        io_rbytes(&proj, sizeof proj);
        if (io_r16() == sizeof drm && io_n >= sizeof drm)
            io_rbytes(&drm, sizeof drm);
    }
    return 0;
}

/* ------------------------------------------------------ the presets --- */
static uint32_t pt_of(uint32_t track) { return track >= 4u ? 3u : track; }   /* (pages.c TR_*: DRUMS 4) */
static uint32_t pr_factory_n(uint32_t pt) { return pt == 0u ? NDRONE_FACTORY : pt == 1u ? NARP_FACTORY : 0u; }
static uint32_t pr_n(uint32_t pt) { return 1u + pr_factory_n(pt) + NUSER; }   /* DEFAULT, the factory's, the user's */
static int pr_user(uint32_t pt, uint32_t i) { return (int)i - 1 - (int)pr_factory_n(pt); }   /* its user slot, < 0 none */
static int pr_track(uint32_t pt) { return pt == 3u ? 4 : (int)pt; }   /* snd_track's */

static void pr_name(uint32_t pt, uint32_t i, char *t)   /* entry i's name (t: 24 bytes) */
{
    int u = pr_user(pt, i);
    t[0] = 0;
    if (i == 0u)
        text_cat(t, "DEFAULT");
    else if (u < 0)
        text_cat(t, pt == 0u ? DRONE_FACTORY_NAME[i - 1u] : ARP_FACTORY_NAME[i - 1u]);
    else if (sto.pr_used[pt] >> u & 1u)
        text_cat(t, sto.pr_name[pt][u]);
    else {
        text_cat(t, "USER ");
        cat_int(t, u + 1);
        text_cat(t, " -");
    }
}

static int pr_obj_load(uint32_t pt)      /* the track's presets into cn_io: 1 read, 0 none (made empty) */
{
    int n = plat_store_load(OBJ_PR0 + pt, cn_io, sizeof cn_io);
    io_at(cn_io, n > 0 ? (uint32_t)n : 0u);
    if (n == PR_HEAD + NUSER * PR_SLOT && io_r32() == ST_PR_MAGIC && io_r8() == pt && io_r8() == ST_VERSION &&
        io_r16() == PR_SLOT)
        return 1;
    __builtin_memset(cn_io, 0, sizeof cn_io);
    io_at(cn_io, PR_HEAD);
    io_w32(ST_PR_MAGIC);
    io_w8(pt);
    io_w8(ST_VERSION);
    io_w16(PR_SLOT);
    return 0;
}

static void pr_load(uint32_t pt, uint32_t i)   /* entry i into the sound */
{
    int u = pr_user(pt, i), tr = pr_track(pt);
    uint32_t k;
    char t[24];
    if (i == 0u) {                       /* DEFAULT: the track's settings as at power-on */
        for (k = 0; k < SND_N; k++)
            if (snd_track(k) == tr)
                snd_set(k, SND[k].def);
        if (pt == 3u)
            snd_kit_default();
    } else if (u < 0) {
        for (k = 0; k < (pt == 0u ? NDRONE_IDS : NARP_IDS); k++)
            if (pt == 0u)
                snd_set(DRONE_IDS[k], DRONE_FACTORY[i - 1u][k]);
            else
                snd_set(ARP_IDS[k], ARP_FACTORY[i - 1u][k]);
    } else {
        uint32_t m;
        if (!(sto.pr_used[pt] >> u & 1u) || !pr_obj_load(pt))
            return;
        io_at(cn_io + PR_HEAD + (uint32_t)u * PR_SLOT, PR_SLOT);
        (void)io_r8();
        io_p += PR_NAME;
        io_n -= PR_NAME;
        m = io_r8();
        for (k = 0; k < m && k < PR_PAIRS; k++) {
            int32_t id = snd_of_key((uint16_t)io_r16()), v = (int16_t)io_r16();
            if (id >= 0 && snd_track((uint32_t)id) == tr)
                snd_set((uint32_t)id, v);
        }
        if (pt == 3u) {
            io_at(cn_io + PR_HEAD + (uint32_t)u * PR_SLOT + 2u + PR_NAME + 4u * PR_PAIRS, DR_VOICES * DK_N);
            for (k = 0; k < DR_VOICES * DK_N; k++)
                snd.kit[k / DK_N][k % DK_N] = (int8_t)snd_clamp((int8_t)io_r8(), DK_LO[k % DK_N], DK_HI[k % DK_N]);
        }
    }
    snd_dirty = 1;
    pr_name(pt, i, t);
    name_set(sto.pr_cur[pt], i ? t : "", PR_NAME);
}

static int pr_save(uint32_t pt, uint32_t u, const char *name)   /* the track's sound into user slot u: 0 saved */
{
    int tr = pr_track(pt);
    uint32_t k, m = 0;
    char nm[PR_NAME + 1];
    pr_obj_load(pt);
    name_set(nm, name, PR_NAME);
    io_at(cn_io + PR_HEAD + u * PR_SLOT, PR_SLOT);
    __builtin_memset(io_p, 0, PR_SLOT);
    io_w8(1);
    io_wname(nm, PR_NAME);
    for (k = 0; k < SND_N; k++)
        m += snd_track(k) == tr;
    io_w8(m < PR_PAIRS ? m : PR_PAIRS);
    for (k = 0, m = 0; k < SND_N && m < PR_PAIRS; k++)
        if (snd_track(k) == tr) {
            m++;
            io_w16(snd_key(k));
            io_w16((uint32_t)(uint16_t)snd.v[k]);
        }
    if (pt == 3u) {
        io_at(cn_io + PR_HEAD + u * PR_SLOT + 2u + PR_NAME + 4u * PR_PAIRS, DR_VOICES * DK_N);
        io_wbytes(snd.kit, DR_VOICES * DK_N);
    }
    if (plat_store_save(OBJ_PR0 + pt, cn_io, PR_HEAD + NUSER * PR_SLOT)) {
        sto.fails++;
        return -1;
    }
    sto.saves++;
    sto.pr_used[pt] |= (uint16_t)(1u << u);
    name_set(sto.pr_name[pt][u], nm, PR_NAME);
    name_set(sto.pr_cur[pt], nm, PR_NAME);
    return 0;
}

static int pr_rename(uint32_t pt, uint32_t u, const char *name)
{
    char nm[PR_NAME + 1];
    if (!(sto.pr_used[pt] >> u & 1u) || !pr_obj_load(pt))
        return -1;
    name_set(nm, name, PR_NAME);
    io_at(cn_io + PR_HEAD + u * PR_SLOT + 1u, PR_NAME);
    io_wname(nm, PR_NAME);
    if (plat_store_save(OBJ_PR0 + pt, cn_io, PR_HEAD + NUSER * PR_SLOT)) {
        sto.fails++;
        return -1;
    }
    sto.saves++;
    name_set(sto.pr_name[pt][u], nm, PR_NAME);
    return 0;
}

static void pr_names(uint32_t pt)        /* the track's user presets' names from the flash */
{
    uint32_t u;
    sto.pr_used[pt] = 0;
    if (!pr_obj_load(pt))
        return;
    for (u = 0; u < NUSER; u++) {
        io_at(cn_io + PR_HEAD + u * PR_SLOT, PR_SLOT);
        if (io_r8() == 1u) {
            sto.pr_used[pt] |= (uint16_t)(1u << u);
            io_rname(sto.pr_name[pt][u], PR_NAME);
        }
    }
}

/* ------------------------------------------------------- the scenes --- */
static void sc_names(void)               /* the scenes' names from the flash (a record's head) */
{
    uint32_t i;
    uint8_t h[8 + SC_NAME];
    sto.sc_used = 0;
    for (i = 0; i < NSCENES; i++) {
        if (plat_store_head(OBJ_SC0 + i, h, sizeof h) != (int)sizeof h)
            continue;
        io_at(h, sizeof h);
        if (io_r32() != ST_SC_MAGIC || io_r16() != ST_VERSION)
            continue;
        (void)io_r16();
        io_rname(sto.sc_name[i], SC_NAME);
        sto.sc_used |= (uint16_t)(1u << i);
    }
}

static int sc_save(uint32_t i, const char *name)   /* the sound and the piece into scene i: 0 saved */
{
    char nm[SC_NAME + 1];
    uint32_t n;
    name_set(nm, name, SC_NAME);
    if (!(n = sc_write(nm, -1)) || plat_store_save(OBJ_SC0 + i, cn_io, n)) {
        sto.fails++;
        return -1;
    }
    sto.saves++;
    sto.sc_used |= (uint16_t)(1u << i);
    name_set(sto.sc_name[i], nm, SC_NAME);
    sto.scene = (int8_t)i;
    name_set(sto.cur, nm, SC_NAME);
    return 0;
}

static int sc_rename(uint32_t i, const char *name)   /* the name alone changed: the record read, written again */
{
    int n = plat_store_load(OBJ_SC0 + i, cn_io, sizeof cn_io);
    char nm[SC_NAME + 1];
    if (n < 8 + SC_NAME)
        return -1;
    name_set(nm, name, SC_NAME);
    io_at(cn_io + 8, SC_NAME);
    io_wname(nm, SC_NAME);
    if (plat_store_save(OBJ_SC0 + i, cn_io, (uint32_t)n)) {
        sto.fails++;
        return -1;
    }
    sto.saves++;
    name_set(sto.sc_name[i], nm, SC_NAME);
    if (sto.scene == (int)i)
        name_set(sto.cur, nm, SC_NAME);
    return 0;
}

static uint32_t morph_ms(void)           /* MORPH's time at the tempo */
{
    return (uint32_t)((float)MORPH_BEATS[sto.morph % 7u] * 24.0f * pl_ms_clock());
}

static void sc_loaded(void);             /* (pages.c: the pages' places in the new piece) */

static int sc_load(uint32_t i)           /* scene i now: its sound (MORPH's way) and its piece. 0 loaded */
{
    static sound_t old;
    char nm[SC_NAME + 1];
    int n = plat_store_load(OBJ_SC0 + i, cn_io, sizeof cn_io);
    old = snd;
    if (n <= 0 || sc_read((uint32_t)n, nm, 0))
        return -1;
    snd_morph_from(&old, morph_ms(), plat_ms());
    sto.scene = (int8_t)i;
    name_set(sto.cur, nm, SC_NAME);
    sc_loaded();
    return 0;
}

/* ------------------------------------------- the settings, the work --- */
static uint32_t set_write(void)
{
    io_at(cn_io, sizeof cn_io);
    io_w32(ST_SET_MAGIC);
    io_w16(ST_VERSION);
    io_w8(sto.morph);
    io_w8(pl_mel_ch);
    io_w8(sto.sc_sel);
    io_wbytes(&cfg, sizeof cfg);
    io_w8(nout_on);                      /* (after cfg: a record from before it reads OFF) */
    return (uint32_t)(io_p - cn_io);
}

static void set_load(void)
{
    int n = plat_store_load(OBJ_SETTINGS, cn_io, sizeof cn_io);
    io_at(cn_io, n > 0 ? (uint32_t)n : 0u);
    if (io_r32() != ST_SET_MAGIC || io_r16() != ST_VERSION)
        return;
    sto.morph = (uint8_t)(io_r8() % 7u);
    pl_mel_ch = (uint8_t)(io_r8() & 15u);
    sto.sc_sel = (uint8_t)(io_r8() % NSCENES);
    if (io_n >= sizeof cfg) {            /* (a record from before phase 4: the defaults) */
        io_rbytes(&cfg, sizeof cfg);
        cfg.keys_ch = (uint8_t)(cfg.keys_ch > 17u ? 17u : cfg.keys_ch);
        cfg.idle = (uint8_t)(cfg.idle < 1u || cfg.idle > 60u ? 10u : cfg.idle);
        cfg.metro = (uint8_t)(cfg.metro % 3u);
    }
    nout_on = io_n >= 1u ? (uint8_t)(io_r8() & 1u) : 0u;
    sto.set_sum = cn_crc(cn_io, set_write());
}

static int work_load(void)               /* what played at power-off: 0 there */
{
    int n = plat_store_load(OBJ_WORK, cn_io, sizeof cn_io), sc = -1;
    char nm[SC_NAME + 1];
    if (n <= 0 || sc_read((uint32_t)n, nm, &sc))
        return -1;
    sto.work_sum = cn_crc(cn_io, (uint32_t)n);
    sto.scene = (int8_t)(sc >= 0 && sc < NSCENES ? sc : -1);
    name_set(sto.cur, nm, SC_NAME);
    return 0;
}

/* the main loop's, every 250 ms: what changed saved once it rests 3 s, stopped (a flash erase holds the CPU a
 * moment: never while the conductor plays); now, whatever plays, when force */
static void store_tick(uint32_t now, int force)
{
    uint32_t n, w, s;
    if (sto.hold)
        return;
    n = sc_write(sto.cur, sto.scene);
    w = n ? cn_crc(cn_io, n) : 0u;
    if (w && w != sto.work_sum) {
        if (!sto.changed_at)
            sto.changed_at = now | 1u;
        if (force || (!pl.playing && now - sto.changed_at >= 3000u)) {
            if (plat_store_save(OBJ_WORK, cn_io, n) == 0) {
                sto.work_sum = w;
                sto.saves++;
            } else
                sto.fails++;
            sto.changed_at = 0;
        }
    } else if (w == sto.work_sum)
        sto.changed_at = 0;
    n = set_write();
    s = cn_crc(cn_io, n);
    if (s != sto.set_sum && (force || !pl.playing)) {
        if (plat_store_save(OBJ_SETTINGS, cn_io, n) == 0) {
            sto.set_sum = s;
            sto.saves++;
        } else
            sto.fails++;
    }
}

static void store_boot(void)             /* power-on, and after a restore: everything from the flash */
{
    uint32_t pt;
    sto.scene = sto.pending = -1;
    sto.work_sum = sto.set_sum = 0;
    sto.changed_at = 0;
    snd_mf = 0.0f;
    cfg = CFG_DEF;
    nout_on = 0;
    sto.morph = 0;
    sto.sc_sel = 0;
    name_set(sto.cur, PL_START, SC_NAME);
    for (pt = 0; pt < NPT; pt++)
        sto.pr_cur[pt][0] = 0;
    set_load();
    sc_names();
    for (pt = 0; pt < NPT; pt++)
        pr_names(pt);
    if (work_load() == 0)
        sc_loaded();
}

/* ------------------------------------------- backup and restore over USB --- */
int app_backup_playing(void) { return pl.playing; }
void app_backup_flush(void) { store_tick(plat_ms(), 1); }
void app_backup_hold(int on) { sto.hold = (uint8_t)(on != 0); }
void app_backup_restored(void)
{
    snd_defaults();
    pl_init();
    store_boot();
    snd_push(pl_bpm());
}
