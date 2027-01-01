#include "joystick.h"
#include "parametros.h"
#include "FreeRTOS.h"
#include "task.h"
#include "hardware/adc.h"
#include "hardware/dma.h"
#include "hardware/irq.h"

enum { EIXO_X = 0, EIXO_Y = 1 };
static unsigned canal;
static TaskHandle_t leitor;
static dma_channel_config configuracao;
static volatile uint16_t amostras[AMOSTRAS_POR_EIXO];

static void ao_concluir_dma(void)
{
    if (!dma_channel_get_irq1_status(canal)) return;
    adc_run(false);
    dma_channel_acknowledge_irq1(canal);
    BaseType_t acordar = pdFALSE;
    vTaskNotifyGiveFromISR(leitor, &acordar);
    portYIELD_FROM_ISR(acordar);
}

void joystick_iniciar(void)
{
    leitor = xTaskGetCurrentTaskHandle();
    adc_init();
    adc_gpio_init(26 + EIXO_X);
    adc_gpio_init(26 + EIXO_Y);
    adc_fifo_setup(true, true, 1, false, false);

    // Os eixos usam o mesmo ADC em sequência. Um único canal DMA basta.
    canal = dma_claim_unused_channel(true);
    configuracao = dma_channel_get_default_config(canal);
    channel_config_set_transfer_data_size(&configuracao, DMA_SIZE_16);
    channel_config_set_read_increment(&configuracao, false);
    channel_config_set_write_increment(&configuracao, true);
    channel_config_set_dreq(&configuracao, DREQ_ADC);
    irq_set_exclusive_handler(DMA_IRQ_1, ao_concluir_dma);
    dma_channel_set_irq1_enabled(canal, true);
    irq_set_enabled(DMA_IRQ_1, true);
}

static unsigned ler_media(unsigned eixo)
{
    adc_fifo_drain();
    adc_select_input(eixo);
    dma_channel_configure(canal, &configuracao, amostras, &adc_hw->fifo,
                          AMOSTRAS_POR_EIXO, true);
    adc_run(true);
    ulTaskNotifyTake(pdTRUE, portMAX_DELAY);

    unsigned soma = 0;
    for (unsigned i = 0; i < AMOSTRAS_POR_EIXO; i++) soma += amostras[i];
    return soma / AMOSTRAS_POR_EIXO;
}

void joystick_ler(unsigned *x, unsigned *y)
{
    *y = ler_media(EIXO_Y);
    *x = ler_media(EIXO_X);
}
