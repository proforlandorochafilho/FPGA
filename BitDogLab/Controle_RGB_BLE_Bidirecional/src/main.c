#include "pico/stdlib.h"
#include "FreeRTOS.h"
#include "task.h"
#include "queue.h"
#include "controle_rgb.h"
#include "joystick.h"
#include "botoes.h"
#include "pwm_rgb.h"
#include "painel.h"
#include "radio.h"
#include <stdio.h>
#include <string.h>
#if configNUMBER_OF_CORES != 2 || !configUSE_CORE_AFFINITY
#error Exige FreeRTOS SMP com afinidade
#endif
static QueueHandle_t q_cmd,q_radio,q_oled;
static uint32_t now(void){return to_ms_since_boot(get_absolute_time());}
static char axis(led_t l){return l==LED_R?'R':l==LED_G?'G':l==LED_B?'B':'-';}
static void rgb_line(char *buf,const controle_rgb_t *s){
    snprintf(buf,17,"R%03u G%03u B%03u",(unsigned)controle_pwm(s,LED_R),
            (unsigned)controle_pwm(s,LED_G),(unsigned)controle_pwm(s,LED_B));
}
static void radio_task(void *arg){
    (void)arg;controle_rgb_t out={0};
    radio_init();
    for(;;){
        (void)xQueuePeek(q_cmd,&out,0);
        radio_tick(&out);radio_view_t v=radio_view();
        xQueueOverwrite(q_radio,&v);
        vTaskDelay(pdMS_TO_TICKS(1));
    }
}
static void control_task(void *arg){
    (void)arg;controle_rgb_t local={0},previous={0};radio_view_t v={.status="INICIA HCI"};
    TickType_t wake=xTaskGetTickCount();uint32_t last_screen=now()-100;
    for(;;){
        uint32_t t=now();
        uint8_t ev=botoes_eventos(t);
        if(ev){controle_alternar(&local,ev);joystick_rearmar();}
        passos_joy_t p=joystick_passos(joystick_ler_amostra(),t);
        if(!ev)controle_ajustar(&local,p.x,p.y);
        xQueueOverwrite(q_cmd,&local);
        (void)xQueuePeek(q_radio,&v,0);
        controle_rgb_t output=v.online?rgb_output(&v.rx,t):(controle_rgb_t){0};
        if(memcmp(&output,&previous,sizeof output)!=0){pwm_rgb_aplicar(&output);previous=output;}
        if(t-last_screen>=100u){
            last_screen=t;tela_t screen={0};
            snprintf(screen.lin[0],17,"BDL %d %s SMP",RGB_ROLE,RGB_ROLE==1?"CENT":"PERI");
            if(v.online)snprintf(screen.lin[1],17,"BLE OK RX %s",rgb_fresh(&v.rx,t)?"OK":"--");
            else snprintf(screen.lin[1],17,"%s",v.status?v.status:"INICIANDO");
            eixos_rgb_t e=controle_eixos(&local);
            snprintf(screen.lin[2],17,"ENV P%d X:%c Y:%c",3-RGB_ROLE,axis(e.x),axis(e.y));
            rgb_line(screen.lin[3],&local);
            snprintf(screen.lin[4],17,"SEL %c %c %c",local.habilitados&1?'R':'-',local.habilitados&2?'G':'-',local.habilitados&4?'B':'-');
            snprintf(screen.lin[5],17,"MEU LED P%d",RGB_ROLE);
            rgb_line(screen.lin[6],&output);
            snprintf(screen.lin[7],17,"T%04lu R%04lu",(unsigned long)(v.tx_total%10000),(unsigned long)(v.rx_total%10000));
            xQueueOverwrite(q_oled,&screen);
        }
        vTaskDelayUntil(&wake,pdMS_TO_TICKS(10));
    }
}
static void oled_task(void *arg){
    (void)arg;painel_init();tela_t t;
    for(;;){
        bool update=xQueueReceive(q_oled,&t,0)==pdPASS;
        painel_tick(update?&t:NULL,now());
        vTaskDelay(pdMS_TO_TICKS(2));
    }
}
static void spawn(TaskFunction_t fn,const char *name,configSTACK_DEPTH_TYPE stack,UBaseType_t prio,UBaseType_t affinity){
    TaskHandle_t h;
    if(xTaskCreate(fn,name,stack,NULL,prio,&h)!=pdPASS)panic("Falha tarefa %s",name);
    vTaskCoreAffinitySet(h,affinity);
}
int main(void){
    stdio_init_all();pwm_rgb_init();controle_rgb_t initial={0};pwm_rgb_aplicar(&initial);
    botoes_init();joystick_init();
    q_cmd=xQueueCreate(1,sizeof(controle_rgb_t));q_radio=xQueueCreate(1,sizeof(radio_view_t));
    q_oled=xQueueCreate(1,sizeof(tela_t));
    if(!q_cmd||!q_radio||!q_oled)panic("Falha filas");
    xQueueOverwrite(q_cmd,&initial);
    spawn(radio_task,"BLE",3072,4,1u);
    spawn(control_task,"RGB",1024,3,2u);
    spawn(oled_task,"OLED",1024,2,2u);
    vTaskStartScheduler();panic("Scheduler terminou");
}
