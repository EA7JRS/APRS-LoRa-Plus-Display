/*
 * Copyright (C) 2026 Manuel - EA7JRS
 * SPDX-License-Identifier: GPL-3.0-or-later
 *
 * Altavoz de la AMOLED 2.06: ES8311 en I2C 0x18 (registros y divisores para 16 kHz con MCLK = 256 fs del controlador
 * es8311 de Espressif que usan los ejemplos de Waveshare, 08_ES8311), I2S MCLK 16, BCLK 41, LRCK 45, DOUT 40, amplificador
 * en GPIO46. Vibrador en GPIO18 (el firmware de fabrica de Waveshare lo usa; la wiki no lo cita: si no lo lleva, no pasa
 * nada). Una tarea toca las melodias de una cola; el amplificador se apaga a los 300 ms sin sonido.
 * Zumbador pasivo de la LCD-1.69 en GPIO42 (LEDC; Waveshare pide dejarlo abajo: si no, se calienta el LDO).
 * Tono local del manipulador (sidetone()): seno con rampa de 4 ms en la AMOLED (escrito al ritmo real para que el DMA
 * del I2S no acumule retraso) y onda cuadrada en el zumbador; mientras se manipula no suenan las melodias.
 */
#include "sound.h"
#include <Arduino.h>
#include <vector>
#include <string>
#if defined(BOARD_AMOLED206) || defined(BOARD_LCD169)
#include <Preferences.h>
#endif
#if defined(BOARD_AMOLED206)
#include <cmath>
#include <Wire.h>
#include <ESP_I2S.h>
#endif

