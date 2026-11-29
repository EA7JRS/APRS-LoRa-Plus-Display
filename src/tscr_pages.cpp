/*
 * Copyright (C) 2026 Manuel - EA7JRS
 * SPDX-License-Identifier: GPL-3.0-or-later
 *
 * Pantalla del tracker: las paginas, dibujadas aqui con los datos que llegan por BLE (status, gnss, sky, sensors, heard,
 * msgs, alerts, spacewx y view). Lo que se puede calcular (sol, luna, locator, distancias, rumbos) se calcula aqui.
 * Contenido y orden como la pantalla del tracker (pages_utils.cpp del firmware).
 */
#include "tscr_draw.h"
#include "tscr_fmt.h"
#include "tides.h"
#include "jpeg565.h"
#include "cwkey_core.h"
#include "satdec.h"
#include <src/lvgl_private.h>
#include "motion.h"
#include "wind.h"
#include <cmath>
#include <cstring>
#include <algorithm>
#include <cctype>
#include <cstdarg>

LV_FONT_DECLARE(app_cond_13)
LV_FONT_DECLARE(app_cond_14)
LV_FONT_DECLARE(app_cond_16)
LV_FONT_DECLARE(app_cond_18)
LV_FONT_DECLARE(app_bold_14)
LV_FONT_DECLARE(app_bold_18)
LV_FONT_DECLARE(app_bold_22)

namespace tscr {

using namespace tf;

bool ownPos(const proto::Model& m, double& lat, double& lon) {
    if (!m.gnss.ok || (m.gnss.lat == 0 && m.gnss.lon == 0)) return false;
    lat = m.gnss.lat; lon = m.gnss.lon;
    return true;
}

static std::string fmt(const char* f, ...) __attribute__((format(printf, 1, 2)));
static std::string fmt(const char* f, ...) {
    char b[160];
    va_list a;
    va_start(a, f);
    vsnprintf(b, sizeof b, f, a);
    va_end(a);
    return b;
}

// Filas «etiqueta  valor» (etiqueta en la letra estrecha y apagada, valor en la de ancho fijo)
struct Rows {
    const D& d;
    int x, y, w, lw, rh;
    Rows(const D& dd, int x0, int y0, int ww, int labelW) : d(dd), x(x0), y(y0), w(ww), lw(labelW) {
        rh = lineH(F.mono) + (SZ == Size::S ? 1 : 3);
    }
    void row(const char* k, const std::string& v, uint32_t c = col::TEXT, const lv_font_t* f = nullptr) {
        const lv_font_t* vf = f ? f : F.mono;
        if (k && *k) d.text(x, y + (lineH(vf) - lineH(F.lab)) / 2 + 1, k, F.lab, col::MUTED);
        d.text(x + (k && *k ? lw : 0), y, v, vf, c, LEFT, w - (k && *k ? lw : 0));
        y += (f ? lineH(f) + 2 : rh);
    }
};
static int labelW() { return textW("WWWW", F.lab) + 6; }

// Tiempo hasta la siguiente baliza, contando desde que llego el dato
static int nextTx(const Ctx& c) {
    const proto::View& v = c.m->view;
    if (v.ntx < 0) return -1;
    const int left = v.ntx - (int)((c.now - v.atMs) / 1000);
    return left < 0 ? 0 : left;
}
static int heardAge(const Ctx& c, const proto::Heard& h) { return h.age + (int)((c.now - c.m->heardAtMs) / 1000); }

// ================================================================ MAIN
static void pMain(const D& d, const Ctx& c, std::string& title, std::string& right) {
    const proto::Model& m = *c.m;
    const proto::View& v = m.view;
    const int u = v.u;
    title = "MAIN";
    right = v.bm.empty() ? "" : v.bm;
    const int sym = SZ == Size::S ? 36 : SZ == Size::M ? 44 : 60;
    // indicativo con su simbolo; a la derecha, la siguiente baliza
    if (v.sym.size() >= 1) { d.fill(0, 0, sym + 6, sym + 6, col::CARD, 8); symbol(d, 3, 3, sym, v.sym.size() > 1 ? v.sym[1] : '/', v.sym[0]); }
    const int tx = sym + 14;
    std::string call = !v.call.empty() ? v.call : (m.info.profile < (int)m.info.profiles.size() ? m.info.profiles[m.info.profile].call : std::string("TRACKER"));
    d.text(tx, 0, call, F.boldL, col::TEXT, LEFT, d.w - tx - textW("TX 00m00s", F.mono) - 8);
    std::string lab = m.info.profile < (int)m.info.profiles.size() ? m.info.profiles[m.info.profile].label : "";
    if (!lab.empty()) d.text(tx, lineH(F.boldL), lab, F.lab, col::MUTED, LEFT, d.w - tx - textW("TX 00m00s", F.mono) - 8);
    std::string nx;
    uint32_t nc = col::CYAN;
    if (v.bm == "M") { nx = "TX manual"; nc = col::MUTED; }
    else if (v.txnow) { nx = "TX now"; nc = col::GREEN; }
    else if (nextTx(c) >= 0) nx = (v.bm == "S" ? "TX<" : "TX ") + duration(nextTx(c));
    else nx = "TX ---";
    d.text(d.w, 2, nx, F.mono, nc, RIGHT);
    if (!v.band.empty()) d.text(d.w, 2 + lineH(F.mono), v.band, F.lab, col::MUTED, RIGHT);

    Rows r(d, 0, sym + 12, d.w, labelW());
    if (c.ut) {
        int y, mo, dd, h, mi, s;
        civil(c.ut, y, mo, dd, h, mi, s);
        r.row("UTC", fmt("%02d/%02d/%04d %02d:%02d", dd, mo, y, h, mi));
    } else r.row("UTC", "--- no time ---", col::MUTED);
    double lat, lon;
    const bool have = ownPos(m, lat, lon);
    if (!have) r.row("POS", v.ga ? "WAITING FOR GPS" : "GPS SLEEP", col::AMBER);
    else {
        const char* st = !v.ga ? "SLEEP" : m.gnss.fix ? "FIX" : "~";
        r.row("POS", coord(lat, true, v.cf, 4) + " " + coord(lon, false, v.cf, 4), m.gnss.fix ? col::TEXT : col::AMBER);
        (void)st;
    }
    const char q = m.gnss.hdop <= 0 ? '?' : m.gnss.hdop > 5 ? 'X' : m.gnss.hdop > 2 ? '-' : '+';
    r.row("LOC", (have ? locator(lat, lon, 6) : std::string("------")) + "  " + (v.ga ? fmt("%02d sat %c", m.gnss.sats, q) : std::string("GPS off")));
    if (!v.lrc.empty()) r.row("RX", v.lrc + "  " + age(v.lra + (int)((c.now - v.atMs) / 1000)), col::GREEN);
    else r.row("RX", "---", col::MUTED);
    if (m.msgUnread > 0) r.row("", fmt("** NEW MSG: %d **", m.msgUnread), col::AMBER);
    else if (v.wl > 0) r.row("", fmt("** WLNK MAIL: %d **", v.wl), col::AMBER);
    else if (v.ga && m.gnss.ok) {
        const float crs = m.gnss.spd >= 3 ? m.gnss.crs : (v.hdg != proto::NA ? v.hdg : m.gnss.crs);
        r.row("MOVE", fmt("%.0f%s  %s  %03.0f\xC2\xB0", altValue(m.gnss.alt, u), altUnit(u), speed(m.gnss.spd, u).c_str(), crs));
    } else r.row("MOVE", "A=--- GPS sleeping", col::MUTED);
    // con sitio debajo (2.8B): esfera hacia el destino de la brujula o la ultima estacion oida con posicion
    const int room = d.h - r.y - 6;
    if (room >= 100 && have) {
        double tla = v.tla, tlo = v.tlo;
        std::string who = v.tc;
        if (tla == (double)proto::NA || who.empty())
            for (const proto::Heard& s : m.heard) if (s.hasPos) { tla = s.lat; tlo = s.lon; who = s.call; break; }
        if (tla != (double)proto::NA && !who.empty()) {
            const double b = proto::bearingDeg(lat, lon, tla, tlo), km = proto::distanceKm(lat, lon, tla, tlo);
            const bool hu = m.gnss.spd >= 3;
            const int R = room / 2 - 10;
            dial(d, R + 14, r.y + 6 + room / 2, R, hu ? m.gnss.crs : 0, true, (float)b, hu);
            Rows q(d, 2 * R + 40, r.y + room / 2 - r.rh * 3 / 2, d.w - 2 * R - 40, labelW());
            q.row("TO", who, col::AMBER, F.bold);
            q.row("DIST", dist(km, u), col::GREEN);
            q.row("BRG", fmt("%03.0f\xC2\xB0 ", b) + cardinal16(b));
        }
    }
}

// ================================================================ MESSAGES
static void pMsgs(const D& d, const Ctx& c, std::string& title, std::string& right) {
    const proto::Model& m = *c.m;
    title = "MESSAGES";
    right = m.msgUnread ? fmt("%d new", m.msgUnread) : fmt("%d", m.msgTot);
    if (m.msgs.empty()) { d.text(d.w / 2, d.h / 2 - lineH(F.txt), "No messages", F.txt, col::MUTED, CENTER); return; }
    const int rh = lineH(F.mono) + lineH(F.txt) + 6;
    int y = 0;
    for (const proto::Msg& g : m.msgs) {
        if (y + rh > d.h) break;
        const bool in = g.dir == 'R';
        const uint32_t sc = g.st == 0 ? col::AMBER : g.st == 4 ? col::GREEN : g.st == 5 ? col::RED : g.st == 3 ? col::CYAN : col::MUTED;
        d.fill(0, y, 4, rh - 4, sc, 2);
        d.text(10, y, (in ? "< " : "> ") + g.call, F.mono, in ? col::TEXT : col::CYAN, LEFT, d.w / 2);
        const char* st = g.st == 0 ? "NEW" : g.st == 2 ? "SENT" : g.st == 3 ? "WAIT ACK" : g.st == 4 ? "ACK OK" : g.st == 5 ? "NO ACK" : "";
        if (*st) d.text(d.w, y + 2, st, F.lab, sc, RIGHT);
        d.text(10, y + lineH(F.mono), g.text, F.txt, col::MUTED, LEFT, d.w - 10);
        y += rh;
    }
}

// ================================================================ LAST APRS
static int lastIndex = 0;
void setLastIndex(int i) { lastIndex = i; }

static void pLast(const D& d, const Ctx& c, std::string& title, std::string& right) {
    const proto::Model& m = *c.m;
    const int u = m.view.u;
    title = "LAST APRS";
    if (m.heard.empty()) {
        right = "";
        d.text(d.w / 2, d.h / 3, "No station heard yet", F.txt, col::MUTED, CENTER);
        if (m.status.f) d.text(d.w / 2, d.h / 3 + lineH(F.txt) + 6, fmt("on %.3f MHz", m.status.f / 1e6), F.mono, col::CYAN, CENTER);
        return;
    }
    if (lastIndex >= (int)m.heard.size()) lastIndex = 0;
    const proto::Heard& s = m.heard[lastIndex];
    right = fmt("%d/%d", lastIndex + 1, m.heardTot > (int)m.heard.size() ? m.heardTot : (int)m.heard.size());
    const int sym = SZ == Size::S ? 40 : SZ == Size::M ? 52 : 72;
    d.fill(0, 0, sym + 8, sym + 8, col::CARD, 10);
    symbol(d, 4, 4, sym, s.symTable(), s.symCode());
    const int tx = sym + 16;
    d.text(tx, 0, s.call, F.boldL, col::TEXT, LEFT, d.w - tx - textW("00m", F.mono) - 6);
    d.text(d.w, 2, age(heardAge(c, s)), F.mono, col::MUTED, RIGHT);
    std::string kind = s.kind == "OBJ" && !s.cmt.empty() ? "OBJ " + s.cmt : s.kind + (s.dev.empty() ? "" : "  " + s.dev);
    d.text(tx, lineH(F.boldL), kind, F.lab, col::MUTED, LEFT, d.w - tx);
    double la, lo;
    const bool me = ownPos(m, la, lo), brg = me && s.hasPos;
    const double km = brg ? proto::distanceKm(la, lo, s.lat, s.lon) : 0, b = brg ? proto::bearingDeg(la, lo, s.lat, s.lon) : 0;
    Rows r(d, 0, sym + 14, d.w, labelW());
    const int dialR = SZ == Size::M ? (d.h - (sym + 14)) / 2 - 4 : 0;  // 3.5B: a la derecha; 2.8B: debajo de las filas
    if (dialR > 20) r.w = d.w - 2 * dialR - 12;
    if (c.sub == 0) {
        if (!s.hasPos) r.row("POS", "No position", col::MUTED);
        else if (brg) r.row("DIST", dist(km, u) + "  " + cardinal16(b) + fmt(" %03.0f\xC2\xB0", b), col::GREEN);
        else r.row("DIST", "--- no own GPS", col::MUTED);
        if (s.hasPos) r.row(s.spd > 0 ? "MOVE" : "ALT", s.spd > 0 ? speed(s.spd, u) + fmt(" %03d\xC2\xB0 ", s.crs) + fmt("%.0f%s", altValue(s.alt, u), altUnit(u))
                                                       : fmt("%.0f%s", altValue(s.alt, u), altUnit(u)));
        r.row("SIG", sMeter(s.rssi) + fmt("  %d dBm  %.1f dB", s.rssi, s.snr), col::CYAN);
        r.row("PKTS", fmt("%d  ", s.n) + (s.sts.empty() ? "" : s.sts));
        if (!s.cmt.empty() && s.kind != "OBJ") r.row("", s.cmt, col::MUTED, F.txt);
    } else {
        if (s.hasPos) { r.row("LOC", locator(s.lat, s.lon, 8)); r.row("LAT", coord(s.lat, true, m.view.cf)); r.row("LON", coord(s.lon, false, m.view.cf)); }
        else r.row("POS", "No position", col::MUTED);
        if (s.wx.ok) {
            std::string a;
            if (s.wx.t != proto::NA) a += fmt("%.1f\xC2\xB0" "C ", s.wx.t);
            if (s.wx.h != proto::NA) a += fmt("%.0f%% ", s.wx.h);
            if (s.wx.p != proto::NA) a += fmt("%.0fhPa", s.wx.p);
            r.row("WX", a, col::AMBER);
            if (s.wx.ws != proto::NA) r.row("WIND", fmt("%03.0f\xC2\xB0 %.0f m/s", s.wx.wd == proto::NA ? 0.0f : s.wx.wd, s.wx.ws) + (s.wx.wg != proto::NA ? fmt(" G%.0f", s.wx.wg) : ""));
        } else if (!s.cmt.empty()) r.row("CMT", s.cmt, col::MUTED, F.txt);
        r.row("VIA", s.path.empty() ? "direct" : s.path, col::MUTED);
    }
    const bool hu = m.gnss.ok && m.gnss.spd >= 3;
    const float up = hu ? m.gnss.crs : 0;
    if (dialR > 20 && brg) dial(d, d.w - dialR - 4, sym + 14 + dialR + 2, dialR, up, true, (float)b, hu);
    else if (SZ == Size::P && brg && d.h - r.y > 100) {
        const int R = (d.h - r.y) / 2 - 12;
        dial(d, d.w / 2, r.y + 8 + (d.h - r.y) / 2, R, up, true, (float)b, hu);
    }
}

// ================================================================ STATIONS
static void pList(const D& d, const Ctx& c, std::string& title, std::string& right) {
    const proto::Model& m = *c.m;
    title = "STATIONS";
    right = fmt("%d", m.heardTot > (int)m.heard.size() ? m.heardTot : (int)m.heard.size());
    if (m.heard.empty()) { d.text(d.w / 2, d.h / 3, "No stations heard yet", F.txt, col::MUTED, CENTER); return; }
    double la, lo;
    const bool me = ownPos(m, la, lo);
    const int rh = SZ == Size::S ? 30 : SZ == Size::M ? 34 : 44, sym = rh - 6;
    int y = 0;
    for (size_t i = 0; i < m.heard.size() && y + rh <= d.h; i++, y += rh) {
        const proto::Heard& s = m.heard[i];
        if (i % 2 == 0) d.fill(0, y, d.w, rh - 1, col::CARD, 4);
        symbol(d, 3, y + 3, sym, s.symTable(), s.symCode());
        const int ty = y + (rh - lineH(F.mono)) / 2;
        d.text(sym + 10, ty, s.call, F.mono, col::TEXT, LEFT, d.w * 4 / 10);
        std::string dd = "---", bb = "";
        if (me && s.hasPos) { dd = dist(proto::distanceKm(la, lo, s.lat, s.lon), m.view.u); bb = fmt("%03.0f\xC2\xB0", proto::bearingDeg(la, lo, s.lat, s.lon)); }
        const int xa = d.w - textW("00m", F.mono);
        d.text(d.w, ty, age(heardAge(c, s)), F.mono, col::MUTED, RIGHT);
        if (SZ != Size::S) d.text(xa - 12, ty, bb, F.mono, col::CYAN, RIGHT);
        d.text(SZ == Size::S ? xa - 8 : xa - 12 - textW("000\xC2\xB0", F.mono) - 12, ty, dd, F.mono, col::GREEN, RIGHT);
    }
}
int listRowAt(int y) { const int rh = SZ == Size::S ? 30 : SZ == Size::M ? 34 : 44; return y / rh; }

// ================================================================ GPS
static void pGps(const D& d, const Ctx& c, std::string& title, std::string& right) {
    const proto::Model& m = *c.m;
    const proto::View& v = m.view;
    const int u = v.u;
    title = "GPS";
    const bool fix = v.ga && m.gnss.fix;
    right = !v.ga ? "OFF" : !fix ? "NO FIX" : m.gnss.alt != 0 ? "3D" : "2D";
    if (c.sub == 1) {                                               // cielo: posicion de los satelites y su senal
        const int R = SZ == Size::P ? std::min(d.w / 2 - 8, (d.h - 4 * (lineH(F.mono) + 3) - 20) / 2) : (d.h - 8) / 2 - 2;
        const int cx = SZ == Size::P ? d.w / 2 : R + 4, cy = R + 4;
        skyPlot(d, cx, cy, R, m.sky);
        int x = SZ == Size::P ? 0 : 2 * R + 16, y = SZ == Size::P ? 2 * R + 14 : 0;
        const int w = d.w - x;
        if (SZ == Size::S) {                                        // 1.69: solo usados / vistos y las barras
            const int vis = (int)m.sky.sats.size();
            d.text(x + w / 2, 0, fmt("%d/%d", m.sky.used >= 0 ? m.sky.used : m.gnss.sats, vis ? vis : v.inview), F.bold, col::TEXT, CENTER);
            snrBars(d, x, lineH(F.bold) + 4, w, d.h - lineH(F.bold) - 6, m.sky);
            return;
        }
        Rows r(d, x, y, SZ == Size::P ? w / 2 : w, labelW());
        const int vis = (int)m.sky.sats.size();
        r.row("SATS", fmt("%d/%d", m.sky.used >= 0 ? m.sky.used : m.gnss.sats, vis ? vis : v.inview));
        if (m.sky.pd > 0) r.row("DOP", fmt("P%.1f H%.1f V%.1f", m.sky.pd, m.sky.hd, m.sky.vd));
        if (m.sky.err > 0) r.row("ERR", fmt("%.1f m", m.sky.err));
        if (!v.gt.empty()) r.row("GNSS", v.gt, col::CYAN);
        if (SZ == Size::P) snrBars(d, w / 2 + 8, y, w / 2 - 8, d.h - y - 2, m.sky);
        else snrBars(d, x, r.y + 4, w, d.h - r.y - 6, m.sky);
        return;
    }
    Rows r(d, 0, 0, d.w, labelW());
    double la, lo;
    const bool have = ownPos(m, la, lo);
    const char* t = fix ? "" : "~";
    r.row("LAT", have ? t + coord(la, true, v.cf, 6) : std::string("waiting for fix"), fix ? col::TEXT : col::AMBER, F.monoL);
    r.row("LON", have ? t + coord(lo, false, v.cf, 6) : std::string("---"), fix ? col::TEXT : col::AMBER, F.monoL);
    if (!v.ga) {
        r.row("LOC", have ? locator(la, lo, 8) : "--------");
        r.row("OFF", "GPS off for " + age(v.goff + (int)((c.now - v.atMs) / 1000)), col::MUTED);
        return;
    }
    r.row("LOC", (have ? locator(la, lo, 8) : std::string("--------")) + fmt("   A=%.0f%s", altValue(m.gnss.alt, u), altUnit(u)));
    std::string sats = v.inview >= m.gnss.sats ? fmt("%d/%d", m.gnss.sats, v.inview) : fmt("%d", m.gnss.sats);
    if (m.gnss.hdop > 0) r.row("SAT", sats + fmt("  HDOP %.1f ", m.gnss.hdop) + hdopQuality(m.gnss.hdop), m.gnss.hdop <= 2 ? col::GREEN : m.gnss.hdop <= 5 ? col::TEXT : col::AMBER);
    else r.row("SAT", sats + "  HDOP ---");
    if (fix) r.row("MOVE", speed(m.gnss.spd, u) + fmt("  %03.0f\xC2\xB0 ", m.gnss.crs) + cardinal16(m.gnss.crs));
    else r.row("MOVE", "NO FIX (~ = last pos)", col::AMBER);
    std::string utc = "--:--:--Z";
    if (c.ut) { int y, mo, dd, h, mi, s; civil(c.ut, y, mo, dd, h, mi, s); utc = fmt("%02d:%02d:%02dZ", h, mi, s); }
    r.row("UTC", utc + (v.gt.empty() ? "" : "  " + v.gt) + (fix ? fmt("  fix %us", (unsigned)(m.gnss.age / 1000)) : ""));
}

// ================================================================ COMPASS
// Esfera centrada y los datos en las cuatro esquinas: rumbo (arriba izquierda), demora (arriba derecha), distancia (abajo
// izquierda) y llegada (abajo derecha); sin destino, velocidad y declinacion abajo
static void corner(const D& d, bool right, bool bottom, const char* label, const std::string& value, const lv_font_t* f, uint32_t c,
                   const std::string& extra = "", uint32_t ec = col::MUTED) {
    const int h = lineH(F.lab) + lineH(f) + (extra.empty() ? 0 : lineH(F.lab));
    const int y = bottom ? d.h - h : 0;
    const int x = right ? d.w : 0;
    const Align a = right ? RIGHT : LEFT;
    d.text(x, y, label, F.lab, col::MUTED, a);
    d.text(x, y + lineH(F.lab), value, f, c, a);
    if (!extra.empty()) d.text(x, y + lineH(F.lab) + lineH(f), extra, F.lab, ec, a);
}

static void pCompass(const D& d, const Ctx& c, std::string& title, std::string& right) {
    const proto::Model& m = *c.m;
    const proto::View& v = m.view;
    const bool valid = v.hdg != proto::NA || m.sensors.heading >= 0;
    const float hdg = v.hdg != proto::NA ? v.hdg : m.sensors.heading >= 0 ? m.sensors.heading : 0;
    title = v.tc.empty() ? "COMPASS" : "TO " + v.tc;
    right = (v.hs.empty() ? "---" : v.hs) + (v.mp ? "!" : "");
    double la, lo;
    const bool me = ownPos(m, la, lo), target = !v.tc.empty() && v.tla != (double)proto::NA && me;
    double km = 0, brg = 0;
    if (target) {
        km = proto::distanceKm(la, lo, v.tla, v.tlo);
        brg = wrap360(proto::bearingDeg(la, lo, v.tla, v.tlo) - (v.nt ? 0 : v.dec));
    }
    // la esfera, lo mas grande que quepa en el centro (las esquinas quedan para los datos)
    const int R = std::min(d.w, d.h) / 2 - (SZ == Size::P ? 26 : SZ == Size::S ? 12 : 10);
    dial(d, d.w / 2, d.h / 2, R, valid ? hdg : 0, target, (float)brg, valid);
    const lv_font_t* big = SZ == Size::S ? F.boldL : F.big;
    corner(d, false, false, v.nt ? "HDG T" : "HDG M", valid ? fmt("%03d", (int)std::lround(hdg) % 360) : std::string("---"), big, col::AMBER,
           valid ? cardinal16(hdg) : "no heading", valid ? col::TEXT : col::MUTED);
    if (target) {
        if (valid) {
            const double dl = wrap180(brg - hdg);
            if (std::fabs(dl) < 5) corner(d, true, false, "BRG", fmt("%03.0f", brg), F.monoL, col::GREEN, "ON COURSE", col::GREEN);
            else corner(d, true, false, "BRG", fmt("%03.0f", brg), F.monoL, col::AMBER, fmt("%+.0f%s", dl, dl > 0 ? " >" : " <"), col::AMBER);
        } else corner(d, true, false, "BRG", fmt("%03.0f", brg), F.monoL, col::AMBER);
        if (km < 0.05) corner(d, false, true, "DIST", "ARRIVED", F.mono, col::GREEN);
        else corner(d, false, true, "DIST", dist(km, v.u), F.monoL, col::GREEN);
        const bool eta = v.ga && m.gnss.spd >= 2 && km / m.gnss.spd < 99;
        corner(d, true, true, "ETA", eta ? duration((int)(km / m.gnss.spd * 3600)) : std::string("---"), F.monoL, eta ? col::TEXT : col::MUTED);
    } else {
        corner(d, true, false, "NORTH", v.nt ? "TRUE" : "MAG", F.mono, col::TEXT, !v.tc.empty() ? (me ? "no target pos" : "no own pos") : "");
        corner(d, false, true, "SPEED", m.gnss.ok ? speed(m.gnss.spd, v.u) : std::string("---"), F.monoL, col::TEXT);
        corner(d, true, true, "DECL", fmt("%+.1f", v.dec), F.monoL, col::TEXT);
    }
}

// ================================================================ WIND
// Rosa de viento del instrumento de viento del plotter (APRS LoRa+ Wind): proa arriba, sectores de cenida rojo (babor) y
// verde (estribor), aguja A (aparente, naranja) y R (real, azul), el barco en el centro. Viento de la red propia (LAN, BLE,
// NMEA 2000 por la pasarela) o, sin el, el de internet del tracker (solo real)
struct WindNow { bool app = false, tru = false, truAngle = false, truDir = false, computed = false, inet = false;
                 double awa = 0, aws = 0, twa = 0, tws = 0, twd = 0; const char* src = ""; };
static WindNow windNow(const Ctx& c) {
    WindNow w;
    using plotter::Key;
    double hdg = 0, spd = 0;
    bool haveHdg = false, haveSpd = false;
    if (c.store) {
        w.app = c.store->get(Key::Awa, c.now, w.awa) && c.store->get(Key::Aws, c.now, w.aws);
        haveSpd = c.store->get(Key::Stw, c.now, spd) || c.store->get(Key::Sog, c.now, spd);
        haveHdg = c.store->get(Key::Heading, c.now, hdg);
        const plotter::Source so = c.store->source(w.app ? Key::Aws : Key::Tws, c.now);
        if (so != plotter::Source::None && c.sourceName) w.src = c.sourceName(so);
    }
    if (!haveHdg && c.m->view.hdg != proto::NA) { hdg = c.m->view.hdg; haveHdg = true; }          // rumbo del tracker
    else if (!haveHdg && c.m->gnss.ok && c.m->gnss.spd >= 3) { hdg = c.m->gnss.crs; haveHdg = true; }
    if (!haveSpd && c.m->gnss.ok) { spd = c.m->gnss.spd / 1.852; haveSpd = true; }
    if (w.app && haveSpd && haveHdg) {
        plotter::trueWind(w.awa, w.aws, spd, hdg, w.twa, w.tws, w.twd);
        w.tru = w.truAngle = w.truDir = w.computed = true;
    } else if (c.store && c.store->get(Key::Tws, c.now, w.tws)) {
        w.tru = true;
        if (c.store->get(Key::Twd, c.now, w.twd)) { w.truDir = true; if (haveHdg) { w.twa = wrap180(w.twd - hdg); w.truAngle = true; } }
        w.inet = c.store->source(Key::Tws, c.now) == plotter::Source::Internet;
    } else if (c.m->sensors.net.ok && c.m->sensors.net.ws >= 0) {    // tiempo de internet que manda el tracker
        w.tru = w.inet = true; w.tws = c.m->sensors.net.ws * 1.94384; w.src = "NET";
        if (c.m->sensors.net.wd >= 0) { w.twd = c.m->sensors.net.wd; w.truDir = true; if (haveHdg) { w.twa = wrap180(w.twd - hdg); w.truAngle = true; } }
    }
    return w;
}
bool windAvailable(const Ctx& c) { const WindNow w = windNow(c); return w.app || w.tru; }

// misma esfera que COMPASS (estilo de sat-aprs): degradado, graduacion cada 5 grados, numeros cada 30 (0-180 a cada
// banda); sobre el bisel, los sectores de cenida; agujas del viento del borde hacia el barco
static void rose(const D& d, int cx, int cy, int R0, const WindNow& w) {
    const float s = R0 / 106.0f;
    auto at = [&](float deg, float r, float side, float& px, float& py) {
        const float t = deg * (float)M_PI / 180.0f, ux = sinf(t), uy = -cosf(t);
        px = cx + (r * ux - side * uy) * s; py = cy + (r * uy + side * ux) * s;
    };
    for (int i = 0; i <= 12; i++) {                                 // degradado radial
        const float f = i / 12.0f, r = R0 * (1.0f - 0.62f * f);
        auto mix = [&](int a, int b) { return (uint32_t)(a + (b - a) * f); };
        d.disc(cx, (int)(cy - 0.08f * R0 * f), (int)r, mix(0x06, 0x16) << 16 | mix(0x0b, 0x28) << 8 | mix(0x14, 0x3a));
    }
    const int bw = (int)(8 * s) + 1;                                // sectores de cenida en el bisel: babor 300-340, estribor 20-60
    d.arc(cx, cy, (int)(99 * s), bw, 0xD9413A, 210, 250);
    d.arc(cx, cy, (int)(99 * s), bw, 0x3FA65A, 290, 330);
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
        const bool fuerte = g % 90 == 0;                            // proa, traves y popa
        if (!fuerte && R0 < 56) continue;
        float px, py;
        at((float)g, fuerte ? 74.0f : 77.0f, 0, px, py);
        const lv_font_t* f = fuerte ? fl : fn;
        d.text((int)px, (int)py - lineH(f) / 2, std::to_string(g > 180 ? 360 - g : g), f, fuerte ? 0xf1f5f9 : 0x94a3b8, CENTER);
    }
    // el barco visto desde arriba, proa arriba
    const float hw = 12, hl = 34;
    const float xs[8] = {0, 0.80f, 1.0f, 0.92f, -0.92f, -1.0f, -0.80f, 0}, ys[8] = {-1.0f, -0.45f, 0.15f, 1.0f, 1.0f, 0.15f, -0.45f, -1.0f};
    for (int i = 0; i < 7; i++) d.line(cx + xs[i] * hw * s, cy + ys[i] * hl * s, cx + xs[i + 1] * hw * s, cy + ys[i + 1] * hl * s, R0 > 70 ? 2 : 1, 0x94a3b8);
    // si las dos agujas van juntas, cada letra se aparta hacia su lado para no pisarse
    const bool close = w.app && w.truAngle && std::fabs(wrap180(w.awa - w.twa)) < 30;
    const float side = close ? 9.0f * (wrap180(w.twa - w.awa) >= 0 ? 1 : -1) : 0;
    auto needle = [&](double ang, uint32_t light, uint32_t dark, float half, const char* mark, float off) {
        const float g = (float)ang;                                 // del borde (de donde viene) hacia el barco, en dos tonos
        float a0, b0, a1, b1, a2, b2;
        at(g, 100, -half, a0, b0); at(g, 52, 0, a1, b1); at(g, 100, 0, a2, b2);
        d.tri(a0, b0, a1, b1, a2, b2, light);
        at(g, 100, 0, a0, b0); at(g, 52, 0, a1, b1); at(g, 100, half, a2, b2);
        d.tri(a0, b0, a1, b1, a2, b2, dark);
        const lv_font_t* f = R0 > 110 ? &app_bold_22 : R0 > 70 ? &app_bold_18 : &app_bold_14;
        at(g, 42, off, a0, b0);
        d.text((int)a0, (int)b0 - lineH(f) / 2, mark, f, light, CENTER);
    };
    if (w.truAngle) needle(w.twa, 0x7dd3fc, 0x0284c7, 5, "R", side);
    if (w.app) needle(w.awa, 0xFFB86B, 0xE8741A, 6.5f, "A", -side);
}

