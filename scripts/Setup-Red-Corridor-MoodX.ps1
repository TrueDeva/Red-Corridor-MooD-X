[CmdletBinding()]
param(
    [string] $MsiPath,
    [string] $DoomImage,
    [string] $ChdmanPath,
    [string] $PsxdmhPath,
    [string] $SevenZipPath,
    [string] $UpscalerPath,
    [switch] $AcceptTerms,
    [switch] $CopyImage,
    [switch] $ReplaceAsset,
    [switch] $InstallWithoutAssets,
    [switch] $SkipDerivedCache,
    [switch] $Quiet
)

Set-StrictMode -Version Latest
$ErrorActionPreference = 'Stop'

$repoRoot = [System.IO.Path]::GetFullPath((Join-Path $PSScriptRoot '..'))
. (Join-Path $PSScriptRoot 'MooDXProject.ps1')
$assetDirectory = Join-Path $env:LOCALAPPDATA 'Gehenna2035\Red Corridor MooD-X\Assets'
$stableImage = Join-Path $assetDirectory 'doom.chd'
$logPath = Join-Path $env:TEMP ('Red-Corridor-MooD-X-setup-' +
    [DateTime]::UtcNow.ToString('yyyyMMdd-HHmmss') + '.log')
$archiveUrl = 'https://archive.org/details/doom_playstation'
$repositoryUrl = 'https://github.com/TrueDeva/Red-Corridor-MooD-X'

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

function Read-ChdHeader([string] $Path) {
    $bytes = [byte[]]::new(8)
    $stream = [System.IO.File]::OpenRead($Path)
    try {
        if ($stream.Read($bytes, 0, $bytes.Length) -ne $bytes.Length) { return '' }
    }
    finally { $stream.Dispose() }
    return [System.Text.Encoding]::ASCII.GetString($bytes)
}

function Show-Message([string] $Text, [string] $Title,
                      [System.Windows.Forms.MessageBoxButtons] $Buttons,
                      [System.Windows.Forms.MessageBoxIcon] $Icon,
                      [System.Windows.Forms.MessageBoxDefaultButton] $DefaultButton) {
    return [System.Windows.Forms.MessageBox]::Show($Text, $Title, $Buttons, $Icon, $DefaultButton)
}

