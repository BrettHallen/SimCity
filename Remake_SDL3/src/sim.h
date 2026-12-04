/* SimCity for DOS (v1.07) simulation. Names follow docs/simulation.md. */
#ifndef SIM_H
#define SIM_H
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

enum { WX = 120, WY = 100, HX = 60, HY = 50, QX = 30, QY = 25, SX = 15, SY = 13 };
enum { PWRBIT = 0x8000, CONDBIT = 0x4000, BURNBIT = 0x2000, BULLBIT = 0x1000,
       ANIMBIT = 0x0800, ZONEBIT = 0x0400, LOMASK = 0x03FF };
enum { DIRT = 0, RIVER = 2, CHANNEL = 4, WOODS = 37, RUBBLE = 44, FLOOD = 48, RADTILE = 52, FIRE = 56,
       ROADBASE = 64, POWERBASE = 208, RAILBASE = 224, RESBASE = 240, FREEZ = 244, HOSPITAL = 409,
       CHURCH = 418, COMBASE = 423, INDBASE = 612, PORTBASE = 693, PORT = 698, AIRPORT = 716,
       POWERPLANT = 750, FIRESTATION = 765, POLICESTATION = 774, STADIUM = 784, FULLSTADIUM = 800,
       NUCLEAR = 816, LIGHTNING = 827 };
enum { NEWCITY = 4, LOADEDCITY = 8 };
enum { SND_TRAFFIC, SND_EXPLOSION, SND_MONSTER, SND_SIREN, SND_SHIP, SND_CLICK, SND_DOUBLE, SND_ERROR };
enum { SP_TRAIN = 1, SP_COPTER, SP_PLANE, SP_SHIP, SP_MONSTER, SP_TORNADO, SP_EXPLOSION, SP_COUNT };

extern uint16_t Map[WX][WY];
extern uint8_t LandValueMem[HX][HY], PollutionMem[HX][HY], PopDensity[HX][HY], CrimeMem[HX][HY], TrfDensity[HX][HY];
extern uint8_t TerrainMem[QX][QY];
extern int16_t FireStMap[SX][SY], PoliceMap[SX][SY], FireRate[SX][SY], PoliceMapEffect[SX][SY], ComRate[SX][SY], RateOGMem[SX][SY];
extern uint16_t PowerMap[800];
extern int16_t ResHis[240], ComHis[240], IndHis[240], CrimeHis[240], PollutionHis[240], MoneyHis[240], MiscHis[120];

extern int32_t TotalFunds, CityTime, CityPop, LastCityPop, DeltaCityPop, CityAssValue;
extern int SimSpeed, GameLevel, TaxRate, TaxAccum, GameMode;
extern int RoadPercent, FirePercent, PolicePercent, RoadEffect, FireEffect, PoliceEffect;
extern int32_t RoadFund, FireFund, PoliceFund, TaxFund, RoadSpend, FireSpend, PoliceSpend, BudgetRequest;
extern int CashFlow;
extern bool BudgetPending, AutoBulldoze, AutoBudget, AutoGoto, SoundOn, DisastersOn, CityChanged;
extern int RValve, CValve, IValve;
extern bool ResCap, ComCap, IndCap;
extern float EMarket;
extern int ResPop, ComPop, IndPop, TotalPop, LastTotalPop, ResZPop, ComZPop, IndZPop, TotalZPop;
extern int HospPop, ChurchPop, PolicePop, FireStPop, StadiumPop, CoalPop, NuclearPop, PortPop, APortPop;
extern int RoadTotal, RailTotal, FireCnt, NeedHosp, NeedChurch;
extern int32_t ZoneCnt, PwrdZoneCnt, MaxPower, NumPower;
extern int LVAverage, CrimeAverage, PolluteAverage, TrafficAverage, CrimeRamp, PolluteRamp;
extern int CCx, CCy, CCx2, CCy2, PolMaxX, PolMaxY, TrafMaxX, TrafMaxY;
extern int CityClass, CityScore, DeltaCityScore, CityYes, CityNo;
extern int ProblemTable[10], ProblemVotes[10], ProblemOrder[4];
extern int ScenarioNum, ScenarioID, DisasterEvent, DisasterWait, ScoreWait;
extern int FloodCnt, QuakeCounter, MenuDisaster;
extern bool QuakeShake;
extern int MessagePort, CrashX, CrashY, LastMessage, LastCategory;
extern char CityName[32];
extern int SMapX, SMapY; extern uint16_t CChr; extern int CChr9;
extern int PowerStackN; extern uint8_t PowerStackX[3000], PowerStackY[3000];
extern int16_t SpFrame[SP_COUNT], SpX[SP_COUNT], SpY[SP_COUNT];
extern unsigned AnimFrame;
extern bool Train8;                 /* the train art has 8 directions */
extern void (*play_sound)(int n);   /* set by the front end, may be NULL */

