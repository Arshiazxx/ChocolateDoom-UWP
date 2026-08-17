param(
    [string]$BuildRoot = (Join-Path $PSScriptRoot '..\build\xbox-uwp'),
    [string]$Configuration = 'Release',
    [string]$OutputPath = (Join-Path $PSScriptRoot '..\build\ChocolateDoomXbox-unsigned.msix')
)

$ErrorActionPreference = 'Stop'
$repoRoot = (Resolve-Path (Join-Path $PSScriptRoot '..')).Path
$BuildRoot = (Resolve-Path $BuildRoot).Path
$stage = Join-Path $BuildRoot "package\$Configuration"
$manifest = Join-Path $PSScriptRoot 'Package.appxmanifest'
$assets = Join-Path $PSScriptRoot 'Assets'
$prepareAssets = Join-Path $PSScriptRoot 'prepare-assets.ps1'

if (-not (Test-Path -LiteralPath $prepareAssets -PathType Leaf)) {
    throw "Branding asset preparation script was not found: $prepareAssets"
}
& $prepareAssets

$makeAppx = Get-ChildItem 'C:\Program Files (x86)\Windows Kits\10\bin' -Filter makeappx.exe -Recurse -ErrorAction SilentlyContinue |
    Where-Object { $_.FullName -match '\\x64\\makeappx\.exe$' } |
    Sort-Object FullName -Descending | Select-Object -First 1
if ($null -eq $makeAppx) { throw 'makeappx.exe was not found in the installed Windows SDK.' }

$exeCandidates = @(Get-ChildItem $BuildRoot -Filter ChocolateDoomXbox.exe -Recurse -File |
    Where-Object { $_.FullName -notlike "$stage\*" })
$exe = $exeCandidates |
    Where-Object { $_.FullName -match "\\$Configuration\\" } |
    Select-Object -First 1
if ($null -eq $exe) {
    # NMake and other single-config generators place the executable directly
    # below the binary tree instead of adding a Release/Debug directory.
    $exe = $exeCandidates | Select-Object -First 1
}
if ($null -eq $exe) { throw "ChocolateDoomXbox.exe was not found below $BuildRoot. Build the UWP Release target first." }

if (Test-Path $stage) { Remove-Item -LiteralPath $stage -Recurse -Force }
New-Item -ItemType Directory -Path $stage -Force | Out-Null
Copy-Item -LiteralPath $exe.FullName -Destination (Join-Path $stage 'ChocolateDoomXbox.exe')

# The UWP executable uses the MSVC/UWP runtime dynamically, and SDL_mixer
# dynamically loads its vendored codec libraries. Include both sets of DLLs
# in the package so activation and first-run audio do not depend on files
# being installed globally on the Xbox.
$runtimeDllNames = @('vccorlib140.dll', 'msvcp140.dll', 'vcruntime140.dll', 'vcruntime140_1.dll')
$redistRoots = @(
    (Join-Path ${env:ProgramFiles} 'Microsoft Visual Studio'),
    (Join-Path ${env:ProgramFiles(x86)} 'Microsoft Visual Studio'),
    'E:\VS Studio'
) | Where-Object { $_ -and (Test-Path -LiteralPath $_) }
foreach ($runtimeDllName in $runtimeDllNames) {
    $runtimeDll = $redistRoots |
        ForEach-Object { Get-ChildItem -LiteralPath $_ -Recurse -File -Filter $runtimeDllName -ErrorAction SilentlyContinue } |
        Where-Object { $_.FullName -match '\\onecore\\x64\\[^\\]+\\' } |
        Sort-Object FullName -Descending |
        Select-Object -First 1
    if ($null -eq $runtimeDll) { throw "UWP runtime DLL was not found: $runtimeDllName" }
    Copy-Item -LiteralPath $runtimeDll.FullName -Destination (Join-Path $stage $runtimeDllName)
}

$codecDlls = Get-ChildItem -LiteralPath $BuildRoot -Recurse -File -Filter *.dll |
    Where-Object { $_.FullName -notlike "$stage\*" }
foreach ($codecDll in $codecDlls) {
    Copy-Item -LiteralPath $codecDll.FullName -Destination (Join-Path $stage $codecDll.Name) -Force
}

$stagedManifest = Join-Path $stage 'AppxManifest.xml'
$manifestText = (Get-Content -LiteralPath $manifest -Raw).Replace('$targetnametoken$.exe', 'ChocolateDoomXbox.exe')
Set-Content -LiteralPath $stagedManifest -Value $manifestText -Encoding UTF8
Copy-Item -LiteralPath $assets -Destination $stage -Recurse

& $makeAppx.FullName pack /d $stage /p $OutputPath /o
if ($LASTEXITCODE -ne 0) { throw "makeappx failed with exit code $LASTEXITCODE." }
Write-Host "Created unsigned MSIX: $OutputPath"
