#!/bin/bash
set -euo pipefail
cd "$(dirname "$0")/.."
d="${PICO_SDK_PATH:?Defina PICO_SDK_PATH}/lib/btstack/src"
tmp=$(mktemp -d)
trap 'rm -rf "$tmp"' EXIT
extra=()
if [[ ${SANITIZAR:-0} == 1 ]]; then
    extra=(-g -fsanitize=address,undefined -fno-omit-frame-pointer -no-pie)
    export UBSAN_OPTIONS=halt_on_error=1
    export ASAN_OPTIONS="${ASAN_OPTIONS:-detect_leaks=0}"
fi
gcc "${extra[@]}" -std=c11 -O1 -Wall -Wextra -Werror -ffunction-sections -fdata-sections \
    -DENABLE_BLE -Iinc -Itestes/duble -I"$d" \
    src/hrs.c src/ble_data.c src/gatt_inventario.c testes/teste_hrs.c \
    "$d/btstack_util.c" -Wl,--gc-sections -o "$tmp/hrs"
"$tmp/hrs"
