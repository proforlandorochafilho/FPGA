#include "filtros.h"
#include "parametros.h"

bool botao_mudou(filtro_botao_t *filtro, bool leitura, uint32_t agora_ms) {
    // Como no projeto original, conte desde a última amostra que ainda
    // concordava com o estado estável. Um rebote reinicia essa contagem.
    if (leitura == filtro->pressionado) {
        filtro->ultima_leitura_estavel_ms = agora_ms;
        return false;
    }
    // A subtração sem sinal continua correta na passagem de UINT32_MAX a zero.
    if (agora_ms - filtro->ultima_leitura_estavel_ms < ESTABILIDADE_MS) {
        return false;
    }
    filtro->pressionado = leitura;
    filtro->ultima_leitura_estavel_ms = agora_ms;
    return true;
}

bool eixo_entrou_em_extremo(regiao_t *regiao, uint16_t amostra) {
    // A passagem direta de um extremo ao outro também gera um evento.
    if (amostra >= ENTRAR_MAX && *regiao != MAXIMO) {
        *regiao = MAXIMO;
        return true;
    }
    if (amostra <= ENTRAR_MIN && *regiao != MINIMO) {
        *regiao = MINIMO;
        return true;
    }
    if ((*regiao == MAXIMO && amostra < REARMAR_MAX) ||
        (*regiao == MINIMO && amostra > REARMAR_MIN)) {
        *regiao = CENTRO;
    }
    return false;
}