static void pWind(const D& d, const Ctx& c, std::string& title, std::string& right) {
    const WindNow w = windNow(c);
    title = "WIND";
    right = w.src;
    // datos: AWA, AWS, TWA, TWS (con Beaufort) y TWD
    struct Item { const char* k; std::string v; uint32_t c; std::string sub; };
    std::vector<Item> it;
    it.push_back({"AWA", w.app ? fmt("%.0f\xC2\xB0%s", std::fabs(w.awa), w.awa < 0 ? " P" : " S") : std::string("--"), 0xFF9F43, ""});
    it.push_back({"AWS kn", w.app ? fmt("%.1f", w.aws) : std::string("--"), col::TEXT, ""});
    it.push_back({"TWA", w.truAngle ? fmt("%.0f\xC2\xB0%s", std::fabs(w.twa), w.twa < 0 ? " P" : " S") : std::string("--"), 0x4DA3FF, ""});
    it.push_back({"TWS kn", w.tru ? fmt("%.1f", w.tws) : std::string("--"), w.inet ? col::AMBER : col::TEXT, w.tru ? fmt("F%d", plotter::beaufort(w.tws)) : ""});
    it.push_back({"TWD", w.truDir ? fmt("%03.0f\xC2\xB0", wrap360(w.twd)) : std::string("--"), col::TEXT, w.truDir ? cardinal16(w.twd) : ""});
    // rosa centrada y los datos en las esquinas (como COMPASS): aparente arriba, real abajo, la direccion bajo el angulo real
    const int R = std::min(d.w, d.h) / 2 - (SZ == Size::P ? 26 : SZ == Size::S ? 16 : 10);
    rose(d, d.w / 2, d.h / 2, R, w);
    const lv_font_t* f = SZ == Size::S ? F.mono : F.monoL;
    corner(d, false, false, "AWA", it[0].v, f, it[0].c);
    corner(d, true, false, "AWS kn", it[1].v, f, col::TEXT);
    corner(d, false, true, "TWA", it[2].v, f, it[2].c, w.truDir ? "TWD " + it[4].v + " " + it[4].sub : "", col::MUTED);
    corner(d, true, true, "TWS kn", it[3].v, f, it[3].c, it[3].sub);
    if (!w.app && !w.tru) d.text(d.w / 2, d.h - lineH(F.lab), "No wind data (Network tab or tracker)", F.lab, col::MUTED, CENTER);
}

// ================================================================ AIS RADAR
// Como el radar AIS del plotter: norte arriba, nuestra posicion en el centro, tres anillos, blancos con su vector de 6 min
// (rojo = riesgo de abordaje, gris = perdido, amarillo = ayuda a la navegacion). Blancos de la red propia (con CPA calculado
// aqui) y los que oye el tracker (modo AIS); el alcance se ajusta solo a los mas cercanos
struct RTgt { uint32_t mmsi = 0; std::string name; double nm = 0, brg = 0; float sog = -1, cog = -1, cpa = -1, tcpa = -1;
              int hdg = -1; bool danger = false, lost = false, aton = false, sar = false; };
static std::vector<RTgt> aisTargets(const Ctx& c) {
    std::vector<RTgt> v;
    if (c.lanAis) {
        int idx[plotter::AisTargets::kMax];
        const int n = c.lanAis->sorted(idx, plotter::AisTargets::kMax);
        for (int i = 0; i < n; i++) {
            const plotter::AisTarget& t = c.lanAis->at(idx[i]);
            if (!t.hasRange) continue;
            RTgt r; r.mmsi = t.mmsi; r.name = t.name[0] ? t.name : std::to_string(t.mmsi);
            r.nm = t.rangeNm; r.brg = t.bearing;
            if (t.hasSog) r.sog = (float)t.sogKn;
            if (t.hasCog) r.cog = (float)t.cogDeg;
            if (t.hasHeading && t.heading < 360) r.hdg = t.heading;
            if (t.hasCpa) { r.cpa = (float)t.cpaNm; r.tcpa = (float)t.tcpaMin; }
            r.danger = t.dangerous && !t.silenced; r.lost = t.lost;
            r.aton = t.kind == plotter::AisKind::Aton; r.sar = t.kind == plotter::AisKind::SarAircraft;
            v.push_back(r);
        }
    }
    for (const proto::Vessel& x : c.m->ais) {
        if (x.nm < 0 || x.brg < 0) continue;
        bool dup = false;
        for (const RTgt& r : v) if (r.mmsi == x.mmsi) { dup = true; break; }
        if (dup) continue;
        RTgt r; r.mmsi = x.mmsi; r.name = !x.name.empty() ? x.name : std::to_string(x.mmsi);
        r.nm = x.nm; r.brg = x.brg; r.sog = x.sog; r.cog = x.cog; r.hdg = x.hdg < 360 ? x.hdg : -1;
        r.cpa = x.cpa; r.tcpa = x.tcpa; r.danger = x.danger; r.lost = x.age > 360;
        r.aton = x.cl == "N"; r.sar = x.cl == "R";
        v.push_back(r);
    }
    std::stable_sort(v.begin(), v.end(), [](const RTgt& a, const RTgt& b) {      // los peligrosos primero, luego por distancia
        if (a.danger != b.danger) return a.danger;
        return a.danger ? a.tcpa < b.tcpa : a.nm < b.nm;
    });
    return v;
}
int aisCount(const Ctx& c) { return (int)aisTargets(c).size(); }

static uint32_t tgtColor(const RTgt& t) { return t.danger ? 0xF87171 : t.lost ? 0x64748B : t.aton ? 0xF2D43D : t.sar ? 0xFFB347 : 0x28B5E1; }
static std::string nmText(double nm) { return nm < 9.95 ? fmt("%.2f", nm) : fmt("%.1f", nm); }

