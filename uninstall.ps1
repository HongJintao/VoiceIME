# VoiceIME 一键卸载：停止程序、删除开机自启、快捷方式和程序目录。
# Nova 星语输入法请在“设置 -> 应用”里单独卸载（用户词库在 %APPDATA%\Nova，不会自动删除）。
$ErrorActionPreference = 'SilentlyContinue'

Get-Process VoiceIME -ErrorAction SilentlyContinue | Stop-Process -Force
Remove-ItemProperty -Path 'HKCU:\Software\Microsoft\Windows\CurrentVersion\Run' -Name 'VoiceIME' -ErrorAction SilentlyContinue

$startLnk = Join-Path ([Environment]::GetFolderPath('StartMenu')) 'VoiceIME 语音输入.lnk'
$deskLnk  = Join-Path ([Environment]::GetFolderPath('Desktop')) 'VoiceIME 语音输入.lnk'
Remove-Item $startLnk, $deskLnk -Force -ErrorAction SilentlyContinue

$dst = Join-Path $env:LOCALAPPDATA 'Programs\VoiceIME'
if (Test-Path $dst) {
    Remove-Item $dst -Recurse -Force
    Write-Host "已删除 $dst"
}
Write-Host 'VoiceIME 已卸载。'
Read-Host '按回车键退出'
