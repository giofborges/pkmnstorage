# PKSM Lite: a PKSM-inspired save manager and Pokémon editor for 3DS

For consoles running custom firmware (Luma3DS). Built on devkitARM, libctru,
citro2d and citro3d. Not affiliated with PKSM, Nintendo or The Pokémon Company.
No sprites, game data or event files are included.

## Read this first: verification status

| Item | Status |
| --- | --- |
| `.3dsx` build | Clean build on 2026-12-04 with devkitARM 16.1.0: 0 warnings (`-Wall -Wextra`). |
| `.cia` build | Built on 2026-12-04 with makerom 0.19.0 and bannertool 1.2.3 (`carstene1ns/3ds-bannertool`). **Never installed.** |
| Host tests (`tests/`) | Type-checked with the ARM compiler, **never run** (no desktop C++ compiler). |
| `node tools/check.mjs` | Ran and passed: theme contrast, shuffle table inversion, include paths, `core/` portability. |
| `node tools/make_assets.mjs` | Ran; produced the icon, banner and silent audio. |
| `tools/gen_data.mjs` | Not run (needs CSV files you download). |
| Real hardware / emulator | **Not tested at all.** |
| Save offsets, title ids, RSF | Written from memory of community documentation (PKHeX, PKSM, Checkpoint). **Unverified.** |

Treat this as a scaffold to verify, not as a tool to trust with a
save you care about. Make your own Checkpoint backup first.

## What works in the code, and what is still a TODO

| Area | State |
| --- | --- |
| Gen 6 (X, Y, ΩR, αS) | Boxes, party (edit in place), editor, bag, event cards, write-back |
| Gen 7 (S, M, US, UM) | **Read only**: view, check, copy to Bank, dump. Writing needs MemeCrypto signing |
| Gen 1, 2, 3 | Save detected; no editor |
| Gen 4, 5 | Detected; PK4/PK5 crypto ready; no save adapter. DS cartridge SPI access missing |
| Gen 8 (SwSh up to 1.3) | PK8 layout and crypto, format tag in the Bank; SCBlock container not implemented; size-based detection only |
| Cross-generation transfer | Refused (no converters). The Bank holds PK6 and PK7 side by side |
| Legality | Structural checks only, **not** a full legality analysis |
| Events | Injects your own `.wc6` files; no event database, no compatibility check; Gen 7+ TODO |
| Bag | Gen 6; adding is limited to Items, Medicine and Berries; pocket membership is not checked |
| Party | Edit, reorder, copy out. Adding or removing members is TODO |
| Wireless | No built-in receiver. Backups that Checkpoint receives on the console appear under Saves & transfers |
| Update check | Notify only, off by default. The 3DS SSL module is old, so many HTTPS hosts will refuse |

Find every extension point with a search for `TODO(`.

## Build

### 1. Toolchain (Windows)

Install devkitPro with the graphical installer from
<https://devkitpro.org/wiki/Getting_Started> (select **3DS Development**), then
in the devkitPro **MSYS2** shell:

```sh
pacman -S 3ds-dev
```

For `.cia` you also need `makerom` (from `3DSGuy/Project_CTR` releases) and
`bannertool` (the original repository is gone; `carstene1ns/3ds-bannertool` is a
community-run source). Neither is guaranteed to come with `3ds-dev`. Put them on `PATH` or pass
`MAKEROM=/path BANNERTOOL=/path`. Download them only from sources you trust.

### 2. Compile

In the devkitPro MSYS2 shell, in this folder (a path without spaces):

```sh
make            # PKSM.3dsx and PKSM.smdh
make cia        # PKSM.cia
make clean
```

### 3. Host tests (do this before touching a console)

Needs any desktop C++17 compiler (`pacman -S gcc` in MSYS2 works):

```sh
make -C tests run
```

Then check your own save, copied from a Checkpoint backup. This only reads it:

```sh
./tests/host_tests /path/to/main
```

It must report `round trip: byte exact`, your trainer name and your party. If it
does not, an offset or checksum is wrong: **do not write with the app**.

### 4. Optional data (names, levels, stats)

Without data, the app shows `Species #25`, cannot edit by level and does not
recalculate party stats. Download the CSV files listed at the top of
`tools/gen_data.mjs` from the PokeAPI repository, then:

```sh
node tools/gen_data.mjs path/to/csv 6
```

Output goes to `romfs/data/` (rebuild), or copy it to
`sdmc:/3ds/PKSM/lite/data/` without rebuilding.

## Deploy

| Target | Steps |
| --- | --- |
| Homebrew Launcher | Copy `PKSM.3dsx` to `sdmc:/3ds/PKSM/PKSM.3dsx` (or `make deploy SD=/e`) |
| HOME Menu | Copy `PKSM.cia` to the SD card and install it with FBI (Install CIA) |
| Over Wi-Fi | In Homebrew Launcher press Y, then `3dslink -a <console ip> PKSM.3dsx` |
| Universal Updater | Needs the `.cia` published somewhere and a UniStore entry; not included |

**If you already use the original PKSM:** `make deploy` and the path above
replace its `PKSM.3dsx`. Rename or back up that file first. This app keeps its
data in `sdmc:/3ds/PKSM/lite/` and uses its own title id (`0xF5C4A`).

```
sdmc:/3ds/PKSM/lite/
  backups/<game>/<timestamp>/   raw save + extdata/, made on open and before each write
  bank/bank.bin                 offline storage (bank.prev = previous version)
  dumps/                        exported .pk6 / .pk7
  events/gen6/                  your .wc6 files
  extra/                        loose saves (VC, ROM, transferred)
  data/                         optional name and stat tables
  config.ini                    theme=, update_url=, save=<path>, vc=<titleid>,<1|2>
```

## Test safely

1. **Emulator** (a maintained Citra fork such as Azahar): good for UI, input and
   the Saves & transfers flow with a copied `main` in `extra/`. Title scanning,
   ExtData, secure values and cartridges are not proof there.
2. **Console, backups only:** make a Checkpoint backup of the game. Open that
   backup (not the active save), change one thing, save, restore it with
   Checkpoint, and confirm the game loads it and shows the change.
3. **Console, active save:** only after step 2 works, and keep an untouched
   Checkpoint backup outside the console.
4. **Checklist per game:** load, box edit, party edit, bag edit, event card
   collection from the delivery person, Bank move both ways, game still saves.
5. **Failure cases:** a new game without a starter (view only, with guidance), a
   never-saved title, a truncated or edited file (refused as corrupt), a full or
   write-protected SD card.

### Recovering

Restore with Checkpoint: copy `backups/<game>/<timestamp>/main` into a new
folder under `sdmc:/3ds/Checkpoint/saves/<that game>/` and restore it. ExtData
copies are in the `extdata/` subfolder and restore the same way from
Checkpoint's extdata tree.

## More

- [Architecture](docs/ARCHITECTURE.md)
- [UI system](docs/UI_SYSTEM.md)
