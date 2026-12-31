#ifndef INTERFACE_PLACA_H
#define INTERFACE_PLACA_H

#include <stdbool.h>
#include <stdint.h>

// A ordem coincide com a numeração no OLED. O primeiro índice vale zero.
typedef enum {
    CHAVE_A, CHAVE_B, CHAVE_CLIQUE,
    CHAVE_X_MAX, CHAVE_X_MIN, CHAVE_Y_MAX, CHAVE_Y_MIN,
    TOTAL_CHAVES
} chave_t;

typedef enum { ONDA_GP17, ONDA_GP28 } onda_t;

void placa_inicializar(void);
// Apenas as primeiras três chaves possuem um botão físico.
bool placa_botao_pressionado(chave_t chave);
void placa_escrever_chave(chave_t chave, bool nivel);
void placa_inverter_chave(chave_t chave);
uint8_t placa_ler_chaves(void);
void placa_escrever_onda(onda_t onda, bool nivel);

#endif
