#requires -Version 5.1
param(
    [string]$Kernel = $env:FREERTOS_KERNEL_PATH,
    [string]$Mac,
    [ValidateRange(1,30000)][int]$LinkMs = 5000,
    [ValidateSet('Inventario','Monitor','Controle','Saude','Enlace','Vinculo','VinculoSaude')][string]$Modo='Inventario',
    [ValidateSet('A','B')][string]$Perfil='A'
)
$ErrorActionPreference = 'Stop'
if (-not $Kernel) {
    $Kernel = Join-Path $PSScriptRoot 'lib\FreeRTOS-Kernel'
}
if (-not (Test-Path -LiteralPath (Join-Path $Kernel 'portable\ThirdParty\GCC\RP2040\FreeRTOS_Kernel_import.cmake') -PathType Leaf)) {
    throw 'Informe -Kernel com o caminho da pasta FreeRTOS-Kernel para RP2040.'
}
$Kernel = (Resolve-Path -LiteralPath $Kernel).ProviderPath

$inventario = 'OFF'
if ($Modo -eq 'Inventario') {
    if (-not [string]::IsNullOrWhiteSpace($Mac)) { throw 'Em Inventario omita -Mac. Selecione o dispositivo na placa.' }
    $inventario = 'ON'
    $Mac = ''
} else {
    # Endereco local apenas. O material privado de autenticacao nunca faz parte do build.
    $formato = '^([0-9A-Fa-f]{2}:){5}[0-9A-Fa-f]{2}$'
    if ([string]::IsNullOrWhiteSpace($Mac)) {
        $Mac = Read-Host 'MAC do dispositivo (AA:BB:CC:DD:EE:FF)'
    }
    if ([string]::IsNullOrWhiteSpace($Mac) -or $Mac.Trim() -notmatch $formato) {
        throw 'Endereco invalido. Use -Mac no formato AA:BB:CC:DD:EE:FF.'
    }
    $Mac = $Mac.Trim().ToUpperInvariant()
}
$probe = 'ON'
$somenteEnlace = 'OFF'
$bond = 'OFF'
$monitor = 'OFF'
$alternativo = 'OFF'
$pasta = 'build'
if ($Modo -ne 'Controle') { $pasta = 'build_' + $Modo.ToLowerInvariant() }
if ($Modo -in @('Inventario','Monitor','Saude','VinculoSaude')) { $probe='OFF' }
if ($Modo -in @('Monitor','Vinculo','VinculoSaude')) { $bond='ON' }
if ($Modo -eq 'Monitor') { $monitor='ON' }
if ($Modo -eq 'Enlace') { $somenteEnlace='ON' }
if ($Perfil -eq 'B') {
    if ($Modo -eq 'Enlace') { throw 'Em Enlace os dois perfis sao comparados. Omita -Perfil.' }
    $alternativo='ON'
}

$Build = Join-Path $PSScriptRoot $pasta
$cachePath = Join-Path $Build 'CMakeCache.txt'
$uf2 = Join-Path $Build 'BitDogLab_GATT_V17.uf2'
$selo = Join-Path $Build 'compilacao_v17.ok'
[void][IO.Directory]::CreateDirectory($Build)
# Uma configuracao interrompida nao deve permitir a gravacao de um UF2 antigo.
[IO.File]::WriteAllText($selo, 'PENDENTE')
$opcoes = @(
    '-S', $PSScriptRoot, '-B', $Build, '-G', 'Ninja',
    '-DPICO_BOARD:STRING=pico_w', '-DCMAKE_BUILD_TYPE:STRING=Release', '-DBLE_FREERTOS:BOOL=ON',
    "-DBLE_INVENTARIO:BOOL=$inventario", "-DBLE_MONITOR:BOOL=$monitor", "-DBLE_PAIR_TEST:BOOL=$bond", "-DBLE_BOND_TEST:BOOL=$bond",
    "-DBLE_LINK_ONLY:BOOL=$somenteEnlace", "-DBLE_INTERVAL_B:BOOL=$alternativo", "-DBLE_STATE_PROBE:BOOL=$probe",
    "-DFREERTOS_KERNEL_PATH:PATH=$Kernel", "-DBLE_TARGET_MAC:STRING=$Mac", "-DBLE_LINK_PROBE_MS:STRING=$LinkMs"
)
& cmake @opcoes
if ($LASTEXITCODE -ne 0) { throw 'Falha na configuracao do CMake. Nao grave a placa.' }
& cmake --build $Build --target BitDogLab_GATT_V17 --parallel 4
if ($LASTEXITCODE -ne 0) { throw 'Falha na compilacao. Nao grave a placa.' }
$cache = Get-Content -LiteralPath $cachePath
if ($cache -notcontains 'CMAKE_PROJECT_NAME:STATIC=BitDogLab_GATT_V17' -or
    $cache -notcontains 'BLE_FREERTOS:BOOL=ON' -or
    $cache -notcontains "BLE_INVENTARIO:BOOL=$inventario" -or
    $cache -notcontains "BLE_TARGET_MAC:STRING=$Mac" -or
    $cache -notcontains "BLE_MONITOR:BOOL=$monitor" -or
    $cache -notcontains "BLE_STATE_PROBE:BOOL=$probe" -or
    $cache -notcontains "BLE_LINK_ONLY:BOOL=$somenteEnlace" -or
    $cache -notcontains "BLE_LINK_PROBE_MS:STRING=$LinkMs" -or
    $cache -notcontains "BLE_INTERVAL_B:BOOL=$alternativo" -or
    $cache -notcontains "BLE_BOND_TEST:BOOL=$bond" -or
    $cache -notcontains "BLE_PAIR_TEST:BOOL=$bond") {
    throw 'Configuracao V17 inesperada. Confira o cache CMake antes de gravar.'
}
if (-not (Test-Path -LiteralPath $uf2 -PathType Leaf) -or (Get-Item -LiteralPath $uf2).Length -eq 0) {
    throw 'UF2 V17 nao encontrado ou vazio. Nao grave uma versao anterior.'
}
$hashUf2 = (Get-FileHash -LiteralPath $uf2 -Algorithm SHA256).Hash
$hashCache = (Get-FileHash -LiteralPath $cachePath -Algorithm SHA256).Hash
[IO.File]::WriteAllText($selo, "$Modo|$hashUf2|$hashCache")
Write-Host "V17 verificado. Modo=$Modo. Bonding=$bond. Monitor=$monitor."
Write-Host "Firmware em $uf2"
