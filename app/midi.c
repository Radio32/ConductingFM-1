/* SPDX-License-Identifier: MIT
 * Copyright 2026 Kolbjørn Lyslo */
/* CONDUCTOR's MIDI (USB, and the FM-1's TRS jack in). GLO's MIDI pages set it (cfg, store.c):
 *   KEYS IN      notes on that channel (or any: OMNI) play as the FM-1's keys do: they play the drums, edit DRUM SEQ,
 *                go into a pattern under REC. Each folded into the keys' range by octaves (its pitch class kept); its
 *                velocity the key's
 *   PROGRAM      Program Change 1 .. 16 on that channel: that scene (playing: at the next bar)
 *   CLOCK        FOLLOW: a MIDI clock coming in drives the conductor (its pulses, its tempo); INTERNAL: ignored
 *   TRANSPORT    FOLLOW: Start and Continue start the conductor from its top, Stop stops it
 *   CLOCK OUT    the conductor's clock out over USB while it plays (24 a beat), Start at PLAY, Stop at its end
 * The melody goes out on its own channel (play.c). Part of the unity build (app.c), after pages.c. */

static struct {
    uint32_t keys;                       /* the keys MIDI holds down (folded) */
    uint8_t vel[32];
    uint8_t held[32];                    /* how many notes hold each key */
    uint32_t sent;                       /* CLOCK OUT: the clocks sent since PLAY */
    uint8_t was_playing;
    uint32_t pulses_in;                  /* counted (the tests) */
} mi;

static int midi_fold(int note)           /* a note's key: the nearest octave of it in the keys' range */
{
    int k = note - 53;
    while (k < 0)
        k += 12;
    while (k >= NKEYS)
        k -= 12;
    return k;
}

static uint32_t key_vel(uint32_t k)      /* a key's velocity, 1 .. 127: MIDI's if MIDI holds it, else the FM-1's */
{
    if (k < 32u && (mi.keys >> k & 1u))
        return mi.vel[k];
    return touch_vel(k);
}

static void midi_note(int note, int vel)  /* vel 0: let go */
{
    int k = midi_fold(note);
    if (k < 0 || k >= 32)
        return;
    if (vel) {
        mi.held[k]++;
        mi.vel[k] = (uint8_t)vel;
        mi.keys |= 1u << k;
    } else if (mi.held[k] && !--mi.held[k])
        mi.keys &= ~(1u << k);
}

static void midi_clock_in(uint32_t now)
{
    static uint32_t prev;
    uint32_t d = now - prev;
    prev = now;
    mi.pulses_in++;
    if (!cfg.clock_in)
        return;
    if (d >= 4u && d <= 200u)            /* (between 12 and 600 BPM: the interval, smoothed) */
        pl.ext_iv = pl.ext_iv > 0.0f ? pl.ext_iv + ((float)d - pl.ext_iv) * 0.1f : (float)d;
    if (pl.ext_iv > 0.0f) {
        if (!pl.ext && pl.playing)       /* (a clock joining while playing: on from where it is) */
            pl.ext_pulses = (uint32_t)pl.clocks;
        pl.ext = 1;
        pl.ext_last = now;
        if (pl.playing)
            pl.ext_pulses++;
    }
}

static void midi_in(void)                /* the main loop's: every message waiting */
{
    uint32_t pkt, now = plat_ms();
    int port;
    while (plat_midi_in(&pkt, &port)) {
        uint32_t st = pkt >> 8 & 0xFFu, d1 = pkt >> 16 & 0x7Fu, d2 = pkt >> 24 & 0x7Fu, ch = (st & 15u) + 1u;
        int mine = cfg.keys_ch == 17u || cfg.keys_ch == ch;
        switch (st) {
        case 0xF8: midi_clock_in(now); continue;
        case 0xFA:
        case 0xFB:
            if (cfg.transport && !pl.playing) {
                pl_start();
                app_say("CONDUCTOR", "PLAYING");
            }
            continue;
        case 0xFC:
            if (cfg.transport && pl.playing) {
                pl_halt();
                app_say("CONDUCTOR", "STOPPED");
            }
            continue;
        }
        if (st < 0x80u || st >= 0xF0u || !cfg.keys_ch || !mine)
            continue;
        if ((st & 0xF0u) == 0x90u)
            midi_note((int)d1, (int)d2);
        else if ((st & 0xF0u) == 0x80u)
            midi_note((int)d1, 0);
        else if ((st & 0xF0u) == 0xC0u && cfg.pc_in && d1 < NSCENES)
            scene_go(d1);
    }
    if (pl.ext && now - pl.ext_last > 300u)   /* the clock gone: the piece's own tempo again */
        pl.ext = 0;
}

static void midi_out_tick(void)          /* CLOCK OUT: Start, the clocks as they pass, Stop */
{
    if (pl.playing != mi.was_playing) {
        mi.was_playing = pl.playing;
        mi.sent = 0;
        if (cfg.clock_out && !pl.ext)
            plat_midi_send(0x0Fu | (pl.playing ? 0xFAu : 0xFCu) << 8, TO_USB);
    }
    if (!cfg.clock_out || !pl.playing || pl.ext)
        return;
    while ((float)mi.sent <= pl.clocks && plat_midi_out_room(TO_USB)) {
        plat_midi_send(0x0Fu | 0xF8u << 8, TO_USB);
        mi.sent++;
    }
}
