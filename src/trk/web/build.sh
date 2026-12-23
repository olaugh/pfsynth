#!/bin/sh
# PFTracker's web build -> build/pftracker (or $1). Serve it: python3 -m http.server -b 127.0.0.1 -d build/pftracker 8778
set -e
cd "$(dirname "$0")/../../.."
SDK=${WASI_SDK:-build/wasi/wasi-sdk}; OUT=${1:-build/pftracker}; test -x "$SDK/bin/clang" || { echo "wasi-sdk not found at $SDK"; exit 1; }
mkdir -p "$OUT/songs"
"$SDK/bin/clang" --target=wasm32-wasip1 --sysroot="$SDK/share/wasi-sysroot" -O3 -msimd128 -std=c11 -Wall -Isrc -mexec-model=reactor -Wl,--initial-memory=33554432 -Wl,--max-memory=268435456 \
  src/core/pf_synth.c src/core/pf_acid.c src/core/pf_sampler.c src/core/pf_turntable.c src/core/pf_reverb.c src/trk/trk_kinds.c src/trk/trk_song.c src/trk/trk_engine.c src/trk/trk_wasm.c -o "$OUT/trk.wasm"
cp src/web/perf.js src/trk/web/trk.css src/trk/web/trk-worklet.js src/trk/web/trk-render.js src/core/LICENSE-Open303.txt "$OUT/"; cp src/trk/songs/*.pft "$OUT/songs/"
V=$(date +%s); # the sampler's players: the riff editor's and SQTracker's own builds when they sit beside this one, else copies of them
ROCK=../riffs/; SQT=../sqtracker/
if [ ! -f "$OUT/../riffs/rock.wasm" ] || [ ! -f "$OUT/../sqtracker/sqt.wasm" ]; then
  ROCK=band/; SQT=band/; mkdir -p "$OUT/band/bodies"; R=docs/riffs; [ -f $R/rock.wasm ] || R=build/rock-web; Q=docs/sqtracker; [ -f $Q/sqt.wasm ] || Q=build/sqt-web
  cp $R/rock.wasm $R/perform.js $Q/sqt.wasm "$OUT/band/"; cp $Q/bodies/*.wav "$OUT/band/bodies/"
fi
for f in index.html trk.js vox.js parts.js part-editor.js part-worker.js; do sed "s/@V@/$V/g;s#@ROCK@#$ROCK#;s#@SQT@#$SQT#" "src/trk/web/$f" > "$OUT/$f"; done   # each build gets its own file versions
ls -l "$OUT" | awk '{print $5, $9}'
