/*
 * Copyright (C) 2026 Manuel - EA7JRS
 * SPDX-License-Identifier: GPL-3.0-or-later
 *
 * Placa de la pantalla: una por entorno de PlatformIO (-DBOARD_...). Cada placa vive en src/board_<placa>.cpp;
 * lo comun (expansor TCA9554, tactiles GT911 / FT6336 / CST816, panel SPI con DMA, panel RGB) en src/board_common.*.
 * Pines y lo que esta sin verificar de cada placa: docs/HARDWARE.md.
 */
#pragma once
#include <Arduino.h>

#if defined(BOARD_LCD7B)          // Waveshare ESP32-S3-Touch-LCD-7B: 7", RGB 1024x600, GT911
#ifdef UI_RADIO                   // la misma placa con la interfaz tipo emisora (7B v2)
#define BOARD_ENV "waveshare_lcd7b_v2"
#else
#define BOARD_ENV "waveshare_lcd7b"
#endif
#define BOARD_W 1024
#define BOARD_H 600
#elif defined(BOARD_LCD7)         // Waveshare ESP32-S3-Touch-LCD-7 (sin B): 7", RGB 800x480, GT911, expansor CH422G
#ifdef UI_RADIO                   // con la interfaz tipo emisora a escala (LCD-7 v2)
#define BOARD_ENV "waveshare_lcd7_v2"
#else
#define BOARD_ENV "waveshare_lcd7"
#endif
#define BOARD_W 800
#define BOARD_H 480
#elif defined(BOARD_LCD35B)       // Waveshare ESP32-S3-Touch-LCD-3.5B / 3.5B-C: 3,5", AXS15231B QSPI 320x480 en horizontal
#define BOARD_ENV "waveshare_lcd35b"
#define BOARD_W 480
#define BOARD_H 320
#define BOARD_FRAME_PUSH 1        // el panel solo admite la pantalla entera desde la fila 0: board::frameEnd() al acabar cada cuadro
#elif defined(BOARD_LCD28B)       // Waveshare ESP32-S3-Touch-LCD-2.8B: 2,8", ST7701 RGB 480x640 en vertical, GT911
#define BOARD_ENV "waveshare_lcd28b"
#define BOARD_W 480
#define BOARD_H 640
#elif defined(BOARD_LCD169)       // Waveshare ESP32-S3-Touch-LCD-1.69: 1,69", ST7789V2 SPI 240x280, CST816T
#define BOARD_ENV "waveshare_lcd169"
#define BOARD_W 240
#define BOARD_H 280
#elif defined(BOARD_AMOLED206)    // Waveshare ESP32-S3-Touch-AMOLED-2.06: 2,06", CO5300 QSPI 410x502 en vertical, FT3168
#define BOARD_ENV "waveshare_amoled206"
#define BOARD_W 410
#define BOARD_H 502
#define BOARD_EVEN_AREAS 1        // el CO5300 quiere ventanas que empiecen en par y con ancho y alto pares
#else
#error "Falta la placa: -DBOARD_LCD7B, -DBOARD_LCD7, -DBOARD_LCD35B, -DBOARD_LCD28B, -DBOARD_LCD169 o -DBOARD_AMOLED206 (ver platformio.ini)"
#endif

namespace board {
constexpr int W = BOARD_W, H = BOARD_H;
constexpr const char* ENV = BOARD_ENV;

// Arranca alimentacion, expansor, panel, tactil y luz de fondo. false si algo falla (el motivo sale por el puerto serie).
bool begin();

// Buffer de dibujo de LVGL (PSRAM en los paneles RGB, RAM interna con DMA en los SPI). Lineas por buffer: drawLines().
void* allocDrawBuffer(size_t bytes);
int drawLines();
// Los paneles SPI quieren el RGB565 con el byte alto primero (LVGL lo da al reves): hay que darle la vuelta antes de draw().
bool swapBytes();

// Vuelca un rectangulo RGB565 al panel. Cuando el buffer ya se puede reutilizar llama a la funcion de setDrawDone()
// (al momento en los RGB; al acabar el DMA en los SPI).
void setDrawDone(void (*cb)());
void draw(int x1, int y1, int x2, int y2, void* pixels);
#ifdef BOARD_FRAME_PUSH
// 3.5B: draw() deja el rectangulo en una copia de la pantalla; esto manda al panel lo cambiado (desde la fila 0) al acabar el cuadro
void frameEnd();
#endif

// Tactil: 1 = dedo puesto (x, y en pixeles de la pantalla), 0 = soltado, -1 = sin dato nuevo.
int touch(int& x, int& y);

// microSD de las placas de 7" (SPI: SCK 12, MISO 13, MOSI 11): su CS cuelga del expansor. true = seleccionada.
bool sdSelect(bool on);

// Luz de fondo, 0..100 (0 = apagada). En la AMOLED, el brillo del panel.
void setBacklight(int percent);

// Reloj propio de la placa (PCF85063 en 0x51 de las 1.69, 2.8B, 3.5B y AMOLED 2.06): hora Unix UTC. false si no hay reloj o perdio la hora.
bool rtcGet(int64_t& t);
bool rtcSet(int64_t t);
// Bateria de la propia pantalla (1.69: divisor en GPIO1; 3.5B y AMOLED 2.06: AXP2101). -1 = sin bateria o sin dato.
int batteryPct();
bool charging();
// Zumbador de solo encendido / apagado (2.8B: P7 del TCA9554); llamar solo desde loop() (bus I2C del tactil)
bool hasBuzzer();
void buzzer(bool on);
// 7B y LCD-7: las patillas 19 / 20 al transceptor CAN (EXIO5 alto) o al USB nativo; false en las demas
bool setCanMode(bool can);
}
