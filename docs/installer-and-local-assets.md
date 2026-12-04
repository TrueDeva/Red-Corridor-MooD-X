# Installer and persistent local assets

## Outcome

Red Corridor MooD-X uses a per-user MSI with a deliberately split ownership
model:

```text
MSI-owned program material
%LOCALAPPDATA%\Programs\Common\VST3\
└── Red Corridor MooD-X v1.0.0.vst3\
    └── Contents\
        ├── Resources\moduleinfo.json
        └── x86_64-win\Red Corridor MooD-X v1.0.0.vst3

%LOCALAPPDATA%\Programs\Gehenna2035\Red Corridor MooD-X\
├── Red Corridor MooD-X v1.0.0.exe
└── LICENSE.txt                     GNU AGPLv3

User-owned preservation material
%LOCALAPPDATA%\Gehenna2035\Red Corridor MooD-X\
└── Assets\
    ├── README.txt                  MSI-owned guide
    ├── doom.chd                    user-owned image
    ├── doom.chd.json               user-owned provenance sidecar
    └── Cache\                       user-owned derived cache
        ├── cache-manifest.json
        ├── patch-catalog.json        labels, WMD zones, native loop frames
        ├── Patches\Patch 000.wav ... Patch 121.wav
        └── Derived-44k\              optional transparent 4x cache
            ├── derived-cache-manifest.json
            ├── patch-catalog.json
            └── Patches\Patch 000.wav ... Patch 121.wav
```

The CHD is not a plug-in resource in the VST3-bundle sense. It is a local input
asset for research import. Keeping it outside the bundle has two practical
effects: Cubase does not recursively inspect a large disc image while scanning
plug-in code, and replacing the VST3 cannot accidentally replace the source
media.

## Installer invariants

The MSI and deployment scripts enforce these rules:

1. No CHD, ISO, BIN, IMG, WMD, LCD, SoundFont, or extracted sample is packaged.
2. `doom.chd` never appears in the MSI `File`, `Component`, or `RemoveFile`
   ownership model. Guided setup may offer a stable copy, but that operation
   remains explicitly outside Windows Installer ownership.
3. Install, repair, same-version redevelopment, upgrade, and uninstall preserve
   an existing CHD byte-for-byte.
4. The MSI may create the asset directory and install `README.txt`. On
   uninstall, Windows Installer removes its guide; a non-empty directory and
   the user-owned CHD remain.
5. A developer-supplied CHD is copied through a temporary file, verified by
   SHA-256, and published into the stable slot on the same volume.
6. A different existing CHD is preserved by default. Explicit replacement
   uses an atomic file replacement and creates paired, timestamped `.chd` and
   `.chd.json` backups first.
