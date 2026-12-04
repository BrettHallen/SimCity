/* Global state, the sim loop, MapScan, valves, taxes (simulation.md sections 3, 4, 9, 10). */
#include "sim.h"
#include <string.h>

uint16_t Map[WX][WY];
uint8_t LandValueMem[HX][HY], PollutionMem[HX][HY], PopDensity[HX][HY], CrimeMem[HX][HY], TrfDensity[HX][HY];
uint8_t TerrainMem[QX][QY];
int16_t FireStMap[SX][SY], PoliceMap[SX][SY], FireRate[SX][SY], PoliceMapEffect[SX][SY], ComRate[SX][SY], RateOGMem[SX][SY];
uint16_t PowerMap[800];
int16_t ResHis[240], ComHis[240], IndHis[240], CrimeHis[240], PollutionHis[240], MoneyHis[240], MiscHis[120];
int32_t TotalFunds, CityTime, CityPop, LastCityPop, DeltaCityPop, CityAssValue;
int SimSpeed = 3, GameLevel, TaxRate = 7, TaxAccum, GameMode;
int RoadPercent = 100, FirePercent = 100, PolicePercent = 100, RoadEffect = 32, FireEffect = 1000, PoliceEffect = 1000;
int32_t RoadFund, FireFund, PoliceFund, TaxFund, RoadSpend, FireSpend, PoliceSpend, BudgetRequest;
int CashFlow;
bool BudgetPending, AutoBulldoze = true, AutoBudget, AutoGoto = true, SoundOn = true, DisastersOn = true, CityChanged;
int RValve, CValve, IValve;
bool ResCap, ComCap, IndCap;
float EMarket;
int ResPop, ComPop, IndPop, TotalPop, LastTotalPop, ResZPop, ComZPop, IndZPop, TotalZPop;
int HospPop, ChurchPop, PolicePop, FireStPop, StadiumPop, CoalPop, NuclearPop, PortPop, APortPop;
int RoadTotal, RailTotal, FireCnt, NeedHosp, NeedChurch;
int32_t ZoneCnt, PwrdZoneCnt, MaxPower, NumPower;
int LVAverage, CrimeAverage, PolluteAverage, TrafficAverage, CrimeRamp, PolluteRamp;
int CCx, CCy, CCx2, CCy2, PolMaxX, PolMaxY, TrafMaxX, TrafMaxY;
int CityClass, CityScore = 500, DeltaCityScore, CityYes, CityNo;
int ProblemTable[10], ProblemVotes[10], ProblemOrder[4];
int ScenarioNum, ScenarioID, DisasterEvent, DisasterWait, ScoreWait;
int FloodCnt, QuakeCounter, MenuDisaster;
bool QuakeShake;
int MessagePort, CrashX, CrashY, LastMessage, LastCategory;
char CityName[32];
int SMapX, SMapY; uint16_t CChr; int CChr9;
int PowerStackN; uint8_t PowerStackX[3000], PowerStackY[3000];
unsigned AnimFrame;
void (*play_sound)(int n);

void sound(int n) { if (SoundOn && play_sound) play_sound(n); }
bool TestBounds(int x, int y) { return x >= 0 && x < WX && y >= 0 && y < WY; }

void SendMes(int n)      { if (!MessagePort) MessagePort = n; }
void SendMesForce(int n) { MessagePort = n; }
void SendMesOnce(int n)  { if (n != LastMessage) { MessagePort = n; LastMessage = n; } }
static void crash_at(int x, int y) { CrashX = x > 119 ? 119 : x; CrashY = y > 99 ? 99 : y; }
void SendMesAt(int n, int x, int y)   { MessagePort = n; crash_at(x, y); }
void SendMesAtXY(int n, int x, int y) { if (!MessagePort) { MessagePort = n; crash_at(x, y); } }

/* Refill only holes (tile number 0) in a building. */
void RepairZone(int centre, int size) {
    int t = centre - size - 1;
    for (int y = SMapY - 1; y < SMapY - 1 + size; y++) for (int x = SMapX - 1; x < SMapX - 1 + size; x++, t++)
        if (TestBounds(x, y) && !(Map[x][y] & LOMASK)) Map[x][y] = (uint16_t)(t | CONDBIT | BURNBIT);
}

