#requires -Version 5.1
param([string]$Porta='COM12',[ValidateRange(20,300)][int]$Segundos=150)
$ErrorActionPreference='Stop'
$serial=[System.IO.Ports.SerialPort]::new($Porta,115200)
$serial.DtrEnable=$true
$serial.RtsEnable=$true
$serial.ReadTimeout=500
$rx=''
$resultados=@()
$limite=(Get-Date).AddSeconds($Segundos)
try {
    $serial.Open()
    Write-Host 'V17 ENLACE. Espere MAC OK CON e pressione B. Apos FALHA use JOY e aguarde nova busca. Repita ate quatro resultados.'
    while ((Get-Date) -lt $limite -and $resultados.Count -lt 4) {
        $rx += $serial.ReadExisting()
        $linhas=$rx -split "`n"
        $rx=$linhas[-1]
        for ($i=0;$i -lt $linhas.Length-1;$i++) {
            $l=$linhas[$i].TrimEnd("`r")
            if ($l -match '^\[ALVO\] MODO=(\S+)' -and $Matches[1] -ne 'ENLACE') {
                throw 'Use o UF2 de build_enlace para esta captura.'
            }
            if ($l -match '^\[(LINK|HCI|ERRO|ALVO)\]' -and $l -notmatch 'REPETICAO') {Write-Host $l}
            if ($l -match '^\[LINK\] RESULTADO=') { $resultados += $l }
        }
        if ($rx.Length -gt 4096) { $rx='' }
        Start-Sleep -Milliseconds 50
    }
} finally {
    if ($serial.IsOpen) { $serial.Close() }
    $serial.Dispose()
}
Write-Host '=== RESUMO DE ENLACE ==='
$resultados
