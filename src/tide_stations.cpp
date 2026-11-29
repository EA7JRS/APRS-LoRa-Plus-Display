/*
 * Copyright (C) 2026 Manuel - EA7JRS
 * SPDX-License-Identifier: GPL-3.0-or-later
 *
 * Puertos con constantes armonicas para el calculo propio de mareas. Vacia hasta tener los datos: la generara
 * tools/make_tides.py desde TICON-3 (Hart-Davis, Dettmering y Seitz, 2022, DGFI-TUM; PANGAEA, doi:10.1594/PANGAEA.951610,
 * CC BY 4.0). Sin puertos, la pagina de mareas usa el IHM o Open-Meteo.
 */
#include "tides.h"

namespace tide {
static const Station NONE_[1] = {{"", 0, 0, 0, nullptr, 0}};
const Station* const STATIONS = NONE_;
const int STATIONS_N = 0;
}  // namespace tide
