/*
 * Copyright (C) 2026 Manuel - EA7JRS
 * SPDX-License-Identifier: GPL-3.0-or-later
 *
 * Buses del barco en las placas de 7" (7B y LCD-7): NMEA 2000 por el CAN de la placa (TWAI a 250 kbit/s, TX GPIO20, RX
 * GPIO19; el expansor pasa esas patillas del USB nativo al CAN, EXIO5 alto) y NMEA 0183 / AIS por el RS485 (Serial1; RX 15,
 * TX 16 en la 7B segun el 05_RS485 de Waveshare, al reves en la LCD-7; "Pins swapped" los cambia). Solo escucha: el CAN da el
 * acuse de recibo pero nunca emite. Los datos los lee boat_link (lector NMEA 2000 y NMEA 0183 del nucleo del plotter) y salen
 * en la pestana Network. Preferences "display": canOn, rsBaud (0 = apagado), rsSwap.
 */
#pragma once
#include <cstdint>

namespace marine {

struct Config { bool can = false; int rsBaud = 0; bool rsSwap = false; };
struct Stats { bool canUp = false; uint32_t canFrames = 0, canErrors = 0, rsBytes = 0; };

bool available();                      // la placa tiene CAN y RS485 (7B, LCD-7)
void begin();
const Config& config();
void setConfig(const Config& c);       // guarda y vuelve a arrancar los buses
const Stats& stats();
int readSerial(uint8_t* buf, int n);   // bytes del RS485 (0 = ninguno)
// una trama CAN de identificador extendido (las estandar se descartan); false = ninguna
bool readCan(uint32_t& id, uint8_t* d, int& len);

}  // namespace marine
