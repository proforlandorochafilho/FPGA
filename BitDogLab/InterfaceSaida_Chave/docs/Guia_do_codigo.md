# Guia do código · Interface de saídas para FPGA

[Voltar ao projeto](../README.md) · [Guia do CMake](../CMakeLista.bak) · [Testes e bancada](../testes/README.md)

## 1. Siga o código pela ordem de execução

| Ordem | Arquivo | Pergunta para a leitura |
|---|---|---|
| 1 | [src/main.c](../src/main.c) | Quem prepara as saídas e inicia o escalonador? |
| 2 | [Bibliotecas/src/placa.c](../Bibliotecas/src/placa.c) | Como o nome CHAVE_A chega ao pino GP18? |
| 3 | [inc/parametros.h](../inc/parametros.h) | Onde alterar tempos, limites, modos e frequências? |
| 4 | [src/aplicacao.c](../src/aplicacao.c) | Como quatro funções dão origem a sete tarefas? |
| 5 | [src/filtros.c](../src/filtros.c) | Por que uma pressão ou um deslocamento gera uma única inversão? |
| 6 | [Bibliotecas/src/joystick.c](../Bibliotecas/src/joystick.c) | Quem inicia o DMA e quem avisa que as amostras chegaram? |
| 7 | [Bibliotecas/src/oled.c](../Bibliotecas/src/oled.c) | Como os sete bits se tornam linhas no OLED? |

Os contratos públicos ficam em [inc](../inc/) e [Bibliotecas/inc](../Bibliotecas/inc/). As funções de uso interno são `static`. Os drivers concentram o acesso ao hardware. A aplicação escolhe o que fazer com a leitura.

### Exemplo guiado · botão A

1. A entrada GP5 usa pull-up. Ao pressionar, a leitura elétrica vai a zero. A função `placa_botao_pressionado` converte esse nível em `true`.
2. A tarefa `Botao_A` consulta a entrada com intervalo nominal de 5 ms. A função `botao_mudou` aceita a mudança após a janela de 20 ms contada desde a última amostra compatível com o estado anterior. Um retorno ao estado anterior reinicia a contagem.
3. Em `ALTERNAR`, a pressão confirmada chama `placa_inverter_chave`. A soltura confirmada rearma a próxima pressão. Manter o botão pressionado conserva a saída.
4. A tarefa `Painel` lê o registrador de saída uma vez e extrai sete bits. O bit 0 representa GP18. Quando o valor muda, a tela é redesenhada.

O intervalo de amostragem afeta o instante de detecção. Os 20 ms configurados são a janela do filtro. O atraso físico medido desde o contato também depende da fase da amostragem e dos rebotes.

### Exemplo guiado · extremo de X

A tarefa de eixos seleciona ADC0. O DMA 1 copia três amostras de 12 bits da FIFO para a RAM. Ao concluir, a rotina de DMA_IRQ_1 reconhece a interrupção e notifica diretamente a tarefa. Ela calcula a média inteira e chama `eixo_entrou_em_extremo`. Em seguida, repete o processo para ADC1 com o DMA 2. Os dois eixos usam o mesmo conversor em sequência.

| Média de X | Região após a leitura | Efeito em GP4, partindo de zero |
|---:|---|---|
| 2048 | Centro | Continua 0 |
| 3800 | Máximo | Passa a 1 |
| 3600 | Máximo | Continua 1 |
| 3900 | Máximo | Continua 1 |
| 3599 | Centro | Rearma e continua 1 |
| 3800 | Máximo | Passa a 0 |

O extremo inferior é rearmado acima de 500. O superior é rearmado abaixo de 3600. Essa diferença entre entrada e saída é a **histerese**. O movimento da alavanca opera as chaves 4 a 7 sem precisar pressionar o botão central.

O limite de espera por transferência é 50 ms. Se expirar, a tarefa descarta a leitura. Após ler os dois eixos há uma pausa de 30 ms. A IRQ pertence ao núcleo da tarefa do joystick, que reserva a notificação de índice 0 para o DMA.

## 2. Entenda a divisão entre núcleos

