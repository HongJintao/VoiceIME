@echo off
setlocal
set "EXE=%LOCALAPPDATA%\Programs\VoiceIME\VoiceIME-Settings.exe"
if not exist "%EXE%" set "EXE=%~dp0VoiceIME-Settings.exe"
start "" "%EXE%"
endlocal
