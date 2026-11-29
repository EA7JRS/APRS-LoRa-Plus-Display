/*
 * Copyright (C) 2026 Manuel - EA7JRS
 * SPDX-License-Identifier: GPL-3.0-or-later
 *
 * APRS LoRa+ Display: pantalla tactil (Waveshare ESP32-S3-Touch-LCD-7B, -3.5B/3.5B-C, -2.8B o -1.69) que se conecta por BLE
 * al tracker APRS LoRa+. La placa la elige el entorno de PlatformIO (src/board.h).
 */
#include <Arduino.h>
#include <cstring>
#include <esp_heap_caps.h>
#include <Preferences.h>
#include <lvgl.h>
#include "board.h"
#include "boat_link.h"
#include "alerts_net.h"
#include "protocol.h"
#include "tracker_link.h"
#include "ui.h"
#include "tscr.h"
#include "sound.h"
#include "watch.h"
#include "cwkey.h"
#include "radiocat.h"
#include "satupd.h"
#include "imu.h"
#include "sdlog.h"
#include "camera.h"
#include "tsync.h"
#include "tides_net.h"
#include "net.h"
#ifdef UI_RADIO
#include "net7.h"
#include "settings.h"
#endif

// LVGL 9 dibuja cada nivel de objetos con dos funciones que se llaman entre si (refr_obj / lv_obj_redraw)
// y con las pestanas anidadas no cabe en los 8 KB de serie de loop(): reinicio en bucle con
// "Stack canary watchpoint triggered (loopTask)" (7B, 5.4.1). 32 KB salen de la RAM interna.
SET_LOOP_TASK_STACK_SIZE(32 * 1024);

static proto::Model model;
static lv_display_t* disp = nullptr;

// La placa avisa cuando ya se puede reutilizar el buffer (al momento en los paneles RGB, al acabar el DMA en los SPI)
static void drawDone() { lv_display_flush_ready(disp); }

// Paleta elegida en Settings: se guarda y se arranca de nuevo para montar la interfaz con ella
static int loadTheme() {
    Preferences p;
    p.begin("display", true);
    int t = p.getInt("theme", ui::THEME_APP);
    p.end();
    return t;
}
static void saveTheme(int t) {
#ifndef UI_RADIO                                        // la 7B v2 guarda la suya en sus ajustes (settings.cpp)
    Preferences p;
    p.begin("display", false);
    p.putInt("theme", t);
    p.end();
#endif
    Serial.printf("[main] paleta %d: reinicio\n", t);
    delay(100);
    ESP.restart();
}

// Pantalla del tracker (placas pequenas): se recuerda si estaba abierta; de serie en la 1.69 y la 2.8B
static bool loadTscr() {
    Preferences p;
    p.begin("display", true);
#if defined(BOARD_LCD169) || defined(BOARD_LCD28B) || defined(BOARD_AMOLED206)
    const bool v = p.getBool("tscr", true);
#else
    const bool v = p.getBool("tscr", false);
#endif
    p.end();
    return v;
}
static void saveTscr(bool on) {
    Preferences p;
    p.begin("display", false);
    if (p.getBool("tscr", !on) != on) p.putBool("tscr", on);
    p.end();
}

// Tema de la pantalla del tracker (claro / oscuro / automatico / nocturno rojo, verde o azul)
static int loadTscrTheme() {
    Preferences p;
    p.begin("display", true);
    const int v = p.getInt("tscrth", 0);
    p.end();
    return v;
}
static void saveTscrTheme(int t) {
    Preferences p;
    p.begin("display", false);
    p.putInt("tscrth", t);
    p.end();
}

