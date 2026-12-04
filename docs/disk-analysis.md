# SimCity (IBM PC / DOS) disk analysis: v1.02 and v1.07

First-pass analysis of the original 3.5" install disks in `Original_IBM/`, as groundwork for a C/SDL3 remake that loads assets from the user's own copy. Nothing in `Original_IBM/` was modified. All extraction was done on private scratch copies, and no game data is stored in this repo (see `.gitignore`).

The helper scripts used are in [`tools/`](../tools) and are re-runnable against your own images.

## 1. The disk images

| | v1.02 | v1.07 |
|---|---|---|
| Path | `Original_IBM/SimCity_v1.02/SIMCITY_DISK2.IMA` | `Original_IBM/SimCity_v1.07/SIMCITY_DISK1.IMA` |
| SHA-1 | `c19037384dc0956cf7ecfdc393d87018a8a32913` | `d2b26ed8f7456930d8a05ed4354b3746f9a68215` |
| Format | 737,280 byte raw sector dump, 720 KB DS/DD, FAT12, media 0xF9, 2 sectors/cluster, 112 root entries | same |
| Formatted by | OEM ID `MSDOS3.3` | OEM ID `IBM 4.01` |
| Usage | 650 of 718 clusters | 642 of 718 clusters |
| Layout | flat root directory, no subdirectories, no volume label | same |

Both images are only **Disk 1**. The v1.07 EXE asks for "SimCity disk 2" for printing (it reads `monodat.pgf` from it) and its installer knows about MCGA/VGA files with a `256C` prefix that are not on disk 1, so a disk 2 probably exists (see section 6).

Extract with `python3 tools/fat12_extract.py DISK1.IMA outdir/` (no mtools needed).

## 2. File inventory and purpose

Sizes are on-disk (packed) sizes. "Unpacked" is after LZSS decompression (section 3).

### Programs and text

| File | v1.02 | v1.07 | Purpose |
|---|---|---|---|
| `SIMCITY.EXE` | 191,235 | 191,845 | The game. Microsoft C runtime (©1989), compressed with Microsoft **EXEPACK** (unpacks to 250,240 / 251,472 bytes). |
| `INSTALL.EXE` | 29,975 | 29,755 | Installer: copies the files for one chosen video mode and writes `SIMCITY.CFG` (display, sound, joystick). Also EXEPACKed. |
| `GENOAFIX.EXE` | 526 | (removed) | Tiny fix for Genoa 256K EGA/VGA cards that report only 128K. Code is `xor ax,ax; mov es,ax; or byte es:[0487h],60h; int 21h/4Ch`: it sets bits in the BIOS EGA info byte at 0040:0087. |
| `README` | 861 | 784 | Plain-text release notes (CP437, CRLF, ends with Ctrl-Z). |

### Graphics: one set per video mode

The file name prefix selects the video mode. `xxxDAT.PGF` holds the map tiles, sprites and UI graphics; `xxxNTRO.PPF` is the title screen (the "SIM CITY" road sign); `xxxSCEN.PPF` is the "Select Scenario" screen.

| Prefix | Mode (installer wording) | `/d` switch | DAT.PGF unpacked | NTRO / SCEN unpacked | Screen pixel layout |
|---|---|---|---|---|---|
| `CEGA` | EGA 640x350, 16 colour, 256K EGA, 640K RAM | `E` | 219,552 | 112,000 / 112,000 | 640x350, 4 bitplanes **interleaved per scanline**, stored plane 3 first (80 bytes plane 3, then planes 2, 1, 0, next line) |
| `SEGA` | EGA 320x200, 16 colour, 128K EGA, 512K RAM | `e` | 74,524 | 32,000 / 32,000 | 320x200, 4 bitplanes interleaved per scanline, plane 3 first (40 bytes each) |
| `TDY` | Tandy 320x200, 16 colour | `T` | 94,116 | 32,000 / 32,000 | 320x200, packed 4 bits per pixel, high nibble first (Tandy/PCjr style) |
| `CGA` | CGA 640x200 black and white | `C` | 34,123 (1.02) / 32,787 (1.07) | 14,000 / 16,000 | 1 bit per pixel, linear rows. Intro is 640x175, scenario screen 640x200 |
| `MONO` | Hercules 720x348 b/w, EGA 640x350 b/w (`M`), and in v1.07 VGA 640x480 b/w (`m`) | `H`, `M`, `m` | 66,544 (1.02) / 67,712 (1.07) | 26,880 / 27,840 | 1 bit per pixel, linear rows. Intro 640x336, scenario screen 640x348 |

All five sets of title and scenario screens were decoded and rendered correctly with the layouts above, which confirms the decompression and the pixel formats.

**Tiles, sprites, UI and palettes are now fully decoded.** See [graphics-format.md](graphics-format.md) for the layout of the `*DAT.PGF` files and the palettes, and run `tools/simcity_assets.py` to export everything as PNG.

