#!/usr/bin/env bash
# Builds engine/vn_wasm.cpp -> web/vn_engine.wasm, regenerates web/params.js,
# then bundles everything into dist/VirtualNeon.html (single self-contained file).
# Needs: clang + wasm-ld (LLVM 15+), python3.
set -e
cd "$(dirname "$0")/.."
clang++ --target=wasm32 -std=c++17 -O3 -nostdlib -fno-exceptions -fno-rtti -fno-threadsafe-statics \
  -Wl,--no-entry -Wl,--initial-memory=33554432 -Wl,-z,stack-size=1048576 -Wl,--strip-all \
  -o web/vn_engine.wasm engine/vn_wasm.cpp
echo "wasm: $(wc -c < web/vn_engine.wasm) bytes"
python3 tools/gen_params.py
python3 tools/bundle.py
