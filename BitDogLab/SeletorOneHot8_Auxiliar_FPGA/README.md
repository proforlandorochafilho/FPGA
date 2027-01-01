# Seletor One-Hot 8 + auxiliar para FPGA

![Seletor One-Hot com B4 em GP9 e B8 em GP28 ativos. A palavra de saída é 100010000 em binário, ou 272 em decimal.](docs/seletor.svg)

**Mova Y para escolher um canal. Segure A para ativá-lo. Use B para comandar GP28 de forma independente.**

A BitDogLab com Pico W funciona como um painel de oito comandos momentâneos e uma chave auxiliar. O firmware em C usa os dois núcleos do RP2040 com FreeRTOS SMP. A lógica que recebe os sinais no FPGA fica a cargo da prática escolhida.

[Guia das funções](docs/FUNCOES.md) · [Configurações](inc/parametros.h) · [CMake comentado](CMakeLista.bak) · [Teste da lógica](testes/teste_seletor.c)

[Comparar com o EditorBits9_FPGA](../EditorBits9_FPGA/README.md) · [Voltar ao repositório FPGA](../../README.md)

## Qual projeto usar?

| Característica | SeletorOneHot8_Auxiliar_FPGA | EditorBits9_FPGA |
|---|---|---|
| Objetivo | Acionar um canal por vez e um auxiliar | Montar uma palavra de nove bits |
| Y | Escolhe B0 a B7 | Escolhe B0 a B8 |
| X | Sem função | Escreve 0 ou 1 |
| A | Mantém o canal escolhido ativo enquanto pressionado | Zera todos os bits |
| B | Controla apenas B8 | Liga todos os bits |
| Estados de saída | 18 | 512 |

**One-hot** significa que um único bit do grupo está ligado. Com A solto, todos os oito ficam desligados. Esse caso também é chamado de *one-hot-or-zero*. São nove possibilidades para o grupo, multiplicadas pelos dois estados independentes de B8.

## Primeiro uso

1. Ligue a placa com os botões soltos e o joystick centralizado. O OLED mostra **BIT 0**, um **0** grande e o indicador lateral **B8** em zero.
2. Leve Y ao extremo alto e volte ao centro. O título passa a **BIT 1**. Com A solto, a seleção muda sem ligar uma saída.
3. Pressione A. O dígito grande passa a **1** e GP19 sobe. Mantendo A pressionado, avance mais um canal. GP19 desliga e GP20 liga.
4. Pressione B. GP28 sobe e o indicador lateral acompanha B8. Solte A e observe que GP28 continua sob controle de B.

O valor grande usa os desenhos originais de 25 × 48 pixels. O LED vermelho em GP13 alterna a cada 250 ms. O clique do joystick e o eixo X ficam sem função.

## Como escolher o comportamento de B

Em [inc/parametros.h](inc/parametros.h), altere somente o valor da definição e recompile.

```c
#define BTN_B_PULSE_MODE 1
```

| Valor | Comportamento de B8 / GP28 |
|---|---|
| **1 • PULSE** | Padrão. Fica alto durante a pressão confirmada e baixo após a soltura confirmada. A largura depende de quem pressiona. |
| **0 • TOGGLE** | Cada nova pressão confirmada inverte o estado. Soltar conserva o último nível. Reiniciar zera o estado. |

A é sempre momentâneo. As duas teclas usam filtro de 20 ms para pressão e soltura. Como no código recebido, B pressionado na partida exige soltar e pressionar novamente. A mantido na partida pode ativar o canal após a estabilização.

## Ligação e leitura dos sinais

Use terra comum e entradas do FPGA compatíveis com 3,3 V. A tabela usa números de GPIO da Pico W. Confira a correspondência com as restrições de pinos da placa FPGA utilizada.

| Sinal | B7 | B6 | B5 | B4 | B3 | B2 | B1 | B0 | Auxiliar B8 |
|---|---|---|---|---|---|---|---|---|---|
| GPIO | 17 | 16 | 8 | 9 | 4 | 20 | 19 | 18 | 28 |

A usa GP5, B usa GP6 e Y usa GP27/ADC1. O OLED SSD1306 de 128 × 64 usa I2C1 a 400 kHz em GP14 (SDA) e GP15 (SCL), endereço 0x3C.

### Exemplo com B4 selecionado

| A | Auxiliar | USB em B8…B0 | GPIOs ativos |
|---|---|---|---|
| Solto | 0 | `000000000` | Nenhum |
| Pressionado | 0 | `000010000` | GP9 |
| Solto | 1 | `100000000` | GP28 |
| Pressionado | 1 | `100010000` | GP28 e GP9 |

A escrita mascarada evita desligar o grupo inteiro por software antes de alterar B8. O barramento é assíncrono em relação ao FPGA. O receptor precisa considerar diferenças de propagação entre pinos. O OLED e a USB mostram o estado mais recente e podem omitir transições curtas.

