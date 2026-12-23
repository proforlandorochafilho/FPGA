![Monitor BLE BitDogLab com Pico W, C e FreeRTOS SMP. Ilustração de uma pulseira com valor fictício.](docs/capa_monitor_ble.png)

# Monitor BLE para pulseiras e smartwatches

**BitDogLab · V1.7 · Edição pública em código-fonte**

A BitDogLab recebe dados de uma pulseira por Bluetooth Low Energy (BLE) e os exibe em um OLED de 128 × 64 pixels. Com a Xiaomi Smart Band 9, é possível acompanhar o pulso, consultar o histórico e ver a atividade sem interromper a coleta. Para testar outro modelo, comece pelo inventário de serviços Bluetooth.

[Preparar o ambiente](#1-preparar-o-ambiente) · [Testar outro modelo](#2-testar-outra-pulseira-ou-smartwatch) · [Ler o resultado](#3-interpretar-os-resultados) · [Usar a Xiaomi](#5-reproduzir-o-ensaio-com-a-xiaomi-smart-band-9)

![Animação do modo Monitor. B avança por pulso, histórico e atividade. A volta uma tela.](docs/navegacao_oled.gif)

*Simulação das três páginas da Xiaomi com dados fictícios. O código C do visor desenhou cada quadro. Na placa, você troca de página com os botões A e B.* [Ver as três telas lado a lado](docs/previa_3_telas.png)

## Escolha o modo

| Se você tem… | Compile com | O que pode verificar |
| --- | --- | --- |
| Outra pulseira, smartwatch ou sensor BLE | `-Modo Inventario` | Lista de serviços, características e propriedades. Leitura da bateria se disponível. Recepção experimental de BPM por notificação padrão. |
| Xiaomi Smart Band 9, modelo M2345B1, já configurada e com credencial própria disponível | `-Modo Monitor` | Fluxo autenticado Xiaomi, três telas, histórico e captura opcional em CSV. |

**Primeiro teste com um modelo novo? Use Inventario.** Esse modo dispensa um endereço MAC fixo e a chave Xiaomi. Trocar somente o MAC no modo Monitor seleciona outro aparelho, mas o protocolo de comunicação continua sendo o da Xiaomi.

**Teste de bancada.** O Monitor da V1.7 original recebeu 162 amostras consecutivas da Smart Band 9. Em 152 delas, a pulseira informou o BPM. A coleta continuou durante as trocas de tela.

**Edição pública.** Os dois modos foram compilados para a Pico W. A recepção pelo serviço cardíaco padrão (HRS) foi testada em simulação. Para registrar o resultado em um aparelho real, use a [ficha de compatibilidade](docs/COMPATIBILIDADE.md).

### Quando recompilar

Se a V1.7 já funciona na sua placa, você pode continuar usando o firmware instalado. Alterações no README e nas imagens não exigem compilação nem gravação.

Os modos são selecionados na compilação. Para testar outro modelo pela primeira vez, compile e grave `Inventario`. Depois, use **A** para selecionar outros aparelhos sem recompilar. Se quiser voltar ao modo Xiaomi, grave `Monitor`. Os scripts mantêm as duas compilações em pastas separadas. A gravação substitui o programa que está na placa.

## 1. Preparar o ambiente

Use uma BitDogLab equipada com **Pico W (RP2040 e CYW43)**, cabo USB de dados e um computador. Os comandos abaixo são para PowerShell no Windows. Abra o terminal do ambiente Raspberry Pi Pico com o compilador ARM, CMake e Ninja disponíveis. Instale o [Pico SDK](https://github.com/raspberrypi/pico-sdk) com os submódulos e o [picotool](https://github.com/raspberrypi/picotool).

![Guia da BitDogLab. A no GPIO 5 seleciona e volta. B no GPIO 6 conecta e avança. JOY no GPIO 22 encerra a coleta. OLED no I²C1, SDA no GPIO 14 e SCL no GPIO 15.](docs/guia_bitdoglab.png)

A compilação de referência usa Pico SDK 2.1.1, Arm GNU Toolchain 14.2.Rel1 e FreeRTOS-Kernel com a porta RP2040. Para conferir a pasta do projeto, abra o diretório que contém este README no VS Code e execute no terminal integrado.

```powershell
Get-Item .\CMakeLists.txt, .\compilar.ps1, .\gravar.ps1
Get-Command git, cmake, ninja, arm-none-eabi-gcc
```

Aponte `PICO_SDK_PATH` para sua instalação. Este é um exemplo com o diretório usado pela extensão do Pico no Windows.

```powershell
$env:PICO_SDK_PATH = Join-Path $env:USERPROFILE '.pico-sdk\sdk\2.1.1'
Test-Path "$env:PICO_SDK_PATH\external\pico_sdk_import.cmake"
Test-Path "$env:PICO_SDK_PATH\lib\btstack\src\btstack.h"
```

Os dois testes devem retornar `True`. Se já tiver o FreeRTOS-Kernel, execute o comando abaixo e digite o caminho da pasta raiz sem aspas. Se precisar instalar o kernel, siga o bloco expansível a seguir.

```powershell
$env:FREERTOS_KERNEL_PATH = Read-Host 'Pasta raiz do FreeRTOS-Kernel'
```

O script também reconhece `lib\FreeRTOS-Kernel` dentro do projeto e aceita `-Kernel` com um caminho explícito.

<details>
<summary>Como obter a revisão de referência do FreeRTOS-Kernel</summary>

Execute este bloco uma vez se precisar de uma nova cópia. O destino fica fora do projeto. O script preserva qualquer pasta já existente.

```powershell
$kernel = Join-Path $env:USERPROFILE 'pico-deps\FreeRTOS-Kernel-03db672'
if (Test-Path -LiteralPath $kernel) { throw 'Destino existente. Selecione outra pasta ou use a sua instalacao.' }
git -c core.longpaths=true clone https://github.com/FreeRTOS/FreeRTOS-Kernel.git "$kernel"
if ($LASTEXITCODE -ne 0) { throw 'Falha ao obter o kernel.' }
git -C "$kernel" -c core.longpaths=true checkout --detach 03db672b8f45db24aa99f12051f7cf86746b9ed9
if ($LASTEXITCODE -ne 0) { throw 'Falha ao selecionar a revisao do kernel.' }
$env:FREERTOS_KERNEL_PATH = $kernel
Test-Path "$env:FREERTOS_KERNEL_PATH\portable\ThirdParty\GCC\RP2040\FreeRTOS_Kernel_import.cmake"
```

A variável vale para a sessão atual. Ao abrir um novo terminal, defina-a novamente ou passe a pasta em `-Kernel`.

</details>

## 2. Testar outra pulseira ou smartwatch

### Preparar o relógio

1. Consulte o manual do modelo exato. Procure por **compartilhar frequência cardíaca**, **modo sensor de FC**, **transmitir FC por Bluetooth** ou **Broadcast HR**. Confira se a opção usa Bluetooth LE. A transmissão exclusiva por ANT+ fica fora deste projeto.
2. Coloque o relógio no pulso. Ative o compartilhamento se a opção existir. Alguns aparelhos só transmitem durante o pré-treino ou uma atividade. Mantenha esse modo ativo durante o ensaio.
3. Verifique se o dispositivo aceita outro receptor simultâneo. Se o aplicativo do celular ocupar a conexão, desligue temporariamente o Bluetooth do celular. Preserve o vínculo existente e os dados do usuário.
4. Aproxime o aparelho da BitDogLab. Se não houver opção de transmissão, ainda é possível examinar os serviços que estiverem disponíveis.

No [Polar Pacer](https://support.polar.com/e_manuals/pacer/polar-pacer-user-manual-portugues-brasileiro/hr-sensor-mode.htm), a Polar descreve o compartilhamento no menu rápido do pré-treino, acessado pelo botão LUZ. O manual também prevê pareamento com o receptor. O modo Inventario não inicia pareamento. Esse exemplo ilustra onde procurar a função e não representa um teste de compatibilidade com esse relógio.

### Compilar e gravar

Na pasta do projeto, compile o modo padrão da edição pública.

```powershell
powershell -NoProfile -ExecutionPolicy Bypass -File .\compilar.ps1 -Modo Inventario
```

Aguarde `V17 verificado. Modo=Inventario. Bonding=OFF. Monitor=OFF.` O firmware ficará em `build_inventario\BitDogLab_GATT_V17.uf2`.

Feche os monitores seriais. Conecte **somente a placa de destino** mantendo BOOTSEL pressionado e solte o botão após conectar o cabo. A gravação substitui o programa atual. O script confere a compilação, chama o picotool com verificação e reinicia a placa.

```powershell
powershell -NoProfile -ExecutionPolicy Bypass -File .\gravar.ps1 -Modo Inventario
```

O caminho padrão do gravador é `%USERPROFILE%\.pico-sdk\picotool\2.3.1\picotool\picotool.exe`. Em outra instalação, acrescente `-Picotool` seguido do caminho completo do executável entre aspas. A edição pública compila localmente, sem a opção `-Pronto`.

### Ler o inventário GATT

Após a reinicialização, identifique a porta **Serial USB** da placa. As portas de emulação serial Bluetooth do Windows pertencem a outros serviços.

```powershell
Get-PnpDevice -PresentOnly -Class Ports | Format-Table Status, FriendlyName -AutoSize
```

Substitua `COM12` pela porta identificada. O script a seguir apenas lê a saída USB por 120 segundos.

```powershell
powershell -NoProfile -ExecutionPolicy Bypass -File .\capturar.ps1 -Porta COM12 -Segundos 120
```

| Etapa | Ação | Resultado esperado |
| --- | --- | --- |
| Busca | Aguarde `INVENTARIO BLE`. Use **A** para percorrer os candidatos. | O OLED mostra nome, endereço e informações do anúncio. |
| Seleção | Confira o seu aparelho e aguarde a indicação `CON`. Pressione **B uma vez**. | A placa conecta e observa a estabilidade do enlace por 5 segundos. |
| Descoberta | Aguarde `=== FIM GATT ===`. | O terminal lista serviços, características e o resultado da consulta de bateria. |
| Consulta | Use **A** para percorrer os serviços. | O OLED mostra o UUID do serviço selecionado. |
| Recepção | Se aparecer **B LER BPM**, pressione **B** novamente para autorizar as notificações. | O terminal registra `[HRS]` e o OLED mostra o BPM em texto quando chegar uma medição. |
| Encerramento | Pressione **JOY**. | A placa encerra a conexão, remove a assinatura local e retorna à busca. |

Se o OLED indicar `B USB JOY BUSCA`, B repete o relatório. Enquanto aparecer `LENDO GATT`, aguarde a conclusão do relatório. O fim da captura no PC encerra somente a leitura serial. Para encerrar a conexão na placa, use JOY.

## 3. Interpretar os resultados

O GATT organiza os dados em **serviços** e **características**. Cada item tem um identificador chamado UUID. Procure a característica dentro do serviço correto. No relatório, `S02`, por exemplo, associa o serviço às suas características. A numeração pode mudar entre aparelhos.

![Serviço 180D com característica 2A37 e propriedade NOTIFY. O OLED de texto mostra uma amostra de 78 BPM em um teste simulado.](docs/servico_cardiaco.png)

**Exemplo abreviado de um ensaio simulado**

```text
=== GATT COMPLETO === SERVICOS 2/2 CARACT 2/2 180D=SIM 2A37=SIM STATUS=00
[SERV S02] ... UUID16=180D ... chars=1 consultado status=00
[CHAR S02] ... UUID16=2A37 ... props=10 NOTIFY
=== FIM GATT ===
[HRS] NOTIFY 2A37 OK. AGUARDANDO MEDICAO
[HRS] AMOSTRA=1 BPM=78
```

Nesse exemplo, o serviço `180D` contém a característica `2A37` com a propriedade `NOTIFY`. O segundo toque em B grava a preferência de receber notificações no descritor de configuração do cliente (CCCD, UUID `2902`). A linha `AMOSTRA=1 BPM=78` demonstra a chegada de uma medição. O sucesso da configuração de notificações, isoladamente, ainda não demonstra a recepção de BPM.

| Resultado observado | Interpretação e próximo passo |
| --- | --- |
| `180D=SIM`, `2A37=SIM` e `NOTIFY` | Há um candidato ao serviço cardíaco padrão (HRS). Use **B LER BPM**. A placa aceita BPM de 8 ou 16 bits. |
| `180F` com `2A19 READ` | A placa tenta ler a bateria automaticamente. Essa leitura é independente do fluxo cardíaco. |
| `GATT PARCIAL`, `?` ou queda durante a descoberta | A consulta ficou incompleta. Repita antes de concluir que um serviço está ausente. |
| `GATT COMPLETO` sem `180D` ou sem `2A37` | Verifique se o compartilhamento por BLE está ativo e faça nova busca. O serviço pode depender do modo do relógio ou das permissões da conexão. |
| `NOTIFY 2A37 OK` sem amostras | Confira o contato com o pulso e mantenha o modo de transmissão ativo. Aguarde a primeira leitura. |
| `ERRO ATT`, `ERRO CCCD` ou `TEMPO CCCD` | A assinatura não foi concluída. Confira requisitos de pareamento e acesso no manual. Registre o código de erro e saia com JOY. |
| `3E` antes de GATT | O enlace inicial falhou. Confira distância, anúncio recente e conexões simultâneas antes de tentar de novo. |

No cliente HRS, o OLED mostra `BPM --` se o dado for inválido, se o sensor indicar falta de contato ou se decorrerem 10 segundos sem atualização. O modo Inventario não solicita a chave Xiaomi nem inicia pareamento. Considere que a transmissão padrão pode ocorrer sem criptografia do enlace e use um ambiente de teste controlado. Se o fabricante exigir um vínculo específico, será necessário implementar o fluxo autorizado para aquele modelo.

**Limites da descoberta.** A busca acompanha até 48 candidatos e usa anúncios BLE legados conectáveis do tipo `ADV_IND`, vistos nos últimos 10 segundos. Um aparelho com outro tipo de anúncio pode não aparecer como `CON`. O inventário armazena até 32 serviços primários e 192 características. Um endereço privado pode mudar ao longo do tempo.

## 4. Quando o relógio usa um protocolo próprio

A Xiaomi Smart Band 9 testada ilustra esse caso. A placa encontrou 9 serviços e 19 características. A bateria estava disponível por `180F/2A19`. A frequência cardíaca chegou pelo serviço Xiaomi `FE95`, após autenticação, mesmo sem `180D/2A37` naquele inventário.

Para adaptar outro modelo, siga este roteiro.

1. **Documente o aparelho.** Anote fabricante, variante, firmware e modo de transmissão. Repita o inventário no modo normal e no modo de compartilhamento, se existir.
2. **Separe as medições.** Verifique individualmente BPM, bateria, passos e demais campos. O serviço cardíaco padrão não garante acesso a passos, calorias diárias, sono ou SpO₂.
3. **Identifique a interface autorizada.** Consulte o manual, o SDK ou a API do fabricante. Se os dados estiverem disponíveis apenas pelo aplicativo ou por uma API web, avalie uma ponte pelo celular ou PC. Nesse caso, o caminho deixa de ser uma conexão BLE direta entre a placa e o relógio.
4. **Isole o protocolo.** Para um serviço próprio documentado, crie um módulo em `src/` com cabeçalho em `inc/`. Registre-o no CMake. Descubra os identificadores de acesso na conexão atual, confira as propriedades e siga as exigências de autorização do fabricante. Evite escrever em características desconhecidas.
5. **Valide no terminal antes de criar uma tela.** Compare uma sequência de leituras com o relógio, teste falta de contato, desligamento da transmissão e reconexão. Represente campos ausentes por `ND`. Preserve zero quando for uma contagem válida.
6. **Registre a compatibilidade.** Use a [ficha de ensaio](docs/COMPATIBILIDADE.md) para distinguir detecção, conexão, assinatura e recebimento efetivo de dados.

Se faltar uma interface documentada ou uma autorização necessária, registre o modelo como pendente. A presença de um UUID de fabricante, sozinha, não identifica o formato dos dados.

## 5. Reproduzir o ensaio com a Xiaomi Smart Band 9

Use esta seção para o modelo **M2345B1**, com uma pulseira própria já configurada e credencial válida de 16 bytes disponível por meio autorizado. O PC fornece o material de autenticação por USB no início de cada sessão. O pareamento BLE e a autenticação Xiaomi são etapas distintas.

> O arquivo privado fica em `%LOCALAPPDATA%\BitDogLab\Xiaomi\auth_key.bin`. O projeto não inclui nem extrai credenciais. Sem esse arquivo, ainda é possível usar o modo Inventario. Mantenha a pulseira configurada e preserve seu vínculo atual.

Confira apenas o tamanho do arquivo, sem imprimir seu conteúdo. Durante a compilação, o PowerShell pedirá o endereço Bluetooth da sua pulseira. Digite-o localmente no formato `AA:BB:CC:DD:EE:FF`.

```powershell
(Get-Item "$env:LOCALAPPDATA\BitDogLab\Xiaomi\auth_key.bin").Length
powershell -NoProfile -ExecutionPolicy Bypass -File .\compilar.ps1 -Modo Monitor
```

Depois de confirmar `Modo=Monitor. Bonding=ON. Monitor=ON.`, coloque a placa em BOOTSEL e grave o programa.

```powershell
powershell -NoProfile -ExecutionPolicy Bypass -File .\gravar.ps1 -Modo Monitor
```

Após o reinício, confira a porta e inicie o script **antes** de pressionar B.

```powershell
powershell -NoProfile -ExecutionPolicy Bypass -File .\capturar_auth.ps1 -Porta COM12 -ExigirVinculo
```

1. Aguarde `MONITOR BLE`, selecione o alvo com A se necessário e pressione **B** quando aparecer `MAC OK CON`.
2. Se o OLED pedir `B CONFIRMA`, confira a solicitação na pulseira e confirme na placa. O reaproveitamento de um vínculo válido pode dispensar essa etapa. Use apenas uma placa e uma conexão USB de confiança. O método BLE Just Works não autentica a identidade por comparação numérica.
3. Aguarde `MONITOR CONTINUO` e as linhas `[SAUDE] AMOSTRA=`. Use **B** para avançar e **A** para voltar. A navegação é circular.
4. Para parar, pressione **JOY**, aguarde `FIM` e confira o resumo. Outro toque em JOY retorna à busca. Inicie nova captura no PC antes da próxima conexão.

| Página do modo Monitor | O que a tela apresenta |
| --- | --- |
| Pulso | BPM em destaque, indicador de conexão, bateria e curva recente. |
| Histórico | Até 48 amostras em ordem de chegada. A tela calcula mínimo, média e máximo com os valores válidos. |
| Atividade | Passos, calorias, horas em pé e total de amostras da sessão, conforme os campos disponíveis. |

A curva representa a evolução do BPM por amostra. Os intervalos podem variar. O monitor sinaliza atraso após 10 segundos sem dados e pede parada após 60 segundos sem novas amostras. Uma amostra com atividade pode chegar sem BPM. Se a bateria GATT estiver disponível, o monitor tenta atualizá-la a cada dois minutos.

No caso de `3E` durante o estabelecimento inicial, o modo Monitor permite até três novas tentativas no alvo selecionado. Após o início do GATT, uma queda exige nova sessão manual. `ACK_STOP_L1=SIM` confirma o recebimento no transporte. `STOP_CONFIRMADO=SIM` exige resposta explícita de sucesso da aplicação.

<details>
<summary>Salvar uma sessão Xiaomi em CSV local</summary>

Para gravar os dados, use este comando no lugar da captura simples. Escolha uma pasta local privada. O arquivo contém o horário de recepção no PC com fuso, número da amostra, BPM, passos, calorias e horas em pé. Campos ausentes ficam vazios.

```powershell
$csv = Join-Path $env:LOCALAPPDATA ("BitDogLab\Xiaomi\sessao-" + (Get-Date -Format "yyyyMMdd-HHmmss") + ".csv")
powershell -NoProfile -ExecutionPolicy Bypass -File .\capturar_auth.ps1 -Porta COM12 -ExigirVinculo -Csv "$csv"
```

O script recusa sobrescrever um arquivo existente. Ctrl+C encerra o programa no computador. Para solicitar a parada da coleta na placa, pressione JOY.

</details>

## 6. Organização do código e reprodução dos testes

![RP2040 com FreeRTOS SMP. O núcleo 0 envia a tela por uma fila de uma posição para o núcleo 1, que atualiza o OLED.](docs/arquitetura_smp.png)

A tarefa do núcleo 0 atende o rádio, a USB e os botões. A cada 250 ms, ela coloca uma cópia do estado da tela em uma fila FreeRTOS de uma posição. Se a tela anterior ainda estiver na fila, a nova a substitui. A tarefa do núcleo 1 lê o estado mais recente e atualiza o OLED SSD1306 pelo I²C1. O SDA usa GPIO 14 e o SCL usa GPIO 15. Os botões A, B e JOY usam GPIO 5, 6 e 22, respectivamente.

| Arquivo | Função |
| --- | --- |
| [main.c](src/main.c) | Tarefas FreeRTOS SMP, botões e fila do visor. |
| [central.c](src/central.c) e [scan_ble.c](src/scan_ble.c) | Busca, seleção, conexão e transições entre etapas. |
| [gatt_inventario.c](src/gatt_inventario.c) e [bateria.c](src/bateria.c) | Serviços, características e leitura de bateria. |
| [hrs.c](src/hrs.c) e [ble_data.c](src/ble_data.c) | Assinatura de notificações e interpretação do BPM padrão. |
| [xiaomi_ble.c](src/xiaomi_ble.c) | Sessão específica da Xiaomi e estatísticas de atividade. |
| [visor.c](src/visor.c) e [painel.c](src/painel.c) | Desenho das telas e atualização do OLED. |

Consulte [os resultados e comandos de teste](testes/RESULTADO_HOST.txt) e os [avisos das dependências](licencas/). Os testes em computador usam eventos e valores sintéticos. O projeto tem finalidade educacional e não possui validação clínica.

## 7. Privacidade e contribuições

Use somente aparelhos próprios ou autorizados. A edição pública é distribuída em código-fonte. Os arquivos de compilação do modo Monitor podem conter o endereço do dispositivo. Mantenha fora do Git os binários, as chaves, os bancos de dados, as capturas de terminal e as medições pessoais. O OLED de busca pode mostrar o endereço Bluetooth. Revise também fotos e vídeos.

Ao contribuir com outro modelo, compartilhe apenas a ficha técnica anonimizada. Para confirmar a recepção, basta informar se o contador avançou e se o comportamento foi coerente com o visor.

## Referências técnicas

- [Bluetooth SIG — Heart Rate Service 1.0](https://www.bluetooth.com/wp-content/uploads/Files/Specification/HTML/HRS_v1.0/out/en/index-en.html)
- [Bluetooth SIG — Heart Rate Profile 1.0](https://www.bluetooth.com/wp-content/uploads/Files/Specification/HTML/HRP_v1.0/out/en/index-en.html)
- [Bluetooth SIG — Assigned Numbers](https://www.bluetooth.com/wp-content/uploads/Files/Specification/HTML/Assigned_Numbers/out/en/index-en.html)
- [BlueKitchen — GATT Client do BTstack](https://bluekitchen-gmbh.com/btstack/develop/appendix/gatt_client/)
- [FreeRTOS — código-fonte do kernel](https://github.com/FreeRTOS/FreeRTOS-Kernel)
