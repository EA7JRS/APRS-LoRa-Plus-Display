/*
 * Copyright (C) 2026 Manuel - EA7JRS
 * SPDX-License-Identifier: GPL-3.0-or-later
 *
 * Botones fisicos y pantalla apagada de las placas tipo reloj (AMOLED 2.06): BOOT (GPIO0, bajo = pulsado) y PWR (GPIO10,
 * alto = pulsado; mantenerlo unos 6 s lo apaga el AXP2101, asi que aqui solo cuentan las pulsaciones cortas).
 *   BOOT corto: pagina siguiente (con la pantalla apagada, la enciende)   BOOT largo: OK (menu)
 *   PWR corto: con una emergencia en pantalla, calla la alarma; si no, apaga / enciende la pantalla
 * Un aviso importante (snd::lastAlertMs) enciende la pantalla. En las demas placas no hace nada.
 */
#pragma once

namespace watch {
void begin();
void loop();
bool screenOn();
void wake();                        // un toque con la pantalla apagada la enciende (y no cuenta como toque)
}
