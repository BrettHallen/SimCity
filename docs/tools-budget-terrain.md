# SimCity DOS: tools, budget, terrain, animation, cheat (v1.07)

See [simulation.md](simulation.md) for conventions and tile flags.

## 1. Tool table (DS:27bc, 16 entries × 18 bytes, indexed by the current tool DS:2dfa)

| off | type | meaning |
|---|---|---|
| +0 | u8 | 1 for "line" tools (bulldozer, road, wire, rail, park) |
| +2 | u16 | flag bits ORed into every placed tile. Bit 0x0800 means "animate one tile" (see below) and is stripped from the flags. |
| +4 | i32 | cost |
| +8 | i32 | alternate cost (only used by zone tools that have a water tile, and none do, so it is effectively unused) |
| +12 | u16 | base tile |
| +14 | u16 | tile used on water (0 = cannot build on water) |
| +16 | u16 | footprint size |

| # | tool | cost | base tile | size | flags |
|---|---|---|---|---|---|
| 0 | query | – | – | – | – |
| 1 | bulldozer | $1 | – | 1 | – |
| 2 | road | $10 | 66 | 1 | BULL |
| 3 | wire | $5 | 210 | 1 | BULL\|COND |
| 4 | rail | $20 | 226 | 1 | BULL |
| 5 | park | $10 | 40 | 1 | BULL |
| 6 | residential | $100 | 240 | 3 | COND\|BULL |
| 7 | commercial | $100 | 423 | 3 | COND |
| 8 | industrial | $100 | 612 | 3 | COND |
| 9 | police | $500 | 770 | 3 | COND |
| 10 | fire | $500 | 761 | 3 | COND |
| 11 | stadium | $3000 | 779 | 4 | COND (+1 anim tile: 788) |
| 12 | nuclear | $5000 | 811 | 4 | PWR\|COND (+1 anim tile: 820) |
| 13 | seaport | $5000 | 693 | 4 | COND (+1 anim tile: 702) |
| 14 | airport | $10000 | 709 | 6 | COND (+1 anim tile: 722) |
| 15 | coal | $3000 | 745 | 4 | COND (+1 anim tile: 754) |

**Bridges** are charged inside ConnectTile, not from this table:
- road on water $50 (tile 64 / 65)
- rail on water $100 (224 / 225)
- wire on water $25 (208 / 209)

These are the Micropolis prices. v1.02 charged the normal land price; see [version-diff.md](version-diff.md).

## 2. Placing a tool (PlaceTool 19fe_003e)

```c
// (px,py) = cursor pixel; footprint top-left = cursor tile - (size-1)/2
if (footprint leaves the 120x100 map or the visible window) return 0;
switch (tool) {
  case 1:  Bulldoze(x, y); break;                         // 19fe_099a
  case 2: case 3: case 4:                                  // road, wire, rail
     r = ConnectTile(x, y, &Map[x][y], tool);              // 219d_0033
     if (r == 1)  { sound(7); return 33; }                 // insufficient funds
     if (r != 0)  { if (!dragging) sound(7); return r; }   // message number
     break;
  case 5:                                                  // park
     t = Map[x][y] & LOMASK;
     if (t == 840 /*fountain*/ || (t >= 40 && t <= 42)) break;   // already a park: no-op, no charge
     z = Rand4();                                          // 19fe_0b8c(4): 0..4
     tile = (z == 4) ? (840 | BURN | BULL | ANIM)          // 0x3b48 fountain
                     : ((40 + z) | BURN | BULL);           // 0x3028 + z, woods
     /* then falls through to the generic placement below with that tile */
  default: {                                               // zones and buildings
     bulldozeCost = 0;
     for each footprint tile t:
        if (t is water 2..4) { if (!waterTile) return 44; else use waterTile and waterCost; }
        else if (t != 0) {
           if (AutoBulldoze && IsAutoBulldozable(t)) bulldozeCost++;
           else return 34;                                   // "Area must be bulldozed first"
        }
     if (Funds - bulldozeCost - cost < 0) return 33;
     Funds -= cost + bulldozeCost;
     for (yy = 0; yy < size; yy++) for (xx = 0; xx < size; xx++) {
        v = base + i++ + flags;
        if (xx == 1 && yy == 1 && size > 1) v += ZONEBIT, v |= BULLBIT;    // centre tile
        else if (xx == 1 && yy == 2 && animFlag) v += ANIMBIT;   // ONE tile: base + 2*size + 1
        Map[x0+xx][y0+yy] = v;
     }
     FixNeighbours(centre);                                // 19fe_0804, reconnects roads/wires/rails around it
  }
}
UpdateFundsDisplay();
```

