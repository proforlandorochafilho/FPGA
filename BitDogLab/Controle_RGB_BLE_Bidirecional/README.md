# Controle RGB PWM Bidirecional via Bluetooth LE — BitDogLab V1

**Autor:** Prof. Orlando Donato Rocha Filho  
**Instituição:** Instituto Federal do Maranhão — IFMA

Firmware modular em linguagem C para duas placas BitDogLab
(RP2040 / Raspberry Pi Pico W), utilizando FreeRTOS SMP,
Bluetooth Low Energy (BLE), PWM de hardware, joysticks,
botões e displays OLED SSD1306.

O projeto demonstra a implementação de um sistema embarcado
distribuído com comunicação bidirecional sem fio, no qual
cada BitDogLab controla o LED RGB da outra placa de forma
independente e simultânea.

## Arquitetura da comunicação Bluetooth

![Arquitetura RGB BLE bidirecional](docs/Arquitetura_RGB_BLE_Bidirecional.png)

As duas BitDogLabs executam FreeRTOS SMP, utilizando os dois
núcleos de processamento de cada RP2040.

| Placa | Papel BLE | Função |
| --- | --- | --- |
| BitDogLab 1 — P1 | Central / Cliente GATT | Controla o LED RGB de P2 |
| BitDogLab 2 — P2 | Periférico / Servidor GATT | Controla o LED RGB de P1 |

A comunicação utiliza uma única conexão BLE, com transmissão
de comandos nos dois sentidos:

- P1 → P2: GATT Write com resposta.
- P2 → P1: GATT Notify.

Não é necessário utilizar celular, roteador Wi-Fi, computador
ou conexão com a internet durante a operação.

## Visualização das OLEDs

![Visualização das duas OLEDs](docs/OLEDs_RGB_BLE_Bidirecional.png)

Representação ilustrativa do funcionamento simultâneo das duas
placas, mostrando os percentuais RGB enviados e recebidos.

## Características principais

- Firmware desenvolvido em linguagem C.
- FreeRTOS SMP com dois núcleos por placa.
- Comunicação Bluetooth Low Energy utilizando BTstack.
- Controle RGB bidirecional e simultâneo.
- PWM de hardware com frequência nominal de 1 kHz.
- Resolução PWM de 12 bits.
- Ajuste independente dos canais vermelho, verde e azul.
- Controle de intensidade de 0% a 100%.
- Reconexão automática.
- Proteção contra perda de comunicação.
- Interface OLED para monitoramento dos comandos.
- Arquitetura modular e sincronização entre tarefas.

## Conceito de funcionamento

Ambas as placas executam o mesmo algoritmo de controle RGB.
As duas versões do firmware diferem principalmente quanto
ao papel desempenhado na comunicação Bluetooth.

```text
   BITDOGLAB P1                           BITDOGLAB P2
   Joystick + botões                      Joystick + botões
          |                                      |
   Seleção RGB local                      Seleção RGB local
          |        GATT WRITE (P1 -> P2)         |
          +-------------------------------------> LED RGB P2

   LED RGB P1 <-----------------------------------+
                   GATT NOTIFY (P2 -> P1)
```

O cliente GATT escreve o estado RGB com resposta ATT.

O servidor GATT envia seu estado RGB ao mesmo cliente por
notificações, após a inscrição no CCCD.

Não existem duas conexões Bluetooth simultâneas nem troca
dos papéis Central e Periférico durante a execução.

## Controle pelos botões e joystick

Cada placa possui memória independente dos três percentuais
RGB enviados à outra placa.

Todos os canais locais de comando começam desabilitados
e com intensidade de 0%.

O LED RGB físico de cada placa recebe exclusivamente os
comandos provenientes da outra BitDogLab.

| Ação | Efeito no LED da outra placa |
| --- | --- |
| Botão A | Habilita ou desabilita R — vermelho |
| Botão B | Habilita ou desabilita G — verde |
| Pressão do joystick | Habilita ou desabilita B — azul |
| Movimento do joystick X/Y | Ajusta a intensidade entre 0% e 100% |

### Associação dos eixos aos canais RGB

| Canais habilitados | Eixo X | Eixo Y | Canal fixo |
| --- | --- | --- | --- |
| Nenhum | - | - | - |
| R | R | - | - |
| G | G | - | - |
| B | B | - | - |
| R + G | R | G | - |
| R + B | R | B | - |
| G + B | G | B | - |
| R + G + B | R | G | B |

