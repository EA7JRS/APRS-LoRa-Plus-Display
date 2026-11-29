/*
 * Copyright (C) 2026 Manuel - EA7JRS
 * SPDX-License-Identifier: GPL-3.0-or-later
 */
#include "tscr_draw.h"
#include <src/lvgl_private.h>
#include <cmath>
#include <cstdio>
#include <cstring>

extern "C" {
extern const lv_image_dsc_t aprs_sym_0, aprs_sym_1, aprs_sym_2;
}
LV_FONT_DECLARE(app_cond_13)
LV_FONT_DECLARE(app_cond_14)
LV_FONT_DECLARE(app_cond_16)
LV_FONT_DECLARE(app_cond_18)
LV_FONT_DECLARE(app_bold_14)
LV_FONT_DECLARE(app_bold_18)
LV_FONT_DECLARE(app_bold_22)

namespace tscr {

Size SZ = Size::S;
Fonts F{};

namespace col {
uint32_t BG, CARD, LINE, TEXT, MUTED, FAINT, CYAN, AMBER, GREEN, RED, YEL, ORANGE, MOON, SHADE, BTN, BTN_LINE, SCREEN;
}
static int pal = -1;
static uint32_t hue = 0xFF2A1A;

const char* themeName(int t) {
    static const char* const N[TH_COUNT] = {"Auto", "Dark", "Light", "Night red", "Night green", "Night blue"};
    return t >= 0 && t < TH_COUNT ? N[t] : "";
}
bool nightPalette() { return pal >= TH_NIGHT_RED; }

uint32_t ink(uint32_t c) {
    if (!nightPalette()) return c;
    const int r = (c >> 16) & 255, g = (c >> 8) & 255, b = c & 255;
    float l = (0.30f * r + 0.55f * g + 0.15f * b) / 255.0f;      // luminosidad
    l = l < 0.06f ? l * 0.5f : 0.08f + 0.92f * l;                  // los fondos casi negros, se quedan negros
    const int hr = (hue >> 16) & 255, hg = (hue >> 8) & 255, hb = hue & 255;
    return (uint32_t)(int)(hr * l) << 16 | (uint32_t)(int)(hg * l) << 8 | (uint32_t)(int)(hb * l);
}

void setPalette(int t) {
    pal = t;
    using namespace col;
    if (t == TH_LIGHT) {                                           // PAL_LIGHT del tracker
        BG = 0xF4F7FA; CARD = 0xFFFFFF; LINE = 0xD5DEE6; TEXT = 0x131A22; MUTED = 0x5C6B7A; FAINT = 0x9AA8B6; CYAN = 0x1B8DB8;
        AMBER = 0xB05E00; GREEN = 0x1E9E5C; RED = 0xC83A3A; YEL = 0xB89400; ORANGE = 0xC86400; MOON = 0xE8C45A; SHADE = 0x3A4654;
        BTN = 0xE8EEF3; BTN_LINE = 0xC5D0DA; SCREEN = 0xD9E1E8;
        return;
    }
    BG = 0x131A22; CARD = 0x18222D; LINE = 0x263443; TEXT = 0xE8EEF3; MUTED = 0x9FB0BF; FAINT = 0x5C6B7A; CYAN = 0x28B5E1;
    AMBER = 0xFFB347; GREEN = 0x3CE68A; RED = 0xFF6B6B; YEL = 0xFFD84D; ORANGE = 0xFF9A3C; MOON = 0xF2EBD0; SHADE = 0x2B3A4A;
    BTN = 0x1E2A36; BTN_LINE = 0x2E3E4F; SCREEN = 0x0B1117;
    if (t >= TH_NIGHT_RED) {                                       // nocturno: la paleta oscura pasada a un solo color, fondo negro
        hue = t == TH_NIGHT_RED ? 0xFF2A1A : t == TH_NIGHT_GREEN ? 0x3CFF5A : 0x3A8CFF;
        BG = 0x000000; CARD = 0x161616; SCREEN = 0x000000; BTN = 0x101010; LINE = 0x303030; BTN_LINE = 0x484848;
    }                                                               // (el resto se pasa al tono al dibujar: ink)
}
static struct PalInit { PalInit() { setPalette(TH_DARK); } } palInit;

static lv_color_t C(uint32_t v) { return lv_color_hex(ink(v)); }

void D::fill(int x, int y, int ww, int hh, uint32_t c, int radius, lv_opa_t opa) const {
    if (ww <= 0 || hh <= 0) return;
    lv_draw_rect_dsc_t r;
    lv_draw_rect_dsc_init(&r);
    r.bg_color = C(c); r.bg_opa = opa; r.radius = radius;
    lv_area_t a = {ox + x, oy + y, ox + x + ww - 1, oy + y + hh - 1};
    lv_draw_rect(L, &r, &a);
}
void D::frame(int x, int y, int ww, int hh, uint32_t c, int bw, int radius) const {
    lv_draw_rect_dsc_t r;
    lv_draw_rect_dsc_init(&r);
    r.bg_opa = LV_OPA_TRANSP; r.border_color = C(c); r.border_width = bw; r.radius = radius;
    lv_area_t a = {ox + x, oy + y, ox + x + ww - 1, oy + y + hh - 1};
    lv_draw_rect(L, &r, &a);
}
void D::line(float x0, float y0, float x1, float y1, int width, uint32_t c, lv_opa_t opa) const {
    lv_draw_line_dsc_t l;
    lv_draw_line_dsc_init(&l);
    l.color = C(c); l.width = width; l.opa = opa; l.round_start = l.round_end = 1;
    l.p1.x = ox + x0; l.p1.y = oy + y0; l.p2.x = ox + x1; l.p2.y = oy + y1;
    lv_draw_line(L, &l);
}
void D::arc(int cx, int cy, int r, int width, uint32_t c, int a0, int a1, lv_opa_t opa) const {
    lv_draw_arc_dsc_t a;
    lv_draw_arc_dsc_init(&a);
    a.center.x = ox + cx; a.center.y = oy + cy; a.radius = r; a.width = width; a.color = C(c); a.opa = opa;
    a.start_angle = a0; a.end_angle = a1;
    lv_draw_arc(L, &a);
}
void D::disc(int cx, int cy, int r, uint32_t c, lv_opa_t opa) const { fill(cx - r, cy - r, 2 * r + 1, 2 * r + 1, c, LV_RADIUS_CIRCLE, opa); }
void D::tri(float x0, float y0, float x1, float y1, float x2, float y2, uint32_t c) const {
    lv_draw_triangle_dsc_t t;
    lv_draw_triangle_dsc_init(&t);
    t.color = C(c);
    t.p[0].x = ox + x0; t.p[0].y = oy + y0; t.p[1].x = ox + x1; t.p[1].y = oy + y1; t.p[2].x = ox + x2; t.p[2].y = oy + y2;
    lv_draw_triangle(L, &t);
}

void D::image(int x, int y, const lv_image_dsc_t* img) const {
    lv_draw_image_dsc_t id;
    lv_draw_image_dsc_init(&id);
    id.src = img;
    lv_area_t a = {ox + x, oy + y, ox + x + (int)img->header.w - 1, oy + y + (int)img->header.h - 1};
    lv_draw_image(L, &id, &a);
}

int textW(const char* s, const lv_font_t* f) {
    lv_point_t p;
    lv_text_get_size(&p, s, f, 0, 0, LV_COORD_MAX, LV_TEXT_FLAG_NONE);
    return p.x;
}

int D::text(int x, int y, const char* s, const lv_font_t* f, uint32_t c, Align a, int maxw) const {
    if (!s || !*s) return 0;
    std::string t = s;
    int tw = textW(t.c_str(), f);
    if (maxw > 0 && tw > maxw) {                                  // recorta por el final con «…»
        while (!t.empty() && textW((t + "\xE2\x80\xA6").c_str(), f) > maxw) {
            t.pop_back();
            while (!t.empty() && ((unsigned char)t.back() & 0xC0) == 0x80) t.pop_back();   // no partir un caracter UTF-8
            if (!t.empty() && ((unsigned char)t.back() & 0xC0) == 0xC0) t.pop_back();
        }
        t += "\xE2\x80\xA6";
        tw = textW(t.c_str(), f);
    }
    lv_draw_label_dsc_t l;
    lv_draw_label_dsc_init(&l);
    l.font = f; l.color = C(c); l.text = t.c_str(); l.text_local = 1;
    const int x1 = a == LEFT ? x : a == CENTER ? x - tw / 2 : x - tw;
    lv_area_t ar = {ox + x1, oy + y, ox + x1 + tw + 1, oy + y + lineH(f)};
    lv_draw_label(L, &l, &ar);
    return tw;
}

// ------------------------------------------------------------------ esfera (estilo sat-aprs, como r7_core / lcd_ui.h)
void dial(const D& d, int cx, int cy, int R0, float up, bool hasBrg, float brg, bool headingUp, bool hasNeedle, float needle) {
    const float s = R0 / 106.0f;
    auto at = [&](float deg, float r, float side, float& px, float& py) {
        const float t = (deg - up) * (float)M_PI / 180.0f, ux = sinf(t), uy = -cosf(t);
        px = cx + (r * ux - side * uy) * s; py = cy + (r * uy + side * ux) * s;
    };
    for (int i = 0; i <= 12; i++) {                                 // degradado radial
        const float f = i / 12.0f, r = R0 * (1.0f - 0.62f * f);
        auto mix = [&](int a, int b) { return (uint32_t)(a + (b - a) * f); };
        d.disc(cx, (int)(cy - 0.08f * R0 * f), (int)r, mix(0x06, 0x16) << 16 | mix(0x0b, 0x28) << 8 | mix(0x14, 0x3a));
    }
    d.arc(cx, cy, R0, 2, 0x334155);
    d.arc(cx, cy, (int)(62 * s), 1, 0x1e293b);
    for (int g = 0; g < 360; g += 5) {
        const bool mayor = g % 30 == 0, media = g % 10 == 0;
        float x0, y0, x1, y1;
        at((float)g, mayor ? 90.0f : media ? 94.0f : 97.0f, 0, x0, y0); at((float)g, 103, 0, x1, y1);
        d.line(x0, y0, x1, y1, mayor ? (R0 > 70 ? 2 : 1) + (R0 > 130) : 1, mayor ? 0xe2e8f0 : media ? 0x94a3b8 : 0x475569);
    }
    const lv_font_t* fl = R0 > 110 ? &app_bold_22 : R0 > 70 ? &app_bold_18 : &app_bold_14;
    const lv_font_t* fn = R0 > 110 ? &app_cond_18 : R0 > 70 ? &app_cond_14 : &app_cond_13;
    for (int g = 0; g < 360; g += 30) {
        static const char* card[] = {"N", "E", "S", "W"};
        const bool letra = g % 90 == 0;
        if (!letra && R0 < 56) continue;                            // esfera pequena: solo los cardinales
        char n[12];
        snprintf(n, sizeof n, "%d", g / 10);
        float px, py;
        at((float)g, letra ? 74.0f : 77.0f, 0, px, py);
        const lv_font_t* f = letra ? fl : fn;
        d.text((int)px, (int)py - lineH(f) / 2, letra ? card[g / 90] : n, f, g == 0 ? 0xf87171 : letra ? 0xf1f5f9 : 0x94a3b8, CENTER);
    }
    if (hasBrg) {                                                   // demora al destino: linea de puntos, flecha e indice en el borde
        const uint32_t A = 0xfbbf24;
        for (int k = 0; k < 7; k++) {
            float x0, y0, x1, y1;
            at(brg, 14 + k * 11.0f, 0, x0, y0); at(brg, 14 + k * 11.0f + 5, 0, x1, y1);
            d.line(x0, y0, x1, y1, R0 > 70 ? 3 : 2, A);
        }
        float a0, b0, a1, b1, a2, b2;
        at(brg, 92, 0, a0, b0); at(brg, 72, -9, a1, b1); at(brg, 72, 9, a2, b2);
        d.tri(a0, b0, a1, b1, a2, b2, A);
        at(brg, 104, 0, a0, b0); at(brg, 116, -6, a1, b1); at(brg, 116, 6, a2, b2);
        d.tri(a0, b0, a1, b1, a2, b2, A);
    }
    if (headingUp) {                                                // linea de fe: indice verde de la proa arriba
        const uint32_t G = 0x3CE68A;
        d.tri(cx, cy - 104 * s, cx - 7 * s, cy - 118 * s, cx + 7 * s, cy - 118 * s, G);
        d.line(cx, cy - 100 * s, cx, cy - 84 * s, R0 > 70 ? 3 : 2, G);
    }
    if (hasNeedle) {                                                // aguja del rotor: contrapeso y punta en dos tonos (como la 7B v2)
        float a0, b0, a1, b1, a2, b2;
        at(needle, 0, -5, a0, b0); at(needle, -34, 0, a1, b1); at(needle, 0, 5, a2, b2);
        d.tri(a0, b0, a1, b1, a2, b2, 0x475569);
        at(needle, 0, -7, a0, b0); at(needle, 86, 0, a1, b1); at(needle, 0, 0, a2, b2);
        d.tri(a0, b0, a1, b1, a2, b2, 0x7dd3fc);
        at(needle, 0, 0, a0, b0); at(needle, 86, 0, a1, b1); at(needle, 0, 7, a2, b2);
        d.tri(a0, b0, a1, b1, a2, b2, 0x0284c7);
    }
    const int h = (int)(8 * s) + 1;
    d.disc(cx, cy, h, 0x0f172a);
    d.arc(cx, cy, h, 2, 0x7dd3fc);
    d.disc(cx, cy, (int)(3 * s) + 1, 0x7dd3fc);
}

// ------------------------------------------------------------------ cielo GNSS
static uint32_t sysColor(char s) {                                  // los colores de la app (DISP > GPS): GPS verde, Galileo azul...
    switch (s) {
        case 'G': return 0x3CE68A;
        case 'E': return 0x28B5E1;
        case 'C': return 0xFF6B6B;
        case 'R': return 0x9FB0BF;
        default: return 0xC8D2DC;
    }
}
uint32_t snrColor(int snr) { return snr >= 40 ? col::GREEN : snr >= 30 ? 0xB8E04A : snr >= 20 ? col::AMBER : snr >= 0 ? col::RED : col::FAINT; }

void skyPlot(const D& d, int cx, int cy, int R, const proto::Sky& sky) {
    d.disc(cx, cy, R, col::SCREEN);
    for (int k = 1; k <= 3; k++) d.arc(cx, cy, R * k / 3, 1, col::LINE);
    d.line(cx - R, cy, cx + R, cy, 1, col::LINE);
    d.line(cx, cy - R, cx, cy + R, 1, col::LINE);
    d.text(cx, cy - R + 2, "N", F.lab, col::RED, CENTER);
    const int dot = R > 80 ? 7 : R > 50 ? 5 : 4;
    for (const proto::SkySat& s : sky.sats) {
        if (s.el < 0 || s.az < 0) continue;
        const float r = R * (90 - s.el) / 90.0f, t = s.az * (float)M_PI / 180.0f;
        const int x = cx + (int)(r * sinf(t)), y = cy - (int)(r * cosf(t));
        const uint32_t c = sysColor(s.sys);
        if (s.used) d.disc(x, y, dot, c); else d.arc(x, y, dot, 2, c);
        if (R > 60) { char n[6]; snprintf(n, sizeof n, "%d", s.prn); d.text(x + dot + 1, y - lineH(F.lab) / 2, n, F.lab, col::MUTED); }
    }
}

void snrBars(const D& d, int x, int y, int w, int h, const proto::Sky& sky) {
    std::vector<const proto::SkySat*> v;
    for (const proto::SkySat& s : sky.sats) if (s.snr > 0) v.push_back(&s);
    if (v.empty()) return;
    const int n = (int)v.size() > 24 ? 24 : (int)v.size();
    const int bw = w / n;
    for (int i = 0; i < n; i++) {
        const proto::SkySat& s = *v[i];
        int bh = s.snr * (h - 2) / 50;
        if (bh > h - 2) bh = h - 2;
        d.fill(x + i * bw + 1, y + h - bh, bw - 2, bh, s.used ? sysColor(s.sys) : col::FAINT, 2);
    }
    d.line(x, y + h, x + w, y + h, 1, col::LINE);
}

// ------------------------------------------------------------------ luna y sol
void moonDisc(const D& d, int cx, int cy, int r, double lit, bool waxing, bool south) {
    d.disc(cx, cy, r, col::SHADE);
    const bool right = waxing != south;                             // creciente en el norte: iluminada a la derecha
    const double k = 1.0 - 2.0 * lit;                               // posicion del terminador (-1 llena ... 1 nueva)
    for (int y = -r; y <= r; y++) {
        const double half = std::sqrt((double)r * r - (double)y * y);
        const double term = k * half;                               // x del terminador, positivo hacia el lado iluminado
        int x0, x1;
        if (right) { x0 = (int)std::lround(cx + term); x1 = (int)std::lround(cx + half); }
        else { x0 = (int)std::lround(cx - half); x1 = (int)std::lround(cx - term); }
        if (x1 > x0) d.fill(x0, cy + y, x1 - x0, 1, col::MOON);
    }
    d.arc(cx, cy, r, 1, 0x9C9686, 0, 360, LV_OPA_60);
}

void sunIcon(const D& d, int cx, int cy, int r) {
    for (int k = 0; k < 8; k++) {
        const float t = k * (float)M_PI / 4;
        d.line(cx + (r + 3) * sinf(t), cy - (r + 3) * cosf(t), cx + (r * 1.5f + 3) * sinf(t), cy - (r * 1.5f + 3) * cosf(t), r > 14 ? 3 : 2, col::AMBER);
    }
    d.disc(cx, cy, r, col::AMBER);
}

// ------------------------------------------------------------------ simbolo APRS
void symbol(const D& d, int x, int y, int size, char table, char code) {
    if (code < '!' || code > '~') return;
    const int SYM = 28;
    const lv_area_t saved = d.L->_clip_area;
    lv_area_t cell = {d.ox + x, d.oy + y, d.ox + x + size - 1, d.oy + y + size - 1}, clip;
    if (!lv_area_intersect(&clip, &saved, &cell)) return;
    d.L->_clip_area = clip;                                        // de la hoja solo se ve la casilla
    auto put = [&](const lv_image_dsc_t* img, char c) {
        const int i = c - '!';
        lv_draw_image_dsc_t dsc;
        lv_draw_image_dsc_init(&dsc);
        dsc.src = img;
        dsc.scale_x = dsc.scale_y = (int32_t)(size * 256 / SYM);
        dsc.pivot.x = 0; dsc.pivot.y = 0;
        dsc.antialias = 1;
        if (nightPalette()) { dsc.recolor = lv_color_hex(ink(0xE8EEF3)); dsc.recolor_opa = LV_OPA_COVER; }
        const float k = size / (float)SYM;
        lv_area_t ia;
        ia.x1 = cell.x1 - (int)std::lround((i % 16) * SYM * k);
        ia.y1 = cell.y1 - (int)std::lround((i / 16) * SYM * k);
        ia.x2 = ia.x1 + img->header.w - 1; ia.y2 = ia.y1 + img->header.h - 1;
        lv_draw_image(d.L, &dsc, &ia);
    };
    put(table == '/' ? &aprs_sym_0 : &aprs_sym_1, code);
    if (table != '/' && table != '\\' && ((table >= '0' && table <= '9') || (table >= 'A' && table <= 'Z') || (table >= 'a' && table <= 'j'))) put(&aprs_sym_2, table);
    d.L->_clip_area = saved;
}

// ------------------------------------------------------------------ bateria y barras
void battery(const D& d, int x, int y, int w, int h, int pct, bool usb, bool chg) {
    const uint32_t c = usb ? col::CYAN : pct < 0 ? col::FAINT : pct <= 15 ? col::RED : pct <= 35 ? col::AMBER : col::GREEN;
    const int nub = w / 10 + 1;
    d.frame(x, y, w - nub, h, col::TEXT, 1, 2);
    d.fill(x + w - nub, y + h / 4, nub, h - h / 2, col::TEXT, 1);
    const int inner = w - nub - 4;
    const int fw = usb ? inner : pct < 0 ? 0 : inner * (pct > 100 ? 100 : pct) / 100;
    d.fill(x + 2, y + 2, fw, h - 4, c, 1);
    if (chg || usb) {                                               // rayo
        const int mx = x + (w - nub) / 2, my = y + h / 2;
        d.tri(mx + 1, y + 1, mx - h / 3, my + 1, mx, my, col::BG);
        d.tri(mx - 1, y + h - 1, mx + h / 3, my - 1, mx, my, col::BG);
    }
}

void sBars(const D& d, int x, int y, int w, int h, int units) {
    const int n = 5, bw = w / n;
    const int on = units <= 0 ? 0 : units >= 9 ? 5 : (units + 1) / 2;
    for (int i = 0; i < n; i++) {
        const int bh = h * (i + 1) / n;
        const uint32_t c = i < on ? (units > 9 && i == n - 1 ? col::RED : units >= 9 ? col::GREEN : col::CYAN) : col::LINE;
        d.fill(x + i * bw, y + h - bh, bw - 1, bh, c, 1);
    }
}

static const uint32_t S_COLORS[15] = {0x4FC3E0, 0x52D4C0, 0x5BDFA0, 0x72E688, 0x96EA74, 0xD4E650, 0xF2DE3E, 0xFFCF33, 0xFF9A2E,
                                      0xFF5A3C, 0xFF4636, 0xFF3A33, 0xFF3030, 0xFF2A2A, 0xFF2424};   // los de Widgets.kt de la app
static uint32_t mixc(uint32_t a, uint32_t b, float t) {
    auto ch = [&](int s) { const int x = (a >> s) & 255, y = (b >> s) & 255; return (uint32_t)(int)(x + (y - x) * t + 0.5f) << s; };
    return ch(16) | ch(8) | ch(0);
}
int sMeterBar(const D& d, int x, int y, int w, int v) {
    const int lit = v < 0 ? 0 : v > 15 ? 15 : v;
    char lab[12];
    if (v < 0) snprintf(lab, sizeof lab, "S-");
    else if (v <= 9) snprintf(lab, sizeof lab, "S%d", v);
    else snprintf(lab, sizeof lab, "S9+%d", (lit - 9) * 10);
    const lv_font_t* fr = F.monoL;
    const lv_font_t* fl = F.lab;
    const int readW = textW("S9+60", fr);                          // ancho fijo: la barra no baila con la lectura
    const int k = SZ == Size::S ? 2 : SZ == Size::M ? 3 : 4;       // medidas en cuartos de dp
    const int markH = 4 * k + 2, sH = 5 * k / 2 + 1, sHi = 13 * k / 4 + 1, gap = k > 2 ? 2 : 1;
    const int barW = w - 8 - readW;
    const float wsum = (float)(barW - 8), leftW = wsum * 9 / 15, rightW = wsum * 6 / 15;
    const int bottom = y + markH, colH = markH + 1 + lineH(fl), H = colH > lineH(fr) ? colH : lineH(fr);
    float cx[15];
    auto seg = [&](int i, float x0, float ww, int n, int j) {
        const float sw = (ww - gap * (n - 1)) / n, sx = x0 + j * (sw + gap);
        const int hh = i <= 9 ? sH : sHi;
        const uint32_t c = S_COLORS[i - 1];
        d.fill((int)(sx + 0.5f), bottom - hh, (int)(sx + sw + 0.5f) - (int)(sx + 0.5f), hh, i <= lit ? c : mixc(col::BG, c, 0.15f), k > 2 ? 2 : 1);
        cx[i - 1] = sx + sw / 2;
    };
    const float x0 = (float)x, xr = x + leftW + 8;
    for (int i = 1; i <= 9; i++) seg(i, x0, leftW, 9, i - 1);
    d.fill((int)(x0 + leftW + 0.5f) + 3, bottom - markH, 2, markH, mixc(col::BG, col::TEXT, 0.8f), 1);
    for (int i = 10; i <= 15; i++) seg(i, xr, rightW, 6, i - 10);
    static const int LI[8] = {1, 3, 5, 7, 9, 11, 13, 15};
    static const char* const LT[8] = {"1", "3", "5", "7", "9", "+20", "+40", "+60"};
    for (int j = 0; j < 8; j++) d.text((int)cx[LI[j] - 1], bottom + 1, LT[j], fl, j == 4 ? S_COLORS[8] : col::FAINT, CENTER);
    d.text(x + w, y + (H - lineH(fr)) / 2, lab, fr, lit == 0 ? col::FAINT : S_COLORS[lit - 1], RIGHT);
    return H;
}

uint32_t levelColor(int lv) { return lv >= 3 ? col::RED : lv == 2 ? col::ORANGE : lv == 1 ? col::YEL : col::MUTED; }

}  // namespace tscr
