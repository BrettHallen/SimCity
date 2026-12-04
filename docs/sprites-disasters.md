# SimCity DOS: sprites and disasters spec (v1.07)

See [simulation.md](simulation.md) for conventions. Sprite code lives in segment 0x15a7. Disaster code lives in the sim segment 0x007b.

## 1. Sprite model

- There are 7 fixed slots, i = 1..7:

| slot | sprite |
|---|---|
| 1 | train |
| 2 | helicopter |
| 3 | plane |
| 4 | ship |
| 5 | monster |
| 6 | tornado |
| 7 | explosion |

- Per-slot state:
  - `frame[i]` at F:0000+2i. A value of 0 means the slot is inactive.
  - `X[i]` at F:65b0+2i and `Y[i]` at F:65c4+2i.
  - Positions are in **screen pixels**: `tile * TileW` and `tile * TileH`, where TileW/TileH depend on the video mode (16 for EGA).
- **Remake note:** keep positions in "16-pixel tile" units and scale the deltas below by TileW/16. The original halves ship speed when TileW < 16 and scales train deltas from TileW/TileH.
- **MoveSprites** (15a7_0006) runs only when `SimSpeed != 0` and the game is not in a modal state.
  - It increments the sprite cycle counter `SpriteCycle` (F:0e06).
  - Then it calls the mover of every active slot, in order: train, copter, plane, ship, monster, tornado, explosion.
- `GlobalSpriteDist` (F:553e) is set by GetDir to `|dx|+|dy|`.
- **How often sprites move.** MoveSprites is not driven by the sim tick. The UI main loop calls it, together with the tile-animation step, on a BIOS-tick timer:
  - every **4** BIOS ticks (≈ 4.55 steps per second) when Options → "Frequent animation" (DS:2c58) is on;
  - every **18** BIOS ticks (≈ 1.01 steps per second) when it is off.
  - On each step: AnimFrame++ and the animated tiles are redrawn (only if animation is on, DS:2c69, and either "Animate all" DS:2c59 is on or the Edit window is in front), then MoveSprites.
  - At startup a 10,000-iteration benchmark sets both options on fast machines (under 3 BIOS ticks) and only "Frequent animation" for under 10 ticks.
  - So with the defaults on a fast PC a train moves W/4 = 4 pixels 4.55 times a second, about 1.1 tiles per second, independent of the game speed. Sprites stop while paused because MoveSprites checks SimSpeed.
  - Other UI timers on the same clock: every 54 ticks two UI refresh routines run (one of them is the message line, 1eed_09de); every 180 ticks the graphs window redraws; the earthquake screen shake lasts 90 ticks (≈ 5 s).


### 1.1 Helpers

```c
int GetDir(x, y, tx, ty) {              // 15a7_0e84
  dx = tx - x; dy = ty - y;
  z = dx < 0 ? (dy < 0 ? 11 : 8) : (dy < 0 ? 2 : 5);
  adx = abs(dx); ady = abs(dy);
  GlobalSpriteDist = adx + ady;
  if (adx*2 < ady) z++;
  else if (ady*2 < ady) z--;           // BUG (same as Micropolis): never true
  if (z < 0 || z > 12) z = 0;
  return DirTab[z];                    // DS:22d4 {0,3,2,1,3,4,5,7,6,5,7,8,1}
}
int TurnTo(cur, want);                 // one step of the 8-way direction toward want (Micropolis TurnTo)
int TileAtPixel(px, py);               // (Map[px/TileW][py/TileH] & LOMASK), or -1 if off the 120x100 map
int CheckCollision(a, b);              // both active && GetDis(a,b) < 30
void DestroyUnderSprite(i);            // Destroy(X[i], Y[i] (+ image height/2 for the tornado))
void CrashSprite(i);                   // explosion sprite at slot i, message 24 plane / 25 ship / 26 train / 27 copter, sound 1
```

**Destroy(px, py)** (007b_0002) works on the tile under the pixel:
- Tiles < 21 (water and edges) are ignored.
- Non-burnable road tiles 64..100 become RIVER (these are bridges).
- A zone centre goes through FireZone, plus an explosion if the tile is > 265.
- Bridge tiles become RIVER.
- Anything else becomes `0x1b5c` (explosion tile 860 | BULL | ANIM).

## 2. Train (slot 1, 15a7_06c8)

