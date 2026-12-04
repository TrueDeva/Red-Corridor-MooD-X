# PSX Doom visual language for Red Corridor MooD-X

## Question

What makes the PlayStation *Doom* presentation feel materially like *Doom*, and
where can that character strengthen MooD-X without turning a research instrument
into an unreadable imitation game screen?

The answer is not a generic CRT filter. The retail renderer and UI point toward
low-resolution composition, palette pressure, tiled material, sprite-based
controls, and hard-edged hierarchy.

## Primary-code evidence

- The reverse-engineered executable defines a **256 x 240** screen. The main menu
  draws a full-screen `BACK` texture, then a separately paletted `DOOM` logo, and
  reuses the `STATUS` sheet for the animated cursor. See
  [`doomdef.h`](https://github.com/Erick194/PSXDOOM-RE/blob/master/PSXDOOM/doomdef.h)
  and [`m_main.c`](https://github.com/Erick194/PSXDOOM-RE/blob/master/PSXDOOM/m_main.c).
- The options screen tiles the 64 x 64 `MARB01` texture across the framebuffer.
  Its slider and cursor are regions of the `STATUS` sprite sheet rather than
  smooth vector widgets. See
  [`o_main.c`](https://github.com/Erick194/PSXDOOM-RE/blob/master/PSXDOOM/o_main.c).
- The reconstructed GPU uses a 15-bit display representation and explicitly says
  that dithering is omitted because retail *Doom* did not use it. This is strong
  evidence against applying fashionable full-screen PS1 dithering merely because
  the game ran on PlayStation. See PsyDoom's
  [`simple_gpu/Gpu.h`](https://github.com/BodbDearg/PsyDoom/blob/master/simple_gpu/Gpu.h).
- UI text is assembled from the `STATUS` texture sheet and a palette rather than
  a platform font. Screen transitions include a full-frame crossfade. See
  [`i_misc.cpp`](https://github.com/BodbDearg/PsyDoom/blob/master/game/Doom/Base/i_misc.cpp)
  and [`i_crossfade.cpp`](https://github.com/BodbDearg/PsyDoom/blob/master/game/Doom/Base/i_crossfade.cpp).

## Owner-supplied disc inspection

The local preservation image was inspected without copying retail artwork into
the repository or product. Its `PSXDOOM.WAD` contains 1,731 lumps. Relevant
metadata agrees with the reverse-engineered code:

| Lump | Decoded dimensions | Observed role |
|---|---:|---|
| `BACK` | 256 x 240 | Main-menu material/background |
| `TITLE` | 256 x 240 | Full-screen title composition |
| `DOOM` | 106 x 67 | Separately paletted menu logo |
| `STATUS` | 256 x 256 | HUD, font, faces, cursor, slider pieces |
| `MARB01` | 64 x 64 | Repeated options/configuration material |
| `PLAYPAL` | 20 x 256 colors | 15-bit PlayStation palette programs |

These observations are evidence about dimensions, composition, and reuse only.
No extracted pixel payload is distributed with MooD-X.

## What “Doom crunch” means here

1. **Material before decoration.** Brown-black stone, oxidized metal, blood-red
   signals, bone text, and occasional green status light form a constrained
   material system.
2. **Hard spatial hierarchy.** The original interface is built from screen-sized
   plates and sprite regions. MooD-X therefore benefits from hard notched frames,
   one-pixel edges, inset troughs, and block thumbs more than soft rounded cards.
3. **Low-resolution rhythm.** Repeated seams, small square details, stepped edges,
   and coarse deterministic texture imply a 256 x 240 source without pixelating
   the information itself.
4. **Selection as an object.** A cursor or marker is more characteristic than a
   generic full-row highlight. MooD-X uses a red rail and angular pointer while
   retaining an accessible selected-row fill.
5. **Palette pressure, not fake damage.** The palette is deliberately narrow.
   Random scratches, copied skulls, logo fragments, chromatic aberration, texture
   wobble, and permanent scanlines would be less accurate and more distracting.

## Placement in MooD-X

| Surface | Treatment | Reason |
|---|---|---|
| Window/background | Coarse deterministic brown-black material | Establishes atmosphere behind information |
| Header | Blood-black plate and red rule | Gives the title a screen-level hierarchy |
| Main panels | Notched double edges and tiny rivet pixels | Replaces generic rounded-card styling |
| Buttons and selectors | Inset material, clipped corners, red state | Echoes sprite-built controls without copying them |
| Sliders | Segmented trough and rectangular thumb | Directly reflects the original options-screen control grammar |
| Patch selection | Red rail and angular pointer | Makes selection feel like a cursor object |
| Patch text | Clean, high-contrast type | Catalogue evidence must remain readable |
| Piano keyboard | Clean keys inside a material frame | Performance accuracy matters more than surface texture |

The texture is generated once when the editor opens and remains static. There is
no animation, timer-driven noise, retail asset dependency, or audio-thread work.
