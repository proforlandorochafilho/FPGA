#pragma once

// Chamar as duas funções na mesma tarefa, depois de iniciar o escalonador.
void joystick_iniciar(void);
void joystick_ler(unsigned *x, unsigned *y);
