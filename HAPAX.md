# Hapax companion

A 6-voice analogue / FM / drum expander for the Squarp Hapax, no sequencer.

## Build

`./build-hapax.sh` (six parts, no SLICE engine, no USB serial console). Last build: image 314 KB, RAM 45.2 of 73.7 KB, pool
323.8 of 368.6 KB. `sh tests/run_hx.sh` renders the screens on the host to `build/hx/*.ppm`.

## Screens and controls

Main: six voice tiles (voice, engine, sound name). Voice: filter and resonance (the engine's own first two knobs), FX1-3
sends; the header shows the CPU load. Effects: tap FX.

SELECT picks the voice; PRESETS the sound; ALGORITHM steps the sound bank (SYNTH, DRUM, then each other engine); EDIT opens
the voice screen; HOME the main screen; OCT- mutes; the keys play the voice. KNOB 1-4 are the engine's own HOME knobs; FX
held, or on a DRUM voice, KNOB 1-3 are FX1-3 and KNOB 4 is LEVEL. OCT- and OCT+ held for five seconds enters UPDATE MODE.

Effects screen: SELECT picks the column (delay, reverb, chorus), KNOB 1-4 edit its rows. The effects are saved with the voices.

## MIDI implementation (Hapax companion)

Voices 1-6 are MIDI channels 1-6 (other channels ignored). USB, TRS and BLE all feed the same parser.

| Message | Effect |
|---|---|
| Bank Select MSB (CC0) | 0 = SYNTH (the ANALOG sounds, then the FM6 sounds), 1 = DRUM, 2 and up = the other engines in this order: PHASE, LOFI, SAMPLE, VOICE, TRIO, WHEEL, GRAIN, PHYS, NOISE, ADPCM. Takes effect at the next Program Change, which picks the sound within the bank. |
| Program Change | the sound's place in that kind's list, 0-based; a number past the list is ignored |
| CC5 / 7 / 10 | glide / level / pan |
| CC9 | mute (64-127 on) |
| CC29 | voice mode: 0-31 POLY, 32-63 MONO, 64-95 LEG, 96-127 UNI. LEG is the Hapax Mono effect's legato: a note that overlaps the last one glides to it without retriggering the envelope |
| CC28 / 72 / 73 / 75 | sustain / release / attack / decay |
| CC74 / CC71 | the engine's own brightness / resonance (ANALOG: cutoff, resonance) |
| CC91 / 93 / 94 | reverb / chorus / delay (FX2 / FX3 / FX1 on the screen) |
| CC20-27 | the engine's parameters E1-E8 (named in the definition files) |
| NRPN 1:0..8 (data CC6, 7-bit) | the shared effects: delay time, feedback, colour, mix; reverb type, size, damping; chorus rate, depth. Any channel |
| CC120 / 121 / 123 | all sound off / reset controllers / all notes off |

Instrument definitions for the Hapax: `hapax/HC_ANALOG.txt`, `HC_FM.txt`, `HC_DRUM.txt` and one `HC_<ENGINE>.txt` for each other engine, made by
`tools/gen_hapax_defs.py` from the firmware's own sound lists. The file syntax was taken from community documentation
(px-xp.github.io/track-definitions/spec), not from Squarp's page, and has not been loaded on a Hapax yet.

Not done: 14-bit CC (no parameter needs more than 128 steps). A same-pitch note-on on a channel that is already sounding that note replaces it, so the Hapax's Unison layers collapse to one voice and a shorter layer's note-off ends it. Use CC29 UNI for a thick sound instead.
