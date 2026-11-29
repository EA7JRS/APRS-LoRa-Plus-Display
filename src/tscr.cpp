/*
 * Copyright (C) 2026 Manuel - EA7JRS
 * SPDX-License-Identifier: GPL-3.0-or-later
 */
#include "tscr.h"
#include "sound.h"
#include "cwkey.h"
#include "cwkey_core.h"
#include "radiocat.h"
#include "satupd.h"
#include "satfile.h"
#include "camera.h"
#include "imu.h"
#include "sdlog.h"
#include "tscr_draw.h"
#include "tscr_fmt.h"
#include "tracker_link.h"
#include "board.h"
#include <lvgl.h>
#include <cmath>
#include <ctime>
#include <cstring>
#include <vector>

LV_FONT_DECLARE(app_cond_13)
LV_FONT_DECLARE(app_cond_14)
LV_FONT_DECLARE(app_cond_16)
LV_FONT_DECLARE(app_cond_18)
LV_FONT_DECLARE(app_text_16)
LV_FONT_DECLARE(app_text_18)
LV_FONT_DECLARE(app_text_20)
LV_FONT_DECLARE(app_text_24)
LV_FONT_DECLARE(app_mono_16)
LV_FONT_DECLARE(app_mono_20)
LV_FONT_DECLARE(app_mono_22)
LV_FONT_DECLARE(app_mono_28)
LV_FONT_DECLARE(app_mono_31)
LV_FONT_DECLARE(app_mono_40)
LV_FONT_DECLARE(app_mono_50)
LV_FONT_DECLARE(app_mono_64)
LV_FONT_DECLARE(app_bold_17)
LV_FONT_DECLARE(app_bold_18)
LV_FONT_DECLARE(app_bold_20)
LV_FONT_DECLARE(app_bold_22)
LV_FONT_DECLARE(app_bold_26)
LV_FONT_DECLARE(app_bold_27)
LV_FONT_DECLARE(app_bold_34)

