#!/bin/sh
# SPDX-License-Identifier: MIT
# Copyright 2026 Kolbjørn Lyslo
# Build ChordCompanion with fm1-base (base/, a git submodule).
#   ./build.sh                 the FM-1's package: app/build/chordcompanion.fwsc
#   ./build.sh --host          the simulator: app/build/host/chordcompanion_host (tests: app/tests/*.txt)
#   ./build.sh --web           the browser emulator: app/build/emu (serve the folder, open index.html)
#   ./build.sh --release X.Y   a release package
#   ./build.sh test            the simulator built, every test in app/tests run
#   JIELI_TOOLCHAIN  JieLi toolchain (default: ~/.jieli/toolchain)
#   AC79_SDK         JieLi AC79 SDK checkout (default: ~/.jieli/ac79-sdk)
#   PYTHON           a Python with Pillow and fontTools (default: .venv/bin/python, else python3)
set -e
cd "$(dirname "$0")"
export JIELI_TOOLCHAIN="${JIELI_TOOLCHAIN:-$HOME/.jieli/toolchain}"
export AC79_SDK="${AC79_SDK:-$HOME/.jieli/ac79-sdk}"
PY="${PYTHON:-.venv/bin/python}"
[ -x "$PY" ] || PY=python3
[ -f base/tools/build.py ] || { echo "build.sh: no fm1-base in base/ (git submodule update --init --recursive)"; exit 1; }
"$PY" -c 'import PIL, fontTools' 2>/dev/null || {
    echo "build.sh: $PY lacks Pillow or fontTools (python3 -m venv .venv && .venv/bin/pip install Pillow fonttools)"
    exit 1
}
if [ "${1:-}" = test ]; then
    "$PY" base/tools/build.py app --host
    out="$(mktemp -d)"
    fail=0
    for t in app/tests/*.txt; do
        n="$(basename "$t" .txt)"
        mkdir -p "$out/$n"
        if (cd "$out/$n" && "$OLDPWD/app/build/host/chordcompanion_host" "$OLDPWD/$t" . >log.txt 2>&1); then
            echo "ok    $n"
        else
            echo "FAIL  $n  ($out/$n/log.txt)"
            fail=1
        fi
    done
    exit $fail
fi
exec "$PY" base/tools/build.py app "$@"