| Tarefa | Núcleo | Prioridade | Pilha em palavras | Função |
|---|---:|---:|---:|---|
| Painel | 0 | 1 | 1024 | Consultar as sete saídas e atualizar o OLED |
| Onda_17 | 0 | 2 | 1024 | Gerar 5 Hz e comandar o LED azul |
| Eixos | 1 | 3 | 1024 | Converter leituras X e Y em eventos |
| Botao_A | 1 | 2 | 768 | Atender A |
| Botao_B | 1 | 1 | 768 | Atender B |
| Clique | 1 | 3 | 768 | Atender o botão central |
| Onda_28 | 1 | 1 | 1024 | Gerar 1 Hz |

O conjunto acima contém as sete tarefas da aplicação. O FreeRTOS também cria tarefas internas. Em `aplicacao_criar_tarefas`, cada linha da tabela fornece a função, o parâmetro, a pilha, a prioridade e a máscara de afinidade. A máscara 1 seleciona o núcleo 0 e a máscara 2 seleciona o núcleo 1. Números maiores de prioridade recebem preferência entre as tarefas prontas naquele núcleo.

As três tarefas de botão compartilham a função `tarefa_botao`. Cada instância guarda o próprio filtro na sua pilha. As duas ondas compartilham `tarefa_onda`, com frequências e saídas distintas. A tabela usa parâmetros com duração estática para preservar seus endereços depois que a função de criação retorna.

O SSD1306 usa I²C1, GP14 para SDA, GP15 para SCL, endereço 0x3C e 400 kHz. Só a tarefa Painel acessa o quadro de 128 × 64 pixels. Ela consulta as saídas a cada 80 ms mais o tempo de processamento. Em falha de envio, aguarda 500 ms e tenta inicializar o painel novamente. As outras tarefas continuam independentes.

### Experimentos de configuração

Edite [inc/parametros.h](../inc/parametros.h), recompile e grave novamente. Altere um parâmetro por vez.

| Experimento | Ajuste | Resultado esperado |
|---|---|---|
| Botão momentâneo | `MODO_A` para `SEGUIR` | GP18 acompanha o botão após filtrar as duas bordas |
| Pulso no joystick | `MODO_X_MAX` para `PULSAR` | GP4 sobe por 150 ms, uma vez por entrada no extremo |
| Segunda frequência | `FREQUENCIA_GP17_HZ` para `2` | GP17 permanece 250 ms em cada nível |

No modo opcional de pulso, a tarefa dos eixos espera o término do pulso antes de prosseguir. A leitura dos botões, as ondas e a atualização da tela continuam. Os modos de fábrica usam `ALTERNAR` nas sete chaves.

Com um tick de 1 ms, o meio período vale 500 dividido pela frequência em hertz. Use valores inteiros positivos que dividam 500 sem resto. As verificações de compilação sinalizam combinações inválidas. O uso de prazos absolutos reduz a deriva acumulada. A latência do escalonador ainda pode variar a posição das bordas.

## Como compilar

### Pela extensão Raspberry Pi Pico no VS Code

1. Clone o repositório e inicialize o submódulo, conforme o [README](../README.md). A raiz do projeto fica em `FPGA/BitDogLab/InterfaceSaida_Chave`.
2. Selecione **Raspberry Pi Pico → Import Project**. Aponte para a raiz que contém [CMakeLists.txt](../CMakeLists.txt), `inc`, `src`, `Bibliotecas` e `lib`. A pasta `src` contém apenas código.
3. Use **Pico W (pico_w)**, SDK **2.3.1**, compilador **15_2_Rel1** e **Release**. Mantenha a integração com CMake Tools desmarcada no fluxo do curso. O projeto também foi compilado com SDK 2.1.1 e GCC 14.2.1.
4. Execute **Compile Project**. O CMake mostra a pasta do FreeRTOS e os seis fontes. A extensão pode acrescentar o cabeçalho de configuração ao arquivo ativo e gerar `.vscode`. Depois da importação, reabra pela opção **Open Folder**.
5. Use **Run** para gravar pela extensão ou copie `build\InterfaceSaida_Chave.uf2` para a unidade RPI-RP2 com a placa em BOOTSEL. Confira o primeiro ensaio no [roteiro de bancada](../testes/README.md).

### Pelo Windows PowerShell

Execute na raiz do projeto, em uma sessão com os componentes da extensão instalados no perfil do usuário. Os ajustes abaixo valem somente para a sessão atual. No exemplo, o clone fica em `C:\FPGA`. Ajuste o caminho e as versões à instalação local.

