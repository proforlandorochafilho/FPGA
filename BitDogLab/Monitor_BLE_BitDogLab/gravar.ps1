#requires -Version 5.1
[CmdletBinding()]
param(
    [ValidateSet('Monitor','Inventario')][string]$Modo='Monitor',
    [switch]$Pronto,
    [string]$Picotool
)
$ErrorActionPreference = 'Stop'
$alvo = 'BitDogLab_GATT_V18'
$pastaBuild = 'build_autonomo'
$inventario = 'OFF'
if ($Modo -eq 'Inventario') {
    $alvo = 'BitDogLab_Inventario_V18'
    $pastaBuild = 'build_inventario'
    $inventario = 'ON'
}
$nome = "$alvo.uf2"
if ($Pronto) {
    $pasta = Join-Path $PSScriptRoot 'firmware'
    $uf2 = Join-Path $pasta $nome
    $somas = Join-Path $pasta 'SHA256SUMS.txt'
    if (-not (Test-Path -LiteralPath $somas -PathType Leaf) -or
        -not (Test-Path -LiteralPath $uf2 -PathType Leaf)) {
        throw 'Pacote incompleto. Extraia a pasta firmware com o UF2 e o arquivo SHA256SUMS.txt.'
    }
    $padrao = '^([0-9a-fA-F]{64})  ' + [regex]::Escape($nome) + '$'
    $linhas = @(Get-Content -LiteralPath $somas | Where-Object { $_ -cmatch $padrao })
    if ($linhas.Count -ne 1) { throw "Falta uma linha SHA256 unica e valida para $nome." }
    $esperado = $linhas[0].Substring(0,64)
    if ((Get-FileHash -LiteralPath $uf2 -Algorithm SHA256).Hash -ne $esperado) {
        throw 'SHA256 divergente. Confira a origem e extraia o pacote V1.8 novamente.'
    }
} else {
    $pasta = Join-Path $PSScriptRoot $pastaBuild
    $uf2 = Join-Path $pasta $nome
    $cache = Join-Path $pasta 'CMakeCache.txt'
    $selo = Join-Path $pasta 'compilacao_v18.ok'
    foreach ($item in @($uf2,$cache,$selo)) {
        if (-not (Test-Path -LiteralPath $item -PathType Leaf)) {
            throw 'Execute .\compilar.ps1 ou use .\gravar.ps1 -Pronto para o firmware do pacote.'
        }
    }
    $hashUf2 = (Get-FileHash -LiteralPath $uf2 -Algorithm SHA256).Hash
    $hashCache = (Get-FileHash -LiteralPath $cache -Algorithm SHA256).Hash
    if ([IO.File]::ReadAllText($selo) -ne "$alvo|$hashUf2|$hashCache") {
        throw 'Compilacao incompleta ou alterada. Execute .\compilar.ps1 novamente.'
    }
}

# Limite exclusivo da aplicacao. Os tres setores finais ficam reservados
# para o cadastro local e o vinculo BLE. O Pico W deste projeto usa 2 MiB.
$blocos = [IO.File]::ReadAllBytes($uf2)
if ($blocos.Length -eq 0 -or ($blocos.Length % 512) -ne 0) {
    throw 'Tamanho UF2 invalido.'
}
$magia = [Convert]::ToUInt32('9E5D5157',16)
$rp2040 = [Convert]::ToUInt32('E48BFF56',16)
for ($i=0; $i -lt $blocos.Length; $i+=512) {
    $inicio = [BitConverter]::ToUInt32($blocos,$i+12)
    $tamanho = [BitConverter]::ToUInt32($blocos,$i+16)
    if ([BitConverter]::ToUInt32($blocos,$i) -ne 0x0A324655 -or
        [BitConverter]::ToUInt32($blocos,$i+4) -ne $magia -or
        [BitConverter]::ToUInt32($blocos,$i+28) -ne $rp2040 -or
        [BitConverter]::ToUInt32($blocos,$i+24) -ne ($blocos.Length / 512) -or
        [BitConverter]::ToUInt32($blocos,$i+508) -ne 0x0AB16F30 -or
        $tamanho -ne 256 -or $inicio -lt 0x10000000 -or ($inicio % 256) -ne 0 -or
        ($inicio + $tamanho) -gt 0x101FD000) {
        throw 'Bloco UF2 inesperado ou fora da area de firmware do Pico W.'
    }
}
if (-not $Picotool) {
    $perfil = if ($env:USERPROFILE) { $env:USERPROFILE } else { $HOME }
    $Picotool = Join-Path $perfil '.pico-sdk\picotool\2.3.1\picotool\picotool.exe'
    if (-not (Test-Path -LiteralPath $Picotool -PathType Leaf)) {
        $cmd = Get-Command picotool -CommandType Application -ErrorAction SilentlyContinue | Select-Object -First 1
        if ($cmd) { $Picotool = $cmd.Source }
    }
}
if (-not (Test-Path -LiteralPath $Picotool -PathType Leaf)) {
    throw 'Informe -Picotool com o caminho completo do executavel picotool.exe.'
}
$Picotool = (Resolve-Path -LiteralPath $Picotool).ProviderPath
Write-Host "Use somente a BitDogLab desejada em BOOTSEL. Gravando $uf2"
& $Picotool load $uf2 -v
if ($LASTEXITCODE -ne 0) {
    throw 'Falha na gravacao ou verificacao. Confira BOOTSEL, o cabo USB e a placa.'
}
& $Picotool reboot
if ($LASTEXITCODE -ne 0) {
    throw 'Gravacao verificada. O reboot falhou. Reconecte por USB sem pressionar BOOTSEL.'
}
Write-Host 'V1.8 gravada e verificada. Confira o OLED.'
