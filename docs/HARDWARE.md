# Placas

Copyright (C) 2026 Manuel - EA7JRS. GPL-3.0-or-later.

| Entorno (`pio run -e …`) | Placa | Pantalla | Táctil | Serie |
|---|---|---|---|---|
| `waveshare_lcd7b` | ESP32-S3-Touch-LCD-7B | 7", RGB 1024×600 | GT911 | UART0 (CH343) |
| `waveshare_lcd7b_v2` | ESP32-S3-Touch-LCD-7B (interfaz tipo emisora) | 7", RGB 1024×600 | GT911 | UART0 (CH343) |
| `waveshare_lcd7b_hamclock` | ESP32-S3-Touch-LCD-7B (reloj OpenHamClock) | 7", RGB 1024×600 | GT911 | UART0 (CH343) |
| `waveshare_lcd7` | ESP32-S3-Touch-LCD-7 (sin B, rev 1.2) | 7", RGB 800×480 | GT911 | UART0 (CH343) |
| `waveshare_lcd7_v2` | ESP32-S3-Touch-LCD-7 (interfaz tipo emisora) | 7", RGB 800×480 | GT911 | UART0 (CH343) |
| `waveshare_lcd35b` | ESP32-S3-Touch-LCD-3.5B y 3.5B-C | 3,5", AXS15231B QSPI, 480×320 en horizontal | el del AXS15231B (0x3B) | USB CDC |
| `waveshare_lcd28b` | ESP32-S3-Touch-LCD-2.8B | 2,8", ST7701 RGB, 480×640 en vertical | GT911 | USB CDC |
| `waveshare_lcd169` | ESP32-S3-Touch-LCD-1.69 | 1,69", ST7789V2 SPI, 240×280 | CST816T | USB CDC |
| `waveshare_amoled206` | ESP32-S3-Touch-AMOLED-2.06 | 2,06", AMOLED CO5300 QSPI, 410×502 en vertical | FT3168 | USB CDC |

Todas llevan ESP32-S3 con 16 MB de flash y 8 MB de PSRAM OPI (la AMOLED 2.06 tiene 32 MB de flash; se usan 16). La interfaz se adapta al tamaño: grande (pestañas con texto a la izquierda), media (480×320 con texto a la izquierda, 480×640 con iconos abajo) y pequeña (iconos abajo, menos columnas en las tablas). Cada placa vive en `src/board_<placa>.cpp`; lo común (TCA9554, GT911, FT6336/CST816, panel SPI con DMA y panel RGB) en `src/board_common.*`.

# Waveshare ESP32-S3-Touch-LCD-7B

ESP32-S3-WROOM-1 N16R8 (16 MB de flash, 8 MB de PSRAM OPI), panel RGB 1024×600, táctil GT911, Bluetooth 5 (LE) y WiFi.

## Pines (wiki de Waveshare de la 7B)

| Función | Pines |
|---|---|
| Sincronía y reloj | VSYNC 3, HSYNC 46, DE 5, PCLK 7 |
| Rojo R3…R7 | 1, 2, 42, 41, 40 |
| Verde G2…G7 | 39, 0, 45, 48, 47, 21 |
| Azul B3…B7 | 14, 38, 18, 17, 10 |
| Táctil GT911 | SDA 8, SCL 9 (I2C compartido), INT 4, dirección 0x5D |
| Expansor de E/S | I2C 0x24 (mismo bus) |
| Tarjeta TF | MOSI 11, SCK 12, MISO 13, CS por el expansor |
| CAN | TX 20, RX 19 (compartidos con USB) |
| RS485 | RXD 16, TXD 15 |

Expansor (CH32V003 con firmware «IO extension» de Waveshare, I2C 0x24): EXIO1 reset del táctil, EXIO2 luz de fondo (DISP), EXIO3 reset del LCD, EXIO4 CS de la TF, EXIO5 selección USB / CAN (alto = CAN), EXIO6 alimentación VDD / VCOM del LCD. **EXIOn = bit n** del registro de salidas.

Registros (comprobados con `io_extension.cpp` de los ejemplos de Arduino de Waveshare): 0x02 modo (0xFF = todo salidas), 0x03 salidas, 0x04 entradas, 0x05 PWM de la luz de fondo, 0x06 ADC (batería). El PWM va **al revés**: 0 = brillo máximo, 255 = apagada (ejemplo `15_LVGL_SLIDER`); Waveshare lo limita a 97 %.

