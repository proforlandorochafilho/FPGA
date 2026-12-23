#!/bin/bash
set -euo pipefail
cd "$(dirname "$0")/.."
tmp=$(mktemp -d)
trap 'rm -rf "$tmp"' EXIT
extra=()
if [[ ${SANITIZAR:-0} == 1 ]]; then
    extra=(-g -fsanitize=address,undefined -fno-omit-frame-pointer -no-pie)
    export UBSAN_OPTIONS=halt_on_error=1
    export ASAN_OPTIONS="${ASAN_OPTIONS:-detect_leaks=0}"
fi
gcc "${extra[@]}" -std=c11 -O2 -Wall -Wextra -Werror -Iinc \
    src/visor.c src/ssd1306_text.c testes/teste_visor.c -o "$tmp/visor"
"$tmp/visor"
