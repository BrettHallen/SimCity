# The combined originals folder

`python3 tools/make_combined.py` builds `Original_IBM/SimCity_Combined` from the version folders in `Original_IBM`.
The result is gitignored. `SOURCES.txt` inside it lists every file with its MD5, where it came from and why that copy was chosen.

| Sub-folder | What it holds |
|---|---|
| `base` | the standard game: v1.07, including its program (the cursors and some tables are in the EXE) |
| `classic` | Classic 2.00: 256-colour art, graphics sets, title screens, VOC sounds and music |
| `v102` | v1.02 files that differ: the green monster and the older sounds |
| `v110` | v1.10's own versions of the graphics sets |

Left out: every program except v1.07's EXE, and Classic's `SOUNDDAT.PSF`, whose copy is damaged.

## Known limits

- 256-colour art exists only at 320x200. The remake draws it at double size.
- Music is the Classic files played by a small FM synth, so it only approximates an AdLib card.
- In the Classic MCGA title screen, colour 44 is black in the palette file. The screen header's fourth byte is also 44, so the game may set that colour itself. Not verified.

## CIM pictures

Run-length rows, worked out from the files: `04 n` skips n rows, `08 n c` is a run of n pixels of colour c,
`0C n ...` is n literal pixels, `10` ends a row and `00` ends the picture.
