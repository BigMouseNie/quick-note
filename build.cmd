@echo off
setlocal
pushd "%~dp0" || exit /b 1
set "out=artifacts\native"
if not exist "%out%\" mkdir "%out%" || goto fail
windres native\app.rc -O coff -o "%out%\icon.o" || goto fail
g++ -std=c++17 -municode -mwindows -DUNICODE -D_UNICODE -Wall -Wextra -Os -static -s native\main.cpp "%out%\icon.o" -lgdi32 -lshell32 -lcomdlg32 -lcomctl32 -lgdiplus -lole32 -luuid -ladvapi32 -o "%out%\QuickNote.exe" || goto fail
echo Built "%CD%\%out%\QuickNote.exe"
popd
exit /b 0
:fail
popd
exit /b 1
