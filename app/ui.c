/* SPDX-License-Identifier: MIT
 * Copyright 2026 Kolbjørn Lyslo */
/* Conducting FM-1's screen, in the colours of moodboard 01 (ink, the water's blues, the rocks, the beak's bright accents).
 * Three bands, each drawn when it changes:
 *   the header (0 .. 29)   a band in the track's colour (every track's pages: deep blue): the page's name and its
 *                          place among its button's pages, the track; a message a moment
 *   the view               what the page edits: the playlist, the library, the steps, the drums' grid, the envelope,
 *                          the LFO, the meters (view_h: its height). A page of knobs alone has none
 *   the knobs              K1 .. K4, each its name, its value and where it sits in its range, in its kind's colour
 *                          (pitch yellow, force red, time green, space blue); big on a page of knobs alone
 * Part of the unity build (app.c), after pages.c. */

#include "cn_logo.h"                     /* LOGO_W x LOGO_H, 4-bit, two to a byte (tools/gen_logo_plain.py) */
#include "cn_saver.h"                    /* SAVER_W x SAVER_H, the same smaller */

/* the palette */
#define U_BG RGB(30, 43, 51)             /* ink: the ground */
#define U_PANEL RGB(39, 59, 71)          /* a knob's cell, an empty slot */
#define U_LINE RGB(62, 85, 98)           /* rules, a gauge's empty part */
#define U_DIM RGB(96, 120, 134)          /* nothing there: an empty step, an empty slot */
#define U_MUTE RGB(169, 198, 208)        /* labels */
#define U_INK RGB(232, 234, 238)         /* values, what is touched */
#define U_HI RGB(78, 157, 197)           /* lagoon: curves, what plays */
#define U_DEEP RGB(56, 102, 128)         /* every track's pages' header */
#define U_YEL RGB(242, 197, 49)          /* pitch; the slot playing */
#define U_RED RGB(199, 59, 34)           /* force; a drum's hit */
#define U_GREEN RGB(111, 160, 67)        /* time */
#define U_TERRA RGB(187, 129, 107)
static const uint16_t TRACK_RGB[NTR] = {RGB(145, 183, 196), RGB(155, 143, 162), RGB(187, 129, 107), RGB(190, 169, 174),
                                        RGB(205, 209, 218)};   /* DRONE far water, SYNTH lilac, BASS terracotta,
                                                                  * MELODY rose, DRUMS mist */
enum { KIND_PITCH, KIND_FORCE, KIND_TIME, KIND_SPACE };
static const uint16_t KIND_RGB[4] = {U_YEL, U_RED, U_GREEN, U_HI};

static int has_word(const char *s, const char *w)   /* w somewhere in s */
{
    uint32_t i, j;
    for (i = 0; s[i]; i++) {
        for (j = 0; w[j] && s[i + j] == w[j]; j++)
            ;
        if (!w[j])
            return 1;
    }
    return 0;
}

static uint32_t ctl_kind(uint32_t k)     /* a knob's kind, from its name */
{
    static const char *const PITCH[] = {"TUNE", "ROOT", "TYPE", "CHORD", "KEY", "OCTAVE", "RATIO", "INTERVAL",
                                        "NOTE", "VOIC", "PITCH", "TRANS", "DEGREE", "SCALE", "STRETCH", 0};
    static const char *const SPACE[] = {"CUTOFF", "FILTER", "TONE", "BRIGHT", "TIMBRE", "SIZE", "DIFF", "SEND",
                                        "PAN", "WIDTH", "SPREAD", "LOW", "MID", "HIGH", "RESO", "AIR", "FORMANT",
                                        "COLOR", "REVERB", "RETURN", "SHIMMER", "FREEZE", "TILT", "WARMTH", "MEDIA",
                                        "EQ", 0};
    static const char *const TIME[] = {"ATTACK", "DECAY", "RELEASE", "RATE", "TIME", "STEP", "SWING", "CLOCK",
                                       "DELAY", "TEMPO", "LEN", "GATE", "MORPH", "SPEED", "WOBBLE", "IDLE", "SAVER",
                                       "EVOLVE", "MOTION", "TIDE", "FEEL", "ROTATE", "OFFSET", "SLOT", "BEAT",
                                       "CHANCE", "PLAYS", "MOD", 0};
    static const char *const *const ALL[3] = {PITCH, SPACE, TIME};
    static const uint8_t KIND[3] = {KIND_PITCH, KIND_SPACE, KIND_TIME};
    const char *n = ctl_name(k);
    uint32_t i, j;
    for (i = 0; i < 3u; i++)
        for (j = 0; ALL[i][j]; j++)
            if (has_word(n, ALL[i][j]))
                return KIND[i];
    return KIND_FORCE;
}

