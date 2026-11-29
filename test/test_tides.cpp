/*
 * Copyright (C) 2026 Manuel - EA7JRS
 * SPDX-License-Identifier: GPL-3.0-or-later
 */
// Prueba en el PC de las mareas (src/tides.cpp):
// g++ -std=c++17 -I src -I lib/plotter_core/src test/test_tides.cpp src/tides.cpp lib/plotter_core/src/{ephem,celnav,astro,geo}.cpp -o /tmp/td && /tmp/td
#include "tides.h"
#include "ephem.h"
#include <cmath>
#include <cstdio>
#include <cstring>
static int fails = 0, total = 0;
#define CHECK(c) do { total++; if (!(c)) { fails++; printf("FALLA %s:%d  %s\n", __FILE__, __LINE__, #c); } } while (0)
#define NEAR(a, b, tol) do { total++; if (std::fabs((double)(a) - (double)(b)) > (tol)) { fails++; printf("FALLA %s:%d  %s = %.6f, esperado %.6f\n", __FILE__, __LINE__, #a, (double)(a), (double)(b)); } } while (0)
int main() {
    using namespace tide;
    // velocidades de las componentes (grados / hora, tablas de Schureman / IHO)
    NEAR(speedDegH("M2"), 28.9841042, 2e-6); NEAR(speedDegH("S2"), 30.0, 2e-6); NEAR(speedDegH("N2"), 28.4397295, 2e-6);
    NEAR(speedDegH("K2"), 30.0821373, 2e-6); NEAR(speedDegH("K1"), 15.0410686, 2e-6); NEAR(speedDegH("O1"), 13.9430356, 2e-6);
    NEAR(speedDegH("P1"), 14.9589314, 2e-6); NEAR(speedDegH("Q1"), 13.3986609, 2e-6); NEAR(speedDegH("2N2"), 27.8953548, 2e-6);
    NEAR(speedDegH("MU2"), 27.9682084, 2e-6); NEAR(speedDegH("NU2"), 28.5125831, 2e-6); NEAR(speedDegH("L2"), 29.5284789, 2e-6);
    NEAR(speedDegH("T2"), 29.9589333, 2e-5); NEAR(speedDegH("M4"), 57.9682084, 4e-6); NEAR(speedDegH("MS4"), 58.9841042, 4e-6);
    NEAR(speedDegH("MN4"), 57.4238337, 4e-6); NEAR(speedDegH("M6"), 86.9523127, 6e-6); NEAR(speedDegH("MK3"), 44.0251729, 4e-6);
    NEAR(speedDegH("MF"), 1.0980331, 2e-6); NEAR(speedDegH("MM"), 0.5443747, 2e-6); NEAR(speedDegH("SSA"), 0.0821373, 2e-6);
    NEAR(speedDegH("SA"), 0.0410686, 2e-6); NEAR(speedDegH("MSF"), 1.0158958, 2e-6); NEAR(speedDegH("J1"), 15.5854433, 2e-6);
    CHECK(speedDegH("XX9") < 0);

    // solo M2: pleamares cada 12 h 25 min, de 1 m por el factor nodal (0,96 - 1,04)
    static const Constituent m2[] = {{"M2", 1.0f, 0.0f}};
    const Station only = {"test", 36.5, -6.3, 0.0f, m2, 1};
    const int64_t t0 = 1795996800;                                  // 2026-11-30 00:00 UTC
    Curve c = predictCurve(only, t0, 48, 600);
    std::vector<Extreme> ex = extremes(c, t0, t0 + 48 * 3600);
    CHECK(ex.size() >= 7);
    for (size_t i = 2; i < ex.size(); i++) NEAR((ex[i].t - ex[i - 2].t) / 60.0, 745.2, 2.0);
    for (const Extreme& e : ex) NEAR(std::fabs(e.h), 1.0, 0.045);
    for (size_t i = 1; i < ex.size(); i++) CHECK(ex[i].high != ex[i - 1].high);
    int unknown = -1;
    predict(only, t0, &unknown);
    CHECK(unknown == 0);

    // curva por horas: pleamar afinada con la parabola a menos de 6 min de la de la curva fina
    Curve hourly = predictCurve(only, t0, 48, 3600);
    std::vector<Extreme> eh = extremes(hourly, t0, t0 + 48 * 3600);
    CHECK(eh.size() == ex.size());
    for (size_t i = 0; i < eh.size() && i < ex.size(); i++) { NEAR((eh[i].t - ex[i].t) / 60.0, 0, 6); NEAR(eh[i].h, ex[i].h, 0.02); }
    float h0 = 0, h1 = 0;
    CHECK(heightAt(hourly, t0 + 1800, h0) && heightAt(c, t0 + 1800, h1));
    NEAR(h0, h1, 0.03);                                             // Catmull-Rom con 12 muestras por periodo
    CHECK(!heightAt(hourly, t0 - 10, h0) && trend(hourly, t0 - 100000) == 0);

    // M2 + S2 con la misma fase: vivas en la luna nueva y en la llena (comprueba los argumentos astronomicos)
    static const Constituent ms[] = {{"M2", 1.0f, 50.0f}, {"S2", 0.4f, 50.0f}};
    const Station sp = {"spring", 36.5, -6.3, 2.0f, ms, 2};
    int bestDay = -1;
    double best = 0;
    for (int d = 0; d < 16; d++) {
        Curve dc = predictCurve(sp, t0 + d * 86400, 24, 900);
        float mx = -9, mn = 9;
        for (float v : dc.h) { if (v > mx) mx = v; if (v < mn) mn = v; }
        if (mx - mn > best) { best = mx - mn; bestDay = d; }
    }
    const double jd0 = t0 / 86400.0 + 2440587.5;
    const double nm = plotter::nextMoonPhase(jd0, 0), fm = plotter::nextMoonPhase(jd0, 2);
    const double syz = std::fabs(nm - jd0 - bestDay - 0.5) < std::fabs(fm - jd0 - bestDay - 0.5) ? nm : fm;
    NEAR(jd0 + bestDay + 0.5, syz, 1.0);
    NEAR(best, 2.8 * 1.0, 0.15);                                     // 2 (A_M2 + A_S2) con el factor nodal
    // y el coeficiente del dia, alto en esa sicigia y bajo en el cuarto
    CHECK(coefficient((int64_t)((syz - 2440587.5) * 86400)) >= 90);
    const double q = plotter::nextMoonPhase(jd0, 1);
    CHECK(coefficient((int64_t)((q - 2440587.5) * 86400)) <= 60);
    CHECK(!strcmp(coefficientName(100), "spring") && !strcmp(coefficientName(40), "neap") && !*coefficientName(70));

    // Open-Meteo (timeformat=unixtime), con huecos null al final
    const char* js = R"({"latitude":36.5,"longitude":-6.3333,"generationtime_ms":0.1,"utc_offset_seconds":0,"timezone":"GMT","hourly_units":{"time":"unixtime","sea_level_height_msl":"m"},
        "hourly":{"time":[1795996800,1796000400,1796004000,1796007600,1796011200,1796014800,1796018400],"sea_level_height_msl":[0.52,1.10,1.31,0.95,0.20,-0.61,null]}})";
    Curve om;
    CHECK(parseOpenMeteo(js, om) && om.src == Source::OpenMeteo && om.h.size() == 6 && om.step == 3600 && om.t0 == 1795996800);
    NEAR(om.lat, 36.5, 1e-6); NEAR(om.lon, -6.3333, 1e-6);
    std::vector<Extreme> oe = extremes(om, om.t0, om.end());
    CHECK(oe.size() == 1 && oe[0].high);
    if (!oe.empty()) { NEAR((oe[0].t - om.t0) / 3600.0, 2.0, 0.3); CHECK(oe[0].h >= 1.31f); }
    CHECK(trend(om, om.t0 + 3600) == 1 && trend(om, om.t0 + 4 * 3600) == -1);
    CHECK(!parseOpenMeteo("{\"error\":true,\"reason\":\"x\"}", om));
    CHECK(openMeteoUrl(36.5, -6.3).find("latitude=36.500&longitude=-6.300&hourly=sea_level_height_msl") != std::string::npos);
    CHECK(!strcmp(sourceName(Source::Harmonic), "HARM"));
    printf("%d comprobaciones, %d fallos\n", total, fails);
    return fails ? 1 : 0;
}
