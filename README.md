# FPGA

![FPGA do básico ao avançado](assets/FPGA_Capa_GitHub.jpg)

Projetos em SystemVerilog e interfaces de apoio em C para práticas de laboratório com FPGAs, organizados por placa.

| Placa | Projeto | Práticas |
|---|---|---|
| Tang Primer 25K Dock | [Gerador de sinais para osciloscópio](Tang_Primer_25K/Gerador_de_Sinais/README.md) | Frequência, ciclo ativo, disparo por largura de pulso e defasagem |
| ColorLight-i9 v7.2 | [Gerador de sinais para osciloscópio](ColorLight_i9/Gerador_de_Sinais/README.md) | Frequência, ciclo ativo, disparo por largura de pulso e defasagem; 20 saídas simultâneas no P3 |
| BitDogLab · Pico W | [Interface de saídas para FPGA](BitDogLab/InterfaceSaida_Chave/README.md) | Sete chaves digitais com botões e joystick, indicação no OLED e ondas de 5 Hz e 1 Hz |
| BitDogLab · Pico W | [Editor de nove bits para FPGA](BitDogLab/EditorBits9_FPGA/README.md) | Seleção pelo joystick, comandos A e B, OLED e nove saídas digitais com FreeRTOS SMP |
| BitDogLab · Pico W | [Seletor One-Hot 8 + auxiliar](BitDogLab/SeletorOneHot8_Auxiliar_FPGA/README.md) | Y seleciona um de oito canais, A aciona o canal e B controla GP28 em PULSE ou TOGGLE |

Os guias dos projetos reúnem as instruções de compilação de cada placa, a pinagem e o primeiro teste com o osciloscópio.
