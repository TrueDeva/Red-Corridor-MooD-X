[CmdletBinding()]
param(
    [string] $Version,
    [switch] $SkipInstallerBuild,
    [switch] $AcknowledgeWixOsmf,
    [string] $BuildDirectory
)

Set-StrictMode -Version Latest
$ErrorActionPreference = 'Stop'
$repoRoot = [System.IO.Path]::GetFullPath((Join-Path $PSScriptRoot '..'))
. (Join-Path $PSScriptRoot 'MooDXProject.ps1')
$artifactRoot = Get-MooDXArtifactRoot $repoRoot

$Version = Get-MooDXProductVersion $Version
if ([string]::IsNullOrWhiteSpace($BuildDirectory)) {
    $BuildDirectory = Join-Path $artifactRoot 'build\RedCorridorMoodX'
}
$BuildDirectory = [System.IO.Path]::GetFullPath($BuildDirectory)

if (-not $SkipInstallerBuild) {
    & (Join-Path $PSScriptRoot 'Build-Installer.ps1') -Version $Version `
        -BuildDirectory $BuildDirectory -AcknowledgeWixOsmf:$AcknowledgeWixOsmf
}

$installerDirectory = Join-Path $artifactRoot 'installer'
$msi = Join-Path $installerDirectory "Red-Corridor-MooD-X-$Version-win64.msi"
$manifestPath = Join-Path $installerDirectory 'build-manifest.json'
$upscaler = Join-Path $BuildDirectory 'Release\RedCorridorCacheUpscaler.exe'
$license = Join-Path $repoRoot 'LICENSE'
$wixUiNotice = Join-Path $repoRoot 'installer\Assets\WiXUI-MS-RL-Notice.txt'
foreach ($required in @($msi, $manifestPath, $upscaler, $license, $wixUiNotice)) {
    if (-not (Test-Path -LiteralPath $required -PathType Leaf)) { throw "Required distribution payload is missing: $required" }
}
$manifest = Get-Content -LiteralPath $manifestPath -Raw | ConvertFrom-Json
if ($manifest.version -cne $Version -or $manifest.configuration -cne 'Release' -or
    $manifest.retailMediaIncluded -ne $false -or
    $manifest.msiSha256 -cne (Get-FileHash -LiteralPath $msi -Algorithm SHA256).Hash) {
    throw 'The MSI does not match the current Release build manifest.'
}

$stage = Join-Path $installerDirectory "Red-Corridor-MooD-X-$Version-Windows"
$stage = [System.IO.Path]::GetFullPath($stage)
$allowedStageRoot = [System.IO.Path]::GetFullPath($installerDirectory).TrimEnd('\') + '\'
if (-not $stage.StartsWith($allowedStageRoot, [System.StringComparison]::OrdinalIgnoreCase)) {
    throw "Refusing distribution staging outside the artifact root: $stage"
}
if (Test-Path -LiteralPath $stage) {
    $stageItem = Get-Item -LiteralPath $stage -Force
    if (-not $stageItem.PSIsContainer -or
        (($stageItem.Attributes -band [System.IO.FileAttributes]::ReparsePoint) -ne 0)) {
        throw "Distribution stage must be a regular directory: $stage"
    }
    Remove-Item -LiteralPath $stage -Recurse -Force
}
New-Item -ItemType Directory -Path (Join-Path $stage 'scripts'),(Join-Path $stage 'Tools') -Force | Out-Null
Copy-Item -LiteralPath $msi -Destination $stage
Copy-Item -LiteralPath $license -Destination $stage
Copy-Item -LiteralPath $wixUiNotice -Destination $stage
Copy-Item -LiteralPath (Join-Path $repoRoot 'installer\Assets\Setup.cmd') -Destination $stage
Copy-Item -LiteralPath $upscaler -Destination (Join-Path $stage 'Tools')
foreach ($script in @('MooDXProject.ps1', 'Setup-Red-Corridor-MoodX.ps1',
    'Prepare-Doom-Sample-Cache.ps1', 'Prepare-Derived-Sample-Cache.ps1')) {
    Copy-Item -LiteralPath (Join-Path $PSScriptRoot $script) -Destination (Join-Path $stage 'scripts')
}

$readme = (Get-Content -LiteralPath (Join-Path $repoRoot 'installer\Distribution-README.txt') -Raw) `
    -replace '@PRODUCT_VERSION@', $Version
[System.IO.File]::WriteAllText((Join-Path $stage 'README.txt'), $readme,
    (New-Object System.Text.UTF8Encoding($false)))

$forbidden = @('.chd','.iso','.bin','.img','.wmd','.lcd','.vag','.wav','.sf2','.it')
$media = @(Get-ChildItem -LiteralPath $stage -Recurse -File | Where-Object { $forbidden -contains $_.Extension.ToLowerInvariant() })
if ($media.Count -ne 0) { throw "Refusing to package retail-derived media: $($media.FullName -join ', ')" }

$hashLines = @(Get-ChildItem -LiteralPath $stage -Recurse -File | Where-Object Name -ne 'SHA256SUMS.txt' |
    Sort-Object FullName | ForEach-Object {
        $relative = $_.FullName.Substring($stage.Length + 1).Replace('\','/')
        "{0}  {1}" -f (Get-FileHash -LiteralPath $_.FullName -Algorithm SHA256).Hash, $relative
    })
[System.IO.File]::WriteAllLines((Join-Path $stage 'SHA256SUMS.txt'), $hashLines,
    (New-Object System.Text.UTF8Encoding($false)))

$zip = Join-Path $installerDirectory "Red-Corridor-MooD-X-$Version-Windows.zip"
$temporaryZip = $zip + '.incoming-' + [guid]::NewGuid().ToString('N') + '.zip'
if (Test-Path -LiteralPath $zip) { Remove-Item -LiteralPath $zip -Force }
Compress-Archive -Path (Join-Path $stage '*') -DestinationPath $temporaryZip -CompressionLevel Optimal
Move-Item -LiteralPath $temporaryZip -Destination $zip
Write-Output "Distribution folder: $stage"
Write-Output "Distribution ZIP: $zip"
Write-Output "ZIP SHA-256: $((Get-FileHash -LiteralPath $zip -Algorithm SHA256).Hash)"
