# MooD-X UI redesign

## Local safety checkpoint

- Research/catalogue checkpoint: `9b8e6123d8a311efcd7c4a40b80a4f0b6cb4b024`.
- v0.9.1 application checkpoint: `84fe2d160fb3cdb6479759f10b36f4ad02db1abb`.
- Both commits verified with Geris's GPG key
  `B6388884210157C8495CE1ADD6F38C36079AD2AA`.
- Work branch: `codex/moodx-ui-redesign`, created from the second checkpoint.
- Baseline: `artifacts/build/ui-baseline`; intermediate preview:
  `artifacts/build/ui-redesign`; final deliverable: `artifacts/build/ui-delivery`.
- All builds and commits stay local. No installation, publishing, remote push,
  retail media, generated audio, cache, or build output is part of the commits.

## Presentation and interaction

The native JUCE editor defaults to 1120 × 720, with limits of 960 × 640 and
1600 × 1000. The original Gehenna ankh coin, procedural charcoal frame grain,
warm ivory, aged brass and ember-red selection define the surface. No Doom
artwork or texture files are included. Font choices are Bahnschrift and Segoe UI.
The browser is one third of the width; Playback and Reverb sit above Alchemy,
with a separate right-side Output fader.

All / Loops / One-shots classify by native-loop metadata, not playback mode.
All is ordered as Loops then One-shots, each by patch ID. Headings are not
selectable by mouse, list navigation or accessibility. Search matches names,
numbers, usage, role and recovered map/reverb text. Filtering does not select a
sound; the selected patch remains named above the controls.

Patch records open only on request: right-click a browser row, press Shift+F10
on the selected browser row, or use the main information button for the playing
patch. There is no hover timer or Pin mode. Context clicks never select or
audition the inspected patch. Escape, Close and outside clicks dismiss the card.

The larger record has History, Map reverb and Evidence sections. The map table
has one row per map, in map-number order, with original program, percentage
depth, raw register and the Auto audition choice. Original assignments remain
explicitly separate from current controls. Historical background and provenance
come from the existing catalogue, reconstructed-source table and local research
papers; missing information is not filled in with invented associations.

The title uses an original, heavier Bahnschrift vector wordmark with a forward
rake, metal gradient, ember shadow and fine cut. No Doom logo artwork is used.

Release, Crossfade, Reverb amount and Pitch modulation use rotary controls.
Tuning has a visually centred zero without changing its -48…+24 parameter
range. Noise Shift snaps to integer steps and Noise Step offers the four
existing choices. Native slider value entry, Shift fine adjustment, double-click
parameter defaults, keyboard focus and right-click MIDI Learn remain available.
Unfocused sliders ignore wheel changes. Combo boxes do not enable wheel changes.

Release and Reverb expose Auto / Manual. UI edits and mapped MIDI controllers
disable following; internal automatic assignments do not. Missing evidence
retains current values. Editor creation, story interaction, search, browser
refresh, Options page changes and rescanning the same library do not reapply
automatic settings. Reverb auto-selection remains an explicit patch-selection
or Auto-enable action. The Alchemy module stays visible while disabled, and
changing its source does not change the module geometry.

Hear modulator carries an always-visible experimental warning and detailed
help before it is enabled. Active Shared noise monitoring gets a stronger
coloured warning. Options > About / Help explains the potentially very loud
output, including switching sources while monitoring. These are warnings, not
a limiter: no gain, parameter defaults, DSP, or saved sound is silently changed.

Options contains Library, MIDI and About / Help, including sample format,
source/cache locations, rescan, research links and explanatory material.
The JUCE standalone host's separate audio-device Options button is unchanged.

## Keyboard

The frame reserves 104 logical pixels at minimum/default height and grows to
124 at maximum height. Its end cheeks are 32 pixels; the top rail is 23 pixels
and bottom lip 7 pixels. Usable width is editor width minus 104 pixels.

Below 1026 usable pixels, the range is C1–C7: MIDI 24–96, exactly 43 white
keys including the terminal C. At 1026 pixels or more, it is C0–C8:
MIDI 12–108, exactly 57 white keys. Thus the editor breakpoint is **1130 pixels**
and the default 1120-pixel editor uses six octaves. Key width is usable width
divided by the actual white-key count; the terminal C ends at the right edge.
MIDI 60 is labelled **C4**, with a restrained root mark. Wheel scrolling is
disabled. Source metadata, root pitch and synthesis behavior are unchanged.

A separate UI-note state bridges to the processor keyboard state. Resizing,
focus loss and destruction release UI-owned notes only; externally held notes,
including the same pitch/channel, are not released by the UI gesture ending.
Incoming MIDI is included in the displayed pressed state.

## Compatibility boundary

