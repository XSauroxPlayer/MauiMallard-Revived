@echo off
rem Maui Mallard in Cold Shadow - Revived
rem Copies the game's files from your GOG installation into this folder; the GOG folder is only read.
rem Run it, or drag the GOG game folder onto it.
rem Copia i file del gioco dalla tua installazione GOG in questa cartella; la cartella GOG viene solo letta.
setlocal
set "HERE=%~dp0"
set "SRC=%~1"
if not defined SRC for /f "tokens=2,*" %%a in ('reg query "HKLM\SOFTWARE\WOW6432Node\GOG.com\Games\1956067111" /v path 2^>nul ^| find /i "path"') do set "SRC=%%b"
if not defined SRC if exist "C:\GOG Games\Maui Mallard in Cold Shadow\coldshdw.exe" set "SRC=C:\GOG Games\Maui Mallard in Cold Shadow"
if not defined SRC if exist "%ProgramFiles(x86)%\GOG Galaxy\Games\Maui Mallard in Cold Shadow\coldshdw.exe" set "SRC=%ProgramFiles(x86)%\GOG Galaxy\Games\Maui Mallard in Cold Shadow"

:check
if not defined SRC goto ask
set "SRC=%SRC:"=%"
if exist "%SRC%\coldshdw.exe" if exist "%SRC%\MAUI.SIF" goto copy
echo The game was not found in / Gioco non trovato in: %SRC%
set "SRC="
:ask
echo.
echo Folder of Maui Mallard in Cold Shadow installed from GOG (the one with coldshdw.exe).
echo Cartella di Maui Mallard in Cold Shadow installato da GOG (quella con coldshdw.exe).
set /p "SRC=> "
goto check

:copy
echo Copying from / Copia da: %SRC%
for %%f in ("%SRC%\coldshdw.exe") do if not "%%~zf"=="507824" echo Warning: this coldshdw.exe is not the GOG one the port knows / non e' quello GOG previsto dal port.
robocopy "%SRC%" "%HERE%." coldshdw.exe MAUI.SIF MSS32.DLL /NFL /NDL /NJH /NJS /NP >nul
if errorlevel 8 goto fail
for %%d in (CMPR DIGSNDS MUSIC) do (
    robocopy "%SRC%\%%d" "%HERE%%%d" /E /NFL /NDL /NJH /NJS /NP >nul
    if errorlevel 8 goto fail
)
echo.
echo Done: start coldshdw.exe in this folder. / Fatto: avvia coldshdw.exe in questa cartella.
pause
exit /b 0

:fail
echo.
echo Copy failed / Copia non riuscita.
pause
exit /b 1
