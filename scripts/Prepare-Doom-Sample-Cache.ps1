[CmdletBinding()]
param(
    [Parameter(Mandatory)]
    [string] $DoomImage,

    [string] $AssetDirectory,

    [string] $ChdmanPath,

    [string] $PsxdmhPath,

    [string] $SevenZipPath,

    [switch] $Force
)

Set-StrictMode -Version Latest
$ErrorActionPreference = 'Stop'

$repoRoot = [System.IO.Path]::GetFullPath((Join-Path $PSScriptRoot '..'))
. (Join-Path $PSScriptRoot 'MooDXProject.ps1')
$artifactRoot = Get-MooDXArtifactRoot $repoRoot
if ([string]::IsNullOrWhiteSpace($AssetDirectory)) {
    $AssetDirectory = Join-Path $env:LOCALAPPDATA 'Gehenna2035\Red Corridor MooD-X\Assets'
}
$AssetDirectory = [System.IO.Path]::GetFullPath($AssetDirectory)
$cacheDirectory = Join-Path $AssetDirectory 'Cache'
$cacheManifestPath = Join-Path $cacheDirectory 'cache-manifest.json'
$patchCatalogPath = Join-Path $cacheDirectory 'patch-catalog.json'

# Human-readable sequence/cue names are factual labels retained from the
# psxdmh reconstructed-source project. Numeric song, track, instrument, patch,
# ADSR and VAG-loop relationships are parsed from the selected disc below.
$sfxSequenceNames = @(
    'Silence',
    'Shotgun Load',
    'Punch',
    'Item Respawn',
    'Fireball Launch (Unused)',
    'Barrel Explosion',
    'Lost Soul Death',
    'Pistol Fire',
    'Shotgun Fire',
    'Plasma Fire',
    'BFG9000 Fire',
    'Chainsaw Raise',
    'Chainsaw Idle',
    'Chainsaw Full Power',
    'Chainsaw Hit',
    'Rocket Launcher Fire',
    'BFG9000 Explosion',
    'Platform Start',
    'Platform Stop',
    'Door Open',
    'Door Close',
    'Stone Move',
    'Switch Normal',
    'Switch Exit',
    'Item Pick Up',
    'Weapon Pick Up',
    'Player Oof',
    'Teleport',
    'Player Grunt',
    'Super Shotgun Fire',
    'Super Shotgun Open',
    'Super Shotgun Load',
    'Super Shotgun Close',
    'Player Pain',
    'Player Death',
    'Slop',
    'Zombieman Alert 1',
    'Zombieman Alert 2',
    'Zombieman Alert 3',
    'Zombieman Death 1',
    'Zombieman Death 2',
    'Zombieman Death 3',
    'Zombieman Active',
    'Zombieman Pain',
    'Demon Pain',
    'Demon Active',
    'Imp Attack',
    'Imp Alert 1',
    'Imp Alert 2',
    'Imp Death 1',
    'Imp Death 2',
    'Imp Active',
    'Demon Alert',
    'Demon Attack',
    'Demon Death',
    'Baron Of Hell Alert',
    'Baron Of Hell Death',
    'Cacodemon Alert',
    'Cacodemon Death',
    'Lost Soul Attack',
    'Lost Soul Death',
    'Hell Knight Alert',
    'Hell Knight Death',
    'Pain Elemental Alert',
    'Pain Elemental Pain',
    'Pain Elemental Death',
    'Arachnotron Alert',
    'Arachnotron Death',
    'Arachnotron Active',
    'Arachnotron Walk',
    'Mancubus Attack',
    'Mancubus Alert',
    'Mancubus Pain',
    'Mancubus Death',
    'Fireball Launch',
    'Revenant Alert',
    'Revenant Death',
    'Revenant Active',
    'Revenant Attack',
    'Revenant Swing',
    'Revenant Punch',
    'Cyberdemon Alert',
    'Cyberdemon Death',
    'Cyberdemon Walk',
    'Spider Mastermind Walk',
    'Spider Mastermind Alert',
    'Spider Mastermind Death',
    'Blaze Door Open',
    'Blaze Door Close',
    'Get Power-Up'
)

$musicCueNames = @(
    'D01 Hangar',
    'D02 Plant',
    'D03 Toxin Refinery',
    'D04 Command Control',
    'D05 Phobos Lab',
    'D06 Central Processing',
    'D07 Computer Station',
    'D08 Phobos Anomaly',
    'D10 Containment Area',
    'D12 Deimos Lab',
    'D09 Deimos Anomaly',
    'D16 Hell Gate',
    'D21 Mt Erebus',
    'D22 Limbo',
    'D11 Refinery',
    'D17 Hell Keep',
    'D18 Pandemonium',
    'D20 Unholy Cathedral',
    'D13 Command Center',
    'D24 Hell Beneath'
)

