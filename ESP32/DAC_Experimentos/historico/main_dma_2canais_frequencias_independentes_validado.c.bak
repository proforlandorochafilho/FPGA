#include <stdio.h>
#include <stdint.h>
#include <math.h>

#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "driver/dac_continuous.h"
#include "esp_err.h"
#include "sdkconfig.h"

// ==================================================
// CONFIGURACAO GERAL DO DMA
// ==================================================

#define TAXA_POR_CANAL 256000
#define NUM_CANAIS 2

#define TAXA_TOTAL_DMA \
    (TAXA_POR_CANAL * NUM_CANAIS)

#define MAX_AMOSTRAS_CANAL 1024

#define PI 3.14159265358979323846

// ==================================================
// PARAMETROS INDEPENDENTES - DAC1
// ==================================================

#define DAC1_FREQUENCIA_HZ 1000
#define DAC1_AMPLITUDE 1.15f
#define DAC1_TENSAO_CENTRAL 1.65f
#define DAC1_FASE_GRAUS 0.0f

// Calibracao experimental DAC1

#define DAC1_OFFSET 0.070f
#define DAC1_GANHO 0.01205098f

// ==================================================
// PARAMETROS INDEPENDENTES - DAC2
// ==================================================

#define DAC2_FREQUENCIA_HZ 2000
#define DAC2_AMPLITUDE 1.15f
#define DAC2_TENSAO_CENTRAL 1.65f
#define DAC2_FASE_GRAUS 90.0f

// Calibracao experimental DAC2

#define DAC2_OFFSET 0.066f
#define DAC2_GANHO 0.01199608f

// ==================================================
// VERIFICACAO DO ALINHAMENTO DMA
// ==================================================

#if !CONFIG_DAC_DMA_AUTO_16BIT_ALIGN
#error "Habilite CONFIG_DAC_DMA_AUTO_16BIT_ALIGN"
#endif

// ==================================================
// BUFFER DMA
// ==================================================

static uint8_t buffer_dma[MAX_AMOSTRAS_CANAL * NUM_CANAIS];

static dac_continuous_handle_t dac_handle = NULL;

static uint32_t amostras_buffer = 0;

// ==================================================
// MAXIMO DIVISOR COMUM
// ==================================================

static uint32_t mdc(uint32_t a, uint32_t b)
{
    while (b != 0)
    {
        uint32_t resto = a % b;

        a = b;
        b = resto;
    }

    return a;
}

// ==================================================
// CALCULAR TAMANHO DO BUFFER COMUM
// ==================================================

static uint32_t calcular_buffer(void)
{
    uint32_t divisor = mdc(
        TAXA_POR_CANAL,
        mdc(
            DAC1_FREQUENCIA_HZ,
            DAC2_FREQUENCIA_HZ));

    return TAXA_POR_CANAL / divisor;
}

// ==================================================
// CONVERSAO DE TENSAO PARA CODIGO DIGITAL
// ==================================================

static uint8_t tensao_para_dac(
    float tensao,
    float offset,
    float ganho)
{
    int codigo = (int)roundf(
        (tensao - offset) / ganho);

    if (codigo < 0)
        codigo = 0;

    if (codigo > 255)
        codigo = 255;

    return (uint8_t)codigo;
}

// ==================================================
// GERACAO INDEPENDENTE DOS DOIS SINAIS
// ==================================================

static void gerar_sinais(void)
{
    double fase1 =
        DAC1_FASE_GRAUS * PI / 180.0;

    double fase2 =
        DAC2_FASE_GRAUS * PI / 180.0;

    for (uint32_t i = 0; i < amostras_buffer; i++)
    {
        double tempo =
            (double)i / TAXA_POR_CANAL;

        double angulo1 =
            2.0 * PI *
                DAC1_FREQUENCIA_HZ * tempo +
            fase1;

        double angulo2 =
            2.0 * PI *
                DAC2_FREQUENCIA_HZ * tempo +
            fase2;

        float tensao1 =
            DAC1_TENSAO_CENTRAL +
            DAC1_AMPLITUDE * sin(angulo1);

        float tensao2 =
            DAC2_TENSAO_CENTRAL +
            DAC2_AMPLITUDE * sin(angulo2);

        // DAC1: indices pares

        buffer_dma[2 * i] =
            tensao_para_dac(
                tensao1,
                DAC1_OFFSET,
                DAC1_GANHO);

        // DAC2: indices impares

        buffer_dma[2 * i + 1] =
            tensao_para_dac(
                tensao2,
                DAC2_OFFSET,
                DAC2_GANHO);
    }
}

