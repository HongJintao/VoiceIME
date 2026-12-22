# VoiceIME 一键恢复/迁移：从备份 zip 恢复 VoiceIME 设置/热词 和 Nova 星语的用户词库/设置。
# 用法：restore.bat [备份zip路径]  不带参数时自动在桌面找最新的 VoiceIME-Backup-*.zip
param([string]$ZipPath = '')

$ErrorActionPreference = 'Stop'

if (-not $ZipPath) {
    $desktop = [Environment]::GetFolderPath('Desktop')
    $z = Get-ChildItem -Path $desktop -Filter 'VoiceIME-Backup-*.zip' -ErrorAction SilentlyContinue |
         Sort-Object LastWriteTime -Descending | Select-Object -First 1
    if (-not $z) {
        Write-Host '桌面上没有找到 VoiceIME-Backup-*.zip 备份文件。可以把备份 zip 拖到 restore.bat 上。'
        Read-Host '按回车键退出'
        exit 1
    }
    $ZipPath = $z.FullName
}
if (-not (Test-Path $ZipPath)) {
    Write-Host ("找不到备份文件: " + $ZipPath)
    Read-Host '按回车键退出'
    exit 1
}

$dst = Join-Path $env:LOCALAPPDATA 'Programs\VoiceIME'
if (-not (Test-Path (Join-Path $dst 'VoiceIME.exe'))) {
    Write-Host '还没有安装 VoiceIME。请先运行 install.bat 完成安装，再运行 restore.bat 恢复备份。'
    Read-Host '按回车键退出'
    exit 1
}

$tmp = Join-Path $env:TEMP ("voiceime_restore_" + (Get-Date -Format 'yyyyMMddHHmmss'))
Expand-Archive -Path $ZipPath -DestinationPath $tmp -Force

Get-Process VoiceIME -ErrorAction SilentlyContinue | Stop-Process -Force
Start-Sleep -Milliseconds 600

$srcV = Join-Path $tmp 'VoiceIME'
if (Test-Path $srcV) {
    foreach ($f in @('config.ini', 'hotwords.txt')) {
        $p = Join-Path $srcV $f
        if (Test-Path $p) { Copy-Item $p (Join-Path $dst $f) -Force }
    }
}

$srcN = Join-Path $tmp 'Nova'
if (Test-Path $srcN) {
    $novaDst = Join-Path $env:APPDATA 'Nova'
    if (-not (Test-Path $novaDst)) { New-Item -ItemType Directory -Path $novaDst -Force | Out-Null }
    Copy-Item (Join-Path $srcN '*') $novaDst -Recurse -Force
}

Remove-Item $tmp -Recurse -Force

Start-Process -FilePath (Join-Path $dst 'VoiceIME.exe') -WorkingDirectory $dst
Write-Host ("已从备份恢复: " + $ZipPath)
Write-Host '如果恢复了 Nova 用户词库，建议注销/重新登录一次让输入法重新加载。'
Read-Host '按回车键退出'
