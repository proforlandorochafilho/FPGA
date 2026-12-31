#ifndef BDL_OLED_H
#define BDL_OLED_H

#include <stdbool.h>
#include <stdint.h>

// Uma única tarefa é dona do barramento e da memória da tela.
// Em caso de falha de comunicação, as duas operações devolvem false.
bool oled_inicializar(void);

// O bit 0 representa a chave 1 e o bit 6 representa a chave 7.
// Envia o quadro completo, inclusive na primeira chamada com estados = 0.
bool oled_mostrar_chaves(uint8_t estados);

#endif
