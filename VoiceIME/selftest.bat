@echo off
chcp 65001 >nul
cd /d "%~dp0"
if exist selftest_result.txt del /q selftest_result.txt
start /wait "" "%~dp0VoiceIME.exe" --selftest "%~dp0selftest\0.wav"
if exist selftest_result.txt (type selftest_result.txt) else (echo selftest_result.txt not found)
echo.
pause
