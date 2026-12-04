# Red Corridor MooD-X

Red Corridor MooD-X is a separate research instrument exploring the sample-synthesis and spatial-processing architecture behind the PlayStation version of *Doom*.

The project begins from an evidence-backed technical finding: ordinary PS1 *Doom* level music was performed in real time by the WESS sequencer and PlayStation SPU. Prepared PSX-ADPCM samples were repitched, looped, enveloped, panned, voice-allocated, and routed through a shared algorithmic reverb. The score was neither a collection of complete prerecorded level mixes nor a convolution/IR system.

## Research direction

MooD-X is focused on **SPU Exact**: reconstructing WMD/LCD instrument graphs,
finite voice allocation, VAG decoding, Gaussian interpolation, SPU ADSR,
looping, fixed-point behavior, and the PsyQ reverb network. Creative features
must grow from an evidenced WESS/SPU behavior and remain explicitly labelled;
the earlier granular Cloud experiment was retired in RCMX-6.

## 1.0 instrument

Red Corridor MooD-X 1.0 is a JUCE VST3 instrument and a
standalone application with this signal path:

```text
user-supplied PlayStation Doom CHD
  -> local, user-owned 122-patch WAV cache + metadata catalogue
  -> evidence-labelled SFX/music patch and native VAG loop region
  -> 24 MIDI-played source voices
     or 12 adjacent modulator/carrier pairs (Voice Alchemy)
  -> shared stereo dry bus
  -> one switchable global PSX-style reverb program
  -> dry/wet output
```

The reverb selector exposes the public PsyQ program set: **Off**, **Room**,
**Studio A**, **Studio B**, **Studio C**, **Hall**, **Space**, **Echo**,
**Delay**, and **Pipe**. As on the console, one program is shared by the
instrument rather than instantiated separately for every voice. Changing the
program clears the active delay work area and cuts the previous tail.
That deterministic reset follows the `CLEAR_WA` setup used by *Doom*.

No retail samples or soundtrack material are bundled. The deployment helper
derives a private cache from the user's local CHD; the MSI never owns that
cache, and Cubase project state never embeds it. Use only material you have the
right to use.

### 1.0 accuracy boundary

This release is close to the **shape** of the PSX execution path, but it is not
yet `SPU Exact`:

- JUCE plays a PCM cache produced outside the plug-in. It does not decode
  VAG/PSX-ADPCM or import WMD/LCD banks inside the plug-in. The cache generator
  does retain metadata-only WMD usage/zones and native VAG loop boundaries.
- The sample voices use a normalized four-tap Gaussian-kernel approximation
  and the PSX four-times pitch ceiling, but not the console's verified Gaussian
  coefficient table or pitch-register quantization. Native loop boundaries are
  implemented, but register ADSR, WMD zone selection, and game-specific
  priority stealing are not yet implemented.
- **Native loop points** plays the intro once and hard-wraps the encoded VAG repeat
  region without restarting the performance envelope. **Smooth instrument**
  adds a level-normalized curved crossfade and can derive a loop for non-looping sources;
  it is explicitly Beyond SPU.
- The reverb uses the documented PsyQ register programs and public SPU formula,
  but keeps its delay state in floating point. It does not yet reproduce every
  16-bit fixed-point multiply, truncation, saturation, or overflow edge.
- Its 22.05 kHz reverb-state update is adapted to arbitrary host rates with a
  simple averaged-input accumulator and held output. The PlayStation's 39-tap
  wet-path down/up-sampling FIR and alternating left/right cycle timing are not
  implemented.
- Mode changes intentionally clear the work area; dirty-memory transitions and
  their possible noise are reserved for a later research mode.
- Optional **SPU Voice Alchemy** spends two adjacent hardware voices per note.
  The first voice supplies a hidden or audible source-loop/noise modulator; the
  next voice receives the documented PMON pitch factor. Its one global Shift/
  Step noise clock and 12-note ceiling are hardware-shaped. The deterministic
  noise seed, floating-point sample path, host-rate wrapper, and user-facing
  PMON depth control are MooD-X research choices rather than bit-exact claims.

The implementation is newly written from public register tables and hardware
descriptions. PsyDoom, PlayStation1Vsts, and other reconstructions are treated
as comparison oracles, not copied implementation sources.

## Build