- **Animated tile:** only the single footprint tile at column 1, row 2 (counting from 0) gets ANIMBIT, not the whole row. That tile is `base + 2·size + 1`: stadium 788, nuclear 820 (the cooling-tower steam), seaport 702, airport 722 (the radar), coal 754 (the smoke stack). The tile-animation table in §6 then cycles only that tile. Earlier drafts of this spec said "row 2"; the remake found the difference and the binary confirms it (19fe_003e).
- **IsAutoBulldozable(t)** (19fe_000a) is true for tiles 5..47, 210..220 and 861..869. **DOS ≠ Micropolis:** 861 rather than 860.
- Water handling: a footprint tile of 2..4 returns message 44 ("Cannot build that on water") unless the tool has a water tile. The auto-bulldoze branch also contains a water test written `t != 2 && t != 3 && t == 4`, but it can never be reached by water tiles, so it has no effect.
- **DOS ≠ Micropolis:** a freshly placed residential zone is `COND|BULL` and is **not burnable** until its first ZonePlop rewrites it as `BURN|COND`.

### Bulldozer (Bulldoze 19fe_099a)

```c
t = Map[x][y];
if (t & ZONEBIT) {                       // a zone or building centre
   if (Funds <= 0) return 1;             // needs at least $1 (1 = "no money")
   Funds -= 1;  StopSound();
   size = ZoneSize(t);                   // 19fe_0bf0: 3, 4 or 6
   (x0, y0) = footprint top-left;        // 19fe_0c48 offsets for big zones: airport 6x6 centre at (+1,+1)…
   for each footprint tile f:
      if (f != 0 && f != 52 && f != 56)  // leave dirt, RADTILE 52 and FIRE 56 alone
         Map[f] = (860 | URand(2)) | BULLBIT | ANIMBIT;   // 860..862 | 0x1800: dust-cloud animation
   if ((t & LOMASK) == 418 /* CHURCH */) MenuDisaster |= 0x10;   // a tornado next tick
   return 0;
}
if ((t & LOMASK) >= 2 && (t & LOMASK) <= 4) {   // water (river, river edge, channel)
   if (Funds < 6) return 1;
   r = ConnectTile(x, y, BULLDOZE);      // $1 inside ConnectTile
   if (Map[x][y] != (t & LOMASK)) Funds -= 5;   // $5 more whenever the tile changed
} else
   r = ConnectTile(x, y, BULLDOZE);      // $1, see "Bulldoze in line mode" below
```

