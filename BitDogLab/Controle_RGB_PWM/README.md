# Controle RGB por PWM — BitDogLab com FreeRTOS SMP — V1.0

Projeto didático de sistemas embarcados em linguagem C para a BitDogLab
(RP2040/Raspberry Pi Pico W), dedicado à síntese aditiva de cores por
modulação por largura de pulso (PWM).

O LED RGB integrado à placa é controlado por três canais PWM de hardware.
Os botões A, B e JOY selecionam as cores e os eixos do joystick permitem
ajustar dois canais simultaneamente. O display OLED apresenta os
percentuais individuais e o estado de cada canal. A aplicação utiliza
FreeRTOS SMP com distribuição de tarefas entre os dois núcleos do RP2040.

**Status:** compilado e testado na BitDogLab, com funcionamento confirmado
pelo autor em bancada em 21 de dezembro de 2026.

## Ambiente de desenvolvimento

| Componente | Configuração |
| --- | --- |
| Placa | BitDogLab / Raspberry Pi Pico W |
| Microcontrolador | RP2040 (dois núcleos) |
| Linguagem | C11 |
| SDK | Raspberry Pi Pico SDK 2.1.1 |
| Toolchain | ARM GCC 14_2_Rel1 |
| Sistema operacional de tempo real | FreeRTOS SMP |
| Alocação de memória | heap_4.c |
| Sistema de compilação | CMake e Ninja |
| Perfil de compilação | Release |
| IDE utilizada | Visual Studio Code (Windows 11) |
| Nome do target | ControleLEDRGBBitDogLab |

## Organização do projeto

```text
Controle_RGB_PWM/
├── CMakeLists.txt
├── pico_sdk_import.cmake
├── README.md
├── .gitignore
├── docs/
│   └── OLED_Controle_RGB_PWM.png
├── inc/
│   ├── FreeRTOSConfig.h
│   ├── config.h
│   ├── tarefas_rgb.h
│   ├── controle_rgb.h
│   ├── botoes.h
│   ├── joystick.h
│   ├── pwm_rgb.h
│   ├── oled_rgb.h
│   ├── ssd1306_text.h
│   └── ssd1306_font.h
├── src/
│   ├── CMakeLists.txt
│   ├── main.c
│   ├── tarefas_rgb.c
│   ├── controle_rgb.c
│   ├── botoes.c
│   ├── joystick.c
│   ├── pwm_rgb.c
│   ├── oled_rgb.c
│   └── ssd1306_text.c
├── lib/
│   └── FreeRTOS-Kernel/
└── testes/
    ├── teste_controle.c
    ├── EXECUTAR_TESTE.md
    └── RESULTADO.txt
```

| Módulo | Responsabilidade |
| --- | --- |
| `main.c` | Inicialização e início do escalonador FreeRTOS |
| `tarefas_rgb.c` | Criação de tarefas, afinidade de núcleo e filas |
| `controle_rgb.c` | Seleção, prioridade, memória e saturação dos canais |
| `botoes.c` | Leitura dos botões e debounce |
| `joystick.c` | ADC, calibração, filtragem, histerese e ajuste |
| `pwm_rgb.c` | Configuração e atualização do PWM de hardware |
| `oled_rgb.c` | Renderização do display e comunicação I²C |
| `ssd1306_text.c` | Renderização de texto e caracteres |
| `config.h` | Configuração centralizada de pinos e parâmetros |

## Pré-requisitos e instalação

1. Instale ou configure o Raspberry Pi Pico SDK 2.1.1 e as ferramentas ARM
   GCC, CMake e Ninja. Pode-se utilizar a extensão Raspberry Pi Pico do VS Code.
2. Abra a pasta raiz deste projeto no VS Code.
3. Verifique a presença de `pico_sdk_import.cmake`.
4. Disponibilize uma versão do FreeRTOS-Kernel com suporte SMP ao RP2040
   em `lib/FreeRTOS-Kernel`. Se já estiver incluída no repositório,
   utilize a versão fornecida. Caso seja disponibilizada como submódulo,
   inicialize-o com `git submodule update --init --recursive`.
5. Mantenha `inc/FreeRTOSConfig.h` com dois núcleos, afinidade habilitada,
   alocação dinâmica e suporte às funções periódicas utilizadas.

