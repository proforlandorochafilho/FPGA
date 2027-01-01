#include "editor.h"
#include "parametros.h"

bool nova_pressao(Botao *b, bool pressionado, uint32_t agora_ms)
{
    if (pressionado != b->candidato) {
        b->candidato = pressionado;
        b->desde_ms = agora_ms;
    }
    // A subtração sem sinal também funciona quando o contador volta a zero.
    if (b->estavel == b->candidato || agora_ms - b->desde_ms < ESTAVEL_MS)
        return false;
    b->estavel = b->candidato;
    return b->estavel;
}

void aplicar_botoes(Editor *e, bool evento_a, bool evento_b)
{
    if (evento_a) e->palavra = 0;
    else if (evento_b) e->palavra = TODOS_LIGADOS;
}

void aplicar_joystick(Editor *e, unsigned x, unsigned y)
{
    // Primeiro navegue. Uma diagonal escreve na posição recém-selecionada.
    if (y >= Y_MAXIMO && e->extremo_y != 1) {
        e->selecionado = (e->selecionado + 1) % TOTAL_BITS;
        e->extremo_y = 1;
    } else if (y <= Y_MINIMO && e->extremo_y != -1) {
        e->selecionado = (e->selecionado + TOTAL_BITS - 1) % TOTAL_BITS;
        e->extremo_y = -1;
    } else if ((e->extremo_y == 1 && y < Y_REARME_SUPERIOR) ||
               (e->extremo_y == -1 && y > Y_REARME_INFERIOR)) {
        e->extremo_y = 0;
    }

    unsigned mascara = 1u << e->selecionado;
    if (x >= X_LIGAR_A_PARTIR) e->palavra |= mascara;
    else if (x < X_ZERAR_ABAIXO) e->palavra &= ~mascara;
}