/* rng.c */
void rng_seed(uint16_t ticks);
int Rand(int n), SRand(int n), ERand(int n), TRand(int n);
int Rand16(void);                   /* signed 16-bit */
void erand_seed(uint16_t s);
/* sim.c: one call runs the next stretch of the sim loop. */
enum { WAIT_NONE, WAIT_BUDGET, WAIT_TIMER, WAIT_BOMB };
int  sim_step(bool timer_elapsed);  /* returns what it is waiting for */
void sim_restart(void);             /* after a new or loaded city */
int  sim_delay_ms(void);
bool TestBounds(int x, int y);
void MapScan(void), ClearCensus(void), SetValves(void), RepairZone(int centre, int size);
void sound(int n);
void SendMes(int n), SendMesForce(int n), SendMesOnce(int n), SendMesAt(int n, int x, int y), SendMesAtXY(int n, int x, int y);
/* zone.c */
void DoZone(void); int SetZPower(void); int DoFreePop(void); int RZPop(int t), CZPop(int t), IZPop(int t);
int TestCurPower(void), TestPowerBit(int x, int y); void DoAllZonePower(void), PushPowerStack(void), DoPowerScan(void);
/* traffic.c */
int MakeTraf(int src); bool FindPRoad(void); void DecTrafficMem(void);
/* scan.c */
void PTLScan(void), CrimeScan(void), PopDenScan(void), FireAnalysis(void);
/* eval.c */
void CityEvaluation(void), EvalInit(void), TakeCensus(void), Take2Census(void), SendMessages(void);
/* disaster.c */
bool DoDisasters(void);             /* false = waiting for a fire bomb */
bool DoDisastersResume(void);
void DoFire(void), DoFlood(void), DoRadTile(void), DoMeltdown(int x, int y), FireZone(int x, int y, int ch), Destroy(int px, int py);
void DoRoad(void), DoRail(void);
/* sprite.c */
void MoveSprites(void), ClearSprites(void), GenTrain(int x, int y), GenerateCopter(int x, int y), GeneratePlane(int x, int y);
void GenerateShip(void), MakeMonster(void), MakeTornado(void), MakeAirCrash(void), CrashSprite(int i), MakeExplosion(int px, int py);
int  GetBoatDis(void);
/* tools.c */
enum { T_QUERY, T_BULLDOZER, T_ROAD, T_WIRE, T_RAIL, T_PARK, T_RES, T_COM, T_IND, T_POLICE, T_FIRE,
       T_STADIUM, T_NUCLEAR, T_SEAPORT, T_AIRPORT, T_COAL, T_COUNT };
typedef struct { bool line; uint16_t flags; int cost, base, size; } Tool;
extern const Tool tools[T_COUNT];
int  PlaceTool(int tool, int x, int y, bool dragging);  /* x,y = cursor tile. 1 ok, 0 off map, else message */
int  TileShown(int x, int y);       /* animated tile number to draw */
void AnimateTiles(int x, int y, int w, int h);  /* visible tiles, once per AnimFrame */
/* message.c: numbers 1..46. now = BIOS ticks */
void msg_clear(void), msg_add(int n, uint32_t now), msg_tick(uint32_t now);
int  msg_current(void);             /* 0 = none */
/* terrain.c */
void GenerateMap(uint16_t seed);
/* Classic's terrain editor. Each edit can be undone, up to ED_UNDO of them. */
enum { ED_UNDO = 100 };
void ed_begin(void), ed_fill(int x, int y, int tile), ed_smooth(bool rivers, bool trees);
bool ed_paint(int x, int y, int tile);  /* true if the tile changed */
void ed_clear(void), ed_clear_unnatural(void), ed_random(uint16_t seed), ed_island(uint16_t seed);
bool ed_undo(void);                 /* false if there is nothing to undo */
/* city.c */
void new_city(int level, uint16_t seed);
bool city_load(const uint8_t *d, size_t n, int scenario);   /* raw .CTY or unpacked .PSN */
size_t city_save(uint8_t *d, size_t cap);                   /* 27120 + 128 bytes */
enum { CITY_FILE_SIZE = 27248 };
void CalcSpend(void); bool budget_begin(bool from_menu); void budget_end(bool from_menu);
void budget_adjust(int row, int delta);  /* row 0 fire, 1 road, 2 police, 3 tax */
bool fund_cheat(void);
#endif