O CMake procura o kernel em `lib/FreeRTOS-Kernel`, relativamente à raiz
do projeto. Não depende de caminhos absolutos do computador do autor.
O SDK e a toolchain são dependências externas. A versão exata (commit) do
FreeRTOS-Kernel utilizado deve ser documentada junto à dependência.

## Compilar

No terminal configurado pela extensão Raspberry Pi Pico, estando na raiz
do projeto, execute:

```powershell
cmake -S . -B build -G Ninja -DPICO_BOARD=pico_w -DCMAKE_BUILD_TYPE=Release
cmake --build build
Get-ChildItem build -Recurse -Filter *.uf2
```

Se necessário, use o comando **Compile Project** da extensão Raspberry Pi
Pico. Em caso de reaproveitamento de um build de outro projeto, use um
diretório de compilação limpo.

O firmware gerado e confirmado na compilação do autor é:

```text
build/src/ControleLEDRGBBitDogLab.uf2
```

## Gravação na BitDogLab

1. Faça backup de qualquer firmware anterior que deseje preservar.
2. Com a placa desconectada, mantenha BOOTSEL pressionado enquanto conecta
   o cabo USB.
3. Solte BOOTSEL após a unidade RPI-RP2 aparecer.
4. Copie o arquivo UF2 gerado para essa unidade.
5. Após o reinício, mantenha o joystick centralizado durante a calibração.

## Seleção dos canais
A alterna R (vermelho), B alterna G (verde), JOY alterna B (azul).
Começa tudo desabilitado e em 0%. Cada pressão alterna a seleção uma única vez.
Ao desabilitar, a cor apaga, mas o percentual é guardado em RAM. Ao habilitar
novamente, restaura o último valor; reinicialização zera tudo.
A prioridade fixa é R > G > B, independente da ordem de acionamento.

| Habilitados | Joystick X | Joystick Y | Fixo |
| --- | --- | --- | --- |
| Nenhum | - | - | - |
| R | R | - | - |
| G | G | - | - |
| B | B | - | - |
| R G | R | G | - |
| R B | R | B | - |
| G B | G | B | - |
| R G B | R | G | B |

Mover eixo positivo acrescenta 1 ponto percentual por evento; negativo
subtrai; limites 0–100%. A velocidade é proporcional à inclinação,
nominalmente 5–50 pp/s. Centralizar mantém o valor. Após trocar seleção,
cada eixo exige retorno ao centro antes de voltar a ajustar.
Percentual é duty cycle; soma não precisa ser 100%.

## Interface OLED

O display OLED monocromático SSD1306 (128 × 64 pixels) apresenta em tempo
real os percentuais de PWM efetivamente aplicados aos três canais RGB,
o eixo responsável pelo ajuste, o estado de habilitação e barras
proporcionais ao ciclo de trabalho.

![Display OLED do controle RGB por PWM](docs/OLED_Controle_RGB_PWM.png)

*Representação digital gerada pelo próprio código de renderização do
firmware, com valores ilustrativos: vermelho 40%, verde 60% e azul 25%.*

| Indicação | Significado |
| --- | --- |
| R, G, B | Vermelho, verde e azul |
| X | Canal ajustado pelo eixo X |
| Y | Canal ajustado pelo eixo Y |
| F | Canal habilitado, com percentual fixo |
| - | Canal desabilitado |
| ON / OFF | Estado de habilitação do canal |
| % | Ciclo de trabalho PWM efetivamente aplicado |

Um canal habilitado pode estar em 0%. Quando desabilitado, o OLED
mostra 0%, mesmo que o último valor esteja preservado na memória.

## FreeRTOS SMP
| Tarefa | Core | Prioridade relativa | Período | Pilha (palavras) |
| --- | --- | --- | --- | --- |
| RGB_BOTOES | 0 | idle+4 | 5 ms | 512 |
| RGB_ADC | 0 | idle+3 | 10 ms | 512 |
| RGB_CONTROLE | 0 | idle+2 | 10 ms | 768 |
| RGB_OLED | 1 | idle+1 | 50 ms nominal | 1024 |

