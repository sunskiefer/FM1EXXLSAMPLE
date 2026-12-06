# FM1EXXLSAMPLE user guide

FM1EXXLSAMPLE runs the FM-1 firmwares (190 of them, the FM1EXXL engines pack 0.2.1) on the Akai MPC Sample, one at a time.
It starts from the SD card and changes nothing on the MPC: without the card, or with **Cancel** at start-up, the MPC is
stock.

## 1. What you need

- An **Akai MPC Sample on stock firmware 1.3.0.12**. Firmware 1.4 is not supported yet: on any other version FM1EXXLSAMPLE
  checks the MPC's own app and does nothing.
- A **microSD card** the MPC Sample uses (formatted by the MPC Sample, or exFAT), with about 150 MB free.
- The release zip `FM1EXXLSAMPLE-<version>-mpc-sample-aarch64.zip` from
  [the releases page](https://github.com/sunskiefer/FM1EXXLSAMPLE/releases).

## 2. Put it on the card

1. Switch the MPC off and take the card out. Put it in a card reader on your computer.
2. Unzip the release zip. Inside its folder are two folders, `autorun` and `FM1EXXLSAMPLE`: copy **both** to the **top** of
   the card (not into another folder), next to whatever is already there:

   ```
   (top of the card)
     autorun/
       autorun.sh, autorun.json, autorun.check
       fm1exxlsample/        <- the program and its start script
     FM1EXXLSAMPLE/
       engines/              <- the 190 firmwares (.fm1x)
       covers/               <- each firmware's cover (.cov) and its name, version, author (.txt)
       saves/                <- each firmware's sounds and patterns, written by the MPC
       ENGINES.md, SOURCE.md, LICENSES/
   ```

3. **A card that already has an `autorun` folder** (SampleBoot, SampQOL, Melodee ...): keep a copy of it first. A card holds
   one autorun. With **SampleBoot** you can keep both: copy the *contents* of FM1EXXLSAMPLE's `autorun` folder into
   `autorun/mods/FM1EXXLSAMPLE/` (SampleBoot's folder for other systems) and keep `FM1EXXLSAMPLE/` at the top of the card;
   FM1EXXLSAMPLE then appears in SampleBoot's menu.
4. Eject the card on the computer, put it back in the MPC.

## 3. Start it

Switch the MPC on. After the stock start-up the MPC asks **"Start FM1EXXLSAMPLE?"**:

- **Start**: FM1EXXLSAMPLE checks that the MPC's own app is the 1.3.0.12 one, stops it and opens the loader.
- **Cancel**: the MPC carries on as stock. This is how you skip FM1EXXLSAMPLE without taking the card out.

If FM1EXXLSAMPLE can't start (no `FM1EXXLSAMPLE/engines` folder, another firmware version), the stock MPC stays or comes
back by itself. To go back to the stock MPC while FM1EXXLSAMPLE runs, switch the MPC off and on and press **Cancel**.

## 4. The loader

Two views, switched with **SHIFT + pad 3**; the MPC remembers the one you used last.

- **COVERS**: each firmware's own start-up screen. The one under the cursor is big in the middle, with its name, version and
  author below; its neighbours are at the sides. The number top right is where you are (149/190).
- **LIST**: the names in big letters, the version and author of the one under the cursor at the bottom.

| Control | Does |
|---|---|
| Encoder | move through the firmwares |
| PLAY | load the firmware under the cursor |
| SHIFT + pad 1 | star / unstar it (a gold star on its cover and beside its name) |
| SHIFT + pad 2 | show only the starred ones, or all again (COVERS ★ FAV) |
| SHIFT + pad 3 | COVERS / LIST |

Holding SHIFT lights pads 1-3. The stars, the view and the last firmware used are kept on the card
(`FM1EXXLSAMPLE/favourites.txt`, `loader.txt`, `last.txt`).

## 5. Playing a firmware

The firmware's own screen fills the left of the MPC's screen; the strip on the right shows the knob bank, what K1-K3 turn
and BUTTONS or KEYS.

| Control | Does |
|---|---|
| Encoder | the FM-1's SELECT encoder |
| Fader | MASTER level |
| K1 K2 K3 | bank 1: KNOB 1, KNOB 2, KNOB 3; bank 2: KNOB 4, PRESET, ALGO |
| SHIFT + pad 13 / pad 14 | bank 1 / bank 2 |
| SHIFT + pad 15 | pads: BUTTONS or KEYS |
| SHIFT + pad 16 | back to the loader (the firmware's sounds and patterns are saved first) |

**BUTTONS**: the pads are the FM-1's 14 buttons:

| | | | | |
|---|---|---|---|---|
| pads 13-16 | ARP | SEQ | PLAY | REC |
| pads 9-12 | EDIT | GLO | HOME | SAVE |
| pads 5-8 | FX | SEL | ENV | LFO |
| pads 1-4 | OCT - | OCT + | - | - |

**KEYS**: the pads play notes from F3 with their velocity; SHIFT + pad 1 / pad 2 move to the lower / upper range (all 27
notes of the FM-1's keyboard). Most firmwares play from the pads; sequencers and drum machines start with PLAY (BUTTONS,
pad 15).

The strip shows the firmware's own knob names for firmwares that name them, and they change with its pages; long names
are shortened (SUSTAIN to SUS). For the others it shows KNOB 1 ... (the firmware's own screen shows its names).

Each firmware's sounds and patterns are saved on the card (`FM1EXXLSAMPLE/saves/`) when they change and when you go back to
the loader, and come back the next time you load it.

## 6. Your own firmwares

Any engine file (`.fm1x`) built for aarch64 goes into `FM1EXXLSAMPLE/engines/`; it shows in the loader with its file name.
How to build one from an open-source FM-1 firmware: [FM1EXXL docs/ADD_FIRMWARES.md](https://github.com/sunskiefer/FM1EXXL/blob/main/docs/ADD_FIRMWARES.md)
(with `ENGINE_ARCH=aarch64`). A `<name>.txt` in `FM1EXXLSAMPLE/covers/` with `name=`, `version=`, `author=` lines gives it
its name; `tools/pack_card.py --covers` makes its cover (`.cov`) from a square picture.

## 7. Uninstall

Delete the two folders `autorun` and `FM1EXXLSAMPLE` from the card (or only `autorun/mods/FM1EXXLSAMPLE/` and
`FM1EXXLSAMPLE/` under SampleBoot). Nothing else on the MPC was changed.
