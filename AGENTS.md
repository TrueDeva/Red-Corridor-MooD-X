# Repository instructions

## Research integrity

- Separate native-disc evidence, reconstructed-source evidence, independent-tool evidence, testimony, conversion evidence, and inference.
- Mark historical, repaired, and experimental behavior explicitly. Never present a MooD-X extension as original PlayStation or Doom behavior.
- Preserve source identity, tool version, transformation intent, hashes, unknown fields, and relevant caveats for reproducible findings.
- Prefer metadata-only fixtures and reports. Do not commit retail media, extracted game assets, converted soundtrack material, or commercial renders.

## Implementation boundary

- Keep `SPU Exact` behavior isolated from `Beyond SPU` creative mutation.
- Exact-mode changes require small fixtures and comparison against at least two independent references when practical.
- Do not silently repair pitch, loop, ADSR, interpolation, fixed-point, voice-stealing, or reverb behavior.
- Ship only original, public-domain, or explicitly licensed sample content.

## Git workflow

- Use the SSH-configured remote.
- Work on topic branches and merge through merge requests; never push directly to `main`.
- GPG-sign commits and tags with Geris approving pinentry.
- Keep commits narrow and explain evidence or licensing consequences in the merge request.