Tiempos del panel (iguales que `rgb_lcd_port.cpp` de Waveshare): `hsync 162 / bp 152 / fp 48`, `vsync 45 / bp 13 / fp 3`, `pclk_active_neg = 1`. Waveshare usa 30 MHz de reloj de píxel; aquí `LCD_PCLK_HZ` = 18 MHz por defecto.

## Sin verificar en la placa (mirar primero si la pantalla no arranca)

1. **Pantalla negra en la primera versión (corregido).** Los bits del expansor iban desplazados uno (EXIOn = bit n−1): el LCD nunca recibía VDD/VCOM (EXIO6) y se ponía el modo CAN. Además el PWM se escribía al derecho, así que al 100 % la luz quedaba apagada.
2. **Reloj de píxel.** Si hay parpadeo o la imagen se desplaza, probar `LCD_PCLK_HZ` entre 16 y 30 MHz.
3. **Táctil.** Se supone la misma orientación que el panel (sin intercambiar ejes).
4. **Enlace BLE.** Emparejamiento con PIN por inyección de clave (`onPassKeyEntry`); comprobar con un tracker real.

# Waveshare ESP32-S3-Touch-LCD-7 (sin B, rev 1.2)

Entornos `waveshare_lcd7` y `waveshare_lcd7_v2`. 800×480 RGB, GT911 (0x5D), 16 MB de flash, PSRAM de 8 MB. **No es compatible con la 7B.** Fuente: https://docs.waveshare.com/ESP32-S3-Touch-LCD-7 y `waveshareteam/ESP32-S3-Touch-LCD-7`. Probada el 2026-11-11.

- I2C: SDA 8, SCL 9. Táctil: INT GPIO4, reset por EXIO1.
- RGB: VSYNC 3, HSYNC 46, DE 5, PCLK 7 (16 MHz, flanco de bajada); datos B3-B7 14, 38, 18, 17, 10; G2-G7 39, 0, 45, 48, 47, 21; R3-R7 1, 2, 42, 41, 40.
- Expansor CH422G: sin registros. Un byte a la dirección I2C 0x24 fija el modo (0x01 = salidas) y un byte a 0x38 las salidas EXIO0-7. EXIO1 reset del táctil, EXIO2 luz (encendida / apagada, sin regulación), EXIO3 reset del LCD, EXIO4 CS de la microSD, EXIO5 USB (bajo) / CAN (alto).
- Otros: RS485 en GPIO 15 (TX) / 16 (RX), CAN en 20 / 19 (las patillas del USB nativo), microSD en 11 (MOSI), 12 (SCK), 13 (MISO); `Serial` por el USB-C UART (CH343).

# Waveshare ESP32-S3-Touch-LCD-3.5B / 3.5B-C

La 3.5B-C es la misma placa con cámara OV5640. Sustituye a la ESP32-S3-Touch-LCD-3.5 (ST7796 por SPI, FT6336), retirada el 2026-11-29 (Manuel): misma placa salvo el panel. Fuente: código de Waveshare (`waveshareteam/ESP32-S3-Touch-LCD-3.5B`: `examples/esp-idf/01_factory`, `bsp_display.c`, `bsp_touch.c`, `bsp_es8311.c`, `bsp_axp2101.cpp`; y `examples/arduino/10_lvgl_arduino_v9`).

| Función | Pines |
|---|---|
| LCD AXS15231B (QSPI) | CS 12, CLK 5, D0-D3 1, 2, 3, 4; reset por el TCA9554 (P1) |
| Luz de fondo | GPIO6 (PWM) |
| I2C | SDA 8, SCL 7: ES8311 0x18, TCA9554 0x20, AXP2101 0x34, táctil 0x3B, PCF85063 0x51, QMI8658 0x6B |

