/*
 * Copyright (C) 2026 Manuel - EA7JRS
 * SPDX-License-Identifier: GPL-3.0-or-later
 *
 * Localizador IARU (Maidenhead). C++ puro: se prueba en el PC con los casos obligatorios del VHF Handbook de la IARU
 * (vectors/locator.csv de EA7JRS/aprs-core). El mismo archivo en el tracker y en la Display.
 */
#ifndef LOCATOR_H_
#define LOCATOR_H_

#include <math.h>
#include <stdint.h>

namespace Locator {

    // Escribe en out (chars + 1 bytes) el localizador de chars caracteres (par, 2 a 10). sub = 'A' o 'a': letra de los subcuadros.
    // La longitud da la vuelta (180 E = 180 W = AJ00aa) y la latitud se detiene en los polos. Con enteros, para que el borde
    // de un cuadro caiga siempre en el mismo lado: la casilla mas fina (10 caracteres) mide 1/2880 x 1/5760 de grado.
    inline void format(double lat, double lon, int chars, char* out, char sub = 'a') {
        if (!(lat > -90)) lat = -90;
        if (lat > 90) lat = 90;
        lon = isfinite(lon) ? fmod(lon, 360) : 0;
        const int64_t turn = 3600000000LL;                                          // 360 grados en 1e-7
        const int64_t e = (llround(lon * 1e7) + turn + turn / 2) % turn;            // desde 180 W
        uint32_t x = (uint32_t)(e * 2880 / 10000000);
        uint32_t y = (uint32_t)((llround(lat * 1e7) + 900000000LL) * 5760 / 10000000);  // desde 90 S
        const uint32_t top = 180UL * 5760 - 1;
        if (y > top) y = top;
        static const uint32_t cell[5] = { 57600, 5760, 240, 24, 1 };                // casillas finas de cada par
        int n = 0;
        for (int i = 0; i < 5 && n + 1 < chars; i++) {
            const char base = i % 2 ? '0' : i ? sub : 'A';
            out[n++] = (char)(base + x / cell[i]);
            out[n++] = (char)(base + y / cell[i]);
            x %= cell[i];
            y %= cell[i];
        }
        out[n] = '\0';
    }

}

#endif
