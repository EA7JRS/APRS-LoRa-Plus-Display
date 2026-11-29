/*
 * Copyright (C) 2026 Manuel - EA7JRS
 * SPDX-License-Identifier: GPL-3.0-or-later
 *
 * Camara OV5640 de la 3.5B-C (esp32-camera; pines de esp_camera_port.cpp del firmware de fabrica de Waveshare: XCLK 38,
 * SCCB 8 / 7, D0..D7 45 47 48 46 42 40 39 21, VSYNC 17, HREF 18, PCLK 41; alimentacion BLDO1 1,5 V y BLDO2 2,8 V del
 * AXP2101, que enciende board_lcd35b.cpp). Una foto JPEG de 320x240 (multiplos de 16, como quiere SSDV) que se sube al tracker
 * por BLE con ssdvimg (trozos de 135 bytes en base64, esperando cada ok) para emitirla en el modo SSDV con ssdvtx.
 * La camara se arranca al hacer la primera foto (si no hay, lo dice entonces).
 */
#pragma once
#include <cstdint>
#include <string>
#include <vector>
#include "protocol.h"

namespace cam {

enum Phase : uint8_t { IDLE, SENDING, SENT, FAILED };
struct Status { Phase phase = IDLE; uint32_t done = 0, total = 0; std::string text; };

bool available();                          // la placa puede llevar camara (3.5B / 3.5B-C)
bool capture();                            // hace la foto; false y status().text si no hay camara o fallo
const std::vector<uint8_t>& jpeg();        // la ultima foto (vacia = ninguna)
uint32_t rev();                            // cambia con cada foto
bool upload();                             // empieza a subirla al tracker (ssdvimg)
void loop(const proto::Model& m);          // desde loop(): la subida, trozo a trozo
Status status();

// base64 de un trozo (para ssdvimg; C++ puro)
std::string base64(const uint8_t* d, size_t n);

}  // namespace cam
