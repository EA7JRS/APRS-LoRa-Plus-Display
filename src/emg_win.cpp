/*
 * Copyright (C) 2026 Manuel - EA7JRS
 * SPDX-License-Identifier: GPL-3.0-or-later
 */
#include "emg_win.h"
#include "tscr_draw.h"
#include "tscr_fmt.h"
#include "tracker_link.h"
#include "board.h"
#include <lvgl.h>
#include <cstdio>
#include <cstring>

LV_FONT_DECLARE(app_bold_17)
LV_FONT_DECLARE(app_bold_20)
LV_FONT_DECLARE(app_bold_22)
LV_FONT_DECLARE(app_bold_26)
LV_FONT_DECLARE(app_bold_34)
LV_FONT_DECLARE(app_text_14)
LV_FONT_DECLARE(app_text_16)
LV_FONT_DECLARE(app_text_18)
LV_FONT_DECLARE(app_text_20)

namespace emg {

using namespace tscr;

static const proto::Model* M = nullptr;
static void (*stationCb)(const std::string&) = nullptr;
static lv_obj_t *win = nullptr, *head, *title, *sub, *name, *body;
static int shownEq = -1, closedEq = -2;
static bool shownEai = false;
static std::string closedCall;
static uint32_t closedAt = 0;

static lv_color_t C(uint32_t v) { return lv_color_hex(ink(v)); }
static uint32_t now() { return lv_tick_get(); }
static bool big() { return board::W >= 480 && board::H >= 400; }   // la 3.5B (320 de alto) con la letra de las pequenas

bool open() { return win != nullptr; }
static void drop() { if (win) { lv_obj_delete(win); win = nullptr; } }
static void forget() { closedEq = M->leds.eq; closedCall = M->leds.ec; closedAt = now(); }   // esa estacion: 10 min sin volver
static void onClose(lv_event_t*) { drop(); forget(); }
void silence() { trk::send(proto::Cmd("alarm").text("s", "off").str()); }
static void onSilence(lv_event_t*) { silence(); }
static void onEaiStop(lv_event_t*) { trk::send(proto::Cmd("eai").text("s", "stop").str()); }
static void onEaiOk(lv_event_t*) { trk::send(proto::Cmd("eai").text("s", "ok").str()); }
static void onStation(lv_event_t*) {
    const std::string c = M->leds.ec;
    drop();
    forget();
    if (stationCb) stationCb(c);
}

static lv_obj_t* button(lv_obj_t* p, const char* t, lv_event_cb_t cb, uint32_t border) {
    lv_obj_t* b = lv_button_create(p);
    lv_obj_set_height(b, big() ? 56 : 40);
    lv_obj_set_flex_grow(b, 1);
    lv_obj_set_style_bg_color(b, C(col::BTN), 0);
    lv_obj_set_style_border_color(b, C(border), 0);
    lv_obj_set_style_border_width(b, 2, 0);
    lv_obj_set_style_radius(b, 10, 0);
    lv_obj_set_style_shadow_width(b, 0, 0);
    lv_obj_set_style_pad_hor(b, 4, 0);
    lv_obj_add_event_cb(b, cb, LV_EVENT_CLICKED, nullptr);
    lv_obj_t* l = lv_label_create(b);
    lv_label_set_text(l, t);
    lv_obj_set_style_text_font(l, big() ? &app_bold_20 : &app_bold_17, 0);
    lv_obj_set_style_text_color(l, C(col::TEXT), 0);
    lv_obj_center(l);
    return b;
}
static lv_obj_t* label(lv_obj_t* p, const lv_font_t* f, uint32_t color, bool wrapText) {
    lv_obj_t* l = lv_label_create(p);
    lv_label_set_text(l, "");
    lv_obj_set_style_text_font(l, f, 0);
    lv_obj_set_style_text_color(l, C(color), 0);
    if (wrapText) { lv_obj_set_width(l, LV_PCT(100)); lv_label_set_long_mode(l, LV_LABEL_LONG_MODE_WRAP); }
    return l;
}

static void build(bool eai) {
    drop();
    shownEai = eai;
    const int W = board::W, H = board::H, pad = big() ? 16 : 8;
    win = lv_obj_create(lv_layer_top());
    lv_obj_remove_style_all(win);
    lv_obj_set_size(win, W, H);
    lv_obj_set_style_bg_color(win, lv_color_black(), 0);
    lv_obj_set_style_bg_opa(win, LV_OPA_70, 0);
    lv_obj_set_clickable(win, true);
    lv_obj_t* p = lv_obj_create(win);
    lv_obj_remove_style_all(p);
    lv_obj_set_width(p, W - 2 * (big() ? 20 : 6) > 680 ? 680 : W - 2 * (big() ? 20 : 6));
    lv_obj_set_height(p, LV_SIZE_CONTENT);
    lv_obj_set_style_max_height(p, H - 12, 0);
    lv_obj_center(p);
    lv_obj_set_style_bg_color(p, C(col::CARD), 0);
    lv_obj_set_style_bg_opa(p, LV_OPA_COVER, 0);
    lv_obj_set_style_radius(p, 14, 0);
    lv_obj_set_style_clip_corner(p, true, 0);
    lv_obj_set_flex_flow(p, LV_FLEX_FLOW_COLUMN);
    head = lv_obj_create(p);
    lv_obj_remove_style_all(head);
    lv_obj_set_size(head, LV_PCT(100), LV_SIZE_CONTENT);
    lv_obj_set_style_bg_opa(head, LV_OPA_COVER, 0);
    lv_obj_set_style_pad_hor(head, pad, 0);
    lv_obj_set_style_pad_ver(head, pad / 2 + 2, 0);
    lv_obj_set_flex_flow(head, LV_FLEX_FLOW_COLUMN);
    title = label(head, big() ? &app_bold_34 : &app_bold_22, col::BG, false);
    sub = label(head, big() ? &app_text_18 : &app_text_14, col::BG, true);
    lv_obj_t* b = lv_obj_create(p);
    lv_obj_remove_style_all(b);
    lv_obj_set_size(b, LV_PCT(100), LV_SIZE_CONTENT);
    lv_obj_set_style_pad_all(b, pad, 0);
    lv_obj_set_style_pad_row(b, pad / 2, 0);
    lv_obj_set_flex_flow(b, LV_FLEX_FLOW_COLUMN);
    name = label(b, big() ? &app_bold_26 : &app_bold_20, col::TEXT, false);
    body = label(b, big() ? &app_text_20 : &app_text_16, col::MUTED, true);
    lv_obj_t* r = lv_obj_create(b);
    lv_obj_remove_style_all(r);
    lv_obj_set_size(r, LV_PCT(100), LV_SIZE_CONTENT);
    lv_obj_set_style_pad_column(r, pad / 2 + 2, 0);
    lv_obj_set_flex_flow(r, LV_FLEX_FLOW_ROW);
    if (eai) {
        button(r, "I'M OK", onEaiOk, col::GREEN);
        button(r, big() ? "STOP EAI" : "STOP", onEaiStop, col::AMBER);
    } else {
        button(r, big() ? "SILENCE ALARM" : "SILENCE", onSilence, col::AMBER);
        if (stationCb) button(r, M->leds.ek.rfind("ais", 0) == 0 ? "VESSEL" : "STATION", onStation, col::CYAN);
    }
    button(r, "CLOSE", onClose, col::BTN_LINE);
}

static void setHead(const char* t, const char* s, uint32_t color) {
    lv_obj_set_style_bg_color(head, C(color), 0);
    lv_label_set_text(title, t);
    lv_label_set_text(sub, s);
}
static void setText(lv_obj_t* l, const std::string& s) { if (strcmp(lv_label_get_text(l), s.c_str())) lv_label_set_text(l, s.c_str()); }

void loop(const proto::Model* m, void (*station)(const std::string&)) {
    M = m;
    stationCb = station;
    if (!M) return;
    const proto::Leds& l = M->leds;
    const proto::Eai& a = M->eai;
    char b[160];
    // emergencia propia: mientras dure
    if (a.ok && (a.sos > 0 || a.fm || a.md)) {
        if (!win || !shownEai) build(true);
        setHead(a.md ? "MAN DOWN" : "EMERGENCY (EAI)", a.md ? "This tracker \xC2\xB7 no movement detected" : "This tracker \xC2\xB7 own emergency beacon", col::RED);
        if (a.sos > 0) snprintf(b, sizeof b, "SOS beacon %s \xC2\xB7 %d sent", a.sos == 1 ? "countdown" : "on air", a.sent);
        else if (a.fm) snprintf(b, sizeof b, "Voice EAI \xC2\xB7 %d s left", a.fmLeft);
        else snprintf(b, sizeof b, "EAI starts in %d s", a.mdLeft);
        setText(name, b);
        setText(body, a.by.empty() ? "Touch I'M OK if you are fine, or STOP to end it." : "Started by " + a.by);
        return;
    }
    if (win && shownEai) drop();
    if (win && !(l.ok && l.emg)) drop();                            // la alarma termino: se quita sola
    const bool snoozed = !closedCall.empty() && l.ec == closedCall && now() - closedAt < 600000;
    if (!(l.ok && l.emg) || l.eq == closedEq || snoozed) return;
    if (!win || shownEq != l.eq) { build(false); shownEq = l.eq; }
    if (l.ek == "mob") setHead("MAN OVERBOARD", "APRS \xC2\xB7 man overboard beacon", col::RED);
    else if (l.ek == "ais_sos") setHead("AIS DISTRESS", "AIS \xC2\xB7 distress device (SART, MOB or EPIRB)", col::RED);
    else if (l.ek == "ais_cpa") setHead("COLLISION RISK", "AIS \xC2\xB7 closest point of approach", col::AMBER);
    else setHead("EMERGENCY", l.em ? "APRS \xC2\xB7 emergency message" : "APRS \xC2\xB7 emergency beacon", col::RED);
    setText(name, l.ec.empty() ? "-" : l.ec);
    std::string t;
    double la, lo;
    const bool me = ownPos(*M, la, lo);
    const int u = M->view.u;
    for (const proto::Heard& h : M->heard)
        if (h.call == l.ec) {
            if (h.hasPos && me) {
                const double br = proto::bearingDeg(la, lo, h.lat, h.lon);
                snprintf(b, sizeof b, "%s \xC2\xB7 %03.0f\xC2\xB0 %s\n", tf::dist(proto::distanceKm(la, lo, h.lat, h.lon), u).c_str(), br, tf::cardinal16(br));
                t += b;
            }
            if (h.hasPos) { snprintf(b, sizeof b, "%.5f %.5f \xC2\xB7 %s\n", h.lat, h.lon, tf::locator(h.lat, h.lon, 6).c_str()); t += b; }
            if (h.spd > 0) t += tf::speed(h.spd, u) + " \xC2\xB7 " + std::to_string(h.crs) + "\xC2\xB0\n";
            t += "Heard " + tf::age(h.age + (int)((now() - M->heardAtMs) / 1000)) + " ago\n";
            break;
        }
    for (const proto::Vessel& v : M->ais)
        if (!l.ec.empty() && (v.name == l.ec || std::to_string(v.mmsi) == l.ec)) {
            if (v.nm >= 0) { snprintf(b, sizeof b, "%.1f nm \xC2\xB7 %03d\xC2\xB0\n", v.nm, v.brg < 0 ? 0 : v.brg); t += b; }
            if (v.cpa >= 0 && v.tcpa >= 0) { snprintf(b, sizeof b, "CPA %.2f nm in %.0f min\n", v.cpa, v.tcpa); t += b; }
            snprintf(b, sizeof b, "MMSI %u\n", (unsigned)v.mmsi);
            t += b;
            break;
        }
    if (!l.et.empty()) t += l.et;
    while (!t.empty() && t.back() == '\n') t.pop_back();
    setText(body, t);
}

}  // namespace emg
