/*
 * Copyright (C) 2026 Manuel - EA7JRS
 * SPDX-License-Identifier: GPL-3.0-or-later
 *
 * Satelites del tracker al dia sin el movil (ver satupd.h).
 */
#include "satupd.h"
#include <Arduino.h>
#include <HTTPClient.h>
#include <NetworkClientSecure.h>
#include <Preferences.h>
#include <WiFi.h>
#include <mutex>
#include <set>
#include <vector>
#include "satfile.h"
#include "tracker_link.h"

namespace satupd {

static proto::Model* M = nullptr;
static std::mutex mx;
static Status st;                              // lo protege mx
static std::string grp = satfile::DEFAULT_GROUPS;
static int autoD = 3;
// descarga (tarea aparte) -> bucle principal
static volatile bool dlRunning = false, dlDone = false;
static std::string dlText, dlMsg;              // dlText: ya filtrado; dlMsg: resumen o motivo del fallo (los escribe la tarea antes de dlDone)
static std::set<int> favs;
static size_t room = 64000;
// subida
static std::vector<std::string> lines;
static size_t sendIdx = 0;
static uint32_t waitOk = 0, waitErr = 0, sentAt = 0, phaseAt = 0, satAskAt = 0, lastTry = 0, favStart = 0;
static bool wasLinked = false;

static void set(Phase p, const std::string& t, uint32_t done = 0, uint32_t total = 0) {
    std::lock_guard<std::mutex> g(mx);
    st.phase = p; st.text = t; st.done = done; st.total = total;
    phaseAt = millis();
}
Status status() { std::lock_guard<std::mutex> g(mx); return st; }
bool busy() { const Phase p = status().phase; return p == FAVORITES || p == DOWNLOAD || p == SEND; }
static bool linked() { return M && trk::state() == trk::State::Linked && M->info.ok && M->info.capSatFav; }
static bool online() { return WiFi.status() == WL_CONNECTED; }

static void save() {
    Preferences p;
    p.begin("display", false);
    p.putString("satGrp", grp.c_str());
    p.putInt("satAuto", autoD);
    p.end();
}
std::string groups() { return grp; }
void setGroups(const std::string& g) { grp = g; save(); }
int autoDays() { return autoD; }
void setAutoDays(int d) { autoD = d < 0 ? 0 : d > 30 ? 30 : d; save(); }

void begin(proto::Model* m) {
    M = m;
    Preferences p;
    p.begin("display", true);
    grp = p.getString("satGrp", satfile::DEFAULT_GROUPS).c_str();
    autoD = p.getInt("satAuto", 3);
    p.end();
}

// ---- descarga: HTTPS a la PSRAM (las reservas grandes de malloc van alli), luego el filtro
static bool get(const char* url, std::string& out, std::string& err) {
    NetworkClientSecure tls;
    tls.setInsecure();                                       // como el resto de descargas de la pantalla; el tracker valida el archivo
    HTTPClient h;
    h.setFollowRedirects(HTTPC_STRICT_FOLLOW_REDIRECTS);
    h.setTimeout(15000);
    h.setUserAgent("APRS-LoRa-Plus-Display");
    if (!h.begin(tls, url)) { err = "cannot open the address"; return false; }
    const int code = h.GET();
    if (code != 200) { err = "HTTP " + std::to_string(code); h.end(); return false; }
    const int len = h.getSize();
    out.clear();
    out.reserve(len > 0 ? (size_t)len : 262144);
    NetworkClient* s = h.getStreamPtr();
    uint8_t buf[1024];
    uint32_t last = millis();
    while (h.connected() && (len < 0 || out.size() < (size_t)len)) {
        const size_t n = s->available();
        if (n) {
            const int r = s->readBytes(buf, n > sizeof buf ? sizeof buf : n);
            if (r > 0) { out.append((const char*)buf, r); last = millis(); }
            if (out.size() > 4000000) { err = "the file is too big"; h.end(); return false; }
        } else {
            if (millis() - last > 15000) { err = "download timed out"; h.end(); return false; }
            delay(5);
        }
    }
    h.end();
    if (len > 0 && out.size() < (size_t)len) { err = "download cut"; return false; }
    return true;
}

static void dlTask(void*) {
    std::string raw, err;
    bool ok = get(satfile::ALL_URL, raw, err);
    if (!ok) ok = get(satfile::OLD_URL, raw, err);          // como la app: si aun no esta el completo, el de 70 cm
    if (ok) {
        satfile::Filtered f = satfile::filter(raw, grp, favs, room);
        const std::string date = satfile::stamp(raw);
        raw.clear(); raw.shrink_to_fit();
        if (f.count == 0) { ok = false; err = "no satellite of those groups"; }
        else if (const char* bad = satfile::check(f.text, room)) { ok = false; err = bad; }
        else {
            dlText = std::move(f.text);
            char b[96];
            snprintf(b, sizeof b, "%d of %d satellites (%u kB)%s%s%s", f.count, f.total, (unsigned)(dlText.size() / 1024),
                     f.dropped ? ", " : "", f.dropped ? std::to_string(f.dropped).c_str() : "", f.dropped ? " left out" : "");
            dlMsg = std::string(b) + (date.empty() ? "" : "  " + date.substr(0, 10));   // la linea de estado de la subida
        }
    }
    if (!ok) { dlText.clear(); dlMsg = "Download failed: " + err; }
    dlDone = true;
    dlRunning = false;
    vTaskDelete(nullptr);
}

static void startDownload() {
    room = (size_t)(M->info.satMax > 0 ? M->info.satMax : 64000);
    dlDone = false; dlRunning = true;
    set(DOWNLOAD, "Downloading the satellite list...");
    if (xTaskCreatePinnedToCore(dlTask, "satdl", 12288, nullptr, 1, nullptr, 0) != pdPASS) { dlRunning = false; set(FAILED, "Out of memory"); }
}

bool request() {
    if (busy()) return false;
    if (!M || trk::state() != trk::State::Linked) { set(FAILED, "No link with the tracker"); return false; }
    if (!M->info.capSatFav) { set(FAILED, "This tracker has no SAT mode"); return false; }
    if (!online()) { set(FAILED, "No WiFi (Network tab / Settings)"); return false; }
    lastTry = millis();
    favs.clear();
    if (M->sat.nfav > 0) {                                   // los favoritos del tracker: de su lista, por paginas de 40
        M->satList.clear(); M->satListTot = 0;
        trk::send(proto::Cmd("satlist").num("from", 0).num("cnt", 40).str());
        set(FAVORITES, "Reading the tracker's favorites...");
        favStart = millis();
    } else startDownload();
    return true;
}

void loop() {
    if (!M) return;
    const uint32_t now = millis();
    const bool lk = linked();
    if (lk && !wasLinked) satAskAt = 0;
    wasLinked = lk;
    Phase ph = status().phase;
    // el tracker la pide (su menu SAT > Update data): la contesta quien tenga internet
    if (M->netReq == "sat" && lk && online() && !busy()) { M->netReq.clear(); request(); ph = status().phase; }
    // sola: con los TLE del tracker viejos (se pregunta su edad cada 6 h)
    if (lk && autoD > 0 && !busy() && online() && !M->satRx.on) {     // nunca en mitad de un paso (subirlo para el receptor)
        if (!satAskAt || now - satAskAt > 6 * 3600000u) { satAskAt = now; trk::send(proto::cmdSimple("sat")); }
        else if (now - satAskAt > 4000 && now - satAskAt < 6000 && (!lastTry || now - lastTry > 6 * 3600000u)) {
            const bool old = (M->sat.ok && M->sat.tle > autoD) || (!M->sat.ok && M->sat.tot == 0);   // viejos, o sin archivo
            if (old) { lastTry = now; request(); ph = status().phase; }
        }
    }
    if (ph == FAVORITES) {
        if (!lk) { set(FAILED, "Link lost"); return; }
        const int have = (int)M->satList.size();
        if (M->satListTot && have >= M->satListTot) {
            for (const proto::SatEntry& e : M->satList) if (e.fav) favs.insert(e.id);
            startDownload();
        } else if (now - favStart > 20000) {
            set(FAILED, "The tracker does not answer (satlist)");
        } else if (now - phaseAt > 1500) {                    // la pagina siguiente (o la misma otra vez)
            phaseAt = now;
            trk::send(proto::Cmd("satlist").num("from", have).num("cnt", 40).str());
        }
        return;
    }
    if (ph == DOWNLOAD) {
        if (!dlDone) return;
        if (dlText.empty()) { set(FAILED, dlMsg); return; }
        if (!lk) { set(FAILED, "Link lost"); dlText.clear(); return; }
        lines = proto::chunked("satdata", dlText);
        dlText.clear(); dlText.shrink_to_fit();
        sendIdx = 0;
        waitOk = M->satDataOk; waitErr = M->satDataErr;
        trk::send(lines[sendIdx++]);
        sentAt = now;
        set(SEND, dlMsg, 1, (uint32_t)lines.size());
        return;
    }
    if (ph == SEND) {
        if (!lk) { set(FAILED, "Link lost while sending"); lines.clear(); return; }
        if (M->satDataErr != waitErr) {
            set(FAILED, "The tracker refused it: " + M->satDataErrMsg);
            trk::send(proto::Cmd("satdata").text("s", "abort").str());
            lines.clear();
            return;
        }
        if (M->satDataOk != waitOk) {                         // el ok del trozo: el siguiente
            waitOk = M->satDataOk;
            if (sendIdx >= lines.size()) {
                const std::string t = status().text;
                lines.clear();
                set(DONE, "Satellites updated: " + t);
                trk::send(proto::cmdSimple("sat"));
                return;
            }
            trk::send(lines[sendIdx++]);
            sentAt = now;
            std::lock_guard<std::mutex> g(mx);
            st.done = (uint32_t)sendIdx;
            return;
        }
        if (now - sentAt > 15000) {
            set(FAILED, "The tracker does not answer (satdata)");
            trk::send(proto::Cmd("satdata").text("s", "abort").str());
            lines.clear();
        }
    }
}

}  // namespace satupd
