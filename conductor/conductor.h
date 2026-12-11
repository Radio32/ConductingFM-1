/* SPDX-License-Identifier: MIT
 * Copyright 2026 Kolbjørn Lyslo
 * The Conducting FM-1's brain, no platform code. Conducting-Performer's model, cut to the FM-1:
 *   - a playlist of 16 chord SLOTS (root, type, voicing, LENGTH in 1/16 steps: 1/16 .. 16 bars, 0 = off);
 *   - 4 SECTIONS (A..D), each a run of slots, cued live at the end of the section playing;
 *   - a SONG: up to 16 entries (section, repeats; 0 repeats = hold until another is cued);
 *   - three follower tracks: T1 SYNTH (the chord's tones arpeggiated, or its own pattern: t1_seq), T2 BASS and
 *     T3 MELODY (16-step patterns read through a FOLLOW mode), with DENSITY and MAGNET.
 * The PAD (the conductor's own voice) gets every chord as notes, to voice and glide as it likes.
 * Time comes in milliseconds (cn_tick_ms); everything else comes out through the callbacks. */
#pragma once
#include <stdint.h>

#include "cn_harmony.h"

#define CN_SLOTS 16
#define CN_SECTIONS 4
#define CN_SONG 16
#define CN_STEPS 16
#define CN_MAX_LEN 256          /* 1/16 steps: 16 bars */
#define CN_TRACKS 3
#define CN_PPQN 24              /* the clock the tracks run on (cn_tick_clock): MIDI's, 24 a quarter note */
#define CN_CPS 6                /* clocks a 1/16, the conductor's step */
#define CN_CLOCKS 7             /* a track's CLOCK: 1/32 1/16 1/8 1/4 1/2 1 BAR 2 BARS */
#define CN_GATE_LEGATO 101      /* a track's GATE past 100: each note held until the next */

enum { CN_T_ARP, CN_T_BASS, CN_T_MELODY };

typedef enum {
    CN_FOLLOW_OFF,          /* the step's value is semitones above C (no harmony) */
    CN_FOLLOW_KEY,          /* degrees of the chord's scale, from the chord root */
    CN_FOLLOW_HOME,         /* degrees of the home key */
    CN_FOLLOW_CHORDTONES,   /* KEY, then moved to the nearest chord tone (the lower on a tie) */
    CN_FOLLOW_CHORD,        /* chord tones: 0 root, 1 third, 2 fifth ... on into the next octave */
    CN_FOLLOWS
} cn_follow_t;

typedef struct {
    uint8_t root;           /* pitch class */
    uint8_t type;           /* hm_type_t */
    int8_t voicing;         /* -3 .. 3 */
    uint16_t len;           /* 1/16 steps; 0 = off */
} cn_slot_t;

typedef struct {
    int8_t start;           /* first slot; -1 = AUTO (where the section before ends) */
    uint8_t length;         /* slots, 1 .. 16 */
} cn_section_t;

typedef struct {
    uint8_t section;        /* 0 .. 3 */
    uint8_t repeats;        /* 1 .. 16; 0 = HOLD (until another section is cued) */
} cn_entry_t;

typedef struct {
    uint8_t gate;
    int8_t value;           /* read through the track's FOLLOW */
    uint8_t len;            /* 1/16 steps, 1 .. 16 */
    uint8_t vel;            /* 1 .. 127 */
} cn_step_t;

typedef struct {
    uint8_t follow;         /* cn_follow_t */
    int8_t octave;          /* MIDI octave of value 0 (4 = C4 region) */
    int8_t density;         /* -100 .. 100: thin the lightest notes / fill */
    uint8_t magnet;         /* 0 .. 100: weight order vs chance */
    uint8_t steps;          /* pattern length 1 .. 16 */
    uint8_t mute;
    /* CLOCK AND FEEL (Conducting-Performer's per track; step 3): a step's value, straight, triplet or dotted, the
     * second of each pair of steps late by SWING, each note GATE of its length */
    uint8_t clock;          /* 0 .. CN_CLOCKS - 1: 1/32 1/16 1/8 1/4 1/2 1 BAR 2 BARS */
    uint8_t feel;           /* 0 straight, 1 triplet, 2 dotted (one that falls between clocks: straight) */
    uint8_t swing;          /* 50 .. 75 % */
    uint8_t gate;           /* 1 .. 100 % of the note's length, CN_GATE_LEGATO */
    uint8_t spread;         /* 0 .. 8: the notes away from the chord's centre, a ladder's steps times 1 + SPREAD */
    cn_step_t step[CN_STEPS];
} cn_track_t;

/* T1's arpeggiator: Conducting-Performer's (ArpeggiatorEngine, after PER|FORMER's), over the chord's tones */
enum { CN_ARP_PLAYORDER, CN_ARP_UP, CN_ARP_DOWN, CN_ARP_UPDOWN, CN_ARP_DOWNUP, CN_ARP_UPANDDOWN, CN_ARP_DOWNANDUP,
       CN_ARP_CONVERGE, CN_ARP_DIVERGE, CN_ARP_RANDOM, CN_ARP_MODES };
