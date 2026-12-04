/* Census, evaluation and advice messages (simulation.md sections 10-12). */
#include "sim.h"
#include <string.h>

static int16_t clamp255(int v) { return (int16_t)(v < 0 ? 0 : v > 255 ? 255 : v); }
static int need(int pop, int have) { return pop > have ? 1 : pop < have ? -1 : 0; }
static void shift(int16_t *h, int lo, int hi) { for (int i = hi; i >= lo; i--) h[i + 1] = h[i]; }
void TakeCensus(void) {
    int16_t *all[6] = {ResHis, ComHis, IndHis, CrimeHis, PollutionHis, MoneyHis};
    for (int i = 0; i < 6; i++) shift(all[i], 0, 118);
    ResHis[0] = (int16_t)(ResPop / 8); ComHis[0] = (int16_t)ComPop; IndHis[0] = (int16_t)IndPop;
    CrimeRamp += (CrimeAverage - CrimeRamp) / 4;
    PolluteRamp += (PolluteAverage - PolluteRamp) / 4;
    CrimeHis[0] = (int16_t)(CrimeRamp > 255 ? 255 : CrimeRamp);
    PollutionHis[0] = (int16_t)(PolluteRamp > 255 ? 255 : PolluteRamp);
    MoneyHis[0] = clamp255(CashFlow / 20 + 128);
    NeedHosp = need(ResPop >> 8, HospPop);
    NeedChurch = need(ResPop >> 8, ChurchPop);
}
void Take2Census(void) {
    int16_t *all[6] = {ResHis, ComHis, IndHis, CrimeHis, PollutionHis, MoneyHis};
    for (int i = 0; i < 6; i++) shift(all[i], 120, 238);
    ResHis[120] = (int16_t)(ResPop / 8); ComHis[120] = (int16_t)ComPop; IndHis[120] = (int16_t)IndPop;
    CrimeHis[120] = CrimeHis[0]; PollutionHis[120] = PollutionHis[0]; MoneyHis[120] = MoneyHis[0];
}

void EvalInit(void) {
    CityYes = CityNo = 0; CityPop = DeltaCityPop = CityAssValue = 0;
    CityClass = 0; CityScore = 500; DeltaCityScore = 0;
    memset(ProblemVotes, 0, sizeof ProblemVotes);
    memset(ProblemOrder, 0, sizeof ProblemOrder);
}
static int32_t count_pop(void) { return (ResPop + 8 * (int32_t)(ComPop + IndPop)) * 20; }
static int average_trf(void) {
    long t = 0; int n = 1;
    for (int x = 0; x < HX; x++) for (int y = 0; y < HY; y++) if (LandValueMem[x][y]) { t += TrfDensity[x][y]; n++; }
    return TrafficAverage = (int)((double)(t / n) * 2.4);
}
static void problems(void) {
    memset(ProblemTable, 0, sizeof ProblemTable);
    ProblemTable[0] = CrimeAverage;
    ProblemTable[1] = PolluteAverage;
    ProblemTable[2] = (int)(LVAverage * 0.7);
    ProblemTable[3] = TaxRate * 10;
    ProblemTable[4] = average_trf();
    int b = (ComPop + IndPop) * 8;
    if (b) { float r = (float)((double)ResPop / b); int u = (int)(r * 255.0 - 255.0); ProblemTable[5] = u > 255 ? 255 : u; }
    ProblemTable[6] = FireCnt * 5 > 255 ? 255 : FireCnt * 5;
    memset(ProblemVotes, 0, sizeof ProblemVotes);
    for (int votes = 0, z = 0, tries = 0; votes < 100 && tries < 600; tries++) {
        if (Rand(300) < ProblemTable[z]) { ProblemVotes[z]++; votes++; }
        if (++z > 9) z = 0;                             /* BUG kept: wraps after 10, not 7 */
    }
    bool taken[10] = {false};
    for (int i = 0; i < 4; i++) {
        int best = 0, which = 7;
        for (int z = 0; z < 7; z++) if (ProblemVotes[z] > best && !taken[z]) { best = ProblemVotes[z]; which = z; }
        ProblemOrder[i] = which;
        taken[which] = true;
        if (which == 7) ProblemTable[7] = 0;
    }
}
static void score(void) {
    int old = CityScore, x = 0;
    for (int i = 0; i < 7; i++) x += ProblemTable[i];
    x /= 3;
    if (x > 256) x = 256;
    int z = (256 - x) * 4;
    if (z > 1000) z = 1000;
    if (z < 0) z = 0;
    if (ResCap) z = (int)(z * 0.85);
    if (ComCap) z = (int)(z * 0.85);
    if (IndCap) z = (int)(z * 0.85);
    if (RoadEffect < 32) z -= 32 - RoadEffect;
    if (PoliceEffect < 1000) z = (int)(z * (PoliceEffect / 10000.1 + 0.9));
    if (FireEffect < 1000) z = (int)(z * (FireEffect / 10000.1 + 0.9));
    if (RValve < -1000) z = (int)(z * 0.85);
    if (CValve < -1000) z = (int)(z * 0.85);
    if (IValve < -1000) z = (int)(z * 0.85);
    float sm = 1.0f;
    if (!CityPop || !DeltaCityPop || DeltaCityPop == CityPop) sm = 1.0f;
    else if (DeltaCityPop > 0) sm = (float)((double)DeltaCityPop / CityPop + 1.0);
    else sm = (float)((double)DeltaCityPop / (CityPop - DeltaCityPop) + 1.0);
    z = (int)(z * sm);
    if (z > 1000) z = 1000;
    if (z < 0) z = 0;
    CityScore = (CityScore + z) / 2;
    if (ZoneCnt) CityScore = (int)((int32_t)CityScore * PwrdZoneCnt / ZoneCnt);
    DeltaCityScore = CityScore - old;
}
void CityEvaluation(void) {
    static const int32_t lim[5] = {2000, 10000, 50000, 100000, 500000};
    if (!TotalPop) { EvalInit(); return; }
    CityAssValue = (RoadTotal * 5 + RailTotal * 10 + PolicePop * 1000 + FireStPop * 1000 + HospPop * 400 +
                    StadiumPop * 3000 + PortPop * 5000 + APortPop * 10000 + CoalPop * 3000 + NuclearPop * 6000) * 1000;
    int32_t old = CityPop;
    CityPop = count_pop();
    DeltaCityPop = CityPop - old;
    CityClass = 0;
    for (int i = 0; i < 5; i++) if (CityPop > lim[i]) CityClass++;
    problems();
    score();
    CityYes = CityNo = 0;
    for (int i = 0; i < 100; i++) { if (Rand(1000) < CityScore) CityYes++; else CityNo++; }
}

