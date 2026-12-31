#include "aplicacao.h"

#include "FreeRTOS.h"
#include "task.h"

#include "filtros.h"
#include "joystick.h"
#include "oled.h"
#include "parametros.h"
#include "placa.h"

// O FreeRTOSConfig.h do projeto prevê dois núcleos e um tick de 1 ms.
_Static_assert(configNUMBER_OF_CORES == 2 && configUSE_CORE_AFFINITY == 1,
               "A interface usa FreeRTOS SMP com afinidade");
_Static_assert(configTICK_RATE_HZ == 1000, "Cada tick deve valer 1 ms");
_Static_assert(FREQUENCIA_GP17_HZ > 0 && 500 % FREQUENCIA_GP17_HZ == 0 &&
               FREQUENCIA_GP28_HZ > 0 && 500 % FREQUENCIA_GP28_HZ == 0,
               "Cada meio periodo deve ter um numero inteiro de ms");

static const modo_chave_t modo[TOTAL_CHAVES] = {
    [CHAVE_A] = MODO_A, [CHAVE_B] = MODO_B, [CHAVE_CLIQUE] = MODO_CLIQUE,
    [CHAVE_X_MAX] = MODO_X_MAX, [CHAVE_X_MIN] = MODO_X_MIN,
    [CHAVE_Y_MAX] = MODO_Y_MAX, [CHAVE_Y_MIN] = MODO_Y_MIN
};

// 1. Três instâncias do mesmo código. Cada pilha guarda seu próprio filtro.
static void tarefa_botao(void *parametro) {
    const chave_t chave = *(const chave_t *)parametro;
    filtro_botao_t filtro = {
        .pressionado = placa_botao_pressionado(chave),
        .ultima_leitura_estavel_ms = xTaskGetTickCount()
    };
    if (modo[chave] == SEGUIR) {
        placa_escrever_chave(chave, filtro.pressionado);
    }

    for (;;) {
        vTaskDelay(pdMS_TO_TICKS(LEITURA_BOTAO_MS));
        bool leitura = placa_botao_pressionado(chave);
        if (botao_mudou(&filtro, leitura, xTaskGetTickCount())) {
            if (modo[chave] == SEGUIR) {
                placa_escrever_chave(chave, filtro.pressionado);
            } else if (filtro.pressionado) {
                placa_inverter_chave(chave);
            }
        }
    }
}

// 2. Uma única tarefa usa o ADC. Os dois filtros continuam independentes.
static void processar_eixo(eixo_t eixo, regiao_t *regiao,
                           chave_t chave_min, chave_t chave_max) {
    uint16_t media;
    if (!joystick_ler_eixo(eixo, &media, LIMITE_DMA_MS)) {
        return; // Uma leitura ausente não é um comando.
    }
    if (!eixo_entrou_em_extremo(regiao, media)) {
        return;
    }
    chave_t chave = *regiao == MAXIMO ? chave_max : chave_min;
    if (modo[chave] == ALTERNAR) {
        placa_inverter_chave(chave);
    } else {
        // Modo opcional. Durante o pulso, só a tarefa dos eixos espera.
        placa_escrever_chave(chave, true);
        vTaskDelay(pdMS_TO_TICKS(PULSO_EIXO_MS));
        placa_escrever_chave(chave, false);
    }
}

static void tarefa_joystick(void *parametro) {
    (void)parametro;
    regiao_t x = CENTRO, y = CENTRO;
    joystick_inicializar();
    for (;;) {
        processar_eixo(EIXO_X, &x, CHAVE_X_MIN, CHAVE_X_MAX);
        processar_eixo(EIXO_Y, &y, CHAVE_Y_MIN, CHAVE_Y_MAX);
        vTaskDelay(pdMS_TO_TICKS(PAUSA_EIXOS_MS));
    }
}

// 3. Só esta tarefa escreve no OLED. Ela não precisa dividir o buffer nem
// bloquear as outras tarefas se o display deixar de responder.
static void tarefa_painel(void *parametro) {
    (void)parametro;
    for (;;) {
        if (oled_inicializar()) {
            uint8_t anterior = UINT8_MAX; // Impossível com apenas sete bits.
            for (;;) {
                uint8_t atual = placa_ler_chaves();
                if (atual != anterior) {
                    if (!oled_mostrar_chaves(atual)) {
                        break;
                    }
                    anterior = atual;
                }
                vTaskDelay(pdMS_TO_TICKS(CONSULTA_OLED_MS));
            }
        }
        vTaskDelay(pdMS_TO_TICKS(REPETIR_OLED_MS));
    }
}

// 4. Cada gerador começa em nível alto. Usar o último prazo como referência
// evita somar o tempo de execução de uma iteração ao período seguinte.
typedef struct {
    onda_t saida;
    unsigned frequencia_hz;
} gerador_t;

static void tarefa_onda(void *parametro) {
    const gerador_t *onda = parametro;
    const TickType_t meio_periodo = configTICK_RATE_HZ / (2u * onda->frequencia_hz);
    TickType_t referencia = xTaskGetTickCount();
    bool nivel = true;
    for (;;) {
        placa_escrever_onda(onda->saida, nivel);
        if (xTaskDelayUntil(&referencia, meio_periodo) == pdFALSE) {
            // Se o prazo venceu, retome o ritmo sem acumular inversões atrasadas.
            referencia = xTaskGetTickCount();
        }
        nivel = !nivel;
    }
}

bool aplicacao_criar_tarefas(void) {
    // As tarefas guardam estes endereços depois do retorno da função.
    static chave_t a = CHAVE_A, b = CHAVE_B, clique = CHAVE_CLIQUE;
    static gerador_t gp17 = {ONDA_GP17, FREQUENCIA_GP17_HZ};
    static gerador_t gp28 = {ONDA_GP28, FREQUENCIA_GP28_HZ};
    enum { NUCLEO_0 = 1u << 0, NUCLEO_1 = 1u << 1 };

    // Uma linha por tarefa. A pilha é medida em palavras de 32 bits.
    // Onda_17 tem prioridade sobre Painel no núcleo 0. Assim a transmissão
    // por I2C pode ser interrompida quando vencer o prazo da onda de 5 Hz.
    static const struct {
        const char *nome;
        TaskFunction_t executar;
        void *parametro;
        uint32_t pilha;
        UBaseType_t prioridade;
        UBaseType_t afinidade;
    } tarefas[] = {
        // Nome       Função           Parâmetro Pilha Prio  Núcleo
        { "Painel",   tarefa_painel,   NULL,       1024, 1,  NUCLEO_0 },
        { "Onda_17",  tarefa_onda,     &gp17,      1024, 2,  NUCLEO_0 },
        { "Eixos",    tarefa_joystick, NULL,       1024, 3,  NUCLEO_1 },
        { "Botao_A",  tarefa_botao,    &a,          768, 2,  NUCLEO_1 },
        { "Botao_B",  tarefa_botao,    &b,          768, 1,  NUCLEO_1 },
        { "Clique",   tarefa_botao,    &clique,     768, 3,  NUCLEO_1 },
        { "Onda_28",  tarefa_onda,     &gp28,      1024, 1,  NUCLEO_1 }
    };

    for (unsigned i = 0; i < sizeof tarefas / sizeof tarefas[0]; ++i) {
        BaseType_t criada = xTaskCreateAffinitySet(
            tarefas[i].executar, tarefas[i].nome, tarefas[i].pilha,
            tarefas[i].parametro, tarefas[i].prioridade, tarefas[i].afinidade, NULL);
        if (criada != pdPASS) {
            return false;
        }
    }
    return true;
}
