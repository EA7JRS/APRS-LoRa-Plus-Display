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
#include "aistargets.h"
#include "navtex.h"
#include "tides.h"

namespace tscr {

// Colores (los de las tintas del tracker: PAL_DARK / PAL_LIGHT de display.cpp, que son los de la app). Cambian con el tema.
namespace col {
extern uint32_t BG, CARD, LINE, TEXT, MUTED, FAINT, CYAN, AMBER, GREEN, RED, YEL, ORANGE, MOON, SHADE, BTN, BTN_LINE, SCREEN;
}
// Tema: 0 automatico (claro de dia, oscuro de noche), 1 oscuro, 2 claro, 3 / 4 / 5 nocturno (tactico) rojo / verde / azul
enum Theme : int { TH_AUTO, TH_DARK, TH_LIGHT, TH_NIGHT_RED, TH_NIGHT_GREEN, TH_NIGHT_BLUE, TH_COUNT };
const char* themeName(int t);
void setPalette(int t);          // t ya resuelto (sin TH_AUTO)
bool nightPalette();              // nocturno: todo en tonos de un color sobre negro
uint32_t ink(uint32_t c);         // color de dibujo: en nocturno, su luminosidad en el tono elegido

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
    void image(int x, int y, const lv_image_dsc_t* img) const;              // imagen ya hecha (la SSDV recibida)
    // texto en una linea; y = arriba de la linea; devuelve el ancho dibujado. maxw > 0 recorta con puntos
    int text(int x, int y, const char* s, const lv_font_t* f, uint32_t c, Align a = LEFT, int maxw = 0) const;
    int text(int x, int y, const std::string& s, const lv_font_t* f, uint32_t c, Align a = LEFT, int maxw = 0) const { return text(x, y, s.c_str(), f, c, a, maxw); }
};
int textW(const char* s, const lv_font_t* f);
inline int lineH(const lv_font_t* f) { return lv_font_get_line_height(f); }

// Dibujos con nombre
// Esfera con el estilo de sat-aprs: rosa que gira con lo que va arriba (up), N roja, demora (ambar) e indice de la proa
void dial(const D& d, int cx, int cy, int R, float up, bool hasBrg, float brg, bool headingUp, bool hasNeedle = false, float needle = 0);   // needle: aguja azul del rotor
void skyPlot(const D& d, int cx, int cy, int R, const proto::Sky& sky);
void snrBars(const D& d, int x, int y, int w, int h, const proto::Sky& sky);
void moonDisc(const D& d, int cx, int cy, int r, double lit, bool waxing, bool south);
void sunIcon(const D& d, int cx, int cy, int r);
void symbol(const D& d, int x, int y, int size, char table, char code);   // simbolo APRS de la hoja de 28 px, escalado
void battery(const D& d, int x, int y, int w, int h, int pct, bool usb, bool charging);
void sBars(const D& d, int x, int y, int w, int h, int units);              // barras de senal (0..9, >9 = S9+)
// S-meter como SMeterBar de la app y la pantalla de la caja del rotor: 9 segmentos S y 6 sobre S9 con los colores IARU,
// los apagados con el 15 % de su color, marca en S9, escala 1 3 5 7 9 / +20 +40 +60 y la lectura a la derecha.
// v: 0..9 = S0..S9, 10..15 = S9+10..+60, < 0 sin dato. Devuelve el alto dibujado.
int sMeterBar(const D& d, int x, int y, int w, int v);
uint32_t snrColor(int snr);
uint32_t levelColor(int lv);                                                // avisos: 0 info, 1 amarillo, 2 naranja, 3 rojo

// Paginas (tscr_pages.cpp)
// manipulador de la propia pantalla (src/cwkey.*), copiado aqui para dibujar sin Arduino
struct KeyInfo {
    bool supported = false, on = false, down = false, remote = false, swap = false;
    int mode = 2, wpm = 20, estWpm = 0, hz = 700, pinDit = -1, pinDah = -1;
    uint32_t lastMs = 0;
    std::string sent, pending;
};

