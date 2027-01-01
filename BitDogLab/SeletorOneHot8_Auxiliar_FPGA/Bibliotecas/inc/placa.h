#pragma once
#include <stdbool.h>
#include <stdint.h>

void placa_iniciar(void);
bool botao_a_pressionado(void);
bool botao_b_pressionado(void);
void led_vermelho_definir(bool ligado);
void barramento_escrever(uint16_t palavra);
