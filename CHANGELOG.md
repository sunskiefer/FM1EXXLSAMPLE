# Changelog

## 0.0.4-test (2026-12-06), not yet run on a real MPC Sample

- **Cover Flow loader**: COVERS (each firmware's own start-up screen, the selected one big, its neighbours at the sides,
  name, version and author below; 183 of 190 have a cover) and LIST, switched with SHIFT + pad 3.
- **Favourites**: SHIFT + pad 1 stars a firmware, SHIFT + pad 2 shows only the starred ones. The view, the stars and the last
  firmware are kept on the card.
- **Start-up prompt**: the MPC asks "Start FM1EXXLSAMPLE?" at boot; Cancel keeps the stock MPC (skip it without taking the
  card out).
- **Stock app check**: FM1EXXLSAMPLE starts only when the MPC's own app is the 1.3.0.12 one (its md5); on any other the
  stock MPC stays.
- `docs/USER_GUIDE.md`: getting it onto the card, SampleBoot, the loader, playing, uninstall.

## 0.0.3-test (2026-12-06), not yet run on a real MPC Sample

- Renamed FM1EXXLSAMPLE everywhere: the list's title, the card folder `FM1EXXLSAMPLE/`, the program and the zip.
- Knob names too long for the strip are shortened (SUSTAIN to SUS, REVERB to VERB, words over 6 letters lose vowels from the
  end), never cut in the middle of a word.
- Fixed: after SHIFT + pad 16 (back to the list), SHIFT stayed held into the next engine, so pad 15 switched to KEYS instead
  of pressing the FM-1's PLAY.
- The list's count moved to the bottom right (it ran into the title).
- New pictures: the hero picture with the MPC Sample and FM1EXXLSAMPLE's own screens, each a different firmware.

## 0.0.2-test (2026-12-06), as SMPLFM1

- All 190 engines of the FM1EXXL engines pack 0.2.1.
- KEYS mode sends MIDI notes with the pads' velocity (as FM1EXXL's pads on the Force): 168 of the 190 firmwares play from
  them, against 75 from the FM-1 keyboard keys 0.0.1 sent.
- The list shows each firmware's own name; the bottom line shows the version and author of the one under the cursor.
- Tested under QEMU inside the MPC Sample 1.3.0.12 firmware's files: every engine starts and draws its screen
  (`docs/ENGINE-TEST.txt`); SIDJ 1.5.1 stops with a fault after PLAY and the list comes back.

## 0.0.1-test (2026-12-06), as SMPLFM1

- First test: one engine (DUB 1.5.0), the list, the approved controls, the knob strip (names following the firmware's
  pages for firmwares that name their knobs), saving to the card, start-up from the card's autorun.
