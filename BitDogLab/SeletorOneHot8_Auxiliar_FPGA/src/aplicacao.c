#include "aplicacao.h"
#include "seletor.h"
#include "parametros.h"
#include "placa.h"
#include "joystick.h"
#include "oled.h"
#include "pico/stdlib.h"
#include "FreeRTOS.h"
#include "task.h"
#include "queue.h"
#include <stdio.h>

#if configNUMBER_OF_CORES != 2 || !configUSE_CORE_AFFINITY
#error "Ative SMP com afinidade em dois nucleos"
#endif

enum { NUCLEO_0 = 1u, NUCLEO_1 = 2u };
typedef struct {
    unsigned canal;
    uint16_t saidas;
} Painel;

static QueueHandle_t fila_oled, fila_usb;

static void controlar_seletor(void *arg)
{
    (void)arg;
    Seletor seletor;
    seletor_iniciar(&seletor, botao_b_pressionado());
    joystick_iniciar();
    TickType_t inicio = xTaskGetTickCount();
    unsigned ate_leitura = 0;
    Painel anterior = {.canal = CANAIS}; // Força o envio inicial de B0 em repouso.

    for (;;) {
        if (ate_leitura == 0) {
            selecionar_canal(&seletor, joystick_ler_y());
            ate_leitura = JOYSTICK_MS / CICLO_MS;
        }
        --ate_leitura;
        atualizar_botoes(&seletor, botao_a_pressionado(), botao_b_pressionado(),
                         to_ms_since_boot(get_absolute_time()));

        Painel atual = {seletor.canal, compor_saidas(&seletor)};
        if (atual.saidas != anterior.saidas)
            barramento_escrever(atual.saidas);
        if (atual.canal != anterior.canal || atual.saidas != anterior.saidas) {
            // Uma cópia por consumidor. Uma USB lenta não atrasa a escrita dos GPIOs.
            xQueueOverwrite(fila_oled, &atual);
            xQueueOverwrite(fila_usb, &atual);
            anterior = atual;
        }
        vTaskDelayUntil(&inicio, pdMS_TO_TICKS(CICLO_MS));
    }
}

static void atualizar_oled(void *arg)
{
    (void)arg;
    bool pronto = false, quadro_recebido = false;
    Painel tela;
    for (;;) {
        // Após falha, reutilize o último quadro ou receba o mais recente.
        if (pronto || !quadro_recebido) {
            xQueueReceive(fila_oled, &tela, portMAX_DELAY);
            quadro_recebido = true;
        } else {
            xQueueReceive(fila_oled, &tela, 0);
        }
        pronto = pronto || oled_iniciar();
        if (pronto) {
            bool ativo = (tela.saidas & (1u << tela.canal)) != 0;
            bool auxiliar = (tela.saidas & (1u << BIT_AUXILIAR)) != 0;
            pronto = oled_mostrar_seletor(tela.canal, ativo, auxiliar);
        }
        vTaskDelay(pdMS_TO_TICKS(OLED_MS));
    }
}

static void relatar_usb(void *arg)
{
    (void)arg;
    Painel estado;
    for (;;) {
        xQueueReceive(fila_usb, &estado, portMAX_DELAY);
        char binario[TOTAL_BITS + 1] = {0};
        for (unsigned i = 0; i < TOTAL_BITS; i++)
            binario[i] = estado.saidas & (1u << (TOTAL_BITS - 1 - i)) ? '1' : '0';
        printf("Canal B%u | B %s | B8..B0 = %s | 0x%03X\n", estado.canal,
               BTN_B_PULSE_MODE ? "PULSE" : "TOGGLE", binario, (unsigned)estado.saidas);
    }
}

static void piscar_led(void *arg)
{
    (void)arg;
    TickType_t inicio = xTaskGetTickCount();
    bool ligado = false;
    for (;;) {
        ligado = !ligado;
        led_vermelho_definir(ligado);
        vTaskDelayUntil(&inicio, pdMS_TO_TICKS(LED_MEIO_PERIODO_MS));
    }
}

void aplicacao_iniciar(void)
{
    fila_oled = xQueueCreate(1, sizeof(Painel));
    fila_usb = xQueueCreate(1, sizeof(Painel));
    if (!fila_oled || !fila_usb ||
        xTaskCreateAffinitySet(controlar_seletor, "Seletor", 768, NULL, 4, NUCLEO_0, NULL) != pdPASS ||
        xTaskCreateAffinitySet(piscar_led, "LED", 512, NULL, 2, NUCLEO_1, NULL) != pdPASS ||
        xTaskCreateAffinitySet(atualizar_oled, "OLED", 768, NULL, 1, NUCLEO_1, NULL) != pdPASS ||
        xTaskCreateAffinitySet(relatar_usb, "USB", 1024, NULL, 1, NUCLEO_1, NULL) != pdPASS)
        panic("Falha na criacao das filas ou tarefas");
    vTaskStartScheduler();
}
