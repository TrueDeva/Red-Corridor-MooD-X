RED CORRIDOR MooD-X v@PRODUCT_VERSION@ - WINDOWS INSTALLATION
=================================================

PACKAGE CONTENTS
----------------

Setup.cmd
    Guided terms, preservation, CHD discovery, MSI, and cache-preparation flow.

Red-Corridor-MooD-X-@PRODUCT_VERSION@-win64.msi
    Per-user VST3 and standalone instrument installer for 64-bit Windows.

README.txt
    This installation and asset-preparation guide.

LICENSE
    GNU Affero General Public License version 3.

WiXUI-MS-RL-Notice.txt
    License and source locations for the WiXUI installer dialogs and artwork.

SHA256SUMS.txt
    SHA-256 checksums for every packaged file.

Tools\RedCorridorCacheUpscaler.exe
    Deterministic offline 4x windowed-sinc cache converter. It is not an AI model.


REQUIREMENTS
------------

- 64-bit Windows 10 or Windows 11
- A 64-bit VST3 host such as Cubase
- Legally obtained, user-supplied source media for sample research

Close Cubase, the Red Corridor MooD-X standalone application, and any plug-in
scanner before installing, repairing, upgrading, or uninstalling the plug-in.


GUIDED INSTALLATION
-------------------

Place a legally obtained file named doom.chd beside Setup.cmd, then double-click
Setup.cmd. Setup presents the research terms and preservation notice, detects
the adjacent image, offers to keep a verified stable copy, installs the MSI,
and prepares the authentic and opt-in derived caches. If no adjacent image is
found, setup offers a file picker. It can install a safely disabled instrument
when the user deliberately continues without media.

The cache extractor requires external chdman, 7-Zip, and psxdmh tools. They are
not redistributed in this ZIP. A source-checkout research setup discovers the
documented repository-local builds automatically; otherwise pass their paths to
the PowerShell setup script. Missing tools fail cache preparation clearly and
never make the plug-in or Cubase crash.

The per-user VST3 is installed at:

%LOCALAPPDATA%\Programs\Common\VST3\Red Corridor MooD-X v@PRODUCT_VERSION@.vst3

The standalone instrument is installed at:

%LOCALAPPDATA%\Programs\Gehenna2035\Red Corridor MooD-X\Red Corridor MooD-X v@PRODUCT_VERSION@.exe

Launch it from Start > Gehenna2035 > Red Corridor MooD-X, or find
"Red Corridor MooD-X" with Windows Start Menu search.

No administrator elevation should be required. If the plug-in does not appear
immediately, ask the host to rescan VST3 plug-ins or restart the host.


SILENT GUIDED INSTALLATION
-------------------

From PowerShell in a source checkout or extracted package:

.\scripts\Setup-Red-Corridor-MoodX.ps1 -Quiet -AcceptTerms `
  -DoomImage '.\doom.chd' -CopyImage

The script installs the MSI with /qn, generates the authentic cache, and creates
the derived cache. Add -SkipDerivedCache to omit the 44.1 kHz cache. Use
-InstallWithoutAssets only when a deliberately disabled/silent installation is
required. Pass -ChdmanPath, -PsxdmhPath, and -SevenZipPath when the external
tools are not discoverable.

PURE MSI SILENT INSTALLATION
----------------------------

From Command Prompt in the extracted package directory:

msiexec.exe /i "Red-Corridor-MooD-X-@PRODUCT_VERSION@-win64.msi" /qn /norestart /L*V "%TEMP%\Red-Corridor-MooD-X-install.log"

For reliable exit-code handling in PowerShell:

$msi = Join-Path $PWD 'Red-Corridor-MooD-X-@PRODUCT_VERSION@-win64.msi'
$log = Join-Path $env:TEMP 'Red-Corridor-MooD-X-install.log'
$process = Start-Process msiexec.exe -Wait -PassThru -ArgumentList @(
    '/i', "`"$msi`"", '/qn', '/norestart', '/L*V', "`"$log`""
)
if ($process.ExitCode -notin 0, 3010) {
    throw "Installer failed with exit code $($process.ExitCode). See $log"
}

