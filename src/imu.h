/*
 * Copyright (C) 2026 Manuel - EA7JRS
 * SPDX-License-Identifier: GPL-3.0-or-later
 *
 * IMU QMI8658 de las placas pequenas (3.5B, 2.8B, 1.69, AMOLED 2.06) en el bus I2C de la placa (0x6B o 0x6A; WHO_AM_I 0x05).
 * Solo el acelerometro (+-4 g, 117 Hz): inclinacion (cabeceo y alabeo, con cero ajustable) y el gesto de levantar la muneca.
 *   - Levantar para encender (AMOLED y 1.69, las de reloj): con la pantalla apagada, pasar de vertical a horizontal la enciende.
 *   - Inclinacion al tracker: la orden "att" del inclinometro del soporte del rotor (la misma que manda la app con el movil),
 *     una vez por segundo, solo con el tracker enlazado y el rotor activado (caps.rotor). Apagado de serie.
 * Se lee desde loop() (el bus es el del tactil). Preferences "display": imuWake, imuAtt, imuP0, imuR0.
 */
#pragma once
#include <cstdint>
#include "protocol.h"

namespace imu {

bool begin();                  // false si la placa no tiene o no responde
bool present();
void loop(const proto::Model& m, bool linked);
bool tilt(float& pitch, float& roll);   // grados, ya con el cero; false sin datos
float temperature();           // grados C (del chip)
bool wakeOn();                 // levantar para encender
void setWake(bool on);
bool attOn();                  // inclinacion al tracker
void setAtt(bool on);
void zero();                   // la posicion de ahora pasa a ser 0 / 0
bool watchBoard();             // la placa es de reloj (tiene sentido levantar para encender)

}  // namespace imu
