![Monitor BLE BitDogLab com Pico W, C e FreeRTOS SMP](docs/capa_monitor_ble.png)

# Monitor BLE autônomo · BitDogLab V1.8

A BitDogLab recebe dados da **Xiaomi Smart Band 9** por Bluetooth Low Energy (BLE). O programa em C usa o FreeRTOS SMP nos dois núcleos do Pico W. O visor OLED alterna entre o pulso em BPM, o histórico e a atividade. A tela de atividade mostra passos, calorias, horas em pé e o número de amostras, conforme os campos recebidos.

**Novidade da V1.8** — Depois do cadastro inicial por USB, a placa procura a pulseira e tenta se reconectar com as informações gravadas na memória flash. Você pode fechar o terminal. O monitoramento na placa continua enquanto ela estiver alimentada e a sessão estiver ativa.

**Resultado de bancada** — No ensaio com a Smart Band 9 M2345B1, a BitDogLab voltou a se conectar automaticamente após a desvinculação da pulseira em outro aparelho. A partida após o desligamento completo da placa, usando apenas uma fonte USB, ainda precisa de confirmação física. As 162 amostras do ensaio anterior pertencem à V1.7. [Resultados e limites dos testes](testes/RESULTADO_HOST.txt).

![Simulação do visor com dados fictícios](docs/navegacao_oled.gif)