// Esfera del radar: como la de COMPASS, pero con los grados dentro de una corona oscura estrecha (de 88 a 106, en unidades de 106 =
// radio) para dejar libre el interior, que es la zona del radar
static void radarBezel(const D& d, int cx, int cy, int R0) {
    const float s = R0 / 106.0f;
    auto at = [&](float deg, float r, float& px, float& py) {
        const float t = deg * (float)M_PI / 180.0f;
        px = cx + r * sinf(t) * s; py = cy - r * cosf(t) * s;
    };
    for (int i = 0; i <= 12; i++) {                                 // degradado radial
        const float f = i / 12.0f, r = R0 * (1.0f - 0.62f * f);
        auto mix = [&](int a, int b) { return (uint32_t)(a + (b - a) * f); };
        d.disc(cx, (int)(cy - 0.08f * R0 * f), (int)r, mix(0x06, 0x16) << 16 | mix(0x0b, 0x28) << 8 | mix(0x14, 0x3a));
    }
    d.arc(cx, cy, (int)(97 * s), (int)(18 * s) + 1, 0x070d17);    // corona estrecha
    d.arc(cx, cy, R0, 2, 0x334155);
    d.arc(cx, cy, (int)(88 * s), 1, 0x2a3a4f);
    for (int g = 0; g < 360; g += 5) {
        const bool mayor = g % 30 == 0, media = g % 10 == 0;
        if (mayor) continue;                                        // cada 30 grados ya va el numero
        float x0, y0, x1, y1;
        at((float)g, mayor ? 101.5f : media ? 102.5f : 103.5f, x0, y0); at((float)g, 105.5f, x1, y1);
        d.line(x0, y0, x1, y1, mayor ? (R0 > 70 ? 2 : 1) + (R0 > 130) : 1, mayor ? 0xe2e8f0 : media ? 0x94a3b8 : 0x475569);
    }
    const lv_font_t* fl = &app_bold_14;
    const lv_font_t* fn = R0 > 130 ? &app_cond_14 : &app_cond_13;
    for (int g = 0; g < 360; g += 30) {
        static const char* card[] = {"N", "E", "S", "W"};
        const bool letra = g % 90 == 0;
        if (!letra && R0 < 56) continue;
        float px, py;
        at((float)g, 94.5f, px, py);
        const lv_font_t* f = letra ? fl : fn;
        d.text((int)px, (int)py - lineH(f) / 2, letra ? std::string(card[g / 90]) : std::to_string(g), f,
               g == 0 ? 0xf87171 : letra ? 0xf1f5f9 : 0x94a3b8, CENTER);
    }
    const int h = (int)(5 * s) + 1;                                 // nosotros, en el centro
    d.disc(cx, cy, h + 2, 0x0f172a);
    d.arc(cx, cy, h + 2, 2, 0x7dd3fc);
    d.disc(cx, cy, h - 1, 0x7dd3fc);
}

static void pRadar(const D& d, const Ctx& c, std::string& title, std::string& right) {
    const std::vector<RTgt> v = aisTargets(c);
    int danger = 0;
    for (const RTgt& t : v) danger += t.danger;
    title = "AIS RADAR";
    right = danger ? fmt("%d RISK", danger) : fmt("%d", (int)v.size());
    // alcance: los 6 mas cercanos y todos los peligrosos
    double far = 0;
    std::vector<double> ds;
    for (const RTgt& t : v) { ds.push_back(t.nm); if (t.danger) far = std::max(far, t.nm); }
    std::sort(ds.begin(), ds.end());
    if (!ds.empty()) far = std::max(far, ds[std::min<size_t>(5, ds.size() - 1)]);
    const double range = radarRange(far);

    if (c.sub == 1 && SZ == Size::P) {                              // lista en dos lineas: nombre y distancia, demora y CPA debajo
        const int rh = lineH(F.bold) + lineH(F.lab) + 10;
        int y = 0, i = 0;
        for (const RTgt& t : v) {
            if (y + rh > d.h) break;
            const uint32_t cc = tgtColor(t);
            d.fill(0, y, d.w, rh - 6, t.danger ? 0x3A1416 : col::CARD, 8);
            const std::string dist = nmText(t.nm) + " nm";
            d.text(10, y + 4, std::to_string(++i), F.bold, cc);
            d.text(10 + textW("00", F.bold) + 8, y + 4, t.name, F.bold, t.lost ? col::MUTED : col::TEXT, LEFT,
                   d.w - 40 - textW("00", F.bold) - textW(dist.c_str(), F.bold));
            d.text(d.w - 10, y + 4, dist, F.bold, col::TEXT, RIGHT);
            const int y2 = y + 4 + lineH(F.bold);
            d.text(10 + textW("00", F.bold) + 8, y2, fmt("BRG %03.0f\xC2\xB0", t.brg) + (t.sog >= 0 ? fmt("  \xC2\xB7  %.1f kn", t.sog) : std::string("")) + (t.lost ? "  \xC2\xB7  LOST" : ""), F.lab, col::MUTED);
            if (t.cpa >= 0 && t.tcpa >= 0) d.text(d.w - 10, y2, fmt("CPA %.2f  \xC2\xB7  TCPA %.0f min", t.cpa, t.tcpa), F.lab, t.danger ? 0xF87171 : col::MUTED, RIGHT);
            y += rh;
        }
        if (v.empty()) d.text(d.w / 2, d.h / 2 - lineH(F.lab) / 2, "No AIS targets", F.lab, col::MUTED, CENTER);
        return;
    }
    if (c.sub == 1) {                                               // lista: n.º, nombre, distancia, demora, CPA / TCPA
        const lv_font_t* f = SZ == Size::S ? F.lab : F.mono;
        const int rh = lineH(f) + (SZ == Size::S ? 2 : 6);
        const int xn = textW("00", f) + 6, wd = textW("00.00 000", f), wc = textW("0.00/00m", f);
        const bool wide = d.w - xn - wd - wc - 24 >= textW("MMMMMMMM", f);
        const int xc = d.w - wc, xd = (wide ? xc - 12 : d.w) - wd;
        d.text(xn, 0, "TARGET", F.lab, col::MUTED); d.text(xd, 0, "NM  BRG", F.lab, col::MUTED);
        if (wide) d.text(xc, 0, "CPA / TCPA", F.lab, col::MUTED);
        int y = lineH(F.lab) + 2, i = 0;
        for (const RTgt& t : v) {
            if (y + rh > d.h) break;
            const uint32_t cc = tgtColor(t);
            if (t.danger) d.fill(0, y - 1, d.w, rh, 0x3A1416, 4);
            d.text(0, y, std::to_string(++i), f, cc);
            d.text(xn, y, t.name, f, t.lost ? col::MUTED : col::TEXT, LEFT, xd - xn - 6);
            d.text(xd, y, fmt("%s %03.0f", nmText(t.nm).c_str(), t.brg), f, col::TEXT);
            if (wide) d.text(xc, y, t.cpa >= 0 && t.tcpa >= 0 ? fmt("%.2f/%.0fm", t.cpa, t.tcpa) : std::string("--"), f, t.danger ? 0xF87171 : col::MUTED);
            y += rh;
        }
        if (v.empty()) d.text(d.w / 2, d.h / 2 - lineH(F.lab) / 2, "No AIS targets", F.lab, col::MUTED, CENTER);
        return;
    }

    const int R0 = std::min(d.w, d.h) / 2 - (SZ == Size::P ? 26 : SZ == Size::S ? 12 : 10);
    const int cx = d.w / 2, cy = d.h / 2;
    const float s = R0 / 106.0f, rr = 86 * s;                       // radio del alcance (por dentro de la corona)
    radarBezel(d, cx, cy, R0);                                      // norte arriba, los grados en la corona
    for (int i = 1; i <= 3; i++) d.arc(cx, cy, (int)(rr * i / 3), 1, i == 3 ? 0x2F5F88 : 0x1e3a52);
    if (SZ != Size::S) {
        const lv_font_t* f = F.lab;
        for (int i = 1; i <= 2; i++) {
            const float r = rr * i / 3 * 0.7071f;                   // a 135 grados, como en el plotter
            d.text(cx + (int)r + 3, cy + (int)r, fmt("%.3g nm", range * i / 3), f, 0x64748B);
        }
    }
    // vector propio (6 min)
    double sog = -1, cog = 0;
    if (c.store && c.store->get(plotter::Key::Sog, c.now, sog) && c.store->get(plotter::Key::Cog, c.now, cog)) {}
    else if (c.m->gnss.ok) { sog = c.m->gnss.spd / 1.852; cog = c.m->gnss.crs; }
    if (sog > 0.3) {
        const float len = (float)(sog / 10 / range * rr), t = (float)(cog * M_PI / 180);
        d.line(cx, cy, cx + sinf(t) * len, cy - cosf(t) * len, 2, 0xE2E8F0);
    }
    const int ts = SZ == Size::S ? 5 : SZ == Size::P ? 8 : 7;      // medio tamano del blanco
    int shown = 0, i = 0;
    for (const RTgt& t : v) {
        ++i;
        if (t.nm > range) continue;
        shown++;
        const float r = (float)(t.nm / range * rr), b = (float)(t.brg * M_PI / 180);
        const float x = cx + sinf(b) * r, y = cy - cosf(b) * r;
        const uint32_t cc = tgtColor(t);
        if (t.sog > 0.3f && t.cog >= 0 && !t.lost) {                // vector de 6 min
            const float len = t.sog / 10 / (float)range * rr, a = t.cog * (float)M_PI / 180;
            d.line(x, y, x + sinf(a) * len, y - cosf(a) * len, 2, cc);
        }
        if (t.aton) {                                               // ayuda: rombo
            d.tri(x, y - ts, x - ts, y, x + ts, y, cc); d.tri(x, y + ts, x - ts, y, x + ts, y, cc);
        } else if (t.sog > 0.3f || t.hdg >= 0) {                    // buque en marcha: triangulo hacia la proa (o el rumbo)
            const float a = (t.hdg >= 0 ? t.hdg : t.cog) * (float)M_PI / 180, ux = sinf(a), uy = -cosf(a);
            d.tri(x + ux * ts * 1.6f, y + uy * ts * 1.6f, x - ux * ts - uy * ts * 0.9f, y - uy * ts + ux * ts * 0.9f,
                  x - ux * ts + uy * ts * 0.9f, y - uy * ts - ux * ts * 0.9f, cc);
        } else d.disc((int)x, (int)y, ts - 1, cc);                  // parado
        if (t.danger) d.arc((int)x, (int)y, ts + 5, 2, 0xF87171);
        d.text((int)x + ts + 2, (int)y - lineH(F.lab), std::to_string(i), F.lab, cc);
    }
    // esquinas: blancos, alcance, el mas importante (peligroso o el mas cercano) con su CPA
    const lv_font_t* f = SZ == Size::S ? F.mono : F.monoL;
    corner(d, false, false, "TARGETS", std::to_string((int)v.size()), f, danger ? 0xF87171 : col::TEXT,
           danger ? fmt("%d RISK", danger) : fmt("%d shown", shown), danger ? 0xF87171 : col::MUTED);
    corner(d, true, false, "RANGE NM", fmt("%g", range), f, col::TEXT, SZ == Size::S ? "" : "N UP \xC2\xB7 6 MIN");
    if (!v.empty()) {
        const RTgt& t = v[0];
        std::string nm = t.name.size() > (SZ == Size::S ? 9u : 14u) ? t.name.substr(0, SZ == Size::S ? 9 : 14) : t.name;
        corner(d, false, true, ("1 " + nm).c_str(), nmText(t.nm), f, tgtColor(t), fmt("BRG %03.0f\xC2\xB0", t.brg));
        if (t.cpa >= 0 && t.tcpa >= 0) corner(d, true, true, "CPA NM", fmt("%.2f", t.cpa), f, t.danger ? 0xF87171 : col::TEXT, fmt("TCPA %.0f min", t.tcpa),
                                                t.danger ? 0xF87171 : col::MUTED);
    } else d.text(d.w / 2, d.h - lineH(F.lab), "No AIS targets", F.lab, col::MUTED, CENTER);
}

// ================================================================ APRS RADAR
// Como AIS RADAR, con las estaciones APRS oidas con posicion: norte arriba, nosotros en el centro (GNSS del tracker), el
// simbolo de cada estacion con su indicativo y el vector de 6 min de las que se mueven; la ultima oida con un aro verde
struct AStn { const proto::Heard* h; double km, brg; int age; };
static std::vector<AStn> aprsStations(const Ctx& c) {
    std::vector<AStn> v;
    double la, lo;
    if (!ownPos(*c.m, la, lo)) return v;
    for (const proto::Heard& h : c.m->heard) {
        if (!h.hasPos) continue;
        v.push_back({&h, proto::distanceKm(la, lo, h.lat, h.lon), proto::bearingDeg(la, lo, h.lat, h.lon), heardAge(c, h)});
    }
    std::sort(v.begin(), v.end(), [](const AStn& a, const AStn& b) { return a.km < b.km; });
    return v;
}
int aprsCount(const Ctx& c) { return (int)aprsStations(c).size(); }

static void pAprsRadar(const D& d, const Ctx& c, std::string& title, std::string& right) {
    const std::vector<AStn> v = aprsStations(c);
    const int u = c.m->view.u;
    const double k = u == U_IMPERIAL ? 0.621371 : u == U_NAUTICAL ? 0.539957 : 1.0;      // km -> unidad
    const char* un = u == U_IMPERIAL ? "mi" : u == U_NAUTICAL ? "nm" : "km";
    title = "APRS RADAR";
    right = std::to_string((int)v.size());
    int last = -1;                                                  // la ultima oida
    for (size_t i = 0; i < v.size(); i++) if (last < 0 || v[i].age < v[last].age) last = (int)i;

    if (c.sub == 1) {                                               // lista por distancia: indicativo, distancia, demora, hace
        const lv_font_t* f = SZ == Size::S ? F.lab : F.mono;
        const int sym = SZ == Size::S ? 14 : SZ == Size::P ? 26 : 20, rh = std::max(lineH(f), sym) + (SZ == Size::S ? 3 : 6);
        int y = 0;
        for (size_t i = 0; i < v.size(); i++) {
            if (y + rh > d.h) break;
            const proto::Heard& h = *v[i].h;
            if ((int)i == last) d.fill(0, y, d.w, rh - 2, col::CARD, 4);
            symbol(d, 2, y + (rh - 2 - sym) / 2, sym, h.symTable(), h.symCode());
            const int ty = y + (rh - 2 - lineH(f)) / 2;
            const std::string r = dist(v[i].km, u) + fmt(" %03.0f\xC2\xB0", v[i].brg) + (SZ == Size::S ? "" : "  " + age(v[i].age));
            d.text(d.w - 2, ty, r, f, col::TEXT, RIGHT);
            d.text(sym + 8, ty, h.call, f, (int)i == last ? col::GREEN : col::TEXT, LEFT, d.w - sym - 14 - textW(r.c_str(), f));
            y += rh;
        }
        if (v.empty()) d.text(d.w / 2, d.h / 2 - lineH(F.lab) / 2, "No stations with position", F.lab, col::MUTED, CENTER);
        return;
    }

    double far = 0;
    if (!v.empty()) {                                               // tres cuartas partes de las estaciones (las mas cercanas):
        const size_t n = v.size() <= 3 ? v.size() : (v.size() * 3 + 3) / 4;   // una muy lejana no las amontona en el centro
        far = v[std::min(n, (size_t)6) - 1].km * k;
    }
    const double range = aprsRange(far), rangeKm = range / k;
    const int R0 = std::min(d.w, d.h) / 2 - (SZ == Size::P ? 26 : SZ == Size::S ? 12 : 10);
    const int cx = d.w / 2, cy = d.h / 2;
    const float s = R0 / 106.0f, rr = 86 * s;
    radarBezel(d, cx, cy, R0);
    for (int i = 1; i <= 3; i++) d.arc(cx, cy, (int)(rr * i / 3), 1, i == 3 ? 0x2F5F88 : 0x1e3a52);
    if (SZ != Size::S)
        for (int i = 1; i <= 2; i++) {
            const float r = rr * i / 3 * 0.7071f;
            d.text(cx + (int)r + 3, cy + (int)r, fmt("%.3g %s", range * i / 3, un), F.lab, 0x64748B);
        }
    if (c.m->gnss.ok && c.m->gnss.spd > 3) {                        // nuestro vector de 6 min
        const float len = (float)(c.m->gnss.spd / 10 / rangeKm * rr), t = c.m->gnss.crs * (float)M_PI / 180;
        d.line(cx, cy, cx + sinf(t) * len, cy - cosf(t) * len, 2, 0xE2E8F0);
    }
    const int sym = SZ == Size::S ? 14 : SZ == Size::P ? 24 : 18;
    for (int i = (int)v.size() - 1; i >= 0; i--) {                  // de lejos a cerca: las cercanas encima
        if (v[i].km > rangeKm) continue;
        const proto::Heard& h = *v[i].h;
        const float r = (float)(v[i].km / rangeKm * rr), b = (float)(v[i].brg * M_PI / 180);
        const float x = cx + sinf(b) * r, y = cy - cosf(b) * r;
        if (h.spd > 3 && v[i].age < 1800) {
            const float len = (float)(h.spd / 10.0 / rangeKm * rr), a = h.crs * (float)M_PI / 180;
            d.line(x, y, x + sinf(a) * len, y - cosf(a) * len, 2, 0x28B5E1);
        }
        if (i == last) d.arc((int)x, (int)y, sym / 2 + 4, 2, col::GREEN);
        symbol(d, (int)x - sym / 2, (int)y - sym / 2, sym, h.symTable(), h.symCode());
        if (SZ != Size::S || i < 4)
            d.text((int)x + sym / 2 + 2, (int)y - lineH(F.lab) / 2, h.call, F.lab, v[i].age > 3600 ? 0x64748B : col::TEXT);
    }
    const lv_font_t* f = SZ == Size::S ? F.mono : F.monoL;
    int shown = 0;
    for (const AStn& a : v) shown += a.km <= rangeKm;
    corner(d, false, false, "STATIONS", std::to_string((int)v.size()), f, col::TEXT, fmt("%d shown", shown));
    corner(d, true, false, (std::string("RANGE ") + (u == U_IMPERIAL ? "MI" : u == U_NAUTICAL ? "NM" : "KM")).c_str(), fmt("%g", range), f, col::TEXT,
           SZ == Size::S ? "" : "N UP \xC2\xB7 6 MIN");
    if (!v.empty()) {
        const AStn& n = v[0];
        corner(d, false, true, "NEAREST", dist(n.km, u), f, col::CYAN, n.h->call + fmt(" %03.0f\xC2\xB0", n.brg));
        const AStn& l = v[last];
        corner(d, true, true, "LAST", age(l.age), f, col::GREEN, l.h->call);
    } else {
        double la, lo;
        d.text(d.w / 2, d.h - lineH(F.lab), ownPos(*c.m, la, lo) ? "No stations with position" : "No own position (tracker GNSS)", F.lab, col::MUTED, CENTER);
    }
}

