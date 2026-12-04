[CmdletBinding()]
param(
    [ValidateSet('Debug', 'Release')]
    [string] $Configuration = 'Release',

    [string] $BuildDirectory,

    [string] $Version,

    [switch] $SkipPluginBuild,

    [switch] $AcknowledgeWixOsmf
)

Set-StrictMode -Version Latest
$ErrorActionPreference = 'Stop'

$repoRoot = [System.IO.Path]::GetFullPath((Join-Path $PSScriptRoot '..'))
. (Join-Path $PSScriptRoot 'MooDXProject.ps1')
$artifactRoot = Get-MooDXArtifactRoot $repoRoot

if (-not $AcknowledgeWixOsmf) {
    throw @'
WiX 6 participates in the Open Source Maintenance Fee program. Organizations
over the program's annual-revenue threshold must sponsor WiX; WiX 6 has no
built-in EULA acceptance flag. Review https://docs.firegiant.com/wix/osmf/ and
re-run with -AcknowledgeWixOsmf only after confirming the applicable terms.
'@
}

if ($Configuration -cne 'Release') {
    throw 'The MSI packages Release VST3 and standalone payloads only. Build Debug binaries directly; do not publish them through this installer.'
}

function Get-MsiFileNames([string] $PackagePath) {
    $installer = $null
    $database = $null
    $view = $null
    $record = $null
    $names = New-Object System.Collections.Generic.List[string]
    try {
        $installer = New-Object -ComObject WindowsInstaller.Installer
        $database = $installer.OpenDatabase($PackagePath, 0)
        $view = $database.OpenView('SELECT `FileName` FROM `File`')
        $null = $view.Execute()
        while ($null -ne ($record = $view.Fetch())) {
            $encodedName = [string] $record.StringData(1)
            $names.Add(($encodedName -split '\|')[-1])
            if ([System.Runtime.InteropServices.Marshal]::IsComObject($record)) {
                $null = [System.Runtime.InteropServices.Marshal]::FinalReleaseComObject($record)
            }
            $record = $null
        }
        return @($names)
    }
    finally {
        if ($null -ne $view) {
            try { $null = $view.Close() } catch {}
        }
        foreach ($comObject in @($record, $view, $database, $installer)) {
            if ($null -ne $comObject -and [System.Runtime.InteropServices.Marshal]::IsComObject($comObject)) {
                $null = [System.Runtime.InteropServices.Marshal]::FinalReleaseComObject($comObject)
            }
        }
    }
}

function Publish-FileAtomically([string] $Source, [string] $Destination) {
    if (Test-Path -LiteralPath $Destination) {
        $destinationItem = Get-Item -LiteralPath $Destination -Force
        if ($destinationItem.PSIsContainer -or
            (($destinationItem.Attributes -band [System.IO.FileAttributes]::ReparsePoint) -ne 0)) {
            throw "Atomic publish destination is not a regular file: $Destination"
        }
        $displaced = $Destination + '.previous-' + [guid]::NewGuid().ToString('N')
        if (Test-Path -LiteralPath $displaced) {
            throw "Atomic publish displacement path unexpectedly exists: $displaced"
        }
        try {
            [System.IO.File]::Replace($Source, $Destination, $displaced, $true)
        }
        finally {
            if (Test-Path -LiteralPath $displaced -PathType Leaf) {
                try {
                    Remove-Item -LiteralPath $displaced -Force
                }
                catch {
                    Write-Warning "Published the new file but could not remove displaced file: $displaced"
                }
            }
        }
    }
    else {
        [System.IO.File]::Move($Source, $Destination)
    }
}