// ==================================================
// PROGRAMA PRINCIPAL
// ==================================================

void app_main(void)
{
    amostras_buffer = calcular_buffer();

    if (amostras_buffer > MAX_AMOSTRAS_CANAL)
    {
        printf("ERRO: BUFFER INSUFICIENTE\n");

        printf("Amostras necessarias: %lu\n",
               (unsigned long)amostras_buffer);

        return;
    }

    gerar_sinais();

    dac_continuous_config_t config = {

        .chan_mask = DAC_CHANNEL_MASK_ALL,

        .desc_num = 8,

        .buf_size = 512,

        // Taxa por canal, validada experimentalmente

        .freq_hz = TAXA_POR_CANAL,

        .offset = 0,

        .clk_src = DAC_DIGI_CLK_SRC_DEFAULT,

        .chan_mode = DAC_CHANNEL_MODE_ALTER};

    ESP_ERROR_CHECK(
        dac_continuous_new_channels(
            &config,
            &dac_handle));

    ESP_ERROR_CHECK(
        dac_continuous_enable(dac_handle));

    size_t amostras_carregadas = 0;

    ESP_ERROR_CHECK(
        dac_continuous_write_cyclically(
            dac_handle,
            buffer_dma,
            amostras_buffer * NUM_CANAIS,
            &amostras_carregadas));

    // ==================================================
    // INFORMACOES DO EXPERIMENTO
    // ==================================================

    printf("\n");
    printf("========================================\n");
    printf("EXPERIMENTO DMA 03\n");
    printf("DOIS SINAIS INDEPENDENTES\n");
    printf("========================================\n");

    printf("Taxa por canal: %d Sa/s\n",
           TAXA_POR_CANAL);

    printf("Taxa total nominal: %d Sa/s\n",
           TAXA_TOTAL_DMA);

    printf("Amostras no buffer por canal: %lu\n",
           (unsigned long)amostras_buffer);

    printf("Bytes carregados: %zu\n",
           amostras_carregadas);

    printf("\n");
    printf("--------------- DAC1 -------------------\n");

    printf("GPIO: 25\n");

    printf("Frequencia: %d Hz\n",
           DAC1_FREQUENCIA_HZ);

    printf("Amostras por periodo: %.2f\n",
           (double)TAXA_POR_CANAL /
               DAC1_FREQUENCIA_HZ);

    printf("Amplitude: %.2f V\n",
           DAC1_AMPLITUDE);

    printf("Tensao central: %.2f V\n",
           DAC1_TENSAO_CENTRAL);

    printf("Fase inicial: %.1f graus\n",
           DAC1_FASE_GRAUS);

    printf("\n");
    printf("--------------- DAC2 -------------------\n");

    printf("GPIO: 26\n");

    printf("Frequencia: %d Hz\n",
           DAC2_FREQUENCIA_HZ);

    printf("Amostras por periodo: %.2f\n",
           (double)TAXA_POR_CANAL /
               DAC2_FREQUENCIA_HZ);

    printf("Amplitude: %.2f V\n",
           DAC2_AMPLITUDE);

    printf("Tensao central: %.2f V\n",
           DAC2_TENSAO_CENTRAL);

    printf("Fase inicial: %.1f graus\n",
           DAC2_FASE_GRAUS);

    printf("\n");
    printf("========================================\n");
    printf("DMA CICLICO INICIADO\n");
    printf("FREQUENCIAS INDEPENDENTES ATIVAS\n");
    printf("========================================\n");

    while (1)
    {
        vTaskDelay(pdMS_TO_TICKS(10000));
    }
}
