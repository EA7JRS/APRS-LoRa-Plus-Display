/*
 * Copyright (C) 2026 Manuel - EA7JRS
 * SPDX-License-Identifier: GPL-3.0-or-later
 *
 * Waveshare ESP32-S3-Touch-AMOLED-2.06: AMOLED de 2,06" 410x502 en vertical con el CO5300 por QSPI, tactil FT3168 (0x38,
 * mismo mapa que el FT6336), PMU AXP2101 (0x34), reloj PCF85063 (0x51) e IMU QMI8658 en el I2C compartido (SDA 15, SCL 14).
 * ESP32-S3R8 (8 MB de PSRAM OPI) con 32 MB de flash (aqui se usan 16). Sin luz de fondo: el brillo es la orden 0x51 del panel.
 * Pines, desplazamiento de columna (22) y arranque del CO5300 de los ejemplos de Arduino de Waveshare
 * (waveshareteam/ESP32-S3-Touch-AMOLED-2.06: pin_config.h, 06_LVGL_Arduino_v9 y Arduino_CO5300 de su copia de Arduino_GFX).
 * El QSPI va como el RM690B0 de APRS LoRa+ Rotor: ordenes 0x02 + orden en un hilo, puntos 0x32 + 0x2C en cuatro.
 * El CO5300 quiere ventanas de ancho y alto pares que empiecen en columna y fila pares (BOARD_EVEN_AREAS en board.h).
 */
#include "board.h"
#if defined(BOARD_AMOLED206)
#include "board_common.h"
#include <Wire.h>
#include <driver/spi_master.h>
#include <esp_lcd_panel_io.h>

#ifndef LCD_SPI_HZ
#define LCD_SPI_HZ 40000000
#endif