The sound engine and parameter-layout function are unchanged. Plug-in identity,
host parameter IDs/order/names, ranges, defaults, automation flags, MIDI learn
targets and mapping persistence remain compatible. The only persistent browser
extension is non-automatable BROWSER schema 2 with category 0/1/2; the old
`nativeLoopsOnly` field is retained and legacy states migrate to All or Loops.
Search is deliberately temporary.

Processor changes are limited to browser/metadata presentation, MIDI manual
following semantics for Reverb, and avoiding a Release reset on library refresh.
No synthesis, pitch, interpolation, loop, voice allocation or reverb algorithm
was changed. Existing SPU approximation and evidence boundaries still apply.

## Reproducible verification

Validated locally on 2026-09-20: Core, Sampler and Processor/UI suites all pass
twice consecutively; the feedback-refined VST3 passes all 90 exact audio
comparisons against the signed checkpoint. Thirty-three complete editor
captures are stored under `artifacts/visual-qa/ui-feedback`. The first redesign's
27 captures remain under `artifacts/visual-qa/ui-redesign`. Generated evidence
remains ignored.

Use a fresh build directory. The old pre-redesign cache points at a former
checkout location. Locally validated toolchain: MSVC 19.36, Visual Studio 2022
BuildTools, x64 Release, and the neighbouring JUCE checkout:

`../l3-atlas-survey/frameworks/JUCE`

```powershell
cmake -S . -B artifacts/build/ui-delivery -G "Visual Studio 17 2022" -A x64 -DRED_CORRIDOR_JUCE_DIR=../l3-atlas-survey/frameworks/JUCE
cmake --build artifacts/build/ui-delivery --config Release --parallel 4
$env:MOODX_UI_SNAPSHOTS = "$PWD/artifacts/visual-qa/ui-feedback"
ctest --test-dir artifacts/build/ui-delivery -C Release --output-on-failure
```

The baseline's existing Core, Sampler and Processor suites passed before the
redesign. Processor tests now also run the native UI assertions in
`tests/UiTests.cpp`: grouping/search, selection stability, category migration,
Auto/Manual transitions, no refresh side effects, right-click inspection without
selection, absence of hover cards, section navigation/dismissal, map-table
assignments, visible modulator warnings, repeated editor creation, missing-library handling, control bounds,
keyboard edge geometry, black-key hits, glissando and input ownership.

Snapshots cover minimum/default/maximum sizes at 100%, 150% and 200%, both sides
of the keyboard breakpoint, source/noise controls, long names, empty results,
missing libraries, incoming C4 MIDI, Options and story details. They contain the
entire editor including its bottom edge. These are JUCE render-scale captures,
not a claim that Windows display settings were changed on the user's desktop.
Native standalone launch and the full live window were additionally inspected.
The Computer Use helper declined live inputs because it detected user activity;
interactive behavior was therefore exercised by the native component tests.

`RedCorridorMoodXAudioComparison` loads the checkpoint and redesigned VST3s in
an isolated local host. It compares plug-in identity and host parameter IDs,
order, names, defaults, steps, automation flags, units and value text. It restores
the same state and compares floats bit-for-bit for 90 non-silent stereo renders:
patches 0/87/114 × Native/Smooth/One-shot × Alchemy off/source/noise/source with
monitor/noise with monitor ×
44.1/48 kHz. MIDI exercises overlapping notes, pitch bend, sustain and release.
No sample audio is written to disk or sent to an audio device. Matching the
checkpoint proves unchanged output, not a safe monitoring level.

```powershell
& "./artifacts/build/ui-delivery/RedCorridorMoodXAudioComparison_artefacts/Release/RedCorridorMoodXAudioComparison.exe" "./artifacts/build/ui-baseline/RedCorridorMoodX_artefacts/Release/VST3/Red Corridor MooD-X v0.9.1.vst3" "./artifacts/build/ui-delivery/RedCorridorMoodX_artefacts/Release/VST3/Red Corridor MooD-X v0.9.1.vst3"
```

Full host-session testing in Cubase and native mixed-monitor DPI transitions
remain sensible installation-stage smoke checks; neither an installation nor
changes to the user's DAW or Windows settings are performed here.

## Feedback refinement checkpoint

The first signed redesign remains available at
`468c33524ee3fc6170050243183aee9db09a9be2`. The subsequent refinement removes
hover cards, expands source records, strengthens the title and warns about
experimental monitoring. Its code changes are presentation-only, with no
processor, parameter-layout or engine changes. Updated binaries remain in
`artifacts/build/ui-delivery`; new complete editor captures are in
`artifacts/visual-qa/ui-feedback` so the original captures stay intact.

The keyboard test fixture temporarily uses its own non-activating topmost
window. JUCE verifies real mouse hit areas through Windows `WindowFromPoint`;
an unrelated foreground window could previously obscure the fixture and cause
false black-key/glissando failures. This adjustment is confined to tests; it
does not make the instrument window topmost or change keyboard playback.
