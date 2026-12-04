# Brand, licenses and historical reading

Historical record of the first brand pass. The subsequent
[typography refinement](ui-typography.md) supersedes its heading-font choice
and adds a separately identified static Cinzel derivative.

MooD-X 1.0 moved credits and complete offline notices to **Options →
About / Help → Credits & licenses**. See the [application license](../LICENSE) and
[artwork notice](../assets/branding/README.md) for the release terms.

2026-09-20. UI-only refinement on top of signed feedback checkpoint
`4212304afbafe1c2832a64f4ddc305a423dd4f1b`.

## What is included

- Options has a fourth, focusable Licenses tab. A grouped selector separates
  the private build's status, bundled software, bundled fonts and research credits.
  Copyright/license notices are embedded in both standalone and VST3; reading them
  requires neither an internet connection nor external files.
- Cinzel supplies the wordmark. Gold stops and glow are adapted from the
  [Gehenna2035 title](https://gehenna2035.com/), specifically the local brand
  theme's `assets/css/site/overridedescription.css`. No website image is copied.
  Utility text remains Segoe UI and module headings remain Bahnschrift.
- Four Gehenna font families are embedded: Cinzel, Crimson Pro, Fraunces and
  Shippori Mincho. Crimson Pro/Fraunces also include italic variable faces;
  Shippori includes Regular only, avoiding three extra large CJK weight files.
  Fonts are not installed on the user's system.
- Patch History and Map reverb offer a named, focusable map selector and an
  explicit Open map guide action. Selecting a table row prepares the matching
  guide, but neither launches a browser nor changes sound. Evidence has no
  duplicate navigation. Unmapped patches receive no speculative associations.

## Font and notice provenance

Fonts are unmodified upstream TTFs, with simpler local filenames, from
[Google Fonts revision e44c4b0](https://github.com/google/fonts/tree/e44c4b011a820c2cbe2fd2cfa8052037d7edb571/ofl).
Each family's complete SIL OFL 1.1 and copyright notice is included. Binary
SHA-256 digests, exact source filenames and notice paths are recorded in
`assets/font-and-notice-manifest.json`.

Framework notices come from the neighbouring JUCE 8.0.13 checkout at
`7c9d3783b127263d72bb65fe0a7e2dc8a02a7ac2`. The Windows build uses JUCE,
VST3 SDK, FLAC, Ogg/Vorbis, JPEG, PNG, zlib, HarfBuzz, SheenBidi and PreSonus
interface declarations. FLAC/Ogg are enabled by JUCE defaults; ASIO and the
optional MP3 decoder are disabled. The framework's upstream README also
mentions other-platform dependencies: that list is preserved as upstream text,
not presented as the current binary's dependency inventory.

This addition does not select a distribution license for MooD-X or confirm a
commercial JUCE entitlement. Public release still requires an owner decision
on the project's terms and applicable JUCE licensing. Research credits do not
confer rights to retail Doom media.

The complete AGPLv3 text is also included as one JUCE licensing option, from
SPDX's license-list-data distribution. This is explicitly not a declaration
that MooD-X has selected that license. Commercial JUCE terms remain linked.

## Hear modulator: evidence and non-claims

There is no bundled library called HEAR. Alchemy and its Hear modulator switch
are MooD-X code in `Source/Sampler/SpuVoiceAlchemy.cpp` and `PsxSampler.cpp`.

The [public SPU reference](https://psx-spx.consoledev.net/soundprocessingunitspu/#1f801d90h-voice-023-pitch-modulation-enable-flags-pmon)
describes adjacent-voice pitch modulation and independently muted output.
This explains why a modulator can affect pitch without being audible.

The JRPG connection is independently reconstructed driver evidence:
[VGMTrans AKAO sources, pinned revision 3367317](https://github.com/vgmtrans/vgmtrans/tree/33673176917c122627d4c317b69130c4ffbdffcc/src/main/formats/Akao).
`AkaoSeq.cpp` decodes pitch-modulation and noise controls.
`AkaoScanner.cpp` identifies driver versions for several Square games.
This establishes a driver-level research connection, not actual use in a
particular cue and not a claim that Doom used PMON. No VGMTrans code or game
sequences were copied into this implementation.

About / Help now offers a dedicated Alchemy reading page, with sections for
the hardware idea, JRPG connection, MooD-X's extensions, the audition switch,
level caution and evidence boundaries. Its two source buttons open only on
explicit action. The pre-existing loud-noise warning remains; no gain changes,
limiter, DSP repair or hearing-protection guarantee has been introduced.

BodbDearg's [PsxReverb / PlayStation1Vsts](https://github.com/BodbDearg/PlayStation1Vsts)
is a comparison reference, not a bundled plug-in. MooD-X's similarly named
reverb implementation remains its own code. PsyDoom is reconstructed map
evidence; [psxdmh](https://github.com/ben-michell/psxdmh) is an external
preparation tool. They are clearly separated from compiled dependencies.

## Map references

Map metadata and URLs come from [ClassicDOOM's PlayStation atlas](https://www.classicdoom.com/psxmaps.htm).
All 59 linked HTML guide pages returned HTTP 200 with PlayStation map titles
on 2026-09-20. Page titles and response statuses are recorded with local QA.
No atlas images or article text are bundled.

Console numbering is retained: e.g. MAP31 is Entryway, not PC Doom II's MAP31.
Final Doom's separate atlas entries are excluded. The research table's entry
60 receives no invented retail-map identity or link. The reverb tables and
automatic selection algorithm are unchanged.

DoomWiki denied automated retrieval with HTTP 403 during research; no guessed
article URLs or access-control workarounds were used. ClassicDOOM provides
verified, version-specific outbound references.

## Verification

The added tests cover embedded typeface identities, complete offline font
notices, all software-notice entries, all 59 map identifiers, unknown-map
handling, explicit-only URL opening, topic/credit selection, minimum-size
presentation and unchanged automatic sound settings. Existing keyboard,
browser, state, MIDI mapping, processor, sampler and core suites remain in use.

New output is built in `artifacts/build/ui-brand-licenses` because the earlier
standalone preview was open. Screenshots and the final receipt are under
`artifacts/visual-qa/ui-brand-licenses`. No installation or publishing is part
of this change.

Final checks: all three suites passed twice; 90 non-silent stereo comparisons
against the preserved v0.9.1 checkpoint were bit-identical, with plug-in identity
and host parameter layout unchanged. There are 37 full-editor captures covering
the main size/scaling matrix, keyboard boundaries, history, map table, Alchemy
help and licenses. Tests did not send audio to speakers or write audio files.
Snapshots are native component renders at 100%, 150% and 200%, not a claim of
live Windows DPI switching or DAW-host testing.
