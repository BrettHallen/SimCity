# SimCity on the ZX Spectrum Next: can it work?

**Yes, it looks possible.** Memory and drawing both fit. The main risk is the speed of the simulation, because it has not been compiled for the Next yet.

Each number below is labelled:
- **Measured**: from the prototype, run in our own small model of the Next (`test/nextmodel.c`). No real Next or standard Next emulator has been used.
- **Counted**: from the game's files or the remake's code.
- **Estimate**: not tested.

## What the prototype does

It shows all 8 scenario maps using the original 256-colour tiles, and scrolls over the whole map. The check compares the final screen with the same map drawn straight from the converted files. All 15 checks matched pixel for pixel. The Python drawing uses the same converted files, so it would not catch a mistake in the converter. I also looked at one screen (San Francisco), which looks right.

Not in the prototype: simulation, animation, vehicles, menus, sound, mouse.

## Graphics

| Question | Answer |
|---|---|
| Tile size | The 256-colour tiles are **8x8**. The 16x16 tiles exist only in 16 colours, for 640x350. |
| Screen | Layer 2 at 320x256, so 40x32 tiles show at once (minus any menus later). |
| Colours | The tiles use 58 of the 256 palette entries (counted). |
| Reduced to the Next's 512 colours | The tiles' 58 entries become about 37 (counted with a simple rounding, not the converter's). A few shades merge. |
| Hardware tilemap | Not used. 8-bit tiles need Layer 2. |

### Scrolling

Layer 2 can wrap around. Each map tile always goes in the same wrapped place. Moving by one tile means drawing only one new row or column, then changing the scroll setting.

| Job (measured) | No wait states | One extra cycle per memory read |
|---|---|---|
| Draw the full screen (1,280 tiles) | 82 ms | 99 ms |
| Scroll right one column | 2.1 ms | 2.5 ms |
| Scroll down one row | 2.6 ms | 3.2 ms |

A frame is 20 ms at 50 Hz. The second column is a cautious guess: I could not find the exact wait states at 28 MHz, so a real Next should settle this. The gap between the bottom of one picture and the top of the next is about 3.6 ms, so a scroll should finish before it shows.

Animated tiles will need extra drawing each frame. That cost is not measured.

## Memory

| Use | Size |
|---|---|
| Layer 2 screen | 80 KB |
| Tiles | 60 KB |
| Map | 24 KB |
| Other simulation data | about 36 KB (counted) |
| Simulation code | 60-100 KB (estimate: 40 KB on a Mac, and Z80 code is usually bigger) |
| Sprites, sounds, screens, text | not added up yet |

The Next has 1 MB, or 2 MB when expanded. The prototype uses 8 KB pages up to number 63, so it fits an unexpanded Next.

The Z80 sees only 64 KB at a time, so the rest is swapped in as 8 KB pages:

| Slot | Address | Prototype |
|---|---|---|
| 0 | 0000h | the current page of tiles |
| 1 | 2000h | free |
| 2-4 | 4000h | the map, always visible and in one piece |
| 5-6 | A000h | the program |
| 7 | E000h | a window onto Layer 2 |

The simulation would keep the map in slots 2-4 and swap its code and data through the others. Keeping code that uses each data table together is the main design job.

## Simulation speed

The remake's fastest normal setting (speed 3) does one simulation step per second. That is the target. The remake also has a faster setting (about 10 steps a second), which is unlikely to be reached.

| Hand-written Z80 sample (measured) | No wait states | One extra cycle per read |
|---|---|---|
| Walk the 12,000 map cells and skip the empty ones | 44 ms | 56 ms |
| One smoothing pass over a 60x50 grid (interior only) | 28 ms | 34 ms |

The simulation uses five of those smoothing passes when all its scans run: three for population density and two for pollution. At speed 3 those scans run only every 3 to 6 steps.

The scenarios have 5,000-6,500 cells needing work (Dullsville has 416), and 240-430 zones (Dullsville has 31). Zone work, traffic searches and power are not measured.

My estimate: about 0.3-0.5 s per full step in hand-written code, and 1-2 s in compiled C. So C might miss the target unless the slow loops are in assembly. The step also has to be cut into small slices so scrolling stays smooth.

### Porting the C code

- `int` is 32 bits on the Mac but 16 bits on the Z80 in z88dk. Several sums would overflow, for example `NuclearPop * 2000` above 16 plants, `PolicePop * 100` above 327 stations, and `PolicePercent * 65536` always. They need `int32_t` casts.
- The code uses floating point for growth, taxes and scores. That is slow on a Z80 but rare: valves are worked out every second step.
- `city.c` uses one 64-bit sum, easily rewritten.

## Sound, sprites and controls (from general Next knowledge, not tested)

- Vehicles and the monster can be hardware sprites. The 32x32 ones need four 16x16 sprites each.
- The VOC effects are 8-bit samples at 5.5-11 kHz, which suit the Next's DAC.
- A mouse is the natural control, with keys as a backup.

## Tools

`zxbasm` (already installed) assembles the prototype. It does not compile C. z88dk is not installed, and neither is a Next emulator.

## Recommended next steps

1. Run `build/SIMCITY.NEX` on a real Next.
2. Install z88dk and compile the simulation core with it. That settles the biggest unknown, its speed.
3. Move the slow loops to assembly, as in step 2's measurements.
4. Add sprites, sound and controls.
