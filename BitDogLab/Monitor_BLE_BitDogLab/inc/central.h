#pragma once
#include "painel.h"
typedef enum { NENHUMA, PROXIMO, CONECTAR, REINICIAR } tecla_t;
void central_init(void);
void central_tick(tecla_t tecla);
void central_tela(tela_t *tela);