## Importação no Windows

O GitHub distribui o [FreeRTOS-Kernel](https://github.com/FreeRTOS/FreeRTOS-Kernel/tree/03db672b8f45db24aa99f12051f7cf86746b9ed9) como submódulo em `lib/FreeRTOS-Kernel`. O ZIP automático do GitHub omite os arquivos desse submódulo.

Para uma primeira instalação, abra o PowerShell na pasta onde deseja guardar o repositório.

```powershell
git clone https://github.com/proforlandorochafilho/FPGA.git
Set-Location -LiteralPath '.\FPGA'
```

Se já possui uma cópia atualizada, comece na raiz de FPGA. Estes comandos inicializam apenas o kernel do seletor.

```powershell
git submodule update --init --recursive -- BitDogLab/SeletorOneHot8_Auxiliar_FPGA/lib/FreeRTOS-Kernel
Set-Location -LiteralPath '.\BitDogLab\SeletorOneHot8_Auxiliar_FPGA'
Test-Path -LiteralPath '.\lib\FreeRTOS-Kernel\tasks.c'
```

1. Confira se o último comando retorna `True` e mantenha o terminal na pasta do seletor.
2. No VS Code, use **Raspberry Pi Pico → Import Project**. Escolha a pasta do CMakeLists.txt da raiz, placa **pico_w**, SDK **2.3.1** e perfil **Release**.
3. Use **Compile Project** e confira o nome do arquivo. Grave `build\SeletorOneHot8_Auxiliar_FPGA.uf2` na placa em BOOTSEL ou use a opção de execução da extensão.

### Alternativa em PowerShell

Com CMake, Ninja e ferramentas ARM disponíveis, abra o terminal na raiz do projeto.

```powershell
$env:PICO_SDK_PATH = "$env:USERPROFILE\.pico-sdk\sdk\2.3.1"
Test-Path -LiteralPath '.\lib\FreeRTOS-Kernel\portable\ThirdParty\GCC\RP2040\FreeRTOS_Kernel_import.cmake'
cmake -S . -B build -G Ninja -DPICO_BOARD=pico_w -DCMAKE_BUILD_TYPE=Release
if ($LASTEXITCODE -ne 0) { throw 'Falha na configuração' }
cmake --build build
if ($LASTEXITCODE -ne 0) { throw 'Falha na compilação' }
Get-Item -LiteralPath '.\build\SeletorOneHot8_Auxiliar_FPGA.uf2'
```

Para comparar os dois modos sem editar o cabeçalho, configure pastas distintas.

```powershell
cmake -S . -B build_pulse -G Ninja -DMODO_B=1
cmake --build build_pulse
cmake -S . -B build_toggle -G Ninja -DMODO_B=0
cmake --build build_toggle
```

A opção MODO_B fica no cache da respectiva pasta e prevalece sobre o cabeçalho. Para voltar a usar o cabeçalho, reconfigure essa pasta com `-UMODO_B`.

## Ensaios de bancada

Use 2 V/div, acoplamento DC e disparo de borda a 1,65 V como ponto de partida.

1. **Troca de canal.** CH1 em GP18 e CH2 em GP19. Comece em B0, mantenha A pressionado e avance para B1. Use Single na subida de CH2, inicialmente a 200 ms/div. Espere a queda de CH1 e a subida de CH2. Amplie a transição para investigar o intervalo entre as bordas.
2. **Independência de B8.** CH1 em GP18 e CH2 em GP28. Mantenha A pressionado em B0. Arme Single na subida de CH2 e pressione B. CH1 deve permanecer alto. Em PULSE, CH2 desce ao soltar B. Em TOGGLE, desce na próxima pressão. Para investigar pulsos curtos em CH1, arme também uma captura na queda de CH1 antes de atuar em B, mantendo A pressionado.

## Testes no computador

Use GCC nativo no PowerShell, na raiz do projeto. Os testes de fronteira pressupõem os parâmetros de fábrica.

```powershell
foreach ($modo in 0,1) {
    gcc -std=c11 -Wall -Wextra -Werror -Iinc "-DBTN_B_PULSE_MODE=$modo" src/seletor.c testes/teste_seletor.c -o teste_seletor.exe
    if ($LASTEXITCODE -ne 0) { throw 'Falha na compilação do teste' }
    .\teste_seletor.exe
    if ($LASTEXITCODE -ne 0) { throw 'Falha no teste' }
}
```

Os testes cobrem as 18 combinações, os limites de navegação, o filtro, a partida e a passagem do contador de tempo por zero. Firmware compilado com SDK 2.1.1 nos dois modos (ELF e UF2) e SDK 2.3.1 no padrão (ELF). A validação elétrica fica para os ensaios acima.
