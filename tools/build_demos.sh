#!/bin/bash
# Build every web demo into docs/ (what GitHub Pages serves). Needs wasi-sdk (build/wasi/wasi-sdk or $WASI_SDK).
set -e
cd "$(dirname "$0")/.."
bash tools/build_wasm.sh
bash src/sqt/web/build.sh docs/sqtracker
sh tools/build_guitar_wasm.sh
sh src/rock/web/build.sh docs/riffs
sh src/trk/web/build.sh docs/pftracker
sh src/scratch/web/build.sh docs/scratch
