#ifndef CONTROLE_RGB_H
#define CONTROLE_RGB_H
#include <stdint.h>
#include <stdbool.h>
typedef enum { LED_R=0, LED_G=1, LED_B=2, LED_NENHUM=-1 } led_t;
typedef struct {
    uint8_t habilitados;    /* bits 0:R, 1:G, 2:B */
    uint8_t percentual[3];  /* memoria independente por cor */
} controle_rgb_t;
typedef struct { led_t x, y; } eixos_rgb_t;
void controle_init(controle_rgb_t *c);
void controle_alternar(controle_rgb_t *c, uint8_t eventos);
eixos_rgb_t controle_eixos(const controle_rgb_t *c);
void controle_ajustar(controle_rgb_t *c, int dx, int dy);
uint8_t controle_pwm(const controle_rgb_t *c, led_t led);
#endif
