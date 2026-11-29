/*
 * Copyright (C) 2026 Manuel - EA7JRS
 * SPDX-License-Identifier: GPL-3.0-or-later
 */
#include "watch.h"
#include <Arduino.h>
#include "board.h"
#include "sound.h"
#include "tscr.h"
#include "emg_win.h"
#include "ui.h"
#if defined(BOARD_LCD35B)
#include "board_common.h"
#endif

namespace watch {

#if defined(BOARD_AMOLED206) || defined(BOARD_LCD169) || defined(BOARD_LCD35B) || defined(BOARD_LCD28B)
// BOOT en GPIO0 en las cuatro (2.8B: solo BOOT, sin PWR programable). PWR: AMOLED GPIO10 (alto = pulsado); 1.69 GPIO40 (SYS_OUT, bajo = pulsado; 09_LVGL_Keys_Bee de
// Waveshare); 3.5B sin GPIO: la interrupcion de pulsacion corta del AXP2101 (registro 0x49 bit 3), leida cada 100 ms.
constexpr int PIN_BOOT = 0;
#if defined(BOARD_AMOLED206)
constexpr int PIN_PWR = 10;
constexpr bool PWR_HIGH = true;
#elif defined(BOARD_LCD169)
constexpr int PIN_PWR = 40, PIN_SYS_EN = 41;                    // SYS_EN abajo = suelta la alimentacion (con bateria se apaga)
constexpr bool PWR_HIGH = false;
#else
constexpr int PIN_PWR = -1;
constexpr bool PWR_HIGH = true;
#endif
constexpr uint32_t LONG_MS = 600, PWR_MAX_MS = 1500;            // PWR mas largo no hace nada (AMOLED: a los 6 s apaga el AXP2101)
#if defined(BOARD_LCD169)
constexpr uint32_t PWR_OFF_MS = 3000;                           // 1.69: mantener PWR 3 s apaga (como el ejemplo de Waveshare)
#endif
static bool on = true;
static uint32_t seenAlert = 0;

struct Btn {
    int pin; bool activeHigh;
    bool down = false, longFired = false;
    uint32_t since = 0, changeMs = 0;
    // 1 = pulsado ahora, 0 = suelto (con 30 ms contra rebotes)
    bool read() { const bool v = digitalRead(pin) == (activeHigh ? HIGH : LOW); return v; }
};
static Btn boot{PIN_BOOT, false}, pwr{PIN_PWR, PWR_HIGH};

static void setScreen(bool v) {
    if (v == on) return;
    on = v;
    board::setBacklight(on ? ui::backlightLevel() : 0);
}

void begin() {
    pinMode(PIN_BOOT, INPUT_PULLUP);
    if (PIN_PWR >= 0) pinMode(PIN_PWR, INPUT);                    // con su resistencia en la placa
}

static bool released(Btn& b, uint32_t& dur, void (*onLong)());
// PWR pulsado y soltado (corto): AMOLED y 1.69 por su patilla; 3.5B por la interrupcion del AXP2101
static bool pwrShort() {
#if defined(BOARD_LCD35B)
    static uint32_t polled = 0;
    if (millis() - polled < 100) return false;
    polled = millis();
    uint8_t st = 0;
    if (!board::common::i2cRead(0x34, 0x49, &st, 1) || !(st & 0x0C)) return false;
    board::common::i2cWrite(0x34, 0x49, (uint8_t)(st & 0x0C));   // se borran escribiendo 1
    return st & 0x08;                                             // corta (la larga, bit 2, no hace nada)
#elif defined(BOARD_LCD28B)
    return false;
#else
    uint32_t dur = 0;
#if defined(BOARD_LCD169)
    if (pwr.down && millis() - pwr.since >= PWR_OFF_MS) {          // mantenida: suelta la alimentacion
        setScreen(false);
        digitalWrite(PIN_SYS_EN, LOW);
    }
#endif
    return released(pwr, dur, nullptr) && dur < PWR_MAX_MS;
#endif
}

// true en el flanco de soltar (dur = lo que estuvo pulsado); llama a onLong una vez al pasar de LONG_MS
static bool released(Btn& b, uint32_t& dur, void (*onLong)()) {
    const uint32_t now = millis();
    const bool v = b.read();
    if (v != b.down && now - b.changeMs > 30) {
        b.changeMs = now;
        b.down = v;
        if (v) { b.since = now; b.longFired = false; return false; }
        dur = now - b.since;
        return true;
    }
    if (b.down && onLong && !b.longFired && now - b.since >= LONG_MS) { b.longFired = true; onLong(); }
    return false;
}
static void bootLong() { if (!on) { setScreen(true); return; } tscr::keyOk(); }

void loop() {
    uint32_t dur = 0;
    if (released(boot, dur, bootLong) && dur < LONG_MS) {
        if (!on) setScreen(true);
        else if (tscr::active()) tscr::keyNext();
        else tscr::show();
    }
    if (pwrShort()) {
        if (emg::open()) { emg::silence(); setScreen(true); }
        else setScreen(!on);
    }
    const uint32_t a = snd::lastAlertMs();
    if (a != seenAlert) { seenAlert = a; setScreen(true); }
}
bool screenOn() { return on; }
void wake() { setScreen(true); }
#else
void begin() {}
void loop() {}
bool screenOn() { return true; }
void wake() {}
#endif

}  // namespace watch
