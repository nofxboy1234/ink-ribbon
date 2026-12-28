# Ink Ribbon

A native **sokol + C11** recreation of the opening section of *Resident Evil 2
Remake* (Claire 2nd Run, Hardcore) where the **2D architectural map is the
playable game**, rendered full-screen with OpenGL 3.3 Core (`SOKOL_GLCORE`).

## Features

- Full-screen, batched 2D vector renderer built directly on sokol_gfx:
  anti-aliased shapes, rounded corners, recessed room fills with inner edge
  bevels, a dotted architectural background grid with `+` intersection ticks,
  procedural vignette/film-grain backdrop shader, glowing ECG monitor, vector
  icons, and a 2x-oversampled `stb_truetype` glyph atlas.
- All **12 rooms** across `1F` and `B1` at the exact specified coordinates,
  with automatically extracted perimeter walls (no internal rect seams),
  rounded Entrance / East Yard corners, stair treads, Fire Escape L-shaped
  metal stairs, East Yard fence gap, and Door 4 threshold connector.
- Exact **White / Red / Blue** door state discovery, key-item unlocks
  (`Cutting Tool`, `Courtyard Key`), automatic unlocked doors, and directional
  staircase hysteresis for all three staircases.
- Full RE2R-style UI suite: 2D Map HUD with proximity callouts, Items screen
  with animated PQRST ECG / quick-slot D-pad / action menu / combining /
  discard confirmation, Files reader with wrapping and pages, shared Item Box
  (store / take out), Use-Item prompt for locked doors & typewriter, item
  pickup overlay, Typewriter `SAVE` screen with overwrite confirmation and
  `saves.dat` persistence, and Pause menu.
- Categories are rendered as simple color-filled geometric shapes on the map,
  in inventory slots, in the Item Box, and in pickup previews.

## Build

```sh
make            # builds ./ink-ribbon with gcc -std=c11 -O2 -Wall -Wextra
make clean
```

Requires `gcc`, OpenGL/X11 development libraries and the bundled headers in
`third_party/` (`sokol_app.h`, `sokol_gfx.h`, `sokol_glue.h`, `sokol_log.h`,
`sokol_time.h`, `stb_truetype.h`).

## Run

```sh
./ink-ribbon                         # fullscreen borderless (1920x1080 reference)
./ink-ribbon --windowed              # 1920x1080 windowed
./ink-ribbon --trace trace.jsonl     # periodic JSONL state snapshots
./ink-ribbon --input-script s.txt    # deterministic scripted input playback
./ink-ribbon --screenshot-dir shots  # prefix for relative screenshot paths
```

## Controls

| Input | Action |
| --- | --- |
| `WASD` / Arrow keys | Move Claire (8-directional, wall sliding, weighted smooth turning; pivots in place when changing direction from a standstill) |
| `Shift` | Run latch: while moving, tap or hold either Shift to run (`46 u/s`); stays running after release until movement stops (walk is `22 u/s`) |
| `F` / `Enter` / `Space` | Interact / confirm |
| `Tab` / `I` | Toggle Items UI (Tab also closes Files/Items to map) |
| `Q` / `E` | Cycle tabs `Map <-> Items <-> Files` |
| `O` | Open Files UI |
| Mouse wheel / `Z` / `X` | Zoom map in/out (`1.4x` .. `6.0x`, default `3.6x`) |
| Left-click drag | Pan camera; the on-map circle reticle is the mouse cursor |
| `R` | Reset zoom / pan and snap the reticle back onto Claire |
| `[` / `]` or `PageUp` / `PageDown` | Inspect other discovered floor (`1F` / `B1`) |
| `Esc` / `Backspace` | Close menu/modal, cancel, or toggle Pause |
| Mouse / arrows | Menu navigation |

Walking with movement keys always snaps the view back to Claire's floor.
Leaving the map screen (Items, Files, Item Box, Pickup, Use-Item, Save, Pause)
or stopping movement resets the run latch, so the next movement starts at walk
speed. The `--trace` JSONL snapshots include `"running":true/false` alongside
position, floor, room, facing, camera/pan/cursor state, screen, inventory
count, and save count.

On the map the OS pointer is hidden and the RE2R crosshair + circle reticle
acts as the cursor: it starts locked to Claire (the OS pointer is warped to her
screen position on startup and on `R`), then tracks the absolute OS pointer 1:1
once you move the mouse. Left-click drag pans the map together with the
reticle. Hovering the free reticle within 18 px of a revealed item, door, Item
Box, or Typewriter shows a compact hover label. Stair transitions shift the
camera by the same displacement as Claire so her screen position never jumps
between floors. Starting to move from rest automatically resets zoom, pan, and
the reticle back onto Claire if the view had been changed.

## Input script format

Commands are executed sequentially using simulation time:

```text
wait 0.5
hold shift+d 6.0
press f
wait 0.25
screenshot shots/pickup.png
zoom 1.5
press ]
quit
```

Supported key names: `w a s d`, `up down left right`, `shift`, `enter`,
`space`, `esc`, `tab`, `backspace`, `pageup`, `pagedown`, `[`, `]`, letters,
digits. Combine keys with `+` (e.g. `hold shift+d 1.5`). `screenshot` writes
the exact rendered OpenGL framebuffer as a binary P6 `.ppm` file.
`hold <keys> <sec>` holds keys for a fixed time, `press <keys>` emits one
tap, and `down <keys>` / `up <keys>` hold and release keys independently
(handy for overlapping inputs such as latching a run with Shift and then
releasing Shift while still holding a direction). `mouse_move <dx> <dy>`
moves the map reticle by a relative delta and `mouse_drag <dx> <dy>` does the
same with the left button held for one frame to pan the map.

## Source layout

- `src/main.c` — sokol entry point, CLI flags, input/script/trace/screenshot.
- `src/sokol_impl.c` — single compilation unit (`SOKOL_IMPL`, `SOKOL_GLCORE`).
- `src/renderer.h/.c` — sokol_gfx batched 2D renderer, shaders, font atlas.
- `src/world.h/.c` — rooms, doors, items, files, facilities, walls, collision.
- `src/game.h/.c` — state machine, physics, doors/stairs, inventory, saving.
- `src/ui.h/.c` — map HUD and all RE2R-style UI screens.
- `assets/fonts/` — Noto Sans Condensed regular & semibold.

## Walkthrough

Start in the Cemetery, grab the Ink Ribbon, descend the West Entrance Stairs
into B1, continue through the Underground Passage and up the East Entrance
Stairs into East Yard. Collect the Red/Blue Herbs and Cutting Tool, combine the
herbs if desired, return to B1 to cut the Guardroom chain, loot the Guardroom
(Item Box available), then unlock the Courtyard Wire Fence Gate with the
Courtyard Key. Explore Fire Escape and East Hallway, enter Watchman's Room and
proceed to the Break Room Hallway, collect Combat Knife / Flame Rounds, and
finally use the typewriter in the Break Room with an Ink Ribbon to save.
