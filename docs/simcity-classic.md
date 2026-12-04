# SimCity Classic 2.00 and v1.10: installed-version file formats

## Summary

This file covers the **file formats** of the installed versions: SimCity Classic 2.00 (`Original_IBM/SimCity_Classic_v2.00`) and v1.10 (`Original_IBM/SimCity_v1.10`). For how the versions differ, including gameplay, see [version-diff.md](version-diff.md).

* SimCity Classic 2.00 (December 1993) is installed together with the six add-on graphics sets. The original installer disks are in `floppy/`.
* Both versions contain **256-colour MCGA art**. Classic also has a VGA 640x480 title screen, Sound Blaster VOC effects and XMIDI music.
* v1.10 uses the same new formats (graphics sets, `MESSAGE.PTF`, `MCGADAT.PGF`). Its own differences are listed under "v1.10 notes" below.

## Files

| Path | What it is |
|---|---|
| `SIMCITY.EXE` | the game, v2.00, 282,913 bytes, MS C 1992, not packed |
| `CLASSIC.CFG` | config, written by `SETTINGS.EXE`: video mode character, music driver, digital driver, port/IRQ/DMA lines, and the current graphics set (e.g. `MOONCEGA`) |
| `SETTINGS.EXE`, `INFO.EXE`, `VRF_ADV.EXE` | Borland C++ utilities: configuration editor, system info, sound-driver checker |
| `SIMCITY.CFG` | left over from the older version, not read by 2.00 (it reads `classic.cfg`) |
| `CHOICE.EXE`, `pick.bat`, `SimCity Classic (1994).ba1` | added by whoever packaged the DOSBox install (CHOICE.EXE is a Win32 program, not part of the game) |
| `MAXIS.CIM`, `POSTCARD.CIM` | full-screen pictures (header `u16 w, u16 h`: 640x480 and 340x215) in a run-length format described in [combined-folder.md](combined-folder.md#cim-pictures). Probably the Maxis logo and the "megalopolis postcard". |
| `GM1.BNK`, `GM2.BNK` | General MIDI instrument banks |
| `CEGA/` | EGA and VGA 16-colour art: `CEGADAT.PGF` (**byte-identical to v1.07**), `CEGANTRO.PPF`, `CEGASCEN.PPF`, `CVGANTRO.PPF` (640x480 VGA title), `CEGATE.PPF` (terrain-editor title), `CEGATBAR.PGF` (terrain-editor toolbar), plus the six sets' `xxxxCEGA.PGF` |
| `MCGA/` | 256-colour 320x200 art: `MCGADAT.PGF`, `MCGANTRO.PPF`, `MCGASCEN.PPF`, `MCGATBAR.PGF`, plus `xxxxMCGA.PGF` sets |
| `MONO/` | Hercules / EGA mono / VGA mono art: `MONODAT.PGF` (**byte-identical to v1.07**), new-format `MONONTRO`/`MONOSCEN`, `MONOTBAR.PGF`, plus `xxxxMONO.PGF` sets |
| `SCENARIO/` | the 8 `.PSN` scenarios, **byte-identical to v1.07** |
| `DATA/MESSAGE.PTF` | all game text, moved out of the EXE (LZSS) |
| `DATA/xxxx_MSG.PTF` | each graphics set's replacement text |
| `DATA/*.VOC` | 8 Sound Blaster effects |
| `DATA/SCTUNE.XMI`, `SIMTIMBR.AD`, `SIMTIMBR.OPL` | music and FM instrument timbres |
| `DATA/*.ADV` | Miles drivers: AdLib, AdLib Gold, Sound Blaster / Pro / 16 FM and digital, Pro Audio Spectrum, Aria, Roland MT-32/MPU, Tandy, PC speaker |
| `DATA/SOUNDDAT.PSF` | the old 4-bit bank. **This copy is damaged**; see below |
| `floppy/` | the original installer disks (`simcityc_dos_35a/b.IMA`, graphics sets `2sccg_35a/b.IMA`) and loose copies of their files. The `._` files are compressed installer archives (`u32 packed size, name\0, u32 size`, then data in a format I haven't identified). |

**Video modes** (`README.TXT`): Hercules, EGA mono 640x350, VGA mono 640x480, EGA 640x350 16 colours, MCGA/VGA 320x200 256 colours, and VGA 640x480 16 colours. VGA 16-colour uses the same art as EGA, except for its own title screen. Version 1.07's CGA, EGA 320x200 and Tandy modes are gone, along with the Covox and Tandy sound paths.

## Graphics formats

All files are still Okumura LZSS (`tools/lzss.py`), except the `.CIM` pictures.

### MCGADAT.PGF (256 colours, old chunk layout)

```
768 bytes   VGA DAC palette, 256 x RGB, 6-bit values (multiply by 4)
61,440      960 map tiles, 8x8, one byte per pixel
8,192       font: 128 glyphs, 8x8, one byte per pixel (ASCII 0..127)
chunks      u8 type, u16 size, payload  (same chain as the 16-colour files)
```

There are 17 chunks rather than 24, because sprites have **no mask chunks**: colour index 0 is transparent. Type 8 marks an 8-bit image. Type 1 chunks (the kanji and the 16x16 glyphs) are also stored at one byte per pixel here. Chunk 0 is the mini tiles, one colour index per tile. The chunk order is the same as before with the masks removed: icon, toolbox 56x119, R/C/I 48x32, graph buttons 56x76, map buttons 56x97, two legends, kanji, glyphs, then train 16x16x4, helicopter 32x32x8, airplane 29x29x8, ship 32x32x8, monster 32x32x18, tornado 32x40x3 and explosion 24x24x5.

### New full-screen images (`*NTRO.PPF`, `*SCEN.PPF`, `*TBAR.PGF`)

These now start with a 12-byte header:

```
u16 0, u8 bpp (1, 4 or 8), u8 ?, u32 size (incl. header), u16 width, u16 height
```

The pixels then follow in the usual row layout: 4 bpp is EGA planar with plane 3 first, 8 bpp is one byte per pixel, and 1 bpp is a bitmap. The TBAR toolbars have a few spare bytes after `size`. `CEGATE.PPF` has no header: it is a raw 640x350 planar screen.

The 256-colour screens use the `MCGADAT.PGF` palette. The VGA 640x480 title (`CVGANTRO.PPF`) renders correctly with the default 16-colour palette. The EGA screens use the custom EGA palette, which is read from the EXE exactly as in v1.07 (same values).

### Graphics sets (`xxxxCEGA.PGF`, `xxxxMCGA.PGF`, `xxxxMONO.PGF`)

| Prefix | Set | Year |
|---|---|---|
| ASIA | Ancient Asia | 1234 |
| MEDI | Medieval Times | 1491 |
| WEST | Wild West | 1849 |
| FUSA | Future USA | 2055 |
| FEUR | Future Europe | 2155 |
| MOON | Moon Colony | 2195 |

Each set file starts with a CP437 text banner (so `TYPE` shows its name) and a 0x1A byte. After that come the set name\0, a mode character (`E` EGA, `2` MCGA, `V` mono), then the message, sound and mono file names, each ending in \0. LZSS data follows:

```
u16 blocks (24 EGA/mono, 17 MCGA), u8 bpp, u16 year
palette   3 * 2^bpp bytes of 8-bit RGB (mono sets carry 2 entries)
blocks x  u16 w, u16 h, u16 count, u16 type, u32 size, data
          type 0 = colour tiles (no per-frame header), 256 = 1-bit tiles,
          1 = colour image(s), 257 = 1-bit image(s) / AND masks
          (in MCGA sets everything is 8 bpp whatever the type)
          image frames keep their own u16 w, h header
trailer   mini tiles as an old-style chunk (type, u16 size, data), then the font(s)
```

The blocks are in the same order as the base game's chunks: tiles, then chunks 1 to 23. Each set has **its own palette**. The EGA sets ship the standard 16-colour palette rather than the base game's custom one. The MCGA sets reference `sounddat.psf`, while the EGA/mono sets name a per-set `xxxx_snd.psf` that isn't included (and isn't on the set disks either).

## Sound

| Slot (EXE order) | File | Rate | Length | Probably |
|---|---|---|---|---|
| 0 | COPTER.VOC | 5,525 Hz | 2.40 s | helicopter |
| 1 | EXPLODE.VOC | 5,525 Hz | 2.31 s | explosion |
| 2 | MANGO.VOC | 10,989 Hz | 1.48 s | monster |
| 3 | POLICE.VOC | 11,111 Hz | 1.28 s | police siren |
| 4 | TOOTIT.VOC | 10,989 Hz | 1.29 s | ship horn |
| 5 | BULLLOOP.VOC | 11,111 Hz | 0.16 s | bulldozer (loop) |
| 6 | PLOP.VOC | 10,989 Hz | 0.13 s | click / placing |
| 7 | HONK.VOC | 11,111 Hz | 0.50 s | traffic horn |

All eight are plain 8-bit unsigned mono PCM in a single VOC data block. They are better quality than the 4-bit `SOUNDDAT` bank: 8-bit instead of 4-bit, and mostly twice the sample rate. The names suggest a slightly different set from `SOUNDDAT`: a helicopter and a bulldozer loop are new, and I see no separate double-click or error-buzz file. The EXE plays them by slot number through one PlaySound routine, and the call sites confirm that each slot is used for the same event as the old 4-bit bank: 0 helicopter traffic report, 1 explosion, 2 monster, 3 siren, 4 ship horn, 5 bulldozer/tool, 6 terrain-editor plop, 7 tool-failure honk. Details are in sprites-disasters.md §10.

**`DATA/SOUNDDAT.PSF` is damaged in this copy.** It is the same size as v1.07's file, and its first 12,288 bytes (exactly 24 disk sectors) are identical. Every byte after that is different. Unpacked, it says sound 4 is 39,288 bytes long, which is impossible. This looks like disk or copy corruption rather than a new version. It only matters for PC-speaker sound. Use the v1.07 `SOUNDDAT` instead, which is identical up to the point where the damage starts. The copy inside `floppy/DATA._` may be intact, but I can't unpack that archive format yet.

## v1.10 notes

* `mcga/mcgantro.ppf` and `mcgascen.ppf` have **no header**. They are raw 8 bpp images, 320x199 and 320x200, drawn with the `mcgadat.pgf` palette.
* `sega/xxxxsega.pgf` are graphics sets for EGA 320x200. They use mode character `e`, 4 bpp planar 8x8 tiles, and the set layout above.
* `DATA/xxxx_SND.PSF` are per-set 4-bit sound banks in the `SOUNDDAT` format (see sound-format.md).
* The EXE is wrapped in a crack loader: a resident INT 21h hook that patches the copy protection on the first DOS-version call. Inside it is a normal EXEPACK program. The exporter can't find the EGA palette through the wrapper, so it uses the table shared by v1.02, v1.07 and 2.00.

## For the remake

* For 256-colour art, load `MCGA/MCGADAT.PGF`: 8x8 tiles, the VGA palette, and sprites keyed on index 0. For higher resolution, use the 16x16 EGA tiles. There are no 16x16 256-colour tiles.
* Use the Classic VOC files for sound when present, and fall back to the 4-bit `SOUNDDAT` bank.
* The graphics sets are just alternative tiles and sprites with the same numbering, so supporting them is cheap.
* `SCTUNE.XMI` is standard XMIDI. Converting it to MIDI (e.g. with a tool that handles the IFF `FORM XDIR` wrapper) would let SDL_mixer or a soft-synth play it.

## Exporting

```
python3 tools/simcity_classic.py Original_IBM/SimCity_Classic_v2.00 Original_IBM/SimCity_Classic_v2.00/Extracted_Assets
python3 tools/simcity_classic.py Original_IBM/SimCity_v1.10 Original_IBM/SimCity_v1.10/Extracted_Assets
```

The exporter writes `cega/`, `mono/`, `sega/` (the same layout as `simcity_assets.py`), `mcga/`, `screens/`, `sets/<set>/<mode>/`, `sounds/voc/*.wav`, `sounds/<bank>/` for each 4-bit bank (a damaged bank is skipped with a warning) and `messages/*.txt`, with JSON metadata alongside. All of it is game data, so it stays under the git-ignored `Original_IBM/`.
