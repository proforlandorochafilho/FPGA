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
gcc "${extra[@]}" -std=c11 -O2 -Wall -Wextra -Werror -pedantic -DCRED_TESTE_HOST \
    -Iinc -Itestes/duble_credencial src/credencial.c testes/teste_credencial.c -o "$tmp/credencial"
"$tmp/credencial"
