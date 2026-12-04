# RCMX-7 — sample-cache restoration and installation boundary

Status: implemented transparent baseline; neural restoration remains gated.

## What the recovered asset actually is

The local reconstruction currently emits 122 mono PCM WAV files at 11,025 Hz
and 16 bits. Those WAVs are decoded working assets, not the original storage
format: PlayStation sound RAM held SPU ADPCM blocks, and the SPU performed
variable-rate sample playback into its 44.1 kHz output path.

Converting the decoded WAVs to 44.1 kHz/24-bit changes the representation, not
the evidence. It cannot reveal content above the 5.5125 kHz source Nyquist limit,
and writing 24-bit samples cannot restore precision already lost to ADPCM and
16-bit decoding.

## Shipped baseline

`RedCorridorCacheUpscaler` performs deterministic 4× windowed-sinc interpolation
offline. Setup stores the result beside, never over, the authentic cache:

```text
Cache/Patches/                         authentic decoded cache
Cache/Derived-44k/Patches/             transparent 44.1 kHz / 24-bit cache
Cache/Derived-44k/derived-cache-manifest.json
```

The manifest records the source-cache manifest hash, generator hash, exact mode,
sample format, frame scale, and every output hash. Native loop coordinates from
the WMD/VAG catalogue are multiplied by four only when the derived cache loads.
The plug-in defaults to Authentic and labels Derived as transparent/no-AI.

This mode is useful for controlled A/B work, eliminating repeated host-rate
conversion from the experiment, and providing 24-bit storage headroom for later
offline processing. It is not marketed as restoration.

## Can a restored cache be converted “back”?

It can be low-pass filtered, requantized, and downsampled to imitate an
11.025-kHz/16-bit playback path. That is not an inverse operation. A neural model
may alter transients, phase, loop boundaries, or even content below 5.5 kHz;
downsampling removes its highest band but does not undo those changes. Exact
research playback therefore requires keeping the immutable decoded cache.

The CHD is not required by the plug-in after a complete cache exists. Keeping a
verified image is still recommended for provenance and reproducible regeneration.
Setup offers a stable copy but allows cache-only playback.

## Why cache work does not run in the plug-in or MSI transaction

Disc verification, extraction, patch reconstruction, hashing, and resampling are
long-running file operations with external-tool failure modes. Running them from
Cubase would introduce host lifetime, real-time safety, and crash-recovery risks.
Running them as an MSI custom action would bind user-derived media to Windows
Installer rollback and repair semantics.

The guided setup launcher owns the workflow and invokes the media-free MSI
silently. The MSI remains independently deployable with `/qn`; the plug-in stays
safe and silent whenever caches are absent or invalid. This follows WiX's own
architectural split: bootstrapper applications own setup experience and business
logic, while MSI owns installed product components.

## Neural restoration gate

[AudioSR](https://arxiv.org/abs/2309.07314) and
[NU-Wave 2](https://arxiv.org/abs/2206.08545) are diffusion-based audio
super-resolution systems. Their ability to synthesize plausible upper-band
content is exactly why they cannot silently replace a preservation reference.
Before either can ship, the project needs:

- representative pads, tonal loops, impacts, noise, and SFX fixtures;
- blind A/B listening and spectrograms;
- loop-seam and transient-drift measurements;
- repeated-run determinism and chunk-boundary tests;
- model-code and weight-distribution license review;
- CPU/GPU, installation-size, and offline-time budgets;
- explicit `RESTORED / GENERATIVE` UI and provenance metadata.

No neural model or generated retail-derived cache is currently distributed.

## Installer references

- [WiX Burn bundles and bootstrapper applications](https://docs.firegiant.com/wix/tools/burn/)
- [Microsoft deferred custom-action execution model](https://learn.microsoft.com/windows/win32/msi/deferred-execution-custom-actions)
- [PlayStation SPU technical reference](https://psx-spx.consoledev.net/soundprocessingunitspu/)