### Sound

| File | Version | Packed | Unpacked | Notes |
|---|---|---|---|---|
| `SOUNDDAT.V4` | v1.02 | 26,002 | n/a, stored raw | u16 LE length (26,000), then sample data |
| `SOUNDDAT.PSF` | v1.07 | 17,819 | 24,376 | LZSS-compressed. Same layout: u16 LE length (24,374), then `00 16`, then sample data |

The sample data is low-resolution PCM centred on `0x88` (looks like two 4-bit samples per byte, fitting the targets: PC speaker, the "Tandy digital" sound chip and the COVOX Sound Master). The bank holds 8 sounds, and only sound 2 (the monster) differs between the two versions. The full layout, sample rate and what each sound is are in [sound-format.md](sound-format.md).

### Scenarios

| File | Scenario (from the scenario screen) |
|---|---|
| `DULLSVIL.PSN` | Dullsville, USA, 1900: Boredom |
| `SANFRAN.PSN` | San Francisco, USA, 1906: Earthquake |
| `HAMBURG.PSN` | Hamburg, Germany, 1944: Bombing |
| `BERN.PSN` | Bern, Switzerland, 1972: Traffic |
| `TOKYO.PSN` | Tokyo, Japan, 1957: Monster attack |
| `DETROIT.PSN` | Detroit, USA, 1972: Crime |
| `BOSTON.PSN` | Boston, USA, 2010: Nuclear meltdown |
| `RIO.PSN` | Rio de Janeiro, Brazil, 2047: Flooding |

Each `.PSN` is LZSS-compressed and unpacks to exactly 27,264 bytes, which is:

* a **128-byte MacBinary header** (filename such as `Boston`, file type `CITY`, creator `MCRP`, data fork length 27,120, no resource fork). These are Macintosh SimCity city files wrapped as-is.
* a 27,120-byte **city file**, identical in layout to a Mac/Amiga `.CTY` save and **big-endian**:
  * 6 history arrays x 240 x u16 (residential, commercial, industrial, crime, pollution, money) = 2,880 bytes
  * misc history / game state, 120 x u16 = 240 bytes
  * the map, 120 x 100 x u16 = 24,000 bytes, **column-major** (x outer, y inner). Low 10 bits = tile number, top 6 bits = flags (power, conductive, burnable, bulldozable, animated, zone centre in the published Micropolis source).
* padding up to a 128-byte boundary.

Rendering Boston's map from this layout shows the Charles River and harbour, so the layout is confirmed. The scenario rules (start funds, which disaster, when it fires, win conditions) are not in these files. They are in the EXE, keyed on scenario number. The `.PSN` files are byte-identical between v1.02 and v1.07.

