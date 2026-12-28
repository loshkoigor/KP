@echo off
setlocal EnableExtensions DisableDelayedExpansion
chcp 65001 >nul
pushd "%~dp0" || exit /b 1

rem Visual Studio передаёт путь уже собранной программы.
if not "%~1"=="" (
    set "program=%~f1"
) else (
    gcc -std=c99 -Wall -Wextra -o archive.exe src\main.c src\event.c
    if errorlevel 1 goto failed
    set "program=%CD%\archive.exe"
)
if not exist "%program%" goto failed

rem Каждая демонстрация получает новую папку.
set /a batch=0 >nul
:next
set /a batch+=1 >nul
set "folder=results\run_%batch%"
if exist "%folder%" goto next
mkdir "%folder%" || goto failed

set /a passed=0 >nul
for %%N in (1 2 3 4 5 6 7 8) do (
    call :example %%N
    if errorlevel 1 goto failed
)
echo.
echo ============================================================
echo Совпало с эталоном %passed% из 8
echo Папка с результатами "%folder%"
echo ============================================================
set "rc=0"
if not "%passed%"=="8" set "rc=1"
goto finish

:example
echo.
echo ==================== Пример %1 из 8 ====================
mkdir "%folder%\%1" || exit /b 1
copy /b "tests\%1\input.txt" "%folder%\%1\input.txt" >nul || exit /b 1
pushd "%folder%\%1" || exit /b 1
echo Входные данные
type input.txt
echo.
"%program%" >report.txt 2>errors.txt
set "exitcode=%errorlevel%"
if not "%exitcode%"=="0" goto run_error
if not exist archive.txt goto run_error
(
    type report.txt
    echo --- errors.txt ---
    type errors.txt
    echo --- archive.txt ---
    type archive.txt
) >actual.txt
type actual.txt
popd
fc.exe /b "tests\%1\expected.txt" "%folder%\%1\actual.txt" >nul
if errorlevel 1 (
    echo [ОШИБКА] Пример %1. Сравните actual.txt с tests\%1\expected.txt
) else (
    echo [OK] Пример %1
    set /a passed+=1 >nul
)
exit /b 0

:run_error
type errors.txt
popd
echo Не удалось завершить пример %1. Код возврата %exitcode%.
exit /b 1

:failed
echo Показ прерван. Проверьте сборку, запуск программы и наличие файлов.
set "rc=1"

:finish
popd
if /i not "%~2"=="--no-pause" pause
exit /b %rc%
