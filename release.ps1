param([ValidateSet('x64','arm64')][string]$Architecture='x64')
$ErrorActionPreference = 'Stop'
Set-Location -LiteralPath $PSScriptRoot
$commit = git rev-parse --verify HEAD
if ($LASTEXITCODE -or (git status --porcelain)) { throw 'Build from a clean Git checkout.' }
$files = 'TelegramMenu.dll','TelegramSaved.exe','TelegramSaved.msix'
$dest = Join-Path $PSScriptRoot 'dist'
$stage = Join-Path $dest ([guid]::NewGuid().ToString('N'))
$payload = New-Item -ItemType Directory -Path (Join-Path $stage 'build') -Force
foreach ($name in 'Install.cmd','install.ps1','README.md','CHANGELOG.md') {
    Copy-Item -LiteralPath $name -Destination $stage
}
$hashes = foreach ($name in $files) {
    $path = Join-Path $PSScriptRoot "build\$name"
    Copy-Item -LiteralPath $path -Destination $payload.FullName
    "$((Get-FileHash -LiteralPath $path).Hash)  $name"
}
$hashes | Set-Content -LiteralPath (Join-Path $payload.FullName 'SHA256SUMS.txt') -Encoding Ascii
$commit | Set-Content -LiteralPath (Join-Path $payload.FullName 'commit.txt') -Encoding Ascii
Add-Type -AssemblyName System.IO.Compression.FileSystem
$package = [IO.Compression.ZipFile]::OpenRead((Join-Path $payload.FullName 'TelegramSaved.msix'))
try {
    $stream = [IO.StreamReader]::new($package.GetEntry('AppxManifest.xml').Open())
    try { [xml]$xml = $stream.ReadToEnd() } finally { $stream.Dispose() }
    if ($xml.Package.Identity.ProcessorArchitecture -ne $Architecture) { throw 'Wrong build architecture.' }
} finally { $package.Dispose() }
$archive = Join-Path $dest "TelegramSaved-win-$Architecture.zip"
if (Test-Path -LiteralPath $archive) { throw "Archive already exists: $archive" }
[IO.Compression.ZipFile]::CreateFromDirectory($stage,$archive)
$hash = (Get-FileHash -LiteralPath $archive).Hash
"$hash  $([IO.Path]::GetFileName($archive))" | Set-Content -LiteralPath "$archive.sha256" -Encoding Ascii
Write-Host "$archive SHA256 $hash"
