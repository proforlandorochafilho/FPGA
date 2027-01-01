#pragma once

// GP28 (B8). Escolha 1 para acompanhar a pressão ou 0 para reter o estado.
// A opção -DBTN_B_PULSE_MODE do compilador permite testar os dois modos.
#ifndef BTN_B_PULSE_MODE
#define BTN_B_PULSE_MODE 1
#endif
_Static_assert(BTN_B_PULSE_MODE == 0 || BTN_B_PULSE_MODE == 1, "Modo B invalido");

// As leituras do ADC vão de 0 a 4095. Limiares distintos evitam repetir um passo.
enum {
    Y_MINIMO = 500, Y_REARME_INFERIOR = 700,
    Y_REARME_SUPERIOR = 3600, Y_MAXIMO = 3800, AMOSTRAS_Y = 3
};
enum {
    CICLO_MS = 5, ESTAVEL_MS = 20, JOYSTICK_MS = 30,
    OLED_MS = 80, LED_MEIO_PERIODO_MS = 250
};
_Static_assert(Y_MINIMO >= 0 && Y_MINIMO < Y_REARME_INFERIOR &&
               Y_REARME_INFERIOR < Y_REARME_SUPERIOR &&
               Y_REARME_SUPERIOR < Y_MAXIMO && Y_MAXIMO <= 4095, "Limites de Y");
_Static_assert(AMOSTRAS_Y > 0 && AMOSTRAS_Y <= 64, "Media de 1 a 64 leituras");
_Static_assert(CICLO_MS > 0 && JOYSTICK_MS > 0 && JOYSTICK_MS % CICLO_MS == 0 &&
               ESTAVEL_MS > 0 && OLED_MS > 0 && LED_MEIO_PERIODO_MS > 0, "Confira os tempos");
