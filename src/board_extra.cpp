/*
 * Copyright (C) 2026 Manuel - EA7JRS
 * SPDX-License-Identifier: GPL-3.0-or-later
 *
 * Reloj PCF85063 y bateria de las placas pequenas (1.69, 2.8B, 3.5B, AMOLED 2.06) y bateria de la 7B (ADC del expansor).
 * Sin verificar en las placas: registros sacados de la hoja del PCF85063A (NXP) y de la del AXP2101 (X-Powers).
 */
#include "board.h"
#include <Wire.h>
#include "board_common.h"
#if defined(BOARD_LCD169)
#define BOARD_LCD169_OR_28B_BAT 1
#elif defined(BOARD_LCD28B)
#define BOARD_LCD169_OR_28B_BAT 4
#endif

namespace board {

#if defined(BOARD_LCD169) || defined(BOARD_LCD28B) || defined(BOARD_LCD35B) || defined(BOARD_AMOLED206)
static const uint8_t RTC_ADDR = 0x51;

static uint8_t bcd(uint8_t v) { return (uint8_t)((v / 10) << 4 | (v % 10)); }
static uint8_t dec(uint8_t v) { return (uint8_t)((v >> 4) * 10 + (v & 0x0F)); }

static int64_t daysFromCivil(int y, int m, int d) {
    y -= m <= 2;
    const int64_t era = (y >= 0 ? y : y - 399) / 400;
    const unsigned yoe = (unsigned)(y - era * 400);
    const unsigned doy = (153 * (m + (m > 2 ? -3 : 9)) + 2) / 5 + d - 1;
    const unsigned doe = yoe * 365 + yoe / 4 - yoe / 100 + doy;
    return era * 146097 + (int64_t)doe - 719468;
}

bool rtcGet(int64_t& out) {
    Wire.beginTransmission(RTC_ADDR);
    Wire.write(0x04);                                            // segundos, minutos, horas, dia, dia de la semana, mes, ano
    if (Wire.endTransmission(false) != 0) return false;
    if (Wire.requestFrom((int)RTC_ADDR, 7) != 7) return false;
    uint8_t r[7];
    for (int i = 0; i < 7; i++) r[i] = Wire.read();
    if (r[0] & 0x80) return false;                               // OS: el oscilador se paro (sin pila o sin poner en hora)
    const int s = dec(r[0] & 0x7F), mi = dec(r[1] & 0x7F), h = dec(r[2] & 0x3F), d = dec(r[3] & 0x3F), mo = dec(r[5] & 0x1F), y = 2000 + dec(r[6]);
    if (y < 2024 || mo < 1 || mo > 12 || d < 1 || d > 31 || h > 23 || mi > 59 || s > 59) return false;
    out = daysFromCivil(y, mo, d) * 86400 + h * 3600 + mi * 60 + s;
    return true;
}

bool rtcSet(int64_t t) {
    if (t < 1704067200) return false;                            // antes de 2024: hora sin poner
    int64_t days = t / 86400, rem = t % 86400;
    const int h = (int)(rem / 3600), mi = (int)(rem % 3600 / 60), s = (int)(rem % 60);
    const int wd = (int)((days + 4) % 7);                        // 1970-01-01 fue jueves (0 = domingo)
    days += 719468;
    const int64_t era = days / 146097;
    const unsigned doe = (unsigned)(days - era * 146097);
    const unsigned yoe = (doe - doe / 1460 + doe / 36524 - doe / 146096) / 365;
    const unsigned doy = doe - (365 * yoe + yoe / 4 - yoe / 100);
    const unsigned mp = (5 * doy + 2) / 153;
    const int d = (int)(doy - (153 * mp + 2) / 5 + 1), mo = (int)(mp < 10 ? mp + 3 : mp - 9), y = (int)(yoe + era * 400 + (mo <= 2));
    Wire.beginTransmission(RTC_ADDR);
    Wire.write(0x04);
    Wire.write(bcd(s));                                          // el bit OS queda a 0
    Wire.write(bcd(mi)); Wire.write(bcd(h)); Wire.write(bcd(d)); Wire.write((uint8_t)wd); Wire.write(bcd(mo)); Wire.write(bcd(y % 100));
    return Wire.endTransmission() == 0;
}
#else
bool rtcGet(int64_t&) { return false; }
bool rtcSet(int64_t) { return false; }
#endif

#if defined(BOARD_LCD35B) || defined(BOARD_AMOLED206)
// AXP2101 (0x34): 0x00 bit 3 = bateria conectada; 0x01 bits 6..5 = 01 cargando; 0xA4 = porcentaje del indicador de carga
static int axpRead(uint8_t reg) {
    Wire.beginTransmission(0x34);
    Wire.write(reg);
    if (Wire.endTransmission(false) != 0 || Wire.requestFrom(0x34, 1) != 1) return -1;
    return Wire.read();
}
int batteryPct() {
    const int st = axpRead(0x00);
    if (st < 0 || !(st & 0x08)) return -1;
    const int p = axpRead(0xA4);
    return p >= 0 && p <= 100 ? p : -1;
}
bool charging() { const int s = axpRead(0x01); return s >= 0 && ((s >> 5) & 3) == 1; }
#elif defined(BOARD_LCD169) || defined(BOARD_LCD28B) || defined(BOARD_LCD7B)
// LiPo de una celda (3,3 V vacia, 4,2 V llena); sin bateria lee ~0 o la del USB (> 4,4 V)
static int lipoPct(float v) {
    if (v < 2.5f || v > 4.45f) return -1;
    int p = (int)((v - 3.3f) / 0.9f * 100.0f + 0.5f);
    return p < 0 ? 0 : p > 100 ? 100 : p;
}
#if defined(BOARD_LCD7B)
// 7B: ADC de 10 bits del expansor CH32V003 (0x24, registro 0x06, dos bytes, el bajo primero) con un divisor 1/3 y 3,3 V de
// referencia (15_LVGL_SLIDER de Waveshare); media de 4 lecturas
int batteryPct() {
    uint32_t sum = 0;
    for (int i = 0; i < 4; i++) {
        uint8_t d[2];
        if (!common::i2cRead(0x24, 0x06, d, 2)) return -1;
        sum += (uint32_t)(d[1] << 8 | d[0]);
    }
    return lipoPct(sum / 4.0f * 3.0f * 3.3f / 1023.0f);
}
#else
// 1.69 (GPIO1) y 2.8B (GPIO4, BAT_ADC de la wiki): divisor 1/3
int batteryPct() { return lipoPct(analogReadMilliVolts(BOARD_LCD169_OR_28B_BAT) * 3.0f / 1000.0f); }
#endif
bool charging() { return false; }
#else
int batteryPct() { return -1; }
bool charging() { return false; }
#endif

#if !defined(BOARD_LCD28B)
bool hasBuzzer() { return false; }
void buzzer(bool) {}
#endif
#if !defined(BOARD_LCD7B) && !defined(BOARD_LCD7)
bool setCanMode(bool) { return false; }
#if !defined(BOARD_LCD28B)
bool sdSelect(bool) { return false; }
#endif
#endif

}  // namespace board
