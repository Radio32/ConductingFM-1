# CONDUCTOR

A chord conductor for the M-VAVE FM-1: Radio32's Conducting-Performer brought to the FM-1. A playlist of chords
drives everything:

- **Pad:** the drones glide into each chord.
- **Arp:** the bells arpeggiate the chord.
- **Bass:** a step sequence that follows the chord.
- **Melody:** a step sequence that follows the key, sent over USB MIDI (channel 1) to an external synth.
- **Drums:** a synthesized kit with its own patterns, mixed in with or without the effects.

Each chord in the playlist has its own length. Chords are grouped into four sections, A to D, and a song list plays
the sections in order. The keys transpose the whole playlist. In REC they play into the selected track's pattern while
it runs (REC overdubs, OCT- with REC replaces).

Status: version 0.1, in development. Not released yet.

## The library

The progressions and the bass and melody patterns that LIBRARY offers are built in from
[`app/assets/LIBRARY.json`](app/assets/LIBRARY.json). The FM-1 has no card: a new library means a new build.

The library manager, [`docs/manager/index.html`](docs/manager/index.html), edits that file in a browser. It keeps
several libraries, and it plays progressions and patterns so you can hear them. To use a library, download
`LIBRARY.json`, put it in `app/assets/`, then build and install.

## Building

The FM-1 build needs JieLi's Linux toolchain, run in Docker on a Mac:

```sh
base/tools/get_toolchain.sh                 # the toolchain, into ~/.jieli/toolchain
# the three AC79 SDK files a package needs: felucca-bsp's tools/get_sdk.sh, into ~/.jieli/ac79-sdk
export JIELI_TOOLCHAIN=~/.jieli/toolchain AC79_SDK=~/.jieli/ac79-sdk
python3 base/tools/build.py app             # app/build/conductor.fwsc
python3 base/tools/build.py app --host      # the desktop simulator: app/build/host/conductor_host
python3 base/tools/build.py app --web       # the browser emulator: app/build/emu
```

The Python used needs Pillow and fontTools. Get `base` (fm1-base) with `git submodule update --init --recursive`.
The browser emulator's OCT- and OCT+ toggle on a click, so they can be held as shift with a mouse. That change to
fm1-base is in [`patches/`](patches): `git -C base apply ../patches/fm1-base-emu.patch`.

The tests run in the simulator, e.g. `app/build/host/conductor_host app/tests/step6b_keys.txt OUT`. Each file in
`app/tests/` is one test.

Back up your FM-1 before installing anything.

## Licences

See [LICENSING.md](LICENSING.md). In short, the firmware is MPL-2.0, and the conductor (`conductor/`) is MIT.
