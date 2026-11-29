/*
 * Copyright (C) 2026 Manuel - EA7JRS
 * SPDX-License-Identifier: GPL-3.0-or-later
 *
 * Calculos del acelerometro sin Arduino (test/test_imu.cpp): inclinacion y gesto de levantar la muneca.
 */
#pragma once
#include <cmath>
#include <cstdint>

namespace imucore {

// cabeceo (+ parte de arriba de la placa hacia arriba) y alabeo (+ lado derecho abajo), grados, desde la gravedad en g
inline void tilt(float ax, float ay, float az, float& pitch, float& roll) {
    pitch = atan2f(-ax, sqrtf(ay * ay + az * az)) * 57.29578f;
    roll = atan2f(ay, az) * 57.29578f;
}

// Levantar la muneca: la pantalla pasa de estar de canto (|az| < 0,5 g) a mirar arriba o abajo (|az| > 0,8 g, casi quieta)
// en menos de 1,5 s y se queda asi 200 ms. update() devuelve true una vez por gesto.
class Lift {
public:
    bool update(uint32_t now, float ax, float ay, float az) {
        const float g = sqrtf(ax * ax + ay * ay + az * az);
        const float z = fabsf(az);
        if (z < 0.5f) { edgeAt_ = now; armed_ = true; flatSince_ = 0; return false; }
        if (!armed_ || now - edgeAt_ > 1500) { if (z > 0.8f) armed_ = false; flatSince_ = 0; return false; }
        if (z > 0.8f && g > 0.8f && g < 1.25f) {
            if (!flatSince_) flatSince_ = now ? now : 1;
            if (now - flatSince_ >= 200) { armed_ = false; flatSince_ = 0; return true; }
        } else flatSince_ = 0;
        return false;
    }

private:
    uint32_t edgeAt_ = 0, flatSince_ = 0;
    bool armed_ = false;
};

}  // namespace imucore