Player save files use `.cty` (the EXE's load dialog filters on `*.cty`). They should be the same 27,120-byte body without the MacBinary wrapper, which is worth confirming against a real DOS save.

## 3. Compression

Every `.PGF`, `.PPF`, `.PSN` and `.PSF` uses **classic LZSS** (Okumura 1989 style), with no header:

* 4,096-byte ring buffer, **pre-filled with 0x00**, write position starting at 4,078 (`N - F`)
* one flag byte per 8 items, read LSB first: bit 1 = literal byte, bit 0 = back-reference
* back-reference = 2 bytes `lo, hi`: position = `lo | (hi & 0xF0) << 4`, length = `(hi & 0x0F) + 3` (3 to 18 bytes)
* the output length is not stored, so decode until the input runs out

Reference decoder: `tools/lzss.py`, about 20 lines and easy to port to C. Only the Okumura default differs: the buffer is filled with zeros, not spaces.

The two EXEs use **Microsoft EXEPACK** (signature `RB` at CS:0010, message "Packed file is corrupt"). `tools/unexepack.py` restores the image for reading strings and disassembly (it skips relocation fix-ups, so the output is for analysis, not for running).

## 4. Command line and configuration (v1.07)

```
USAGE: SIMCITY [/d{EeCTHMm2}] [/A] [/S{NITM}] [/JNGS]
```

* `/d` display: `E` EGA 640x350 colour, `e` EGA 320x200, `C` CGA, `T` Tandy, `H` Hercules, `M` EGA mono, `m` MCGA/VGA 640x480 mono, `2` MCGA/VGA 320x200 256 colour. Internal prefix table order: `cega cga tdy mono sega mono mcga mono`.
* `/S` sound: `N` none, `I` IBM speaker, `T` Tandy digital, `M` COVOX Sound Master.
* `/J` joystick: `N` none, `G` game port, `S` Sound Master. `/A` is not yet identified.
* `SIMCITY.CFG` is written by `INSTALL.EXE`. v1.07 refuses to run without it ("SimCity must be installed").

## 5. What changed from v1.02 to v1.07

**Identical in both:** all 8 scenarios, all 10 title and scenario screens (`*NTRO.PPF`, `*SCEN.PPF`).

**New in v1.07:**
* MCGA/VGA support: `/d2` (320x200, 256 colour) and `/dm` (640x480 mono), plus "Illegal graphics mode for this version of SimCity" for builds without them. The installer adds a VGA/MCGA section, but only offers 640x480 mono, and its file table references `256C` assets that are not on disk 1.
* Sound file compressed (`SOUNDDAT.V4` raw becomes `SOUNDDAT.PSF` LZSS), about 1.6 KB shorter.
* Edit window gains **Position (Ctrl-P)** and **Resize (Edit) (Ctrl-R)** menu items, and there is a "No window active." message.
* New feedback messages "Cannot build that here." and "Cannot bulldoze here."
* "(Congratulations, you passed." text and a few debug format strings (`gr#=%d`, `scaleValue=%x`, `newY=%x`) left in.
* Must be installed first ("SimCity must be installed. Please see your owner's manual.") instead of v1.02's "Bad configuration checksum".
* Copyright line changes from "Maxis Software" to "Maxis". The README drops the Genoa notice and adds the VGA note plus Ctrl-X to skip the intro.
* Installer: "If your destination is a floppy, make sure it's formatted", progress messages.

**Removed in v1.07:**
* `GENOAFIX.EXE` and its README section.
* "Running in DEMO mode" (v1.02 had a demo-mode path).
* v1.02's "%s not detected. Continue anyway [y/N]?" hardware check prompt.
* "Covox Sound Libraries, Copyright 1989 Covox Inc." credit in the installer.
* The monster disaster text changed. v1.02 says "As a last resort try calling (Kanji)", a placeholder joke that v1.07 replaced with "You will have to wait until it leaves and then rebuild from the rubble."

**Graphics data changes** (decoded and compared pixel by pixel, details in [graphics-format.md](graphics-format.md#6-v102-vs-v107-art)):
* **The monster was redrawn.** v1.02 has a green, upright, Godzilla-like creature. v1.07 replaces it in every mode with a red, flat sea-lizard (and the mono set grows from 16 to 18 frames). Together with the removal of the "(Kanji)" joke line from the monster message, this looks like the well-known change made to avoid resembling Godzilla.
* Map tile 4 (water) gains a small "T" mark in v1.07, in all modes. CGA also has 25 more tiles touched up.
* The 8x8 and 8x14 fonts in the Tandy and mono sets got small glyph edits.
* Everything else (tiles, toolbox, buttons, legends, other sprites, title and scenario screens, the EGA palette) is identical.

**Gameplay code:** compared function by function, see [version-diff.md](version-diff.md). The only gameplay changes are the removed copy protection and the new bridge surcharge.

## 6. Open questions and status

1. **Disk 2** for v1.02 and v1.07 is still missing. It probably held the 256-colour MCGA graphics and the print data. The same 256-colour art is in v1.10 and Classic 2.00 (sections 8 and 9).
2. Done: the graphics layout and palettes ([graphics-format.md](graphics-format.md)), the sound bank ([sound-format.md](sound-format.md)), and the simulation recovered from the disassembled EXE ([simulation.md](simulation.md), [sprites-disasters.md](sprites-disasters.md), [tools-budget-terrain.md](tools-budget-terrain.md)). Micropolis was used only as a naming map; the numbers come from the DOS EXE.

## 7. Remake implications

* The remake can read assets straight from the user's own `DISK1.IMA` (FAT12 reader + LZSS, both small) or from an installed SimCity directory, so no game files need to be distributed.
* EGA 640x350 16-colour (`CEGA`) is the best asset set on this disk. Tiles are 16x16 and drop straight into an SDL texture atlas after planar-to-RGBA conversion.
* Scenario and save files share one big-endian 27,120-byte layout that matches the Mac version, so one loader handles both.

## 8. SimCity Classic (v2.00)

The installed SimCity Classic in `Original_IBM/SimCity_Classic_v2.00/` is compared with the other versions in [version-diff.md](version-diff.md), and its formats are in [simcity-classic.md](simcity-classic.md). It adds 256-colour MCGA art, a VGA 640x480 title screen, Sound Blaster VOC effects, XMIDI music, six graphics sets and a terrain editor. Its simulation data matches v1.07.

## 9. SimCity v1.10

`Original_IBM/SimCity_v1.10/` is a cracked install of v1.10 (May 1991), compared in [version-diff.md](version-diff.md) (formats in [simcity-classic.md](simcity-classic.md)). It is the first version with graphics sets, per-set sound banks, `MESSAGE.PTF` and 256-colour MCGA support. Its simulation data matches v1.07, but this copy's base art and sound bank are v1.02's.
