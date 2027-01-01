#pragma once
#include <stdbool.h>
#include <stdint.h>

enum { TOTAL_BITS = 9, TODOS_LIGADOS = (1u << TOTAL_BITS) - 1u };

typedef struct {
    uint16_t palavra;
    unsigned selecionado;
    int extremo_y;  // -1, 0 ou +1. Evita repetir o passo com a alavanca parada.
} Editor;

typedef struct {
    bool estavel, candidato;
    uint32_t desde_ms;
} Botao;

bool nova_pressao(Botao *botao, bool pressionado, uint32_t agora_ms);
void aplicar_botoes(Editor *editor, bool evento_a, bool evento_b);
void aplicar_joystick(Editor *editor, unsigned x, unsigned y);