A prioridade dos canais é fixa:

```text
R > G > B
```

Foram preservadas as características do projeto anterior de
controle RGB PWM:

- Zona morta do joystick.
- Histerese.
- Debounce dos botões.
- Rearmamento dos eixos.
- Saturação entre 0% e 100%.
- Memória independente de intensidade.
- Velocidade nominal de ajuste entre 5 e 50 pontos
  percentuais por segundo.

Ao desabilitar um canal, sua saída efetiva é reduzida a 0%,
sem apagar o percentual armazenado.

Ao habilitá-lo novamente, o valor anteriormente armazenado
é restaurado.

Centralize o joystick após alterar a seleção dos canais.
Durante a inicialização, mantenha o joystick centralizado
para permitir a calibração.

## Mapeamento das GPIOs

| Periférico | GPIO |
| --- | --- |
| LED vermelho — R | GP13 |
| LED verde — G | GP11 |
| LED azul — B | GP12 |
| Botão A | GP5 |
| Botão B | GP6 |
| Botão do joystick | GP22 |
| Joystick X | GP26 / ADC0 |
| Joystick Y | GP27 / ADC1 |
| OLED SDA | GP14 |
| OLED SCL | GP15 |

### Configuração PWM

| Parâmetro | Configuração |
| --- | --- |
| Frequência nominal | 1 kHz |
| Resolução | 12 bits |
| TOP | 4095 |
| Faixa de ajuste | 0 a 100% |
| Geração | Hardware PWM do RP2040 |

### Configuração OLED

| Parâmetro | Configuração |
| --- | --- |
| Controlador | SSD1306 |
| Resolução | 128 × 64 pixels |
| Interface | I2C1 |
| Endereço | 0x3C |
| Frequência I2C | 400 kHz |

Em revisões da BitDogLab com os canais verde e azul
invertidos, ajuste os parâmetros `PIN_LED_G` e `PIN_LED_B`
no arquivo `inc/config.h`.

Se necessário, ajuste também `JOY_INVERTER_X` e
`JOY_INVERTER_Y`.

## Interface OLED

### Exemplo da BitDogLab 1

```text
BDL 1 CENT SMP
BLE OK RX OK
ENV P2 X:R Y:G
R050 G025 B000
SEL R G -
MEU LED P1
R000 G075 B010
T0123 R0123
```

### Exemplo da BitDogLab 2

```text
BDL 2 PERI SMP
BLE OK RX OK
ENV P1 X:G Y:B
R000 G075 B010
SEL - G B
MEU LED P2
R050 G025 B000
T0123 R0123
```

| Indicador | Significado |
| --- | --- |
| CENT | Central BLE |
| PERI | Periférico BLE |
| SMP | FreeRTOS Symmetric Multiprocessing |
| BLE OK | Comunicação GATT estabelecida |
| RX OK | Recepção recente de dados válidos |
| ENV P1/P2 | Comando destinado à outra placa |
| SEL | Canais selecionados |
| X/Y | Atribuição dos eixos |
| MEU LED | Percentuais aplicados ao LED local |
| T | Contador de transmissões |
| R | Contador de recepções |

Os contadores são exibidos módulo 10000.

Os valores apresentados em `MEU LED` correspondem aos
percentuais de PWM comandados ao hardware, não a uma
medição óptica da intensidade luminosa.

## Arquitetura FreeRTOS SMP

Cada BitDogLab executa três tarefas concorrentes,
distribuídas entre os dois núcleos do RP2040.

| Tarefa | Core | Prioridade | Período nominal |
| --- | --- | --- | --- |
| BLE | 0 | 4 | 1 ms |
| RGB | 1 | 3 | 10 ms |
| OLED | 1 | 2 | 2 ms |

### Tarefa BLE

Responsável por:

- Inicialização do controlador Bluetooth CYW43.
- Busca ou publicidade BLE, conforme o papel da placa.
- Estabelecimento da conexão.
- Descoberta dos serviços GATT.
- Transmissão e recepção dos comandos RGB.
- Monitoramento do enlace.
- Tentativas de reconexão.

Somente essa tarefa acessa o BTstack/CYW43.

### Tarefa RGB

Responsável por:

