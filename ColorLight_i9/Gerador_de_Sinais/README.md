# Gerador de sinais digitais — ColorLight-i9
Adaptação didática da prática da Tang Primer 25K para a ColorLight-i9 v7.2 (Lattice ECP5 LFE5U-45F-6BG381, arquitetura 45k, CABGA381, speed grade 6). Clock de referência de 25 MHz no SITE P3. Todos os 20 sinais são disponibilizados simultaneamente exclusivamente no conector P3. Não são usados botões, LEDs onboard, BitDogLab ou ESP32.
 
## Saídas do conector P3
Orientação do mapa fornecido: HDMI acima e USB-C abaixo. As posições indicadas no CSV são contadas da esquerda para a direita na ilustração, NÃO são numeração oficial de pinos.
 
| Frequência | Quadrada 50% | Retangular 25% |
| --- | --- | --- |
| 1 Hz | E2 | C4 |
| 10 Hz | D2 | A18 |
| 100 Hz | B1 | A19 |
| 1 kHz | A3 | B19 |
| 10 kHz | C3 | D20 |
 
Sinal especial: D1, 100 Hz, alto entre 0 e 5 ms, mais um pulso alto entre 7,45 e 7,55 ms (100 µs). Duty total de 51%.
 
| Fase (atraso) | SITE | Atraso nominal |
|---|---|---|
| 0° | B1 (a mesma onda quadrada de 100 Hz) | 0 ms |
| 30° | C1 | 0,833333 ms |
| 45° | C2 | 1,25 ms |
| 60° | F3 | 1,666667 ms |
| 90° | B4 | 2,5 ms |
| 135° | D3 | 3,75 ms |
| 180° | C17 | 5 ms |
| 225° | B18 | 6,25 ms |
| 270° | B20 | 7,5 ms |
| 315° | F20 | 8,75 ms |
 
### Disposição visual (P3)
Linha superior: E2 D2 B1 A3 GND 3V3 C3 GND C4 A18 A19 B19 D20 GND 3V3  
Linha inferior: D1 C1 C2 F3 GND 3V3 B4 5V D3 C17 B18 B20 F20 GND 3V3
 
**Atenção:** o mapa fornecido é um esboço preliminar. O SITE F3 aparece também no conector P4. Confirme sua correspondência física no P3 e certifique-se de que nenhum periférico esteja conectado a esses mesmos I/Os antes de programar. O SITE P3 usado como entrada de clock não é o nome do conector P3. GND, 3V3 e 5V não são saídas digitais selecionáveis.
 
### Arquitetura
- Contadores síncronos ao clock de 25 MHz. As frequências de 1 Hz a 10 kHz têm divisores inteiros e o duty cycle de 25% também é exato no clock nominal.
- Saídas registradas; atraso de fase medido em relação a B1. As fases de 30° e 60° são arredondadas ao tick mais próximo (40 ns); as demais são exatas no clock nominal.
- A fase 0° compartilha a saída B1; isso economiza um I/O. Sem essa reutilização seriam necessárias 21 saídas.
- Todos os sinais iniciam automaticamente após configuração. Cada frequência independe de comandos externos. O banco de fases usa a mesma referência.
 

## Estrutura no GitHub
O projeto segue o mesmo padrão do gerador de sinais da Tang Primer 25K:

```
FPGA/
  ColorLight_i9/
    Gerador_de_Sinais/
      src/
      sim/
      README.md
      Pinagem_P3.csv
      Compilar.bat
      Gravar_FLASH.bat
      .gitignore
      .gitattributes
```

A pasta `src/` contém apenas os seis módulos SystemVerilog e as restrições LPF. A pasta `sim/` contém o testbench e o script de simulação. Os arquivos de compilação e simulação gerados ficam em `build/`, ignorada pelo Git.

## Organização modular em SystemVerilog
Cada módulo foi separado em seu próprio arquivo, com a interface superior e o LPF preservados:
 
| Arquivo em src/ | Função |
|---|---|
| top.sv | Interconexão dos três blocos funcionais e interface física |
| banco_frequencias.sv | Nove sinais de frequência e duty cycle fixos |
| duty_wave.sv | Gerador parametrizável de frequência e duty cycle, instanciado nove vezes |
| banco_fases.sv | Contador comum e dez sinais de 100 Hz com fase relativa |
| phase_wave.sv | Gerador parametrizável de fase, instanciado dez vezes |
| gerador_trigger.sv | Pulso especial, sincronizado pela contagem do banco de fases |
 
O topo não contém lógica de geração. Os scripts `sim/Verificar.bat` e `Compilar.bat` incluem explicitamente todos os seis arquivos .sv. Continua sendo produzido um único bitstream.

## Uso no Windows com OSS CAD Suite
1. Extraia o ZIP.
2. Abra o terminal do OSS CAD Suite (ou VS Code com os binários no PATH).
3. Na pasta `Gerador_de_Sinais`, execute `sim\Verificar.bat` para simular a lógica com Icarus Verilog. O teste usa clock reduzido para acelerar a simulação, preservando a relação entre as frequências e as fases.
4. Execute Compilar.bat. O bitstream deve ser criado em build/sinais_digitais.bit. Os logs ficam em build.
5. Conecte a FPGA pelo programador e execute `Gravar_FLASH.bat` (por padrão grava `build/sinais_digitais.bit`). Também é possível executar `Gravar_FLASH.bat sinais_digitais`, passando o nome do bitstream sem extensão e sem espaços. O script muda para `build` e aplica `openFPGALoader -b colorlight-i9 --unprotect-flash -f --verify %~1.bit`. A gravação é permanente e substitui o projeto anterior da memória SPI Flash; `--verify` solicita a verificação após a gravação.
 
### Uso com osciloscópio
Conecte a referência de terra da ponta a um GND do conector P3 e a ponta de sinal ao I/O selecionado, evitando os terminais de alimentação. Use CH1 e CH2 para comparação e medidas. Para defasagem, use B1 como referência e selecione o segundo sinal de fase. Para trigger avançado, use D1. Os sinais são digitais LVCMOS33 (nominalmente próximo de 0 V e 3,3 V, dependendo de carga e placa).
 
### Estado desta entrega
O arquivo contém os fontes, restrições, testbench, mapa e scripts; não contém bitstream pré-compilado. Neste ambiente os executáveis Yosys, nextpnr-ecp5, ecppack e Icarus Verilog não estavam disponíveis no PATH. O teste executável e a síntese/place-and-route ainda devem ser executados no ambiente OSS CAD Suite do professor. A pinagem não foi validada fisicamente.