On first run the train builds its delta tables from the tile size, where W = TileW and H = TileH:

```
Cx = {0, W, 0, -W}     Cy = {-H, 0, H, 0}            // probe one tile ahead
Dx = {0, W/4, 0, -W/4, 0}  Dy = {-H/4, 0, H/4, 0, 0}  // step per tick, dir 4 = stopped
TrainPic = {1, 2, 1, 2, 5}
```

Each tick:
1. If the frame is 3 or 4 (a turning frame), set `frame = TrainPic[dir]`.
2. Move by `Dx[dir], Dy[dir]`. In the CGA mode with TileH == 7, Y gets an extra step on 3 of every 4 ticks.
3. Every 4th tick (`(SpriteCycle & 3) == 0`), choose a direction:
   - Start at `SRand(3)` and try 4 directions.
   - Skip the reverse direction unless the train is stopped.
   - The first direction whose tile one step ahead is rail (`IsRailTile`: 224..239, 221, 222) wins.
     - Frame becomes `TrainPic[new]` when going straight or starting from a stop.
     - On a turn it becomes 3 or 4: 3 when `old + new == 3`, else 4.
     - On the road crossing tiles 0xe0/0xe1, frame becomes 5 (hidden under the road).
   - If no direction works: a stopped train is removed; a moving train stops (dir = 4).

**Spawning:** DoRail spawns a train when none exists and `TotalPop > 20`.

**v1.10 and Classic 2.00:** when the loaded graphics set's train sprite has 8 directions (its section header says 8 frames, which sets DS:d1ce in Classic), the frame comes from a 4×4 table `TrainPic8[old][new]` = `{1,2,1,9}, {2,3,4,3}, {6,4,6,7}, {9,8,7,8}` instead, so turns show the matching diagonal frame. With the classic 5-frame art the rule above is unchanged.

## 3. Ship (slot 4, 15a7_00a6)

- Plays the foghorn sound every 1200 ticks.
- Every 8 steps it picks a new direction:
  - Start with `z = SRand(7)`.
  - Try `d = (z & 7) + 1` for 8 consecutive values, skipping the reverse direction.
  - A direction is valid when the tile one ship-step ahead is channel, BRWH, BRWV, or passes TryOther.
  - Then `TurnTo` one step.
- Each step it moves `BPx[dir], BPy[dir]`. The step is halved when TileW < 16.
  - `BPx = {0,0,2,2,2,0,-2,-2,-2}`
  - `BPy = {0,-2,-2,0,2,2,2,0,-2}`
  - BDx/BDy at DS:21aa/21bc are the probe tables.
- If the tile under the ship is not in `BtClrTab = {2, 4, 208, 209, 224, 225, 79, 95}`:
  - With disasters on, the ship crashes (message 25).
  - With disasters off, it is removed.
- **Spawning:** a powered seaport with no ship tries each map edge with `Rand(3) == 0`.

## 4. Helicopter (slot 2, 15a7_0bb0)

**Generate** (007b_01d0):
- Position `(x*W, y*H + 30)`, frame 5.
- Destination `(SRand(1000), SRand(800))` in pixels.
- Lifetime counter = 1500.
- Home = `(x*W, y*H)`.
- Spawned from the airport with `!Rand(5)` failing then `!Rand(12)`.

Each tick:

```c
if (reportCooldown) reportCooldown--;          // F:100c
if (life) life--;                               // F:8440
if (life == 0) dest = home;
if (GlobalSpriteDist < 30 && life == 0) { remove; return; }
if (reportCooldown == 0) {
   bx = X/W/2; if (bx < 0 || bx > 59) bx = 0;           // out of range snaps to 0, not to the edge
   by = Y/H/2; if (by < 0 || by > 49) by = 0;
   if (TrfDensity[bx][by] > 160) { SendMesAt(41 /*Heavy Traffic*/, bx*2, by*2); sound(0); reportCooldown = 400; }
}
if ((SpriteCycle & 3) == 0) dir = TurnTo(dir, GetDir(X, Y, dest));
X += HDx[dir]; Y += HDy[dir];   // HDx {0,0,3,5,3,0,-3,-5,-3}  HDy {0,-5,-3,0,3,5,3,0,-3}
```

The traffic test above means the copter reports whenever the traffic under it is heavy. Its destination is the random point it was given at spawn, not the traffic maximum.

