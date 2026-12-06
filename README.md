# FM1EXXLSAMPLE

FM1 has a VCV Rack 2 emulator that is open source. I ported it for MPC OS, and now FM-1 firmwares run on the MPC Sample.

FM1EXXLSAMPLE is a firmware for the **Akai MPC Sample** (stock firmware 1.3.0.12, started from the SD card). It runs the
**FM-1 firmwares** of [FM1EXXL](https://github.com/sunskiefer/FM1EXXL), one at a time, picked at start-up from their covers or a list:
each one the firmware's own program compiled from its author's open source and running natively on the Sample's 64-bit
ARM processor, not emulated. The firmware's own screen is drawn on the Sample's screen, the pads are the FM-1's buttons or
its keyboard, and K1-K3, the encoder and the fader are its knobs. Nothing on the MPC is flashed or changed: take the card
out and the Sample starts as stock.

![FM1EXXLSAMPLE](docs/media/FM1EXXLSAMPLE_1.jpg)

| Loader, COVERS (RHINOTIGER, starred) | Loader, LIST with favourites |
|---|---|
| ![COVERS](docs/media/loader_covers.png) | ![LIST](docs/media/loader_list.png) |
| **SMILEYFACE** | **CASTLETUNIA, bank 2 (KNOB 4 / PRESET / ALGO)** |
| ![SMILEYFACE](docs/media/engine_smileyface.png) | ![CASTLETUNIA](docs/media/bank2_castletunia.png) |
| **FMLARYNX, KEYS mode** | **GLITCH, its own knob names** |
| ![FMLARYNX](docs/media/keys_fmlarynx.png) | ![GLITCH](docs/media/names_glitch.png) |

All screens are FM1EXXLSAMPLE itself on the MPC Sample's 320 x 240 screen (captured in the QEMU test), each a different
firmware.

Built from [FM1EXXL](https://github.com/sunskiefer/FM1EXXL) (the FM-1 firmware player for the Force and the MPCs), which
comes from [EFM Rack](https://github.com/slimtome-svg/efm-rack) (FM-1 firmware player for VCV Rack 2, GPL-3.0-or-later).

**Status: 0.0.4-test, not yet run on a real MPC Sample.** Tested under QEMU (64-bit ARM) inside the MPC Sample 1.3.0.12
firmware's own files, with the Sample's screen, controls and sound stood in for (2026-12-06): every one of the 190 engines
starts and draws its screen, the controls, the loader (covers, list, favourites), saving and the card start-up (with the
check of the stock app) all pass. The test zips are named
`FM1EXXLSAMPLE-<version>-test-mpc-sample-aarch64.zip`. MPC Sample firmware 1.4 is not supported yet.

## What it does

- **190 FM-1 firmwares**, the FM1EXXL engines pack 0.2.1 (`docs/ENGINES.md`), each with its author, licence and source.
- **The loader at start-up, two views.** **COVERS**: each firmware's own start-up screen, Cover Flow style, the one under the
  cursor big in the middle with its name, version and author (183 of the 190 have a cover; the others show their name).
  **LIST**: the names in big letters. Turn the encoder to choose, PLAY to load; SHIFT + pad 3 switches the view.
- **Favourites.** SHIFT + pad 1 stars the firmware under the cursor (a gold star on its cover and in the list), SHIFT + pad 2
  shows only the starred ones. The view, the stars and the last firmware used are kept on the card.
- **The firmware's own screen**, 240 x 240, at full size on the Sample's 320 x 240 screen, with a strip on its right for
  the knob bank, the three knob names and BUTTONS / KEYS.
- **Knob names follow the firmware's pages**, for the firmwares that name their knobs (39 of the 190); the others show the
  FM-1's control names (KNOB 1 ...). A name too long for the strip is shortened (SUSTAIN to SUS, REVERB to VERB ...), never
  cut in the middle of a word.
- **The pads are the FM-1's 14 buttons**, or in **KEYS** mode its keyboard: MIDI notes with the pads' velocity, as
  FM1EXXL's pads play on the Force (168 of the 190 firmwares play from them, 15 more only after PLAY).
- **Each firmware's own memory** (its sounds and patterns) is saved on the card when it changes and when you go back to the
  list, one save per firmware, and loaded with it next time.
- Every firmware's result in the test: `docs/ENGINE-TEST.txt`.

## Controls

| Sample control | Does |
|---|---|
| Encoder | SELECT (in the loader: scroll) |
| PLAY | in the loader: load the engine |
| SHIFT + pad 1 (loader) | star / unstar the firmware under the cursor |
| SHIFT + pad 2 (loader) | favourites only, on / off |
| SHIFT + pad 3 (loader) | COVERS / LIST |
| Fader | MASTER level |
| K1 K2 K3, bank 1 (SHIFT + pad 13) | KNOB 1, KNOB 2, KNOB 3 |
| K1 K2 K3, bank 2 (SHIFT + pad 14) | KNOB 4, PRESET, ALGO |
| SHIFT + pad 15 | pads: BUTTONS / KEYS |
| SHIFT + pad 16 | back to the loader (the engine's memory is saved first) |
| Pads, BUTTONS | 13-16: ARP, SEQ, PLAY, REC / 9-12: EDIT, GLO, HOME, SAVE / 5-8: FX, SEL, ENV, LFO / 1-4: OCT -, OCT +, -, - |
| Pads, KEYS | 16 notes from F3; SHIFT + pad 1 / pad 2 = lower / upper range (all 27 notes of the FM-1 keyboard) |

Pad colours show the mode; holding SHIFT lights the pads that have a SHIFT function (in the loader 1-3, in an engine 13-16
and 1-2 in KEYS).

## Install

1. An MPC Sample on stock firmware **1.3.0.12** (on any other version it checks and does nothing).
2. Unzip `FM1EXXLSAMPLE-<version>-test-mpc-sample-aarch64.zip` and copy its two folders, **`autorun`** and **`FM1EXXLSAMPLE`**, to the
   top of the SD card:

   ```
   autorun/    <- the start script and the program
   FM1EXXLSAMPLE/
     engines/  <- the .fm1x files (190 firmwares)
     covers/   <- per firmware: its cover (.cov) and its name, version, author (.txt)
     saves/    <- each firmware's memory, written by the Sample
   ```

3. Put the card in and switch the MPC on. After the stock start-up the MPC asks **"Start FM1EXXLSAMPLE?"**: **Start** opens
   the loader, **Cancel** keeps the stock MPC (the way to skip it without taking the card out). FM1EXXLSAMPLE first checks
   that the MPC's own app is the 1.3.0.12 one; on any other it does nothing. If it can't start, the stock app comes back by
   itself.

**Uninstall:** delete the two folders `autorun` and `FM1EXXLSAMPLE` from the card. Nothing else on the MPC is changed.
Step by step, with getting the files onto the card: [docs/USER_GUIDE.md](docs/USER_GUIDE.md).

**On the MPC Sample emulator** ([Phenix2417/mpc-sample-emulator](https://github.com/Phenix2417/mpc-sample-emulator), an
Android phone): copy the same two folders into `Internal storage/MPC-Sample`, then `./mpc run`.

## Adding your own firmwares

Any engine file (`.fm1x`) built for **aarch64** goes into `FM1EXXLSAMPLE/engines/` and shows in the list. To make one from an
open-source FM-1 firmware's host build (`.rfm1`), use FM1EXXL's `tools/make_engines.py` with `ENGINE_ARCH=aarch64`:
[FM1EXXL docs/ADD_FIRMWARES.md](https://github.com/sunskiefer/FM1EXXL/blob/main/docs/ADD_FIRMWARES.md). A `NAME.txt` with
`name=` / `version=` / `author=` lines in `FM1EXXLSAMPLE/covers/` gives it its name in the loader (a cover needs the
`.cov` that `tools/pack_card.py --covers` makes from a square picture).

## Not included

- **MPC Sample firmware 1.4**: it has no `/dev/fb0` screen any more; 1.4 needs its own screen code.
- **Closed-source firmwares** (Baud Girl FM-1+VA and others) and the firmwares EFM Rack only runs by emulating the FM-1's
  chip: as in FM1EXXL, they can't be built to run natively.

## Build

`./build.sh` (the MPC Sample program, `build/fm1exxlsample`), then `./build.sh card <engines folder> [<covers folder>]` for the
card (`build/card/`: `autorun` signed for the Sample's script runner, and `FM1EXXLSAMPLE` with the engines). The program needs
no Akai library: the Sample's screen, control surface and sound card are reached with plain Linux calls (`src/hw.h`).
The test under QEMU is in `test/` (`run_qemu_test.py` for the whole card, `engtest.cc` for every engine, `shots.py` for the
pictures); `tools/poster.py` makes the hero picture from them.

## Licence and credits

FM1EXXLSAMPLE is **GPL-3.0-or-later** (`LICENSE`). It includes or builds on:

- **The FM-1 firmwares**: each keeps its own licence (pack 0.2.1: 144 GPL, 37 MPL-2.0, 8 MIT, 1 mixed) and belongs to its
  author: `docs/ENGINES.md` (author, licence, source of each), how they are built: `docs/ENGINES_SOURCE.md`, the licence
  texts in the zip's `FM1EXXLSAMPLE/LICENSES/`.
- **FM1EXXL** by L'Cronx (GPL-3.0-or-later): the firmware driver (`src/fw.h`, `src/engine_api.h`) and the engines pack.
- **EFM Rack** by slimtome-svg (GPL-3.0-or-later): the firmwares' host builds and patches, and how a host drives them.
- **SampleBoot** by pxcm (MIT) and the **MPC Sample emulator** by Phenix2417: what is known of the Sample's screen, control
  surface, sound card and card start-up (no code copied).
- **w2c2** by Bastian Mueller (MIT): turns each firmware into C.

The MPC Sample picture in `art/mpc-sample.png` shows Akai Professional's MPC Sample. Not affiliated with or endorsed by
Akai Professional or inMusic.

By L'Cronx, Croydon, UK. Tips: [ko-fi.com/lcronx](https://ko-fi.com/lcronx)
