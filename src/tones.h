/*
 * Copyright (C) 2026 Manuel - EA7JRS
 * SPDX-License-Identifier: GPL-3.0-or-later
 *
 * Los tonos del tracker APRS LoRa+ (src/notification_utils.cpp y include/bell_rings.h de su firmware), para tocarlos en
 * el altavoz de las pantallas que lo tienen (AMOLED 2.06): las mismas notas, duraciones y pausas (20 ms tras cada nota en
 * los tonos clasicos; las campanas APRS, como en el FTM-400DR, con su silencio de 20 ms). C++ puro, sin Arduino.
 */
#pragma once
#include <cstdint>
#include <cstddef>

namespace tones {

struct Note { uint16_t hz, ms; };              // hz 0 = silencio
struct Melody { const Note* notes; uint8_t count; };

// Lo que suena; con "campanas" (estilo de tonos 2) los que tienen campana en el tracker suenan con ella
enum Id : uint8_t {
    START,          // arranque                          440 880 440 1760
    SHUTDOWN,       // apagado                           1720 880 400
    TX,             // baliza enviada                    1320
    TX_DIGI,        // baliza enviada con digipetidor    1320 1560
    MESSAGE,        // mensaje para mi                   1100 1100
    HEARD,          // estacion oida                     1200 600
    COUNTDOWN,      // cuenta atras del SOS / fuera de alcance del grupo   1500
    ALARM,          // emergencia                        1800 1200 1800 1200
    LOW_BATTERY,    // bateria baja                      1550 650 1550 650
    BULLETIN,       // boletin (solo campana; con tonos clasicos, el de mensaje)
    COUNT
};

constexpr uint16_t PAUSE_MS = 20;               // pauseDuration del tracker / GAP_MS de las campanas

// Tonos clasicos con la pausa tras cada nota ya puesta como silencio
#define P {0, PAUSE_MS}
static const Note C_START[]    = {{440, 100}, P, {880, 100}, P, {440, 100}, P, {1760, 200}, P};
static const Note C_SHUTDOWN[] = {{1720, 60}, P, {880, 60}, P, {400, 200}, P};
static const Note C_TX[]       = {{1320, 100}, P};
static const Note C_TX_DIGI[]  = {{1320, 100}, P, {1560, 100}, P};
static const Note C_MESSAGE[]  = {{1100, 100}, P, {1100, 100}, P};
static const Note C_HEARD[]    = {{1200, 100}, P, {600, 100}, P};
static const Note C_COUNTDOWN[] = {{1500, 80}, P};
static const Note C_ALARM[]    = {{1800, 120}, P, {1200, 120}, P, {1800, 120}, P, {1200, 120}, P};
static const Note C_LOWBATT[]  = {{1550, 100}, P, {650, 100}, P, {1550, 100}, P, {650, 100}, P};

// Campanas APRS (bell_rings.h): ding agudo, dong grave; negra 140, corchea 70, blanca 300 ms
enum : uint16_t { N_DING = 1319, N_DING_MID = 1175, N_DING_LOW = 1047, N_DING_UP = 1568, N_DONG = 784 };
static const Note B_BULLETIN[]  = {{N_DING_LOW, 70}, P, {N_DING_MID, 70}, P, {N_DING, 70}, P, {N_DING_MID, 70}, P, {N_DING, 70}, P, {N_DONG, 300}, P};
static const Note B_MSG_TO_ME[] = {{N_DING_LOW, 70}, P, {N_DING, 70}, P, {N_DING_LOW, 70}, P, {N_DONG, 300}, P};
static const Note B_BEACON_RX[] = {{N_DING, 140}, P, {N_DONG, 300}, P};
static const Note B_TX[]        = {{N_DING_LOW, 140}, P};
#undef P

#define TONES_M(m) Melody{m, (uint8_t)(sizeof(m) / sizeof(m[0]))}
// bells: las campanas APRS del tracker donde las hay (mensaje, boletin, baliza oida, enviada)
inline Melody melody(Id id, bool bells) {
    switch (id) {
        case START: return TONES_M(C_START);
        case SHUTDOWN: return TONES_M(C_SHUTDOWN);
        case TX: return bells ? TONES_M(B_TX) : TONES_M(C_TX);
        case TX_DIGI: return bells ? TONES_M(B_TX) : TONES_M(C_TX_DIGI);
        case MESSAGE: return bells ? TONES_M(B_MSG_TO_ME) : TONES_M(C_MESSAGE);
        case HEARD: return bells ? TONES_M(B_BEACON_RX) : TONES_M(C_HEARD);
        case COUNTDOWN: return TONES_M(C_COUNTDOWN);
        case ALARM: return TONES_M(C_ALARM);
        case LOW_BATTERY: return TONES_M(C_LOWBATT);
        case BULLETIN: return bells ? TONES_M(B_BULLETIN) : TONES_M(C_MESSAGE);
        default: return Melody{nullptr, 0};
    }
}
#undef TONES_M

inline uint32_t durationMs(const Melody& m) { uint32_t t = 0; for (uint8_t i = 0; i < m.count; i++) t += m.notes[i].ms; return t; }

// Prioridad (menor = mas importante): una melodia no pisa a otra mas importante que esta sonando
inline int priority(Id id) {
    switch (id) {
        case ALARM: return 0;
        case COUNTDOWN: return 1;
        case LOW_BATTERY: return 2;
        case MESSAGE: case BULLETIN: return 3;
        case START: case SHUTDOWN: return 4;
        default: return 5;
    }
}

// Onda cuadrada del zumbador del tracker (pasivo, PWM al 50 %), con rampas de 2 ms para que no chasquee.
// Rellena n muestras de 16 bits desde la muestra 'pos' de una nota de 'hz' que dura 'total' muestras a 'rate' Hz.
inline void squareFill(int16_t* out, size_t n, uint32_t pos, uint32_t total, uint16_t hz, uint32_t rate, int16_t amp) {
    const uint32_t ramp = rate / 500;                               // 2 ms
    for (size_t i = 0; i < n; i++, pos++) {
        if (!hz || pos >= total) { out[i] = 0; continue; }
        const bool hi = (uint64_t)pos * hz * 2 / rate % 2 == 0;
        int32_t a = amp;
        if (pos < ramp) a = a * (int32_t)pos / (int32_t)ramp;
        else if (total - pos < ramp) a = a * (int32_t)(total - pos) / (int32_t)ramp;
        out[i] = (int16_t)(hi ? a : -a);
    }
}

}  // namespace tones
