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
  -DTESTE_V17=1 -DBLE_AUTONOMO=1 -DBLE_MONITOR=1 -DBLE_LINK_ONLY=0 -DBLE_BOND_TEST=1 -DBLE_PAIR_TEST=1 -DBLE_STATE_PROBE=0 \
  -DBLE_LINK_PROBE_MS=5000 -DBLE_SMP=1 \
  -Itestes/duble_enlace -Itestes/duble -Iinc src/{central,seguranca_ble,ble_data,scan_ble,gatt_inventario,bateria}.c \
  src/xiaomi_{frame,auth,aes,ble}.c src/visor.c src/ssd1306_text.c testes/teste_autonomo.c -o "$tmp/monitor"
"$tmp/monitor" > "$tmp/log"
if grep -Fq 'SOLICITA MATERIAL USB' "$tmp/log"; then
  echo 'Pedido USB indevido no modo autonomo.' >&2
  exit 1
fi
grep '^OK -' "$tmp/log"
