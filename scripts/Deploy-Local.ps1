[CmdletBinding()]
param(
    [string] $MsiPath,

    [string] $DoomImage,

    [string] $ChdmanPath,

    [string] $PsxdmhPath,

    [string] $SevenZipPath,

    [switch] $ReplaceAsset,

    [switch] $SkipBuild,

    [switch] $AcknowledgeWixOsmf,

    [switch] $SkipSampleCache,

    [switch] $Quiet,

    [string] $BuildDirectory
)

Set-StrictMode -Version Latest
$ErrorActionPreference = 'Stop'

$repoRoot = [System.IO.Path]::GetFullPath((Join-Path $PSScriptRoot '..'))
. (Join-Path $PSScriptRoot 'MooDXProject.ps1')
$artifactRoot = Get-MooDXArtifactRoot $repoRoot
$assetDirectory = Join-Path $env:LOCALAPPDATA 'Gehenna2035\Red Corridor MooD-X\Assets'
$assetPath = Join-Path $assetDirectory 'doom.chd'
$sidecarPath = Join-Path $assetDirectory 'doom.chd.json'
$installedVst3Root = Join-Path $env:LOCALAPPDATA 'Programs\Common\VST3'
$installedStandaloneRoot = Join-Path $env:LOCALAPPDATA 'Programs\Gehenna2035\Red Corridor MooD-X'
$installedStartMenuRoot = Join-Path $env:APPDATA 'Microsoft\Windows\Start Menu\Programs\Gehenna2035\Red Corridor MooD-X'
$logDirectory = Join-Path $artifactRoot 'installer-logs'
$expectedUpgradeCode = '{820CA1A3-E5C8-4EBD-880A-DED5D5790EB9}'

function Assert-AudioProcessesClosed {
    $busy = @(Get-Process Cubase, Cubase14, Cubase15, vstscanner, vstscannermaster, 'Red Corridor MooD-X*' -ErrorAction SilentlyContinue)
    if ($busy.Count -ne 0) {
        throw "Close Cubase, known VST scanners, and the standalone app before deployment: $($busy.Name -join ', ')"
    }
}

function Get-RegularFile([string] $Path, [string] $Description) {
    if (-not (Test-Path -LiteralPath $Path)) {
        throw "$Description does not exist: $Path"
    }

    $item = Get-Item -LiteralPath $Path -Force
    if (-not ($item -is [System.IO.FileInfo]) -or
        (($item.Attributes -band [System.IO.FileAttributes]::ReparsePoint) -ne 0)) {
        throw "$Description must be a regular, non-reparse file: $Path"
    }
    return $item
}

function Assert-RegularFileIfExists([string] $Path, [string] $Description) {
    if (Test-Path -LiteralPath $Path) {
        $null = Get-RegularFile $Path $Description
    }
}

function Assert-SafeDirectoryIfExists([string] $Path, [string] $Description) {
    if (Test-Path -LiteralPath $Path) {
        $item = Get-Item -LiteralPath $Path -Force
        if (-not ($item -is [System.IO.DirectoryInfo]) -or
            (($item.Attributes -band [System.IO.FileAttributes]::ReparsePoint) -ne 0)) {
            throw "$Description must be a regular, non-reparse directory: $Path"
        }
    }
}

function Assert-PathAbsent([string] $Path, [string] $Description) {
    if (Test-Path -LiteralPath $Path) {
        throw "$Description unexpectedly already exists: $Path"
    }
}

function Get-FileFingerprint([string] $Path) {
    $file = Get-RegularFile $Path 'Fingerprint target'
    return [ordered]@{
        Length = $file.Length
        Sha256 = (Get-FileHash -LiteralPath $Path -Algorithm SHA256).Hash
        CreationTimeUtc = $file.CreationTimeUtc.ToString('o')
        LastWriteTimeUtc = $file.LastWriteTimeUtc.ToString('o')
    }
}

function Test-FingerprintsEqual($Left, $Right) {
    return (($Left | ConvertTo-Json -Compress) -ceq ($Right | ConvertTo-Json -Compress))
}

