/*
 * Copyright (C) 2026 Manuel - EA7JRS
 * SPDX-License-Identifier: GPL-3.0-or-later
 */
#include "tscr_fmt.h"
#include "astro.h"
#include <cmath>
#include <cstdio>
#include <cstdlib>

namespace tf {

const char* pageTitle(int p) {
    static const char* const T[P_COUNT] = {
        "MAIN", "MESSAGES", "MORSE", "CW BEACON", "WSPR", "LR-FHSS", "DAPNET", "SATELLITE", "ROTOR", "LAST APRS", "STATIONS", "GPS",
        "COMPASS", "ALTIMETER", "TELEMETRY", "CLOCK", "LORA", "SYSTEM", "GROUP", "FM", "BCAST", "AIS", "SSDV", "RTTY"};
    if (p == P_WIND) return "WIND";
    if (p == P_RADAR) return "AIS RADAR";
    if (p == P_APRSRADAR) return "APRS RADAR";
    if (p == P_NAVTEX) return "NAVTEX";
    if (p == P_RADIO) return "RADIO";
    return p >= 0 && p < P_COUNT ? T[p] : "";
}

double aprsRange(double d) {
    static const double R[] = {1, 2, 5, 10, 20, 50, 100, 200, 500, 1000};
    for (double r : R) if (d * 1.1 <= r) return r;
    return 1000;
}
double radarRange(double nm) {
    static const double R[] = {0.75, 1.5, 3, 6, 12, 24, 48};
    for (double r : R) if (nm * 1.1 <= r) return r;
    return 48;
}

std::string locator(double lat, double lon, int chars) {
    if (lat < -90 || lat > 90 || lon < -180 || lon > 180) return "";
    double x = lon + 180.0, y = lat + 90.0;
    if (x >= 360.0) x = 359.9999999;
    if (y >= 180.0) y = 179.9999999;
    char b[12];
    int n = 0;
    b[n++] = (char)('A' + (int)(x / 20)); b[n++] = (char)('A' + (int)(y / 10));
    x = std::fmod(x, 20.0); y = std::fmod(y, 10.0);
    b[n++] = (char)('0' + (int)(x / 2)); b[n++] = (char)('0' + (int)y);
    x = std::fmod(x, 2.0) * 12.0; y = std::fmod(y, 1.0) * 24.0;          // subcuadros de 5' x 2,5'
    if (chars >= 6) { b[n++] = (char)('a' + (int)x); b[n++] = (char)('a' + (int)y); }
    x = std::fmod(x, 1.0) * 10.0; y = std::fmod(y, 1.0) * 10.0;
    if (chars >= 8) { b[n++] = (char)('0' + (int)x); b[n++] = (char)('0' + (int)y); }
    x = std::fmod(x, 1.0) * 24.0; y = std::fmod(y, 1.0) * 24.0;
    if (chars >= 10) { b[n++] = (char)('a' + (int)x); b[n++] = (char)('a' + (int)y); }
    b[n] = 0;
    return b;
}

const char* cardinal16(double deg) {
    static const char* const N[16] = {"N", "NNE", "NE", "ENE", "E", "ESE", "SE", "SSE", "S", "SSW", "SW", "WSW", "W", "WNW", "NW", "NNW"};
    return N[(int)((wrap360(deg) + 11.25) / 22.5) % 16];
}

double wrap360(double d) { d = std::fmod(d, 360.0); if (d < 0) d += 360.0; return d >= 360.0 ? d - 360.0 : d; }
double wrap180(double d) { d = wrap360(d); return d > 180.0 ? d - 360.0 : d; }

std::string age(int s) {
    char b[16];
    if (s < 0) return "-";
    if (s < 60) snprintf(b, sizeof b, "%ds", s);
    else if (s < 3600) snprintf(b, sizeof b, "%dm", s / 60);
    else if (s < 86400) snprintf(b, sizeof b, "%dh", s / 3600);
    else snprintf(b, sizeof b, "%dd", s / 86400);
    return b;
}

std::string duration(int s) {
    char b[16];
    if (s < 0) s = 0;
    if (s < 60) snprintf(b, sizeof b, "%ds", s);
    else if (s < 3600) snprintf(b, sizeof b, "%dm%02ds", s / 60, s % 60);
    else snprintf(b, sizeof b, "%dh%02dm", s / 3600, (s % 3600) / 60);
    return b;
}

std::string dist(double km, int u) {
    char b[16];
    if (km < 0) km = 0;
    if (u == U_IMPERIAL) {
        const double mi = km * 0.621371;
        if (mi < 0.19) snprintf(b, sizeof b, "%dft", (int)std::lround(km * 3280.84));
        else if (mi < 10) snprintf(b, sizeof b, "%.2fmi", mi);
        else if (mi < 100) snprintf(b, sizeof b, "%.1fmi", mi);
        else snprintf(b, sizeof b, "%.0fmi", mi);
    } else if (u == U_NAUTICAL) {
        const double nm = km * 0.539957;
        if (nm < 0.1) snprintf(b, sizeof b, "%dm", (int)std::lround(km * 1000));
        else if (nm < 10) snprintf(b, sizeof b, "%.2fnm", nm);
        else if (nm < 100) snprintf(b, sizeof b, "%.1fnm", nm);
        else snprintf(b, sizeof b, "%.0fnm", nm);
    } else {
        if (km < 1) snprintf(b, sizeof b, "%dm", (int)std::lround(km * 1000));
        else if (km < 10) snprintf(b, sizeof b, "%.2fkm", km);
        else if (km < 100) snprintf(b, sizeof b, "%.1fkm", km);
        else snprintf(b, sizeof b, "%.0fkm", km);
    }
    return b;
}

std::string speed(double kmh, int u) {
    char b[16];
    if (u == U_IMPERIAL) snprintf(b, sizeof b, "%.0fmph", kmh * 0.621371);
    else if (u == U_NAUTICAL) snprintf(b, sizeof b, "%.0fkn", kmh * 0.539957);
    else snprintf(b, sizeof b, "%.0fkm/h", kmh);
    return b;
}

double altValue(double m, int u) { return u == U_IMPERIAL ? m * 3.28084 : m; }
const char* altUnit(int u) { return u == U_IMPERIAL ? "ft" : "m"; }

std::string coord(double deg, bool lat, int f, int dd) {
    char b[48];
    const char h = lat ? (deg >= 0 ? 'N' : 'S') : (deg >= 0 ? 'E' : 'W');
    double v = std::fabs(deg);
    if (f == C_DMS) {
        int d = (int)v;
        double mf = (v - d) * 60.0;
        int mi = (int)mf;
        double s = (mf - mi) * 60.0;
        if (s >= 59.95) { s = 0; mi++; }
        if (mi >= 60) { mi = 0; d++; }
        snprintf(b, sizeof b, "%d\xC2\xB0%02d'%04.1f\"%c", d, mi, s, h);
    } else if (f == C_DDM) {
        int d = (int)v;
        double m = (v - d) * 60.0;
        if (m >= 59.9995) { m = 0; d++; }
        snprintf(b, sizeof b, "%d\xC2\xB0%06.3f'%c", d, m, h);
    } else {
        snprintf(b, sizeof b, "%.*f\xC2\xB0%c", dd, v, h);
    }
    return b;
}

std::string sMeter(int r) {
    char b[20];
    if (r >= -93) { if (r == -93) return "S9"; snprintf(b, sizeof b, "S9+%d", r + 93); return b; }
    int s = 9 + (int)std::floor((r + 93) / 6.0);
    if (s < 0) s = 0;
    snprintf(b, sizeof b, "S%d", s);
    return b;
}
int sUnits(int r) {
    if (r >= -93) return 9 + (r + 93) / 10;                         // por encima de S9: una unidad cada 10 dB (para las barras)
    int s = 9 + (int)std::floor((r + 93) / 6.0);
    return s < 0 ? 0 : s;
}

const char* hdopQuality(float h) {
    if (!(h > 0)) return "NONE";
    if (h <= 1) return "IDEAL";
    if (h <= 2) return "EXCEL";
    if (h <= 5) return "GOOD";
    if (h <= 10) return "MODER";
    if (h <= 20) return "FAIR";
    return "POOR";
}

float dewPoint(float t, float h) {
    if (h <= 0) return t;
    const float a = 17.62f, b = 243.12f, g = std::log(h / 100.0f) + a * t / (b + t);
    return b * g / (a - g);
}
float cloudBaseM(float t, float td) { const float s = t - td; return s < 0 ? 0 : s * 125.0f; }

static int64_t daysFromCivil(int y, int m, int d) {
    y -= m <= 2;
    const int64_t era = (y >= 0 ? y : y - 399) / 400;
    const unsigned yoe = (unsigned)(y - era * 400);
    const unsigned doy = (153 * (m + (m > 2 ? -3 : 9)) + 2) / 5 + d - 1;
    const unsigned doe = yoe * 365 + yoe / 4 - yoe / 100 + doy;
    return era * 146097 + (int64_t)doe - 719468;
}

void civil(int64_t t, int& y, int& mo, int& d, int& h, int& mi, int& s) {
    int64_t days = t / 86400, rem = t % 86400;
    if (rem < 0) { rem += 86400; days--; }
    h = (int)(rem / 3600); mi = (int)(rem % 3600 / 60); s = (int)(rem % 60);
    days += 719468;
    const int64_t era = (days >= 0 ? days : days - 146096) / 146097;
    const unsigned doe = (unsigned)(days - era * 146097);
    const unsigned yoe = (doe - doe / 1460 + doe / 36524 - doe / 146096) / 365;
    const unsigned doy = doe - (365 * yoe + yoe / 4 - yoe / 100);
    const unsigned mp = (5 * doy + 2) / 153;
    d = (int)(doy - (153 * mp + 2) / 5 + 1);
    mo = (int)(mp < 10 ? mp + 3 : mp - 9);
    y = (int)(yoe + era * 400 + (mo <= 2));
}

const char* weekday(int64_t t) {
    static const char* const W[7] = {"THU", "FRI", "SAT", "SUN", "MON", "TUE", "WED"};    // 1970-01-01 fue jueves
    int64_t d = t / 86400;
    if (t < 0 && t % 86400) d--;
    return W[((d % 7) + 7) % 7];
}

int64_t parseIsoUtc(const std::string& s) {
    int y, mo, d, h, mi, se = 0;
    if (sscanf(s.c_str(), "%d-%d-%dT%d:%d:%d", &y, &mo, &d, &h, &mi, &se) < 5 || y < 2000 || mo < 1 || mo > 12 || d < 1 || d > 31) return 0;
    return daysFromCivil(y, mo, d) * 86400 + h * 3600 + mi * 60 + se;
}

SunInfo sun(int64_t t, double lat, double lon) {
    SunInfo r;
    int y, mo, d;
    double utc;
    plotter::unixToUtc(t, y, mo, d, utc);
    double rise, set;
    r.ok = true;
    if (plotter::sunTimes(y, mo, d, lat, lon, -0.833, rise, set)) {
        r.riseMin = (int)std::lround(rise); r.setMin = (int)std::lround(set);
        r.dayLenMin = (int)std::lround(set - rise);
        if (r.dayLenMin < 0) r.dayLenMin += 1440;
    } else {
        double alt, az;
        plotter::sunPosition(y, mo, d, 12.0 - lon / 15.0, lat, lon, alt, az);   // al mediodia solar: si esta arriba, dia polar
        if (alt > 0) { r.polarDay = true; r.dayLenMin = 1440; } else r.polarNight = true;
    }
    if (plotter::sunTimes(y, mo, d, lat, lon, -6.0, rise, set)) { r.civilDawn = (int)std::lround(rise); r.civilDusk = (int)std::lround(set); }
    r.noonMin = (int)std::lround(plotter::solarNoonUtcMin(y, mo, d, lon));
    plotter::sunPosition(y, mo, d, utc, lat, lon, r.alt, r.az);
    return r;
}

MoonInfo moon(int64_t t, double lat, double lon) {
    MoonInfo r;
    int y, mo, d;
    double utc;
    plotter::unixToUtc(t, y, mo, d, utc);
    r.age = plotter::moonAgeDays(y, mo, d, utc);
    r.lit = plotter::moonIllumination(r.age);
    r.phase8 = plotter::moonPhase8(r.age);
    r.waxing = r.age < 29.530588853 / 2;
    plotter::moonPosition(y, mo, d, utc, lat, lon, r.alt, r.az, r.distKm);
    double rise = 0, set = 0;
    plotter::moonTimes(y, mo, d, lat, lon, rise, r.hasRise, set, r.hasSet);
    r.riseMin = (int)std::lround(rise); r.setMin = (int)std::lround(set);
    return r;
}

std::string hhmm(int m, int off) {
    m = ((m + off) % 1440 + 1440) % 1440;
    char b[8];
    snprintf(b, sizeof b, "%02d:%02d", m / 60, m % 60);
    return b;
}

// ------------------------------------------------------------------ HF (como el tracker)
const HfBand HF_BANDS[10] = {
    {"160m", 1.85f}, {"80m", 3.65f}, {"60m", 5.36f}, {"40m", 7.1f}, {"30m", 10.12f},
    {"20m", 14.15f}, {"17m", 18.1f}, {"15m", 21.2f}, {"12m", 24.93f}, {"10m", 28.5f}};

float hfSfiFromSsn(float r) { return r >= 0 ? 63.7f + 0.728f * r + 0.00089f * r * r : -1; }

float hfWindStorm(float bz, float ws) {
    if (bz > 900.0f || bz >= 0.0f) return 0.0f;
    const float v = ws > 0.0f ? ws : 400.0f;
    float st = -bz * v * 1e-3f;
    return st < 0 ? 0 : st > 9 ? 9 : st;
}
float hfEffectiveKp(float kp, float bz, float ws) { const float w = hfWindStorm(bz, ws); return w > kp ? w : kp; }

HfEstimate hfEstimate(float sfi, double el, double xray, float bz, float ws) {
    HfEstimate e;
    const double s = el > 0 ? std::sin(el * M_PI / 180.0) : 0;
    const double mufBase = 7.0 + (sfi - 65) * 0.06;
    e.muf = (float)(el > 0 ? mufBase + s * (12.0 + (sfi - 70) * 0.12) : std::fmax(4.5, mufBase * 0.85));
    const double lufBase = 1.5 + (sfi - 65) * 0.005;
    double luf = el > 0 ? lufBase + s * (2.0 + (sfi - 70) * 0.015) : std::fmax(1.0, lufBase * 0.7);
    double dAbs = 0;
    if (xray > 1e-4) dAbs = 8.0; else if (xray > 1e-5) dAbs = 4.0; else if (xray > 1e-6) dAbs = 1.5; else if (xray > 1e-7) dAbs = 0.5;
    luf += dAbs * std::pow(s, 0.75);
    const double storm = hfWindStorm(bz, ws);
    if (storm > 4.0) luf += 0.3 * (storm - 4.0);
    e.luf = (float)std::fmax(0.5, luf);
    return e;
}

HfState hfBandState(float mhz, const HfEstimate& e, float kp) {
    if (mhz < e.luf) return HF_ABSORBED;
    if (mhz > e.muf) return HF_SHUT;
    if (kp >= 4.5f) return HF_POOR;
    return mhz <= e.muf * 0.85f ? HF_OPEN : HF_FAIR;
}
const char* hfStateShort(HfState s) {
    switch (s) { case HF_OPEN: return "open"; case HF_FAIR: return "fair"; case HF_ABSORBED: return "abs"; case HF_POOR: return "poor"; default: return "shut"; }
}
double xrayFluxFromClass(const char* c) {
    if (!c || !c[0]) return 0;
    double base;
    switch (c[0] | 0x20) { case 'a': base = 1e-8; break; case 'b': base = 1e-7; break; case 'c': base = 1e-6; break; case 'm': base = 1e-5; break; case 'x': base = 1e-4; break; default: return 0; }
    const double v = atof(c + 1);
    return base * (v > 0 ? v : 1.0);
}

// ================================================================ bandas para el CAT
static const HamBand BANDS[] = {
    {"160m", 1810000, 2000000, 1840000},     {"80m", 3500000, 3800000, 3573000},      {"60m", 5351500, 5366500, 5357000},
    {"40m", 7000000, 7200000, 7074000},      {"30m", 10100000, 10150000, 10136000},   {"20m", 14000000, 14350000, 14074000},
    {"17m", 18068000, 18168000, 18100000},   {"15m", 21000000, 21450000, 21074000},   {"12m", 24890000, 24990000, 24915000},
    {"10m", 28000000, 29700000, 28074000},   {"6m", 50000000, 54000000, 50313000},    {"4m", 70000000, 70500000, 70154000},
    {"2m", 144000000, 146000000, 144174000}, {"70cm", 430000000, 440000000, 432174000},
};
int hamBandCount() { return (int)(sizeof BANDS / sizeof BANDS[0]); }
const HamBand& hamBand(int i) { return BANDS[i < 0 ? 0 : i >= hamBandCount() ? hamBandCount() - 1 : i]; }
int hamBandOf(uint64_t hz) {
    for (int i = 0; i < hamBandCount(); i++) if (hz >= BANDS[i].lo && hz <= BANDS[i].hi) return i;
    return -1;
}
std::string fmtRadioFreq(uint64_t hz) {
    char b[24];
    const unsigned long long mhz = hz / 1000000ULL, khz = (hz / 1000ULL) % 1000ULL, h = hz % 1000ULL;
    snprintf(b, sizeof b, "%llu.%03llu.%03llu", mhz, khz, h);
    return b;
}

}  // namespace tf
