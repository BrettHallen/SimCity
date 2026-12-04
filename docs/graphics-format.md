# SimCity (DOS) graphics format: tiles, sprites, UI and palettes

This covers the `*DAT.PGF` graphics files and the colour palettes, for v1.02 and v1.07. Every layout below was checked by decoding it and looking at the result: rendered city maps, title screens and sprite sheets all come out correctly in all five video modes.

To export everything from your own copy:

```
python3 tools/simcity_assets.py Original_IBM/SimCity_v1.07/SIMCITY_DISK1.IMA Original_IBM/SimCity_v1.07/Extracted_Assets
```

The source can be a disk image or a folder of game files. The script needs Python 3 and Pillow (`pip3 install pillow`). The output is copyrighted game art, so keep it under `Original_IBM/` (git-ignored).

## 1. File structure

After LZSS decompression (see `disk-analysis.md`), every `xxxDAT.PGF` has the same three parts:

```
+--------------------------------------+
| 960 map tiles (fixed size per mode)  |  tile N = map tile number N (low 10 bits of a map word)
+--------------------------------------+
| font(s)  (Tandy and mono sets only)  |
+--------------------------------------+
| 24 chunks:                           |
|   u8   type   4 = colour image       |
|               1 = one-bit image/mask |
|   u16  size   (little endian)        |
|   size bytes of payload              |
+--------------------------------------+   the chain ends exactly at end of file
```

* **Chunk 0** holds the mini tiles for the map window: 960 entries with no header.
* **Chunks 1 to 23** each hold one or more frames. Each frame is `u16 width, u16 height` followed by the pixel rows. A chunk ends when its `size` bytes are used up.

A sprite is a colour chunk followed by a one-bit **AND mask** chunk with the same frame count. A mask bit of 1 means transparent (keep the background) and 0 means draw the sprite pixel. To draw: `screen = (screen AND mask) OR sprite`.

## 2. Pixel encodings

| Mode | Map tile | Tile bytes | Colour images (type 4) | Masks / type 1 |
|---|---|---|---|---|
| `CEGA` EGA 640x350 | 16x16 | 128 | EGA planar: for each row, **plane 3, plane 2, plane 1, plane 0**, each `ceil(w/8)` bytes, MSB = leftmost pixel | 1 bpp rows |
| `SEGA` EGA 320x200 | 8x8 | 32 | same planar layout | 1 bpp rows |
| `TDY` Tandy 320x200 | 8x8 | 32 | packed 4 bpp, high nibble = left pixel | **also packed 4 bpp** (nibble 0xF = transparent) |
| `MONO` Herc / EGA mono / VGA mono | 16x16 | 32 | n/a (everything is type 1) | 1 bpp rows |
| `CGA` 640x200 b/w | 16x7 | 14 | n/a | 1 bpp rows |

Pixel index = `p3<<3 | p2<<2 | p1<<1 | p0`. Plane 3 is stored first. Getting this backwards still gives the right shapes but wrong colours (for example yellow roads instead of grey). The full-screen `*NTRO.PPF` and `*SCEN.PPF` images use the same row layouts at full screen size.

**Fonts** (stored right after the tiles):
* `TDY`: 128-glyph 8x8 font, 4 bpp packed (32 bytes per glyph), ASCII 0 to 127.
* `MONO`: a 128-glyph 8x8 font (8 bytes per glyph) followed by a 128-glyph 8x14 font (14 bytes per glyph), both 1 bpp.

The EGA and CGA modes have no font in the file and presumably use the BIOS font.

**Mini tiles** (chunk 0, the map window):
* `CEGA`: 3x3 pixels per tile, 12 bytes (3 rows x planes 3..0, top 3 bits).
* `MONO`: 3x3 pixels, 3 bytes, 1 bpp.
* `CGA`: 2x2 pixels in the high nibble of 1 byte.
* `SEGA`: one solid colour per tile (4 plane bytes of `0x00` or `0xFF`).
* `TDY`: one solid colour per tile (1 byte, the colour nibble repeated).

## 3. Palettes

