#ifndef JOYSTICK_H
#define JOYSTICK_H
#include <stdint.h>
typedef struct { int x,y; } passos_joy_t;
void joystick_init(void);
typedef struct { int x,y; } amostra_joy_t;
/* Apos inicializar, somente a tarefa ADC chama esta funcao. */
amostra_joy_t joystick_ler_amostra(void);
/* Somente a tarefa de controle altera o estado do filtro/rearme. */
passos_joy_t joystick_passos(amostra_joy_t amostra, uint32_t agora_ms);
/* Ao trocar selecao, exige retorno ao centro para cada eixo. */
void joystick_rearmar(void);
#endif
