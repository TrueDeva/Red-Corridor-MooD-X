[CmdletBinding()]
param(
    [string] $AssetDirectory = (Join-Path $env:LOCALAPPDATA 'Gehenna2035\Red Corridor MooD-X\Assets'),
    [string] $UpscalerPath,
    [switch] $Force
)

Set-StrictMode -Version Latest
$ErrorActionPreference = 'Stop'

$repoRoot = [System.IO.Path]::GetFullPath((Join-Path $PSScriptRoot '..'))
. (Join-Path $PSScriptRoot 'MooDXProject.ps1')
$artifactRoot = Get-MooDXArtifactRoot $repoRoot
$AssetDirectory = [System.IO.Path]::GetFullPath($AssetDirectory)
$cacheRoot = Join-Path $AssetDirectory 'Cache'
$sourcePatches = Join-Path $cacheRoot 'Patches'
$sourceManifestPath = Join-Path $cacheRoot 'cache-manifest.json'
$sourceCatalogPath = Join-Path $cacheRoot 'patch-catalog.json'
$destination = Join-Path $cacheRoot 'Derived-44k'
$destinationManifestPath = Join-Path $destination 'derived-cache-manifest.json'

function Get-RegularFile([string] $Path, [string] $Description) {
    if (-not (Test-Path -LiteralPath $Path -PathType Leaf)) {
        throw "$Description does not exist: $Path"
    }
    $item = Get-Item -LiteralPath $Path -Force
    if (($item.Attributes -band [System.IO.FileAttributes]::ReparsePoint) -ne 0) {
        throw "$Description must not be a reparse point: $Path"
    }
    return $item
}

