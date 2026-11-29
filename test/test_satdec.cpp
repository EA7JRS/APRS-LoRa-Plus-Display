/*
 * Copyright (C) 2026 Manuel - EA7JRS
 * SPDX-License-Identifier: GPL-3.0-or-later
 *
 * Pruebas de la telemetria de los satelites (src/satdec.*).
 *   g++ -std=c++17 -Wall -Wextra -I src test/test_satdec.cpp src/satdec.cpp -o /tmp/test_satdec && /tmp/test_satdec
 */
#include "satdec.h"
#include <cstdio>
#include <cstring>
#include <string>
#include <vector>

static int fails = 0, checks = 0;
#define CHECK(c) do { checks++; if (!(c)) { fails++; std::printf("FALLO %s:%d %s\n", __FILE__, __LINE__, #c); } } while (0)

// direccion AX.25: 6 letras desplazadas, SSID, bit de fin y bit H
static void addAddr(std::vector<uint8_t>& v, const char* call, int ssid, bool last, bool h = false) {
    size_t i = 0;
    for (; i < 6 && call[i]; i++) v.push_back((uint8_t)(call[i] << 1));
    for (; i < 6; i++) v.push_back(' ' << 1);
    v.push_back((uint8_t)(0x60 | (ssid << 1) | (last ? 1 : 0) | (h ? 0x80 : 0)));
}
static std::vector<uint8_t> ui(const char* dst, const char* src, int sssid, const char* info, const char* via = nullptr) {
    std::vector<uint8_t> v;
    addAddr(v, dst, 0, false);
    addAddr(v, src, sssid, via == nullptr);
    if (via) addAddr(v, via, 0, true, true);
    v.push_back(0x03); v.push_back(0xF0);
    for (const char* p = info; *p; p++) v.push_back((uint8_t)*p);
    return v;
}
static std::string field(const satdec::Result& r, const char* name) {
    for (const satdec::Field& f : r.fields) if (f.name == name) return f.value;
    return "?";
}

int main() {
    // cabecera AX.25
    {
        std::vector<uint8_t> f = ui("CQ", "EA7JRS", 9, "hello", "ARISS");
        satdec::Ax25 a = satdec::parseAx25(f.data(), f.size());
        CHECK(a.ok && a.dst == "CQ" && a.src == "EA7JRS-9" && a.via.size() == 1 && a.via[0] == "ARISS*");
        CHECK(a.ui && a.pid == 0xF0 && a.infoAt == 23);
        satdec::Result r = satdec::decode("FSK", 25544, f.data(), f.size());
        CHECK(r.decoder == "AX.25" && field(r, "From") == "EA7JRS-9" && field(r, "Via") == "ARISS*" && field(r, "Frame") == "UI F0");
        CHECK(r.text == "hello" && field(r, "Length") == "5" && !r.known);
        satdec::Result ra = satdec::decode("APRS", 25544, f.data(), f.size());     // AFSK 1200 de la T-TWR
        CHECK(ra.decoder == "AX.25" && field(ra, "From") == "EA7JRS-9" && satdec::isAx25Kind("FSK") && !satdec::isAx25Kind("LoRa"));
    }
    // trama I (con PID) y trama S (sin PID)
    {
        std::vector<uint8_t> f;
        addAddr(f, "DST", 0, false); addAddr(f, "SRC", 1, true);
        f.push_back(0x00); f.push_back(0xCF); f.push_back(0x55);
        satdec::Ax25 a = satdec::parseAx25(f.data(), f.size());
        CHECK(a.ok && !a.ui && a.pid == 0xCF && a.infoAt == 16);
        f.resize(14); f.push_back(0x01);
        a = satdec::parseAx25(f.data(), f.size());
        CHECK(a.ok && a.infoAt == 15);
    }
    // basura: no es AX.25
    {
        const uint8_t junk[20] = {0x01, 0xFF, 0x22, 0x33};
        CHECK(!satdec::parseAx25(junk, sizeof junk).ok);
        CHECK(!satdec::parseAx25(junk, 3).ok);
        satdec::Result r = satdec::decode("FSK", 0, junk, sizeof junk);
        CHECK(r.decoder == "FSK (not AX.25)" && r.text.empty() && field(r, "Length") == "20");
        // repetidores sin fin: se corta en el limite y no se lee mas alla
        std::vector<uint8_t> f;
        addAddr(f, "A", 0, false); addAddr(f, "B", 0, false); addAddr(f, "C", 0, false);
        CHECK(!satdec::parseAx25(f.data(), f.size()).ok);
    }
    // telemetria APRS
    {
        std::vector<uint8_t> f = ui("APRS", "SAT1", 0, "T#005,199,000,255,073,123,01101001");
        satdec::Result r = satdec::decode("FSK", 0, f.data(), f.size());
        CHECK(r.decoder.find("APRS telemetry") != std::string::npos);
        CHECK(field(r, "Sequence") == "005" && field(r, "A1") == "199" && field(r, "A5") == "123" && field(r, "Bits") == "01101001");
        std::vector<satdec::Field> t;
        CHECK(!satdec::aprsTelemetry("T#1,abc", t));
        t.clear();
        CHECK(satdec::aprsTelemetry("T#MIC,1.5,2", t) && t.size() == 3 && t[1].value == "1.5");
    }
    // LoRa: texto o binario
    {
        const char* s = "NORBI TLM 12.3V";
        satdec::Result r = satdec::decode("LoRa", 0, (const uint8_t*)s, strlen(s));
        CHECK(r.decoder == "LoRa" && r.text == s);
        const uint8_t b[6] = {0x00, 0x01, 0x80, 0xFF, 0x10, 0x20};
        r = satdec::decode("LoRa", 0, b, sizeof b);
        CHECK(r.text.empty() && field(r, "Length") == "6");
    }
    // volcado hexadecimal
    {
        const uint8_t b[10] = {'H', 'i', 0, 0xFF, 1, 2, 3, 4, 5, 6};
        std::vector<std::string> h = satdec::hexLines(b, sizeof b, 8);
        CHECK(h.size() == 2);
        CHECK(h[0] == "0000  48 69 00 FF 01 02 03 04  Hi......");
        CHECK(h[1] == "0008  05 06                    ..");
        CHECK(satdec::hexLines(b, 0, 8).empty());
    }
    CHECK(satdec::printable((const uint8_t*)"abc\r\n", 5));
    CHECK(!satdec::printable((const uint8_t*)"\x01\x02x", 3));
    CHECK(satdec::known().empty());

    std::printf("%d comprobaciones, %d fallos\n", checks, fails);
    return fails ? 1 : 0;
}
