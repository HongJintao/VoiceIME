# XuyuanIME v2 一键恢复：从备份 zip 还原用户词库、热词与设置
param([string]$ZipPath)
$ErrorActionPreference = 'Stop'
if (-not $ZipPath) {
    $desk = [Environment]::GetFolderPath('Desktop')
    $z = Get-ChildItem $desk -Filter 'XuyuanIME-Backup-*.zip' -ErrorAction SilentlyContinue | Sort-Object LastWriteTime -Descending | Select-Object -First 1
    if (-not $z) {
        Write-Host '桌面上没找到 XuyuanIME-Backup-*.zip，请把备份 zip 拖到 restore.bat 上或传入 -ZipPath'
        exit 1
    }
    $ZipPath = $z.FullName
}
Write-Host "从备份恢复: $ZipPath"
$tmp = Join-Path $env:TEMP ('xuyuan_restore_' + (Get-Date -Format 'HHmmss'))
Expand-Archive -Path $ZipPath -DestinationPath $tmp -Force
$a = Join-Path $tmp 'appdata\XuyuanIME'
if (Test-Path $a) {
    $dstA = Join-Path $env:APPDATA 'XuyuanIME'
    New-Item -ItemType Directory -Path $dstA -Force | Out-Null
    Copy-Item (Join-Path $a '*') $dstA -Recurse -Force
    Write-Host '已恢复用户词库 → %APPDATA%\XuyuanIME'
}
$p = Join-Path $tmp 'program'
$dst = Join-Path $env:LOCALAPPDATA 'Programs\XuyuanIME\XuyuanIME'
if ((Test-Path $p) -and (Test-Path $dst)) {
    foreach ($f in @('config.ini','hotwords.txt')) {
        if (Test-Path (Join-Path $p $f)) { Copy-Item (Join-Path $p $f) (Join-Path $dst $f) -Force }
    }
    Write-Host '已恢复语音条设置 → %LOCALAPPDATA%\Programs\XuyuanIME\XuyuanIME'
}
Remove-Item $tmp -Recurse -Force -ErrorAction SilentlyContinue
Write-Host '恢复完成。重启语音条 / 重新切换一次输入法后生效。'
