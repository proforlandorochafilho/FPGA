#include "seletor.h"
#include "parametros.h"
#include <assert.h>
#include <stdio.h>

static void manter(Seletor *s, bool a, bool b, uint32_t tempo)
{
    atualizar_botoes(s, a, b, tempo);
    atualizar_botoes(s, a, b, tempo + ESTAVEL_MS);
}

int main(void)
{
    Seletor s;
    seletor_iniciar(&s, false);
    assert(s.canal == 0 && compor_saidas(&s) == 0);
    selecionar_canal(&s, 500);
    assert(s.canal == 7);
    selecionar_canal(&s, 700);
    selecionar_canal(&s, 0);
    assert(s.canal == 7);
    selecionar_canal(&s, 701);
    selecionar_canal(&s, 500);
    assert(s.canal == 6);
    selecionar_canal(&s, 3800);
    selecionar_canal(&s, 3600);
    selecionar_canal(&s, 4095);
    assert(s.canal == 7);
    selecionar_canal(&s, 3599);
    selecionar_canal(&s, 3800);
    assert(s.canal == 0);

    // Rebote e transferência enquanto A está pressionado.
    atualizar_botoes(&s, true, false, 0);
    atualizar_botoes(&s, false, false, 5);
    atualizar_botoes(&s, true, false, 10);
    atualizar_botoes(&s, true, false, 29);
    assert(compor_saidas(&s) == 0);
    atualizar_botoes(&s, true, false, 30);
    selecionar_canal(&s, 0);
    assert(compor_saidas(&s) == 128);

    bool visitado[512] = {false};
    for (unsigned i = 0; i < 8; i++) {
        seletor_iniciar(&s, false);
        for (unsigned j = 0; j < i; j++) {
            selecionar_canal(&s, 4095);
            selecionar_canal(&s, 2048);
        }
        assert(s.canal == i);
        visitado[compor_saidas(&s)] = true;
        manter(&s, true, false, 0);
        assert(compor_saidas(&s) == (1u << i));
        visitado[compor_saidas(&s)] = true;
        manter(&s, true, true, 50);
        assert(compor_saidas(&s) == (256u | (1u << i)));
        visitado[compor_saidas(&s)] = true;
        manter(&s, false, true, 100);
        assert(compor_saidas(&s) == 256);
        visitado[compor_saidas(&s)] = true;
        manter(&s, false, false, 150);
        assert(compor_saidas(&s) == (BTN_B_PULSE_MODE ? 0 : 256));
        manter(&s, false, true, 200);
        assert(compor_saidas(&s) == (BTN_B_PULSE_MODE ? 256 : 0));
    }
    unsigned total = 0;
    for (unsigned i = 0; i < 512; i++) total += visitado[i];
    assert(total == 18);

    seletor_iniciar(&s, true);
    manter(&s, false, true, 0);
    assert(compor_saidas(&s) == 0);
    manter(&s, false, false, 50);
    manter(&s, false, true, UINT32_MAX - 9);
    assert(compor_saidas(&s) == 256);
    printf("OK: %s, 18 combinacoes, navegacao, filtro e partida.\n",
           BTN_B_PULSE_MODE ? "PULSE" : "TOGGLE");
}
