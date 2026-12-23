#include "pico/stdlib.h"
#include "central.h"
#if BLE_AUTONOMO
#include "cadastro.h"
static bool configurar;
#endif
#include "painel.h"
#include <stdio.h>
#if BLE_SMP
#include "FreeRTOS.h"
#include "task.h"
#include "queue.h"
static QueueHandle_t fila;
#endif

static const uint8_t gpio_teclas[] = {5, 6, 22};
static uint32_t ms(void) { return to_ms_since_boot(get_absolute_time()); }

static tecla_t ler_teclas(uint32_t agora) {
    static bool ultima[3], estavel[3];
    static uint32_t mudou[3];
    tecla_t evento = NENHUMA;
    for (unsigned i = 0; i < 3; ++i) {
        bool apertada = !gpio_get(gpio_teclas[i]);
        if (ultima[i] != apertada) {
            ultima[i] = apertada;
            mudou[i] = agora;
        }
        if (agora - mudou[i] >= 35 && estavel[i] != apertada) {
            estavel[i] = apertada;
            if (apertada) evento = (tecla_t)(i + 1);
        }
    }
    return evento;
}

#if BLE_SMP
static void tela_task(void *arg) {
    (void)arg;
    painel_init();
    tela_t t;
    for (;;) {
        bool nova = xQueueReceive(fila, &t, 0) == pdPASS;
        painel_tick(nova ? &t : NULL, ms());
        vTaskDelay(pdMS_TO_TICKS(2));
    }
}
#endif

static void radio_task(void *arg) {
    (void)arg;
    tela_t t = {.lin = {"BITDOGLAB BLE", "INICIANDO RADIO"}};
#if BLE_SMP
    xQueueOverwrite(fila, &t);
#else
    painel_init();
    for (unsigned i=0; i<8; ++i) painel_tick(i ? NULL : &t, ms());
#endif
#if BLE_AUTONOMO
    if (cadastro_iniciar(configurar, ms())) {
        uint32_t ultima = ms() - 100;
        for (;;) {
            uint32_t t0 = ms();
            tecla_t tecla = ler_teclas(t0);
            bool soltas = gpio_get(5) && gpio_get(6) && gpio_get(22);
            if (cadastro_tick(tecla, soltas, t0)) break;
            if (t0 - ultima >= 100) {
                ultima = t0;
                cadastro_tela(&t);
                xQueueOverwrite(fila, &t);
            }
            vTaskDelay(pdMS_TO_TICKS(2));
        }
    }
#endif
    central_init();
    uint32_t atualizacao = ms() - 250;
    for (;;) {
        central_tick(ler_teclas(ms()));
        uint32_t agora = ms();
        bool nova = (agora - atualizacao >= 250);
        if (nova) {
            atualizacao = agora;
            central_tela(&t);
        }
#if BLE_SMP
        if (nova) xQueueOverwrite(fila, &t);
        vTaskDelay(pdMS_TO_TICKS(1));
#else
        painel_tick(nova ? &t : NULL, agora);
        sleep_ms(1);
#endif
    }
}

int main(void) {
    stdio_init_all();
    for (int i=0; i<3; i++) {
        gpio_init(gpio_teclas[i]);
        gpio_set_dir(gpio_teclas[i], GPIO_IN);
        gpio_pull_up(gpio_teclas[i]);
    }
    sleep_ms(250);
#if BLE_AUTONOMO
    configurar = !gpio_get(gpio_teclas[0]);
#endif
#if BLE_SMP
    TaskHandle_t radio, oled;
    fila = xQueueCreate(1, sizeof(tela_t));
    if (fila && xTaskCreate(radio_task, "BLE", 3072, NULL, 3, &radio) == pdPASS &&
        xTaskCreate(tela_task, "OLED", 1024, NULL, 2, &oled) == pdPASS) {
        vTaskCoreAffinitySet(radio, 1u);
        vTaskCoreAffinitySet(oled, 2u);
        vTaskStartScheduler();
    }
    for (;;) {
        puts("Falha ao iniciar FreeRTOS SMP");
        sleep_ms(1000);
    }
#else
    radio_task(NULL);
#endif
    return 0;
}
