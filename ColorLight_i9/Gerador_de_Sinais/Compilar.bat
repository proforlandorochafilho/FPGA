@echo off
setlocal
cd /d "%~dp0"
for %%T in (yosys nextpnr-ecp5 ecppack) do (
  where %%T >nul 2>&1 || (
    echo ERRO: %%T nao esta no PATH. Abra o ambiente OSS CAD Suite.
    exit /b 1
  )
)
if not exist build mkdir build
if exist build\sinais_digitais.bit del /q build\sinais_digitais.bit
yosys -p "read_verilog -sv src/duty_wave.sv src/phase_wave.sv src/banco_frequencias.sv src/banco_fases.sv src/gerador_trigger.sv src/top.sv; synth_ecp5 -top top -json build/sinais_digitais.json -abc9" >build\yosys.log 2>&1 || goto erro
nextpnr-ecp5 --json build/sinais_digitais.json --lpf src/colorlight-i9.lpf --textcfg build/sinais_digitais.config --package CABGA381 --45k --speed 6 >build\nextpnr.log 2>&1 || goto erro
ecppack --compress --input build/sinais_digitais.config --bit build/sinais_digitais.bit >build\ecppack.log 2>&1 || goto erro
if not exist build\sinais_digitais.bit goto erro
echo Bitstream gerado: build\sinais_digitais.bit
exit /b 0
:erro
echo ERRO de compilacao. Consulte os logs em build.
exit /b 1