// ================================================================ GM (GROUP)
// Monitor de grupo (como el GM de Yaesu) con la vigilancia de grupo del tracker: radar con los miembros numerados (verde =
// en alcance, rojo hueco = fuera, gris = aun sin saber) y lista con estado, distancia y demora o cuanto hace que se oyeron.
// OK abre las acciones (GO TO, ping, mensajes rapidos a uno o a todos los que estan en alcance)
static uint32_t gmColor(int st) { return st == 1 ? col::GREEN : st == 2 ? 0xF87171 : 0x64748B; }
static const char* gmState(int st) { return st == 1 ? "IN" : st == 2 ? "OUT" : ".."; }

static void pGm(const D& d, const Ctx& c, std::string& title, std::string& right) {
    const proto::View& v = c.m->view;
    title = "GM";
    int in = 0;
    for (const proto::GroupMember& g : v.gm) in += g.state == 1;
    right = fmt("%d/%d", in, (int)v.gm.size());
    if (!v.group || v.gm.empty()) {
        const int y = d.h / 2 - lineH(F.txt);
        d.text(d.w / 2, y, v.group ? "No callsigns in the group" : "Group watch is off", F.txt, col::MUTED, CENTER);
        d.text(d.w / 2, y + lineH(F.txt) + 4, "Tracker WebUI > Station > Group watch", F.lab, col::MUTED, CENTER);
        return;
    }
    const int u = v.u;
    const double k = u == U_IMPERIAL ? 0.621371 : u == U_NAUTICAL ? 0.539957 : 1.0;
    const char* un = u == U_IMPERIAL ? "mi" : u == U_NAUTICAL ? "nm" : "km";
    double la = 0, lo = 0;
    const bool me = ownPos(*c.m, la, lo);
    const int ageAdd = (int)((c.now - v.atMs) / 1000);
    auto ageOf = [&](const proto::GroupMember& g) { return g.age < 0 ? -1 : g.age + ageAdd; };
    auto where = [&](const proto::GroupMember& g, double& km, double& brg) {
        if (!me || !g.hasPos) return false;
        km = proto::distanceKm(la, lo, g.lat, g.lon); brg = proto::bearingDeg(la, lo, g.lat, g.lon);
        return true;
    };
    auto info = [&](const proto::GroupMember& g) {                  // distancia y demora, o hace cuanto se oyo
        double km, brg;
        if (where(g, km, brg)) return dist(km, u) + fmt(" %03.0f\xC2\xB0", brg);
        const int a = ageOf(g);
        return a >= 0 ? age(a) + " ago" : std::string("not heard");
    };

    if (c.sub == 1) {                                               // lista del grupo
        const bool two = SZ == Size::P;
        const lv_font_t* f = SZ == Size::S ? F.lab : two ? F.bold : F.mono;
        const int rh = two ? lineH(F.bold) + lineH(F.lab) + 10 : lineH(f) + (SZ == Size::S ? 4 : 8);
        int y = 0;
        for (size_t i = 0; i < v.gm.size() && y + rh <= d.h; i++) {
            const proto::GroupMember& g = v.gm[i];
            const uint32_t cc = gmColor(g.state);
            d.fill(0, y, d.w, rh - 4, col::CARD, 6);
            d.fill(0, y, 5, rh - 4, cc, 2);
            const int ty = two ? y + 4 : y + (rh - 4 - lineH(f)) / 2;
            d.text(12, ty, std::to_string(i + 1), f, cc);
            const int xs = d.w - 8 - textW("OUT", f);
            d.text(d.w - 8, ty, gmState(g.state), f, cc, RIGHT);
            const int xc = 12 + textW("0", f) + 10;
            if (two) {
                d.text(xc, ty, g.addr(), f, col::TEXT, LEFT, xs - xc - 8);
                const int a = ageOf(g);
                d.text(xc, ty + lineH(F.bold), info(g) + (a >= 0 && g.hasPos ? "  \xC2\xB7  " + age(a) + " ago" : std::string("")), F.lab, col::MUTED);
            } else {
                const std::string r = info(g);
                const int xr = xs - 10 - textW(r.c_str(), f);
                d.text(xr, ty, r, f, col::TEXT);
                d.text(xc, ty, g.addr(), f, col::TEXT, LEFT, xr - xc - 8);
            }
            y += rh;
        }
        std::string foot = fmt("OUT after %d min", v.gto);
        if (v.gmx > 0) foot += fmt(" \xC2\xB7 max %s", dist(v.gmx, u).c_str());
        if (v.gpo >= 60) foot += fmt(" \xC2\xB7 ping %d s", v.gpo);
        d.text(0, d.h - lineH(F.lab), foot, F.lab, col::MUTED);
        return;
    }

    // radar con todos los miembros que tienen posicion
    double far = 0;
    for (const proto::GroupMember& g : v.gm) { double km, b; if (where(g, km, b)) far = std::max(far, km * k); }
    const double range = aprsRange(far), rangeKm = range / k;
    const int R0 = std::min(d.w, d.h) / 2 - (SZ == Size::P ? 26 : SZ == Size::S ? 12 : 10);
    const int cx = d.w / 2, cy = d.h / 2;
    const float s = R0 / 106.0f, rr = 86 * s;
    radarBezel(d, cx, cy, R0);
    for (int i = 1; i <= 3; i++) d.arc(cx, cy, (int)(rr * i / 3), 1, i == 3 ? 0x2F5F88 : 0x1e3a52);
    if (v.gmx > 0 && v.gmx <= rangeKm) d.arc(cx, cy, (int)(v.gmx / rangeKm * rr), 2, 0x7F1D1D);   // distancia maxima del grupo
    if (SZ != Size::S)
        for (int i = 1; i <= 2; i++) {
            const float r = rr * i / 3 * 0.7071f;
            d.text(cx + (int)r + 3, cy + (int)r, fmt("%.3g %s", range * i / 3, un), F.lab, 0x64748B);
        }
    const int ts = SZ == Size::S ? 7 : SZ == Size::P ? 13 : 11;
    const lv_font_t* nf = SZ == Size::S ? F.lab : F.bold;
    for (size_t i = 0; i < v.gm.size(); i++) {
        const proto::GroupMember& g = v.gm[i];
        double km, brg;
        if (!where(g, km, brg)) continue;
        const bool outside = km > rangeKm;
        const float r = (float)(outside ? rr : km / rangeKm * rr), b = (float)(brg * M_PI / 180);
        const float x = cx + sinf(b) * r, y = cy - cosf(b) * r;
        const uint32_t cc = gmColor(g.state);
        if (g.state == 1 && !outside) d.disc((int)x, (int)y, ts, cc);
        else { d.disc((int)x, (int)y, ts, col::SCREEN); d.arc((int)x, (int)y, ts, 2, cc); }
        d.text((int)x, (int)y - lineH(nf) / 2, std::to_string(i + 1), nf, g.state == 1 && !outside ? 0x0B1A12 : cc, CENTER);
        if (SZ != Size::S) d.text((int)x + ts + 3, (int)y - lineH(F.lab) / 2, g.addr(), F.lab, col::TEXT);
    }
    const lv_font_t* f = SZ == Size::S ? F.mono : F.monoL;
    corner(d, false, false, "IN RANGE", fmt("%d/%d", in, (int)v.gm.size()), f, in == (int)v.gm.size() ? col::GREEN : col::AMBER,
           SZ == Size::S ? std::string("") : fmt("OUT %d min", v.gto));
    corner(d, true, false, (std::string("RANGE ") + (u == U_IMPERIAL ? "MI" : u == U_NAUTICAL ? "NM" : "KM")).c_str(), fmt("%g", range), f, col::TEXT,
           v.gmx > 0 && SZ != Size::S ? "max " + dist(v.gmx, u) : std::string(""));
    int best = -1;                                                  // el mas cercano con posicion
    double bestKm = 1e9, bestBrg = 0;
    for (size_t i = 0; i < v.gm.size(); i++) { double km, b; if (where(v.gm[i], km, b) && km < bestKm) { bestKm = km; bestBrg = b; best = (int)i; } }
    if (best >= 0) corner(d, false, true, fmt("%d %s", best + 1, v.gm[best].addr().c_str()).c_str(), dist(bestKm, u), f, gmColor(v.gm[best].state),
                          fmt("BRG %03.0f\xC2\xB0", bestBrg));
    int out = 0;
    for (const proto::GroupMember& g : v.gm) out += g.state == 2;
    corner(d, true, true, "OUT", std::to_string(out), f, out ? 0xF87171 : col::MUTED, SZ == Size::S ? "" : "OK: actions");
    if (!me) d.text(d.w / 2, d.h - lineH(F.lab), "No own position (tracker GNSS)", F.lab, col::MUTED, CENTER);
}

// ================================================================ texto partido en lineas
static std::vector<std::string> wrapLines(const std::string& text, const lv_font_t* f, int w) {
    std::vector<std::string> out;
    std::string line, word;
    auto flushWord = [&]() {
        if (word.empty()) return;
        std::string t = line.empty() ? word : line + " " + word;
        if (textW(t.c_str(), f) <= w) line = t;
        else {
            if (!line.empty()) out.push_back(line);
            while (textW(word.c_str(), f) > w && word.size() > 1) {   // palabra mas larga que la linea: se corta
                size_t k = word.size() - 1;
                while (k > 1 && textW(word.substr(0, k).c_str(), f) > w) k--;
                out.push_back(word.substr(0, k));
                word = word.substr(k);
            }
            line = word;
        }
        word.clear();
    };
    for (char ch : text) {
        if (ch == '\n') { flushWord(); out.push_back(line); line.clear(); }
        else if (ch == ' ') flushWord();
        else word += ch;
    }
    flushWord();
    if (!line.empty()) out.push_back(line);
    return out;
}

// ================================================================ SATELLITE
// Vista 0: cielo con el satelite (corona con los grados, anillos de 30 y 60 grados) y en las esquinas elevacion, acimut,
// distancia y la cuenta hasta AOS / LOS. Vista 1: lo recibido del satelite (telemetria y paquetes del receptor satrx)
// ---- tramas enteras del satelite (satfr) y su telemetria (src/satdec.*): lista (vista 2) y una trama (vista 3)
static int sfIndex = 0, sfScroll = 0, sfPerPage = 1, sfTotal = 0;
void satFrameOpen(int index) { sfIndex = index; sfScroll = 0; }
static int sfRowH() { return lineH(F.mono) + lineH(F.lab) + 6; }
static int sfHead() { return lineH(F.lab) + 4; }
int satFrameRowAt(const Ctx& c, int y) {
    y -= sfHead();
    if (y < 0) return -1;
    const int r = y / sfRowH();
    return r < (int)c.m->satFrames.size() ? r : -1;
}
static const proto::SatFrame* sfAt(const Ctx& c, int i) {          // 0 = la mas nueva
    const std::vector<proto::SatFrame>& v = c.m->satFrames;
    return i >= 0 && i < (int)v.size() ? &v[v.size() - 1 - i] : nullptr;
}
static std::string sfWhen(const proto::SatFrame& f) {
    if (!f.t) return fmt("#%u", (unsigned)f.n);
    return fmt("%02d:%02d:%02dZ", (int)(f.t / 3600 % 24), (int)(f.t / 60 % 60), (int)(f.t % 60));
}
static std::string sfField(const satdec::Result& r, const char* n) {
    for (const satdec::Field& f : r.fields) if (f.name == n) return f.value;
    return "";
}
static void pSatFrames(const D& d, const Ctx& c) {
    const std::vector<proto::SatFrame>& v = c.m->satFrames;
    d.text(0, 0, fmt("%d frames", (int)v.size()) + (c.m->satFrLast > (v.empty() ? 0 : v.back().n) ? "  (loading)" : ""), F.lab, col::MUTED);
    d.text(d.w, 0, "tap: open", F.lab, col::MUTED, RIGHT);
    if (v.empty()) {
        d.text(d.w / 2, d.h / 2 - lineH(F.txt), "No frames yet", F.txt, col::MUTED, CENTER);
        d.text(d.w / 2, d.h / 2 + 4, "Whole frames arrive with the receiver on (FSK / LoRa)", F.lab, col::MUTED, CENTER, d.w);
        return;
    }
    const int rh = sfRowH();
    int y = sfHead();
    for (int i = 0; i < (int)v.size() && y + rh <= d.h; i++, y += rh) {
        const proto::SatFrame& f = *sfAt(c, i);
        const satdec::Result r = satdec::decode(f.k, f.sat, f.d.data(), f.d.size());
        const uint32_t cc = r.known ? col::GREEN : r.decoder.rfind("AX.25", 0) == 0 ? col::CYAN : col::AMBER;
        d.fill(0, y, 5, rh - 5, cc, 2);
        const std::string from = sfField(r, "From");
        const std::string who = !from.empty() ? from + " > " + sfField(r, "To") : f.k;
        const int ww = d.text(10, y, sfWhen(f), F.mono, col::MUTED);
        d.text(18 + ww, y, who, F.mono, col::TEXT, LEFT, d.w - 18 - ww - textW("-120 dBm", F.lab) - 6);
        d.text(d.w, y + (lineH(F.mono) - lineH(F.lab)) / 2, fmt("%d dBm", f.rssi), F.lab, col::MUTED, RIGHT);
        std::string sub = r.decoder + "  " + sfField(r, "Length") + " B";
        if (!r.text.empty()) sub += "  " + r.text;
        d.text(10, y + lineH(F.mono), sub, F.lab, r.known ? col::GREEN : col::MUTED, LEFT, d.w - 10);
    }
}
static void pSatFrame(const D& d, const Ctx& c) {
    const proto::SatFrame* fp = sfAt(c, sfIndex);
    if (!fp) { sfIndex = 0; fp = sfAt(c, 0); }
    if (!fp) { pSatFrames(d, c); return; }
    const proto::SatFrame& f = *fp;
    const satdec::Result r = satdec::decode(f.k, f.sat, f.d.data(), f.d.size());
    int y = 0;
    d.text(0, y, sfWhen(f) + "  " + f.k, F.mono, col::CYAN);
    std::string lvl = fmt("%d dBm", f.rssi) + (f.k == "LoRa" ? fmt("  SNR %d", f.snr) : std::string(""));
    d.text(d.w, y + (lineH(F.mono) - lineH(F.lab)) / 2, lvl, F.lab, col::MUTED, RIGHT);
    y += lineH(F.mono);
    d.text(0, y, r.decoder + (f.f ? fmt("  %.4f MHz", f.f / 1e6) : std::string("")) + (f.sat ? fmt("  NORAD %u", (unsigned)f.sat) : std::string("")),
           F.lab, r.known ? col::GREEN : col::MUTED, LEFT, d.w);
    y += lineH(F.lab) + 4;
    // lineas: campos, texto y volcado hexadecimal, por paginas
    struct L { std::string a, b; uint32_t c; const lv_font_t* f; };
    std::vector<L> ls;
    const lv_font_t* mf = SZ == Size::S ? F.lab : F.mono;
    for (const satdec::Field& x : r.fields) ls.push_back({x.name, x.value + (x.unit.empty() ? "" : " " + x.unit), col::TEXT, F.txt});
    if (!r.text.empty()) for (const std::string& t : wrapLines(r.text, F.txt, d.w - 4)) ls.push_back({"", t, col::GREEN, F.txt});
    const satdec::Ax25 a = satdec::isAx25Kind(f.k) ? satdec::parseAx25(f.d.data(), f.d.size()) : satdec::Ax25{};
    const size_t at = a.ok ? a.infoAt : 0;
    int per = 16;                                                   // bytes por linea: los que quepan
    while (per > 4 && textW((std::string("0000 ") + std::string(per * 3 + 2 + per, '0')).c_str(), mf) > d.w - 4) per -= 2;
    for (const std::string& h : satdec::hexLines(f.d.data() + at, f.d.size() - at, per)) ls.push_back({"", h, col::MUTED, mf});
    const int lh = std::max(lineH(F.txt), lineH(mf));
    const int n = std::max(1, (d.h - y - lineH(F.lab)) / lh);
    if (sfScroll >= (int)ls.size()) sfScroll = 0;
    sfPerPage = n; sfTotal = (int)ls.size();
    const int kw = SZ == Size::S ? 64 : 96;
    for (int i = sfScroll; i < (int)ls.size() && i < sfScroll + n; i++, y += lh) {
        const L& l = ls[i];
        if (!l.a.empty()) { d.text(2, y, l.a, F.lab, col::MUTED); d.text(kw, y, l.b, l.f, l.c, LEFT, d.w - kw); }
        else d.text(2, y, l.b, l.f, l.c, LEFT, d.w - 2);
    }
    const int pages = ((int)ls.size() + n - 1) / n, pg = sfScroll / n + 1;
    d.text(d.w / 2, d.h - lineH(F.lab), pages > 1 ? fmt("%d / %d  -  tap: more", pg, pages) : std::string("tap: back to the list"), F.lab, col::MUTED, CENTER);
}
int satFrameScroll() {
    if (sfScroll + sfPerPage < sfTotal) { sfScroll += sfPerPage; return 1; }
    sfScroll = 0;
    return -1;
}

