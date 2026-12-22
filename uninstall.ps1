# VoiceIME v2 卸载：注销 TSF 文本服务、移除输入法列表条目、删除程序文件
param([switch]$Elevated, [switch]$KeepUserData)
$ErrorActionPreference = 'Continue'
$isAdmin = ([Security.Principal.WindowsPrincipal][Security.Principal.WindowsIdentity]::GetCurrent()).IsInRole([Security.Principal.WindowsBuiltInRole]::Administrator)
if (-not $isAdmin) {
    Write-Host '需要管理员权限，正在请求提升（在弹出的窗口点“是”）...'
    $argList = @('-NoProfile','-ExecutionPolicy','Bypass','-File',"`"$PSCommandPath`"",'-Elevated')
    if ($KeepUserData) { $argList += '-KeepUserData' }
    $p = Start-Process -FilePath 'powershell.exe' -Verb RunAs -PassThru -ArgumentList $argList
    $p.WaitForExit()
    exit $p.ExitCode
}

$Tip = '0804:{7C3E9A21-5B41-4F0D-9E62-1A2B3C4D5E6F}{7C3E9A22-5B41-4F0D-9E62-1A2B3C4D5E70}'
$dst = Join-Path $env:LOCALAPPDATA 'Programs\VoiceIME'
Write-Host '===== VoiceIME v2 卸载 ====='
Get-Process VoiceIME -ErrorAction SilentlyContinue | Stop-Process -Force
$setup = Join-Path $dst 'VoiceIME-IME-Setup.exe'
if (Test-Path $setup) {
    & $setup unregister
} else {
    Remove-Item 'Registry::HKEY_CLASSES_ROOT\CLSID\{7C3E9A21-5B41-4F0D-9E62-1A2B3C4D5E6F}' -Recurse -Force -ErrorAction SilentlyContinue
    Write-Host '已清理 CLSID 注册表项'
}

try {
    $langs = Get-WinUserLanguageList
    $changed = $false
    foreach ($l in $langs) { if ($l.InputMethodTips -contains $Tip) { $l.InputMethodTips.Remove($Tip); $changed = $true } }
    if ($changed) { Set-WinUserLanguageList $langs -Force; Write-Host '已从输入法列表移除 VoiceIME' }
} catch { Write-Host '警告：未能修改输入法列表（可手动在 设置→语言 中移除）' }

Remove-Item $dst -Recurse -Force -ErrorAction SilentlyContinue
if (-not $KeepUserData) {
    Remove-Item (Join-Path $env:APPDATA 'VoiceIME') -Recurse -Force -ErrorAction SilentlyContinue
    Write-Host '已删除用户词库 %APPDATA%\VoiceIME'
} else {
    Write-Host '已保留用户词库 %APPDATA%\VoiceIME（如需删除请手动移除该目录）'
}
Write-Host '卸载完成。'
