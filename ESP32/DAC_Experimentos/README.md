\# Experimentos com os DACs do ESP32



Geração de dois sinais senoidais com frequências independentes, utilizando os DACs internos do ESP32 e transferência por DMA.



O experimento funciona de forma autônoma no ESP32. Esta versão não implementa comunicação com FPGA.



\## Hardware e ligações



\- ESP32 clássico com dois DACs internos, como o ESP32-WROOM-32.

\- Cabo USB para programação e alimentação.

\- Osciloscópio para observar os sinais.



| Pino do ESP32 | Ligação |

|---|---|

| GPIO25 | Entrada do canal 1 do osciloscópio |

| GPIO26 | Entrada do canal 2 do osciloscópio |

| GND | Referência comum das medições |



Utilize entradas de medição de alta impedância. As saídas dos DACs não devem alimentar cargas de potência.



\## Configuração atual



| Parâmetro | DAC1 | DAC2 |

|---|---:|---:|

| Frequência programada | 1.000 Hz | 2.000 Hz |

| Amplitude de pico | 1,15 V | 1,15 V |

| Amplitude pico a pico | 2,30 Vpp | 2,30 Vpp |

| Tensão central | 1,65 V | 1,65 V |

| Fase inicial | 0° | 90° |

| Faixa de tensão pretendida | 0,50 a 2,80 V | 0,50 a 2,80 V |



Como as frequências são diferentes, a diferença de fase entre os canais não permanece constante.



Os parâmetros são definidos em `main/main.c` e alterados por recompilação.



O código utiliza coeficientes de calibração experimental para cada DAC. Esses coeficientes podem precisar de ajuste em outra placa ou sob outra carga. As tensões apresentadas são objetivos do código, não garantias de exatidão da saída.



\## Funcionamento



O programa:



1\. Calcula um buffer comum para as duas frequências.

2\. Gera as amostras das senoides.

3\. Converte as tensões desejadas para códigos de 8 bits.

4\. Intercala as amostras dos dois canais.

5\. Reproduz o buffer ciclicamente por DMA.



A constante `TAXA\_POR\_CANAL` está definida como `256000` e é passada ao campo `freq\_hz` do driver. A taxa efetiva por canal e as frequências de saída devem ser verificadas na bancada, considerando o modo alternado e a versão do ESP-IDF.



O buffer comporta até 1.024 amostras por canal. Algumas combinações de frequências exigem um buffer maior. Nesse caso, o programa informa:



```text

ERRO: BUFFER INSUFICIENTE

```



\## Ambiente de desenvolvimento



\- Windows com Visual Studio Code.

\- ESP-IDF v6.1.1 utilizado no ambiente de desenvolvimento.

\- Alvo de compilação: `esp32`.

\- Flash configurada para 4 MB.

\- CPU configurada para 240 MHz.

\- Opção `CONFIG\_DAC\_DMA\_AUTO\_16BIT\_ALIGN` habilitada.



Este código utiliza os DACs internos do ESP32 clássico. Não se aplica diretamente a todas as variantes da família ESP32.



\## Organização dos arquivos



```text

DAC\_Experimentos/

├── README.md

├── .gitignore

├── CMakeLists.txt

├── sdkconfig

├── sdkconfig.defaults

├── main/

│   ├── CMakeLists.txt

│   └── main.c

└── historico/

&#x20;   └── Arquivos anteriores com extensão .c.bak

```



| Arquivo ou pasta | Finalidade |

|---|---|

| `main/main.c` | Programa atual |

| `main/CMakeLists.txt` | Registro do componente e dependência `esp\_driver\_dac` |

| `CMakeLists.txt` | Definição do projeto |

| `sdkconfig` | Configuração completa do projeto |

| `sdkconfig.defaults` | Configurações padrão adicionais |

| `historico/` | Cópias dos experimentos anteriores |

| `.gitignore` | Exclusão de arquivos gerados e configurações locais |



A pasta `build/` é gerada durante a compilação e não deve ser enviada ao repositório.



\## Compilação



Abra a pasta `DAC\_Experimentos` no VS Code.



Na paleta de comandos, execute:



```text

ESP-IDF: Open ESP-IDF Terminal

```



No terminal, estando na pasta que contém o `CMakeLists.txt` principal, execute:



```powershell

idf.py build

```



Ao concluir com sucesso, será exibida a mensagem:



```text

Project build complete.

```



\## Gravação e monitoramento



Conecte a placa destinada a este projeto e identifique sua porta serial:



```powershell

python -m serial.tools.list\_ports -v

```



Substitua `COMx` pela porta identificada:



```powershell

idf.py -p COMx flash monitor

```



A gravação substitui o firmware existente na placa.



Para sair do monitor serial, pressione `Ctrl + ]`.



\## Histórico dos experimentos



Os nomes abaixo identificam as cópias preservadas:



| Arquivo | Experimento identificado pelo nome |

|---|---|

| `main\_dac\_estatico.c.bak` | DAC com tensão estática |

| `main\_dma\_1canal\_256.c.bak` | DMA com um canal |

| `main\_dma\_1canal\_validado.c.bak` | Versão anterior de um canal |

| `main\_dma\_2canais\_90graus\_validado.c.bak` | Dois canais com ajuste de fase |

| `main\_dma\_2canais\_frequencias\_independentes\_validado.c.bak` | Dois canais com frequências independentes |



Esses arquivos não participam da compilação atual e não constituem projetos independentes.



O arquivo `main\_dma\_2canais\_frequencias\_independentes\_validado.c.bak` foi comparado com `main/main.c` e apresentou conteúdo idêntico na preparação inicial deste repositório.



\## Aplicações didáticas



\- Conversão digital-analógica.

\- Geração de sinais por amostragem.

\- Transferência por DMA.

\- Medições de frequência, amplitude e offset.

\- Observação de sinais no modo XY do osciloscópio.

\- Estudo da resposta de circuitos RC.

