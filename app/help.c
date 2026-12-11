/* SPDX-License-Identifier: MIT
 * Copyright 2026 Kolbjørn Lyslo */
/* Conducting FM-1's help cards: a few lines for each page (PAGES' order), shown while OCT+ is held (ui.c draw_help).
 * Part of the unity build (app.c), after pages.c. */

static const char *const HELP[] = {
    /* HOME */
    "The playlist: up to 16 chords. SLOT picks one, ROOT and TYPE make its chord, LENGTH how long it plays "
    "(OFF skips it). The slot playing is yellow, the slot edited framed.",
    "SLOTS USED: how many slots the piece plays. PLAYS: times through before it stops (ENDLESS never). KEY: the "
    "home key the followers read. TEMPO in beats a minute.",
    "How each pattern reads its notes against the chord. CHORD: chord tones. SCALE: the chord's scale. HOME: the "
    "home key. SNAP: the scale, moved to the nearest chord tone. OFF: plain semitones.",
    "The progression library. Turn ENTRY to choose, turn LOAD right to load it into the playlist with its key "
    "and tempo. The PRESET knob steps through it from any page.",
    /* EDIT: DRONE */
    "The drone's three layers, faded in and out: CHOIR (voices through a filter), PARTIALS (organ-like "
    "harmonics) and BREATH (tuned noise). TIMBRE darkens or brightens them all.",
    "BODY and WARMTH round out the drone. DRONE SEND: how much goes to the reverb. TUNE moves the whole drone "
    "up or down in cents.",
    "Slow movement in the drone. MOTION and its RATE drift the voices; TIDE and its RATE swell the level in and "
    "out like a slow wave.",
    "The choir layer. FILTER picks its filter type, SHAPE its wave. DETUNE spreads the voices apart, CUTOFF "
    "opens or closes the filter.",
    "More choir. INTERVAL adds a second voice an octave or a fifth away. FILTER PEAK sharpens the filter, "
    "SOFTEN rounds the edges off.",
    "The partials layer. TILT leans the harmonics dark or bright, ODD favours the odd ones (hollow), STRETCH "
    "detunes them like a bell. EVOLVE lets them move over time.",
    "More partials. BEAT makes neighbouring harmonics beat against each other. FORMANT and FORMANT PEAK add a "
    "vowel-like resonance.",
    "The breath layer: noise tuned to the chord. RESONANCE sharpens the tuning, COLOR shifts its tone, SPREAD "
    "widens it in stereo, GRAIN roughens it.",
    "More breath. PITCH sets the octave of the tuned noise, NOISE TONE darkens or brightens it, AIR adds a "
    "breathy top.",
    "The drone's sound presets: factory ones, then your own. Turn PRESET to choose, LOAD right to load, SAVE "
    "right to keep the sound as a user preset. Name it on SAVE's NAME page.",
    /* EDIT: SYNTH */
    "The synth voice (it plays the arpeggio or its own sequence). LEVEL, BRIGHT for its tone, RATIO for its "
    "bell-like overtone, OCTAVE to move it.",
    "PING adds a click to the start of each note. VIBRATO wobbles the pitch, AUTO VIB brings the vibrato in "
    "slowly on long notes.",
    "The synth's own echo, in time with the tempo. ECHO TIME, FEEDBACK for how many repeats, ECHO LEVEL, and "
    "SYNTH SEND to the reverb.",
    "The synth's sound presets: factory ones, then your own. Turn PRESET to choose, LOAD right to load, SAVE "
    "right to keep the sound as a user preset.",
    /* EDIT: BASS */
    "The bass. MODEL picks its kind of sound, LEVEL its volume, CUTOFF and RESONANCE its filter.",
    "OCTAVE moves the bass up or down. GLIDE slides between notes. BASS SEND: how much goes to the reverb.",
    "Colour for the bass: DRIVE distorts, WEIGHT adds low end, PUNCH a harder start, BITE a sharper edge.",
    "The bass's sound presets: factory ones, then your own. Turn PRESET to choose, LOAD right to load, SAVE "
    "right to keep the sound as a user preset.",
    /* EDIT: MELODY */
    "The melody is sent over USB MIDI to another synth; it has no sound of its own. Set the MIDI channel it "
    "goes out on.",
    /* EDIT: DRUMS */
    "The drum kit, a voice at a time. VOICE picks it (BD, SNR, CLP, CHH, OHH, RIM, TOM, CYM), then its TUNE, "
    "DECAY and LEVEL.",
    "Per voice: CHANCE that each hit plays, MUTE it. SWING delays every second step for the whole kit.",
    "The kit as a whole: PAN, DRIVE to saturate it, TONE to darken or brighten it.",
    "The drum kit's presets: factory ones, then your own. Turn PRESET to choose, LOAD right to load, SAVE right "
    "to keep the kit as a user preset.",
    /* ENV */
    "How the drone's notes come and go. ATTACK and RELEASE times. PRESSURE: how much a key's pressure (and "
    "SWELL: hold ENV) opens the voices. VELOCITY: how much touch matters.",
    "The synth's envelope: ATTACK, DECAY, SUSTAIN level and RELEASE for every note.",
    "The bass's volume envelope: ATTACK, DECAY, SUSTAIN level and RELEASE.",
    "The bass's filter envelope. FILTER ENV: how far it opens the filter (below zero closes it), then its "
    "ATTACK, DECAY and SUSTAIN.",
    "A drum voice's shape. VOICE picks it, DECAY its length, SNAP the crack at its start. ACCENT: how much "
    "louder accented hits are, for the whole kit.",
    /* ARP */
    "The arpeggiator: the chord's notes, one after another. MODE: its order. Below the first mode, OFF: the "
    "synth plays its own SEQ pattern instead. OCTAVES, GATE (note length), CHANCE.",
    "The synth's timing, for the arpeggio and its sequence. CLOCK: the step's length. FEEL straight, triplet or "
    "dotted. SWING. PATTERN: a rhythm the arpeggio skips steps by.",
    "The synth's sequence (ARP's MODE OFF). OCTAVE it plays in, DENSITY thins (left) or fills (right) its "
    "notes, SPREAD pushes notes away from the middle.",
    "The bass pattern. OCTAVE it plays in, DENSITY thins (left) or fills (right) its notes, SPREAD pushes "
    "notes away from the middle.",
    "The bass's timing. CLOCK: the step's length. FEEL straight, triplet or dotted. SWING. GATE: how long each "
    "note is held (LEGATO ties them).",
    "The melody pattern. OCTAVE it plays in, DENSITY thins (left) or fills (right) its notes, SPREAD pushes "
    "notes away from the middle.",
    "The melody's timing. CLOCK: the step's length. FEEL straight, triplet or dotted. SWING. GATE: how long "
    "each note is held (LEGATO ties them).",
    /* SEQ */
    "The synth's own pattern. SEQ ON turns the arpeggio off and plays this instead. STEPS: its length. ROTATE "
    "shifts it in time, OFFSET moves every note up or down.",
    "One step at a time. STEP picks it, NOTE sets it (below the lowest: a rest), LENGTH in steps, VELOCITY.",
    "Melodies for the synth. Turn ENTRY to choose, LOAD right to load it; loading turns the synth's pattern "
    "on.",
    "The bass pattern. SEQ: on or off. STEPS: its length. ROTATE shifts it in time, OFFSET moves every note up "
    "or down.",
    "One step at a time. STEP picks it, NOTE sets it (below the lowest: a rest), LENGTH in steps, VELOCITY.",
    "Bass patterns. Turn ENTRY to choose, LOAD right to load it into the bass.",
    "The melody pattern. SEQ: on or off. STEPS: its length. ROTATE shifts it in time, OFFSET moves every note "
    "up or down.",
    "One step at a time. STEP picks it, NOTE sets it (below the lowest: a rest), LENGTH in steps, VELOCITY.",
    "Melody patterns. Turn ENTRY to choose, LOAD right to load it into the melody.",
    "The drum grid. Keys 1-16 switch the steps of the VOICE on K1, with OCT- held its accents. Keys 17-24 pick "
    "the voice. STEP and HIT edit by knob, STEPS sets the length.",
    "Drum patterns. Turn ENTRY to choose, LOAD right to load it with its swing (the kit's sound stays).",
    /* LFO */
    "LFO 1: a slow wave that moves up to four settings. SHAPE of the wave, RATE (free, or in time with the "
    "tempo), DEPTH, POLARITY (both ways, up or down).",
    "What LFO 1 moves: a setting on each knob. Hold OCT- for each one's AMOUNT.",
    "LFO 2: a slow wave that moves up to four settings. SHAPE of the wave, RATE (free, or in time with the "
    "tempo), DEPTH, POLARITY (both ways, up or down).",
    "What LFO 2 moves: a setting on each knob. Hold OCT- for each one's AMOUNT.",
    "LFO 3: a slow wave that moves up to four settings. SHAPE of the wave, RATE (free, or in time with the "
    "tempo), DEPTH, POLARITY (both ways, up or down).",
    "What LFO 3 moves: a setting on each knob. Hold OCT- for each one's AMOUNT.",
    /* SEL */
    "The slot PROGRESSION edits: its ROOT, TYPE, VOICING (which note is lowest) and LENGTH.",
    "The whole playlist. COLOUR: triads, as written, sevenths or ninths. JUMP: a chance of skipping to another "
    "chord. TRANSPOSE in semitones. DEGREE: hear every chord as one scale degree.",
    /* FX */
    "The reverb every track sends to. SIZE of the room, DECAY time (up to 15 s), TONE, FREEZE holds what is in "
    "it.",
    "DIFFUSION smooths the echoes, MODULATION makes the tail shimmer gently, PRE-DELAY before it starts, LOW "
    "CUT takes the rumble out.",
    "SHIMMER adds a pitched copy of the tail, INTERVAL how far up (or down) it is. SHIMMER TONE, and WIDTH of "
    "the reverb in stereo.",
    "How much of each voice goes to the reverb: DRONE, SYNTH and BASS SEND, and RETURN, the reverb's level. "
    "Hold OCT- for the reverb's pan.",
    "A filter over the mix. FILTER picks its type, CUTOFF and RESONANCE shape it, TRACKS chooses which voices "
    "go through it.",
    "A worn tape over the mix. MEDIA picks the kind, SATURATION, WOBBLE (wow and flutter), TRACKS chooses which "
    "voices go through it.",
    "More tape. TAPE SPEED, TONE, NOISE (hiss), DROPOUT (moments it fades out).",
    /* GLO */
    "The levels: DRONE, BASS, SYNTH and the drums. Hold OCT- for their pans.",
    "The compressor on the whole mix. THRESHOLD where it starts, RATIO how hard, RELEASE how fast it lets go, "
    "GAIN to make up the level.",
    "The EQ on the whole mix. EQ turns it on. LOW, MID and HIGH boost or cut.",
    "Where the EQ works: LOW FREQ, MID FREQ and MID WIDTH, HIGH FREQ.",
    "Whether the master filter and the tape come before the reverb (the reverb untouched by them) or after.",
    "TEMPO, TUNE for the drone, METRONOME (off, while recording, always). Below: the firmware's version.",
    /* SAVE */
    "16 scenes, each the sound of every track and the piece. SCENE picks one, LOAD and SAVE turn right. MORPH "
    "glides the sound into a loaded scene. Hold SAVE and press key 1-16 to load one.",
    "Rename the scene, or the user preset chosen last on an EDIT page. POSITION moves along the name, LETTER "
    "changes it, STORE turns right to keep it.",
    /* GLO: MIDI, the screen */
    "KEYS IN: the channel MIDI notes come in on (they act as the keys). MELODY CH: the melody's channel out. "
    "CLOCK: follow a MIDI clock. TRANSPORT: follow Start and Stop.",
    "CLOCK OUT sends a MIDI clock. PROGRAM: Program Change 1-16 loads a scene. NOTES OUT sends what the voices "
    "play: drone ch 2, synth ch 3, bass ch 4, drums ch 10.",
    "SCREENSAVER on or off, and how many minutes AFTER the last touch it starts.",
};
_Static_assert(sizeof HELP / sizeof HELP[0] == (size_t)NPAGES, "a help card for every page");