// Reloj propio (PCF85063): da la hora al arrancar hasta que llegue el GPS del tracker o NTP, y se corrige con ellos cada hora
static void clockLoop() {
#ifndef UI_RADIO
    static bool first = true;
    static uint32_t tWrite = 0;
    if (first) {
        first = false;
        int64_t t;
        if (board::rtcGet(t)) { tsync::offer(plotter::TimeSource::Rtc, t); Serial.printf("[rtc] hora del reloj de la placa: %lld\n", (long long)t); }
    }
    // hora buena del tracker (GPS / NTP) en el evento view
    static int64_t lastView = 0;
    if (model.view.ok && model.view.t && model.view.t != lastView) {
        lastView = model.view.t;
        tsync::offer(model.view.ts == "GPS" ? plotter::TimeSource::Gps : plotter::TimeSource::Ntp, model.view.t + (int64_t)((millis() - model.view.atMs) / 1000));
    }
    const tsync::Status st = tsync::status();
    if (st.source != plotter::TimeSource::None && st.source != plotter::TimeSource::Rtc && (!tWrite || millis() - tWrite > 3600000UL)) {
        const int64_t now = tsync::now();
        if (now && board::rtcSet(now)) { tWrite = millis(); Serial.println("[rtc] reloj de la placa puesto en hora"); }
    }
#endif
}

static void flush(lv_display_t* d, const lv_area_t* a, uint8_t* px) {
    if (board::swapBytes()) lv_draw_rgb565_swap(px, (uint32_t)lv_area_get_width(a) * lv_area_get_height(a));
#ifdef BOARD_FRAME_PUSH
    const bool last = lv_display_flush_is_last(d);     // antes de draw(): draw() da el buffer por terminado
    board::draw(a->x1, a->y1, a->x2, a->y2, px);
    if (last) board::frameEnd();
#else
    (void)d;
    board::draw(a->x1, a->y1, a->x2, a->y2, px);
#endif
}

static void readTouch(lv_indev_t*, lv_indev_data_t* data) {
    static int lx = 0, ly = 0;
    static bool pressed = false, swallow = false;
    int x, y;
    int r = board::touch(x, y);
    if (!watch::screenOn()) {                          // pantalla apagada (AMOLED 2.06): el toque solo la enciende
        if (r == 1) { watch::wake(); swallow = true; }
        pressed = false;
        data->state = LV_INDEV_STATE_RELEASED;
        return;
    }
    if (swallow) { if (r == 0) swallow = false; data->state = LV_INDEV_STATE_RELEASED; return; }
    if (r == 1) { lx = x; ly = y; pressed = true; }
    else if (r == 0) pressed = false;
    data->point.x = lx; data->point.y = ly;
    data->state = pressed ? LV_INDEV_STATE_PRESSED : LV_INDEV_STATE_RELEASED;
}

static uint32_t tickMs() { return millis(); }
#ifdef BOARD_EVEN_AREAS
// Paneles AMOLED (CO5300): la zona a redibujar empieza en columna y fila pares y tiene ancho y alto pares
static void evenArea(lv_event_t* e) {
    lv_area_t* a = (lv_area_t*)lv_event_get_param(e);
    a->x1 &= ~1; a->y1 &= ~1;
    a->x2 |= 1; a->y2 |= 1;
    if (a->x2 >= board::W) a->x2 = board::W - 1;
    if (a->y2 >= board::H) a->y2 = board::H - 1;
}
#endif

// RAM interna (la que piden WiFi, Bluetooth, las pilas de las tareas y el sistema) y PSRAM, por el puerto serie
static void memLog(const char* when) {
    Serial.printf("[mem] %s: interna %u KB libres (bloque mayor %u KB), PSRAM %u KB libres\n", when,
                  (unsigned)(heap_caps_get_free_size(MALLOC_CAP_INTERNAL) / 1024),
                  (unsigned)(heap_caps_get_largest_free_block(MALLOC_CAP_INTERNAL) / 1024),
                  (unsigned)(heap_caps_get_free_size(MALLOC_CAP_SPIRAM) / 1024));
}

