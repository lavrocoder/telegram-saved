param([ValidateSet('x64','arm64')][string]$Architecture='x64')
$ErrorActionPreference = 'Stop'
Set-Location -LiteralPath $PSScriptRoot
$makeAppx = (Get-Command makeappx.exe -ErrorAction Stop).Source
$stage = New-Item -ItemType Directory -Force -Path 'build\package'
$manifest = Get-Content -LiteralPath 'AppxManifest.xml' -Raw -Encoding UTF8
$manifest = $manifest.Replace('ProcessorArchitecture="x64"', ('ProcessorArchitecture="' + $Architecture + '"'))
[IO.File]::WriteAllText((Join-Path $stage.FullName 'AppxManifest.xml'),$manifest)
# Draw our own bookmark for the package. Explorer uses the user's Telegram icon.
Add-Type -AssemblyName System.Drawing
$bitmap = [Drawing.Bitmap]::new(150,150)
$graphics = [Drawing.Graphics]::FromImage($bitmap)
$brush = [Drawing.SolidBrush]::new([Drawing.Color]::FromArgb(0,122,184))
try {
    $graphics.SmoothingMode = [Drawing.Drawing2D.SmoothingMode]::AntiAlias
    $graphics.FillEllipse($brush,1,1,148,148)
    $shape = [Drawing.Point[]]@('46,35','104,35','104,117','75,96','46,117')
    $graphics.FillPolygon([Drawing.Brushes]::White,$shape)
    $bitmap.Save((Join-Path $stage.FullName 'Logo.png'), [Drawing.Imaging.ImageFormat]::Png)
} finally { $brush.Dispose(); $graphics.Dispose(); $bitmap.Dispose() }
if (Get-ChildItem -LiteralPath $stage.FullName -Force | Where-Object Name -notin 'Logo.png','AppxManifest.xml') {
    throw 'Unexpected content in build\package'
}
& $makeAppx pack /o /nv /d $stage.FullName /p 'build\TelegramSaved.msix'
if ($LASTEXITCODE) { throw 'MSIX packaging failed' }