- Leitura dos botões.
- Debounce.
- Aquisição dos sinais analógicos do joystick.
- Seleção dos canais RGB.
- Ajuste dos percentuais.
- Aplicação dos comandos recebidos ao PWM.
- Monitoramento da idade dos dados recebidos.

### Tarefa OLED

Responsável pela atualização do display SSD1306.

A comunicação entre as tarefas utiliza mailboxes FreeRTOS
de um item, com cópia das estruturas de dados.

A interface é atualizada nominalmente a cada 100 ms.

A tarefa BLE tenta transmitir um quadro completo a cada
50 ms, correspondendo a uma taxa nominal de 20 quadros
por segundo, limitada pela disponibilidade do enlace.

## Protocolo de comunicação V1

O projeto utiliza um serviço GATT personalizado.

### Service UUID

```text
6E40A001-B5A3-F393-E0A9-E50E24DCCA9E
```

### Characteristic UUID

```text
6E40A002-B5A3-F393-E0A9-E50E24DCCA9E
```

Propriedades:

- WRITE com resposta.
- NOTIFY.

O descritor CCCD é gerado pelo `compile_gatt` do Pico SDK.

A publicidade BLE utiliza Service Data de 128 bits
(AD 0x21), contendo o UUID do serviço e o identificador
do par de placas.

A placa Central verifica esses campos antes de conectar.

### Estrutura do quadro

Cada quadro possui 12 bytes, compatíveis com a MTU ATT
mínima de 23 bytes.

| Offset | Campo |
| --- | --- |
| 0 | Versão do protocolo: 1 |
| 1 | Origem: P1 = 1 ou P2 = 2 |
| 2–5 | Identificador do par — uint32 little-endian |
| 6–7 | Número de sequência — uint16 little-endian |
| 8 | Máscara de canais: R = 1, G = 2, B = 4 |
| 9 | Percentual vermelho — 0 a 100 |
| 10 | Percentual verde — 0 a 100 |
| 11 | Percentual azul — 0 a 100 |

Mensagens inválidas, duplicadas ou fora de ordem não
atualizam o watchdog de comunicação.

A máscara de canais determina quais percentuais são
efetivamente aplicados às saídas PWM.

## Proteção contra perda de comunicação

Em caso de interrupção da comunicação Bluetooth:

- O LED receptor é desligado após aproximadamente 500 ms
  sem receber um quadro válido, acrescidos do ciclo de
  controle da tarefa RGB.

- O LED também é desligado quando o estado de desconexão
  é recebido pela tarefa RGB.

- Após 3 segundos sem dados válidos, o rádio tenta
  desconectar e restabelecer a comunicação.

- Os comandos locais permanecem armazenados em RAM e
  voltam a ser transmitidos após a reconexão.

Caso ocorra um erro que impeça o encerramento do enlace,
a OLED apresenta a mensagem `ERRO RADIO`. Nesse caso,
reinicie a placa.

Não há dependência de endereço MAC fixo nem armazenamento
persistente dos percentuais.

## Segurança da comunicação

A versão V1 utiliza identificador de par e filtro UUID
para evitar conexões acidentais com dispositivos de
outros perfis.

Entretanto, o identificador do par não constitui um
mecanismo de autenticação criptográfica.

O enlace não exige emparelhamento ou criptografia
Bluetooth.

Esta versão é destinada a experimentos didáticos e
aplicações de bancada envolvendo LEDs RGB, não sendo
indicada para o controle de atuadores críticos.

Para utilizar vários pares em um mesmo ambiente,
atribua um identificador diferente a cada conjunto
de duas placas.

Uma versão futura poderá incorporar autenticação
e criptografia BLE.

## Ambiente de desenvolvimento

| Componente | Configuração de referência |
| --- | --- |
| Placa | Raspberry Pi Pico W |
| Microcontrolador | RP2040 |
| Linguagem | C |
| Pico SDK | 2.1.1 |
| Compilador | ARM GCC 14_2_Rel1 |
| Sistema de build | CMake + Ninja |
| Sistema operacional | FreeRTOS SMP |
| Bluetooth | BTstack / CYW43 |
| Ambiente de desenvolvimento | VS Code |
| Sistema operacional do computador | Windows |

## Versão do FreeRTOS-Kernel

O FreeRTOS-Kernel é disponibilizado como submódulo Git.

- Repositório:
  https://github.com/FreeRTOS/FreeRTOS-Kernel

- Commit:

```text
03db672b8f45db24aa99f12051f7cf86746b9ed9
```

