# SimCity DOS: differences between v1.02, v1.07, v1.10 and Classic 2.00

## At a glance

| | v1.02 | v1.07 | v1.10 | Classic 2.00 |
|---|---|---|---|---|
| Date (EXE stamp) | Oct 1989 | Apr 1990 | May 1991 | Dec 1993 |
| Version string | V1.02 | V1.07 | E1.10 | 2.00 |
| Our copy | disk 1 image (`SimCity_v1.02`) | disk 1 image (`SimCity_v1.07`) | cracked install (`SimCity_v1.10`) | install plus floppies (`SimCity_Classic_v2.00`) |
| EXE | EXEPACK, MS C 1989 | EXEPACK, MS C 1989 | crack loader around EXEPACK, MS C 1990 | not packed, MS C 1992 |
| Copy protection | manual lookup; failing it means a disaster every tick | removed | **active in the genuine EXE**, same penalty (the crack patches 2 bytes in memory) | none ("the Red Sheet … is gone"); the leftover flag is never set |
| Video | CGA, Tandy, EGA lo/hi, mono | same | same + **256-colour MCGA** | Herc, EGA/VGA mono, EGA, **MCGA 256**, **VGA 640x480 16** (CGA, Tandy and EGA lo-res dropped) |
| Sound | 4-bit bank: Covox, Tandy, speaker | same | same + **one bank per graphics set** | **Sound Blaster VOC** (8-bit) + **XMIDI music**, via Miles drivers |
| Graphics sets | no | no | **yes** (EGA, EGA lo-res, MCGA, mono) | yes (EGA, MCGA, mono) |
| Game text | in the EXE | in the EXE | `DATA/MESSAGE.PTF` | `DATA/MESSAGE.PTF` (byte-identical to v1.10's) |
| Terrain editor | no | no | no | **yes** |
| Monster sprite | green, upright | red sea-lizard | green in EGA/mono (this copy), sea-lizard in MCGA | sea-lizard |
| Bridge surcharge | **no** | yes | yes | yes |
| Simulation | same as v1.07 except the two items below | reference | **same code** (checked function by function) | **same code** (checked function by function) |

**For the remake:** the simulation is effectively one game across all four versions. Use v1.07 as the reference (docs/simulation.md). The later versions differ in presentation: video modes, sound, graphics sets and the editor.

## Method

* **v1.02 vs v1.07:** both EXEs were unpacked and disassembled with the same tool. Every v1.07 function was matched to its v1.02 counterpart by normalised instruction sequence, ignoring addresses, and the two were then diffed. Gameplay data tables were compared by content search.
* **v1.10 and Classic vs v1.07:**
  * **Data:** compared byte for byte (scenarios, art, sound, messages).
  * **EXE data tables:** found by content search, namely the tool table, speed tables, tile tables, start funds, RNG seeds and EGA palette.
  * **EXE strings:** diffed.
  * **Code:** both later EXEs were recompiled, so byte comparison is useless. v1.10 was unpacked by emulating its loader (Unicorn) up to the C startup at 2ffd:0014, twice at different load segments; the words that differ by the load delta are the 3,390 relocations. Both EXEs were then disassembled with `tools/re`, and every function of v1.07's sim segment (007b) and sprite segment (15a7) was matched to its counterpart by instruction sequence. For each pair the immediate constants were extracted and diffed, and every pair whose constants differed was read side by side. All the remaining differences are compiler output: multiplies by 50 or 26 done another way, `(x >> 1) & 0xfe` rewritten as `(x & 0xfd) >> 1`, `+0xe000` written as `−0x2000`, `(t − 625) >> 3 & 7` as `(t + 15) & 0x38 >> 3`, compare chains turned into subtract chains, and so on.

## v1.02 → v1.07

### Differences that matter for gameplay

1. **Copy protection (v1.02 only).**
   - Every sim tick calls a check (1.02: 20d7_0000).
   - After about 540 timer ticks (~30 s) of play, it asks you to "Enter population of city … Page: …" from the manual.
   - **Pass:** the flag is set to 2 and the game shows "Congratulations, you passed.", which is stored XOR 0x53.
   - **Fail:** the game shows "COPYPROTECT FAILED: Beware a city's wrath!" and sets `ForceDisaster = 1`. From then on DoDisasters ignores the "Disable disasters" option and skips the random chance, so **a disaster fires every sim tick**.
   - v1.07 removed the prompt. The flag and its test in DoDisasters remain but are never set. A remake does not need this.
2. **Bridge prices.**
   - In v1.07, building a road, rail or wire over water costs $50, $100 or $25, the Micropolis prices.
   - In v1.02, the same piece costs the normal $10, $20 or $5. The extra `CheckFunds` calls are missing from 1.02's ConnectTile.

### Differences that don't change gameplay

- **UI responsiveness:** v1.07 inserts `SimYield()` calls inside long scans, such as MapScan, smoothing and power. v1.02 only yields between phases.
- **DoResidential:** v1.07 calls `Rand16()` before computing `z - 26380`, while 1.02 calls it during the comparison. The number and order of RNG calls are the same.
- **Monster roar:** v1.02 also checks the sound option before playing the roar.
- **Display code:** tile animation has a dead range check plus a CGA tweak. The budget-window and dialog code moved around, but the logic is the same.
- **Data and memory layout:** DGROUP is laid out differently (for example SimSpeed is at DS:4a80 in 1.02 and DS:4ec0 in 1.07). The map is at DS:60c2 in 1.02 and DS:6402 in 1.07.
- **Strings:** v1.07 says "SimCity must be installed … owner's manual" where 1.02 has a "Bad configuration check" string. v1.02 also had a DEMO mode, GENOAFIX.EXE, and a monster message ending "As a last resort try calling (Kanji)".
- **Art:** v1.07 redrew the monster (a green, upright, Godzilla-like creature became a red, flat sea-lizard). It also added a "T" to water tile 4, touched up 26 CGA tiles and edited a few font glyphs. See graphics-format.md.
- **Sound:** only sound 2 (the monster) changed. See sound-format.md.

### Verified identical

These were confirmed identical in both versions:
- the tool table and costs
- TaxTable
- DisasterWait and ScoreWait
- the speed interval tables
- the sprite movement tables
- the terrain matrices and edge tables
- the FUND cheat, including the QuakeCounter side effect
- every sim-core function: zones, traffic, power, scans, census, tax, evaluation, messages and scenarios

## v1.07 → v1.10

### Program

v1.10 is the version that introduced most of what Classic later shipped. Strings that are new compared with v1.07:

* **Graphics sets:** "SELECT NEW GRAPHICS SET", "Cannot open graphics set file", "READING O/L/D STYPE GRAPHICS" / "READING NEW STYLE GRAPHICS HEADER", "PLEASE INSERT SimCity GRAPHICS SET DISK".
* **256 colours:** "Couldn't load 256 color graphics data". `SIMCITY.CFG` gains screen mode `2` (256-colour VGA/MCGA).
* **External text:** a loader for `MESSAGE.PTF` ("Message file error: %d strings found…"). The menus, tile names, map titles and all messages left the EXE.
* "Illegal graphics mode for this version of SimCity".
* **Gone:** the demo script (`script.dmo`) and the "insert disk 1/2" prompts.
* **Kept:** Covox, Tandy and PC-speaker sound; all the old video modes; and the copy-protection check ("Congratulations, you passed." is still there, and the crack patches it in memory).

### Gameplay

The tool table, speed tables, tile tables, start funds, RNG seeds and EGA palette are identical to v1.07. `MESSAGE.PTF` repeats the v1.07 text word for word, apart from "Radio Active" becoming "Radioactive" and a new "Load Graphics" menu item. The scenarios are identical. **No gameplay change in the simulation code.** The sim segment (1852 in v1.10) and the sprite code match v1.07 function for function: zones, traffic, power, scans, census, tax, evaluation, messages, disasters, scenarios, GetAssValue weights, traffic decay (−24 / −34), CrimeScan, SetSmoke and the rest.

**Copy protection is live in the genuine v1.10.** The check (1641_0006) is called from the main loop, asks for a city's population from the manual (`%ld`, commas and spaces ignored) with 3 tries, and sets a far flag to 2 on success or 1 on failure. DoDisasters tests the flag exactly as v1.02 did: when it is 1, the "disasters off" option is ignored and a disaster fires every tick, with "COPYPROTECT FAILED: Beware a city's wrath!". The crack's loader hooks INT 21h, waits for the program's DOS-version call, searches memory for a 21-byte masked pattern and replaces the `or ax,ax` after the string compare at 1641_034f with `xor ax,ax`, so every answer passes. A remake ignores all of this.

**Train sprite:** same as Classic's 8-direction option, see below.

### Our v1.10 copy

The copy is a 1996 cracked install. Its `read.me` is signed "Knight Rider". Notes on its files:

| Path | Compared with |
|---|---|
| `SIMCITY.EXE` (126,542 bytes, wrapped in a crack loader) | new |
| `CEGA/CEGADAT.PGF`, `MONO/MONODAT.PGF`, `CEGA/CEGANTRO.PPF`, `DATA/SOUNDDAT.PSF`, `SOUNDDAT.V4` | **= v1.02** (green monster, no "T" on tile 4, v1.02's sound 2) |
| `SOUNDDAT.PSF` (top level, dated 2012) | = v1.07, probably added when the copy was re-packed |
| `sega/segantro.ppf`, `segascen.ppf`; `CEGA/CEGASCEN.PPF` | = v1.07 |
| `sega/segadat.pgf` | v1.02 + 6 bytes |
| `mcga/mcgadat.pgf`, `mcga/medimcga.pgf` | **= Classic** |
| `mcga/mcgantro.ppf`, `mcgascen.ppf` | an earlier 256-colour title (no cow) and scenario screen, raw with no header |
| `DATA/MESSAGE.PTF`, most `xxxx_MSG.PTF`, all `xxxxMONO.PGF` | = Classic |
| `xxxxCEGA.PGF`, most `xxxxMCGA.PGF` | slightly different from Classic (a few blocks and the palette) |
| `sega/xxxxsega.pgf` | graphics sets for EGA 320x200 (their banners say "for Tandy"), not in Classic |
| `DATA/xxxx_SND.PSF` | one 4-bit sound bank per set, not in Classic |
| `SCENARIO/*.PSN` | = every other version |

There are no Tandy or CGA data files, although the EXE still supports both modes.

Whether Maxis shipped v1.10 with v1.02's art and sound, or the packager mixed them in, can't be told from this folder. The files carry May 1991 date stamps like the rest of the release.

### Per-set sound banks (v1.10 only)

Each graphics set has its own `xxxx_SND.PSF` in the normal `SOUNDDAT` format. Sound 1 (explosion) and sound 6 (double click) are shared with the base bank. The rest are re-recorded to suit the era. Sound lengths in bytes (0 to 7):

| Bank | Lengths |
|---|---|
| base (v1.02 bank) | 5632, 4352, 5376, 6720, 2560, 192, 384, 768 |
| ASIA | 5257, 4352, 3750, 5172, 1770, 463, 384, 768 |
| MEDI | 5835, 4352, 2048, 5172, 1770, 463, 384, 768 |
| WEST | 5763, 4352, 3720, 5172, 1770, 463, 384, 768 |
| FUSA | 2666, 4352, 2933, 6488, 2560, 405, 384, 768 |
| FEUR | 2666, 4352, 3992, 6180, 2560, 405, 384, 768 |
| MOON | 2666, 4352, 2856, 6720, 3592, 768, 384, 768 |

Classic's set files still name these files, but Classic doesn't ship them and uses VOC files instead.

## v1.10 → Classic 2.00

### Program

New (from the EXE strings and `README.TXT`):

* **No copy protection.** The README says "The Red Sheet from previous versions of SimCity is gone." The DoDisasters test of the copy-protection flag is still compiled in, but nothing in the EXE sets the flag.
* **Terrain editor**, with Clear Map, Clear Unnatural Objects, Create Random Terrain, Smooth Trees/Rivers/Everything, Create Island, Name & Level and Game Year. Its tools are Dirt, Trees, Water, Channel, Fill, Undo and Smooth. It has its own title screen (`CEGATE.PPF`) and toolbars (`*TBAR.PGF`).
* **Sound Blaster and music** through Miles Design `.ADV` drivers: 8 VOC effects plus `SCTUNE.XMI` ("Instrument Sounds by the FatMan"), and a "Music Off" menu item.
* **VGA 640x480 16-colour mode** (`CVGANTRO.PPF`).
* Configuration moved to `CLASSIC.CFG`, edited by `SETTINGS.EXE`.
* **Dropped:** CGA, Tandy and EGA 320x200 video; Covox and Tandy sound.

### Data

* `CEGADAT.PGF`, `MONODAT.PGF` and all 8 scenarios are byte-identical to v1.07.
* `MCGADAT.PGF` is identical to v1.10's.
* The title and scenario screens were redrawn and moved to a new format with a 12-byte header.
* `MESSAGE.PTF` is byte-identical to v1.10's.

### Gameplay

| Checked against v1.07 | Result |
|---|---|
| All 8 scenario files | identical bytes |
| All game messages and scenario texts | identical (apart from "Radioactive", which changed in v1.10) |
| Tool table: cost, alternate cost, base tile, water tile, size and flags for all 16 tools | identical |
| Speed interval tables | identical |
| Tile tables | identical |
| Start funds by level (20,000 / 10,000 / 5,000) | identical |
| RNG seed words | identical |
| EGA palette | identical |

**No gameplay change in the simulation code.** The function-by-function check (see Method) matched every sim and sprite function of v1.07. The only behavioural differences found are:

* **SimLoop** waits at the top of each tick while the terrain editor is open (DS:32f2).
* **DoDisasters** returns at once while the game is paused. The sim doesn't reach it while paused anyway.
* **Train frames:** when the graphics set's train has 8 frames, turns use the table `{1,2,1,9}, {2,3,4,3}, {6,4,6,7}, {9,8,7,8}` (old direction × new direction) to show diagonals. With the old 5-frame art nothing changes. (v1.10 has the same code.)
* **Copy protection:** the flag and its test in DoDisasters are still there, but nothing sets the flag.
* **Tool table:** byte +1 of tools 1–4 (bulldozer, road, wire, rail) is 1 instead of 0. It is padding in v1.07; its use in Classic wasn't traced, and costs, tiles and sizes are identical.
* **Sound Blaster:** the eight VOC files map to the same eight event slots as the old 4-bit bank. The call sites are listed in sprites-disasters.md §10. The siren rule is the same (message type 6 or 7, except message 32).

### Our Classic copy

`DATA/SOUNDDAT.PSF` is damaged. It matches v1.07's file for the first 12,288 bytes (exactly 24 sectors) and differs after that, and unpacked it claims a 39,288-byte sound. It only matters for PC-speaker sound, and v1.07's bank can stand in for it.

## Format details

* v1.02 and v1.07 files: disk-analysis.md, graphics-format.md and sound-format.md.
* v1.10 and Classic files (new screen format, MCGA, graphics sets, VOC, PTF): simcity-classic.md.
