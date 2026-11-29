/*
 * Copyright (C) 2026 Manuel - EA7JRS
 * SPDX-License-Identifier: GPL-3.0-or-later
 *
 * Pantalla del tracker: dibujo de las paginas con LVGL (capa de la zona de la pagina) a la resolucion de cada placa.
 * Coordenadas relativas a la esquina de la zona. Colores de la app Android (Theme.kt), como la pantalla a color del tracker.
 */
#pragma once
#include <lvgl.h>
#include <cstdint>
#include <string>
#include "protocol.h"
#include "store.h"

namespace tscr {

// Colores (los de las tintas del tracker: pages, PAL_DARK)
namespace col {
constexpr uint32_t BG = 0x131A22, CARD = 0x18222D, LINE = 0x263443, TEXT = 0xE8EEF3, MUTED = 0x9FB0BF, FAINT = 0x5C6B7A,
                   CYAN = 0x28B5E1, AMBER = 0xFFB347, GREEN = 0x3CE68A, RED = 0xFF6B6B, YEL = 0xFFD84D, ORANGE = 0xFF9A3C,
                   MOON = 0xF2EBD0, SHADE = 0x2B3A4A, BTN = 0x1E2A36, BTN_LINE = 0x2E3E4F;
}

// Tamanos de letra segun la placa (S 240, M 480 x 320, P 480 x 640)
struct Fonts {
    const lv_font_t *lab, *txt, *mono, *monoL, *bold, *boldL, *big, *huge;
};
enum class Size { S, M, P };
extern Size SZ;
extern Fonts F;

enum Align { LEFT, CENTER, RIGHT };

struct D {
    lv_layer_t* L = nullptr;
    int ox = 0, oy = 0, w = 0, h = 0;
    void fill(int x, int y, int ww, int hh, uint32_t c, int radius = 0, lv_opa_t opa = LV_OPA_COVER) const;
    void frame(int x, int y, int ww, int hh, uint32_t c, int bw = 1, int radius = 0) const;
    void line(float x0, float y0, float x1, float y1, int width, uint32_t c, lv_opa_t opa = LV_OPA_COVER) const;
    void arc(int cx, int cy, int r, int width, uint32_t c, int a0 = 0, int a1 = 360, lv_opa_t opa = LV_OPA_COVER) const;
    void disc(int cx, int cy, int r, uint32_t c, lv_opa_t opa = LV_OPA_COVER) const;
    void tri(float x0, float y0, float x1, float y1, float x2, float y2, uint32_t c) const;
    // texto en una linea; y = arriba de la linea; devuelve el ancho dibujado. maxw > 0 recorta con puntos
    int text(int x, int y, const char* s, const lv_font_t* f, uint32_t c, Align a = LEFT, int maxw = 0) const;
    int text(int x, int y, const std::string& s, const lv_font_t* f, uint32_t c, Align a = LEFT, int maxw = 0) const { return text(x, y, s.c_str(), f, c, a, maxw); }
};
int textW(const char* s, const lv_font_t* f);
inline int lineH(const lv_font_t* f) { return lv_font_get_line_height(f); }

// Dibujos con nombre
// Esfera con el estilo de sat-aprs: rosa que gira con lo que va arriba (up), N roja, demora (ambar) e indice de la proa
void dial(const D& d, int cx, int cy, int R, float up, bool hasBrg, float brg, bool headingUp);
void skyPlot(const D& d, int cx, int cy, int R, const proto::Sky& sky);
void snrBars(const D& d, int x, int y, int w, int h, const proto::Sky& sky);
void moonDisc(const D& d, int cx, int cy, int r, double lit, bool waxing, bool south);
void sunIcon(const D& d, int cx, int cy, int r);
void symbol(const D& d, int x, int y, int size, char table, char code);   // simbolo APRS de la hoja de 28 px, escalado
void battery(const D& d, int x, int y, int w, int h, int pct, bool usb, bool charging);
void sBars(const D& d, int x, int y, int w, int h, int units);              // barras de senal (0..9, >9 = S9+)
uint32_t snrColor(int snr);
uint32_t levelColor(int lv);                                                // avisos: 0 info, 1 amarillo, 2 naranja, 3 rojo

// Paginas (tscr_pages.cpp)
struct Ctx {
    const proto::Model* m;
    uint32_t now;          // millis()
    int64_t ut;          // hora UTC de esta pantalla (0 = sin hora)
    int sub;               // vista dentro de la pagina (se cambia tocando la pagina)
    // Lo que trae la propia pantalla por su red (pestana Network): tiempo de internet o de la LAN, avisos y tiempo espacial
    const plotter::DataStore* store = nullptr;
    const std::vector<plotter::Alert>* netAlerts = nullptr;
    const plotter::SpaceWx* netSpace = nullptr;
    const char* (*sourceName)(plotter::Source) = nullptr;
    const char* clockSrc = nullptr;   // quien puso la hora de esta pantalla (GPS, NTP, RTC)
};
int subViews(int page, const Ctx& c);                                      // cuantas vistas tiene (1 = solo una)
void drawPage(const D& d, int page, const Ctx& c, std::string& title, std::string& right);
bool nativePage(int page);                                                  // se dibuja aqui (si no, el texto de la pantalla del tracker)
int listRowAt(int y);                                                       // STATIONS: fila tocada
void setLastIndex(int i);                                                   // LAST APRS: estacion a la vista
bool ownPos(const proto::Model& m, double& lat, double& lon);

}  // namespace tscr
