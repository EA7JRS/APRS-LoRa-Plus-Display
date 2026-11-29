/*
 * Copyright (C) 2026 Manuel - EA7JRS
 * SPDX-License-Identifier: GPL-3.0-or-later
 *
 * Pruebas del manipulador de la pantalla (src/cwkey_core.h).
 *   g++ -std=c++17 -Wall -Wextra -I src test/test_cwkey.cpp -o /tmp/test_cwkey && /tmp/test_cwkey
 */
#include "cwkey_core.h"
#include <cstdio>
#include <functional>
#include <string>

static int fails = 0, checks = 0;
#define CHECK(c) do { checks++; if (!(c)) { fails++; std::printf("FALLO %s:%d %s\n", __FILE__, __LINE__, #c); } } while (0)

// pasa el manipulador de 0 a 'ms' con las palas que diga 'paddles'; devuelve los elementos mandados como ".-" y su duracion
struct Run { std::string els; std::string marks; };
static Run run(cwk::Keyer& k, uint32_t ms, const std::function<void(uint32_t, bool&, bool&)>& paddles) {
    Run r;
    bool last = false;
    uint32_t downAt = 0;
    for (uint32_t t = 0; t <= ms; t++) {
        bool dit = false, dah = false;
        paddles(t, dit, dah);
        const bool on = k.update(t, dit, dah);
        if (on && !last) downAt = t;
        if (!on && last) {
            const uint32_t len = t - downAt;
            r.els += len < 2 * cwk::ditMs(k.wpm()) ? '.' : '-';
            r.marks += std::to_string(len) + " ";
        }
        last = on;
    }
    return r;
}

// genera los tiempos de un texto a una velocidad y lo pasa por el decodificador
static std::string decode(const char* text, int wpm, int decWpm) {
    cwk::Decoder dec(decWpm);
    const uint32_t d = cwk::ditMs(wpm);
    uint32_t t = 1000;
    std::string out;
    auto adv = [&](uint32_t to) { for (; t < to; t++) out += dec.tick(t); };
    for (const char* s = text; *s; s++) {
        if (*s == ' ') { adv(t + 4 * d); continue; }           // 3 tras la letra + 4 = 7
        const char* p = cwk::pattern(*s);
        for (const char* e = p; *e; e++) {
            dec.keyDown(t);
            adv(t + (*e == '.' ? d : 3 * d));
            dec.keyUp(t);
            adv(t + d);
        }
        adv(t + 2 * d);
    }
    adv(t + 10 * d);
    return out;
}

