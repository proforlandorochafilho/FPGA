#requires -Version 5.1
param(
    [string]$Porta='COM12',
    [ValidateRange(0,2147483647)][int]$Segundos=0,
    [switch]$ExigirVinculo,
    [string]$Csv,
    [string]$Arquivo=(Join-Path $env:LOCALAPPDATA 'BitDogLab\Xiaomi\auth_key.bin')
)
$ErrorActionPreference='Stop'
if (-not (Test-Path -LiteralPath $Arquivo -PathType Leaf)) {
    throw 'Arquivo privado de 16 bytes nao encontrado. Nao envie a chave pelo chat.'
}
if ((Get-Item -LiteralPath $Arquivo).Length -ne 16) {
    throw 'O arquivo deve conter exatamente 16 bytes binarios.'
}
$Arquivo = (Resolve-Path -LiteralPath $Arquivo).ProviderPath
function Enviar-Material([System.IO.Ports.SerialPort]$Serial, [string]$Path) {
    $chave=$null; $nonce=$null; $material=$null; $msg=$null; $rng=$null
    try {
        $chave=[IO.File]::ReadAllBytes($Path)
        if ($chave.Length -ne 16) { throw 'O arquivo deve conter exatamente 16 bytes binarios.' }
        $nonce=New-Object byte[] 16
        $rng=[Security.Cryptography.RandomNumberGenerator]::Create()
        $rng.GetBytes($nonce)
        $material=New-Object byte[] 32
        [Array]::Copy($chave,0,$material,0,16)
        [Array]::Copy($nonce,0,$material,16,16)
        $msg=New-Object byte[] 66
        $hex=[Text.Encoding]::ASCII.GetBytes('0123456789ABCDEF')
        $msg[0]=75; $msg[65]=10
        for($i=0;$i -lt 32;$i++){
            $msg[1+2*$i]=$hex[($material[$i] -shr 4)]
            $msg[2+2*$i]=$hex[($material[$i] -band 15)]
        }
        $Serial.Write($msg,0,$msg.Length)
    } finally {
        if($rng){$rng.Dispose()}
        if($null -ne $chave) { [Array]::Clear($chave,0,$chave.Length) }
        if($null -ne $nonce) { [Array]::Clear($nonce,0,$nonce.Length) }
        if($null -ne $material) { [Array]::Clear($material,0,$material.Length) }
        if($null -ne $msg) { [Array]::Clear($msg,0,$msg.Length) }
    }
}

