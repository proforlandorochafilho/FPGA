#include <assert.h>
#include <stdio.h>
#include "editor.h"

int main(void)
{
    for (unsigned palavra = 0; palavra < 512; palavra++) {
        for (unsigned i = 0; i < 9; i++) {
            Editor e = {.palavra = palavra, .selecionado = i};
            aplicar_joystick(&e, 500, 2048);
            aplicar_joystick(&e, 3799, 2048);
            assert(e.palavra == palavra && e.selecionado == i);
            aplicar_joystick(&e, 3800, 2048);
            assert(e.palavra == (palavra | (1u << i)));
            aplicar_joystick(&e, 499, 2048);
            assert(e.palavra == (palavra & ~(1u << i)));
            aplicar_botoes(&e, false, true);
            assert(e.palavra == 511);
            aplicar_botoes(&e, true, true);
            assert(!e.palavra && e.selecionado == i);
        }
    }

    Editor e = {0};
    aplicar_joystick(&e, 3800, 500);
    assert(e.selecionado == 8 && e.palavra == 256);
    aplicar_joystick(&e, 2048, 700);
    aplicar_joystick(&e, 2048, 0);
    assert(e.selecionado == 8);
    aplicar_joystick(&e, 2048, 701);
    aplicar_joystick(&e, 2048, 500);
    assert(e.selecionado == 7);
    aplicar_joystick(&e, 2048, 3800);
    aplicar_joystick(&e, 2048, 3600);
    aplicar_joystick(&e, 2048, 4095);
    assert(e.selecionado == 8);
    aplicar_joystick(&e, 2048, 3599);
    aplicar_joystick(&e, 3800, 3800);
    assert(e.selecionado == 0 && e.palavra == 257);

    Botao b = {0};
    assert(!nova_pressao(&b, true, 5));
    assert(!nova_pressao(&b, false, 10));
    assert(!nova_pressao(&b, true, 15));
    assert(!nova_pressao(&b, true, 34));
    assert(nova_pressao(&b, true, 35));
    assert(!nova_pressao(&b, true, 100));
    assert(!nova_pressao(&b, false, 105));
    assert(!nova_pressao(&b, false, 125));
    assert(!nova_pressao(&b, true, UINT32_MAX - 9));
    assert(nova_pressao(&b, true, 10));
    puts("OK: 512 palavras x 9 bits, limites, histerese, botoes e retorno do contador.");
}
