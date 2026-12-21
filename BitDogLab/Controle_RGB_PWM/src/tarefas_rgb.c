#include "tarefas_rgb.h"
#include "pico/stdlib.h"
#include "FreeRTOS.h"
#include "task.h"
#include "queue.h"
#include "config.h"
#include "controle_rgb.h"
#include "botoes.h"
#include "joystick.h"
#include "pwm_rgb.h"
#include "oled_rgb.h"

#if !defined(configNUMBER_OF_CORES) || configNUMBER_OF_CORES != 2
#error "Este projeto exige FreeRTOS SMP com dois nucleos."
#endif
#if !defined(configUSE_CORE_AFFINITY) || !configUSE_CORE_AFFINITY
#error "Habilite configUSE_CORE_AFFINITY em FreeRTOSConfig.h."
#endif

#define CORE_0 ((UBaseType_t)1u)
#define CORE_1 ((UBaseType_t)2u)
#define FILA_BOTOES 16u
/* Filas copiam os dados: nenhuma tarefa le ou escreve memoria mutavel
 * pertencente a outra tarefa. Controle e o unico dono do estado RGB. */
static QueueHandle_t fila_botoes;
static QueueHandle_t mailbox_adc;
static QueueHandle_t mailbox_oled;

static TickType_t ticks(uint32_t ms) {
    TickType_t n=pdMS_TO_TICKS(ms);
    return n ? n : (TickType_t)1;
}

static uint32_t agora_ms(void){
    return to_ms_since_boot(get_absolute_time());
}

static void tarefa_botoes(void *arg){
    (void)arg;
    TickType_t t=xTaskGetTickCount();
    for(;;){
        uint8_t ev=botoes_eventos(agora_ms());
        /* Cada pressao confirmada e enfileirada, sem sobrepor eventos. */
        if(ev) (void)xQueueSend(fila_botoes,&ev,portMAX_DELAY);
        vTaskDelayUntil(&t,ticks(PERIODO_BOTOES_MS));
    }
}

static void tarefa_adc(void *arg){
    (void)arg;
    TickType_t t=xTaskGetTickCount();
    for(;;){
        amostra_joy_t a=joystick_ler_amostra();
        /* Mailbox de comprimento 1: controle sempre recebe a amostra
         * mais recente; nao forma fila de amostras antigas. */
        (void)xQueueOverwrite(mailbox_adc,&a);
        vTaskDelayUntil(&t,ticks(PERIODO_ADC_MS));
    }
}

static void tarefa_controle(void *arg){
    (void)arg;
    controle_rgb_t c;
    controle_init(&c);
    TickType_t t=xTaskGetTickCount();
    for(;;){
        uint8_t ev;
        bool trocou=false;
        while(xQueueReceive(fila_botoes,&ev,0)==pdPASS){
            controle_alternar(&c,ev);
            trocou=true;
        }
        if(trocou) joystick_rearmar();
        amostra_joy_t a;
        /* Nao repete ajustes com amostra ADC velha. No ciclo de alteracao
         * de selecao, processa o rearme mas nao aplica nenhum incremento. */
        if(xQueueReceive(mailbox_adc,&a,0)==pdPASS){
            passos_joy_t p=joystick_passos(a,agora_ms());
            if(!trocou) controle_ajustar(&c,p.x,p.y);
        }
        pwm_rgb_aplicar(&c);
        (void)xQueueOverwrite(mailbox_oled,&c);
        vTaskDelayUntil(&t,ticks(PERIODO_CONTROLE_MS));
    }
}

static void tarefa_oled(void *arg){
    (void)arg;
    controle_rgb_t tela;
    controle_init(&tela);
    /* Unico proprietario do I2C/OLED, no core 1. Evita mutex desnecessario. */
    bool ok=oled_rgb_init();
    for(;;){
        TickType_t inicio=xTaskGetTickCount();
        (void)xQueueReceive(mailbox_oled,&tela,0);
        if(!ok) ok=oled_rgb_init();
        if(ok) ok=oled_rgb_atualizar(&tela);
        /* Mede a partir do inicio do ciclo para incluir o tempo do I2C.
         * Se exceder 50 ms, cede ao menos um tick em vez de fazer rajadas. */
        if(!ok) vTaskDelay(ticks(1000u));
        else {
            TickType_t gasto=xTaskGetTickCount()-inicio;
            TickType_t periodo=ticks(OLED_PERIODO_MS);
            vTaskDelay(gasto<periodo ? periodo-gasto : (TickType_t)1);
        }
    }
}

static void criar(TaskFunction_t fn,const char *nome,
                  configSTACK_DEPTH_TYPE pilha,UBaseType_t prio,UBaseType_t core){
    TaskHandle_t h=NULL;
    if(xTaskCreate(fn,nome,pilha,NULL,prio,&h)!=pdPASS)
        panic("Falha ao criar tarefa %s",nome);
    /* Mesmo padrao das revisoes R01 anteriores: scheduler ainda parado. */
    vTaskCoreAffinitySet(h,core);
}

void tarefas_rgb_inicializar(void){
    controle_rgb_t inicial;
    controle_init(&inicial);
    pwm_rgb_init();pwm_rgb_aplicar(&inicial);
    botoes_init();joystick_init();
    fila_botoes=xQueueCreate(FILA_BOTOES,sizeof(uint8_t));
    mailbox_adc=xQueueCreate(1,sizeof(amostra_joy_t));
    mailbox_oled=xQueueCreate(1,sizeof(controle_rgb_t));
    if(!fila_botoes || !mailbox_adc || !mailbox_oled)panic("Falha nas filas RGB");
    (void)xQueueOverwrite(mailbox_oled,&inicial);
    criar(tarefa_botoes,"RGB_BOTOES",512,tskIDLE_PRIORITY+4,CORE_0);
    criar(tarefa_adc,"RGB_ADC",512,tskIDLE_PRIORITY+3,CORE_0);
    criar(tarefa_controle,"RGB_CONTROLE",768,tskIDLE_PRIORITY+2,CORE_0);
    criar(tarefa_oled,"RGB_OLED",1024,tskIDLE_PRIORITY+1,CORE_1);
}
