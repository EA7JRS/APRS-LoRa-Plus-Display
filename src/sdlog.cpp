/*
 * Copyright (C) 2026 Manuel - EA7JRS
 * SPDX-License-Identifier: GPL-3.0-or-later
 *
 * Registro en la microSD (ver sdlog.h).
 */
#include "sdlog.h"
#include <Arduino.h>
#include <Preferences.h>
#include <cstring>
#include <deque>
#include <mutex>
#include <ctime>
#include "board.h"
#if !defined(UI_RADIO) && !defined(BOARD_LCD169)
#define SDLOG_BOARD 1
#if defined(BOARD_LCD7B) || defined(BOARD_LCD7)
#include <SD.h>
#include <SPI.h>
#else
#include <SD_MMC.h>
#endif
#endif

namespace sdlog {

static std::mutex mx;
static Status st;                         // lo protege mx
static bool on = true;

#ifdef SDLOG_BOARD
static std::deque<std::string> q;
static fs::FS* fsys = nullptr;

static bool mount() {
#if defined(BOARD_LCD7B) || defined(BOARD_LCD7)
    board::sdSelect(true);                                        // CS de la TF por el expansor (queda seleccionada)
    static SPIClass spi(HSPI);
    spi.begin(12, 13, 11, -1);
    if (!SD.begin(6, spi, 20000000) || SD.cardType() == CARD_NONE) return false;   // GPIO6 de pega: la libreria quiere un CS
    fsys = &SD;
    st.freeMb = (uint32_t)((SD.totalBytes() - SD.usedBytes()) / 1048576ULL);
#else
#if defined(BOARD_LCD35B)
    SD_MMC.setPins(11, 10, 9);
#elif defined(BOARD_LCD28B)
    SD_MMC.setPins(2, 1, 42);
#else                                                             // AMOLED 2.06
    pinMode(17, OUTPUT); digitalWrite(17, HIGH);                  // D3 / CS arriba: modo SD
    SD_MMC.setPins(2, 1, 3);
#endif
    bool ok = SD_MMC.begin("/sdcard", true) && SD_MMC.cardType() != CARD_NONE;
#if defined(BOARD_LCD28B)
    if (!ok) { SD_MMC.end(); board::sdSelect(true); delay(50); ok = SD_MMC.begin("/sdcard", true) && SD_MMC.cardType() != CARD_NONE; }   // P3 al otro nivel
#endif
    if (!ok) return false;
    fsys = &SD_MMC;
    st.freeMb = (uint32_t)((SD_MMC.totalBytes() - SD_MMC.usedBytes()) / 1048576ULL);
#endif
    if (!fsys->exists("/aprslora")) fsys->mkdir("/aprslora");
    return true;
}

static void task(void*) {
    for (;;) {
        std::string line;
        {
            std::lock_guard<std::mutex> g(mx);
            if (!q.empty()) { line = std::move(q.front()); q.pop_front(); }
        }
        if (line.empty()) { delay(200); continue; }
        const time_t t = time(nullptr);
        struct tm u;
        gmtime_r(&t, &u);
        char path[32], stamp[24];
        if (t > 1704067200) {
            snprintf(path, sizeof path, "/aprslora/%04d%02d%02d.log", u.tm_year + 1900, u.tm_mon + 1, u.tm_mday);
            snprintf(stamp, sizeof stamp, "%04d-%02d-%02d %02d:%02d:%02d ", u.tm_year + 1900, u.tm_mon + 1, u.tm_mday, u.tm_hour, u.tm_min, u.tm_sec);
        } else {
            snprintf(path, sizeof path, "/aprslora/nodate.log");
            snprintf(stamp, sizeof stamp, "%lu ", (unsigned long)(millis() / 1000));
        }
        File f = fsys->open(path, FILE_APPEND);
        std::lock_guard<std::mutex> g(mx);
        if (!f) { st.error = "cannot write " + std::string(path); continue; }
        f.print(stamp);
        f.print(line.c_str());
        f.print('\n');
        f.close();
        st.lines++;
        st.file = path;
        st.error.clear();
    }
}

void begin() {
    Preferences p;
    p.begin("display", true);
    on = p.getBool("sdLog", true);
    p.end();
    st.on = on;
    st.card = mount();
    Serial.printf("[sd] %s\n", st.card ? "tarjeta lista: registro en /aprslora" : "sin tarjeta");
    if (st.card) xTaskCreatePinnedToCore(task, "sdlog", 4096, nullptr, 1, nullptr, 0);
}
bool available() { return true; }

static void push(std::string s) {
    std::lock_guard<std::mutex> g(mx);
    if (!st.card || !on || q.size() >= 64) return;
    q.push_back(std::move(s));
}
#else
void begin() {}
bool available() { return false; }
static void push(std::string) {}
#endif

void event(const std::string& l) {
    // solo lo que se quiere guardar (no los eventos de estado que llegan cada segundo)
    static const char* const KEEP[] = {"\"e\":\"msg\"", "\"e\":\"satfr\"", "\"e\":\"dapnet\"", "\"e\":\"alert\"", "\"e\":\"eai\"", "\"e\":\"cwrx\""};
    for (const char* k : KEEP)
        if (l.find(k) != std::string::npos) {
            if (!strcmp(k, "\"e\":\"satfr\"") && l.find("\"d\":") == std::string::npos) return;   // sin trama
            if (!strcmp(k, "\"e\":\"cwrx\"") && l.find("\"t\":") == std::string::npos) return;    // sin texto
            push(l);
            return;
        }
}
void text(const char* kind, const std::string& data) { push(std::string(kind) + " " + data); }

Status status() { std::lock_guard<std::mutex> g(mx); return st; }
void setOn(bool v) {
    on = v;
    { std::lock_guard<std::mutex> g(mx); st.on = v; }
    Preferences p;
    p.begin("display", false);
    p.putBool("sdLog", v);
    p.end();
}

}  // namespace sdlog
