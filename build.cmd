@echo off
setlocal EnableExtensions DisableDelayedExpansion
set "out=%CD%"
if not "%~1"=="" set "out=%~f1"
if not exist "%out%\" mkdir "%out%" || exit /b 1
pushd "%~dp0" || exit /b 1
where g++.exe >nul 2>&1 || goto missing
where windres.exe >nul 2>&1 || goto missing
set "work=%out%\.QuickNote-build-%RANDOM%-%RANDOM%"
mkdir "%work%" || goto fail
windres.exe native\app.rc -O coff -o "%work%\icon.o" || goto cleanup
g++.exe -std=c++17 -municode -mwindows -DUNICODE -D_UNICODE -Wall -Wextra -Os -static -s native\main.cpp "%work%\icon.o" -lgdi32 -lshell32 -lcomdlg32 -lcomctl32 -lgdiplus -lole32 -luuid -ladvapi32 -o "%work%\QuickNote.exe" || goto cleanup
move /y "%work%\QuickNote.exe" "%out%\QuickNote.exe" >nul || goto locked
del "%work%\icon.o"
rmdir "%work%"
echo Built "%out%\QuickNote.exe"
popd
exit /b 0
:missing
echo Missing g++ or windres. Add the MinGW-w64 bin directory to PATH. 1>&2
goto fail
:locked
echo Close QuickNote from the tray or choose another folder with build.cmd output. 1>&2
:cleanup
if exist "%work%\icon.o" del "%work%\icon.o"
if exist "%work%\QuickNote.exe" del "%work%\QuickNote.exe"
rmdir "%work%"
:fail
popd
exit /b 1
