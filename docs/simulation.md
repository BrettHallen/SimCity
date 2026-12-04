# SimCity DOS: simulation spec (v1.07, v1.02 differences noted)

This spec was reverse-engineered from the unpacked `SIMCITY.EXE`, version 1.07, by disassembling it. Every number here was read from the binary. Micropolis (the open-source SimCity Classic port) served only as a naming cross-reference. Wherever DOS behaves differently from Micropolis, the text is marked **DOS ≠ Micropolis**. Where DOS has a bug, the text is marked **BUG** and keeps the original behaviour so that a faithful remake reproduces it.

Companion docs:
- [sprites-disasters.md](sprites-disasters.md)
- [tools-budget-terrain.md](tools-budget-terrain.md)
- [version-diff.md](version-diff.md)

Addresses in the text refer to v1.07:
- `seg_off` is a code address in the unpacked image. For example, `007b_2b80` is segment 0x007b, offset 0x2b80.
- `DS:xxxx` is DGROUP, at segment 0x3763 (file offset 0x37630).
- `F:xxxx` is the far BSS segment 0x28aa, which holds most of the big arrays.

---

## 1. Data layout

### 1.1 Map
- The map is `u16 Map[120][100]`, stored **column-major**. `Map[x][y]` lives at `DS:6402 + x*200 + y*2`.
- Tile numbers match Micropolis. For example: RIVER 2, CHANNEL 4, WOODS 37, RUBBLE 44, FLOOD 48, RADTILE 52, FIRE 56, ROADBASE 64, POWERBASE 208, RAILBASE 224, RESBASE 240, COMBASE 423, INDBASE 612, PORTBASE 693, AIRPORTBASE 709, COALBASE 745, FIRESTBASE 761, POLICESTBASE 770, STADIUMBASE 779, NUCLEARBASE 811, explosions 860..867.
- Flag bits match Micropolis:

| bit | name | meaning |
|---|---|---|
| 0x8000 | PWRBIT | tile is powered |
| 0x4000 | CONDBIT | conducts power |
| 0x2000 | BURNBIT | can burn |
| 0x1000 | BULLBIT | can be bulldozed |
| 0x0800 | ANIMBIT | animated |
| 0x0400 | ZONEBIT | zone centre |
| 0x03FF | LOMASK | tile number |

### 1.2 Overlay maps

| map | size / indexing | address |
|---|---|---|
| LandValueMem | 60×50 bytes, `[(x>>1)*50 + (y>>1)]` | F:20c0 |
| PollutionMem | 60×50 bytes | F:7598 |
| PopDensity | 60×50 bytes | F:101c |
| CrimeMem | 60×50 bytes | (half-res, same scheme) |
| TrfDensity | 60×50 bytes | half-res |
| TerrainMem (Qtem) | 30×25 bytes `[(x>>2)*25+(y>>2)]` | F:8152 |
| FireStMap / PoliceMap / effect maps | 15×13 words `[(x>>3)*13+(y>>3)]` | — |
| ComRate | 15×13 words | F:8914 |
| RateOGMem | 15×13 words | F:e9f6 |
| PowerMap | bit array, 8 words per row × 100 rows | DS:e754 |
| temp maps for smoothing | 60×50 | DS:c3e4, DS:cfd2 |

### 1.3 Key globals

| name | address | notes |
|---|---|---|
| TotalFunds | DS:2c60 (i32) | |
| CityTime | i32 | +1 per sim iteration |
| SimSpeed | DS:4ec0 | 0 = pause … 4 = fastest |
| GameLevel | | 0 easy, 1 medium, 2 hard |
| TaxRate | DS:cfb2 | 0..20 |
| Road/Fire/Police percent | DS:4c5a / 4c50 / 4c64 | 0..100 |
| RValve / CValve / IValve | F:867e / F:51b2 / F:65c2 | |
| AutoBulldoze / AutoBudget | DS:2c5c (AutoBudget) | |
| BudgetPending | DS:c1ca | set by CollectTax, cleared by the budget UI |
| MessagePort | DS:63e0 | |
| CrashX / CrashY | DS:c1cc / c1ce | message location |
| QuakeCounter | F:1bd6 | see FUND cheat |
| DisastersOn | DS:4eb6 | |
| ForceDisaster | F:870c | copy-protection fail flag in v1.02 |

