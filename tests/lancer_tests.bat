@echo off
rem Lance tous les tests console du projet (Windows). A completer a chaque nouveau test.
rem En attendant la cible Jenga des tests, compile avec clang++ du kit (msys64/ucrt64).
setlocal enabledelayedexpansion
cd /d "%~dp0\.."
if not exist Build\tests mkdir Build\tests
set ECHEC=0
for %%F in (tests\test_*.cpp) do (
  clang++ -std=c++17 -O2 -Wall -Wextra -o Build\tests\%%~nF.exe %%F 2> Build\tests\%%~nF.log
  if errorlevel 1 (
    echo ECHEC  %%~nF ^(compilation, voir Build\tests\%%~nF.log^)
    set ECHEC=1
  ) else (
    Build\tests\%%~nF.exe
    if !errorlevel! equ 0 (echo OK     %%~nF) else (echo ECHEC  %%~nF ^(controle !errorlevel!^) & set ECHEC=1)
  )
)
exit /b %ECHEC%
