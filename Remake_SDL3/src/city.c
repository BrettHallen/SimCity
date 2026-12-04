/* New city, load, save, budget (simulation.md 13, tools-budget-terrain.md 3 and 4). */
#include "sim.h"
#include <string.h>

void new_city(int level, uint16_t seed) {
    static const int32_t funds[3] = {20000, 10000, 5000};
    GameLevel = level < 0 || level > 2 ? 0 : level;
    rng_seed(seed);
    GenerateMap(seed);
    ClearSprites();
    TotalFunds = funds[GameLevel];
    RoadPercent = FirePercent = PolicePercent = 100;
    TaxRate = 7; TaxAccum = 0; CityTime = 0;
    RoadEffect = 32; PoliceEffect = FireEffect = 1000;
    ScenarioNum = ScenarioID = DisasterEvent = DisasterWait = ScoreWait = 0;
    AutoBudget = false; BudgetPending = false;
    FloodCnt = QuakeCounter = MenuDisaster = 0; QuakeShake = false;
    MessagePort = LastMessage = LastCategory = 0; LastCityPop = 0;
    memset(MiscHis, 0, sizeof MiscHis);
    memset(TrfDensity, 0, sizeof TrfDensity); memset(PollutionMem, 0, sizeof PollutionMem);
    memset(PopDensity, 0, sizeof PopDensity); memset(CrimeMem, 0, sizeof CrimeMem);
    memset(LandValueMem, 0, sizeof LandValueMem); memset(TerrainMem, 0, sizeof TerrainMem);
    memset(RateOGMem, 0, sizeof RateOGMem); memset(ComRate, 0, sizeof ComRate);
    memset(FireRate, 0, sizeof FireRate); memset(PoliceMapEffect, 0, sizeof PoliceMapEffect);
    memset(PowerMap, 0, sizeof PowerMap);
    GameMode = NEWCITY;
    CityChanged = false;
    sim_restart();
}

static int16_t *const his[6] = {ResHis, ComHis, IndHis, CrimeHis, PollutionHis, MoneyHis};
static int32_t long_at(int i) { return (int32_t)((uint32_t)(uint16_t)MiscHis[i] << 16 | (uint16_t)MiscHis[i + 1]); }
static void put_long(int i, int32_t v) { MiscHis[i] = (int16_t)((uint32_t)v >> 16); MiscHis[i + 1] = (int16_t)(v & 0xFFFF); }
static int percent_at(int i) {                          /* 16.16 fixed point */
    int32_t v = long_at(i);
    return v < 0 ? 0 : v / 655 > 100 ? 100 : (int)(v / 655);
}

bool city_load(const uint8_t *d, size_t n, int scenario) {
    if (n < CITY_FILE_SIZE - 128 || n > CITY_FILE_SIZE + 64) return false;    /* unpacked scenarios have 16 spare bytes */
    if (n >= CITY_FILE_SIZE) {
        size_t len = d[1] > 20 ? 20 : d[1];
        memcpy(CityName, d + 2, len); CityName[len] = 0;
        d += 128;
    }
    new_city(0, (uint16_t)(d[3121] * 251 + scenario * 77 + 1));
    for (int h = 0; h < 6; h++) for (int i = 0; i < 240; i++, d += 2) his[h][i] = (int16_t)(d[0] << 8 | d[1]);
    for (int i = 0; i < 120; i++, d += 2) MiscHis[i] = (int16_t)(d[0] << 8 | d[1]);
    for (int x = 0; x < WX; x++) for (int y = 0; y < WY; y++, d += 2) Map[x][y] = (uint16_t)(d[0] << 8 | d[1]);
    TotalFunds = long_at(50);
    CityTime = long_at(8);
    if (CityTime < 0) CityTime = 0;
    AutoBulldoze = MiscHis[52] != 0; AutoBudget = MiscHis[53] != 0;
    AutoGoto = MiscHis[54] != 0; SoundOn = MiscHis[55] != 0;
    TaxRate = MiscHis[56]; if (TaxRate < 0 || TaxRate > 20) TaxRate = 7;
    SimSpeed = MiscHis[57]; if (SimSpeed < 0 || SimSpeed > 3) SimSpeed = 1;
    if (MiscHis[58] || MiscHis[59] || MiscHis[60] || MiscHis[61] || MiscHis[62] || MiscHis[63]) {
        PolicePercent = percent_at(58); FirePercent = percent_at(60); RoadPercent = percent_at(62);
    }
    ScenarioNum = scenario;
    GameMode = LOADEDCITY;
    sim_restart();
    return true;
}