static struct {
    char msg[2][28];                     /* a short message over the header */
    uint32_t msg_until;
    uint8_t head, view, cells;           /* to draw again */
    uint32_t view_at;                    /* the view last drawn (an animated one: 25 times a second) */
    uint32_t turned_at[4];               /* each knob turned last: its cell lit a moment */
    int8_t slot_drawn, dpos_drawn, pos_drawn;
    int8_t batt_drawn;
    uint8_t saver;                       /* the screensaver on */
    uint8_t help, help_drawn;            /* OCT+ held: the page's help card (over the view and the knobs) */
    int16_t sx, sy;                      /* its logo's place */
    int8_t sdx, sdy;
    uint32_t s_at;
} scr = {.slot_drawn = -2, .dpos_drawn = -2, .pos_drawn = -2};

void app_say(const char *a, const char *b)
{
    uint32_t i;
    for (i = 0; i + 1u < sizeof scr.msg[0] && a && a[i]; i++)
        scr.msg[0][i] = a[i];
    scr.msg[0][i] = 0;
    for (i = 0; i + 1u < sizeof scr.msg[1] && b && b[i]; i++)
        scr.msg[1][i] = b[i];
    scr.msg[1][i] = 0;
    scr.msg_until = plat_ms() + 1300u;
    scr.head = 1;
}

static void page_shown(void) { scr.head = scr.view = scr.cells = 1; }   /* a new page: all of it drawn again */

/* ------------------------------------------------------------- drawing --- */
/* text in a font with capitals alone (M, L), its lower-case letters in the smaller one beside (S, B), on its line */
static int32_t text_mixed(int32_t x, int32_t y, const felucca_font_t *big, const felucca_font_t *small, const char *s,
                          uint16_t c)
{
    char run[32];
    int32_t dy = (int32_t)big->h - (int32_t)small->h - (big == &FONT_L ? 6 : 4);
    while (*s) {
        int lower = *s >= 'a' && *s <= 'z';
        uint32_t n = 0;
        while (*s && (*s >= 'a' && *s <= 'z') == lower && n + 1u < sizeof run)
            run[n++] = *s++;
        run[n] = 0;
        x = cv_text(x, lower ? y + dy : y, lower ? small : big, run, c);
    }
    return x;
}
static int32_t mixed_w(const felucca_font_t *big, const felucca_font_t *small, const char *s)
{
    char run[32];
    int32_t w = 0;
    while (*s) {
        int lower = *s >= 'a' && *s <= 'z';
        uint32_t n = 0;
        while (*s && (*s >= 'a' && *s <= 'z') == lower && n + 1u < sizeof run)
            run[n++] = *s++;
        run[n] = 0;
        w += text_w(lower ? small : big, run);
    }
    return w;
}

static void chord_of(const cn_slot_t *s, char *t)   /* a slot's chord as it plays (TRANSPOSE on it) */
{
    hm_chord_text((s->root + proj.transpose % 12 + 12) % 12, (hm_type_t)s->type, t);
}

static uint16_t shade(uint16_t c, uint32_t i)   /* c, i fifteenths of it (RGB 565) */
{
    uint32_t r = (c >> 11 & 31u) * i / 15u, g = (c >> 5 & 63u) * i / 15u, b = (c & 31u) * i / 15u;
    return (uint16_t)(r << 11 | g << 5 | b);
}

static void logo_draw(const uint8_t *px, uint32_t w, uint32_t h, int32_t ox, int32_t oy, uint16_t c)
{
    uint32_t x, y;
    for (y = 0; y < h; y++)
        for (x = 0; x < w; x++) {
            uint8_t b = px[(y * w + x) >> 1];
            uint32_t i = (x & 1u) ? (b & 15u) : (uint32_t)(b >> 4);
            if (i)
                cv_pset(ox + (int32_t)x, oy + (int32_t)y, shade(c, i));
        }
}