## 5. Plane (slot 3, 15a7_0d5a)

Every 5th tick:
- Frames > 8 are take-off frames. The frame decrements, and when it drops below 9 it becomes 3.
- Otherwise the plane does `TurnTo(GetDir(dest))`.

Every tick:
- If `GlobalSpriteDist < 50`, pick a new destination `(SRand(2200), SRand(2000))` in pixels.
- If disasters are on and the plane collides with the copter, call `CrashSprite(3)` and remove the plane.
- Move by `CDx[f], CDy[f]`:
  - `CDx = {0,0,6,8,6,0,-6,-8,-6, 8,8,8}`
  - `CDy = {0,-8,-6,0,6,8,6,0,-6, 0,0,0}`
- A plane that leaves the map is removed.

## 6. Monster (slot 5, 15a7_03ca)

This is Micropolis' DoMonsterSprite with these DOS details:
- Frame is 1..16. Direction is `d = (f-1)/3` and sub-frame is `(f-1)%3`. The sub-frame ping-pongs through a flag. `d == 4` is the "special" turning state.
- Destination starts at PolMax.
  - When `GlobalSpriteDist < 60`: if the monster has already returned home, remove it. Otherwise set returned = 1 and dest = home (its spawn point).
- **Normal state:**
  - `nd = (GetDir(dest) - 1) / 2`.
  - If `nd != d` and `SRand(10) == 0`: `d2 = SRand(1) ? ND1[d] : ND2[d]`, with ND1 = {0,1,2,3} and ND2 = {1,2,3,0}. Then d = 4.
  - The roar plays (sound 2) when the roar cooldown is 0, which then resets to 100.
- **Special state:**
  - `z = (f - 13) & 3`.
  - If `SRand(3) == 0`: `z = SRand(1) ? nn1[z] : nn2[z]`, with nn1 = {2,5,8,11} and nn2 = {11,2,5,8}. Then `d = (z-1)/3` and `sub = (z-1)%3`.
- `frame = min(16, d*3 + sub + 1)`.
- Movement: `MDx = {2,2,-2,-2,0}`, `MDy = {-2,2,2,-2,0}`.
- The lifetime count starts at 1000 and decrements.
- **Removal:** the monster is removed when it is off the map, or when `tile == RIVER && count == 0`.
- Collisions crash the plane, copter, ship and train. The monster then calls DestroyUnderSprite.
- **Spawning (MakeMonster)**
  - Up to 300 tries at `(Rand(100)+10, Rand(90)+5)` looking for RIVER (2 or 0x1002). The last try is accepted anyway.
  - Count = 1000, dest = PolMax.
  - Initial direction by quadrant: x > 60 → (y > 50 ? 10 : 7); otherwise (y > 50 ? 1 : 4).
  - Message −21.

## 7. Tornado (slot 6, 15a7_0910)

- **Spawning:** at `(25 + SRand(64), 7 + SRand(70))` in tiles, count 200, message 22.
- **Each tick**
  - The frame cycles 1→2→3→1. The count decrements.
  - Collisions crash the plane, copter, ship and train.
  - Movement:
    - `r = SRand(5)`, then X += `{2,3,2,0,-2,-3}[r]` and Y += `{-2,0,2,3,2,0}[r]`.
  - Off the map → removed.
  - When `count == 0 && SRand(500) == 0` → removed.
  - DestroyUnderSprite at the vertical centre of the image.

## 8. Explosion (slot 7, 15a7_0a74)

- Frame 1: sound 1 and `SendMesAt(32 "Explosion detected !", X/W, Y/H)`.
- The frame increments each tick.
- When the frame passes 4, the slot is removed and `FireAtPixel` runs at the centre and its 4 diagonal neighbours (±W, ±H).

## 9. Disasters (DoDisasters 007b_0a60, every tick)

