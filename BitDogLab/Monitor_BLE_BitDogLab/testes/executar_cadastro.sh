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
    -Iinc -Itestes/duble_credencial -Itestes/duble src/credencial.c src/cadastro.c testes/teste_cadastro.c -o "$tmp/cadastro"
"$tmp/cadastro" > "$tmp/log"
grep -Fxq '[V18] GRAVADO' "$tmp/log"
grep -Fxq '[V18] APAGADO' "$tmp/log"
grep -Fxq '[V18] ENVIE CHAVE 0605040342A5' "$tmp/log"
if grep -qi '00010203' "$tmp/log"; then exit 1; fi
grep '^OK -' "$tmp/log"
