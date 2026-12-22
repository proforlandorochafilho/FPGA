#include "controle_rgb.h"
#include <assert.h>
#include <stdio.h>
int main(void){
    const int esperados[8][2]={{-1,-1},{0,-1},{1,-1},{0,1},{2,-1},{0,2},{1,2},{0,1}};
    for(unsigned mask=0;mask<8;mask++){
        controle_rgb_t c;controle_init(&c);controle_alternar(&c,mask);
        eixos_rgb_t e=controle_eixos(&c);
        assert(e.x==esperados[mask][0] && e.y==esperados[mask][1]);
        c.percentual[0]=c.percentual[1]=c.percentual[2]=50;
        controle_ajustar(&c,10,-20);
        for(int i=0;i<3;i++){
            int exp=i==e.x?60:i==e.y?30:50;
            assert(c.percentual[i]==exp);
            assert(controle_pwm(&c,(led_t)i)==((mask&(1u<<i))?exp:0));
        }
        controle_ajustar(&c,500,-500);
        if(e.x!=LED_NENHUM)assert(c.percentual[e.x]==100);
        if(e.y!=LED_NENHUM)assert(c.percentual[e.y]==0);
        controle_ajustar(&c,-500,500);
        if(e.x!=LED_NENHUM)assert(c.percentual[e.x]==0);
        if(e.y!=LED_NENHUM)assert(c.percentual[e.y]==100);
    }
    controle_rgb_t c;controle_init(&c);
    controle_alternar(&c,4);controle_ajustar(&c,70,0);
    controle_alternar(&c,3);controle_ajustar(&c,25,90);
    assert(controle_pwm(&c,LED_B)==70);
    controle_alternar(&c,4);assert(controle_pwm(&c,LED_B)==0);
    controle_alternar(&c,4);assert(controle_pwm(&c,LED_B)==70);
    controle_alternar(&c,1);eixos_rgb_t e=controle_eixos(&c);
    assert(e.x==LED_G && e.y==LED_B);
    puts("OK: 8 combinacoes, saturacao, prioridade, PWM efetivo e memoria.");
}