$operationMutex = New-Object System.Threading.Mutex($false, 'Global\Gehenna2035.RedCorridorMoodX.BuildDeploy')
$operationMutexAcquired = $false
try {
    try {
        $operationMutexAcquired = $operationMutex.WaitOne(0)
    }
    catch [System.Threading.AbandonedMutexException] {
        $operationMutexAcquired = $true
    }
    if (-not $operationMutexAcquired) {
        throw 'Another Red Corridor MooD-X build or deployment is already running.'
    }

if ([string]::IsNullOrWhiteSpace($BuildDirectory)) {
    $BuildDirectory = Join-Path $artifactRoot 'build\RedCorridorMoodX'
}
$BuildDirectory = [System.IO.Path]::GetFullPath($BuildDirectory)

$Version = Get-MooDXProductVersion $Version
$pluginProductName = "Red Corridor MooD-X v$Version"

if (-not $SkipPluginBuild) {
    $cmakeCache = Join-Path $BuildDirectory 'CMakeCache.txt'
    if (-not (Test-Path -LiteralPath $cmakeCache -PathType Leaf)) {
        throw "CMake build directory is not configured: $BuildDirectory"
    }

    & cmake --build $BuildDirectory --config $Configuration
    if ($LASTEXITCODE -ne 0) {
        throw "The $Configuration plug-in build failed with exit code $LASTEXITCODE."
    }

    & ctest --test-dir $BuildDirectory -C $Configuration --output-on-failure
    if ($LASTEXITCODE -ne 0) {
        throw "The $Configuration test run failed with exit code $LASTEXITCODE."
    }
}

$bundle = Join-Path $BuildDirectory "RedCorridorMoodX_artefacts\$Configuration\VST3\$pluginProductName.vst3"
$binary = Join-Path $bundle "Contents\x86_64-win\$pluginProductName.vst3"
$moduleInfo = Join-Path $bundle 'Contents\Resources\moduleinfo.json'
$standalone = Join-Path $BuildDirectory "RedCorridorMoodX_artefacts\$Configuration\Standalone\$pluginProductName.exe"
$standaloneDirectory = Split-Path -Parent $standalone

foreach ($required in @($binary, $moduleInfo, $standalone)) {
    if (-not (Test-Path -LiteralPath $required -PathType Leaf)) {
        throw "Required VST3 payload is missing: $required"
    }
}

$moduleInfoText = Get-Content -LiteralPath $moduleInfo -Raw
$moduleVersions = @([regex]::Matches($moduleInfoText, '"Version"\s*:\s*"([^"]+)"') |
    ForEach-Object { $_.Groups[1].Value })
if ($moduleVersions.Count -lt 1 -or @($moduleVersions | Where-Object { $_ -cne $Version }).Count -ne 0) {
    throw "VST3 moduleinfo versions do not all match MSI version '$Version': $($moduleVersions -join ', ')"
}

$forbiddenAssetExtensions = @(
    '.chd', '.iso', '.bin', '.img', '.wmd', '.lcd', '.vag', '.sf2',
    '.sfz', '.wav', '.aif', '.aiff', '.flac', '.ogg', '.it', '.xm',
    '.s3m', '.mod'
)
$embeddedAssets = @(Get-ChildItem -LiteralPath $bundle -Recurse -File -ErrorAction Stop |
    Where-Object { $forbiddenAssetExtensions -contains $_.Extension.ToLowerInvariant() })
if ($embeddedAssets.Count -ne 0) {
    throw "Refusing to package sample or disc-image assets inside the VST3 bundle: $($embeddedAssets.FullName -join ', ')"
}

$installerProject = Join-Path $repoRoot 'installer\RedCorridorMoodX.Installer.wixproj'
& dotnet build $installerProject `
    --configuration Release `
    --nologo `
    "-p:ProductVersion=$Version" `
    "-p:PluginProductName=$pluginProductName" `
    "-p:Vst3Bundle=$bundle" `
    "-p:StandaloneDirectory=$standaloneDirectory"
if ($LASTEXITCODE -ne 0) {
    throw "WiX MSI build failed with exit code $LASTEXITCODE."
}

$builtMsi = Join-Path $repoRoot "installer\bin\Release\Red-Corridor-MooD-X-$Version-win64.msi"
if (-not (Test-Path -LiteralPath $builtMsi -PathType Leaf)) {
    throw "WiX reported success but the expected MSI was not found: $builtMsi"
}

$expectedMsiFiles = @('LICENSE.txt', 'README.txt', "$pluginProductName.exe", "$pluginProductName.vst3", 'moduleinfo.json') | Sort-Object
$actualMsiFiles = @(Get-MsiFileNames $builtMsi | Sort-Object)
if (($actualMsiFiles | ConvertTo-Json -Compress) -cne ($expectedMsiFiles | ConvertTo-Json -Compress)) {
    throw "MSI payload is not the exact allowlist. Expected '$($expectedMsiFiles -join ', ')'; found '$($actualMsiFiles -join ', ')'."
}

$artifactDirectory = Join-Path $artifactRoot 'installer'
New-Item -ItemType Directory -Path $artifactDirectory -Force | Out-Null
$artifactMsi = Join-Path $artifactDirectory (Split-Path -Leaf $builtMsi)
$artifactMsiTemp = Join-Path $artifactDirectory ((Split-Path -Leaf $artifactMsi) + '.incoming-' + [guid]::NewGuid().ToString('N'))
try {
    Copy-Item -LiteralPath $builtMsi -Destination $artifactMsiTemp
    $builtMsiHash = (Get-FileHash -LiteralPath $builtMsi -Algorithm SHA256).Hash
    $copiedMsiHash = (Get-FileHash -LiteralPath $artifactMsiTemp -Algorithm SHA256).Hash
    if ($copiedMsiHash -cne $builtMsiHash) {
        throw 'The copied MSI failed SHA-256 verification before publication.'
    }
    Publish-FileAtomically $artifactMsiTemp $artifactMsi
}
finally {
    if (Test-Path -LiteralPath $artifactMsiTemp -PathType Leaf) {
        Remove-Item -LiteralPath $artifactMsiTemp -Force
    }
}

$pluginHash = (Get-FileHash -LiteralPath $binary -Algorithm SHA256).Hash
$standaloneHash = (Get-FileHash -LiteralPath $standalone -Algorithm SHA256).Hash
$msiHash = (Get-FileHash -LiteralPath $artifactMsi -Algorithm SHA256).Hash
$assetPath = Join-Path $env:LOCALAPPDATA 'Gehenna2035\Red Corridor MooD-X\Assets\doom.chd'
$manifestPath = Join-Path $artifactDirectory 'build-manifest.json'
$manifestTemp = Join-Path $artifactDirectory ('build-manifest.json.incoming-' + [guid]::NewGuid().ToString('N'))
$manifestJson = [ordered]@{
    schemaVersion = 1
    product = 'Red Corridor MooD-X'
    version = $Version
    configuration = $Configuration
    builtAtUtc = [DateTime]::UtcNow.ToString('o')
    vst3BinarySha256 = $pluginHash
    standaloneBinarySha256 = $standaloneHash
    msiSha256 = $msiHash
    msi = $artifactMsi
    persistentDoomImage = $assetPath
    retailMediaIncluded = $false
} | ConvertTo-Json

$utf8NoBom = New-Object System.Text.UTF8Encoding($false)
try {
    [System.IO.File]::WriteAllText($manifestTemp, $manifestJson, $utf8NoBom)
    Publish-FileAtomically $manifestTemp $manifestPath
}
finally {
    if (Test-Path -LiteralPath $manifestTemp -PathType Leaf) {
        Remove-Item -LiteralPath $manifestTemp -Force
    }
}

Write-Output "MSI: $artifactMsi"
Write-Output "MSI SHA-256: $msiHash"
Write-Output "VST3 binary SHA-256: $pluginHash"
Write-Output "Standalone binary SHA-256: $standaloneHash"
Write-Output "Persistent CHD slot: $assetPath"
}
finally {
    if ($operationMutexAcquired) {
        $operationMutex.ReleaseMutex()
    }
    $operationMutex.Dispose()
}
