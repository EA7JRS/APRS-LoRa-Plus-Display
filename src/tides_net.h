/*
 * Copyright (C) 2026 Manuel - EA7JRS
 * SPDX-License-Identifier: GPL-3.0-or-later
 *
 * Mareas de Open-Meteo Marine por la WiFi propia de la pantalla (pestana Network): curva de ayer, hoy y manana en la
 * posicion del tracker. Se pide al tener WiFi y posicion, cada 3 h, al moverse mas de 15 km o al abrir la vista (pronto).
 */
#pragma once
#include "tides.h"

namespace tidenet {
void loop(bool wifi, bool havePos, double lat, double lon, bool wanted);   // wanted: la vista de mareas esta abierta
const tide::Curve& curve();
const char* status();          // "", "waiting for Wi-Fi", "downloading", "no sea level here", "error 503"...
}
