#include "joystick.h"
#include "config.h"
#include "hardware/adc.h"
#include "pico/stdlib.h"
#include <stdbool.h>
typedef struct {
    int centro, filtrado, direcao; uint32_t ultimo;
    bool bloqueado;
} eixo_t;
static eixo_t x,y;
static int abs_i(int n){return n<0?-n:n;}
static int ler(unsigned canal) {
    adc_select_input(canal); (void)adc_read();
    unsigned soma=0;
    for(unsigned i=0;i<JOY_AMOSTRAS;i++) soma+=adc_read();
    return (int)(soma/JOY_AMOSTRAS);
}
static int calibrar(unsigned canal) {
    int soma=0, min=4095,max=0;
    for(int i=0;i<16;i++){
        int n=ler(canal); soma+=n; if(n<min)min=n; if(n>max)max=n; sleep_ms(2);
    }
    int media=soma/16;
    return abs_i(media-JOY_CENTRO)<=JOY_CAL_TOL && max-min<=JOY_CAL_OSC_MAX ? media : JOY_CENTRO;
}
void joystick_init(void){
    adc_init(); adc_gpio_init(PIN_JOY_X); adc_gpio_init(PIN_JOY_Y);
    x.centro=calibrar(ADC_JOY_X); y.centro=calibrar(ADC_JOY_Y);
    x.filtrado=x.centro; y.filtrado=y.centro;
    joystick_rearmar();
}
void joystick_rearmar(void){
    x.bloqueado=y.bloqueado=true; x.direcao=y.direcao=0;
}
static int passo(eixo_t *e, int bruto, bool inverter, uint32_t agora){
    e->filtrado=(3*e->filtrado+bruto+2)/4;
    int d=e->filtrado-e->centro;
    int mag=abs_i(d);
    if(e->bloqueado){
        /* Confere tambem o bruto para nao liberar se o filtro ainda estiver no centro. */
        if(mag<=JOY_VOLTAR_ZERO && abs_i(bruto-e->centro)<=JOY_VOLTAR_ZERO)
            e->bloqueado=false;
        return 0;
    }
    if(mag <= (e->direcao ? JOY_VOLTAR_ZERO : JOY_SAIR_ZERO)){
        e->direcao=0; return 0;
    }
    int dir=d>0?1:-1;
    if(inverter)dir=-dir;
    int alcance=d>0?JOY_ADC_MAX-e->centro:e->centro-JOY_ADC_MIN;
    int escala=mag>JOY_SAIR_ZERO?mag-JOY_SAIR_ZERO:0;
    if(escala>alcance-JOY_SAIR_ZERO)escala=alcance-JOY_SAIR_ZERO;
    /* Um ponto percentual por evento; 5 a 50 pontos/s. */
    unsigned intervalo=200u-(unsigned)(180*escala/(alcance-JOY_SAIR_ZERO));
    if(dir!=e->direcao || (uint32_t)(agora-e->ultimo)>=intervalo){
        e->direcao=dir;e->ultimo=agora;return dir;
    }
    return 0;
}
amostra_joy_t joystick_ler_amostra(void){
    amostra_joy_t a;
    a.x=ler(ADC_JOY_X);
    a.y=ler(ADC_JOY_Y);
    return a;
}
passos_joy_t joystick_passos(amostra_joy_t a, uint32_t agora){
    passos_joy_t p;
    p.x=passo(&x,a.x,JOY_INVERTER_X,agora);
    p.y=passo(&y,a.y,JOY_INVERTER_Y,agora);
    return p;
}
