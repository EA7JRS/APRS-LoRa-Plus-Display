/*
 * Copyright (C) 2026 Manuel - EA7JRS
 * SPDX-License-Identifier: GPL-3.0-or-later
 *
 * Mareas para la pagina MAREAS de la pantalla del tracker. C++ puro (test/test_tides.cpp). Tres fuentes, por orden:
 *   1. IHM (Instituto Hidrografico de la Marina): prediccion oficial de los puertos espanoles (pendiente del formato).
 *   2. Calculo armonico propio, sin internet: constantes de cada puerto (TICON-3, CC BY 4.0, cuando esten en el firmware)
 *      con los argumentos astronomicos y las correcciones nodales clasicas (Schureman).
 *   3. Open-Meteo Marine (CC BY 4.0): nivel del mar por horas en cualquier costa, con la marea y el efecto de la presion.
 *      No vale para navegar en costa (lo dice Open-Meteo).
 * Las tres acaban en una curva (Curve) de la que salen la altura de ahora, si sube o baja, y las pleamares y bajamares.
 */
#pragma once
#include <cstdint>
#include <string>
#include <vector>

namespace tide {

enum class Source : uint8_t { None, Ihm, Harmonic, OpenMeteo };
const char* sourceName(Source s);              // "IHM", "HARM", "OPEN-METEO"

struct Curve {
    Source src = Source::None;
    std::string place;                         // puerto o "lat, lon"
    double lat = 0, lon = 0;                   // de la prediccion (puerto o celda del modelo)
    int64_t t0 = 0;                            // hora Unix UTC de la primera muestra
    int step = 3600;                           // segundos entre muestras
    std::vector<float> h;                      // metros (sobre el nivel medio o el cero del puerto, segun la fuente)
    bool ok() const { return h.size() >= 3; }
    int64_t end() const { return t0 + (int64_t)(h.size() - 1) * step; }
};

struct Extreme { int64_t t = 0; float h = 0; bool high = false; };

// Altura en t (interpolacion cubica de Catmull-Rom entre muestras); false fuera de la curva
bool heightAt(const Curve& c, int64_t t, float& h);
// +1 sube, -1 baja, 0 sin dato (pendiente de la curva en t)
int trend(const Curve& c, int64_t t);
// Pleamares y bajamares entre from y to, con la hora afinada por una parabola sobre las tres muestras del extremo
std::vector<Extreme> extremes(const Curve& c, int64_t from, int64_t to);

// ---- Open-Meteo Marine
std::string openMeteoUrl(double lat, double lon, int days = 2);   // ayer, hoy y manana: unos 1,5 KB
// Respuesta con "timeformat=unixtime": {"latitude":..,"longitude":..,"hourly":{"time":[...],"sea_level_height_msl":[...]}}
bool parseOpenMeteo(const char* json, Curve& c);

// ---- Calculo armonico
// Una componente: nombre (como en TICON: M2, S2, K1, O1...), amplitud (m) y fase de Greenwich (grados, UTC)
struct Constituent { const char* name; float amp; float phase; };
struct Station {
    const char* name;
    double lat, lon;
    float z0;                                  // nivel medio sobre el cero (m)
    const Constituent* c;
    int n;
};
// Velocidad angular (grados / hora) de una componente conocida; < 0 si no se conoce
double speedDegH(const char* name);
// Altura en t (m): z0 + suma de f * A * cos(V + u - G). unknown: componentes sin calcular (nombre que no se conoce)
double predict(const Station& s, int64_t t, int* unknown = nullptr);
Curve predictCurve(const Station& s, int64_t t0, int hours, int stepS = 600);
// Argumentos astronomicos medios (grados) en t: s luna, h sol, p perigeo lunar, N nodo, p1 perigeo solar
void astroArgs(int64_t t, double& s, double& h, double& p, double& N, double& p1);

// Tabla de puertos con constantes (src/tide_stations.cpp, generada por tools/make_tides.py desde TICON-3) y el mas
// cercano a menos de maxKm (nullptr si no hay)
extern const Station* const STATIONS;
extern const int STATIONS_N;
const Station* nearest(double lat, double lon, double maxKm, double& km, const Station* table = STATIONS, int n = STATIONS_N);

// Coeficiente aproximado del dia (fuerza generadora de marea frente a la de sicigia media, = 100; ephem del plotter)
int coefficient(int64_t t);
const char* coefficientName(int coef);         // "spring" (vivas) >= 90, "neap" (muertas) <= 55, "" entre medias

}  // namespace tide
