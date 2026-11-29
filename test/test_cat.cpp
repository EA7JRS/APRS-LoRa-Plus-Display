/*
 * Copyright (C) 2026 Manuel - EA7JRS
 * SPDX-License-Identifier: GPL-3.0-or-later
 *
 * Pruebas en el PC del CAT de la emisora (src/rc_cat.h, copia de APRS LoRa+ Rotor): Yaesu de texto como la FT-891 y cliente
 * de rigctld. g++ -std=c++17 -I src test/test_cat.cpp -o /tmp/test_cat
 */
#include <cstdio>
#include <string>
#include "rc_cat.h"

static int total = 0, fails = 0;
#define CHECK(c) do { total++; if (!(c)) { fails++; printf("FALLA %s:%d  %s\n", __FILE__, __LINE__, #c); } } while (0)

static void feed(RC::CatEngine& e, const char* s, uint32_t now) { e.feed((const uint8_t*)s, strlen(s), now); }

int main() {
    // Yaesu de texto: consultas por turnos y respuestas de una FT-891 (FA de 9 cifras, MD0, TX, SM0)
    {
        RC::YaesuEngine y;
        uint32_t t = 1000;
        std::string out;
        y.tick(t, out);
        CHECK(out == "FA;");
        feed(y, "FA014074000;", t + 50);
        CHECK(y.state().link && y.state().freq == 14074000ULL);
        out.clear(); y.tick(t += 300, out); CHECK(out == "MD0;");
        feed(y, "MD02;", t + 20);
        CHECK(y.state().mode == "USB");
        out.clear(); y.tick(t += 300, out); CHECK(out == "TX;");
        feed(y, "TX0;", t + 20);
        CHECK(!y.state().ptt);
        out.clear(); y.tick(t += 300, out); CHECK(out == "SM0;");
        feed(y, "SM0120;", t + 20);
        CHECK(y.state().smeter == 9);
        // ordenes: van antes que la siguiente consulta
        CHECK(y.setFreq(7074000) && y.setMode("LSB"));
        out.clear(); y.tick(t += 300, out); CHECK(out == "FA007074000;");
        out.clear(); y.tick(t += 50, out); CHECK(out == "MD01;");
        CHECK(!y.setPtt(true));                                  // sin PTT desde la pantalla
        // la emisora deja de contestar: a las 4 consultas sin respuesta, sin enlace
        for (int i = 0; i < 6; i++) { out.clear(); y.tick(t += 1000, out); }
        CHECK(!y.state().link);
    }
    // rigctld (Hamlib): f, m (dos lineas), l STRENGTH
    {
        RC::RigctlClientEngine r;
        uint32_t t = 0;
        r.onConnect(t);
        std::string out;
        r.tick(t, out); CHECK(out == "f\n");
        feed(r, "14074000\n", t + 10);
        CHECK(r.state().freq == 14074000ULL && r.state().link);
        out.clear(); r.tick(t += 300, out); CHECK(out == "m\n");
        feed(r, "USB\n2400\n", t + 10);
        CHECK(r.state().mode == "USB");
        out.clear(); r.tick(t += 300, out); CHECK(out == "l STRENGTH\n");
        feed(r, "-12\n", t + 10);
        CHECK(r.state().smeter == 7);
        CHECK(r.setFreq(21074000));
        out.clear(); r.tick(t += 300, out); CHECK(out == "F 21074000\n");
    }
    printf("%d comprobaciones, %d fallos\n", total, fails);
    return fails ? 1 : 0;
}