void setup() {
    Serial.begin(115200);
    Serial.println("\n=== APRS LoRa+ Display " DISPLAY_VERSION " (" BOARD_ENV ") ===");
    Serial.println("[INFO][Main] APRS LoRa+ (c) 2026 Manuel - EA7JRS");      // la misma linea en todos los equipos APRS LoRa+
    bool ok = board::begin();
    memLog("placa");

    lv_init();
    lv_tick_set_cb(tickMs);

    // Dos buffers parciales (LVGL dibuja en uno mientras el otro va al panel)
    const uint32_t bytes = (uint32_t)board::W * board::drawLines() * 2;
    void* b1 = board::allocDrawBuffer(bytes);
    void* b2 = board::allocDrawBuffer(bytes);
    if (!b1 || !b2) Serial.println("[main] sin memoria para los buffers de LVGL");
    disp = lv_display_create(board::W, board::H);
    board::setDrawDone(drawDone);
    lv_display_set_color_format(disp, LV_COLOR_FORMAT_RGB565);
    lv_display_set_flush_cb(disp, flush);
    lv_display_set_buffers(disp, b1, b2, bytes, LV_DISPLAY_RENDER_MODE_PARTIAL);
#ifdef BOARD_EVEN_AREAS
    lv_display_add_event_cb(disp, evenArea, LV_EVENT_INVALIDATE_AREA, nullptr);
#endif

    lv_indev_t* indev = lv_indev_create();
    lv_indev_set_type(indev, LV_INDEV_TYPE_POINTER);
    lv_indev_set_read_cb(indev, readTouch);

    snd::begin();                                      // altavoz y botones de las placas que los tienen (AMOLED 2.06)
    watch::begin();
    rcat::begin();                                     // emisora por CAT (pads del UART0 o rigctld): antes que el manipulador
    cwkey::begin();                                    // manipulador telegrafico en las patillas libres (placas pequenas)
    satupd::begin(&model);                             // satelites del tracker al dia por la WiFi de la pantalla
    imu::begin();                                      // QMI8658 de las placas pequenas
    sdlog::begin();                                    // registro en la microSD
    trk::begin();
    memLog("bluetooth");
#ifdef UI_RADIO
    cfg::load();
    board::setBacklight(cfg::get().backlight);
    net7::setModel(&model);
    net7::begin();                                     // WiFi, rotor, DX Cluster, mapas, avisos (src/net7.cpp)
#else
    boat::begin();                                      // red local: WiFi, servidor TCP, UDP (pestana Network)
#endif
    memLog("red");
    ui::begin(&model, loadTheme(), saveTheme);
#ifdef TSCR_ENABLED
    tscr::setThemeStore(loadTscrTheme, saveTscrTheme);
    tscr::begin(&model, loadTscr(), saveTscr);
    tscr::setTides(&tidenet::curve(), tidenet::status);
#endif
    memLog("interfaz");
    if (!ok) Serial.println("La placa no ha arrancado bien: revisar docs/HARDWARE.md");
}

