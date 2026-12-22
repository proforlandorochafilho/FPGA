#!/usr/bin/env bash
set -eu
cd "$(dirname "$0")/.."
tmp=$(mktemp -d)
trap 'rm -rf "$tmp"' EXIT
cc -std=c11 -O2 -Wall -Wextra -Werror -Iinc src/controle_rgb.c testes/teste_controle.c -o "$tmp/controle"
"$tmp/controle"
cc -std=c11 -O2 -Wall -Wextra -Werror -fsanitize=undefined -Iinc src/controle_rgb.c src/protocolo.c testes/teste_protocolo.c -o "$tmp/protocolo"
"$tmp/protocolo"
for role in 1 2; do
    cc -std=c11 -O2 -Wall -Wextra -Werror -fsanitize=undefined -DRGB_ROLE=$role -Iinc -Itestes/duble \
        src/radio.c src/protocolo.c src/controle_rgb.c testes/teste_radio.c -o "$tmp/radio$role"
    "$tmp/radio$role"
done
