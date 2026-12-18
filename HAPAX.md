# Hapax companion: spike notes

Goal: a 6-channel analogue / FM / drum expander for the Squarp Hapax, no sequencer.

## Spike 1: NPART 4 -> 6 (unmodified otherwise)

- Baseline (NPART 4): RAM 62,452 of 73,728 B, pool 326,236 of 368,640 B. Builds and packages.
- NPART 6: the format and per-part-seed static_asserts fail (saved-project formats and noise seeds are sized for 4 parts).
  With those asserts disabled (SPIKE_SA, temporary) it compiles, then fails to link:
  RAM overflows by 2,004 B and the pool by 3,328 B.
- So the part count itself fits with a little trimming. Not yet measured: render time, which needs the FM-1.
- Do not install a build from this branch for saving projects: the project formats are not valid for 6 parts.

## Spike 2: making six parts link (build-hapax.sh)

- FELUCCA_SLICE=0 and FELUCCA_CDC=0 (no SLICE engine, no USB serial console) and SL_LEN 4096 -> 2048 with PB_FRAMES fixed at 4096.
- Result: package builds. RAM 67,908 of 73,728 B (build requires 4,096 B headroom), pool 347,392 of 368,640 B.
- MIDI routing needs no change: with MIDI IN = CH1-4 the code maps channels onto NPART parts, so channels 1-6 reach parts 1-6.
- Not done: the saved-project formats (asserts still disabled), the song chain (18.8 KB of RAM) and the sequencer are still in.
- UI: tests/ui_render.c at six parts reports about 20,000 layout findings. The screens (mixer, tracks, song) are laid out for four
  columns and draw past the 240 px edge. The OCT UP/DN delay in perform.c was sized for the old 8192-frame loop and is unchecked.
- A build from this branch must not be installed yet: the autosave and slots write structures sized for four parts.

## Next

Strip the sequencer and song-chain state, define a fixed channel 1-6 routing, a Hapax CC map, and a new project format.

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

Effects screen: tap FX. SELECT picks the column (delay, reverb, chorus), KNOB 1-4 edit its rows. FX held on a voice screen still remaps the knobs to the voice's sends. The effects are saved with the voices.

## Controls (engines)

ALGORITHM steps the selected voice through the banks (SYNTH, DRUM, then each other engine); PRESETS steps the sounds in the
bank; the voice screen's KNOB 1-4 are the engine's own HOME knobs; FX held, or a DRUM voice: FX1-3 and LEVEL.
