# Hapax companion: spike notes

Goal: a 6-channel analogue / FM / drum expander for the Squarp Hapax, no sequencer.

## Spike 1: NPART 4 -> 6 (unmodified otherwise)

- Baseline (NPART 4): RAM 62,452 of 73,728 B, pool 326,236 of 368,640 B. Builds and packages.
- NPART 6: the format and per-part-seed static_asserts fail (saved-project formats and noise seeds are sized for 4 parts).
  With those asserts disabled (SPIKE_SA, temporary) it compiles, then fails to link:
  RAM overflows by 2,004 B and the pool by 3,328 B.
- So the part count itself fits with a little trimming. Not yet measured: render time, which needs the FM-1.
- Do not install a build from this branch for saving projects: the project formats are not valid for 6 parts.

## Next

Strip the sequencer and song-chain state, define a fixed channel 1-6 routing, a Hapax CC map, and a new project format.
