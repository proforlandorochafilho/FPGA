#pragma once
#include <stdbool.h>
#include <stdint.h>

enum { CANAIS = 8, BIT_AUXILIAR = 8, TOTAL_BITS = 9 };

typedef struct {
    bool candidato, pressionado;
    uint32_t desde_ms;
} Botao;

typedef struct {
    unsigned canal;
    int extremo_y;  // -1, 0 ou +1. Retorna a zero ao rearmar a direção.
    Botao a, b;
    bool auxiliar;
} Seletor;

// A seleção inicial é B0. B pressionado na partida exige soltura e nova pressão.
void seletor_iniciar(Seletor *s, bool b_na_partida);
void selecionar_canal(Seletor *s, unsigned y);
void atualizar_botoes(Seletor *s, bool a, bool b, uint32_t agora_ms);
uint16_t compor_saidas(const Seletor *s);
