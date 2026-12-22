# VoiceIME 一键备份：把设置、热词、日志和 Nova 星语的用户词库/设置打包成一个 zip 到桌面。
$ErrorActionPreference = 'Stop'

$stamp = Get-Date -Format 'yyyyMMdd-HHmmss'
$desktop = [Environment]::GetFolderPath('Desktop')
$out = Join-Path $desktop ("VoiceIME-Backup-" + $stamp + ".zip")
$tmp = Join-Path $env:TEMP ("voiceime_backup_" + $stamp)
$vdst = Join-Path $tmp 'VoiceIME'
New-Item -ItemType Directory -Path $vdst -Force | Out-Null

$src = Join-Path $env:LOCALAPPDATA 'Programs\VoiceIME'
foreach ($f in @('config.ini', 'hotwords.txt', 'voiceime.log')) {
    $p = Join-Path $src $f
    if (Test-Path $p) { Copy-Item $p $vdst -Force }
}

$nova = Join-Path $env:APPDATA 'Nova'
if (Test-Path $nova) {
    Copy-Item $nova (Join-Path $tmp 'Nova') -Recurse -Force
}

Compress-Archive -Path (Join-Path $tmp '*') -DestinationPath $out -Force
Remove-Item $tmp -Recurse -Force

Write-Host ("备份完成: " + $out)
Write-Host '把这个 zip 拷到新电脑，装好 VoiceIME 后运行 restore.bat 即可恢复。'
Read-Host '按回车键退出'
