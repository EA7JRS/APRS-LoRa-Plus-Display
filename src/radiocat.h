/*
 * Copyright (C) 2026 Manuel - EA7JRS
 * SPDX-License-Identifier: GPL-3.0-or-later
 *
 * CAT de una emisora desde la pantalla (Manuel, 2026-11-29: «selección de manipulador o cat de emisora», «por WiFi con
 * rigctld» y «pads del UART»). Dos enlaces:
 *   - UART: los pads del UART0 de las placas pequeñas (2.8B, 1.69, AMOLED 2.06): GPIO43 = TX de la pantalla (a la entrada
 *     serie de la emisora), GPIO44 = RX. Los mismos pads que el manipulador: o uno o el otro (cambia al reiniciar). Niveles
 *     de 3,3 V: FT-817 / 818 / 857 / 897 (TTL), FT-710 (TTL de 5 V en TUNER/LINEAR, CAT-3: adaptar el nivel de su salida),
 *     FT-991A y las de RS-232 con un MAX3232. La 3.5B no tiene dos patillas libres (GPIO44 = MCLK del altavoz).
 *   - Red: cliente de rigctld de Hamlib por la WiFi de la pantalla (puerto 4532), con la emisora en un PC o una Raspberry.
 *     Es la forma de la FT-891, que solo saca el CAT por su USB. En todas las placas con WiFi.
 * Los motores son los de APRS LoRa+ Rotor (src/rc_cat.h, copia de RotorCore): Yaesu de texto (FT-991/991A, FT-891, FT-710,
 * FTDX10/101), Yaesu de 5 bytes, Icom CI-V, Kenwood / Elecraft y rigctl. Sin PTT. Una tarea en el núcleo 0 hace el enlace.
 * Se guarda en Preferences "display": catLink (0 apagado, 1 UART, 2 red), catProto, catBaud, catStop2, catCiv, catHost,
 * catPort.
 */
#pragma once
#include <stdint.h>
#include <string>

namespace rcat {

enum Link : int { OFF = 0, UART = 1, NET = 2 };

struct Config {
    int link = OFF;
    int proto = 2;              // RC::CAT_YAESU (por el UART)
    int baud = 4800;            // Yaesu de fábrica
    bool stop2 = true;          // Yaesu: 2 bits de parada
    int civ = 0x94;             // dirección CI-V de la emisora (IC-7300)
    char host[40] = "";         // rigctld
    int port = 4532;
};

struct State {                  // copia de RC::CatState para la interfaz
    bool link = false;
    uint64_t freq = 0, txFreq = 0;
    std::string mode;
    char vfo = 'A';
    bool ptt = false, split = false;
    int smeter = -1;            // 0..15 (S0..S9, S9+10..+60)
};

bool uartAvailable();           // la placa tiene los pads del UART0 libres para el CAT (2.8B, 1.69, AMOLED 2.06)
bool pinsForCat();              // lo que se guardó: los pads del UART0 son del CAT (lo mira cwkey al arrancar)
const Config& config();
// Guarda y aplica; devuelve true si hace falta reiniciar (cambia el uso de los pads del UART0 entre manipulador y CAT)
bool setConfig(const Config& c);
void begin();
bool active();                  // hay un enlace elegido
State state();
std::string status();           // "Yaesu · UART 4800 8N2 · OK", "rigctld 192.168.1.20:4532 · connecting"...
const char* protoName(int p);
bool setFreq(uint64_t hz);
bool step(int64_t hz);          // sube o baja la frecuencia
bool setMode(const char* mode); // nombres de Hamlib (LSB, USB, CW, AM, FM, PKTUSB...)
bool toggleVfo();
uint32_t revision();            // cambia con cada dato nuevo de la emisora
bool console(const char* line); // CAT? / CAT FREQ <Hz> / CAT MODE <m> (consola USB)

}