static void pSat(const D& d, const Ctx& c, std::string& title, std::string& right) {
    const proto::Sat& s = c.m->sat;
    const proto::SatRx& r = c.m->satRx;
    title = s.ok && !s.name.empty() ? s.name : "SATELLITE";
    if (c.sub == 2) { right = "FRAMES"; pSatFrames(d, c); return; }
    if (c.sub == 3) { right = "FRAME"; pSatFrame(d, c); return; }
    const int64_t now = c.ut;
    const bool up = s.ok && s.el > 0;
    right = !s.ok ? "" : up ? "IN VIEW" : s.aos && now && (int64_t)s.aos > now ? "AOS " + duration((int)(s.aos - now)) : "";
    if (c.sub == 1) {                                               // recibido
        const lv_font_t* f = SZ == Size::S ? F.lab : F.mono;
        std::string head = r.on ? fmt("RX %s %.4f MHz  %+d Hz", r.k.c_str(), r.f / 1e6, r.dop) : std::string("Receiver off (OK: tracker menu)");
        d.text(0, 0, head, F.lab, r.on ? col::GREEN : col::MUTED, LEFT, d.w);
        int y = lineH(F.lab) + 2;
        if (r.on) { d.text(0, y, fmt("%d packets  %d dBm  %s", r.n, r.rssi, sMeter(r.rssi).c_str()), F.lab, col::MUTED); y += lineH(F.lab) + 4; }
        if (!c.satUpd.empty() && c.satUpdPhase != 0) {             // archivo de satelites por la WiFi de la pantalla
            d.text(0, y, c.satUpd, F.lab, c.satUpdPhase == 5 ? col::AMBER : c.satUpdPhase == 4 ? col::GREEN : col::CYAN, LEFT, d.w);
            y += lineH(F.lab) + 4;
        }
        if (r.lines.empty()) { d.text(d.w / 2, y + 10, "Nothing received yet", F.txt, col::MUTED, CENTER); return; }
        for (int i = (int)r.lines.size() - 1; i >= 0 && y < d.h; i--) {     // lo mas nuevo arriba
            for (const std::string& ln : wrapLines(r.lines[i], f, d.w - 8)) {
                if (y + lineH(f) > d.h) break;
                d.text(6, y, ln, f, i == (int)r.lines.size() - 1 ? col::TEXT : col::MUTED);
                y += lineH(f);
            }
            d.fill(0, y + 1, d.w, 1, col::LINE);
            y += 4;
        }
        return;
    }
    if (!s.ok) { d.text(d.w / 2, d.h / 2 - lineH(F.txt) / 2, "Waiting for the tracker (SAT mode)", F.txt, col::MUTED, CENTER); return; }
    const int R0 = std::min(d.w, d.h) / 2 - (SZ == Size::P ? 26 : SZ == Size::S ? 12 : 10);
    const int cx = d.w / 2, cy = d.h / 2;
    const float sc = R0 / 106.0f, rr = 86 * sc;
    radarBezel(d, cx, cy, R0);
    for (int e = 30; e <= 60; e += 30) d.arc(cx, cy, (int)(rr * (90 - e) / 90), 1, 0x1e3a52);
    if (SZ != Size::S) { d.text(cx + 3, cy - (int)(rr * 2 / 3) - lineH(F.lab), "30", F.lab, 0x64748B); d.text(cx + 3, cy - (int)(rr / 3) - lineH(F.lab), "60", F.lab, 0x64748B); }
    const float el = s.el < 0 ? 0 : s.el, rad = rr * (90 - el) / 90, a = s.az * (float)M_PI / 180;
    const float x = cx + sinf(a) * rad, y = cy - cosf(a) * rad;
    const int ts = SZ == Size::S ? 6 : SZ == Size::P ? 11 : 9;
    if (up) d.disc((int)x, (int)y, ts + 5, 0x14532D);
    d.disc((int)x, (int)y, ts, up ? col::GREEN : 0x64748B);
    d.line(x - ts - 4, y, x + ts + 4, y, 2, up ? col::GREEN : 0x64748B);   // paneles solares
    const lv_font_t* f = SZ == Size::S ? F.mono : F.monoL;
    corner(d, false, false, "EL", fmt("%.0f\xC2\xB0", s.el), f, up ? col::GREEN : col::MUTED, s.maxEl > 0 ? fmt("max %d\xC2\xB0", s.maxEl) : std::string(""));
    corner(d, true, false, "AZ", fmt("%03.0f\xC2\xB0", s.az), f, col::TEXT, cardinal16(s.az));
    corner(d, false, true, "RANGE", fmt("%.0f km", s.rng), f, col::TEXT, fmt("%+.2f km/s", s.rr));
    std::string cnt = "--", lab = "AOS";
    if (now && s.los && up && (int64_t)s.los > now) { lab = "LOS"; cnt = duration((int)(s.los - now)); }
    else if (now && s.aos && (int64_t)s.aos > now) cnt = duration((int)(s.aos - now));
    corner(d, true, true, lab.c_str(), cnt, f, lab == "LOS" ? col::AMBER : col::CYAN, r.on ? fmt("RX %d pk", r.n) : std::string(""));
}

// ================================================================ DAPNET
static void pDap(const D& d, const Ctx& c, std::string& title, std::string& right) {
    const std::vector<proto::Page>& v = c.m->pages;
    title = "DAPNET";
    right = std::to_string((int)v.size());
    if (v.empty()) { d.text(d.w / 2, d.h / 2 - lineH(F.txt) / 2, "No pages received", F.txt, col::MUTED, CENTER); return; }
    int y = 0;
    for (const proto::Page& p : v) {
        if (y + lineH(F.lab) + lineH(F.txt) > d.h) break;
        const uint32_t cc = p.bad ? col::RED : p.own ? col::AMBER : col::CYAN;
        d.fill(0, y, 4, lineH(F.lab) + lineH(F.txt), cc, 2);
        d.text(10, y, fmt("RIC %u%s", (unsigned)p.ric, p.own ? "  (mine)" : ""), F.lab, cc);
        d.text(d.w, y, age((int)p.age) + (p.rssi ? fmt("  %d dBm", p.rssi) : std::string("")), F.lab, col::MUTED, RIGHT);
        y += lineH(F.lab);
        for (const std::string& ln : wrapLines(p.text, F.txt, d.w - 10)) {
            if (y + lineH(F.txt) > d.h) break;
            d.text(10, y, ln, F.txt, p.bad ? col::MUTED : col::TEXT);
            y += lineH(F.txt);
        }
        y += 6;
    }
}

// ================================================================ MORSE, vista 2: manipulador de la pantalla
static void pKey(const D& d, const Ctx& c, std::string& title, std::string& right) {
    const KeyInfo& k = c.key;
    title = "MORSE KEY";
    right = fmt("%d WPM", k.mode == 0 && k.estWpm ? k.estWpm : k.wpm);
    // arriba: luz de la linea, modo y a donde va
    const int lr = SZ == Size::S ? 9 : 13, ly = lr + 2;
    d.disc(lr + 2, ly, lr, k.down ? (k.remote ? col::RED : col::AMBER) : col::CARD);
    if (!k.down) d.arc(lr + 2, ly, lr, 2, col::MUTED);
    const int tx = 2 * lr + 10;
    d.text(tx, ly - lineH(F.txt) / 2, std::string(cwk::modeName(k.mode)) + (k.swap ? "  SWAP" : ""), F.txt, col::TEXT, LEFT, d.w - tx);
    // estado del envio: al tracker (modo MORSE) o solo el tono local
    std::string st;
    uint32_t sc = col::MUTED;
    const bool rejected = c.m->lastErrorCmd == "k" && !c.m->lastError.empty();
    if (k.remote && rejected) { st = c.m->lastError.substr(c.m->lastError.find(':') == std::string::npos ? 0 : c.m->lastError.find(':') + 2); sc = col::AMBER; }
    else if (k.remote) { st = "Keying the tracker (MORSE mode)"; sc = col::GREEN; }
    else if (!c.m->info.capRkey && c.m->info.ok) st = "Tracker without remote key: sidetone only";
    else st = "Not in MORSE mode: sidetone only";
    int y = ly + lr + 6;
    d.text(0, y, st, F.lab, sc, LEFT, d.w);
    y += lineH(F.lab) + 4;
    // lo manipulado, decodificado; la letra en curso en ambar
    const lv_font_t* f = SZ == Size::S ? F.mono : F.monoL;
    const int bottom = d.h - lineH(F.lab) - 2;
    d.fill(0, y, d.w, bottom - y - 2, col::CARD, 4);
    if (k.sent.empty() && k.pending.empty())
        d.text(d.w / 2, (y + bottom) / 2 - lineH(F.txt) / 2, "Paddle or key ready", F.txt, col::MUTED, CENTER);
    else {
        std::vector<std::string> ls = wrapLines(k.sent, f, d.w - 12);
        if (ls.empty()) ls.push_back("");
        const int n = std::max(1, (bottom - y - 8) / lineH(f));
        const int from = (int)ls.size() > n ? (int)ls.size() - n : 0;
        int yy = y + 4;
        for (int i = from; i < (int)ls.size(); i++, yy += lineH(f)) {
            const bool lastLine = i == (int)ls.size() - 1;
            d.text(6, yy, ls[i], f, lastLine ? col::TEXT : col::MUTED);
            if (lastLine && !k.pending.empty()) {
                lv_point_t sz;
                lv_text_get_size(&sz, ls[i].c_str(), f, 0, 0, LV_COORD_MAX, LV_TEXT_FLAG_NONE);
                d.text(6 + sz.x + 4, yy, k.pending, f, col::AMBER);
            }
        }
    }
    // abajo: patillas y ayuda
    d.text(0, bottom + 2, k.pinDah >= 0 ? fmt("Dot GPIO%d  Dash GPIO%d", k.pinDit, k.pinDah) : fmt("Key GPIO%d", k.pinDit), F.lab, col::MUTED);
    d.text(d.w, bottom + 2, "OK > Key", F.lab, col::MUTED, RIGHT);
}

// ================================================================ MORSE (escucha CW por RF: decodificador del tracker)
static void pCw(const D& d, const Ctx& c, std::string& title, std::string& right) {
    if (c.sub == 1 && c.key.supported && c.key.on) { pKey(d, c, title, right); return; }
    const proto::CwRx& w = c.m->cwrx;
    title = "MORSE";
    right = w.on ? (w.wpm ? fmt("%d WPM", w.wpm) : std::string("RX")) : "";
    // abajo: nivel, SNR, velocidad y frecuencia
    const int bh = SZ == Size::S ? 14 : 20, by = d.h - bh - lineH(F.lab) - 2;
    const float lvl = w.dbm == proto::NA ? 0 : std::max(0.0f, std::min(1.0f, (w.dbm + 130) / 60.0f));
    d.fill(0, by, d.w, bh, col::CARD, 4);
    if (w.on) d.fill(0, by, (int)(d.w * lvl), bh, w.snr >= 10 ? col::GREEN : w.snr >= 4 ? col::AMBER : col::RED, 4);
    d.text(0, by + bh + 2, w.dbm == proto::NA ? std::string("--") : fmt("%.0f dBm  SNR %d dB", w.dbm, w.snr), F.lab, col::MUTED);
    if (w.f) d.text(d.w, by + bh + 2, fmt("%.4f MHz", w.f / 1e6), F.lab, col::CYAN, RIGHT);
    // arriba: el texto decodificado, lo ultimo abajo
    const lv_font_t* f = SZ == Size::S ? F.mono : F.monoL;
    if (w.text.empty()) {
        d.text(d.w / 2, by / 2 - lineH(F.txt), w.on ? "Listening..." : "CW listen off", F.txt, w.on ? col::GREEN : col::MUTED, CENTER);
        if (!w.on) d.text(d.w / 2, by / 2 + 4, "OK > Listen CW: start", F.lab, col::MUTED, CENTER);
        return;
    }
    std::vector<std::string> ls = wrapLines(w.text, f, d.w - 4);
    const int n = std::max(1, (by - 6) / lineH(f));
    const int from = (int)ls.size() > n ? (int)ls.size() - n : 0;
    for (int i = from, y = 0; i < (int)ls.size(); i++, y += lineH(f)) d.text(2, y, ls[i], f, i == (int)ls.size() - 1 ? col::TEXT : col::MUTED);
}

// ================================================================ FM (T-TWR)
static void pFm(const D& d, const Ctx& c, std::string& title, std::string& right) {
    const proto::Fm& f = c.m->fm;
    title = "FM";
    right = f.ptt ? "TX" : f.busy ? "BUSY" : f.scan == 1 ? "SCAN" : "";
    if (!f.ok) { d.text(d.w / 2, d.h / 2 - lineH(F.txt) / 2, "Waiting for the tracker (FM mode)", F.txt, col::MUTED, CENTER); return; }
    const uint32_t fq = f.ptt && f.tx ? f.tx : f.f;
    int y = 0;
    if (f.m && f.n >= 0) { d.text(0, y, fmt("MEM %02d", f.n) + (f.note.empty() ? "" : "  " + f.note), F.lab, col::CYAN, LEFT, d.w); y += lineH(F.lab); }
    d.text(d.w / 2, y, fmt("%.4f", fq / 1e6), F.huge, f.ptt ? col::RED : col::TEXT, CENTER);
    y += lineH(F.huge);
    std::string extra = f.sh ? fmt("%c%.1f MHz", f.sh > 0 ? '+' : '-', f.ofs / 1e6) : std::string("SIMPLEX");
    static const char* const TM[] = {"", "TONE", "TSQL", "DCS", "1750"};
    if (f.tm >= 1 && f.tm <= 2) extra += fmt("  %s %.1f", TM[f.tm], f.t / 10.0);
    else if (f.tm == 3) extra += fmt("  DCS %03d", f.d);
    else if (f.tm == 4) extra += "  1750 Hz";
    extra += f.hp ? "  HIGH" : "  LOW";
    d.text(d.w / 2, y, extra, F.txt, col::MUTED, CENTER, d.w);
    y += lineH(F.txt) + 8;
    // S-metro
    const int sw = d.w * 2 / 3, sh = SZ == Size::S ? 16 : 24;
    sBars(d, (d.w - sw) / 2, y, sw, sh, f.busy ? sUnits(f.rssi) : 0);
    y += sh + 4;
    d.text(d.w / 2, y, f.busy ? sMeter(f.rssi) + fmt("  %d dBm", f.rssi) : fmt("SQL %d", f.sq), F.lab, f.busy ? col::GREEN : col::MUTED, CENTER);
    y += lineH(F.lab) + 6;
    if (f.sat.ok && y + lineH(F.lab) * 2 < d.h) {
        d.text(0, y, fmt("SAT %s  EL %.0f\xC2\xB0  AZ %.0f\xC2\xB0", f.sat.n.c_str(), f.sat.el, f.sat.az), F.lab, f.sat.el > 0 ? col::GREEN : col::MUTED, LEFT, d.w);
        y += lineH(F.lab);
        d.text(0, y, fmt("RX %.4f  dop %+d Hz", f.sat.f / 1e6, f.sat.dop) + (f.sat.up ? fmt("  TX %.4f", f.sat.up / 1e6) : std::string("")), F.lab, col::MUTED, LEFT, d.w);
        y += lineH(F.lab);
    }
    if (f.arts && y + lineH(F.lab) < d.h) d.text(0, y, f.arts == 2 ? "ARTS: in range" : f.arts == 3 ? "ARTS: out of range" : "ARTS: searching", F.lab, f.arts == 2 ? col::GREEN : f.arts == 3 ? col::RED : col::AMBER);
}

// ================================================================ BCAST (radio comercial por I2C)
static void pBcast(const D& d, const Ctx& c, std::string& title, std::string& right) {
    const proto::Bcast& b = c.m->bcast;
    title = "BROADCAST";
    right = !b.ok ? "" : !b.on ? "OFF" : b.mute ? "MUTE" : b.st ? "STEREO" : "MONO";
    if (!b.ok) { d.text(d.w / 2, d.h / 2 - lineH(F.txt) / 2, "No broadcast receiver", F.txt, col::MUTED, CENTER); return; }
    static const char* const BAND[] = {"FM", "MW", "SW", "LW"};
    int y = 0;
    d.text(0, y, (b.band >= 0 && b.band <= 3 ? BAND[b.band] : "") + std::string("  ") + b.chip, F.lab, col::CYAN);
    d.text(d.w, y, fmt("VOL %d", b.vol), F.lab, col::MUTED, RIGHT);
    y += lineH(F.lab);
    const std::string fq = b.band == 0 ? fmt("%.1f", b.f / 1000.0) : fmt("%u", (unsigned)b.f);
    d.text(d.w / 2, y, fq, F.huge, b.on ? col::TEXT : col::MUTED, CENTER);
    d.text(d.w / 2 + textW(fq.c_str(), F.huge) / 2 + 4, y + lineH(F.huge) - lineH(F.lab) - 4, b.band == 0 ? "MHz" : "kHz", F.lab, col::MUTED);
    y += lineH(F.huge);
    if (!b.ps.empty()) { d.text(d.w / 2, y, b.ps, F.boldL, col::AMBER, CENTER, d.w); y += lineH(F.boldL); }
    const int sw = d.w * 2 / 3, sh = SZ == Size::S ? 14 : 20;
    sBars(d, (d.w - sw) / 2, y + 4, sw, sh, b.rssi >= 50 ? 9 : b.rssi / 6);
    y += sh + 8;
    d.text(d.w / 2, y, fmt("%d dBuV  SNR %d", b.rssi, b.snr) + (b.seek ? "  SEEK" : ""), F.lab, col::MUTED, CENTER);
    y += lineH(F.lab) + 6;
    for (const std::string& ln : wrapLines(b.rt, F.txt, d.w)) { if (y + lineH(F.txt) > d.h) break; d.text(d.w / 2, y, ln, F.txt, col::TEXT, CENTER); y += lineH(F.txt); }
}

// ================================================================ SSDV
// Vista 0: la ultima imagen recibida completa (se baja del tracker con ssdvrx y se decodifica aqui). Vista 1: estado
static std::vector<uint16_t> ssdvPx;
static lv_image_dsc_t ssdvDsc;
static int ssdvRev = -1, ssdvFullW = 0, ssdvFullH = 0;
static bool ssdvBad = false;
// la foto de la camara de la 3.5B-C, decodificada una vez por foto
static std::vector<uint16_t> camPx;
static lv_image_dsc_t camDsc;
static uint32_t camShown = 0;
static bool camBad = false;
static void pCamera(const D& d, const Ctx& c) {
    const int foot = lineH(F.lab) + 2;
    if (!c.camJpeg || c.camJpeg->empty()) {
        d.text(d.w / 2, d.h / 2 - lineH(F.txt), "No photo yet", F.txt, col::MUTED, CENTER);
        d.text(d.w / 2, d.h / 2 + 4, c.camText.empty() ? std::string("OK > Camera: take a photo") : c.camText, F.lab, col::MUTED, CENTER, d.w);
        return;
    }
    if (c.camRev != camShown) {
        camShown = c.camRev;
        int w = 0, h = 0, fw = 0, fh = 0;
        camBad = !jpeg565::decodeFit(c.camJpeg->data(), c.camJpeg->size(), d.w, d.h - foot, camPx, w, h, fw, fh);
        if (!camBad) {
            lv_image_cache_drop(&camDsc);
            memset(&camDsc, 0, sizeof camDsc);
            camDsc.header.magic = LV_IMAGE_HEADER_MAGIC;
            camDsc.header.cf = LV_COLOR_FORMAT_RGB565;
            camDsc.header.w = w; camDsc.header.h = h;
            camDsc.header.stride = w * 2;
            camDsc.data_size = (uint32_t)w * h * 2;
            camDsc.data = (const uint8_t*)camPx.data();
        }
    }
    if (camBad) d.text(d.w / 2, d.h / 2 - lineH(F.txt) / 2, "The photo could not be decoded", F.txt, col::RED, CENTER);
    else d.image((d.w - (int)camDsc.header.w) / 2, (d.h - foot - (int)camDsc.header.h) / 2, &camDsc);
    d.text(d.w / 2, d.h - lineH(F.lab), c.camText.empty() ? fmt("Photo %u bytes", (unsigned)c.camJpeg->size()) : c.camText, F.lab, col::MUTED, CENTER, d.w);
}

