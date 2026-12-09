#!/usr/bin/env python3
# SPDX-License-Identifier: MIT
# Copyright (C) 2026 Kolbjørn Lyslo
"""Conducting-Performer's PLIB files (PROGS.LIB, BASS.LIB, MELODY.LIB) as CONDUCTOR's own LIBRARY.json: the
progressions and the 16-step bass and melody patterns, as the build used to read them (gen_progs_lib.py and
gen_pattern_lib.py), with no styles. A one-off import: after it, LIBRARY.json is the library (the manager, docs/manager,
edits it; gen_library.py builds it).

    python3 export_library.py assets/PROGS.LIB assets/BASS.LIB assets/MELODY.LIB assets/LIBRARY.json [name]
"""
import json
import sys

import gen_pattern_lib as gp
import gen_progs_lib as gr


def prog(p):
    _style, name, key, minor, bpm, slots = p
    return {"name": name, "key": key, "minor": bool(minor), "bpm": bpm,
            "chords": [{"root": r, "type": t, "voicing": v - 3, "len": l + 1} for r, t, v, l in slots]}


def pat(ph, bass):
    return {"name": ph["name"], "swing": ph["swing"],
            "steps": [[g, v, l] for g, v, l in gp.pattern(ph, bass)]}


def main(progs, bass, mel, dst, name="CONDUCTOR"):
    lib = {"format": "conductor-library", "version": 1, "name": name,
           "progressions": [prog(p) for p in gr.read(progs)],
           "bass": [pat(p, True) for p in gp.pick(gp.read(bass, 1))],
           "melody": [pat(p, False) for p in gp.pick(gp.read(mel, 2))]}
    with open(dst, "w") as f:
        json.dump(lib, f, indent=1, ensure_ascii=False)
        f.write("\n")
    print(f"{dst}: {len(lib['progressions'])} progressions, {len(lib['bass'])} bass, {len(lib['melody'])} melody")


if __name__ == "__main__":
    if len(sys.argv) not in (5, 6):
        raise SystemExit(__doc__)
    main(*sys.argv[1:])
