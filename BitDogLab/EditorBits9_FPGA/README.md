# EditorBits9_FPGA • BitDogLab

**Escolha um bit, escreva 0 ou 1 e observe a palavra nas nove saídas.** A BitDogLab funciona como um painel de chaves digitais para testar entradas de um FPGA. O firmware roda na Pico W. O FPGA precisa de um projeto próprio para receber os sinais.

![Exemplo de ligação com B8 e B0 ativos, nos GPIOs 28 e 18](docs/barramento.svg)

[Guia das funções](docs/FUNCOES.md) · [Parâmetros](inc/parametros.h) · [CMake explicado](CMakeLista.bak) · [Projetos FPGA](../../README.md)

Neste projeto os nove pinos mantêm valores digitais editáveis. Para a prática com **sete chaves e dois sinais periódicos**, consulte [InterfaceSaida_Chave](../InterfaceSaida_Chave/README.md).

## Primeira experiência

Ao ligar a placa com o joystick em repouso, o OLED indica **BIT 0** e mostra **0** em tamanho grande. A palavra inicial é 000000000. O LED vermelho alterna a cada 250 ms.

| Comando | Efeito |
|---|---|
| A • GP5 | Zera os nove bits. |
| B • GP6 | Coloca os nove bits em 1 (511 ou 0x1FF). |
| Y • GP27, ADC1 | Avança uma posição a partir de 3800, recua em 500 ou menos. B8 e B0 são vizinhos. |
| X • GP26, ADC0 | Escreve 1 a partir de 3800 ou 0 abaixo de 500. De 500 a 3799 conserva o valor. |
| Clique do joystick • GP22 | Sem função, conforme a inicialização original. |

Os botões atuam uma vez por pressão. A palavra permanece até outro comando. Para um novo passo no mesmo sentido, volte Y ao centro. O extremo alto rearma abaixo de 3600 e o baixo acima de 700. Em diagonal, primeiro muda a seleção, depois escreve. X mantido no extremo continua escrevendo a cada leitura. Os nomes dos eixos seguem os canais do projeto recebido.

O OLED SSD1306 de 128 × 64 usa I2C1 a 400 kHz, endereço 0x3C, SDA em GP14 e SCL em GP15. O título identifica a posição, enquanto o algarismo grande mostra somente o valor daquela posição. A USB serial apresenta a palavra inteira em hexadecimal e binário, de B8 até B0.

## Ligação ao FPGA

Use entradas do FPGA compatíveis com lógica de 3,3 V e terra comum. Os números são GPIOs da Pico W. As nove saídas são ativas em nível alto.

| Bit | B8 | B7 | B6 | B5 | B4 | B3 | B2 | B1 | B0 |
|---|---|---|---|---|---|---|---|---|---|
| GPIO | 28 | 17 | 16 | 8 | 9 | 4 | 20 | 19 | 18 |
| Peso | 256 | 128 | 64 | 32 | 16 | 8 | 4 | 2 | 1 |

Exemplo com apenas B8 e B0 ligados → **100000001 = 0x101 = 257**. A escrita mascarada atualiza os nove GPIOs em conjunto. Não há sinal de clock ou de validação no barramento. O projeto receptor deve considerar que a palavra chega de forma assíncrona.

## Como recompilar no Windows

A partir de uma pasta de trabalho no PowerShell, clone o repositório e inicialize somente o FreeRTOS deste projeto. O ZIP automático do GitHub não contém o código do submódulo.

```powershell
git clone https://github.com/proforlandorochafilho/FPGA.git
Set-Location -LiteralPath '.\FPGA'
```

Se já tem o repositório, abra o PowerShell na raiz da cópia atualizada de FPGA e comece aqui.

```powershell
git submodule update --init --recursive -- BitDogLab/EditorBits9_FPGA/lib/FreeRTOS-Kernel
Set-Location -LiteralPath '.\BitDogLab\EditorBits9_FPGA'
Test-Path -LiteralPath '.\lib\FreeRTOS-Kernel\tasks.c'
```

