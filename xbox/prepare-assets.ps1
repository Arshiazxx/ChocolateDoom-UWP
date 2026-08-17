param(
    [string]$SourceLogo = (Join-Path $PSScriptRoot 'Assets\38414844-56fca3de-3998-11e8-9e19-795dcff40384 (1).png'),
    [string]$OutputDirectory = (Join-Path $PSScriptRoot 'Assets')
)

$ErrorActionPreference = 'Stop'

Add-Type -AssemblyName System.Drawing

if (-not (Test-Path -LiteralPath $SourceLogo -PathType Leaf)) {
    throw "Source logo was not found: $SourceLogo"
}

New-Item -ItemType Directory -Path $OutputDirectory -Force | Out-Null

function Save-PngResize {
    param(
        [System.Drawing.Image]$Source,
        [string]$Path,
        [int]$Width,
        [int]$Height,
        [int]$ContentWidth = $Width,
        [int]$ContentHeight = $Height
    )

    $canvas = [System.Drawing.Bitmap]::new($Width, $Height, [System.Drawing.Imaging.PixelFormat]::Format32bppArgb)
    $graphics = [System.Drawing.Graphics]::FromImage($canvas)
    try {
        $graphics.CompositingMode = [System.Drawing.Drawing2D.CompositingMode]::SourceCopy
        $graphics.Clear([System.Drawing.Color]::Transparent)
        $graphics.CompositingMode = [System.Drawing.Drawing2D.CompositingMode]::SourceOver
        $graphics.InterpolationMode = [System.Drawing.Drawing2D.InterpolationMode]::HighQualityBicubic
        $graphics.PixelOffsetMode = [System.Drawing.Drawing2D.PixelOffsetMode]::HighQuality
        $graphics.SmoothingMode = [System.Drawing.Drawing2D.SmoothingMode]::HighQuality
        $left = [int][Math]::Floor(($Width - $ContentWidth) / 2)
        $top = [int][Math]::Floor(($Height - $ContentHeight) / 2)
        $graphics.DrawImage($Source, [System.Drawing.Rectangle]::new($left, $top, $ContentWidth, $ContentHeight))
    }
    finally {
        $graphics.Dispose()
    }

    try {
        if (Test-Path -LiteralPath $Path) {
            Remove-Item -LiteralPath $Path -Force
        }
        $canvas.Save($Path, [System.Drawing.Imaging.ImageFormat]::Png)
    }
    finally {
        $canvas.Dispose()
    }
}

$source = [System.Drawing.Image]::FromFile((Resolve-Path -LiteralPath $SourceLogo).Path)
try {
    $assets = @(
        @{ Name = 'StoreLogo.png'; Width = 50; Height = 50 },
        @{ Name = 'StoreLogo.scale-140.png'; Width = 70; Height = 70 },
        @{ Name = 'StoreLogo.scale-180.png'; Width = 90; Height = 90 },
        @{ Name = 'Square44x44Logo.png'; Width = 44; Height = 44 },
        @{ Name = 'Square44x44Logo.scale-250.png'; Width = 110; Height = 110 },
        @{ Name = 'Square150x150Logo.png'; Width = 150; Height = 150 },
        @{ Name = 'Square150x150Logo.scale-250.png'; Width = 375; Height = 375 },
        @{ Name = 'SplashScreen.png'; Width = 620; Height = 300; ContentWidth = 300; ContentHeight = 300 },
        @{ Name = 'SplashScreen.scale-140.png'; Width = 868; Height = 420; ContentWidth = 420; ContentHeight = 420 },
        @{ Name = 'SplashScreen.scale-180.png'; Width = 1116; Height = 540; ContentWidth = 540; ContentHeight = 540 }
    )

    foreach ($asset in $assets) {
        $path = Join-Path $OutputDirectory $asset.Name
        $resizeArgs = @{
            Source = $source
            Path = $path
            Width = $asset.Width
            Height = $asset.Height
        }
        if ($asset.ContainsKey('ContentWidth')) {
            $resizeArgs.ContentWidth = $asset.ContentWidth
            $resizeArgs.ContentHeight = $asset.ContentHeight
        }
        Save-PngResize @resizeArgs
        Write-Host "Prepared $path"
    }
}
finally {
    $source.Dispose()
}