/* power-on, before the engine: the logo on black */
void app_splash(void)
{
    lcd_fill(0, 0, 240, 240, C_BLACK);
    cv_begin(240, LOGO_H, C_BLACK);
    logo_draw(LOGO_PX, LOGO_W, LOGO_H, (240 - (int32_t)LOGO_W) / 2, 0, APP_SPLASH_RGB);
    cv_blit(0, (240u - LOGO_H) / 2u);
    cv_begin(240, 20, C_BLACK);
    cv_text((240 - text_w(&FONT_XS, CN_VERSION)) / 2, 0, &FONT_XS, CN_VERSION, C_GRAY);
    cv_blit(0, 214u);
}

/* the screensaver: the screen black, the small logo drifting a pixel a step, turning at the edges */
static void saver_on(void)
{
    scr.saver = 1;
    scr.sx = (int16_t)((240 - (int32_t)SAVER_W) / 2);
    scr.sy = (int16_t)((240 - (int32_t)SAVER_H) / 2);
    scr.sdx = scr.sdy = 1;
    lcd_fill(0, 0, 240, 240, C_BLACK);
}

static void saver_step(uint32_t now)
{
    if (now - scr.s_at < 50u)
        return;
    scr.s_at = now;
    if (scr.sx + scr.sdx < 0 || scr.sx + scr.sdx + (int32_t)SAVER_W > 240)
        scr.sdx = (int8_t)-scr.sdx;
    if (scr.sy + scr.sdy < 0 || scr.sy + scr.sdy + (int32_t)SAVER_H > 240)
        scr.sdy = (int8_t)-scr.sdy;
    scr.sx = (int16_t)(scr.sx + scr.sdx);
    scr.sy = (int16_t)(scr.sy + scr.sdy);
    cv_begin(SAVER_W + 2u, SAVER_H + 2u, C_BLACK);   /* (a pixel round it: the last place cleared) */
    logo_draw(SAVER_PX, SAVER_W, SAVER_H, 1, 1, shade(C_HI, 9));
    cv_blit((uint32_t)(scr.sx - 1 < 0 ? 0 : scr.sx - 1), (uint32_t)(scr.sy - 1 < 0 ? 0 : scr.sy - 1));
}

void app_redraw(void) { scr.head = scr.view = scr.cells = 1; }   /* (the mirror lost a part) */

static void draw_head(void)
{
    uint32_t now = plat_ms();
    int b = plat_battery();
    int every = ed.pg < 0 || PAGES[ed.pg].track == TR_ANY;
    uint16_t band = every ? U_DEEP : TRACK_RGB[ed.track], fg = every ? U_INK : U_BG;
    cv_begin(240, 32, band);              /* (its last four rows the ground: the gap under it) */
    cv_rect(0, 28, 240, 4, U_BG);
    if (b >= 0 && b <= 3) {              /* on the battery: its bars, under the track */
        int i;
        cv_rect(214, 21, 17, 5, fg);
        cv_rect(215, 22, 15, 3, band);
        cv_rect(231, 22, 1, 3, fg);
        for (i = 0; i < b; i++)
            cv_rect(216 + i * 5, 23, 3, 1, fg);
    }
    scr.batt_drawn = (int8_t)b;
    if (now < scr.msg_until) {
        int32_t x = cv_text(8, 5, &FONT_B, scr.msg[0], fg);
        cv_text(x + 8, 5, &FONT_B, scr.msg[1], fg);
    } else {
        const char *name = ed.pg >= 0 ? PAGES[ed.pg].name : BUTTON_NAME[ed.button];
        int n = ed.pg >= 0 ? page_count(ed.button) : 0, at = ed.pg >= 0 ? page_index(ed.pg) : 0, i;
        int32_t tw = text_w(&FONT_B, TRACK_NAME[ed.track]);
        cv_text(8, 2, &FONT_B, name, fg);
        cv_text(232 - tw, 2, &FONT_B, TRACK_NAME[ed.track], fg);
        for (i = 0; n > 1 && i < n; i++)
            cv_rect(8 + i * 9, 21, i == at ? 7 : 4, 4, i == at ? fg : (every ? U_HI : U_DIM));
        if (pl.playing)                  /* (playing: a mark by the track) */
            cv_rect(232 - tw - 10, 7, 5, 7, fg);
    }
    cv_blit(0, 0);
}

