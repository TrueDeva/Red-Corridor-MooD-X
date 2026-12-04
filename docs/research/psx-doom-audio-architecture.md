# Red Corridor MooD-X: PSX Doom Audio Architecture and Instrument Direction

Generated: 2026-07-15<br>
Status: evidence-backed research brief with a bounded v0 implementation<br>
Product boundary: separate research instrument, not an L3 Atlas Survey pivot

Companion paper: [The Room Is an Algorithm: PlayStation SPU Reverb in Doom](psx-spu-reverb-paper.md)

## Executive finding

The PlayStation Doom level score was not prerecorded and it was not "just samples." The defensible description is a **real-time WESS/SPU sample synthesizer**:

```text
WMD timed events
  -> instrument and note-zone lookup
  -> VAG/PSX-ADPCM sample in a per-song LCD bank
  -> one of 24 SPU voices
  -> pitch/resampling + loop flags + ADSR + volume + pan
  -> optional routing into one shared SPU reverb
  -> stereo mix
```

The source timbres were recorded or otherwise prepared samples, often deliberately low-rate and heavily transformed. The game then triggered, repitched, looped, enveloped, panned, mixed, and reverberated them in real time. Seven separately mastered CD-audio tracks bypassed that path for the title, menu, credits/demo, intermission, Club Doom, and finales.

The strongest direct proof of live effects is in the recovered game tables: the same WMD sequence and the same `MUSLEVn.LCD` sample bank can be reused with different SPU reverb algorithms and depths on different maps. That would be impossible if the entire ambience were baked into the samples.

The practical Red Corridor MooD-X concept is therefore **a WESS-aware SPU research instrument**, not a granular synth and not merely an SF2 player. The v0.2 granular experiment was later retired because it exposed little that was distinctive to the WESS/SPU architecture.

## Evidence hierarchy

This report separates sources by evidentiary weight.

| Grade | Evidence | What it can establish |
|---|---|---|
| A | User-supplied retail disc image, verified and locally extracted | Actual disc layout, WMD/LCD inventory, CD-audio tracks, sequence/instrument counts |
| A | Reconstructed/annotated source paths in PsyDoom and PSXDOOM-RE | Runtime loading, WESS voice handling, SPU reverb setup, map assignments |
| A/B | `psxdmh` parser and renderer, checked against the local WMD/LCD files | WMD event vocabulary, patch zones, ADSR/tuning, sequence behavior and anomalies |
| B | Aubrey Hodges interviews | Composition intent, source recording, memory constraints, downsampling and reverb importance |
| B | PsyDoom's documented FL Studio reconstructions | Reproducible WMD/LCD-to-DAW reconstruction procedure |
| C | CantSleep's PSXMUS Impulse Tracker conversion | Useful musical and artifact comparison, but not proof of native engine semantics |