- Órdenes por QSPI como el CO5300 de la AMOLED: `0x02` + orden en un hilo, puntos `0x32` + `0x2C` en cuatro. Arranque: la tabla `lcd_init_cmds` del firmware de fábrica y después MADCTL 0, 16 bits, sin inversión, `0x11` y `0x29` (como `Arduino_AXS15231B`). Reloj a 40 MHz (`LCD_SPI_HZ`), modo SPI 0.
- **El panel no admite rectángulos sueltos** por QSPI: los ejemplos de Waveshare mandan la pantalla entera (LVGL en modo completo). Aquí LVGL dibuja solo lo que cambia en una copia de la pantalla en la PSRAM (300 KB, ya girada a vertical) y, al acabar cada cuadro (`board::frameEnd`, `BOARD_FRAME_PUSH`), se mandan las filas del panel de la 0 a la última que cambió, en franjas de 24 filas por DMA: la primera con `RAMWR` (`0x2C`) y las demás con `RAMWRC` (`0x3C`). La pantalla entera son ~15 ms a 40 MHz.
- Panel en vertical 320×480; aquí en horizontal con el giro por programa (el AXS15231B por QSPI no gira bien con MADCTL): giro 1 = columna 319 − y, fila x; el táctil igual (x = y del táctil, y = 319 − x).
- Táctil dentro del AXS15231B (I2C 0x3B): orden de 11 bytes `B5 AB A5 5A 00 00 00 0E 00 00 00` y 14 de respuesta (byte 1 = dedos; X y Y de 12 bits desde el byte 2).
- El GPIO44 es el MCLK del ES8311: el manipulador telegráfico solo tiene de serie el GPIO43 (ver más abajo).

Sin verificar en la placa (Manuel no la tiene todavía): **todo**, en particular el giro (si la imagen y el táctil salen girados 180°, compilar con `-DLCD35B_ROTATION=3`), que `RAMWRC` siga la franja anterior y la velocidad del QSPI.

# Waveshare ESP32-S3-Touch-LCD-2.8B

Waveshare no publica el código en GitHub. Fuente: el driver de FatihErtugral (`esp32s3-waveshare-2.8-touch-lcd`, sacado del de Waveshare) y la guía de ESPHome de bundoon (`Waveshare-ESP32-S3Touch-LCD-2.8B-Display-Working-with-ESPHome`).

| Función | Pines |
|---|---|
| Sincronía y reloj | HSYNC 38, VSYNC 39, DE 40, PCLK 41 |
| Azul B0…B4 | 5, 45, 48, 47, 21 |
| Verde G0…G5 | 14, 13, 12, 11, 10, 9 |
| Rojo R0…R4 | 46, 3, 8, 18, 17 |
| SPI de configuración del ST7701 (3 hilos, 9 bits) | SCK 2, SDA 1, CS por el TCA9554 (P2) |
| Táctil GT911 | I2C SDA 15, SCL 7, INT 16, reset por el TCA9554 (P1) |
| TCA9554 (0x20) | P0 reset LCD, P1 reset táctil, P2 CS LCD, P3 alimentación TF, P7 zumbador |
| Luz de fondo | GPIO6 (PWM) |

- Tiempos: `hsync 8 / bp 10 / fp 50`, `vsync 2 / bp 18 / fp 8`, reloj por flanco de subida. Reloj de píxel a 18 MHz (`LCD_PCLK_HZ`; Waveshare 30, ESPHome estable a 16).
- La secuencia del ST7701 se manda por SPI hecho por software (GPIO1/2 son también los de la TF, que no se usa).

Sin verificar en la placa: todo lo anterior (no es código del fabricante). Si la imagen sale con colores cambiados o desplazada, mirar primero el orden de los pines de datos y `LCD_PCLK_HZ`.

# Waveshare ESP32-S3-Touch-LCD-1.69

Fuente: wiki de Waveshare (docs.waveshare.com/ESP32-S3-Touch-LCD-1.69) y ejemplos de `waveshareteam/ESP32-S3-Touch-LCD-1.69`.

| Función | Pines |
|---|---|
| LCD ST7789V2 (SPI) | SCLK 6, MOSI 7, CS 5, DC 4, RST 8 |
| Luz de fondo | GPIO15 (PWM) |
| Táctil CST816T (0x15) | SDA 11, SCL 10, RST 13, INT 14 |
| Alimentación | SYS_EN GPIO41 (mantiene la batería), SYS_OUT GPIO40 (botón PWR) |
| Otros | QMI8658 0x6B, PCF85063 0x51, zumbador GPIO42, batería GPIO1 (× 3) |

