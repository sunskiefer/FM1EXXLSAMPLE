# Changelog

## 0.0.2-test (2026-12-06), not yet run on a real MPC Sample

- All 190 engines of the FM1EXXL engines pack 0.2.1.
- KEYS mode sends MIDI notes with the pads' velocity (as FM1EXXL's pads on the Force): 168 of the 190 firmwares play from
  them, against 75 from the FM-1 keyboard keys 0.0.1 sent.
- The list shows each firmware's own name; the bottom line shows the version and author of the one under the cursor.
- Tested under QEMU inside the MPC Sample 1.3.0.12 firmware's files: every engine starts and draws its screen
  (`docs/ENGINE-TEST.txt`); SIDJ 1.5.1 stops with a fault after PLAY and the list comes back.

## 0.0.1-test (2026-12-06)

- First test: one engine (DUB 1.5.0), the list, the approved controls, the knob strip (names following the firmware's
  pages for firmwares that name their knobs), saving to the card, start-up from the card's autorun.