The linked ZDoom forum currently presents an anti-bot interstitial to automated readers. The local `PSXMUS.zip`, its included readme, and an [archived copy of the thread](https://web.archive.org/web/20250120123108/https://forum.zdoom.org/viewtopic.php?t=66525) are sufficient to identify the conversion and its stated purpose without attempting to bypass the interstitial.

## Direct inspection of the supplied sources

### Intake integrity

The source media remain local and untracked under `.inbox/`.

| File | Bytes | SHA-256 |
|---|---:|---|
| `.inbox/doom.chd` | 182,311,390 | `DF88DA9F3B5130CE7FB5ADB99A8314B63DD4D66B1360B00C675AA9E36F1D6EB1` |
| `.inbox/PSXMUS.zip` | 34,950,545 | `0B9F36B088DCE93B09C4880FBBF7F69D57D32C340BAE92F8798AA2DF2D873397` |

The CHD was verified with MAME `chdman` 0.288. It is a v5 mixed-mode image with combined SHA-1 `cd12b931c89f0d6f6ddcc2643e90c41ad96f5148` and data SHA-1 `1d29a098eb48c49e3b2b50dc13ef54f9beb03b67`. It contains one MODE2 data track and seven audio tracks. The data track was extracted into temporary research storage with `dumpsxiso`; no extracted game assets are being filed in the repository.

### Mixed-mode disc layout

| Track | Type | Frames | Approx. duration | Recovered name / use |
|---:|---|---:|---:|---|
| 1 | MODE2_RAW data | 35,789 | 7:57.187 | PlayStation executable, WMD/LCD data and game assets |
| 2 | CD audio | 14,344 | 3:11.253 | `DOOMMAIN` / title |
| 3 | CD audio | 8,844 | 1:57.920 | `DMSELECT` / main menu |
| 4 | CD audio | 17,854 | 3:58.053 | `CREDITS` / credits and demo |
| 5 | CD audio | 15,611 | 3:28.147 | `COMPLETE` / intermission |
| 6 | CD audio | 9,752 | 2:10.027 | `DOOMRAVE` / Club Doom |
| 7 | CD audio | 4,187 | 0:55.827 | `DOOM1FIN` / Doom 1 and Final Doom finale |
| 8 | CD audio | 17,245 | 3:49.933 | `FINALE1` / Doom II finale |

Each audio track declares a two-second pregap. The mapping agrees with [PsyDoom's CD track table](https://github.com/BodbDearg/PsyDoom/blob/master/game/Doom/Base/s_sound.cpp) and [psxdmh's CD music documentation](https://github.com/ben-michell/psxdmh/blob/master/doc/music.md#cd-music). Club Doom is the exceptional normal gameplay map using CD audio; ordinary level ambience uses WMD/LCD/SPU playback.

### Native PlayStation Doom music data

The extracted retail data track contains:

| Asset | Local observation |
|---|---:|
| `DOOMSND.WMD` | 55,502 bytes |
| WMD instruments | 127 |
| WMD sequences | 110 |
| SFX sequences | 0-89 |
| Music sequences | 90-109: 20 cues |
| Per-cue music banks | `MUSLEV1.LCD` through `MUSLEV20.LCD` |
| Music-bank sizes | 61,232-136,496 bytes; mean 97,321.6 bytes |
| Common `DOOMSFX.LCD` | 177,104 bytes |
| Tracks per music sequence | 1-3 |

The WMD defines 37 instrument IDs in the music range, 90-126, referring to 36 unique sample patch IDs. Ten instruments contain more than one note zone; the largest has 11. These are not merely duplicated samples. A zone can change key range, level, root/fine tuning, pan, bend sensitivity, priority, flags, and the two packed SPU ADSR registers. Some adjacent zones overlap at a boundary note, so an importer must preserve the original matching rule rather than flattening the bank to one generic sample preset.

For example, instrument 92 uses one sample patch across seven note ranges while gradually moving pan and changing level and ADSR. It is effectively a note-dependent spatial/envelope instrument. This is exactly the kind of WESS behavior that a basic SoundFont audition can conceal.

### Native loop corpus and patch roles

The local packed LCD contains 122 patch IDs. WMD usage and native VAG flags
divide them cleanly:

| Patch range | Runtime role | Native repeat result |
|---|---|---:|
| 0-85 | Gameplay SFX | 0 of 86 loop |
| 86-121 | Music sources | 26 of 36 loop; 10 are one source pass |

The native music loops are patches 87, 89, 91, 93, 95-106, 109, 110, 112,
114, 115, and 117-121. Non-looping music sources are 86, 88, 90, 92, 94,
107, 108, 111, 113, and 116. A decoded patch WAV therefore contains an intro
and one pass through its repeated body; looping that complete WAV retriggers the
intro and is not equivalent to SPU playback. Correct native sustain plays frame
zero once, wraps `loopEnd -> loopStart` without restarting ADSR, and continues
wrapping during the release stage.

The deployment research cache now preserves these boundaries as metadata. One
16-byte PSX ADPCM block decodes to 28 PCM frames, so the catalogue records exact
decoded-frame positions alongside WMD song/track/instrument use, tuning, pan,
priority, flags, and raw ADS/SR registers. The catalogue contains no sample
payload and can be audited without committing retail media.

### Release evidence at the performance root

MooD-X no longer treats 0.8 seconds as the universal score release. The WMD
catalogue already preserves each note zone's packed SPU `SR` register. On patch
load and selection, **FOLLOW SR** chooses the first recovered zone containing
the performance root C4 (MIDI 60), or the first zone only when C4 is not covered.
It decodes release mode and shift with the 44.1 kHz SPU envelope update model.

Linear release is timed until the envelope reaches zero. Exponential release
is reported at -80 dB, because the asymptotic hardware curve has no musically
useful exact-zero time. Frozen or exceptionally long evidence is capped at the
plug-in's 30-second host parameter limit and identified in the control tooltip.
The old 0.8-second value remains a safe fallback for absent/malformed evidence,
and disabling FOLLOW SR makes a saved or manually edited value authoritative.

### Native timed event vocabulary

The independent [`psxdmh` music-stream parser](https://github.com/ben-michell/psxdmh/blob/master/src/music_stream.h), exercised against the supplied WMD, identifies these shipped event types:

- note on with note and velocity;
- note off;
- instrument selection, fixed redundantly in the track header;
- pitch bend applied to active voices;
- track master volume;
- track pan offset;
- marker, jump/repeat and end-of-stream;
- two rare unknown commands for which the renderer's author found no audible effect.

Patch-time settings provide sample selection, note zones, level, pan, tuning, bend range, priority, and SPU ADSR. VAG/PSX-ADPCM block flags provide sample loop start/end behavior. This makes the architecture tracker-adjacent, but it does not prove that Hodges used an Impulse Tracker-style pattern editor.

## Samples versus real-time effects

### Confirmed static or offline material

- Recorded, synthesized, reversed, distorted, or otherwise prepared source sounds.
- Deliberately low sample rates and PSX ADPCM encoding.
- Sample loop flags/points encoded in the sample data.
- Root pitch, fine tuning, key zones, envelope registers, pan and level stored in WMD instrument definitions.
- Seven Red Book/CD-audio mixes prepared outside the gameplay sequencer.

### Confirmed real-time behavior

- WMD timing, note-on and note-off.
- Note velocity and track volume multiplication.
- Track and patch pan.
- Pitch transposition, pitch bend and hardware pitch clamping.
- PSX ADPCM decode and four-tap Gaussian interpolation/resampling.
- Per-voice SPU ADSR.
- Sample looping.
- Zone/layer selection.
- Allocation and priority-based stealing across a finite pool of 24 SPU sample voices shared by music and sound effects. Retail music uses priority `0x80` while SFX uses `0x64`; the recovered allocator only steals an equal-or-lower-priority voice, so SFX does not normally displace an active music voice, while music can displace SFX.
- Voice routing into a shared hardware reverb.
- Global reverb algorithm and left/right depth selected during map loading.
- Final stereo mixing at 44.1 kHz; the SPU reverb stage itself updates at 22.05 kHz in the reconstructed core.

### Not evidenced in the PS1 Doom music path

- Granular synthesis.
- Time stretching.
- Spectral processing.
- Runtime sample slicing in the modern sampler sense.
- A music filter or subtractive-synthesis oscillator bank.
- SPU noise generation, voice-to-voice pitch modulation, or sweep-volume mode. PsyDoom's simplified SPU explicitly implements everything PlayStation Doom requires while omitting those three facilities.
- Composition-driven chorus, pedal, or continuously automated reverb depth. WESS contains generic command hooks, but the PlayStation driver handlers relevant here are empty or the shipped music does not use them.

### Strongest proof that reverb is live

The original-compatible table in [PsyDoom's old sound module](https://github.com/BodbDearg/PsyDoom/blob/master/game/Old/Doom/Base/Old_s_sound.cpp) pairs a sequence/bank with a reverb mode and depth at map load. Reused material receives different settings, including:

- sequence 90 / `MUSLEV1.LCD`: Space at `0x0FFF`, Hall at `0x1FFF`, or Studio C at `0x2FFF`;
- sequence 91 / `MUSLEV2.LCD`: Space at `0x0FFF` or Hall at `0x1FFF`;
- sequence 94 / `MUSLEV5.LCD`: Studio A at `0x23FF` or Studio C at `0x2FFF`;
- sequence 102 / `MUSLEV13.LCD`: Space at `0x0FFF` or Hall at `0x1FFF`;
- sequence 108 / `MUSLEV19.LCD`: Hall at `0x1FFF` or Studio C at `0x2FFF`.

The runtime calls the SPU reverb initializer before loading and starting the selected sequence. The initializer programs the reverb registers, sets left/right depth, reserves the required work area in the 512 KiB SPU RAM, enables reverb routing on voices, and then begins playback. The same dry source can therefore acquire a materially different space without changing its WMD or LCD data.

Sector flags can disable reverb for positional **sound effects** in particular areas. They do not swap the music's global algorithm as the player walks. This distinction corrects a loose comment in one offline renderer and should be retained in MooD-X's evidence notes.

## How the score was plausibly made

### Established by the composer

In interviews, Aubrey Hodges describes working with tiny per-piece sample banks, writing/sequencing against the target hardware, deliberately downsampling sounds, and exploiting the PlayStation's unusually effective reverb. He describes the result as a contrast between low-fidelity source material and high-quality spatial processing. He also says the ambient pieces were organized by degrees or environments of darkness and then auditioned/assigned, rather than every cue being composed narrowly for one map. See [The Ongaku interview](https://www.theongaku.com/posts/doom-64-composer-aubrey-hodges) and the [Shacknews interview](https://www.shacknews.com/article/117361/moving-forward-composer-aubrey-hodges-on-doom-64s-haunting-soundtrack). The specific testimony about turning a plasma-gun sound into music concerns *Doom 64*; it is design context, not proof that PlayStation *Doom* reused that literal SFX patch. The inspected PSX image keeps SFX and music in distinct patch ranges, with no byte-identical PCM found across that boundary.

### Reconstructed production chain

The evidence supports this practical workflow:

1. Record or synthesize source noises: machinery, breath, voice, metal, environmental recordings, and possibly game-derived material where separately evidenced.
2. Transform important sounds offline: reverse, slow, distort, edit, layer, or otherwise make them unrecognizable.
3. Reduce sample rate intentionally, choose loop points, and encode to PSX ADPCM.
4. Build a tiny song-specific LCD bank so only the needed material occupies SPU RAM.
5. Define WMD instruments with sample IDs, note zones, root/fine tuning, pan, level, priority and SPU ADSR.
6. Sequence sparse note events, pitch motion, silence, retriggers and repeats directly against the target playback constraints.
7. Assign the cue and its sample bank to maps; select an SPU Space, Hall, or Studio reverb and depth per assignment.
8. At runtime, load that bank, perform the sequence through the shared 24-voice SPU, and mix the dry voices with live reverb.
9. Use separately mastered CD audio for the presentation cues and Club Doom.

Steps 1-2 are partly inferential for individual timbres because the original source session files are not public. Steps 3-9 are strongly supported by the disc data, source reconstructions, tools and composer testimony.

### The characteristic artifacts

The sound is produced by a stack of constraints, not one magic codec:

- low source rates create aliasing, chirps and reduced bandwidth when transposed;
- PSX ADPCM adds quantization and predictor artifacts;
- Gaussian interpolation colors transposition;
- hard sample loops and unusually long ADSR stages turn recordings into sustained instruments;
- pitch bends include a WESS downward-bend quirk with an extra semitone offset;
- the SPU caps playback at four times its base output rate, and several cues request notes beyond that limit;
- sparse triggers leave long stretches in which loops, releases and reverb carry the composition;
- 24-voice contention is priority-ordered: music can displace lower-priority SFX, while SFX normally cannot steal active music voices;
- the shared reverb adds stereo depth to sources that can otherwise be effectively mono;
- the reverb work area consumes the same 512 KiB memory budget needed by samples.

These are first-class MooD-X parameters and test conditions. They should not be hidden behind a generic "lo-fi" macro.

## What the supplied PSXMUS conversion proves—and what it does not

`PSXMUS.zip` contains CantSleep's community add-on:

- 30 Impulse Tracker modules totaling 10,661,015 bytes;
- four 44.1 kHz OGG files for CD-audio material;
- an optional four-MP3 anniversary replacement pack;
- a readme crediting Aubrey Hodges and Erick194/Gerardo194 for the ripping work.

The 30 modules cover the 20 PlayStation Doom sequenced cues plus the 10 additional Final Doom cues. Across the modules there are 59 instrument/sample instances, one to three per cue, with 47 unique PCM payload hashes. Forty-nine instances loop and ten are one-shots. The embedded PCM is mono signed 16-bit, predominantly represented at 22.05 kHz, with some 11.025 and 44.1 kHz material.

The conversion is extremely sparse: median populated-row occupancy is about 4.86%, while looped samples and sustained envelopes bridge long event-free spans. Its dominant tracker operations are precise note delays, pitch slides, note-on/off, velocity and occasional pan. The median post-release tail is roughly 15.5 seconds. This supports the musical model of **long looped sources + sparse triggers + pitch movement + long release + shared space**.

It does **not** establish that the retail engine ran Impulse Tracker modules or used IT pattern semantics. The included readme explicitly calls the modules conversions made to save space and notes behavior changes such as looping Final Doom tracks. Treat the modules as a valuable reconstruction and comparison corpus, not as the runtime specification.

The four rendered OGG durations closely track the corresponding CHD audio tracks after removing their declared pregaps, independently corroborating that the package retained Red Book material as rendered audio.

## The `DOOMSND.SF2` correction

No SF2 is present in the supplied inbox. More importantly, a file named `DOOMSND.SF2` is ordinarily produced by **Doom 64 EX's N64 extraction workflow**, not found on a PlayStation Doom disc. Doom 64 EX's Wadgen creates `DOOM64.WAD` and `DOOMSND.SF2` from a user-supplied Nintendo 64 ROM; see its [extraction instructions](https://doom64ex.wordpress.com/downloads/) and [Doom 64 structure documentation](https://www.doom64.com/structures/index.html).

An SF2 can still be useful for rapid audition, interchange, and importing user-created or converted material. It should be marked as a convenience representation with explicit provenance. It cannot be the PS1 fidelity oracle because it can normalize or omit:

- WESS timed-event and repeat behavior;
- the native WMD instrument/zone graph;
- VAG ADPCM bytes and loop flags;
- exact SPU interpolation, pitch quantization and the four-times pitch ceiling;
- the downward pitch-bend quirk;
- the shared 24-voice budget and stealing priorities;
- map-specific reverb mode/depth;
- game-specific linear volume and pan behavior.

## Existing work and the remaining gap

### Closest prior art

| Project | What it already does | Why it is not MooD-X |
|---|---|---|
| [PlayStation1Vsts](https://github.com/BodbDearg/PlayStation1Vsts) | `PsxSampler` loads one VAG with authentic ADSR/interpolation and 24 voices; `PsxReverb` exposes PsyQ presets and low-level registers | Windows x64, fixed 44.1 kHz, one VAG per instance, no WMD/LCD graph or research workflow |
| [PsyDoom FL Studio reconstructions](https://github.com/BodbDearg/PsyDoom/tree/master/extras/psxdoom_music_flstudio) | 30 self-contained projects reconstructed from WMD/LCD using the two VSTs | Manual DAW sessions and copyrighted reference material, not an instrument/importer |
| [PsyDoom audio tools](https://github.com/BodbDearg/PsyDoom/tree/master/tools/audio) | WMD to/from JSON/MIDI, LCD/VAG extraction and construction | Command-line conversion, no real-time research UI |
| [`psxdmh`](https://github.com/ben-michell/psxdmh) | Dumps songs, events, instruments, patches and LCDs; renders with reverb and repair options | Offline forensic renderer rather than a plug-in |
| [PSXMUS add-on](https://web.archive.org/web/20250120123108/https://forum.zdoom.org/viewtopic.php?t=66525) | Compact IT reconstructions plus retained CD tracks | Distribution-oriented conversion; no engine and no disclosed asset license |
| [VGMTrans](https://github.com/vgmtrans/vgmtrans) | Active general sequence/sample scanner and MIDI/SF2/DLS exporter | Supports common Sony formats, but not Doom's WESS WMD/LCD route |
| Generic PS1 reverb/retro samplers | Useful interpolation, rate and reverb coloration | No Doom-specific graph, evidence grading, exact/creative split or report export |

The exact low-level VST precedent is unusually strong. Red Corridor MooD-X only makes sense if it moves one level upward: **from one-VAG sampler to inspectable WESS instrument system**.

### Unoccupied niche

No current tool found combines all of these:

1. Import from a user-supplied PlayStation Doom disc or WMD/LCD/VAG set.
2. Reconstruct WMD note zones and any overlapping voices automatically.
3. Browse the graph `song -> track -> instrument -> zone/voice -> sample bank patch`.
4. Perform that graph through an exact, finite SPU model.
5. Show loop, ADSR, pitch, pan, memory, reverb and voice-stealing behavior as research data.
6. Switch between authentic and explicitly creative playback without confusing the two.
7. Export provenance-rich reports without exporting copyrighted audio.

That is the defensible identity of MooD-X.

## Recommended Red Corridor MooD-X architecture

### Current implementation boundary: JUCE v0.2

The current playable build consumes a private PCM cache derived outside the
plug-in from the user's CHD. Its metadata-only catalogue labels all 122 raw
patches by WMD use, separates SFX 0-85 from music 86-121, retains native VAG
repeat frames, and preserves WMD zone/register evidence for later inspection.
No retail sample is bundled or stored in plug-in state.

The **Native loop points** path fixes the earlier whole-WAV-loop error: a music
source plays its intro once and then hard-wraps its native repeat region without
retriggering the performance envelope. Non-looping patches remain one pass.
The **Smooth instrument** path applies an adjustable level-normalized curved seam and can
derive an audible loop for SFX and non-looping music; it is explicitly labelled
Beyond SPU. A longer host-performance release makes the loop/reverb mechanism
musically usable, but it is not yet the source patch's decoded SPU ADSR.

RCMX-6 retired the separately gated **Cloud** granular engine. Existing v0.2
states have their engine and grain parameters removed during loading, which
maps them unambiguously to the sole SOURCE path while preserving unrelated
parameters and asset selection.

RCMX-10 replaces that empty experiment with optional **SPU Voice Alchemy**.
When enabled, every note allocates one fixed adjacent pair: the lower voice is
a source-loop or shared-noise modulator and the following voice is the audible
carrier. This deliberately reduces polyphony to 12 notes while consuming all
24 voices. The modulator may be monitored, or held at zero output volume while
its signed sample value drives the carrier's PMON pitch factor around unity.

The first implementation follows the public PMON transfer order at its key
boundary: signed voice output plus `0x8000` yields a factor from zero to almost
two, which scales the next voice's base step before the playback ceiling. Noise
uses the public Shift/Step timer and feedback relation and advances as one
global 44.1 kHz source, not once per pair.

This is **hardware-shaped, not yet SPU Exact**. MooD-X adds a continuous depth
control before PMON quantization, uses a deterministic non-hardware-verified
noise reset seed, wraps the 44.1 kHz generator to arbitrary host rates, and
still feeds the existing floating-point PCM/interpolation voice path. The
source-loop modulator is a research performance mapping, not evidence that
PS1 *Doom* used PMON in its retail score. No game asset is added by the module.

The source path still is not `SPU Exact`. JUCE reads decoded PCM rather than
decoding VAG blocks in real time; WMD zone selection, raw register ADSR,
pitch-register quantization, original priority stealing, and the verified SPU
Gaussian table remain future work. The current normalized four-tap kernel and
four-times pitch ceiling must not be used as an oracle for PSX aliasing, pitch
color, or ADPCM decoder noise.

The reverb is an independently written reconstruction based on public PsyQ
register vectors and the public SPU formula. Its program topology and 22.05 kHz
state cadence are historically grounded, but v0 stores delay state as floats
and does not reproduce every original fixed-point multiply, truncation,
saturation, or overflow. It also uses a simple host-rate input accumulator and
held wet output rather than the PlayStation's 39-tap wet-path down/up-sampling
FIR and alternating left/right cycle timing. Switching programs clears the
active work area and cuts the previous tail, following *Doom*'s `CLEAR_WA`
initialization rather than exposing dirty-memory transition artifacts.

Accordingly, v0.2 is best labelled a **metadata-grounded PSX-style research
instrument**. Native loop boundaries are recovered evidence; smooth sustain is
a visible mutation. The `SPU Exact` section below remains the full
validation target.

```mermaid
flowchart LR
    A["Local source gate<br/>CHD / WMD+LCD / VAG / optional SF2"] --> B["Evidence store<br/>hashes, graph, zones, events, caveats"]
    B --> C["WESS performance layer<br/>note events, repeats, bend, volume, pan"]
    C --> D["24-voice allocator<br/>priority and stealing"]
    D --> E["SPU voice<br/>ADPCM, Gaussian interpolation, loop, ADSR"]
    E --> F["Shared PSX reverb<br/>map preset and depth"]
    F --> G["A/B render and research report"]
```

### Core mode: SPU Exact

- Native VAG/PSX-ADPCM playback.
- 44.1 kHz internal SPU domain with host-rate conversion outside the emulation boundary.
- Four-tap Gaussian interpolation.
- Authentic loop-block handling and SPU ADSR.
- WMD note-zone, root/fine tune, volume, pan, bend and priority semantics.
- Global 24-voice pool shared across logical layers, with visible steal decisions.
- Exact PsyQ reverb presets and memory footprint.
- Original linear volume/pan behavior.
- Switchable original downward-bend quirk and SDK pitch calculation.
- Exact versus repaired sample option; repair is never silently enabled.

### Research layer

- Source hash and provenance display.
- Song/track/instrument/zone/sample graph browser.
- SPU RAM budget view: common SFX, music bank, map SFX and reverb work area.
- Voice oscilloscope/event log showing allocation, release and stealing.
- Loop and ADSR inspectors in both register and human-time form.
- Per-map reverb audition matrix.
- Original-disc render, dry render, no-limit render and repaired render A/B.
- Evidence badges: native disc, reconstructed source, independent parser, interview, conversion/inference.
- Export JSON/Markdown measurements and decisions, not sample payloads.

### Retired experiment: granular Cloud

Cloud proved technically safe and deterministic, but it behaved like a generic
granular synthesizer placed around historical samples. It did not explain how
the score worked and produced little that belonged specifically to the SPU.
RCMX-6 therefore removes its UI, parameters, production DSP, and tests.

Any replacement must expose an interesting hardware or sequencing relationship
that the core already contains—voice pairing, pitch modulation, the noise
source, ADSR state, loop blocks, priority stealing, reverb routing, or memory
pressure—rather than merely processing old samples with a modern effect.

RCMX-10 satisfies that gate with adjacent PMON pairs and the shared noise
clock. Overlay/alternate-voice sequencing, timed PMON/noise events, raw SPU
ADSR editing, and per-voice routing remain later work; they are not implied by
the first panel.

## Practical prototype sequence

### Phase 0: reference oracle

- Install the released 2021 `PsxSampler` and `PsxReverb` only as comparison tools.
- Reproduce one legally local cue from the supplied disc via the documented PsyDoom method.
- Establish golden renders for raw/reverb, pitch ceiling, ADSR, loop and bend-quirk cases.
- Do not copy their implementation into product code without completing the license/provenance decision.

### Phase 1: source and graph inspector

- Import user-supplied `DOOMSND.WMD` and a selected `MUSLEVn.LCD`.
- Reconstruct songs, tracks, instruments, zones and patch IDs.
- Display exact source hashes and never persist extracted audio by default.
- Audition a single zone and export metadata-only JSON/Markdown.

### Phase 2: playable exact instrument

- Implement VAG decode, loop flags, Gaussian interpolation and SPU ADSR.
- Implement WMD zone selection, pitch/tuning, pan/volume and a 24-voice allocator.
- Add one shared PsyQ-compatible reverb.
- Verify against PsyDoom, `psxdmh`, the two reference VSTs and the local retail disc data.

### Phase 3: WESS performance and research UI

- Play original WMD sequences and host MIDI through the same instrument graph.
- Add event/voice/memory/reverb inspectors and exact-versus-restored A/B.
- Export a durable evidence report for every source/import/render.

### Phase 4: original instrument identity

- Add the separately gated Beyond-SPU mutation engine.
- Build an original or explicitly cleared factory bank from new recordings.
- Use the PS1 Doom corpus only for private comparison, measurement and design inference.

## Verification targets

The first implementation should pass small, explainable tests rather than a vague "sounds like Doom" test:

| Test | Expected behavior |
|---|---|
| ADPCM block fixture | 16 bytes decode to 28 PCM samples with correct predictor history |
| Loop fixture | Loop-start/end/repeat flags reproduce block-accurate cycling |
| Pitch fixture | `0x1000` advances at 44.1 kHz; exact mode clamps at `0x4000` |
| Interpolation fixture | Output agrees with the PSX Gaussian table at fractional phases |
| ADSR fixture | Register-defined attack/decay/sustain/release timing matches the oracle |
| Zone fixture | Boundary notes select every intended WMD zone/layer exactly once according to original rules |
| Bend fixture | Normal and extra-semitone-down modes are independently reproducible |
| Voice fixture | Twenty-fifth voice triggers the expected priority/steal decision |
| Reverb fixture | Room/Hall/Space/Studio impulse responses and work-area sizes match the oracle |
| Map fixture | One reused sequence renders differently under its documented map reverb assignments |
| Report fixture | Same inputs produce stable hashes, graph IDs, measurements and evidence grades |

## Rights and licensing boundary

Code and assets have separate obligations.

- The disc, WMD/LCD/VAG samples, PSXMUS IT/OGG/MP3 content and PsyDoom FL Studio projects contain copyrighted game/music material. They are research-only unless separately cleared.
- The [PsyDoom](https://github.com/BodbDearg/PsyDoom) and [`psxdmh`](https://github.com/ben-michell/psxdmh) codebases are GPL-3.0. Reusing their code requires a deliberate GPL-compatible distribution strategy.
- `PlayStation1Vsts` has an iPlug2-style root license, but it visibly copies/borrows PsyDoom code and GitHub reports no asserted SPDX license. Treat it as prior art and a binary oracle until a file-level license audit or author clarification is complete.
- Hardware behavior can be independently implemented from public specifications such as [psx-spx](https://psx-spx.consoledev.net/) and validated against multiple implementations. That is the cleanest route if MooD-X is not intended to be GPL.
- The distributable instrument should ship an empty importer plus original, public-domain, or explicitly licensed demo samples. It should never ship Doom's WMD/LCD/VAG/SF2/IT/FLP or rendered cues.

## Artifact filing model

Tracked, metadata-only research can use:

```text
docs/research/psx-doom-audio-architecture.md
provenance/red-corridor-mood-x-source-manifest.v1.json
catalogs/red-corridor-mood-x/wmd-graph.v1.json
catalogs/red-corridor-mood-x/psxmus-it-statistics.v1.json
products/RedCorridorMoodX/
```

Ignored/local material should use:

```text
.inbox/
source-media/red-corridor-mood-x/
artifacts/research/Red-Corridor-MooD-X-PSX-Audio-LATEST/
artifacts/audition/Red-Corridor-MooD-X/
```

Each future report should record:

- source path class, size and cryptographic hash;
- extraction tool/version and command intent;
- container/member inventory without copied payload;
- WMD/LCD graph counts and unknown fields;
- exact/repair/creative mode flags;
- audio measurements and render hashes;
- evidence grade and source link for each conclusion;
- redistribution status and clearance notes.

## Decision

Proceed with Red Corridor MooD-X as a separate **WESS/SPU sample-synthesis research instrument**.

The first product question is not "which granular algorithm?" It is:

> Can a user-supplied WMD/LCD bank be reconstructed, performed, inspected and A/B rendered with enough fidelity that every audible behavior can be traced to a sample, a WESS event, an SPU voice rule, or a reverb assignment?

If that works, MooD-X has a distinctive and historically grounded reason to exist despite the earlier sampler and reverb VSTs. Its novelty is the complete inspectable system and evidence workflow. A future creative module must extend that system through an SPU/WESS-native relationship rather than a generic transformation layer.

## Primary references

- [PsyDoom repository and reverse-engineered runtime](https://github.com/BodbDearg/PsyDoom)
- [PsyDoom original-compatible sound tables](https://github.com/BodbDearg/PsyDoom/blob/master/game/Old/Doom/Base/Old_s_sound.cpp)
- [PsyDoom current loading and CD mapping](https://github.com/BodbDearg/PsyDoom/blob/master/game/Doom/Base/s_sound.cpp)
- [PsyDoom WESS PlayStation driver](https://github.com/BodbDearg/PsyDoom/blob/master/game/Wess/psxcmd.cpp)
- [PsyDoom simplified SPU](https://github.com/BodbDearg/PsyDoom/tree/master/simple_spu)
- [PsyDoom FL Studio reconstruction method](https://github.com/BodbDearg/PsyDoom/blob/master/extras/psxdoom_music_flstudio/About%20These.md)
- [PlayStation1Vsts sampler and reverb](https://github.com/BodbDearg/PlayStation1Vsts)
- [`psxdmh` source, tools and technical notes](https://github.com/ben-michell/psxdmh)
- [PSX Doom reverse-engineering overview by Fabien Sanglard](https://fabiensanglard.net/doom_psx/)
- [Aubrey Hodges interview at The Ongaku](https://www.theongaku.com/posts/doom-64-composer-aubrey-hodges)
- [Aubrey Hodges interview at Shacknews](https://www.shacknews.com/article/117361/moving-forward-composer-aubrey-hodges-on-doom-64s-haunting-soundtrack)
- [PlayStation hardware/SPU specification, psx-spx](https://psx-spx.consoledev.net/)
- [PSXDOOM-RE independent reconstruction](https://github.com/Erick194/PSXDOOM-RE)
- [Doom 64 EX extraction instructions clarifying `DOOMSND.SF2`](https://doom64ex.wordpress.com/downloads/)
- [Archived PSXMUS ZDoom thread](https://web.archive.org/web/20250120123108/https://forum.zdoom.org/viewtopic.php?t=66525)
