# Architecture

## Layers

```
app/        screens and tabs: what the user does
ui/         theme tokens, painter, widgets, input
platform/   3DS and SD I/O: titles, archives, backups, writing, network
core/       portable C++17: formats, saves, Bank, rules. No <3ds.h>
```

Dependencies point downward only. `core/` builds on a desktop for tests.

## Folders

```
Makefile              .3dsx (default), .cia, deploy, test
include/  source/     mirrored: core/ platform/ ui/ app/ (app/screens/)
romfs/data/           optional generated tables
resources/            app.rsf, icon.png, banner.png, audio.wav
tests/                host tests
tools/                asset and data generators, toolchain-free checks
```

## Modules

| Module | Responsibility |
| --- | --- |
| `core/pkcrypto` | Entity encryption, Gen 4-8 |
| `core/pokemon` | PK6/PK7 fields and mutators |
| `core/games` | Title catalogue |
| `core/save`, `save3ds`, `saveload` | `SaveFile` interface, Gen 6/7 adapter, detection |
| `core/bank` | Versioned, checksummed offline storage |
| `core/session` | The only path for mutations; rules and dirty flags |
| `core/legality` | Rule list producing issues |
| `core/events` | Wonder card parsing |
| `core/gamedata` | Optional names, growth curves, stats |
| `platform/sources` | Cartridge, SD titles, Checkpoint backups, files |
| `platform/archive` | Save and ExtData archives, secure value |
| `platform/saveio` | Backup and write pipeline |

## Save pipeline

```
open:  read -> parse + verify every block checksum -> back up raw save
       -> back up ExtData (failure blocks editing) -> workspace
save:  confirm -> stage bank.bin.new -> back up again -> serialize
       -> re-parse the new image -> check the source is unchanged
       -> write -> commit -> read back and compare (restore on mismatch)
       -> clear secure value (SD titles) -> swap in the new Bank
```

Rules that protect data:

- A save whose checksums do not validate is never written.
- Save files are overwritten in place at the same size, never recreated.
- No starter: the game side is view only. Blank or missing save: guidance only.
- Unknown Bank formats are preserved and cannot be overwritten.
- If the game write fails the Bank is not replaced. If only the Bank swap fails,
  `bank.bin.new` is kept, and recovered under a new name on the next open.
- Known limit: the save write and the Bank swap are not one atomic operation.
  Power loss between them leaves the game updated and the new Bank staged.

## Adding a generation

1. Add an entity class or extend `Pokemon` using the matching `EntityLayout`.
2. Implement `SaveFile`; add detection in `core/saveload.cpp`.
3. Add titles to `core/games.cpp` and limits to the adapter.
4. Add conversion in `EditSession::canHold` only once a converter exists.
5. Add host tests, then run `host_tests <real save>` for a byte exact round trip.

## Plug-in points

| TODO tag | Needed |
| --- | --- |
| `TODO(crypto)` | Gen 7 MemeCrypto signature (`core/save3ds.cpp`) |
| `TODO(offsets)` | Gen 7 bag and wonder cards; Japanese/Korean Game Boy layouts |
| `TODO(gen1/2)`, `(gen3)`, `(gen4/5)`, `(gen8)` | Save adapters (`core/saveload.cpp`) |
| `TODO(convert)` | Cross-generation transfer |
| `TODO(tables)` | Learnsets, encounters, event database |
| `TODO(data)` | Move PP, per-form stats, item pocket membership |
| `TODO(ds)` | DS cartridge SPI (`platform/saveio.cpp`) |
| `TODO(verify)` | Title ids, wonder card fields |
