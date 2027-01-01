#include "aplicacao.h"
#include "editor.h"
#include "joystick.h"
#include "oled.h"
#include "parametros.h"
#include "placa.h"
#include "pico/stdlib.h"
#include "FreeRTOS.h"
#include "task.h"
#include "queue.h"
#include <stdio.h>

#if configNUMBER_OF_CORES != 2 || !configUSE_CORE_AFFINITY
#error "Este projeto usa FreeRTOS SMP com afinidade em dois nucleos"
#endif

enum { NUCLEO_0 = 1u, NUCLEO_1 = 2u };
static QueueHandle_t painel;

static void controlar_saidas(void *arg)
{
    (void)arg;
    Editor editor = {0};
    Botao a = {.estavel = botao_a_pressionado()};
    Botao b = {.estavel = botao_b_pressionado()};
    a.candidato = a.estavel;
    b.candidato = b.estavel;
    joystick_iniciar();
    TickType_t inicio = xTaskGetTickCount();
    unsigned ate_joystick = 0, ate_saida = 0;
    for (;;) {
        uint32_t agora = to_ms_since_boot(get_absolute_time());
        bool zerar = nova_pressao(&a, botao_a_pressionado(), agora);
        bool preencher = nova_pressao(&b, botao_b_pressionado(), agora);
        if (!ate_joystick) {
            unsigned x, y;
            joystick_ler(&x, &y);
            aplicar_joystick(&editor, x, y);
            ate_joystick = JOYSTICK_MS / CICLO_MS;
        }
        aplicar_botoes(&editor, zerar, preencher);
        if (!ate_saida) {
            barramento_escrever(editor.palavra);
            // A fila leva uma cópia coerente. O controle nunca espera pelo OLED.
            xQueueOverwrite(painel, &editor);
            ate_saida = SAIDA_MS / CICLO_MS;
        }
        --ate_joystick;
        --ate_saida;
        vTaskDelayUntil(&inicio, pdMS_TO_TICKS(CICLO_MS));
    }
}

static void relatar_palavra(unsigned palavra)
{
    char binario[TOTAL_BITS + 1] = {0};
    for (unsigned i = 0; i < TOTAL_BITS; i++)
        binario[i] = (palavra & (1u << (TOTAL_BITS - 1 - i))) ? '1' : '0';
    printf("0x%03X  B8..B0 = %s\n", palavra, binario);
}

static void atualizar_painel(void *arg)
{
    (void)arg;
    bool pronto = oled_iniciar();
    unsigned anterior = TOTAL_BITS, ultimo_valor = 2, ultima_palavra = TODOS_LIGADOS + 1;
    TickType_t inicio = xTaskGetTickCount(), ultimo_log = inicio;
    for (;;) {
        Editor estado;
        xQueuePeek(painel, &estado, portMAX_DELAY);
        unsigned bit = estado.selecionado;
        unsigned valor = (estado.palavra >> bit) & 1u;
        if (!pronto) pronto = oled_iniciar();
        if (pronto && (bit != anterior || valor != ultimo_valor)) {
            pronto = oled_mostrar_bit(bit, valor);
            if (pronto) {
                anterior = bit;
                ultimo_valor = valor;
            } else {
                anterior = TOTAL_BITS;
            }
        }
        TickType_t agora = xTaskGetTickCount();
        if (estado.palavra != ultima_palavra || agora - ultimo_log >= pdMS_TO_TICKS(RELATORIO_MS)) {
            relatar_palavra(estado.palavra);
            ultima_palavra = estado.palavra;
            ultimo_log = agora;
        }
        vTaskDelayUntil(&inicio, pdMS_TO_TICKS(OLED_MS));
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
    painel = xQueueCreate(1, sizeof(Editor));
    if (!painel ||
        xTaskCreateAffinitySet(controlar_saidas, "Controle", 768, NULL, 4, NUCLEO_0, NULL) != pdPASS ||
        xTaskCreateAffinitySet(atualizar_painel, "Painel", 1024, NULL, 1, NUCLEO_1, NULL) != pdPASS ||
        xTaskCreateAffinitySet(piscar_led, "LED", 512, NULL, 2, NUCLEO_1, NULL) != pdPASS)
        panic("Falha ao criar fila ou tarefas");
    vTaskStartScheduler();
}
