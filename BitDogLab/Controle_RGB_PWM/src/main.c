#include "pico/stdlib.h"
#include "FreeRTOS.h"
#include "task.h"
#include "tarefas_rgb.h"
int main(void){
    stdio_init_all();
    tarefas_rgb_inicializar();
    vTaskStartScheduler();
    panic("FreeRTOS retornou");
}
