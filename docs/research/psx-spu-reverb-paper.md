# The Room Is an Algorithm: PlayStation SPU Reverb in Doom

Generated: 2026-07-15<br>
Status: evidence-backed technical research paper<br>
Research program: Red Corridor MooD-X<br>
Companion: [PSX Doom audio architecture and instrument direction](psx-doom-audio-architecture.md)

## Technical summary

The reverberation heard behind the sequenced level score in PlayStation *Doom* was not a prerecorded impulse response and was not necessarily embedded in the samples. It was generated at runtime by the PlayStation Sound Processing Unit (SPU): a single shared stereo algorithmic effect whose state circulated through a reserved region of the console's 512 KiB sound RAM.

The SPU effect belongs to the broad delay-network tradition of digital reverberation. Its signal path contains input scaling, same-channel and cross-channel reflections, four weighted comb taps, and two serial all-pass diffusion stages. The wet state advances at 22.05 kHz and is mixed with the 44.1 kHz dry SPU output. A PsyQ preset such as **Studio A**, **Hall**, or **Space** is therefore best understood as a register program: a fixed collection of delay addresses, feedback/diffusion coefficients, input/output gains, and a required circular-memory footprint.

This explains three otherwise puzzling properties of the score:

1. Tiny, bandwidth-limited samples can produce a disproportionately large stereo environment.
2. One WMD sequence and one LCD sample bank can sound different on different maps because the map selects a different live reverb preset and depth.
3. Reverb competes directly with sample storage for SPU RAM, making spatial design part of the same memory budget as instrumentation.

The resemblance to classic Lexicon vocabulary and architecture is real but should not be overstated. Both sit in the same algorithmic-reverb lineage of delay memory, feedback, comb filtering, all-pass diffusion, and perceptually named programs. The evidence does not establish that Sony copied a Lexicon design, and the PlayStation network is markedly more constrained. In particular, the PsyQ library has no **Plate** preset. A custom "PSX Plate" is a promising MooD-X experiment, but it would be a new register program rather than a recovered *Doom* or PsyQ mode.

## Research questions and claim boundaries

This paper answers four questions:

- Was the PlayStation reverb convolutional, sample-based, or algorithmic?
- What did the PsyQ names Room, Studio, Hall, and Space actually select?
- How did PlayStation *Doom* use those modes in its retail music assignments?
- How close is the architecture to the classic Lexicon tradition, and what category is absent?

Claims are separated by evidence type:

| Grade | Evidence | Appropriate claim |
|---|---|---|
| A | PSX-SPX hardware formula and independent SPU implementations | Signal topology, register roles, 22.05 kHz state update |
| A | Sony PsyQ/Net Yaroze documentation | Preset names, work-area requirements, public controls |
| A | PsyDoom reconstructed retail tables | Modes and depths assigned to *Doom* music definitions and maps |
| B | PlayStation1Vsts and PsyDoom FL Studio reconstructions | Reproducible audible behavior and useful comparison oracle |
| C | Architectural comparison with historical digital reverberators | Family resemblance, not corporate or code lineage |
| Proposal | MooD-X Plate design and measurement plan | A testable future experiment, not a historical finding |

## It is an algorithm, not a stored impulse response

An impulse response (IR) is an audio recording or measurement of how a system responds to an impulse. A convolution reverb stores such a response and calculates the input convolved with it. The PlayStation SPU does something else: it continuously reads and writes delayed samples in a circular work area while applying fixed-point gains and feedback.

```text
reverb-enabled SPU voices
        |
        v
left/right input gain
        |
        v
same-side and cross-channel IIR reflections
        |
        v
four weighted comb taps per side
        |
        v
all-pass diffuser 1
        |
        v
all-pass diffuser 2
        |
        v
global left/right wet depth
        |
        v
parallel mix with the dry SPU signal
```

The distinction is precise:

| Question | PS1 SPU answer |
|---|---|
| Is a room recording stored? | No |
| Is an IR convolved with the input? | No |
| Is delay history stored? | Yes, in reserved SPU RAM |
| Is the effect generated live? | Yes |
| Can an IR be measured from it? | Yes; that IR describes the running algorithm |
| Is the measured IR the implementation? | No |

For research, capturing an IR from each preset is still extremely useful. It exposes echo density, decay, stereo spread, resonant modes, and the 22.05 kHz wet-path signature. The capture is a measurement of the register program, not an asset the original game loaded.

