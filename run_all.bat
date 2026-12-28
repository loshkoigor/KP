@echo off
chcp 65001 >nul
cd /d "%~dp0"
gcc -std=c99 -Wall -Wextra -o archive.exe src\main.c src\event.c
if errorlevel 1 (pause & exit /b 1)
for %%T in (1 2 3 4 5 6 7 8) do (
  echo.
  echo ########## Пример %%T ##########
  pushd tests\%%T
  if exist archive.txt del archive.txt
  ..\..\archive.exe
  echo --- archive.txt ---
  type archive.txt
  popd
  pause
)
