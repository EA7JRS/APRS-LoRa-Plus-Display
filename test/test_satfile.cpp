/*
 * Copyright (C) 2026 Manuel - EA7JRS
 * SPDX-License-Identifier: GPL-3.0-or-later
 *
 * Pruebas del archivo de satelites (src/satfile.*): mismo comportamiento que Sat.filter de la app.
 *   g++ -std=c++17 -Wall -Wextra -I src test/test_satfile.cpp src/satfile.cpp -o /tmp/test_satfile && /tmp/test_satfile [sats_all.txt]
 */
#include "satfile.h"
#include <cstdio>
#include <fstream>
#include <sstream>
#include <string>

static int fails = 0, checks = 0;
#define CHECK(c) do { checks++; if (!(c)) { fails++; std::printf("FALLO %s:%d %s\n", __FILE__, __LINE__, #c); } } while (0)

static const char* FILE_TXT =
    "# APRS LoRa+ satellites (all bands, groups) 2026-11-28T12:00Z\r\n"
    "# TLE: CelesTrak.\n"
    "S|25544|ISS (ZARYA)|U|ansv\n"
    "1 25544U 98067A   26332.04031741  .00004674  00000+0  90938-4 0  9999\n"
    "2 25544  51.6312 209.2135 0007395  72.8625 287.3173 15.49639368597158\n"
    "T|145825000|145825000|145825000|145825000|AFSK|1200|0|Mode V APRS\n"
    "\n"
    "S|46494|NORBI|L|\n"
    "1 46494U 20068J   26332.10000000  .00000000  00000+0  00000-0 0  9990\n"
    "2 46494  97.7000 100.0000 0010000 100.0000 260.0000 15.00000000000000\n"
    "T|0|0|436703000|436703000|LoRa|0|0|Mode U - LoRa\n"
    "S|33591|NOAA 19|U|w\n"
    "1 33591U 09005A   26332.10000000  .00000000  00000+0  00000-0 0  9990\n"
    "2 33591  99.1000 100.0000 0010000 100.0000 260.0000 14.12000000000000\n"
    "S|99999|FAV ONLY|U|x\n"
    "1 99999U 99999A   26332.10000000  .00000000  00000+0  00000-0 0  9990\n"
    "2 99999  99.1000 100.0000 0010000 100.0000 260.0000 14.12000000000000\n";

int main(int argc, char** argv) {
    const std::string t = FILE_TXT;
    // grupos "as": la ISS; con "l", NORBI por la categoria L
    satfile::Filtered f = satfile::filter(t, "as", {}, 64000);
    CHECK(f.total == 4 && f.count == 1 && f.dropped == 0);
    CHECK(f.text.find("S|25544|") != std::string::npos && f.text.find("NORBI") == std::string::npos);
    CHECK(f.text.rfind("# APRS LoRa+ satellites", 0) == 0 && f.text.find('\r') == std::string::npos);
    CHECK(f.text.find("Mode V APRS\n") != std::string::npos && f.text.find("\n\n") == std::string::npos);
    f = satfile::filter(t, "l", {}, 64000);
    CHECK(f.count == 1 && f.text.find("NORBI") != std::string::npos);
    // favorito fuera de los grupos: va, y el primero
    f = satfile::filter(t, "as", {99999}, 64000);
    CHECK(f.count == 2 && f.text.find("FAV ONLY") < f.text.find("ISS"));
    // grupos vacio = todos
    f = satfile::filter(t, "", {}, 64000);
    CHECK(f.count == 4);
    // sin sitio: los que no caben se cuentan
    f = satfile::filter(t, "", {}, 450);
    CHECK(f.count >= 1 && f.count < 4 && f.dropped == 4 - f.count && f.text.size() <= 450);
    // comprobaciones y fecha
    CHECK(satfile::check("x", 64000) != nullptr);
    CHECK(satfile::check(t, 100) != nullptr);
    CHECK(satfile::check(t, 64000) == nullptr);
    CHECK(satfile::check(std::string(300, '#'), 64000) != nullptr);
    CHECK(satfile::stamp(t) == "2026-11-28T12:00Z");
    CHECK(satfile::stamp("S|1|x\n").empty());
    // con el archivo real, si se da: cuantos van con los grupos de serie en 64 000 bytes
    if (argc > 1) {
        std::ifstream in(argv[1], std::ios::binary);
        std::stringstream ss; ss << in.rdbuf();
        const std::string all = ss.str();
        satfile::Filtered g = satfile::filter(all, satfile::DEFAULT_GROUPS, {}, 64000);
        std::printf("%s: %d satelites; grupos \"%s\": %d en %u bytes, %d sin sitio\n", argv[1], g.total, satfile::DEFAULT_GROUPS, g.count,
                    (unsigned)g.text.size(), g.dropped);
        CHECK(g.total > 100 && g.count > 0 && g.text.size() <= 64000 && satfile::check(g.text, 64000) == nullptr);
    }
    std::printf("%d comprobaciones, %d fallos\n", checks, fails);
    return fails ? 1 : 0;
}