namespace snd {

static int sMode = 2, sVol = 80;
static uint32_t alertMs = 0;
// tono local del manipulador: tecla abajo, y hasta cuando dura la sesion (1,5 s tras el ultimo cambio)
static volatile bool sideKey = false;
static volatile uint32_t sideUntil = 0;
static volatile int sideHz = 700;
[[maybe_unused]] static bool sideSession() { return sideKey || (int32_t)(sideUntil - millis()) > 0; }
constexpr uint8_t SIDE_WAKE = 0xFF;                               // en la cola: despierta la tarea para el tono local

#if defined(BOARD_AMOLED206)
constexpr int PIN_MCLK = 16, PIN_BCLK = 41, PIN_LRCK = 45, PIN_DOUT = 40, PIN_DIN = 42, PIN_PA = 46, PIN_VIB = 18;
constexpr uint8_t ES8311 = 0x18;
constexpr uint32_t RATE = 16000;
static I2SClass i2s;
static QueueHandle_t queue = nullptr;
static bool ready = false;

static bool wr(uint8_t r, uint8_t v) { Wire.beginTransmission(ES8311); Wire.write(r); Wire.write(v); return Wire.endTransmission() == 0; }
static int rd(uint8_t r) {
    Wire.beginTransmission(ES8311);
    Wire.write(r);
    if (Wire.endTransmission(false) != 0 || Wire.requestFrom(ES8311, (uint8_t)1) != 1) return -1;
    return Wire.read();
}
static void rmw(uint8_t r, uint8_t keep, uint8_t set) { const int v = rd(r); wr(r, (uint8_t)(((v < 0 ? 0 : v) & keep) | set)); }

static void codecVolume() { wr(0x32, sVol <= 0 ? 0 : (uint8_t)(sVol * 256 / 100 - 1)); }

static bool codecInit() {
    if (!wr(0x00, 0x1F)) return false;                            // reset y encendido
    wr(0x00, 0x00);
    wr(0x00, 0x80);
    wr(0x01, 0x3F);                                               // relojes encendidos, MCLK por su pin
    rmw(0x06, ~0x20, 0x00);                                       // SCLK sin invertir
    // 16 kHz con MCLK de 4,096 MHz: pre_div 1, x1, adc / dac div 1, osr 0x10, bclk div 4, lrck 0x00FF
    rmw(0x02, 0x07, 0x00);
    wr(0x03, 0x10);
    wr(0x04, 0x10);
    wr(0x05, 0x00);
    rmw(0x06, 0xE0, 0x03);
    rmw(0x07, 0xC0, 0x00);
    wr(0x08, 0xFF);
    rmw(0x00, 0xBF, 0x00);                                        // puerto serie en esclavo, I2S
    wr(0x09, 0x0C);                                               // 16 bits de entrada y salida
    wr(0x0A, 0x0C);
    wr(0x0D, 0x01);                                               // parte analogica encendida
    wr(0x0E, 0x02);
    wr(0x12, 0x00);                                               // DAC encendido
    wr(0x13, 0x10);                                               // salida al amplificador
    wr(0x1C, 0x6A);
    wr(0x37, 0x08);                                               // sin ecualizador en el DAC
    codecVolume();
    return true;
}

static int16_t buf[256 * 2];                                      // estereo
static bool pa = false;
static void paOn() { if (!pa) { digitalWrite(PIN_PA, HIGH); pa = true; delay(5); } }

// Tono local: bloques de 120 muestras (7,5 ms) sin adelantarse mas de 3 al tiempo real; el DMA de ESP_I2S tiene 6 x 240
// muestras (90 ms) y, si se le llena, ese seria el retraso. La rampa de 4 ms quita los chasquidos.
static void runSidetone() {
    paOn();
    constexpr int BLK = 120;
    const float step = 1.0f / (RATE * 0.004f);
    float amp = 0, ph = 0;
    const uint32_t t0 = micros();
    uint32_t written = 0;
    while (sideSession() || amp > 0) {
        const uint32_t played = (uint32_t)((uint64_t)(micros() - t0) * RATE / 1000000);
        if (written > played + 3 * BLK) { vTaskDelay(1); continue; }
        const float target = sideKey ? 1.0f : 0.0f, inc = 2.0f * (float)M_PI * sideHz / RATE;
        for (int i = 0; i < BLK; i++) {
            if (amp < target) amp = amp + step > target ? target : amp + step;
            else if (amp > target) amp = amp - step < target ? target : amp - step;
            const int16_t v = (int16_t)(sinf(ph) * amp * 8000);
            ph += inc;
            if (ph > 2.0f * (float)M_PI) ph -= 2.0f * (float)M_PI;
            buf[2 * i] = buf[2 * i + 1] = v;
        }
        i2s.write((const uint8_t*)buf, BLK * 4);
        written += BLK;
    }
}

static void task(void*) {
    static int16_t mono[256];
    uint32_t idleSince = millis();
    for (;;) {
        uint8_t id;
        if (xQueueReceive(queue, &id, pdMS_TO_TICKS(100)) != pdTRUE) {
            if (pa && millis() - idleSince > 300) { digitalWrite(PIN_PA, LOW); pa = false; }
            continue;
        }
        if (sideSession()) {                                      // manipulando: el tono local; las melodias se descartan
            runSidetone();
            idleSince = millis();
            continue;
        }
        if (id == SIDE_WAKE) continue;
        const tones::Melody m = tones::melody((tones::Id)id, sMode == 2);
        if (!m.count || sMode == 0) continue;
        paOn();
        const bool vib = tones::priority((tones::Id)id) <= 3;
        if (vib) digitalWrite(PIN_VIB, HIGH);
        uint32_t vibOff = vib ? millis() + 600 : 0;
        for (uint8_t k = 0; k < m.count && !sideSession(); k++) {   // si se empieza a manipular, se corta
            const uint32_t total = RATE * m.notes[k].ms / 1000;
            for (uint32_t pos = 0; pos < total; pos += 256) {
                const size_t n = total - pos < 256 ? total - pos : 256;
                tones::squareFill(mono, n, pos, total, m.notes[k].hz, RATE, 9000);
                for (size_t i = 0; i < n; i++) buf[2 * i] = buf[2 * i + 1] = mono[i];
                i2s.write((const uint8_t*)buf, n * 4);
                if (vibOff && millis() > vibOff) { digitalWrite(PIN_VIB, LOW); vibOff = 0; }
            }
        }
        if (vib) digitalWrite(PIN_VIB, LOW);
        memset(buf, 0, sizeof buf);
        i2s.write((const uint8_t*)buf, sizeof buf);               // vacia el DMA con silencio
        idleSince = millis();
    }
}

bool available() { return ready; }

void begin() {
    Preferences p;
    p.begin("display", true);
    sMode = p.getInt("snd", 2);                                   // como el tracker: campanas APRS de serie (notification.bellRings)
    sVol = p.getInt("vol", 80);
    p.end();
    pinMode(PIN_PA, OUTPUT); digitalWrite(PIN_PA, LOW);
    pinMode(PIN_VIB, OUTPUT); digitalWrite(PIN_VIB, LOW);
    i2s.setPins(PIN_BCLK, PIN_LRCK, PIN_DOUT, PIN_DIN, PIN_MCLK);
    if (!i2s.begin(I2S_MODE_STD, RATE, I2S_DATA_BIT_WIDTH_16BIT, I2S_SLOT_MODE_STEREO, I2S_STD_SLOT_BOTH)) { Serial.println("[snd] I2S no arranca"); return; }
    if (!codecInit()) { Serial.println("[snd] el ES8311 (0x18) no responde"); return; }
    queue = xQueueCreate(4, 1);
    xTaskCreatePinnedToCore(task, "tones", 4096, nullptr, 2, nullptr, 0);
    ready = true;
    Serial.printf("[snd] ES8311 listo: %s, volumen %d\n", sMode == 0 ? "apagado" : sMode == 2 ? "campanas" : "tonos", sVol);
    play(tones::START);
}

void play(tones::Id id) {
    if (!ready || sMode == 0) return;
    const uint8_t v = id;
    xQueueSend(queue, &v, 0);
}

void setVolume(int v) {
    sVol = v < 0 ? 0 : v > 100 ? 100 : v;
    if (ready) codecVolume();
    Preferences p; p.begin("display", false); p.putInt("vol", sVol); p.end();
}

void sidetone(bool on) {
    if (!ready) return;
    sideKey = on;
    sideUntil = millis() + 1500;
    const uint8_t v = SIDE_WAKE;
    xQueueSendToFront(queue, &v, 0);
}

#elif defined(BOARD_LCD169)
// ---- zumbador pasivo de la LCD-1.69 (GPIO42) por LEDC: cada nota con su frecuencia; el volumen es el ciclo de trabajo
constexpr int PIN_BUZ = 42;
constexpr uint8_t RES = 10;                                       // 512 = 50 %, lo mas fuerte
static QueueHandle_t queue = nullptr;
static bool ready = false;
static uint32_t duty() { return (uint32_t)(512 * (sVol < 0 ? 0 : sVol > 100 ? 100 : sVol) / 100); }
static void buz(int hz) {
    if (hz <= 0 || sVol <= 0) { ledcWrite(PIN_BUZ, 0); return; }
    ledcWriteTone(PIN_BUZ, hz);
    ledcWrite(PIN_BUZ, duty());
}

static void task(void*) {
    for (;;) {
        uint8_t id;
        if (xQueueReceive(queue, &id, portMAX_DELAY) != pdTRUE) continue;
        const tones::Melody m = tones::melody((tones::Id)id, sMode == 2);
        if (!m.count || sMode == 0 || sideSession()) continue;
        for (uint8_t k = 0; k < m.count && !sideSession(); k++) {
            buz(m.notes[k].hz);
            for (uint32_t t = 0; t < m.notes[k].ms && !sideSession(); t += 5) delay(5);
        }
        if (!sideSession()) buz(0);                               // si se manipula, el zumbador es del manipulador
    }
}

bool available() { return ready; }

void begin() {
    Preferences p;
    p.begin("display", true);
    sMode = p.getInt("snd", 2);
    sVol = p.getInt("vol", 80);
    p.end();
    if (!ledcAttach(PIN_BUZ, 2000, RES)) { pinMode(PIN_BUZ, OUTPUT); digitalWrite(PIN_BUZ, LOW); Serial.println("[snd] LEDC no arranca"); return; }
    ledcWrite(PIN_BUZ, 0);                                        // abajo: un zumbador pasivo parado no gasta ni calienta
    queue = xQueueCreate(4, 1);
    xTaskCreatePinnedToCore(task, "tones", 3072, nullptr, 2, nullptr, 0);
    ready = true;
    Serial.printf("[snd] zumbador GPIO%d: %s, volumen %d\n", PIN_BUZ, sMode == 0 ? "apagado" : sMode == 2 ? "campanas" : "tonos", sVol);
    play(tones::START);
}

void play(tones::Id id) {
    if (!ready || sMode == 0) return;
    const uint8_t v = id;
    xQueueSend(queue, &v, 0);
}

void setVolume(int v) {
    sVol = v < 0 ? 0 : v > 100 ? 100 : v;
    Preferences p; p.begin("display", false); p.putInt("vol", sVol); p.end();
}

void sidetone(bool on) {
    if (!ready) return;
    sideKey = on;
    sideUntil = millis() + 1500;
    buz(on ? sideHz : 0);                                         // directo desde la tarea del manipulador: sin retraso
}

#else
bool available() { return false; }
void begin() {}
void play(tones::Id) {}
void setVolume(int v) { sVol = v; }
void sidetone(bool) {}
#endif
void setSidetoneHz(int hz) { sideHz = hz < 300 ? 300 : hz > 1200 ? 1200 : hz; }
int sidetoneHz() { return sideHz; }

int mode() { return sMode; }
void setMode(int m) {
    sMode = m < 0 ? 0 : m > 2 ? 2 : m;
#if defined(BOARD_AMOLED206) || defined(BOARD_LCD169)
    Preferences p; p.begin("display", false); p.putInt("snd", sMode); p.end();
#endif
}
int volume() { return sVol; }
uint32_t lastAlertMs() { return alertMs; }

void alert(tones::Id id) { alertMs = millis() ? millis() : 1; play(id); }

void loop(const proto::Model& m, int batteryPct, bool charging) {
    static bool started = false;
    static int lastUnread = 0, lastSos = 0, lastLeft = -1, lastDanger = 0;
    static uint32_t lastAlarm = 0;
    static bool lowDone = false;
    static std::vector<std::pair<std::string, int>> group;
    const uint32_t now = millis();
    if (!started) {                                               // lo que ya habia al enlazar no suena
        if (!m.leds.ok) return;
        started = true;
        lastUnread = m.leds.unread;
        lastSos = m.eai.sos;
    }
    if (m.leds.unread > lastUnread) alert(tones::MESSAGE);
    lastUnread = m.leds.unread;
    if (m.leds.emg && now - lastAlarm >= 2500) { lastAlarm = now; alert(tones::ALARM); }  // cada 2,5 s mientras suene en el tracker (ALARM_BEEP_MS)
    if (m.eai.ok) {
        if (m.eai.sos == 1 && m.eai.left != lastLeft) alert(tones::COUNTDOWN);           // cuenta atras del SOS
        if (m.eai.sos == 2 && lastSos != 2) alert(tones::ALARM);
        lastSos = m.eai.sos;
        lastLeft = m.eai.left;
    }
    // grupo: dentro (el pitido de mensaje del tracker) o fuera de alcance (el de la cuenta atras)
    if (m.view.group) {
        for (const proto::GroupMember& g : m.view.gm) {
            bool found = false;
            for (auto& x : group)
                if (x.first == g.call) {
                    found = true;
                    if (x.second != g.state && x.second != 0 && g.state != 0) alert(g.state == 1 ? tones::MESSAGE : tones::COUNTDOWN);
                    x.second = g.state;
                }
            if (!found) group.push_back({g.call, g.state});
        }
    }
    // riesgo de abordaje AIS
    int danger = 0;
    for (const proto::Vessel& v : m.ais) danger += v.danger;
    if (danger > lastDanger) alert(tones::ALARM);
    lastDanger = danger;
    // bateria propia
    if (batteryPct >= 0 && !charging && batteryPct <= 10 && !lowDone) { lowDone = true; alert(tones::LOW_BATTERY); }
    if (batteryPct > 20 || charging) lowDone = false;
}

}  // namespace snd
