// Leia este arquivo primeiro. A placa prepara os pinos e a aplicação
// estabelece o trabalho de cada núcleo antes de entregar o controle ao RTOS.
#include <stdio.h>
#include "pico/stdlib.h"
#include "FreeRTOS.h"
#include "task.h"

#include "aplicacao.h"
#include "placa.h"

int main(void) {
    stdio_init_all();
    placa_inicializar();
    puts("InterfaceSaida_Chave | 7 chaves e 2 ondas");

    // Esta verificação também é executada em Release, com NDEBUG definido.
    if (!aplicacao_criar_tarefas()) {
        panic("Falha ao criar as tarefas da interface");
    }

    vTaskStartScheduler();
    panic("O escalonador nao iniciou");
}
