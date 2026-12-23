#!/bin/bash
set -euo pipefail
cd "$(dirname "$0")/.."
tmp=$(mktemp -d)
trap 'rm -rf "$tmp"' EXIT
extra=()
if [[ ${SANITIZAR:-0} == 1 ]]; then
  extra=(-g -fsanitize=address,undefined -fno-omit-frame-pointer -no-pie)
  export UBSAN_OPTIONS=halt_on_error=1
fi
gcc "${extra[@]}" -std=c11 -O1 -Wall -Wextra -Werror -Wno-format-truncation \
  -DBLE_LINK_ONLY=0 -DBLE_BOND_TEST=1 -DBLE_PAIR_TEST=1 -DBLE_STATE_PROBE=1 \
  -DBLE_LINK_PROBE_MS=5000 -DBLE_SMP=1 '-DBLE_TARGET_MAC="06:05:04:03:42:A5"' \
  -Itestes/duble_enlace -Itestes/duble -Iinc src/central.c src/seguranca_ble.c \
  src/ble_data.c src/scan_ble.c src/gatt_inventario.c src/bateria.c testes/teste_vinculo.c \
  -o "$tmp/vinculo"
"$tmp/vinculo" | tee "$tmp/log"
[[ $(grep -c '^\[AUTH\] SOLICITA MATERIAL USB ' "$tmp/log") -eq 2 ]]
echo 'OK - somente vinculo SC confirmado ou re-encriptacao SC valida liberaram GATT e janela USB.'