namespace tscr {

using namespace tf;

static proto::Model* M = nullptr;
static lv_obj_t *scr, *hdr, *area, *dots, *menu;
static lv_obj_t* prevScr = nullptr;
static int page = P_MAIN, sub = 0;
static bool on = false, pending = false, linkedBefore = false;
static void (*saveCb)(bool) = nullptr;
static uint32_t drawnRev = 0xFFFFFFFF, drawnSec = 0, altAskMs = 0, actAskMs = 0;
static int screenAsked = -1, skyAsked = -1, viewAsked = -1;
static std::string title, right;
static Ctx ctx{};
static int hdrH, dotsH, pad;

static lv_color_t C(uint32_t v) { return lv_color_hex(ink(v)); }
static uint32_t nowMs() { return lv_tick_get(); }

static int64_t unixNow() {
    const time_t t = time(nullptr);
    return t > 1704067200 ? (int64_t)t : 0;                       // antes de 2024: sin hora
}

// Paginas del modo de ahora (las que manda el tracker; sin "view", las de un tracker APRS)
static int indexOf(const std::vector<int>& v, int p) { for (size_t i = 0; i < v.size(); i++) if (v[i] == p) return (int)i; return -1; }
static const plotter::NavtexLog* nvLog = nullptr;
static bool (*nvAlarmFn)() = nullptr;
static void (*nvAckFn)() = nullptr;
static void fillCtx();
static std::vector<int> visible() {
    std::vector<int> v = M->view.ok && !M->view.vis.empty() ? M->view.vis : std::vector<int>{P_MAIN, P_MSG, P_LAST, P_LIST, P_GPS, P_COMPASS, P_ALT, P_WX, P_CLOCK};
    fillCtx();
    if (windAvailable(ctx) || page == P_WIND) {                     // rosa de viento propia de la pantalla, tras TELEMETRY
                                                                    // (se queda mientras se mira aunque el viento falte un rato)
        size_t i = 0;
        while (i < v.size() && v[i] != P_WX) i++;
        v.insert(i < v.size() ? v.begin() + i + 1 : v.end(), P_WIND);
    }
    // NAVTEX propio, tras WIND (o TELEMETRY), si hay mensajes por la red
    if ((nvLog && !nvLog->items().empty()) || page == P_NAVTEX) {
        int i = indexOf(v, P_WIND);
        if (i < 0) i = indexOf(v, P_WX);
        v.insert(i >= 0 ? v.begin() + i + 1 : v.end(), P_NAVTEX);
    }
    // la emisora por CAT, tras NAVTEX / WIND / TELEMETRY, si hay enlace elegido
    if (rcat::active() || page == P_RADIO) {
        int i = indexOf(v, P_NAVTEX);
        if (i < 0) i = indexOf(v, P_WIND);
        if (i < 0) i = indexOf(v, P_WX);
        v.insert(i >= 0 ? v.begin() + i + 1 : v.end(), P_RADIO);
    }
    // radar APRS propio, tras STATIONS (o MAIN), si hay estaciones con posicion y la nuestra
    if (aprsCount(ctx) > 0 || page == P_APRSRADAR) {
        int i = indexOf(v, P_LIST);
        if (i < 0) i = indexOf(v, P_MAIN);
        v.insert(i >= 0 ? v.begin() + i + 1 : v.end(), P_APRSRADAR);
    }
    // radar AIS propio, tras el APRS (o STATIONS, o MAIN), si hay blancos y el modo del tracker no tiene ya su pagina AIS (que se dibuja igual)
    if (indexOf(v, P_AIS) < 0 && (aisCount(ctx) > 0 || page == P_RADAR)) {
        int i = indexOf(v, P_APRSRADAR);
        if (i < 0) i = indexOf(v, P_LIST);
        if (i < 0) i = indexOf(v, P_MAIN);
        v.insert(i >= 0 ? v.begin() + i + 1 : v.end(), P_RADAR);
    }
    return v;
}

static const char* (*clockFn)() = nullptr;
void setClockSource(const char* (*fn)()) { clockFn = fn; }
static bool manualOn();
static const tide::Curve* tideNet = nullptr;
static const char* (*tideSt)() = nullptr;
void setTides(const tide::Curve* net, const char* (*status)()) { tideNet = net; tideSt = status; }
static int radioStepHz = 1000;                                  // paso de las teclas - / + de RADIO
static void fillCtx() {
    ctx.m = M; ctx.now = nowMs(); ctx.ut = unixNow(); ctx.sub = sub;
    ctx.clockSrc = clockFn ? clockFn() : nullptr;
    ctx.tideNet = tideNet;
    ctx.tideNetStatus = tideSt ? tideSt() : nullptr;
    ctx.manual = manualOn();
    ctx.navtex = nvLog;
    ctx.navtexAlarm = nvAlarmFn ? nvAlarmFn() : false;
    const cwkey::Status k = cwkey::status();
    ctx.key.supported = k.supported; ctx.key.on = k.on; ctx.key.down = k.down; ctx.key.remote = k.remote; ctx.key.swap = k.swap;
    ctx.key.mode = k.mode; ctx.key.wpm = k.wpm; ctx.key.estWpm = k.estWpm; ctx.key.hz = k.hz;
    ctx.key.pinDit = k.pinDit; ctx.key.pinDah = k.pinDah; ctx.key.lastMs = k.lastMs;
    ctx.key.sent = k.sent; ctx.key.pending = k.pending;
    {
        const rcat::State r = rcat::state();
        ctx.radio.on = rcat::active();
        ctx.radio.link = r.link; ctx.radio.freq = r.freq; ctx.radio.txFreq = r.txFreq; ctx.radio.mode = r.mode; ctx.radio.vfo = r.vfo;
        ctx.radio.ptt = r.ptt; ctx.radio.split = r.split; ctx.radio.smeter = r.smeter;
        ctx.radio.status = rcat::status();
        const rcat::Config& rc = rcat::config();
        ctx.radio.rig = rc.link == rcat::NET ? std::string("Hamlib rigctld") : rcat::protoName(rc.proto);
        ctx.radio.step = radioStepHz;
    }
    const satupd::Status su = satupd::status();
    ctx.satUpdPhase = su.phase;
    ctx.camOk = cam::available();
    ctx.camJpeg = &cam::jpeg();
    ctx.camRev = cam::rev();
    {
        const cam::Status cs = cam::status();
        ctx.camText = cs.phase == cam::SENDING ? "Sending " + std::to_string(cs.total ? cs.done * 100 / cs.total : 0) + " %" : cs.text;
    }
    ctx.satUpd = su.phase == satupd::SEND ? "Sending satellites " + std::to_string(su.total ? su.done * 100 / su.total : 0) + " %" : su.text;
}

// ------------------------------------------------------------------ dibujo
static void areaDraw(lv_event_t* e) {
    lv_area_t a;
    lv_obj_get_coords(area, &a);
    D d;
    d.L = lv_event_get_layer(e);
    d.ox = a.x1; d.oy = a.y1; d.w = lv_area_get_width(&a); d.h = lv_area_get_height(&a);
    fillCtx();
    title.clear(); right.clear();
    drawPage(d, page, ctx, title, right);
    lv_obj_invalidate(hdr);
}

// Luces del tracker con las reglas de la banda A de la app (eventos rf y led; FM de la T-TWR: ptt y busy): TX, RX,
// MSG (1 s cada 5 s, como su LED) y EMG (parpadeo 250 / 500 ms)
struct Lights { bool tx, rx, msg, emg, halo; };
static Lights lights() {
    Lights l{};
    if (trk::state() != trk::State::Linked) return l;
    const uint32_t now = nowMs();
    l.tx = (M->rf.txSinceMs && now - M->rf.txSinceMs < 15000) || (M->fm.ok && M->fm.ptt);
    l.rx = !l.tx && ((M->rf.rxAtMs && now - M->rf.rxAtMs < 600) || (M->fm.ok && M->fm.busy));
    l.msg = M->leds.ok && M->leds.msg && now % 5000 < 1000;
    l.emg = M->leds.ok && M->leds.emg && now % 500 < 250;
    l.halo = M->leds.flash;
    return l;
}
static bool lightsBusy() {                                          // hay que repintar la cabecera a menudo
    if (trk::state() != trk::State::Linked) return false;
    const uint32_t now = nowMs();
    return (M->rf.rxAtMs && now - M->rf.rxAtMs < 800) || (M->leds.ok && (M->leds.msg || M->leds.emg)) || (M->rf.txSinceMs && now - M->rf.txSinceMs < 16000);
}
// Dos luces sin letrero (devuelve el ancho usado): la de la radio, roja emitiendo y verde al oir; la de avisos, ambar con
// mensajes sin leer y roja parpadeando con una emergencia (aro blanco si lleva el destello)
static int drawLights(const D& d, int x, uint32_t) {
    const Lights l = lights();
    const uint32_t off = nightPalette() ? col::FAINT : 0x0E3A4F;
    const int r = SZ == Size::S ? 4 : SZ == Size::P ? 7 : 5, g = 2 * r + (SZ == Size::S ? 4 : 6), cy = d.h / 2;
    const bool radioOn = l.tx || l.rx, alertOn = l.emg || l.msg;
    const uint32_t radio = l.tx ? 0xFF5A5A : 0x3CE68A, alert = l.emg ? 0xFF5A5A : 0xFFB347;
    const int c1 = x + r, c2 = x + r + g;
    if (radioOn) d.disc(c1, cy, r + 2, (radio & 0xFEFEFE) >> 1 | 0x101010);
    d.disc(c1, cy, r, radioOn ? radio : off);
    if (alertOn) d.disc(c2, cy, r + 2, (alert & 0xFEFEFE) >> 1 | 0x101010);
    d.disc(c2, cy, r, alertOn ? alert : off);
    if (l.emg && l.halo) d.arc(c2, cy, r + 1, 2, 0xFFFFFF);
    return g + 2 * r;
}

static void hdrDraw(lv_event_t* e) {
    lv_area_t a;
    lv_obj_get_coords(hdr, &a);
    D d;
    d.L = lv_event_get_layer(e);
    d.ox = a.x1; d.oy = a.y1; d.w = lv_area_get_width(&a); d.h = lv_area_get_height(&a);
    const bool linked = trk::state() == trk::State::Linked;
    const bool sos = M->view.sos && (nowMs() / 500) % 2;
    const bool night = nightPalette();                              // nocturno: cabecera apagada, sin la barra de color
    const uint32_t onHead = night ? col::TEXT : col::BG;
    d.fill(0, 0, d.w, d.h, sos ? col::RED : night ? col::CARD : linked ? col::CYAN : col::FAINT);
    const int ty = (d.h - lineH(F.bold)) / 2;
    // bateria del tracker a la izquierda (como su cabecera)
    const std::string& b = M->view.bat;
    const bool usb = b == "USB";
    int pct = -1;
    if (!b.empty() && !usb) pct = atoi(b.c_str());
    else if (M->sensors.battPct >= 0) pct = M->sensors.battPct;
    const int bh = d.h * 2 / 5, bw = bh * 2;
    battery(d, pad, (d.h - bh) / 2, bw, bh, pct, usb, false);
    std::string bt = usb ? "USB" : pct >= 0 ? std::to_string(pct) + "%" : "";
    int lx = pad + bw + 6;
    if (SZ != Size::S) {                                            // en la 1.69 solo el icono: el titulo necesita el sitio
        d.text(pad + bw + 4, ty, bt, F.bold, onHead);
        lx = pad + bw + 4 + textW("100%", F.bold) + 8;
    }
    const int left = lx + drawLights(d, lx, onHead) + 6;            // las dos luces tras la bateria
    std::string t = linked ? (title.empty() ? pageTitle(page) : title) : trk::stateText();
    for (char& ch : t) ch = (char)toupper((unsigned char)ch);
    std::string r = sos ? "SOS" : right;
    const int rw = r.empty() ? 0 : textW(r.c_str(), F.bold) + pad + 6;
    // el titulo siempre centrado en la pantalla (se recorta si no cabe entre las luces y la etiqueta de la derecha)
    const int side = left > rw ? left : rw;
    d.text(d.w / 2, ty, t, F.bold, onHead, CENTER, d.w - 2 * side);
    if (!r.empty()) d.text(d.w - pad, ty, r, F.bold, onHead, RIGHT);
}

static void dotsDraw(lv_event_t* e) {
    lv_area_t a;
    lv_obj_get_coords(dots, &a);
    D d;
    d.L = lv_event_get_layer(e);
    d.ox = a.x1; d.oy = a.y1; d.w = lv_area_get_width(&a); d.h = lv_area_get_height(&a);
    const std::vector<int> v = visible();
    const int n = (int)v.size(), cur = indexOf(v, page);
    const int r = d.h >= 14 ? 4 : 3, step = r * 4 + 2;
    const int x0 = d.w / 2 - (n - 1) * step / 2;
    for (int i = 0; i < n; i++) d.disc(x0 + i * step, d.h / 2, i == cur ? r + 1 : r - 1, i == cur ? col::GREEN : col::LINE);
    fillCtx();
    const int nv = subViews(page, ctx);
    if (nv > 1)                                                     // vistas de la pagina: «1/3» a la izquierda
        d.text(pad, (d.h - lineH(F.lab)) / 2, std::to_string(std::min(sub + 1, nv)) + "/" + std::to_string(nv), F.lab, col::MUTED);   // la trama / el texto abierto cuenta como la ultima vista
    const int own = board::batteryPct();                            // bateria de la propia pantalla a la derecha
    if (own >= 0) {
        const int bh = d.h * 3 / 5 < 8 ? 8 : d.h * 3 / 5;
        battery(d, d.w - pad - bh * 2, (d.h - bh) / 2, bh * 2, bh, own, false, board::charging());
    }
}

static void redraw() {
    lv_obj_invalidate(area);
    lv_obj_invalidate(hdr);
    lv_obj_invalidate(dots);
    drawnRev = M->revision;
    drawnSec = nowMs() / 1000;
}

// Entera aqui y no solo anunciada: applyTheme() recorre el vector y el GCC 14.2 de la release no deja avanzar un
// iterador de un tipo incompleto ("cannot increment a pointer to incomplete type").
struct KeyObj { lv_obj_t *b, *l, *s; const uint32_t* accent; };
static lv_obj_t* bgObj = nullptr;
static void styleKey(const KeyObj& k);
static std::vector<KeyObj>& keyList();
// ------------------------------------------------------------------ tema
static int themeMode = TH_AUTO, themeNow = -1;
static int (*themeLoad)() = nullptr;
static void (*themeSave)(int) = nullptr;
static uint32_t themeCheckMs = 0;
void setThemeStore(int (*load)(), void (*save)(int)) { themeLoad = load; themeSave = save; if (load) themeMode = load(); }

// automatico: claro con el sol por encima del horizonte en la posicion del tracker; sin posicion, de 7 a 19 h locales
static int resolveTheme() {
    if (themeMode != TH_AUTO) return themeMode;
    const int64_t t = unixNow();
    double la, lo;
    if (t && ownPos(*M, la, lo)) return sun(t, la, lo).alt > -0.833 ? TH_LIGHT : TH_DARK;
    if (t) { const int h = (int)(((t + M->view.tz * 60) % 86400 + 86400) % 86400 / 3600); return h >= 7 && h < 19 ? TH_LIGHT : TH_DARK; }
    return TH_DARK;
}
static void redraw();
static void applyTheme(bool force) {
    const int t = resolveTheme();
    if (!force && t == themeNow) return;
    themeNow = t;
    setPalette(t);
    if (!scr) return;
    lv_obj_set_style_bg_color(scr, C(col::SCREEN), 0);
    if (bgObj) lv_obj_set_style_bg_color(bgObj, C(col::BG), 0);
    for (const KeyObj& k : keyList()) styleKey(k);
    redraw();
}

// ------------------------------------------------------------------ navegacion
static void setPage(int p) {
    if (p == page) return;
    page = p;
    sub = 0;
    if (menu) { lv_obj_delete(menu); menu = nullptr; }
    redraw();
}
static void step(int dir) {
    const std::vector<int> v = visible();
    if (v.empty()) return;
    int i = indexOf(v, page);
    i = i < 0 ? 0 : (i + dir + (int)v.size()) % (int)v.size();
    setPage(v[i]);
}
static void onPrev(lv_event_t*) { step(-1); }
static void onNext(lv_event_t*) { step(+1); }
static void onHome(lv_event_t*) {
    const std::vector<int> v = visible();
    setPage(M->view.ok && indexOf(v, M->view.home) >= 0 ? M->view.home : v.empty() ? P_MAIN : v[0]);
}

static void closeMenu(lv_event_t*) { if (menu) { lv_obj_delete(menu); menu = nullptr; } }
static void onAct(lv_event_t* e) {
    const char* n = (const char*)lv_event_get_user_data(e);
    if (n) trk::send(proto::cmdAct(n));
    closeMenu(nullptr);
}
static void buildMenu();
static void soundButton(lv_obj_t* p);
static void buildThemeMenu();
static void onThemePick(lv_event_t* e) {
    themeMode = (int)(intptr_t)lv_event_get_user_data(e);
    if (themeSave) themeSave(themeMode);
    closeMenu(nullptr);
    applyTheme(true);
}
static void onThemeMenu(lv_event_t*) { closeMenu(nullptr); buildThemeMenu(); }
static void onOk(lv_event_t*) {
    if (menu) { closeMenu(nullptr); return; }
    if (!M->actionsDone && nowMs() - actAskMs > 5000) { actAskMs = nowMs(); trk::send(proto::cmdSimple("actlist")); }
    buildMenu();
}
static lv_obj_t* menuButton(lv_obj_t* p, const char* text, bool ok, lv_event_cb_t cb, void* ud, uint32_t color = 0) {
    lv_obj_t* b = lv_button_create(p);
    lv_obj_set_width(b, LV_PCT(100));
    lv_obj_set_style_bg_color(b, C(col::BTN), 0);
    lv_obj_set_style_border_color(b, C(color ? color : col::BTN_LINE), 0);
    lv_obj_set_style_border_width(b, color ? 2 : 1, 0);
    lv_obj_set_style_radius(b, 8, 0);
    lv_obj_set_style_shadow_width(b, 0, 0);
    lv_obj_t* l = lv_label_create(b);
    lv_label_set_text(l, text);
    lv_obj_set_style_text_font(l, F.txt, 0);
    lv_obj_set_style_text_color(l, C(ok ? col::TEXT : col::FAINT), 0);
    if (ok && cb) lv_obj_add_event_cb(b, cb, LV_EVENT_CLICKED, ud);
    else if (!ok) lv_obj_add_state(b, LV_STATE_DISABLED);
    return b;
}
static lv_obj_t* menuPanel(const char* title) {
    menu = lv_obj_create(lv_layer_top());
    lv_obj_remove_style_all(menu);
    lv_obj_set_size(menu, board::W, board::H);
    lv_obj_set_style_bg_color(menu, lv_color_black(), 0);
    lv_obj_set_style_bg_opa(menu, LV_OPA_60, 0);
    lv_obj_set_clickable(menu, true);
    lv_obj_add_event_cb(menu, closeMenu, LV_EVENT_CLICKED, nullptr);
    lv_obj_t* p = lv_obj_create(menu);
    lv_obj_set_size(p, board::W - 2 * pad, board::H - 2 * pad);
    lv_obj_center(p);
    lv_obj_set_style_bg_color(p, C(col::CARD), 0);
    lv_obj_set_style_border_color(p, C(col::CYAN), 0);
    lv_obj_set_style_border_width(p, 2, 0);
    lv_obj_set_style_radius(p, 12, 0);
    lv_obj_set_style_pad_all(p, pad, 0);
    lv_obj_set_style_pad_row(p, pad / 2 + 2, 0);
    lv_obj_set_flex_flow(p, LV_FLEX_FLOW_COLUMN);
    lv_obj_t* t = lv_label_create(p);
    lv_label_set_text(t, title);
    lv_obj_set_style_text_font(t, F.bold, 0);
    lv_obj_set_style_text_color(t, C(col::CYAN), 0);
    return p;
}
// ---- control del rotor (pagina ROTOR): fuente, objetivo fijo, a mano (rotext cada 5 s mientras dure) y PARK
static bool manOn = false;
static float manAz = 0, manEl = 0;
static uint32_t manSentMs = 0, manStartMs = 0;
static void manSend() {
    trk::send(proto::Cmd("rotext").num("az", (double)manAz).num("el", (double)manEl).str());
    manSentMs = nowMs();
}
static void onManual(lv_event_t* e) {
    const int k = (int)(intptr_t)lv_event_get_user_data(e);         // 0 / 1 acimut -10 / +10, 2 / 3 elevacion +5 / -5
    const proto::View& v = M->view;
    if (!manOn) {
        manAz = v.raa != proto::NA ? v.raa : v.raz != proto::NA ? v.raz : 0;
        manEl = v.rae != proto::NA ? v.rae : v.rel != proto::NA && v.rel > 0 ? v.rel : 0;
        manOn = true;
        manStartMs = nowMs();
    }
    if (k == 0) manAz -= 10; else if (k == 1) manAz += 10; else if (k == 2) manEl += 5; else if (k == 3) manEl -= 5;
    manAz = std::fmod(manAz + 360.0f, 360.0f);
    manEl = manEl < 0 ? 0 : manEl > 90 ? 90 : manEl;
    manSend();
    redraw();
}
static void onAuto(lv_event_t*) { manOn = false; closeMenu(nullptr); redraw(); }       // el tracker vuelve a su fuente a los 15 s
static void onPark(lv_event_t*) { manOn = false; trk::send(proto::Cmd("rotext").flag("park", true).str()); closeMenu(nullptr); }
static void onSource(lv_event_t* e) { manOn = false; trk::send(proto::Cmd("tgt").num("src", (int)(intptr_t)lv_event_get_user_data(e)).str()); trk::send(proto::cmdView(-1)); closeMenu(nullptr); }
static void onTarget(lv_event_t* e) { trk::send(proto::Cmd("tgt").num("sel", (int)(intptr_t)lv_event_get_user_data(e)).str()); trk::send(proto::cmdView(-1)); closeMenu(nullptr); }
static lv_obj_t* rowBox(lv_obj_t* p) {
    lv_obj_t* r = lv_obj_create(p);
    lv_obj_remove_style_all(r);
    lv_obj_set_size(r, LV_PCT(100), LV_SIZE_CONTENT);
    lv_obj_set_style_pad_column(r, pad / 2 + 2, 0);
    lv_obj_set_style_pad_row(r, pad / 2 + 2, 0);
    lv_obj_set_flex_flow(r, LV_FLEX_FLOW_ROW_WRAP);
    return r;
}
static void small(lv_obj_t* b, int perRow) { lv_obj_set_width(b, (board::W - 4 * pad) / perRow - pad); }
static void sectionLabel(lv_obj_t* p, const char* t) {
    lv_obj_t* l = lv_label_create(p);
    lv_label_set_text(l, t);
    lv_obj_set_style_text_font(l, F.lab, 0);
    lv_obj_set_style_text_color(l, C(col::MUTED), 0);
}
static void buildRotorMenu() {
    trk::send(proto::cmdSimple("tgtlist"));
    lv_obj_t* p = menuPanel("ROTOR CONTROL");
    const proto::View& v = M->view;
    sectionLabel(p, manOn ? "MANUAL (on)" : "MANUAL");
    lv_obj_t* m = rowBox(p);
    small(menuButton(m, LV_SYMBOL_LEFT " 10", true, onManual, (void*)0, col::CYAN), 4);
    small(menuButton(m, "10 " LV_SYMBOL_RIGHT, true, onManual, (void*)1, col::CYAN), 4);
    small(menuButton(m, LV_SYMBOL_UP " 5", true, onManual, (void*)2, col::CYAN), 4);
    small(menuButton(m, LV_SYMBOL_DOWN " 5", true, onManual, (void*)3, col::CYAN), 4);
    lv_obj_t* k = rowBox(p);
    small(menuButton(k, "PARK", true, onPark, nullptr, col::AMBER), 2);
    small(menuButton(k, "AUTO", true, onAuto, nullptr, col::GREEN), 2);
    sectionLabel(p, "SOURCE");
    lv_obj_t* r = rowBox(p);
    static const struct { int s; const char* n; } SRC[] = {{1, "APRS"}, {2, "FIXED"}, {4, "HEARD"}, {5, "CW"}, {6, "SUN"}, {7, "MOON"}};
    for (const auto& x : SRC) small(menuButton(r, x.n, true, onSource, (void*)(intptr_t)x.s, v.rsrc == x.s ? col::AMBER : 0), 3);
    if (v.rsrc == 2 && M->targets.ok && !M->targets.items.empty()) {
        sectionLabel(p, "FIXED TARGET");
        lv_obj_t* t = rowBox(p);
        for (const proto::Target& g : M->targets.items) small(menuButton(t, g.n.empty() ? "-" : g.n.c_str(), !g.n.empty(), onTarget, (void*)(intptr_t)g.i, g.i == v.rti ? col::AMBER : 0), 2);
    }
}

// ---- GM (grupo): acciones con los miembros de la vigilancia de grupo del tracker (mensajes con 'msg', GO TO con 'goto')
static const char* const GM_QUICK[] = {"QSL", "73", "TNX", "WAIT", "CALL ME", "QSY CQ VHF", "QSY CQ UHF", "QSY RPT LOCAL"};   // los del tracker
static int gmSel = -1;                                              // miembro elegido; -1 = todos los que estan en alcance
static void gmSend(const std::string& to, const char* text, bool ack) { trk::send(proto::Cmd("msg").text("to", to).text("t", text).flag("ack", ack).str()); }
static void onGmQuick(lv_event_t* e) {
    const char* t = GM_QUICK[(int)(intptr_t)lv_event_get_user_data(e)];
    const std::vector<proto::GroupMember>& gm = M->view.gm;
    if (gmSel >= 0 && gmSel < (int)gm.size()) gmSend(gm[gmSel].addr(), t, true);
    else for (const proto::GroupMember& g : gm) if (g.state == 1) gmSend(g.addr(), t, true);     // a todos: solo los que estan en alcance
    closeMenu(nullptr);
}
static void onGmPing(lv_event_t*) {
    const std::vector<proto::GroupMember>& gm = M->view.gm;
    if (gmSel >= 0 && gmSel < (int)gm.size()) gmSend(gm[gmSel].addr(), "ping", false);
    else for (const proto::GroupMember& g : gm) gmSend(g.addr(), "ping", false);
    closeMenu(nullptr);
}
static void onGmGoto(lv_event_t*) {
    const std::vector<proto::GroupMember>& gm = M->view.gm;
    if (gmSel >= 0 && gmSel < (int)gm.size()) { trk::send(proto::Cmd("goto").text("c", gm[gmSel].addr()).str()); closeMenu(nullptr); setPage(P_COMPASS); return; }
    closeMenu(nullptr);
}
static void buildGmMember(int i);
static void onGmMember(lv_event_t* e) { const int i = (int)(intptr_t)lv_event_get_user_data(e); closeMenu(nullptr); buildGmMember(i); }
static void gmQuickButtons(lv_obj_t* p) {
    lv_obj_t* r = rowBox(p);
    for (int q = 0; q < (int)(sizeof GM_QUICK / sizeof GM_QUICK[0]); q++) small(menuButton(r, GM_QUICK[q], true, onGmQuick, (void*)(intptr_t)q), 2);
}
static void buildGmMember(int i) {
    const std::vector<proto::GroupMember>& gm = M->view.gm;
    if (i < 0 || i >= (int)gm.size()) return;
    gmSel = i;
    static char t[40];
    snprintf(t, sizeof t, "GM %d \xC2\xB7 %s", i + 1, gm[i].addr().c_str());
    lv_obj_t* p = menuPanel(t);
    lv_obj_t* k = rowBox(p);
    small(menuButton(k, "GO TO", gm[i].hasPos, onGmGoto, nullptr, col::GREEN), 2);
    small(menuButton(k, "PING", true, onGmPing, nullptr, col::CYAN), 2);
    sectionLabel(p, "QUICK MESSAGE");
    gmQuickButtons(p);
}
static void buildGmMenu() {
    gmSel = -1;
    lv_obj_t* p = menuPanel("GM \xC2\xB7 GROUP MONITOR");
    const std::vector<proto::GroupMember>& gm = M->view.gm;
    if (!gm.empty()) {
        sectionLabel(p, "MEMBER");
        lv_obj_t* r = rowBox(p);
        static char names[5][16];
        for (int i = 0; i < (int)gm.size() && i < 5; i++) {
            snprintf(names[i], sizeof names[i], "%d %s", i + 1, gm[i].addr().c_str());
            small(menuButton(r, names[i], true, onGmMember, (void*)(intptr_t)i, gm[i].state == 1 ? col::GREEN : gm[i].state == 2 ? col::RED : 0), 2);
        }
        sectionLabel(p, "ALL IN RANGE");
        lv_obj_t* k = rowBox(p);
        small(menuButton(k, "PING ALL", true, onGmPing, nullptr, col::CYAN), 2);
        gmQuickButtons(p);
    }
    static char th[40];
    snprintf(th, sizeof th, "Display theme: %s", themeName(themeMode));
    menuButton(p, th, true, onThemeMenu, nullptr, col::CYAN);
    soundButton(p);
}

// ---- sonido de la pantalla (placas con altavoz): tonos del tracker, campanas APRS o apagado, y volumen
static const char* soundName(int m) { return m == 0 ? "Off" : m == 2 ? "APRS bells" : "Tracker tones"; }
static void buildSoundMenu();
static void onSoundMode(lv_event_t* e) { snd::setMode((int)(intptr_t)lv_event_get_user_data(e)); snd::play(tones::MESSAGE); closeMenu(nullptr); buildSoundMenu(); }
static void onSoundVol(lv_event_t* e) { snd::setVolume((int)(intptr_t)lv_event_get_user_data(e)); snd::play(tones::MESSAGE); closeMenu(nullptr); buildSoundMenu(); }
static void onSoundTest(lv_event_t* e) { snd::play((tones::Id)(int)(intptr_t)lv_event_get_user_data(e)); }
static void onSoundMenu(lv_event_t*) { closeMenu(nullptr); buildSoundMenu(); }
static void buildSoundMenu() {
    lv_obj_t* p = menuPanel("DISPLAY SOUND");
    lv_obj_t* r = rowBox(p);
    for (int m = 0; m < 3; m++) small(menuButton(r, soundName(m), true, onSoundMode, (void*)(intptr_t)m, snd::mode() == m ? col::AMBER : 0), 3);
    sectionLabel(p, "VOLUME");
    lv_obj_t* v = rowBox(p);
    static const int VOL[] = {25, 50, 75, 100};
    static const char* const VOLN[] = {"25 %", "50 %", "75 %", "100 %"};
    for (int i = 0; i < 4; i++) small(menuButton(v, VOLN[i], true, onSoundVol, (void*)(intptr_t)VOL[i], snd::volume() == VOL[i] ? col::AMBER : 0), 4);
    sectionLabel(p, "TEST");
    lv_obj_t* t = rowBox(p);
    static const struct { tones::Id id; const char* n; } T[] = {{tones::MESSAGE, "MESSAGE"}, {tones::HEARD, "HEARD"}, {tones::TX, "TX"},
                                                                 {tones::COUNTDOWN, "COUNTDOWN"}, {tones::ALARM, "ALARM"}, {tones::LOW_BATTERY, "LOW BATT"}};
    for (const auto& x : T) small(menuButton(t, x.n, snd::mode() != 0, onSoundTest, (void*)(intptr_t)x.id), 3);
}
static void soundButton(lv_obj_t* p) {
    if (!snd::available()) return;
    static char b[40];
    snprintf(b, sizeof b, "Display sound: %s", soundName(snd::mode()));
    menuButton(p, b, true, onSoundMenu, nullptr, col::CYAN);
}

static void buildThemeMenu() {
    lv_obj_t* p = menuPanel("DISPLAY THEME");
    for (int t = 0; t < TH_COUNT; t++) menuButton(p, themeName(t), true, onThemePick, (void*)(intptr_t)t, t == themeMode ? col::AMBER : 0);
}
static void onSarAck(lv_event_t*) { if (nvAckFn) nvAckFn(); closeMenu(nullptr); redraw(); }
static void onCwListen(lv_event_t*) {
    trk::send(proto::Cmd("cwrx").text("s", M->cwrx.on ? "stop" : "start").str());
    closeMenu(nullptr);
}

// ---- camara de la 3.5B-C (src/camera.*): foto, subida al tracker y emision SSDV
static void onCamShot(lv_event_t*) { closeMenu(nullptr); cam::capture(); sub = 2; redraw(); }   // la vista de la camara: la foto o el motivo
static void onCamSend(lv_event_t*) { cam::upload(); closeMenu(nullptr); sub = 2; redraw(); }
static void onCamTx(lv_event_t*) { trk::send(proto::Cmd("ssdvtx").text("s", "start").str()); closeMenu(nullptr); sub = 1; redraw(); }

// ---- opciones de la propia pantalla: IMU (levantar para encender, inclinacion al tracker) y microSD
static void buildOptionsMenu();
static void optionsAgain() { closeMenu(nullptr); buildOptionsMenu(); }
static void onOptions(lv_event_t*) { optionsAgain(); }
static void onImuWake(lv_event_t*) { imu::setWake(!imu::wakeOn()); optionsAgain(); }
static void onImuAtt(lv_event_t*) { imu::setAtt(!imu::attOn()); optionsAgain(); }
static void onImuZero(lv_event_t*) { imu::zero(); optionsAgain(); }
static void onSdLog(lv_event_t*) { sdlog::setOn(!sdlog::status().on); optionsAgain(); }
static void infoLine(lv_obj_t* p, const char* t, uint32_t color) {
    lv_obj_t* l = lv_label_create(p);
    lv_label_set_text(l, t);
    lv_label_set_long_mode(l, LV_LABEL_LONG_WRAP);
    lv_obj_set_width(l, LV_PCT(100));
    lv_obj_set_style_text_font(l, F.txt, 0);
    lv_obj_set_style_text_color(l, C(color), 0);
}
static void buildOptionsMenu() {
    lv_obj_t* p = menuPanel("DISPLAY OPTIONS");
    static char b[96];
    if (imu::present()) {
        sectionLabel(p, "MOTION SENSOR");
        float pi = 0, ro = 0;
        if (imu::tilt(pi, ro)) snprintf(b, sizeof b, "Pitch %+.1f\xC2\xB0  Roll %+.1f\xC2\xB0  %.0f \xC2\xB0" "C", pi, ro, imu::temperature());
        else snprintf(b, sizeof b, "No data yet");
        infoLine(p, b, col::MUTED);
        if (imu::watchBoard()) menuButton(p, imu::wakeOn() ? "Raise to wake: on" : "Raise to wake: off", true, onImuWake, nullptr, imu::wakeOn() ? col::GREEN : 0);
        menuButton(p, imu::attOn() ? "Tilt to rotor: on" : "Tilt to rotor: off", true, onImuAtt, nullptr, imu::attOn() ? col::GREEN : 0);
        menuButton(p, "Set level here (zero)", true, onImuZero, nullptr);
    }
    if (sdlog::available()) {
        const sdlog::Status st = sdlog::status();
        sectionLabel(p, "MICROSD");
        if (!st.card) snprintf(b, sizeof b, "No card (FAT32, inserted before switching on)");
        else snprintf(b, sizeof b, "%u lines in %s, %u MB free%s%s", (unsigned)st.lines, st.file.empty() ? "/aprslora" : st.file.c_str(), (unsigned)st.freeMb,
                      st.error.empty() ? "" : "  ", st.error.c_str());
        infoLine(p, b, st.card ? col::MUTED : col::AMBER);
        if (st.card) menuButton(p, st.on ? "Log to the card: on" : "Log to the card: off", true, onSdLog, nullptr, st.on ? col::GREEN : 0);
    }
    if (!imu::present() && !sdlog::available()) infoLine(p, "Nothing to set on this board", col::MUTED);
}

// ---- satelites del tracker al dia por la WiFi de la pantalla (src/satupd.*)
static void buildSatDataMenu();
static void satDataAgain() { closeMenu(nullptr); buildSatDataMenu(); }
static void onSatDataMenu(lv_event_t*) { satDataAgain(); }
static void onSatDataNow(lv_event_t*) { satupd::request(); satDataAgain(); }
static void onSatGroup(lv_event_t* e) {
    const char c = (char)(intptr_t)lv_event_get_user_data(e);
    std::string g = satupd::groups();
    const size_t at = g.find(c);
    if (at == std::string::npos) g += c; else g.erase(at, 1);
    satupd::setGroups(g);
    satDataAgain();
}
static void onSatAuto(lv_event_t* e) { satupd::setAutoDays((int)(intptr_t)lv_event_get_user_data(e)); satDataAgain(); }
static void buildSatDataMenu() {
    lv_obj_t* p = menuPanel("SATELLITE DATA");
    const satupd::Status st = satupd::status();
    static char line[160];
    if (st.phase == satupd::SEND) snprintf(line, sizeof line, "Sending %u / %u  -  %s", (unsigned)st.done, (unsigned)st.total, st.text.c_str());
    else snprintf(line, sizeof line, "%s", st.text.empty() ? "Downloads the list with this display's WiFi and sends it to the tracker" : st.text.c_str());
    lv_obj_t* l = lv_label_create(p);
    lv_label_set_text(l, line);
    lv_label_set_long_mode(l, LV_LABEL_LONG_WRAP);
    lv_obj_set_width(l, LV_PCT(100));
    lv_obj_set_style_text_font(l, F.txt, 0);
    lv_obj_set_style_text_color(l, C(st.phase == satupd::FAILED ? col::AMBER : st.phase == satupd::DONE ? col::GREEN : col::MUTED), 0);
    menuButton(p, satupd::busy() ? "Updating..." : "Update now (WiFi)", !satupd::busy(), onSatDataNow, nullptr, col::GREEN);
    static char tle[48];
    if (M->sat.ok && M->sat.tle >= 0) { snprintf(tle, sizeof tle, "TLE of the tracker: %.1f days old", M->sat.tle); sectionLabel(p, tle); }
    sectionLabel(p, "GROUPS");
    lv_obj_t* r = rowBox(p);
    const std::string g = satupd::groups();
    const int per = SZ == Size::S ? 2 : 3;
    for (const satfile::Group& x : satfile::GROUPS)
        small(menuButton(r, x.name, true, onSatGroup, (void*)(intptr_t)x.c, g.find(x.c) != std::string::npos ? col::AMBER : 0), per);
    sectionLabel(p, "AUTOMATIC (TLE OLDER THAN)");
    lv_obj_t* a = rowBox(p);
    static const int D[] = {0, 2, 3, 7};
    static const char* const DN[] = {"Off", "2 days", "3 days", "7 days"};
    for (int i = 0; i < 4; i++) small(menuButton(a, DN[i], true, onSatAuto, (void*)(intptr_t)D[i], satupd::autoDays() == D[i] ? col::AMBER : 0), 4);
}

// ---- manipulador de la pantalla (palas o vertical en sus patillas libres)
static void buildKeyMenu();
static void keyMenuAgain() { closeMenu(nullptr); buildKeyMenu(); redraw(); }
static void onKeyMenu(lv_event_t*) { keyMenuAgain(); }
static void onKeyOn(lv_event_t*) { cwkey::setOn(!cwkey::status().on); keyMenuAgain(); }
static void onKeyMode(lv_event_t* e) { cwkey::setMode((int)(intptr_t)lv_event_get_user_data(e)); keyMenuAgain(); }
static void onKeyWpm(lv_event_t* e) { cwkey::setWpm(cwkey::status().wpm + (int)(intptr_t)lv_event_get_user_data(e)); keyMenuAgain(); }
static void onKeySwap(lv_event_t*) { cwkey::setSwap(!cwkey::status().swap); keyMenuAgain(); }
static void onKeyHz(lv_event_t* e) { cwkey::setHz((int)(intptr_t)lv_event_get_user_data(e)); keyMenuAgain(); }
static void onKeyClear(lv_event_t*) { cwkey::clearText(); closeMenu(nullptr); redraw(); }
static void buildKeyMenu() {
    const cwkey::Status k = cwkey::status();
    lv_obj_t* p = menuPanel("MORSE KEY");
    menuButton(p, k.on ? "Key: on" : "Key: off", true, onKeyOn, nullptr, k.on ? col::GREEN : 0);
    sectionLabel(p, "MODE");
    lv_obj_t* r = rowBox(p);
    static const char* const MS[] = {"Strt", "Iamb A", "Iamb B"};  // la 1.69 no tiene sitio para el nombre entero
    for (int m = 0; m < 3; m++) small(menuButton(r, SZ == Size::S ? MS[m] : cwk::modeName(m), k.on, onKeyMode, (void*)(intptr_t)m, k.mode == m ? col::AMBER : 0), 3);
    static char wl[24];
    snprintf(wl, sizeof wl, "SPEED %d WPM", k.wpm);
    sectionLabel(p, wl);
    lv_obj_t* w = rowBox(p);
    static const int STEP[] = {-5, -1, 1, 5};
    static const char* const STEPN[] = {"-5", "-1", "+1", "+5"};
    for (int i = 0; i < 4; i++) small(menuButton(w, STEPN[i], k.on && k.mode != 0, onKeyWpm, (void*)(intptr_t)STEP[i]), 4);
    sectionLabel(p, "SIDETONE");
    lv_obj_t* t = rowBox(p);
    static const int HZ[] = {0, 600, 700, 800};
    static const char* const HZN[] = {"Off", "600 Hz", "700 Hz", "800 Hz"}, * const HZS[] = {"Off", "600", "700", "800"};
    for (int i = 0; i < 4; i++) small(menuButton(t, SZ == Size::S ? HZS[i] : HZN[i], k.on && snd::available(), onKeyHz, (void*)(intptr_t)HZ[i], k.hz == HZ[i] ? col::AMBER : 0), 4);
    menuButton(p, k.swap ? "Swap paddles: on" : "Swap paddles: off", k.on && k.mode != 0, onKeySwap, nullptr, k.swap ? col::AMBER : 0);
    menuButton(p, "Clear the text", !k.sent.empty(), onKeyClear, nullptr);
    static char pins[64];
    if (k.pinDah >= 0) snprintf(pins, sizeof pins, "Dot GPIO%d, dash GPIO%d, to GND", k.pinDit, k.pinDah);
    else snprintf(pins, sizeof pins, "Key or dot GPIO%d to GND (KEY PINS for a dash)", k.pinDit);
    sectionLabel(p, pins);
}
// ---- emisora por CAT (src/radiocat.*): sintonia, banda, modo y enlace
static void buildCatMenu();
static void catMenuAgain() { closeMenu(nullptr); buildCatMenu(); redraw(); }
static uint64_t bandMem[16];                                    // ultima frecuencia de cada banda (en esta sesion)
static void onCatStep(lv_event_t* e) { rcat::step((int64_t)(intptr_t)lv_event_get_user_data(e)); redraw(); }
static void onCatBand(lv_event_t* e) {
    const int i = (int)(intptr_t)lv_event_get_user_data(e);
    const rcat::State r = rcat::state();
    const int cur = hamBandOf(r.freq);
    if (cur >= 0 && cur < 16) bandMem[cur] = r.freq;
    rcat::setFreq(i < 16 && bandMem[i] ? bandMem[i] : hamBand(i).dial);
    catMenuAgain();
}
static void onCatMode(lv_event_t* e) { rcat::setMode((const char*)lv_event_get_user_data(e)); catMenuAgain(); }
static void onCatVfo(lv_event_t*) { rcat::toggleVfo(); catMenuAgain(); }
static void onCatLink(lv_event_t*) {                            // apagado > pads del UART0 (si la placa los tiene) > rigctld
    rcat::Config c = rcat::config();
    c.link = c.link == rcat::OFF ? (rcat::uartAvailable() ? rcat::UART : rcat::NET) : c.link == rcat::UART ? rcat::NET : rcat::OFF;
    rcat::setConfig(c);
    catMenuAgain();
}
static void onCatProto(lv_event_t*) {                           // Yaesu > Yaesu 5 bytes > CI-V > Kenwood
    static const int P[] = {2, 3, 1, 4};
    rcat::Config c = rcat::config();
    int i = 0;
    while (i < 4 && P[i] != c.proto) i++;
    c.proto = P[(i + 1) % 4];
    if (c.proto == 2 || c.proto == 3) { c.baud = 4800; c.stop2 = true; } else { c.baud = c.proto == 1 ? 19200 : 9600; c.stop2 = false; }
    rcat::setConfig(c);
    catMenuAgain();
}
static void onCatBaud(lv_event_t*) {
    static const int B[] = {4800, 9600, 19200, 38400};
    rcat::Config c = rcat::config();
    int i = 0;
    while (i < 4 && B[i] != c.baud) i++;
    c.baud = B[(i + 1) % 4];
    rcat::setConfig(c);
    catMenuAgain();
}
static void onCatStop(lv_event_t*) { rcat::Config c = rcat::config(); c.stop2 = !c.stop2; rcat::setConfig(c); catMenuAgain(); }
static void onRestart(lv_event_t*) { ESP.restart(); }
static void buildCatMenu() {
    const rcat::Config& c = rcat::config();
    const rcat::State r = rcat::state();
    const bool ok = rcat::active() && r.link;
    lv_obj_t* p = menuPanel("RADIO");
    if (rcat::active()) {
        sectionLabel(p, "TUNE");
        static const int ST[] = {-10000, -1000, 1000, 10000, -100, -10, 10, 100};
        static const char* const STN[] = {"-10k", "-1k", "+1k", "+10k", "-100", "-10", "+10", "+100"};
        for (int k = 0; k < 2; k++) {
            lv_obj_t* row = rowBox(p);
            for (int i = 0; i < 4; i++) small(menuButton(row, STN[k * 4 + i], ok && r.freq, onCatStep, (void*)(intptr_t)ST[k * 4 + i]), 4);
        }
        sectionLabel(p, "BAND");
        const int cur = hamBandOf(r.freq);
        const int per = SZ == Size::S ? 3 : 4;                      // la 1.69 no tiene sitio para "160m" en cuatro columnas
        for (int i = 0; i < hamBandCount(); i += per) {
            lv_obj_t* row = rowBox(p);
            for (int j = i; j < i + per && j < hamBandCount(); j++)
                small(menuButton(row, hamBand(j).name, ok, onCatBand, (void*)(intptr_t)j, j == cur ? col::AMBER : 0), per);
        }
        sectionLabel(p, "MODE");
        static const char* const MD[] = {"LSB", "USB", "CW", "AM", "FM", "PKTUSB"};
        static const char* const MDN[] = {"LSB", "USB", "CW", "AM", "FM", "DATA"};
        for (int k = 0; k < 2; k++) {
            lv_obj_t* row = rowBox(p);
            for (int i = 0; i < 3; i++)
                small(menuButton(row, MDN[k * 3 + i], ok, onCatMode, (void*)MD[k * 3 + i], r.mode == MD[k * 3 + i] ? col::AMBER : 0), 3);
        }
        menuButton(p, r.vfo == 'B' ? "VFO: B" : "VFO: A", ok, onCatVfo, nullptr);
    }
    sectionLabel(p, "LINK");
    static const char* const LN[] = {"Link: off", "Link: UART pads", "Link: rigctld (Wi-Fi)"};
    menuButton(p, LN[c.link < 0 || c.link > 2 ? 0 : c.link], true, onCatLink, nullptr, c.link ? col::GREEN : 0);
    if (c.link == rcat::UART) {
        static char pb[40], bb[24], sb[24];
        snprintf(pb, sizeof pb, "Protocol: %s", rcat::protoName(c.proto));
        snprintf(bb, sizeof bb, "Speed: %d", c.baud);
        snprintf(sb, sizeof sb, "Stop bits: %d", c.stop2 ? 2 : 1);
        menuButton(p, pb, true, onCatProto, nullptr);
        lv_obj_t* row = rowBox(p);
        small(menuButton(row, bb, true, onCatBaud, nullptr), 2);
        small(menuButton(row, sb, true, onCatStop, nullptr), 2);
        sectionLabel(p, "TX GPIO43 to the radio's serial input, RX GPIO44, GND. 3.3 V: level converter for RS-232 or 5 V TTL");
    } else if (c.link == rcat::NET) {
        sectionLabel(p, "rigctld address and port: tabs > Network > Radio CAT (Hamlib rigctld, port 4532)");
    }
    static char st[112];
    snprintf(st, sizeof st, "%s", rcat::status().c_str());
    sectionLabel(p, st);
    if (rcat::status().rfind("Restart", 0) == 0) menuButton(p, "Restart now", true, onRestart, nullptr, col::AMBER);
}
static void buildMenu() {
    if (page == P_TEAM && M->view.group) { buildGmMenu(); return; }    // GM: las acciones del grupo, hechas aqui
    if (page == P_RADIO) { buildCatMenu(); return; }                   // la emisora: sintonia, banda, modo y enlace
    lv_obj_t* p = menuPanel(pageTitle(page));
    const proto::ActionPage* ap = nullptr;
    for (const proto::ActionPage& a : M->actions) if (a.p == page) ap = &a;
    if (!ap && page >= 30) {}                                       // paginas propias de la pantalla: sin opciones del tracker
    else if (!ap) {
        lv_obj_t* l = lv_label_create(p);
        lv_label_set_text(l, M->actionsDone ? "No options on this page" : "Loading the options...");
        lv_obj_set_style_text_font(l, F.txt, 0);
        lv_obj_set_style_text_color(l, C(col::MUTED), 0);
    } else
        for (const proto::Action& a : ap->items) menuButton(p, a.l.c_str(), a.ok, onAct, (void*)a.n.c_str());
    if (page == P_NAVTEX && nvAlarmFn && nvAlarmFn() && nvAckFn)   // NAVTEX: reconocer la alarma de busqueda y salvamento
        menuButton(p, "Acknowledge SAR alarm", true, onSarAck, nullptr, col::RED);
    if (page == P_SAT && M->info.capSatFav) {                       // archivo de satelites del tracker por la WiFi de la pantalla
        static char sb[48];
        const satupd::Status st = satupd::status();
        snprintf(sb, sizeof sb, "Satellite data (WiFi)%s", st.phase == satupd::SEND ? ": sending" : satupd::busy() ? ": working" : "");
        menuButton(p, sb, true, onSatDataMenu, nullptr, col::CYAN);
    }
    if (page == P_SSDV && cam::available()) {                       // camara de la 3.5B-C
        const cam::Status cs = cam::status();
        menuButton(p, "Camera: take a photo", cs.phase != cam::SENDING, onCamShot, nullptr, col::CYAN);
        menuButton(p, "Send photo to tracker", !cam::jpeg().empty() && cs.phase != cam::SENDING, onCamSend, nullptr, col::GREEN);
        menuButton(p, "Transmit it (SSDV)", cs.phase == cam::SENT && M->ssdv.on, onCamTx, nullptr, col::RED);
    }
    if (page == P_CW) {                                             // escucha CW del tracker (orden cwrx) y manipulador propio
        menuButton(p, M->cwrx.on ? "Listen CW: stop" : "Listen CW: start", true, onCwListen, nullptr, col::GREEN);
        if (cwkey::status().supported) {
            static char kb[48];
            const cwkey::Status k = cwkey::status();
            snprintf(kb, sizeof kb, "Key: %s", k.on ? (std::string(cwk::modeName(k.mode)) + ", " + std::to_string(k.wpm) + " WPM").c_str() : "off");
            menuButton(p, kb, true, onKeyMenu, nullptr, col::CYAN);
        }
    }
    // de la propia pantalla (no del tracker): el tema, el sonido y las opciones
    static char th[40];
    snprintf(th, sizeof th, "Display theme: %s", themeName(themeMode));
    menuButton(p, th, true, onThemeMenu, nullptr, col::CYAN);
    soundButton(p);
    if (imu::present() || sdlog::available()) menuButton(p, "Display options", true, onOptions, nullptr, col::CYAN);
}
static void rebuildMenuIfLoaded() {
    static bool had = false;
    bool has = false;
    for (const proto::ActionPage& a : M->actions) if (a.p == page) has = true;
    if (menu && has && !had) { lv_obj_delete(menu); menu = nullptr; buildMenu(); }
    had = has;
}

// tocar la pagina: otra vista; en STATIONS abre la estacion; deslizar = pagina anterior / siguiente
static void onAreaClick(lv_event_t* e) {
    lv_indev_t* in = lv_indev_active();
    if (in && lv_indev_get_gesture_dir(in) != LV_DIR_NONE) return;
    if (page == P_LIST && !M->heard.empty()) {
        lv_point_t pt;
        lv_indev_get_point(in, &pt);
        lv_area_t a;
        lv_obj_get_coords(area, &a);
        const int row = listRowAt(pt.y - a.y1);
        if (row >= 0 && row < (int)M->heard.size()) { setLastIndex(row); setPage(P_LAST); return; }
    }
    if (page == P_ROT && M->view.rsrc >= 0) { if (!menu) buildRotorMenu(); return; }
    if (page == P_RADIO) {                                          // teclas de la pagina, como la pantalla CAT del rotor
        lv_point_t pt;
        lv_indev_get_point(in, &pt);
        lv_area_t a;
        lv_obj_get_coords(area, &a);
        const int id = radioHitAt(pt.x - a.x1, pt.y - a.y1);
        if (id == 0) rcat::step(-radioStepHz);
        else if (id == 2) rcat::step(radioStepHz);
        else if (id == 1) radioStepHz = radioStepHz >= 10000 ? 10 : radioStepHz * 10;
        else if (id == 3) rcat::toggleVfo();
        else if (id >= 10 && id < 16) rcat::setMode(RADIO_MODES[id - 10]);
        if (id >= 0) redraw();
        return;
    }
    fillCtx();
    if (page == P_SAT && sub >= 2) {                                // tramas: abre una; trama: sigue y al final vuelve a la lista
        if (sub == 2) {
            lv_point_t pt;
            lv_indev_get_point(in, &pt);
            lv_area_t a;
            lv_obj_get_coords(area, &a);
            const int row = satFrameRowAt(ctx, pt.y - a.y1);
            if (row >= 0) { satFrameOpen(row); sub = 3; }
            else sub = 0;
        } else if (satFrameScroll() < 0) sub = 2;
        redraw();
        return;
    }
    if (page == P_NAVTEX) {                                         // lista: abre el mensaje; texto: sigue y al final vuelve
        if (sub == 0) {
            lv_point_t pt;
            lv_indev_get_point(in, &pt);
            lv_area_t a;
            lv_obj_get_coords(area, &a);
            const int row = navtexRowAt(ctx, pt.y - a.y1);
            if (row >= 0) { navtexOpen(row); sub = 1; redraw(); }
        } else if (navtexScroll(ctx, 1) < 0) sub = 0;
        redraw();
        return;
    }
    const int n = subViews(page, ctx);
    if (n > 1) { sub = (sub + 1) % n; redraw(); }
    (void)e;
}
static void onGesture(lv_event_t*) {
    lv_indev_t* in = lv_indev_active();
    if (!in) return;
    const lv_dir_t d = lv_indev_get_gesture_dir(in);
    if (d == LV_DIR_LEFT) step(+1);
    else if (d == LV_DIR_RIGHT) step(-1);
}
static void onHeader(lv_event_t*) { hide(); }

static std::vector<KeyObj> keys;
static std::vector<KeyObj>& keyList() { return keys; }
static void styleKey(const KeyObj& k) {
    lv_obj_set_style_bg_color(k.b, C(col::BTN), 0);
    lv_obj_set_style_bg_color(k.b, C(col::BTN_LINE), LV_STATE_PRESSED);
    lv_obj_set_style_border_color(k.b, C(*k.accent), 0);
    lv_obj_set_style_text_color(k.l, C(col::TEXT), 0);
    if (k.s) lv_obj_set_style_text_color(k.s, C(col::MUTED), 0);
}
static lv_obj_t* key(lv_obj_t* parent, int x, int y, int w, int h, const char* sym, const char* sub, const uint32_t& accent, lv_event_cb_t cb, lv_event_code_t code = LV_EVENT_CLICKED) {
    lv_obj_t* b = lv_button_create(parent);
    lv_obj_set_pos(b, x, y);
    lv_obj_set_size(b, w, h);
    lv_obj_set_style_border_width(b, 2, 0);
    lv_obj_set_style_radius(b, h / 5 > 14 ? 14 : h / 5, 0);
    lv_obj_set_style_shadow_width(b, 0, 0);
    lv_obj_set_style_pad_all(b, 2, 0);
    lv_obj_add_event_cb(b, cb, code, nullptr);
    lv_obj_t* l = lv_label_create(b);
    lv_label_set_text(l, sym);
    lv_obj_set_style_text_font(l, SZ == Size::P ? F.boldL : F.bold, 0);
    lv_obj_t* s = nullptr;
    if (sub && h >= 44) {
        lv_obj_align(l, LV_ALIGN_CENTER, 0, -lineH(F.lab) / 2);
        s = lv_label_create(b);
        lv_label_set_text(s, sub);
        lv_obj_set_style_text_font(s, F.lab, 0);
        lv_obj_align(s, LV_ALIGN_BOTTOM_MID, 0, -2);
    } else lv_obj_center(l);
    keys.push_back({b, l, s, &accent});
    styleKey(keys.back());
    return b;
}

static lv_obj_t* plain(lv_obj_t* p, int x, int y, int w, int h) {
    lv_obj_t* o = lv_obj_create(p);
    lv_obj_remove_style_all(o);
    lv_obj_set_pos(o, x, y);
    lv_obj_set_size(o, w, h);
    lv_obj_set_scrollable(o, false);
    return o;
}

void begin(proto::Model* model, bool startOn, void (*save)(bool)) {
#ifdef TSCR_ENABLED
    M = model;
    saveCb = save;
    pending = startOn;
    const int W = board::W, H = board::H;
    SZ = W < 400 ? Size::S : H > W && H >= 600 ? Size::P : Size::M;   // AMOLED 2.06 (410x502): la media, con una fila de teclas
    if (SZ == Size::S) F = {&app_cond_14, &app_text_16, &app_mono_16, &app_mono_22, &app_bold_18, &app_bold_22, &app_mono_31, &app_mono_40};
    else if (SZ == Size::M) F = {&app_cond_16, &app_text_18, &app_mono_20, &app_mono_28, &app_bold_20, &app_bold_27, &app_mono_40, &app_mono_50};
    else F = {&app_cond_18, &app_text_24, &app_mono_28, &app_mono_40, &app_bold_26, &app_bold_34, &app_mono_50, &app_mono_64};
    hdrH = SZ == Size::S ? 30 : SZ == Size::M ? 34 : 46;
    dotsH = SZ == Size::P ? 18 : 12;
    pad = SZ == Size::S ? 6 : SZ == Size::M ? 10 : 12;
    const int keyH = SZ == Size::S ? 48 : SZ == Size::M ? 52 : 76;
    const int keysH = SZ == Size::P ? 2 * keyH + pad : keyH;

    scr = lv_obj_create(nullptr);
    lv_obj_set_style_bg_color(scr, C(col::SCREEN), 0);
    lv_obj_set_scrollable(scr, false);
    hdr = plain(scr, 0, 0, W, hdrH);
    lv_obj_set_clickable(hdr, true);
    lv_obj_add_event_cb(hdr, hdrDraw, LV_EVENT_DRAW_MAIN, nullptr);
    lv_obj_add_event_cb(hdr, onHeader, LV_EVENT_CLICKED, nullptr);
    const int ay = hdrH + pad / 2, ah = H - ay - dotsH - keysH - pad;
    lv_obj_t* bg = plain(scr, 0, ay - pad / 2 + 2, W, ah + pad);
    bgObj = bg;
    lv_obj_set_style_bg_color(bg, C(col::BG), 0);
    lv_obj_set_style_bg_opa(bg, LV_OPA_COVER, 0);
    area = plain(scr, pad, ay, W - 2 * pad, ah);
    lv_obj_set_clickable(area, true);
    lv_obj_add_event_cb(area, areaDraw, LV_EVENT_DRAW_MAIN, nullptr);
    lv_obj_add_event_cb(area, onAreaClick, LV_EVENT_CLICKED, nullptr);
    lv_obj_add_event_cb(area, onGesture, LV_EVENT_GESTURE, nullptr);
    lv_obj_set_gesture_bubble(area, false);
    dots = plain(scr, 0, ay + ah + pad / 2, W, dotsH);
    lv_obj_add_event_cb(dots, dotsDraw, LV_EVENT_DRAW_MAIN, nullptr);
    const int ky = H - keysH - pad / 2;
    if (SZ == Size::P) {                                            // vertical: dos teclas grandes y OK debajo, a lo ancho
        const int kw = (W - 3 * pad) / 2;
        key(scr, pad, ky, kw, keyH, LV_SYMBOL_LEFT, "previous page", col::CYAN, onPrev);
        key(scr, 2 * pad + kw, ky, kw, keyH, LV_SYMBOL_RIGHT, "next page", col::CYAN, onNext);
        lv_obj_t* ok = key(scr, pad, ky + keyH + pad, W - 2 * pad, keyH, "OK", "menu  \xC2\xB7  hold: home", col::AMBER, onOk, LV_EVENT_SHORT_CLICKED);
        lv_obj_add_event_cb(ok, onHome, LV_EVENT_LONG_PRESSED, nullptr);
    } else {
        const int kw = (W - 4 * pad) / 3;
        key(scr, pad, ky, kw, keyH, LV_SYMBOL_LEFT, SZ == Size::M ? "previous" : nullptr, col::CYAN, onPrev);
        lv_obj_t* ok = key(scr, 2 * pad + kw, ky, kw, keyH, "OK", SZ == Size::M ? "menu \xC2\xB7 hold: home" : nullptr, col::AMBER, onOk, LV_EVENT_SHORT_CLICKED);
        lv_obj_add_event_cb(ok, onHome, LV_EVENT_LONG_PRESSED, nullptr);
        key(scr, 3 * pad + 2 * kw, ky, kw, keyH, LV_SYMBOL_RIGHT, SZ == Size::M ? "next" : nullptr, col::CYAN, onNext);
    }
    applyTheme(true);
#else
    (void)model; (void)startOn; (void)save;
#endif
}

void setLocal(const plotter::DataStore* store, const char* (*sourceName)(plotter::Source)) { ctx.store = store; ctx.sourceName = sourceName; }
void setLanAis(const plotter::AisTargets* t) { ctx.lanAis = t; }
void setNavtex(const plotter::NavtexLog* log, bool (*alarm)(), void (*ack)()) { nvLog = log; nvAlarmFn = alarm; nvAckFn = ack; }
void setNetAlerts(const std::vector<plotter::Alert>* alerts, const plotter::SpaceWx* space) { ctx.netAlerts = alerts; ctx.netSpace = space; }

void show() {
#ifdef TSCR_ENABLED
    if (on || !scr) return;
    prevScr = lv_screen_active();
    on = true;
    pending = false;
    linkedBefore = false;
    screenAsked = skyAsked = viewAsked = -1;
    lv_screen_load(scr);
    redraw();
    if (saveCb) saveCb(true);
#endif
}

void hide() {
    if (!on) return;
    on = false;
    if (menu) { lv_obj_delete(menu); menu = nullptr; }
    const bool linked = trk::state() == trk::State::Linked;
    if (linked) {                                                   // deja de pedir lo que solo hacia falta aqui
        if (viewAsked > 0) trk::send(proto::cmdSubView(0));
        if (screenAsked >= 0) trk::send(proto::cmdScreen(0));
    }
    if (prevScr) lv_screen_load(prevScr);
    if (saveCb) saveCb(false);
}

bool active() { return on; }
bool startPending() { const bool p = pending; pending = false; return p; }
bool wantsHeard() { return on && (page == P_LAST || page == P_LIST || page == P_MAIN || page == P_APRSRADAR); }
bool wantsMsgs() { return on && page == P_MSG; }
bool wantsAis() { return on && (page == P_RADAR || page == P_AIS); }
bool wantsTides() { return on && page == P_CLOCK && sub == 3; }
static bool manualOn() { return manOn; }
void tapPage() { lv_obj_send_event(area, LV_EVENT_CLICKED, nullptr); }
void okKey() { closeMenu(nullptr); onOk(nullptr); }
void tick() {                                                        // luces de la cabecera: repintar cada 100 ms mientras se muevan
    if (!on || !hdr || !M) return;
    const uint32_t now = nowMs();
    // manipulador: al empezar a manipular en MORSE se pasa a su vista; la pagina se repinta con cada cambio (100 ms como mucho)
    static uint32_t keyMs = 0, keyLen = 0, kr = 0;
    static bool keySeen = false;
    if (page == P_CW && !menu) {
        const cwkey::Status k = cwkey::status();
        if (!keySeen) { keySeen = true; keyMs = k.lastMs; keyLen = (uint32_t)k.sent.size(); }
        if (k.on && (k.lastMs != keyMs || k.sent.size() != keyLen) && now - kr >= 100) {
            if (k.lastMs != keyMs && sub == 0) sub = 1;
            keyMs = k.lastMs; keyLen = (uint32_t)k.sent.size(); kr = now;
            redraw();
        }
    }
    if (!lightsBusy()) return;
    static uint32_t hl = 0;
    if (now - hl >= 100) { hl = now; lv_obj_invalidate(hdr); }
}
void keyOk() { onOk(nullptr); }                                     // boton fisico: como OK (otra vez cierra el menu)
void keyNext() { if (menu) { closeMenu(nullptr); return; } step(+1); }
void goPage(int p) { setPage(p); }
void openStation(const std::string& call) {
    for (size_t i = 0; i < M->heard.size(); i++) if (M->heard[i].call == call) { setLastIndex((int)i); break; }
    setPage(P_LAST);
    sub = 0;
    redraw();
}
void setSub(int s) { sub = s; redraw(); }

void update() {
    if (!on || !M) return;
    const uint32_t now = nowMs();
    const bool linked = trk::state() == trk::State::Linked;
    if (linked && !linkedBefore) { screenAsked = skyAsked = viewAsked = -1; }
    linkedBefore = linked;
    if (linked) {
        // datos de las paginas: cada 3 s, cada segundo en la brujula (el rumbo)
        const int want = M->info.capView ? (page == P_COMPASS ? 1 : 3) : 0;
        if (want && want != viewAsked) { viewAsked = want; trk::send(proto::cmdSubView(want)); trk::send(proto::cmdView(-1)); }
        // cielo GNSS solo con la vista del cielo a la vista
        const int sky = page == P_GPS && sub == 1 ? 5 : 0;
        if (sky != skyAsked) { skyAsked = sky; trk::send(proto::cmdSub(5, 2, sky)); }
        // perfil de altitud: al entrar en la pagina y cada 15 s
        if (page == P_ALT && M->info.capView && now - altAskMs > 15000) { altAskMs = now; trk::send(proto::cmdView(P_ALT)); }
        // datos de los modos: al entrar en la pagina y de vez en cuando
        static int polled = -1;
        static uint32_t pollMs = 0;
        const bool enter = page != polled;
        polled = page;
        auto every = [&](uint32_t ms) { if (enter || now - pollMs >= ms) { pollMs = now; return true; } return false; };
        // tramas enteras del satelite (satfr): en cualquier pagina, una detras de otra hasta la ultima del tracker (guarda 12)
        if (M->info.capSatFr) {
            static uint32_t frMs = 0, frAsked = 0;
            const uint32_t have = M->satFrames.empty() ? 0 : M->satFrames.back().n;
            const bool behind = M->satFrLast > have;
            if ((page == P_SAT && enter) || (behind && (have + 1 != frAsked || now - frMs > 1500))) {
                frAsked = have + 1; frMs = now;
                trk::send(proto::cmdSatFr(have + 1));
            }
        }
        if (page == P_SAT && every(10000)) trk::send(proto::cmdSimple("sat"));          // en el modo SAT tambien llega solo cada 2 s
        else if (page == P_DAP && every(30000)) trk::send(proto::cmdSimple("dapnet"));
        else if (page == P_FM && every(5000)) trk::send(proto::cmdSimple("fm"));
        else if (page == P_BCAST && every(5000)) trk::send(proto::cmdSimple("bcast"));
        else if (page == P_SSDV) {
            // estado cada 3 s; con una imagen nueva (rxi sube) se pide su tamano y se baja por trozos, uno detras de otro
            static int askedRxi = -1;
            static uint32_t getMs = 0, getOff = 0xFFFFFFFF;
            if (every(3000)) trk::send(proto::cmdSimple("ssdv"));
            const proto::Ssdv& sv = M->ssdv;
            proto::SsdvImg& g = M->ssdvImg;
            if (enter || (sv.ok && sv.rxi != askedRxi)) { askedRxi = sv.rxi; getOff = 0xFFFFFFFF; trk::send(proto::cmdSsdvRx(true)); }
            if (g.have && !g.done && g.data.size() < g.len) {
                const uint32_t off = (uint32_t)g.data.size();
                if (off != getOff || now - getMs > 2000) { getOff = off; getMs = now; trk::send(proto::cmdSsdvRx(false, off)); }
            }
        }
        // paginas sin dibujo propio: el texto de la pantalla del tracker (la pone en esa pagina)
        const int scrPage = nativePage(page) ? -1 : page;
        if (scrPage != screenAsked) {
            if (scrPage >= 0) trk::send(proto::cmdScreen(2, scrPage));
            else if (screenAsked >= 0) trk::send(proto::cmdScreen(0));
            screenAsked = scrPage;
        }
    }
    // la pagina a la vista ya no esta en el modo de ahora: la de entrada del modo
    const std::vector<int> v = visible();
    if (!v.empty() && indexOf(v, page) < 0) onHome(nullptr);
    rebuildMenuIfLoaded();
    if (manOn && linked && now - manSentMs > 5000) manSend();           // rotext caduca a los 15 s: se repite
    if (manOn && now - manStartMs > 600000) { manOn = false; redraw(); }   // a mano como mucho 10 min
    if (now - themeCheckMs > 30000 || !themeCheckMs) { themeCheckMs = now; if (!menu) applyTheme(false); }   // automatico: al salir y ponerse el sol
    static uint32_t radioDrawn = 0;
    const bool radioNew = page == P_RADIO && rcat::revision() != radioDrawn;
    if (radioNew) radioDrawn = rcat::revision();
    if (radioNew || M->revision != drawnRev || now / 1000 != drawnSec || (M->view.sos && now % 1000 < 400)) redraw();
}

}  // namespace tscr
