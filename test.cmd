@echo off
setlocal
set "out=%~dp0artifacts\native"
call "%~dp0build.cmd" "%out%" || exit /b 1
"%out%\QuickNote.exe" --self-test
if errorlevel 1 (
    if exist "%out%\error.log" type "%out%\error.log"
    exit /b 1
)
echo Native QuickNote regression tests passed.
