#include "aplicacao.h"
#include "placa.h"
#include "pico/stdlib.h"

int main(void)
{
    placa_iniciar();
    stdio_init_all();
    aplicacao_iniciar();
    panic("Escalonador interrompido");
}
