# SimCity on the ZX Spectrum Next: can it work?

**Yes, it looks possible.** Memory and drawing both fit. The main risk is the speed of the simulation. The parts ported so far use about three quarters of the one-second budget on average (up to about 0.9 s with slower memory).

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
| Simulation code | unknown until it is all written (all seven parts so far, with tables and data, are about 13 KB) |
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

Seven parts of the simulation are now in Z80 assembly (`src/sim.asm`). `test/simcheck.py` compares the first six with the C remake on the 8 scenarios, at 0, 60 and 300 steps in (disasters off): 144 cases, no differences. Power also has 200 made-up maps (some short of power), with no differences. As a check on the test itself, I broke the assembly on purpose in 7 ways. It caught 6. The seventh (a signed shift) made no difference in those cases, which probably never go negative there.

Slowest case seen (measured):

| Part | No wait states | One extra cycle per memory read | How often at speed 3 |
|---|---|---|---|
| Power | 90 ms (was 498) | 110 ms (was 618) | every step |
| Pollution, land value, terrain | 266 ms | 330 ms | every 3 steps |
| Population density | 137 ms | 170 ms | every 5 steps |
| Crime | 59 ms | 72 ms | every 4 steps |
| Fire cover | 11 ms | 13 ms | every 6 steps |
| Traffic fading | 7 ms | 9 ms | every step |
| MapScan (growth, traffic, roads, fire) | 510 ms | 635 ms | every step |

Slowest made-up map for power: 212 ms (260 ms with the extra cycle).

With MapScan added, the total if everything falls in one step is about 1.08 s (1.34 s with the extra cycle), over the one-second target. Averaged over steps it is about 0.74 s (0.92 s), under it. These add up each part's worst case, so real steps are usually quicker. Spreading the heavy scans over different steps would avoid the 1.08 s peak.

MapScan (`src/mapscan.asm`) is checked by `test/mapcheck.py`: 696 cases, no differences in the map, overlays, counts, sprites or random numbers. 56 are scenarios as they run, 600 are made-up trouble (fires, floods, bridges, all the buildings) and 40 are meltdowns. I broke it on purpose in 15 ways. The tests (a smaller run of 156 cases) caught 12. Of the other three, one can never matter (the traffic list never gets that long). The other two are not well covered: the pollution limit for new homes, and where a ship starts along the bottom edge.

The power scan borrows the Z80's stack register, so interrupts must be off while it runs. It also needs three 8 KB pages of scratch space.

Not yet ported: the step loop, taxes and budget, evaluation, sprite movement, disasters, messages, city loading and the building tools. Their speed is unknown.

## Sound, sprites and controls (from general Next knowledge, not tested)

- Vehicles and the monster can be hardware sprites. The 32x32 ones need four 16x16 sprites each.
- The VOC effects are 8-bit samples at 5.5-11 kHz, which suit the Next's DAC.
- A mouse is the natural control, with keys as a backup.

## Tools

Everything is in Z80 assembly, built with `zxbasm` (already installed), as Brett chose. z88dk is not used. No Next emulator is installed, so the checks use our own model.

## Recommended next steps

1. Run `build/sd/SIMCITY/SIMCITY.NEX` on a real Next, to settle the wait states.
2. Port the step loop, taxes and evaluation, then run a city in the model for years and compare.
3. Add sprites, sound and controls.
