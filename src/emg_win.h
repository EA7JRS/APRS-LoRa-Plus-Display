/*
 * Copyright (C) 2026 Manuel - EA7JRS
 * SPDX-License-Identifier: GPL-3.0-or-later
 *
 * Ventana emergente de emergencias (placas con pestanas y pantalla del tracker): la alarma que suena en el tracker (evento
 * led: baliza o mensaje de emergencia APRS, hombre al agua, socorro y riesgo de abordaje AIS) y la emergencia propia (evento
 * eai: baliza SOS, EAI de voz, hombre caido). El mismo diseno que la del plotter, la de la 7B v2 y AlertOverlay de la app:
 * franja de color con el tipo y el origen, quien es, sus datos en filas y los botones. Sale sobre cualquier pantalla.
 */
#pragma once
#include <string>
#include "protocol.h"

namespace emg {
// station: abre la estacion (pantalla del tracker > LAST APRS); nullptr = sin boton STATION
void loop(const proto::Model* m, void (*station)(const std::string& call));
bool open();
void silence();                // calla la alarma del tracker (como SILENCE ALARM; boton PWR de la AMOLED 2.06)
}
