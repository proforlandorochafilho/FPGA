#include "botoes.h"
#include "config.h"
#include "pico/stdlib.h"
typedef struct { uint pin; bool bruto, estavel; uint32_t mudou; } botao_t;
static botao_t b[3]={{.pin=PIN_BOTAO_A},{.pin=PIN_BOTAO_B},{.pin=PIN_BOTAO_JOY}};
void botoes_init(void) {
    for (unsigned i=0;i<3;i++) {
        gpio_init(b[i].pin); gpio_set_dir(b[i].pin,GPIO_IN); gpio_pull_up(b[i].pin);
        /* Inicializa como pressionado se mantido no boot: exige soltar. */
        b[i].bruto=b[i].estavel=!gpio_get(b[i].pin);
        b[i].mudou=to_ms_since_boot(get_absolute_time());
    }
}
uint8_t botoes_eventos(uint32_t agora) {
    uint8_t eventos=0;
    for (unsigned i=0;i<3;i++) {
        bool p=!gpio_get(b[i].pin);
        if(p!=b[i].bruto){ b[i].bruto=p; b[i].mudou=agora; }
        if(p!=b[i].estavel && (uint32_t)(agora-b[i].mudou)>=DEBOUNCE_MS){
            b[i].estavel=p;
            if(p) eventos |= (uint8_t)(1u<<i);
        }
    }
    return eventos;
}
