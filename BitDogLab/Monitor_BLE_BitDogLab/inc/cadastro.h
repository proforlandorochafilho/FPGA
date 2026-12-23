#pragma once
#include "central.h"
/* Chamadas exclusivas da tarefa de radio, antes de iniciar o CYW43. */
bool cadastro_iniciar(bool forcar, uint32_t agora);
bool cadastro_tick(tecla_t tecla, bool soltas, uint32_t agora);
void cadastro_tela(tela_t *t);
