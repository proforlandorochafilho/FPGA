cmake_minimum_required(VERSION 3.13)

# BitDogLab | InterfaceSaida_Chave | Guia de leitura em CMakeLista.bak
# 1. Placa e SDK
set(PICO_BOARD pico_w CACHE STRING "Placa da BitDogLab")
if(NOT PICO_BOARD STREQUAL "pico_w")
    message(FATAL_ERROR "Selecione pico_w para esta interface.")
endif()
include("${CMAKE_CURRENT_LIST_DIR}/pico_sdk_import.cmake")

# 2. Projeto e ferramentas
project(InterfaceSaida_Chave C CXX ASM)
set(CMAKE_C_STANDARD 11)
set(CMAKE_C_STANDARD_REQUIRED ON)
set(CMAKE_CXX_STANDARD 17)
set(CMAKE_EXPORT_COMPILE_COMMANDS ON)
if(NOT CMAKE_BUILD_TYPE)
    set(CMAKE_BUILD_TYPE Release CACHE STRING "Tipo de compilacao" FORCE)
endif()
pico_sdk_init()
if(NOT PICO_PLATFORM STREQUAL "rp2040")
    message(FATAL_ERROR "A porta local do FreeRTOS requer o RP2040.")
endif()
if(NOT TARGET pico_stdio_usb)
    message(FATAL_ERROR "Instale o Pico SDK completo, incluindo lib/tinyusb.")
endif()

# 3. FreeRTOS SMP local e sua configuração
set(FREERTOS_KERNEL_PATH "${CMAKE_CURRENT_LIST_DIR}/lib/FreeRTOS-Kernel"
    CACHE PATH "FreeRTOS incluido neste projeto" FORCE)
set(FREERTOS_CONFIG_FILE_DIRECTORY "${CMAKE_CURRENT_LIST_DIR}/inc")
set(porta "${FREERTOS_KERNEL_PATH}/portable/ThirdParty/GCC/RP2040")
foreach(arquivo IN ITEMS
        "${FREERTOS_CONFIG_FILE_DIRECTORY}/FreeRTOSConfig.h"
        "${FREERTOS_KERNEL_PATH}/tasks.c"
        "${FREERTOS_KERNEL_PATH}/portable/MemMang/heap_4.c"
        "${porta}/FreeRTOS_Kernel_import.cmake"
        "${porta}/port.c")
    if(NOT EXISTS "${arquivo}")
        message(FATAL_ERROR "Projeto incompleto. Arquivo ausente: ${arquivo}")
    endif()
endforeach()
include("${porta}/FreeRTOS_Kernel_import.cmake")
if(NOT TARGET FreeRTOS-Kernel-Heap4)
    message(FATAL_ERROR "A porta local nao forneceu FreeRTOS-Kernel-Heap4.")
endif()

# 4. Fontes da aplicação e drivers da placa
set(fontes
    src/main.c
    src/aplicacao.c
    src/filtros.c
    Bibliotecas/src/placa.c
    Bibliotecas/src/joystick.c
    Bibliotecas/src/oled.c
)
add_executable(InterfaceSaida_Chave ${fontes})

# 5. Cabeçalhos e avisos locais
target_include_directories(InterfaceSaida_Chave PRIVATE inc Bibliotecas/inc)
set_source_files_properties(${fontes} PROPERTIES
    COMPILE_OPTIONS "-Wall;-Wextra;-Werror;-Wmissing-prototypes")

# 6. Bibliotecas e gerenciador de memória
target_link_libraries(InterfaceSaida_Chave PRIVATE
    pico_stdlib
    hardware_gpio
    hardware_adc
    hardware_dma
    hardware_irq
    hardware_i2c
    FreeRTOS-Kernel-Heap4
)

# 7. Console e arquivos de saída
pico_enable_stdio_uart(InterfaceSaida_Chave 0)
pico_enable_stdio_usb(InterfaceSaida_Chave 1)
pico_set_program_name(InterfaceSaida_Chave "InterfaceSaida_Chave")
pico_add_extra_outputs(InterfaceSaida_Chave)

# 8. Conferência no terminal
message(STATUS "[Interface] ${PICO_BOARD} | SDK ${PICO_SDK_VERSION_STRING} | ${CMAKE_BUILD_TYPE}")
message(STATUS "[Interface] Compilador: ${CMAKE_C_COMPILER} ${CMAKE_C_COMPILER_VERSION}")
message(STATUS "[Interface] FreeRTOS: ${FREERTOS_KERNEL_PATH} | Heap4")
message(STATUS "[Interface] Configuracao: ${FREERTOS_CONFIG_FILE_DIRECTORY}/FreeRTOSConfig.h")
foreach(fonte IN LISTS fontes)
    message(STATUS "  Fonte C = ${fonte}")
endforeach()
