# Editorial consistency pass

2026-09-21. Presentation-only refinement following signed local checkpoint
`06065c6d37668ef47bcf4990d57bf28f4aef2561`.

## What changed

History's reading treatment now also covers Evidence and every Options page:
Library, MIDI, About/Help, the Alchemy history and Licenses. Shared text roles
make titles and section headings visibly stronger without introducing another
font family. Historical claims and their source distinctions are unchanged.

| Role | Face | JUCE height |
| --- | --- | --- |
| Reading title | MooDX Reading SemiBold (Crimson Pro 600) | 34 |
| Reading section heading | MooDX Reading SemiBold | 28 |
| Narrative/explanatory text | Crimson Pro Regular | 22 |
| Verbatim license notices | Crimson Pro Regular | 20 |
| Paths, mappings, technical data | Segoe UI | 17 |
| Reading-panel navigation | Segoe UI | 17 |
| Publication/category eyebrow | Segoe UI Semibold | 14 |

These are JUCE font heights, not physical cap heights or CSS pixel sizes. The
reading line-spacing factor is 1.22. History and Evidence share a maximum
660-logical-pixel column, with their patch title aligned to the text below.
The map reverb table retains its compact utility typography and numerical
precision; its introductory explanation receives the narrative face.

Options is 620 logical pixels wide with 26-pixel padding, a larger serif title,
a quiet brass rule and four equal-width navigation tabs. Explanations use the
reading face; paths and controller mappings remain utility text. All license
notices remain complete and verbatim. Refreshing Options preserves selection
and scroll when its text has not changed. Opening or navigating reading panels
does not reapply automatic sound settings.

## Masthead and original artwork

The MooD-X wordmark aligns with the library content beneath it. Its existing
Cinzel-derived face, 46-pixel height, tracking, gradient and glow are unchanged.
An italic Crimson Pro Red Corridor eyebrow reinforces the masthead structure.
The Gehenna2035 publisher mark now sits to the right: the original distressed
ankh/ring beside a restrained Cinzel brand name.

The supplied `Gehenna2035-V1.ai` and green-outline V2 masters were inspected as
complete PDF-compatible pages with Poppler. V1's original unoutlined ankh was
selected. `Tools/ExtractGehennaAnkh.py` pins the source digest and PyMuPDF 1.28.2,
retains drawing objects 0-113 as vector paths and fits their SVG viewBox. It
excludes the lettering/year and two tiny non-black artifacts. JUCE recolours
the black paths to aged brass and scales the mark uniformly at runtime.

The original Illustrator master is unchanged and is not bundled. The output
contains 114 paths, is 66,015 bytes and has SHA-256
`6e243e868b4f202a3b9f46b6193dae9cd17f929f3134bb7f367eb6a2e61838a5`.
Repeated extraction produced the same digest. Source identity, user reuse
authorization and the public-redistribution boundary are recorded in
`assets/branding/gehenna-ankh-provenance.json`. PyMuPDF is a development-only
extraction tool, not a plug-in dependency.

## Reading font derivation

`Tools/DeriveReadingFont.py` creates the genuine weight-600 instance from the
pinned original Crimson Pro variable font, using fontTools 4.63.0. The renamed
internal family is MooDX Reading, style SemiBold. Source timestamps and all
copyright/OFL records are retained. Original font files and license notices
are unchanged; the full Crimson Pro OFL remains available offline in Options.

The output `assets/fonts/MooDXReading-Semibold.ttf` is 107,976 bytes, SHA-256
`75487fc5fc63d3f3e28fb73e33a47a640e9152e714cd9758555bf39d4526eada`.
Repeated derivation produced the same digest. All 24 font/notice assets and
both renamed static derivatives are recorded in
`assets/font-and-notice-manifest.json`.

## Scope and verification

There are no sampler, DSP, processor, parameter, state-schema or MIDI-mapping
source changes. The playable keyboard, fixed note ranges, C4 root, note
ownership and resize/reopen behavior are preserved. Story access remains
explicit, without hover activation. Level warnings are unchanged and are not
automatic attenuation or hearing protection.

Builds use `artifacts/build/ui-editorial` with the neighbouring pinned JUCE
8.0.13 checkout. Full-window captures and the final delivery receipt live in
`artifacts/visual-qa/ui-editorial`. Earlier builds are retained. Nothing is
installed, uploaded or published.

Extended UI checks cover genuine embedded heading faces, text-role assignment,
exact text preservation, all license notices, Options refresh selection, and
every Options page at minimum/default/maximum sizes and 100%/150%/200% native
render scales. History and Evidence are also checked at minimum size, including
their scrollable ending. The existing control-value, browser, automatic/manual,
MIDI mapping, keyboard, missing-library and repeated-editor tests remain active.

Scale captures are native JUCE component renders, not live Windows DPI
switching or DAW-host testing. Audio comparisons run offline, without sending
sound to speakers or writing audio files. Public-distribution licensing
questions remain outside this local presentation pass.

Final results: all three core, sampler and processor/UI suites passed twice.
All 90 non-silent stereo comparisons against the preserved v0.9.1 checkpoint
were bit-identical, with unchanged plug-in identity and host parameter layout.
Eighty full-editor PNGs include the main and Options size/scale matrices,
keyboard breakpoint checks, reading pages, license notices and warning states.
All 24 font/notice lengths and SHA-256 digests match their manifest. The source
Illustrator digest and both previous typography-build binary digests are
unchanged.