if ($sfxSequenceNames.Count -ne 90 -or $musicCueNames.Count -ne 20) {
    throw 'Internal patch catalogue name tables are incomplete.'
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

function Assert-SafeDirectoryIfExists([string] $Path, [string] $Description) {
    if (Test-Path -LiteralPath $Path) {
        $item = Get-Item -LiteralPath $Path -Force
        if (-not ($item -is [System.IO.DirectoryInfo]) -or
            (($item.Attributes -band [System.IO.FileAttributes]::ReparsePoint) -ne 0)) {
            throw "$Description must be a regular, non-reparse directory: $Path"
        }
    }
}

function Resolve-Tool([string] $ExplicitPath, [string[]] $Candidates, [string] $CommandName,
                      [string] $Description) {
    if (-not [string]::IsNullOrWhiteSpace($ExplicitPath)) {
        $resolved = [System.IO.Path]::GetFullPath($ExplicitPath)
        $null = Get-RegularFile $resolved $Description
        return $resolved
    }

    foreach ($candidate in $Candidates) {
        if (-not [string]::IsNullOrWhiteSpace($candidate) -and (Test-Path -LiteralPath $candidate)) {
            $resolved = [System.IO.Path]::GetFullPath($candidate)
            $null = Get-RegularFile $resolved $Description
            return $resolved
        }
    }

    $command = Get-Command $CommandName -CommandType Application -ErrorAction SilentlyContinue |
        Select-Object -First 1
    if ($null -ne $command) {
        $resolved = [System.IO.Path]::GetFullPath([string] $command.Source)
        $null = Get-RegularFile $resolved $Description
        return $resolved
    }
    throw "$Description was not found. Supply its explicit path."
}

function Read-ChdHeader([string] $Path) {
    $bytes = New-Object byte[] 8
    $stream = [System.IO.File]::OpenRead($Path)
    try {
        $offset = 0
        while ($offset -lt $bytes.Length) {
            $read = $stream.Read($bytes, $offset, $bytes.Length - $offset)
            if ($read -le 0) {
                return ''
            }
            $offset += $read
        }
        return [System.Text.Encoding]::ASCII.GetString($bytes)
    }
    finally {
        $stream.Dispose()
    }
}

function Invoke-PsxdmhText([string] $Executable, [string[]] $Arguments,
                           [string] $Description) {
    $lines = @(& $Executable -Q @Arguments 2>&1)
    $exitCode = $LASTEXITCODE
    if ($exitCode -ne 0) {
        $tail = @($lines | Select-Object -Last 12) -join [Environment]::NewLine
        throw "$Description failed with exit code $exitCode.$([Environment]::NewLine)$tail"
    }
    return (@($lines | ForEach-Object { [string] $_ }) -join "`n")
}

function Get-RequiredMatch([string] $Text, [string] $Pattern, [string] $Description) {
    $match = [regex]::Match($Text, $Pattern)
    if (-not $match.Success) {
        throw "psxdmh output is missing $Description."
    }
    return $match
}

function Read-PsxdmhLoopMetadata([string] $DumpText) {
    $records = @{}
    $matches = [regex]::Matches(
        $DumpText,
        '(?ms)^Patch (?<index>\d+):\r?\n(?<body>.*?)(?=^Patch \d+:|\z)')

    foreach ($match in $matches) {
        $index = [int] $match.Groups['index'].Value
        if ($records.ContainsKey($index)) {
            throw "psxdmh dump-lcd contains duplicate patch $index."
        }
        $body = $match.Groups['body'].Value
        $lengthMatch = Get-RequiredMatch $body `
            'Length:\s+\d+ bytes,\s+(?<blocks>\d+) blocks' "block length for patch $index"
        $totalBlocks = [int] $lengthMatch.Groups['blocks'].Value
        $startMatch = [regex]::Match(
            $body,
            'Non-repeated start:\s+\d+ bytes,\s+(?<blocks>\d+) blocks')
        $repeatMatch = [regex]::Match(
            $body,
            'Repeat length:\s+\d+ bytes,\s+(?<blocks>\d+) blocks')

        if ($startMatch.Success -ne $repeatMatch.Success) {
            throw "psxdmh dump-lcd contains incomplete repeat metadata for patch $index."
        }

        $loopEnabled = $startMatch.Success
        $startFrame = 0
        $endFrameExclusive = 0
        if ($loopEnabled) {
            $startBlocks = [int] $startMatch.Groups['blocks'].Value
            $repeatBlocks = [int] $repeatMatch.Groups['blocks'].Value
            if ($startBlocks -lt 0 -or $repeatBlocks -le 0 -or
                ($startBlocks + $repeatBlocks) -gt $totalBlocks) {
                throw "psxdmh dump-lcd contains an invalid repeat range for patch $index."
            }
            # A PSX ADPCM sound unit is 16 bytes and decodes to 28 PCM frames.
            $startFrame = $startBlocks * 28
            $endFrameExclusive = ($startBlocks + $repeatBlocks) * 28
        }
        elseif ($body -notmatch 'No repeat\.') {
            throw "psxdmh dump-lcd does not classify repeat behavior for patch $index."
        }

        $records[$index] = [pscustomobject]@{
            TotalBlocks = $totalBlocks
            Enabled = $loopEnabled
            StartFrame = $startFrame
            EndFrameExclusive = $endFrameExclusive
        }
    }

    if ($records.Count -ne 122) {
        throw "Expected 122 patch records in psxdmh dump-lcd, found $($records.Count)."
    }
    for ($index = 0; $index -lt 122; ++$index) {
        if (-not $records.ContainsKey($index)) {
            throw "psxdmh dump-lcd is missing patch $index."
        }
    }
    return $records
}

function Read-PsxdmhWmdMetadata([string] $DumpText) {
    $zones = @()
    $instrumentMatches = [regex]::Matches(
        $DumpText,
        '(?ms)^  Instrument (?<instrument>\d+) \([^\r\n]+\):\r?\n' +
        '(?<body>.*?)(?=^  Instrument \d+ |^WMD contains \d+ songs:|\z)')

    foreach ($instrumentMatch in $instrumentMatches) {
        $instrumentId = [int] $instrumentMatch.Groups['instrument'].Value
        $zoneMatches = [regex]::Matches(
            $instrumentMatch.Groups['body'].Value,
            '(?ms)^    Sub-instrument (?<sub>\d+):\r?\n' +
            '(?<body>.*?)(?=^    Sub-instrument \d+:|\z)')
        if ($zoneMatches.Count -eq 0) {
            throw "psxdmh dump-wmd contains no zones for instrument $instrumentId."
        }

        foreach ($zoneMatch in $zoneMatches) {
            $body = $zoneMatch.Groups['body'].Value
            $notes = Get-RequiredMatch $body 'Notes:\s+(?<low>\d+)-(?<high>\d+)' `
                "note range for instrument $instrumentId"
            $patch = Get-RequiredMatch $body 'Patch:\s+(?<value>\d+)' `
                "patch for instrument $instrumentId"
            $volume = Get-RequiredMatch $body 'Volume:\s+(?<value>\d+)' `
                "volume for instrument $instrumentId"
            $tuning = Get-RequiredMatch $body 'Tuning:\s+(?<value>\d+)' `
                "tuning for instrument $instrumentId"
            $fineTuning = Get-RequiredMatch $body 'Fine tuning:\s+(?<value>-?\d+)' `
                "fine tuning for instrument $instrumentId"
            $pan = Get-RequiredMatch $body 'Pan:\s+(?<value>\d+)' `
                "pan for instrument $instrumentId"
            $flags = Get-RequiredMatch $body 'Flags:\s+\$(?<value>[0-9a-fA-F]+)' `
                "flags for instrument $instrumentId"
            $priority = Get-RequiredMatch $body 'Priority:\s+(?<value>\d+)' `
                "priority for instrument $instrumentId"
            $adsr = Get-RequiredMatch $body `
                'SPU registers \(ADS/SR\):\s+\$(?<ads>[0-9a-fA-F]+)\s+/\s+\$(?<sr>[0-9a-fA-F]+)' `
                "raw ADSR registers for instrument $instrumentId"

            $zones += [pscustomobject]@{
                InstrumentId = $instrumentId
                SubInstrumentIndex = [int] $zoneMatch.Groups['sub'].Value
                PatchIndex = [int] $patch.Groups['value'].Value
                NoteLow = [int] $notes.Groups['low'].Value
                NoteHigh = [int] $notes.Groups['high'].Value
                Volume = [int] $volume.Groups['value'].Value
                Tuning = [int] $tuning.Groups['value'].Value
                FineTuning = [int] $fineTuning.Groups['value'].Value
                Pan = [int] $pan.Groups['value'].Value
                Priority = [int] $priority.Groups['value'].Value
                FlagsHex = '0x' + $flags.Groups['value'].Value.ToUpperInvariant()
                AdsHex = '0x' + $adsr.Groups['ads'].Value.ToUpperInvariant()
                SrHex = '0x' + $adsr.Groups['sr'].Value.ToUpperInvariant()
            }
        }
    }

    if ($instrumentMatches.Count -ne 127) {
        throw "Expected 127 instruments in psxdmh dump-wmd, found $($instrumentMatches.Count)."
    }

    $songTracks = @()
    $songMatches = [regex]::Matches(
        $DumpText,
        '(?ms)^  Song (?<song>\d+) \([^\r\n]+\):\r?\n' +
        '(?<body>.*?)(?=^  Song \d+ |^Unknown bytes \(|\z)')
    foreach ($songMatch in $songMatches) {
        $songIndex = [int] $songMatch.Groups['song'].Value
        $trackMatches = [regex]::Matches(
            $songMatch.Groups['body'].Value,
            '(?ms)^    Track (?<track>\d+):\r?\n' +
            '(?<body>.*?)(?=^    Track \d+:|\z)')
        foreach ($trackMatch in $trackMatches) {
            $instrument = Get-RequiredMatch $trackMatch.Groups['body'].Value `
                'Instrument:\s+(?<value>\d+)' `
                "instrument for song $songIndex track $($trackMatch.Groups['track'].Value)"
            $songTracks += [pscustomobject]@{
                SongIndex = $songIndex
                TrackIndex = [int] $trackMatch.Groups['track'].Value
                InstrumentId = [int] $instrument.Groups['value'].Value
            }
        }
    }
    if ($songMatches.Count -ne 110 -or $songTracks.Count -lt 110) {
        throw "Expected 110 songs with tracks in psxdmh dump-wmd; found $($songMatches.Count) songs and $($songTracks.Count) tracks."
    }

    return [pscustomobject]@{
        Zones = @($zones)
        SongTracks = @($songTracks)
    }
}

function Get-SfxRole([string[]] $Names) {
    $joined = $Names -join ' '
    if ($joined -match 'Shotgun (Load|Open|Close)|Chainsaw Raise') {
        if ($joined -match 'Pick Up') {
            return 'Weapon handling or pickup'
        }
        return 'Weapon handling'
    }
    if ($joined -match 'Pick Up|Power-Up|Respawn') {
        return 'Item cue'
    }
    if ($joined -match 'Door|Platform|Stone Move|Switch|Teleport|Walk') {
        return 'World or movement effect'
    }
    if ($joined -match 'Fire|Attack|Explosion|Chainsaw|Punch|Swing|Hit') {
        return 'Combat effect'
    }
    if ($joined -match 'Alert|Pain|Death|Active|Oof|Grunt|Slop') {
        return 'Character or creature effect'
    }
    return 'Game sound effect'
}

function New-PatchCatalog([string] $LcdDumpText, [string] $WmdDumpText) {
    $loops = Read-PsxdmhLoopMetadata $LcdDumpText
    $wmd = Read-PsxdmhWmdMetadata $WmdDumpText
    $zonesByPatch = @{}
    $zonesByInstrument = @{}
    $usesByPatch = @{}
    for ($index = 0; $index -lt 122; ++$index) {
        $zonesByPatch[$index] = @()
        $usesByPatch[$index] = @()
    }

    foreach ($zone in $wmd.Zones) {
        if ($zone.PatchIndex -lt 0 -or $zone.PatchIndex -ge 122) {
            throw "WMD instrument $($zone.InstrumentId) references out-of-range patch $($zone.PatchIndex)."
        }
        $zonesByPatch[$zone.PatchIndex] += $zone
        if (-not $zonesByInstrument.ContainsKey($zone.InstrumentId)) {
            $zonesByInstrument[$zone.InstrumentId] = @()
        }
        $zonesByInstrument[$zone.InstrumentId] += $zone
    }

    foreach ($track in ($wmd.SongTracks | Sort-Object SongIndex,TrackIndex)) {
        if (-not $zonesByInstrument.ContainsKey($track.InstrumentId)) {
            throw "Song $($track.SongIndex) track $($track.TrackIndex) references missing instrument $($track.InstrumentId)."
        }
        $patches = @($zonesByInstrument[$track.InstrumentId] |
            Select-Object -ExpandProperty PatchIndex -Unique)
        foreach ($patch in $patches) {
            $usesByPatch[$patch] += [pscustomobject]@{
                SongIndex = $track.SongIndex
                TrackIndex = $track.TrackIndex
                InstrumentId = $track.InstrumentId
            }
        }
    }

    $entries = @()
    for ($patch = 0; $patch -lt 122; ++$patch) {
        $loop = $loops[$patch]
        $uses = @($usesByPatch[$patch] | Sort-Object SongIndex,TrackIndex,InstrumentId)
        $zones = @($zonesByPatch[$patch] | Sort-Object InstrumentId,SubInstrumentIndex)
        if ($uses.Count -eq 0 -or $zones.Count -eq 0) {
            throw "Patch $patch has no WMD usage or instrument-zone metadata."
        }

        $displayName = ''
        $role = ''
        $usage = ''
        if ($patch -lt 86) {
            $sfxUses = @($uses | Where-Object { $_.SongIndex -lt 90 })
            if ($sfxUses.Count -eq 0) {
                throw "SFX patch $patch has no SFX sequence usage."
            }
            $names = @($sfxUses | ForEach-Object { $sfxSequenceNames[$_.SongIndex] } |
                Select-Object -Unique)
            if ($names.Count -gt 1 -and $names -contains 'Silence') {
                $names = @($names | Where-Object { $_ -cne 'Silence' })
            }
            if ($names -contains 'Fireball Launch' -and
                $names -contains 'Fireball Launch (Unused)') {
                $displayName = 'Fireball Launch'
            }
            else {
                $displayName = $names -join ' / '
            }
            $role = Get-SfxRole $names
            $usageParts = @($sfxUses | ForEach-Object {
                "sequence $($_.SongIndex) $($sfxSequenceNames[$_.SongIndex])"
            })
            $usage = 'SFX ' + ($usageParts -join '; ')
        }
        else {
            $musicUses = @($uses | Where-Object { $_.SongIndex -ge 90 -and $_.SongIndex -le 109 })
            if ($musicUses.Count -eq 0) {
                throw "Music patch $patch has no music sequence usage."
            }
            $cueNames = @($musicUses | ForEach-Object {
                $musicCueNames[$_.SongIndex - 90]
            } | Select-Object -Unique)
            $trackNumbers = @($musicUses | Select-Object -ExpandProperty TrackIndex -Unique |
                Sort-Object | ForEach-Object { [int] $_ + 1 })
            if ($patch -eq 87) {
                $displayName = "$($cueNames[0]) - organ pad"
                $role = 'Organ pad (reconstructed-tool identification)'
            }
            elseif ($patch -eq 88) {
                $displayName = "$($cueNames[0]) - drums"
                $role = 'Percussion layer (reconstructed-tool identification)'
            }
            else {
                $trackLabel = 'Track ' + ($trackNumbers -join ' + ')
                if ($trackNumbers.Count -gt 1) {
                    $trackLabel = 'Tracks ' + ($trackNumbers -join ' + ')
                }
                $displayName = ($cueNames -join ' / ') + ' - ' + $trackLabel
                if ($loop.Enabled) {
                    $role = 'Looped music layer'
                }
                else {
                    $role = 'Unlooped music source'
                }
            }
            $usageParts = @($musicUses | ForEach-Object {
                $cue = $musicCueNames[$_.SongIndex - 90]
                "song $($_.SongIndex) $cue, track $($_.TrackIndex), instrument $($_.InstrumentId)"
            })
            $usage = 'Music ' + ($usageParts -join '; ')
        }

        $zoneEntries = @($zones | ForEach-Object {
            [ordered]@{
                instrumentId = $_.InstrumentId
                subInstrumentIndex = $_.SubInstrumentIndex
                noteLow = $_.NoteLow
                noteHigh = $_.NoteHigh
                volume = $_.Volume
                tuning = $_.Tuning
                fineTuning = $_.FineTuning
                pan = $_.Pan
                priority = $_.Priority
                flagsHex = $_.FlagsHex
                adsHex = $_.AdsHex
                srHex = $_.SrHex
            }
        })
        $instrumentIds = @($zones | Select-Object -ExpandProperty InstrumentId -Unique)

        $entries += [ordered]@{
            index = $patch
            displayName = $displayName
            role = $role
            category = $(if ($patch -lt 86) { 'SFX' } else { 'Music' })
            usage = $usage
            evidence = 'Reconstructed (local WMD/VAG metadata via independent psxdmh tool)'
            nativeLoop = [ordered]@{
                enabled = [bool] $loop.Enabled
                startFrame = [int] $loop.StartFrame
                endFrameExclusive = [int] $loop.EndFrameExclusive
            }
            instrumentIds = @($instrumentIds)
            wmdZones = @($zoneEntries)
        }
    }

    return [ordered]@{
        schemaVersion = 2
        patchCount = $entries.Count
        patches = @($entries)
    }
}

function Write-JsonAtomically([string] $Path, [object] $Value, [int] $Depth) {
    $directory = Split-Path -Parent $Path
    New-Item -ItemType Directory -Path $directory -Force | Out-Null
    $temporaryPath = Join-Path $directory (
        ([System.IO.Path]::GetFileName($Path)) + '.tmp-' + [guid]::NewGuid().ToString('N'))
    $utf8NoBom = New-Object System.Text.UTF8Encoding($false)
    try {
        $json = $Value | ConvertTo-Json -Depth $Depth
        [System.IO.File]::WriteAllText($temporaryPath, $json + [Environment]::NewLine, $utf8NoBom)
        Move-Item -LiteralPath $temporaryPath -Destination $Path
    }
    finally {
        if (Test-Path -LiteralPath $temporaryPath) {
            Remove-Item -LiteralPath $temporaryPath -Force
        }
    }
}

function Test-PatchCatalog([string] $Path) {
    try {
        $catalogFile = Get-RegularFile $Path 'Patch catalogue'
        $catalog = Get-Content -LiteralPath $catalogFile.FullName -Raw | ConvertFrom-Json
        if ($catalog.PSObject.Properties.Name -notcontains 'schemaVersion' -or
            [int] $catalog.schemaVersion -ne 2 -or
            $catalog.PSObject.Properties.Name -notcontains 'patchCount' -or
            [int] $catalog.patchCount -ne 122 -or
            $catalog.PSObject.Properties.Name -notcontains 'patches' -or
            @($catalog.patches).Count -ne 122) {
            return $false
        }

        for ($index = 0; $index -lt 122; ++$index) {
            $entry = @($catalog.patches)[$index]
            $required = @('index','displayName','role','category','usage','evidence',
                'nativeLoop','instrumentIds','wmdZones')
            foreach ($property in $required) {
                if ($entry.PSObject.Properties.Name -notcontains $property) {
                    return $false
                }
            }
            $expectedCategory = 'Music'
            if ($index -lt 86) {
                $expectedCategory = 'SFX'
            }
            if ([int] $entry.index -ne $index -or
                [string]::IsNullOrWhiteSpace([string] $entry.displayName) -or
                [string]::IsNullOrWhiteSpace([string] $entry.role) -or
                [string] $entry.category -cne $expectedCategory -or
                [string]::IsNullOrWhiteSpace([string] $entry.usage) -or
                [string]::IsNullOrWhiteSpace([string] $entry.evidence) -or
                @($entry.instrumentIds).Count -eq 0 -or
                @($entry.wmdZones).Count -eq 0) {
                return $false
            }
            $nativeLoop = $entry.nativeLoop
            if ($nativeLoop.PSObject.Properties.Name -notcontains 'enabled' -or
                $nativeLoop.PSObject.Properties.Name -notcontains 'startFrame' -or
                $nativeLoop.PSObject.Properties.Name -notcontains 'endFrameExclusive' -or
                -not ($nativeLoop.enabled -is [bool])) {
                return $false
            }
            $startFrame = [int] $nativeLoop.startFrame
            $endFrame = [int] $nativeLoop.endFrameExclusive
            if ([bool] $nativeLoop.enabled) {
                if ($startFrame -lt 0 -or $endFrame -le $startFrame -or
                    ($startFrame % 28) -ne 0 -or ($endFrame % 28) -ne 0) {
                    return $false
                }
            }
            elseif ($startFrame -ne 0 -or $endFrame -ne 0) {
                return $false
            }
        }
        return $true
    }
    catch {
        return $false
    }
}

function Test-CurrentCache([string] $ExpectedSha256) {
    if (-not (Test-Path -LiteralPath $cacheManifestPath -PathType Leaf)) {
        return $false
    }
    try {
        $manifest = Get-Content -LiteralPath $cacheManifestPath -Raw | ConvertFrom-Json
        if ($manifest.PSObject.Properties.Name -notcontains 'schemaVersion' -or
            [int] $manifest.schemaVersion -ne 2 -or
            $manifest.PSObject.Properties.Name -notcontains 'sourceChd' -or
            $manifest.sourceChd.PSObject.Properties.Name -notcontains 'sha256' -or
            $manifest.PSObject.Properties.Name -notcontains 'patchCount' -or
            $manifest.PSObject.Properties.Name -notcontains 'patches' -or
            $manifest.PSObject.Properties.Name -notcontains 'catalog' -or
            $manifest.catalog.PSObject.Properties.Name -notcontains 'name' -or
            $manifest.catalog.PSObject.Properties.Name -notcontains 'length' -or
            $manifest.catalog.PSObject.Properties.Name -notcontains 'sha256' -or
            [string] $manifest.sourceChd.sha256 -cne $ExpectedSha256 -or
            [int] $manifest.patchCount -ne 122 -or
            @($manifest.patches).Count -ne 122) {
            return $false
        }
        $catalogFile = Get-RegularFile $patchCatalogPath 'Patch catalogue'
        if ([string] $manifest.catalog.name -cne 'patch-catalog.json' -or
            [int64] $manifest.catalog.length -ne $catalogFile.Length -or
            [string] $manifest.catalog.sha256 -cne
                (Get-FileHash -LiteralPath $catalogFile.FullName -Algorithm SHA256).Hash -or
            -not (Test-PatchCatalog $catalogFile.FullName)) {
            return $false
        }
        $patchDirectory = Join-Path $cacheDirectory 'Patches'
        Assert-SafeDirectoryIfExists $patchDirectory 'Patch cache directory'
        $files = @(Get-ChildItem -LiteralPath $patchDirectory -Filter '*.wav' -File |
            Sort-Object Name)
        if ($files.Count -ne 122) {
            return $false
        }
        for ($patch = 0; $patch -lt 122; ++$patch) {
            $expectedName = 'Patch {0:D3}.wav' -f $patch
            $entry = @($manifest.patches)[$patch]
            if ($entry.PSObject.Properties.Name -notcontains 'name' -or
                $entry.PSObject.Properties.Name -notcontains 'length' -or
                $entry.PSObject.Properties.Name -notcontains 'sha256' -or
                $files[$patch].Name -cne $expectedName -or
                [string] $entry.name -cne $expectedName -or
                [int64] $entry.length -ne $files[$patch].Length -or
                [string] $entry.sha256 -cne (Get-FileHash -LiteralPath $files[$patch].FullName -Algorithm SHA256).Hash) {
                return $false
            }
        }
        return $true
    }
    catch {
        return $false
    }
}

function Remove-SafeTree([string] $Path, [string] $AllowedRoot) {
    if (-not (Test-Path -LiteralPath $Path)) {
        return
    }
    $fullPath = [System.IO.Path]::GetFullPath($Path)
    $fullRoot = [System.IO.Path]::GetFullPath($AllowedRoot).TrimEnd('\') + '\'
    if (-not $fullPath.StartsWith($fullRoot, [System.StringComparison]::OrdinalIgnoreCase)) {
        throw "Refusing recursive cleanup outside '$fullRoot': $fullPath"
    }
    Assert-SafeDirectoryIfExists $fullPath 'Recursive cleanup target'
    Remove-Item -LiteralPath $fullPath -Recurse -Force
}

function Convert-RawCdToIsoLayout([string] $BinPath, [string] $IsoPath) {
    $input = [System.IO.File]::OpenRead($BinPath)
    try {
        if (($input.Length % 2352) -ne 0) {
            throw 'Extracted raw CD data is not aligned to 2352-byte sectors.'
        }
        $output = [System.IO.File]::Create($IsoPath)
        try {
            $sector = New-Object byte[] 2352
            $sectorCount = [int64] ($input.Length / 2352)
            for ($sectorIndex = 0; $sectorIndex -lt $sectorCount; ++$sectorIndex) {
                $offset = 0
                while ($offset -lt $sector.Length) {
                    $read = $input.Read($sector, $offset, $sector.Length - $offset)
                    if ($read -le 0) {
                        throw "Unexpected EOF in raw CD sector $sectorIndex."
                    }
                    $offset += $read
                }
                # Mode 2 Form 1 data sectors expose 2048 user bytes at offset 24.
                # Keeping the full sector count preserves ISO directory extents;
                # only the early data-track files are imported below.
                $output.Write($sector, 24, 2048)
            }
        }
        finally {
            $output.Dispose()
        }
    }
    finally {
        $input.Dispose()
    }

    $probe = New-Object byte[] 6
    $isoStream = [System.IO.File]::OpenRead($IsoPath)
    try {
        $isoStream.Position = 16 * 2048
        if ($isoStream.Read($probe, 0, $probe.Length) -ne $probe.Length -or
            [System.Text.Encoding]::ASCII.GetString($probe, 1, 5) -cne 'CD001') {
            throw 'Converted image does not contain an ISO-9660 primary volume descriptor.'
        }
    }
    finally {
        $isoStream.Dispose()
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

    $DoomImage = [System.IO.Path]::GetFullPath($DoomImage)
    $imageFile = Get-RegularFile $DoomImage 'Doom CHD image'
    if ([System.IO.Path]::GetExtension($DoomImage) -ine '.chd' -or
        (Read-ChdHeader $DoomImage) -cne 'MComprHD') {
        throw 'The selected source is not a readable CHD image.'
    }

    New-Item -ItemType Directory -Path $AssetDirectory -Force | Out-Null
    Assert-SafeDirectoryIfExists $AssetDirectory 'Asset directory'

    # Recover the last complete derived cache if a previous process stopped
    # between the two directory renames.
    if (-not (Test-Path -LiteralPath $cacheDirectory)) {
        $recovery = Get-ChildItem -LiteralPath $AssetDirectory -Directory -Filter 'Cache.backup-*' |
            Sort-Object LastWriteTimeUtc -Descending |
            Select-Object -First 1
        if ($null -ne $recovery) {
            Assert-SafeDirectoryIfExists $recovery.FullName 'Recoverable patch cache'
            Move-Item -LiteralPath $recovery.FullName -Destination $cacheDirectory
        }
    }
    Assert-SafeDirectoryIfExists $cacheDirectory 'Existing patch cache'

    $imageSha256 = (Get-FileHash -LiteralPath $DoomImage -Algorithm SHA256).Hash
    if (-not $Force -and (Test-CurrentCache $imageSha256)) {
        Write-Output "Patch cache is current: $cacheDirectory"
        return
    }

    $chdman = Resolve-Tool $ChdmanPath @(
        (Join-Path $artifactRoot 'tools\mame0288\expanded\chdman.exe')
    ) 'chdman.exe' 'MAME chdman executable'
    $psxdmh = Resolve-Tool $PsxdmhPath @(
        (Join-Path $artifactRoot 'tools\psxdmh\source\psxdmh-master\visual_studio\x64\Release\psxdmh.exe')
    ) 'psxdmh.exe' 'psxdmh executable'
    $sevenZip = Resolve-Tool $SevenZipPath @(
        'C:\Program Files\7-Zip\7z.exe',
        'C:\Program Files (x86)\7-Zip\7z.exe'
    ) '7z.exe' '7-Zip executable'
    $psxdmhVersionText = Invoke-PsxdmhText $psxdmh @('--version') `
        'psxdmh version query'
    $psxdmhVersion = @($psxdmhVersionText -split "`n")[0].Trim()
    if ($psxdmhVersion -notmatch '^psxdmh\s+\d') {
        throw "Unexpected psxdmh version output: $psxdmhVersion"
    }

    & $chdman verify --input $DoomImage
    if ($LASTEXITCODE -ne 0) {
        throw "chdman verify failed with exit code $LASTEXITCODE."
    }

    $tempBase = Join-Path $env:TEMP 'RedCorridorMoodX'
    New-Item -ItemType Directory -Path $tempBase -Force | Out-Null
    $tempRoot = Join-Path $tempBase ('CacheBuild-' + [guid]::NewGuid().ToString('N'))
    New-Item -ItemType Directory -Path $tempRoot | Out-Null

    $stageDirectory = Join-Path $AssetDirectory ('Cache.incoming-' + [guid]::NewGuid().ToString('N'))
    $backupDirectory = $null
    $published = $false
    $cacheVerified = $false
    try {
        $cuePath = Join-Path $tempRoot 'doom.cue'
        $binPath = Join-Path $tempRoot 'doom.bin'
        $isoPath = Join-Path $tempRoot 'doom-layout.iso'
        $discRoot = Join-Path $tempRoot 'Disc'
        $packedRoot = Join-Path $tempRoot 'Packed'
        $patchRoot = Join-Path $tempRoot 'Patches'
        New-Item -ItemType Directory -Path $discRoot,$packedRoot,$patchRoot | Out-Null

        & $chdman extractcd --input $DoomImage --output $cuePath --outputbin $binPath
        if ($LASTEXITCODE -ne 0) {
            throw "chdman extractcd failed with exit code $LASTEXITCODE."
        }

        Convert-RawCdToIsoLayout $binPath $isoPath
        & $sevenZip x '-y' ("-o$discRoot") $isoPath `
            'PSXDOOM\MUSIC\*' 'PSXDOOM\SNDMAPS1\*' `
            'PSXDOOM\SNDMAPS2\*' 'PSXDOOM\SNDMAPS3\*'
        if ($LASTEXITCODE -ne 0) {
            throw "7-Zip extraction failed with exit code $LASTEXITCODE."
        }

        $psxDoomRoot = Join-Path $discRoot 'PSXDOOM'
        $wmdSource = Join-Path $psxDoomRoot 'MUSIC\DOOMSND.WMD'
        $null = Get-RegularFile $wmdSource 'DOOMSND.WMD from the selected CHD'
        $null = Get-RegularFile (Join-Path $psxDoomRoot 'MUSIC\MUSLEV1.LCD') 'MUSLEV1.LCD from the selected CHD'
        $null = Get-RegularFile (Join-Path $psxDoomRoot 'SNDMAPS3\MAP60.LCD') 'MAP60.LCD from the selected CHD'

        $packedWmdPath = Join-Path $packedRoot 'DOOMSND.WMD'
        $packedLcdPath = Join-Path $packedRoot 'psxdmh.lcd'
        Copy-Item -LiteralPath $wmdSource -Destination $packedWmdPath
        & $psxdmh -Q pack-data $psxDoomRoot $packedLcdPath
        if ($LASTEXITCODE -ne 0) {
            throw "psxdmh pack-data failed with exit code $LASTEXITCODE."
        }

        Push-Location $patchRoot
        try {
            & $psxdmh -Q patch 0-121 $packedRoot
            $patchExitCode = $LASTEXITCODE
        }
        finally {
            Pop-Location
        }
        if ($patchExitCode -ne 0) {
            throw "psxdmh patch extraction failed with exit code $patchExitCode."
        }

        for ($patch = 0; $patch -le 121; ++$patch) {
            $sourcePatch = Join-Path $patchRoot "Patch $patch.wav"
            $null = Get-RegularFile $sourcePatch "Extracted patch $patch"
            Rename-Item -LiteralPath $sourcePatch -NewName ('Patch {0:D3}.wav' -f $patch)
        }

        New-Item -ItemType Directory -Path (Join-Path $stageDirectory 'Patches') -Force | Out-Null
        Get-ChildItem -LiteralPath $patchRoot -Filter '*.wav' -File |
            Copy-Item -Destination (Join-Path $stageDirectory 'Patches')
        $publishedPatches = @(Get-ChildItem -LiteralPath (Join-Path $stageDirectory 'Patches') -Filter '*.wav' -File |
            Sort-Object Name)
        if ($publishedPatches.Count -ne 122) {
            throw "Expected 122 extracted patches, found $($publishedPatches.Count)."
        }

        $lcdDumpText = Invoke-PsxdmhText $psxdmh @('dump-lcd', $packedLcdPath) `
            'psxdmh LCD metadata extraction'
        $wmdDumpText = Invoke-PsxdmhText $psxdmh @('dump-wmd', $packedWmdPath) `
            'psxdmh WMD metadata extraction'
        $patchCatalog = New-PatchCatalog $lcdDumpText $wmdDumpText
        $stagedCatalogPath = Join-Path $stageDirectory 'patch-catalog.json'
        Write-JsonAtomically $stagedCatalogPath $patchCatalog 12
        if (-not (Test-PatchCatalog $stagedCatalogPath)) {
            throw 'Generated patch catalogue failed schema verification.'
        }
        $catalogFile = Get-RegularFile $stagedCatalogPath 'Generated patch catalogue'

        $patchEntries = @(
            foreach ($file in $publishedPatches) {
                [ordered]@{
                    name = $file.Name
                    length = $file.Length
                    sha256 = (Get-FileHash -LiteralPath $file.FullName -Algorithm SHA256).Hash
                }
            }
        )
        $cacheManifest = [ordered]@{
            schemaVersion = 2
            product = 'Red Corridor MooD-X'
            generatedAtUtc = [DateTime]::UtcNow.ToString('o')
            sourceChd = [ordered]@{
                file = $imageFile.Name
                length = $imageFile.Length
                sha256 = $imageSha256
            }
            generator = [ordered]@{
                method = 'chdman-extractcd-plus-local-psxdmh-patches-and-metadata'
                chdmanSha256 = (Get-FileHash -LiteralPath $chdman -Algorithm SHA256).Hash
                psxdmhVersion = $psxdmhVersion
                psxdmhSha256 = (Get-FileHash -LiteralPath $psxdmh -Algorithm SHA256).Hash
                sevenZipSha256 = (Get-FileHash -LiteralPath $sevenZip -Algorithm SHA256).Hash
            }
            patchCount = $patchEntries.Count
            patches = $patchEntries
            catalog = [ordered]@{
                name = 'patch-catalog.json'
                length = $catalogFile.Length
                sha256 = (Get-FileHash -LiteralPath $catalogFile.FullName -Algorithm SHA256).Hash
            }
            ownership = 'user-derived-local-cache-not-owned-by-msi'
        }
        Write-JsonAtomically (Join-Path $stageDirectory 'cache-manifest.json') `
            $cacheManifest 8

        if (Test-Path -LiteralPath $cacheDirectory) {
            $backupDirectory = Join-Path $AssetDirectory (
                'Cache.backup-' + [DateTime]::UtcNow.ToString('yyyyMMdd-HHmmss-fff') + '-' +
                [guid]::NewGuid().ToString('N'))
            Move-Item -LiteralPath $cacheDirectory -Destination $backupDirectory
        }
        Move-Item -LiteralPath $stageDirectory -Destination $cacheDirectory
        $published = $true

        if (-not (Test-CurrentCache $imageSha256)) {
            throw 'Published patch cache failed manifest verification.'
        }
        $cacheVerified = $true
    }
    catch {
        if ($published -and (Test-Path -LiteralPath $cacheDirectory)) {
            Remove-SafeTree $cacheDirectory $AssetDirectory
        }
        if ($null -ne $backupDirectory -and
            (Test-Path -LiteralPath $backupDirectory) -and
            -not (Test-Path -LiteralPath $cacheDirectory)) {
              Move-Item -LiteralPath $backupDirectory -Destination $cacheDirectory
              $backupDirectory = $null
        }
        throw
    }
    finally {
        if (Test-Path -LiteralPath $stageDirectory) {
            Remove-SafeTree $stageDirectory $AssetDirectory
        }
        if ($cacheVerified -and $null -ne $backupDirectory -and
            (Test-Path -LiteralPath $backupDirectory)) {
            Remove-SafeTree $backupDirectory $AssetDirectory
        }
        Remove-SafeTree $tempRoot $tempBase
    }

    Write-Output "Prepared Doom patch cache: $cacheDirectory"
    Write-Output 'Prepared patches: 122'
    Write-Output "Prepared patch catalogue: $patchCatalogPath"
    Write-Output "Source CHD SHA-256: $imageSha256"
}
finally {
    if ($operationMutexAcquired) {
        $operationMutex.ReleaseMutex()
    }
    $operationMutex.Dispose()
}