static void view_playlist(void)          /* eight slots, the eight the slot edited is among */
{
    const cn_chord_t *c = cn_current();
    int cur = pl.playing && c ? c->slot : -1, i, base = ed.slot / 8 * 8;
    char t[16];
    for (i = 0; i < 8; i++) {
        int n = base + i;
        int32_t x = 2 + (i % 4) * 59, y = (i / 4) * 38;
        const cn_slot_t *s = &proj.slot[n];
        int in_sec = n < proj.section[0].length;
        uint16_t bg = n == cur ? U_YEL : U_PANEL, fg = n == cur ? U_BG : in_sec ? U_INK : U_MUTE;
        cv_rect(x, y, 57, 36, bg);
        if (n == ed.slot) {              /* (the slot edited: framed) */
            cv_rect(x, y, 57, 2, U_INK);
            cv_rect(x, y + 34, 57, 2, U_INK);
            cv_rect(x, y, 2, 36, U_INK);
            cv_rect(x + 55, y, 2, 36, U_INK);
        }
        t[0] = 0;
        cat_int(t, n + 1);
        cv_text(x + 4, y + 1, &FONT_T, t, n == cur ? U_BG : U_MUTE);
        if (!s->len) {
            cv_text(x + 4, y + 12, &FONT_B, "-", U_DIM);
            continue;
        }
        chord_of(s, t);
        if (mixed_w(&FONT_M, &FONT_S, t) <= 51)
            text_mixed(x + 4, y + 10, &FONT_M, &FONT_S, t, fg);
        else
            cv_text(x + 4, y + 16, &FONT_B, t, fg);
    }
}

static void view_library(void)
{
    uint32_t k = lib_k();
    int32_t n = lib_n(k), at = ed.pick[k] % n, d;
    for (d = -1; d <= 1; d++) {
        int32_t i = at + d;
        if (i < 0 || i >= n)
            continue;
        cv_text(10, 22 + d * 19, d ? &FONT_XS : &FONT_B, lib_name(k, i), d ? U_MUTE : U_INK);
    }
    {
        char t[12];
        t[0] = 0;
        cat_int(t, at + 1);
        text_cat(t, "/");
        cat_int(t, n);
        cv_text(232 - text_w(&FONT_XS, t), 22, &FONT_XS, t, U_MUTE);
    }
}

/* a list of n around entry at (its name, gray when empty; lit: the one loaded), the place in it at the right */
static void view_list(int32_t n, int32_t at, int32_t lit, void (*name)(int32_t i, char *t, int *empty))
{
    int32_t d;
    char t[28];
    for (d = -1; d <= 1; d++) {
        int32_t i = at + d;
        int empty = 0;
        uint16_t c;
        if (i < 0 || i >= n)
            continue;
        name(i, t, &empty);
        c = empty ? U_DIM : i == lit ? U_HI : d ? U_MUTE : U_INK;
        cv_text(10, 22 + d * 19, d ? &FONT_XS : &FONT_B, t, c);
    }
    t[0] = 0;
    cat_int(t, at + 1);
    text_cat(t, "/");
    cat_int(t, n);
    cv_text(232 - text_w(&FONT_XS, t), 22, &FONT_XS, t, U_MUTE);
}

static void scene_row(int32_t i, char *t, int *empty)
{
    *empty = !(sto.sc_used >> i & 1u);
    t[0] = 0;
    cat_int(t, i + 1);
    text_cat(t, "  ");
    text_cat(t, *empty ? "-" : sto.sc_name[i]);
}

static void preset_row(int32_t i, char *t, int *empty)
{
    uint32_t pt = pt_of(ed.track);
    int u = pr_user(pt, (uint32_t)i);
    *empty = u >= 0 && !(sto.pr_used[pt] >> u & 1u);
    pr_name(pt, (uint32_t)i, t);
}

static void view_name(void)              /* NAME: what it names, the name, the letter edited underlined */
{
    char t[28];
    int32_t x = 10, i;
    t[0] = 0;
    if (!nm.kind) {
        text_cat(t, "SAVE A SCENE OR A USER PRESET,");
        cv_text(10, 14, &FONT_XS, t, U_MUTE);
        cv_text(10, 30, &FONT_XS, "CHOOSE IT, THEN NAME IT HERE", U_MUTE);
        return;
    }
    if (nm.kind == 1u)
        scene_cat(t, nm.i);
    else {
        text_cat(t, TRACK_NAME[nm.pt == 3u ? TR_DRUMS : nm.pt]);
        text_cat(t, " USER ");
        cat_int(t, nm.i + 1);
    }
    cv_text(10, 2, &FONT_XS, t, U_MUTE);
    for (i = 0; i < (nm.kind == 2u ? PR_NAME : SC_NAME); i++) {
        char c[2] = {nm.t[i] && i < (int32_t)text_len(nm.t) ? nm.t[i] : ' ', 0};
        int32_t w = 13;
        if (c[0] != ' ')
            cv_text(x + (w - text_w(&FONT_B, c)) / 2, 22, &FONT_B, c, i == nm.pos ? U_INK : U_HI);
        cv_rect(x, 46, w - 2, i == nm.pos ? 3 : 1, i == nm.pos ? U_INK : U_LINE);
        x += w;
    }
}