// Peticiones periodicas al tracker (el resto de datos llega solo como eventos)
static void scheduler() {
    static trk::State last = trk::State::Idle;
    static uint32_t tStatus = 0, tHeard = 0, tMsgs = 0;
    trk::State s = trk::state();
    uint32_t now = millis();
    if (s == trk::State::Linked && last != trk::State::Linked) {
        trk::send(proto::cmdSimple("info"));
        trk::send(proto::cmdSimple("status"));
        trk::send(proto::cmdSub(5, 2));                // sensores cada 5 s y GNSS cada 2 s
        trk::send(proto::cmdHeard(0, 12));
#ifdef UI_RADIO
        trk::send(proto::cmdMsgs(0, 20));
        trk::send(proto::cmdSimple("tgtlist"));
#else
        trk::send(proto::cmdMsgs(0, 10));
#endif
        trk::send(proto::cmdAlerts(0, 12));            // avisos oficiales y tiempo espacial (firmware con caps.alerts)
        trk::send(proto::cmdSimple("spacewx"));
        tStatus = tHeard = tMsgs = now;
    }
    if (s != trk::State::Linked && last == trk::State::Linked) { model.revision++; }
    last = s;
    if (s != trk::State::Linked) return;
    if (now - tStatus > 10000) { tStatus = now; trk::send(proto::cmdSimple("status")); }
#ifdef UI_RADIO
    // la lista entera (hasta 20 estaciones y 60 mensajes en el tracker): paginas de 12 y de 20
    if (now - tHeard > (ui::heardVisible() ? 6000u : 20000u)) {
        tHeard = now;
        trk::send(proto::cmdHeard(0, 12));
        if (model.heardTot > 12) trk::send(proto::cmdHeard(12, 12));
    }
    if (now - tMsgs > (ui::messagesVisible() ? 10000u : 30000u)) {
        tMsgs = now;
        for (int f = 0; f < model.msgTot && f < 60; f += 20) trk::send(proto::cmdMsgs(f, 20));
    }
#else
    if (now - tHeard > (ui::heardVisible() || tscr::wantsHeard() ? 5000u : 20000u)) { tHeard = now; trk::send(proto::cmdHeard(0, 12)); }
    if (now - tMsgs > (ui::messagesVisible() || tscr::wantsMsgs() ? 8000u : 30000u)) { tMsgs = now; trk::send(proto::cmdMsgs(0, 10)); }
    static uint32_t tAis = 0;                                        // lista AIS del tracker: con el radar a la vista, cada 10 s
    if (model.info.capAis && (tscr::wantsAis() ? now - tAis > 10000u : now - tAis > 60000u)) { tAis = now; trk::send(proto::cmdAisList(0, 15)); }
#endif
    // la lista de avisos del tracker cambio (evento alertsv) o faltan paginas: se pide
    static uint32_t tAlerts = 0, tSpace = 0;
    if ((model.alertsVerTracker != model.alertsVer || model.alertsPending) && now - tAlerts > 2000) {
        tAlerts = now;
        trk::send(proto::cmdAlerts(model.alertsPending ? (int)model.alerts.size() : 0, 12));
    }
    if (now - tSpace > 15 * 60000u) { tSpace = now; trk::send(proto::cmdSimple("spacewx")); }
}

// Instalador web: por USB contesta a "APRS-INFO?" como el resto de dispositivos APRS LoRa+. Tambien las ordenes del
// manipulador ("KEY PINS 44 43", "KEY ON", "KEY OFF", "KEY?").
static void usbInfo() {
    static char buf[64];
    static uint8_t n = 0;
    while (Serial.available()) {
        char c = (char)Serial.read();
        if (c == '\n' || c == '\r') {
            buf[n] = 0;
            if (n && strcmp(buf, "APRS-INFO?") == 0)
                Serial.println("APRS-LoRa-Plus: device=display board=" BOARD_ENV " version=" DISPLAY_VERSION " chip=ESP32-S3 ota=0");
            else if (n && !rcat::console(buf)) cwkey::console(buf);
            n = 0;
        } else if (n < sizeof(buf) - 1) {
            buf[n++] = c;
        } else {
            n = 0;
        }
    }
}

