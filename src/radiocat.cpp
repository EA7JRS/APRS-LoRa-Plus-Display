/*
 * Copyright (C) 2026 Manuel - EA7JRS
 * SPDX-License-Identifier: GPL-3.0-or-later
 *
 * CAT de una emisora (ver radiocat.h): los motores de APRS LoRa+ Rotor (rc_cat.h) por los pads del UART0 o por rigctld.
 */
#include "radiocat.h"
#include <Arduino.h>
#include <Preferences.h>
#include <WiFi.h>
#include <mutex>
#include <cstring>
#include <cstdlib>
#include "rc_cat.h"

namespace rcat {

#if defined(BOARD_LCD28B) || defined(BOARD_LCD169) || defined(BOARD_AMOLED206)
constexpr bool HAS_UART = true;
#else
constexpr bool HAS_UART = false;                           // 7B / LCD-7: UART0 = CH343; 3.5B: GPIO44 = MCLK del altavoz
#endif
constexpr int PIN_TX = 43, PIN_RX = 44;                     // pads del UART0 (TXD / RXD)

static std::mutex mx;                                       // motor, configuracion y estado (la tarea y la interfaz)
static Config cfg, live;                                    // la guardada / la que usa la tarea
static RC::CatEngine* eng = nullptr;
static volatile bool reconfig = false, restartNeeded = false, started = false;
static std::string netState;
static uint32_t rev = 1;
static RC::CatState last;

bool uartAvailable() { return HAS_UART; }

static void load(Config& c) {
    Preferences p;
    p.begin("display", true);
    c.link = p.getInt("catLink", OFF);
    c.proto = p.getInt("catProto", RC::CAT_YAESU);
    c.baud = p.getInt("catBaud", 4800);
    c.stop2 = p.getBool("catStop2", true);
    c.civ = p.getInt("catCiv", 0x94);
    p.getString("catHost", c.host, sizeof c.host);
    c.port = p.getInt("catPort", 4532);
    p.end();
    if (c.link == UART && !HAS_UART) c.link = OFF;
}

bool pinsForCat() {
    if (!HAS_UART) return false;
    Config c;
    load(c);
    return c.link == UART;
}

const Config& config() { return cfg; }
bool active() { return cfg.link != OFF; }

bool setConfig(const Config& c) {
    Config n = c;
    if (n.link == UART && !HAS_UART) n.link = OFF;
    const bool restart = HAS_UART && ((n.link == UART) != (live.link == UART));   // live: lo que tienen los pads desde el arranque
    {
        Preferences p;
        p.begin("display", false);
        p.putInt("catLink", n.link); p.putInt("catProto", n.proto); p.putInt("catBaud", n.baud); p.putBool("catStop2", n.stop2);
        p.putInt("catCiv", n.civ); p.putString("catHost", n.host); p.putInt("catPort", n.port);
        p.end();
    }
    std::lock_guard<std::mutex> g(mx);
    cfg = n;
    restartNeeded = restart;                                // los pads del UART0 cambian de dueño al reiniciar (manipulador / CAT)
    if (!restart) reconfig = true;
    return restart;
}

const char* protoName(int p) { return RC::catProtoName(p); }

// --- la tarea -------------------------------------------------------------------------------------------------------------
static WiFiClient cl;

static void apply(uint32_t now) {                            // con mx tomado
    if (eng) { delete eng; eng = nullptr; }
    if (live.link == UART) Serial1.end();
    if (cl.connected()) cl.stop();
    live = cfg;
    if (live.link == OFF) { netState.clear(); return; }
    eng = RC::makeCat(live.link == NET ? (int)RC::CAT_RIGCTL : live.proto, (uint8_t)live.civ);
    if (!eng) { live.link = OFF; return; }
    eng->allowPtt = false;
    if (live.link == UART) {
        Serial1.begin(live.baud, live.stop2 ? SERIAL_8N2 : SERIAL_8N1, PIN_RX, PIN_TX);
        Serial.printf("[cat] %s por el UART0: %d baudios, 8N%d (TX GPIO%d, RX GPIO%d)\n", RC::catProtoName(live.proto), live.baud,
                      live.stop2 ? 2 : 1, PIN_TX, PIN_RX);
    } else {
        netState = "waiting for Wi-Fi";
        Serial.printf("[cat] rigctld en %s:%d\n", live.host, live.port);
    }
    (void)now;
}

static void bump() {                                         // con mx tomado: el estado cambio
    const RC::CatState& s = eng->state();
    if (s.link != last.link || s.freq != last.freq || s.mode != last.mode || s.smeter != last.smeter || s.ptt != last.ptt ||
        s.vfo != last.vfo || s.split != last.split || s.txFreq != last.txFreq) { last = s; rev++; }
}

static void task(void*) {
    uint32_t lastTry = 0;
    bool wasConn = false;
    for (;;) {
        const uint32_t now = millis();
        std::string out;
        {
            std::lock_guard<std::mutex> g(mx);
            if (reconfig) { reconfig = false; apply(now); wasConn = false; lastTry = 0; }
        }
        if (live.link == OFF || !eng) { vTaskDelay(pdMS_TO_TICKS(100)); continue; }
        if (live.link == NET) {
            if (WiFi.status() != WL_CONNECTED || !live.host[0]) {
                if (wasConn) { cl.stop(); std::lock_guard<std::mutex> g(mx); eng->onDisconnect(); bump(); wasConn = false; }
                { std::lock_guard<std::mutex> g(mx); netState = live.host[0] ? "waiting for Wi-Fi" : "no rigctld address"; }
                vTaskDelay(pdMS_TO_TICKS(500));
                continue;
            }
            if (!cl.connected()) {
                if (wasConn) { std::lock_guard<std::mutex> g(mx); eng->onDisconnect(); bump(); wasConn = false; netState = "link lost"; }
                if (lastTry && now - lastTry < 5000) { vTaskDelay(pdMS_TO_TICKS(100)); continue; }
                lastTry = now ? now : 1;
                { std::lock_guard<std::mutex> g(mx); netState = "connecting"; }
                const bool ok = cl.connect(live.host, (uint16_t)live.port, 1500);       // bloquea como mucho 1,5 s (en esta tarea)
                std::lock_guard<std::mutex> g(mx);
                if (ok) { cl.setNoDelay(true); eng->onConnect(millis()); wasConn = true; netState = "connected"; }
                else netState = "no answer";
                continue;
            }
        }
        {
            std::lock_guard<std::mutex> g(mx);
            eng->tick(now, out);
        }
        if (!out.empty()) {
            if (live.link == UART) Serial1.write((const uint8_t*)out.data(), out.size());
            else cl.write((const uint8_t*)out.data(), out.size());
        }
        uint8_t buf[128];
        int n = 0;
        if (live.link == UART) { while (n < (int)sizeof buf && Serial1.available()) buf[n++] = (uint8_t)Serial1.read(); }
        else { const int a = cl.available(); if (a > 0) n = cl.read(buf, a > (int)sizeof buf ? (int)sizeof buf : a); }
        {
            std::lock_guard<std::mutex> g(mx);
            if (n > 0) eng->feed(buf, (size_t)n, millis());
            bump();
        }
        vTaskDelay(pdMS_TO_TICKS(10));
    }
}

void begin() {
    load(cfg);
    live.link = HAS_UART && cfg.link == UART ? UART : OFF;  // lo que tenian los pads al arrancar
    reconfig = true;
    if (!started && xTaskCreatePinnedToCore(task, "rcat", 4096, nullptr, 2, nullptr, 0) == pdPASS) started = true;
    if (cfg.link != OFF) Serial.printf("[cat] enlace %s\n", cfg.link == UART ? "UART0" : "rigctld");
}

State state() {
    std::lock_guard<std::mutex> g(mx);
    State s;
    if (!eng) return s;
    const RC::CatState& c = eng->state();
    s.link = c.link; s.freq = c.freq; s.txFreq = c.txFreq; s.mode = c.mode; s.vfo = c.vfo; s.ptt = c.ptt; s.split = c.split; s.smeter = c.smeter;
    return s;
}

std::string status() {
    std::lock_guard<std::mutex> g(mx);
    char b[96];
    if (restartNeeded) return "Restart the display to change the UART pads (CW key / radio CAT)";
    if (cfg.link == OFF) return "Off";
    const bool ok = eng && eng->state().link;
    if (cfg.link == UART) snprintf(b, sizeof b, "%s · UART %d 8N%d · %s", RC::catProtoName(cfg.proto), cfg.baud, cfg.stop2 ? 2 : 1, ok ? "OK" : "no answer");
    else snprintf(b, sizeof b, "rigctld %s:%d · %s", cfg.host[0] ? cfg.host : "?", cfg.port, ok ? "OK" : netState.c_str());
    return b;
}

bool setFreq(uint64_t hz) {
    std::lock_guard<std::mutex> g(mx);
    if (!eng || hz < 100000 || hz > 3000000000ULL) return false;
    return eng->setFreq(hz);
}
bool step(int64_t hz) {
    std::lock_guard<std::mutex> g(mx);
    if (!eng || !eng->state().freq) return false;
    const int64_t f = (int64_t)eng->state().freq + hz;
    return f > 100000 && eng->setFreq((uint64_t)f);
}
bool setMode(const char* m) { std::lock_guard<std::mutex> g(mx); return eng && m && eng->setMode(m); }
bool toggleVfo() { std::lock_guard<std::mutex> g(mx); return eng && eng->toggleVfo(); }
uint32_t revision() { std::lock_guard<std::mutex> g(mx); return rev; }

bool console(const char* l) {
    if (strncmp(l, "CAT", 3) != 0) return false;
    if (!strncmp(l, "CAT FREQ ", 9)) setFreq(strtoull(l + 9, nullptr, 10));
    else if (!strncmp(l, "CAT MODE ", 9)) setMode(l + 9);
    else if (!strncmp(l, "CAT NET ", 8)) {                  // CAT NET <host> [puerto]
        Config c = cfg;
        char host[40] = "";
        int port = 4532;
        sscanf(l + 8, "%39s %d", host, &port);
        snprintf(c.host, sizeof c.host, "%s", host);
        c.port = port > 0 && port < 65536 ? port : 4532;
        c.link = NET;
        setConfig(c);
    } else if (!strcmp(l, "CAT UART")) { Config c = cfg; c.link = UART; if (setConfig(c)) Serial.println("CAT: restart to use the UART pads"); }
    else if (!strcmp(l, "CAT OFF")) { Config c = cfg; c.link = OFF; setConfig(c); }
    else if (strcmp(l, "CAT?") != 0) return false;
    delay(100);
    const State s = state();
    Serial.printf("CAT %s freq=%llu mode=%s vfo=%c s=%d\n", status().c_str(), (unsigned long long)s.freq, s.mode.c_str(), s.vfo, s.smeter);
    return true;
}

}  // namespace rcat