namespace board {
using namespace common;

constexpr int PIN_SDA = 15, PIN_SCL = 14;
constexpr int PIN_D0 = 4, PIN_D1 = 5, PIN_D2 = 6, PIN_D3 = 7, PIN_CLK = 11, PIN_CS = 12, PIN_RST = 8;
constexpr int PIN_TP_RST = 9;
constexpr int X_OFF = 22;                                         // la RAM del CO5300 es mas ancha: columna 22 = x 0
constexpr uint8_t FT3168 = 0x38;

static esp_lcd_panel_io_handle_t io = nullptr;
static void (*doneCb)() = nullptr;

static bool onDone(esp_lcd_panel_io_handle_t, esp_lcd_panel_io_event_data_t*, void*) {
    if (doneCb) doneCb();
    return false;
}
static void cmd(uint8_t c, const uint8_t* d = nullptr, size_t n = 0) {
    esp_lcd_panel_io_tx_param(io, (int)((0x02u << 24) | ((uint32_t)c << 8)), d, n);
}
static void cmd1(uint8_t c, uint8_t v) { cmd(c, &v, 1); }

bool begin() {
    Wire.begin(PIN_SDA, PIN_SCL, 400000);
    delay(10);
    i2cScan();                                                    // deben salir 0x34 (AXP2101), 0x38 (FT3168), 0x51 (PCF85063), 0x6B (QMI8658)

    // reset del tactil y del panel
    pinMode(PIN_TP_RST, OUTPUT);
    digitalWrite(PIN_TP_RST, LOW); delay(10);
    digitalWrite(PIN_TP_RST, HIGH);
    pinMode(PIN_RST, OUTPUT);
    digitalWrite(PIN_RST, HIGH); delay(10);
    digitalWrite(PIN_RST, LOW); delay(200);
    digitalWrite(PIN_RST, HIGH); delay(200);

    spi_bus_config_t bus = {};
    bus.sclk_io_num = PIN_CLK;
    bus.data0_io_num = PIN_D0;
    bus.data1_io_num = PIN_D1;
    bus.data2_io_num = PIN_D2;
    bus.data3_io_num = PIN_D3;
    bus.max_transfer_sz = W * drawLines() * 2 + 64;
    if (spi_bus_initialize(SPI2_HOST, &bus, SPI_DMA_CH_AUTO) != ESP_OK) { Serial.println("[board] bus QSPI: spi_bus_initialize ha fallado"); return false; }
    esp_lcd_panel_io_spi_config_t ioc = {};
    ioc.cs_gpio_num = PIN_CS;
    ioc.dc_gpio_num = -1;
    ioc.spi_mode = 0;
    ioc.pclk_hz = LCD_SPI_HZ;
    ioc.trans_queue_depth = 10;
    ioc.on_color_trans_done = onDone;
    ioc.lcd_cmd_bits = 32;
    ioc.lcd_param_bits = 8;
    ioc.flags.quad_mode = 1;
    if (esp_lcd_new_panel_io_spi((esp_lcd_spi_bus_handle_t)SPI2_HOST, &ioc, &io) != ESP_OK) { Serial.println("[board] QSPI: esp_lcd_new_panel_io_spi ha fallado"); return false; }

    // co5300_init_operations de Arduino_GFX (la copia de los ejemplos de Waveshare)
    cmd(0x11); delay(120);                                        // fuera del reposo
    cmd1(0xFE, 0x00);                                             // pagina de ordenes de usuario
    cmd1(0xC4, 0x80);                                             // modo SPI (QSPI)
    cmd1(0x3A, 0x55);                                             // 16 bits por punto
    cmd1(0x53, 0x20);                                             // control del brillo
    cmd1(0x63, 0xFF);                                             // brillo en modo HBM
    cmd(0x29);                                                    // pantalla encendida
    cmd1(0x51, 0x00);                                             // brillo a 0 hasta que la interfaz pida otro
    cmd1(0x58, 0x00);                                             // sin realce de contraste
    delay(10);
    cmd(0x20);                                                    // sin inversion

    if (!i2cProbe(FT3168)) Serial.println("[board] aviso: el tactil FT3168 (0x38) no responde");
    setBacklight(100);
    Serial.printf("[board] AMOLED 2.06: CO5300 QSPI a %u Hz\n", (unsigned)LCD_SPI_HZ);
    return true;
}

void* allocDrawBuffer(size_t bytes) { return heap_caps_aligned_alloc(4, bytes, MALLOC_CAP_DMA | MALLOC_CAP_INTERNAL); }
int drawLines() { return 40; }
bool swapBytes() { return true; }
void setDrawDone(void (*cb)()) { doneCb = cb; }

void draw(int x1, int y1, int x2, int y2, void* px) {
    if (!io) { if (doneCb) doneCb(); return; }
    const int c1 = x1 + X_OFF, c2 = x2 + X_OFF;
    const uint8_t ca[4] = {(uint8_t)(c1 >> 8), (uint8_t)c1, (uint8_t)(c2 >> 8), (uint8_t)c2};
    const uint8_t ra[4] = {(uint8_t)(y1 >> 8), (uint8_t)y1, (uint8_t)(y2 >> 8), (uint8_t)y2};
    cmd(0x2A, ca, 4);                                             // CASET (espera a que acabe el DMA anterior)
    cmd(0x2B, ra, 4);                                             // RASET
    esp_lcd_panel_io_tx_color(io, (int)((0x32u << 24) | (0x2Cu << 8)), px, (size_t)(x2 - x1 + 1) * (y2 - y1 + 1) * 2);
}

int touch(int& x, int& y) {
    int rx, ry;
    const int r = ftRead(FT3168, rx, ry);                         // ya en vertical, como la pantalla
    if (r != 1) return r;
    x = constrain(rx, 0, W - 1);
    y = constrain(ry, 0, H - 1);
    return 1;
}

// AMOLED: sin luz de fondo; 0x51 = brillo (0 = negro)
void setBacklight(int percent) {
    if (!io) return;
    percent = constrain(percent, 0, 100);
    cmd1(0x51, (uint8_t)(percent * 255 / 100));
}

}
#endif
