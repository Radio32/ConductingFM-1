/* SPDX-License-Identifier: MIT
 * Copyright 2017-2018 Simon Kallweit, Copyright 2026 Kolbjørn Lyslo
 * C port of Conducting-Performer's model/Harmony (commit 6ff61cb): chord lists per mode (diatonic, borrowed,
 * secondary dominants), the 27 chord types with their chord scales, COLOUR and VOICING. No platform code. */
#pragma once
#include <stdint.h>

#define HM_MODES 9          /* ION DOR PHR LYD MIX AEO LOC HMIN MMIN: the keys a song can be in */
#define HM_CHORD_SCALES 11  /* + PDOM, ALT: the scales only chords use */
#define HM_MAX_CHORDS 16
#define HM_MAX_TONES 5
#define HM_MIN_VOICING (-3)
#define HM_MAX_VOICING 3

typedef enum {
    HM_MAJ, HM_MIN, HM_DIM, HM_AUG, HM_SUS2, HM_SUS4,
    HM_SIX, HM_MIN6, HM_SIX9,
    HM_MAJ7, HM_DOM7, HM_MIN7, HM_HDIM7, HM_DIM7, HM_MINMAJ7, HM_DOM7SUS4, HM_MAJ7S11, HM_DOM7B9, HM_DOM7S9,
    HM_ADD9, HM_MINADD9, HM_DOM9, HM_MAJ9, HM_MIN9, HM_DOM9SUS4, HM_MIN11, HM_DOM13,
    HM_TYPES
} hm_type_t;

typedef enum { HM_EXT_TRIAD, HM_EXT_SEVENTH, HM_EXT_SUS2, HM_EXT_SUS4, HM_EXT_ADD9, HM_EXTS } hm_ext_t;

typedef struct {
    uint8_t offset;         /* chord root, semitones above the key */
    uint8_t third, fifth, seventh;
    uint8_t secondary;      /* V/x */
    char roman[8];          /* ASCII: "b" for flat, "o" diminished, "+" augmented */
} hm_chord_t;

typedef struct {
    hm_chord_t chords[HM_MAX_CHORDS];
    uint8_t count;
} hm_list_t;

typedef struct {
    uint8_t root;                       /* pitch class of the chord root */
    uint8_t intervals[HM_MAX_TONES];    /* semitones above the root */
    uint8_t count;
    uint8_t inversion;                  /* the chord tone in the bass (0 = root) */
    int8_t octave;                      /* the bass's octave relative to the root (-1: below it) */
} hm_voicing_t;

const uint8_t *hm_mode_intervals(int mode);         /* 7 semitones */
const char *hm_mode_name(int mode);
const hm_list_t *hm_chord_list(int mode);
const hm_chord_t *hm_chord(int mode, int index);
const char *hm_type_name(hm_type_t t);              /* "", "m", "maj7" ... (ASCII) */
int hm_type_tones(hm_type_t t, uint8_t *intervals); /* count */
int hm_type_scale(hm_type_t t);                     /* chord scale (mode index) */
hm_type_t hm_chord_type(int mode, int index, hm_ext_t ext);
hm_type_t hm_colourise(hm_type_t t, int colour, int semitones_above_home, int home_minor);
hm_voicing_t hm_voicing(int root, hm_type_t t, int voicing);
int hm_bass_offset(const hm_voicing_t *v);          /* the bass in semitones above the chord root (negative: below) */
int hm_parse_symbol(const char *s, int *root, hm_type_t *type, int *bass);   /* "Am7/G": 0, or -1; bass -1 none */
int hm_detect(uint16_t pcs, int bass, int *root, hm_type_t *type);   /* the chord of these pitch classes (bit i: i
                                            * semitones above C), bass the lowest's: 0, or -1 none (fewer than two) */
void hm_chord_text(int root, hm_type_t t, char *out);                          /* "Bbmaj7" (out: 12 bytes) */
