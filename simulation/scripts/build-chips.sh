#!/usr/bin/env sh
set -eu
cd "$(dirname "$0")/.."
: "${WASI_SDK_PATH:?Set WASI_SDK_PATH to the extracted WASI SDK}"
for chip in tca8418 epaper; do
    "$WASI_SDK_PATH/bin/clang" --target=wasm32-wasip1 -O2 -nostartfiles \
        -Wl,--import-memory -Wl,--export-table -Wl,--no-entry \
        -Wall -Wextra -Werror -Wno-unused-function -I main \
        -o "chips/$chip.chip.wasm" "chips/$chip.c"
done
