/*
 * Copyright (C) 2026 Manuel - EA7JRS
 * SPDX-License-Identifier: GPL-3.0-or-later
 *
 * Buses del barco en las placas de 7" (ver marine.h).
 */
#include "marine.h"
#include <Arduino.h>
#include <Preferences.h>
#include "board.h"
#if defined(BOARD_LCD7B) || defined(BOARD_LCD7)
#include <driver/twai.h>
#endif

namespace marine {

static Config cfg;
static Stats st;

#if defined(BOARD_LCD7B) || defined(BOARD_LCD7)
constexpr int CAN_TX = 20, CAN_RX = 19;
#if defined(BOARD_LCD7B)
constexpr int RS_RX = 15, RS_TX = 16;                             // 05_RS485.ino de Waveshare (7B)
#else
constexpr int RS_RX = 16, RS_TX = 15;                             // wiki de la LCD-7: GPIO16 RS485_RXD
#endif
static bool canInstalled = false, rsOn = false;

bool available() { return true; }

static void canStop() {
    if (!canInstalled) return;
    twai_stop();
    twai_driver_uninstall();
    canInstalled = false;
    st.canUp = false;
}
static void canStart() {
    board::setCanMode(true);                                      // EXIO5 alto: las patillas 19 / 20 van al transceptor CAN
    twai_general_config_t g = TWAI_GENERAL_CONFIG_DEFAULT((gpio_num_t)CAN_TX, (gpio_num_t)CAN_RX, TWAI_MODE_NORMAL);
    g.rx_queue_len = 64;
    g.tx_queue_len = 0;                                           // nunca emite
    const twai_timing_config_t t = TWAI_TIMING_CONFIG_250KBITS(); // NMEA 2000
    const twai_filter_config_t f = TWAI_FILTER_CONFIG_ACCEPT_ALL();
    if (twai_driver_install(&g, &t, &f) != ESP_OK) { Serial.println("[marine] TWAI no se instala"); return; }
    if (twai_start() != ESP_OK) { twai_driver_uninstall(); Serial.println("[marine] TWAI no arranca"); return; }
    canInstalled = true;
    st.canUp = true;
    Serial.println("[marine] NMEA 2000 (CAN 250 kbit/s) escuchando");
}

static void apply() {
    canStop();
    if (cfg.can) canStart();
    else board::setCanMode(false);
    if (rsOn) { Serial1.end(); rsOn = false; }
    if (cfg.rsBaud > 0) {
        Serial1.setRxBufferSize(2048);
        Serial1.begin(cfg.rsBaud, SERIAL_8N1, cfg.rsSwap ? RS_TX : RS_RX, cfg.rsSwap ? RS_RX : RS_TX);
        rsOn = true;
        Serial.printf("[marine] RS485 a %d baudios (RX GPIO%d)\n", cfg.rsBaud, cfg.rsSwap ? RS_TX : RS_RX);
    }
}

void begin() {
    Preferences p;
    p.begin("display", true);
    cfg.can = p.getBool("canOn", false);
    cfg.rsBaud = p.getInt("rsBaud", 0);
    cfg.rsSwap = p.getBool("rsSwap", false);
    p.end();
    apply();
}

void setConfig(const Config& c) {
    cfg = c;
    Preferences p;
    p.begin("display", false);
    p.putBool("canOn", cfg.can); p.putInt("rsBaud", cfg.rsBaud); p.putBool("rsSwap", cfg.rsSwap);
    p.end();
    apply();
}

int readSerial(uint8_t* buf, int n) {
    if (!rsOn) return 0;
    int k = 0;
    while (k < n && Serial1.available()) buf[k++] = (uint8_t)Serial1.read();
    st.rsBytes += (uint32_t)k;
    return k;
}

bool readCan(uint32_t& id, uint8_t* d, int& len) {
    if (!canInstalled) return false;
    twai_message_t m;
    while (twai_receive(&m, 0) == ESP_OK) {
        if (!m.extd || m.rtr) continue;                           // NMEA 2000 = identificador de 29 bits
        id = m.identifier;
        len = m.data_length_code > 8 ? 8 : m.data_length_code;
        for (int i = 0; i < len; i++) d[i] = m.data[i];
        st.canFrames++;
        return true;
    }
    static uint32_t checked = 0;
    if (millis() - checked > 2000) {                              // bus apagado por errores: se recupera solo
        checked = millis();
        twai_status_info_t s;
        if (twai_get_status_info(&s) == ESP_OK) {
            st.canErrors = s.bus_error_count;
            st.canUp = s.state == TWAI_STATE_RUNNING;
            if (s.state == TWAI_STATE_BUS_OFF) twai_initiate_recovery();
            else if (s.state == TWAI_STATE_STOPPED) twai_start();
        }
    }
    return false;
}
#else
bool available() { return false; }
void begin() {}
void setConfig(const Config& c) { cfg = c; }
int readSerial(uint8_t*, int) { return 0; }
bool readCan(uint32_t&, uint8_t*, int&) { return false; }
#endif

const Config& config() { return cfg; }
const Stats& stats() { return st; }

}  // namespace marine
