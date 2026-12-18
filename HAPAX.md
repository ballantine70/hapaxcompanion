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