The Windows 1.0.0 build uses [JUCE 8.0.13](https://github.com/juce-framework/JUCE/tree/7c9d3783b127263d72bb65fe0a7e2dc8a02a7ac2).
The Windows corresponding-source archive includes that revision under
`frameworks/JUCE`. In a Git checkout, point CMake at the same JUCE revision:

```powershell
cmake -S . -B artifacts\build\RedCorridorMoodX `
  -G "Visual Studio 17 2022" -A x64 `
  -DRED_CORRIDOR_JUCE_DIR=D:\path\to\JUCE
cmake --build artifacts\build\RedCorridorMoodX --config Release
ctest --test-dir artifacts\build\RedCorridorMoodX -C Release --output-on-failure
```

Build outputs are placed under:

```text
artifacts/build/RedCorridorMoodX/RedCorridorMoodX_artefacts/Release/VST3/
artifacts/build/RedCorridorMoodX/RedCorridorMoodX_artefacts/Release/Standalone/
```

In the existing development workspace, use `20_Local_Workspace/artifacts`
in place of `artifacts` in the build commands and paths below. The installer and
deployment scripts detect that workspace layout.

### MSI and repeat deployment

The Windows MSI is a per-user installer. It places the VST3 in Steinberg's
development/user location and keeps local preservation media outside the
recursively scanned plug-in tree:

```text
%LOCALAPPDATA%\Programs\Common\VST3\Red Corridor MooD-X v1.0.0.vst3
%LOCALAPPDATA%\Gehenna2035\Red Corridor MooD-X\Assets\doom.chd
%LOCALAPPDATA%\Gehenna2035\Red Corridor MooD-X\Assets\Cache\Patches\
%LOCALAPPDATA%\Gehenna2035\Red Corridor MooD-X\Assets\Cache\Derived-44k\Patches\
```

WiX 6.0.2 is restored by the SDK-style installer project. WiX 6 participates
in the Open Source Maintenance Fee program, so the build script requires an
explicit acknowledgement after the builder has reviewed the applicable terms:

```powershell
.\scripts\Deploy-Local.ps1 -AcknowledgeWixOsmf -Quiet `
  -DoomImage 'D:\path\to\your\doom.chd'
```

That one-step command builds/tests the Release plug-in, produces
`artifacts\installer\Red-Corridor-MooD-X-<version>-win64.msi`, installs it,
optionally verifies and copies a selected CHD into the stable asset slot,
derives and verifies all 122 local patch WAVs, and then runs the Cubase 15
scanner when present. `chdman`, 7-Zip, and a local `psxdmh` executable are
external development/import tools; none is put in the MSI. To separate the
stages:

```powershell
.\scripts\Build-Installer.ps1 -AcknowledgeWixOsmf
.\scripts\Deploy-Local.ps1 -SkipBuild -Quiet
```

The release ZIP adds a guided `Setup.cmd` workflow. It presents the research
terms and preservation notice, prefers `doom.chd` beside setup, offers a file
picker and an optional stable CHD copy, invokes the MSI silently, then generates
both the authentic cache and a separately labelled transparent 44.1 kHz/24-bit
cache. Build it with:

```powershell
.\scripts\Build-Distribution.ps1 -AcknowledgeWixOsmf
```

For repeatable silent guided setup, use
`Setup-Red-Corridor-MoodX.ps1 -Quiet -AcceptTerms -DoomImage <path>`.

For a binary-only silent install when the stable CHD and cache already exist:

```powershell
  msiexec.exe /i '.\artifacts\installer\Red-Corridor-MooD-X-1.0.0-win64.msi' `
  /qn /norestart /L*V '.\artifacts\installer-logs\install-manual.log'
```

Deployment refuses to proceed while Cubase, a known scanner, or the standalone
build is running.

The MSI never owns `doom.chd`: repair, same-version redeployment, upgrades,
and uninstall leave it untouched. A different existing image is never
overwritten unless `-ReplaceAsset` is explicitly supplied, in which case the
deployment script uses same-volume atomic replacement and first preserves
timestamped `.chd` and provenance-sidecar backups. If MAME's external
`chdman.exe` is available, deployment verifies CHD integrity and a plausible
PlayStation Mode 2 disc layout; this does not claim to identify a specific
game, region, or revision. The installer includes a media notice, an asset
guide, and an **Open Assets Folder** Start-menu shortcut. See
[Installer and persistent local assets](docs/installer-and-local-assets.md).
The cache/restoration boundary and neural-research gate are recorded in
[RCMX-7 sample-cache restoration](docs/research/sample-cache-restoration.md).

## Use

Open the standalone build or insert the VST3 on an instrument track. The
plug-in discovers a complete 122-patch cache and generated patch catalogue
automatically; the CHD is not required during playback once preparation has
completed. Choose **Authentic 11.025 kHz / 16-bit** for the immutable decoded
reference or explicitly opt into **Derived 44.1 kHz / 24-bit**. The derived
mode is deterministic interpolation, not AI restoration and not newly recovered
detail. The list distinguishes gameplay SFX from score sources, reports
their recovered sequence/cue use, and marks the 26 music patches with native
VAG repeats. Select one patch and play it chromatically from MIDI or the
on-screen keyboard; the current performance root is C4.

**Native loop points - SPU data** is the evidence-backed boundary: a looping score source
plays its intro once and then repeats only its encoded internal loop; non-looping
sources remain one pass. It does not yet apply the source WMD tuning, note-zone,
pan, or register ADSR graph. **Smooth instrument - Beyond SPU** applies a modern
level-normalized seam and derives an audible loop for SFX or non-looping music, which
makes those sources playable as pads or percussive cycles. **One-shot** disables
repetition. With **FOLLOW SR** enabled, Release follows the packed WMD/SPU SR
register in the selected patch's C4 note zone. Linear release is measured to
zero and exponential release to -80 dB; values beyond the host range are safely
clamped. Disable FOLLOW SR to keep a manual release. A missing or malformed SR
falls back to 0.8 seconds.

**SPU Voice Alchemy** pairs voices `0->1`, `2->3`, through `22->23`, reducing
polyphony from 24 notes to 12. The preceding voice can reuse the selected loop
at a different tuning or read the shared SPU-style noise generator. **PMON**
sets how strongly it bends the following carrier; **Hear modulator** exposes
the normally hidden voice in the mix. Noise **Shift** and **Step** are global
because the console did not provide an independent noise clock per voice.

Choose one global reverb type, set wet depth and output gain, or select **Off**
to bypass the wet path while leaving the dry instrument audible.

MIDI Pitch Bend is 14-bit, per channel, and initially spans +/-2 semitones for
active and future notes. CC7 Channel Volume, CC11 Expression, and CC64 Sustain
also act per channel. CC1 Mod Wheel controls Release by default and disables
FOLLOW SR when moved; CC91 controls Reverb Depth. Right-click a visible control
to Learn, inspect, or remove an absolute 7-bit CC mapping. Conflicts move the CC
to the new target and are shown in the MIDI status line. See
[MIDI control and host mapping](docs/midi-control.md) for persistence, reserved
controllers, and the Cubase Quick Control order.

If the CHD is absent, invalid, or its complete cache is unavailable, MooD-X
reports DISABLED and produces safe silence. **Locate CHD** can select an
external image and **Rescan assets** retries discovery; cache generation stays
outside the plug-in process so no disc extraction or external tool is ever run
on Cubase's audio or UI thread.

The mode selector is intentionally not host-automatable because every change
clears the shared work area. The fixed research cache is decoded synchronously
when an instance opens; background loading is a later workflow improvement.
Active reverb modes report an unbounded tail to
the host because the Echo program's near-unity feedback can remain audible far
beyond a conventional fixed tail declaration.

## Research papers

- [PSX Doom audio architecture and instrument direction](docs/research/psx-doom-audio-architecture.md)
- [The Room Is an Algorithm: PlayStation SPU Reverb in Doom](docs/research/psx-spu-reverb-paper.md)
- [PSX Doom visual language for Red Corridor MooD-X](docs/research/psx-doom-visual-language.md)
- [RCMX-7 sample-cache restoration and installation boundary](docs/research/sample-cache-restoration.md)
- [MIDI control and host mapping](docs/midi-control.md)
- [Red Corridor MooD-X resource register](docs/research/red-corridor-mood-x-resource-register.v1.md)
- [Metadata-only report datasets](research-data/psx-spu-reverb-report-data.sql)

## Initial roadmap

1. Preserve source provenance, evidence grades, and metadata-only findings.
2. Build a user-supplied WMD/LCD source and instrument-graph inspector.
3. Implement a wet-only exact SPU reverb harness and capture comparable impulse responses.
4. Implement the playable 24-voice SPU/WESS core.
5. Validate against multiple independent implementations and local legal source media.
6. Develop an original or explicitly cleared factory bank.
7. Evaluate creative modules only when they expose a distinctive, evidenced
   WESS/SPU behavior rather than duplicating a general-purpose synthesizer.

## Asset and licensing boundary

Copyright © 2026 Gergely Szalay / Gehenna 2035.
MooD-X and its original application artwork are licensed under
[GNU AGPL version 3 only](LICENSE) (AGPL-3.0-only). MooD-X uses JUCE 8.0.13
under its AGPLv3 terms. Bundled fonts and third-party components keep their
own notices. In the application, open **Options → About / Help → Credits &
licenses** for attribution and the full license texts.

This repository must not contain retail discs, CHD/ISO images, extracted WMD/LCD/VAG banks, converted tracker modules, commercial SoundFonts, soundtrack renders, or other copyrighted game assets.

Importers should operate on user-supplied local media. Public examples and factory content must be original, public-domain, or explicitly licensed. Research metadata, hashes, measurements, register descriptions, aggregate statistics, and independently written code may be tracked with clear provenance.

The project owner's [PlayStation Doom preservation reference](https://archive.org/details/doom_playstation)
is recorded as preservation context, not source provenance, not used as an
installer download source, and not presented as permission to redistribute the
image. The plug-in does not parse the parked CHD inside Cubase. A
local deployment helper uses external `chdman`, 7-Zip, and `psxdmh` tools to
derive a user-owned WAV cache, which the plug-in reads safely at startup.

MooD-X is an independent project. Sony Interactive Entertainment and id Software
do not sponsor or endorse it and have no affiliation with it. PlayStation, Doom,
and referenced product names are trademarks of their respective owners. Their
names identify the systems and games studied. See the [artwork notice](assets/branding/README.md)
and [research credits](docs/ui-brand-credits.md).

## Project status

The 1.0 JUCE VST3 and standalone include a
metadata-labelled local patch catalogue, native loop-region sustain, and a clearly
separated smooth instrument mode. RCMX-10 adds an optional 12-note adjacent-pair
PMON/noise laboratory inside the same finite 24-voice pool. The source
path remains narrower than the planned full `SPU Exact` WMD/ADSR system.