static void pSsdv(const D& d, const Ctx& c, std::string& title, std::string& right) {
    const proto::Ssdv& v = c.m->ssdv;
    const proto::SsdvImg& g = c.m->ssdvImg;
    title = "SSDV";
    right = v.busy ? fmt("TX %d/%d", v.sent, v.tot) : v.ok ? fmt("RX %d", v.rxi) : "";
    if (c.sub == 2 && c.camOk) { right = "CAMERA"; pCamera(d, c); return; }
    if (c.sub == 1) {
        Rows r(d, 0, 0, d.w, labelW());
        r.row("MODE", v.on ? "SSDV" : "off", v.on ? col::GREEN : col::MUTED);
        r.row("TX", v.busy ? fmt("sending %d / %d", v.sent, v.tot) : v.tot ? fmt("ready, %d packets", v.tot) : std::string("no image"), v.busy ? col::AMBER : col::TEXT);
        if (v.tot) {
            d.fill(0, r.y, d.w, 8, col::CARD, 4);
            d.fill(0, r.y, d.w * v.sent / std::max(1, v.tot), 8, col::AMBER, 4);
            r.y += 14;
        }
        r.row("RX", fmt("%d images, %d packets", v.rxi, v.rxp));
        if (v.up) r.row("UP", "image upload in progress", col::CYAN);
        if (!v.st.empty()) r.row("", v.st, col::MUTED);
        if (g.have) r.row("LAST", g.done ? fmt("%u bytes, %dx%d", (unsigned)g.len, ssdvFullW, ssdvFullH) : fmt("downloading %u / %u", (unsigned)g.data.size(), (unsigned)g.len),
                          g.done ? col::TEXT : col::CYAN);
        return;
    }
    if (!g.have) { d.text(d.w / 2, d.h / 2 - lineH(F.txt) / 2, v.ok && v.rxi == 0 ? "No image received yet" : "Asking the tracker...", F.txt, col::MUTED, CENTER); return; }
    if (!g.done) {
        const int pw = d.w * 2 / 3, py = d.h / 2;
        d.text(d.w / 2, py - lineH(F.txt) - 6, "Downloading the last image", F.txt, col::MUTED, CENTER);
        d.fill((d.w - pw) / 2, py, pw, 10, col::CARD, 5);
        if (g.len) d.fill((d.w - pw) / 2, py, (int)((uint64_t)pw * g.data.size() / g.len), 10, col::CYAN, 5);
        d.text(d.w / 2, py + 16, fmt("%u / %u bytes", (unsigned)g.data.size(), (unsigned)g.len), F.lab, col::MUTED, CENTER);
        return;
    }
    if (g.rev != ssdvRev) {                                        // imagen nueva: decodificar una vez, ajustada a la pagina
        ssdvRev = g.rev;
        int w = 0, h = 0;
        ssdvBad = !jpeg565::decodeFit(g.data.data(), g.data.size(), d.w, d.h - lineH(F.lab) - 2, ssdvPx, w, h, ssdvFullW, ssdvFullH);
        if (!ssdvBad) {
            lv_image_cache_drop(&ssdvDsc);
            memset(&ssdvDsc, 0, sizeof ssdvDsc);
            ssdvDsc.header.magic = LV_IMAGE_HEADER_MAGIC;
            ssdvDsc.header.cf = LV_COLOR_FORMAT_RGB565;
            ssdvDsc.header.w = w; ssdvDsc.header.h = h;
            ssdvDsc.header.stride = w * 2;
            ssdvDsc.data_size = (uint32_t)w * h * 2;
            ssdvDsc.data = (const uint8_t*)ssdvPx.data();
        }
    }
    if (ssdvBad) { d.text(d.w / 2, d.h / 2 - lineH(F.txt) / 2, "The image could not be decoded", F.txt, col::RED, CENTER); return; }
    const int iw = (int)ssdvDsc.header.w, ih = (int)ssdvDsc.header.h;
    d.image((d.w - iw) / 2, (d.h - lineH(F.lab) - 2 - ih) / 2, &ssdvDsc);
    d.text(d.w / 2, d.h - lineH(F.lab), fmt("%dx%d  %u bytes  %d received", ssdvFullW, ssdvFullH, (unsigned)g.len, v.rxi), F.lab, col::MUTED, CENTER);
}

// ================================================================ NAVTEX
// Mensajes NAVTEX que llegan por la red propia en sentencias NRX (el receptor Navtex de EA7JRS, el plotter o la app
// APRS LoRa+). Vista 0: lista, lo mas nuevo arriba, con la franja del color del asunto (D rojo: busqueda y salvamento);
// tocar uno abre su texto (vista 1), que se pasa tocando y vuelve a la lista al acabar. Los mensajes no se borran a mano
// (OMI MSC.508(105) 6.1.1). La alarma de busqueda y salvamento se reconoce con OK (ACK,003 al servidor TCP de Navtex).
static int nvIndex = 0, nvScrollLine = 0, nvPerPage = 1, nvTotal = 0;   // los dos ultimos, del ultimo dibujo
void navtexOpen(int index) { nvIndex = index; nvScrollLine = 0; }
static uint32_t nvColor(char b2) {
    switch (b2) {
        case 'D': return col::RED;                                  // busqueda y salvamento, socorro, pirateria
        case 'A': case 'B': case 'L': return col::AMBER;            // avisos a la navegacion y meteorologicos
        case 'E': return col::CYAN;                                 // prediccion meteorologica
        case 'C': case 'K': return 0x9DB4C8;                        // hielo, otros sistemas de navegacion
        default: return col::MUTED;
    }
}
static std::string nvWhen(const plotter::NavtexMessage& m) {
    if (!m.utc) return "";
    const int64_t t = m.utc;
    return fmt("%02d:%02dZ", (int)(t / 3600 % 24), (int)(t / 60 % 60));
}
static int nvBanner(const Ctx& c) { return c.navtexAlarm ? lineH(F.bold) + 8 : 0; }
static int nvRowH() { return lineH(F.mono) + lineH(F.txt) + 6; }
int navtexRowAt(const Ctx& c, int y) {
    if (!c.navtex) return -1;
    y -= nvBanner(c);
    if (y < 0) return -1;
    const int r = y / nvRowH();
    return r < (int)c.navtex->items().size() ? r : -1;
}
static std::vector<std::string> nvBody(const plotter::NavtexMessage& m, int w) {
    std::vector<std::string> out;
    std::string t = m.text;
    for (const std::string& raw : wrapLines(t, F.txt, w)) out.push_back(raw);
    return out;
}
static std::string nvFirstLine(const plotter::NavtexMessage& m) {      // la primera linea con texto, sin ZCZC
    size_t p = 0;
    while (p < m.text.size()) {
        size_t e = m.text.find('\n', p);
        std::string l = m.text.substr(p, e == std::string::npos ? std::string::npos : e - p);
        if (!l.empty() && l.rfind("ZCZC", 0) != 0) return l;
        if (e == std::string::npos) break;
        p = e + 1;
    }
    return "";
}
static void pNavtex(const D& d, const Ctx& c, std::string& title, std::string& right) {
    title = "NAVTEX";
    const std::vector<plotter::NavtexMessage> none;
    const std::vector<plotter::NavtexMessage>& v = c.navtex ? c.navtex->items() : none;
    right = c.navtexAlarm ? "SAR" : std::to_string((int)v.size());
    int y = 0;
    if (c.navtexAlarm) {                                            // alarma sin reconocer: franja roja arriba
        d.fill(0, 0, d.w, lineH(F.bold) + 4, col::RED, 6);
        d.text(d.w / 2, 2, SZ == Size::S ? "SAR ALARM  OK: ack" : "SEARCH AND RESCUE  -  OK: acknowledge", F.bold, 0xFFFFFF, CENTER, d.w - 8);
        y = nvBanner(c);
    }
    if (v.empty()) {
        d.text(d.w / 2, d.h / 2 - lineH(F.txt), "No NAVTEX messages", F.txt, col::MUTED, CENTER);
        d.text(d.w / 2, d.h / 2 + 4, "NRX over the network (Network tab: TCP / UDP)", F.lab, col::MUTED, CENTER, d.w);
        return;
    }
    if (c.sub == 1) {                                               // texto del mensaje elegido
        if (nvIndex >= (int)v.size()) nvIndex = 0;
        const plotter::NavtexMessage& m = v[nvIndex];
        const uint32_t cc = nvColor(m.subject);
        d.fill(0, y, 5, lineH(F.mono) + lineH(F.lab), cc, 2);
        d.text(10, y, m.id(), F.mono, cc);
        d.text(18 + textW(m.id().c_str(), F.mono), y + (lineH(F.mono) - lineH(F.lab)) / 2, plotter::navtexSubjectEn(m.subject), F.lab, col::TEXT, LEFT, d.w / 2);
        d.text(d.w, y, nvWhen(m), F.mono, col::MUTED, RIGHT);
        y += lineH(F.mono);
        std::string info = m.khz > 0 ? fmt("%g kHz", m.khz) : std::string("");
        if (m.errorPct >= 0) info += fmt("%s%.1f %% errors", info.empty() ? "" : "  ", m.errorPct);
        if (!m.complete) info += "  incomplete";
        double la, lo;
        if (!m.positions.empty() && ownPos(*c.m, la, lo)) {
            const double km = proto::distanceKm(la, lo, m.positions[0].lat, m.positions[0].lon);
            info += fmt("  pos %s %03.0f\xC2\xB0", dist(km, c.m->view.u).c_str(), proto::bearingDeg(la, lo, m.positions[0].lat, m.positions[0].lon));
        }
        d.text(10, y, info, F.lab, col::MUTED, LEFT, d.w - 10);
        y += lineH(F.lab) + 4;
        const std::vector<std::string> ls = nvBody(m, d.w - 4);
        const int n = std::max(1, (d.h - y - lineH(F.lab)) / lineH(F.txt));
        if (nvScrollLine >= (int)ls.size()) nvScrollLine = 0;
        nvPerPage = n; nvTotal = (int)ls.size();
        for (int i = nvScrollLine; i < (int)ls.size() && i < nvScrollLine + n; i++, y += lineH(F.txt)) {
            const std::string& l = ls[i];
            // ZCZC / NNNN atenuados; avisos de temporal en ambar; la zona que abre la linea ("STRAIT:") en cian
            if (l.rfind("ZCZC", 0) == 0 || l == "NNNN") { d.text(2, y, l, F.txt, col::MUTED); continue; }
            const bool warn = l.find("GALE") != std::string::npos || l.find("STORM") != std::string::npos ||
                              l.find("HURRICANE") != std::string::npos || l.find("WARNING") != std::string::npos ||
                              l.find("TEMPORAL") != std::string::npos || l.find("AVISO") != std::string::npos;
            const size_t colon = l.find(':');
            bool area = colon != std::string::npos && colon > 2 && colon < 24;
            for (size_t k = 0; area && k < colon; k++) if (!(isupper((unsigned char)l[k]) || l[k] == ' ' || l[k] == '-' || l[k] == '.')) area = false;
            if (area) {
                const std::string head = l.substr(0, colon + 1);
                const int hw = d.text(2, y, head, F.txt, col::CYAN);
                d.text(2 + hw, y, l.substr(colon + 1), F.txt, warn ? col::AMBER : col::TEXT, LEFT, d.w - 4 - hw);
            } else d.text(2, y, l, F.txt, warn ? col::AMBER : col::TEXT);
        }
        const int pages = ((int)ls.size() + n - 1) / n, pg = nvScrollLine / n + 1;
        d.text(d.w / 2, d.h - lineH(F.lab), pages > 1 ? fmt("%d / %d  -  tap: more", pg, pages) : std::string("tap: back to the list"), F.lab, col::MUTED, CENTER);
        return;
    }
    const int rh = nvRowH();
    for (size_t i = 0; i < v.size() && y + rh <= d.h; i++, y += rh) {
        const plotter::NavtexMessage& m = v[i];
        const uint32_t cc = nvColor(m.subject);
        d.fill(0, y, 5, rh - 5, cc, 2);
        d.text(10, y, m.id(), F.mono, cc);
        const int iw = textW(m.id().c_str(), F.mono) + 8;
        const std::string when = nvWhen(m);
        d.text(d.w, y + (lineH(F.mono) - lineH(F.lab)) / 2, when + (m.khz > 0 && SZ != Size::S ? fmt("  %g", m.khz) : std::string("")), F.lab, col::MUTED, RIGHT);
        d.text(10 + iw, y + (lineH(F.mono) - lineH(F.lab)) / 2, plotter::navtexSubjectEn(m.subject), F.lab, col::TEXT, LEFT, d.w - 10 - iw - textW((when + "  0000").c_str(), F.lab));
        d.text(10, y + lineH(F.mono), nvFirstLine(m), F.txt, m.complete ? col::MUTED : 0x64748B, LEFT, d.w - 10);
    }
}
int navtexScroll(const Ctx&, int) {
    if (nvScrollLine + nvPerPage < nvTotal) { nvScrollLine += nvPerPage; return 1; }
    nvScrollLine = 0;
    return -1;
}

// ================================================================ ROTOR
// El rotor que mueve el tracker: esfera centrada con el objetivo (ambar) y la aguja del rotor (azul), datos en las esquinas.
// Tocar la pagina abre el control (fuente, objetivo fijo, a mano y PARK: tscr.cpp)
static const char* rotorSource(int s) {
    switch (s) { case 0: return "Satellite"; case 1: return "APRS GO TO"; case 2: return "Fixed target"; case 3: return "External";
                 case 4: return "Last heard"; case 5: return "CW beacon"; case 6: return "Sun"; case 7: return "Moon"; default: return "-"; }
}
static void pRot(const D& d, const Ctx& c, std::string& title, std::string& right) {
    const proto::View& v = c.m->view;
    title = "ROTOR";
    right = v.rs;
    if (v.rsrc < 0) { d.text(d.w / 2, d.h / 3, "Rotor off in the tracker", F.txt, col::MUTED, CENTER); return; }
    const bool tgt = v.raz != proto::NA, act = v.raa != proto::NA;
    const int R = std::min(d.w, d.h) / 2 - (SZ == Size::P ? 26 : SZ == Size::S ? 12 : 10);
    dial(d, d.w / 2, d.h / 2, R, 0, tgt, tgt ? v.raz : 0, false, act, act ? v.raa : 0);
    const lv_font_t* big = SZ == Size::S ? F.boldL : F.big;
    corner(d, false, false, "TARGET AZ", tgt ? fmt("%03d", (int)std::lround(v.raz) % 360) : std::string("---"), big, col::AMBER,
           tgt ? std::string(cardinal16(v.raz)) + (v.rtrk ? "  tracking" : "") : "no target", tgt ? col::TEXT : col::MUTED);
    corner(d, true, false, "EL", v.rel != proto::NA ? fmt("%.0f", v.rel) : std::string("--"), F.monoL, v.rel != proto::NA && v.rel < 0 ? col::MUTED : col::AMBER);
    std::string name = v.rtn.empty() ? rotorSource(v.rsrc) : v.rtn;
    std::string ex = v.rsrc == 2 ? fmt("fixed %d", v.rti + 1) : rotorSource(v.rsrc);
    if (v.rkm > 0) ex += fmt("  %d km", v.rkm);
    if (v.rf) ex += fmt("  %.3f", v.rf / 1e6);
    corner(d, false, true, "SOURCE", name, F.mono, col::TEXT, ex);
    corner(d, true, true, "ROTOR", act ? fmt("%03.0f/%02.0f", v.raa, v.rae == proto::NA ? 0 : v.rae) : std::string("---"), F.monoL, act ? col::CYAN : col::MUTED,
           c.manual ? "MANUAL" : "", col::AMBER);
}

// ================================================================ ALTIMETER
static void pAlt(const D& d, const Ctx& c, std::string& title, std::string& right) {
    const proto::Model& m = *c.m;
    const proto::View& v = m.view;
    const int u = v.u;
    title = "ALTIMETER";
    right = v.as;
    const bool have = v.alt != proto::NA || (m.gnss.fix && m.gnss.sats >= 4);
    const float alt = v.alt != proto::NA ? v.alt : m.gnss.alt;
    if (!have && v.ap.empty()) { d.text(d.w / 2, d.h / 3, "No altitude source", F.txt, col::MUTED, CENTER); d.text(d.w / 2, d.h / 3 + lineH(F.txt) + 4, "Wait for GPS fix", F.txt, col::MUTED, CENTER); return; }
    const int bw = d.text(0, 0, have ? fmt("%.0f", altValue(alt, u)) : std::string("---"), F.huge, col::AMBER);
    d.text(bw + 6, lineH(F.huge) - lineH(F.boldL) - 6, altUnit(u), F.boldL, col::TEXT);
    const int xr = bw + 6 + textW("ft", F.boldL) + 16;
    Rows r(d, xr, 4, d.w - xr, labelW());
    r.row("VS", fmt(u == U_IMPERIAL ? "%+.0f %s/m" : "%+.1f %s/m", altValue(v.vs, u), altUnit(u)), v.vs > 0.5f ? col::GREEN : v.vs < -0.5f ? col::CYAN : col::TEXT);
    if (v.qnh > 0) r.row("QNH", fmt("%.1f%s", v.qnh, v.qf.c_str()));
    else if (m.sensors.qnh > 0) r.row("QNH", fmt("%.1f", m.sensors.qnh));
    const int gy = lineH(F.huge) + 6;
    if (v.ap.size() < 2) { d.text(0, gy + 4, "Collecting profile...", F.txt, col::MUTED); return; }
    float lo = 1e9f, hi = -1e9f;
    size_t hiI = 0;
    for (size_t i = 0; i < v.ap.size(); i++) { if (v.ap[i] < lo) lo = (float)v.ap[i]; if (v.ap[i] > hi) { hi = (float)v.ap[i]; hiI = i; } }
    d.text(0, gy, fmt("+%.0f  -%.0f   max %.0f  min %.0f", altValue(v.asc, u), altValue(v.dsc, u), altValue(hi, u), altValue(lo, u)), F.mono, col::TEXT, LEFT, d.w);
    const int top = gy + lineH(F.mono) + 4, h = d.h - top - lineH(F.lab) - 2, w = d.w;
    d.fill(0, top, w, h, col::CARD, 6);
    float range = hi - lo;
    if (range < 10) { const float mid = (hi + lo) / 2; lo = mid - 5; range = 10; }
    const size_t n = v.ap.size();
    auto px = [&](size_t i) { return 4.0f + i * (w - 8.0f) / (n - 1); };
    auto py = [&](int a) { return top + h - 4.0f - (a - lo) * (h - 8.0f) / range; };
    for (size_t i = 1; i < n; i++) {                                // relleno bajo la curva y la curva
        d.fill((int)px(i - 1), (int)py(v.ap[i]), (int)(px(i) - px(i - 1)) + 1, (int)(top + h - 4 - py(v.ap[i])), col::GREEN, 0, LV_OPA_20);
        d.line(px(i - 1), py(v.ap[i - 1]), px(i), py(v.ap[i]), SZ == Size::S ? 2 : 3, col::GREEN);
    }
    d.arc((int)px(hiI), (int)py(v.ap[hiI]), 4, 2, col::AMBER);
    d.disc((int)px(n - 1), (int)py(v.ap[n - 1]), 4, col::GREEN);
    const int span = (int)((n - 1) * (uint64_t)v.aps / 1000);
    d.text(0, top + h + 1, span < 3600 ? fmt("-%d min", span / 60) : fmt("-%.1f h", span / 3600.0), F.lab, col::MUTED);
    d.text(d.w, top + h + 1, "now", F.lab, col::MUTED, RIGHT);
}

