/*
 * Copyright (C) 2026 Manuel - EA7JRS
 * SPDX-License-Identifier: GPL-3.0-or-later
 *
 * IMU QMI8658 (ver imu.h). Registros de la hoja de datos de QST: 0x00 WHO_AM_I (0x05), 0x02 CTRL1 (bit 6 autoincremento de
 * direccion, lectura en little endian), 0x03 CTRL2 (acelerometro: escala bits 6..4, frecuencia bits 3..0), 0x08 CTRL7 (bit 0
 * acelerometro encendido), 0x33 / 0x34 temperatura (1/256 C), 0x35..0x3A AX, AY, AZ (16 bits con signo).
 */
#include "imu.h"
#include <Arduino.h>
#include <Preferences.h>
#include "imu_core.h"
#include "tracker_link.h"
#include "watch.h"
#if defined(BOARD_LCD35B) || defined(BOARD_LCD28B) || defined(BOARD_LCD169) || defined(BOARD_AMOLED206)
#include "board_common.h"
#define IMU_BOARD 1
#endif

namespace imu {

#ifdef IMU_BOARD
using board::common::i2cRead;
using board::common::i2cWrite;
static uint8_t addr = 0;
static bool okData = false, wake = false, att = false;
static float ax = 0, ay = 0, az = 1, temp = 0, p0 = 0, r0 = 0, fp = 0, fr = 0;
static imucore::Lift lift;

bool watchBoard() {
#if defined(BOARD_AMOLED206) || defined(BOARD_LCD169)
    return true;
#else
    return false;
#endif
}

bool begin() {
    for (uint8_t a : {(uint8_t)0x6B, (uint8_t)0x6A}) {
        uint8_t who = 0;
        if (i2cRead(a, 0x00, &who, 1) && who == 0x05) { addr = a; break; }
    }
    Preferences p;
    p.begin("display", true);
    wake = p.getBool("imuWake", watchBoard());
    att = p.getBool("imuAtt", false);
    p0 = p.getFloat("imuP0", 0); r0 = p.getFloat("imuR0", 0);
    p.end();
    if (!addr) { Serial.println("[imu] el QMI8658 no responde"); return false; }
    i2cWrite(addr, 0x02, 0x40);                                   // autoincremento, little endian
    i2cWrite(addr, 0x03, 0x16);                                   // +-4 g, 117 Hz
    i2cWrite(addr, 0x08, 0x01);                                   // solo el acelerometro
    Serial.printf("[imu] QMI8658 en 0x%02X\n", addr);
    return true;
}
bool present() { return addr != 0; }

static bool read() {
    uint8_t d[8];
    if (!i2cRead(addr, 0x33, d, 8)) return false;
    temp = (int16_t)(d[1] << 8 | d[0]) / 256.0f;
    ax = (int16_t)(d[3] << 8 | d[2]) / 8192.0f;
    ay = (int16_t)(d[5] << 8 | d[4]) / 8192.0f;
    az = (int16_t)(d[7] << 8 | d[6]) / 8192.0f;
    return true;
}

void loop(const proto::Model& m, bool linked) {
    if (!addr) return;
    static uint32_t last = 0, attMs = 0;
    const uint32_t now = millis();
    if (now - last < 40) return;                                  // 25 lecturas por segundo
    last = now;
    if (!read()) return;
    float p, r;
    imucore::tilt(ax, ay, az, p, r);
    if (!okData) { fp = p; fr = r; okData = true; }
    fp += (p - fp) * 0.2f; fr += (r - fr) * 0.2f;                 // filtro sencillo contra el temblor
    if (wake && watchBoard() && !watch::screenOn() && lift.update(now, ax, ay, az)) watch::wake();
    if (att && linked && m.info.capRotor && now - attMs >= 1000) {
        attMs = now;
        trk::send(proto::Cmd("att").num("p", (double)(roundf((fp - p0) * 10) / 10)).num("r", (double)(roundf((fr - r0) * 10) / 10)).str());
    }
}

bool tilt(float& pitch, float& roll) {
    if (!okData) return false;
    pitch = fp - p0; roll = fr - r0;
    return true;
}
float temperature() { return temp; }
bool wakeOn() { return wake; }
bool attOn() { return att; }
static void save() {
    Preferences p;
    p.begin("display", false);
    p.putBool("imuWake", wake); p.putBool("imuAtt", att); p.putFloat("imuP0", p0); p.putFloat("imuR0", r0);
    p.end();
}
void setWake(bool on) { wake = on; save(); }
void setAtt(bool on) { att = on; save(); }
void zero() { if (okData) { p0 = fp; r0 = fr; save(); } }
#else
bool begin() { return false; }
bool present() { return false; }
void loop(const proto::Model&, bool) {}
bool tilt(float&, float&) { return false; }
float temperature() { return 0; }
bool wakeOn() { return false; }
void setWake(bool) {}
bool attOn() { return false; }
void setAtt(bool) {}
void zero() {}
bool watchBoard() { return false; }
#endif

}  // namespace imu
