# Licensing

Each source file carries an `SPDX-License-Identifier` header and its copyright lines. The source of this firmware is
at https://github.com/Radio32/ChordCompanion.

| What | Licence | Where |
| --- | --- | --- |
| The app: sound settings, playing, pages, screen, saving, MIDI, its tools and tests, `build.sh` (but `app/presets.c`, below) | MIT, Copyright 2026 Kolbjørn Lyslo | `app/`, `build.sh` |
| The chord engine and its harmony model, ported from Conducting-Performer | MIT, Copyright 2017-2018 Simon Kallweit, Copyright 2026 Kolbjørn Lyslo | `conductor/` |
| The audio engine: the drones, the GLINT voice (the arp), the bass, the reverb and the master effects, from FRASIL by Styves Goupil, with the changes made here | MPL-2.0 (full text in [`LICENSE`](LICENSE)), Copyright (C) 2026 Styves Goupil; changes Copyright (C) 2026 Kolbjørn Lyslo | `engine/dsp/` |
| The drum kit | MIT, Copyright 2026 Kolbjørn Lyslo | `engine/dsp/drums.c`, `drums.h` |
| `engine/dsp/fastmath.h`, a copy of fm1-base's | MPL-2.0, Copyright (C) 2026 Charles Vestal | its header |
| The factory sound presets, converted from FRASIL's drone and GLINT presets | MPL-2.0, Copyright (C) 2026 Styves Goupil; changes Copyright (C) 2026 Kolbjørn Lyslo | `app/presets.c` |
| The library: `app/assets/LIBRARY.json`, `app/assets/DRUMS.LIB`, the library manager | MIT, Copyright 2026 Kolbjørn Lyslo | `app/assets/`, `docs/manager/` |
| The logo | (C) 2026 Radio32 | `app/assets/conducting-performer.png` |
| [fm1-base](https://github.com/charlesvestal/fm1-base), with [felucca-bsp](https://github.com/hugelton/felucca-bsp) | MPL-2.0 (see its `LICENSING.md`) | `base/` |
| Barlow Semi Condensed (the screen's font) | SIL OFL 1.1 | in fm1-base: `base/assets/fonts/` |
| JieLi AC79 SDK files a package needs (`uboot.boot`, `cfg_tool.bin`, `eq_cfg_hw.bin`) | Apache-2.0 | read from your SDK checkout at build time; never in this repository |

The firmware is built without Bluetooth or WiFi (`ble = false`), so it links none of JieLi's binary libraries.

The package combines MIT and MPL-2.0 files. MPL-2.0 applies file by file: the MPL-2.0 files' source, with any
changes, stays available under MPL-2.0 (this repository), and the rest may be under other terms.

FRASIL's name and logo belong to Styves Goupil. This firmware has its own name, logo and package identity
(`id_prefix` FM-1_52), so players and installers can tell it apart from FRASIL.

## MIT License

Permission is hereby granted, free of charge, to any person obtaining a copy of this software and associated
documentation files (the "Software"), to deal in the Software without restriction, including without limitation the
rights to use, copy, modify, merge, publish, distribute, sublicense, and/or sell copies of the Software, and to permit
persons to whom the Software is furnished to do so, subject to the following conditions:

The above copyright notice and this permission notice shall be included in all copies or substantial portions of the
Software.

THE SOFTWARE IS PROVIDED "AS IS", WITHOUT WARRANTY OF ANY KIND, EXPRESS OR IMPLIED, INCLUDING BUT NOT LIMITED TO THE
WARRANTIES OF MERCHANTABILITY, FITNESS FOR A PARTICULAR PURPOSE AND NONINFRINGEMENT. IN NO EVENT SHALL THE AUTHORS OR
COPYRIGHT HOLDERS BE LIABLE FOR ANY CLAIM, DAMAGES OR OTHER LIABILITY, WHETHER IN AN ACTION OF CONTRACT, TORT OR
OTHERWISE, ARISING FROM, OUT OF OR IN CONNECTION WITH THE SOFTWARE OR THE USE OR OTHER DEALINGS IN THE SOFTWARE.