# Manter apenas os ultimos contadores e resumos, inclusive em sessoes longas.
$serial=$null
$arquivoCsv=$null
$gravador=$null
$enviado=$false
$recebido=$false
$seguro=$false
$conectando=$false
$alvoOk=$false
$modoPlaca=''
$finalizacao=$null
$pendente=''
$ultimoResumo=''
$ultimaAmostra=0
$coleta=$false
$padraoAmostra='^\[SAUDE\] AMOSTRA=([0-9]+) BPM=(ND|[0-9]+) PASSOS=(ND|[0-9]+) CALORIAS=(ND|[0-9]+) HORAS_EM_PE=(ND|[0-9]+)$'
try {
    $serial=[System.IO.Ports.SerialPort]::new($Porta,115200)
    $serial.DtrEnable=$true
    $serial.RtsEnable=$true
    $serial.WriteTimeout=3000
    $serial.Open()
    if ($Csv) {
        $destino=$ExecutionContext.SessionState.Path.GetUnresolvedProviderPathFromPSPath($Csv)
        if ([IO.Path]::GetExtension($destino) -ne '.csv' -or $destino.StartsWith('\\')) {
            throw 'Use -Csv com um caminho local terminado em .csv.'
        }
        # CreateNew recusa a substituicao de um arquivo existente.
        $arquivoCsv=[IO.File]::Open($destino,[IO.FileMode]::CreateNew,[IO.FileAccess]::Write,[IO.FileShare]::Read)
        $gravador=[IO.StreamWriter]::new($arquivoCsv,[Text.Encoding]::ASCII)
        $gravador.AutoFlush=$true
        $gravador.WriteLine('recebido_em;amostra;bpm;passos;calorias;horas_em_pe')
        Write-Host "CSV privado iniciado em $destino"
    }
    Start-Sleep -Milliseconds 300
    $serial.DiscardInBuffer()
    Write-Host 'V17. Aguarde MAC OK CON e pressione B. Em B CONFIRMA, confira o pedido e pressione B novamente.'
    Write-Host 'No MONITOR use A/B para navegar e JOY para parar. Ctrl+C ou o limite de tempo encerram apenas a captura no PC.'
    if ($Segundos -gt 0) { Write-Host "Tempo de captura no PC em segundos = $Segundos" }
    $tempo=[Diagnostics.Stopwatch]::StartNew()
    while($Segundos -eq 0 -or $tempo.Elapsed.TotalSeconds -lt $Segundos) {
        $chunk=$serial.ReadExisting()
        if($chunk) {
            $pendente+=$chunk
            $linhas=$pendente -split ([char]10)
            $pendente=$linhas[-1]
            for($i=0;$i -lt $linhas.Length-1;$i++) {
                $linha=$linhas[$i].TrimEnd([char]13)
                if($linha -match $padraoAmostra) {
                    $numero=[long]$Matches[1]
                    if($numero -le $ultimaAmostra) { continue }
                    $ultimaAmostra=$numero
                    if ($gravador) {
                        $campos=@([DateTimeOffset]::Now.ToString('o'),$numero,$Matches[2],$Matches[3],$Matches[4],$Matches[5])
                        $gravador.WriteLine((($campos -replace '^ND$','') -join ';'))
                    }
                    Write-Host $linha
                    continue
                }
                if ($linha -match '^\[ALVO\] MODO=(\S+) MAC=(\S+)') {
                    $modoPlaca=$Matches[1]
                    $alvoOk=$Matches[2] -eq 'OK'
                    if ($modoPlaca -eq 'ENLACE') { throw 'Use capturar_enlace.ps1 para o modo Enlace.' }
                    if ($ExigirVinculo -and $modoPlaca -notin @('MONITOR','VINCULO','VINCULO_SAUDE')) {
                        throw 'Modo incorreto. Use o firmware Monitor, Vinculo ou VinculoSaude.'
                    }
                }
                if ($linha -match '^\[AUTH\] SOLICITA MATERIAL USB (\S+)$' -and $Matches[1] -ne 'V17') {
                    throw 'Versao incorreta. Use firmware e script V17.'
                }
                if ($linha -eq '[BLE] CONECTANDO') {
                    if ($enviado) { throw 'Nova conexao. Reinicie o script para autorizar outra sessao.' }
                    $conectando=$true
                    $seguro=$false
                }
                if ($linha -eq '[LINK] BLE SEGURO OK. VINCULO XIAOMI A VERIFICAR') {
                    $seguro=$conectando
                }
                if ($linha -eq '[AUTH] SOLICITA MATERIAL USB V17' -and -not $enviado) {
                    if (-not $conectando) { throw 'Inicie esta captura antes do botao B. Nenhum envio.' }
                    if ($modoPlaca -eq 'MONITOR' -and -not $alvoOk) { throw 'MAC alvo nao confirmado. Nenhum envio.' }
                    if (($ExigirVinculo -or $modoPlaca -notin @('CONTROLE','SAUDE')) -and -not $seguro) {
                        throw 'Falta confirmacao do enlace seguro. Nenhum envio.'
                    }
                    Enviar-Material $serial $Arquivo
                    $enviado=$true
                    Write-Host '[PC] Envio USB unico realizado. Aguarde a resposta da placa.'
                }
                if ($linha -match '^\[AUTH\] MATERIAL RECEBIDO') { $recebido=$true }
                if ($linha -match '^\[SAUDE\] COMANDO 8/45 ENVIADO') { $coleta=$true }
                if ($linha -match '^\[(SAUDE|CTRL)\] RESUMO ') { $ultimoResumo=$linha }
                if ($linha -match '^\[HCI\] DISCONNECT' -and $linha -notmatch '\(REPETICAO\)') {
                    $seguro=$false
                    $conectando=$false
                    $alvoOk=$false
                    if ($enviado) { $finalizacao=$tempo.Elapsed.TotalSeconds + 1.0 }
                    elseif ($modoPlaca -eq 'MONITOR' -and $linha -match 'reason=3E .*GATT_INICIADO=0') {
                        Write-Host '[PC] Queda antes da autenticacao. Aguarde a indicacao da placa.'
                    } else {
                        Write-Host '[PC] Enlace encerrado antes do envio. Confira o OLED para repetir a busca.'
                    }
                }
                # Somente eventos previstos. O resumo final nao repete a lista de amostras.
                if ($coleta -and $linha -match '^\[XIAOMI\] RX FRAME|^\[V17 |^\[SAUDE\] RESUMO ') { continue }
                if ($linha -match '^\[(AUTH|XIAOMI|BLE|HCI|LINK|SM|ERRO|BATERIA|V17(?: SMP| DIAG)?|ALVO|MONITOR|SAUDE|L2|CTRL|ESTADO)\]|^=== GATT|^=== FIM GATT') {
                    Write-Host $linha
                }
            }
            if($pendente.Length -gt 4096) { throw 'Linha serial invalida. Confira a porta e o firmware.' }
        }
        if ($null -ne $finalizacao -and $tempo.Elapsed.TotalSeconds -ge $finalizacao) { break }
        Start-Sleep -Milliseconds 40
    }
} finally {
    if ($serial) { $serial.Dispose() }
    if ($gravador) { $gravador.Dispose() }
    elseif ($arquivoCsv) { $arquivoCsv.Dispose() }
}
Write-Host '=== RESUMO V17 ==='
if ($ultimoResumo -and ($null -ne $finalizacao -or -not $coleta)) { Write-Host $ultimoResumo }
if (-not $enviado) { Write-Host '[PC] Nenhum envio de material privado.' }
elseif (-not $recebido) { Write-Host '[PC] Sem confirmacao de recebimento USB.' }
elseif ($null -eq $finalizacao) {
    Write-Host "[PC] Fim da captura local. Ultima amostra = $ultimaAmostra. Para parar a coleta ativa pressione JOY na placa."
}
else { Write-Host '[PC] Enlace encerrado. Inicie nova captura antes de conectar outra vez.' }
