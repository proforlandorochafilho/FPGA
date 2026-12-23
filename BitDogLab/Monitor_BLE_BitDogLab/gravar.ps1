#requires -Version 5.1
param(
    [ValidateSet('Inventario','Monitor','Controle','Saude','Enlace','Vinculo','VinculoSaude')][string]$Modo='Inventario',
    [string]$Picotool=(Join-Path $env:USERPROFILE '.pico-sdk\picotool\2.3.1\picotool\picotool.exe')
)
$ErrorActionPreference = 'Stop'
$pasta = 'build'
if ($Modo -ne 'Controle') { $pasta = 'build_' + $Modo.ToLowerInvariant() }
$Build = Join-Path $PSScriptRoot $pasta
$cachePath = Join-Path $Build 'CMakeCache.txt'
$uf2 = Join-Path $Build 'BitDogLab_GATT_V17.uf2'
$selo = Join-Path $Build 'compilacao_v17.ok'
foreach ($item in @($cachePath,$uf2,$selo)) {
    if (-not (Test-Path -LiteralPath $item -PathType Leaf)) {
        throw "Build V17 incompleto. Execute .\compilar.ps1 -Modo $Modo e confira o resultado."
    }
}
$hashUf2 = (Get-FileHash -LiteralPath $uf2 -Algorithm SHA256).Hash
$hashCache = (Get-FileHash -LiteralPath $cachePath -Algorithm SHA256).Hash
if ([IO.File]::ReadAllText($selo) -ne "$Modo|$hashUf2|$hashCache") {
    throw "Compilacao incompleta ou arquivos alterados. Execute .\compilar.ps1 -Modo $Modo novamente."
}
$cache = Get-Content -LiteralPath $cachePath
if ($cache -notcontains 'CMAKE_PROJECT_NAME:STATIC=BitDogLab_GATT_V17' -or
    $cache -notcontains 'PICO_BOARD:STRING=pico_w' -or
    $cache -notcontains 'BLE_FREERTOS:BOOL=ON') {
    throw 'Cache V17 inconsistente. Confira a pasta e recompile com o modo desejado.'
}
if ($Modo -eq 'Inventario') {
    if ($cache -notcontains 'BLE_INVENTARIO:BOOL=ON' -or
        $cache -notcontains 'BLE_TARGET_MAC:STRING=' -or
        $cache -notcontains 'BLE_MONITOR:BOOL=OFF' -or
        $cache -notcontains 'BLE_PAIR_TEST:BOOL=OFF' -or
        $cache -notcontains 'BLE_BOND_TEST:BOOL=OFF' -or
        $cache -notcontains 'BLE_STATE_PROBE:BOOL=OFF' -or
        $cache -notcontains 'BLE_LINK_ONLY:BOOL=OFF') {
        throw 'Cache do inventario inconsistente. Recompile com -Modo Inventario.'
    }
} elseif ($cache -notcontains 'BLE_INVENTARIO:BOOL=OFF' -or
    -not ($cache -match '^BLE_TARGET_MAC:STRING=([0-9A-Fa-f]{2}:){5}[0-9A-Fa-f]{2}$') -or
    ($Modo -eq 'Monitor' -and ($cache -notcontains 'BLE_MONITOR:BOOL=ON' -or
        $cache -notcontains 'BLE_PAIR_TEST:BOOL=ON' -or $cache -notcontains 'BLE_BOND_TEST:BOOL=ON' -or
        $cache -notcontains 'BLE_STATE_PROBE:BOOL=OFF' -or $cache -notcontains 'BLE_LINK_ONLY:BOOL=OFF'))) {
    throw 'Cache V17 inconsistente. Confira a pasta e recompile com o modo desejado.'
}
if (-not (Test-Path -LiteralPath $Picotool -PathType Leaf)) {
    throw 'picotool.exe nao encontrado. Informe o caminho com -Picotool.'
}
Write-Host "Modo $Modo. Use somente a BitDogLab desejada em BOOTSEL. Gravando $uf2"
& $Picotool load $uf2 -v
if ($LASTEXITCODE -ne 0) {
    throw 'Falha na gravacao ou verificacao. Confira BOOTSEL, o cabo USB e a placa conectada.'
}
& $Picotool reboot
if ($LASTEXITCODE -ne 0) {
    throw 'Gravacao verificada. O reboot falhou. Reconecte por USB sem pressionar BOOTSEL.'
}
Write-Host "V17 gravado e verificado. Modo=$Modo."
