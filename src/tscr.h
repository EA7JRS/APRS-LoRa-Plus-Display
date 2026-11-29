/*
 * Copyright (C) 2026 Manuel - EA7JRS
 * SPDX-License-Identifier: GPL-3.0-or-later
 *
 * Pantalla del tracker (placas pequenas 1.69, 2.8B y 3.5B): las paginas del tracker dibujadas aqui con sus datos (BLE) y los de
 * la propia pantalla (reloj, red). Cabecera como la del tracker (bateria, titulo, dato de la derecha), la pagina, puntos de
 * pagina y tres teclas: anterior, OK (menu de la pagina, como la pulsacion larga del tracker) y siguiente. Tocar la cabecera
 * vuelve a la interfaz de pestanas; tocar la pagina cambia de vista (GPS / cielo, reloj / sol / luna...).
 */
#pragma once
#include "protocol.h"
#include "store.h"
#include "aistargets.h"
#include "navtex.h"
#include "tides.h"

#if defined(BOARD_LCD35B) || defined(BOARD_LCD28B) || defined(BOARD_LCD169) || defined(BOARD_AMOLED206) || defined(TSCR_PREVIEW)
#define TSCR_ENABLED 1
#endif

namespace tscr {
// startOn: abrir al acabar la bienvenida; save: guarda la eleccion (se llama al entrar y al salir)
void begin(proto::Model* model, bool startOn, void (*save)(bool on));
void setLocal(const plotter::DataStore* store, const char* (*sourceName)(plotter::Source));   // red propia (pestana Network)
void setLanAis(const plotter::AisTargets* t);                    // blancos AIS de la red propia (radar)
// NAVTEX de la red propia (boat::navtex): mensajes, alarma de busqueda y salvamento y su reconocimiento
void setNavtex(const plotter::NavtexLog* log, bool (*alarm)(), void (*ack)());
void setNetAlerts(const std::vector<plotter::Alert>* alerts, const plotter::SpaceWx* space);
void setClockSource(const char* (*fn)());
void setTides(const tide::Curve* net, const char* (*status)());   // Open-Meteo por la WiFi propia (tides_net)
bool wantsTides();             // la vista de mareas esta abierta   // GPS / NTP / RTC (tsync)
// Tema de la pantalla del tracker (0 automatico, 1 oscuro, 2 claro, 3 / 4 / 5 nocturno rojo / verde / azul): load / save en Preferences
void setThemeStore(int (*load)(), void (*save)(int));
void show();                    // pasa a la pantalla del tracker
void hide();                    // vuelve a las pestanas
bool active();
bool startPending();            // hay que abrirla al acabar la bienvenida (la llama ui.cpp una vez)
void update();                  // unas veces por segundo (desde ui::update)
void tick();                    // en cada vuelta del bucle: parpadeo de las luces TX / RX / MSG / EMG de la cabecera
bool wantsHeard();              // pagina de estaciones a la vista: refrescar heard mas a menudo
bool wantsMsgs();
bool wantsAis();                // radar AIS a la vista: pedir la lista AIS del tracker
void goPage(int page);          // para el arnes del PC
void openStation(const std::string& call);   // LAST APRS con esa estacion (ventana de emergencia)
void setSub(int sub);
void tapPage();                 // arnes del PC: como tocar la pagina
void okKey();                   // arnes del PC: como pulsar OK
void keyOk();                   // botones fisicos (AMOLED 2.06): OK y pagina siguiente
void keyNext();
}  // namespace tscr
