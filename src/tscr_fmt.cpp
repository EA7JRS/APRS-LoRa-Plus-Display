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
    return p >= 0 && p < P_COUNT ? T[p] : "";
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

}  // namespace tf
