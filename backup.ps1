# XuyuanIME v2 一键备份：打包用户词库、设置、热词到桌面 zip
param([string]$OutDir = [Environment]::GetFolderPath('Desktop'))
$ErrorActionPreference = 'Stop'
$stamp = Get-Date -Format 'yyyyMMdd-HHmmss'
$out = Join-Path $OutDir ("XuyuanIME-Backup-" + $stamp + ".zip")
$tmp = Join-Path $env:TEMP ("xuyuan_backup_" + $stamp)
New-Item -ItemType Directory -Path (Join-Path $tmp 'appdata\XuyuanIME') -Force | Out-Null
New-Item -ItemType Directory -Path (Join-Path $tmp 'program') -Force | Out-Null

$appdata = Join-Path $env:APPDATA 'XuyuanIME'
if (Test-Path $appdata) {
    Copy-Item (Join-Path $appdata '*') (Join-Path $tmp 'appdata\XuyuanIME') -Recurse -Force -ErrorAction SilentlyContinue
}
$prog = Join-Path $env:LOCALAPPDATA 'Programs\XuyuanIME\XuyuanIME'
foreach ($f in @('config.ini','hotwords.txt','xuyuan.log')) {
    $p = Join-Path $prog $f
    if (Test-Path $p) { Copy-Item $p (Join-Path $tmp 'program') -Force }
}
Compress-Archive -Path (Join-Path $tmp '*') -DestinationPath $out -Force
Remove-Item $tmp -Recurse -Force -ErrorAction SilentlyContinue
Write-Host ("备份完成: " + $out)
Write-Host '拷到新电脑 → 装好许愿输入法 → 运行 restore.bat 选择这个 zip 即可恢复用户词库与设置。'
Read-Host '按回车键退出'