static void view_steps(uint32_t ti)
{
    const cn_track_t *r = &proj.track[ti];
    int pos = pl.playing ? cn_track_pos((int)ti) : -1, i;
    for (i = 0; i < CN_STEPS; i++) {
        int32_t x = 2 + i * 15;
        const cn_step_t *p = &r->step[i];
        int on = i < r->steps;
        if (i == ed.cur[ti])
            cv_rect(x, 58, 13, 3, U_INK);
        if (!on) {
            cv_rect(x, 52, 13, 1, U_LINE);
            continue;
        }
        if (p->gate) {
            int32_t h = 20 + 3 * p->value, w = 13;   /* (0 a third of the way up, a step 3 pixels) */
            h = h < 4 ? 4 : h > 52 ? 52 : h;
            cv_rect(x, 54 - h, w, h, i == pos ? U_INK : sq_off(ti) ? U_DIM : TRACK_RGB[ed.track]);
        } else {
            cv_rect(x + 5, 50, 3, 3, i == pos ? U_INK : U_DIM);
        }
    }
}

static void view_drums(void)
{
    uint32_t v;
    int i, steps = drm.steps ? drm.steps : 16;
    for (v = 0; v < DR_VOICES; v++)
        for (i = 0; i < 16; i++) {
            int32_t x = 2 + i * 15, y = (int32_t)v * 7;
            uint32_t b = 1u << i;
            uint16_t c = U_PANEL;
            if (i >= steps)
                continue;
            if (drm.gate[v] & b)
                c = (drm.acc[v] & b) ? U_YEL : v == ed.dv ? U_RED : U_TERRA;
            else if (v == ed.dv)
                c = U_DIM;
            if (i == pl.dpos && pl.playing)
                c = (drm.gate[v] & b) ? U_INK : U_LINE;
            cv_rect(x, y, 13, 6, c);
        }
    if (ed.pg >= 0 && PAGES[ed.pg].k[1] == K_(C_DSTEP))
        cv_rect(2 + ed.dstep * 15, 57, 13, 3, U_INK);
}

static void view_adsr(void)
{
    float g[4], a, d, s, r;
    int bip, i;
    int32_t x0 = 10, w = 220, y0 = 56, h = 50, xa, xd, xr;
    for (i = 0; i < 4; i++) {
        float x = ctl_gauge(PAGES[ed.pg].k[i], &bip);
        g[i] = x < 0.0f ? 0.0f : x;
    }
    if (PAGES[ed.pg].k[0] == S_DR_ATTACK) {   /* DRONE SHAPE: ATTACK, RELEASE */
        a = g[0];
        d = 0.0f;
        s = 1.0f;
        r = g[1];
    } else if (PAGES[ed.pg].k[0] == S_BS_FAMOUNT) {   /* BASS FILTER: the envelope, AMOUNT its height */
        a = g[1];
        d = g[2];
        s = g[3];
        r = 0.2f;
        h = (int32_t)((float)h * (g[0] < 0.5f ? 0.5f - g[0] : g[0] - 0.5f) * 2.0f);
    } else {
        a = g[0];
        d = g[1];
        s = g[2];
        r = g[3];
    }
    xa = x0 + (int32_t)(a * 60.0f);
    xd = xa + (int32_t)(d * 60.0f);
    xr = x0 + w - (int32_t)(r * 60.0f) - 1;
    {                                    /* the shape filled, as a waterfall: deep water, falling lines */
        int32_t px[5] = {x0, xa, xd, xr, x0 + w - 1}, py[5], x, j;
        py[0] = y0, py[1] = y0 - h, py[2] = py[3] = y0 - (int32_t)(s * (float)h), py[4] = y0;
        for (x = x0; x < x0 + w; x++) {
            int32_t y = y0;
            for (j = 0; j < 4; j++)
                if (x >= px[j] && x <= px[j + 1]) {
                    y = px[j + 1] > px[j] ? py[j] + (py[j + 1] - py[j]) * (x - px[j]) / (px[j + 1] - px[j]) : py[j + 1];
                    break;
                }
            cv_rect(x, y, 1, y0 - y, (x - x0) % 9 == 4 ? U_MUTE : U_DEEP);
        }
    }
    cv_rect(x0, y0, w, 1, U_LINE);
    cv_line(x0, y0, xa, y0 - h, U_HI);
    cv_line(xa, y0 - h, xd, y0 - (int32_t)(s * (float)h), U_HI);
    cv_line(xd, y0 - (int32_t)(s * (float)h), xr, y0 - (int32_t)(s * (float)h), U_HI);
    cv_line(xr, y0 - (int32_t)(s * (float)h), x0 + w - 1, y0, U_HI);
}

