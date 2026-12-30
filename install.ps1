param([switch]$Check)
$ErrorActionPreference = 'Stop'
Set-Location -LiteralPath $PSScriptRoot
$repo = 'https://github.com/lavrocoder/telegram-saved'
$identity = 'Lavro.TelegramSaved'
$payload = Join-Path $PSScriptRoot 'build'
$files = 'TelegramMenu.dll','TelegramSaved.exe','TelegramSaved.msix'
$target = Join-Path $env:ProgramFiles 'TelegramSaved'
$telegram = Join-Path $env:APPDATA 'Telegram Desktop\Telegram.exe'
if ([Environment]::OSVersion.Version.Build -lt 22000 -or ![Environment]::Is64BitProcess) {
    throw 'Use 64-bit Windows PowerShell on Windows 11.'
}
$native = $env:PROCESSOR_ARCHITECTURE
if ($env:PROCESSOR_ARCHITEW6432) { $native = $env:PROCESSOR_ARCHITEW6432 }
switch ($native) {
    'AMD64' { $arch='x64'; $machine=0x8664 }
    'ARM64' { $arch='arm64'; $machine=0xaa64 }
    default { throw "Unsupported processor: $native" }
}
if (!(Test-Path -LiteralPath $telegram -PathType Leaf)) {
    throw "Install Telegram Desktop from https://desktop.telegram.org/ in its default location: $telegram"
}
$info = @("Repository: $repo", "Version: 1.1.0", "Architecture: $arch")
$commitFile = Join-Path $payload 'commit.txt'
if (Test-Path -LiteralPath $commitFile) {
    $commit = (Get-Content -LiteralPath $commitFile -Raw).Trim()
    if ($commit -notmatch '^[a-f0-9]{40}$') { throw 'Invalid source commit.' }
    $info += "Commit: $commit"
}
$hashes = foreach ($name in $files) {
    $file = Join-Path $payload $name
    if (!(Test-Path -LiteralPath $file -PathType Leaf)) {
        throw "Missing $name. Extract the entire release ZIP, or run build.cmd first."
    }
    "$((Get-FileHash -LiteralPath $file -Algorithm SHA256).Hash)  $name"
    if ($name -like '*.msix') { continue }
    $reader = [IO.BinaryReader]::new([IO.File]::OpenRead($file))
    try {
        $reader.BaseStream.Position = 0x3c
        $reader.BaseStream.Position = $reader.ReadUInt32()
        if ($reader.ReadUInt32() -ne 0x4550 -or $reader.ReadUInt16() -ne $machine) {
            throw "Wrong executable format: $name. This PC requires $arch."
        }
    } finally { $reader.Dispose() }
}
Add-Type -AssemblyName System.IO.Compression.FileSystem
$zip = [IO.Compression.ZipFile]::OpenRead((Join-Path $payload 'TelegramSaved.msix'))
try {
    $reader = [IO.StreamReader]::new($zip.GetEntry('AppxManifest.xml').Open())
    try { [xml]$manifest = $reader.ReadToEnd() } finally { $reader.Dispose() }
} finally { $zip.Dispose() }
if ($manifest.Package.Identity.Name -ne $identity -or $manifest.Package.Identity.ProcessorArchitecture -ne $arch) {
    throw "Incorrect package. Expected $identity for $arch."
}
$checksums = Join-Path $payload 'SHA256SUMS.txt'
if (Test-Path -LiteralPath $checksums) {
    if (Compare-Object $hashes @(Get-Content -LiteralPath $checksums)) {
        throw 'Release file checksum mismatch.'
    }
} elseif (Test-Path -LiteralPath $commitFile) {
    throw 'Missing release checksums.'
}

Write-Host "OK: Windows 11 $arch, Telegram Desktop, package and binaries."
$installed = Get-AppxPackage -Name $identity
if ($installed) {
    $manager = [Windows.Management.Deployment.PackageManager,Windows.Management.Deployment,ContentType=WindowsRuntime]::new()
    $location = $manager.FindPackageForUser('', $installed.PackageFullName).EffectiveExternalPath
    Write-Host "Already registered: $location ($($installed.Status)). No changes made."
    if (!$location -or $installed.Status -ne 'Ok' -or
        !(Test-Path -LiteralPath (Join-Path $location 'TelegramMenu.dll')) -or
        !(Test-Path -LiteralPath (Join-Path $location 'TelegramSaved.exe'))) {
        throw 'Existing registration is incomplete. Follow the removal steps in README.md.'
    }
    return
}
if ($Check) { return }
$admin = [Security.Principal.WindowsPrincipal]::new([Security.Principal.WindowsIdentity]::GetCurrent())
if (!$admin.IsInRole([Security.Principal.WindowsBuiltInRole]::Administrator)) {
    throw 'Right-click Install.cmd and choose Run as administrator.'
}
if (Test-Path -LiteralPath $target) {
    $folder = Get-Item -LiteralPath $target -Force
    if (!$folder.PSIsContainer -or ($folder.Attributes -band [IO.FileAttributes]::ReparsePoint)) {
        throw "Unsafe destination: $target"
    }
    # Reuse an existing installation only if the payload is identical.
    foreach ($name in $files) {
        $dest = Join-Path $target $name
        if (!(Test-Path -LiteralPath $dest -PathType Leaf) -or
            ((Get-Item -LiteralPath $dest -Force).Attributes -band [IO.FileAttributes]::ReparsePoint) -or
            $hashes -notcontains "$((Get-FileHash -LiteralPath $dest).Hash)  $name") {
            throw "A different build exists in $target. Follow the removal steps in README.md."
        }
    }
} else {
    New-Item -ItemType Directory -Path $target | Out-Null
    foreach ($name in $files) {
        Copy-Item -LiteralPath (Join-Path $payload $name) -Destination $target
    }
    $info + "Installed: $(Get-Date -Format s)" + $hashes | Set-Content -LiteralPath (Join-Path $target 'SOURCE.txt') -Encoding UTF8
}
Add-AppxPackage -Path (Join-Path $target 'TelegramSaved.msix') -ExternalLocation $target -AllowUnsigned
$package = Get-AppxPackage -Name $identity
if (!$package -or $package.Status -ne 'Ok') { throw 'Registration could not be verified for this account.' }
Write-Host "Installed in $target. Right-click a file in Explorer."
