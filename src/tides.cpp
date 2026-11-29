/*
 * Copyright (C) 2026 Manuel - EA7JRS
 * SPDX-License-Identifier: GPL-3.0-or-later
 */
#include "tides.h"
#include "ephem.h"
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <cstring>

namespace tide {

const char* sourceName(Source s) {
    switch (s) {
        case Source::Ihm: return "IHM";
        case Source::Harmonic: return "HARM";
        case Source::OpenMeteo: return "OPEN-METEO";
        default: return "";
    }
}

// ------------------------------------------------------------------ curva
bool heightAt(const Curve& c, int64_t t, float& h) {
    if (!c.ok() || t < c.t0 || t > c.end()) return false;
    const double x = (double)(t - c.t0) / c.step;
    const int n = (int)c.h.size();
    int i = (int)x;
    if (i >= n - 1) { h = c.h[n - 1]; return true; }
    const double f = x - i;
    const float p0 = c.h[i > 0 ? i - 1 : 0], p1 = c.h[i], p2 = c.h[i + 1], p3 = c.h[i + 2 < n ? i + 2 : n - 1];
    h = (float)(p1 + 0.5 * f * (p2 - p0 + f * (2 * p0 - 5 * p1 + 4 * p2 - p3 + f * (3 * (p1 - p2) + p3 - p0))));
    return true;
}

int trend(const Curve& c, int64_t t) {
    float a, b;
    const int d = c.step / 6 > 60 ? c.step / 6 : 60;
    if (!heightAt(c, t - d, a) || !heightAt(c, t + d, b)) {
        if (!heightAt(c, t, a) || !heightAt(c, t + 2 * d, b)) { if (!heightAt(c, t - 2 * d, a) || !heightAt(c, t, b)) return 0; }
    }
    return b > a + 1e-4f ? 1 : b < a - 1e-4f ? -1 : 0;
}

std::vector<Extreme> extremes(const Curve& c, int64_t from, int64_t to) {
    std::vector<Extreme> out;
    const int n = (int)c.h.size();
    for (int i = 1; i < n - 1; i++) {
        const float a = c.h[i - 1], b = c.h[i], d = c.h[i + 1];
        const bool hi = b >= a && b > d, lo = b <= a && b < d;
        if (!hi && !lo) continue;
        // vertice de la parabola por las tres muestras
        const double den = a - 2.0 * b + d;
        double off = den != 0 ? 0.5 * (a - d) / den : 0;
        if (off > 1) off = 1;
        if (off < -1) off = -1;
        Extreme e;
        e.t = c.t0 + (int64_t)std::llround((i + off) * c.step);
        e.h = (float)(b - 0.25 * (a - d) * off);
        e.high = hi;
        if (e.t < from || e.t > to) continue;
        if (!out.empty() && out.back().high == e.high && e.t - out.back().t < 3 * 3600) {      // meseta partida: el mejor
            if ((e.high && e.h > out.back().h) || (!e.high && e.h < out.back().h)) out.back() = e;
            continue;
        }
        out.push_back(e);
    }
    return out;
}

// ------------------------------------------------------------------ Open-Meteo
std::string openMeteoUrl(double lat, double lon, int days) {
    char b[200];
    snprintf(b, sizeof b, "https://marine-api.open-meteo.com/v1/marine?latitude=%.3f&longitude=%.3f&hourly=sea_level_height_msl"
             "&timeformat=unixtime&timezone=GMT&past_days=1&forecast_days=%d", lat, lon, days);
    return b;
}

// Lector minimo: numeros de la matriz que sigue a "clave":[  (null = hueco)
static bool numbers(const char* js, const char* key, std::vector<double>& out, std::vector<bool>* nulls = nullptr) {
    char k[48];
    snprintf(k, sizeof k, "\"%s\"", key);
    const char* p = strstr(js, k);
    if (!p) return false;
    p = strchr(p + strlen(k), '[');
    if (!p) return false;
    p++;
    out.clear();
    if (nulls) nulls->clear();
    while (*p) {
        while (*p == ' ' || *p == ',' || *p == '\n' || *p == '\r' || *p == '\t') p++;
        if (*p == ']') return true;
        if (!strncmp(p, "null", 4)) { out.push_back(0); if (nulls) nulls->push_back(true); p += 4; continue; }
        char* e;
        const double v = strtod(p, &e);
        if (e == p) return false;
        out.push_back(v);
        if (nulls) nulls->push_back(false);
        p = e;
    }
    return false;
}
static bool number(const char* js, const char* key, double& v) {
    char k[48];
    snprintf(k, sizeof k, "\"%s\":", key);
    const char* p = strstr(js, k);
    if (!p) return false;
    char* e;
    v = strtod(p + strlen(k), &e);
    return e != p + strlen(k);
}

bool parseOpenMeteo(const char* js, Curve& c) {
    if (!js) return false;
    std::vector<double> t, h;
    std::vector<bool> nul;
    const char* hourly = strstr(js, "\"hourly\"");
    if (!hourly || !numbers(hourly, "time", t) || !numbers(hourly, "sea_level_height_msl", h, &nul)) return false;
    if (t.size() != h.size() || t.size() < 3) return false;
    // sin huecos al principio ni al final (el modelo no llega a esa celda: todo null)
    size_t a = 0, b = h.size();
    while (a < b && nul[a]) a++;
    while (b > a && nul[b - 1]) b--;
    if (b - a < 3) return false;
    Curve r;
    r.src = Source::OpenMeteo;
    r.t0 = (int64_t)t[a];
    r.step = (int)(t[a + 1] - t[a]);
    if (r.step <= 0) return false;
    for (size_t i = a; i < b; i++) r.h.push_back(nul[i] ? r.h.back() : (float)h[i]);
    number(js, "latitude", r.lat);
    number(js, "longitude", r.lon);
    char pl[40];
    snprintf(pl, sizeof pl, "%.2f%c %.2f%c", std::fabs(r.lat), r.lat < 0 ? 'S' : 'N', std::fabs(r.lon), r.lon < 0 ? 'W' : 'E');
    r.place = pl;
    c = r;
    return true;
}

// ------------------------------------------------------------------ calculo armonico
namespace {
constexpr double D2R = M_PI / 180.0;

// Numeros de Doodson (tau, s, h, p, N', p1) y fase extra en grados; nodal: tipo de correccion
enum Nodal : uint8_t { NONE, M2N, K1N, O1N, K2N, MFN, MMN, J1N, OO1N };
struct Def { const char* name; int8_t d[6]; int16_t ph; Nodal f; };
const Def BASE[] = {
    {"SA", {0, 0, 1, 0, 0, 0}, 0, NONE},      {"SSA", {0, 0, 2, 0, 0, 0}, 0, NONE},     {"MM", {0, 1, 0, -1, 0, 0}, 0, MMN},
    {"MSF", {0, 2, -2, 0, 0, 0}, 0, M2N},     {"MF", {0, 2, 0, 0, 0, 0}, 0, MFN},
    {"2Q1", {1, -3, 0, 2, 0, 0}, -90, O1N},   {"SIG1", {1, -3, 2, 0, 0, 0}, -90, O1N},  {"Q1", {1, -2, 0, 1, 0, 0}, -90, O1N},
    {"RHO1", {1, -2, 2, -1, 0, 0}, -90, O1N}, {"O1", {1, -1, 0, 0, 0, 0}, -90, O1N},    {"M1", {1, 0, 0, 1, 0, 0}, 90, O1N},
    {"NO1", {1, 0, 0, 1, 0, 0}, 90, O1N},     {"PI1", {1, 1, -3, 0, 0, 1}, -90, NONE},  {"P1", {1, 1, -2, 0, 0, 0}, -90, NONE},
    {"S1", {1, 1, -1, 0, 0, 0}, 180, NONE},   {"K1", {1, 1, 0, 0, 0, 0}, 90, K1N},      {"PSI1", {1, 1, 1, 0, 0, -1}, 90, NONE},
    {"PHI1", {1, 1, 2, 0, 0, 0}, 90, NONE},   {"J1", {1, 2, 0, -1, 0, 0}, 90, J1N},     {"OO1", {1, 3, 0, 0, 0, 0}, 90, OO1N},
    {"EPS2", {2, -3, 2, 1, 0, 0}, 0, M2N},    {"2N2", {2, -2, 0, 2, 0, 0}, 0, M2N},     {"MU2", {2, -2, 2, 0, 0, 0}, 0, M2N},
    {"N2", {2, -1, 0, 1, 0, 0}, 0, M2N},      {"NU2", {2, -1, 2, -1, 0, 0}, 0, M2N},    {"M2", {2, 0, 0, 0, 0, 0}, 0, M2N},
    {"LAM2", {2, 1, -2, 1, 0, 0}, 180, M2N},  {"L2", {2, 1, 0, -1, 0, 0}, 180, M2N},    {"T2", {2, 2, -3, 0, 0, 1}, 0, NONE},
    {"S2", {2, 2, -2, 0, 0, 0}, 0, NONE},     {"R2", {2, 2, -1, 0, 0, -1}, 180, NONE},  {"K2", {2, 2, 0, 0, 0, 0}, 0, K2N},
    {"M3", {3, 0, 0, 0, 0, 0}, 180, NONE},
};
// Componentes de aguas someras: suma de dos o tres de las de arriba
struct Comp { const char* name; const char* a; const char* b; const char* c; };
const Comp COMP[] = {
    {"MK3", "M2", "K1", nullptr},  {"SK3", "S2", "K1", nullptr},  {"MN4", "M2", "N2", nullptr},  {"M4", "M2", "M2", nullptr},
    {"SN4", "S2", "N2", nullptr},  {"MS4", "M2", "S2", nullptr},  {"MK4", "M2", "K2", nullptr},  {"S4", "S2", "S2", nullptr},
    {"SK4", "S2", "K2", nullptr},  {"2MN6", "M2", "M2", "N2"},    {"M6", "M2", "M2", "M2"},      {"MSN6", "M2", "S2", "N2"},
    {"2MS6", "M2", "M2", "S2"},    {"2MK6", "M2", "M2", "K2"},    {"2SM6", "S2", "S2", "M2"},    {"MSK6", "M2", "S2", "K2"},
    {"M8", "M4", "M4", nullptr},
};

const Def* base(const char* n) {
    for (const Def& d : BASE) if (!strcmp(d.name, n)) return &d;
    return nullptr;
}

// Velocidades (grados por hora) de tau, s, h, p, N', p1
const double SPEED[6] = {14.4920521, 0.5490165, 0.0410686, 0.0046418, 0.0022064, 0.0000020};

struct Arg { double v, speed, f, u; bool ok; };

void nodal(Nodal k, double N, double& f, double& u) {
    const double c1 = std::cos(N * D2R), c2 = std::cos(2 * N * D2R), c3 = std::cos(3 * N * D2R);
    const double s1 = std::sin(N * D2R), s2 = std::sin(2 * N * D2R), s3 = std::sin(3 * N * D2R);
    switch (k) {
        case M2N: f = 1.0004 - 0.0373 * c1 + 0.0002 * c2; u = -2.14 * s1; break;
        case K1N: f = 1.0060 + 0.1150 * c1 - 0.0088 * c2 + 0.0006 * c3; u = -8.86 * s1 + 0.68 * s2 - 0.07 * s3; break;
        case O1N: f = 1.0089 + 0.1871 * c1 - 0.0147 * c2 + 0.0014 * c3; u = 10.80 * s1 - 1.34 * s2 + 0.19 * s3; break;
        case K2N: f = 1.0241 + 0.2863 * c1 + 0.0083 * c2 - 0.0015 * c3; u = -17.74 * s1 + 0.68 * s2 - 0.04 * s3; break;
        case MFN: f = 1.0429 + 0.4135 * c1 - 0.004 * c2; u = -23.74 * s1 + 2.68 * s2 - 0.38 * s3; break;
        case MMN: f = 1.0 - 0.1300 * c1 + 0.0013 * c2; u = 0; break;
        case J1N: f = 1.1029 + 0.1676 * c1 - 0.0170 * c2 + 0.0016 * c3; u = -12.94 * s1 + 1.34 * s2 - 0.19 * s3; break;
        case OO1N: f = 1.1027 + 0.6504 * c1 + 0.0317 * c2 - 0.0014 * c3; u = -36.68 * s1 + 4.02 * s2 - 0.57 * s3; break;
        default: f = 1; u = 0; break;
    }
}

Arg argOf(const char* name, double tau, const double a[6]) {
    Arg r{0, 0, 1, 0, false};
    if (const Def* d = base(name)) {
        r.v = d->ph;
        for (int k = 0; k < 6; k++) { r.v += d->d[k] * (k == 0 ? tau : a[k]); r.speed += d->d[k] * SPEED[k]; }
        nodal(d->f, -a[4], r.f, r.u);                               // a[4] = N' = -N
        r.ok = true;
        return r;
    }
    for (const Comp& c : COMP) {
        if (strcmp(c.name, name)) continue;
        const char* parts[3] = {c.a, c.b, c.c};
        r.ok = true;
        for (const char* p : parts) {
            if (!p) continue;
            const Arg x = argOf(p, tau, a);
            if (!x.ok) return Arg{0, 0, 1, 0, false};
            r.v += x.v; r.speed += x.speed; r.f *= x.f; r.u += x.u;
        }
        return r;
    }
    return r;
}

void args(int64_t t, double& tau, double a[6]) {
    double s, h, p, N, p1;
    astroArgs(t, s, h, p, N, p1);
    const double ut = (double)(((t % 86400) + 86400) % 86400) / 3600.0;
    tau = 15.0 * ut + 180.0 + h - s;                                // tiempo lunar medio en Greenwich
    a[0] = tau; a[1] = s; a[2] = h; a[3] = p; a[4] = -N; a[5] = p1;
}
}  // namespace

void astroArgs(int64_t t, double& s, double& h, double& p, double& N, double& p1) {
    const double T = ((double)t / 86400.0 + 2440587.5 - 2451545.0) / 36525.0;   // siglos julianos desde J2000
    auto w = [](double d) { d = std::fmod(d, 360.0); return d < 0 ? d + 360.0 : d; };
    s = w(218.3164477 + 481267.88123421 * T - 0.0015786 * T * T);
    h = w(280.46646 + 36000.76983 * T + 0.0003032 * T * T);
    p = w(83.3532465 + 4069.0137287 * T - 0.0103200 * T * T);
    N = w(125.04452 - 1934.136261 * T + 0.0020708 * T * T);
    p1 = w(282.93735 + 1.71946 * T + 0.00046 * T * T);
}

double speedDegH(const char* name) {
    double tau, a[6];
    args(0, tau, a);
    const Arg r = argOf(name, tau, a);
    return r.ok ? r.speed : -1;
}

double predict(const Station& st, int64_t t, int* unknown) {
    double tau, a[6];
    args(t, tau, a);
    double z = st.z0;
    int bad = 0;
    for (int i = 0; i < st.n; i++) {
        const Arg r = argOf(st.c[i].name, tau, a);
        if (!r.ok) { bad++; continue; }
        z += r.f * st.c[i].amp * std::cos((r.v + r.u - st.c[i].phase) * D2R);
    }
    if (unknown) *unknown = bad;
    return z;
}

Curve predictCurve(const Station& s, int64_t t0, int hours, int stepS) {
    Curve c;
    c.src = Source::Harmonic;
    c.place = s.name;
    c.lat = s.lat; c.lon = s.lon;
    c.t0 = t0;
    c.step = stepS;
    for (int64_t t = t0; t <= t0 + (int64_t)hours * 3600; t += stepS) c.h.push_back((float)predict(s, t));
    return c;
}

const Station* nearest(double lat, double lon, double maxKm, double& km, const Station* table, int n) {
    const Station* best = nullptr;
    km = 1e9;
    for (int i = 0; i < n; i++) {
        const double dl = (table[i].lat - lat) * D2R, dn = (table[i].lon - lon) * D2R;
        const double a = std::sin(dl / 2) * std::sin(dl / 2) + std::cos(lat * D2R) * std::cos(table[i].lat * D2R) * std::sin(dn / 2) * std::sin(dn / 2);
        const double d = 6371.0 * 2 * std::atan2(std::sqrt(a), std::sqrt(1 - a));
        if (d < km) { km = d; best = &table[i]; }
    }
    return best && km <= maxKm ? best : nullptr;
}

int coefficient(int64_t t) { return (int)std::lround(plotter::tideForceIndex((double)t / 86400.0 + 2440587.5)); }
const char* coefficientName(int c) { return c >= 90 ? "spring" : c <= 55 ? "neap" : ""; }

}  // namespace tide
