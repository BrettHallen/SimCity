# SimCity

An analysis of the original IBM PC (DOS) releases of SimCity, and a personal cross-platform remake in C and SDL3.

The remake reuses the original graphics, sounds, messages and scenarios. It reads them at start-up from **your own copy** of the game. Only the rules are recoded. **No game data is in this repository**: `Original_IBM/`, disk images and every decoded or extracted file are git-ignored, and the tools only read what you point them at.

## Folder layout

| Path | What it holds |
|---|---|
| `Original_IBM/` | your own copies of the game (git-ignored): `SimCity_v1.02`, `SimCity_v1.07`, `SimCity_v1.10`, `SimCity_Classic_v2.00`, plus the generated `SimCity_Combined`. Each version folder gets its own `Extracted_Files/` and `Extracted_Assets/` when you run the tools. |
| `docs/` | everything the analysis found: file formats, version differences, and the gameplay spec the remake follows |
| `tools/` | Python scripts that unpack, decode and export the original files |
| `tools/re/` | disassembly tools for `SIMCITY.EXE` |
| `Remake_SDL3/` | the remake: C11 sources, CMake build, tests and `simcity.ini` |
| `Remake_Spectrum_Next/` | a ZX Spectrum Next prototype that shows and scrolls the scenario maps; see its [README](Remake_Spectrum_Next/README.md) and [FEASIBILITY.md](Remake_Spectrum_Next/FEASIBILITY.md) |

## The versions

| | v1.02 | v1.07 | v1.10 | Classic 2.00 |
|---|---|---|---|---|
| Date | Oct 1989 | Apr 1990 | May 1991 | Dec 1993 |
| Our copy | disk 1 image | disk 1 image | cracked install | install plus floppies |
| Video | CGA, Tandy, EGA 320x200 and 640x350, mono | same | same + 256-colour MCGA | Hercules, EGA/VGA mono, EGA, MCGA 256, VGA 640x480 |
| Sound | 4-bit samples: Covox, Tandy, PC speaker | same | same + a sound bank per graphics set | Sound Blaster VOC + XMIDI music |
| Graphics sets | – | – | yes | yes |
| Other | manual-lookup copy protection | protection removed, bridge surcharge added, monster redrawn | game text moved to `MESSAGE.PTF` | terrain editor, no copy protection |

**The simulation is effectively the same in all four.** v1.02 differs in two ways: it has no bridge surcharge, and failing its copy-protection check starts a disaster every tick. v1.10 and Classic have the same data tables, messages and scenarios as v1.07. Their changes are in video, sound, graphics sets and the editor. The remake follows v1.07.

## Documentation

**Original files and formats**
- [docs/disk-analysis.md](docs/disk-analysis.md): what is on the v1.02 and v1.07 disks, the compression (Okumura LZSS, MS EXEPACK) and the command line. Also short notes on v1.10 and Classic.
- [docs/graphics-format.md](docs/graphics-format.md): the `*DAT.PGF` tiles, sprites, UI images, fonts and palettes for the CGA, Tandy, EGA and mono modes.
- [docs/sound-format.md](docs/sound-format.md): the 4-bit `SOUNDDAT` sound bank, how each sound device plays it, and what the eight sounds are.
- [docs/simcity-classic.md](docs/simcity-classic.md): formats used by v1.10 and Classic: 256-colour MCGA art, the new screen format, graphics sets, VOC sounds and message files.
- [docs/combined-folder.md](docs/combined-folder.md): the combined originals folder the remake loads from.

**Versions**
- [docs/version-diff.md](docs/version-diff.md): v1.02 → v1.07 → v1.10 → Classic 2.00, with a code-level diff of v1.02 and v1.07.

**Gameplay (what the remake implements)**
- [docs/simulation.md](docs/simulation.md): the simulation loop, zones, traffic, power, scans, census, taxes, evaluation and scenarios.
- [docs/sprites-disasters.md](docs/sprites-disasters.md): trains, helicopters, planes, ships, the monster, tornadoes, explosions and every disaster.
- [docs/tools-budget-terrain.md](docs/tools-budget-terrain.md): building tools and costs, the budget, terrain generation, animation and the FUND cheat.

## Tools

You need Python 3 and Pillow (`pip3 install pillow`). The tools only read your files, so point their output somewhere under the git-ignored `Original_IBM/`.

| Script | Use |
|---|---|
| `tools/fat12_extract.py` | `python3 tools/fat12_extract.py DISK.IMA outdir/` extracts every file from a 720K disk image |
| `tools/lzss.py` | LZSS decompression, used by the other scripts |
| `tools/unexepack.py` | unpacks an EXEPACK-compressed `SIMCITY.EXE` |
| `tools/simcity_assets.py` | `python3 tools/simcity_assets.py SOURCE OUTDIR` exports the v1.02/v1.07 tiles, sprites, UI images, fonts, screens, palettes and sounds (WAV) from a disk image or folder |
| `tools/simcity_classic.py` | `python3 tools/simcity_classic.py FOLDER OUTDIR` exports an installed v1.10 or Classic 2.00: everything above plus 256-colour art, graphics sets, VOC sounds, per-set sound banks and the game text |
| `tools/make_combined.py` | `python3 tools/make_combined.py Original_IBM Original_IBM/SimCity_Combined` builds the combined originals folder |
| `tools/render.py` | quick viewer: renders one decompressed screen file to a PNG (approximate colours) |
| `tools/re/` | disassembly tools (need `pip3 install capstone`), including the v1.10 unpacker; see [tools/re/README.md](tools/re/README.md) |

