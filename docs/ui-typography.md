# Typography refinement

Historical record of the first typography pass. The later
[editorial consistency pass](ui-editorial.md) supersedes the Evidence/Options
font roles and masthead placement described here; the original results remain
recorded below.

2026-09-21. Presentation-only pass following signed checkpoint
`d077e9778e236f20ababa2d73f1055d2272e77ed`.

## Three typographic roles

- **Identity:** Cinzel at a genuine weight of 600, slightly tighter lettering
  and a compact warm glow. The unchanged Gehenna coin, charcoal/ivory/brass
  palette and restrained frame texture remain.
- **Operation:** Segoe UI Regular / Semibold for headings, patch names, controls,
  values, metadata, technical tables, evidence and license notices. Bahnschrift
  is no longer a fourth visual voice. The module ordinals are removed.
- **Reading:** embedded Crimson Pro for patch history and the Alchemy history
  page, with increased line spacing, clear sans-serif section headings and a
  maximum 660-logical-pixel patch-history reading column. Technical evidence
  remains sans-serif with a maximum 720-pixel column.

JUCE font heights: captions 12.5, controls 15, values 17, section headings 20,
technical body 17, narrative body 22. Patch titles use 27. These are JUCE font
heights, not a claim about CSS pixel or physical cap height. Small controls
never compress lettering to fit. Long patch names use ellipsis; full names
remain in the patch record and browser accessibility name.

Browser rows now give the name a full line, with patch number and Music/SFX
below it. Row height is 46; keyboard page navigation uses the actual row height.
The sounding patch remains visible above the modules. Inactive labels retain
78% opacity while their controls remain disabled. Output receives more width,
and the compact layout gives Alchemy more vertical room. The keyboard geometry,
note ownership and engine root naming are unchanged.

Fraunces and Shippori Mincho remain bundled for the brand but are not inserted
into this English interface simply to use every available font.

## Cinzel asset derivation

The original six upstream font files and all upstream notices remain unchanged.
The wordmark additionally embeds `MooDXInscription-Semibold.ttf`: a static
weight-600 instance generated from the pinned original Cinzel variable font.
Its internal family is renamed **MooDX Inscription**, style **SemiBold**.
Copyright and OFL name records are retained, and the complete Cinzel OFL
continues to be available under Options > Licenses > Cinzel.

`Tools/DeriveWordmarkFont.py` uses fontTools 4.63.0, verifies its input digest,
selects the real `wght=600` interpolation coordinate, preserves timestamps and
renames the family/style records. It is a development-only asset tool, not a
runtime dependency. Running it twice reproduced the same SHA-256:
`db01a293fbd61f499d930dc9a5fdb369bfb59fd26488ec5e40d9d1d75f2814a1`.
The output is 77,268 bytes. Source, transformation and all 23 font/notice hashes
are recorded in `assets/font-and-notice-manifest.json`.

## Scope and verification

No sampler, DSP, processor, state schema, parameter identity/range/default/order
or MIDI mapping code changes are part of this pass. Historical content, source
links, explicit-only story access and level warnings are preserved. No automatic
attenuation or hearing-protection feature has been added.

Builds use the fresh `artifacts/build/ui-typography` directory and the pinned
neighbouring JUCE 8.0.13 checkout. Earlier builds and the open standalone are not
replaced. Full-editor captures and the delivery receipt are under
`artifacts/visual-qa/ui-typography`.

The automated checks include readable value widths at parameter extremes,
embedded face identity, exact preservation of history text, browser navigation,
automatic/manual state, MIDI mappings, keyboard range/ownership, repeat editor
opening, missing libraries, long names and complete-window renders at minimum,
default and maximum sizes at 100%, 150% and 200%.

The scale captures are native JUCE component renders, not live Windows DPI
switching or DAW-host testing. Audio comparison runs offline and does not send
sound to speakers. Installation and publishing remain separate.

Final results: core, sampler and processor/UI suites passed twice. All 90
non-silent stereo comparisons against the preserved v0.9.1 checkpoint were
bit-identical; plug-in identity and host parameter layout were unchanged.
Forty full-editor images include the size/scale matrix, both sides of the
keyboard octave breakpoint, history page endings, the minimum-size level
warning, long names and offline license content. All 23 font/notice manifest
entries matched their recorded lengths and SHA-256 digests.

The new font assertions also caught value labels created before inheriting the
editor's look-and-feel. Their initialization now explicitly refreshes the
inherited style; minimum, zero and maximum value strings fit at every supported
window size without horizontal compression. The Output value area is 8 pixels
wider so `-24.0 dB` remains complete.
