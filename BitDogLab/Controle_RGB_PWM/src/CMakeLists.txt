# Base: CMakeLists(20261221-213343).txt do professor (pasta src).
set(APP_TARGET ${PROJECT_NAME})

add_executable(${APP_TARGET}
    main.c
    tarefas_rgb.c
    controle_rgb.c
    botoes.c
    joystick.c
    pwm_rgb.c
    oled_rgb.c
    ssd1306_text.c
)

# Mantem a saida em build/, compatível com a gravacao existente.
set_target_properties(${APP_TARGET} PROPERTIES
    RUNTIME_OUTPUT_DIRECTORY ${CMAKE_BINARY_DIR}
)

target_sources(${APP_TARGET} PRIVATE
    ${FREERTOS_KERNEL_PATH}/portable/MemMang/heap_4.c
)

target_include_directories(${APP_TARGET} PRIVATE
    ${CMAKE_CURRENT_LIST_DIR}
    ${CMAKE_CURRENT_LIST_DIR}/../inc
)

target_link_libraries(${APP_TARGET}
    pico_stdlib
    FreeRTOS-Kernel
    hardware_gpio
    hardware_adc
    hardware_i2c
    hardware_pwm
    hardware_clocks
)

pico_enable_stdio_usb(${APP_TARGET} 1)
pico_enable_stdio_uart(${APP_TARGET} 0)
pico_add_extra_outputs(${APP_TARGET})