static void CheckGrowth(void) {
    static const int32_t lim[5] = {2000, 10000, 50000, 100000, 500000};
    if (CityTime & 3) return;
    int m = 0;
    int32_t p = count_pop();
    if (LastCityPop) for (int i = 0; i < 5; i++) if (LastCityPop < lim[i] && p >= lim[i]) m = 35 + i;
    if (m && m != LastCategory) { SendMes(-m); LastCategory = m; }
    LastCityPop = p;
}
static void scenario_score(int n) {
    bool win = false;
    switch (n) {
    case 1: case 2: case 3: win = CityClass >= 4; break;
    case 4: win = TrafficAverage < 80; break;
    case 5: case 7: case 8: win = CityScore > 500; break;
    case 6: win = CrimeAverage < 60; break;
    }
    SendMesForce(win ? -100 : -200);
}
void SendMessages(void) {
    if (ScenarioNum && ScenarioID && ScoreWait && !--ScoreWait) scenario_score(ScenarioID);
    CheckGrowth();
    TotalZPop = ResZPop + ComZPop + IndZPop;
    int plants = NuclearPop + CoalPop, z = (int)(CityTime & 63);
    for (;;) {
        switch (z) {
        case 1:  if (TotalZPop >> 2 >= ResZPop) { SendMes(1); return; } /* fall through */
        case 5:  if (TotalZPop >> 3 >= ComZPop) { SendMes(2); return; } /* fall through */
        case 10: if (TotalZPop >> 3 >= IndZPop) { SendMes(3); return; } /* fall through */
        case 14: if (TotalZPop > 10 && TotalZPop * 2 > RoadTotal) { SendMes(4); return; } /* fall through */
        case 18: if (TotalZPop > 50 && TotalZPop > RailTotal) { SendMes(5); return; } /* fall through */
        case 22: if (TotalZPop > 10 && !plants) { SendMes(6); return; } /* fall through */
        case 26: if (ResPop > 500 && !StadiumPop) { SendMes(7); ResCap = true; return; }
                 ResCap = false; /* fall through */
        case 28: if (IndPop > 70 && !PortPop) { SendMes(8); IndCap = true; return; }
                 IndCap = false; /* fall through */
        case 30: if (ComPop > 100 && !APortPop) { SendMes(9); ComCap = true; return; }
                 ComCap = false; /* fall through */
        case 35: if (PolluteAverage > 80) { SendMesOnce(-10); return; } /* fall through */
        case 42: if (CrimeAverage > 100 && TotalPop > 20) { SendMesOnce(-11); return; } /* fall through */
        case 45: if (TotalPop > 60 && !FireStPop) { SendMes(13); return; } /* fall through */
        case 48: if (TotalPop > 60 && !PolicePop) { SendMes(14); return; } /* fall through */
        case 51: if (TaxRate > 12) { SendMes(16); return; } /* fall through */
        case 54: if (RoadEffect < 20 && RoadTotal > 30) { SendMes(17); return; } /* fall through */
        case 57: if (FireEffect < 700 && TotalPop > 20) { SendMes(18); return; } /* fall through */
        case 60: if (PoliceEffect < 700 && TotalPop > 20) { SendMes(19); return; } /* fall through */
        case 63: if (TrafficAverage > 60) { SendMesOnce(-12); return; } /* fall through */
        default: break;
        }
        if (z == 1) { SendMes(-1); return; }            /* nothing to say: -1 blanks the advice line */
        z = 1;
    }
}
