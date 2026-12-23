#!/bin/sh
# SQTracker's web build -> build/sqt-web (or $1). Serve it: python3 -m http.server -b 127.0.0.1 -d build/sqt-web 8777
set -e
cd "$(dirname "$0")/../../.."
SDK=${WASI_SDK:-build/wasi/wasi-sdk}
test -x "$SDK/bin/clang" || { echo "wasi-sdk not found at $SDK"; exit 1; }
OUT=${1:-build/sqt-web}
mkdir -p "$OUT/bodies"
"$SDK/bin/clang" --target=wasm32-wasip1 --sysroot="$SDK/share/wasi-sysroot" -O3 -msimd128 -std=c11 -Wall -Isrc -mexec-model=reactor \
  -Wl,--initial-memory=67108864 -Wl,--max-memory=1073741824 \
  src/sqt/sqt_song.c src/sqt/sqt_compile.c src/sqt/sqt_engine.c src/sqt/sqt_demo.c src/sqt/sqt_font.c src/sqt/sqt_ui.c src/sqt/sqt_wasm.c \
  src/host/pf_violin.c src/core/pf_fiddle.c src/core/pf_reverb.c -o "$OUT/sqt.wasm"
cp src/web/perf.js src/sqt/web/index.html src/sqt/web/sqt.js src/sqt/web/sqt-worklet.js src/sqt/web/sqt-render.js "$OUT/"
rm -rf "$OUT/songs" && cp -R src/sqt/songs "$OUT/songs" && find "$OUT/songs" -name "*.md" -delete   # the bundled songs (CC0 / public domain)
python3 - "$OUT/songs" <<'PYEOF'
import json, os, sys
root = sys.argv[1]; tree = {'dirs': {}, 'songs': []}
for dp, dn, fn in os.walk(root):
    rel = os.path.relpath(dp, root); node = tree
    if rel != '.':
        for part in rel.split(os.sep): node = node['dirs'].setdefault(part, {'dirs': {}, 'songs': []})
    for f in sorted(fn):
        if not f.endswith('.sqt'): continue
        title = ''
        with open(os.path.join(dp, f), encoding='utf-8', errors='replace') as h:
            for _ in range(12):
                l = h.readline()
                if l.startswith('title '): title = l[6:].strip(); break
        node['songs'].append({'file': (rel + '/' if rel != '.' else '') + f, 'title': title})
json.dump(tree, open(os.path.join(root, 'index.json'), 'w'))
PYEOF
cp src/sqt/LICENSES.txt "$OUT/"
cp src/sqt/bodies/*.wav src/sqt/bodies/CREDITS.md "$OUT/bodies/"
V=$(date +%s)   # cache-busting: the page, its scripts and the wasm carry the build time
sed -i.bak "s|src=\"sqt.js\"|src=\"sqt.js?v=$V\"|" "$OUT/index.html"
sed -i.bak "s|fetch('sqt.wasm')|fetch('sqt.wasm?v=$V')|; s|addModule('sqt-worklet.js')|addModule('sqt-worklet.js?v=$V')|; s|new Worker('sqt-render.js')|new Worker('sqt-render.js?v=$V')|" "$OUT/sqt.js"
rm -f "$OUT"/*.bak
ls -la "$OUT" "$OUT/bodies"
