#!/bin/bash
set -euo pipefail
cd "$(dirname "$0")/.."
tmp=$(mktemp -d)
trap 'rm -rf "$tmp"' EXIT
gcc -std=c11 -Wall -Wextra -Werror -Iinc src/ble_data.c src/scan_ble.c testes/teste_dados.c -o "$tmp/dados"
"$tmp/dados"
d="${PICO_SDK_PATH:?Defina PICO_SDK_PATH}/lib/btstack/src"
args=()
for nome in init discover_primary_services discover_characteristics_for_service read_value_of_characteristic; do
    args+=("-Wl,--wrap=gatt_client_$nome")
done
for modo in 0 1 inventario; do
    extra=()
    parear="$modo"
    if [[ $modo == inventario ]]; then
        parear=0
        extra=(-DBLE_INVENTARIO=1 src/hrs.c
            -Wl,--wrap=gatt_client_listen_for_characteristic_value_updates
            -Wl,--wrap=gatt_client_stop_listening_for_characteristic_value_updates
            -Wl,--wrap=gatt_client_write_client_characteristic_configuration)
    fi
    gcc -std=c11 -O1 -ffunction-sections -fdata-sections -DENABLE_BLE -DBLE_SMP=0 -DBLE_LINK_PROBE_MS=5000 -DBLE_PAIR_TEST="$parear" "${extra[@]}" \
        -Iinc -Itestes/duble -I"$d" src/central.c src/ble_data.c src/scan_ble.c src/seguranca_ble.c src/gatt_inventario.c src/bateria.c testes/teste_central.c \
        "$d/btstack_util.c" "$d/ble/gatt_client.c" -Wl,--gc-sections "${args[@]}" -o "$tmp/central"
    echo "=== TESTE SIMULADO CASO=$modo ==="
    "$tmp/central"
done
