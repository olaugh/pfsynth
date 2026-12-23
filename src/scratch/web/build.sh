#!/bin/sh
# The scratching studio -> build/scratch (or $1). It borrows PFTracker's players for its beats: build that beside it first (../pftracker).
set -e
cd "$(dirname "$0")/../../.."
SDK=${WASI_SDK:-build/wasi/wasi-sdk}; OUT=${1:-build/scratch}; test -x "$SDK/bin/clang" || { echo "wasi-sdk not found at $SDK"; exit 1; }
mkdir -p "$OUT"
"$SDK/bin/clang" --target=wasm32-wasip1 --sysroot="$SDK/share/wasi-sysroot" -O3 -msimd128 -std=c11 -Wall -Isrc -mexec-model=reactor src/core/pf_sampler.c src/core/pf_turntable.c src/scratch/scratch_wasm.c -o "$OUT/scratch.wasm"
cp src/web/perf.js "$OUT/"; V=$(date +%s); for f in src/scratch/web/index.html src/scratch/web/scratch.css src/scratch/web/*.js src/trk/web/vox.js src/trk/web/parts.js; do sed "s/@V@/$V/g" "$f" > "$OUT/$(basename "$f")"; done
[ -f "$OUT/../pftracker/part-worker.js" ] || echo "note: no pftracker build beside $OUT: beats and played sounds will not load"
ls -l "$OUT" | awk '{print $5, $9}'
