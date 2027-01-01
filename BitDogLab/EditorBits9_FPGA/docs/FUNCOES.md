# Como o comando chega ao FPGA

[Voltar ao projeto](../README.md) · [Parâmetros](../inc/parametros.h) · [Testes](../testes/teste_editor.c)

## Acompanhe uma edição

Parta da palavra 1, com B0 ligado e selecionado. Leve Y ao mínimo e deixe X no centro. O índice passa de 0 para 8, mas a palavra continua valendo 1. O OLED passa a mostrar **BIT 8** com valor **0**. Agora centralize Y e leve X ao máximo. A máscara de B8 vale `1u << 8`, ou 256. A operação `1 | 256` resulta em **257**. GP28 sobe e GP18 continua alto.

O tipo [Editor](../inc/editor.h) mantém três informações. `palavra` contém os nove níveis de saída, `selecionado` identifica o bit em edição e `extremo_y` registra se o joystick já provocou um passo. Alterar a seleção por si só preserva os níveis.

## Inicialização e tarefas

| Função | O que faz |
|---|---|
| [main](../src/main.c) | Prepara a placa, inicializa a comunicação padrão e inicia a aplicação. |
| [aplicacao_iniciar](../src/aplicacao.c) | Cria uma fila de um elemento, fixa as três tarefas nos respectivos núcleos e inicia o escalonador. |
| [controlar_saidas](../src/aplicacao.c) | Mantém o único estado editável. A cada ciclo verifica os botões, processa os eixos quando chega o momento e publica a palavra ao atualizar as saídas. |
| [atualizar_painel](../src/aplicacao.c) | Consulta a fila sem consumir a cópia, extrai o valor com `(palavra >> bit) & 1u` e evita redesenhos desnecessários. |
| [relatar_palavra](../src/aplicacao.c) | Envia pela USB o hexadecimal e os nove bits do mais significativo ao menos significativo. |
| [piscar_led](../src/aplicacao.c) | Alterna o LED vermelho. O piscar confirma a execução dessa tarefa, sem verificar o FPGA. |

`xQueueOverwrite` substitui a cópia anterior. `xQueuePeek` permite consultar o último estado mesmo quando a palavra permanece constante. Se duas escritas ocorrerem entre leituras do painel, apenas a mais recente será apresentada. Para observar as transições elétricas, use o osciloscópio.

## Regras de edição em [editor.c](../src/editor.c)

| Função | Entrada e resultado |
|---|---|
| `nova_pressao` | Recebe o histórico de um botão, a leitura e o tempo em ms. Retorna verdadeiro uma vez após 20 ms estáveis. Uma soltura estável permite outra pressão. |
| `aplicar_joystick` | Processa Y antes de X. Soma ou subtrai um índice em ciclo de nove posições. Usa OU para ligar o bit e E com máscara invertida para desligá-lo. |
| `aplicar_botoes` | A grava zero e B grava `0x1FF`. Se ambos forem reconhecidos no mesmo ciclo, A vence. A seleção permanece. |

Uma alteração em X pode ser substituída pelo comando de botão no mesmo ciclo. Se X continuar no extremo, a amostragem seguinte volta a editar a posição. Centralize X antes de testar A e B.

## Drivers de hardware

### [Placa e saídas](../Bibliotecas/src/placa.c)

- `placa_iniciar` habilita os resistores de pull-up nos botões e usa `preparar_saida` para iniciar os LEDs e o barramento em zero.
- `botao_a_pressionado` e `botao_b_pressionado` convertem o nível elétrico baixo em verdadeiro.
- `barramento_escrever` percorre a tabela de GPIOs a partir de B0 e usa `gpio_put_masked` para atualizar apenas os nove pinos da interface.
- `led_vermelho_definir` controla GP13.

### [Joystick, ADC e DMA](../Bibliotecas/src/joystick.c)

1. `joystick_iniciar` configura ADC0 e ADC1, reserva um canal DMA e registra a interrupção DMA_IRQ_1 no núcleo da tarefa.
2. `joystick_ler` solicita a média de Y e, em seguida, a de X.
3. `ler_media` esvazia a fila do ADC, seleciona o eixo e inicia a transferência de três amostras. A tarefa aguarda uma notificação.
4. `ao_concluir_dma` interrompe a conversão contínua, reconhece a interrupção e notifica a tarefa. A média é calculada após o retorno à tarefa.

### [OLED SSD1306](../Bibliotecas/src/oled.c)

- `oled_iniciar` prepara I2C1 e configura o controlador. `enviar` verifica se todos os bytes foram transmitidos dentro do tempo limite.
- `oled_mostrar_bit` aceita índices de 0 a 8 e valores de 0 a 1. Prepara o quadro e envia as oito páginas.
- `desenhar` monta o cabeçalho. `desenhar_valor` copia os desenhos originais de **25 × 48 pixels** nas seis páginas inferiores. Para mudar apenas a aparência do valor, consulte a tabela `valores`.

## Onde fazer alterações

| Objetivo | Arquivo | Verificação |
|---|---|---|
| Ajustar limites e tempos | [parametros.h](../inc/parametros.h) | Atualize os testes de fronteira se mudar os limites. |
| Trocar a ligação com o FPGA | [placa.c](../Bibliotecas/src/placa.c) | Mantenha a ordem B0 a B8 e confira as restrições de pinos do FPGA. |
| Alterar a ação dos botões | [editor.c](../src/editor.c) | Execute o teste nativo antes de gravar. |
| Estudar os núcleos e prioridades | [aplicacao.c](../src/aplicacao.c) e [FreeRTOSConfig.h](../inc/FreeRTOSConfig.h) | Confira afinidade, períodos e uso da fila. |
| Entender a compilação | [CMakeLista.bak](../CMakeLista.bak) | Faça as alterações no [CMakeLists.txt](../CMakeLists.txt) ativo. |
