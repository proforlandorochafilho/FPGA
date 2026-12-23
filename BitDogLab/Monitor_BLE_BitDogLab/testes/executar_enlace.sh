#!/bin/bash
set -euo pipefail
cd "$(dirname "$0")/.."
tmp=$(mktemp -d)
trap 'rm -rf "$tmp"' EXIT
# Para verificar os acessos à memória no host, use SANITIZAR=1.
extra=()
if [[ ${SANITIZAR:-0} == 1 ]]; then
  extra=(-g -fsanitize=address,undefined -fno-omit-frame-pointer -no-pie)
  export UBSAN_OPTIONS=halt_on_error=1
fi
# O display trunca linhas longas em snprintf, com limite de 16 caracteres.
gcc "${extra[@]}" -std=c11 -O1 -Wall -Wextra -Werror -Wno-format-truncation -DBLE_LINK_ONLY=1 -DBLE_STATE_PROBE=1 \
  -DBLE_PAIR_TEST=0 -DBLE_LINK_PROBE_MS=5000 -DBLE_SMP=1 '-DBLE_TARGET_MAC="06:05:04:03:42:A5"' \
  -Itestes/duble_enlace -Itestes/duble -Iinc src/central.c src/ble_data.c src/scan_ble.c \
  src/gatt_inventario.c src/bateria.c testes/teste_enlace.c -o "$tmp/enlace"
"$tmp/enlace" | tee "$tmp/log"
if grep -Eq 'SOLICITA MATERIAL USB|BUSCA SERVICOS|SEGURANCA BLE' "$tmp/log"; then
  echo 'Atividade inesperada durante o teste de enlace' >&2
  exit 1
fi

# Cada tentativa deve ter exatamente um resultado mesmo após repetir a tela.
[[ $(grep -c '^\[LINK\] RESULTADO=' "$tmp/log") -eq 4 ]]
grep -Fq '[LINK] RESULTADO=QUEDA N=1 PERFIL=A MOTIVO=3E DURACAO_MS=345' "$tmp/log"
grep -Fq '[LINK] RESULTADO=ESTAVEL N=2 PERFIL=B DURACAO_MS=5000 FIM_LOCAL=SIM' "$tmp/log"
grep -Fq '[LINK] RESULTADO=QUEDA N=3 PERFIL=B MOTIVO=3E DURACAO_MS=380' "$tmp/log"
grep -Fq '[LINK] RESULTADO=ESTAVEL N=4 PERFIL=A DURACAO_MS=5000 FIM_LOCAL=SIM' "$tmp/log"
echo 'OK - ABBA, filtro por MAC e anuncio, 3E antes de GATT, 4999/5000 ms, sem USB privado ou pareamento.'
