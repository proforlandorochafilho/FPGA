@echo off
setlocal
pushd "%~dp0.." || exit /b 1
where iverilog.exe >nul 2>&1
if errorlevel 1 if exist "C:\oss-cad-suite\bin\iverilog.exe" set "PATH=C:\oss-cad-suite\bin;%PATH%"
where iverilog.exe >nul 2>&1 || goto ausente
where vvp.exe >nul 2>&1 || goto ausente
if not exist build mkdir build
if not exist build goto falha
echo Testando as dez fases no clock de 50 MHz e conferindo os canais de referencia.
iverilog.exe -g2012 -Wall -DGRAVAR_VCD -s tb_fases -o build\fases.vvp src\canais_e_trigger.sv src\fases_100hz.sv src\top_fases.sv sim\tb_fases.sv || goto falha
vvp.exe build\fases.vvp || goto falha
if /i not "%~1"=="completo" goto ok
echo Conferindo as 25 combinacoes dos dois botoes e as dez fases. Aguarde.
iverilog.exe -g2012 -Wall -DEXTENSO -s tb_regressao -o build\faixas.vvp src\canais_e_trigger.sv src\fases_100hz.sv src\top_fases.sv sim\tb_regressao.sv || goto falha
vvp.exe build\faixas.vvp || goto falha
:ok
echo Testes concluidos. Forma de onda gerada em build\fases.vcd.
popd
exit /b 0
:ausente
echo Instale o Icarus Verilog ou abra o terminal da OSS CAD Suite.
:falha
echo A verificacao nao foi concluida.
popd
exit /b 1