- Porta: `portable/ThirdParty/GCC/RP2040`.
- Configuração: SMP com dois núcleos.
- Gerenciamento de memória: `heap_4.c`.

O submódulo permite recuperar a revisão oficial do
FreeRTOS utilizada como base no desenvolvimento.

## Estrutura do projeto

```text
Controle_RGB_BLE_Bidirecional/
├── docs/
│   ├── Arquitetura_RGB_BLE_Bidirecional.png
│   └── OLEDs_RGB_BLE_Bidirecional.png
├── inc/
├── src/
├── testes/
├── lib/
│   └── FreeRTOS-Kernel/
├── CMakeLists.txt
├── compilar.ps1
├── .gitignore
└── README.md
```

A pasta `build` é gerada durante a compilação e não
é versionada no GitHub.

## Compilação no Windows

### 1. Clonar o repositório

```powershell
git clone --recurse-submodules https://github.com/proforlandorochafilho/FPGA.git
```

### 2. Acessar o projeto

```powershell
Set-Location .\FPGA\BitDogLab\Controle_RGB_BLE_Bidirecional
```

Caso o repositório já tenha sido clonado sem os
submódulos, execute:

```powershell
git submodule update --init --recursive
```

### 3. Compilar

Abra a pasta no VS Code e utilize o terminal configurado
pela extensão Raspberry Pi Pico.

É necessário possuir o Pico SDK, o compilador ARM,
CMake, Ninja e Python para a geração do perfil GATT.

Execute:

```powershell
powershell -ExecutionPolicy Bypass -File .\compilar.ps1
```

O script configura o CMake antes de executar o Ninja.

Por padrão, utiliza o FreeRTOS-Kernel presente em
`lib/FreeRTOS-Kernel`, salvo se outro caminho for
informado pelo parâmetro `-Kernel` ou pela variável
de ambiente `FREERTOS_KERNEL_PATH`.

### 4. Arquivos gerados

Uma única compilação gera os dois firmwares:

```text
build/
├── BitDogLab_RGB_BLE_P1.uf2
└── BitDogLab_RGB_BLE_P2.uf2
```

| Firmware | Função |
| --- | --- |
| BitDogLab_RGB_BLE_P1.uf2 | Central / Cliente GATT |
| BitDogLab_RGB_BLE_P2.uf2 | Periférico / Servidor GATT |

### Configuração para múltiplos pares

O identificador padrão do par é:

```text
0x42444C31
```

Para gerar os firmwares de outro par, utilize,
por exemplo:

```powershell
powershell -ExecutionPolicy Bypass -File .\compilar.ps1 -Par 0x12345678
```

As duas placas de um mesmo par devem utilizar o mesmo
identificador.

## Gravação dos firmwares

Identifique fisicamente as duas placas como P1 e P2.

Realize a gravação de uma placa por vez, mantendo
somente a placa correspondente conectada ao USB.

### Configurar o picotool

Exemplo para a versão 2.3.1:

```powershell
$picotool = Join-Path $env:USERPROFILE ".pico-sdk\picotool\2.3.1\picotool\picotool.exe"
```

Ajuste o caminho caso outra versão esteja instalada.

### Gravar a BitDogLab 1

Coloque a primeira placa em modo BOOTSEL.

```powershell
& $picotool load .\build\BitDogLab_RGB_BLE_P1.uf2 -v
```

Após a confirmação da gravação:

```powershell
& $picotool reboot
```

### Gravar a BitDogLab 2

Desconecte a primeira placa e coloque a segunda
em modo BOOTSEL.

```powershell
& $picotool load .\build\BitDogLab_RGB_BLE_P2.uf2 -v
```

Após a confirmação da gravação:

```powershell
& $picotool reboot
```

### Inicializar o sistema

Alimente as duas placas simultaneamente e mantenha
os joysticks centralizados durante a inicialização.

A comunicação Bluetooth será estabelecida
automaticamente entre elas.

O estado esperado nas duas OLEDs é:

```text
BLE OK RX OK
```

## Monitoramento pela porta serial USB

Para identificar as portas seriais disponíveis:

```powershell
Get-PnpDevice -PresentOnly -Class Ports |
    Format-Table FriendlyName, Status
```

O terminal serial USB pode ser utilizado para observar
os estados BLE, os contadores de transmissão,
recepção e as mensagens de diagnóstico.

