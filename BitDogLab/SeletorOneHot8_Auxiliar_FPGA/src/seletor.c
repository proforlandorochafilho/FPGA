#include "seletor.h"
#include "parametros.h"

void seletor_iniciar(Seletor *s, bool b_na_partida)
{
    *s = (Seletor){0};
    s->b.candidato = s->b.pressionado = b_na_partida;
}

void selecionar_canal(Seletor *s, unsigned y)
{
    if (y >= Y_MAXIMO && s->extremo_y != 1) {
        s->canal = (s->canal + 1) % CANAIS;
        s->extremo_y = 1;
    } else if (y <= Y_MINIMO && s->extremo_y != -1) {
        s->canal = (s->canal + CANAIS - 1) % CANAIS;
        s->extremo_y = -1;
    } else if ((s->extremo_y == 1 && y < Y_REARME_SUPERIOR) ||
               (s->extremo_y == -1 && y > Y_REARME_INFERIOR)) {
        s->extremo_y = 0;
    }
}

// Retorna verdadeiro uma vez por mudança confirmada, inclusive na soltura.
static bool mudou_estado(Botao *botao, bool leitura, uint32_t agora_ms)
{
    if (leitura != botao->candidato) {
        botao->candidato = leitura;
        botao->desde_ms = agora_ms;
    }
    if (leitura == botao->pressionado || agora_ms - botao->desde_ms < ESTAVEL_MS)
        return false;
    botao->pressionado = leitura;
    return true;
}

void atualizar_botoes(Seletor *s, bool a, bool b, uint32_t agora_ms)
{
    mudou_estado(&s->a, a, agora_ms);
    if (mudou_estado(&s->b, b, agora_ms)) {
        if (BTN_B_PULSE_MODE) s->auxiliar = s->b.pressionado;
        else if (s->b.pressionado) s->auxiliar = !s->auxiliar;
    }
}

uint16_t compor_saidas(const Seletor *s)
{
    // Recalcular o grupo a cada ciclo impede acumular canais ligados.
    unsigned grupo = s->a.pressionado ? (1u << s->canal) : 0u;
    unsigned auxiliar = s->auxiliar ? (1u << BIT_AUXILIAR) : 0u;
    return (uint16_t)(grupo | auxiliar);
}