### 1.4 Time units
- One `SimLoop` iteration is one **tick**: one full map scan with `CityTime++`.
- 4 ticks make a **month** (census). 48 ticks make a **year** (taxes and evaluation).
- **DOS ≠ Micropolis:** Micropolis scans 1/8 of the map per tick and counts 16 ticks per month. DOS scans the whole map every tick and counts 4 ticks per month. The amount of work per game month is the same.

---

## 2. Random number generators

All the generators use the same additive lagged-sum algorithm with this result mapping:

```c
// Rand(n): returns 0..n inclusive
static int16 a[7];                    // DS:4ec2.. (a[1..6] used)
int Rand(int n) {
    int16 sum = 0;
    for (i = 6; i >= 1; i--) { a[i+1] = a[i]; sum += a[i]; }   // shift and sum the OLD a[1..6]
    a[1] = sum;
    int r = (sum & 0x7fff) / (0x7fff / (n + 1));
    return r > n ? n : r;
}
```

- `Rand16()` (007b_4218) returns the raw `sum`.
  - **BUG:** the accumulator register is not zeroed first, so the sum starts from the caller's DI. To reproduce exact sequences you must emulate DI. A remake can simply start at 0, which only changes randomness and not the distribution in any meaningful way.
- `SRand(n)` (007b_063e) is a separate instance with its state array at DS:219a. It is used by sprites and disaster placement.
- `ERand(n)` (2348_0b1e) is the terrain generator.
  - It uses five words at DS:4f9a with initial values {seed, 4521, 202, 419, 3}.
  - `seed` is taken from the BIOS timer at the start of map generation.
  - `EGRand(n) = min(ERand(n), ERand(n))`.

---

## 3. The sim loop

The sim runs as a coroutine. `StartSimTask(SimLoop)` starts it with its own stack at DS:e74a. The UI regains control at `SimYield()` calls. Those calls are sprinkled through long scans in v1.07. In v1.02 the UI regains control only between phases.

```c
void SimLoop(void) {              // 007b_2b80
  int cnt = 1025;                  // wraps to 0..1023
  for (;;) {
    if (++cnt > 1023) cnt = 0;
    if (GameMode & 0x0C) {         // new city (bit 4) or loaded city (bit 8)
      SimInitHook();               // InitSimNew / InitSimLoad, see §13
      SimInitScans();              // SetValves, ClearCensus, MapScan, PowerScan, PTL, Crime, PopDen, FireAnalysis, CityEvaluation
      cnt = 0;
    }
    CityTime++;
    TaxAccum += TaxRate;           // F:0c72
    if (cnt % 2 == 0) SetValves();
    ClearCensus();
    MapScan();                     // whole map
    if (CityTime % 4  == 0) TakeCensus();
    if (CityTime % 48 == 0) Take2Census();
    if (CityTime % 48 == 0) { CollectTax(); CityEvaluation(); }
    if (cnt % 5 == 0) DecROGMem();
    DecTrafficMem();
    NewMapFlags[...] = 1;          // redraw requests
    SendMessages();
    while (SimSpeed == 0) yield(); // paused
    wait_until(lastTicks + (4 - SimSpeed) * 18 BIOS ticks);   // see the speed table below
    int s = SimSpeed % 5;
    if (cnt % PowerInt[s]  == 0) DoPowerScan();   // {1,1,1,1,5}
    if (cnt % PTLInt[s]    == 0) PTLScan();       // {1,1,1,3,17}
    if (cnt % CrimeInt[s]  == 0) CrimeScan();     // {1,1,1,4,18}
    if (cnt % PopDenInt[s] == 0) PopDenScan();    // {1,1,1,5,19}
    if (cnt % FireInt[s]   == 0) FireAnalysis();  // {1,1,1,6,20}
    DoDisasters();
  }
}
```

The speed interval tables start at DS:512e, five words per table. Notice that the slower speeds do *more* analysis per tick.