Configuração de referência:

```text
115200 bit/s
```

## Ensaios físicos recomendados

1. Ligue P2 sozinha e verifique o estado de publicidade BLE.

2. Ligue P1 e aguarde o estabelecimento automático
   da comunicação.

3. Na placa P1, pressione o botão A, centralize o
   joystick e ajuste o eixo X.

4. Verifique se o LED vermelho de P2 responde ao
   comando enviado por P1.

5. Na placa P2, pressione o botão B, centralize o
   joystick e ajuste o eixo X.

6. Verifique se o LED verde de P1 responde ao
   comando enviado por P2.

7. Teste combinações de duas e três cores.

8. Realize ajustes simultâneos nas duas placas.

9. Teste a memória de intensidade ao desabilitar
   e reabilitar os canais.

10. Interrompa a alimentação de uma das placas e
    verifique a proteção contra perda de comunicação.

11. Restabeleça a alimentação e verifique a reconexão.

12. Se houver acesso seguro aos pontos de medição,
    utilize um osciloscópio para caracterizar
    frequência e duty cycle do PWM.

## Validação experimental

**Status: projeto funcional e validado fisicamente.**

O firmware foi compilado, gravado e testado pelo autor
em duas placas BitDogLab, em 22 de dezembro de 2026.

Resultados confirmados em bancada:

- Execução do firmware nas duas placas.
- Estabelecimento da comunicação Bluetooth Low Energy.
- Comunicação bidirecional entre as BitDogLabs.
- Controle recíproco dos LEDs RGB pelos joysticks.
- Funcionamento do projeto com FreeRTOS SMP.

### Testes automatizados

Os testes em computador utilizaram GCC e interfaces
BTstack simuladas.

Foram verificadas:

- As oito combinações de seleção dos canais RGB.
- Saturação dos percentuais.
- Prioridade dos canais.
- Memória dos valores RGB.
- Codificação e decodificação dos quadros.
- Validação do identificador do par.
- Tratamento de sequências duplicadas e estouro
  do contador de sequência.
- Descoberta GATT simulada.
- Inscrição no CCCD.
- Transmissão Write e Notify.
- Watchdog e reconexão simulada.

Os testes encontram-se na pasta `testes`.

Em um ambiente com Bash e GCC:

```bash
bash testes/executar.sh
```

Os componentes simulados utilizados pelos testes não
fazem parte do firmware gravado nas placas.

### Limites da validação

A frequência efetiva de transmissão Bluetooth, a latência,
o tempo de reconexão e o comportamento temporal do watchdog
ainda não foram caracterizados por medições instrumentais
específicas.

Esses parâmetros são apresentados como valores nominais
definidos no projeto.

A validação física utilizou o ambiente de desenvolvimento
do autor. A compilação a partir de uma nova clonagem do
repositório, com o submódulo oficial limpo, deve ser
verificada separadamente.

## Aplicações didáticas

Este projeto pode ser utilizado em atividades de ensino
nas áreas de:

- Engenharia Elétrica.
- Sistemas Embarcados.
- Sistemas Operacionais de Tempo Real.
- Programação em linguagem C.
- Processamento concorrente e multicore.
- Comunicação sem fio.
- Bluetooth Low Energy.
- Sistemas embarcados distribuídos.
- Eletrônica digital e instrumentação.
- Controle por modulação PWM.

## Referências

- [Raspberry Pi Pico SDK](https://github.com/raspberrypi/pico-sdk)
- [Raspberry Pi Pico Examples](https://github.com/raspberrypi/pico-examples)
- [BTstack — Documentação ATT Server](https://bluekitchen-gmbh.com/btstack/appendix/att_server/)
- [BTstack — Exemplo GATT Counter](https://github.com/bluekitchen/btstack/blob/master/example/gatt_counter.c)
- [FreeRTOS-Kernel](https://github.com/FreeRTOS/FreeRTOS-Kernel)
- [Projeto anterior — Controle RGB PWM](https://github.com/proforlandorochafilho/FPGA/tree/main/BitDogLab/Controle_RGB_PWM)

---

**Prof. Orlando Donato Rocha Filho**  
Professor Titular — Instituto Federal do Maranhão (IFMA)

Engenharia Elétrica | FPGA | Sistemas Embarcados |
Educação Tecnológica

[Perfil no GitHub](https://github.com/proforlandorochafilho)