#define CN_ARP_PATTERNS 16      /* PATTERN 1 .. 16 (0: every step) */
typedef struct {
    uint8_t mode;           /* CN_ARP_* */
    int8_t octaves;         /* -10 .. 10: 0 none, 1 .. 5 up so many, 6 .. 10 up and back down 1 .. 5; negative: down */
    uint8_t pattern;        /* 0 every step, 1 .. 16 a rhythm */
    uint8_t steps;          /* 0, 2 .. 16: the arpeggio starts over after so many steps */
    uint8_t chance;         /* 0 .. 100 % each note */
} cn_arp_t;

typedef struct {
    uint8_t key;            /* home key, pitch class */
    uint8_t mode;           /* home mode 0 .. 8 (ION DOR PHR LYD MIX AEO LOC HMIN MMIN) */
    float bpm;
    cn_slot_t slot[CN_SLOTS];
    cn_section_t section[CN_SECTIONS];
    cn_entry_t song[CN_SONG];
    uint8_t song_len;       /* 0: no song, the sections are cued by hand (A at the start) */
    int8_t arp_octave;      /* octave the arp's chord tones start in */
    uint8_t plays;          /* with no song: times through the section before the conductor stops; 0 = endless */
    cn_arp_t arp;
    cn_track_t track[CN_TRACKS];
    /* HARMONY II (Conducting-Performer's ConductorTrack; step 4): every chord as it is played */
    int8_t transpose;       /* -24 .. 24 semitones, every chord and the home key (the followers with them) */
    int8_t colour;          /* -1 TRIADS, 0 AS WRITTEN, 1 SEVENTHS, 2 NINTHS (hm_colourise, the first slot home) */
    uint8_t degree;         /* 0 AUTO (each chord's own scale), 1 .. 7: heard as that degree, its mode's scale */
    uint8_t jump;           /* 0 .. 100 %: the chance the next chord is another of the section's instead */
    uint8_t t1_seq;         /* 1: T1 plays its own 16-step pattern (as T2, T3 do), the arpeggiator off */
} cn_project_t;

/* the chord as it plays, handed to the pad and the arp */
typedef struct {
    int slot;
    uint8_t root;           /* pitch class */
    uint8_t type;
    int8_t voicing;
    int8_t notes[HM_MAX_TONES];   /* voiced around C4, low to high, bass first */
    uint8_t n;
    int8_t bass;            /* the bass note (C3 octave) */
    uint8_t scale_mode;     /* chord scale */
} cn_chord_t;

typedef struct {
    void (*chord)(void *user, const cn_chord_t *c);                     /* a new chord, on its first 1/16 */
    void (*note)(void *user, int track, int note, int vel, int on);     /* T2, T3 (and T1 if no arp of its own) */
    void (*section)(void *user, int section);                           /* a section begins */
    void *user;
} cn_out_t;

void cn_project_default(cn_project_t *p);
int cn_load_progression(cn_project_t *p, const char *line, int bars_per_chord);   /* "Am | F | C | G" (PROGS.LIB's) */
void cn_init(const cn_project_t *p, const cn_out_t *out, uint32_t seed);
void cn_start(uint32_t now_ms);            /* then cn_tick_ms or cn_tick_to: step 0 runs at once */
void cn_stop(void);
void cn_tick_ms(uint32_t now_ms);          /* call at least every millisecond (its own clock: bpm) */
void cn_tick_clock(int32_t clk);           /* or: run every clock (CN_PPQN) up to this one, from cn_start's 0 */
int cn_track_div(const cn_track_t *t);     /* a track's step, clocks */
uint16_t cn_arp_mask(int pattern);          /* a PATTERN's 16 steps, bit i step i (0: every step) */
void cn_tick_to(int32_t step16);           /* or: run every 1/16 up to this one, from a clock of the caller's (a
                                            * grid of MIDI clocks: 6 a 1/16) */
void cn_refresh(int slot);                 /* the slot edited: its chord again, if it is the one playing */
void cn_cue(int section);                  /* at the end of the section playing */
double cn_beat(uint32_t now_ms);           /* beats since cn_start (for the engine's host tempo) */
int cn_playing(void);
int cn_track_pos(int ti);                  /* the step a track played last, -1 stopped (the SEQ pages' playhead) */
int cn_track_near(int ti, int *frac);      /* the step nearest now (REC into a pattern), -1 stopped */
void cn_arp_target(int note);              /* REC on ARP: the arpeggio moved in the key so its lowest note is this one's
                                            * (scale steps; round in past OCTAVES' range); -1 as written */
int cn_arp_shift(void);                    /* that move, scale steps */
int cn_ended(void);                        /* 1: it stopped itself (PLAYS done): the caller lets the sound go */
const cn_chord_t *cn_current(void);
int cn_resolve(const cn_track_t *t, const cn_chord_t *c, int value);   /* a step's note */
