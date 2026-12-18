# Upstream sources

This repository starts as an unmodified import of:

- hugelton/Felucca @ f5b8b5d (GPL-3.0-only), release 1.8.5
- hugelton/Felucca-Engines @ 9a304aa (MIT), vendored at firmware/engines/
- hugelton/felucca-bsp @ e825882 (MPL-2.0), vendored at firmware/bsp/

The submodules are vendored as plain files so the repository builds without --recurse-submodules.
See LICENSING.md for the licence of each part. The firmware as a whole is GPL-3.0-only.

Changes since the import: NPART 4 -> 6; the sequencer UI, editor, menus, projects, user presets, categories and song chain
removed (ui_hapax.c, hx_store.c and core_hx.c replace them); fixed channel routing 1-6; Hapax CC, NRPN, Bank Select and
Program Change map (midi_control.c); SLICE and the USB serial console off (RAM). Most of the old sequencer code in seq.c,
perform.c, motion.c, chord.c and click.c is still in the source and is dropped by the linker where unreferenced.