void MapScan(void) {
    PwrdZoneCnt = ZoneCnt = 0;
    for (int x = 0; x < WX; x++) for (int y = 0; y < WY; y++) {
        CChr = Map[x][y];
        if (!CChr) continue;
        SMapX = x; SMapY = y;
        if (CChr & CONDBIT) {
            /* CChr9 still holds the previous tile here, exactly as in the original */
            Map[x][y] = (uint16_t)(TestCurPower() ? CChr | PWRBIT : CChr & ~PWRBIT);
        }
        CChr9 = CChr & LOMASK;
        if (CChr9 < FLOOD) continue;
        if (CChr9 < ROADBASE) {
            if (CChr9 >= FIRE) { FireCnt++; if (!(Rand16() & 3)) DoFire(); }
            else if (CChr9 < RADTILE) DoFlood();
            else DoRadTile();
            continue;
        }
        if (CChr9 < POWERBASE) { DoRoad(); continue; }
        if (CChr & ZONEBIT) { DoZone(); continue; }
        if (CChr9 >= RAILBASE && CChr9 < RESBASE) { DoRail(); continue; }
        if (CChr9 >= 860 && CChr9 <= 867) Map[x][y] = (uint16_t)((Rand(3) + RUBBLE) | BULLBIT);
    }
}

void ClearCensus(void) {
    FireCnt = RoadTotal = RailTotal = ResPop = ComPop = IndPop = ResZPop = ComZPop = IndZPop = 0;
    HospPop = ChurchPop = PolicePop = FireStPop = StadiumPop = CoalPop = NuclearPop = PortPop = APortPop = 0;
    PowerStackN = 0;
    memset(FireStMap, 0, sizeof FireStMap);
    memset(PoliceMap, 0, sizeof PoliceMap);
}

static void save_misc(void) {
    MiscHis[1] = (int16_t)EMarket; MiscHis[2] = (int16_t)ResPop; MiscHis[3] = (int16_t)ComPop; MiscHis[4] = (int16_t)IndPop;
    MiscHis[5] = (int16_t)RValve; MiscHis[6] = (int16_t)CValve; MiscHis[7] = (int16_t)IValve;
    MiscHis[10] = (int16_t)CrimeRamp; MiscHis[11] = (int16_t)PolluteRamp;
    MiscHis[12] = (int16_t)LVAverage; MiscHis[13] = (int16_t)CrimeAverage; MiscHis[14] = (int16_t)PolluteAverage;
    MiscHis[15] = (int16_t)GameLevel; MiscHis[16] = (int16_t)CityClass; MiscHis[17] = (int16_t)CityScore;
}
static void move_valve(int *v, float d, int lim) {
    if (d > 0 && *v < lim) *v = (int)(*v + d);
    if (d < 0 && *v > -lim) *v = (int)(*v + d);
    if (*v > lim) *v = lim;
    if (*v < -lim) *v = -lim;
}
void SetValves(void) {
    static const int TaxTable[21] = {200,150,120,100,80,50,30,0,-10,-40,-100,-150,-200,-250,-300,-350,-400,-450,-500,-550,-600};
    static const float level[3] = {1.2f, 1.1f, 0.98f};
    save_misc();
    float norm = (float)(ResPop / 8);
    LastTotalPop = TotalPop;
    TotalPop = (int)(norm + ComPop + IndPop);
    float jobs = (float)(ComHis[1] + IndHis[1]);
    float employment = norm != 0 ? (float)(jobs / norm) : 1.0f;
    float migration = (float)((employment - 1.0) * norm);
    float births = (float)(norm * 0.02);
    float pjres = norm + migration + births;
    float labor = jobs != 0 ? (float)(ResHis[1] / jobs) : 1.0f;
    if (labor > 1.3) labor = 1.3f;
    if (labor < 0) labor = 0;
    float market = (float)(((double)norm + ComPop + IndPop) / 3.7);
    float pjcom = market * labor;
    float pjind = IndPop * labor * level[GameLevel];
    if (pjind < 5.0) pjind = 5.0f;
    float r = norm != 0 ? pjres / norm : 1.3f;
    float c = ComPop ? pjcom / ComPop : pjcom;
    float i = IndPop ? pjind / IndPop : pjind;
    if (r > 2) r = 2;
    if (c > 2) c = 2;
    if (i > 2) i = 2;
    int t = TaxRate + GameLevel;
    if (t > 20) t = 20;
    move_valve(&RValve, (float)(r * 600.0 + TaxTable[t] - 600.0), 2000);
    move_valve(&CValve, (float)(c * 600.0 + TaxTable[t] - 600.0), 1500);
    move_valve(&IValve, (float)(i * 600.0 + TaxTable[t] - 600.0), 1500);
    if (ResCap && RValve > 0) RValve = 0;
    if (ComCap && CValve > 0) CValve = 0;
    if (IndCap && IValve > 0) IValve = 0;
}