// emisora por CAT (src/radiocat.*), copiada aqui para dibujar sin Arduino
struct RadioInfo {
    bool on = false, link = false, ptt = false, split = false;
    uint64_t freq = 0, txFreq = 0;
    std::string mode, status;
    char vfo = 'A';
    int smeter = -1;           // 0..15 (S0..S9, S9+10..+60)
    std::string rig;           // "Yaesu", "rigctld"...
    int step = 1000;           // paso de las teclas - / + de la pagina (Hz)
};

struct Ctx {
    const proto::Model* m;
    uint32_t now;          // millis()
    int64_t ut;          // hora UTC de esta pantalla (0 = sin hora)
    int sub;               // vista dentro de la pagina (se cambia tocando la pagina)
    // Lo que trae la propia pantalla por su red (pestana Network): tiempo de internet o de la LAN, avisos y tiempo espacial
    const plotter::DataStore* store = nullptr;
    const std::vector<plotter::Alert>* netAlerts = nullptr;
    const plotter::SpaceWx* netSpace = nullptr;
    const plotter::AisTargets* lanAis = nullptr;   // blancos AIS de la red propia (boat::targets)
    const plotter::NavtexLog* navtex = nullptr;    // mensajes NAVTEX por la red propia (boat::navtex)
    bool navtexAlarm = false;                      // alarma de busqueda y salvamento sin reconocer
    const char* (*sourceName)(plotter::Source) = nullptr;
    const char* clockSrc = nullptr;   // quien puso la hora de esta pantalla (GPS, NTP, RTC)
    const tide::Curve* tideNet = nullptr;     // mareas de Open-Meteo bajadas por la WiFi propia
    const char* tideNetStatus = nullptr;
    bool manual = false;                      // rotor movido a mano desde aqui (rotext)
    KeyInfo key;                              // manipulador de la pantalla (pagina MORSE)
    RadioInfo radio;                          // emisora por CAT (pagina RADIO)
    std::string satUpd;                       // archivo de satelites por la WiFi de la pantalla (src/satupd.*): lo que pasa
    int satUpdPhase = 0;                      // satupd::Phase
    // camara de la 3.5B-C (src/camera.*): la ultima foto, su numero y lo que pasa con ella
    bool camOk = false;
    const std::vector<uint8_t>* camJpeg = nullptr;
    uint32_t camRev = 0;
    std::string camText;
};
int subViews(int page, const Ctx& c);                                      // cuantas vistas tiene (1 = solo una)
void drawPage(const D& d, int page, const Ctx& c, std::string& title, std::string& right);
bool nativePage(int page);                                                  // se dibuja aqui (si no, el texto de la pantalla del tracker)
bool windAvailable(const Ctx& c);                                          // hay viento para la pagina WIND
int aisCount(const Ctx& c);                                                // blancos AIS (red propia + tracker) para el radar
int aprsCount(const Ctx& c);                                               // estaciones APRS con posicion (y la nuestra)
int navtexRowAt(const Ctx& c, int y);                                      // fila de la lista NAVTEX tocada (-1 = ninguna)
int navtexScroll(const Ctx& c, int dir);                                   // detalle: siguiente trozo del texto; -1 = se acabo (vuelve a la lista)
void navtexOpen(int index);                                                // detalle de ese mensaje desde el principio
int satFrameRowAt(const Ctx& c, int y);                                    // SATELLITE, tramas: fila tocada
void satFrameOpen(int index);                                              // abre esa trama (0 = la mas nueva)
int satFrameScroll();                                                      // trama: pagina siguiente; -1 = se acabo
int radioHitAt(int x, int y);                                               // RADIO: tecla tocada (-1 ninguna; 0 -, 1 paso, 2 +, 3 A/B, 10.. modos)
extern const char* const RADIO_MODES[6];                                    // modos de las teclas de RADIO (nombres de Hamlib)
int listRowAt(int y);                                                       // STATIONS: fila tocada
void setLastIndex(int i);                                                   // LAST APRS: estacion a la vista
bool ownPos(const proto::Model& m, double& lat, double& lon);

}  // namespace tscr
