/*
 * Copyright (C) 2026 Manuel - EA7JRS
 * SPDX-License-Identifier: GPL-3.0-or-later
 *
 * Waveshare ESP32-S3-Touch-LCD-3.5B (y la 3.5B-C, la misma placa con camara): panel AXS15231B por QSPI (320x480 en vertical,
 * aqui en horizontal 480x320) con el tactil dentro del mismo chip (I2C 0x3B), expansor TCA9554 (0x20; P1 = reset del LCD),
 * luz de fondo por PWM en GPIO6, PMU AXP2101 (0x34), reloj PCF85063 (0x51), IMU QMI8658 (0x6B) y codec ES8311 (0x18) en el
 * I2C compartido (SDA 8, SCL 7). Pines y secuencia de arranque de los ejemplos de Waveshare
 * (waveshareteam/ESP32-S3-Touch-LCD-3.5B: esp-idf/01_factory, bsp_display.c y bsp_touch.c; arduino/10_lvgl_arduino_v9).
 *
 * El AXS15231B por QSPI no deja escribir un rectangulo suelto: los ejemplos de Waveshare mandan la pantalla entera desde la
 * fila 0 (LVGL en modo completo, o franjas seguidas a todo lo ancho). Aqui LVGL sigue dibujando solo lo que cambia, pero en
 * una copia de la pantalla en la PSRAM (ya girada a vertical); al acabar cada cuadro (frameEnd, desde main.cpp) se mandan
 * las filas del panel de la 0 a la ultima que cambio, en franjas por DMA: la primera con RAMWR (0x2C) y las demas con
 * RAMWRC (0x3C, sigue donde se quedo). El giro es por programa: el panel en QSPI no lo hace bien con MADCTL.
 */
#include "board.h"
#if defined(BOARD_LCD35B)
#include "board_common.h"
#include <Wire.h>
#include <driver/spi_master.h>
#include <esp_lcd_panel_io.h>
#include <freertos/semphr.h>
#include <algorithm>

#ifndef LCD_SPI_HZ
#define LCD_SPI_HZ 40000000                                       // el de los ejemplos de Waveshare
#endif
// Giro: 1 = la parte de arriba del dibujo en horizontal hacia el borde derecho del panel en vertical; 3 = el contrario
// (si la imagen y el tactil salen girados 180 grados)
#ifndef LCD35B_ROTATION
#define LCD35B_ROTATION 1
#endif