- **Bulldozing a church summons a tornado.** Bulldozing the centre tile 418 sets the tornado bit (0x10) in the menu-disaster byte, exactly as if the player had picked Disasters → Tornado. DoDisasters handles it on the next sim tick, so it obeys the same rule: it only happens when disasters are enabled (or the v1.02 copy-protection penalty is active); otherwise DoDisasters clears the bit and nothing happens. This is a deliberate Easter egg in the DOS version and is not in Micropolis.
- **Bulldozing water costs $6.** Clicking the bulldozer on water tiles 2..4 requires at least $6 and charges $1 + $5 when ConnectTile changes the tile (a channel or river edge becoming dirt). Other tiles cost $1.
- `URand` is the UI random generator (19fe_0b8c, separate from the sim's Rand; negative results become 0), so bulldozing never disturbs the sim's random sequence.

### ConnectTile (219d_0033, hand-written asm)

This is Micropolis' connect.cpp: LayRoad, LayRail, LayWire, LayDoze and FixZone. A local `CheckFunds(cost)` sets carry when the money is short. The outcomes are 0 = ok, 1 = no money, or a message number: 45 "Cannot build that here", 46 "Cannot bulldoze here".

- **Auto-bulldoze first** (219d_00a5)
  - Applies when AutoBulldoze is on and the tile has BULLBIT and is either tile 867 or < 64.
  - Costs $1 and the tile becomes 0.
- **Bulldoze in line mode** (219d_00df)
  - Costs $1.
  - A tile without BULLBIT gives message 46.
  - Bridge and water-crossing tiles 64, 65, 208, 209, 224, 225 become RIVER; anything else becomes DIRT.
- **Road** (219d_012f)
  - $10 on dirt, giving `66 | BURN | BULL` (0x3042).
  - On water 2..4 it costs $50, and the neighbours are tested in the order east, west, south, north (`Map[x±1][y]`, then `Map[x][y±1]`):
    - If the east or west neighbour is 238 or a road/bridge tile 64..77 other than 65, the tile becomes a horizontal bridge (0x1040).
    - Otherwise, if the south or north neighbour is 237 or a tile 65..78 other than 77, it becomes a vertical bridge (0x1041).
    - Otherwise the result is message 45 and nothing is charged.
  - Crossings:
    - over wire 210 → 0x704e
    - over wire 211 → 0x704d
    - over rail 226 → 0x30ed
    - over rail 227 → 0x30ee
- **Rail** (219d_024c) costs $20, or $100 on water. **Wire** (219d_0376) costs $5, or $25 on water. Both mirror Micropolis LayRail and LayWire.
- **FixZone and neighbour fix-up** (219d_04d6) use the Micropolis RoadTable, RailTable and WireTable (DS:397e, 399e, 39be).

## 3. Budget (2214)

- **CalcSpend** (2214_0d80): `Spend_X = Fund_X * Percent_X / 100` (32-bit). `BudgetRequest (DS:612e) = RoadSpend + FireSpend + PoliceSpend`.
- **DoBudget(fromMenu)** (2214_0006) is called by the UI when `BudgetPending` is set, or from the menu:

```c
CalcSpend();
long cash = Funds + TaxFund;
if (cash < BudgetRequest) {                 // can't pay everything
   AutoBudget = 0;
   if (cash < RoadSpend) { RoadSpend = cash; FireSpend = PoliceSpend = 0; }
   else { cash -= RoadSpend;
          if (cash < FireSpend) { FireSpend = cash; PoliceSpend = 0; }
          else { cash -= FireSpend; if (cash < PoliceSpend) PoliceSpend = cash; } }
   BudgetRequest = Funds + TaxFund;
}
if (!AutoBudget || fromMenu || cash < BudgetRequest) {
   DrawBudgetWindow(); BudgetWindowLoop();
}
if (!fromMenu) Funds += TaxFund - BudgetRequest;
BudgetPending = 0;
```

- **BudgetWindowLoop** (2214_0a46)
  - The rows are Fire, Road, Police and Tax, with the struct at DS:4c48.
  - Each click changes the value by 1, or by 10 with the other mouse button.
  - Percentages are clamped to 0..100 and the tax rate to 0..20.
  - If the new request exceeds `Funds + TaxFund`, the edited row's spend is cut to fit and its percentage is recomputed as `spend*100/fund`.
- **Order matters:** when money is short, roads are paid first, then fire, then police.

## 4. FUND cheat (1e09 key handler)

- Typing **F U N D** in sequence triggers it. The state is held in segment 26df:0000.
  - If `TotalFunds < 80 000`: Funds += 10 000.
  - **`QuakeCounter++`** happens every time.
- DoDisasters triggers an earthquake and resets the counter when `QuakeCounter >= 5`.
- So the 5th use (counting since the last reset) causes an earthquake on the next tick.

## 5. Terrain generator (segment 2348)

This is the old Micropolis generate.cpp, driven by `ERand` (see simulation.md §2). The state is seeded once from the BIOS timer.

```c
void GenerateMap(void) {                       // 2348_0374
  ERandSeed(timer());
  if (ERand(10) == 0) { MakeIsland(); return; }
  ClearMap();                                  // all 0 (DIRT)
  StartX = 40 + ERand(40); StartY = 33 + ERand(33);
  DoRivers(); MakeLakes(); SmoothRiver(); DoTrees();
}
void DoRivers(void) {
  LastDir = ERand(3); Dir = LastDir; DoBRiv();       // from StartX,StartY
  pos = start; LastDir ^= 4; Dir = LastDir; DoBRiv();
  pos = start; LastDir = ERand(3); DoSRiv();
}
void DoBRiv(void) {                             // while (TestBounds(MapX+4, MapY+4))
  BRivPlop();
  if (ERand(10) > 4) Dir++;
  if (ERand(10) > 4) Dir--;
  if (ERand(10) == 0) Dir = LastDir;
  MoveMap(Dir);                                 // Dir & 7; DirX {0,1,1,1,0,-1,-1,-1} DirY {-1,-1,0,1,1,1,0,-1}
}
void DoSRiv(void) {                             // while (TestBounds(MapX+3, MapY+3)), same but > 5 and ERand(12)==0
  SRivPlop(); ...
}
void MakeLakes(void) {
  n = ERand(10);
  for (t = 0; t < n; t++) {
    x = ERand(99) + 10; y = ERand(80) + 10; m = ERand(12) + 2;
    for (z = 0; z < m; z++) {
      MapX = x - 6 + ERand(12); MapY = y - 6 + ERand(12);
      if (ERand(4)) SRivPlop(); else BRivPlop();
    }
  }
}
void MakeIsland(void) {
  fill all RIVER; fill x 5..114, y 5..94 with DIRT;
  for (x = 0; x < 115; x += 2) {
    MapX = x; MapY = EGRand(18);      BRivPlop();
              MapY = 90 - EGRand(18); BRivPlop();
              MapY = 0;  SRivPlop();  MapY = 94; SRivPlop();
  }
  for (y = 0; y < 95; y += 2) {
    MapY = y; MapX = EGRand(18);       BRivPlop();
              MapX = 110 - EGRand(18); BRivPlop();
              MapX = 0;  SRivPlop();   MapX = 114; SRivPlop();
  }
  SmoothRiver(); DoTrees();
}
// BRivPlop: for x 0..8, y 0..8: PutOnMap(BRMatrix[y][x], x, y)   (no centring offset)
// SRivPlop: for x 0..5, y 0..5: PutOnMap(SRMatrix[y][x], x, y)
void PutOnMap(int t, int xo, int yo) {
  if (!t) return;
  x = MapX + xo; y = MapY + yo; if (!TestBounds(x, y)) return;
  cur = Map[x][y];
  if (cur) { cur &= LOMASK; if (cur == RIVER && t != CHANNEL) return; if (cur == CHANNEL) return; }
  Map[x][y] = t;
}
void SmoothRiver(void) {                        // tiles == REDGE (3)
  bits = 0; for (z = 0; z < 4; z++) { bits <<= 1; if (inBounds(n) && Map[n] != 0) bits++; }   // N.B. full word != 0
  t = REdTab[bits & 15]; if (t != RIVER && ERand(1)) t++; Map = t;
}
void DoTrees(void) {
  n = ERand(100) + 50;
  for (i = 0; i < n; i++) TreeSplash(ERand(119), ERand(99));
  SmoothTrees(); SmoothTrees();
}
void TreeSplash(x, y) {
  n = ERand(150) + 50; MapX = x; MapY = y;
  for (i = 0; i < n; i++) { MoveMap(ERand(7)); if (!TestBounds) return; if (Map == 0) Map = WOODS | BURN | BULL; }
}
void SmoothTrees(void) {                        // tiles with BURN|BULL both set
  bits from 4 neighbours having BURNBIT (order N? dx {-1,0,1,0} dy {0,1,0,-1});
  t = TEdTab[bits & 15];
  if (t == 0) Map = 0;
  else { if (t != WOODS && ((x + y) & 1)) t -= 8; Map = t | BURN | BULL; }
}
```

Tables, verified against the binary:
- **BRMatrix (9×9, DS:5024), rows:**
  - `000333000`
  - `003222300`
  - `032222230`
  - `322222223`
  - `322242223`
  - `322222223`
  - `032222230`
  - `003222300`
  - `000333000`
- **SRMatrix (6×6, DS:50c6), rows:**
  - `003300`
  - `032230`
  - `322223`
  - `322223`
  - `032230`
  - `003300`
- **REdTab (DS:4fb4):** `{13,13,17,15,5,2,19,17,9,11,2,13,7,9,5,2}`, with BULLBIT on every entry except 2.
- **TEdTab (DS:4fe4):** `{0,0,0,34,0,0,36,35,0,32,0,33,30,31,29,37}`.
- **Neighbour order** for SmoothRiver and SmoothTrees: dx `{-1,0,1,0}`, dy `{0,1,0,-1}`.

## 6. Tile animation (display only, 1428_01a6)

Animation happens while drawing. The map is not rewritten, except for explosions. A frame counter `AnimFrame` (DS:1b7a) increments once per redraw pass. Only tiles with ANIMBIT are affected (t = tile number):

| tiles | displayed tile |
|---|---|
| (t & 0xff0) == 0x50 or 0x90 (traffic 80..95, 144..159) | t + (f & 3) * 16 |
| 56..63 (fire) | 56 + ((t & 7) + f) & 7 |
| 48..55 (flood / radiation) | (t & 0x38) + ((t & 7) + f) & 3. Radiation therefore displays as flood frames 48..51. |
| 832..839 | 8-frame cycle within the group |
| 840..851 | 4-frame cycle within the group |
| 852..859 | 8-frame cycle |
| 860..883 | next = NextTile[t], **written back into the map** (keeping the flags): 860→…→867 stops; 868..871 loops; 872..883 loops |
| 932..947 | ((t−4) & ~7) + 4 + (f & 7) |
| ≥ 884 otherwise | (t & ~3) + (f & 3) |

The cycle lengths live in DS:14fc[t] and NextTile in DS:1bb4.

## 7. New city: name and level (16c6_0000)

"Start New City" (StartNewCity 16c6_04c8) runs this dialog, then clears the map and shows "Now terraforming" while GenerateMap runs. The demo skips the dialog and uses the name "SIM DEMO" at level Easy.

- The dialog is a text-cell box, 20 columns × 15 rows, centred on screen.
- **City name:** defaults to `HERESVILLE`, shown under the caption "SIMCITY city name:". It is edited in place (18 characters max, field 1969_0034). The name is stored at F:6826 and goes into the save file's MacBinary header.
- **Game Play Level:** three radio items, Easy / Medium / Hard, two rows apart starting 7 rows down. The selected one shows a marker character: `0xFE` (■) in colour modes and `*` in the CGA/mono modes. The default is Easy (GameLevel 0).
- **OK** button at the bottom right.
- **Keys:** `E`, `M`, `H` pick a level; Space edits the name; Enter, Return or `O` accept; `+` and `-` move the keyboard focus around the 5 items (name, 3 levels, OK), and the mouse pointer jumps to the focused item. A mouse click on an item does the same as its key.
- **On accept:** TotalFunds = {20000, 10000, 5000}[GameLevel] (DS:234a). Then InitTimeTax, ClearMap, GenerateMap; CityTime = 0; GameMode = 4 (new city) so SimLoop runs InitSimNew.

## 8. Graphs window (segment 1cd2)

**Layout** (rectangles are top, left, bottom, right in 640×350 EGA pixels, DS:2d24 onward):

| part | rect |
|---|---|
| whole window | 103, 240, 227, 543 |
| title bar | 108, 253, 121, 538 |
| close box | 108, 245, 121, 252 |
| plot area | 122, 297, 206, 538 |
| range strip under the plot | 207, 297, 223, 538 |
| button column (6 series + 2 ranges) | 124, 246, 223, 295 |

**Series** (label table DS:324c, history pointer table DS:31e0, colours DS:31a4):

| # | button label | history | colour word |
|---|---|---|---|
| 0 | Population | ResHis | 0x0e0e |
| 1 | Crime | CrimeHis | 0x0c1c |
| 2 | Commerce | ComHis | 0x0323 |
| 3 | Cash Flow | MoneyHis | 0x0636 |
| 4 | Industry | IndHis | 0x0d5d |
| 5 | Pollution | PollutionHis | 0x0565 |

The colour word holds two EGA colours (high and low byte), used as a dither pair; the button background uses `colour & 0xff0`. Each series button toggles its flag (DS:31b0, all off when the window first opens). Buttons 6 and 7 are "Last 10 years" and "Last 120 years" (DS:31a1 = 0 or 1, default 10 years).

**Drawing** (1cd2_048a):
- 40 points across the plot. Each point is the average of 3 consecutive history entries, so 120 entries are shown. 10-year mode reads entries 0..119 of each history; 120-year mode reads entries 120..239.
- **Vertical grid:** at every point a line is drawn; every 4th point (one year in 10-year mode, 12 years in 120-year mode) is a full-height line, the others are 4-pixel ticks at the top and bottom edges. The phase is `4 − (CityTime >> 4)` in 10-year mode and `4 − CityTime/48` in 120-year mode, so the grid scrolls with time.
- **Scale:** one common maximum for all series except cash flow. In 10-year mode it is the largest of the 10-year Res, Com and Ind history maxima (DS:cfac, cfbc, cfc4); in 120-year mode the 120-year maxima (DS:c1d6, c1d8, c1e2). If that maximum is ≤ 128 the scale is fixed at 128.
- **Cash flow** always uses a fixed scale of 256 (MoneyHis is stored offset so 128 is zero).
- `y = bottom − 1 − avg × (plotHeight − 6) / scale`, clamped inside the plot. Each line segment is drawn twice, at y and y − 1, for a 2-pixel line.
- **Refresh:** every 180 BIOS ticks (≈ 10 s) the main loop redraws the graph if the window is open and either "Animate all" is on or it is the front window (1cd2_0410).
- The range strip shows the year labels; the legend text is drawn by 1cd2_0a08.

## 9. Screen and window layout (v1.07, EGA 640×350)

SimCity DOS uses a Mac-like desktop: a menu bar across the top and overlapping windows that can be moved, hidden and brought to front (Windows menu: Maps Ctrl-M, Graphs Ctrl-G, Budget Ctrl-B, Edit Ctrl-E, Evaluation Ctrl-U, Close Ctrl-C, Hide Ctrl-H, Position Ctrl-P, Resize (Edit) Ctrl-R). Menus: SYSTEM, OPTIONS, DISASTERS, WINDOWS (strings at DS:0e8a). Default rectangles (top, left, bottom, right):

| window | part | rect |
|---|---|---|
| Edit (city view) | title bar | 38, 8, 54, 576 |
| | map view | 55, 64, 310, 575 |
| | tool palette (icons) | 55, 8, 227, 63 |
| | selected-tool info box | 237, 12, 311, 53 |
| | horizontal scroll bar / corner | 312, 8, 321, 567 / 312, 568, 321, 576 |
| Maps | whole | 21, 240, 347, 639 |
| | title / close box | 25, 252, 41, 635 / 25, 244, 41, 251 |
| | map (120×100 tiles at 3 px) | 44, 274, 343, 633 |
| | map-type buttons / legend | 44, 244, 270, 272 / 271, 244, 343, 272 |
| Graphs | see §8 | 103, 240, 227, 543 |

The Maps window titles are " City Form ", " Power Grid ", " Transportation ", " Population Density ", " Traffic Density ", " Pollution Map ", " Crime Map ", " Land Value ", " Police Protection ", " Fire Protection ", " Population Growth ". The budget and evaluation windows are text-cell dialogs ("%d Fiscal Budget", "%d City Evaluation") sized in characters. Other video modes scale these rectangles; MCGA/VGA in v1.10 and Classic use their own tables.

## 10. Terrain editor (Classic 2.00, segment 21cd)

Classic adds a separate terrain-editor mode ("Terrain Edit Ctrl-T"). The sim loop is held while it is open (SimLoop waits while DS:32f2 is set). Menus:

- **SYSTEM**
- **TERRAIN:** Clear Map (Ctrl-C), Clear Unnatural Objects, Create Random Terrain (Ctrl-T), Smooth Trees, Smooth Rivers, Smooth Everything (Ctrl-A), Create Island (Ctrl-I)
- **PARAMETERS:** Name & Level, Game Year, Sound Off

**Palette:** Dirt, Trees, Water, Channel, Fill, Undo, Smooth (labels at DS:32a8). The four paint tools place these tiles (DS:3314): Dirt 0, Trees `37 | BURN | BULL` (0x3025), Water 2 (river), Channel 4.

- **Painting:** dragging places the selected tile on every cell under the cursor that differs from it, with the plop sound (Sound Blaster slot 6) for each change, and scrolls the view when the cursor is dragged past the window edge.
- **Fill** (21cd_01a8) is a scanline flood fill over the 120×100 map. The region is the class of the clicked tile: dirt (0), water (1..20) or trees (21..37). Any other tile is just replaced. Filling water with Water or Channel, or trees with Trees, does nothing. The span stack holds 400 entries (3,200 bytes); "Cannot allocate a fill buffer!" if it can't be allocated.
- **Smooth Everything** (006c:2886, traced while building the remake) runs the river pass twice, then the tree pass twice. These passes go by tile number, not by flags. River pass (006c:241c): tiles 1..3, a neighbour counts when it is 1..20, table REdTab. Tree pass (006c:24ec): tiles 21..37, a neighbour counts when it is 21..37, table TEdTab.
- **Undo** keeps a copy of the map and a list of up to 100 edits (21cd:0002 and 21cd:0136), and replays all but the last one. Older edits are merged into the copy.
- *Not traced, inferred from the names:* Smooth Trees and Smooth Rivers presumably run one kind of pass each; Create Random Terrain and Create Island presumably run GenerateMap (§5) with and without the island shape; Clear Unnatural Objects presumably removes everything that isn't dirt, water or trees.
- The editor has its own title screen (`CEGATE.PPF`) and toolbar art (`*TBAR.PGF`, "Cannot open the terrain editor data file" if missing).

Only the fill, paint, undo and Smooth Everything code was traced instruction by instruction.
