# BitDogLab como painel de entradas para FPGA

![Diagrama funcional da BitDogLab com as chaves 1 e 4 em nível alto no OLED. GP18 e GP4 enviam esses níveis ao FPGA. GP17 gera 5 Hz e GP28 gera 1 Hz.](docs/BitDogLab_FPGA.svg)

**Pressione A e solte.** O pino GP18 continua em nível alto, o OLED mostra `Chave 1: 1` e o FPGA pode ler esse bit. Pressione A outra vez para voltar a zero. Esse é o princípio das sete chaves digitais deste projeto.

A BitDogLab fornece **sete sinais de comando e duas ondas quadradas** para experimentar circuitos digitais. Você pode montar uma palavra binária, testar uma tabela-verdade ou observar como o FPGA responde a sinais periódicos. O firmware é escrito em C e utiliza os dois núcleos do RP2040 com FreeRTOS SMP.

[Mapa dos sinais](#mapa-dos-sinais) · [Leitura do OLED](#como-ler-o-oled) · [Primeiro ensaio](#primeiro-ensaio-com-o-fpga) · [Compilação](#como-compilar-e-gravar) · [Guia do código](docs/Guia_do_codigo.md)

## Mapa dos sinais

O sentido da ligação é **saída da BitDogLab → entrada do FPGA**. A coluna da direita sugere nomes de sinais em SystemVerilog. Os pinos físicos do FPGA dependem da placa e do arquivo de restrições do seu projeto.

| OLED | Comando na BitDogLab | Entrada do RP2040 | Saída da BitDogLab | Entrada sugerida no FPGA |
|---|---|---|---|---|
| Chave 1 | Botão A | GP5 | **GP18** | `chaves[0]` |
| Chave 2 | Botão B | GP6 | **GP19** | `chaves[1]` |
| Chave 3 | Clique do joystick | GP22 | **GP20** | `chaves[2]` |
| Chave 4 | X máximo | GP26 · ADC0 | **GP4** | `chaves[3]` |
| Chave 5 | X mínimo | GP26 · ADC0 | **GP9** | `chaves[4]` |
| Chave 6 | Y máximo | GP27 · ADC1 | **GP8** | `chaves[5]` |
| Chave 7 | Y mínimo | GP27 · ADC1 | **GP16** | `chaves[6]` |
| — | Onda automática de 5 Hz | — | **GP17** | `onda_5hz` |
| — | Onda automática de 1 Hz | — | **GP28** | `onda_1hz` |

A ilustração é um diagrama funcional. A posição dos conectores e o sentido físico dos eixos devem ser conferidos na placa usada na bancada.

## Como operar os comandos

### Botões A e B

Cada botão funciona como uma chave com retenção. A controla GP18 e B controla GP19. Uma pressão confirmada inverte apenas a sua saída. Manter o botão pressionado conserva o estado. A soltura prepara o próximo acionamento.

Experimente esta sequência com a placa recém-iniciada e os botões soltos.

| Ação | Chave 1 · GP18 | Chave 2 · GP19 | O que observar |
|---|:---:|:---:|---|
| Inicializar | 0 | 0 | As duas saídas começam em zero |
| Pressionar e soltar A | 1 | 0 | A primeira continua ligada |
| Pressionar e soltar B | 1 | 1 | As duas podem ficar ligadas juntas |
| Pressionar e soltar A | 0 | 1 | A segunda conserva seu estado |
| Pressionar e soltar B | 0 | 0 | Retorno à condição inicial |

O contato fechado leva a entrada do RP2040 a zero. O programa interpreta esse nível como uma pressão. As tarefas leem os botões a cada 5 ms e aplicam uma janela de 20 ms para filtrar o rebote mecânico.

### Joystick · um clique e quatro movimentos

- **Pressionar a alavanca para baixo, como um botão**, alterna a chave 3 em GP20. Evite inclinar a alavanca ao clicar.
- **Deslocar a alavanca sem clicar** aciona as chaves 4 a 7. Leve a alavanca a uma extremidade, observe qual linha mudou e solte para voltar ao centro.
- **Repetir o mesmo movimento** desliga a chave que havia sido ligada. Manter a alavanca no extremo provoca um único acionamento.

Os nomes X e Y seguem o firmware. A primeira experiência com o OLED permite associar direita, esquerda, cima e baixo aos quatro extremos elétricos da sua montagem. Como os eixos são avaliados separadamente, uma diagonal pode acionar duas chaves se ambos ultrapassarem os limites.

<details>
<summary>Por que o joystick não fica alternando quando está parado no extremo?</summary>

O ADC fornece valores de 0 a 4095. O programa calcula a média de três amostras por eixo, transferidas por DMA. A entrada e o rearme usam limites distintos. Essa diferença chama-se **histerese**.

| Extremo | Produz um comando | Permite um novo comando no mesmo extremo |
|---|---|---|
| Máximo | Média ≥ 3800 | Média < 3600 |
| Mínimo | Média ≤ 300 | Média > 500 |

Por exemplo, X em 3800 liga a chave 4. Passar por 3700 e voltar a 3800 conserva o estado. Voltar a 3500 rearma a detecção. Ao atingir 3800 novamente, a chave 4 desliga.

</details>

## Como ler o OLED

A primeira linha exibe **SELECIONE**. Cada uma das sete linhas seguintes mostra o número da chave e o nível comandado, `0` ou `1`. O OLED SSD1306 de 128 × 64 pixels usa I²C1 em GP14 e GP15.

**Reproduza a imagem de abertura.** Comece com as sete saídas em zero. Pressione e solte A. Em seguida, mova apenas o eixo X até o extremo que ativa a chave 4 e volte ao centro. As linhas 1 e 4 permanecem em `1`. As outras cinco ficam em `0`.

| Leitura | Valor do exemplo |
|---|---|
| OLED de cima para baixo, da chave 1 à 7 | `1 0 0 1 0 0 0` |
| Pinos em nível alto entre as sete chaves | GP18 e GP4 |
| Vetor do FPGA na ordem `chaves[6:0]` | `7'b0001001` |
| Valor decimal | 9, pois os bits 3 e 0 valem 8 e 1 |

O primeiro item do OLED corresponde ao **bit menos significativo**. Com sete bits independentes, o painel permite selecionar 128 combinações, de 0 a 127.

A tarefa do OLED consulta o registrador de saída do RP2040 em intervalos de aproximadamente 80 ms, além do processamento, e redesenha o quadro quando há mudança. A tela mostra o comando enviado. Confira a tensão no pino com o osciloscópio e a recepção no FPGA com a lógica do seu projeto. As duas ondas ficam fora das sete linhas do display.

## Primeiro ensaio com o FPGA

Comece com dois fios de sinal e uma referência comum. Com as placas desligadas, confira no esquema do kit quais entradas do banco de I/O aceitam lógica de 3,3 V. Configure os pinos escolhidos como **entradas**, conecte GND a GND e ligue GP18 e GP19 às duas entradas. Evite interligar duas saídas.

Uma porta lógica XOR permite conferir as quatro combinações de A e B. No módulo SystemVerilog, use `chaves[0]` para A e `chaves[1]` para B. O exemplo abaixo calcula a saída lógica.

```systemverilog
module teste_chaves (
    input  logic [1:0] chaves,
    output logic       resultado
);
    assign resultado = chaves[0] ^ chaves[1];
endmodule
```

Associe `resultado` a uma saída disponível do FPGA. Se usar um LED ativo em nível baixo, considere a inversão na indicação visual. Percorra a sequência da tabela de A e B. O resultado lógico esperado é **0 → 1 → 0 → 1 → 0**. Ele vale 1 sempre que apenas uma das duas chaves está ligada.

### Ondas para o osciloscópio

| Sinal | Frequência nominal | Período | Tempo em nível alto | Ciclo ativo |
|---|---:|---:|---:|---:|
| GP17 · LED azul em sincronia | 5 Hz | 200 ms | 100 ms | 50% |
| GP28 | 1 Hz | 1 s | 500 ms | 50% |

Use CH1 em GP17 e CH2 em GP28, com 200 ms/div e disparo na subida de CH2. Em uma janela de dois segundos, procure dez ciclos em CH1 e dois em CH2. As ondas são geradas por tarefas periódicas e podem apresentar pequenas variações de tempo. Ao usá-las em lógica síncrona, trate-as como entradas externas ao domínio de clock do FPGA.

## Como mudar o comportamento das chaves

Edite [inc/parametros.h](inc/parametros.h), recompile e grave o firmware. As sete chaves saem configuradas em `ALTERNAR`.

| Modo | Comandos que o aceitam | Efeito |
|---|---|---|
| `ALTERNAR` | Todos | Inverte o estado uma vez por acionamento e o mantém até novo comando ou reinício |
| `SEGUIR` | A, B e clique | A saída fica em 1 enquanto o botão estiver pressionado, após a filtragem |
| `PULSAR` | Quatro extremos dos eixos | A saída fica em 1 por 150 ms a cada entrada válida no extremo |

Para comparar os três modos em uma mesma prática, altere as definições existentes para estas opções e mantenha as demais como estão.

```c
#define MODO_A       SEGUIR
#define MODO_B       ALTERNAR
#define MODO_X_MAX   PULSAR
```

Assim, GP18 acompanha a duração da pressão de A, GP19 guarda o estado de B e GP4 produz um pulso de duração definida por `PULSO_EIXO_MS`. Durante esse pulso, a tarefa de leitura dos dois eixos espera. As tarefas dos botões, do OLED e das ondas continuam em execução.

## Como compilar e gravar

O FreeRTOS acompanha o projeto como submódulo Git em `lib/FreeRTOS-Kernel`. Para obter o código completo a partir de um terminal, execute

```powershell
git clone --recurse-submodules https://github.com/proforlandorochafilho/FPGA.git
Set-Location -LiteralPath '.\FPGA\BitDogLab\InterfaceSaida_Chave'
```

Se o repositório já estiver clonado e atualizado, execute na raiz de `FPGA`

```powershell
git submodule update --init -- BitDogLab/InterfaceSaida_Chave/lib/FreeRTOS-Kernel
Set-Location -LiteralPath '.\BitDogLab\InterfaceSaida_Chave'
```

1. No VS Code, abra **Raspberry Pi Pico → Import Project** e selecione a pasta `BitDogLab/InterfaceSaida_Chave`, onde está o [CMakeLists.txt](CMakeLists.txt).
2. Selecione **Pico W**, SDK **2.3.1**, toolchain **15_2_Rel1** e **Release**. Mantenha a integração com CMake Tools desmarcada no fluxo da extensão.
3. Execute **Compile Project**. O firmware fica em `build/InterfaceSaida_Chave.uf2`.
4. Grave com **Run** ou copie o UF2 para a unidade RPI-RP2 em modo BOOTSEL. Inicie com a alavanca centralizada e os botões soltos.

## Para estudar o projeto

| Material | Conteúdo |
|---|---|
| [Guia do código](docs/Guia_do_codigo.md) | Fluxo do programa, sete tarefas, afinidade nos dois núcleos, filtros e DMA |
| [CMake comentado](CMakeLista.bak) | Seleção do kernel local, compilação, bibliotecas e geração do UF2 |
| [Testes e bancada](testes/README.md) | Verificação dos filtros, integração do FreeRTOS e roteiro de medição |

**Validação desta revisão.** Compilação para Pico W com SDKs 2.1.1 e 2.3.1 e testes de software concluídos. A confirmação física da versão reorganizada na BitDogLab e no FPGA permanece pendente.

**Autor** · Prof. Orlando Donato Rocha Filho · Instituto Federal do Maranhão (IFMA)