- La RAM del ST7789 es de 240×320: la ventana se desplaza 20 líneas. Secuencia de Arduino_ST7789 con colores invertidos (IPS).
- Al arrancar se pone SYS_EN alto para que no se apague al soltar PWR con batería.
- Al CST816T se le quita el modo de dormir solo (registro 0xFE = 1); si no contesta se toma como «soltado».

- **Zumbador pasivo** en GPIO42 por LEDC (`src/sound.cpp`): tonos del tracker y tono local del manipulador; el volumen es el ciclo de trabajo (50 % = máximo). Se deja abajo al arrancar: la FAQ de Waveshare dice que, si queda arriba, el zumbador gasta y calienta el LDO.
- Hay dos revisiones de la placa (FAQ de Waveshare): la que usa este firmware (zumbador 42, RTC_INT 39, SYS_EN 41, SYS_OUT 40) y una anterior con zumbador 33, RTC_INT 41, SYS_EN 35 y SYS_OUT 36, que no está contemplada.

Sin verificar en la placa: el nivel de SYS_EN (la wiki solo dice que mantiene la alimentación) y la orientación del táctil.

# Periféricos de las placas (2026-11-29)

Lo que el firmware maneja además de la pantalla y el táctil. **Sin probar en las placas.**

| Placa | Batería | Sonido | Botones | IMU QMI8658 | microSD | Otros |
|---|---|---|---|---|---|---|
| 7B | ADC del expansor (0x24, registro 0x06, 10 bits, divisor 1/3, 3,3 V; `15_LVGL_SLIDER` de Waveshare) | — | — | — | SPI 11 / 12 / 13, CS por EXIO4 (registro) | CAN (NMEA 2000) y RS485 (NMEA 0183 / AIS) |
| LCD-7 | — | — | — | — | SPI, como la 7B | CAN y RS485 |
| 3.5B / 3.5B-C | AXP2101 | ES8311 (I2S MCLK 44, BCLK 13, LRCK 15, DOUT 16, DIN 14; sin patilla de amplificador) | BOOT GPIO0; PWR por el AXP2101 (interrupción de pulsación corta, 0x49 bit 3) | sí | SD_MMC 1 bit: CLK 11, CMD 10, D0 9 | Cámara OV5640 de la 3.5B-C |
| 2.8B | GPIO4 × 3 (BAT_ADC de la wiki) | Zumbador de encendido / apagado en P7 del TCA9554 (EXIO8) | BOOT GPIO0 | sí | SD_MMC 1 bit: CLK 2, CMD 1, D0 42; alimentación por P3 del TCA9554 (se prueban los dos niveles) | — |
| 1.69 | GPIO1 × 3 | Zumbador pasivo GPIO42 | BOOT GPIO0; PWR GPIO40 (bajo = pulsado; mantenido 3 s suelta SYS_EN, GPIO41) | sí (0x6B) | — (no tiene ranura) | — |
| AMOLED 2.06 | AXP2101 | ES8311 y vibración | BOOT GPIO0; PWR GPIO10 | sí | SD_MMC 1 bit: CLK 2, CMD 1, D0 3 (CS 17 arriba) | — |

- **3.5B: AXP2101.** Al arrancar se ponen sus LDO como el firmware de fábrica de Waveshare (`bsp_axp2101.cpp`): ALDO1-4 3,3 V, BLDO1 1,5 V y BLDO2 2,8 V (la cámara), CPUSLDO 1,0 V, DLDO1 y DLDO2 3,3 V.
- **Cámara de la 3.5B-C** (`src/camera.*`, pines de `bsp_camera.c` de fábrica: XCLK 38, SCCB 8 / 7, D0…D7 45 47 48 46 42 40 39 21, VSYNC 17, HREF 18, PCLK 41): foto JPEG de 320×240 que se sube al tracker con `ssdvimg` y se emite con `ssdvtx` (página SSDV, OK).
- **IMU** (`src/imu.*`, `src/imu_core.h`): solo el acelerómetro. Levantar para encender en la AMOLED y la 1.69, y la orden `att` del inclinómetro del soporte del rotor (como la app) si se activa; OK > *Display options*.
- **microSD** (`src/sdlog.*`): registro diario en `/aprslora/AAAAMMDD.log` (mensajes, tramas de satélite, DAPNET, avisos, EAI, CW decodificado, NAVTEX de la red). En las v2 la tarjeta es del mapa y no se toca.
- **CAN y RS485 de la 7B y la LCD-7** (`src/marine.*`): NMEA 2000 a 250 kbit/s por TWAI (TX 20, RX 19; EXIO5 alto pasa las patillas del USB nativo al CAN), solo escucha; RS485 por `Serial1` (7B: RX 15 / TX 16 según `05_RS485` de Waveshare; LCD-7 al revés; *Pins: swapped* los cambia). Los lee `boat_link` con los lectores del núcleo del plotter (fuentes N2K y SER) y salen en Network; pestaña Network > *Boat bus*. Solo en las interfaces con pestañas (en las v2 no hay `boat::`).

