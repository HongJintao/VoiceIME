# VoiceIME v2 全自研拼音输入法 · 一键安装 / 升级
# 组成：自研 TSF 文本服务 VoiceIME-IME.dll + 自研拼音引擎 + 词典 dict\dictionary.bin（+ 可选语音条 VoiceIME.exe）
param([switch]$Elevated, [switch]$NoActivate, [switch]$NoStart)
$ErrorActionPreference = 'Stop'
$root = Split-Path -Parent $MyInvocation.MyCommand.Path

$isAdmin = ([Security.Principal.WindowsPrincipal][Security.Principal.WindowsIdentity]::GetCurrent()).IsInRole([Security.Principal.WindowsBuiltInRole]::Administrator)
if (-not $isAdmin) {
    Write-Host '需要管理员权限，正在请求提升（在弹出的窗口点“是”）...'
    $argList = @('-NoProfile','-ExecutionPolicy','Bypass','-File',"`"$PSCommandPath`"",'-Elevated')
    if ($NoActivate) { $argList += '-NoActivate' }
    if ($NoStart)    { $argList += '-NoStart' }
    $p = Start-Process -FilePath 'powershell.exe' -Verb RunAs -PassThru -ArgumentList $argList
    $p.WaitForExit()
    exit $p.ExitCode
}

$Tip = '0804:{7C3E9A21-5B41-4F0D-9E62-1A2B3C4D5E6F}{7C3E9A22-5B41-4F0D-9E62-1A2B3C4D5E70}'
$dst = Join-Path $env:LOCALAPPDATA 'Programs\VoiceIME'
$srcDll = Join-Path $root 'VoiceIME-IME.dll'
if (-not (Test-Path $srcDll)) { Write-Host "错误：安装包不完整，缺少 $srcDll"; exit 1 }
if (-not (Test-Path (Join-Path $root 'dict\dictionary.bin'))) { Write-Host '错误：安装包不完整，缺少 dict\dictionary.bin'; exit 1 }

Write-Host '===== VoiceIME v2 安装 ====='
Get-Process VoiceIME -ErrorAction SilentlyContinue | Stop-Process -Force
Start-Sleep -Milliseconds 400

Write-Host "[1/3] 复制程序与词典到 $dst ..."
New-Item -ItemType Directory -Path (Join-Path $dst 'dict') -Force | Out-Null
foreach ($f in @('VoiceIME-IME.dll','VoiceIME-IME-Setup.exe','VoiceIME-IME-Selftest.exe','VoiceIME-Settings.exe','VoiceIME.exe')) {
    $s = Join-Path $root $f
    if (-not (Test-Path $s)) { continue }
    $d = Join-Path $dst $f
    try { Copy-Item $s $d -Force -ErrorAction Stop }
    catch {
        # 旧 DLL 正被资源管理器 / 记事本等进程占用：同卷改名让位后再复制
        $old = "$d.old"
        Remove-Item $old -Force -ErrorAction SilentlyContinue
        try { [IO.File]::Move($d, $old); Copy-Item $s $d -Force -ErrorAction Stop }
        catch { Write-Host "  警告：$f 被占用，未能覆盖（请注销或重启后再运行 install.ps1）" }
    }
}
Copy-Item (Join-Path $root 'dict\dictionary.bin') (Join-Path $dst 'dict\dictionary.bin') -Force
# 上下文语言模型 bigram（可选，但普通版会带；旧版升级时一并覆盖）
$bg = Join-Path $root 'dict\bigram.bin'
if (Test-Path $bg) { Copy-Item $bg (Join-Path $dst 'dict\bigram.bin') -Force }
# 清理旧版遗留的 bigram 残留不需要；dictionary.bin 与 bigram.bin 词 id 必须同版本，一起覆盖
# 语音条（完整包内为 VoiceIME\ 子目录）：程序、模型、DLL 拷进 $dst；已有 config.ini / hotwords.txt 不覆盖
$voiceDir = Join-Path $root 'VoiceIME'
if (Test-Path (Join-Path $voiceDir 'VoiceIME.exe')) {
    $vdst = Join-Path $dst 'VoiceIME'
    New-Item -ItemType Directory -Path $vdst -Force | Out-Null
    Get-ChildItem $voiceDir -Force | ForEach-Object {
        if ($_.Name -in @('config.ini','hotwords.txt') -and (Test-Path (Join-Path $vdst $_.Name))) { return }
        Copy-Item $_.FullName (Join-Path $vdst $_.Name) -Recurse -Force
    }
}
foreach ($f in @('config.ini','hotwords.txt')) {
    $s = Join-Path $root $f
    if (Test-Path $s) {
        $d = Join-Path $dst $f
        if (-not (Test-Path $d)) { Copy-Item $s $d -Force }
    }
}

Write-Host '[2/3] 注册并激活 TSF 文本服务 ...'
$setup = Join-Path $dst 'VoiceIME-IME-Setup.exe'
& $setup register (Join-Path $dst 'VoiceIME-IME.dll')
if ($LASTEXITCODE -ne 0) { Write-Host "注册失败（退出码 $LASTEXITCODE）"; exit $LASTEXITCODE }

$langs = Get-WinUserLanguageList
$zh = $langs | Where-Object { $_.LanguageTag -eq 'zh-Hans-CN' } | Select-Object -First 1
if ($zh) {
    if (-not ($zh.InputMethodTips -contains $Tip)) {
        $zh.InputMethodTips.Add($Tip)
        Set-WinUserLanguageList $langs -Force
        Write-Host '  已把「VoiceIME 自研拼音」加入中文输入法列表'
    } else { Write-Host '  输入法列表已包含 VoiceIME' }
} else {
    Write-Host '  警告：用户语言列表缺少 zh-Hans-CN，未加入输入法列表（可手动添加中文后再运行本脚本）'
}
if (-not $NoActivate) { & $setup activate }

Write-Host '[3/3] 启动语音条 ...'
if (-not $NoStart) {
    $exe = Join-Path $dst 'VoiceIME\VoiceIME.exe'
    if (-not (Test-Path $exe)) { $exe = Join-Path $dst 'VoiceIME.exe' }
    if (Test-Path $exe) { Start-Process -FilePath $exe }
}

# 开始菜单快捷方式 → 设置界面
try {
    $ws = New-Object -ComObject WScript.Shell
    $sm = $ws.CreateShortcut((Join-Path $env:APPDATA 'Microsoft\Windows\Start Menu\Programs\VoiceIME 设置.lnk'))
    $sm.TargetPath = Join-Path $dst 'VoiceIME-Settings.exe'
    $sm.WorkingDirectory = $dst
    $sm.Description = 'VoiceIME 设置（模糊音 / 简拼 / 字号 / 用户词库）'
    $sm.Save()
} catch { }

Write-Host ''
Write-Host '安装完成：在记事本里按 Win+空格 切到「VoiceIME 自研拼音」，直接打全拼即可出候选。'
Write-Host '设置界面：开始菜单搜「VoiceIME 设置」或双击包内 settings.bat（模糊音 / 简拼 / 渐进 / 每页候选数 / 字号 / 用户词库）'
Write-Host '卸载：uninstall.bat；备份：backup.bat；恢复：restore.bat'
