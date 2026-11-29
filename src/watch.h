/*
 * Copyright (C) 2026 Manuel - EA7JRS
 * SPDX-License-Identifier: GPL-3.0-or-later
 *
 * Botones fisicos y pantalla apagada (AMOLED 2.06, 1.69, 3.5B y 2.8B, esta solo con BOOT): BOOT (GPIO0, bajo = pulsado) y PWR (AMOLED GPIO10, alto =
 * pulsado; 1.69 GPIO40, bajo = pulsado, mantenido 3 s apaga; 3.5B por la interrupcion de pulsacion corta del AXP2101). Mantener
 * PWR unos 6 s en la AMOLED o la 3.5B lo apaga el AXP2101, asi que ahi solo cuentan las pulsaciones cortas.
 *   BOOT corto: pagina siguiente (con la pantalla apagada, la enciende)   BOOT largo: OK (menu)
 *   PWR corto: con una emergencia en pantalla, calla la alarma; si no, apaga / enciende la pantalla
 * Un aviso importante (snd::lastAlertMs) enciende la pantalla. En las de 7" no hace nada.
 */
#pragma once

namespace watch {
void begin();
void loop();
bool screenOn();
void wake();                        // un toque con la pantalla apagada la enciende (y no cuenta como toque)
}
