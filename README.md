# ChordCompanion

**[Download ChordCompanion (chordcompanion.fwsc)](https://github.com/Radio32/ChordCompanion/releases/latest/download/chordcompanion.fwsc)**
· [all releases](https://github.com/Radio32/ChordCompanion/releases)

Install it over USB with fm1-base's installer, `python3 base/tools/fm1_install.py chordcompanion.fwsc` (needs `mido` and
`python-rtmidi`). Back up your FM-1 first: installing replaces the firmware on it.

A chord companion for the M-VAVE FM-1 by Radio 32, after Radio32's Conducting-Performer. Its audio
engine comes from [FRASIL](https://github.com/styvesgoupil/frasil) by Styves Goupil. A playlist of chords drives five tracks:

- **Drone:** a pad of voices that glides into each chord.
- **Synth:** a bell-like voice that arpeggiates the chord, or plays its own step pattern with the arpeggio off.
- **Bass:** a step pattern that follows the chord.
- **Melody:** a step pattern that follows the key, sent over USB MIDI to an external synth.
- **Drums:** a synthesized kit with its own patterns.

Each chord has its own length. Chords are grouped into four sections, and a song list plays them in order. With REC
on, the keys play into the selected track's pattern while it runs.

Status: in development, not released yet.

## Quick reference

**The chords lead, everything else follows.** You write a progression once; the drone, the synth, the bass and the
melody read every chord as it arrives and play along in their own way. Change a chord and the whole band changes
with it. Each track then has a few layers you can shape, each reached the same way: a page button, four knobs.

<table>
<tr>
<td width="33%"><img src="docs/img/progression.png" width="240" alt="PROGRESSION page"></td>
<td width="33%"><img src="docs/img/drone.png" width="240" alt="DRONE page"></td>
<td width="33%"><img src="docs/img/synth_seq.png" width="240" alt="SYNTH SEQ page"></td>
</tr>
<tr>
<td><b>1. Write the chords.</b> HOME's PROGRESSION: eight slots a page, each a root, a type and a length. The yellow
slot is playing. The library holds ready-made progressions.</td>
<td><b>2. Shape the sound.</b> EDIT: each track's voice. The drone is three layers (choir, partials, breath) faded
against each other; the strata above show the mix.</td>
<td><b>3. Give each track a part.</b> ARP and SEQ: the synth arpeggiates the chord or plays its own pattern; bass and
melody patterns follow the chord or the key.</td>
</tr>
<tr>
<td><img src="docs/img/drum_seq.png" width="240" alt="DRUM SEQ page"></td>
<td><img src="docs/img/mixer.png" width="240" alt="MIXER page"></td>
<td><img src="docs/img/help.png" width="240" alt="A help card"></td>
</tr>
<tr>
<td><b>4. Add the groove.</b> DRUM SEQ is an x0x grid: the keys switch the steps of the voice K1 chose.</td>
<td><b>5. Mix and play it live.</b> GLO, FX and LFO set the mix and the space. While it plays, SWELL (hold ENV),
ANCHOR (OCT- and OCT+) and scenes (SAVE with a key) move the sound.</td>
<td><b>6. Ask the page.</b> Hold OCT+ on any page for a short help card about it.</td>
</tr>
</table>

The header's colour tells you whose page it is: each track has its own, and pages for everything share the deep blue.
The knobs are coloured by what they do: yellow for pitch, red for force, green for time, blue for space.

## Playing

| Control | What it does |
| --- | --- |
| PLAY | starts and stops playing |
| SELECT | the track: DRONE, SYNTH, BASS, MELODY, DRUMS |
| HOME, EDIT, ENV, ARP, SEQ, LFO, SEL, FX, GLO, SAVE | a button's pages; press again for its next page |
| ALGO | turns through the button's pages, back or forth |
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
  - ChordCompanion can follow an incoming MIDI clock and Start/Stop, and can send its own clock.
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
./build.sh                                  # app/build/chordcompanion.fwsc
./build.sh --host                           # the desktop simulator: app/build/host/chordcompanion_host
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
| `conductor/` | the chord engine and its harmony model, ported from Conducting-Performer |
| `engine/dsp/` | the audio engine: drones, arp voice, bass, drums, reverb and master effects (from FRASIL) |
| `base/` | fm1-base, the FM-1 platform |

## Licences

See [LICENSING.md](LICENSING.md). In short, the app and the chord engine are MIT; the audio engine is MPL-2.0.