GPIOs e ADC são inicializados antes do scheduler, PWM inicia apagado.
A tarefa de botões enfileira cada evento confirmado (debounce 30 ms).
A tarefa ADC publica a última amostra média de 12 bits em mailbox de 1 item.
A tarefa de controle drena os eventos, resolve X/Y, filtra amostras novas,
aplica a zona morta/histerese/rearme, satura os percentuais e atualiza PWM.
É a única proprietária do estado de controle. A tarefa OLED recebe cópias
desse estado em outro mailbox de 1 item; é a única proprietária do I2C.
Não há variáveis de estado RGB compartilhadas sem sincronização.
As filas/mailboxes do FreeRTOS fazem a sincronização SMP. O PWM é hardware.
A frequência do OLED inclui o tempo de comunicação; em falha tenta novamente
com intervalo de 1 s. O I2C possui timeout.

## GPIO
| Periférico | GPIO |
| --- | --- |
| R | 13 |
| G | 11 |
| B (azul) | 12 |
| Botão A | 5 |
| Botão B | 6 |
| Pressão JOY | 22 |
| X | 26/ADC0 |
| Y | 27/ADC1 |
| OLED SDA | 14 |
| OLED SCL | 15 |

PWM 1 kHz nominal, TOP 4095, 100% compare 4096, ativo alto.
O mapa usual BitDogLab V6.3/V7 é G=11/B=12; os projetos anteriores
tarefa_led_verde.c usavam G=12/B=11. Verifique isoladamente cada cor.
Se necessário troque somente PIN_LED_G e PIN_LED_B no inc/config.h.
Os eixos X/Y seguem ADC crescente por padrão; ajuste JOY_INVERTER_X/Y caso
o sentido físico desejado seja inverso. Não mova o joystick na calibração.
OLED SSD1306 I2C1 0x3C, 400 kHz, 128x64, percentual efetivo com barra.
OFF=0% na tela; X/Y indicam eixo, F=fixo, '-'=desabilitado.
Os estados ON/OFF indicam seleção, mesmo quando o canal habilitado tem 0%.

## Testes físicos recomendados
1. Reset: nenhum canal selecionado e PWM 0.
2. Ative A, ajuste X até 100 e até 0; repita com B e JOY separadamente.
3. Confira as três cores físicas e as leituras no OLED.
4. Teste R+G, R+B e G+B, ambos eixos, inclusive simultaneamente.
5. Ajuste azul em 25%, ative também R/G; verifique se azul continua em 25%.
6. Desative R, verifique G em X e B em Y. Retorne ao centro para rearmar.
7. Desative/reative cada canal; confirme a memória e o 0% efetivo quando OFF.
8. Segure cada botão; confirme que alterna só uma vez.
9. Se ponto de medição acessível, confirme período e duty com osciloscópio.

## Validação

| Etapa | Resultado |
| --- | --- |
| Teste em C da lógica das oito combinações | Aprovado |
| Limites de 0% e 100%, prioridade e memória | Aprovado em teste de host |
| Verificação sintática dos módulos com interfaces simuladas | Aprovada |
| Compilação ARM / Pico SDK / FreeRTOS | Confirmada pelo autor |
| Geração do firmware UF2 | Confirmada |
| Funcionamento físico na BitDogLab | Confirmado pelo autor |

O UF2 foi gerado com sucesso em 21/12/2026, com tamanho de 105.984 bytes.
O funcionamento geral foi confirmado pelo autor após o teste na placa.
Os testes físicos detalhados acima constituem um roteiro de reprodução;
não são apresentados como medições individuais documentadas.

Para executar o teste da lógica pura em um ambiente com GCC para host:

```sh
gcc -std=c11 -Wall -Wextra -Werror -Iinc src/controle_rgb.c testes/teste_controle.c -o teste_controle
./teste_controle
```

## Publicação e reprodução

O projeto é organizado para integração ao repositório FPGA, na pasta
`BitDogLab/Controle_RGB_PWM/`. Os diretórios de compilação, backups
locais e binários desnecessários não devem ser versionados. Devem ser
preservados os avisos de licença das bibliotecas de terceiros, incluindo
o FreeRTOS-Kernel.

## Autor

Prof. Orlando Donato Rocha Filho — Instituto Federal do Maranhão (IFMA).

Projeto voltado ao ensino de sistemas embarcados, PWM por hardware,
aquisição analógica, interfaces de interação e programação concorrente
com FreeRTOS SMP.
