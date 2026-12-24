/*
 * Copyright (C) 2026 Manuel - EA7JRS
 * SPDX-License-Identifier: GPL-3.0-or-later
 */
// Prueba en el PC de los formatos y calculos de la pantalla del tracker (src/tscr_fmt.cpp):
// g++ -std=c++17 -I src -I lib/plotter_core/src test/test_tscr.cpp src/tscr_fmt.cpp lib/plotter_core/src/{astro,celnav,geo}.cpp -o /tmp/tt && /tmp/tt
#include "tscr_fmt.h"
#include "tones.h"
#include <cmath>
#include <cstdio>
#include <cstring>
static int fails = 0, total = 0;
#define CHECK(c) do { total++; if (!(c)) { fails++; printf("FALLA %s:%d  %s\n", __FILE__, __LINE__, #c); } } while (0)
#define EQ(a, b) do { total++; if (std::string(a) != std::string(b)) { fails++; printf("FALLA %s:%d  '%s' != '%s'\n", __FILE__, __LINE__, std::string(a).c_str(), std::string(b).c_str()); } } while (0)
int main() {
    using namespace tf;
    EQ(pageTitle(P_MAIN), "MAIN"); EQ(pageTitle(P_WX), "TELEMETRY"); EQ(pageTitle(P_RTTY), "RTTY"); EQ(pageTitle(99), ""); EQ(pageTitle(P_WIND), "WIND"); EQ(pageTitle(P_RADAR), "AIS RADAR");
    CHECK(radarRange(0) == 0.75); CHECK(radarRange(0.7) == 1.5); CHECK(radarRange(2.5) == 3); CHECK(radarRange(100) == 48);
    EQ(pageTitle(P_APRSRADAR), "APRS RADAR");
    {   // tonos del tracker
        using namespace tones;
        CHECK(durationMs(melody(MESSAGE, false)) == 240);            // 1100 x2 de 100 ms con 20 ms de pausa
        CHECK(durationMs(melody(ALARM, false)) == 560);
        CHECK(melody(START, false).count == 8 && melody(START, false).notes[6].hz == 1760);
        CHECK(melody(MESSAGE, true).notes[6].hz == N_DONG && melody(HEARD, true).count == 4);
        CHECK(priority(ALARM) < priority(MESSAGE) && priority(MESSAGE) < priority(HEARD));
        int16_t b[64];
        squareFill(b, 64, 0, 16000, 1000, 16000, 10000);             // 1000 Hz a 16 kHz: 8 muestras arriba, 8 abajo
        CHECK(b[0] == 0 && b[10] < 0 && b[20] > 0 && b[33] > 0 && b[40] < 0);
        squareFill(b, 4, 100, 200, 0, 16000, 10000);
        CHECK(b[0] == 0 && b[3] == 0);
    } CHECK(aprsRange(0) == 1); CHECK(aprsRange(4.6) == 10); CHECK(aprsRange(33) == 50); CHECK(aprsRange(5000) == 1000);
    // Maidenhead: Granada (como el tracker), Madrid y el antimeridiano
    EQ(locator(37.191512, -3.936701, 6), "IM87ae"); EQ(locator(37.191512, -3.936701, 8), "IM87ae75");
    EQ(locator(40.4168, -3.7038, 4), "IN80"); EQ(locator(-33.8688, 151.2093, 6), "QF56od"); EQ(locator(91, 0), "");
    {   // localizador: casos obligatorios de la IARU, vectores de aprs-core
        FILE* f = fopen("test/locator.csv", "r");
        int rows = 0;
        char line[256];
        while (f && fgets(line, sizeof line, f)) {
            char want[8];
            double lat, lon;
            if (line[0] == '#' || sscanf(line, "%*[^,],%lf,%lf,%6s", &lat, &lon, want) != 3) continue;
            for (int i = 4; i < 6; i++) want[i] = (char)(want[i] | 0x20);
            CHECK(tf::locator(lat, lon > 180 ? lon - 360 : lon, 6) == want);
            rows++;
        }
        if (f) fclose(f);
        CHECK(rows == 9);
    }
    EQ(cardinal16(0), "N"); EQ(cardinal16(118), "ESE"); EQ(cardinal16(349), "N"); EQ(cardinal16(-10), "N"); EQ(cardinal16(200), "SSW");
    CHECK(std::fabs(wrap180(350) + 10) < 1e-9 && std::fabs(wrap360(-30) - 330) < 1e-9);
    EQ(age(42), "42s"); EQ(age(300), "5m"); EQ(age(7200), "2h"); EQ(age(200000), "2d"); EQ(age(-1), "-");
    EQ(duration(135), "2m15s"); EQ(duration(45), "45s"); EQ(duration(3900), "1h05m");
    EQ(dist(0.85, U_METRIC), "850m"); EQ(dist(4.891, U_METRIC), "4.89km"); EQ(dist(32.9, U_METRIC), "32.9km"); EQ(dist(357.2, U_METRIC), "357km");
    EQ(dist(10, U_IMPERIAL), "6.21mi"); EQ(dist(10, U_NAUTICAL), "5.40nm"); EQ(dist(0.05, U_IMPERIAL), "164ft");
    EQ(speed(42, U_METRIC), "42km/h"); EQ(speed(100, U_NAUTICAL), "54kn"); EQ(speed(100, U_IMPERIAL), "62mph");
    CHECK(std::fabs(altValue(100, U_IMPERIAL) - 328.084) < 0.01 && std::string(altUnit(U_IMPERIAL)) == "ft");
    EQ(coord(37.191512, true, C_DD, 6), "37.191512\xC2\xB0N"); EQ(coord(-3.936701, false, C_DDM), "3\xC2\xB0" "56.202'W");
    EQ(coord(-3.936701, false, C_DMS), "3\xC2\xB0" "56'12.1\"W");
    EQ(sMeter(-93), "S9"); EQ(sMeter(-73), "S9+20"); EQ(sMeter(-97), "S8"); EQ(sMeter(-141), "S1"); EQ(sMeter(-160), "S0");
    CHECK(sUnits(-97) == 8 && sUnits(-73) == 11 && sUnits(-200) == 0);
    EQ(hdopQuality(0.8f), "IDEAL"); EQ(hdopQuality(1.5f), "EXCEL"); EQ(hdopQuality(30), "POOR"); EQ(hdopQuality(0), "NONE");
    CHECK(std::fabs(dewPoint(21.4f, 55) - 12.0f) < 0.2f && std::fabs(cloudBaseM(20, 10) - 1250) < 1);
    // hora civil y dia de la semana: 2026-11-29 fue domingo
    int y, mo, d, h, mi, s;
    civil(1795932960, y, mo, d, h, mi, s);
    CHECK(y == 2026 && mo == 11 && d == 29 && h == 6 && mi == 16 && s == 0);
    EQ(weekday(1795932960), "SUN"); EQ(weekday(0), "THU");
    CHECK(parseIsoUtc("2026-11-29T06:16:00Z") == 1795932960 && parseIsoUtc("basura") == 0);
    EQ(hhmm(7 * 60 + 9, 60), "08:09"); EQ(hhmm(23 * 60 + 30, 60), "00:30"); EQ(hhmm(10, -60), "23:10");
    // Sol en Granada el 29-11-2026: orto ~07:09 UTC, ocaso ~16:59 UTC, dia ~9h50
    const SunInfo su = sun(1795932960, 37.191512, -3.936701);
    CHECK(su.ok && !su.polarDay && std::abs(su.riseMin - (7 * 60 + 9)) <= 3 && std::abs(su.setMin - (16 * 60 + 59)) <= 3 && std::abs(su.dayLenMin - 590) <= 4);
    CHECK(su.civilDawn > 0 && su.civilDawn < su.riseMin && su.civilDusk > su.setMin && su.alt < 0);
    const SunInfo polar = sun(1795932960, 78.2, 15.6);              // Svalbard en noviembre: noche polar
    CHECK(polar.polarNight && !polar.polarDay);
    // Luna: menguante, ~77 % iluminada
    const MoonInfo mn = moon(1795932960, 37.191512, -3.936701);
    CHECK(!mn.waxing && mn.lit > 0.7 && mn.lit < 0.85 && mn.phase8 == 5 && mn.distKm > 356000 && mn.distKm < 407000);
    // HF, los mismos valores que las formulas del tracker (pages_core.cpp)
    CHECK(std::fabs(hfSfiFromSsn(100) - 145.4f) < 0.1f && hfSfiFromSsn(-1) < 0);
    CHECK(hfWindStorm(5, 500) == 0 && hfWindStorm(1000, 500) == 0 && std::fabs(hfWindStorm(-10, 500) - 5.0f) < 1e-4f && hfWindStorm(-50, 800) == 9);
    CHECK(std::fabs(hfEffectiveKp(3, -10, 500) - 5.0f) < 1e-4f && hfEffectiveKp(6, -1, 300) == 6);
    const HfEstimate day = hfEstimate(150, 90, 0), night = hfEstimate(150, -20, 0);
    CHECK(std::fabs(day.muf - (7 + 85 * 0.06 + 12 + 80 * 0.12)) < 1e-3 && std::fabs(day.luf - (1.5 + 85 * 0.005 + 2 + 80 * 0.015)) < 1e-3);
    CHECK(std::fabs(night.muf - (7 + 85 * 0.06) * 0.85) < 1e-3 && std::fabs(night.luf - (1.5 + 85 * 0.005) * 0.7) < 1e-3);
    CHECK(hfEstimate(150, 90, 2e-5).luf > day.luf + 3.9f && std::fabs(hfEstimate(150, -5, 2e-5).luf - night.luf) < 1e-4);
    CHECK(hfBandState(1.85f, day, 2) == HF_ABSORBED && hfBandState(14.15f, day, 2) == HF_OPEN && hfBandState(28.5f, day, 2) == HF_OPEN);
    CHECK(hfBandState(28.5f, night, 2) == HF_SHUT && hfBandState(10.12f, night, 2) == HF_FAIR && hfBandState(7.1f, night, 2) == HF_OPEN && hfBandState(14.15f, day, 5) == HF_POOR);
    EQ(hfStateShort(HF_OPEN), "open"); EQ(hfStateShort(HF_ABSORBED), "abs"); EQ(HF_BANDS[9].name, "10m");
    CHECK(std::fabs(xrayFluxFromClass("C3.1") - 3.1e-6) < 1e-12 && std::fabs(xrayFluxFromClass("x1") - 1e-4) < 1e-12 && xrayFluxFromClass("Q") == 0);

    printf("%d comprobaciones, %d fallos\n", total, fails);
    return fails ? 1 : 0;
}
