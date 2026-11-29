/*
 * Copyright (C) 2026 Manuel - EA7JRS
 * SPDX-License-Identifier: GPL-3.0-or-later
 *
 * Satelites del tracker al dia sin el movil: la pantalla baja por su WiFi el archivo de satelites (sats_all.txt de la rama
 * satdata de APRS-LoRa-Plus, el mismo que la app y la Raspberry del rotor), se queda con los grupos elegidos y los
 * favoritos del tracker hasta lo que le cabe (caps.satMax; src/satfile.*) y se lo sube por BLE con satdata, trozo a trozo
 * esperando cada ok, como la app. Se hace:
 *   - a mano (menu de SATELLITE en las placas pequenas, pantalla SAT de la 7B v2),
 *   - cuando el tracker lo pide (evento netreq "sat": su menu SAT > Update data),
 *   - solo, si los TLE del tracker tienen mas de autoDays dias (se mira cada 6 h; 0 = nunca).
 * Preferences "display": satGrp (grupos, "as"), satAuto (dias, 3).
 */
#pragma once
#include <cstdint>
#include <string>
#include "protocol.h"

namespace satupd {

enum Phase : uint8_t { IDLE, FAVORITES, DOWNLOAD, SEND, DONE, FAILED };
struct Status {
    Phase phase = IDLE;
    std::string text;          // lo que pasa, para la pantalla
    uint32_t done = 0, total = 0;   // trozos subidos / total
};

void begin(proto::Model* m);
void loop();                   // desde loop(): decide, pide y sube
bool request();                // a mano; false si no se puede ahora (y status().text dice por que)
Status status();
bool busy();
std::string groups();
void setGroups(const std::string& g);
int autoDays();
void setAutoDays(int d);

}  // namespace satupd
