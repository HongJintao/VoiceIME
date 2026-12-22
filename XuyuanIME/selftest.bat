@echo off
chcp 65001 >nul
cd /d "%~dp0"
if exist selftest_result.txt del /q selftest_result.txt
if exist "%~dp0selftest\0.wav" (
  start /wait "" "%~dp0XuyuanIME.exe" --selftest "%~dp0selftest\0.wav"
  if exist selftest_result.txt (type selftest_result.txt) else (echo selftest_result.txt not found)
) else (
  echo 未找到 selftest\0.wav，跳过语音自检；可用 XuyuanIME-IME-Selftest.exe 测引擎。
)
echo.
pause