7. The installer does not download preservation media. The project owner's
   [Archive.org page](https://archive.org/details/doom_playstation) is retained
   only as a preservation reference.
8. A shared cross-session named mutex prevents two build/deploy processes from
   racing over the MSI artifact or persistent asset slot.
9. A derived cache is published by directory rename only after all 122 patches,
   its 122-entry metadata catalogue, catalogue SHA-256, and source-CHD manifest
   validate. A failed refresh restores the prior complete cache.
10. A complete cache is a self-contained playback source. The CHD remains
    provenance and regeneration input, not a Cubase runtime dependency.
11. The optional 44.1 kHz/24-bit cache is deterministic transparent
    interpolation, never an overwrite or an unlabelled restoration claim.

## Why this is per-user

The VST3 is installed at
`%LOCALAPPDATA%\Programs\Common\VST3`, an official Windows VST3 location and
the most convenient location for frequent development builds. It needs no
administrator elevation and matches the location already validated with
Cubase 15. A later public installer can add a separately tested per-machine
feature if it is genuinely needed.

The asset lives under `%LOCALAPPDATA%\Gehenna2035` rather than under the VST3
root. The installer adds an **Open Assets Folder** Start-menu shortcut so this
separation does not make the image difficult to find.

## Upgrade model

The package has a stable UpgradeCode and a newly generated ProductCode on each
build. `MajorUpgrade` removes the previous product after the installer
transaction has initialized, allowing rollback to restore the previous build
if replacement fails.

Windows Installer compares the first three version fields. Use one published
MSI per version and increment the version for every public build. The package
also supports same-version major upgrades for local redeployment, so another
MSI with the same three-part version can replace an installed build.

## Build and deploy

In a fresh source checkout, installer outputs go under `artifacts`. In the
development workspace, they go under `20_Local_Workspace/artifacts`.

WiX 6.0.2 is pinned through NuGet and is currently within its consumer security
support window. WiX 6 participates in the Open Source Maintenance Fee program.
The source remains MS-RL licensed, while organizations over the program's
annual-revenue threshold must sponsor the WiX organization. Because NuGet does
not enforce acceptance for WiX 6, the build script supplies its own explicit
acknowledgement gate:

```powershell
.\scripts\Build-Installer.ps1 -AcknowledgeWixOsmf
```

Use that switch only after reviewing the current
[WiX OSMF terms](https://docs.firegiant.com/wix/osmf/). The switch records a
conscious build decision; it does not determine whether a fee applies or make
the payment.

For the first local deployment with an existing legal image:

```powershell
.\scripts\Deploy-Local.ps1 -AcknowledgeWixOsmf -Quiet `
  -DoomImage 'D:\path\to\doom.chd'
```

For a later binary-only rebuild, the existing image is detected and left in
place. A current cache is hash-matched and reused without re-extraction:

```powershell
.\scripts\Deploy-Local.ps1 -AcknowledgeWixOsmf -Quiet
```

To install an already built MSI without invoking WiX again:

```powershell
.\scripts\Deploy-Local.ps1 -SkipBuild -Quiet `
  -MsiPath '.\artifacts\installer\Red-Corridor-MooD-X-1.0.0-win64.msi'
```

The MSI itself also supports standard unattended Windows Installer operation.
This is intended for binary-only deployment after the stable image/cache have
already been prepared:

```powershell
msiexec.exe /i '.\artifacts\installer\Red-Corridor-MooD-X-1.0.0-win64.msi' `
  /qn /norestart /L*V '.\artifacts\installer-logs\install-manual.log'
```

Both scripts fail on errors. Deployment retains a verbose MSI log under
`artifacts\installer-logs`, refuses to run while Cubase, its known VST
scanners, or the MooD-X standalone app is active, checks that the installed
bundle contains no disc image, and invokes Cubase 15's scanner when that
scanner is installed. Reusing the exact same MSI ProductCode requests a full
Windows Installer repair, so a missing or damaged non-keypath VST3 binary is
restored instead of being skipped as an already-installed product.

## CHD validation and provenance

The deploy script always checks the `.chd` extension, CHD magic, byte length,
and SHA-256 fingerprint. When an external `chdman.exe` is available, it also
runs read-only `chdman info` and `chdman verify`, rejects failed container
integrity, and requires track 1 to have a PlayStation-like Mode 2 CD layout.
The script looks first at `-ChdmanPath`, then at an ignored repo-local MAME tool
path used by the research workstation, and finally on `PATH`.

`chdman` is not bundled by this project or the MSI. Its validation establishes
CHD integrity and a plausible PlayStation disc layout; it does **not** establish
that a file is a particular Doom title, region, or revision. The schema-2
sidecar therefore records Doom/PlayStation as a user declaration with
`not-verified-by-importer`, and records the Archive.org page as context rather
than source provenance. Without `chdman`, attachment remains possible but the
sidecar explicitly labels validation as limited to header and SHA-256 checks.

## Local patch-cache preparation

`Prepare-Doom-Sample-Cache.ps1` verifies and expands the local CHD with an
external `chdman`, reconstructs the ISO data-sector layout, extracts only the
required `MUSIC` and `SNDMAPS` directories with external 7-Zip, and invokes a
local `psxdmh` executable to emit patches 0 through 121. The same local tool's
WMD/LCD dumps are parsed into a metadata-only 122-entry catalogue containing
evidence labels, sequence/instrument/zone use, tuning/pan/raw ADSR fields, and
native VAG loop frames. The source CHD, patch hashes, and catalogue hash are
then recorded before the finished cache is atomically published.

Those tools are not bundled. `psxdmh` is GPL-3.0 and is treated as an external
private-research tool; its program code is not linked into MooD-X or placed in
the MSI. The generated WAV files remain local user-derived retail material and
must not be committed or redistributed.

## Validation contract

A release candidate is acceptable only when all of these checks pass:

- the Release plug-in builds and its core tests pass;
- MSI ICE validation has no unaccounted-for errors;
- administrative extraction contains exactly the VST3 binary,
  `moduleinfo.json`, the standalone executable, the asset guide, and the
  application license;
- a clean install produces one per-user product registration;
- the installed VST3 binary hash matches the build input;
- redeploying the exact ProductCode repairs a deliberately removed VST3
  binary;
- a maintenance reinstall preserves the CHD fingerprint;
- a newly generated same-version MSI replaces, rather than coexists with, the
  previous product;
- uninstall removes the VST3 and registration while preserving the CHD;
- reinstall succeeds and Cubase's scanner returns zero.

The build script checks the finished MSI `File` table against the same
five-file payload. MSI and build-manifest publication use verified temporary
files and same-directory atomic replacement. Deployment requires the selected
MSI's hash, product version, and installed VST3 hash to match that manifest; a
missing, stale, or interrupted manifest therefore fails closed. A
restart-required Windows Installer result defers CHD attachment and Cubase
scanning until a later run.

For 1.0.0, the owner approved unsigned Windows binaries with an explicit
unknown-publisher notice and GPG-signed release checksums. Authenticode remains
the default for future public builds. Provide the corresponding source
alongside the [AGPLv3](../LICENSE) release binaries.

## Runtime boundary

The plug-in never runs disc extraction or external tools inside Cubase. It
accepts a stable audio cache when all 122 numbered WAVs decode; a CHD is not a
runtime prerequisite after setup. Missing or incomplete assets produce a visible DISABLED state and
safe silence. A missing, malformed, reordered, or hash-mismatched catalogue is
rejected by deployment; runtime remains crash-safe and reports LIMITED with
numbered fallback sources and no claimed native loops. The **Locate CHD** chooser
supports an external image with an adjacent `Cache\Patches` tree, while
**Rescan assets** retries discovery after an import.
