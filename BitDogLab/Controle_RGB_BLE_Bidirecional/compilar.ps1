param(
    [string]$Kernel = $env:FREERTOS_KERNEL_PATH,
    [ValidatePattern('^0[xX][0-9a-fA-F]{1,8}$')][string]$Par = '0x42444C31'
)
$ErrorActionPreference = 'Stop'
if (-not $Kernel) {
    $Kernel = Join-Path $PSScriptRoot "lib\FreeRTOS-Kernel"
}
if (-not (Test-Path -LiteralPath (Join-Path $Kernel 'portable\ThirdParty\GCC\RP2040\FreeRTOS_Kernel_import.cmake'))) {
    throw 'Informe -Kernel apontando para a pasta FreeRTOS-Kernel com a porta RP2040.'
}
$Kernel=(Resolve-Path -LiteralPath $Kernel).Path
$Build=Join-Path $PSScriptRoot 'build'
& cmake -S $PSScriptRoot -B $Build -G Ninja -DPICO_BOARD=pico_w -DCMAKE_BUILD_TYPE=Release "-DFREERTOS_KERNEL_PATH=$Kernel" "-DRGB_PAIR_ID=$Par"
if ($LASTEXITCODE -ne 0) { throw 'Falha na configuracao do CMake.' }
& cmake --build $Build --parallel 4
if ($LASTEXITCODE -ne 0) { throw 'Falha na compilacao.' }
Get-ChildItem -LiteralPath $Build -Filter 'BitDogLab_RGB_BLE_P*.uf2'
