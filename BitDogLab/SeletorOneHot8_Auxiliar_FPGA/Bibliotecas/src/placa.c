#include "placa.h"
#include "seletor.h"
#include "hardware/gpio.h"

enum { BOTAO_A = 5, BOTAO_B = 6, VERMELHO = 13 };
static const unsigned pinos[] = {18, 19, 20, 4, 9, 8, 16, 17, 28}; // B0 até B8
_Static_assert(sizeof pinos / sizeof *pinos == TOTAL_BITS, "Confira o barramento");
static uint32_t mascara_saidas;

static void preparar_saida(unsigned pino)
{
    gpio_init(pino);
    gpio_disable_pulls(pino);
    gpio_put(pino, false);
    gpio_set_dir(pino, GPIO_OUT);
}

void placa_iniciar(void)
{
    gpio_init(BOTAO_A);
    gpio_init(BOTAO_B);
    gpio_pull_up(BOTAO_A);
    gpio_pull_up(BOTAO_B);
    preparar_saida(11);
    preparar_saida(12);
    preparar_saida(VERMELHO);
    for (unsigned i = 0; i < TOTAL_BITS; i++) {
        preparar_saida(pinos[i]);
        mascara_saidas |= 1u << pinos[i];
    }
}

bool botao_a_pressionado(void) { return !gpio_get(BOTAO_A); }
bool botao_b_pressionado(void) { return !gpio_get(BOTAO_B); }
void led_vermelho_definir(bool ligado) { gpio_put(VERMELHO, ligado); }

void barramento_escrever(uint16_t palavra)
{
    uint32_t niveis = 0;
    for (unsigned i = 0; i < TOTAL_BITS; i++)
        if (palavra & (1u << i)) niveis |= 1u << pinos[i];
    // Uma atualização mascarada preserva os GPIOs alheios ao barramento.
    gpio_put_masked(mascara_saidas, niveis);
}
