#include "joystick.h"

#include "FreeRTOS.h"
#include "task.h"
#include "hardware/adc.h"
#include "hardware/dma.h"
#include "hardware/irq.h"

enum { AMOSTRAS_POR_EIXO = 3 };

typedef struct {
    uint gpio;
    uint entrada_adc;
    uint canal_dma;
} conexao_t;

// Os nomes X e Y seguem a pinagem do projeto original.
static const conexao_t conexoes[] = {
    [EIXO_X] = { .gpio = 26, .entrada_adc = 0, .canal_dma = 1 },
    [EIXO_Y] = { .gpio = 27, .entrada_adc = 1, .canal_dma = 2 }
};

// Há apenas um conversor. X e Y usam o mesmo buffer em momentos diferentes.
static volatile uint16_t amostras[AMOSTRAS_POR_EIXO];
static TaskHandle_t tarefa_notificada;

static void ao_concluir_dma(void) {
    for (uint i = 0; i < count_of(conexoes); ++i) {
        uint canal = conexoes[i].canal_dma;
        if (dma_channel_get_irq1_status(canal)) {
            adc_run(false);
            dma_channel_acknowledge_irq1(canal);

            BaseType_t acordou = pdFALSE;
            vTaskNotifyGiveFromISR(tarefa_notificada, &acordou);
            portYIELD_FROM_ISR(acordou);
            return; // Só o canal da leitura atual está habilitado na IRQ.
        }
    }
}

void joystick_inicializar(void) {
    tarefa_notificada = xTaskGetCurrentTaskHandle();
    adc_init();
    for (uint i = 0; i < count_of(conexoes); ++i) {
        adc_gpio_init(conexoes[i].gpio);
        dma_channel_claim(conexoes[i].canal_dma);
    }

    // Um resultado na FIFO já solicita uma transferência de 16 bits.
    // Os 12 bits da amostra permanecem intactos, sem deslocamento.
    adc_fifo_setup(true, true, 1, false, false);
    irq_set_exclusive_handler(DMA_IRQ_1, ao_concluir_dma);
    irq_set_enabled(DMA_IRQ_1, true);
}

bool joystick_ler_eixo(eixo_t eixo, uint16_t *media, uint32_t limite_ms) {
    if ((eixo != EIXO_X && eixo != EIXO_Y) || !media || !limite_ms ||
        xTaskGetCurrentTaskHandle() != tarefa_notificada) {
        return false;
    }

    const uint canal = conexoes[eixo].canal_dma;
    adc_select_input(conexoes[eixo].entrada_adc);
    dma_channel_config config = dma_channel_get_default_config(canal);
    channel_config_set_transfer_data_size(&config, DMA_SIZE_16);
    channel_config_set_read_increment(&config, false); // Origem fixa na FIFO.
    channel_config_set_write_increment(&config, true); // Próxima posição em RAM.
    channel_config_set_dreq(&config, DREQ_ADC);

    // Arme o DMA antes de iniciar a primeira conversão.
    dma_channel_acknowledge_irq1(canal);
    dma_channel_set_irq1_enabled(canal, true);
    dma_channel_configure(canal, &config, amostras, &adc_hw->fifo, AMOSTRAS_POR_EIXO, true);
    adc_run(true);
    bool concluiu = ulTaskNotifyTake(pdTRUE, pdMS_TO_TICKS(limite_ms)) != 0;

    // Se a IRQ chegou junto com o vencimento do prazo, descarte o aviso
    // tardio. O canal fica mascarado durante o aborto (errata RP2040-E13).
    dma_channel_set_irq1_enabled(canal, false);
    adc_run(false);
    if (!concluiu) {
        dma_channel_abort(canal);
        dma_channel_acknowledge_irq1(canal);
        (void)ulTaskNotifyTake(pdTRUE, 0);
    }
    // O SDK aguarda o fim da conversão em curso e descarta as sobras.
    adc_fifo_drain();
    if (!concluiu) {
        return false;
    }

    uint32_t soma = 0;
    for (uint i = 0; i < AMOSTRAS_POR_EIXO; ++i) {
        soma += amostras[i];
    }
    *media = (uint16_t)(soma / AMOSTRAS_POR_EIXO);
    return true;
}
