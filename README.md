# CONDUCTOR

A chord conductor for the M-VAVE FM-1, after Radio32's Conducting-Performer. A playlist of chords drives five tracks:

- **Drone:** a pad of voices that glides into each chord.
- **Synth:** a bell-like voice that arpeggiates the chord, or plays its own step pattern with the arpeggio off.
- **Bass:** a step pattern that follows the chord.
- **Melody:** a step pattern that follows the key, sent over USB MIDI to an external synth.
- **Drums:** a synthesized kit with its own patterns.

Each chord has its own length. Chords are grouped into four sections, and a song list plays them in order. With REC
on, the keys play into the selected track's pattern while it runs.

Status: in development, not released yet.

## Playing

| Control | What it does |
| --- | --- |
| PLAY | starts and stops the conductor |
| SELECT | the track: DRONE, SYNTH, BASS, MELODY, DRUMS |
| HOME, EDIT, ENV, ARP, SEQ, LFO, SEL, FX, GLO, SAVE | a button's pages; press again for its next page |
| K1 to K4 | the page's four settings; with OCT- held, its other four (pans, LFO amounts) |
| PRESETS | the track's library (progressions or patterns); with OCT- held, its sound presets |
| REC | records into the track while it plays; OCT- with REC replaces |
| OCT+ (held) | shows a help card for the page |
| OCT- and OCT+ together | ANCHOR: the first press keeps the sound; the next glides back to it over 8 seconds (hold a second: back at once) |
| ENV (held) | SWELL: the drones swell while you hold it (DRONE SHAPE's PRESSURE sets how much); a short press turns the page |
| SAVE with a key | loads that scene (keys 1–16); a short press of SAVE turns the page |
| the keys | with DRUMS, the lowest eight play the drums; on DRUM SEQ, they edit the pattern; with REC, they record (what they do otherwise is still to be decided) |

- **Where things are:**
  - HOME: the progression (eight slots a page), how BASS and MELODY follow the chords (FOLLOW), and the
    progression library.
  - EDIT: each track's sound. DRONE's first page fades its three layers (CHOIR, PARTIALS, BREATH). Each track's last
    EDIT page holds its sound presets: factory ones and 16 of your own each, for DRONE, SYNTH, BASS and DRUMS. DRUMS
    also has its mixer there.
  - ARP: how SYNTH, BASS and MELODY play. Turning ARP's MODE below the first mode sets it to OFF: SYNTH then plays
    its own pattern instead of the arpeggio.
  - SEQ: each track's pattern and its library (SYNTH, BASS, MELODY, DRUMS). SYNTH SEQ's first knob is the same
    switch as ARP's MODE OFF. Loading a melody into SYNTH turns its pattern on.
  - DRUM SEQ works like an x0x machine. The lowest 16 keys switch the steps of the voice K1 chose, and with OCT- held
    they switch accents. The next eight keys choose the voice.
  - SEL: HARMONY, the chords of the slots, set with the knobs.
- **SAVE's pages:**
  - SCENES holds 16 scenes, each with the sound of every track and the piece. PLAY on SCENES starts the scene you
    chose. MORPH glides the sound from one scene to the next.
  - NAME renames a scene, or the user preset you last chose on an EDIT page.
- **Saving your work:** the FM-1 keeps what you are working on and brings it back after a power-off.
- **MIDI (GLO's MIDI pages):**
  - Notes in play as the keys, and Program Change 1–16 loads a scene.
  - The conductor can follow an incoming MIDI clock and Start/Stop, and can send its own clock.
  - NOTES OUT (MIDI II) sends what the FM-1's voices play over USB MIDI: drone on channel 2, synth on 3, bass on 4,
    drums on 10 with General MIDI drum notes. The melody goes out on its own channel (1 unless changed).

## The library

The progressions and patterns that LIBRARY offers are built in from
[`app/assets/LIBRARY.json`](app/assets/LIBRARY.json). The FM-1 has no card, so a new library means a new build.

The library manager, [`docs/manager/index.html`](docs/manager/index.html), edits that file in a browser and plays
progressions and patterns so you can hear them. To use a library, download `LIBRARY.json`, put it in `app/assets/`,
then build and install.

## Building

The FM-1 build needs JieLi's Linux toolchain, run in Docker on a Mac:

```sh
git submodule update --init --recursive     # base/: fm1-base
base/tools/get_toolchain.sh                 # the toolchain, into ~/.jieli/toolchain
# the three AC79 SDK files a package needs: felucca-bsp's tools/get_sdk.sh, into ~/.jieli/ac79-sdk
./build.sh                                  # app/build/conductor.fwsc
./build.sh --host                           # the desktop simulator: app/build/host/conductor_host
./build.sh --web                            # the browser emulator: app/build/emu (serve the folder)
./build.sh test                             # the simulator, then every test in app/tests
```

The Python used needs Pillow and fontTools (`PYTHON=...` to choose one). In the browser emulator, OCT- and OCT+
toggle on a click, so they can be held as shift with a mouse: `git -C base apply ../patches/fm1-base-emu.patch`.

Back up your FM-1 before installing anything. Scenes and presets can be backed up and restored over USB
(`base/tools/fm1_backup.py`).

## The code

| Where | What |
| --- | --- |
| `app/` | the firmware: `sound.c` (the sound's settings), `play.c` (the clock and the tracks), `pages.c` and `ui.c` (the pages and the screen), `store.c` (scenes, presets, saving), `midi.c`, `rec.c`, `lfo.c` |
| `conductor/` | the conductor and its harmony model, ported from Conducting-Performer |
| `engine/dsp/` | the audio engine: drones, arp voice, bass, drums, reverb and master effects (from FRASIL) |
| `base/` | fm1-base, the FM-1 platform |

## Licences

See [LICENSING.md](LICENSING.md). In short, the app and the conductor are MIT; the audio engine is MPL-2.0.