static void view_lfo(void)
{
    uint32_t i = (PAGES[ed.pg].k[0] - KC - C_LF0) / LF_N % NLFO, x;
    uint32_t sh = (uint32_t)snd.lfo[i][LF_SHAPE] % LS_N;
    int32_t py = 30, y;
    for (x = 0; x < 220u; x++) {
        float v = lfo_shape(i, sh, (float)x / 220.0f, 0u);
        y = 30 - (int32_t)(v * 24.0f);
        if (x)
            cv_line(10 + (int32_t)x - 1, py, 10 + (int32_t)x, y, lfo_on(i) ? U_HI : U_DIM);
        py = y;
    }
    if (lfo_on(i)) {
        x = (uint32_t)(lfo_st[i].ph * 220.0f);
        cv_rect(10 + (int32_t)x - 2, 30 - (int32_t)(lfo_shape(i, sh, lfo_st[i].ph, 0u) * 24.0f) - 2, 5, 5, U_INK);
    }
}

static void view_meters(void)
{
    static const char *const N[4] = {"DRONE", "BASS", "SYNTH", "DRUMS"};
    float m[4], v;
    int i;
    frasil_meters(m);
    for (i = 0; i < 4; i++) {
        v = i == 3 ? frasil_drums_meter() : m[i == 2 ? 2 : i];
        v = v > 1.0f ? 1.0f : v;
        cv_text(6, i * 15, &FONT_T, N[i], U_MUTE);
        cv_rect(50, i * 15 + 3, 180, 7, U_LINE);
        cv_rect(50, i * 15 + 3, (int32_t)(v * 180.0f), 7, TRACK_RGB[i == 0 ? TR_DRONE : i == 1 ? TR_BASS : i == 2 ? TR_SYNTH : TR_DRUMS]);
    }
}

/* DRONE: its three layers as strata of the river, each as deep as its level (CHOIR, PARTIALS, BREATH from the
 * surface down); a wave over them, the water's lines drifting */
static void view_layers(void)
{
    static const char *const N[3] = {"CHOIR", "PARTIALS", "BREATH"};
    static const uint16_t S_[3] = {S_DR_CHOIR, S_DR_PARTIALS, S_DR_BREATH};
    const uint16_t col[3] = {U_HI, U_DEEP, TRACK_RGB[TR_DRONE]};
    int32_t y = 80, i, x, drift = (int32_t)(plat_ms() / 90u % 24u), top;
    int32_t hh[3];
    for (i = 2; i >= 0; i--) {
        hh[i] = 12 + snd.v[S_[i]] * 10 / 100;
        y -= hh[i];
    }
    top = y;
    for (x = 0; x < 240; x++) {          /* the wave over the water */
        int32_t w = (x + drift) % 48, d = w < 24 ? w : 48 - w;
        cv_rect(x, top - 3 - d / 6, 1, 3 + d / 6, U_HI);
    }
    for (i = 0; i < 3; i++) {
        cv_rect(0, y, 240, hh[i], col[i]);
        cv_rect(0, y, 240, 1, U_BG);
        for (x = (i * 17 + drift) % 24; x < 240; x += 24)   /* falling lines */
            cv_rect(x, y + 2, 1, hh[i] - 3 > 0 ? hh[i] - 3 : 0, U_INK);
        if (hh[i] >= 12) {
            char t[16];
            t[0] = 0;
            text_cat(t, N[i]);
            text_cat(t, " ");
            cat_int(t, snd.v[S_[i]]);
            cv_rect(4, y + (hh[i] - 12) / 2, text_w(&FONT_T, t) + 6, 12, col[i]);
            cv_text(7, y + (hh[i] - 12) / 2, &FONT_T, t, i == 1 ? U_INK : U_BG);
        }
        y += hh[i];
    }
}

