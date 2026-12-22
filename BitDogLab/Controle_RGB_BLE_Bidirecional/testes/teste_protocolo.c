#include "protocolo.h"
#include <assert.h>
#include <stdio.h>
#include <string.h>
int main(void){
    controle_rgb_t a={7,{20,50,100}},b={5,{99,47,0}};
    rgb_rx_t ra={0},rb={0};uint8_t p[RGB_FRAME_SIZE];
    controle_rgb_t off=rgb_output(&ra,0);assert(off.habilitados==0);
    rgb_encode(p,1,0x42444c31,65535,&a);
    const uint8_t golden[]={1,1,0x31,0x4c,0x44,0x42,255,255,7,20,50,100};
    assert(!memcmp(p,golden,sizeof golden));
    assert(rgb_accept(&rb,p,12,1,0x42444c31,100));
    assert(!rgb_accept(&rb,p,12,1,0x42444c31,200));assert(rb.stamp==100);
    rgb_encode(p,1,0x42444c31,0,&a);assert(rgb_accept(&rb,p,12,1,0x42444c31,300));
    assert(rgb_fresh(&rb,799));assert(!rgb_fresh(&rb,800));
    off=rgb_output(&rb,800);assert(off.habilitados==0);
    rgb_encode(p,2,0x42444c31,1,&b);
    assert(rgb_accept(&ra,p,12,2,0x42444c31,300));
    controle_rgb_t o=rgb_output(&ra,350);
    assert(controle_pwm(&o,LED_R)==99 && controle_pwm(&o,LED_G)==0 && controle_pwm(&o,LED_B)==0);
    p[10]=101;assert(!rgb_accept(&ra,p,12,2,0x42444c31,400));
    rgb_encode(p,2,0x42444c31,2,&b);
    assert(!rgb_accept(&ra,p,11,2,0x42444c31,400));
    assert(!rgb_accept(&ra,p,12,1,0x42444c31,400));
    assert(!rgb_accept(&ra,p,12,2,0x42444c32,400));
    p[8]=8;assert(!rgb_accept(&ra,p,12,2,0x42444c31,400));
    rgb_encode(p,2,0x42444c31,2,&b);
    assert(rgb_accept(&ra,p,12,2,0x42444c31,UINT32_MAX-100));
    assert(rgb_fresh(&ra,50));assert(!rgb_fresh(&ra,500));
    ra=(rgb_rx_t){0};rgb_encode(p,2,0x42444c31,1,&b);
    assert(rgb_accept(&ra,p,12,2,0x42444c31,20));
    puts("OK: protocolo, papeis, ID, faixas, sequencias, watchdog, reconexao e controle em dois sentidos.");
}
