#requires -Version 5.1
param(
    [ValidateNotNullOrEmpty()][string]$Porta='COM12',
    [ValidateRange(0,2147483647)][int]$Segundos=0,
    [string]$Csv
)
$ErrorActionPreference='Stop'
# Somente recepcao. Nao le a chave local nem envia comandos pela serial.
$padrao='^\[SAUDE\] AMOSTRA=([0-9]{1,10}) BPM=(ND|[0-9]{1,10}) PASSOS=(ND|[0-9]{1,10}) CALORIAS=(ND|[0-9]{1,10}) HORAS_EM_PE=(ND|[0-9]{1,10})$'
$serial=[IO.Ports.SerialPort]::new($Porta,115200)
$arquivo=$null
$gravador=$null
$pendente=''
$ultima=0L
$total=0L
try {
    $serial.DtrEnable=$true
    $serial.RtsEnable=$true
    $serial.Open()
    if ($Csv) {
        $destino=$ExecutionContext.SessionState.Path.GetUnresolvedProviderPathFromPSPath($Csv)
        if ([IO.Path]::GetExtension($destino) -ne '.csv' -or $destino.StartsWith('\\')) {
            throw 'Escolha um arquivo .csv novo em uma pasta privada local.'
        }
        $arquivo=[IO.File]::Open($destino,[IO.FileMode]::CreateNew,[IO.FileAccess]::Write,[IO.FileShare]::Read)
        $gravador=[IO.StreamWriter]::new($arquivo,[Text.Encoding]::ASCII)
        $gravador.AutoFlush=$true
        $gravador.WriteLine('recebido_em;amostra;bpm;passos;calorias;horas_em_pe')
        Write-Host 'Gravando CSV privado. A numeracao recomeca a cada conexao.'
    }
    Write-Host 'V1.8. Escuta USB. Ctrl+C encerra a captura no PC. Use JOY na placa para parar a sessao.'
    $tempo=[Diagnostics.Stopwatch]::StartNew()
    while ($Segundos -eq 0 -or $tempo.Elapsed.TotalSeconds -lt $Segundos) {
        $parte=$serial.ReadExisting()
        if ($parte) {
            $linhas=($pendente+$parte) -split ([char]10)
            $pendente=$linhas[-1]
            for ($i=0;$i -lt $linhas.Length-1;$i++) {
                $linha=$linhas[$i].TrimEnd([char]13)
                if ($linha -cmatch $padrao) {
                    $numero=[long]$Matches[1]
                    if ($numero -eq 1 -and $ultima -gt 1) { $ultima=0L }
                    if ($numero -le $ultima) { continue }
                    $ultima=$numero
                    $total++
                    if ($gravador) {
                        $campos=@([DateTimeOffset]::Now.ToString('o'),$numero,$Matches[2],$Matches[3],$Matches[4],$Matches[5])
                        $gravador.WriteLine((($campos -replace '^ND$','') -join ';'))
                    }
                    Write-Host $linha
                    continue
                }
                if ($linha -cmatch '^\[BLE\] CONECTANDO$|^\[HCI\] DISCONNECT |^\[SAUDE\] COMANDO 8/45 ENVIADO') { $ultima=0L }
                if ($linha -cmatch '^\[V18\] CONFIG (VAZIO|GRAVADO|INVALIDO)$') {
                    throw 'A placa esta em modo de configuracao. Use provisionar.ps1 ou reinicie sem segurar A.'
                }
                # O canal de cadastro e as listas de dispositivos nao sao exibidos.
                if ($linha -cmatch '^\[(MONITOR|LINK|SM|HCI|BLE|ERRO|BATERIA|SAUDE|AUTO)\] ' -and
                    $linha -cnotmatch 'ID=|MAC=|CHAVE|^.*[0-9A-Fa-f]{12,}') {
                    Write-Host $linha
                }
            }
            if ($pendente.Length -gt 4096) { throw 'Linha USB longa demais. Confira a porta e o firmware.' }
        }
        Start-Sleep -Milliseconds 40
    }
} finally {
    $serial.Dispose()
    if ($gravador) { $gravador.Dispose() }
    elseif ($arquivo) { $arquivo.Dispose() }
}
Write-Host "[PC] Captura encerrada. Amostras recebidas = $total"