| Mode | Palette |
|---|---|
| `CEGA` | Custom. `SIMCITY.EXE` sets all 16 EGA palette registers with `INT 10h AX=1002h` (code: `les dx,[ptr]; mov ax,1002h; int 10h`). Register values (6-bit `rgbRGB`) are `00 01 10 30 04 05 14 07 38 09 02 0B 24 2D 36 3F`, overscan `00`. In v1.07 the table is at DGROUP:08F0 (file offset 0x37F20 in the unpacked EXE). v1.02 has the same values. |
| `SEGA` | Default EGA 16-colour palette (the EXE doesn't reprogram it in this mode). |
| `TDY` | Default Tandy/CGA 16 colours (identical to the EGA default). |
| `MONO`, `CGA` | Black and white. |

The CEGA registers decode (`0x55` per low-intensity bit, `0xAA` per high) to these RGB values:

| idx | reg | RGB | | idx | reg | RGB |
|---|---|---|---|---|---|---|
| 0 | 00 | 000000 | | 8 | 38 | 555555 |
| 1 | 01 | 0000AA | | 9 | 09 | 0000FF |
| 2 | 10 | 005500 | | 10 | 02 | 00AA00 |
| 3 | 30 | 555500 | | 11 | 0B | 00AAFF |
| 4 | 04 | AA0000 | | 12 | 24 | FF0000 |
| 5 | 05 | AA00AA | | 13 | 2D | FF00FF |
| 6 | 14 | AA5500 | | 14 | 36 | FFFF00 |
| 7 | 07 | AAAAAA | | 15 | 3F | FFFFFF |

`simcity_assets.py` reads this table out of whichever `SIMCITY.EXE` it is given (unpacking EXEPACK and following the far pointer), so nothing is hard-coded for your copy. It writes all palettes to `palettes.json`.

The data segment also holds a Tandy nibble-doubling table and the Hercules 6845 CRTC register sets (graphics `35 2D 2E 07 5B 02 57 57 02 03 00 00`, text `61 50 52 0F 19 06 19 19 02 0D 0B 0C`), each next to its driver's `xxxdat.pgf` file name.

There is no 256-colour DAC table in either EXE, which is consistent with the MCGA/VGA 256-colour assets living on a missing disk 2.

## 4. The 23 chunks

The chunk order is the same in every mode. Names are my identifications from the decoded images.

| # | Name | CEGA (w x h x frames) | SEGA / TDY | MONO | CGA | What it is |
|---|---|---|---|---|---|---|
| 1 | `icon_small` | 16x14 | 8x8 | 16x14 | 16x8 | small single icon |
| 2 | `toolbox` | 56x182 | 56x123 | 56x183 | 55x118 | edit-window tool palette (bulldozer, road, power line, rail, park, R/C/I zones, police, fire, stadium, power plant, seaport, airport) |
| 3 | `rci_demand` | 46x39 | 48x32 | 49x40 | 49x25 | R/C/I demand indicator |
| 4 | `graph_buttons` | 51x102 | 56x76 | 49x99 | 56x76 | graph window buttons, including 10YR / 120YR |
| 5 | `map_buttons` | 27x226 | 56x100 | 24x224 | 240x20 | map window overlay buttons (all, power, transport, population, traffic, pollution, crime, land value, police/fire) |
| 6 | `legend_max_min` | 20x70 | 20x70 | 20x70 | 20x70 | map legend Max/Min |
| 7 | `legend_pos_neg` | 20x70 | 20x70 | 19x68 | 19x68 | map legend Pos/Neg |
| 8 | `kanji_ultra_garrison` | 107x20, 1 bpp | same | same | same | Japanese text ウルトラ警備隊 ("Ultra Garrison", from *Ultraseven*), a joke for the monster disaster |
| 9 | `glyphs_16x16` | 16x16 x12, 1 bpp | same | same | same | cursors / window furniture |
| 10, 11 | `train` + mask | 32x32 x4 | 16x16 x4 | 32x32 x4 | 32x16 x4 | train car |
| 12, 13 | `helicopter` + mask | 32x32 x8 | 24x24 x8 | 32x32 x8 | 32x16 x8 | 8 directions |
| 14, 15 | `airplane` + mask | 48x48 x8 | 24x24 x11 | 48x48 x8 | 48x24 x8 | 8 directions (11 frames in the low-res modes) |
| 16, 17 | `ship` + mask | 48x48 x8 | 32x32 x8 | 48x48 x8 | 48x24 x8 | 8 directions |
| 18, 19 | `monster` + mask | 48x48 x18 | 32x32 x18 | 48x48 x18 | 48x25 x18 | monster walk cycle |
| 20, 21 | `tornado` + mask | 48x48 x3 | 32x32 x3 | 48x48 x3 | 72x24 x3 | tornado |
| 22, 23 | `explosion` + mask | 48x48 x6 | 24x24 x5 | 48x48 x4 | 48x24 x6 | explosion |

Frame counts are from v1.07. The sprite set matches the Mac/Micropolis set: train, helicopter, airplane, ship, monster, tornado, explosion.

## 5. What `simcity_assets.py` writes

For each mode there is a folder (`cega/`, `sega/`, `tdy/`, `mono/`, `cga/`) containing:

* `tiles.png`: 960 tiles, 32 per row. Tile `N` is at column `N % 32`, row `N // 32`, so it drops straight into an SDL texture atlas.
* `minitiles.png`: 960 map-window mini tiles, same arrangement.
* `font8.png` and `font14.png`: fonts, for the modes that have them.
* `<name>.png`: one horizontal strip per chunk, frames left to right. Sprites come with the mask already applied as alpha.
* `<name>_raw.png` and `<name>_mask.png`: the unmasked frames and the masks, if you want to do the AND/OR blit yourself.
* `screen_intro.png` and `screen_scenario.png`: the title and scenario screens.
* `assets.json`: offsets, sizes and frame counts for every item.

`palettes.json` at the top level holds all the palettes.

## 6. v1.02 vs v1.07 art

I compared the decoded output of both versions pixel by pixel:

| Item | Change |
|---|---|
| `monster` (all modes) | **Redrawn.** v1.02 is a green, upright, Godzilla-like creature. v1.07 is a red, flat sea-lizard. Mono goes from 16 to 18 frames, and CGA goes from 20 frames of 56x24 to 18 frames of 48x25. |
| tile 4 (water) | v1.07 adds a small "T" mark (all modes). |
| CGA tiles | 26 tiles touched up (3, 4, 36, 208 to 210, 224 to 226, 932 to 952). |
| Tandy 8x8 font, mono 8x8 and 8x14 fonts | small glyph edits |
| everything else | identical, including the EGA palette, toolbox, buttons, legends, other sprites and all title/scenario screens |

The v1.02 EXE's monster message ends "As a last resort try calling (Kanji)", which is where the Ultra Garrison kanji image was drawn. v1.07 drops that line, but the kanji image is still in its data files.
