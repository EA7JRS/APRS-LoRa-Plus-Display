/*
 * Copyright (C) 2026 Manuel - EA7JRS
 * SPDX-License-Identifier: GPL-3.0-or-later
 *
 * Telemetria de los satelites (ver satdec.h).
 */
#include "satdec.h"
#include <cstdio>
#include <cstdlib>
#include <cstring>

namespace satdec {

static std::string addr(const uint8_t* a, bool* last, bool* h) {
    std::string s;
    for (int i = 0; i < 6; i++) {
        const char c = (char)(a[i] >> 1);
        if (c != ' ') s += c;
    }
    const int ssid = (a[6] >> 1) & 0x0F;
    if (ssid) s += "-" + std::to_string(ssid);
    if (last) *last = a[6] & 1;
    if (h) *h = a[6] & 0x80;
    return s;
}

static bool addrOk(const uint8_t* a) {
    for (int i = 0; i < 6; i++) {
        if (a[i] & 1) return false;                         // el bit de fin solo va en el byte del SSID
        const char c = (char)(a[i] >> 1);
        if (!(c == ' ' || (c >= 'A' && c <= 'Z') || (c >= '0' && c <= '9'))) return false;
    }
    return true;
}

Ax25 parseAx25(const uint8_t* d, size_t n) {
    Ax25 r;
    if (!d || n < 15) return r;
    size_t p = 0;
    bool last = false;
    if (!addrOk(d) || !addrOk(d + 7)) return r;
    r.dst = addr(d, &last, nullptr);
    if (last) return r;
    r.src = addr(d + 7, &last, nullptr);
    p = 14;
    while (!last) {
        if (p + 7 > n || r.via.size() >= 8 || !addrOk(d + p)) return Ax25{};
        bool h = false;
        std::string v = addr(d + p, &last, &h);
        r.via.push_back(h ? v + "*" : v);
        p += 7;
    }
    if (p >= n) return Ax25{};
    r.ctl = d[p++];
    const bool hasPid = (r.ctl & 1) == 0 || (r.ctl & 0xEF) == 0x03;   // I o UI
    r.ui = (r.ctl & 0xEF) == 0x03;
    if (hasPid) {
        if (p >= n) return Ax25{};
        r.pid = d[p++];
    }
    r.infoAt = p;
    r.ok = true;
    return r;
}

bool printable(const uint8_t* d, size_t n) {
    if (!n) return false;
    size_t bad = 0;
    for (size_t i = 0; i < n; i++) if ((d[i] < 32 || d[i] > 126) && d[i] != '\r' && d[i] != '\n' && d[i] != '\t') bad++;
    return bad * 10 <= n;                                   // hasta un 10 % raro: se toma por texto
}

static std::string asText(const uint8_t* d, size_t n) {
    std::string s;
    for (size_t i = 0; i < n; i++) s += (d[i] >= 32 && d[i] <= 126) ? (char)d[i] : (d[i] == '\r' || d[i] == '\n') ? ' ' : '.';
    while (!s.empty() && s.back() == ' ') s.pop_back();
    return s;
}

std::vector<std::string> hexLines(const uint8_t* d, size_t n, int per) {
    std::vector<std::string> v;
    if (per < 1) per = 8;
    static const char* hx = "0123456789ABCDEF";
    for (size_t o = 0; o < n; o += (size_t)per) {
        char b[8];
        snprintf(b, sizeof b, "%04X ", (unsigned)o);
        std::string l = b, a;
        for (int i = 0; i < per; i++) {
            if (o + i < n) {
                const uint8_t c = d[o + i];
                l += ' '; l += hx[c >> 4]; l += hx[c & 15];
                a += (c >= 32 && c <= 126) ? (char)c : '.';
            } else l += "   ";
        }
        v.push_back(l + "  " + a);
    }
    return v;
}

bool aprsTelemetry(const std::string& info, std::vector<Field>& out) {
    if (info.compare(0, 2, "T#") != 0) return false;
    std::vector<std::string> part;
    std::string cur;
    for (size_t i = 2; i < info.size(); i++) {
        if (info[i] == ',') { part.push_back(cur); cur.clear(); }
        else cur += info[i];
    }
    part.push_back(cur);
    if (part.size() < 2) return false;
    out.push_back({"Sequence", part[0], ""});
    for (size_t i = 1; i < part.size() && i <= 5; i++) {
        char* e = nullptr;
        const double v = strtod(part[i].c_str(), &e);
        if (e == part[i].c_str()) return false;
        char b[24];
        snprintf(b, sizeof b, "%g", v);
        out.push_back({"A" + std::to_string(i), b, ""});
    }
    if (part.size() >= 7) {
        std::string bits = part[6].substr(0, 8);
        for (char c : bits) if (c != '0' && c != '1') return false;
        out.push_back({"Bits", bits, ""});
    }
    return true;
}

// ---- decodificadores por satelite -----------------------------------------------------------------------------------------
// Cada uno recibe el campo de informacion (o el paquete LoRa) y anade campos; devuelve false si la trama no es suya.
// Formatos: los publicados por cada mision. Vacio hasta que se elijan los satelites.
struct Entry { uint32_t norad; const char* name; bool (*fn)(const uint8_t* d, size_t n, std::vector<Field>& out); };
static const Entry TABLE[] = {
    {0, nullptr, nullptr},
};

const std::vector<Known>& known() {
    static std::vector<Known> v;
    if (v.empty())
        for (const Entry& e : TABLE) if (e.fn) v.push_back({e.norad, e.name});
    return v;
}

// Tramas AX.25: "FSK" (G3RUH 9600 de las placas LoRa y de la T-TWR) y "APRS" (AFSK 1200 de la T-TWR)
bool isAx25Kind(const std::string& kind) { return kind == "FSK" || kind == "APRS" || kind == "AFSK"; }

Result decode(const std::string& kind, uint32_t norad, const uint8_t* d, size_t n) {
    Result r;
    const uint8_t* pay = d;
    size_t pn = n;
    if (isAx25Kind(kind)) {
        const Ax25 a = parseAx25(d, n);
        if (a.ok) {
            r.decoder = "AX.25";
            r.fields.push_back({"From", a.src, ""});
            r.fields.push_back({"To", a.dst, ""});
            if (!a.via.empty()) {
                std::string v;
                for (const std::string& x : a.via) v += (v.empty() ? "" : ",") + x;
                r.fields.push_back({"Via", v, ""});
            }
            char b[16];
            if (a.ui) snprintf(b, sizeof b, "UI %02X", a.pid);
            else snprintf(b, sizeof b, "%02X", a.ctl);
            r.fields.push_back({a.ui ? "Frame" : "Control", b, ""});
            pay = d + a.infoAt;
            pn = n - a.infoAt;
        } else r.decoder = "FSK (not AX.25)";
    } else r.decoder = kind.empty() ? "Frame" : kind;
    r.fields.push_back({"Length", std::to_string(pn), "B"});
    // el satelite que se escuchaba, si tiene decodificador propio
    for (const Entry& e : TABLE) {
        if (!e.fn || e.norad != norad) continue;
        std::vector<Field> f;
        if (e.fn(pay, pn, f)) {
            r.decoder = e.name;
            r.known = true;
            r.fields.insert(r.fields.end(), f.begin(), f.end());
        }
        break;
    }
    if (printable(pay, pn)) {
        r.text = asText(pay, pn);
        std::vector<Field> t;
        if (!r.known && aprsTelemetry(r.text, t)) {
            r.decoder += " \xC2\xB7 APRS telemetry";
            r.fields.insert(r.fields.end(), t.begin(), t.end());
        }
    }
    return r;
}

}  // namespace satdec
