# SimCity remake (C, SDL3)

A personal remake of SimCity for DOS. The rules follow v1.07. It holds no game data: graphics, sounds, messages and
scenarios are read when the program starts, from your own copy of the game. That can be a disk image, or a folder with v1.02, v1.07, v1.10
or Classic 2.00. The combined folder (`../docs/combined-folder.md`) has everything.

## Build

You need CMake 3.20 or newer, a C11 compiler and SDL3 (`brew install sdl3` on a Mac).

```
cmake -S . -B build
cmake --build build
./build/simcity
```

Without a path, the program uses `SIMCITY_PATH`, then `game` in `simcity.ini`, then the folder you chose last time, and otherwise asks for one.

## Options

`simcity.ini` sets the defaults: game folder, graphics mode, graphics set and its source, monster colour, title screens, sound, music and
disasters. Each choice is listed in the file.
The program uses the first one it finds in the current folder, next to the program, the folder above the program, or your settings folder
(Mac: `~/Library/Application Support/simcity-sdl3/simcity/`). If there is none, it makes one in the settings folder. It prints the path it uses.
The menus change the same options, and System > Save options writes them back. Command line:
`--graphics`, `--set`, `--sound`, `--ini FILE`. To be asked for the game folder again, use `--choose-data`; the choice goes into `simcity.ini`.

- Modes: `ega`, `vga`, `mcga`, `ega-low`, `tandy`, `cga`, `mono`. Low-resolution art is drawn at double size.
- Sets: asia, medieval, west, future-usa, future-europe, moon (not in CGA).
- `graphics = best` (the default) starts in VGA 640x480 when your copy has Classic's VGA title, otherwise EGA. G works on the title
  screen too, and the title screen always shows the current mode.
- Sounds: v1.07, v1.02, Sound Blaster (Classic VOC files), PC speaker. Music is Classic's, through an approximate FM synth.
- Saves: Load city and Save city open in the `saves =` folder, relative to `simcity.ini`. The repo's INI uses `../saves` (the `saves` folder at the top of the repo). Git ignores it.
- Windows: `layout = original` gives the DOS game's movable Edit, Maps and Graphs windows. `layout = panel` gives one large city view with a
  side panel (also Windows > Side panel). `animation` (`frequent` or `slow`) and `animate_all` (`on` or `off`) match the original's Frequent animation and Animate all.

An option that your copy has no files for falls back or is refused with a message.

## Controls

| Input | Action |
|---|---|
| left click / drag | use the tool (drag works for bulldozer, road, power line, rail, park) |
| right drag, arrow keys, wheel | scroll |
| power plant button | click again to switch between coal and nuclear |
| 0 to 4 | speed (0 pauses) |
| G or the Graphics menu | switch graphics mode |
| M, B, E, Q | maps, budget, evaluation, query |
| Ctrl-G, Ctrl-M, Ctrl-E, Ctrl-B, Ctrl-U | graphs, maps, edit, budget, evaluation (as in the original) |
| Ctrl-C, Ctrl-H | close or hide the front window |
| Ctrl-T | terrain editor (Esc leaves it) |
| drag a title bar, or the Edit window's bottom right corner | move a window, resize Edit |
| Esc | close a window |
| type FUND | the original cheat, with the original side effect |

## Layout

- `src/sim.c`, `zone.c`, `traffic.c`, `scan.c`, `eval.c`, `disaster.c`, `sprite.c`, `tools.c`, `terrain.c`, `rng.c`, `city.c`: the game rules, no SDL. They follow `../docs`.
- `src/message.c`: the message line's queue.
- `src/assets.c`: disk image, compression, graphics, sound and message decoding.
- `src/main.c`, `ui.c`, `audio.c`: the SDL3 front end.
- `tests/test_sim.c`: `./build/test_sim [game path] [years] [folder for decoded images]`.

`./build/simcity --help` lists options for automatic screenshots.

## Known guesses and gaps

- The "fastest" speed is held to 10 steps a second. The original was limited only by the computer.
- Window positions come from the EGA tables. The canvas is 480 lines tall, so the Edit window is taller. Colours and frames are approximate, and the
  other modes' own window tables are not used.
- Terrain editor: Smooth trees, Smooth rivers, Random terrain, Island and Clear unnatural follow their names. Paint, Fill, Undo and Smooth all were traced.
- Missing: the Position and Resize commands by keyboard, printing, and the copy protection.
- Music and sounds were not compared with a real machine.