## The fixed SPU network

The public hardware description names 32 reverb registers. They fall into five functional groups:

| Group | Representative registers | Function |
|---|---|---|
| Input/output | `vLIN`, `vRIN`, `vLOUT`, `vROUT` | Scale stereo input and wet output |
| Reflection feedback | `vIIR`, `vWALL` | Control interpolated feedback for early reflection state |
| Reflection addresses | `mLSAME`, `mRSAME`, `mLDIFF`, `mRDIFF` and corresponding delayed reads | Build same-channel and cross-channel reflections |
| Comb bank | `vCOMB1..4`, `mLCOMB1..4`, `mRCOMB1..4` | Sum four delayed taps into each stereo side |
| Diffusion | `vAPF1`, `vAPF2`, `dAPF1`, `dAPF2`, stereo APF addresses | Pass the comb sum through two all-pass stages |

In simplified notation, the comb output is:

```text
combL = sum(k=1..4, vCOMBk * delayLk)
combR = sum(k=1..4, vCOMBk * delayRk)
```

Each subsequent all-pass stage uses a delayed copy, a coefficient, one write, and a feed-forward recombination. The exact fixed-point order and address rules matter for emulation and are given in the [PSX-SPX SPU reverb formula](https://psx-spx.consoledev.net/psx-spx.pdf). PsyDoom's [`simple_spu`](https://github.com/BodbDearg/PsyDoom/tree/master/simple_spu) follows that formula and makes the 22.05 kHz update cadence explicit.

### One shared processor, not one reverb per voice

The SPU has 24 sample voices, but only one global reverb network. Each voice has a binary reverb-routing flag: it contributes to the common wet input or it does not. The reverb mode and left/right output depth are global. There is no independent Hall on one music voice and Studio on another, nor a continuously variable send level per voice in the modern plug-in sense.

The practical model is a parallel auxiliary bus:

```text
voice dry -----------------------------> output
      \
       +-- reverb enable --> shared SPU effect --> global wet depth --> output
```

Sony's Sound Artist documentation explicitly states that type, depth, and feedback cannot be set per tone/channel; only reverb on/off is voice-selective.

### The wet state runs at half rate

The SPU voice mixer produces 44.1 kHz output, while the reverb state is updated every second SPU step: 22.05 kHz. This is not an offline sample-rate reduction effect added by the composer. It is part of the hardware processing path. It limits wet-path bandwidth and changes the texture of transients and feedback independently of the dry signal.

### Reverb memory is part of the instrument budget

The preset reserves a circular work area at the upper end of the 512 KiB SPU RAM. Larger algorithms leave less space for ADPCM samples. Sony's PsyQ FAQ gives these work-area sizes:

| PsyQ mode | Intended description | Work area, bytes | Share of 512 KiB |
|---|---|---:|---:|
| Off | Disabled | 16 | 0.003% |
| Studio A | Studio, small | 8,000 | 1.53% |
| Room | Small room | 9,920 | 1.89% |
| Pipe | Pipe echo | 15,360 | 2.93% |
| Studio B | Studio, medium | 18,496 | 3.53% |
| Studio C | Studio, large | 28,640 | 5.46% |
| Hall | Hall | 44,512 | 8.49% |
| Space | Space echo / universal space | 63,168 | 12.05% |
| Echo | Echo | 98,368 | 18.76% |
| Delay | Delay | 98,368 | 18.76% |

`Off` reserves 16 bytes when the work-area reservation mechanism remains enabled: the public base value is `0xFFFE` in eight-byte units, leaving `0x80000 - (0xFFFE * 8) = 16` bytes at the top of SPU RAM. The work area is persistent state, so changing modes without clearing or safely managing it can expose stale data as noise—an issue called out directly in Sony's sound FAQ.

One Sony Sound Artist table prints Studio A as 9,000 bytes and Pipe as 7,072 bytes. Those values conflict with the PsyQ FAQ, the hexadecimal work-area values, and the reconstructed PsyQ base-address table. The internally consistent values are 8,000 (`0x1F40`) and 15,360 (`0x3C00`), respectively. MooD-X should record the documentation discrepancy rather than silently normalizing it away.

## A preset is a topology program, not merely a decay-time label

All nine named PsyQ effects program the same general hardware network, but they do more than scale a single `size` or `decay` parameter. They replace a coordinated register set:

- circular-memory base address and therefore available delay length;
- early-reflection write/read offsets;
- same-side and cross-side reflection spacing;
- four stereo comb-tap addresses and gains;
- two all-pass delays and coefficients;
- input and output coefficients;
- for Echo and Delay, SDK-adjustable delay-time and feedback-derived values.

Consequently, **Space is not just Hall with a longer tail**, and Studio A/B/C are not guaranteed to be geometrically scaled copies. Their modal spacing, buildup, diffusion, stereo interaction, and ringing can all differ.

The full PsyQ list is:

```text
Off
Room
Studio A (small)
Studio B (medium)
Studio C (large)
Hall
Space
Echo
Delay
Pipe
```

The names describe intended perception. The actual identity is the register vector.

## PlayStation Doom used five active preset families

The reconstructed retail-compatible `gMusicSeqDefs_Doom` table uses:

```text
Studio A
Studio B
Studio C
Hall
Space
Off
```

It does not use Room, Echo, Delay, or Pipe for the normal level-music assignments. Resolving the 61 retail map-audio rows through their sequence-definition indices produces:

| Mode | Map assignments | Share of all 61 rows | Share of 59 active rows | Common depth values |
|---|---:|---:|---:|---|
| Hall | 23 | 37.7% | 39.0% | `0x1FFF`; three at `0x17FF` |
| Space | 13 | 21.3% | 22.0% | `0x0FFF` |
| Studio C | 11 | 18.0% | 18.6% | `0x2FFF`; two at `0x26FF` |
| Studio B | 10 | 16.4% | 16.9% | `0x27FF`; three at `0x2DFF` |
| Studio A | 2 | 3.3% | 3.4% | `0x23FF` |
| Off | 2 | 3.3% | — | `0x0000` |

These are table assignments, not counts of unique compositions: maps can reuse a WMD sequence/LCD bank through different sequence-definition slots.

### Reuse proves the ambience is live

Several identical sequence/bank pairs appear with more than one reverb program:

| WMD sequence | LCD bank | Reverb assignments found |
|---:|---|---|
| 90 | `MUSLEV1.LCD` | Space `0x0FFF`; Hall `0x1FFF`; Studio C `0x2FFF` |
| 91 | `MUSLEV2.LCD` | Space `0x0FFF`; Hall `0x1FFF` |
| 94 | `MUSLEV5.LCD` | Studio A `0x23FF`; Studio C `0x2FFF` |
| 102 | `MUSLEV13.LCD` | Space `0x0FFF`; Hall `0x1FFF` |
| 108 | `MUSLEV19.LCD` | Hall `0x1FFF`; Studio C `0x2FFF` |

No sample replacement or alternate render is required. At map load, the game selects the sample bank, WMD sequence, reverb mode, and stereo depth; initializes the SPU work area/registers; and begins real-time playback. This is the strongest direct evidence that reverb was a compositional/runtime layer rather than exclusively baked ambience.

## The Lexicon resemblance is architectural, not proven lineage

The suspicion is reasonable. Classic digital studio reverberators and the SPU share a conceptual vocabulary:

| Trait | PS1 SPU | Classic Lexicon tradition |
|---|---|---|
| Stored room IR | No | No in the classic algorithmic machines |
| Delay memory and feedback | Yes | Yes |
| Early-reflection construction | Tapped/cross-coupled state | Common |
| Comb-like structures | Four weighted taps | Common in the broader lineage |
| All-pass diffusion | Two serial stages | Fundamental technique |
| Perceptual program names | Room, Studio, Hall, Space | Room, Hall, Chamber, Plate, Ambience, etc. |
| Time variation/modulation | No explicit modulation in the SPU reverb formula | Important in many high-end designs |
| Frequency-dependent decay control | Very limited; no modern multiband decay system | Often more developed |
| Simultaneous algorithms | One global SPU network | Product-dependent; generally more flexible |
| Processing/memory budget | Fixed, shared with game samples | Dedicated effects hardware |

Schroeder's artificial-reverberation work established serial all-pass networks as a way to build echo density without the hollow magnitude response of simple combs. Later studio algorithms elaborated the idea with more complex feedback matrices, damping, and time variation. The SPU fits the broad family, but its exact cross-coupled reflection/comb/APF topology and severe memory economy are specifically its own implementation constraints.

Lexicon's own 480L documentation names Concert Hall and Rich Plate programs, and later Lexicon documentation groups Hall, Chamber, Room, Plate, and Ambience as distinct perceptual categories. Similar names are industry vocabulary, not proof that Sony licensed or copied Lexicon code. No lineage evidence was found in this research pass.

## The missing category is Plate

PsyQ supplies no Plate preset. It also lacks a named Chamber, but **Plate** is the conspicuous omission relative to the familiar studio set of Room, Hall, and Plate. PlayStation *Doom* narrows the list further by using only Studio A/B/C, Hall, and Space.

A physical plate reverb is associated perceptually with:

- rapid echo-density buildup;
- a smooth, bright, relatively patternless tail;
- less literal room geometry;
- strong sustain without obvious discrete repeats.

The fixed SPU network may approximate those attributes, but it has no literal plate model and no factory preset carrying that intent.

### Proposed MooD-X experiment: PSX Plate

The experiment should begin from an exact PsyQ preset and change raw SPU registers while remaining inside the hardware topology:

1. Use Studio C and Hall as initial baselines.
2. Search shorter, incommensurate same/different reflection offsets for faster buildup.
3. Increase APF diffusion without crossing fixed-point stability limits.
4. Balance four comb taps to reduce a dominant repeat or metallic pitch.
5. Preserve useful left/right decorrelation through asymmetric offsets and cross-channel reflection paths.
6. Prefer a moderately long, dense tail over the conspicuous repeats of Space/Echo.
7. Test several wet input levels because fixed-point clipping can make the measured response level-dependent.

The resulting preset must be labeled `MooD-X PSX Plate`, never `Sony Plate`, `PsyQ Plate`, or `Doom Plate`.

## IR measurement program

Although the original effect is not convolutional, impulse-response analysis is the cleanest way to compare register programs.

### Measured decay evidence used by MooD-X

RCMX-14 executes the proposed method against the plug-in's implemented network at
44.1 kHz. The reproducible `RedCorridorReverbMeasure` utility sends a centred
-18 dBFS impulse, renders a 30-second window, and calculates a Schroeder energy
decay curve. The committed CSV is
`research-data/psx-spu-reverb-tail-measurements.csv`.

| Program | EDT | T20 | T30 | -80 dB energy tail | UI rule |
|---|---:|---:|---:|---:|---|
| Room | 1.158 s | 0.748 s | 0.753 s | 1.104 s | T30 |
| Studio A | 0.915 s | 0.869 s | 0.894 s | 1.283 s | T30 |
| Studio B | 1.423 s | 0.917 s | 0.916 s | 1.362 s | T30 |
| Studio C | 2.548 s | 2.095 s | 2.142 s | 3.125 s | T30 |
| Hall | 3.239 s | 2.111 s | 2.060 s | 2.810 s | T30 |
| Space | 6.089 s | 4.298 s | 4.160 s | 5.558 s | T30 |
| Echo | window-limited | window-limited | window-limited | 29.678 s | sustained, greater than 30 s |
| Delay | 4.454 s | undefined | undefined | 0.742 s | sparse repeat-tail crossing |
| Pipe | 1.233 s | 1.563 s | 1.667 s | 2.449 s | T30 |

Echo remains materially active at the end of the measurement window, so its
finite regression values are not exposed as a decay time. Delay is too sparse
for T20/T30 to describe it honestly; the UI reports its -80 dB energy-tail
crossing as a repeat duration instead. Off reports no tail.

Depth is applied only after the network produces its output. A regression test
confirms that changing Depth scales every wet sample without changing the decay
trajectory, so the displayed time remains independent of the Depth control.

### Capture protocol

For every PsyQ preset and experimental mutation:

1. Reset the complete reverb work area to zero.
2. Route a single centered voice or external impulse into the wet bus.
3. Capture wet-only left and right outputs at 44.1 kHz.
4. Run the network long enough for the tail to reach the quantization/noise floor.
5. Repeat at multiple impulse levels, provisionally `-30`, `-18`, and `-6 dBFS`.
6. Record exact register values, work-area base/size, fixed-point or float implementation, depth, render hash, and termination threshold.

### Measurements

| Measure | What it reveals |
|---|---|
| Early decay time and T20/T30 | Perceived onset and tail length |
| Echo density over time | Room-like buildup versus discrete repeats |
| Energy decay curve | Nonuniform or stepped decay behavior |
| Spectral decay | Wet-path bandwidth and frequency-dependent ringing |
| Modal peak spacing | Metallic coloration and obvious delay periodicities |
| L/R correlation and cross-correlation | Stereo width and cross-coupled behavior |
| Crest factor over the tail | Diffusion and remaining discrete echoes |
| Level sensitivity | Fixed-point saturation or other nonlinear departures |

A single captured IR is sufficient to characterize a perfectly linear time-invariant system. The original fixed-point SPU can clip, quantize, and truncate state, so multi-level captures are required before treating it as strictly linear for practical purposes.

## Implications for Red Corridor MooD-X

The reverb deserves its own research surface rather than a generic preset dropdown.

### What the JUCE v0 implements

The initial instrument exposes the complete public PsyQ selection—Off, Room,
Studio A/B/C, Hall, Space, Echo, Delay, and Pipe—as one global, switchable
stereo effect after a user-supplied decoded-PCM sampler. This matches the
important architectural constraint: voices do not each own a separate Hall or
Space instance. Selecting a new mode clears its active work area, resets the
read/write position, and cuts the old tail. This deterministic transition
follows the `CLEAR_WA` initialization used by *Doom*. Wet depth is global.

The code is an independent implementation from public register programs and
the published SPU reverb formula. PsyDoom, PlayStation1Vsts, and emulator
outputs remain validation references rather than implementation sources. This
clean-room boundary matters both for research provenance and for avoiding an
accidental dependency on GPL-3.0 reconstruction code.

The v0 result must not yet be described as bit-exact SPU output. Its delay
memory and arithmetic are floating point rather than the console's precise
16-bit/fixed-point sequence. It advances the reverb state at 22.05 kHz, but
adapts arbitrary host rates by averaging accumulated input frames and holding
the wet output between updates. The hardware's 39-tap wet-path down/up-sampling
FIR and alternating left/right cycle timing are not modeled. Clipping,
truncation, overflow, dirty work-area transitions, and all level-dependent
nonlinear differences therefore remain validation work.
The sampler before it also supplies decoded PCM rather than native VAG blocks,
so this v0 isolates the reverb architecture without claiming the complete
retail signal chain.

### Evidence-aware audition defaults

RCMX-8 connects each music patch's WMD sequence number to every normal retail
map assignment recovered from `gMusicSeqDefs_Doom` and `gMapAudioDefs_Doom`.
The interface shows each mode, raw hexadecimal depth, and map number. Reused
sequences therefore expose all valid choices instead of receiving a fictional
single “original patch preset.”

When **Follow patch evidence** is enabled, the audition starting point is the
mode/depth pair used by the largest number of recovered maps for that sequence.
This is explicitly an audition heuristic, not a claim about authoring intent.
Ties retain the earliest map assignment. Changing either the mode or depth
switches the plug-in to manual override.

The preset selector labels Studio A/B/C, Hall, Space, and Off as `DOOM-USED`.
Room, Echo, Delay, and Pipe are labelled `PSYQ-ONLY`: authentic Sony factory
programs with no normal PSX *Doom* level-music assignment in the recovered
table. The evidence model also reserves `CUSTOM` for future independently
designed programs.

SFX patches deliberately receive no automatic preset. Positional sound effects
can have reverb routing disabled by sector flags, so binding every SFX to one
global historical mode would overstate the evidence.

### Exact view

- PsyQ preset and raw 32-register vector.
- Circular work-area base, byte count, and percentage of the 512 KiB SPU RAM.
- Live delay graph with same-side, cross-side, comb, and APF nodes.
- 22.05 kHz wet-state inspection beside the 44.1 kHz dry path.
- Global depth and per-voice reverb-enable state.
- Fixed-point overflow/clipping indicators.
- Work-area clear/dirty-state control for reproducing mode-switch noise.

### Analysis view

- Wet-only IR capture and overlay.
- Energy decay, echo-density, spectrum, and L/R correlation plots.
- Register-difference view between Hall, Space, and Studio modes.
- Same-sequence A/B rendering across documented *Doom* assignments.
- RAM tradeoff display: reverb work area versus available ADPCM bank space.

### Experimental view

- Stable raw-register editing with explicit unsafe ranges.
- Morphing only when intermediate register/address states are valid.
- Search objectives for density, decay, stereo width, ringing, and memory cost.
- `Historical`, `Reconstructed`, and `MooD-X Experimental` evidence labels.
- A dedicated PSX Plate search seeded from Studio C and Hall.

This is a stronger instrument concept than placing a modern convolution reverb after a retro sampler. The original artistic tension is preserved: crude or aggressively transposed source material feeding a surprisingly effective, globally constrained space.

## Limitations and unresolved questions

- The register formula and preset tables establish behavior, not the internal Sony design history.
- No evidence currently links the SPU algorithm directly to Lexicon, David Griesinger, or a licensed studio-reverb implementation.
- The original Hodges session files and authoring-tool projects are not public, so the amount of reverb used during composition monitoring versus final map assignment remains partly inferential.
- PsyDoom is a high-value reconstruction and comparison oracle, not the original Sony silicon. Exact-mode work must cross-check hardware recordings or a cycle/behavior-accurate emulator.
- Sony documentation disagrees on two work-area values. The hexadecimal/base-address evidence resolves the engineering value, but the discrepancy should remain visible in provenance notes.
- The SPU has no factory Plate mode. Whether a compelling plate-like register program exists within the fixed topology is an empirical question.

## Recommended next steps

1. Extract the nine PsyQ register vectors into a metadata-only MooD-X research catalog.
2. Build a minimal exact wet-only SPU reverb harness before implementing the full WESS sampler.
3. Generate multi-level stereo IRs for every factory preset.
4. Validate the captures against PsyDoom, PsxReverb, and at least one independent emulator or hardware recording.
5. Render the five reused *Doom* sequences under each documented mode/depth pair.
6. Begin the PSX Plate search only after exact Hall, Space, and Studio baselines pass.

## Further questions

- Which register differences contribute most strongly to the audible distinction between Studio C, Hall, and Space?
- How much of the perceived darkness is caused by the 22.05 kHz wet path versus the source samples and ADPCM encoding?
- Does fixed-point saturation materially alter long-tail behavior at the depth values used by *Doom*?
- Can a stable Plate-like preset achieve faster density without increasing metallic modes or exceeding the Hall memory footprint?
- Did Williams/Aubrey Hodges audition custom register settings, or only PsyQ factory modes and depth values?

## Primary sources

- [PSX-SPX: SPU reverb formula and register behavior](https://psx-spx.consoledev.net/psx-spx.pdf)
- [Sony PsyQ Sound FAQ: modes, work areas, routing, and setup](https://psx.arthus.net/sdk/Psy-Q/DOCS/FAQ/snd3.pdf)
- [Sony Sound Artist Tool documentation](https://psx.arthus.net/sdk/Psy-Q/DOCS/Devrefs/Sound20.pdf)
- [PsyDoom reconstructed retail sound table](https://github.com/BodbDearg/PsyDoom/blob/master/game/Old/Doom/Base/Old_s_sound.cpp)
- [PsyDoom reconstructed PsyQ preset resources](https://github.com/BodbDearg/PsyDoom/blob/master/game/PsyQ/LIBSPU_Resources.cpp)
- [PsyDoom simplified SPU implementation](https://github.com/BodbDearg/PsyDoom/tree/master/simple_spu)
- [PlayStation1Vsts PsxReverb comparison implementation](https://github.com/BodbDearg/PlayStation1Vsts)
- [PsyDoom FL Studio reconstruction notes](https://github.com/BodbDearg/PsyDoom/blob/master/extras/psxdoom_music_flstudio/About%20These.md)
- [Schroeder artificial-reverberation patent: serial all-pass networks](https://patents.google.com/patent/US3110771)
- [Lexicon 480L Classic Cart programs](https://lexiconpro.com/en-US/product_documents/480l_classiccart_rev0_userpdf)
- [Lexicon Pantheon manual: Hall, Chamber, Room, Plate, and Ambience taxonomy](https://lexiconpro.com/en/product_documents/pantheon_manual_180246bpdf)

## Reproducibility note

The *Doom* usage counts were derived from PsyDoom's retail-compatible `gMusicSeqDefs_Doom[31]` and `gMapAudioDefs_Doom[62]` tables. The first sentinel row was excluded from map numbering; the remaining 61 map-audio rows were resolved through their sequence-definition indices and grouped by reverb mode/depth. The result contains 59 active-reverb assignments and two `Off` assignments. No copyrighted sample payload was copied into this report.

The reviewed aggregate rows used by the rendered report are preserved as executable, metadata-only SQL in [`../../research-data/psx-spu-reverb-report-data.sql`](../../research-data/psx-spu-reverb-report-data.sql).
