# Como uma pressão chega ao FPGA

[Voltar ao README](../README.md)

## 1. Entenda a regra antes de estudar o FreeRTOS

Leia [seletor.h](../inc/seletor.h) e [seletor.c](../src/seletor.c). O estado guarda a posição, a direção já reconhecida, o histórico dos dois botões e o nível auxiliar. Nenhum vetor de oito chaves precisa ser memorizado.

| Função | Responsabilidade |
|---|---|
| `seletor_iniciar` | Seleciona B0, zera o auxiliar e registra a condição inicial de B. |
| `selecionar_canal` | Avança em Y ≥ 3800, recua em Y ≤ 500 e fecha o ciclo entre 7 e 0. O extremo alto rearma abaixo de 3600 e o baixo acima de 700. |
| `mudou_estado` | Registra o início de cada leitura candidata e só confirma a mudança após 20 ms estáveis. |
| `atualizar_botoes` | Acompanha A e aplica PULSE ou TOGGLE ao auxiliar B8. |
| `compor_saidas` | Calcula a máscara do único canal habilitado e combina o auxiliar por OU bit a bit. |

Com B4 selecionado e A pressionado, `1u << 4` vale 16. Se B8 estiver ativo, o auxiliar vale `1u << 8`, ou 256. A combinação resulta em 272 (0x110). Ao soltar A, resta 256. Ao mover Y com A solto, a seleção muda e a saída continua 256.

## 2. Acompanhe as tarefas

[main.c](../src/main.c) prepara os GPIOs e a comunicação. Em [aplicacao.c](../src/aplicacao.c), `aplicacao_iniciar` cria duas filas, configura a afinidade e inicia o escalonador. [FreeRTOSConfig.h](../inc/FreeRTOSConfig.h) mantém a configuração SMP recebida.

| Tarefa | Núcleo | Prioridade | Operação |
|---|---|---|---|
| `controlar_seletor` | 0 | 4 | Lê A e B a cada 5 ms e Y a cada 30 ms. Escreve os GPIOs quando a palavra muda. |
| `piscar_led` | 1 | 2 | Alterna GP13 a cada 250 ms. |
| `atualizar_oled` | 1 | 1 | Aguarda mudanças e espaça atualizações em pelo menos 80 ms nominais. Tenta novamente se houver falha I2C. |
| `relatar_usb` | 1 | 1 | Imprime o canal, o modo, os nove bits e o hexadecimal quando recebe uma cópia. |

Somente a tarefa de controle modifica o seletor. Cada consumidor recebe sua própria fila de uma posição. A operação `xQueueOverwrite` substitui um estado pendente pelo mais recente. Assim a USB e a tela trabalham sem disputar uma mesma mensagem. Os tempos são parâmetros de software, sem garantia de latência elétrica exata.

## 3. Estude os periféricos

- [placa.c](../Bibliotecas/src/placa.c) — `placa_iniciar` usa `preparar_saida` para iniciar os pinos em zero. `botao_a_pressionado` e `botao_b_pressionado` interpretam nível baixo como pressão. `barramento_escrever` traduz cada posição em GPIO e aplica uma escrita mascarada. `led_vermelho_definir` controla o indicador de atividade.
- [joystick.c](../Bibliotecas/src/joystick.c) — `joystick_iniciar` reserva um canal DMA e configura ADC1. `joystick_ler_y` solicita três amostras e aguarda uma notificação. `ao_concluir_dma` interrompe a aquisição, reconhece a IRQ e acorda a tarefa para calcular a média.
- [oled.c](../Bibliotecas/src/oled.c) — `oled_iniciar` configura I2C1 e SSD1306. `oled_mostrar_seletor` monta o quadro. `desenhar` escreve o título e o indicador B8. `desenhar_valor` copia o 0 ou 1 original nas seis páginas inferiores. `enviar` verifica a transmissão com tempo limite.

## 4. Onde fazer alterações

Ajuste o modo de B e os tempos em [parametros.h](../inc/parametros.h). A ordem física dos GPIOs fica na tabela `pinos` de placa.c. Ajuste as regras em seletor.c e execute o [teste nativo](../testes/teste_seletor.c) antes de gravar. O [guia de CMake](../CMakeLista.bak) acompanha o arquivo ativo da raiz. O kernel permanece em lib/FreeRTOS-Kernel.