[Instalação](#1-compilar-e-gravar-o-monitor) · [Cadastro](#2-cadastrar-a-pulseira-uma-vez) · [Teste sem PC](#3-testar-sem-computador) · [Serial](#4-acompanhar-a-serial-quando-desejar) · [Apagar cadastro](#5-apagar-ou-trocar-o-cadastro) · [Outros relógios](#6-testar-outra-pulseira-ou-smartwatch)

## O que mudou

Na V1.7, o script `capturar_auth.ps1` entregava o material de autenticação a cada sessão. A mensagem `SEM CHAVE USB` indicava que o monitor ainda aguardava esse material. O vínculo BLE e a autenticação do aplicativo Xiaomi são etapas distintas.

Na V1.8, o cadastro contém o endereço Bluetooth público e a chave de 16 bytes. A placa solicita novos bytes aleatórios ao controlador Bluetooth a cada sessão. O monitor mantém a exigência de vínculo seguro e dispensa a opção `-ExigirVinculo`. O computador só é necessário para instalar, cadastrar, apagar ou acompanhar a saída serial.

| Modo | Finalidade | Arquivo gerado ao compilar |
| --- | --- | --- |
| **Monitor** | Reconexão e monitoramento da Smart Band 9 cadastrada. | `build_autonomo\BitDogLab_GATT_V18.uf2` |
| **Inventário** | Descoberta de serviços GATT e teste do serviço cardíaco padrão de outros aparelhos. | `build_inventario\BitDogLab_Inventario_V18.uf2` |

Esta pasta do GitHub contém o código-fonte. Compile o modo desejado antes de gravar a placa. Para usar o Monitor já instalado e cadastrado, vá direto ao [teste sem computador](#3-testar-sem-computador).

## 1. Compilar e gravar o Monitor

### Preparar o ambiente no VS Code

Use uma BitDogLab com **Pico W, RP2040 e 2 MiB de flash**, cabo USB de dados e Windows PowerShell 5.1 ou posterior. No VS Code, abra **Terminal → Novo Terminal** com o ambiente Raspberry Pi Pico configurado. A compilação de referência usa Git, CMake, Ninja, Arm GNU Toolchain 14.2.Rel1, [Pico SDK 2.1.1](https://github.com/raspberrypi/pico-sdk) com seus submódulos, [picotool 2.3.1](https://github.com/raspberrypi/picotool) e FreeRTOS-Kernel com a porta RP2040.

Se você já tem uma cópia atualizada do repositório, abra a pasta **FPGA** no VS Code e inicie o terminal nessa raiz. Para uma cópia nova, abra o terminal na pasta que receberá o repositório e execute apenas uma vez.

```powershell
git -c core.longpaths=true clone https://github.com/proforlandorochafilho/FPGA.git FPGA
if ($LASTEXITCODE -ne 0) { throw 'Falha ao clonar FPGA.' }
Set-Location -LiteralPath .\FPGA
```

Na raiz de **FPGA**, use o bloco abaixo para selecionar o kernel. O bloco inicializa somente o submódulo deste projeto, se houver. Sem o submódulo, ele usa a variável `FREERTOS_KERNEL_PATH` ou obtém a revisão de referência em uma pasta separada do repositório. Se já tiver outra instalação, defina essa variável com o caminho da pasta raiz do kernel antes de executar o bloco.

```powershell
$projeto = 'BitDogLab/Monitor_BLE_BitDogLab'
if (-not (Test-Path -LiteralPath "$projeto/compilar.ps1")) {
    throw 'Abra o terminal na raiz do repositorio FPGA atualizado.'
}
$submodulo = "$projeto/lib/FreeRTOS-Kernel"
$entrada = git ls-files --stage -- $submodulo
if ($LASTEXITCODE -ne 0) { throw 'Confira a pasta do repositorio.' }

if ($entrada -match '^160000 ') {
    git -c core.longpaths=true submodule update --init -- $submodulo
    if ($LASTEXITCODE -ne 0) { throw 'Falha ao inicializar o submodulo.' }
    $kernel = Join-Path $PWD $submodulo
} elseif ($env:FREERTOS_KERNEL_PATH) {
    $kernel = $env:FREERTOS_KERNEL_PATH
} else {
    $revisao = '03db672b8f45db24aa99f12051f7cf86746b9ed9'
    $kernel = Join-Path $env:USERPROFILE 'pico-deps\FreeRTOS-Kernel-03db672'
    if (-not (Test-Path -LiteralPath $kernel)) {
        git -c core.longpaths=true clone https://github.com/FreeRTOS/FreeRTOS-Kernel.git "$kernel"
        if ($LASTEXITCODE -ne 0) { throw 'Falha ao clonar o kernel.' }
        git -C "$kernel" -c core.longpaths=true checkout --detach $revisao
        if ($LASTEXITCODE -ne 0) { throw 'Falha ao selecionar a revisao.' }
    }
    if ((git -C "$kernel" rev-parse HEAD) -ne $revisao) {
        throw 'Confira a revisao do kernel ou defina FREERTOS_KERNEL_PATH.'
    }
}

$env:FREERTOS_KERNEL_PATH = (Resolve-Path -LiteralPath $kernel -ErrorAction Stop).Path
Set-Location -LiteralPath $projeto
```

### Compilar

Mantenha o mesmo terminal na pasta `BitDogLab/Monitor_BLE_BitDogLab` para os próximos comandos. A variável acima vale para esta sessão. O script também aceita `-Kernel` e `-Sdk` com os caminhos das respectivas pastas. Por padrão, procura o SDK em `PICO_SDK_PATH` e depois em `%USERPROFILE%\.pico-sdk\sdk\2.1.1`.

```powershell
powershell -NoProfile -ExecutionPolicy Bypass -File .\compilar.ps1 -Kernel "$env:FREERTOS_KERNEL_PATH"
```

Aguarde a mensagem **V1.8 compilada**. Se houver erro, interrompa o procedimento antes de gravar. O endereço MAC e a chave ficam fora da compilação.

### Gravar

A gravação substitui o programa da placa. Feche os monitores seriais e deixe apenas a BitDogLab de destino conectada. Com a placa desligada, segure **BOOTSEL**, conecte o cabo ao PC e solte o botão. O picotool pode reconhecer a placa mesmo quando o volume RPI-RP2 não aparece no Explorer.

```powershell
powershell -NoProfile -ExecutionPolicy Bypass -File .\gravar.ps1
```

O script confere as somas SHA-256 do UF2 e do cache CMake, a família RP2040 e os endereços dos blocos. Depois executa `picotool load` com verificação e reinicia a placa. Procura o picotool 2.3.1 na instalação da extensão Pico ou no PATH. Também aceita `-Picotool` com o caminho completo do executável.

Na primeira instalação, aguarde **V18 CONFIG USB** e **SEM CADASTRO**. Com um cadastro V1.8 válido, a placa vai direto à busca. A gravação pelo script preserva os três setores finais. Evite apagar toda a flash.

## 2. Cadastrar a pulseira uma vez

O monitor foi preparado para uma pulseira própria com endereço público estável e chave de aplicativo já disponível ao proprietário. O arquivo local padrão é `%LOCALAPPDATA%\BitDogLab\Xiaomi\auth_key.bin`, com 16 bytes binários. A chave é diferente do endereço MAC. Cada proprietário deve manter sua chave fora do repositório. Se o Mi Fitness estiver usando a conexão, desative temporariamente o Bluetooth do celular para o teste. Preserve o vínculo atual da pulseira.

Confira a porta USB depois que a placa reiniciar. O número pode mudar. Use a porta **Dispositivo Serial USB** da BitDogLab. As portas seriais por link Bluetooth do Windows têm outra finalidade.

```powershell
Get-PnpDevice -PresentOnly -Class Ports |
    Format-Table Status, FriendlyName -AutoSize
```

Com a porta correta e o OLED em **SEM CADASTRO**, execute uma vez. Substitua `COM12` se necessário.

```powershell
powershell -NoProfile -ExecutionPolicy Bypass -File .\provisionar.ps1 -Porta COM12
```

1. Digite no seu PC o MAC completo que consta em **Sobre o dispositivo**. Use seis pares hexadecimais separados por dois-pontos. O parâmetro `-Mac` permite informar o endereço diretamente. Use `-Arquivo` para indicar outro caminho privado para a chave.
2. Compare os doze dígitos no OLED, exibidos sem separadores. Pressione e solte **B** em até 40 segundos se estiverem corretos. **A** cancela. O script espera a confirmação do mesmo endereço antes de transmitir a chave.
3. Aguarde **[V18] GRAVADO** e solte todos os botões. A placa inicia o rádio. A mensagem confirma a gravação local. A verificação da chave ocorre ao conversar com a pulseira.
4. Se a placa mostrar **B CONFIRMA** durante a segurança BLE, confirme apenas com a sua pulseira próxima e reconhecida. Aceite o pedido na pulseira, se houver. Um vínculo que pode ser reutilizado dispensa essa nova confirmação.

**Cuide da placa como uma credencial.** A chave é enviada pelo cabo USB e fica legível na flash externa. Use somente um PC e uma placa de confiança. Quem tiver acesso físico à memória poderá obter a chave. O CRC detecta corrupção acidental. O firmware não possui comando para exportar a chave.

## 3. Testar sem computador

1. Primeiro, confirme a chegada de dados. Na tela de atividade, o contador **AMOSTRAS** deve aumentar. A bateria isolada não comprova a recepção de dados de saúde.
2. Pressione o joystick para pausar e aguarde **PAUSADO**. Essa pausa vale até o próximo toque no joystick ou até desligar.
3. Desligue a placa, retire o cabo do PC e ligue-a em uma fonte USB adequada. Deixe os botões soltos. Mantenha a pulseira próxima e livre para aceitar uma conexão.
4. Procure **AUTO BUSCA**, **TESTE ENLACE** e **SEGURANCA BLE**. O teste de enlace dura cinco segundos. Aguarde a sessão e verifique se o contador volta a crescer.
5. Para testar a recuperação, afaste a pulseira até perder o enlace e aproxime-a novamente. A placa espera 1, 2, 4, 8, 16 e depois até 30 segundos entre as buscas. Cada tentativa exige um anúncio conectável recente do mesmo MAC público. O contador de amostras começa outra vez.

![Pulso, gráfico e atividade com valores simulados](docs/previa_3_telas.png)

| Controle | Ação no Monitor |
| --- | --- |
| **A** em funcionamento | Volta uma tela. |
| **B** em funcionamento | Avança entre pulso, histórico e atividade. |
| **JOY** pressionado | Pausa a busca ou solicita o fim da coleta. Quando aparecer PAUSADO, outro toque retoma a busca. |
| **A** mantido ao ligar | Entra na configuração USB antes de iniciar o rádio. Solte ao aparecer V18 CONFIG USB. |

O gráfico usa até 48 amostras. Uma lacuna indica ausência de pulso válido. A placa oculta o BPM após 10 segundos sem atualização. Depois de 60 segundos sem amostras, solicita a parada e prepara uma nova conexão. A indicação de bateria pode continuar disponível mesmo se não houver BPM. Aplicação de laboratório, sem finalidade de diagnóstico.

### Se algo não funcionar

| Sinal | Verificação |
| --- | --- |
| `SEM CHAVE USB` | Confira a versão na tela e a placa gravada. Essa mensagem pertence ao fluxo antigo. |
| `SEM CADASTRO` | Execute `provisionar.ps1`. Uma fonte USB sozinha não faz o primeiro cadastro. |
| `JA CADASTRADO` | Reinicie sem segurar A para usar o cadastro atual. |
| `SETOR INVALIDO` | O setor contém dados desconhecidos ou incompletos. Revise o histórico da placa antes de decidir apagar. |
| `AUTO BUSCA` contínuo ou `HCI 3E` | Confira o MAC, aproxime a pulseira e interrompa outras conexões temporariamente. O código 3E pode ocorrer antes da autenticação. |
| `B CONFIRMA` | Confira o aparelho e confirme em B dentro da janela de segurança de 25 s. |
| `AUTH RECUSADA` | A placa suspende as tentativas. Confira a credencial e a pulseira. JOY permite uma nova tentativa. |
| `REINICIE PLACA` | Reinicie e observe a próxima etapa. Use o monitor serial se persistir. |
| Erro de acesso à COM | Confirme a porta após o reboot e feche aplicativos que a ocupam. |
| picotool informa ausência de dispositivo | Reentre em BOOTSEL físico com cabo de dados. Esta versão desativa os pedidos automáticos de BOOTSEL via USB do SDK. |

## 4. Acompanhar a serial quando desejar

```powershell
powershell -NoProfile -ExecutionPolicy Bypass -File .\monitorar.ps1 -Porta COM12
```

A escuta é opcional e somente de leitura. **Ctrl+C termina a escuta no PC.** Para parar a sessão na placa, use JOY. A porta transmite medições pessoais. Use apenas hosts confiáveis.

Para criar um CSV privado de dois minutos, use um arquivo novo. O horário corresponde ao recebimento no PC. As células sem valor ficam vazias. A pasta privada de destino deve existir.

```powershell
$csv = Join-Path $env:LOCALAPPDATA ("BitDogLab\Xiaomi\ensaio-" + (Get-Date -Format "yyyyMMdd-HHmmss") + ".csv")
powershell -NoProfile -ExecutionPolicy Bypass -File .\monitorar.ps1 -Porta COM12 -Segundos 120 -Csv $csv
```

## 5. Apagar ou trocar o cadastro

Reinicie a placa com **A** pressionado e solte quando aparecer **V18 CONFIG USB**. Feche a escuta serial.

```powershell
powershell -NoProfile -ExecutionPolicy Bypass -File .\provisionar.ps1 -Porta COM12 -Apagar
```

Confirme pressionando o **joystick** somente quando o OLED perguntar **APAGAR CADASTRO?**. A cancela. Após **[V18] APAGADO**, a placa aguarda novo cadastro. Se houver dados desconhecidos no setor, a confirmação também os apaga.

O comando limpa somente o setor de cadastro. O arquivo privado do computador e os vínculos BLE do BTstack permanecem. **Trocar de firmware pode deixar o cadastro antigo na flash.** Antes de mudar de projeto, apague o cadastro. Antes de repassar a placa a terceiros, cuide também dos vínculos e demais dados locais.

## 6. Testar outra pulseira ou smartwatch

Para um modelo ainda desconhecido, use o modo **Inventário**. Ele procura serviços GATT e permite testar o serviço cardíaco padrão sem acessar a credencial Xiaomi. Prepare o ambiente da seção 1 e use o mesmo terminal na pasta do projeto. Para voltar ao Monitor, grave novamente a imagem compilada na seção 1.

1. Consulte o manual do relógio. Ative o compartilhamento de frequência cardíaca via Bluetooth se existir. Alguns modelos exigem iniciar uma atividade.
2. Compile o Inventário e aguarde a mensagem **V1.8 compilada**.

   ```powershell
   powershell -NoProfile -ExecutionPolicy Bypass -File .\compilar.ps1 -Modo Inventario -Kernel "$env:FREERTOS_KERNEL_PATH"
   ```

3. Feche a escuta serial, entre em BOOTSEL e grave o Inventário.

   ```powershell
   powershell -NoProfile -ExecutionPolicy Bypass -File .\gravar.ps1 -Modo Inventario
   ```

4. Após o reinício, confira a porta USB e inicie a captura passiva.

   ```powershell
   powershell -NoProfile -ExecutionPolicy Bypass -File .\capturar.ps1 -Porta COM12 -Segundos 120
   ```

5. Use **A** para percorrer a lista, **B** para conectar ao seu dispositivo com indicação `CON` e **JOY** para encerrar e buscar novamente. Aguarde o relatório completo.
6. Procure `180D` e a característica `2A37` com `NOTIFY` dentro desse mesmo serviço. Se o visor indicar **B LER BPM**, pressione B para assinar as notificações e confira várias medições sucessivas.
7. Registre o resultado na [ficha de compatibilidade](docs/COMPATIBILIDADE.md). Um inventário parcial ou uma assinatura sem medições exige mais investigação. Esse modo não inicia pareamento.

![Exemplo simulado de uma medição pelo serviço cardíaco padrão](docs/servico_cardiaco.png)

Na Smart Band 9 ensaiada, o inventário mostrou `180F/2A19` para a bateria e não apresentou `180D/2A37`. O Monitor usa o serviço específico `FE95`, autenticação de aplicativo e o fluxo de atividade da Xiaomi. Um novo MAC, por si só, não torna outro protocolo compatível.

## 7. Organização e privacidade

![Arquitetura das duas tarefas no FreeRTOS SMP](docs/arquitetura_smp.png)

- O núcleo 0 gerencia os botões, o cadastro local e a central BLE. Durante a configuração, o rádio permanece desligado. O núcleo 1 desenha o OLED via I²C1, SDA no GPIO 14 e SCL no GPIO 15. Uma fila transporta apenas o estado visual.
- `src/cadastro.c` controla as confirmações. `src/credencial.c` usa o setor `0x1FD000–0x1FDFFF`, em offsets da flash de 2 MiB. Os dois setores finais pertencem ao BTstack. O linker, a rotina de gravação e o leitor do cadastro conferem limites.
- `src/central.c` verifica o anúncio, o endereço retornado pelo controlador e a conexão segura antes de usar a chave. Um pareamento novo exige confirmação física. O método Just Works não fornece proteção MITM. A aplicação valida a autenticação do dispositivo antes de monitorar.
- `src/xiaomi_ble.c` conduz a sessão do Monitor. `src/hrs.c` atende ao Inventário. Os cenários de regressão também exercitam trechos antigos que ficam fora das imagens V1.8.
- Antes de publicar, revise os arquivos preparados com `git diff --cached --stat`. O `.gitignore` exclui firmware, compilações, chaves e CSV. Nunca publique uma leitura integral da flash, backups, identificadores, medições ou capturas pessoais.

[Resultados dos testes](testes/RESULTADO_HOST.txt) · [Avisos e licenças das dependências](licencas/)

## Referências técnicas

- [Bluetooth SIG — Heart Rate Service 1.0](https://www.bluetooth.com/wp-content/uploads/Files/Specification/HTML/HRS_v1.0/out/en/index-en.html)
- [Bluetooth SIG — Heart Rate Profile 1.0](https://www.bluetooth.com/wp-content/uploads/Files/Specification/HTML/HRP_v1.0/out/en/index-en.html)
- [Bluetooth SIG — Assigned Numbers](https://www.bluetooth.com/wp-content/uploads/Files/Specification/HTML/Assigned_Numbers/out/en/index-en.html)
- [BlueKitchen — GATT Client do BTstack](https://bluekitchen-gmbh.com/btstack/develop/appendix/gatt_client/)
- [FreeRTOS — código-fonte do kernel](https://github.com/FreeRTOS/FreeRTOS-Kernel)