1. Confirme o retorno `True`. O [kernel fixado](https://github.com/FreeRTOS/FreeRTOS-Kernel/tree/03db672b8f45db24aa99f12051f7cf86746b9ed9) fica em `lib/FreeRTOS-Kernel`.
2. No VS Code, abra a extensão Raspberry Pi Pico e escolha **Import Project**. Selecione a pasta que contém este README e o CMakeLists.txt da raiz.
3. Escolha **pico_w**, SDK **2.3.1** e perfil **Release**. Deixe a extensão gerar a configuração local. Use **Compile Project**.
4. Confira `build\EditorBits9_FPGA.elf` e `build\EditorBits9_FPGA.uf2`. Grave o UF2 recém-gerado na placa em BOOTSEL ou use a opção de execução da extensão.

Alternativa no PowerShell com CMake, Ninja, compilador ARM e picotool configurados no ambiente da Pico. Ajuste a versão do SDK se necessário.

```powershell
# Execute na pasta EditorBits9_FPGA que contém o CMakeLists.txt.
$env:PICO_SDK_PATH = "$env:USERPROFILE\.pico-sdk\sdk\2.3.1"
cmake -S . -B build -G Ninja -DPICO_BOARD=pico_w -DCMAKE_BUILD_TYPE=Release
if ($LASTEXITCODE -ne 0) { throw 'Falha na configuração' }
cmake --build build
if ($LASTEXITCODE -ne 0) { throw 'Falha na compilação' }
Get-Item -LiteralPath '.\build\EditorBits9_FPGA.elf', '.\build\EditorBits9_FPGA.uf2'
$PT = "$env:USERPROFILE\.pico-sdk\picotool\2.3.1\picotool\picotool.exe"
& $PT info -a '.\build\EditorBits9_FPGA.uf2'
```

O nome esperado é EditorBits9_FPGA. Se o cache mencionar outra pasta ou placa, configure em uma pasta de build nova. O arquivo **CMakeLista.bak** explica o CMakeLists.txt da raiz por blocos.

## Roteiro de leitura do código

O [guia das funções](docs/FUNCOES.md) acompanha uma edição desde o movimento do joystick até a escrita nos GPIOs e explica como a fila liga os dois núcleos.

| Ordem | Arquivo | O que observar |
|---|---|---|
| 1 | src/main.c | Preparação da placa e início da aplicação |
| 2 | inc/parametros.h | Tempos, número de amostras e limites |
| 3 | inc/editor.h e src/editor.c | Seleção circular, máscaras e filtro dos botões |
| 4 | src/aplicacao.c e inc/aplicacao.h | Tarefas, afinidade e comunicação por fila |
| 5 | Bibliotecas/inc e Bibliotecas/src | Interfaces e implementação de placa, joystick e OLED |
| 6 | inc/FreeRTOSConfig.h e lib/FreeRTOS-Kernel | Configuração SMP e kernel preservados |

### Distribuição das tarefas

| Núcleo | Tarefa | Prioridade | Período nominal |
|---|---|---|---|
| 0 | Controle | 4 | Botões a cada 5 ms, joystick a cada 30 ms e barramento a cada 50 ms |
| 1 | Painel | 1 | Consulta a cada 80 ms e relatório USB em mudanças observadas ou após 1 s |
| 1 | LED | 2 | 250 ms ligado, 250 ms desligado em GP13 |

Apenas Controle altera a palavra. A tarefa lê Y e X em sequência, com três amostras por eixo. Ao completar cada transferência, a interrupção DMA_IRQ_1 acorda a tarefa. Um canal DMA reservado dinamicamente atende aos dois eixos.

Depois de escrever as saídas, Controle substitui o conteúdo de uma fila de uma posição. Painel consulta a última cópia e redesenha a tela quando muda o bit ou seu valor. O painel pode pular estados intermediários rápidos. O LED indica atividade da tarefa de sinalização.

### Mudanças em relação ao projeto recebido

- As rotinas de seis bits, tarefas inativas, animações, fontes excedentes e configurações antigas de máquina ficaram fora da aplicação. O driver OLED desenha apenas os caracteres necessários.
- O filtro exige 20 ms de estabilidade tanto na pressão quanto na soltura. Antes havia um intervalo mínimo entre mudanças aceitas. Uma tecla pressionada na partida precisa ser solta e pressionada novamente.
- Se os dois eventos forem reconhecidos no mesmo ciclo, A tem precedência. Um evento de botão prevalece sobre X naquele ciclo. A leitura seguinte de X pode voltar a editar o bit.
- O controle começa sem esperar pela conexão USB. O OLED tem tempo limite de comunicação e nova tentativa em caso de falha.
- O CMake da raiz lista as seis fontes do firmware. O código de testes é compilado separadamente. A pasta `lib/FreeRTOS-Kernel` permanece na posição original como submódulo Git.

## Verificação

Em um computador com GCC nativo, execute na raiz do projeto.

```powershell
gcc -std=c11 -Wall -Wextra -Werror -Iinc src/editor.c testes/teste_editor.c -o teste_editor.exe
.\teste_editor.exe
```

O teste percorre 512 palavras × 9 posições, limites de X e Y, navegação circular, rebote e retorno do contador de tempo. Para a placa, faça os dois ensaios abaixo.

1. **Comandos gerais.** Com a alavanca centralizada, monitore GP18 e GP28. Pressione B e depois A. Os dois canais devem subir e depois descer. Confira 0x1FF e 0x000 na USB.
2. **Seleção individual.** Reinicie em repouso. Coloque X no extremo alto e solte para ligar B0. Leve Y ao extremo baixo e solte para selecionar B8. Repita o comando de X. Confira BIT 8, valor 1, e 0x101 na USB. GP18 deve permanecer alto quando GP28 subir.

Validação em software realizada com GCC ARM 14.2.1, Pico SDK 2.1.1 (ELF e UF2) e 2.3.1 (ELF). Os ensaios físicos acima ainda precisam ser executados na bancada.
