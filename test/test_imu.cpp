/*
 * Copyright (C) 2026 Manuel - EA7JRS
 * SPDX-License-Identifier: GPL-3.0-or-later
 *
 * Pruebas de los calculos del acelerometro (src/imu_core.h).
 *   g++ -std=c++17 -Wall -Wextra -I src test/test_imu.cpp -o /tmp/test_imu && /tmp/test_imu
 */
#include "imu_core.h"
#include <cmath>
#include <cstdio>

static int fails = 0, checks = 0;
#define CHECK(c) do { checks++; if (!(c)) { fails++; std::printf("FALLO %s:%d %s\n", __FILE__, __LINE__, #c); } } while (0)
static bool near(float a, float b, float e = 0.5f) { return std::fabs(a - b) < e; }

int main() {
    float p, r;
    imucore::tilt(0, 0, 1, p, r);
    CHECK(near(p, 0) && near(r, 0));
    imucore::tilt(-0.5f, 0, 0.866f, p, r);                       // 30 grados de cabeceo
    CHECK(near(p, 30) && near(r, 0));
    imucore::tilt(0, 0.5f, 0.866f, p, r);                        // 30 grados de alabeo
    CHECK(near(p, 0) && near(r, 30));
    imucore::tilt(0, -0.707f, 0.707f, p, r);
    CHECK(near(r, -45));

    // levantar la muneca: de canto a plano en 0,5 s y quieto 200 ms -> una vez
    {
        imucore::Lift l;
        int fired = 0;
        uint32_t t = 1000;
        for (; t < 2000; t += 40) fired += l.update(t, 0, 1.0f, 0.1f);           // brazo colgando: de canto
        for (int i = 0; i < 12; i++, t += 40) fired += l.update(t, 0, 0.7f - i * 0.06f, 0.3f + i * 0.06f);   // girando
        for (int i = 0; i < 20; i++, t += 40) fired += l.update(t, 0, 0.05f, 0.99f);    // plano
        CHECK(fired == 1);
        for (int i = 0; i < 50; i++, t += 40) fired += l.update(t, 0, 0.05f, 0.99f);    // sigue plano: no repite
        CHECK(fired == 1);
    }
    // plano todo el rato (sobre la mesa): nunca
    {
        imucore::Lift l;
        int fired = 0;
        for (uint32_t t = 0; t < 5000; t += 40) fired += l.update(t, 0.01f, 0.02f, 1.0f);
        CHECK(fired == 0);
    }
    // de canto a plano despacio (mas de 1,5 s): no
    {
        imucore::Lift l;
        int fired = 0;
        uint32_t t = 0;
        for (; t < 1000; t += 40) fired += l.update(t, 0, 1.0f, 0.1f);
        for (int i = 0; i < 60; i++, t += 40) fired += l.update(t, 0, 0.6f, 0.7f);    // a medias 2,4 s
        for (int i = 0; i < 20; i++, t += 40) fired += l.update(t, 0, 0.05f, 0.99f);
        CHECK(fired == 0);
    }
    // sacudida (mucho mas de 1 g): no
    {
        imucore::Lift l;
        int fired = 0;
        uint32_t t = 0;
        for (; t < 1000; t += 40) fired += l.update(t, 0, 1.0f, 0.1f);
        for (int i = 0; i < 10; i++, t += 40) fired += l.update(t, 1.5f, 0.5f, 1.2f);
        CHECK(fired == 0);
    }
    std::printf("%d comprobaciones, %d fallos\n", checks, fails);
    return fails ? 1 : 0;
}
