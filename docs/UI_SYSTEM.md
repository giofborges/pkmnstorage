# UI system

Apple's ideas (clarity, deference, hierarchy, room to breathe, feedback,
purposeful motion) adapted to two small, low density screens. It is an
adaptation, not HIG compliance: 44 pt targets do not fit a 320×240 screen
everywhere.

## Principles

1. The top screen informs; the bottom screen acts. Nothing on top needs touch.
2. One prominent element: the circular save button. Everything else is quiet.
3. State is never hidden: save source in the header, "Unsaved" / "No changes",
   a lock banner when the game side is read only.
4. Colour never works alone: words, `X` / `!` / `OK`, rings and badges.
5. Destructive or irreversible actions confirm: release, discard, save, revert,
   remove item, add item, add event.

## Layout

```
TOP 400×240                              BOTTOM 320×240
+--------------------------------------+ +------------------------------+
| Title                      (Unsaved) | | [Storage|Editor|Events|Bag]  | y 2-30
| SOURCE  label | trainer              | |                              |
|--------------------------------------| |   tab content                | y 32-196
|  content card / bank grid | summary  | |                              |
|  [lock banner when read only]        | |                              |
| hints                     SD free MB | | [btn] [btn] [btn]       (↓)  | y 202-236
+--------------------------------------+ +------------------------------+
```

| Element | Size (px) |
| --- | --- |
| Margin | 8 |
| Corner radius | 8 (cards 10-12, sheet 14) |
| Footer button | 86×34 |
| List row | 27-37 high |
| Box slot (touch) | 48×25 drawn, 51×28 pitch |
| Stepper | 34-40 × 25-31 |
| Save button | 40 diameter, 44 touch square, centre (296, 218) |
| Segmented control | 23-28 high |

Smallest targets are the box arrows (40×22). L and R do the same thing.

## Type (system font)

| Token | Scale | About |
| --- | --- | --- |
| `kTitle` | 0.72 | 22 px line |
| `kHeadline` | 0.56 | 17 px |
| `kBody` | 0.47 | 14 px |
| `kCaption` | 0.40 | 12 px, the floor |

Check caption legibility on a real screen.

## Colour tokens

| Token | Light | Dark | Meaning |
| --- | --- | --- | --- |
| background | `#F2F2F7` | `#000000` | canvas |
| surface | `#FFFFFF` | `#1C1C1E` | cards, rows |
| fill | `#E5E5EA` | `#2C2C2E` | controls, selection |
| separator | `#C6C6C8` | `#48484A` | hairlines, pressed |
| text | `#1C1C1E` | `#F2F2F7` | primary |
| secondary | `#55555B` | `#AEAEB2` | supporting |
| accent | `#0060C7` | `#4DA3FF` | selection, actions |
| success | `#1B6E34` | `#4CD97B` | saved, checks passed |
| warning | `#855000` | `#FFB340` | unsaved, worth checking |
| danger | `#B3261E` | `#FF7A70` | illegal, destructive |

All text colours reach at least 4.5:1 on background, surface and fill in both
themes (`node tools/check.mjs`). Toggle the theme under Saves & transfers.

## Controls

| Context | D-pad / Circle Pad | A | B | X | Y | L / R | Touch |
| --- | --- | --- | --- | --- | --- | --- | --- |
| Games | move | open | | rescan | Saves & transfers | | tap select, tap again open |
| Save list | move | open | back | rescan (transfers) | | | same |
| Storage | cursor, crosses screens | pick up / drop | cancel, exit | actions | legality | box | tap select, tap again pick up, tap target drop |
| Editor | row, ◀▶ ±1 | type value | back to Storage | next page | legality | coarse step | steppers (hold repeats), tap value to type |
| Events | move | add | exit | rescan | | | tap, tap again add |
| Bag | row, ◀▶ ±1 | type quantity | exit | next pocket | add item | ±10 | steppers, ±10 buttons |
| Workspace | | | | | | | START save, SELECT next tab |
| Sheet | | confirm | cancel | | | | two 142×40 buttons |

## State flow

```
Boot (folders, config, data, optional update check: B skips)
 └ Games ──Y── Saves & transfers ─┐
     └ Save list (active | backups)┤
                                   └ load → verify → back up → Workspace
Workspace: clean ──edit──> unsaved ──START/○──> confirm ──> progress ──> saved
           unsaved ──B──> "Discard changes?"
```

HOME and sleep are blocked only while writing.

## Motion and feedback

| Moment | Behaviour |
| --- | --- |
| Press | control insets 1 px and darkens; the save circle shrinks |
| Confirm sheet | eases up from the bottom; input ignored until it has settled |
| Progress | determinate bar for boot, backup and save |
| Result | toast with a coloured dot and a sentence; errors stay longer |

Motion is limited to the sheet and press states. Not implemented: screen
transitions, rumble (the hardware has none) and sound.