size_t city_save(uint8_t *d, size_t cap) {
    if (cap < CITY_FILE_SIZE) return 0;
    uint8_t *start = d;
    size_t len = strlen(CityName);
    if (len > 20) len = 20;
    memset(d, 0, 128);
    d[1] = (uint8_t)len; memcpy(d + 2, CityName, len);
    memcpy(d + 65, "CITYMCRP", 8);
    d += 128;
    put_long(8, CityTime); put_long(50, TotalFunds);
    MiscHis[52] = AutoBulldoze; MiscHis[53] = AutoBudget; MiscHis[54] = AutoGoto; MiscHis[55] = SoundOn;
    MiscHis[56] = (int16_t)TaxRate; MiscHis[57] = (int16_t)(SimSpeed > 3 ? 3 : SimSpeed);
    put_long(58, PolicePercent * 65536 / 100); put_long(60, FirePercent * 65536 / 100); put_long(62, RoadPercent * 65536 / 100);
    for (int h = 0; h < 6; h++) for (int i = 0; i < 240; i++) { *d++ = (uint8_t)((uint16_t)his[h][i] >> 8); *d++ = (uint8_t)his[h][i]; }
    for (int i = 0; i < 120; i++) { *d++ = (uint8_t)((uint16_t)MiscHis[i] >> 8); *d++ = (uint8_t)MiscHis[i]; }
    for (int x = 0; x < WX; x++) for (int y = 0; y < WY; y++) { *d++ = (uint8_t)(Map[x][y] >> 8); *d++ = (uint8_t)Map[x][y]; }
    CityChanged = false;
    return (size_t)(d - start);
}

/* ---- budget ---- */
void CalcSpend(void) {
    RoadSpend = RoadFund * RoadPercent / 100;
    FireSpend = FireFund * FirePercent / 100;
    PoliceSpend = PoliceFund * PolicePercent / 100;
    BudgetRequest = RoadSpend + FireSpend + PoliceSpend;
}
/* Pays roads first, then fire, then police. True when the budget window must open. */
bool budget_begin(bool from_menu) {
    CalcSpend();
    int32_t cash = TotalFunds + TaxFund;
    if (cash < BudgetRequest) {
        AutoBudget = false;
        if (cash < RoadSpend) { RoadSpend = cash; FireSpend = PoliceSpend = 0; }
        else {
            cash -= RoadSpend;
            if (cash < FireSpend) { FireSpend = cash; PoliceSpend = 0; }
            else { cash -= FireSpend; if (cash < PoliceSpend) PoliceSpend = cash; }
        }
        BudgetRequest = TotalFunds + TaxFund;
    }
    return !AutoBudget || from_menu || cash < BudgetRequest;
}
void budget_end(bool from_menu) {
    if (!from_menu) TotalFunds += TaxFund - BudgetRequest;
    BudgetPending = false;
}
void budget_adjust(int row, int delta) {
    if (row == 3) {
        TaxRate += delta;
        if (TaxRate < 0) TaxRate = 0;
        if (TaxRate > 20) TaxRate = 20;
        return;
    }
    int *pc[3] = {&FirePercent, &RoadPercent, &PolicePercent};
    int32_t fund[3] = {FireFund, RoadFund, PoliceFund}, *spend[3] = {&FireSpend, &RoadSpend, &PoliceSpend};
    int p = *pc[row] + delta;
    *pc[row] = p < 0 ? 0 : p > 100 ? 100 : p;
    *spend[row] = fund[row] * *pc[row] / 100;
    BudgetRequest = RoadSpend + FireSpend + PoliceSpend;
    int32_t cash = TotalFunds + TaxFund;
    if (BudgetRequest > cash) {
        *spend[row] -= BudgetRequest - cash;
        if (*spend[row] < 0) *spend[row] = 0;
        if (fund[row]) *pc[row] = (int)(*spend[row] * 100 / fund[row]);
        BudgetRequest = RoadSpend + FireSpend + PoliceSpend;
    }
}
bool fund_cheat(void) {
    QuakeCounter++;
    if (TotalFunds >= 80000) return false;
    TotalFunds += 10000;
    return true;
}
