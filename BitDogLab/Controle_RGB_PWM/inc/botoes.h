#ifndef BOTOES_H
#define BOTOES_H
#include <stdint.h>
void botoes_init(void);
/* Um bit por nova pressao confirmada, nunca por repeticao ao segurar. */
uint8_t botoes_eventos(uint32_t agora_ms);
#endif