# Manipulador telegráfico (3.5B, 2.8B, 1.69, AMOLED 2.06)

Palas o manipulador vertical entre las patillas y masa (resistencia interna hacia arriba; sin nada enchufado no pasa nada). De serie, los pads del UART0, libres porque la consola de estas placas va por el USB nativo: **GPIO44 (RXD) = punto**, **GPIO43 (TXD) = raya**, GND al común. Un manipulador vertical, en el punto. **En la 3.5B el GPIO44 es el MCLK del altavoz**: de serie solo el **GPIO43** (manipulador vertical, o el punto de unas palas); para la raya hay que dar otra patilla libre con `KEY PINS`. Se cambian por la consola USB: `KEY PINS <punto> <raya>` (-1 = ninguna), `KEY ON`, `KEY OFF`, `KEY?`. La 7B y la LCD-7 no tienen: su UART0 va al CH343 y el resto de patillas salen por transceptores (RS485, CAN) o están en el bus I2C.

Una tarea lee las patillas cada milisegundo con 4 ms de antirrebote (`src/cwkey.cpp`), hace de manipulador automático (`src/cwkey_core.h`, el mismo que la app Android), toca el tono local (seno con rampa de 4 ms en la AMOLED y la 3.5B, escrito al ritmo real para que el DMA del I2S no acumule retraso; onda cuadrada en el zumbador de la 1.69; sin tono en la 2.8B, cuyo zumbador es de solo encendido) y, con el tracker enlazado en modo MORSE y `caps.rkey`, manda cada cambio con `{"c":"k","t","d"}`; el tracker lo reproduce con 150 ms de retardo (`kcfg`). Sin probar en las placas.

# Emisora por CAT

La pantalla maneja una emisora (`src/radiocat.*`, motores `src/rc_cat.h` / `src/rc_common.h` copiados de APRS LoRa+ Rotor): frecuencia, banda, modo y VFO, con la página **RADIO**. Dos enlaces:

- **rigctld de Hamlib por la WiFi** (todas las placas con WiFi): la emisora en un PC o una Raspberry con `rigctld`; la pantalla es su cliente (puerto 4532). Es el camino para las que solo tienen CAT por USB, como la **FT-891** (Hamlib 1036): `rigctld -m 1036 -r /dev/ttyUSB0 -s 4800 -t 4532` (la velocidad del menú CAT RATE de la emisora).
- **Pads del UART0** (3.5B no: el GPIO44 es del altavoz; 2.8B, 1.69, AMOLED 2.06): **TX GPIO43**, **RX GPIO44**, GND. Son los mismos del manipulador telegráfico: o uno o el otro; al cambiar hay que reiniciar. Señal de 3,3 V: con la FT-817 / 818 / 857 / 897 (TTL, protocolo de 5 bytes) va directa con una resistencia de 1 kΩ en serie en la RX; la FT-991A (RS-232, conector CAT) necesita un MAX3232; la FT-710 (CAT-3, TTL de 5 V) un adaptador de nivel. Yaesu de texto, Yaesu de 5 bytes, Icom CI-V (con su interfaz de un hilo) y Kenwood / Elecraft; 4800 a 38400 baudios, 8N2 u 8N1.

La 7B y la LCD-7 solo por rigctld (su UART0 va al CH343). El PTT no se usa. Sin probar con ninguna emisora.

# Waveshare ESP32-S3-Touch-AMOLED-2.06