// ================================================================ TELEMETRY
static void allAlerts(const Ctx& c, std::vector<const plotter::Alert*>& out) {
    for (const plotter::Alert& a : c.m->alerts) out.push_back(&a);
    if (c.netAlerts)                                                // los que baja la pantalla, sin repetir los del tracker
        for (const plotter::Alert& a : *c.netAlerts) {
            bool dup = false;
            for (const plotter::Alert& b : c.m->alerts) if (b.id == a.id) { dup = true; break; }
            if (!dup && a.activeAt(c.ut)) out.push_back(&a);
        }
    std::stable_sort(out.begin(), out.end(), [](const plotter::Alert* a, const plotter::Alert* b) { return a->level > b->level; });
}
static void pAlerts(const D& d, const Ctx& c) {
    std::vector<const plotter::Alert*> v;
    allAlerts(c, v);
    if (v.empty()) { d.text(d.w / 2, d.h / 3, "No official alerts", F.txt, col::MUTED, CENTER); return; }
    const int rh = lineH(F.bold) + lineH(F.lab) + 8;
    int y = 0;
    for (const plotter::Alert* ap : v) {
        const plotter::Alert& a = *ap;
        if (y + rh > d.h) break;
        d.fill(0, y, 6, rh - 4, levelColor(a.level), 2);
        d.text(12, y, a.event, F.bold, col::TEXT, LEFT, d.w - 12);
        d.text(12, y + lineH(F.bold), a.area, F.lab, col::MUTED, LEFT, d.w - 12);
        y += rh;
    }
}
static const plotter::SpaceWx* spaceOf(const Ctx& c) {
    if (c.m->spaceOk && c.m->space.valid()) return &c.m->space;
    if (c.netSpace && c.netSpace->valid()) return c.netSpace;
    return nullptr;
}
static void pSpace(const D& d, const Ctx& c) {
    const plotter::SpaceWx& s = *spaceOf(c);
    const int bw = (d.w - 16) / 3, bh = lineH(F.big) + lineH(F.lab) + 8;
    const char* nm[3] = {"G", "R", "S"};
    const int v[3] = {s.g, s.r, s.s};
    const uint32_t SC[6] = {col::GREEN, 0xF6EB61, 0xFFC800, 0xFF9600, 0xFF0000, 0xC80000};
    for (int i = 0; i < 3; i++) {
        const int x = i * (bw + 8);
        const uint32_t bc = v[i] > 0 ? SC[v[i] > 5 ? 5 : v[i]] : col::CARD;
        d.fill(x, 0, bw, bh, bc, 8);
        const uint32_t tc = v[i] > 0 ? 0x000000 : col::TEXT;
        d.text(x + bw / 2, 2, v[i] >= 0 ? fmt("%s%d", nm[i], v[i]) : std::string(nm[i]) + "-", F.big, tc, CENTER);
        d.text(x + bw / 2, 4 + lineH(F.big), i == 0 ? "Geomag." : i == 1 ? "Radio" : "Solar rad.", F.lab, v[i] > 0 ? 0x000000 : col::MUTED, CENTER);
    }
    Rows r(d, 0, bh + 8, d.w, labelW());
    if (s.kpCount) r.row("KP", fmt("%.1f", s.kpNow()), s.kpNow() >= 5 ? col::RED : s.kpNow() >= 4 ? col::AMBER : col::GREEN);
    if (s.sfi > 0) r.row("SFI", fmt("%.0f sfu", s.sfi));
    if (!s.xray.empty()) r.row("XRAY", s.xray);
    if (s.windKms > 0) r.row("WIND", fmt("%.0f km/s", s.windKms) + (s.bz < 999 ? fmt("  Bz %+.1f nT", s.bz) : ""));
}

// HF: MUF / LUF de ahora y estado de las 10 bandas para DX, como TELEMETRY > HF del tracker
static float hfSfi(const Ctx& c) {
    const plotter::SpaceWx* s = spaceOf(c);
    if (s && s->sfi > 0) return s->sfi;
    return hfSfiFromSsn(c.m->spaceSsn);
}
static bool hfAvailable(const Ctx& c) {
    double la, lo;
    return hfSfi(c) > 0 && c.ut && ownPos(*c.m, la, lo);
}
static void pHf(const D& d, const Ctx& c, std::string& right) {
    const proto::Model& m = *c.m;
    const plotter::SpaceWx* sp = spaceOf(c);
    double la = 0, lo = 0;
    ownPos(m, la, lo);
    const SunInfo su = sun(c.ut, la, lo);
    const float bz = sp ? sp->bz : 1000.0f, ws = sp ? sp->windKms : -1.0f;
    HfEstimate e = hfEstimate(hfSfi(c), su.alt, sp ? xrayFluxFromClass(sp->xray.c_str()) : 0, bz, ws);
    const bool measured = m.spaceMuf > 0 && m.spaceAtMs && c.now - m.spaceAtMs < 2 * 3600000UL;
    if (measured) e.muf = m.spaceMuf;
    float geo = sp && sp->kpCount ? sp->kpNow() : 0;
    if (m.spaceHp >= 0 && m.spaceHpTime && c.ut - m.spaceHpTime < 2 * 3600) geo = m.spaceHp > 9 ? 9 : m.spaceHp;   // Hp30 reciente
    const float kp = hfEffectiveKp(geo, bz, ws);
    HfState st[10];
    int best = -1;
    for (int i = 0; i < 10; i++) { st[i] = hfBandState(HF_BANDS[i].mhz, e, kp); if (st[i] == HF_OPEN || st[i] == HF_POOR) best = i; }
    right = best >= 0 ? std::string("DX ") + HF_BANDS[best].name : su.alt > 0 ? "day" : "night";
    // LUF, frecuencia optima (85 % de la MUF) y MUF
    const int tw = (d.w - 16) / 3, th = lineH(F.big) + lineH(F.lab) + 6;
    const char* lbl[3] = {"LUF MHz", "FOT MHz", measured ? "MUF MHz (iono)" : "MUF MHz"};
    const float val[3] = {e.luf, e.muf * 0.85f, e.muf};
    for (int i = 0; i < 3; i++) {
        const int x = i * (tw + 8);
        d.fill(x, 0, tw, th, col::CARD, 8);
        d.text(x + tw / 2, 2, fmt("%.1f", val[i]), F.big, kp >= 4.5f ? col::ORANGE : col::CYAN, CENTER);
        d.text(x + tw / 2, 2 + lineH(F.big), lbl[i], F.lab, col::MUTED, CENTER);
    }
    // bandas: 160-30 m a la izquierda, 20-10 m a la derecha
    const int y0 = th + 8, rows = 5, gap = SZ == Size::S ? 3 : 5;
    const int rh = std::min((d.h - y0 - lineH(F.lab) - 4) / rows, lineH(F.mono) + 14), cw = (d.w - 8) / 2;
    for (int i = 0; i < 10; i++) {
        const int x = (i / 5) * (cw + 8), y = y0 + (i % 5) * rh;
        const uint32_t sc = st[i] == HF_OPEN ? col::GREEN : st[i] == HF_FAIR ? col::YEL : st[i] == HF_POOR ? col::ORANGE : col::FAINT;
        d.fill(x, y, cw, rh - gap, col::CARD, 6);
        d.fill(x, y, 6, rh - gap, sc, 3);
        const int ty = y + (rh - gap - lineH(F.mono)) / 2;
        d.text(x + 14, ty, HF_BANDS[i].name, F.mono, col::TEXT);
        d.text(x + cw - 8, ty, hfStateShort(st[i]), F.mono, sc, RIGHT);
    }
    d.text(0, d.h - lineH(F.lab), fmt("SFI %.0f  Kp %.1f", hfSfi(c), kp) + (su.alt > 0 ? "  day" : "  night") + "  estimate", F.lab, col::FAINT, LEFT, d.w);
}

// Vistas de TELEMETRY por orden: sensores, avisos, tiempo espacial y HF (las dos ultimas si hay datos)
static int wxViewId(const Ctx& c, int sub) {
    int ids[4], n = 0;
    ids[n++] = 0; ids[n++] = 1;
    if (spaceOf(c)) ids[n++] = 2;
    if (hfAvailable(c)) ids[n++] = 3;
    return sub >= 0 && sub < n ? ids[sub] : 0;
}
static int wxViewCount(const Ctx& c) { return 2 + (spaceOf(c) ? 1 : 0) + (hfAvailable(c) ? 1 : 0); }

static void pWx(const D& d, const Ctx& c, std::string& title, std::string& right) {
    const proto::Model& m = *c.m;
    const proto::View& v = m.view;
    title = "TELEMETRY";
    const int view = wxViewId(c, c.sub);
    if (view == 1) { right = "ALERTS"; pAlerts(d, c); return; }
    if (view == 2) { right = "SPACE WX"; pSpace(d, c); return; }
    if (view == 3) { title = "HF"; pHf(d, c, right); return; }
    const proto::Sensors& s = m.sensors;
    const proto::NetWx& n = s.net;
    // la red propia de la pantalla (internet o LAN) cuando al tracker le falta el dato
    double lt = proto::NA, lh = -1, lp = -1, lws = -1, lwd = -1, lwg = -1;
    const char* lsrc = nullptr;
    if (c.store) {
        using plotter::Key;
        c.store->get(Key::AirTemp, c.now, lt); c.store->get(Key::Humidity, c.now, lh); c.store->get(Key::Pressure, c.now, lp);
        if (c.store->get(Key::Tws, c.now, lws)) lws /= 1.94384;     // kn -> m/s
        c.store->get(Key::Twd, c.now, lwd);
        if (c.store->get(Key::Gust, c.now, lwg)) lwg /= 1.94384;
        const plotter::Source so = c.store->source(lt != proto::NA ? Key::AirTemp : Key::Pressure, c.now);
        if (so != plotter::Source::None && c.sourceName) lsrc = c.sourceName(so);
    }
    const bool sens = s.temp != proto::NA, net = n.ok, local = lsrc != nullptr;
    right = sens ? (net ? "+NET" : "") : net ? "NET" : local ? lsrc : "";
    if (!sens && !net && !local) {
        Rows r(d, 0, 0, d.w, 0);
        r.row("", "Sensor: none/no data", col::MUTED, F.txt);
        r.row("", "Enable Telemetry in WebConfig", col::MUTED, F.txt);
        r.row("", "BME280 / BMP280 / BME680", col::MUTED, F.txt);
        r.row("", "or internet WX (app or Network tab)", col::MUTED, F.txt);
        return;
    }
    // casillas: temperatura, humedad y presion
    const float t = sens ? s.temp : n.ok && n.t != proto::NA ? n.t : (float)lt;
    const float h = sens && s.hum >= 0 ? s.hum : n.ok && n.h >= 0 ? n.h : (float)lh;
    const float p = v.msl > 0 ? v.msl : s.qnh > 0 ? s.qnh : s.press > 0 ? s.press : n.ok && n.p > 0 ? n.p : (float)lp;
    const std::string tag = sens ? "" : net ? " (N)" : local ? std::string(" (") + lsrc + ")" : "";
    const int tw = (d.w - 16) / 3, th = lineH(F.big) + lineH(F.lab) + 6;
    struct T { const char* k; std::string val; uint32_t c; } tiles[3] = {
        {"TEMP \xC2\xB0" "C", t != proto::NA ? fmt("%.1f", t) : std::string("--"), t >= 30 ? col::RED : t >= 24 ? col::AMBER : t <= 5 ? col::CYAN : col::TEXT},
        {"HUM %", h >= 0 ? fmt("%.0f", h) : std::string("--"), col::TEXT},
        {"hPa", p > 0 ? fmt("%.0f", p) : std::string("--"), col::TEXT}};
    for (int i = 0; i < 3; i++) {
        const int x = i * (tw + 8);
        d.fill(x, 0, tw, th, col::CARD, 8);
        d.text(x + tw / 2, 2, tiles[i].val, F.big, tiles[i].c, CENTER);
        d.text(x + tw / 2, 2 + lineH(F.big), tiles[i].k, F.lab, col::MUTED, CENTER);
    }
    if (!tag.empty()) d.text(d.w, th + 2, tag, F.lab, col::AMBER, RIGHT);
    Rows r(d, 0, th + 6, d.w, labelW());
    if (t != proto::NA && h > 0) {
        const float dp = dewPoint(t, h);
        r.row("DEW", fmt("%.1f\xC2\xB0" "C   cloud base %.0f m", dp, cloudBaseM(t, dp)));
    }
    if (!v.fc.empty()) r.row(v.fcn ? "FC+N" : "FCST", v.fc, col::CYAN);
    else if (!n.forecast.empty()) r.row("FC+N", n.forecast, col::CYAN);
    if (v.d3 != proto::NA) r.row("3H", fmt("%+.1f hPa  ", v.d3) + v.trd, std::fabs(v.d3) >= 3 ? col::AMBER : col::TEXT);
    else r.row("3H", "trend: wait", col::MUTED);
    if (v.frost != proto::NA && v.frost <= 0) r.row("", fmt("FROST risk Tmin %+.0f\xC2\xB0" "C", v.frost), col::CYAN);
    if (s.iaq >= 0) r.row("IAQ", fmt("%.0f ", s.iaq) + s.iaqLabel, s.iaq > 150 ? col::RED : s.iaq > 100 ? col::AMBER : col::GREEN);
    else if (v.iaqw >= 0) r.row("IAQ", fmt("wait %dm", v.iaqw), col::MUTED);
    if (!net && lws >= 0) r.row("WIND", fmt("%03.0f\xC2\xB0 %.1f m/s", lwd < 0 ? 0.0 : lwd, lws) + (lwg >= 0 ? fmt(" G%.1f", lwg) : "") + "  " + lsrc, col::MUTED);
    if (net && n.ws >= 0) r.row("WIND", fmt("%03d\xC2\xB0 %.1f m/s", n.wd < 0 ? 0 : n.wd, n.ws) + (n.wg >= 0 ? fmt(" G%.1f", n.wg) : "") + (n.place.empty() ? "" : "  " + n.place), col::MUTED);
}

// ================================================================ MAREAS (vista 4 de CLOCK, despues del sol y la luna)
// Fuente por orden: IHM (pendiente), calculo armonico con el puerto mas cercano (TICON-3), Open-Meteo por la WiFi propia
static const tide::Curve* tideCurve(const Ctx& c, double la, double lo, double& km) {
    static tide::Curve harm;
    static const tide::Station* harmSt = nullptr;
    static int64_t harmAt = 0;
    const tide::Station* st = tide::nearest(la, lo, 30, km);
    if (st) {
        if (st != harmSt || c.ut - harmAt > 600 || c.ut < harmAt) {   // se recalcula cada 10 min: de 12 h atras a 36 h adelante
            harm = tide::predictCurve(*st, c.ut - 12 * 3600, 48, 600);
            harmSt = st; harmAt = c.ut;
        }
        return &harm;
    }
    if (c.tideNet && c.tideNet->ok()) {
        km = proto::distanceKm(la, lo, c.tideNet->lat, c.tideNet->lon);
        if (km < 60) return c.tideNet;
    }
    return nullptr;
}

static void pTides(const D& d, const Ctx& c, std::string& title, std::string& right) {
    title = "TIDES";
    right = "";
    const int off = c.m->view.tz;
    double la, lo, km = 0;
    if (!ownPos(*c.m, la, lo)) { d.text(d.w / 2, d.h / 3, "No position", F.txt, col::MUTED, CENTER); return; }
    if (!c.ut) { d.text(d.w / 2, d.h / 3, "No time", F.txt, col::MUTED, CENTER); return; }
    const tide::Curve* cv = tideCurve(c, la, lo, km);
    const int coef = tide::coefficient(c.ut);
    if (!cv) {
        Rows r(d, 0, 0, d.w, labelW());
        r.row("COEF", fmt("%d  ", coef) + tide::coefficientName(coef), coef >= 90 ? col::AMBER : col::TEXT, F.monoL);
        r.row("", "No tide data here", col::MUTED, F.txt);
        r.row("", c.tideNetStatus && *c.tideNetStatus ? c.tideNetStatus : "needs Wi-Fi (Network tab) or a port in the table", col::MUTED, F.txt);
        return;
    }
    right = SZ == Size::S && cv->src == tide::Source::OpenMeteo ? "WEB" : tide::sourceName(cv->src);
    float now = 0;
    const bool have = tide::heightAt(*cv, c.ut, now);
    const int tr = tide::trend(*cv, c.ut);
    // altura de ahora con su flecha, y el coeficiente a la derecha
    int x = 0;
    if (have) {
        x = d.text(0, 0, fmt("%+.2f", now), F.big, col::CYAN);
        x += d.text(x + 4, lineH(F.big) - lineH(F.bold) - 4, "m", F.bold, col::TEXT) + 10;
        const int a = lineH(F.big) / 3, ay = lineH(F.big) / 2;
        if (tr > 0) d.tri(x + a, ay - a, x, ay + a / 2, x + 2 * a, ay + a / 2, col::GREEN);
        else if (tr < 0) d.tri(x + a, ay + a, x, ay - a / 2, x + 2 * a, ay - a / 2, col::AMBER);
        d.text(x + 2 * a + 6, ay - lineH(F.lab) / 2, tr > 0 ? "rising" : tr < 0 ? "falling" : "", F.lab, col::MUTED);
    }
    d.text(d.w, 2, fmt("coef %d", coef), F.bold, coef >= 90 ? col::AMBER : col::TEXT, RIGHT);
    d.text(d.w, 2 + lineH(F.bold), tide::coefficientName(coef), F.lab, col::MUTED, RIGHT);
    // curva de 6 h atras a 18 h adelante
    const int64_t t0 = c.ut - 6 * 3600, t1 = c.ut + 18 * 3600;
    std::vector<tide::Extreme> ex = tide::extremes(*cv, t0, t1);
    const int listRows = SZ == Size::P ? 4 : SZ == Size::M ? 2 : 2;
    const int top = lineH(F.big) + 4, foot = lineH(F.lab) + 2, listH = SZ == Size::M ? 0 : listRows * (lineH(F.mono) + 2) + 4;
    const int gw = SZ == Size::M ? d.w * 62 / 100 : d.w, gh = d.h - top - foot - listH - 4;
    float lo_ = 1e9f, hi_ = -1e9f;
    for (int64_t t = t0; t <= t1; t += 600) { float v; if (tide::heightAt(*cv, t, v)) { if (v < lo_) lo_ = v; if (v > hi_) hi_ = v; } }
    if (hi_ < lo_) { d.text(0, top, "Out of the forecast", F.txt, col::MUTED); return; }
    if (hi_ - lo_ < 0.2f) { const float m = (hi_ + lo_) / 2; lo_ = m - 0.1f; hi_ = m + 0.1f; }
    const float pad = (hi_ - lo_) * 0.15f;
    lo_ -= pad; hi_ += pad;
    d.fill(0, top, gw, gh, col::CARD, 6);
    auto X = [&](int64_t t) { return (float)(4 + (double)(t - t0) * (gw - 8) / (double)(t1 - t0)); };
    auto Y = [&](float v) { return (float)(top + gh - 3 - (v - lo_) * (gh - 6) / (hi_ - lo_)); };
    if (lo_ < 0 && hi_ > 0) d.line(4, Y(0), gw - 4, Y(0), 1, col::LINE);
    float px = -1, py = 0;
    for (int64_t t = t0; t <= t1; t += 900) {
        float v;
        if (!tide::heightAt(*cv, t, v)) { px = -1; continue; }
        const float xx = X(t), yy = Y(v);
        const int fx0 = (int)std::floor(xx), fx1 = (int)std::ceil(X(t + 900));
        if (t + 900 <= t1) d.fill(fx0, (int)yy, fx1 - fx0, (int)(top + gh - 3 - yy), t < c.ut ? col::FAINT : col::CYAN, 0, LV_OPA_20);
        if (px >= 0) d.line(px, py, xx, yy, SZ == Size::S ? 2 : 3, t <= c.ut ? col::MUTED : col::CYAN);
        px = xx; py = yy;
    }
    d.line(X(c.ut), top + 2, X(c.ut), top + gh - 2, 2, col::AMBER);
    if (have) d.disc((int)X(c.ut), (int)Y(now), 4, col::AMBER);
    for (const tide::Extreme& e : ex) {                              // marcas de pleamar y bajamar con su hora
        const int xx = (int)X(e.t), yy = (int)Y(e.h);
        d.disc(xx, yy, 3, e.high ? col::GREEN : col::AMBER);
        if (SZ != Size::S) d.text(xx, e.high ? yy - lineH(F.lab) - 2 : yy + 4, hhmm((int)(((e.t % 86400) + 86400) % 86400 / 60), off), F.lab, col::MUTED, CENTER);
    }
    d.text((int)X(c.ut) + 4, top + gh - lineH(F.lab) - 2, "now", F.lab, col::AMBER);
    // proximas pleamares y bajamares
    std::vector<tide::Extreme> next = tide::extremes(*cv, c.ut, cv->end());
    Rows r(d, SZ == Size::M ? gw + 10 : 0, SZ == Size::M ? top : top + gh + 4, SZ == Size::M ? d.w - gw - 10 : d.w, SZ == Size::M ? 0 : labelW());
    const int maxRows = SZ == Size::M ? (gh / r.rh) : listRows;
    for (int i = 0; i < (int)next.size() && i < maxRows; i++) {
        const tide::Extreme& e = next[i];
        int y, mo, dd, h, mi, s;
        civil(e.t + off * 60, y, mo, dd, h, mi, s);
        if (SZ == Size::M) r.row("", fmt("%c %02d:%02d %+.1f", e.high ? 'H' : 'L', h, mi, e.h), e.high ? col::GREEN : col::AMBER);
        else r.row(e.high ? "HW" : "LW", fmt("%02d:%02d %+.2fm", h, mi, e.h), e.high ? col::GREEN : col::AMBER);
    }
    std::string where = cv->place + (km >= 1 ? fmt("  %.0f km", km) : "");
    if (cv->src == tide::Source::OpenMeteo) where += "  model, not for navigation";
    d.text(0, d.h - lineH(F.lab), where, F.lab, col::FAINT, LEFT, d.w);
}

