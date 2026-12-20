@echo off
setlocal
cd /d "%~dp0.." || exit /b 1
if not exist build mkdir build
iverilog -g2012 -Wall -s tb_top -o build\tb_top.vvp src\duty_wave.sv src\phase_wave.sv src\banco_frequencias.sv src\banco_fases.sv src\gerador_trigger.sv src\top.sv sim\tb_top.sv || exit /b 1
vvp build\tb_top.vvp || exit /b 1
exit /b 0
