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

namespace watch {

#if defined(BOARD_AMOLED206)
constexpr int PIN_BOOT = 0, PIN_PWR = 10;
constexpr uint32_t LONG_MS = 600, PWR_MAX_MS = 1500;            // PWR mas largo no hace nada (a los 6 s apaga el AXP2101)
static bool on = true;
static uint32_t seenAlert = 0;

struct Btn {
    int pin; bool activeHigh;
    bool down = false, longFired = false;
    uint32_t since = 0, changeMs = 0;
    // 1 = pulsado ahora, 0 = suelto (con 30 ms contra rebotes)
    bool read() { const bool v = digitalRead(pin) == (activeHigh ? HIGH : LOW); return v; }
};
static Btn boot{PIN_BOOT, false}, pwr{PIN_PWR, true};

static void setScreen(bool v) {
    if (v == on) return;
    on = v;
    board::setBacklight(on ? ui::backlightLevel() : 0);
}

void begin() {
    pinMode(PIN_BOOT, INPUT_PULLUP);
    pinMode(PIN_PWR, INPUT);                                      // pull-up externo e inversor en la placa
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
    if (released(pwr, dur, nullptr) && dur < PWR_MAX_MS) {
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
