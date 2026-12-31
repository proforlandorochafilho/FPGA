# Como verificar a interface

[Voltar ao projeto](../README.md) · [Guia de compilação](../CMakeLista.bak)

## 1. O que foi conferido nesta versão

A compilação cruzada foi feita em Linux para Pico W, em Release, com CMake 3.31.6, Ninja 1.12.1 e picotool 2.3.1. O ambiente de teste continha TinyUSB. O SDK avisou que os componentes opcionais de rede e Bluetooth estavam ausentes. A interface usa USB e dispensa esses componentes.

| Pico SDK | Arm GCC | Resultado |
|---|---|---|
| 2.1.1 | 14.2.1 | ELF e UF2 gerados e UF2 identificado como RP2040 |
| 2.3.1 | 15.2.1 | ELF e UF2 gerados e UF2 identificado como RP2040 |

A configuração padrão gera o UF2 com as sete chaves em `ALTERNAR`. A compilação com os modos opcionais `SEGUIR` e `PULSAR` também foi verificada.

- O teste dos filtros passou por 4096 valores de ADC em cada uma de três regiões iniciais, pelo rebote de botão e pelo retorno do contador a zero.
- Com GPIOs e agendamento simulados, foram conferidos o mapeamento das 128 combinações, a criação das sete tarefas, as inversões, os prazos de 100 e 500 ms e a nova tentativa após erro do display.
- Com I²C simulado, os quadros do OLED coincidiram com a representação anterior das sete chaves. O tratamento das leituras DMA também foi exercitado com notificações simuladas.
- A configuração recusou a placa `pico` e a falta de `lib/FreeRTOS-Kernel`. O teste forneceu um caminho externo ao cache para verificar que o código local prevalece.

São verificações de software. A gravação, o acionamento físico, a orientação dos eixos e a medição das formas de onda permanecem para a bancada. Os comandos Windows a seguir são um roteiro de reprodução.

## 2. Conferir a pasta lib no Windows PowerShell

Execute na pasta `BitDogLab/InterfaceSaida_Chave` depois da compilação. O script lê somente as referências registradas pelo CMake. Conta cada arquivo de origem pela propriedade `file` do JSON.

```powershell
$arquivo = '.\build\compile_commands.json'
$lista = Get-Content -LiteralPath $arquivo -Encoding UTF8 -Raw | ConvertFrom-Json
$fontes = @($lista | ForEach-Object { $_.file.Replace('\','/') })
$raiz = (Resolve-Path -LiteralPath '.').Path.Replace('\','/')
$kernel = "$raiz/lib/FreeRTOS-Kernel"
$esperados = @(
    "$kernel/tasks.c"
    "$kernel/portable/ThirdParty/GCC/RP2040/port.c"
    "$kernel/portable/MemMang/heap_4.c"
)
foreach ($fonte in $esperados) {
    $quantidade = @($fontes | Where-Object { $_ -eq $fonte }).Count
    if ($quantidade -ne 1) { throw "Esperava uma ocorrência de $fonte. Encontrei $quantidade." }
    Write-Output "OK  $fonte"
}
$heaps = @($fontes | Where-Object { $_ -match '/MemMang/heap_[1-5]\.c$' })
if ($heaps.Count -ne 1) { throw 'Confira a seleção do gerenciador de memória.' }
$locais = @($fontes | Where-Object {
    $_.StartsWith("$raiz/src/") -or $_.StartsWith("$raiz/Bibliotecas/src/")
})
$locais
if ($locais.Count -ne 6) { throw 'Esperava seis fontes da aplicação.' }
Get-Item -LiteralPath '.\build\InterfaceSaida_Chave.elf',
    '.\build\InterfaceSaida_Chave.uf2' | Select-Object Name, Length, LastWriteTime
```

Ao usar outro diretório de compilação, ajuste as referências a `build`. O compilador também processa arquivos internos do SDK. A contagem de seis refere-se aos arquivos da aplicação e aos drivers da placa.

## 3. Repetir o teste dos filtros no computador

O arquivo [teste_filtros.c](teste_filtros.c) testa as funções reais de [filtros.c](../src/filtros.c). Ele usa os parâmetros da entrega. Para executá-lo, use um GCC nativo do computador, sem definir NDEBUG. O compilador ARM da Pico gera código para outro processador.

No Windows PowerShell, com GCC nativo no PATH e terminal aberto na raiz do projeto, execute

```powershell
$teste = Join-Path $env:TEMP 'InterfaceSaida_Chave_filtros.exe'
gcc -std=c11 -Wall -Wextra -Werror -Iinc testes/teste_filtros.c src/filtros.c -o $teste
if ($LASTEXITCODE -ne 0) { throw 'Não foi possível compilar o teste.' }
& $teste
if ($LASTEXITCODE -ne 0) { throw 'O teste encontrou uma divergência.' }
```

No Linux, a partir da mesma raiz, execute

```sh
gcc -std=c11 -Wall -Wextra -Werror -Iinc testes/teste_filtros.c src/filtros.c -o /tmp/interface_filtros
/tmp/interface_filtros
```

Resultado esperado com os valores originais

```text
OK | Botoes, contador e 12.288 casos de ADC.
```

## 4. Dois ensaios de bancada

### Ensaio A · Sete chaves e retenção

1. Comece com a alavanca centrada, os botões soltos e as saídas desconectadas do equipamento externo. Grave o firmware. Leia o título SELECIONE e os sete zeros.
2. Ligue o canal 1 a GP18 e o canal 2 a GP19, ambos referenciados ao GND da placa. Use 2 V/div, 200 ms/div, acoplamento DC e disparo na subida de CH1 em 1,65 V. Arme Single antes de pressionar A.
3. Pressione e solte A. Em seguida, pressione B. As duas chaves devem ficar em 1. Pressione A novamente e confira que somente a primeira volta a zero.
4. Confira o clique da alavanca na chave 3. Percorra uma extremidade de cada vez. Observe as linhas 4 a 7 e volte ao centro entre comandos. Manter o joystick deslocado deve gerar um único acionamento.
5. Registre qual movimento físico corresponde a cada extremo. O OLED apresenta o comando. Para verificar cada pino fisicamente, use o mapa do README.

### Ensaio B · Duas frequências com o painel em uso

Ligue CH1 a GP17 e CH2 a GP28. Use base de 200 ms/div, 2 V/div em cada canal, acoplamento DC e disparo na borda de subida de CH2 em 1,65 V. A janela de dez divisões contém nominalmente dois segundos. Uma aquisição contínua facilita observar as ondas enquanto se operam as chaves.

| Medida | CH1 · GP17 | CH2 · GP28 |
|---|---:|---:|
| Frequência nominal | 5 Hz | 1 Hz |
| Período nominal | 200 ms | 1 s |
| Largura positiva nominal | 100 ms | 500 ms |
| Ciclo de trabalho nominal | 50% | 50% |
| Ciclos em 2 segundos | 10 | 2 |

Alterne as chaves para provocar atualizações da tela e observe a variação dos períodos. O LED azul acompanha GP17. As tarefas geram sinais por software e o programa não estabelece uma relação fixa de fase entre elas.

| Registro do laboratório | Valor observado |
|---|---|
| Versão do SDK e placa | |
| GPIOs e estados das sete chaves | |
| Direções físicas X e Y | |
| CH1 · frequência e largura positiva | |
| CH2 · frequência e largura positiva | |
| Variações durante a atualização do OLED | |
| Arquivos das capturas | |