static void view_about(void)             /* GLOBAL: the firmware and its version */
{
    int32_t x = cv_text(10, 8, &FONT_B, APP_NAME, U_INK);
    cv_text(x + 8, 8, &FONT_B, CN_VERSION, U_HI);
}

static int32_t view_h(void)              /* the view's height (0: a page of knobs alone) */
{
    uint32_t v = ed.pg >= 0 ? PAGES[ed.pg].view : V_NONE;
    if (ed.pg >= 0 && v == V_NONE)
        return 0;
    return v == V_PLAYLIST ? 74 : v == V_LAYERS ? 80 : 62;
}

static int view_moves(void)              /* the view changes as the piece plays */
{
    uint32_t v = ed.pg >= 0 ? PAGES[ed.pg].view : V_NONE;
    return v == V_METERS || v == V_LFO || v == V_LAYERS;
}

static void draw_view(void)
{
    if (!view_h()) {
        scr.view_at = plat_ms();
        return;
    }
    cv_begin(240, (uint32_t)view_h() + 2u, U_BG);   /* (and the gap under it) */
    if (ed.pg < 0) {
        char t[40];
        t[0] = 0;
        text_cat(t, "NOT AVAILABLE FOR ");
        text_cat(t, TRACK_NAME[ed.track]);
        cv_text((240 - text_w(&FONT_XS, t)) / 2, 22, &FONT_XS, t, U_MUTE);
    } else {
        switch (PAGES[ed.pg].view) {
        case V_PLAYLIST: view_playlist(); break;
        case V_LIBRARY: view_library(); break;
        case V_STEPS: view_steps(ed.track == TR_MELODY ? CN_T_MELODY : ed.track == TR_SYNTH ? CN_T_ARP : CN_T_BASS); break;
        case V_DRUMS: view_drums(); break;
        case V_ADSR: view_adsr(); break;
        case V_LFO: view_lfo(); break;
        case V_METERS: view_meters(); break;
        case V_SCENES: view_list(NSCENES, sto.sc_sel, sto.scene, scene_row); break;
        case V_PRESETS: view_list((int32_t)pr_n(pt_of(ed.track)), sto.pr_sel[pt_of(ed.track)], -1, preset_row); break;
        case V_NAME: view_name(); break;
        case V_ABOUT: view_about(); break;
        case V_LAYERS: view_layers(); break;
        default: break;
        }
    }
    cv_blit(0, 32);
    scr.view_at = plat_ms();
}

static void disc(int32_t cx, int32_t cy, int32_t r, uint16_t c)   /* a filled circle */
{
    int32_t x, y;
    for (y = -r; y <= r; y++)
        for (x = -r; x <= r; x++)
            if (x * x + y * y <= r * r + r)
                cv_pset(cx + x, cy + y, c);
}

/* knob i's cell, w x h at (x, y) on screen: a panel, its number on a disc of its kind's colour, its name, its value,
 * its gauge */
static void draw_cell(uint32_t i, uint16_t k, uint32_t now, int32_t x, int32_t y, int32_t w, int32_t h)
{
    char t[32];
    int lit = scr.turned_at[i] && now - scr.turned_at[i] < 600u, bip, big = h >= 90;
    float g;
    char n[2] = {(char)('1' + i), 0};
    uint16_t kc;
    cv_begin((uint32_t)w, (uint32_t)h, U_BG);
    if (k == KN) {
        cv_blit((uint32_t)x, (uint32_t)y);
        return;
    }
    kc = KIND_RGB[ctl_kind(k)];
    cv_rect(2, 2, w - 4, h - 4, lit ? U_INK : U_PANEL);   /* (turned: a light frame) */
    cv_rect(4, 4, w - 8, h - 8, U_PANEL);
    cv_pset(2, 2, U_BG), cv_pset(w - 3, 2, U_BG), cv_pset(2, h - 3, U_BG), cv_pset(w - 3, h - 3, U_BG);
    disc(13, 13, 7, kc);
    cv_text(11, 6, &FONT_T, n, U_BG);
    cv_text(25, 5, &FONT_XS, ctl_name(k), lit ? U_INK : U_MUTE);
    ctl_text(k, t);
    if (big && mixed_w(&FONT_L, &FONT_B, t) <= w - 16)
        text_mixed(8, 34, &FONT_L, &FONT_B, t, U_INK);
    else if (mixed_w(&FONT_M, &FONT_S, t) <= w - 14)
        text_mixed(8, big ? 38 : 24, &FONT_M, &FONT_S, t, U_INK);
    else if (text_w(&FONT_B, t) <= w - 14)
        cv_text(8, big ? 42 : 28, &FONT_B, t, U_INK);
    else
        cv_text(8, big ? 44 : 30, &FONT_T, t, U_INK);
    g = ctl_gauge(k, &bip);
    if (g >= 0.0f) {
        int32_t gw = w - 16, at = (int32_t)(g * (float)gw), gy = h - (big ? 16 : 12), gh = big ? 6 : 4;
        cv_rect(8, gy, gw, gh, U_LINE);
        if (bip)
            cv_rect(at < gw / 2 ? 8 + at : 8 + gw / 2, gy, at < gw / 2 ? gw / 2 - at : at - gw / 2 + 1, gh, kc);
        else
            cv_rect(8, gy, at + 1, gh, kc);
    }
    cv_blit((uint32_t)x, (uint32_t)y);
}

