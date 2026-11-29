/*
 * Copyright (C) 2026 Manuel - EA7JRS
 * SPDX-License-Identifier: GPL-3.0-or-later
 *
 * Archivo de satelites del modo SAT del tracker (sats.txt / sats_all.txt de la rama satdata de APRS-LoRa-Plus: TLE de
 * CelesTrak y transmisores de SatNOGS DB). C++ puro (test/test_satfile.cpp). Es el filtro de la app (Sat.filter): los
 * satelites de los grupos elegidos y los favoritos del tracker (primero), hasta lo que cabe en el tracker (caps.satMax).
 * Lineas del archivo: comentarios '#', "S|norad|nombre|categoria|grupos", las dos del TLE y "T|..." por transmisor.
 */
#pragma once
#include <cstddef>
#include <cstdint>
#include <set>
#include <string>

namespace satfile {

constexpr const char* ALL_URL = "https://raw.githubusercontent.com/EA7JRS/APRS-LoRa-Plus/satdata/sats_all.txt";
constexpr const char* OLD_URL = "https://raw.githubusercontent.com/EA7JRS/APRS-LoRa-Plus/satdata/sats.txt";

// grupos del archivo (letra y nombre), como Sat.GROUPS de la app; "l" y "g" salen tambien de la categoria (LoRa, GEO)
struct Group { char c; const char* name; };
constexpr Group GROUPS[] = {{'a', "Amateur"}, {'s', "Stations"}, {'c', "CubeSats"}, {'n', "SatNOGS"}, {'l', "LoRa"}, {'w', "Weather"},
                            {'v', "Visual"}, {'x', "Science"}, {'d', "Education"}, {'e', "Engineer"}, {'g', "Geo"}};
constexpr const char* DEFAULT_GROUPS = "as";

struct Filtered {
    std::string text;          // lo que se sube
    int count = 0;             // satelites que van
    int dropped = 0;           // de los elegidos, los que no caben
    int total = 0;             // satelites del archivo bajado
};
// groups vacio = todos
Filtered filter(const std::string& text, const std::string& groups, const std::set<int>& favorites, size_t maxBytes);

// texto que el tracker rechazaria (nullptr = parece bueno; el tracker lo vuelve a comprobar)
const char* check(const std::string& text, size_t maxBytes);
// fecha de la cabecera ("2026-11-28T12:00Z"), vacia si no la hay
std::string stamp(const std::string& text);

}  // namespace satfile
