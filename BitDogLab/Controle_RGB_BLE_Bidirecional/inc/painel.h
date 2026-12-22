#pragma once
#include <stdbool.h>
#include <stdint.h>
typedef struct { char lin[8][17]; } tela_t;
void painel_init(void);
void painel_tick(const tela_t *nova, uint32_t agora);
