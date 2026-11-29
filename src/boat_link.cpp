/*
 * Copyright (C) 2026 Manuel - EA7JRS
 * SPDX-License-Identifier: GPL-3.0-or-later
 */
#include "boat_link.h"
#include <cstring>

#include <Arduino.h>
#include <Preferences.h>

#include <cmath>
#include <cstdio>

#include "nmea.h"
#include "n2k.h"
#include "marine.h"
#include "sk_link.h"
#include "stream.h"
#include "tsync.h"
#include "astro.h"
#include "geo.h"
#include "poshold.h"
#include "wmm.h"

using namespace plotter;

namespace boat {

static DataStore st_;
static AisTargets tgs;
static Stats st;
static net::Config cfg;
static alertsnet::Config acfg;                                     // avisos oficiales (alerts_net)
static Nmea0183 tcpNmea, udpNmea;
static LineBuffer tcpLine, udpLine, serLine;
static Nmea0183 serNmea;
static plotter::N2kReader n2k;

DataStore& store() { return st_; }
AisTargets& targets() { return tgs; }
const Stats& stats() { return st; }
const net::Config& config() { return cfg; }

const char* sourceName(Source s) {
    switch (s) {
        case Source::Sensor: return "SENS";
        case Source::Can: return "N2K";
        case Source::Uart: return "SER";
        case Source::Tcp: return "LAN";
        case Source::Ble: return "TRK";
        case Source::Internet: return "WEB";
        default: return "-";
    }
}
const char* kindName(int k) {
    switch (k) {
        case net::TCP_NMEA: return "NMEA 0183";
        case net::TCP_GPSD: return "gpsd";
        case net::TCP_SIGNALK: return "Signal K";
        default: return "Off";
    }
}
int defaultPort(int k) { return k == net::TCP_GPSD ? 2947 : k == net::TCP_SIGNALK ? 8375 : 10110; }

// Misma coleccion "display" de Preferences que la paleta
static void load() {
    Preferences p;
    p.begin("display", true);
    snprintf(cfg.ssid, sizeof cfg.ssid, "%s", p.getString("wifiSsid", "").c_str());
    snprintf(cfg.pass, sizeof cfg.pass, "%s", p.getString("wifiPass", "").c_str());
    snprintf(cfg.host, sizeof cfg.host, "%s", p.getString("tcpHost", "").c_str());
    cfg.tcpKind = p.getInt("tcpKind", net::TCP_OFF);
    if (cfg.tcpKind < 0 || cfg.tcpKind >= net::TCP_KINDS) cfg.tcpKind = net::TCP_OFF;
    cfg.tcpPort = p.getInt("tcpPort", 10110);
    cfg.udpPort = p.getInt("udpPort", 0);
    snprintf(cfg.owmKey, sizeof cfg.owmKey, "%s", p.getString("owmKey", "").c_str());
    snprintf(acfg.zones, sizeof acfg.zones, "%s", p.getString("azones", "").c_str());
    snprintf(acfg.country, sizeof acfg.country, "%s", p.getString("acountry", "").c_str());
    p.end();
}

static void applyAlerts() {
    acfg.on = cfg.ssid[0] != 0;                                    // con la WiFi configurada (necesita salida a internet)
    alertsnet::apply(acfg);
}

const alertsnet::Config& alerts() { return acfg; }

void setAlerts(const char* zones, const char* country) {
    snprintf(acfg.zones, sizeof acfg.zones, "%s", zones ? zones : "");
    snprintf(acfg.country, sizeof acfg.country, "%s", country ? country : "");
    for (char* c = acfg.country; *c; c++) *c = (char)toupper((unsigned char)*c);
    Preferences p;
    p.begin("display", false);
    p.putString("azones", acfg.zones);
    p.putString("acountry", acfg.country);
    p.end();
    applyAlerts();
}

void setConfig(const net::Config& c) {
    cfg = c;
    Preferences p;
    p.begin("display", false);
    p.putString("wifiSsid", cfg.ssid);
    p.putString("wifiPass", cfg.pass);
    p.putString("tcpHost", cfg.host);
    p.putInt("tcpKind", cfg.tcpKind);
    p.putInt("tcpPort", cfg.tcpPort);
    p.putInt("udpPort", cfg.udpPort);
    p.putString("owmKey", cfg.owmKey);
    p.end();
    net::apply(cfg);
    applyAlerts();
    Serial.printf("[boat] red: WiFi \"%s\", servidor %s %s:%d, UDP %d\n", cfg.ssid, kindName(cfg.tcpKind), cfg.host[0] ? cfg.host : "(puerta de enlace)",
                  cfg.tcpPort, cfg.udpPort);
}

void begin() {
    load();
    marine::begin();                                                // CAN y RS485 de las placas de 7"
    net::begin();
    net::apply(cfg);
    applyAlerts();
}

void trackerTime(const char* isoUtc) {
    int64_t t;
    if (plotter::isoUtc(isoUtc, t)) tsync::offer(plotter::TimeSource::Gps, t);   // GNSS del tracker (cada 2 s)
}

// Filtro de equipo parado (plotter_core, compartido con el rotor): fondeado, el baile del fix no mueve el barco en la carta
static plotter::PosHold posHold_;

void trackerFix(double lat, double lon, double sogKn, double cogDeg, uint32_t now) {
    double hLat, hLon;
    posHold_.update(lat, lon, sogKn * (1852.0 / 3600.0), hLat, hLon);   // sog en nudos -> m/s
    st_.set(Key::Lat, hLat, Source::Ble, now);
    alertsnet::setPosition(hLat, hLon);                          // avisos oficiales en la posicion del tracker
    st_.set(Key::Lon, hLon, Source::Ble, now);
    st_.set(Key::Sog, sogKn, Source::Ble, now);
    if (sogKn > 0.5) st_.set(Key::Cog, cogDeg, Source::Ble, now);   // parado, el rumbo del GNSS no vale
}

// Signal K: cada linea es un JSON, mucho mas larga que una sentencia NMEA
static void signalK(uint32_t now) {
    static uint8_t buf[512];
    static char sk[4096];
    static int len = 0;
    static bool over = false;
    for (int round = 0; round < 8; round++) {
        int n = net::readTcp(buf, sizeof buf);
        if (n <= 0) break;
        for (int i = 0; i < n; i++) {
            char c = (char)buf[i];
            if (c == '\n') {
                if (!over && len > 0) {
                    sk[len] = 0;
                    sk::Notice nt;
                    st.skValues += (uint32_t)sk::feedLine(sk, now, st_, nt);
                    st.tcpLines++;
                    st.netLastMs = now;
                    if (nt.present) {
                        snprintf(st.skKey, sizeof st.skKey, "%s", nt.key);
                        snprintf(st.skState, sizeof st.skState, "%s", nt.state);
                        snprintf(st.skMessage, sizeof st.skMessage, "%s", nt.message);
                        st.skSeq++;
                    }
                }
                len = 0;
                over = false;
            } else if (c != '\r') {
                if (len < (int)sizeof sk - 1) sk[len++] = c;
                else over = true;                                   // linea demasiado larga: se descarta entera
            }
        }
    }
}

// NAVTEX: NRX -> mensajes; ALR,...,003,A,V = alarma de busqueda y salvamento sin reconocer (Navtex la repite cada 30 s)
static plotter::NrxAssembler nrx;
static plotter::NavtexLog nvLog;
static bool sarAlarm = false;
static uint32_t sarSeenMs = 0;
static void navtexLine(const char* l, uint32_t now) {
    if (!l || strlen(l) < 7) return;
    const char* t = l[0] == '$' || l[0] == '!' ? l + 3 : l + 2;      // tras el emisor ($CR...)
    if (!strncmp(t, "NRX", 3)) {
        if (nrx.feed(l)) {
            plotter::NavtexMessage m;
            while (nrx.take(m)) { nvLog.add(m); if (m.urgent()) { sarAlarm = true; sarSeenMs = now; } }
        }
    } else if (!strncmp(t, "ALR", 3) && strstr(l, ",003,")) {        // $CRALR,hhmmss.00,003,A,V,NAVTEX...: A = activa, V = sin reconocer
        const char* p = strstr(l, ",003,");
        const bool active = p[5] == 'A', unacked = p[7] == 'V';
        sarAlarm = active && unacked;
        sarSeenMs = now;
    }
}
const plotter::NavtexLog& navtex() { return nvLog; }
bool navtexAlarm() { return sarAlarm; }
void ackSar() {
    sarAlarm = false;
    const char* body = "DPACK,003";
    unsigned sum = 0;
    for (const char* q = body; *q; q++) sum ^= (unsigned char)*q;
    char line[32];
    const int n = snprintf(line, sizeof line, "$%s*%02X\r\n", body, sum);
    net::sendTcp(line, n);                                          // el servidor TCP de Navtex admite ACK,003
}

static void nmeaLines(uint32_t now) {
    static uint8_t buf[512];
    for (int pass = cfg.tcpKind == net::TCP_SIGNALK ? 1 : 0; pass < 2; pass++) {
        LineBuffer& lb = pass ? udpLine : tcpLine;
        Nmea0183& rd = pass ? udpNmea : tcpNmea;
        uint32_t& lines = pass ? st.udpLines : st.tcpLines;
        for (int round = 0; round < 4; round++) {
            int n = pass ? net::readUdp(buf, sizeof buf) : net::readTcp(buf, sizeof buf);
            if (n <= 0) break;
            for (int i = 0; i < n; i++) {
                if (!lb.push((char)buf[i])) continue;
                lines++;
                st.netLastMs = now;
                tsync::offerNmea(lb.line());                        // hora del GPS (gpsd, el movil, el plotter...)
                navtexLine(lb.line(), now);
                if (rd.feed(lb.line(), Source::Tcp, now, st_) == NmeaResult::Ais) {
                    tgs.update(rd.ais(), now);
                    st.aisMessages++;
                }
            }
        }
    }
}

// Buses del barco de las placas de 7": NMEA 0183 / AIS por el RS485 y NMEA 2000 por el CAN (marine.*)
static void marineBus(uint32_t now) {
    static uint8_t buf[256];
    for (int round = 0; round < 4; round++) {
        const int n = marine::readSerial(buf, sizeof buf);
        if (n <= 0) break;
        for (int i = 0; i < n; i++) {
            if (!serLine.push((char)buf[i])) continue;
            st.serLines++;
            tsync::offerNmea(serLine.line());
            navtexLine(serLine.line(), now);
            if (serNmea.feed(serLine.line(), Source::Uart, now, st_) == NmeaResult::Ais) { tgs.update(serNmea.ais(), now); st.aisMessages++; }
        }
    }
    uint32_t id;
    uint8_t d[8];
    int len;
    for (int k = 0; k < 32 && marine::readCan(id, d, len); k++) {
        const plotter::N2kResult r = n2k.feedFrame(id, d, len, Source::Can, now, st_);
        if (r == plotter::N2kResult::Ais) { tgs.update(n2k.ais(), now); st.aisMessages++; }
        if (r == plotter::N2kResult::Data || r == plotter::N2kResult::Ais) st.n2kMessages++;
    }
    int64_t t;
    if (n2k.takeUtc(t)) tsync::offer(plotter::TimeSource::Gps, t);  // hora del GNSS del bus
}

// OpenWeatherMap: viento, presion, temperatura... como fuente "internet" y calidad "estimado"
static void weather(uint32_t now) {
    net::Weather w;
    if (!net::takeWeather(w)) return;
    const double kn = 3600.0 / 1852.0;
    auto put = [&](Key k, double v) { if (!std::isnan(v)) st_.set(k, v, Source::Internet, now, Quality::Estimated); };
    put(Key::Tws, w.windMs * kn);
    put(Key::Twd, w.windDeg);
    put(Key::Gust, w.gustMs * kn);
    put(Key::Pressure, w.pressureHpa);
    put(Key::AirTemp, w.tempC);
    put(Key::Humidity, w.humidityPct);
    put(Key::Visibility, w.visibilityM / 1852.0);
    snprintf(st.wxPlace, sizeof st.wxPlace, "%s", w.place);
    st.wxMs = now ? now : 1;
}

void loop(uint32_t now) {
    if (cfg.tcpKind == net::TCP_SIGNALK) signalK(now);
    nmeaLines(now);
    marineBus(now);
    weather(now);
    static uint32_t last = 0;
    if (now - last >= 1000) {                                       // cada segundo: posicion para el tiempo, distancias y CPA
        last = now;
        double la = 0, lo = 0, sog = 0, cog = 0;
        const bool own = st_.get(Key::Lat, now, la) && st_.get(Key::Lon, now, lo);
        if (own) net::setPosition(la, lo);
        st_.get(Key::Sog, now, sog);
        st_.get(Key::Cog, now, cog);
        tgs.compute(own, Mover{{own ? la : 0.0, own ? lo : 0.0}, sog, cog}, now);
        // Rumbo verdadero = magnetico + declinacion del WMM (formulas del plotter) si no llega uno verdadero
        double hm, ht;
        if (own && st_.get(Key::HeadingMag, now, hm) &&
            (!st_.get(Key::Heading, now, ht) || st_.quality(Key::Heading) == plotter::Quality::Computed)) {
            const time_t t = (time_t)tsync::now();
            int y, mo, d; double h;
            plotter::unixToUtc(t > 1767225600 ? (long long)t : 1798761600LL, y, mo, d, h);   // sin hora: 2027.0
            const double dec = plotter::magneticDeclination(la, lo, plotter::decimalYear(y, mo, d, h));
            st_.set(Key::Heading, plotter::norm360(hm + dec), st_.source(Key::HeadingMag, now), now, plotter::Quality::Computed);
        }
    }
}
}