void loop() {
    usbInfo();
    std::string line;
    int n = 0;
    while (n++ < 20 && trk::poll(line)) {
        model.now = millis();
        proto::applyEvent(model, line.c_str());
        sdlog::event(line);
        // un mensaje nuevo, enviado o con ack cambia el registro: se vuelve a pedir la lista
#ifdef UI_RADIO
        if (line.find("\"e\":\"msg\"") != std::string::npos) for (int f = 0; f < model.msgTot && f < 60; f += 20) trk::send(proto::cmdMsgs(f, 20));
#else
        if (line.find("\"e\":\"msg\"") != std::string::npos) trk::send(proto::cmdMsgs(0, 10));
#endif
    }
    scheduler();
    satupd::loop();
    {                                                   // manipulador: al tracker solo enlazado, en modo MORSE y con manipulador remoto
        static uint32_t tk = 0;
        if (millis() - tk > 200) { tk = millis(); cwkey::setRemote(trk::state() == trk::State::Linked && model.status.mode == 2 && model.info.capRkey); }
    }
#ifdef UI_RADIO
    net7::loop();
#else
    // posicion del tracker a la tabla de datos de la red (por debajo de gpsd, Signal K o NMEA de la red)
    static uint32_t fedRev = 0;
    if (trk::state() == trk::State::Linked && model.gnss.fix && model.revision != fedRev) {
        fedRev = model.revision;
        boat::trackerFix(model.gnss.lat, model.gnss.lon, model.gnss.spd / 1.852, model.gnss.crs, millis());
        if (!model.gnss.utc.empty()) boat::trackerTime(model.gnss.utc.c_str());
    }
    boat::loop(millis());
    {                                                   // NAVTEX de la red a la microSD
        static uint32_t nvLogged = 0;
        const plotter::NavtexLog& nv = boat::navtex();
        if (nv.seq() != nvLogged) {
            nvLogged = nv.seq();
            if (!nv.items().empty()) {
                std::string t = nv.items().front().text;
                for (char& c : t) if (c == '\n' || c == '\r') c = '|';
                sdlog::text("navtex", nv.items().front().id() + " " + t);
            }
        }
    }
    clockLoop();
    tidenet::loop(net::status().wifi, model.gnss.ok && (model.gnss.lat != 0 || model.gnss.lon != 0), model.gnss.lat, model.gnss.lon, tscr::wantsTides());
    {                                                   // avisos oficiales de la WiFi propia (tarea aparte)
        std::vector<plotter::Alert> v;
        plotter::SpaceWx sw;
        if (alertsnet::take(v, sw)) ui::setNetAlerts(v, sw);
    }
#endif
    static uint32_t t = 0;
    if (millis() - t > 300) { t = millis(); ui::update(); }
    if (snd::available()) {                            // avisos sonoros con los tonos del tracker
        static uint32_t ts = 0, tb = 0;
        static int bat = -1;
        static bool chg = false;
        if (!tb || millis() - tb > 30000) { tb = millis(); bat = board::batteryPct(); chg = board::charging(); }
        if (millis() - ts > 200) { ts = millis(); snd::loop(model, bat, chg); }
#ifndef UI_RADIO
        // NAVTEX de la red: mensaje D (busqueda y salvamento) = alarma, repetida cada 2,5 s mientras no se reconozca (como
        // mucho 2 min); avisos a la navegacion y meteorologicos (A, B, L) = tono de mensaje
        static uint32_t nvSeq = 0, sarFrom = 0, sarBeep = 0;
        const plotter::NavtexLog& nv = boat::navtex();
        if (nv.seq() != nvSeq) {
            nvSeq = nv.seq();
            if (!nv.items().empty()) {
                const char b2 = nv.items().front().subject;
                if (b2 == 'D') sarFrom = millis();
                else if (b2 == 'A' || b2 == 'B' || b2 == 'L') snd::play(tones::BULLETIN);
            }
        }
        if (boat::navtexAlarm()) {
            if (!sarFrom) sarFrom = millis();
            if (millis() - sarFrom < 120000 && millis() - sarBeep >= 2500) { sarBeep = millis(); snd::alert(tones::ALARM); }
        } else sarFrom = 0;
#endif
    }
    snd::service();                                    // zumbador de la 2.8B (va por el bus I2C del tactil)
    imu::loop(model, trk::state() == trk::State::Linked);
    cam::loop(model);                                  // subida de la foto de la camara (3.5B-C) al tracker
    watch::loop();
    tscr::tick();
    lv_timer_handler();
    // pila libre de loop() (lo minimo que ha quedado), cada minuto por el puerto serie
    static uint32_t ts = 0;
    if (millis() - ts > 60000) { ts = millis(); Serial.printf("[main] pila libre: %u bytes\n", (unsigned)uxTaskGetStackHighWaterMark(nullptr)); memLog("cada minuto"); }
    delay(5);
}
