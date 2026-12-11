/* SPDX-License-Identifier: MIT
 * Copyright (C) 2026 Kolbjørn Lyslo */
/* Conducting FM-1's DRUMS (step 6): eight synthesised voices in Conducting-Performer's lane order, BD SNR CLP CHH OHH P1
 * (a rim) P2 (a tom) CYM. No samples: each voice an oscillator or noise, an envelope or two, a filter. A fifth group in
 * the mix (frasil.c): MASTER FILTER and LOFI TAPE on them as their TRACKS say, a share into the STEREO DELAY (send);
 * then MASTER EQ, MASTERING, the limit. The app hits them (drums_hit, any context: a short queue the render reads) and sets their sound in
 * drums_p (read each call). */
#pragma once
#include <stdint.h>

#define DR_VOICES 8

typedef struct {
    float tune[DR_VOICES];               /* -1 .. 1: +-12 semitones */
    float decay[DR_VOICES];              /* 0 .. 1: each voice's own range, short .. long */
    float level[DR_VOICES];              /* 0 .. 1 */
    float snap[DR_VOICES];               /* 0 .. 1: the attack's click, the snare's wires, the hats' noise */
    float accent;                        /* 0 .. 1: how much quieter a step without an accent is (1: half) */
    float bus;                           /* 0 .. 1: the drums' level (MIXER) */
    float tone;                          /* 0 .. 1: their low-pass, 800 Hz .. open (1) */
    float drive;                         /* 0 .. 1: DRUM BUS's DRIVE, a soft clip on the whole kit (0: none) */
    float pan;                           /* -1 .. 1: their balance, the far side down a quarter sine (as MIXER's) */
    float send;                          /* 0 .. 1: their share into the STEREO DELAY (frasil.c reads it) */
} drums_params_t;

extern drums_params_t drums_p;

void drums_hit(int voice, int accent);   /* a hit (OHH cut by CHH, as a hi-hat's pedal) */
void drums_stop(void);                   /* every voice let go at once (the queue too) */
void drums_render(float *l, float *r, uint32_t n);   /* added into l, r (TONE, DRIVE, PAN on them) */
uint32_t drums_hits(void);               /* hits rendered since power-on (the tests) */
int drums_active(void);                  /* voices sounding now */
