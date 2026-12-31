#ifndef BDL_JOYSTICK_H
#define BDL_JOYSTICK_H

#include <stdbool.h>
#include <stdint.h>

typedef enum { EIXO_X, EIXO_Y } eixo_t;

// Chame uma vez dentro da tarefa do joystick, já fixada no núcleo 1.
// Esta tarefa reserva sua notificação direta de índice 0 para o DMA.
void joystick_inicializar(void);

// A mesma tarefa lê um eixo de cada vez. A média de três amostras fica
// entre 0 e 4095. Em caso de falha, devolve false e preserva *media.
bool joystick_ler_eixo(eixo_t eixo, uint16_t *media, uint32_t limite_ms);

#endif
