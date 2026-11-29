/*
 * Copyright (C) 2026 Manuel - EA7JRS
 * SPDX-License-Identifier: GPL-3.0-or-later
 *
 * Manipulador telegrafico en la propia pantalla: palas (iambico A / B) o manipulador vertical en dos patillas libres
 * (a masa al pulsar, con la resistencia interna hacia arriba). Una tarea las lee cada milisegundo, hace de manipulador
 * automatico (src/cwkey_core.h), toca el tono local (snd::sidetone) y, con el tracker en modo MORSE, le manda cada cambio
 * con la orden de manipulacion remota {"c":"k","t","d"} (el tracker lo reproduce con el retardo de kcfg, 150 ms).
 * Patillas de serie: las del UART0 (GPIO44 = punto, GPIO43 = raya) en las placas que tienen su consola por el USB nativo
 * (2.8B, 1.69, AMOLED 2.06); en la 3.5B el GPIO44 es el MCLK del audio y queda solo el GPIO43 (vertical o punto; otra
 * patilla con KEY PINS); en la 7B y la LCD-7 el UART0 es el de su CH343: sin manipulador.
 * Se guarda en Preferences "display": ckOn, ckMode, ckWpm, ckSwap, ckHz, ckDit, ckDah.
 */
#pragma once
#include <cstdint>
#include <string>

namespace cwkey {

struct Status {
    bool supported = false;   // la placa tiene patillas para el manipulador
    bool on = false;          // encendido en los ajustes
    bool down = false;        // linea de manipulacion abajo ahora
    bool remote = false;      // se manda al tracker (enlazado, modo MORSE y manipulador remoto)
    int mode = 2, wpm = 20, hz = 700, pinDit = -1, pinDah = -1;
    bool swap = false;
    int estWpm = 0;           // velocidad medida por el decodificador
    uint32_t lastMs = 0;      // millis() del ultimo cambio de la linea (0 = nunca)
    std::string sent;         // lo manipulado, decodificado (los ultimos 160 caracteres)
    std::string pending;      // puntos y rayas de la letra en curso
};

void begin();
// Llamar desde loop(): si el tracker acepta la manipulacion remota (enlazado, modo MORSE, caps.rkey). Al pasar a si se le
// manda kcfg con el retardo de reproduccion.
void setRemote(bool ok);
Status status();
void setOn(bool on);
void setMode(int m);          // 0 vertical, 1 iambico A, 2 iambico B
void setWpm(int w);
void setSwap(bool s);
void setHz(int hz);           // tono local 300..1200 Hz; 0 = sin tono
void setPins(int dit, int dah);   // -1 = sin patilla
void clearText();
// Consola por USB: "KEY PINS 44 43", "KEY ON", "KEY OFF", "KEY?" (devuelve true si era una orden del manipulador)
bool console(const char* line);

}  // namespace cwkey
