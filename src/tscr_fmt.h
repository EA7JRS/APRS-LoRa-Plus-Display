/*
 * Copyright (C) 2026 Manuel - EA7JRS
 * SPDX-License-Identifier: GPL-3.0-or-later
 *
 * Pantalla del tracker (placas pequenas): formatos y calculos de las paginas, los mismos que usa el tracker en su pantalla
 * (pages_core.cpp del firmware), en C++ puro para probarlos en el PC (test/test_tscr.cpp).
 */
#pragma once
#include <cstdint>
#include <string>

namespace tf {

// Paginas del tracker (enum Page de pages_utils.cpp del firmware; el orden es el del protocolo "view")
enum Page : int {
    P_MAIN, P_MSG, P_CW, P_CWB, P_WSPR, P_LRF, P_DAP, P_SAT, P_ROT, P_LAST, P_LIST, P_GPS, P_COMPASS, P_ALT, P_WX, P_CLOCK,
    P_LINK, P_BOARD, P_TEAM, P_FM, P_BCAST, P_AIS, P_SSDV, P_RTTY, P_COUNT,
    P_WIND = 30,          // propia de la pantalla: rosa de viento (como el instrumento de viento del plotter), tras TELEMETRY
    P_RADAR = 31,         // propia de la pantalla: radar AIS (como el del plotter), tras STATIONS, si hay blancos
    P_APRSRADAR = 32,     // propia de la pantalla: radar APRS (estaciones oidas con posicion), tras STATIONS
    P_NAVTEX = 33,        // propia de la pantalla: mensajes NAVTEX por la red (NRX de Navtex, el plotter o la app), tras TELEMETRY / WIND
    P_RADIO = 34,         // propia de la pantalla: la emisora por CAT (src/radiocat.*), tras TELEMETRY, si hay enlace
};
const char* pageTitle(int p);                 // "MAIN", "MESSAGES"... como en el tracker
// Alcance del radar AIS (millas): el menor de 0,75 / 1,5 / 3 / 6 / 12 / 24 / 48 que abarca la distancia (con un 10 % de margen)
double radarRange(double nm);
// Alcance del radar APRS (en la unidad de distancia): 1 / 2 / 5 / 10 / 20 / 50 / 100 / 200 / 500 / 1000, con un 10 % de margen
double aprsRange(double d);

enum Units : int { U_METRIC, U_IMPERIAL, U_NAUTICAL };
enum Coord : int { C_DD, C_DDM, C_DMS };

std::string locator(double lat, double lon, int chars = 6);     // Maidenhead (4, 6, 8 o 10 caracteres)
const char* cardinal16(double deg);                             // N NNE NE ...
double wrap360(double deg);
double wrap180(double deg);
std::string age(int seconds);                                    // 42s 5m 3h 2d
std::string duration(int seconds);                               // 2m15s, 45s, 1h05m
std::string dist(double km, int units);                          // 850m 3.83km 12.4km / mi / nm
std::string speed(double kmh, int units);                        // 62km/h, 39mph, 34kn
double altValue(double m, int units);
const char* altUnit(int units);
std::string coord(double deg, bool lat, int format, int ddDecimals = 5);
std::string sMeter(int rssiDbm);                                 // S7, S9, S9+12 (S9 = -93 dBm, 6 dB por unidad)
int sUnits(int rssiDbm);                                         // 0..9, 10+ = S9 y algo
const char* hdopQuality(float hdop);                             // IDEAL EXCEL GOOD MODER FAIR POOR
float dewPoint(float tempC, float hum);                          // Magnus
float cloudBaseM(float tempC, float dewC);                       // (T - Td) * 125 m
const char* weekday(int64_t ut);                               // MON TUE ...
// Fecha y hora civiles de un instante Unix
void civil(int64_t ut, int& y, int& mo, int& d, int& h, int& mi, int& s);
int64_t parseIsoUtc(const std::string& iso);                     // "2026-11-05T07:45:00Z" -> Unix; 0 si no vale

// Sol y luna para la pagina CLOCK (con el nucleo del plotter)
struct SunInfo { bool ok = false, polarDay = false, polarNight = false; int riseMin = 0, setMin = 0, noonMin = 0, civilDawn = -1, civilDusk = -1; double alt = 0, az = 0; int dayLenMin = 0; };
struct MoonInfo { double age = 0, lit = 0, alt = 0, az = 0, distKm = 0; int phase8 = 0; bool waxing = true, hasRise = false, hasSet = false; int riseMin = 0, setMin = 0; };
SunInfo sun(int64_t ut, double lat, double lon);              // minutos UTC del dia
MoonInfo moon(int64_t ut, double lat, double lon);
std::string hhmm(int minutesUtc, int offsetMin);                // minutos UTC + desfase -> "07:42"

// Propagacion en HF, las mismas formulas que TELEMETRY > HF del tracker (pages_core.cpp, de sat-aprs): MUF y LUF con el flujo
// solar, la altura del sol aqui, los rayos X y el viento solar de L1; estado de cada banda con el Kp (o el Hp30)
struct HfEstimate { float muf = 0, luf = 0; };
enum HfState { HF_SHUT, HF_FAIR, HF_OPEN, HF_ABSORBED, HF_POOR };
struct HfBand { const char* name; float mhz; };
extern const HfBand HF_BANDS[10];
float hfSfiFromSsn(float ssn);                                   // SFI = 63,7 + 0,728 SSN + 0,00089 SSN^2
float hfWindStorm(float bzNt, float windKms);                    // tormenta 0..9 del campo electrico Ey = -Bz V
float hfEffectiveKp(float geomagKp, float bzNt, float windKms);
HfEstimate hfEstimate(float sfi, double sunElevDeg, double xrayWm2, float bzNt = 1000.0f, float windKms = -1.0f);
HfState hfBandState(float mhz, const HfEstimate& e, float kp);
const char* hfStateShort(HfState s);                             // open fair poor abs shut
double xrayFluxFromClass(const char* cls);                      // "C3.1" -> 3.1e-6 W/m2

// Bandas de aficionado de HF a 70 cm (IARU R1) para el CAT: nombre, limites y la frecuencia de partida al elegirla (FT8)
struct HamBand { const char* name; uint64_t lo, hi, dial; };
int hamBandCount();
const HamBand& hamBand(int i);
int hamBandOf(uint64_t hz);                                      // -1 = fuera de las bandas
std::string fmtRadioFreq(uint64_t hz);                           // 14074000 -> "14.074.000"; 432174000 -> "432.174.000"

}  // namespace tf
