# Gerador de sinais para osciloscópio

**Tang Primer 25K Dock 60033** · SystemVerilog · Clock de 50 MHz · 13 saídas no J3

O projeto gera dois sinais de frequência selecionável, um sinal com pulso extra para estudar o disparo do osciloscópio e dez ondas quadradas de 100 Hz com atrasos fixos. Todos os sinais funcionam ao mesmo tempo. Os três conectores PMOD ficam livres.

## Compilar no Gowin

**Selecione `top_fases` como módulo principal.** A pasta [src](src/) contém exatamente os cinco arquivos que entram na compilação.

| Arquivo | Função |
|---|---|
| [top_fases.sv](src/top_fases.sv) | Módulo principal e parâmetros de configuração |
| [canais_e_trigger.sv](src/canais_e_trigger.sv) | Bloco `top` das aulas anteriores com os botões, os LEDs e as três saídas originais |
| [fases_100hz.sv](src/fases_100hz.sv) | Geração das dez ondas sincronizadas |
| [top_fases.cst](src/top_fases.cst) | Restrições físicas de todos os pinos e padrões elétricos |
| [top_fases.sdc](src/top_fases.sdc) | Restrições de temporização e clock de 50 MHz em E2 |

**Pelo terminal** — Abra o PowerShell na pasta `Gerador_de_Sinais`, com `gw_sh` disponível no PATH. O [script de compilação](compilar_fases.tcl) inclui os cinco arquivos, seleciona o módulo principal e habilita READY e DONE como GPIO.

```powershell
gw_sh .\compilar_fases.tcl
```

O script está configurado para `GW5A-LV25MG121NC1/I0`, revisão B. Confira a revisão da placa antes de compilar. Os resultados ficam em `build/gowin/`. A gravação na placa é uma etapa separada.

**Pela interface gráfica** — Crie o projeto com o dispositivo correspondente à placa. Adicione os cinco arquivos de `src/`, selecione SystemVerilog 2017 e defina `top_fases` como módulo principal. Em *Dual-Purpose Pin*, habilite *Use READY as regular IO* e *Use DONE as regular IO*. Deixe os testes de `sim/` fora do projeto de síntese.

Confira o relatório de pinagem e temporização. Para o primeiro teste, use o arquivo `.fs` gerado pelo Gowin com a opção *SRAM Program*.

## Montagem no J3

> [!WARNING]
> **J3-11 é +5 V. J3-12 é GND.** Desligue a placa antes de ligar ou trocar os jumpers. Proteja o contato de +5 V com uma capa isolante. Leve o GND até as garras das pontas com um jumper isolado. Confira as conexões antes de energizar.

Observe a placa pelo lado dos componentes, com USB-A à esquerda, USB-C à direita e J3 em cima. Os números pares ficam junto à borda superior. Os ímpares ficam mais próximos da FPGA. As colunas 4 a 8 ficam sem sinais de saída. Há pelo menos uma posição livre entre saídas da mesma fileira. Algumas saídas são vizinhas em diagonal.

Use jumpers individuais, pontas de alta impedância e o J3 sem o módulo SDRAM. Mantenha as saídas separadas entre si. [Confira o esquema da Dock 60033 na folha 1 do documento da Sipeed](https://dl.sipeed.com/fileList/TANG/Primer_25K/02_Schematic/Tang_Primer_25K_Dock_60033_Schematic.pdf).

### Frequência e disparo

| Contato físico | Terminal da FPGA | Saída | Funcionamento |
|---|---|---|---|
| J3-2 | K1 | `o_ch1` | S1 seleciona a frequência. Ciclo ativo de 50% |
| J3-40 | J11 | `o_ch2` | S2 seleciona a frequência. Ciclo ativo de 25% |
| J3-22 | J1 | `o_ch3` | 100 Hz com pulso principal de 5 ms e pulso extra de 100 µs |

K1 e J11 iniciam em 1 Hz. Cada botão percorre 1 Hz → 10 Hz → 100 Hz → 1 kHz → 10 kHz → 1 Hz no seu próprio canal. A frequência muda ao fim do período em andamento. READY acompanha K1 e DONE acompanha J11. **S1 e S2 deixam o sinal de J1 e as dez fases inalterados.**

### Dez fases de 100 Hz

Cada onda tem período de 10 ms e ciclo ativo de 50%. A tabela mostra o atraso da borda de subida em relação à referência de 0°. Os tempos são calculados para o clock nominal de 50 MHz.

| Atraso | Contato físico | Terminal da FPGA | Saída | Tempo |
|---:|:---|:---|:---|---:|
| 0° | J3-6 | J4 | `o_f000` | 0 ms |
| 30° | J3-18 | E1 | `o_f030` | 0,83334 ms |
| 45° | J3-26 | H1 | `o_f045` | 1,25000 ms |
| 60° | J3-30 | L7 | `o_f060` | 1,66666 ms |
| 90° | J3-34 | L9 | `o_f090` | 2,50000 ms |
| 135° | J3-19 | D1 | `o_f135` | 3,75000 ms |
| 180° | J3-23 | H4 | `o_f180` | 5,00000 ms |
| 225° | J3-27 | J7 | `o_f225` | 6,25000 ms |
| 270° | J3-31 | K10 | `o_f270` | 7,50000 ms |
| 315° | J3-35 | K8 | `o_f315` | 8,75000 ms |

**J4 na primeira linha identifica o terminal da FPGA.** A ligação de 0° fica no contato 6 do J3, o terceiro da fileira par. O PMOD J4 permanece livre.

### Primeiro teste de defasagem

1. Com a placa desligada, leve CH1 do osciloscópio ao J3-6 e CH2 ao J3-34. Confira o GND comum em J3-12 antes de energizar a placa.
2. Ajuste pontas e entradas para 10×, acoplamento CC, 1 V/div e 2 ms/div. Use disparo na subida de CH1 em torno de 1,65 V.
3. Após o primeiro período, meça entre uma subida de CH1 e a próxima subida de CH2. Espere **2,50 ms**, equivalentes a **90°**.
4. Para testar outros ângulos, mantenha CH1 em J3-6. Desligue a placa antes de mudar a conexão de CH2.

Calcule o atraso com **360° × Δt / 10 ms**. Um atraso de 315° equivale a 8,75 ms depois da referência ou a 1,25 ms antes da referência seguinte. Em 30° e 60°, o arredondamento ao ciclo de clock mais próximo introduz um erro teórico de cerca de 6,67 ns em módulo.

## Simular no Windows

Com Icarus Verilog e `vvp` disponíveis no PATH ou em `C:\oss-cad-suite\bin`, abra o PowerShell na pasta `Gerador_de_Sinais`.

```powershell
.\sim\Verifica_fases.bat completo
```

O [primeiro teste](sim/tb_fases.sv) usa o clock de 50 MHz e gera `build/fases.vcd` para o GTKWave. A opção `completo` acrescenta o [teste das 25 combinações de frequência](sim/tb_regressao.sv) com clock de simulação de 1 MHz. Cada teste imprime `PASS` quando termina sem divergências.

A verificação com Verilator cobriu as dez fases e as 25 combinações. A síntese no Yosys e o roteamento no nextpnr atenderam à meta de 50 MHz. O nextpnr usou uma rota comum para S1 após um aviso sobre a rota dedicada. A compilação no Gowin, a execução do script no Windows e o teste físico na placa ainda precisam de confirmação.