```c
if (QuakeCounter >= 5) { MakeEarthquake(); QuakeCounter = 0; }     // FUND cheat, see tools doc
if (DisasterEvent) ScenarioDisaster();                               // table in simulation.md §13
if (!DisastersOn && ForceDisaster != 1) return;
if (DisasterMenuBits) {                                              // F:0ff6, user picked from the menu
   if (bits & 0x02) SetFire();       // 40 tries at (Rand(119),Rand(99)): not a zone, BURNBIT, tile 22..825 -> (FIRE+Rand(7))|ANIM, msg 20
   if (bits & 0x04) MakeFlood();
   if (bits & 0x08) MakeAirCrash();
   if (bits & 0x10) MakeTornado();
   if (bits & 0x20) MakeEarthquake();
   if (bits & 0x40) MakeMonster();
   return;
}
if (Rand({480, 240, 60}[GameLevel]) && ForceDisaster != 1) return;
switch (Rand(63) >> 3) {
  case 0: case 1: RandomFire(); break;     // 20 tries at (Rand(119),Rand(99)): not a zone, tile 250..825 (NO burnable check) -> (FIRE+Rand(7))|ANIM, msg 20
  case 2: case 3: MakeFlood();  break;
  case 4: case 7: if (PolluteAverage > 80) MakeMonster(); break;
  case 5: MakeTornado(); break;
  case 6: MakeEarthquake(); break;
}
```

- **Earthquake**
  - Sets the screen-shake flag (F:84bc) and sends message 23 at the city centre.
  - Makes `Rand(700) + 300` hits on random tiles.
  - Vulnerable tiles are 240..826 and not a zone centre. Each hit is `(z & 3) ? RUBBLE+Rand(3)|BULL : FIRE+Rand(3)|ANIM`.
- **MakeFlood**
  - 300 tries for a river-edge tile (5..20).
  - The first neighbour that is empty or burnable-and-bulldozable becomes 0x830 (flood | ANIM).
  - FloodCnt = 30, message 42.
- **MakeAirCrash:** if a plane exists, CrashSprite(3). Otherwise an explosion at `(12 + SRand(95), 12 + SRand(75))`. Message 24.
- **Meltdown**
  - Explosion sprite and a 4×4 block of fire.
  - 200 RADTILEs at `(x - 20 + Rand(40), y - 15 + Rand(30))`, bounded to 0..118 / 0..98.
  - Message −43.
- **Scenario fire bombs (Hamburg):**
  - 4 bombs per tick at `(Rand(100)+10, Rand(90)+5)`.
  - Each bomb then random-walks by `(Rand(15)-7, Rand(10)-5)`.
  - Skipped during init.

Fire tiles are 56..63. `FIRE + Rand(7)` gives 56..63, and MapScan treats the whole range as fire.

**Bulldozing a church** (tile 418) sets `MenuDisaster = 0x10`, the same bit as picking Tornado from the Disasters menu. On the next tick DoDisasters makes a tornado, but only if disasters are enabled (or ForceDisaster is set); otherwise the bit is cleared and nothing happens. See tools-budget-terrain.md §2.

**Classic 2.00** additionally returns from DoDisasters at once while the game is paused (SimSpeed 0). The sim loop doesn't reach DoDisasters while paused anyway, so this changes nothing.

## 10. Sounds triggered by sprites and events

The slot numbers are the same in every version. v1.02–v1.10 play them from the 4-bit `SOUNDDAT` bank (or the graphics set's `xxxx_SND.PSF` in v1.10); Classic 2.00 plays the Sound Blaster file of the same slot through PlaySound (23a5_01d4, `n < 8`, file names at DS:34c4). Classic call sites:

| slot | Classic file | played by |
|---|---|---|
| 0 | COPTER.VOC | the helicopter, right after it sends message 41 "Heavy Traffic reported" over a tile with traffic density > 160; then it waits 400 ticks before the next report |
| 1 | EXPLODE.VOC | the routine that starts an explosion sprite (crashes, meltdown and other explosions) |
| 2 | MANGO.VOC | the monster (its roar) |
| 3 | POLICE.VOC | the siren: when a message of type 6 or 7 other than 32 is shown (simulation.md §12) |
| 4 | TOOTIT.VOC | the ship's horn |
| 5 | BULLLOOP.VOC | the tool code, on the bulldozer path (v1.07's slot 5 is a short click from the same place) |
| 6 | PLOP.VOC | the terrain editor, for each tile it changes (no other direct call; v1.07 has no direct call to slot 6 either) |
| 7 | HONK.VOC | three failure branches in the tool code (for example "Insufficient funds") |

In v1.07's 4-bit bank the same slots were identified by ear as traffic horns, explosion, monster, siren, ship horn, click, double click and error buzz (sound-format.md). The file names in Classic fit the same events.