function Remove-SafeTree([string] $Path) {
    if (-not (Test-Path -LiteralPath $Path)) { return }
    $fullPath = [System.IO.Path]::GetFullPath($Path)
    $allowed = $cacheRoot.TrimEnd('\') + '\'
    if (-not $fullPath.StartsWith($allowed, [System.StringComparison]::OrdinalIgnoreCase)) {
        throw "Refusing cleanup outside the cache root: $fullPath"
    }
    $item = Get-Item -LiteralPath $fullPath -Force
    if (-not $item.PSIsContainer -or
        (($item.Attributes -band [System.IO.FileAttributes]::ReparsePoint) -ne 0)) {
        throw "Cleanup target must be a regular directory: $fullPath"
    }
    Remove-Item -LiteralPath $fullPath -Recurse -Force
}

function Test-DerivedCache([string] $ExpectedSourceManifestHash) {
    if (-not (Test-Path -LiteralPath $destinationManifestPath -PathType Leaf)) { return $false }
    try {
        $manifest = Get-Content -LiteralPath $destinationManifestPath -Raw | ConvertFrom-Json
        if ([int] $manifest.schemaVersion -ne 1 -or
            [string] $manifest.mode -cne 'transparent-bandlimited-4x' -or
            [int] $manifest.sampleRate -ne 44100 -or
            [int] $manifest.bitsPerSample -ne 24 -or
            [int] $manifest.sourceFrameScale -ne 4 -or
            [string] $manifest.sourceCacheManifestSha256 -cne $ExpectedSourceManifestHash -or
            [int] $manifest.patchCount -ne 122 -or @($manifest.patches).Count -ne 122) {
            return $false
        }
        $files = @(Get-ChildItem -LiteralPath (Join-Path $destination 'Patches') -Filter '*.wav' -File |
            Sort-Object Name)
        if ($files.Count -ne 122) { return $false }
        for ($index = 0; $index -lt 122; ++$index) {
            $entry = @($manifest.patches)[$index]
            if ($files[$index].Name -cne ('Patch {0:D3}.wav' -f $index) -or
                [string] $entry.name -cne $files[$index].Name -or
                [int64] $entry.length -ne $files[$index].Length -or
                [string] $entry.sha256 -cne (Get-FileHash -LiteralPath $files[$index].FullName -Algorithm SHA256).Hash) {
                return $false
            }
        }
        return $true
    }
    catch { return $false }
}

$null = Get-RegularFile $sourceManifestPath 'Authentic cache manifest'
$null = Get-RegularFile $sourceCatalogPath 'Authentic patch catalogue'
$sourceFiles = @(Get-ChildItem -LiteralPath $sourcePatches -Filter '*.wav' -File | Sort-Object Name)
if ($sourceFiles.Count -ne 122) {
    throw "Authentic cache must contain exactly 122 WAV files; found $($sourceFiles.Count)."
}
$sourceManifestHash = (Get-FileHash -LiteralPath $sourceManifestPath -Algorithm SHA256).Hash
if (-not $Force -and (Test-DerivedCache $sourceManifestHash)) {
    Write-Output "Derived cache is current: $destination"
    return
}

if ([string]::IsNullOrWhiteSpace($UpscalerPath)) {
    $candidate = Join-Path $artifactRoot 'build\RedCorridorMoodX\Release\RedCorridorCacheUpscaler.exe'
    if (Test-Path -LiteralPath $candidate -PathType Leaf) {
        $UpscalerPath = $candidate
    }
    else {
        $command = Get-Command RedCorridorCacheUpscaler.exe -CommandType Application -ErrorAction SilentlyContinue |
            Select-Object -First 1
        if ($null -ne $command) { $UpscalerPath = $command.Source }
    }
}
if ([string]::IsNullOrWhiteSpace($UpscalerPath)) {
    throw 'RedCorridorCacheUpscaler.exe was not found. Build it or pass -UpscalerPath.'
}
$UpscalerPath = [System.IO.Path]::GetFullPath($UpscalerPath)
$upscaler = Get-RegularFile $UpscalerPath 'Cache upscaler'

New-Item -ItemType Directory -Path $cacheRoot -Force | Out-Null
$stage = Join-Path $cacheRoot ('Derived-44k.incoming-' + [guid]::NewGuid().ToString('N'))
$backup = $null
$published = $false
try {
    $stagePatches = Join-Path $stage 'Patches'
    New-Item -ItemType Directory -Path $stagePatches -Force | Out-Null
    & $upscaler.FullName $sourcePatches $stagePatches
    if ($LASTEXITCODE -ne 0) {
        throw "Cache upscaler failed with exit code $LASTEXITCODE."
    }
    Copy-Item -LiteralPath $sourceCatalogPath -Destination (Join-Path $stage 'patch-catalog.json')
    $derivedFiles = @(Get-ChildItem -LiteralPath $stagePatches -Filter '*.wav' -File | Sort-Object Name)
    if ($derivedFiles.Count -ne 122) {
        throw "Derived cache contains $($derivedFiles.Count) WAV files instead of 122."
    }
    $entries = @($derivedFiles | ForEach-Object {
        [ordered]@{ name = $_.Name; length = $_.Length; sha256 = (Get-FileHash -LiteralPath $_.FullName -Algorithm SHA256).Hash }
    })
    $manifest = [ordered]@{
        schemaVersion = 1
        product = 'Red Corridor MooD-X'
        mode = 'transparent-bandlimited-4x'
        description = 'Deterministic 4x windowed-sinc interpolation. No neural synthesis and no recovered information above the 11.025 kHz source Nyquist limit.'
        generatedAtUtc = [DateTime]::UtcNow.ToString('o')
        sampleRate = 44100
        bitsPerSample = 24
        sourceFrameScale = 4
        sourceCacheManifestSha256 = $sourceManifestHash
        generator = [ordered]@{ name = $upscaler.Name; sha256 = (Get-FileHash -LiteralPath $upscaler.FullName -Algorithm SHA256).Hash }
        patchCount = 122
        patches = $entries
        ownership = 'user-derived-local-cache-not-owned-by-msi'
    }
    $utf8 = New-Object System.Text.UTF8Encoding($false)
    [System.IO.File]::WriteAllText((Join-Path $stage 'derived-cache-manifest.json'),
        ($manifest | ConvertTo-Json -Depth 6) + [Environment]::NewLine, $utf8)

    if (Test-Path -LiteralPath $destination) {
        $backup = Join-Path $cacheRoot ('Derived-44k.backup-' + [guid]::NewGuid().ToString('N'))
        Move-Item -LiteralPath $destination -Destination $backup
    }
    Move-Item -LiteralPath $stage -Destination $destination
    $published = $true
    if (-not (Test-DerivedCache $sourceManifestHash)) {
        throw 'Published derived cache failed verification.'
    }
    if ($null -ne $backup) { Remove-SafeTree $backup; $backup = $null }
}
catch {
    if ($published) { Remove-SafeTree $destination }
    if ($null -ne $backup -and (Test-Path -LiteralPath $backup) -and -not (Test-Path -LiteralPath $destination)) {
        Move-Item -LiteralPath $backup -Destination $destination
        $backup = $null
    }
    throw
}
finally {
    if (Test-Path -LiteralPath $stage) { Remove-SafeTree $stage }
}

Write-Output "Prepared transparent 44.1 kHz / 24-bit derived cache: $destination"
Write-Output 'This cache adds playback headroom, not reconstructed high-frequency detail.'
