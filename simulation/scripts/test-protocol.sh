#!/usr/bin/env sh
set -eu
cd "$(dirname "$0")/.."
: "${WASI_SDK_PATH:?Set WASI_SDK_PATH to the extracted WASI SDK}"
output=${1:-build/host-test}
mkdir -p "$output"
scripts/build-chips.sh
"$WASI_SDK_PATH/bin/clang" --target=wasm32-wasip1 -O2 -nostartfiles \
    -Wl,--import-memory -Wl,--no-entry -Wall -Wextra -Werror -I main \
    -o "$output/demo.wasm" tests/wasm-demo.c main/demo.c
node tests/protocol.mjs "$output"
