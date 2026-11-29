/*
 * Copyright (C) 2026 Manuel - EA7JRS
 * SPDX-License-Identifier: GPL-3.0-or-later
 *
 * JPEG a RGB565 con el tjpgd de LVGL (-DLV_USE_TJPGD=1), reducido (media por cajas) para que quepa en maxW x maxH.
 * Para las imagenes SSDV que recibe el tracker.
 */
#pragma once
#include <cstdint>
#include <cstddef>
#include <vector>

namespace jpeg565 {
bool decodeFit(const uint8_t* data, size_t n, int maxW, int maxH, std::vector<uint16_t>& out, int& w, int& h, int& fullW, int& fullH);
}
