#!/bin/sh
set -eu
python3 port/prepare.py
"${CXX_WASM:-em++}" -std=gnu++20 -O3 -ffp-contract=off -fwrapv -Wno-reorder-init-list \
    -Iport/include -Iport/generated -Ivendor -Ivendor/dexed \
    port/bridge.cpp port/storage.cpp port/generated/*.cpp \
    -s MODULARIZE=1 -s EXPORT_ES6=1 -s ENVIRONMENT='web,worker,node' \
    -s EXPORTED_RUNTIME_METHODS='["HEAPF32","HEAPU8","UTF8ToString"]' \
    -s INITIAL_MEMORY=33554432 -s FORCE_FILESYSTEM=1 \
    -o dist/engine/moss.js