```powershell
Set-Location -LiteralPath 'C:\FPGA\BitDogLab\InterfaceSaida_Chave'
$base = Join-Path $env:USERPROFILE '.pico-sdk'
$env:PICO_SDK_PATH = Join-Path $base 'sdk\2.3.1'
$env:PICO_TOOLCHAIN_PATH = Join-Path $base 'toolchain\15_2_Rel1'
$cmake = Join-Path $base 'cmake\v4.3.4\bin\cmake.exe'
$ninja = Join-Path $base 'ninja\v1.13.2\ninja.exe'
$picotoolDir = Join-Path $base 'picotool\2.3.1\picotool'
$picotool = Join-Path $picotoolDir 'picotool.exe'
$env:Path = "$env:PICO_TOOLCHAIN_PATH\bin;$picotoolDir;$env:Path"
& $cmake -S . -B build -G Ninja "-DCMAKE_MAKE_PROGRAM=$ninja" `
    "-Dpicotool_DIR=$picotoolDir" -DPICO_BOARD=pico_w -DCMAKE_BUILD_TYPE=Release
if ($LASTEXITCODE -ne 0) { throw 'A configuração falhou.' }
& $cmake --build build
if ($LASTEXITCODE -ne 0) { throw 'A compilação falhou.' }
& $picotool info -a '.\build\InterfaceSaida_Chave.uf2'
if ($LASTEXITCODE -ne 0) { throw 'O picotool não reconheceu o firmware.' }
```

O alvo é criado na raiz do projeto. O ELF e o UF2 ficam diretamente em `build`. Se mudar de instalação, escolha uma nova pasta de compilação com `-B` e use a mesma pasta nas etapas seguintes. Evite copiar caches entre máquinas.

## O que mudou

| Projeto recebido | Organização atual | Motivo |
|---|---|---|
| Dois arquivos CMake da aplicação | Um [CMakeLists.txt](../CMakeLists.txt) e um [CMakeLista.bak](../CMakeLista.bak) comentado | Rastrear cada fonte, biblioteca e saída em um só lugar |
| Uma função por botão | Uma função com três instâncias | Compartilhar a regra e preservar cada estado |
| ADC, DMA X, DMA Y e IRQ separados | [joystick.c](../Bibliotecas/src/joystick.c) | Concentrar o controle do único ADC e a recuperação após timeout |
| Lista de pinos repetida no OLED | [placa.c](../Bibliotecas/src/placa.c) entrega sete bits | Impedir divergência entre pinos e linhas |
| Mutex e vários módulos gráficos | Um único escritor e quadro estático no OLED | Evitar compartilhamento e alocação desnecessários |
| Duas tarefas escreviam no LED azul | Apenas GP17 controla GP12 | Dar ao LED uma referência definida de 5 Hz |
| Afinidade das ondas sob uma macro divergente | `xTaskCreateAffinitySet` nas sete tarefas | Fixar cada tarefa ao núcleo previsto |
| GP17 em prioridade 0 e atrasos relativos | GP17 em prioridade 2 e prazos periódicos nas duas ondas | Dar precedência a GP17 durante o envio do OLED |
| Versões alternativas, sensores e palavras binárias inativos | Somente seis fontes de firmware e sete cabeçalhos, incluindo FreeRTOSConfig.h | Permitir identificar o que faz parte da interface |

### Sobre a biblioteca

O FreeRTOS permanece em `lib/FreeRTOS-Kernel`. No GitHub, o [submódulo aponta para a revisão 03db672](https://github.com/FreeRTOS/FreeRTOS-Kernel/tree/03db672b8f45db24aa99f12051f7cf86746b9ed9). O arquivo [inc/FreeRTOSConfig.h](../inc/FreeRTOSConfig.h) mantém dois núcleos, tick de 1 kHz e heap de 128 KiB. O alvo `FreeRTOS-Kernel-Heap4` fornece o alocador.

Em um clone existente, rode o comando abaixo na raiz do repositório FPGA antes de importar o projeto.

```powershell
git submodule update --init -- BitDogLab/InterfaceSaida_Chave/lib/FreeRTOS-Kernel
```

As verificações executadas e as medições pendentes estão em [testes/README.md](../testes/README.md).