static void draw_cells(void)             /* under the view (none: the knobs fill the screen) */
{
    uint32_t i, now = plat_ms();
    int32_t vh = view_h(), y0 = vh ? 32 + vh + 2 : 32, h = (240 - y0) / 2;
    for (i = 0; i < 4u; i++)
        draw_cell(i, page_knob(ed.pg, i), now, (int32_t)(i % 2u) * 120, y0 + (int32_t)(i / 2u) * h, 120, h);
}

/* the help card (help.c): the page's lines, wrapped, under the header; drawn in two bands, each the whole card moved
 * up (the canvas clips) */
static void help_card(int32_t dy)
{
    const char *s = ed.pg >= 0 ? HELP[ed.pg]
                               : "Nothing on this button for this track. Turn SELECT for another track, or press "
                                 "another button.";
    int32_t x = 10, y = 12 - dy, sp = text_w(&FONT_S, " ");
    char w[40];
    cv_text(10, 4 - dy, &FONT_XS, "HELP", U_YEL);
    y += 10;
    while (*s) {
        uint32_t n = 0;
        int32_t ww;
        while (*s == ' ')
            s++;
        while (*s && *s != ' ' && n + 1u < sizeof w)
            w[n++] = *s++;
        w[n] = 0;
        if (!n)
            break;
        ww = text_w(&FONT_S, w);
        if (x > 10 && x + ww > 230) {
            x = 10;
            y += 19;
        }
        cv_text(x, y, &FONT_S, w, U_INK);
        x += ww + sp;
    }
    cv_text(10, 190 - dy, &FONT_T, "LET GO OF OCT+ TO RETURN", U_MUTE);
}

static void draw_help(void)
{
    int32_t band;
    for (band = 0; band < 208; band += 104) {
        cv_begin(240, 104, U_PANEL);
        help_card(band);
        cv_blit(0, (uint32_t)(32 + band));
    }
}

/* the frame's drawing: each band that changed */
static void ui_draw(void)
{
    const cn_chord_t *c = cn_current();
    uint32_t now = plat_ms(), i;
    int8_t slot = (int8_t)(pl.playing && c ? c->slot : -1);
    int8_t pos = (int8_t)(pl.playing ? cn_track_pos(ed.track == TR_MELODY ? CN_T_MELODY : CN_T_BASS) : -1);
    if (plat_battery() != scr.batt_drawn)
        scr.head = 1;
    if (scr.msg_until && now >= scr.msg_until) {
        scr.msg_until = 0;
        scr.head = 1;
    }
    if (slot != scr.slot_drawn || pl.dpos != scr.dpos_drawn || pos != scr.pos_drawn) {
        scr.slot_drawn = slot;
        scr.dpos_drawn = pl.dpos;
        scr.pos_drawn = pos;
        scr.view = 1;
    }
    for (i = 0; i < 4u; i++)             /* a knob's light goes out */
        if (scr.turned_at[i] && now - scr.turned_at[i] >= 600u) {
            scr.turned_at[i] = 0;
            scr.cells = 1;
        }
    if (view_moves() && now - scr.view_at >= 40u)
        scr.view = 1;
    if (scr.head) {
        scr.head = 0;
        draw_head();
    }
    if (scr.help) {                      /* (the help card: the rest drawn again after it) */
        if (!scr.help_drawn)
            draw_help();
        scr.help_drawn = 1;
        return;
    }
    scr.help_drawn = 0;
    if (scr.view) {
        scr.view = 0;
        draw_view();
    }
    if (scr.cells) {
        scr.cells = 0;
        draw_cells();
    }
}
