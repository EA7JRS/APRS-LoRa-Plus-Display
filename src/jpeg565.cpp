/*
 * Copyright (C) 2026 Manuel - EA7JRS
 * SPDX-License-Identifier: GPL-3.0-or-later
 */
#include "jpeg565.h"
#include <lvgl.h>
#include <cstring>
#include <algorithm>
#if LV_USE_TJPGD
#include <src/libs/tjpgd/tjpgd.h>

namespace jpeg565 {

struct Io { const uint8_t* data; size_t n, pos; std::vector<uint16_t>* out; int w, h; };
static size_t in(JDEC* jd, uint8_t* buf, size_t len) {
    Io* io = (Io*)jd->device;
    if (len > io->n - io->pos) len = io->n - io->pos;
    if (buf) memcpy(buf, io->data + io->pos, len);
    io->pos += len;
    return len;
}
static int put(JDEC* jd, void* bitmap, JRECT* r) {
    Io* io = (Io*)jd->device;
    const uint8_t* s = (const uint8_t*)bitmap;                   // el tjpgd de LVGL da B, G, R (como en maptiles.cpp)
    for (int y = r->top; y <= r->bottom; y++)
        for (int x = r->left; x <= r->right; x++, s += 3) {
            if (x >= io->w || y >= io->h) continue;
            const unsigned b = s[0], g = s[1], rr = s[2];
            (*io->out)[(size_t)y * io->w + x] = (uint16_t)(((rr & 0xF8) << 8) | ((g & 0xFC) << 3) | (b >> 3));
        }
    return 1;
}

bool decodeFit(const uint8_t* data, size_t n, int maxW, int maxH, std::vector<uint16_t>& out, int& w, int& h, int& fullW, int& fullH) {
    if (n < 4 || data[0] != 0xFF || data[1] != 0xD8 || maxW < 8 || maxH < 8) return false;
    static uint8_t pool[4096];
    JDEC jd;
    std::vector<uint16_t> full;
    Io io = {data, n, 0, &full, 0, 0};
    if (jd_prepare(&jd, in, pool, sizeof pool, &io) != JDR_OK) return false;
    fullW = io.w = jd.width; fullH = io.h = jd.height;
    full.assign((size_t)fullW * fullH, 0);
    if (jd_decomp(&jd, put, 0) != JDR_OK) return false;           // el tjpgd de LVGL no reduce (JD_USE_SCALE 0): se reduce aqui
    const float k = std::min(1.0f, std::min((float)maxW / fullW, (float)maxH / fullH));
    if (k >= 1.0f) { w = fullW; h = fullH; out.swap(full); return true; }
    w = std::max(1, (int)(fullW * k)); h = std::max(1, (int)(fullH * k));
    out.assign((size_t)w * h, 0);
    for (int y = 0; y < h; y++) {                                  // media de la caja de origen de cada punto
        const int y0 = y * fullH / h, y1 = std::max(y0 + 1, (y + 1) * fullH / h);
        for (int x = 0; x < w; x++) {
            const int x0 = x * fullW / w, x1 = std::max(x0 + 1, (x + 1) * fullW / w);
            unsigned r = 0, g = 0, b = 0, c = 0;
            for (int yy = y0; yy < y1; yy++)
                for (int xx = x0; xx < x1; xx++) {
                    const uint16_t p = full[(size_t)yy * fullW + xx];
                    r += p >> 11; g += (p >> 5) & 63; b += p & 31; c++;
                }
            out[(size_t)y * w + x] = (uint16_t)(((r / c) << 11) | ((g / c) << 5) | (b / c));
        }
    }
    return true;
}
}
#else
namespace jpeg565 {
bool decodeFit(const uint8_t*, size_t, int, int, std::vector<uint16_t>&, int&, int&, int&, int&) { return false; }
}
#endif