**Game speed.** The timer is the BIOS tick (INT 8 is hooked but the PIT is not reprogrammed, so 18.2 Hz). The wait is measured from the end of the previous wait, so the sim's own work counts toward it:

| SimSpeed | menu | wait per sim tick | sim ticks per second (if the scan is fast enough) |
|---|---|---|---|
| 0 | Pause | the loop spins in `yield()` | 0 |
| 1 | Slow | 54 BIOS ticks | ≈ 0.34 (one every 2.97 s) |
| 2 | Average | 36 | ≈ 0.51 (1.98 s) |
| 3 | Fast | 18 | ≈ 1.01 (0.99 s) |
| 4 | Fastest | 0 | as fast as the machine can run MapScan |

"Fastest" has no frame cap at all: the sim simply runs back to back, yielding to the UI at each `SimYield()`. On a period PC that was several ticks per second at most. A remake should pick a fixed rate for Fastest (for example 4–10 ticks/s) rather than run unbounded.

---

## 4. MapScan (007b_3f32)

Scans every tile, x = 0..119 then y = 0..99:

```c
tile = Map[x][y] & LOMASK;
if (!tile) continue;
if (Map[x][y] & CONDBIT) set or clear PWRBIT from TestCurPower(x,y);   // uses x & 15
if (tile < ROADBASE) {
   if (tile >= FIRE && tile <= FIRE+7)       { FireCnt++; if (!(Rand16() & 3)) DoFire(); }
   else if (tile >= FLOOD && tile <= FLOOD+3) DoFlood();
   else if (tile >= RADTILE && tile <= RADTILE+3) DoRadTile();
   continue;
}
if (tile < POWERBASE && tile >= ROADBASE)  DoRoad();          // 64..207
if (Map & ZONEBIT) { DoZone(); continue; }
if (tile >= RAILBASE && tile <= RAILBASE+15) DoRail();        // 224..239
if (tile >= 860 && tile <= 867) Map = RUBBLE + Rand(3) | BULLBIT;   // finished explosion
```

### Fire, flood and radiation
- **DoFire** checks the 4 neighbours, each with probability `Rand(8)==0`.
  - If a neighbour has BURNBIT: zone centres go through FireZone; tiles > 625 spawn an explosion sprite; the tile becomes `FIRE + Rand(3) | ANIMBIT`.
  - The fire then burns out with `Rand(rate)==0`, where rate is 10 / 3 / 2 / 1 for FireRate 0 / >0 / >20 / >100. It becomes `RUBBLE + Rand(3) | BULLBIT`.
- **FireZone** does `RateOGMem -= 20`, then bulldozes the zone footprint. Size is 2 below PORT, 5 for the airport, and 4 otherwise. Tiles ≥ 64 get BULLBIT. There is no bounds check.
- **DoFlood**
  - `FloodCnt--` for each flood tile visited.
  - While FloodCnt > 0, each neighbour is flooded with `(Rand16() & 7) == 0`, if it is burnable, empty or tiles 43..47. A zone centre is burnt first. The new tile is `FLOOD + Rand(3) | ANIMBIT`.
  - When FloodCnt == 0, the tile becomes DIRT with `(Rand16() & 7) == 0`.
- **DoRadTile:** `Rand(4000) == 0` → DIRT.

### Roads (DoRoad)

```c
RoadTotal++;
if (RoadEffect < 30 && !(Rand16() & 511) && !(Map & CONDBIT) && (Rand16() & 63) > RoadEffect)
    Map = ((tile & 15) < 2 || (tile & 15) == 15) ? RIVER : RUBBLE + Rand(3) | BULLBIT;
if (!(Map & BURNBIT)) { RoadTotal += 4; DoBridge(); return; }   // bridges
traffic density -> pick tile set DenTab {64 (none), 80 (light), 144 (heavy)} by TrfDensity thresholds as Micropolis
```

### Bridges (DoBridge)
- Drawbridges BRWV 95 / BRWH 79 react only to the **ship sprite** (slot 4).
- **DOS ≠ Micropolis:** if `(Rand16() & 3) != 0` the function returns immediately.
- A bridge closes when the ship distance is > 340. It opens when the distance is < 300, or when `!(Rand16() & 7)`.
- Tile tables are at DS:4efc..4f5e.

