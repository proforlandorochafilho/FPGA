@echo off
setlocal
if "%~1"=="" goto padrao
if not exist "%~dp0build\%~1.bit" (
  echo ERRO: bitstream nao encontrado. Execute Compilar.bat primeiro.
  exit /b 1
)
cd /d "%~dp0build" || exit /b 1
openFPGALoader -b colorlight-i9 --unprotect-flash -f --verify %~1.bit
exit /b %errorlevel%
:padrao
call "%~f0" sinais_digitais
exit /b %errorlevel%
