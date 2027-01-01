cmake_minimum_required(VERSION 3.13)

set(PICO_BOARD pico_w CACHE STRING "Placa da BitDogLab")
include(pico_sdk_import.cmake)
project(SeletorOneHot8_Auxiliar_FPGA C CXX ASM)
set(CMAKE_C_STANDARD 11)
set(CMAKE_C_STANDARD_REQUIRED ON)
set(CMAKE_CXX_STANDARD 17)
set(CMAKE_EXPORT_COMPILE_COMMANDS ON)
if(NOT CMAKE_BUILD_TYPE AND NOT CMAKE_CONFIGURATION_TYPES)
    set(CMAKE_BUILD_TYPE Release CACHE STRING "Perfil de compilação" FORCE)
endif()
if(NOT PICO_BOARD STREQUAL "pico_w")
    message(FATAL_ERROR "Use -DPICO_BOARD=pico_w para esta BitDogLab")
endif()
pico_sdk_init()

set(FREERTOS_KERNEL_PATH "${CMAKE_CURRENT_LIST_DIR}/lib/FreeRTOS-Kernel" CACHE PATH "Kernel local" FORCE)
set(FREERTOS_CONFIG_FILE_DIRECTORY "${CMAKE_CURRENT_LIST_DIR}/inc")
set(importador "${FREERTOS_KERNEL_PATH}/portable/ThirdParty/GCC/RP2040/FreeRTOS_Kernel_import.cmake")
if(NOT EXISTS "${importador}")
    message(FATAL_ERROR "Confira a extração da pasta lib. Falta ${importador}")
endif()
include("${importador}")

set(fontes
    src/main.c
    src/aplicacao.c
    src/seletor.c
    Bibliotecas/src/placa.c
    Bibliotecas/src/joystick.c
    Bibliotecas/src/oled.c
)
add_executable(${PROJECT_NAME} ${fontes})
if(DEFINED MODO_B)
    if(NOT "${MODO_B}" MATCHES "^[01]$")
        message(FATAL_ERROR "MODO_B deve ser 0 (TOGGLE) ou 1 (PULSE)")
    endif()
    target_compile_definitions(${PROJECT_NAME} PRIVATE BTN_B_PULSE_MODE=${MODO_B})
endif()
target_include_directories(${PROJECT_NAME} PRIVATE inc Bibliotecas/inc)
set_source_files_properties(${fontes} PROPERTIES COMPILE_OPTIONS "-Wall;-Wextra;-Werror;-Wmissing-prototypes")
target_link_libraries(${PROJECT_NAME} PRIVATE
    pico_stdlib hardware_gpio hardware_adc hardware_dma hardware_irq hardware_i2c
    FreeRTOS-Kernel-Heap4
)

pico_enable_stdio_uart(${PROJECT_NAME} 0)
pico_enable_stdio_usb(${PROJECT_NAME} 1)
pico_set_program_name(${PROJECT_NAME} "${PROJECT_NAME}")
pico_add_extra_outputs(${PROJECT_NAME})
message(STATUS "${PROJECT_NAME} | ${PICO_BOARD} | SDK ${PICO_SDK_VERSION_STRING} | ${CMAKE_BUILD_TYPE}")
message(STATUS "FreeRTOS SMP | ${FREERTOS_KERNEL_PATH}")