Exit code 0 means success. Exit code 3010 means success with a reboot required;
this package does not normally require one. The verbose log is written to the
current user's temporary directory.

Pure MSI installation installs the VST3, standalone instrument, Start Menu
shortcuts, license, and asset guide. Disc-image import is part of guided setup.


LOCAL DISC IMAGE AND SAMPLE CACHE
---------------------------------

This ZIP contains no Doom image, extracted sample, SoundFont, WMD/LCD bank, or
other retail game asset. Supply only media that you are legally entitled to
use. Private research and extraction rights vary by jurisdiction.

The stable user-owned asset location is:

%LOCALAPPDATA%\Gehenna2035\Red Corridor MooD-X\Assets\doom.chd

The generated local caches are kept at:

%LOCALAPPDATA%\Gehenna2035\Red Corridor MooD-X\Assets\Cache\Patches
%LOCALAPPDATA%\Gehenna2035\Red Corridor MooD-X\Assets\Cache\patch-catalog.json
%LOCALAPPDATA%\Gehenna2035\Red Corridor MooD-X\Assets\Cache\Derived-44k\Patches

Once a complete cache exists, the plug-in does not require the CHD at playback.
Keeping a verified stable image is recommended for reproducible regeneration.
Reinstall, repair, upgrade, and uninstall do not remove or replace the stable
CHD or either generated cache.

Authentic mode reads the immutable 11.025 kHz / 16-bit decoded cache. Derived
mode reads deterministic 44.1 kHz / 24-bit files. The latter improves offline
interpolation/storage convenience but adds no recovered information. It is not
AI restoration. Downsampling it can imitate original bandwidth, but cannot
reconstruct the exact ADPCM decode or undo any future neural restoration.

If assets are missing or incomplete, the plug-in reports the condition and
outputs safe silence instead of crashing. Use Locate CHD to select an image.
Sample extraction and cache generation happen outside the audio host; the
plug-in never launches extraction tools from Cubase.


DEVELOPMENT DEPLOYMENT FROM A SOURCE CHECKOUT
--------------------------------------------------

The release MSI alone cannot generate retail-derived samples. From a project
source checkout, with the project's documented external chdman, 7-Zip, and
psxdmh tools available, run:

.\scripts\Deploy-Local.ps1 -AcknowledgeWixOsmf -Quiet -DoomImage 'D:\path\to\your\doom.chd'

This development command builds and installs the current version, validates
and parks the selected CHD in the stable asset directory, derives the local
122-patch cache, validates it, and invokes the Cubase scanner when available.
The WiX OSMF acknowledgement applies to building with WiX; it is not needed to
install the already-built MSI in this ZIP.

To redeploy the locally built MSI for this version while preserving and
validating an existing stable asset/cache:

.\scripts\Deploy-Local.ps1 -SkipBuild -Quiet

The deployment helper requires the matching installer build manifest from the
source checkout. Use the pure MSI instructions above for the extracted ZIP.


VERIFYING THE DOWNLOAD
----------------------

From PowerShell in the extracted package directory:

Get-FileHash '.\Red-Corridor-MooD-X-@PRODUCT_VERSION@-win64.msi' -Algorithm SHA256

Compare the result with SHA256SUMS.txt before installation.

For the 1.0.0 release, the MSI and program binaries do not carry an
Authenticode signature. Windows may show an unknown-publisher notice. Verify
the release ZIP against the GPG-signed checksum list on the GitHub release page.


LICENSE, ARTWORK, AND SOURCE
----------------------------

MooD-X and its original artwork are licensed under GNU AGPL version 3 only
(AGPL-3.0-only). See LICENSE in this ZIP or LICENSE.txt beside the installed
standalone instrument. Gehenna 2035 artwork was supplied by Gergely Szalay.
Third-party components retain their own notices. Trademarks belong to their
respective owners. MooD-X is an independent research instrument.

Project source, build instructions, and research documentation
https://github.com/TrueDeva/Red-Corridor-MooD-X


PRESERVATION REFERENCE
----------------------

https://archive.org/details/doom_playstation
