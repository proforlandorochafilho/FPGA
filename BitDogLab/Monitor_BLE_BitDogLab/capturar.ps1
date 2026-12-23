#requires -Version 5.1
# Monitor serial passivo; nao acessa arquivo de chave.
param([string]$Porta='COM12',[ValidateRange(15,180)][int]$Segundos=75)
$ErrorActionPreference='Stop'
$serial=[System.IO.Ports.SerialPort]::new($Porta,115200)
$serial.DtrEnable=$true
$serial.RtsEnable=$true
$pendente=''
try {
    $serial.Open()
    Write-Host 'V17. Captura passiva. No inventario, use A para selecionar, B para conectar e JOY para sair. Apos o inventario, pressione B para receber BPM somente se o OLED indicar B LER BPM.'
    $tempo=[Diagnostics.Stopwatch]::StartNew()
    while ($tempo.Elapsed.TotalSeconds -lt $Segundos) {
        $pendente += $serial.ReadExisting()
        $linhas = $pendente -split ([char]10)
        $pendente = $linhas[-1]
        for ($i=0;$i -lt $linhas.Length-1;$i++) {
            $linha=$linhas[$i].TrimEnd([char]13)
            if ($linha -match '^\[(AUTH|XIAOMI|BLE|HCI|LINK|SM|ERRO|BATERIA|HRS|(?:SERV|CHAR) S[0-9]+|V17(?: SMP| DIAG)?|ALVO|MONITOR|SAUDE|L2|CTRL|ESTADO)\]|^=== GATT|^=== FIM GATT') {
                Write-Host $linha
            }
        }
        if ($pendente.Length -gt 4096) { throw 'Linha serial invalida. Confira a porta e o firmware.' }
        Start-Sleep -Milliseconds 50
    }
} finally {
    $serial.Dispose()
}
