/*
 * Copyright (C) 2026 Manuel - EA7JRS
 * SPDX-License-Identifier: GPL-3.0-or-later
 *
 * Avisos sonoros de la pantalla con los tonos del tracker (src/tones.h): en las placas con altavoz (AMOLED 2.06: codec
 * ES8311 por I2S y amplificador NS4150B) y, si la lleva, vibracion. Lo que suena lo decide loop() mirando el modelo del
 * tracker: mensaje nuevo, emergencia, cuenta atras del SOS, grupo dentro / fuera de alcance, riesgo de abordaje AIS y la
 * bateria propia baja. Altavoz (ES8311) en la AMOLED y la 3.5B, zumbador pasivo en la 1.69 (GPIO42) y de encendido /
 * apagado en la 2.8B (TCA9554). En las placas de 7" no suena nada.
 */
#pragma once
#include <cstdint>
#include "protocol.h"
#include "tones.h"

namespace snd {
bool available();                   // la placa tiene altavoz
void begin();                       // codec, I2S y tarea; toca el tono de arranque
void play(tones::Id id);            // a la cola (no bloquea)
void alert(tones::Id id);           // como play, y ademas enciende la pantalla (aviso importante)
// 0 apagado, 1 tonos del tracker, 2 campanas APRS; volumen 0..100. Se guardan en Preferences (display/snd, display/vol)
int mode();
void setMode(int m);
int volume();
void setVolume(int v);
// Mira el modelo y toca lo que toque; batteryPct / charging: la bateria de la propia pantalla (-1 = sin dato)
void loop(const proto::Model& m, int batteryPct, bool charging);
uint32_t lastAlertMs();             // millis() del ultimo aviso importante (para encender la pantalla)
// Tono local del manipulador (src/cwkey.*): se llama en cada cambio de la linea; mientras se manipula no suenan melodias
void sidetone(bool keyDown);
void service();                     // desde loop(): mueve el zumbador de la 2.8B (en las demas no hace nada)
void setSidetoneHz(int hz);         // 300..1200
int sidetoneHz();
}
