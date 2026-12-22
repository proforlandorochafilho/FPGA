#include "controle_rgb.h"
void controle_init(controle_rgb_t *c) { *c = (controle_rgb_t){0}; }
void controle_alternar(controle_rgb_t *c, uint8_t eventos) {
    c->habilitados ^= eventos & 7u;
}
eixos_rgb_t controle_eixos(const controle_rgb_t *c) {
    eixos_rgb_t e = {LED_NENHUM, LED_NENHUM};
    /* Prioridade fixa A/R > B/G > JOY/B; seleciona no maximo 2. */
    for (int i=0; i<3; ++i) {
        if (!(c->habilitados & (1u<<i))) continue;
        if (e.x == LED_NENHUM) e.x = (led_t)i;
        else { e.y = (led_t)i; break; }
    }
    return e;
}
static void ajustar(controle_rgb_t *c, led_t led, int delta) {
    if (led == LED_NENHUM) return;
    int v = (int)c->percentual[led] + delta;
    c->percentual[led] = (uint8_t)(v < 0 ? 0 : v > 100 ? 100 : v);
}
void controle_ajustar(controle_rgb_t *c, int dx, int dy) {
    eixos_rgb_t e = controle_eixos(c);
    ajustar(c,e.x,dx);
    ajustar(c,e.y,dy);
}
uint8_t controle_pwm(const controle_rgb_t *c, led_t led) {
    if ((int)led < 0 || (int)led > 2) return 0;
    return (c->habilitados & (1u<<led)) ? c->percentual[led] : 0;
}
