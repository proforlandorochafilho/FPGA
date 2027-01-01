#pragma once

// Valores em contagens do ADC de 12 bits. Y precisa sair do extremo para rearmar.
enum {
    X_ZERAR_ABAIXO = 500, X_LIGAR_A_PARTIR = 3800,
    Y_MINIMO = 500, Y_REARME_INFERIOR = 700,
    Y_REARME_SUPERIOR = 3600, Y_MAXIMO = 3800,
    AMOSTRAS_POR_EIXO = 3
};

// A tarefa de controle executa a cada 5 ms. Os períodos derivados usam ciclos inteiros.
enum {
    CICLO_MS = 5, ESTAVEL_MS = 20, JOYSTICK_MS = 30, SAIDA_MS = 50,
    OLED_MS = 80, LED_MEIO_PERIODO_MS = 250, RELATORIO_MS = 1000
};
_Static_assert(CICLO_MS > 0 && JOYSTICK_MS > 0 && SAIDA_MS > 0 &&
               JOYSTICK_MS % CICLO_MS == 0 && SAIDA_MS % CICLO_MS == 0,
               "Use periodos multiplos do ciclo de controle");
_Static_assert(Y_MINIMO < Y_REARME_INFERIOR && Y_REARME_INFERIOR < Y_REARME_SUPERIOR &&
               Y_REARME_SUPERIOR < Y_MAXIMO && Y_MAXIMO <= 4095 &&
               X_ZERAR_ABAIXO < X_LIGAR_A_PARTIR && X_LIGAR_A_PARTIR <= 4095,
               "Confira os limites do joystick");
_Static_assert(AMOSTRAS_POR_EIXO > 0 && AMOSTRAS_POR_EIXO <= 64, "Media invalida");
