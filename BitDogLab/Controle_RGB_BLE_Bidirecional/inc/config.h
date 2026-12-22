#ifndef CONFIG_H
#define CONFIG_H
/* BitDogLab / RP2040. Ajuste somente aqui se sua revisao diferir. */
#define PIN_LED_R 13u
#define PIN_LED_G 11u
#define PIN_LED_B 12u
#define PIN_BOTAO_A 5u
#define PIN_BOTAO_B 6u
#define PIN_BOTAO_JOY 22u
#define PIN_JOY_X 26u
#define PIN_JOY_Y 27u
#define ADC_JOY_X 0u
#define ADC_JOY_Y 1u
/* 0: crescente ADC = positivo; 1: inverte o sentido fisico. */
#define JOY_INVERTER_X 0
#define JOY_INVERTER_Y 0
#define JOY_CENTRO 2048
#define JOY_CAL_TOL 256
#define JOY_CAL_OSC_MAX 64
#define JOY_SAIR_ZERO 512
#define JOY_VOLTAR_ZERO 384
#define JOY_ADC_MIN 128
#define JOY_ADC_MAX 3968
#define JOY_AMOSTRAS 8u
#define PERIODO_BOTOES_MS 5u
#define PERIODO_ADC_MS 10u
#define PERIODO_CONTROLE_MS 10u
#define DEBOUNCE_MS 30u
#define OLED_PERIODO_MS 50u
#define OLED_SDA 14u
#define OLED_SCL 15u
#define OLED_ENDERECO 0x3Cu
#define OLED_I2C_HZ 400000u
#define PWM_FREQ_HZ 1000u
#define PWM_WRAP 4095u
/* LED de catodo comum: 0. Para anodo comum: 1. */
#define PWM_INVERTER 0
#endif
