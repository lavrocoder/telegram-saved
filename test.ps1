param([switch]$Registered)
$ErrorActionPreference = 'Stop'
Set-Location -LiteralPath $PSScriptRoot
$folder = Join-Path $PSScriptRoot 'build\tests with spaces'
New-Item -ItemType Directory -Force -Path $folder | Out-Null
$one = Join-Path $folder (([char]0x042F).ToString() + ' 1.txt')
$two = Join-Path $folder 'example 2.txt'
Set-Content -LiteralPath $one -Value 'test 1'
Set-Content -LiteralPath $two -Value 'test 2'
& .\build\tests.exe $one $two $folder
if ($LASTEXITCODE) { throw 'Local shell extension tests failed.' }
if ($Registered) {
    & .\build\tests.exe $one $two $folder registered
    if ($LASTEXITCODE) { throw 'Registered COM tests failed.' }
}
$check = Join-Path $PSScriptRoot 'install.ps1'
& powershell.exe -NoProfile -ExecutionPolicy Bypass -File $check -Check
if ($LASTEXITCODE) { throw 'Installer preflight failed.' }
$case = Join-Path $folder 'installer'
$payload = New-Item -Path (Join-Path $case 'build') -ItemType Directory -Force
$names = 'TelegramMenu.dll','TelegramSaved.exe','TelegramSaved.msix'
$hashes = foreach ($name in $names) {
    $source = Join-Path $PSScriptRoot "build\$name"
    Copy-Item -LiteralPath $source -Destination $payload.FullName -Force
    "$((Get-FileHash -LiteralPath $source).Hash)  $name"
}
$hashes | Set-Content -LiteralPath (Join-Path $payload.FullName 'SHA256SUMS.txt') -Encoding Ascii
Copy-Item -LiteralPath $check -Destination $case -Force
$copy = Join-Path $case 'install.ps1'
& powershell.exe -NoProfile -ExecutionPolicy Bypass -File $copy -Check
if ($LASTEXITCODE) { throw 'Valid release checksum was rejected.' }
[IO.File]::AppendAllText((Join-Path $payload.FullName 'TelegramSaved.exe'),'test only')
try {
    & $copy -Check
    throw 'Modified binary was accepted.'
} catch {
    if ($_.Exception.Message -notlike '*checksum mismatch*') { throw }
}
Set-Location -LiteralPath $PSScriptRoot
Write-Host 'PASS: installer accepted matching files and rejected a modified copy.'