### Rails (DoRail)
- `RailTotal++`.
- If there is no train sprite and `TotalPop > 20`, call GenerateTrain.
  - **DOS ≠ Micropolis:** there is no Rand(25) gate.
- Decay works as for roads but uses `& 31`. A decayed tile < 226 becomes RIVER.

---

## 5. Zones (DoZone)

The zone logic is **identical to Micropolis**, with these constants verified in the binary:
- **Unpowered:** `zscore = -500`.
- **Growth and decline**
  - Grow when `z > -350 && (z - 26380) > Rand16()`.
  - Shrink when `z < 350 && (z + 26380) < Rand16()`.
- **Traffic:**
  - A residential zone tries traffic when `tpop > Rand(35)`.
  - Commercial and industrial zones try when `pop > Rand(5)`.
  - A failed trip calls DoResOut, DoComOut or DoIndOut.
- **Residential evaluation** runs only when the zone is FREEZ or `(Rand16() & 7) == 0`.
  - An empty residential zone gets `Rand(3) == 0` → MakeHosp.
  - `DoResIn` is skipped when `PollutionMem > 128`.
- **Building**
  - **BuildHouse** breaks ties with `Rand(7) == 0`.
  - **ResOut** at pop 16 sets centre `0x74f4|pwr` and the ring to `0x70f9 + value + Rand(2) | pwr`.
- **Land values:** GetCRVal thresholds are 30 / 80 / 150.
- **IncROG** adds `amount*4` into RateOGMem.
- **ZonePlop** writes `base+i | BURNBIT | CONDBIT | power` into every tile, then does `centre |= ZONEBIT | BULLBIT`.
- **Hospitals and churches:** they repair every 16 ticks. When Need == -1, `Rand(20)==0` → ZonePlop(RESBASE).
- **Special zones (DoSPZone)**
  - **Coal plant:** repair every 16 ticks, push power stack, CoalSmoke tiles. **DOS ≠ Micropolis:** no BURNBIT.
  - **Nuclear plant**
    - Melts down when `DisastersOn && !Rand({30000, 15000, 9000}[GameLevel])`.
    - Repairs every 8 ticks.
    - Sets `Map[x][y+1] = 952 | PWR | COND | ANIM`.
  - **Fire and police stations:** repair every 8 ticks. Effect = FireEffect or PoliceEffect; halved if unpowered; halved again if no road. Added into FireStMap / PoliceMap.
  - **Stadium**
    - Repairs every 16 ticks.
    - When powered and `!(CityTime & 31)`, it becomes a full stadium (tiles 932/940 | PWR | ANIM). **DOS ≠ Micropolis:** no `+x+y` term.
    - A full stadium reverts when `!(CityTime & 7)`.
  - **Airport:** repair every 8 ticks.
    - The radar tile is `832 | PWR | COND | BURN | ANIM` when powered, else `711 | COND | BURN`.
    - DoAirport: `!Rand(5)` → plane, else `!Rand(12)` → copter.
  - **Seaport:** repair every 8 ticks. When powered and there is no ship, GenerateShip tries each map edge with `Rand(3) == 0`.

---

## 6. Traffic

The traffic logic is identical to Micropolis: MakeTraf, FindPRoad (12 perimeter tiles), TryDrive (MAXDIS 30, z += 3 on backtrack), TryGo (start dir Rand(3)), and DriveDone. These parts differ:

- **DriveDone targets (DOS):**
  - residential → tiles 423..816
  - commercial → 249..698
  - industrial → 249..423
- **RoadTest:** accepts tiles 64..238 *except* 208..223. **DOS ≠ Micropolis:** Micropolis lets 221/222, the rail/power crossings, pass.
- **SetTrafMem** (for each position on the stack)
  - Density += 50, capped at 240. **DOS ≠ Micropolis:** no Rand(5) on the cap.
  - Records TrafMaxX/Y for the helicopter.
  - An out-of-bounds position aborts the **whole** loop.
