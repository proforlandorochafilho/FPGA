#requires -Version 5.1
[CmdletBinding()]
param(
    [ValidateSet('Monitor','Inventario')][string]$Modo='Monitor',
    [string]$Kernel = $env:FREERTOS_KERNEL_PATH,
    [string]$Sdk = $env:PICO_SDK_PATH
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
$build = Join-Path $PSScriptRoot $pastaBuild
$cache = Join-Path $build 'CMakeCache.txt'
$uf2 = Join-Path $build "$alvo.uf2"
$selo = Join-Path $build 'compilacao_v18.ok'

# Uma tentativa de compilacao interrompida invalida o selo da anterior.
[void][IO.Directory]::CreateDirectory($build)
[IO.File]::WriteAllText($selo, 'PENDENTE')
if (-not $Kernel) {
    $Kernel = Join-Path $PSScriptRoot 'lib\FreeRTOS-Kernel'
}
if (-not $Sdk) {
    $perfil = if ($env:USERPROFILE) { $env:USERPROFILE } else { $HOME }
    $Sdk = Join-Path $perfil '.pico-sdk\sdk\2.1.1'
}
if (-not (Test-Path -LiteralPath (Join-Path $Kernel 'portable\ThirdParty\GCC\RP2040\FreeRTOS_Kernel_import.cmake') -PathType Leaf)) {
    throw 'Informe -Kernel com o caminho da pasta FreeRTOS-Kernel para RP2040.'
}
if (-not (Test-Path -LiteralPath (Join-Path $Sdk 'external\pico_sdk_import.cmake') -PathType Leaf)) {
    throw 'Informe -Sdk com o caminho do Pico SDK 2.1.1 completo.'
}
$Kernel = (Resolve-Path -LiteralPath $Kernel).ProviderPath
$Sdk = (Resolve-Path -LiteralPath $Sdk).ProviderPath
$opcoes = @(
    '-S', $PSScriptRoot, '-B', $build, '-G', 'Ninja',
    '-DPICO_BOARD:STRING=pico_w', '-DCMAKE_BUILD_TYPE:STRING=Release',
    "-DBLE_INVENTARIO:BOOL=$inventario", "-DPICO_SDK_PATH:PATH=$Sdk", "-DFREERTOS_KERNEL_PATH:PATH=$Kernel"
)
& cmake @opcoes
if ($LASTEXITCODE -ne 0) { throw 'Falha ao configurar o CMake. Confira as mensagens acima.' }
& cmake --build $build --target $alvo --parallel 4
if ($LASTEXITCODE -ne 0) { throw 'Falha na compilacao. Nao grave a placa.' }
$config = Get-Content -LiteralPath $cache
if ($config -notcontains "CMAKE_PROJECT_NAME:STATIC=BitDogLab_GATT_V18" -or
    $config -notcontains "BLE_INVENTARIO:BOOL=$inventario" -or
    $config -notcontains 'PICO_BOARD:STRING=pico_w' -or
    $config -notcontains 'CMAKE_BUILD_TYPE:STRING=Release') {
    throw 'Cache CMake inesperado. Confira o projeto V1.8 e a pasta de compilacao.'
}
if (-not (Test-Path -LiteralPath $uf2 -PathType Leaf) -or (Get-Item -LiteralPath $uf2).Length -eq 0) {
    throw 'UF2 V1.8 ausente ou vazio. Confira a instalacao do picotool.'
}
$hashUf2 = (Get-FileHash -LiteralPath $uf2 -Algorithm SHA256).Hash
$hashCache = (Get-FileHash -LiteralPath $cache -Algorithm SHA256).Hash
[IO.File]::WriteAllText($selo, "$alvo|$hashUf2|$hashCache")
Write-Host "V1.8 compilada. Firmware em $uf2"
Write-Host "Para usar este arquivo, execute .\gravar.ps1 -Modo $Modo sem -Pronto."
