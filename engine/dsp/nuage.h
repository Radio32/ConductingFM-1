/* SPDX-License-Identifier: MPL-2.0
 * Copyright (C) 2026 Styves Goupil
 * Copyright (C) 2026 Kolbjørn Lyslo */
/* NUAGE, in CONDUCTOR: the STEREO DELAY that took the CLOUD reverb's place (the reverb, 160 KB of the pool, gave it up
 * for the drums and a second engine). The same entry points and the same send and return in frasil.c; behind them two
 * 16-bit lines at half the rate (the repeats a little darker each time round, twice the time in the memory), from a
 * mono echo to a full ping-pong (WIDTH), its time on the beat (the app's, time_s), 0.8 s at most. */
#pragma once
#include <stdint.h>
#include "brlive.h"

#define NUAGE_TIME_MAX 0.8f              /* seconds a repeat at most (longer: halved, still on the beat: core.c) */

typedef struct {
    float time_s;      /* the repeat's time, seconds (the app's: TIME on the beat) */
    float size;        /* (CLOUD's SIZE: TIME's index now, read by the app) */
    float decay;       /* 0..1: FEEDBACK, 0 .. 0.92 */
    float damp;        /* 0..1: TONE, the repeats' low-pass, 1.2 .. 10 kHz */
    float diffusion;   /* (unused) */
    float mod;         /* 0..1: WOW, the time's sway, 0 .. 2.5 ms */
    float shimmer;     /* (unused) */
    float shimmer_tone; /* (unused) */
    float interval;    /* (unused) */
    float predelay;    /* (unused) */
    float lowcut;      /* 0..1: 20 .. 500 Hz, on the way in */
    float width;       /* 0..1: a mono echo .. ping-pong */
    int freeze;        /* 1: the repeats hold, nothing comes in */
} nuage_params_t;

void nuage_init(void);
void nuage_hush(void);                   /* the repeats gone at once, the settings kept (frasil_silence) */
void nuage_lv(br_live *c);               /* Perform LIVE's state (frasil_lv): the sway's phase */
void nuage_clear(void);                  /* the lines emptied, the settings kept (the render's: CUT) */
void nuage_set(const nuage_params_t *p); /* the targets; it glides to them (main loop or between blocks) */
/* the wet signal of n frames of stereo input (n a multiple of 16) */
void nuage_process(const float *in_l, const float *in_r, float *out_l, float *out_r, uint32_t n);
