#include "painel.h"
#include "ssd1306_text.h"
#include "pico/stdlib.h"
#include "hardware/i2c.h"
#include <string.h>
#include <stdio.h>

#define DISP 0x3C
static uint8_t fb[1025];
static bool pronto;
static unsigned pagina = 8;
static uint32_t tentativa;

static bool escrever(const uint8_t *p, size_t n) {
    return i2c_write_timeout_us(i2c1, DISP, p, n, false, 6500) == (int)n;
}
void painel_init(void) {
    i2c_init(i2c1, 400000);
    for (int gpio = 14; gpio <= 15; gpio++) {
        gpio_set_function(gpio, GPIO_FUNC_I2C);
        gpio_pull_up(gpio);
    }
}
void painel_tick(const tela_t *nova, uint32_t agora) {
    if (!pronto) {
        if ((int32_t)(agora - tentativa) < 0 && tentativa) return;
        tentativa = agora + 1500;
        const uint8_t cmd[] = {0x00,0xAE,0xD5,0x80,0xA8,0x3F,0xD3,0,0x40,
            0x8D,0x14,0x20,0,0xA1,0xC8,0xDA,0x12,0x81,0x7F,0xD9,0xF1,
            0xDB,0x40,0xA4,0xA6,0xAF};
        pronto = escrever(cmd, sizeof cmd);
        if (!pronto) return;
    }
    if (nova) {
        memset(fb, 0, sizeof fb);
        for (int i=0; i<8; i++) ssd1306_draw_string(fb, 0, 8*i, nova->lin[i], 128, 64);
        pagina = 0;
    }
    // Apenas uma página por chamada, para manter o rádio atendido.
    if (pagina >= 8) return;
    const uint8_t janela[] = {0, 0x21, 0, 127, 0x22, (uint8_t)pagina, (uint8_t)pagina};
    uint8_t dados[129] = {0x40};
    memcpy(dados+1, fb+1+pagina*128, 128);
    pronto = escrever(janela, sizeof janela) && escrever(dados, sizeof dados);
    if (!pronto) tentativa = agora + 1500;
    else pagina++;
}