static void DecROGMem(void) {
    for (int x = 0; x < SX; x++) for (int y = 0; y < SY; y++) {
        int16_t *p = &RateOGMem[x][y], z = *p;
        if (z > 0) { --*p; if (z > 200) *p = 200; }
        else if (z < 0) { ++*p; if (z < -200) *p = -200; }
    }
}

static bool collect_tax_begin(void) {                   /* true = the budget must run first */
    static const float rl[3] = {0.7f, 0.9f, 1.2f}, fl[3] = {1.4f, 1.2f, 0.8f};
    if (GameMode & (NEWCITY | LOADEDCITY)) { BudgetPending = false; return false; }
    CashFlow = 0;
    if (BudgetPending) return false;
    int avg = TaxAccum / 48;
    TaxAccum = 0;
    PoliceFund = PolicePop * 100;
    FireFund = FireStPop * 100;
    RoadFund = (int32_t)((double)(RoadTotal + RailTotal * 2) * rl[GameLevel]);
    TaxFund = (int32_t)((double)((int32_t)TotalPop * LVAverage / 120) * avg * fl[GameLevel]);
    if (TotalPop) { BudgetPending = true; return true; }
    PoliceEffect = FireEffect = 1000;
    return false;
}
static void collect_tax_end(void) {
    CashFlow = (int16_t)(TaxFund - PoliceFund - FireFund - RoadFund);
    RoadEffect   = RoadFund   ? (int)((double)RoadSpend / RoadFund * 33.0) : 32;      /* 33 in the EXE (DS:5df6) */
    PoliceEffect = PoliceFund ? (int)((double)PoliceSpend / PoliceFund * 1000.0) : 1000;
    FireEffect   = FireFund   ? (int)((double)FireSpend / FireFund * 1000.0) : 1000;
}