namespace board {
using namespace common;

constexpr int PIN_SDA = 8, PIN_SCL = 7;
constexpr int PIN_D0 = 1, PIN_D1 = 2, PIN_D2 = 3, PIN_D3 = 4, PIN_CLK = 5, PIN_CS = 12, PIN_BL = 6;
constexpr uint8_t TOUCH = 0x3B;
constexpr int PW = 320, PH = 480;                                 // el panel, en vertical
constexpr int STRIP = 24;                                         // filas del panel por transferencia
static Tca9554 tca;
constexpr uint8_t TCA_LCD_RST = 1 << 1;

static esp_lcd_panel_io_handle_t io = nullptr;
static void (*doneCb)() = nullptr;
static uint16_t* fb = nullptr;                                    // copia de la pantalla en vertical (PSRAM), bytes ya al reves
static uint16_t* strip[2] = {nullptr, nullptr};                   // franjas para el DMA (RAM interna)
static SemaphoreHandle_t freeStrips = nullptr;                    // cuantas franjas estan libres (0..2)
static int dirtyRow = -1;                                         // ultima fila del panel que ha cambiado

static bool onDone(esp_lcd_panel_io_handle_t, esp_lcd_panel_io_event_data_t*, void*) {
    BaseType_t woken = pdFALSE;
    xSemaphoreGiveFromISR(freeStrips, &woken);
    return woken == pdTRUE;
}
static void cmd(uint8_t c, const uint8_t* d = nullptr, size_t n = 0) {
    esp_lcd_panel_io_tx_param(io, (int)((0x02u << 24) | ((uint32_t)c << 8)), d, n);
}

// lcd_init_cmds de bsp_display.c (firmware de fabrica de la 3.5B) y despues MADCTL, COLMOD, 0x20, 0x11 y 0x29 como
// Arduino_AXS15231B. Cada orden: codigo, n, n bytes, espera en ms (0..255).
static const uint8_t INIT[] = {
    0xBB, 8, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x5A, 0xA5, 0,
    0xA0, 17, 0xC0, 0x10, 0x00, 0x02, 0x00, 0x00, 0x04, 0x3F, 0x20, 0x05, 0x3F, 0x3F, 0x00, 0x00, 0x00, 0x00, 0x00, 0,
    0xA2, 31, 0x30, 0x3C, 0x24, 0x14, 0xD0, 0x20, 0xFF, 0xE0, 0x40, 0x19, 0x80, 0x80, 0x80, 0x20, 0xF9, 0x10, 0x02, 0xFF,
        0xFF, 0xF0, 0x90, 0x01, 0x32, 0xA0, 0x91, 0xE0, 0x20, 0x7F, 0xFF, 0x00, 0x5A, 0,
    0xD0, 30, 0xE0, 0x40, 0x51, 0x24, 0x08, 0x05, 0x10, 0x01, 0x20, 0x15, 0x42, 0xC2, 0x22, 0x22, 0xAA, 0x03, 0x10, 0x12,
        0x60, 0x14, 0x1E, 0x51, 0x15, 0x00, 0x8A, 0x20, 0x00, 0x03, 0x3A, 0x12, 0,
    0xA3, 22, 0xA0, 0x06, 0xAA, 0x00, 0x08, 0x02, 0x0A, 0x04, 0x04, 0x04, 0x04, 0x04, 0x04, 0x04, 0x04, 0x04, 0x04, 0x04,
        0x04, 0x00, 0x55, 0x55, 0,
    0xC1, 30, 0x31, 0x04, 0x02, 0x02, 0x71, 0x05, 0x24, 0x55, 0x02, 0x00, 0x41, 0x00, 0x53, 0xFF, 0xFF, 0xFF, 0x4F, 0x52,
        0x00, 0x4F, 0x52, 0x00, 0x45, 0x3B, 0x0B, 0x02, 0x0D, 0x00, 0xFF, 0x40, 0,
    0xC3, 11, 0x00, 0x00, 0x00, 0x50, 0x03, 0x00, 0x00, 0x00, 0x01, 0x80, 0x01, 0,
    0xC4, 29, 0x00, 0x24, 0x33, 0x80, 0x00, 0xEA, 0x64, 0x32, 0xC8, 0x64, 0xC8, 0x32, 0x90, 0x90, 0x11, 0x06, 0xDC, 0xFA,
        0x00, 0x00, 0x80, 0xFE, 0x10, 0x10, 0x00, 0x0A, 0x0A, 0x44, 0x50, 0,
    0xC5, 23, 0x18, 0x00, 0x00, 0x03, 0xFE, 0x3A, 0x4A, 0x20, 0x30, 0x10, 0x88, 0xDE, 0x0D, 0x08, 0x0F, 0x0F, 0x01, 0x3A,
        0x4A, 0x20, 0x10, 0x10, 0x00, 0,
    0xC6, 20, 0x05, 0x0A, 0x05, 0x0A, 0x00, 0xE0, 0x2E, 0x0B, 0x12, 0x22, 0x12, 0x22, 0x01, 0x03, 0x00, 0x3F, 0x6A, 0x18,
        0xC8, 0x22, 0,
    0xC7, 20, 0x50, 0x32, 0x28, 0x00, 0xA2, 0x80, 0x8F, 0x00, 0x80, 0xFF, 0x07, 0x11, 0x9C, 0x67, 0xFF, 0x24, 0x0C, 0x0D,
        0x0E, 0x0F, 0,
    0xC9, 4, 0x33, 0x44, 0x44, 0x01, 0,
    0xCF, 27, 0x2C, 0x1E, 0x88, 0x58, 0x13, 0x18, 0x56, 0x18, 0x1E, 0x68, 0x88, 0x00, 0x65, 0x09, 0x22, 0xC4, 0x0C, 0x77,
        0x22, 0x44, 0xAA, 0x55, 0x08, 0x08, 0x12, 0xA0, 0x08, 0,
    0xD5, 30, 0x40, 0x8E, 0x8D, 0x01, 0x35, 0x04, 0x92, 0x74, 0x04, 0x92, 0x74, 0x04, 0x08, 0x6A, 0x04, 0x46, 0x03, 0x03,
        0x03, 0x03, 0x82, 0x01, 0x03, 0x00, 0xE0, 0x51, 0xA1, 0x00, 0x00, 0x00, 0,
    0xD6, 30, 0x10, 0x32, 0x54, 0x76, 0x98, 0xBA, 0xDC, 0xFE, 0x93, 0x00, 0x01, 0x83, 0x07, 0x07, 0x00, 0x07, 0x07, 0x00,
        0x03, 0x03, 0x03, 0x03, 0x03, 0x03, 0x00, 0x84, 0x00, 0x20, 0x01, 0x00, 0,
    0xD7, 19, 0x03, 0x01, 0x0B, 0x09, 0x0F, 0x0D, 0x1E, 0x1F, 0x18, 0x1D, 0x1F, 0x19, 0x40, 0x8E, 0x04, 0x00, 0x20, 0xA0,
        0x1F, 0,
    0xD8, 12, 0x02, 0x00, 0x0A, 0x08, 0x0E, 0x0C, 0x1E, 0x1F, 0x18, 0x1D, 0x1F, 0x19, 0,
    0xD9, 12, 0x1F, 0x1F, 0x1F, 0x1F, 0x1F, 0x1F, 0x1F, 0x1F, 0x1F, 0x1F, 0x1F, 0x1F, 0,
    0xDD, 12, 0x1F, 0x1F, 0x1F, 0x1F, 0x1F, 0x1F, 0x1F, 0x1F, 0x1F, 0x1F, 0x1F, 0x1F, 0,
    0xDF, 8, 0x44, 0x73, 0x4B, 0x69, 0x00, 0x0A, 0x02, 0x90, 0,
    0xE0, 17, 0x3B, 0x28, 0x10, 0x16, 0x0C, 0x06, 0x11, 0x28, 0x5C, 0x21, 0x0D, 0x35, 0x13, 0x2C, 0x33, 0x28, 0x0D, 0,
    0xE1, 17, 0x37, 0x28, 0x10, 0x16, 0x0B, 0x06, 0x11, 0x28, 0x5C, 0x21, 0x0D, 0x35, 0x14, 0x2C, 0x33, 0x28, 0x0F, 0,
    0xE2, 17, 0x3B, 0x07, 0x12, 0x18, 0x0E, 0x0D, 0x17, 0x35, 0x44, 0x32, 0x0C, 0x14, 0x14, 0x36, 0x3A, 0x2F, 0x0D, 0,
    0xE3, 17, 0x37, 0x07, 0x12, 0x18, 0x0E, 0x0D, 0x17, 0x35, 0x44, 0x32, 0x0C, 0x14, 0x14, 0x36, 0x32, 0x2F, 0x0F, 0,
    0xE4, 17, 0x3B, 0x07, 0x12, 0x18, 0x0E, 0x0D, 0x17, 0x39, 0x44, 0x2E, 0x0C, 0x14, 0x14, 0x36, 0x3A, 0x2F, 0x0D, 0,
    0xE5, 17, 0x37, 0x07, 0x12, 0x18, 0x0E, 0x0D, 0x17, 0x39, 0x44, 0x2E, 0x0C, 0x14, 0x14, 0x36, 0x3A, 0x2F, 0x0F, 0,
    0xA4, 16, 0x85, 0x85, 0x95, 0x82, 0xAF, 0xAA, 0xAA, 0x80, 0x10, 0x30, 0x40, 0x40, 0x20, 0xFF, 0x60, 0x30, 0,
    0xA4, 4, 0x85, 0x85, 0x95, 0x85, 0,
    0xBB, 8, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0,
    0x13, 0, 0,  // modo normal
    0x36, 1, 0x00, 0,  // MADCTL: sin giro, RGB
    0x3A, 1, 0x55, 0,  // 16 bits por punto
    0x20, 0, 0,  // sin inversion (Arduino_AXS15231B, ips = false)
    0x11, 0, 120,  // fuera del reposo
    0x29, 0, 100,  // pantalla encendida
};

// AXP2101: las salidas como el firmware de fabrica de la 3.5B (bsp_axp2101.cpp): ALDO1-4 3,3 V, BLDO1 1,5 V y BLDO2 2,8 V (la
// camara OV5640 de la 3.5B-C), CPUSLDO 1,0 V, DLDO1 y DLDO2 3,3 V. Registros 0x92..0x9A tension (500 mV + 100 mV por paso;
// CPUSLDO 50 mV), 0x90 encendido (bit 0 ALDO1 ... bit 7 DLDO1) y 0x91 bit 0 DLDO2. Tambien la tecla PWR: interrupciones de
// pulsacion corta y larga (0x41 bits 3, 2), que lee watch.cpp en 0x49.
static void axpPower() {
    if (!i2cProbe(0x34)) { Serial.println("[board] aviso: el AXP2101 (0x34) no responde"); return; }
    const uint8_t vol[][2] = {{0x92, 28}, {0x93, 28}, {0x94, 28}, {0x95, 28}, {0x96, 10}, {0x97, 23}, {0x98, 10}, {0x99, 28}, {0x9A, 28}};
    for (const auto& v : vol) i2cWrite(0x34, v[0], v[1]);
    uint8_t on = 0;
    i2cRead(0x34, 0x90, &on, 1);
    i2cWrite(0x34, 0x90, (uint8_t)(on | 0xFF));
    on = 0;
    i2cRead(0x34, 0x91, &on, 1);
    i2cWrite(0x34, 0x91, (uint8_t)(on | 0x01));
    uint8_t en = 0;
    i2cRead(0x34, 0x41, &en, 1);
    i2cWrite(0x34, 0x41, (uint8_t)(en | 0x0C));
    i2cWrite(0x34, 0x49, 0xFF);                                   // borra las que hubiera
}

// Manda las filas 0..lastRow del panel (redondeado a franjas enteras) desde la copia de la PSRAM
static void push(int lastRow) {
    if (!io || !fb || lastRow < 0) return;
    const uint8_t ca[4] = {0, 0, (uint8_t)((PW - 1) >> 8), (uint8_t)(PW - 1)};
    const uint8_t ra[4] = {0, 0, (uint8_t)((PH - 1) >> 8), (uint8_t)(PH - 1)};
    cmd(0x2A, ca, 4);                                             // CASET y RASET: esperan a que acabe el DMA anterior
    cmd(0x2B, ra, 4);
    const int rows = std::min(PH, (lastRow / STRIP + 1) * STRIP);
    int k = 0;
    for (int r = 0; r < rows; r += STRIP, k ^= 1) {
        xSemaphoreTake(freeStrips, portMAX_DELAY);                // una de las dos franjas ya se mando
        const int n = std::min(STRIP, rows - r);
        memcpy(strip[k], fb + (size_t)r * PW, (size_t)n * PW * 2);
        const uint32_t c = r == 0 ? 0x2C : 0x3C;                  // RAMWR la primera, RAMWRC las siguientes
        esp_lcd_panel_io_tx_color(io, (int)((0x32u << 24) | (c << 8)), strip[k], (size_t)n * PW * 2);
    }
    xSemaphoreTake(freeStrips, portMAX_DELAY);                    // las dos de vuelta: el panel tiene el cuadro entero
    xSemaphoreTake(freeStrips, portMAX_DELAY);
    xSemaphoreGive(freeStrips);
    xSemaphoreGive(freeStrips);
}

bool begin() {
    Wire.begin(PIN_SDA, PIN_SCL, 400000);
    delay(10);
    i2cScan();                                                    // deben salir 0x18, 0x20, 0x34, 0x3B, 0x51 y 0x6B
    axpPower();

    if (!tca.begin(TCA_LCD_RST, TCA_LCD_RST)) Serial.println("[board] aviso: el TCA9554 (0x20) no responde");
    delay(10);
    tca.set(TCA_LCD_RST, false); delay(100);                      // reset del LCD (y del tactil): 1 -> 0 -> 1
    tca.set(TCA_LCD_RST, true); delay(200);
    pwmBacklightBegin(PIN_BL);

    fb = (uint16_t*)heap_caps_calloc((size_t)PW * PH, 2, MALLOC_CAP_SPIRAM | MALLOC_CAP_8BIT);
    for (auto& s : strip) s = (uint16_t*)heap_caps_aligned_alloc(4, (size_t)PW * STRIP * 2, MALLOC_CAP_DMA | MALLOC_CAP_INTERNAL);
    freeStrips = xSemaphoreCreateCounting(2, 2);
    if (!fb || !strip[0] || !strip[1] || !freeStrips) { Serial.println("[board] 3.5B: sin memoria para la copia de la pantalla"); return false; }

    spi_bus_config_t bus = {};
    bus.sclk_io_num = PIN_CLK;
    bus.data0_io_num = PIN_D0;
    bus.data1_io_num = PIN_D1;
    bus.data2_io_num = PIN_D2;
    bus.data3_io_num = PIN_D3;
    bus.max_transfer_sz = PW * STRIP * 2 + 64;
    if (spi_bus_initialize(SPI2_HOST, &bus, SPI_DMA_CH_AUTO) != ESP_OK) { Serial.println("[board] bus QSPI: spi_bus_initialize ha fallado"); return false; }
    esp_lcd_panel_io_spi_config_t ioc = {};
    ioc.cs_gpio_num = PIN_CS;
    ioc.dc_gpio_num = -1;
    ioc.spi_mode = 0;                                             // como Arduino_ESP32QSPI en el ejemplo de Waveshare
    ioc.pclk_hz = LCD_SPI_HZ;
    ioc.trans_queue_depth = 10;
    ioc.on_color_trans_done = onDone;
    ioc.lcd_cmd_bits = 32;
    ioc.lcd_param_bits = 8;
    ioc.flags.quad_mode = 1;
    if (esp_lcd_new_panel_io_spi((esp_lcd_spi_bus_handle_t)SPI2_HOST, &ioc, &io) != ESP_OK) { Serial.println("[board] QSPI: esp_lcd_new_panel_io_spi ha fallado"); return false; }

    for (size_t k = 0; k + 2 < sizeof INIT;) {
        const uint8_t c = INIT[k], n = INIT[k + 1];
        cmd(c, n ? &INIT[k + 2] : nullptr, n);
        const uint8_t ms = INIT[k + 2 + n];
        if (ms) delay(ms);
        k += 3 + n;
    }
    push(PH - 1);                                                 // pantalla en negro antes de dar luz
    if (!i2cProbe(TOUCH)) Serial.println("[board] aviso: el tactil del AXS15231B (0x3B) no responde");
    setBacklight(100);
    Serial.printf("[board] 3.5B: AXS15231B QSPI a %u Hz, giro %d\n", (unsigned)LCD_SPI_HZ, LCD35B_ROTATION);
    return true;
}

void* allocDrawBuffer(size_t bytes) { return heap_caps_aligned_alloc(4, bytes, MALLOC_CAP_INTERNAL | MALLOC_CAP_8BIT); }
int drawLines() { return 32; }
bool swapBytes() { return true; }
void setDrawDone(void (*cb)()) { doneCb = cb; }

// Copia el rectangulo (en horizontal, 480x320) a la copia en vertical del panel; el buffer de LVGL queda libre al momento
void draw(int x1, int y1, int x2, int y2, void* pixels) {
    const uint16_t* src = (const uint16_t*)pixels;
    const int w = x2 - x1 + 1;
    if (fb) {
        for (int y = y1; y <= y2; y++, src += w) {
#if LCD35B_ROTATION == 3
            uint16_t* d = fb + (size_t)(PH - 1 - x1) * PW + y;    // columna y, filas 479 - x hacia arriba
            for (int i = 0; i < w; i++, d -= PW) *d = src[i];
#else
            uint16_t* d = fb + (size_t)x1 * PW + (PW - 1 - y);     // columna 319 - y, filas x hacia abajo
            for (int i = 0; i < w; i++, d += PW) *d = src[i];
#endif
        }
#if LCD35B_ROTATION == 3
        dirtyRow = std::max(dirtyRow, PH - 1 - x1);
#else
        dirtyRow = std::max(dirtyRow, x2);
#endif
    }
    if (doneCb) doneCb();
}

void frameEnd() {
    const int r = dirtyRow;
    dirtyRow = -1;
    push(r);
}

// Tactil del AXS15231B: orden de 11 bytes y 14 de respuesta (bsp_touch.c); d[1] dedos, puntos de 6 bytes desde d[2]
int touch(int& x, int& y) {
    static const uint8_t RD[11] = {0xB5, 0xAB, 0xA5, 0x5A, 0x00, 0x00, 0x00, 0x0E, 0x00, 0x00, 0x00};
    uint8_t d[14] = {0};
    Wire.beginTransmission(TOUCH);
    Wire.write(RD, sizeof RD);
    if (Wire.endTransmission() != 0) return -1;
    if (Wire.requestFrom((int)TOUCH, (int)sizeof d) != (int)sizeof d) return -1;
    Wire.readBytes(d, sizeof d);
    if (d[0] == 0xFF || d[1] == 0 || d[1] > 2) return 0;          // sin dedo
    const int rx = ((d[2] & 0x0F) << 8) | d[3];                   // en vertical (320 x 480), como el panel
    const int ry = ((d[4] & 0x0F) << 8) | d[5];
    if (rx >= PW || ry >= PH) return -1;
#if LCD35B_ROTATION == 3
    x = constrain(PH - 1 - ry, 0, W - 1); y = constrain(rx, 0, H - 1);
#else
    x = constrain(ry, 0, W - 1); y = constrain(PW - 1 - rx, 0, H - 1);
#endif
    return 1;
}

void setBacklight(int percent) { pwmBacklightSet(PIN_BL, percent); }

}
#endif
