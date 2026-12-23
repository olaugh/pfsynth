#!/bin/sh
# The rock editor's web build -> build/rock-web (or $1). Serve it from any static server.
set -e
cd "$(dirname "$0")/../../.."
SDK=${WASI_SDK:-build/wasi/wasi-sdk}; OUT=${1:-build/rock-web}; test -x "$SDK/bin/clang" || { echo "wasi-sdk not found at $SDK"; exit 1; }
mkdir -p "$OUT/songs"
CC="$SDK/bin/clang --target=wasm32-wasip1 --sysroot=$SDK/share/wasi-sysroot -O3 -msimd128 -std=gnu11 -Wall -Isrc"; OBJ=build/rock-obj; mkdir -p "$OBJ"
for f in core/pf_hand core/pf_grind core/pf_kit; do $CC -ffast-math -c "src/$f.c" -o "$OBJ/$(basename $f).o"; done     # the contact loops need it for speed
$CC -mexec-model=reactor -Wl,--initial-memory=33554432 -Wl,--max-memory=268435456 "$OBJ/pf_hand.o" "$OBJ/pf_grind.o" "$OBJ/pf_kit.o" \
  src/core/pf_pedals.c src/core/pf_perc.c src/core/pf_amp.c src/core/pf_synth.c src/core/pf_pluck.c src/host/pf_guitar.c src/rock/rock_find.c src/rock/rock_wasm.c -o "$OUT/rock.wasm"
# the piano and the strings: a file of their own, fetched only by songs that have them
for f in core/pf_grand core/pf_attack core/pf_resonance core/pf_fiddle core/pf_pluck; do $CC -DPF_FAST -DPF_GRAND -DPF_GRAND_ONE -ffast-math -c "src/$f.c" -o "$OBJ/o_$(basename $f).o"; done     # PF_FAST: the same sound for less work
$CC -DPF_FAST -DPF_GRAND -DPF_GRAND_ONE -fno-math-errno -mexec-model=reactor -Wl,--initial-memory=33554432 -Wl,--max-memory=268435456 src/core/pf_partial.c "$OBJ/o_pf_attack.o" "$OBJ/o_pf_resonance.o" "$OBJ/o_pf_grand.o" src/host/pfplayer.c \
  src/host/pf_violin.c "$OBJ/o_pf_fiddle.o" src/core/pf_orch.c "$OBJ/o_pf_pluck.o" src/core/pf_amp.c src/host/pf_guitar.c src/rock/rock_find.c src/rock/rock_orch.c -o "$OUT/orch.wasm"
mkdir -p "$OUT/bodies"; cp src/sqt/bodies/violin.wav src/sqt/bodies/viola.wav src/sqt/bodies/cello.wav src/sqt/bodies/doublebass.wav "$OUT/bodies/"; cat src/sqt/bodies/CREDITS.md src/rock/CREDITS.md > "$OUT/bodies/CREDITS.md"; cp docs/guitar/bodies/g05.wav "$OUT/bodies/guitar.wav"       # the guitar page's body, a classical guitar by Daniel Gil de Avalle
cp src/web/perf.js "$OUT/"; for f in rock.css perform.js staff.js harmony.js worker.js mixer.js worklet.js; do test -f "src/rock/web/$f" && cp "src/rock/web/$f" "$OUT/"; done
cp src/rock/songs/*.rock "$OUT/songs/" 2>/dev/null || true
V=$(date +%s); for f in index.html rock.js; do test -f "src/rock/web/$f" && sed "s/@V@/$V/g" "src/rock/web/$f" > "$OUT/$f"; done
ls -l "$OUT" | awk '{print $5, $9}'