function Resolve-PackagedTool([string] $Explicit, [string] $Name) {
    if (-not [string]::IsNullOrWhiteSpace($Explicit)) { return $Explicit }
    foreach ($candidate in @(
        (Join-Path $PSScriptRoot $Name),
        (Join-Path (Split-Path $PSScriptRoot -Parent) ('Tools\' + $Name)))) {
        if (Test-Path -LiteralPath $candidate -PathType Leaf) { return $candidate }
    }
    $cursor = Get-Item -LiteralPath $PSScriptRoot
    while ($null -ne $cursor) {
        $relative = switch ($Name) {
            'chdman.exe' { 'tools\mame0288\expanded\chdman.exe' }
            'psxdmh.exe' { 'tools\psxdmh\source\psxdmh-master\visual_studio\x64\Release\psxdmh.exe' }
            'RedCorridorCacheUpscaler.exe' { 'build\RedCorridorMoodX\Release\RedCorridorCacheUpscaler.exe' }
            default { $null }
        }
        if ($null -ne $relative) {
            $candidate = Join-Path (Get-MooDXArtifactRoot $cursor.FullName) $relative
            if (Test-Path -LiteralPath $candidate -PathType Leaf) { return $candidate }
        }
        $cursor = $cursor.Parent
    }
    return $null
}

$interactive = -not $Quiet
if ($interactive) {
    Add-Type -AssemblyName System.Windows.Forms
    [System.Windows.Forms.Application]::EnableVisualStyles()
}

if (-not $AcceptTerms) {
    if (-not $interactive) {
        throw 'Silent setup requires -AcceptTerms.'
    }
    $terms = @'
RED CORRIDOR MooD-X MEDIA NOTICE

MooD-X and its original artwork are licensed under GNU AGPL version 3 only
(AGPL-3.0-only). See LICENSE in the ZIP or LICENSE.txt by the standalone app.
Third-party components retain their own notices. This setup contains no Doom
disc image, WMD/LCD bank, extracted game sample, or converted soundtrack.

You must supply media you are legally entitled to use. Extraction, preservation,
and private research rights vary by jurisdiction. Generated caches remain local,
are not owned by the MSI, and must not be redistributed as part of this package.

Select Yes to accept and continue.
'@
    if ((Show-Message $terms 'Red Corridor MooD-X - Media notice' YesNo Information Button2) -ne 'Yes') {
        throw 'Setup terms were not accepted.'
    }
    $AcceptTerms = $true
}

if ($interactive) {
    $notice = @"
PRESERVATION WORKFLOW

MooD-X reconstructs a local research cache from your own PlayStation Doom CHD.
The preservation reference is:
$archiveUrl

Setup prefers a file named doom.chd beside this launcher. If it is absent, you
can locate the image manually. The plug-in remains safely silent if you continue
without media or if preparation cannot complete.
"@
    $null = Show-Message $notice 'Red Corridor MooD-X - Preservation notice' OK Information Button1
}

if ([string]::IsNullOrWhiteSpace($MsiPath)) {
    if (Test-Path -LiteralPath (Join-Path $repoRoot 'CMakeLists.txt') -PathType Leaf) {
        $sourceVersion = Get-MooDXProductVersion
        $artifactRoot = Get-MooDXArtifactRoot $repoRoot
        $MsiPath = Join-Path $artifactRoot "installer\Red-Corridor-MooD-X-$sourceVersion-win64.msi"
    }
    else {
        $msi = @(Get-ChildItem -LiteralPath $repoRoot -Filter 'Red-Corridor-MooD-X-*-win64.msi' -File)
        if ($msi.Count -ne 1) {
            throw 'Expected one Red Corridor MooD-X MSI beside setup. Pass -MsiPath to select another MSI.'
        }
        $MsiPath = $msi[0].FullName
    }
}
$MsiPath = [System.IO.Path]::GetFullPath($MsiPath)
$null = Get-RegularFile $MsiPath 'MSI package'

if ([string]::IsNullOrWhiteSpace($DoomImage)) {
    $adjacent = Join-Path (Split-Path $MsiPath -Parent) 'doom.chd'
    if (Test-Path -LiteralPath $adjacent -PathType Leaf) {
        $DoomImage = $adjacent
        if ($interactive) {
            $useAdjacent = Show-Message "Found doom.chd beside the installer.`n`nUse it to prepare both local caches?" `
                'Red Corridor MooD-X - Source found' YesNo Question Button1
            if ($useAdjacent -ne 'Yes') { $DoomImage = $null }
        }
    }
}

if ([string]::IsNullOrWhiteSpace($DoomImage) -and -not $InstallWithoutAssets) {
    if (-not $interactive) {
        throw 'Silent setup requires -DoomImage, an adjacent doom.chd, or -InstallWithoutAssets.'
    }
    $choose = Show-Message `
        "The instrument needs a locally generated cache to make sound.`n`nLocate your doom.chd now?" `
        'Red Corridor MooD-X - Source required' YesNo Warning Button1
    if ($choose -eq 'Yes') {
        $dialog = New-Object System.Windows.Forms.OpenFileDialog
        $dialog.Title = 'Locate your PlayStation Doom CHD'
        $dialog.Filter = 'CHD disc images (*.chd)|*.chd'
        $dialog.CheckFileExists = $true
        if ($dialog.ShowDialog() -eq 'OK') { $DoomImage = $dialog.FileName }
    }
    if ([string]::IsNullOrWhiteSpace($DoomImage)) {
        $continue = Show-Message `
            "Continue with plug-in installation only?`n`nMooD-X will load safely but remain silent until a cache is prepared." `
            'Red Corridor MooD-X - Install disabled instrument' YesNo Warning Button2
        if ($continue -ne 'Yes') { throw 'Setup cancelled because no source image was selected.' }
        $InstallWithoutAssets = $true
    }
}

if (-not [string]::IsNullOrWhiteSpace($DoomImage)) {
    $DoomImage = [System.IO.Path]::GetFullPath($DoomImage)
    $null = Get-RegularFile $DoomImage 'Doom CHD image'
    if ([System.IO.Path]::GetExtension($DoomImage) -ine '.chd' -or
        (Read-ChdHeader $DoomImage) -cne 'MComprHD') {
        throw 'The selected file is not a readable CHD image.'
    }
    if ($interactive -and -not $PSBoundParameters.ContainsKey('CopyImage')) {
        $copyNotice = @"
Keep a verified copy in the stable research asset folder?

$stableImage

Recommended for reproducible cache rebuilding. It is not required during normal
plug-in playback after both caches exist, and uninstall will never remove it.
"@
        $CopyImage = (Show-Message $copyNotice 'Red Corridor MooD-X - Preserve source' YesNo Question Button1) -eq 'Yes'
    }
    if ($interactive -and -not $SkipDerivedCache) {
        $upscaleNotice = @'
Setup will prepare two local caches:

AUTHENTIC — 11.025 kHz / 16-bit decoded source, used by default.
DERIVED — 44.1 kHz / 24-bit deterministic windowed-sinc interpolation, opt-in.

The derived cache is not AI restoration and does not recreate frequencies absent
from the source. Neural restoration remains a research gate because it can alter
transients, loop seams, phase, and even low-band content.
'@
        $null = Show-Message $upscaleNotice 'Red Corridor MooD-X - Upscale cache notice' OK Information Button1
    }
}

$arguments = @('/i', "`"$MsiPath`"", '/qn', '/norestart', '/L*V', "`"$logPath`"")
$process = $null
for ($attempt = 1; $attempt -le 6; ++$attempt) {
    $process = Start-Process -FilePath (Join-Path $env:SystemRoot 'System32\msiexec.exe') `
        -ArgumentList $arguments -Wait -PassThru -WindowStyle Hidden
    if ($process.ExitCode -ne 1618 -or $attempt -eq 6) { break }
    Start-Sleep -Seconds 2
}
if ($process.ExitCode -notin @(0, 1641, 3010)) {
    throw "MSI installation failed with exit code $($process.ExitCode). See $logPath"
}

$cachePrepared = $false
if (-not [string]::IsNullOrWhiteSpace($DoomImage)) {
    New-Item -ItemType Directory -Path $assetDirectory -Force | Out-Null
    if ($CopyImage) {
        if (Test-Path -LiteralPath $stableImage -PathType Leaf) {
            $same = (Get-FileHash -LiteralPath $stableImage -Algorithm SHA256).Hash -ceq
                (Get-FileHash -LiteralPath $DoomImage -Algorithm SHA256).Hash
            if (-not $same -and -not $ReplaceAsset) {
                if (-not $interactive) { throw 'A different stable doom.chd exists; use -ReplaceAsset.' }
                $ReplaceAsset = (Show-Message `
                    'A different stable doom.chd already exists. Back it up and replace it?' `
                    'Red Corridor MooD-X - Preserve existing source' YesNo Warning Button2) -eq 'Yes'
                if (-not $ReplaceAsset) { $CopyImage = $false }
            }
            if ($CopyImage -and -not $same) {
                $backup = $stableImage + '.backup-' + [DateTime]::UtcNow.ToString('yyyyMMdd-HHmmss')
                Move-Item -LiteralPath $stableImage -Destination $backup
            }
        }
        if ($CopyImage -and -not (Test-Path -LiteralPath $stableImage -PathType Leaf)) {
            Copy-Item -LiteralPath $DoomImage -Destination $stableImage
            if ((Get-FileHash -LiteralPath $stableImage -Algorithm SHA256).Hash -cne
                (Get-FileHash -LiteralPath $DoomImage -Algorithm SHA256).Hash) {
                throw 'Stable CHD copy failed SHA-256 verification.'
            }
        }
    }

    $ChdmanPath = Resolve-PackagedTool $ChdmanPath 'chdman.exe'
    $PsxdmhPath = Resolve-PackagedTool $PsxdmhPath 'psxdmh.exe'
    $SevenZipPath = Resolve-PackagedTool $SevenZipPath '7z.exe'
    $UpscalerPath = Resolve-PackagedTool $UpscalerPath 'RedCorridorCacheUpscaler.exe'
    $prepare = @{ DoomImage = $DoomImage; AssetDirectory = $assetDirectory }
    if ($ChdmanPath) { $prepare.ChdmanPath = $ChdmanPath }
    if ($PsxdmhPath) { $prepare.PsxdmhPath = $PsxdmhPath }
    if ($SevenZipPath) { $prepare.SevenZipPath = $SevenZipPath }
    & (Join-Path $PSScriptRoot 'Prepare-Doom-Sample-Cache.ps1') @prepare
    if (-not $SkipDerivedCache) {
        $derive = @{ AssetDirectory = $assetDirectory }
        if ($UpscalerPath) { $derive.UpscalerPath = $UpscalerPath }
        & (Join-Path $PSScriptRoot 'Prepare-Derived-Sample-Cache.ps1') @derive
    }
    $cachePrepared = $true
}

if ($interactive) {
    $result = if ($cachePrepared) {
        "Installation complete. Authentic and opt-in derived caches are ready.`n`n" +
        'Yes: open preservation reference   No: open project repository   Cancel: close'
    } else {
        "Plug-in installation complete. No sample cache was prepared; MooD-X will remain safely silent.`n`n" +
        'Yes: open preservation reference   No: open project repository   Cancel: close'
    }
    switch (Show-Message $result 'Red Corridor MooD-X - Complete' YesNoCancel Information Button3) {
        'Yes' { Start-Process $archiveUrl }
        'No' { Start-Process $repositoryUrl }
    }
}

Write-Output "MSI installed. Log: $logPath"
Write-Output "Cache prepared: $cachePrepared"
Write-Output "Stable source copy: $($CopyImage -and (Test-Path -LiteralPath $stableImage -PathType Leaf))"