- **DecTrafficMem** runs every tick: values > 200 drop by 34, values > 24 drop by 24, anything else becomes 0.
- **DecROGMem** runs every 5 ticks, as in Micropolis.

---

## 7. Power (DoPowerScan 007b_07da, hand-written asm)

- The algorithm is the same as Micropolis.
  - `MaxPower = CoalPop*700 + NuclearPop*2000`.
  - Flood-fill from the power-plant stack over CONDBIT tiles. Each tile costs 1 unit.
  - When `NumPower > MaxPower`, it sends message 40 ("Brownouts…") and stops.
  - The stack is capped at 2998 entries (DS:63f2 count, X at F:2e88, Y at F:3a42).
- PowerMap is cleared with `rep stosw` of 0x320 words.
- **BUG:** `TestPowerBit(x,y)`, used during plopping, indexes the bit with `x % 15` instead of `x & 15`. MapScan's TestCurPower uses `& 15`, so the wrong bit only lasts until the next scan.
- Power plants (tiles 750 and 816) always count as powered.

---

## 8. Overlay scans

### PTLScan (pollution, terrain, land value; 007b_447a)
- Pollution per tile, using the **original** values: heavy traffic 25, light traffic 10, fire tiles (> 56) 60, radiation (52..56) −40, industry 621..692 50, port..760 60.
- **DOS ≠ Micropolis:** no cap at 255. A negative level becomes 250.
- TerrainMem (30×25) gets += 15 for tiles 1..43 (water and trees).
- Land value: `LV = (34 - GetDisCC)*4 + TerrainMem - Pollution - (Crime > 190 ? 20 : 0)`, clamped to 1..250. It is only computed if some tile ≥ 64 exists in the 2×2 block.
- The PolMax search uses a strict `>`, with no random tie-break.
- `SmoothTerrain = ((sum4/4) + c) / 2`.

### CrimeScan (007b_47ee)
- SmoothPSMap is applied three times.
- `z = 128 - LV + PopDen`, capped at 300, then `- PoliceMap[x>>2][y>>2]`, clamped to 0..250.
- PoliceMapEffect is at F:685a.
- Smoothing is `(c + sum4/4) / 2`.

### PopDenScan (007b_42a8)
- `tem = GetPDen*8` capped at 254. Smoothed tem→tem2→tem→tem2. `PopDensity = tem2*2`.
- CCx/CCy is the average zone position, or (60, 50) if there are no zones. CCx2/CCy2 are those halved.
- Smoothing is `(c+l+r+u+d) >> 2`. **DOS ≠ Micropolis:** no cap; the result is stored as a byte, which truncates it.
- **DistIntMarket** (ComRate) has a **BUG** and is DOS ≠ Micropolis:

  ```c
  ComRate[bx][by] = min(500, (15 - abs(CCx - bx)) * min(ResPop/300, 30));
  ```

  Here `bx` is the 8×8 block column, but CCx is in **tiles**, and y is ignored. Micropolis uses `64 - 4*dist`.

### FireAnalysis
SmoothFSMap is applied three times, as in Micropolis.

---

## 9. Valves (SetValves 007b_33a6, floating point, every 2 ticks)

- This is the Micropolis float version.
- `TaxTable[21] = {200,150,120,100,80,50,30,0,-10,-40,-100,-150,-200,-250,-300,-350,-400,-450,-500,-550,-600}`.
- Constants:
  - births 0.02
  - labour base cap 1.3
  - internal market 3.7
  - level multiplier {1.2, 1.1, 0.98}
  - minimum projected industrial population 5.0
  - ratio cap 2.0, scaled ×600
- Valve limits are R ±2000 and C/I ±1500. The stadium, port and airport caps zero the corresponding positive valve.
- `EMarket` starts at 6.0.

---

## 10. Census, taxes, budget

- **ClearCensus** runs every tick.
- **TakeCensus** runs when `CityTime % 4 == 0`.
  - It writes the history arrays.
  - `CrimeRamp += (CrimeAverage - CrimeRamp)/4`, and the same for PolluteRamp.
  - `MoneyHis = CashFlow/20 + 128`, clamped.
  - NeedHosp and NeedChurch come from `ResPop >> 8`.
