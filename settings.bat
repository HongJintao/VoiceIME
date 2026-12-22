@echo off
setlocal
set "EXE=%LOCALAPPDATA%\Programs\XuyuanIME\XuyuanIME-Settings.exe"
if not exist "%EXE%" set "EXE=%~dp0XuyuanIME-Settings.exe"
start "" "%EXE%"
endlocal