// ================================================================ CLOCK
static const char* moonPhaseName(int p) {
    static const char* const N[8] = {"New moon", "Waxing crescent", "First quarter", "Waxing gibbous", "Full moon", "Waning gibbous", "Last quarter", "Waning crescent"};
    return N[p & 7];
}
static void pClock(const D& d, const Ctx& c, std::string& title, std::string& right) {
    const proto::View& v = c.m->view;
    if (c.sub == 3) { pTides(d, c, title, right); return; }
    title = c.sub == 1 ? "SUN" : c.sub == 2 ? "MOON" : "CLOCK";
    right = c.ut ? std::string(c.clockSrc && *c.clockSrc ? c.clockSrc : "SYS") : "NONE";
    if (!c.ut) { d.text(d.w / 2, d.h / 3, "NO TIME", F.big, col::MUTED, CENTER); d.text(d.w / 2, d.h / 3 + lineH(F.big), "waiting for GPS / RTC", F.txt, col::MUTED, CENTER); return; }
    const int off = v.tz;
    const int64_t local = c.ut + off * 60;
    double la = 0, lo = 0;
    const bool me = ownPos(*c.m, la, lo);
    if (c.sub == 0) {
        int y, mo, dd, h, mi, s;
        civil(local, y, mo, dd, h, mi, s);
        const std::string hm = v.h24 ? fmt("%02d:%02d", h, mi) : fmt("%2d:%02d", h % 12 == 0 ? 12 : h % 12, mi);
        const int w1 = textW(hm.c_str(), F.huge), w2 = textW("00", F.big);
        const int x0 = (d.w - w1 - w2 - 6) / 2;
        d.text(x0, 0, hm, F.huge, col::AMBER);
        d.text(x0 + w1 + 6, lineH(F.huge) - lineH(F.big) - 2, fmt("%02d", s), F.big, col::TEXT);
        if (!v.h24) d.text(x0 + w1 + 6, 0, h >= 12 ? "PM" : "AM", F.lab, col::MUTED);
        Rows r(d, 0, lineH(F.huge) + 6, d.w, labelW());
        r.row("", fmt("%s %02d/%02d/%04d", weekday(local), dd, mo, y), col::TEXT, F.boldL);
        int uy, umo, ud, uh, umi, us;
        civil(c.ut, uy, umo, ud, uh, umi, us);
        std::string zone = !v.zn.empty() ? fmt("%s %+d", v.zn.c_str(), off / 60) : off ? (off % 60 ? fmt("UTC%+d:30", off / 60) : fmt("UTC%+d", off / 60)) : "";
        r.row("UTC", fmt("%02d:%02d  ", uh, umi) + zone);
        if (me) {
            const SunInfo su = sun(c.ut, la, lo);
            const MoonInfo mn = moon(c.ut, la, lo);
            if (su.polarDay || su.polarNight) r.row("SUN", su.polarDay ? "polar day" : "polar night", col::AMBER);
            else r.row("SUN", hhmm(su.riseMin, off) + "-" + hhmm(su.setMin, off) + fmt("  %dh%02d", su.dayLenMin / 60, su.dayLenMin % 60), col::AMBER);
            r.row("MOON", fmt("%d%%%c ", (int)std::lround(mn.lit * 100), mn.waxing ? '+' : '-') + (mn.hasRise ? hhmm(mn.riseMin, off) : std::string("--:--")) + "-" +
                              (mn.hasSet ? hhmm(mn.setMin, off) : std::string("--:--")), col::MOON);
            const int room = d.h - r.y - lineH(F.lab) - 8;
            if (room >= 90) {                                       // con sitio (2.8B): el sol y la luna dibujados
                const int rr = std::min(room / 2 - 6, d.w / 6);
                const int y0 = r.y + 6 + room / 2;
                sunIcon(d, d.w / 4, y0, rr * 2 / 3);
                moonDisc(d, d.w * 3 / 4, y0, rr, mn.lit, mn.waxing, la < 0);
                d.text(d.w / 4, y0 + rr + 6, fmt("el %+.0f\xC2\xB0", su.alt), F.lab, su.alt > 0 ? col::AMBER : col::MUTED, CENTER);
                d.text(d.w * 3 / 4, y0 + rr + 6, moonPhaseName(mn.phase8), F.lab, col::MOON, CENTER);
            }
        }
        return;
    }
    if (!me) { d.text(d.w / 2, d.h / 3, "No position", F.txt, col::MUTED, CENTER); return; }
    const int R = SZ == Size::S ? 30 : SZ == Size::M ? 44 : 70;
    const int cx = d.w - R - 10, cy = R + 12;
    Rows r(d, 0, 0, cx - R - 14, labelW());
    if (c.sub == 1) {
        const SunInfo su = sun(c.ut, la, lo);
        sunIcon(d, cx, cy, R * 2 / 3);
        if (su.polarDay || su.polarNight) r.row("", su.polarDay ? "Polar day" : "Polar night", col::AMBER, F.boldL);
        else {
            r.row("RISE", hhmm(su.riseMin, off), col::AMBER, F.monoL);
            r.row("SET", hhmm(su.setMin, off), col::AMBER, F.monoL);
            r.row("DAY", fmt("%dh%02dm", su.dayLenMin / 60, su.dayLenMin % 60));
        }
        r.w = d.w;
        r.row("NOON", hhmm(su.noonMin, off));
        if (su.civilDawn >= 0) r.row("CIVIL", hhmm(su.civilDawn, off) + "-" + hhmm(su.civilDusk, off));
        r.row("POS", fmt("el %+.1f\xC2\xB0  az %03.0f\xC2\xB0 ", su.alt, su.az) + cardinal16(su.az), su.alt > 0 ? col::GREEN : col::MUTED);
    } else {
        const MoonInfo mn = moon(c.ut, la, lo);
        moonDisc(d, cx, cy, R, mn.lit, mn.waxing, la < 0);
        r.row("", moonPhaseName(mn.phase8), col::MOON, F.boldL);
        r.row("LIT", fmt("%d%% %s", (int)std::lround(mn.lit * 100), mn.waxing ? "waxing" : "waning"));
        r.row("AGE", fmt("%.1f days", mn.age));
        r.w = d.w;
        r.row("RISE", mn.hasRise ? hhmm(mn.riseMin, off) : std::string("--:--"));
        r.row("SET", mn.hasSet ? hhmm(mn.setMin, off) : std::string("--:--"));
        r.row("POS", fmt("el %+.1f\xC2\xB0  az %03.0f\xC2\xB0", mn.alt, mn.az), mn.alt > 0 ? col::GREEN : col::MUTED);
        r.row("DIST", fmt("%.0f km", mn.distKm), col::MUTED);
    }
}

// ================================================================ otras paginas: el texto de la pantalla del tracker
static void pText(const D& d, const Ctx& c, int page, std::string& title, std::string& right) {
    const proto::Screen& s = c.m->screen;
    title = pageTitle(page);
    right = "";
    if (!s.ok || s.p != page) { d.text(d.w / 2, d.h / 3, "Waiting for the tracker...", F.txt, col::MUTED, CENTER); return; }
    if (!s.title.empty()) title = s.title;
    right = s.right;
    int y = 0;
    for (const std::string& row : s.rows) {
        if (y + lineH(F.mono) > d.h) break;
        d.text(0, y, row, F.mono, col::TEXT, LEFT, d.w);
        y += lineH(F.mono) + 2;
    }
}

// ================================================================ RADIO (emisora por CAT, src/radiocat.*)
// Teclas de la pagina RADIO (la ultima dibujada), para radioHitAt
struct RBtn { int x, y, w, h, id; };
static RBtn rbtn[12];
static int rbtnN = 0;
const char* const RADIO_MODES[6] = {"LSB", "USB", "CW", "AM", "FM", "PKTUSB"};
int radioHitAt(int x, int y) {
    for (int i = 0; i < rbtnN; i++)
        if (x >= rbtn[i].x && x < rbtn[i].x + rbtn[i].w && y >= rbtn[i].y && y < rbtn[i].y + rbtn[i].h) return rbtn[i].id;
    return -1;
}
static std::string radioMode(const std::string& m) { return m == "PKTUSB" ? "DATA" : m.rfind("PKT", 0) == 0 ? "DATA-" + m.substr(3) : m; }
static std::string stepName(int hz) { return hz >= 1000 ? fmt("%dk", hz / 1000) : fmt("%d", hz); }

// Como la pagina CAT de la caja del rotor y la seccion Radio (CAT) de la app: tarjeta con la emisora, la frecuencia y las
// pastillas de modo / VFO / RX-TX, el S-meter IARU y las teclas (- paso + A/B y los modos si caben)
static void pRadio(const D& d, const Ctx& c, std::string& title, std::string& right) {
    const RadioInfo& r = c.radio;
    title = "RADIO";
    rbtnN = 0;
    const int bi = hamBandOf(r.freq);
    right = r.ptt ? "TX" : r.link && bi >= 0 ? hamBand(bi).name : "";
    if (!r.on) { d.text(d.w / 2, d.h / 2 - lineH(F.txt) / 2, "No radio CAT link", F.txt, col::MUTED, CENTER); return; }
    const bool ok = r.link && r.freq;
    const int pad = SZ == Size::S ? 6 : 10, rad = SZ == Size::S ? 8 : 10;
    // ---- tarjeta
    const std::string fq = ok ? fmtRadioFreq(r.freq) : "---.---.---";
    const int mhzW = textW("MHz", F.lab) + 6;
    const lv_font_t* ff = textW(fq.c_str(), F.huge) + mhzW <= d.w - 2 * pad ? F.huge : F.big;
    const int pillH = lineH(F.lab) + 4;
    const int cardH = pad + lineH(F.lab) + lineH(ff) + pillH + pad;
    d.fill(0, 0, d.w, cardH, col::BTN_LINE, rad);
    d.fill(1, 1, d.w - 2, cardH - 2, col::CARD, rad - 1);
    const int dotR = SZ == Size::S ? 4 : 5;
    d.disc(d.w - pad - dotR, pad + lineH(F.lab) / 2, dotR, r.link ? col::GREEN : col::RED);
    d.text(pad, pad, r.rig.empty() ? std::string("Radio") : r.rig, F.lab, col::MUTED, LEFT, d.w - 3 * pad - 2 * dotR);
    int y = pad + lineH(F.lab);
    const int fw = textW(fq.c_str(), ff), fx = (d.w - fw - mhzW) / 2;
    d.text(fx, y, fq, ff, !ok ? col::MUTED : r.ptt ? col::RED : col::TEXT);
    d.text(fx + fw + 6, y + lineH(ff) - lineH(F.lab) - lineH(ff) / 8, "MHz", F.lab, col::MUTED);
    y += lineH(ff);
    int px = pad;
    auto pill = [&](const std::string& t, uint32_t bg, uint32_t fg) {
        const int w = textW(t.c_str(), F.lab) + (SZ == Size::S ? 12 : 16);
        if (px + w > d.w - pad) return;
        d.fill(px, y, w, pillH, bg, pillH / 2);
        d.text(px + w / 2, y + 2, t, F.lab, fg, CENTER);
        px += w + 6;
    };
    pill(ok && !r.mode.empty() ? radioMode(r.mode) : "--", col::BTN, col::TEXT);
    pill(std::string("VFO ") + r.vfo, col::BTN, col::TEXT);
    pill(r.ptt ? "TX" : "RX", r.ptt ? col::RED : col::SHADE, r.ptt ? 0xFFFFFF : col::TEXT);
    if (r.split && r.txFreq) {
        const std::string t = "TX " + fmtRadioFreq(r.txFreq);
        if (px + textW(t.c_str(), F.lab) <= d.w - pad) d.text(d.w - pad, y + 2, t, F.lab, r.ptt ? col::RED : col::AMBER, RIGHT);
    }
    if (r.ptt) d.fill(pad, cardH - 5, d.w - 2 * pad, 3, col::RED, 1);
    y = cardH + (SZ == Size::S ? 6 : 10);
    // ---- S-meter
    y += sMeterBar(d, 2, y, d.w - 4, ok ? r.smeter : -1) + (SZ == Size::S ? 6 : 10);
    // ---- teclas
    const int statusH = lineH(F.lab) + 2;
    const int bh = SZ == Size::S ? 30 : SZ == Size::M ? 36 : 46, gap = SZ == Size::S ? 4 : 6;
    auto button = [&](int x, int yy, int w, const std::string& t, int id, bool sel, const lv_font_t* f) {
        d.fill(x, yy, w, bh, sel ? col::GREEN : col::BTN_LINE, rad);
        if (!sel) d.fill(x + 1, yy + 1, w - 2, bh - 2, col::BTN, rad - 1);
        d.text(x + w / 2, yy + (bh - lineH(f)) / 2, t, f, sel ? col::BG : ok ? col::TEXT : col::FAINT, CENTER, w - 4);
        if (rbtnN < 12) rbtn[rbtnN++] = {x, yy, w, bh, id};
    };
    if (y + bh + statusH <= d.h) {                                 // - | paso | + | A/B
        const int u = (d.w - 3 * gap) * 2 / 9;                     // 2 + 3 + 2 + 2 novenos
        const int w0 = u, w1 = d.w - 3 * gap - 3 * u;
        int x = 0;
        button(x, y, w0, "-", 0, false, F.boldL); x += w0 + gap;
        button(x, y, w1, "Step " + stepName(r.step), 1, false, F.txt); x += w1 + gap;
        button(x, y, w0, "+", 2, false, F.boldL); x += w0 + gap;
        button(x, y, d.w - x, "A / B", 3, false, F.txt);
        y += bh + gap;
    }
    const int per = d.w >= 400 ? 6 : 3;
    const int rows = per == 6 ? 1 : 2;
    if (y + rows * bh + (rows - 1) * gap + statusH <= d.h) {      // modos
        const int w = (d.w - (per - 1) * gap) / per;
        for (int i = 0; i < 6; i++) {
            const int rr = i / per, cc = i % per;
            const std::string m = r.mode;
            const bool sel = ok && (m == RADIO_MODES[i] || (i == 5 && m.rfind("PKT", 0) == 0));
            button(cc * (w + gap), y + rr * (bh + gap), cc == per - 1 ? d.w - cc * (w + gap) : w, radioMode(RADIO_MODES[i]), 10 + i, sel, F.txt);
        }
        y += rows * (bh + gap);
    }
    // ---- estado del enlace
    if (y + lineH(F.lab) <= d.h)
        d.text(0, d.h - lineH(F.lab), r.status, F.lab, r.link ? col::MUTED : col::AMBER, LEFT, d.w);
}

// ================================================================
int subViews(int page, const Ctx& c) {
    switch (page) {
        case P_LAST: return 2;
        case P_GPS: return 2;
        case P_CLOCK: return 4;                                     // reloj, sol, luna y mareas
        case P_WX: return wxViewCount(c);
        case P_RADAR: case P_AIS: case P_APRSRADAR: case P_TEAM: return 2;   // radar y lista
        case P_SAT: return c.m->info.capSatFr || !c.m->satFrames.empty() ? 3 : 2;   // cielo, lo recibido y las tramas (3 = una trama)
        case P_SSDV: return c.camOk ? 3 : 2;                        // imagen, estado y la foto de la camara (3.5B-C)
        case P_CW: return c.key.supported && c.key.on ? 2 : 1;      // escucha del tracker y manipulador de la pantalla
        case P_NAVTEX: return 2;                                    // lista y texto (se cambia tocando un mensaje)
        default: return 1;
    }
}

bool nativePage(int p) {
    return p == P_MAIN || p == P_MSG || p == P_LAST || p == P_LIST || p == P_GPS || p == P_COMPASS || p == P_ALT || p == P_WX || p == P_CLOCK || p == P_ROT || p == P_WIND || p == P_RADAR || p == P_AIS || p == P_APRSRADAR || p == P_TEAM || p == P_SAT || p == P_DAP || p == P_CW || p == P_FM || p == P_BCAST || p == P_SSDV || p == P_NAVTEX || p == P_RADIO;
}

void drawPage(const D& d, int page, const Ctx& c, std::string& title, std::string& right) {
    switch (page) {
        case P_MAIN: pMain(d, c, title, right); break;
        case P_MSG: pMsgs(d, c, title, right); break;
        case P_LAST: pLast(d, c, title, right); break;
        case P_LIST: pList(d, c, title, right); break;
        case P_GPS: pGps(d, c, title, right); break;
        case P_COMPASS: pCompass(d, c, title, right); break;
        case P_ALT: pAlt(d, c, title, right); break;
        case P_WX: pWx(d, c, title, right); break;
        case P_CLOCK: pClock(d, c, title, right); break;
        case P_ROT: pRot(d, c, title, right); break;
        case P_WIND: pWind(d, c, title, right); break;
        case P_RADAR: case P_AIS: pRadar(d, c, title, right); break;
        case P_APRSRADAR: pAprsRadar(d, c, title, right); break;
        case P_TEAM: pGm(d, c, title, right); break;
        case P_SAT: pSat(d, c, title, right); break;
        case P_DAP: pDap(d, c, title, right); break;
        case P_CW: pCw(d, c, title, right); break;
        case P_FM: pFm(d, c, title, right); break;
        case P_BCAST: pBcast(d, c, title, right); break;
        case P_SSDV: pSsdv(d, c, title, right); break;
        case P_NAVTEX: pNavtex(d, c, title, right); break;
        case P_RADIO: pRadio(d, c, title, right); break;
        default: pText(d, c, page, title, right); break;
    }
}

}  // namespace tscr