- **Take2Census** runs every 48 ticks and fills the 120-year half of the history.
- **CollectTax** (007b_3d98) runs every 48 ticks and is skipped during init:

```c
avgTax     = TaxAccum / 48;  TaxAccum = 0;
PoliceFund = PolicePop * 100;
FireFund   = FireStPop * 100;
RoadFund   = (RoadTotal + RailTotal*2) * {0.7, 0.9, 1.2}[GameLevel];
TaxFund    = (TotalPop * LVAverage / 120) * avgTax * {1.4, 1.2, 0.8}[GameLevel];
if (TotalPop) { BudgetPending = 1; while (BudgetPending) yield(); }   // UI runs DoBudget()
CashFlow   = TaxFund - PoliceFund - FireFund - RoadFund;
RoadEffect   = RoadFund   ? (int)(RoadSpend/RoadFund*33.0) : 32;   // 33, not 32 (DS:5df6 = 33.0)
PoliceEffect = PoliceFund ? PoliceSpend/PoliceFund*1000 : 1000;
FireEffect   = FireFund   ? FireSpend/FireFund*1000   : 1000;
```

- **DOS ≠ Micropolis:** a fully funded road budget gives RoadEffect **33**, not 32. The multiplier is the double constant 33.0 at DS:5df6; police and fire use 1000.0 (DS:5dfe). Only when RoadFund is 0 is RoadEffect set to 32. The result is truncated toward zero. DoRoad still compares RoadEffect against 30 and message 17 against 20, so a fully funded city behaves the same; the difference shows only at partial funding.

The budget window and the actual money transfer are covered in [tools-budget-terrain.md](tools-budget-terrain.md).

---

## 11. Evaluation (CityEvaluation 007b_2208, yearly)

- **Assessed value** uses the Micropolis weights, ×1000.
- **Population:** `CityPop = (ResPop + 8*(ComPop + IndPop)) * 20`. Class thresholds are 2 000 / 10 000 / 50 000 / 100 000 / 500 000.
- **Problems:**
  - crime
  - pollution
  - housing cost = LVAverage × 0.7
  - taxes = TaxRate × 10
  - traffic = AverageTrf × 2.4 (the count starts at 1)
  - unemployment
  - fire = FireCnt × 5
- **VoteProblems**
  - 100 votes over at most 600 tries, with `Rand(300) < value` counting as a vote.
  - **BUG:** the problem index wraps after 10 rather than 7.
  - The top 4 of the first 7 are shown.
- **GetScore** (DOS ≠ Micropolis):
  - It does **not** subtract the fire or tax penalties.
  - For negative growth, `SM = 1 + d/(pop - d)`; Micropolis uses 0.95+.
  - The power ratio is applied **after** averaging: `CityScore = (CityScore + z)/2; CityScore = CityScore * PoweredZones / ZoneCount`.
- **Yes votes:** 100 voters, each with `Rand(1000) < score`.

---

## 12. Messages

- Message numbers 1..46 index the string table in far segment 0x26e5. For example: 1 "More residential zones needed.", 20 "Fire reported !", 33 "Insufficient funds to build that.", 46 "Cannot bulldoze here.". The full table is in Appendix A.
- A negative number means "message with location". The location comes from CrashX/CrashY, and the view can auto-goto it.
- API:
  - `SendMes(n)` sends only when MessagePort == 0.
  - `SendMesForce(n)`.
  - `SendMesOnce(n)` skips if n == LastMessage (F:6856).
  - `SendMesAt(n,x,y)`.

**Message types.** Each entry in the message table (far segment 0x2872, 6 bytes per message: far string pointer + type word) has a type that controls priority and display. Types for messages 1..46:

| type | messages | meaning |
|---|---|---|
| 2 | 1–5, 7–9, 31 | advice ("More residential zones needed.") |
| 3 | 10–14, 16, 18, 19, 28, 30 | complaints |
| 4 | 6, 17 | |
| 5 | 15, 29, 35–40 | milestones and serious problems (population reached, broke, blackouts, brownouts) |
| 6 | 20–22, 24–27, 32, 42, 43 | disasters (located) |
| 7 | 23 | earthquake (located) |
| 8 | 41, 46 | heavy traffic report (located) |
| 9 | 33, 34, 44, 45 | tool errors |

