RED CORRIDOR MooD-X - DISC IMAGE ASSET GUIDE
=============================================

Stable user asset location
--------------------------

%LOCALAPPDATA%\Gehenna2035\Red Corridor MooD-X\Assets\doom.chd

The CHD is a user-attached local disc-image asset. Keep it outside the MooD-X
VST3 bundle. Selecting it as a Doom/PlayStation source is a user declaration.
The installer itself does not identify the title, region, or revision.

The MSI never contains, downloads, repairs, replaces, or removes doom.chd.
Installer upgrades and uninstalls therefore leave the image in place. The
repository deployment script copies a selected CHD into this location only
when explicitly requested, and refuses to overwrite a different existing
image unless the user supplies the replacement switch.

When an external MAME chdman.exe is available, the repository deployment
script performs read-only container-integrity and PlayStation-like Mode 2 disc
layout checks. chdman is not included in this MSI. Those checks do not prove a
specific game identity; the local JSON sidecar states that limitation.

The repository's silent deployment helper can use external chdman, 7-Zip, and
psxdmh tools to derive a local 122-patch cache and metadata catalogue under:

%LOCALAPPDATA%\Gehenna2035\Red Corridor MooD-X\Assets\Cache\Patches
%LOCALAPPDATA%\Gehenna2035\Red Corridor MooD-X\Assets\Cache\patch-catalog.json
%LOCALAPPDATA%\Gehenna2035\Red Corridor MooD-X\Assets\Cache\Derived-44k\Patches

The catalogue records evidence labels, WMD use/zones, and native VAG loop
frames; it contains no sample audio. Its hash is covered by cache-manifest.json.

These tools and the resulting retail-derived WAV files are not included in or
owned by the MSI. Reinstall, repair, upgrade, and uninstall preserve the CHD
and cache. The plug-in never runs extraction tools inside Cubase: it loads a
complete local cache at startup without requiring the CHD at playback, or
visibly disables itself and outputs safe silence when the selected cache is
missing or incomplete. Authentic mode is the immutable 11.025 kHz/16-bit decode;
Derived mode is transparent 44.1 kHz/24-bit interpolation and not AI restoration.
A missing or invalid
catalogue is reported as LIMITED and falls back to numbered, non-native-loop
source playback rather than crashing.

No Doom disc image, WMD/LCD bank, converted SoundFont, or extracted sample is
distributed with Red Corridor MooD-X. Supply only media that you are legally
entitled to use. Extraction and private research rights vary by jurisdiction.

MooD-X and its original artwork are licensed under GNU AGPL version 3 only
(AGPL-3.0-only). The installer places the full text in LICENSE.txt beside the
standalone application. Gehenna 2035 artwork was supplied by Gergely Szalay.
Third-party components retain their own notices. Trademarks belong to their
respective owners.

Preservation reference supplied by the project owner
https://archive.org/details/doom_playstation

Project source and build instructions
https://github.com/TrueDeva/Red-Corridor-MooD-X
