/*
 * Copyright (C) 2026 Manuel - EA7JRS
 * SPDX-License-Identifier: GPL-3.0-or-later
 */
#include "tides_net.h"
#include "net.h"            // lib/aprs_links: consulta HTTPS de una vez en la tarea de red
#include <Arduino.h>
#include <cmath>

namespace tidenet {

static tide::Curve cur;
static char st[40] = "";
static uint32_t askedMs = 0, gotMs = 0;
static bool pending = false;
static double askLat = 0, askLon = 0;
static char body[2048];

const tide::Curve& curve() { return cur; }
const char* status() { return st; }

static double km(double a1, double o1, double a2, double o2) {
    const double r = M_PI / 180, dl = (a2 - a1) * r, dn = (o2 - o1) * r;
    const double h = sin(dl / 2) * sin(dl / 2) + cos(a1 * r) * cos(a2 * r) * sin(dn / 2) * sin(dn / 2);
    return 12742.0 * atan2(sqrt(h), sqrt(1 - h));
}

void loop(bool wifi, bool havePos, double lat, double lon, bool wanted) {
#ifndef UI_RADIO
    const uint32_t now = millis();
    if (pending) {
        int code = 0;
        if (net::takeGet(code, body, sizeof body)) {
            pending = false;
            tide::Curve c;
            if (code == 200 && tide::parseOpenMeteo(body, c)) { cur = c; gotMs = now; st[0] = 0; }
            else if (code == 200) snprintf(st, sizeof st, "no sea level here");
            else snprintf(st, sizeof st, code < 0 ? "no connection" : "error %d", code);
        } else if (now - askedMs > 60000) pending = false;          // la tarea de red no contesto: se vuelve a pedir
        return;
    }
    if (!havePos) { if (!cur.ok()) snprintf(st, sizeof st, "no position"); return; }
    if (!wifi) { if (!cur.ok()) snprintf(st, sizeof st, "needs Wi-Fi (Network tab)"); return; }
    const bool moved = cur.ok() && km(lat, lon, askLat, askLon) > 15;
    const bool stale = !cur.ok() || now - gotMs > 3 * 3600000UL;
    const uint32_t gap = st[0] && !cur.ok() ? (wanted ? 120000UL : 600000UL) : 0;   // tras un fallo: 2 min a la vista, 10 si no
    if ((stale || moved) && (!askedMs || now - askedMs > (gap ? gap : 30000UL))) {
        if (net::requestGet(tide::openMeteoUrl(lat, lon).c_str())) {
            pending = true;
            askedMs = now;
            askLat = lat; askLon = lon;
            if (!cur.ok()) snprintf(st, sizeof st, "downloading");
        }
    }
#else
    (void)wifi; (void)havePos; (void)lat; (void)lon; (void)wanted;
#endif
}

}  // namespace tidenet