function Get-MsiProperty([string] $PackagePath, [string] $PropertyName) {
    $installer = $null
    $database = $null
    $view = $null
    $record = $null
    try {
        $grave = [char] 96
        $query = 'SELECT ' + $grave + 'Value' + $grave +
            ' FROM ' + $grave + 'Property' + $grave +
            ' WHERE ' + $grave + 'Property' + $grave + "='$PropertyName'"
        $installer = New-Object -ComObject WindowsInstaller.Installer
        $database = $installer.OpenDatabase($PackagePath, 0)
        $view = $database.OpenView($query)
        $null = $view.Execute()
        $record = $view.Fetch()
        if ($null -eq $record) {
            throw "MSI property '$PropertyName' is missing."
        }
        return ([string] $record.StringData(1)).Trim()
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

function Get-MsiProductState([string] $ProductCode) {
    $installer = $null
    try {
        $installer = New-Object -ComObject WindowsInstaller.Installer
        return [int] $installer.ProductState($ProductCode)
    }
    finally {
        if ($null -ne $installer -and [System.Runtime.InteropServices.Marshal]::IsComObject($installer)) {
            $null = [System.Runtime.InteropServices.Marshal]::FinalReleaseComObject($installer)
        }
    }
}

function Read-ChdHeader([string] $Path) {
    $headerBytes = [byte[]]::new(8)
    $stream = [System.IO.File]::OpenRead($Path)
    try {
        $read = 0
        while ($read -lt $headerBytes.Length) {
            $count = $stream.Read($headerBytes, $read, $headerBytes.Length - $read)
            if ($count -eq 0) {
                throw "Selected file is too short to be a CHD image: $Path"
            }
            $read += $count
        }
    }
    finally {
        $stream.Dispose()
    }
    return [System.Text.Encoding]::ASCII.GetString($headerBytes)
}

function Resolve-Chdman([string] $ExplicitPath) {
    if (-not [string]::IsNullOrWhiteSpace($ExplicitPath)) {
        $resolved = [System.IO.Path]::GetFullPath($ExplicitPath)
        $null = Get-RegularFile $resolved 'Explicit chdman executable'
        return $resolved
    }

    $repoCandidate = Join-Path $artifactRoot 'tools\mame0288\expanded\chdman.exe'
    if (Test-Path -LiteralPath $repoCandidate) {
        $null = Get-RegularFile $repoCandidate 'Repository-local chdman executable'
        return $repoCandidate
    }

    $command = Get-Command chdman.exe -CommandType Application -ErrorAction SilentlyContinue | Select-Object -First 1
    if ($null -eq $command) {
        $command = Get-Command chdman -CommandType Application -ErrorAction SilentlyContinue | Select-Object -First 1
    }
    if ($null -ne $command) {
        $resolved = [System.IO.Path]::GetFullPath([string] $command.Source)
        $null = Get-RegularFile $resolved 'PATH chdman executable'
        return $resolved
    }
    return $null
}

function Invoke-ChdmanReadOnly([string] $Executable, [string] $Command, [string] $ImagePath) {
    if ($Command -notin @('info', 'verify')) {
        throw "Unsupported read-only chdman command: $Command"
    }

    $rawOutput = @()
    $exitCode = $null
    $previousErrorActionPreference = $ErrorActionPreference
    try {
        $ErrorActionPreference = 'Continue'
        $rawOutput = @(& $Executable $Command '--input' $ImagePath 2>&1)
        $exitCode = $LASTEXITCODE
    }
    finally {
        $ErrorActionPreference = $previousErrorActionPreference
    }

    if ($null -eq $exitCode) {
        throw "chdman '$Command' did not return a native exit code."
    }

    $lines = @($rawOutput | ForEach-Object { $_.ToString() })
    return [pscustomobject]@{
        ExitCode = [int] $exitCode
        Lines = $lines
        Text = (($lines -join [Environment]::NewLine) -replace [char] 13, '')
    }
}

function Get-RegexValue([string] $Text, [string] $Pattern) {
    $match = [regex]::Match($Text, $Pattern)
    if ($match.Success) {
        return $match.Groups['value'].Value
    }
    return $null
}

function Convert-ToUtcIsoTimestamp($Value) {
    if ($Value -is [DateTime]) {
        return ([DateTime] $Value).ToUniversalTime().ToString('o')
    }
    if ($Value -is [DateTimeOffset]) {
        return ([DateTimeOffset] $Value).ToUniversalTime().ToString('o')
    }

    $parsed = [DateTimeOffset]::MinValue
    $styles = [System.Globalization.DateTimeStyles]::AssumeUniversal -bor
        [System.Globalization.DateTimeStyles]::AdjustToUniversal
    if ([DateTimeOffset]::TryParse(
            [string] $Value,
            [System.Globalization.CultureInfo]::InvariantCulture,
            $styles,
            [ref] $parsed)) {
        return $parsed.ToString('o')
    }
    return [string] $Value
}

function Get-ChdValidation([string] $ImagePath, [string] $ExplicitChdmanPath) {
    $checkedAtUtc = [DateTime]::UtcNow.ToString('o')
    $chdman = Resolve-Chdman $ExplicitChdmanPath
    if ($null -eq $chdman) {
        return [ordered]@{
            status = 'limited'
            method = 'chd-header-and-file-sha256'
            checkedAtUtc = $checkedAtUtc
            containerIntegrity = 'not-verified'
            discLayout = 'not-inspected'
            identityLimitation = 'Only the CHD magic and file fingerprint were checked; game title, region, and revision were not verified.'
        }
    }

    Write-Verbose "Validating CHD with read-only chdman: $chdman"
    $info = Invoke-ChdmanReadOnly $chdman 'info' $ImagePath
    if ($info.ExitCode -ne 0) {
        throw "chdman info rejected the selected CHD with exit code $($info.ExitCode): $($info.Lines -join ' | ')"
    }
    $verify = Invoke-ChdmanReadOnly $chdman 'verify' $ImagePath
    if ($verify.ExitCode -ne 0) {
        throw "chdman verify rejected the selected CHD with exit code $($verify.ExitCode): $($verify.Lines -join ' | ')"
    }

    $trackPattern = '(?im)\bTRACK:\s*(?<number>\d+)\s+TYPE:\s*(?<type>[A-Z0-9_]+)(?:\s+SUBTYPE:\s*(?<subtype>[A-Z0-9_]+))?(?:\s+FRAMES:\s*(?<frames>\d+))?(?:\s+PREGAP:\s*(?<pregap>\d+))?'
    $tracks = @(
        foreach ($match in [regex]::Matches($info.Text, $trackPattern)) {
            [ordered]@{
                number = [int] $match.Groups['number'].Value
                type = $match.Groups['type'].Value
                subtype = $match.Groups['subtype'].Value
                frames = if ($match.Groups['frames'].Success) { [int64] $match.Groups['frames'].Value } else { $null }
                pregap = if ($match.Groups['pregap'].Success) { [int64] $match.Groups['pregap'].Value } else { $null }
            }
        }
    )
    if ($tracks.Count -eq 0) {
        throw 'The integrity-verified CHD has no parseable CD track metadata.'
    }

    $trackOne = @($tracks | Where-Object { $_.number -eq 1 } | Select-Object -First 1)
    if ($trackOne.Count -eq 0 -or $trackOne[0].type -notmatch '^MODE2(?:_|$)') {
        throw 'The CHD is not recognised as a likely PlayStation Mode 2 CD layout.'
    }

    $toolVersion = Get-RegexValue $info.Text '(?im)^chdman\s+-\s+MAME.*?manager\s+(?<value>\d+(?:\.\d+)+)'
    $formatVersion = Get-RegexValue $info.Text '(?im)^\s*File Version:\s*(?<value>\d+)\s*$'
    $sha1 = Get-RegexValue $info.Text '(?im)^\s*SHA1:\s*(?<value>[0-9a-f]{40})\s*$'
    $dataSha1 = Get-RegexValue $info.Text '(?im)^\s*Data SHA1:\s*(?<value>[0-9a-f]{40})\s*$'
    $audioTrackCount = @($tracks | Where-Object { $_.type -ceq 'AUDIO' }).Count
    $mode2TrackCount = @($tracks | Where-Object { $_.type -match '^MODE2(?:_|$)' }).Count

    return [ordered]@{
        status = 'container-integrity-verified'
        method = 'mame-chdman-info-and-verify'
        checkedAtUtc = $checkedAtUtc
        tool = [ordered]@{
            name = 'chdman'
            version = $toolVersion
            sha256 = (Get-FileHash -LiteralPath $chdman -Algorithm SHA256).Hash
        }
        container = [ordered]@{
            formatVersion = if ($null -ne $formatVersion) { [int] $formatVersion } else { $null }
            sha1 = $sha1
            dataSha1 = $dataSha1
            integrity = 'verified'
        }
        disc = [ordered]@{
            layoutAssessment = if ($audioTrackCount -gt 0) { 'likely-playstation-mode2-mixed-mode-cd' } else { 'likely-playstation-mode2-cd' }
            trackCount = $tracks.Count
            mode2TrackCount = $mode2TrackCount
            audioTrackCount = $audioTrackCount
            tracks = $tracks
        }
        identityLimitation = 'Container integrity and a PlayStation-like disc layout do not establish game title, region, or revision.'
    }
}

function Publish-FileAtomically([string] $Source, [string] $Destination) {
    if (Test-Path -LiteralPath $Destination) {
        $null = Get-RegularFile $Destination 'Atomic publish destination'
        $displaced = $Destination + '.previous-' + [guid]::NewGuid().ToString('N')
        Assert-PathAbsent $displaced 'Atomic publish displacement path'
        try {
            [System.IO.File]::Replace($Source, $Destination, $displaced, $true)
        }
        finally {
            if (Test-Path -LiteralPath $displaced) {
                try {
                    $null = Get-RegularFile $displaced 'Atomic publish displacement file'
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

function Write-JsonAtomically($Document, [string] $Path) {
    $directory = Split-Path -Parent $Path
    Assert-SafeDirectoryIfExists $directory 'JSON destination directory'
    $temp = Join-Path $directory ((Split-Path -Leaf $Path) + '.incoming-' + [guid]::NewGuid().ToString('N'))
    Assert-PathAbsent $temp 'JSON temporary path'
    $utf8NoBom = New-Object System.Text.UTF8Encoding($false)
    try {
        $json = $Document | ConvertTo-Json -Depth 8
        [System.IO.File]::WriteAllText($temp, $json, $utf8NoBom)
        Publish-FileAtomically $temp $Path
    }
    finally {
        if (Test-Path -LiteralPath $temp) {
            $tempItem = Get-Item -LiteralPath $temp -Force
            if ($tempItem -is [System.IO.FileInfo] -and
                (($tempItem.Attributes -band [System.IO.FileAttributes]::ReparsePoint) -eq 0)) {
                Remove-Item -LiteralPath $temp -Force
            }
        }
    }
}

function Invoke-CubasePluginScan([string] $BundlePath) {
    $scanner = 'C:\Program Files\Steinberg\Cubase 15\Components\vstscanner.exe'
    if (-not (Test-Path -LiteralPath $scanner -PathType Leaf)) {
        Write-Verbose 'Cubase 15 VST scanner was not found; the installed bundle scan was skipped.'
        return
    }

    $previousErrorActionPreference = $ErrorActionPreference
    try {
        $ErrorActionPreference = 'Continue'
        $scannerOutput = @(& $scanner -p $BundlePath -timeout 60 -hostName 'Cubase 15' -continueOnInvalidSignature 2>&1)
        $scannerExitCode = [int] $LASTEXITCODE
    }
    finally {
        $ErrorActionPreference = $previousErrorActionPreference
    }
    if ($scannerExitCode -ne 0) {
        $scannerMessage = $scannerOutput -join [Environment]::NewLine
        throw "Cubase 15 rejected the installed VST3 bundle with scanner exit code $scannerExitCode.$([Environment]::NewLine)$scannerMessage"
    }
    Write-Verbose ($scannerOutput -join [Environment]::NewLine)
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

    New-Item -ItemType Directory -Path $logDirectory -Force | Out-Null
    Assert-SafeDirectoryIfExists $assetDirectory 'Persistent asset directory'
    Assert-RegularFileIfExists $assetPath 'Persistent doom.chd slot'
    Assert-RegularFileIfExists $sidecarPath 'Persistent provenance sidecar'
    Assert-AudioProcessesClosed

    if ($ReplaceAsset -and [string]::IsNullOrWhiteSpace($DoomImage)) {
        throw '-ReplaceAsset requires -DoomImage.'
    }

    $assetBefore = $null
    $sidecarBefore = $null
    if (Test-Path -LiteralPath $assetPath) {
        $assetBefore = Get-FileFingerprint $assetPath
    }
    if (Test-Path -LiteralPath $sidecarPath) {
        $sidecarBefore = Get-FileFingerprint $sidecarPath
    }

    $sourceHash = $null
    $sourceLength = $null
    $chdValidation = $null
    $requiresAssetCopy = $false
    $replacingExistingAsset = $false
    if (-not [string]::IsNullOrWhiteSpace($DoomImage)) {
        $DoomImage = [System.IO.Path]::GetFullPath($DoomImage)
        $sourceFile = Get-RegularFile $DoomImage 'Selected Doom image'
        if ([System.IO.Path]::GetExtension($DoomImage) -ine '.chd') {
            throw 'The persistent asset slot currently accepts CHD images only.'
        }
        if ((Read-ChdHeader $DoomImage) -cne 'MComprHD') {
            throw "Selected file does not have a CHD header: $DoomImage"
        }

        $sourceHash = (Get-FileHash -LiteralPath $DoomImage -Algorithm SHA256).Hash
        $sourceLength = $sourceFile.Length
        $chdValidation = Get-ChdValidation $DoomImage $ChdmanPath

        if ($null -eq $assetBefore) {
            $requiresAssetCopy = $true
        }
        elseif ($assetBefore.Sha256 -ceq $sourceHash) {
            Write-Output 'The selected CHD already occupies the persistent asset slot.'
        }
        elseif (-not $ReplaceAsset) {
            throw "A different doom.chd already exists at $assetPath. It was preserved. Re-run with -ReplaceAsset to make timestamped CHD and provenance backups before replacement."
        }
        else {
            $requiresAssetCopy = $true
            $replacingExistingAsset = $true
        }
    }

    if (-not $SkipBuild) {
        & (Join-Path $PSScriptRoot 'Build-Installer.ps1') -BuildDirectory $BuildDirectory `
            -AcknowledgeWixOsmf:$AcknowledgeWixOsmf
    }

    if ([string]::IsNullOrWhiteSpace($MsiPath)) {
        $sourceVersion = Get-MooDXProductVersion
        $MsiPath = Join-Path $artifactRoot "installer\Red-Corridor-MooD-X-$sourceVersion-win64.msi"
    }
    $MsiPath = [System.IO.Path]::GetFullPath($MsiPath)
    $null = Get-RegularFile $MsiPath 'MSI package'

    $productName = Get-MsiProperty $MsiPath 'ProductName'
    $upgradeCode = Get-MsiProperty $MsiPath 'UpgradeCode'
    $productCode = Get-MsiProperty $MsiPath 'ProductCode'
    $productVersion = Get-MsiProperty $MsiPath 'ProductVersion'
    $pluginProductName = "Red Corridor MooD-X v$productVersion"
    $installedBundle = Join-Path $installedVst3Root "$pluginProductName.vst3"
    $installedBinary = Join-Path $installedBundle "Contents\x86_64-win\$pluginProductName.vst3"
    $installedStandalone = Join-Path $installedStandaloneRoot "$pluginProductName.exe"
    $installedStartMenuShortcut = Join-Path $installedStartMenuRoot "$pluginProductName.lnk"
    if ($productName -cne 'Red Corridor MooD-X' -or $upgradeCode -cne $expectedUpgradeCode) {
        throw "Refusing to install an unrelated MSI: '$productName' / '$upgradeCode'."
    }
    Assert-SafeDirectoryIfExists $installedBundle 'Installed VST3 bundle'

    $buildManifestPath = Join-Path $artifactRoot 'installer\build-manifest.json'
    $null = Get-RegularFile $buildManifestPath 'Installer build manifest'
    $buildManifest = Get-Content -LiteralPath $buildManifestPath -Raw | ConvertFrom-Json
    $requiredProperties = @(
        'schemaVersion', 'product', 'version', 'configuration', 'msi',
        'msiSha256', 'vst3BinarySha256', 'standaloneBinarySha256', 'retailMediaIncluded'
    )
    foreach ($property in $requiredProperties) {
        if ($buildManifest.PSObject.Properties.Name -notcontains $property) {
            throw "Build manifest is missing '$property'."
        }
    }

    if ([int] $buildManifest.schemaVersion -ne 1 -or
        [string] $buildManifest.product -cne 'Red Corridor MooD-X' -or
        [string] $buildManifest.version -cne $productVersion -or
        [string] $buildManifest.configuration -cne 'Release' -or
        [bool] $buildManifest.retailMediaIncluded) {
        throw 'The build manifest does not describe this Release MSI or claims to include retail media.'
    }

    $actualMsiHash = (Get-FileHash -LiteralPath $MsiPath -Algorithm SHA256).Hash
    if ($actualMsiHash -cne [string] $buildManifest.msiSha256) {
        throw 'The selected MSI does not match the fail-closed build manifest. Rebuild it or restore the matching manifest.'
    }
    $expectedPluginHash = [string] $buildManifest.vst3BinarySha256
    $expectedStandaloneHash = [string] $buildManifest.standaloneBinarySha256

    # A build or CHD verification may have taken long enough for a host to start.
    Assert-AudioProcessesClosed

    $timestamp = [DateTime]::UtcNow.ToString('yyyyMMdd-HHmmss-fff')
    $logPath = Join-Path $logDirectory "install-$timestamp.log"
    if ($MsiPath.Contains('"') -or $logPath.Contains('"')) {
        throw 'MSI and log paths may not contain a double-quote character.'
    }
    $msiArgumentString = '/i "' + $MsiPath + '" /norestart /L*V "' + $logPath + '"'
    $exactProductState = Get-MsiProductState $productCode
    if ($exactProductState -in @(3, 4, 5)) {
        # The 'a' flag is intentional: this private redeploy path must restore
        # even a missing/corrupt versioned DLL whose MSI version equals source.
        $msiArgumentString += ' REINSTALL=ALL REINSTALLMODE=vamus'
        Write-Verbose "Exact ProductCode is installed (state $exactProductState); forcing a complete repair."
    }
    if ($Quiet) {
        $msiArgumentString += ' /qn'
    }

    $msiexec = Join-Path $env:SystemRoot 'System32\msiexec.exe'
    $msiProcess = Start-Process -FilePath $msiexec -ArgumentList $msiArgumentString -Wait -PassThru
    $msiExitCode = [int] $msiProcess.ExitCode
    if ($msiExitCode -notin @(0, 1641, 3010)) {
        throw "MSI installation failed with exit code $msiExitCode. See $logPath"
    }

    if ($null -ne $assetBefore) {
        Assert-RegularFileIfExists $assetPath 'Persistent doom.chd slot after MSI deployment'
        if (-not (Test-Path -LiteralPath $assetPath)) {
            throw 'MSI deployment removed the persistent doom.chd asset.'
        }
        $assetAfterInstall = Get-FileFingerprint $assetPath
        if (-not (Test-FingerprintsEqual $assetBefore $assetAfterInstall)) {
            throw 'MSI deployment changed the persistent doom.chd asset.'
        }
    }
    elseif (Test-Path -LiteralPath $assetPath) {
        throw 'MSI deployment unexpectedly created doom.chd.'
    }

    if ($null -ne $sidecarBefore) {
        Assert-RegularFileIfExists $sidecarPath 'Provenance sidecar after MSI deployment'
        if (-not (Test-Path -LiteralPath $sidecarPath)) {
            throw 'MSI deployment removed the user-owned provenance sidecar.'
        }
        $sidecarAfterInstall = Get-FileFingerprint $sidecarPath
        if (-not (Test-FingerprintsEqual $sidecarBefore $sidecarAfterInstall)) {
            throw 'MSI deployment changed the user-owned provenance sidecar.'
        }
    }
    elseif (Test-Path -LiteralPath $sidecarPath) {
        throw 'MSI deployment unexpectedly created a provenance sidecar.'
    }

    if ($msiExitCode -in @(1641, 3010)) {
        Write-Warning "Windows Installer completed with restart-required exit code $msiExitCode. CHD attachment and Cubase scanning were deferred until after restart."
        Write-Output "Persistent CHD slot: $assetPath"
        Write-Output "MSI log: $logPath"
        return
    }

    Assert-SafeDirectoryIfExists $installedBundle 'Installed VST3 bundle after MSI deployment'
    $null = Get-RegularFile $installedBinary 'Installed VST3 binary'
    $installedHash = (Get-FileHash -LiteralPath $installedBinary -Algorithm SHA256).Hash
    if ($installedHash -cne $expectedPluginHash) {
        throw 'The installed VST3 binary does not match the MSI build manifest.'
    }
    $null = Get-RegularFile $installedStandalone 'Installed standalone binary'
    if ((Get-FileHash -LiteralPath $installedStandalone -Algorithm SHA256).Hash -cne $expectedStandaloneHash) {
        throw 'The installed standalone binary does not match the MSI build manifest.'
    }
    $null = Get-RegularFile $installedStartMenuShortcut 'Installed Start Menu shortcut'

    $discImageExtensions = @('.chd', '.iso', '.bin', '.img')
    $unexpectedDiscImages = @(Get-ChildItem -LiteralPath $installedBundle -Recurse -File |
        Where-Object { $discImageExtensions -contains $_.Extension.ToLowerInvariant() })
    if ($unexpectedDiscImages.Count -ne 0) {
        throw 'A disc image was unexpectedly found inside the installed VST3 bundle.'
    }

    $sidecarDocument = $null
    if (-not [string]::IsNullOrWhiteSpace($DoomImage)) {
        $nowUtc = [DateTime]::UtcNow.ToString('o')
        $firstAttachedAtUtc = $nowUtc
        $originalSourcePath = $DoomImage
        if (-not $requiresAssetCopy -and $null -ne $sidecarBefore) {
            try {
                $existingSidecar = Get-Content -LiteralPath $sidecarPath -Raw | ConvertFrom-Json
            }
            catch {
                throw "The existing provenance sidecar is not valid JSON and was preserved: $sidecarPath"
            }
            if ($existingSidecar.PSObject.Properties.Name -contains 'firstAttachedAtUtc') {
                $firstAttachedAtUtc = Convert-ToUtcIsoTimestamp $existingSidecar.firstAttachedAtUtc
            }
            elseif ($existingSidecar.PSObject.Properties.Name -contains 'attachedAtUtc') {
                $firstAttachedAtUtc = Convert-ToUtcIsoTimestamp $existingSidecar.attachedAtUtc
            }
            if ($existingSidecar.PSObject.Properties.Name -contains 'originalSourcePath') {
                $originalSourcePath = [string] $existingSidecar.originalSourcePath
            }
            elseif ($existingSidecar.PSObject.Properties.Name -contains 'sourcePath') {
                $originalSourcePath = [string] $existingSidecar.sourcePath
            }
        }

        $sidecarDocument = [ordered]@{
            schemaVersion = 2
            assetRole = 'user-attached-disc-image'
            file = 'doom.chd'
            length = $sourceLength
            sha256 = $sourceHash
            declaredIdentity = [ordered]@{
                title = 'Doom'
                platform = 'Sony PlayStation'
                assertedBy = 'user-selection'
                verificationStatus = 'not-verified-by-importer'
            }
            firstAttachedAtUtc = $firstAttachedAtUtc
            lastValidatedAtUtc = $nowUtc
            originalSourcePath = $originalSourcePath
            validation = $chdValidation
            preservationReferences = @(
                [ordered]@{
                    uri = 'https://archive.org/details/doom_playstation'
                    relationship = 'context-only-not-source-provenance'
                }
            )
            ownedByInstaller = $false
        }
    }

    if ($requiresAssetCopy) {
        if ($replacingExistingAsset) {
            $null = Get-RegularFile $assetPath 'Existing CHD before replacement'
            $currentAsset = Get-FileFingerprint $assetPath
            if (-not (Test-FingerprintsEqual $assetBefore $currentAsset)) {
                throw 'The existing CHD changed after preflight; replacement was cancelled.'
            }
        }
        elseif (Test-Path -LiteralPath $assetPath) {
            throw 'An object appeared in the persistent CHD slot after preflight; copy was cancelled.'
        }

        New-Item -ItemType Directory -Path $assetDirectory -Force | Out-Null
        Assert-SafeDirectoryIfExists $assetDirectory 'Persistent asset directory after creation'
        $operationId = [guid]::NewGuid().ToString('N')
        $incomingPath = Join-Path $assetDirectory "doom.incoming-$operationId.chd"
        $backupPath = $null
        $backupSidecarPath = $null
        $assetInstalled = $false
        Assert-PathAbsent $incomingPath 'CHD incoming path'

        try {
            Copy-Item -LiteralPath $DoomImage -Destination $incomingPath
            $incomingFile = Get-RegularFile $incomingPath 'Copied CHD'
            $copiedHash = (Get-FileHash -LiteralPath $incomingPath -Algorithm SHA256).Hash
            if ($incomingFile.Length -ne $sourceLength -or $copiedHash -cne $sourceHash) {
                throw 'CHD copy verification failed.'
            }

            if ($replacingExistingAsset) {
                $backupPath = Join-Path $assetDirectory "doom.backup-$timestamp-$operationId.chd"
                $backupSidecarPath = "$backupPath.json"
                Assert-PathAbsent $backupPath 'CHD backup path'
                Assert-PathAbsent $backupSidecarPath 'CHD provenance backup path'
                if (Test-Path -LiteralPath $sidecarPath) {
                    Copy-Item -LiteralPath $sidecarPath -Destination $backupSidecarPath
                    $backupSidecar = Get-FileFingerprint $backupSidecarPath
                    if ($backupSidecar.Length -ne $sidecarBefore.Length -or
                        $backupSidecar.Sha256 -cne $sidecarBefore.Sha256) {
                        throw 'Provenance sidecar backup verification failed.'
                    }
                }
                [System.IO.File]::Replace($incomingPath, $assetPath, $backupPath, $true)
            }
            else {
                [System.IO.File]::Move($incomingPath, $assetPath)
            }
            $assetInstalled = $true

            $installedAsset = Get-FileFingerprint $assetPath
            if ($installedAsset.Length -ne $sourceLength -or $installedAsset.Sha256 -cne $sourceHash) {
                throw 'The persistent CHD failed post-publication verification.'
            }

            Write-JsonAtomically $sidecarDocument $sidecarPath
        }
        catch {
            $originalError = $_
            try {
                if (Test-Path -LiteralPath $incomingPath) {
                    $null = Get-RegularFile $incomingPath 'Failed CHD incoming file'
                    Remove-Item -LiteralPath $incomingPath -Force
                }

                if ($replacingExistingAsset -and $assetInstalled -and $null -ne $backupPath -and (Test-Path -LiteralPath $backupPath)) {
                    $null = Get-RegularFile $backupPath 'CHD rollback backup'
                    if (Test-Path -LiteralPath $assetPath) {
                        $null = Get-RegularFile $assetPath 'Failed replacement CHD'
                        $failedPath = Join-Path $assetDirectory "doom.failed-$timestamp-$operationId.chd"
                        Assert-PathAbsent $failedPath 'Failed replacement quarantine path'
                        [System.IO.File]::Replace($backupPath, $assetPath, $failedPath, $true)
                        Remove-Item -LiteralPath $failedPath -Force
                    }
                    else {
                        [System.IO.File]::Move($backupPath, $assetPath)
                    }
                }
                elseif (-not $replacingExistingAsset -and $assetInstalled -and (Test-Path -LiteralPath $assetPath)) {
                    $null = Get-RegularFile $assetPath 'Failed newly attached CHD'
                    Remove-Item -LiteralPath $assetPath -Force
                }

                if ($null -ne $backupSidecarPath -and (Test-Path -LiteralPath $backupSidecarPath)) {
                    $null = Get-RegularFile $backupSidecarPath 'Failed provenance backup'
                    Remove-Item -LiteralPath $backupSidecarPath -Force
                }
            }
            catch {
                throw "CHD attachment failed and rollback also failed. Original error: $($originalError.Exception.Message). Rollback error: $($_.Exception.Message)"
            }
            throw $originalError
        }

        if ($null -ne $backupPath) {
            Write-Output "Previous CHD preserved as: $backupPath"
            if ($null -ne $backupSidecarPath -and (Test-Path -LiteralPath $backupSidecarPath)) {
                Write-Output "Previous provenance preserved as: $backupSidecarPath"
            }
        }
    }
    elseif (-not [string]::IsNullOrWhiteSpace($DoomImage)) {
        $currentAsset = Get-FileFingerprint $assetPath
        if ($currentAsset.Length -ne $sourceLength -or $currentAsset.Sha256 -cne $sourceHash) {
            throw 'The persistent CHD changed after validation; provenance update was cancelled.'
        }
        Write-JsonAtomically $sidecarDocument $sidecarPath
    }

    if ($null -ne $chdValidation) {
        Write-Output "CHD validation: $($chdValidation.status) ($($chdValidation.method))"
    }

    $cacheDirectory = Join-Path $assetDirectory 'Cache'
    if (-not $SkipSampleCache -and (Test-Path -LiteralPath $assetPath -PathType Leaf)) {
        $prepareParameters = @{
            DoomImage = $assetPath
            AssetDirectory = $assetDirectory
        }
        if (-not [string]::IsNullOrWhiteSpace($ChdmanPath)) {
            $prepareParameters.ChdmanPath = $ChdmanPath
        }
        if (-not [string]::IsNullOrWhiteSpace($PsxdmhPath)) {
            $prepareParameters.PsxdmhPath = $PsxdmhPath
        }
        if (-not [string]::IsNullOrWhiteSpace($SevenZipPath)) {
            $prepareParameters.SevenZipPath = $SevenZipPath
        }

        try {
            & (Join-Path $PSScriptRoot 'Prepare-Doom-Sample-Cache.ps1') @prepareParameters
        }
        catch {
            if (-not [string]::IsNullOrWhiteSpace($DoomImage)) {
                throw "The VST3 was installed, but preparing the required Doom patch cache failed: $($_.Exception.Message)"
            }
            Write-Warning "Patch-cache preparation failed; the installed plug-in will remain safely disabled: $($_.Exception.Message)"
        }
    }
    elseif ($SkipSampleCache) {
        Write-Warning 'Patch-cache preparation was explicitly skipped. The plug-in will be silent unless a current cache already exists.'
    }
    else {
        Write-Warning "No Doom CHD is attached at $assetPath. The plug-in is installed and will remain safely disabled."
    }

    # Scan after asset/cache publication so this validates the same state Cubase
    # will see on first load, including the safe-disabled state when media is absent.
    Assert-AudioProcessesClosed
    Invoke-CubasePluginScan $installedBundle

    Write-Output "Installed VST3: $installedBundle"
    Write-Output "Installed standalone: $installedStandalone"
    Write-Output "Persistent CHD slot: $assetPath"
    Write-Output "Local patch cache: $cacheDirectory"
    Write-Output "MSI log: $logPath"
}
finally {
    if ($operationMutexAcquired) {
        $operationMutex.ReleaseMutex()
    }
    $operationMutex.Dispose()
}
