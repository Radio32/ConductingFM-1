# Licensing

CONDUCTOR is a modified version of FRASIL by Styves Goupil. FRASIL is MPL-2.0 (full text in
[`LICENSE`](LICENSE)), file by file: each source file carries an `SPDX-License-Identifier` header and its copyright
lines, which stay as they are. The source of this firmware, with every change, is at
https://github.com/Radio32/ConductingFM-1.

| What | Licence | Where |
| --- | --- | --- |
| The firmware: the engine (sound and brain), the app, its tools. FRASIL's code with the changes made here | MPL-2.0, Copyright (C) 2026 Styves Goupil; changes Copyright (C) 2026 Kolbjørn Lyslo | `engine/`, `app/`, `tools/`, `build.sh` |
| The conductor and its harmony model, ported from Conducting-Performer | MIT, Copyright 2017-2018 Simon Kallweit, Copyright 2026 Kolbjørn Lyslo | `conductor/` |
| `engine/dsp/fastmath.h`, a copy of fm1-base's | MPL-2.0, Copyright (C) 2026 Charles Vestal | its header |
| Parts of `app/app.c` and `app/app.h` from fm1-base's template | MPL-2.0, Copyright (C) 2026 Charles Vestal | marked in each file's header |
| The library and its tools: `app/assets/LIBRARY.json` and the `*.LIB` files, `app/tools/gen_*lib*.py`, `app/tools/export_library.py`, the library manager | MIT, Copyright (C) 2026 Kolbjørn Lyslo | `app/assets/`, `app/tools/`, `docs/manager/` |
| The logo | (C) 2026 Radio32 | `app/assets/conducting-performer.png` |
| [fm1-base](https://github.com/charlesvestal/fm1-base), with [felucca-bsp](https://github.com/hugelton/felucca-bsp) | MPL-2.0 (see its `LICENSING.md`) | `base/` |
| Barlow Semi Condensed, Terminus (the screen's fonts) | SIL OFL 1.1 | in fm1-base: `base/assets/fonts/` |
| JieLi AC79 SDK files a package needs (`uboot.boot`, `cfg_tool.bin`, `eq_cfg_hw.bin`) | Apache-2.0 | read from your SDK checkout at build time; never in this repository |

It is built without Bluetooth or WiFi (`ble = false`), so it links none of JieLi's binary libraries.

FRASIL's name and logo belong to Styves Goupil. As FRASIL asks of forks, this firmware has its own name, logo and
package identity (`id_prefix` FM-1_52), so players and installers can tell it apart from FRASIL.