int main() {
    // tabla
    CHECK(std::string(cwk::pattern('a')) == ".-");
    CHECK(std::string(cwk::pattern('0')) == "-----");
    CHECK(cwk::pattern('#') == nullptr);
    CHECK(cwk::charOf("-.-.") == 'C');
    CHECK(cwk::charOf("........") == 0);
    CHECK(cwk::ditMs(20) == 60);
    CHECK(cwk::ditMs(1) == 240);            // minimo 5 wpm
    CHECK(cwk::ditMs(100) == 20);           // maximo 60 wpm

    // pala de puntos apretada 300 ms a 20 wpm (punto 60 ms): puntos de 60 ms con 60 ms de espacio
    {
        cwk::Keyer k(20, cwk::IAMBIC_B);
        Run r = run(k, 600, [](uint32_t t, bool& dit, bool&) { dit = t < 300; });
        CHECK(r.els == "...");              // empieza en 0, 120, 240; el de 360 ya no (pala suelta en 300)
        CHECK(r.marks == "60 60 60 ");
    }
    // raya: 180 ms
    {
        cwk::Keyer k(20, cwk::IAMBIC_A);
        Run r = run(k, 600, [](uint32_t t, bool&, bool& dah) { dah = t < 10; });
        CHECK(r.els == "-");
        CHECK(r.marks == "180 ");
    }
    // las dos palas: alterna; empieza por el punto si se aprietan a la vez
    {
        cwk::Keyer k(20, cwk::IAMBIC_A);
        Run r = run(k, 1000, [](uint32_t t, bool& dit, bool& dah) { dit = dah = t < 500; });
        CHECK(r.els == ".-.-");             // 0 . 120 - 360 . 480 -
    }
    // iambico B frente a A: apretar las dos y soltar durante la raya: B manda un punto mas
    {
        auto paddles = [](uint32_t t, bool& dit, bool& dah) { dah = t < 100; dit = t >= 20 && t < 100; };
        cwk::Keyer a(20, cwk::IAMBIC_A), b(20, cwk::IAMBIC_B);
        CHECK(run(a, 800, paddles).els == "-");
        CHECK(run(b, 800, paddles).els == "-.");
    }
    // vertical: la linea es la pala
    {
        cwk::Keyer k(20, cwk::STRAIGHT);
        CHECK(k.update(0, true, false) == true);
        CHECK(k.update(1, false, false) == false);
        CHECK(k.update(2, false, true) == true);
    }
    // cambiar de velocidad
    {
        cwk::Keyer k(10, cwk::IAMBIC_B);
        CHECK(k.wpm() == 10);
        Run r = run(k, 400, [](uint32_t t, bool& dit, bool&) { dit = t < 5; });
        CHECK(r.marks == "120 ");
        k.setWpm(99);
        CHECK(k.wpm() == 60);
    }
    // el reloj de millis() da la vuelta a los 49 dias: el manipulador sigue
    {
        cwk::Keyer k(20, cwk::IAMBIC_B);
        uint32_t t0 = 0xFFFFFFFFu - 30;
        bool on = k.update(t0, true, false);
        CHECK(on);
        int marks = 0;
        bool last = on;
        for (uint32_t i = 1; i < 400; i++) { on = k.update(t0 + i, i < 150, false); if (on && !last) marks++; last = on; }
        CHECK(marks == 1);                  // 0 . 120 . (el de 240 ya sin pala)
    }

    // decodificador
    CHECK(decode("CQ CQ DE EA7JRS K", 20, 20) == "CQ CQ DE EA7JRS K ");
    CHECK(decode("TEST 73", 24, 18) == "TEST 73 ");      // se adapta: empieza a 18 y se manda a 24 (vertical)
    CHECK(decode("PARIS PARIS", 16, 20) == "PARIS PARIS ");
    {
        cwk::Decoder d(20);
        d.keyDown(0); d.keyUp(60);
        CHECK(d.pending() == ".");
        CHECK(d.tick(100) == "");
        CHECK(d.tick(200) == "E");
        CHECK(d.tick(400) == " ");
        CHECK(d.tick(500) == "");
        d.keyUp(600);                       // subida sin bajada: no cuenta
        CHECK(d.pending().empty());
        CHECK(d.wpm() >= 19 && d.wpm() <= 21);
        // un patron que no existe
        cwk::Decoder x(20);
        uint32_t t = 0;
        for (int i = 0; i < 7; i++) { x.keyDown(t); t += 60; x.keyUp(t); t += 60; }
        CHECK(x.tick(t + 200) == "*");
    }

    // ordenes al tracker
    CHECK(cwk::keyLine(123456, true) == "{\"c\":\"k\",\"t\":123456,\"d\":1}\n");
    CHECK(cwk::keyLine(4294967295u, false) == "{\"c\":\"k\",\"t\":4294967295,\"d\":0}\n");
    CHECK(cwk::keyLine(0, true).rfind("{\"c\":\"k\",", 0) == 0);
    CHECK(cwk::kcfgLine(150) == "{\"c\":\"kcfg\",\"delay\":150}\n");
    CHECK(cwk::kcfgLine(5000) == "{\"c\":\"kcfg\",\"delay\":1000}\n");
    CHECK(std::string(cwk::modeName(2)) == "Iambic B");

    // anti-rebote
    {
        cwk::Debounce db(4);
        CHECK(!db.update(0, true));
        CHECK(!db.update(2, false));        // rebote
        CHECK(!db.update(3, true));
        CHECK(!db.update(6, true));
        CHECK(db.update(7, true));          // 4 ms estable
        CHECK(db.update(8, false));
        CHECK(!db.update(12, false));
    }

    std::printf("%d comprobaciones, %d fallos\n", checks, fails);
    return fails ? 1 : 0;
}
