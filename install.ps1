# VoiceIME 一键安装（Windows 10/11 x64）
# 做三件事：1) 安装 Nova 星语输入法（Rime + 本地 GPT-2 选词，若尚未安装）
#           2) 复制 VoiceIME 语音条到 %LOCALAPPDATA%\Programs\VoiceIME，建快捷方式、开机自启
#           3) 启动 VoiceIME 语音条
param([switch]$Elevated, [switch]$NoNova, [switch]$NoStart)

$ErrorActionPreference = 'Stop'
$root = Split-Path -Parent $MyInvocation.MyCommand.Path

# 需要管理员权限（安装输入法 / 写注册表）；没有就请求 UAC 提权后重跑
$isAdmin = ([Security.Principal.WindowsPrincipal][Security.Principal.WindowsIdentity]::GetCurrent()).IsInRole([Security.Principal.WindowsBuiltInRole]::Administrator)
if (-not $isAdmin) {
    Write-Host '需要管理员权限，正在请求提升（请在弹出的窗口点“是”）...'
    $argList = @('-NoProfile', '-ExecutionPolicy', 'Bypass', '-File', "`"$PSCommandPath`"", '-Elevated')
    if ($NoNova)  { $argList += '-NoNova' }
    if ($NoStart) { $argList += '-NoStart' }
    $p = Start-Process -FilePath 'powershell.exe' -Verb RunAs -PassThru -ArgumentList $argList
    $p.WaitForExit()
    exit $p.ExitCode
}

Write-Host '===== VoiceIME 安装 ====='

# ---------- 1) Nova 星语输入法（拼音 + 本地小模型选词） ----------
if (-not $NoNova) {
    $novaSetup = Join-Path $root 'Nova-1.0.6.2-installer.exe'
    $novaUserDir = Join-Path $env:APPDATA 'Nova'
    if (Test-Path $novaUserDir) {
        Write-Host '[1/4] 检测到已安装 Nova 星语（%APPDATA%\Nova），跳过。'
    } elseif (Test-Path $novaSetup) {
        Write-Host '[1/4] 即将启动 Nova 星语安装向导，请按向导完成安装（可选全拼 / 双拼）。'
        Start-Process -FilePath $novaSetup -Wait
    } else {
        Write-Host '[1/4] 未找到 Nova 安装包，跳过（仍可单独使用语音输入）。'
    }
} else {
    Write-Host '[1/4] 按参数要求跳过 Nova 安装。'
}

# ---------- 2) 复制 VoiceIME 到用户目录 ----------
$src = Join-Path $root 'VoiceIME'
$dst = Join-Path $env:LOCALAPPDATA 'Programs\VoiceIME'
if (-not (Test-Path (Join-Path $src 'VoiceIME.exe'))) {
    Write-Host '错误：安装包不完整，缺少 VoiceIME\VoiceIME.exe'
    exit 1
}

# 升级时保留用户已有配置 / 热词
$cfgBak = Join-Path $env:TEMP 'voiceime_old_config.ini'
$hwBak  = Join-Path $env:TEMP 'voiceime_old_hotwords.txt'
Remove-Item $cfgBak, $hwBak -Force -ErrorAction SilentlyContinue
if (Test-Path $dst) {
    Get-Process VoiceIME -ErrorAction SilentlyContinue | Stop-Process -Force
    Start-Sleep -Milliseconds 600
    if (Test-Path (Join-Path $dst 'config.ini'))   { Copy-Item (Join-Path $dst 'config.ini')   $cfgBak -Force }
    if (Test-Path (Join-Path $dst 'hotwords.txt')) { Copy-Item (Join-Path $dst 'hotwords.txt') $hwBak  -Force }
}

Write-Host "[2/4] 复制程序与模型到 $dst ..."
New-Item -ItemType Directory -Path $dst -Force | Out-Null
$robolog = Join-Path $env:TEMP 'voiceime_robocopy.log'
& robocopy $src $dst /E /NFL /NDL /NJH /NJS /NP /R:2 /W:1 /LOG:$robolog | Out-Null
if ($LASTEXITCODE -ge 8) {
    Write-Host "错误：复制文件失败（robocopy code=$LASTEXITCODE），详见 $robolog"
    exit 1
}
if (Test-Path $cfgBak) { Copy-Item $cfgBak (Join-Path $dst 'config.ini')   -Force }
if (Test-Path $hwBak)  { Copy-Item $hwBak  (Join-Path $dst 'hotwords.txt') -Force }
Remove-Item $cfgBak, $hwBak -Force -ErrorAction SilentlyContinue

# ---------- 3) 快捷方式 + 开机自启 ----------
$exe = Join-Path $dst 'VoiceIME.exe'
$ws = New-Object -ComObject WScript.Shell
try {
    $startLnk = Join-Path ([Environment]::GetFolderPath('StartMenu')) 'VoiceIME 语音输入.lnk'
    $s = $ws.CreateShortcut($startLnk)
    $s.TargetPath = $exe
    $s.WorkingDirectory = $dst
    $s.Description = 'VoiceIME 本地语音输入条'
    $s.Save()
    $deskLnk = Join-Path ([Environment]::GetFolderPath('Desktop')) 'VoiceIME 语音输入.lnk'
    $d = $ws.CreateShortcut($deskLnk)
    $d.TargetPath = $exe
    $d.WorkingDirectory = $dst
    $d.Description = 'VoiceIME 本地语音输入条'
    $d.Save()
} catch {
    Write-Host ('  创建快捷方式失败（不影响使用）: ' + $_.Exception.Message)
}
Set-ItemProperty -Path 'HKCU:\Software\Microsoft\Windows\CurrentVersion\Run' -Name 'VoiceIME' -Value ('"' + $exe + '"')
Write-Host '[3/4] 已创建快捷方式，并设置开机自启（HKCU Run）。'

# ---------- 4) 启动 ----------
if (-not $NoStart) {
    Write-Host '[4/4] 启动 VoiceIME ...'
    Start-Process -FilePath $exe -WorkingDirectory $dst
} else {
    Write-Host '[4/4] 按参数要求不自动启动。'
}

Write-Host ''
Write-Host '安装完成！'
Write-Host ' - 屏幕顶部会出现 VoiceIME 语音条（置顶、可拖动）。'
Write-Host ' - 默认热键：Ctrl+Alt+S 点按说一句；Ctrl+Alt+C 开/关持续监听。'
Write-Host ' - 拼音打字：在任务栏输入法列表里选 “Nova 星语”（若刚装完看不到，注销重新登录一次）。'
Write-Host ' - 说明书：README.md（在安装包根目录，也在 VoiceIME 程序目录里）。'
Write-Host ''
Read-Host '按回车键退出'
