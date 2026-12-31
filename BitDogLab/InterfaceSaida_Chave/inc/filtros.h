#ifndef INTERFACE_FILTROS_H
#define INTERFACE_FILTROS_H

#include <stdbool.h>
#include <stdint.h>

// Uma instância por botão. Os tempos usam milissegundos sem sinal.
typedef struct {
    bool pressionado;
    uint32_t ultima_leitura_estavel_ms;
} filtro_botao_t;

// Retorna true uma única vez por mudança aceita, na pressão e na soltura.
bool botao_mudou(filtro_botao_t *filtro, bool leitura, uint32_t agora_ms);

typedef enum { CENTRO, MINIMO, MAXIMO } regiao_t;

// Atualiza a região e devolve true somente na entrada em MINIMO ou MAXIMO.
bool eixo_entrou_em_extremo(regiao_t *regiao, uint16_t amostra);

#endif
