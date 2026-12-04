function Get-MooDXArtifactRoot([string] $RepoRoot) {
    $workspace = Join-Path $RepoRoot '20_Local_Workspace'
    if (Test-Path -LiteralPath $workspace -PathType Container) {
        return (Join-Path $workspace 'artifacts')
    }
    return (Join-Path $RepoRoot 'artifacts')
}

function Get-MooDXProductVersion([string] $Version) {
    if ([string]::IsNullOrWhiteSpace($Version)) {
        $cmakePath = Join-Path (Split-Path -Parent $PSScriptRoot) 'CMakeLists.txt'
        $cmakeText = Get-Content -LiteralPath $cmakePath -Raw
        $match = [regex]::Match($cmakeText,
            '(?i)\bproject\s*\(\s*RedCorridorMoodX\s+VERSION\s+(\d+\.\d+\.\d+)(?=\s|\))')
        if (-not $match.Success) {
            throw 'Could not read the three-part product version from CMakeLists.txt.'
        }
        $Version = $match.Groups[1].Value
    }

    if ($Version -notmatch '^[0-9]{1,3}\.[0-9]{1,3}\.[0-9]{1,5}$') {
        throw "Version '$Version' must contain exactly three numeric fields."
    }
    $fields = @($Version.Split('.') | ForEach-Object { [int] $_ })
    if ($fields[0] -gt 255 -or $fields[1] -gt 255 -or $fields[2] -gt 65535) {
        throw "Version '$Version' exceeds Windows Installer's 255.255.65535 field limits."
    }
    return $Version
}