How the UI (1eed_0ebc) handles `MessagePort`:
- **Queue:** up to 20 pending messages (DS:60a6), kept sorted by type, highest first. A message of type 6–8 is always queued; any other message is dropped if it is already in the queue.
- **Rate limit:** the "once" problem messages −10, −11 and −12 (pollution, crime, traffic) are shown only if at least 1080 BIOS ticks (≈ 59 s) have passed since the last one.
- **Located messages:** a negative number > −100 records its location so Auto-Goto can jump there. −100 and −200 (scenario won/lost) open the big text screen instead.
- **Rotation:** the status line shows the head of the queue and moves to the next one every 90 BIOS ticks (≈ 5 s).
- **Siren:** the police-siren sound (sound 3) plays when a message of **type 6 or 7** is shown, except message 32 ("Explosion detected !"). That is messages 20–27, 42 and 43. Classic 2.00 has the same rule (type 6 or 7, not 32).
- The traffic-report horn (sound 0) is played by the helicopter itself together with message 41; see sprites-disasters.md.

**SendMessages** runs every tick:
1. DoScenarioScore countdown.
2. CheckGrowth every 4 ticks. It sends −35..−39 when CityPop crosses 2k / 10k / 50k / 100k / 500k.
3. `switch (CityTime & 63)` with **fall-through**. Execution starts at the matching case, or at case 1 if no case matches, and sends the **first** true condition:

| case | condition | message |
|---|---|---|
| 1 | TotalZPop/4 ≥ ResZPop | 1 |
| 5 | TotalZPop/8 ≥ ComZPop | 2 |
| 10 | TotalZPop/8 ≥ IndZPop | 3 |
| 14 | TotalZPop > 10 && TotalZPop*2 > RoadTotal | 4 |
| 18 | TotalZPop > 50 && TotalZPop > RailTotal | 5 |
| 22 | TotalZPop > 10 && no power plants | 6 |
| 26 | ResPop > 500 && no stadium (ResCap) | 7 |
| 28 | IndPop > 70 && no port (IndCap) | 8 |
| 30 | ComPop > 100 && no airport (ComCap) | 9 |
| 35 | PolluteAverage > 80 | −10 (once) |
| 42 | CrimeAverage > 100 && TotalPop > 20 | −11 (once) |
| 45 | TotalPop > 60 && no fire station | 13 |
| 48 | TotalPop > 60 && no police station | 14 |
| 51 | TaxRate > 12 | 16 |
| 54 | RoadEffect < 20 && RoadTotal > 30 | 17 |
| 57 | FireEffect < 700 && TotalPop > 20 | 18 |
| 60 | PoliceEffect < 700 && TotalPop > 20 | 19 |
| 63 | TrafficAverage > 60 | −12 (once) |

---

## 13. Init, scenarios, save files

**New city** (`GameMode` bit 4):
- InitFundsBudget (2214_0f26) sets funds 20000, all percentages 100 and tax 7.
- Funds are then set by level to {20000, 10000, 5000} (DS:234a).
- CityTime = 0. The histories are cleared, MoneyHis = 128 and EMarket = 6.0.
- The terrain comes from GenerateMap; see the terrain doc.

**Loaded city** (bit 8, InitSimLoad):
- Copies MiscHis into variables. EMarket 0 becomes 4.0.
- Clamps:
  - level, class
  - score outside 1..999 becomes 500
  - TaxRate outside 0..20 becomes 7
  - speed outside 0..3 becomes 1
- `TaxAccum = (CityTime % 48) * 7`.
- PowerMap is set to all ones, then DoAllZonePower runs.
- Runs InitScenario. All effects are set to 1000.

**Scenarios** (InitScenario):