/* ---- new / loaded city ---- */
static void InitScenario(void) {
    static const int dw[9] = {0, 2, 10, 5, 20, 3, 5, 5, 240}, sw[9] = {0, 1440, 240, 240, 480, 240, 480, 240, 480};
    if (ScenarioNum < 0 || ScenarioNum > 8) ScenarioNum = 0;
    DisasterEvent = ScenarioID = ScenarioNum;
    if (ScenarioNum) { DisasterWait = dw[ScenarioNum]; ScoreWait = sw[ScenarioNum]; }
}
static void init_eval_vars(void) {
    EvalInit();
    PoliceEffect = FireEffect = 1000;
    BudgetPending = false;
    TaxFund = 0;
    if (GameLevel < 0 || GameLevel > 2) GameLevel = 0;
}
static void InitSimNew(void) {
    init_eval_vars();
    memset(ResHis, 0, sizeof ResHis); memset(ComHis, 0, sizeof ComHis); memset(IndHis, 0, sizeof IndHis);
    memset(CrimeHis, 0, sizeof CrimeHis); memset(PollutionHis, 0, sizeof PollutionHis);
    for (int i = 0; i < 240; i++) MoneyHis[i] = 128;
    CrimeRamp = PolluteRamp = TotalPop = RValve = CValve = IValve = 0;
    ResCap = ComCap = IndCap = false;
    EMarket = 6.0f;
    DisasterEvent = ScenarioID = 0;
    PowerStackN = 0;
    DoPowerScan();
    GameMode &= ~NEWCITY;
}
static void InitSimLoad(void) {
    EMarket = MiscHis[1];
    ResPop = MiscHis[2]; ComPop = MiscHis[3]; IndPop = MiscHis[4];
    RValve = MiscHis[5]; CValve = MiscHis[6]; IValve = MiscHis[7];
    CrimeRamp = MiscHis[10]; PolluteRamp = MiscHis[11];
    LVAverage = MiscHis[12]; CrimeAverage = MiscHis[13]; PolluteAverage = MiscHis[14];
    GameLevel = MiscHis[15];
    if (EMarket == 0) EMarket = 4.0f;
    init_eval_vars();
    CityClass = MiscHis[16]; CityScore = MiscHis[17];
    if (CityClass < 0 || CityClass > 5) CityClass = 0;
    if (CityScore < 1 || CityScore > 999) CityScore = 500;
    ResCap = ComCap = IndCap = false;
    TaxAccum = (int)(CityTime % 48) * 7;
    memset(PowerMap, 0xFF, sizeof PowerMap);
    DoAllZonePower();
    InitScenario();
    FireEffect = PoliceEffect = 1000;
    GameMode &= ~LOADEDCITY;
}

static int cnt, phase;
void sim_restart(void) { cnt = 1025; phase = 0; }
int sim_delay_ms(void) {
    int s = SimSpeed > 4 ? 4 : SimSpeed;
    /* (4 - speed) * 18 BIOS ticks. "Fastest" was limited only by the CPU; hold it to 10 ticks a second. */
    return s == 4 ? 100 : (4 - s) * 18 * 55;
}
int sim_step(bool timer_elapsed) {
    static const int pw[5] = {1,1,1,1,5}, pt[5] = {1,1,1,3,17}, cr[5] = {1,1,1,4,18}, pd[5] = {1,1,1,5,19}, fi[5] = {1,1,1,6,20};
    switch (phase) {
    case 0:
        if (++cnt > 1023) cnt = 0;
        if (GameMode & (NEWCITY | LOADEDCITY)) {
            if (GameMode & NEWCITY) InitSimNew();
            if (GameMode & LOADEDCITY) InitSimLoad();
            SetValves(); ClearCensus(); MapScan(); DoPowerScan();
            PTLScan(); CrimeScan(); PopDenScan(); FireAnalysis();
            TotalPop = 1;
            CityEvaluation();
            cnt = 0;
        }
        CityTime++;
        TaxAccum += TaxRate;
        if (!(cnt % 2)) SetValves();
        ClearCensus();
        MapScan();
        if (!(CityTime % 4)) TakeCensus();
        if (!(CityTime % 48)) {
            Take2Census();
            phase = 1;
            if (collect_tax_begin()) return WAIT_BUDGET;
            CityEvaluation();
        }
        phase = 2;
        break;
    case 1:
        if (BudgetPending) return WAIT_BUDGET;
        collect_tax_end();
        CityEvaluation();
        phase = 2;
        break;
    }
    if (phase == 2) {
        if (!(cnt % 5)) DecROGMem();
        DecTrafficMem();
        SendMessages();
        phase = 3;
    }
    if (phase == 3) {
        if (!SimSpeed || !timer_elapsed) return WAIT_TIMER;
        int s = SimSpeed % 5;
        if (!(cnt % pw[s])) DoPowerScan();
        if (!(cnt % pt[s])) PTLScan();
        if (!(cnt % cr[s])) CrimeScan();
        if (!(cnt % pd[s])) PopDenScan();
        if (!(cnt % fi[s])) FireAnalysis();
        phase = 4;
        if (!DoDisasters()) return WAIT_BOMB;
    } else if (phase == 4 && !DoDisastersResume()) return WAIT_BOMB;
    phase = 0;
    return WAIT_NONE;
}
