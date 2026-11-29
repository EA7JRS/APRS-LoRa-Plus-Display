/*
 * Copyright (C) 2026 Manuel - EA7JRS
 * SPDX-License-Identifier: GPL-3.0-or-later
 *
 * Manipulador telegrafico de la pantalla (ver cwkey.h).
 */
#include "cwkey.h"
#include <Arduino.h>
#include <Preferences.h>
#include <mutex>
#include <cstdlib>
#include <cstring>
#include <utility>
#include <driver/gpio.h>
#include "cwkey_core.h"
#include "sound.h"
#include "tracker_link.h"
#include "radiocat.h"

namespace cwkey {

#if defined(BOARD_LCD35B)
constexpr int DEF_DIT = 43, DEF_DAH = -1;          // el GPIO44 es el MCLK del ES8311: solo el TXD del UART0 (vertical o punto)
constexpr bool SUPPORTED = true;
#elif defined(BOARD_LCD28B) || defined(BOARD_LCD169) || defined(BOARD_AMOLED206)
constexpr int DEF_DIT = 44, DEF_DAH = 43;          // pads del UART0 (RXD / TXD): la consola de estas placas va por el USB nativo
constexpr bool SUPPORTED = true;
#else
constexpr int DEF_DIT = -1, DEF_DAH = -1;
constexpr bool SUPPORTED = false;
#endif

static bool sup = false;                            // con patillas y sin el CAT de la emisora en ellas (radiocat)
static std::mutex mx;
static Status st;                                   // lo protege mx (salvo los campos que solo escribe la tarea)
static volatile bool remoteOk = false, cfgDirty = true;
static cwk::Keyer keyer;
static cwk::Decoder decoder;

static void save() {
    Preferences p;
    p.begin("display", false);
    p.putBool("ckOn", st.on); p.putInt("ckMode", st.mode); p.putInt("ckWpm", st.wpm); p.putBool("ckSwap", st.swap);
    p.putInt("ckHz", st.hz); p.putInt("ckDit", st.pinDit); p.putInt("ckDah", st.pinDah);
    p.end();
}

static bool validPin(int p) { return p >= 0 && p <= 48 && GPIO_IS_VALID_GPIO(p); }

static void applyPins(int& dit, int& dah) {
    static int curDit = -1, curDah = -1;
    if (curDit >= 0 && curDit != dit) pinMode(curDit, INPUT);
    if (curDah >= 0 && curDah != dah) pinMode(curDah, INPUT);
    if (validPin(dit)) pinMode(dit, INPUT_PULLUP); else dit = -1;
    if (validPin(dah)) pinMode(dah, INPUT_PULLUP); else dah = -1;
    curDit = dit; curDah = dah;
}

static void task(void*) {
    cwk::Debounce dbDit(4), dbDah(4);
    int dit = -1, dah = -1;
    bool on = false, swap = false, tone = true, last = false, wasRemote = false;
    for (;;) {
        if (cfgDirty) {                                     // ajustes cambiados desde la interfaz
            std::lock_guard<std::mutex> g(mx);
            cfgDirty = false;
            dit = st.pinDit; dah = st.pinDah;
            on = st.on && sup;
            swap = st.swap;
            keyer.setMode((cwk::Mode)st.mode);
            keyer.setWpm(st.wpm);
            tone = st.hz > 0;
            if (tone) snd::setSidetoneHz(st.hz);
            if (on) applyPins(dit, dah);
            st.pinDit = dit; st.pinDah = dah;
        }
        if (!on || (dit < 0 && dah < 0)) {
            if (last) { last = false; if (tone) snd::sidetone(false); if (wasRemote) trk::send(cwk::keyLine(millis(), false)); }
            vTaskDelay(pdMS_TO_TICKS(100));
            continue;
        }
        const uint32_t now = millis();
        bool a = dbDit.update(now, dit >= 0 && digitalRead(dit) == LOW);
        bool b = dbDah.update(now, dah >= 0 && digitalRead(dah) == LOW);
        if (swap) std::swap(a, b);
        const bool down = keyer.update(now, a, b);
        const bool remote = remoteOk;
        if (down != last) {
            last = down;
            if (tone) snd::sidetone(down);
            if (remote) trk::send(cwk::keyLine(now, down));
            if (down) decoder.keyDown(now); else decoder.keyUp(now);
            std::lock_guard<std::mutex> g(mx);
            st.down = down;
            st.lastMs = now ? now : 1;
            st.pending = decoder.pending();
        } else if (last && remote && !wasRemote) {
            trk::send(cwk::keyLine(now, true));             // el tracker acaba de aceptar: que sepa que la linea esta abajo
        }
        wasRemote = remote;
        static uint32_t tTick = 0;
        if (now - tTick >= 5) {                             // el decodificador, cada 5 ms
            tTick = now;
            const std::string out = decoder.tick(now);
            if (!out.empty()) {
                std::lock_guard<std::mutex> g(mx);
                st.sent += out;
                if (st.sent.size() > 160) st.sent.erase(0, st.sent.size() - 160);
                st.pending = decoder.pending();
                st.estWpm = decoder.wpm();
            }
        }
        vTaskDelay(1);
    }
}

void begin() {
    sup = SUPPORTED && !rcat::pinsForCat();             // los pads del UART0 son del manipulador o del CAT de la emisora
    Preferences p;
    p.begin("display", true);
    st.supported = sup;
    st.on = p.getBool("ckOn", sup);              // encendido de serie: sin nada enchufado las entradas quedan arriba
    st.mode = p.getInt("ckMode", cwk::IAMBIC_B);
    st.wpm = cwk::clampWpm(p.getInt("ckWpm", 20));
    st.swap = p.getBool("ckSwap", false);
    st.hz = p.getInt("ckHz", 700);
    st.pinDit = p.getInt("ckDit", DEF_DIT);
    st.pinDah = p.getInt("ckDah", DEF_DAH);
    p.end();
    decoder = cwk::Decoder(st.wpm);
    if (!sup) { if (SUPPORTED) Serial.println("[key] sin manipulador: los pads del UART0 son del CAT de la emisora"); return; }
    xTaskCreatePinnedToCore(task, "cwkey", 3072, nullptr, 3, nullptr, 1);
    Serial.printf("[key] manipulador %s: punto GPIO%d, raya GPIO%d, %s, %d wpm\n", st.on ? "encendido" : "apagado", st.pinDit,
                  st.pinDah, cwk::modeName(st.mode), st.wpm);
}

void setRemote(bool ok) {
    if (ok && !remoteOk && sup) trk::send(cwk::kcfgLine(150));
    remoteOk = ok;
    std::lock_guard<std::mutex> g(mx);
    st.remote = ok;
}

Status status() { std::lock_guard<std::mutex> g(mx); return st; }

template <class F> static void change(F f) {
    { std::lock_guard<std::mutex> g(mx); f(); }
    cfgDirty = true;
    save();
}
void setOn(bool on) { change([&] { st.on = on; }); }
void setMode(int m) { change([&] { st.mode = m < 0 ? 0 : m > 2 ? 2 : m; }); }
void setWpm(int w) { change([&] { st.wpm = cwk::clampWpm(w); }); }
void setSwap(bool s) { change([&] { st.swap = s; }); }
void setHz(int hz) { change([&] { st.hz = hz <= 0 ? 0 : hz < 300 ? 300 : hz > 1200 ? 1200 : hz; }); }   // 0 = sin tono local
void setPins(int dit, int dah) { change([&] { st.pinDit = dit; st.pinDah = dah; }); }
void clearText() { std::lock_guard<std::mutex> g(mx); st.sent.clear(); }

bool console(const char* l) {
    if (strncmp(l, "KEY", 3) != 0) return false;
    if (!strncmp(l, "KEY PINS ", 9)) {
        char* e;
        const long a = strtol(l + 9, &e, 10), b = strtol(e, nullptr, 10);
        setPins((int)a, (int)b);
    } else if (!strcmp(l, "KEY ON")) setOn(true);
    else if (!strcmp(l, "KEY OFF")) setOn(false);
    else if (strcmp(l, "KEY?") != 0) return false;
    delay(150);                                             // que la tarea aplique las patillas (duerme 100 ms si esta apagado)
    const Status s = status();
    Serial.printf("KEY %s dit=%d dah=%d mode=%s wpm=%d swap=%d hz=%d remote=%d\n", !s.supported ? "unsupported" : s.on ? "on" : "off",
                  s.pinDit, s.pinDah, cwk::modeName(s.mode), s.wpm, s.swap, s.hz, s.remote);
    return true;
}

}  // namespace cwkey
