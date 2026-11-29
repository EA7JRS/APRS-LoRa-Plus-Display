/*
 * Copyright (C) 2026 Manuel - EA7JRS
 * SPDX-License-Identifier: GPL-3.0-or-later
 *
 * Registro en la microSD: lo que interesa guardar de lo que llega a la pantalla, un archivo por dia en /aprslora/AAAAMMDD.log,
 * una linea por cosa: "AAAA-MM-DD hh:mm:ss <tipo> <datos>" (hora UTC de la pantalla). Del tracker, sus eventos tal cual (JSON):
 * mensajes (msg), tramas de satelite (satfr), DAPNET, avisos oficiales, EAI / SOS y lo que decodifica la escucha CW; de la red
 * propia, los mensajes NAVTEX. Lo escribe una tarea aparte para que la pantalla no espere a la tarjeta.
 * Tarjeta por SD_MMC de 1 bit en las placas pequenas (3.5B: CLK 11, CMD 10, D0 9; 2.8B: CLK 2, CMD 1, D0 42, alimentacion por el
 * P3 del TCA9554; AMOLED: CLK 2, CMD 1, D0 3) y por SPI en las de 7" (SCK 12, MISO 13, MOSI 11, CS por el expansor). La 1.69
 * no tiene ranura; en las v2 (UI_RADIO) la tarjeta es del mapa. Preferences "display": sdLog (de serie, si hay tarjeta).
 */
#pragma once
#include <cstdint>
#include <string>

namespace sdlog {

struct Status { bool card = false, on = false; uint32_t lines = 0, freeMb = 0; std::string file, error; };

void begin();
bool available();                         // la placa tiene ranura (y no la usa otra cosa)
void event(const std::string& trackerLine);   // linea del tracker: se guarda si es de las que interesan
void text(const char* kind, const std::string& data);
Status status();
void setOn(bool on);

}  // namespace sdlog