ESP32-S3R8 (8 MB de PSRAM OPI) con 32 MB de flash, AMOLED de 2,06" 410×502 (CO5300 por QSPI), táctil FT3168, PMU AXP2101 con batería (MX1.25), reloj PCF85063, IMU QMI8658, audio ES8311 / ES7210, microSD por SPI. Formato de reloj de pulsera. Fuentes: wiki de Waveshare (`docs.waveshare.com/ESP32-S3-Touch-AMOLED-2.06`) y su repositorio de ejemplos (`waveshareteam/ESP32-S3-Touch-AMOLED-2.06`: `pin_config.h`, `06_LVGL_Arduino_v9`, `Arduino_CO5300` de su copia de Arduino_GFX).

## Pines

| Función | Pines |
|---|---|
| Pantalla QSPI | SIO0…SIO3 4, 5, 6, 7; SCL 11; CS 12; RESET 8; TE 13 |
| I2C compartido | SDA 15, SCL 14 (AXP2101 0x34, FT3168 0x38, PCF85063 0x51, QMI8658) |
| Táctil | INT 38, RESET 9 |
| microSD (SPI) | MOSI 1, SCK 2, MISO 3, CS 17 |
| Audio | MCLK 16, BCLK 41, LRCK 45, DOUT 40, DIN 42, amplificador 46 |
| Botones | BOOT 0, PWR (estado) 10 |
| Interrupciones | RTC 39, IMU 21 |

Panel: columna 22 = x 0 (la RAM del CO5300 es más ancha), órdenes 0x02 + orden, puntos 0x32 + 0x2C (como el RM690B0 de APRS LoRa+ Rotor). Arranque: SLPOUT, `FE 00`, `C4 80` (QSPI), `3A 55`, `53 20`, `63 FF`, DISPON, `51` brillo, `58 00`. Sin luz de fondo: el brillo es la orden 0x51. LVGL redondea las zonas a pares (`BOARD_EVEN_AREAS`). La interfaz usa el tamaño medio con una fila de teclas.

## Sonido, vibración y botones

- **Altavoz**: ES8311 (I2C 0x18) por I2S a 16 kHz (MCLK 16 = 256 fs, BCLK 41, LRCK 45, DOUT 40) y amplificador NS4150B (GPIO46, se apaga a los 300 ms sin sonido). Registros del controlador `es8311` de Espressif que usa el ejemplo `08_ES8311` de Waveshare, escritos aquí con `Wire` (`src/sound.cpp`). Toca **los tonos del tracker** (`src/tones.h`, copiados de `notification_utils.cpp` y `bell_rings.h` de su firmware: arranque, mensaje, estación oída, baliza enviada, cuenta atrás, alarma, batería baja y las campanas APRS) en onda cuadrada, como su zumbador.
- **Cuándo suena**: mensaje nuevo, emergencia (cada 3 s mientras suena en el tracker), cuenta atrás del SOS (cada segundo), SOS activo, miembro del grupo que entra (tono de mensaje) o sale (tono de cuenta atrás), riesgo de abordaje AIS nuevo y batería propia ≤ 10 %. La emergencia suena cada 2,5 s como en el tracker (`ALARM_BEEP_MS`). OK > *Display sound*: campanas APRS (de serie, como `notification.bellRings` del tracker), tonos clásicos o apagado, volumen y prueba (Preferences `display/snd`, `display/vol`).
- **Vibración**: GPIO18, con los avisos importantes (lo usa el firmware de fábrica de Waveshare; la wiki no lo cita).
- **Botones** (wiki: BOOT y PWR «configurables»): BOOT corto = página siguiente, BOOT largo = OK; PWR corto = calla la alarma si hay una emergencia en pantalla, si no apaga / enciende la pantalla (brillo 0). Mantener PWR unos 6 s apaga la placa (lo hace el AXP2101). Un toque o un aviso importante enciende la pantalla (`src/watch.cpp`).

## Sin verificar en la placa

- El sonido (ES8311 y amplificador) y si la placa lleva el vibrador del GPIO18.
- La imagen y el desplazamiento de 22 columnas (si sale corrida o con una franja, cambiar `X_OFF` en `src/board_amoled206.cpp`).
- El orden de los ejes del táctil (se usa tal cual, como el ejemplo de Waveshare).
- El indicador de batería del AXP2101 (mismos registros que la 3.5B).

