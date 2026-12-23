#!/bin/bash
set -euo pipefail
cd "$(dirname "$0")/.."
tmp=$(mktemp -d)
trap 'rm -rf "$tmp"' EXIT
gcc -std=c11 -Wall -Wextra -Werror -Iinc src/ble_data.c src/scan_ble.c testes/teste_dados.c -o "$tmp/dados"
"$tmp/dados"
for modo in 0 1; do
  for probe in 0 1; do
    echo "=== START_CANONICAL=$modo BLE_STATE_PROBE=$probe ==="
    gcc -std=c11 -Wall -Wextra -Werror -DBLE_XIAOMI_START_CANONICAL="$modo" -DBLE_STATE_PROBE="$probe" -Itestes/duble_xiaomi -Itestes/duble -Iinc src/xiaomi_frame.c src/xiaomi_auth.c src/xiaomi_aes.c src/xiaomi_ble.c testes/teste_xiaomi.c -o "$tmp/xiaomi"
    "$tmp/xiaomi"
  done
done
