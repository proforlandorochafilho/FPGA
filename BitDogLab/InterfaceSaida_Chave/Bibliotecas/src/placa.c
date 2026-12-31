#include "placa.h"
#include "hardware/gpio.h"
#include "hardware/structs/sio.h"

// Mapas físicos das entradas e das saídas. O OLED reutiliza a ordem abaixo.
static const uint pino_botao[] = {
    [CHAVE_A] = 5, [CHAVE_B] = 6, [CHAVE_CLIQUE] = 22
};
static const uint pino_chave[TOTAL_CHAVES] = {
    [CHAVE_A] = 18, [CHAVE_B] = 19, [CHAVE_CLIQUE] = 20,
    [CHAVE_X_MAX] = 4, [CHAVE_X_MIN] = 9,
    [CHAVE_Y_MAX] = 8, [CHAVE_Y_MIN] = 16
};
static const uint pino_onda[] = { [ONDA_GP17] = 17, [ONDA_GP28] = 28 };
enum { LED_VERMELHO = 13, LED_VERDE = 11, LED_AZUL = 12 };

static void iniciar_saida_baixa(uint pino) {
    gpio_init(pino);
    gpio_disable_pulls(pino);
    gpio_put(pino, false);
    gpio_set_dir(pino, GPIO_OUT);
}

void placa_inicializar(void) {
    for (unsigned i = 0; i < sizeof pino_botao / sizeof pino_botao[0]; ++i) {
        gpio_init(pino_botao[i]);
        gpio_set_dir(pino_botao[i], GPIO_IN);
        gpio_pull_up(pino_botao[i]);
    }
    for (unsigned i = 0; i < TOTAL_CHAVES; ++i) {
        iniciar_saida_baixa(pino_chave[i]);
    }
    iniciar_saida_baixa(pino_onda[ONDA_GP17]);
    iniciar_saida_baixa(pino_onda[ONDA_GP28]);
    iniciar_saida_baixa(LED_VERMELHO);
    iniciar_saida_baixa(LED_VERDE);
    iniciar_saida_baixa(LED_AZUL);
}

bool placa_botao_pressionado(chave_t chave) {
    if ((unsigned)chave >= sizeof pino_botao / sizeof pino_botao[0]) {
        return false; // As quatro extremidades são lidas pelo ADC.
    }
    return !gpio_get(pino_botao[chave]); // Contato fechado liga a entrada ao GND.
}

void placa_escrever_chave(chave_t chave, bool nivel) {
    gpio_put(pino_chave[chave], nivel);
}

void placa_inverter_chave(chave_t chave) {
    gpio_xor_mask(1u << pino_chave[chave]);
}

uint8_t placa_ler_chaves(void) {
    // Uma leitura do registrador de saída fornece um retrato dos sete
    // comandos no mesmo instante, mesmo que o outro núcleo comute um pino.
    const uint32_t niveis = sio_hw->gpio_out;
    uint8_t estados = 0;
    for (unsigned i = 0; i < TOTAL_CHAVES; ++i) {
        if (niveis & (1u << pino_chave[i])) {
            estados |= (uint8_t)(1u << i);
        }
    }
    return estados;
}

void placa_escrever_onda(onda_t onda, bool nivel) {
    // Somente a tarefa de GP17 escreve no LED. A máscara atualiza os dois
    // pinos juntos sem interferir na outra onda ou nas sete chaves.
    uint32_t mascara = 1u << pino_onda[onda];
    if (onda == ONDA_GP17) {
        mascara |= 1u << LED_AZUL;
    }
    gpio_put_masked(mascara, nivel ? mascara : 0);
}
