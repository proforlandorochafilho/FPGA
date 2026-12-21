#ifndef OLED_RGB_H
#define OLED_RGB_H
#include "controle_rgb.h"
#include <stdbool.h>
bool oled_rgb_init(void);
bool oled_rgb_atualizar(const controle_rgb_t *c);
#endif