Examples:

```
python3 tools/simcity_assets.py Original_IBM/SimCity_v1.07/SIMCITY_DISK1.IMA Original_IBM/SimCity_v1.07/Extracted_Assets
python3 tools/simcity_classic.py Original_IBM/SimCity_Classic_v2.00 Original_IBM/SimCity_Classic_v2.00/Extracted_Assets
python3 tools/make_combined.py Original_IBM Original_IBM/SimCity_Combined
```

## The remake (`Remake_SDL3/`)

### The combined originals folder

Each version has something the others don't. v1.07 has the standard art and program tables. Classic has 256-colour art, Sound Blaster sounds and music. v1.02 has the green monster. v1.10 has the EGA 320x200 graphics sets and each set's own sounds.

`tools/make_combined.py` copies the best version of every file into `Original_IBM/SimCity_Combined`, in the folders `base/`, `classic/`, `v102/` and `v110/`. It writes `SOURCES.txt` to record where each file came from. With that folder the remake can offer every option. A single disk image or version folder works too, with fewer options. See [docs/combined-folder.md](docs/combined-folder.md).

### Build and run

You need CMake 3.20 or newer, a C11 compiler and SDL3 (`brew install sdl3` on a Mac).

```
cd Remake_SDL3
cmake -S . -B build
cmake --build build
./build/simcity
```

The game is found in this order:
1. a path on the command line;
2. the `SIMCITY_PATH` environment variable;
3. `game` in `simcity.ini`;
4. the folder you chose last time.

If none of these gives a game folder, the program asks you for one. `--choose-data` asks again and saves your choice to `simcity.ini`.

Other options: `--graphics MODE`, `--set SET`, `--sound SOUND` and `--ini FILE`. `./build/simcity --help` lists everything, including options for automatic screenshots. To run the simulation tests, use `./build/test_sim [game path] [years] [folder for decoded images]`.

### Options (`simcity.ini`)

The program uses the first `simcity.ini` it finds in these places:
1. the current folder;
2. the program's folder;
3. the folder above the program;
4. your settings folder (on a Mac, `~/Library/Application Support/simcity-sdl3/simcity/`).

If none exists, it creates one in the settings folder. It prints the path it uses. The menus change the same options, and System > Save options writes them back. The repository's own copy points `game` at `../Original_IBM/SimCity_Combined`.

| Section / key | Choices |
|---|---|
| `[files] game` | folder or disk image with your copy (relative to the INI file) |
| `[graphics] graphics` | `ega`, `vga`, `mcga`, `ega-low`, `tandy`, `cga`, `mono` (low-resolution art is drawn at double size) |
| `[graphics] graphics_set` | `none`, `asia`, `medieval`, `west`, `future-usa`, `future-europe`, `moon` (not in CGA) |
| `[graphics] set_source` | `classic` or `v110` |
| `[graphics] monster` | `red` (v1.07) or `green` (v1.02); standard graphics only, not MCGA |
| `[graphics] screens` | `original` or `classic` title and scenario screens |
| `[graphics] layout` | `original` (the DOS game's movable Edit, Maps and Graphs windows) or `panel` (one big city view with a side panel) |
| `[graphics] animation` | `frequent` (4.5 steps a second) or `slow` (1), like the original's Frequent animation |
| `[graphics] animate_all` | `on` / `off`: keep animating the city while another window is in front |
| `[sound] sound` | `v107`, `v102`, `soundblaster` (Classic VOC files), `speaker` |
| `[sound] sound_effects`, `music` | `on` / `off` (the music is Classic's, played through an approximate FM synth) |
| `[game] disasters` | `on` / `off` |

If your copy has no files for an option, the program falls back to another choice or refuses it with a message.

The remake has the original's Edit, Maps, Graphs, Budget and Evaluation windows and a terrain editor (Ctrl-T). Controls, the source layout and known gaps are in [Remake_SDL3/README.md](Remake_SDL3/README.md).

**Note:** `--choose-data` and System > Save options rewrite whichever `simcity.ini` is in use. If that is the repository's copy, your local game path ends up in a tracked file. Check `git diff Remake_SDL3/simcity.ini` before committing.

## Keeping game data out of git

`.gitignore` covers:
- `Original_IBM/` and disk images (`*.IMA`);
- all game data extensions (`*.PGF`, `*.PPF`, `*.PSN`, `*.PSF`, `*.V4`, `*.CTY`, `*.PTF`, `*.VOC`, `*.XMI`, `*.CIM`);
- programs and archives (`*.EXE`, `*.ZIP`);
- generated output that can hold game art, sound or code (`*.png`, `*.wav`, `*.bin`, `*.rel`, `*.NEX`, `lst*/`);
- `build/` and Python caches. Unpacked EXE images used by `tools/re` belong in a git-ignored scratch folder too. Before committing, check that `git status` shows no game files.
