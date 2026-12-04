# MooD-X 0.9 UI refinement pass

## Decision

The Arturia research is used as a design method, not a skin. MooD-X keeps its recovered
WESS/SPU topology, Doom-derived material language, catalogue-first workflow, and static
surface texture. The pass applies four useful principles from *Material Fidelity,
Operational Weight*: functional topology, direct manipulation, progressive disclosure,
and consistent surrounding workflow.

## Prioritized audit

| Priority | Baseline problem | 0.9 response |
|---|---|---|
| P0 | At narrow widths, fixed label and readout widths left very short slider tracks. | Split every paired row into equal columns, restore the established 52/48 catalogue/control proportion, reduce label/readout overhead, and enlarge the active track and thumb. |
| P0 | Control reset behavior was undiscoverable and inconsistent. | Every continuous performance control has a documented double-click reset. Release follows the selected patch's C4-zone WMD/SPU SR evidence by default; 0.8 seconds remains the safe fallback and manual reset. |
| P1 | Hover and keyboard focus did not explain which control would move. | Active sliders receive a restrained phosphor/red interaction halo and stronger track outline. There is no idle animation. |
| P1 | The patch filter competed with the catalogue title and caused truncation. | The filter moved to the status row; the full catalogue topology remains visible. |
| P1 | Reverb-tail text showed mojibake on the Windows build. | Runtime labels use ASCII-safe `~` and `-` notation. |
| P2 | Product maturity and build identity were not visible in the instrument. | A compact `0.9 RESEARCH` badge appears in the stable header chrome. |
| Deferred | Deep acoustics evidence occupies permanent space. | Keep it visible for the research milestone; a later help/evidence drawer should be user-tested before hiding it. |

## Interaction contract

- Drag or use the mouse wheel for rapid, reversible parameter edits.
- Double-click a continuous control to restore its musical default.
- Right-click a control for MIDI Learn or Unlearn.
- Disabled controls explain topology: crossfade belongs to Smooth mode, while PMON/noise
  controls become available only when their voice-alchemy path is active.
- No timer or continuously animated visualizer is introduced; repaint cost remains driven
  by actual state and interaction changes.

## Screenshot matrix

The standalone build was captured on Windows at the workstation's DPI scale after the
Release build. The minimum window is DPI-constrained by JUCE/Windows; all captures retain
the intended editor proportions.

| View | Evidence | Result |
|---|---|---|
| Minimum | `screenshots/rcmx-0.9-minimum.png` | Both panels remain usable; patch IDs, badges, primary mode selectors, and slider readouts remain legible. |
| Default | `screenshots/rcmx-0.9-default.png` | Catalogue and sound topology read left-to-right; the keyboard is centered and the control pairs have useful drag length. |
| Maximum | `screenshots/rcmx-0.9-maximum.png` | Extra width expands tracks and catalogue rows without changing hierarchy or exposing decorative empty controls. |

## Engineering budget

The pass adds no bitmap tiers, animation timer, waveform renderer, GPU dependency, or DSP
work. It reuses JUCE vector drawing and the existing deterministic texture. This keeps the
Arturia-inspired improvement in the direct-manipulation and workflow budgets rather than
copying the large static-resource strategy documented in the reference paper.
