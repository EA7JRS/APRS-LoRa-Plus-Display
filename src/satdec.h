/*
 * Copyright (C) 2026 Manuel - EA7JRS
 * SPDX-License-Identifier: GPL-3.0-or-later
 *
 * Telemetria de los satelites: decodifica las tramas enteras que manda el tracker en el modo SAT (orden satfr). C++ puro,
 * probado en el PC (test/test_satdec.cpp).
 *  - AX.25 (FSK / G3RUH, sin FCS): destino, origen, repetidores, control, PID y campo de informacion.
 *  - Lo que se puede leer sin saber el satelite: telemetria APRS (T#), texto y volcado hexadecimal.
 *  - Decodificadores por satelite (NORAD), en la tabla de satdec.cpp: cada uno convierte los bytes en campos con nombre,
 *    valor y unidad (tensiones, temperaturas, estados). Un satelite nuevo = una funcion y una linea en esa tabla.
 */
#pragma once
#include <cstdint>
#include <string>
#include <vector>

namespace satdec {

struct Ax25 {
    bool ok = false;
    std::string dst, src;                 // "CQ", "EA7JRS-1"
    std::vector<std::string> via;         // repetidores, con '*' si ya repetido
    uint8_t ctl = 0, pid = 0;
    bool ui = false;                      // trama UI (0x03)
    size_t infoAt = 0;                    // donde empieza el campo de informacion
};
Ax25 parseAx25(const uint8_t* d, size_t n);

struct Field { std::string name, value, unit; };

struct Result {
    std::string decoder;                  // "AX.25", "APRS telemetry", nombre del satelite...
    std::vector<Field> fields;            // cabecera y telemetria
    std::string text;                     // el campo de informacion si es texto (vacio si es binario)
    bool known = false;                   // lo ha leido un decodificador de ese satelite
};

// kind: "FSK" (AX.25) o "LoRa"; norad: el satelite que se escuchaba (0 = sin dato)
bool isAx25Kind(const std::string& kind);   // "FSK" (G3RUH 9600) o "APRS" / "AFSK" (AFSK 1200 de la T-TWR): trama AX.25
Result decode(const std::string& kind, uint32_t norad, const uint8_t* d, size_t n);

// Volcado hexadecimal: "0000  C0 FF 12 ...  |..A.|", 'per' bytes por linea (8 o 16)
std::vector<std::string> hexLines(const uint8_t* d, size_t n, int per);
// texto si casi todo es imprimible (como hace el tracker con sus lineas)
bool printable(const uint8_t* d, size_t n);

// Telemetria APRS "T#005,199,000,255,073,123,01101001" (sin decodificar unidades: el satelite manda PARM / EQNS aparte)
bool aprsTelemetry(const std::string& info, std::vector<Field>& out);

// satelites con decodificador propio (para la lista de la ayuda)
struct Known { uint32_t norad; const char* name; };
const std::vector<Known>& known();

}  // namespace satdec
