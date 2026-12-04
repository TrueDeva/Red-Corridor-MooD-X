# MIDI control and host mapping

RCMX-4 uses MIDI semantics rather than pretending one manufacturer's panel is
universal. Fixed performance controllers act per MIDI channel inside the
24-voice sampler; learned controllers drive normal plug-in parameters through
JUCE's host-visible parameter path.

## Defaults

| CC | Meaning | Scope |
|---:|---|---|
| Pitch Bend | Pitch | Per MIDI channel; 14-bit, initially +/-2 semitones |
| 1 | Mod Wheel / Release | Default learned mapping to the Release parameter |
| 7 | Channel Volume | Per MIDI channel; scales active voices |
| 11 | Expression | Per MIDI channel; multiplies Channel Volume |
| 64 | Sustain | Per MIDI channel; defers key releases while down |
| 91 | Reverb Send | Default learned mapping to Reverb Depth |
| 120–127 | Channel mode | Reserved; never captured by MIDI Learn |

Pitch bend affects active voices and is retained for later notes on that MIDI
channel. CC121 restores Expression to full scale, centres Pitch Bend, lifts
Sustain, and releases notes that were waiting on the pedal. In accordance with
MMA RP-015 it does not reset Channel Volume. CC120 stops its channel immediately.
CC123 releases all keys on its channel while respecting Sustain.

CC1 is deliberately assigned to Release for MooD-X's pad-performance workflow,
rather than conventional vibrato. Moving it disables **FOLLOW SR**, making the
performed Release authoritative until evidence following is explicitly enabled
again. MIDI Learn can move CC1 to another target or assign Release elsewhere.

## MIDI Learn

Right-click a visible playback, Alchemy, reverb, or output control and choose
**Learn MIDI CC**. Move one absolute 7-bit controller. Right-click again to
inspect or unlearn the assignment.

A CC has one learned target. Assigning an occupied CC moves it to the new
target and the status line names the displaced control. CC7, CC11, CC64, and
channel-mode messages keep their fixed meanings and cannot double-drive an
unrelated parameter. Learn stays armed after one of these reserved messages.

Mappings are stored in plug-in/project state. An explicitly unlearned default
remains unlearned after reload; states without mapping data receive the CC1 and
CC91 defaults. Existing states that explicitly saved the former CC72 Release
mapping keep it. MIDI Learn updates the same APVTS parameters exposed to the
host, so automation can read, write, and subsequently override those values.

This version accepts absolute 0–127 input. Relative/two's-complement encoder
protocols are deliberately deferred until they can be configured and tested
rather than guessed from controller brands.

## Cubase Focus and VST Quick Controls

The first eight exposed parameters have a stable performance order:

1. Output
2. Reverb Depth
3. Release
4. Loop Crossfade
5. PMON Depth
6. Modulator Tune
7. Noise Shift
8. Noise Step

Cubase may still require the user to assign these to Focus or VST Quick
Controls in its own controller setup. MooD-X does not claim a vendor-specific
Arturia, Spitfire, or Steinberg physical layout.

## Standards references

- MIDI Association, [MIDI 1.0 Control Change Messages](https://midi.org/midi-1-0-control-change-messages)
- MIDI Association, [Default Control Change Mapping Profile overview](https://midi.org/what-musicians-artists-need-to-know-about-midi-2.0)
- IETF RFC 4695 errata, [RP-015 reset semantics including preserved CC7](https://www.rfc-editor.org/rfc/inline-errata/rfc4695.html)
