#include "oled_rgb.h"
#include "config.h"
#include "ssd1306_text.h"
#include "pico/stdlib.h"
#include "hardware/i2c.h"
#include <stdio.h>
#include <string.h>
#define W 128
#define H 64
static uint8_t fb[1+W*H/8];
static bool enviar(const uint8_t *b,size_t n){
    return i2c_write_timeout_us(i2c1,OLED_ENDERECO,b,n,false,35000)==(int)n;
}
static void texto(int x,int y,const char *s){ssd1306_draw_string(fb,x,y,s,W,H);}
bool oled_rgb_init(void){
    i2c_init(i2c1,OLED_I2C_HZ);
    gpio_set_function(OLED_SDA,GPIO_FUNC_I2C);
    gpio_set_function(OLED_SCL,GPIO_FUNC_I2C);
    gpio_pull_up(OLED_SDA);gpio_pull_up(OLED_SCL);
    sleep_ms(100);
    /* Mesmo controlador SSD1306 e enderecamento horizontal dos projetos anteriores. */
    const uint8_t init[]={0x00,0xAE,0xD5,0x80,0xA8,0x3F,0xD3,0,0x40,
      0x8D,0x14,0x20,0x00,0xA1,0xC8,0xDA,0x12,0x81,0x7F,0xD9,0xF1,0xDB,0x40,0xA4,0xA6,0xAF};
    return enviar(init,sizeof init);
}
bool oled_rgb_atualizar(const controle_rgb_t *c){
    memset(fb,0,sizeof fb);fb[0]=0x40;
    eixos_rgb_t e=controle_eixos(c);
    texto(0,0,"RGB PWM 1KHZ");
    /* Quatro elementos por linha: cor, estado/eixo, percentual efetivo e barra. */
    const char letras[]="RGB";
    for(int i=0;i<3;i++){
        int y=16+16*i;
        bool on=(c->habilitados&(1u<<i))!=0;
        char status= !on?'-':e.x==(led_t)i?'X':e.y==(led_t)i?'Y':'F';
        unsigned p=controle_pwm(c,(led_t)i);
        char s[17];
        snprintf(s,sizeof s,"%c %c %3u%%",letras[i],status,p);
        texto(0,y,s);
        /* Barra de 64 pixels no segundo page da linha, com borda. */
        unsigned off=1u+(unsigned)(y/8+1)*W;
        fb[off]=fb[off+65]=0xFF;
        unsigned fill=(p*64u+50u)/100u;
        for(unsigned j=0;j<64;j++)fb[off+1+j]=j<fill?0xFF:0x81;
        texto(72,y+8,on?"ON":"OFF");
    }
    const uint8_t janela[]={0x00,0x21,0,127,0x22,0,7};
    return enviar(janela,sizeof janela)&&enviar(fb,sizeof fb);
}