| # | city | DisasterWait | ScoreWait | win condition | scenario disaster |
|---|---|---|---|---|---|
| 1 | Dullsville | 2 | 1440 | CityClass ≥ 4 | — |
| 2 | San Francisco | 10 | 240 | CityClass ≥ 4 | earthquake when wait == 1 |
| 3 | Hamburg | 5 | 240 | CityClass ≥ 4 | 4 fire bombs every tick |
| 4 | Bern | 20 | 480 | TrafficAverage < 80 | — |
| 5 | Tokyo | 3 | 240 | Score > 500 | monster when wait == 1 |
| 6 | Detroit | 5 | 480 | CrimeAverage < 60 | — |
| 7 | Boston | 5 | 240 | Score > 500 | meltdown when wait == 1 |
| 8 | Rio de Janeiro | 240 | 480 | Score > 500 | flood every 24 ticks |

- **DOS ≠ Micropolis:** Rio's DisasterWait is 240 (Micropolis has 96).
- A win sends message −100 and a loss −200.
- Start funds and years come from the .PSN files: Dullsville $5000 in 1900; the others $20000 (SF 1906, Hamburg 1944, Bern 1965, Tokyo 1957, Detroit 1972, Boston 2010, Rio 2047).

**.CTY / .PSN layout** (identical; all big-endian):

| offset | size | content |
|---|---|---|
| 0 | 128 | MacBinary header (city name at +1 length, +2 chars) |
| 128 | 6×480 | ResHis, ComHis, IndHis, CrimeHis, PollutionHis, MoneyHis (240 u16 each) |
| 3008 | 240 | MiscHis (120 u16) |
| 3248 | 24000 | Map, 120×100 u16, column-major |

MiscHis fields:
- [1] EMarket, [2] ResPop, [3] ComPop, [4] IndPop
- [5..7] R/C/I valves
- [8..9] CityTime (BE long)
- [10] CrimeRamp, [11] PolluteRamp
- [12] LVAverage, [13] CrimeAverage, [14] PolluteAverage
- [15] GameLevel, [16] CityClass, [17] CityScore
- [50..51] TotalFunds (BE long)
- [52] AutoBulldoze, [53] AutoBudget, [54] AutoGoto, [55] Sound
- [56] TaxRate, [57] SimSpeed
- [58..59] PolicePercent, [60..61] FirePercent, [62..63] RoadPercent, each a big-endian 16.16 fixed-point fraction (100 % is stored as 0x0001 0x0000). Same order as Micropolis. On load the 32-bit value is divided by 655 and clamped to 0..100; on save the percentage is multiplied back up.

PSN files are LZSS-compressed on disk.

---

## Appendix A: message strings (index: text)

1 More residential zones needed. · 2 More commercial zones needed. · 3 More industrial zones needed. · 4 More roads required. · 5 Inadequate rail system. · 6 Build a Power Plant. · 7 Residents demand a Stadium. · 8 Industry requires a Sea Port. · 9 Commerce requires an Airport. · 10 Pollution very high. · 11 Crime very high. · 12 Frequent traffic jams reported. · 13 Citizens demand a Fire Department. · 14 Citizens demand a Police Department. · 15 Blackouts reported. Check power map. · 16 Citizens upset. The tax rate is too high. · 17 Roads deteriorating, due to lack of funds. · 18 Fire departments need funding. · 19 Police departments need funding. · 20 Fire reported ! · 21 A Monster has been sighted !! · 22 Tornado reported !! · 23 Major earthquake reported !!! · 24 A plane has crashed ! · 25 Shipwreck reported ! · 26 A train crashed ! · 27 A helicopter crashed ! · 28 Unemployment rate is high. · 29 YOUR CITY HAS GONE BROKE! · 30 Bulldozing too many trees. · 31 Need more parks. · 32 Explosion detected ! · 33 Insufficient funds to build that. · 34 Area must be bulldozed first. · 35–39 Population has reached 2,000 / 10,000 / 50,000 / 100,000 / 500,000. · 40 Brownouts, build another Power Plant. · 41 Heavy Traffic reported. · 42 Flooding reported !! · 43 A Nuclear Meltdown has occurred !!! · 44 Cannot build that on water. · 45 Cannot build that here. · 46 Cannot bulldoze here.

(These strings are UI text in the original EXE. The remake should load them from the user's own copy or rephrase them, not ship them.)
