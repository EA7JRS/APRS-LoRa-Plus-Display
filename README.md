<p align="center"><a href="https://ea7jrs.github.io/APRS-LoRa-Plus/"><img src="docs/img/aprs-lora-plus-banner.jpg" alt="APRS LoRa+ · Tracker · APRS · Map · Alerts" width="100%"></a></p>

# APRS LoRa+ Display

[![Donate · PayPal.me](https://img.shields.io/badge/Donate-paypal.me%2Fea7jrs-0070E0?logo=paypal&logoColor=white)](https://paypal.me/ea7jrs)

Pantalla táctil para el tracker **APRS LoRa+** ([EA7JRS/APRS-LoRa-Plus](https://github.com/EA7JRS/APRS-LoRa-Plus)). Se conecta al tracker por **Bluetooth LE**, con el mismo servicio de control y el mismo PIN que la app de Android (`docs/BLE_CONTROL.md` del firmware).

| Placa Waveshare | Pantalla | Firmware (entorno) |
|---|---|---|
| ESP32-S3-Touch-LCD-7B | 7", 1024×600 | `waveshare_lcd7b` (pestañas), `waveshare_lcd7b_v2` (tipo emisora), `waveshare_lcd7b_hamclock` (reloj) |
| ESP32-S3-Touch-LCD-7 (sin B, rev 1.2) | 7", 800×480 | `waveshare_lcd7` (pestañas), `waveshare_lcd7_v2` (tipo emisora) |
| ESP32-S3-Touch-LCD-3.5B y 3.5B-C | 3,5", 480×320 (horizontal) | `waveshare_lcd35b` |
| ESP32-S3-Touch-LCD-2.8B | 2,8", 480×640 (vertical) | `waveshare_lcd28b` |
| ESP32-S3-Touch-LCD-1.69 | 1,69", 240×280 | `waveshare_lcd169` |
| ESP32-S3-Touch-AMOLED-2.06 | 2,06", 410×502 AMOLED | `waveshare_amoled206` |

**Documentación**: [manual de usuario](docs/MANUAL_ES.md) ([English](docs/MANUAL_EN.md)), [guía rápida](docs/QUICKSTART_ES.md) ([English](docs/QUICKSTART_EN.md)), [placas y pines](docs/HARDWARE.md), [reloj OpenHamClock](docs/HAMCLOCK.md).

La interfaz tiene el formato de la pantalla del rotor (tarjetas, listas clave / valor, brújula, DejaVu Sans) con la paleta de la app Android o la del rotor (Settings > Theme), es la misma en todas y se adapta al tamaño (en las pequeñas las pestañas son iconos y las tablas tienen menos columnas). Pines y lo que falta por verificar de cada placa: `docs/HARDWARE.md`.

No es un tracker: no lleva radio LoRa ni GPS. Muestra los datos del tracker y lo controla, y por **WiFi** recoge los datos del barco de la red local (gpsd, Signal K, NMEA 0183 por TCP o UDP, el NMEA del móvil, el instrumento de viento), con la misma conectividad que el plotter.

Copyright (C) 2026 Manuel - EA7JRS. GPL-3.0-or-later.

## Pestañas (7B, LCD-7, 3.5B, 2.8B, 1.69)

| Pestaña | Qué hace |
|---|---|
| Status | Posición GNSS, modo, perfil, batería. Baliza ahora, digipeater, cambio de modo (reinicia el tracker) |
| Heard | Estaciones oídas por el tracker: distancia desde el GNSS del tracker, RSSI, SNR, antigüedad, comentario |
| Messages | Registro de mensajes APRS y envío con teclado táctil (`msg`) |
| Sensors | Batería, temperatura, humedad, presión, QNH, altitud barométrica, rumbo; avisos oficiales y tiempo espacial |
| SAT / Rotor | Satélite en curso (azimut, elevación, distancia) y objetivo del rotor |
| Mirror / Tracker | Espejo de la pantalla del tracker (`screen`); en la 3.5B, 2.8B, 1.69 y AMOLED 2.06, **pantalla del tracker**: sus páginas dibujadas aquí con sus datos (`view`), el reloj, la red y la batería propios de la pantalla |
| DAPNET | Avisos recibidos por el tracker en modo DAPNET |
| Network | Datos del barco de la red local (posición, velocidad, rumbo, sonda, viento con Beaufort, aire con rocío y sensación, sol y luna, AIS con CPA) con su origen, estado de la WiFi y del servidor, y su configuración |
| Settings | PIN del tracker, dirección del tracker, olvidar emparejamiento, luz de fondo, paleta (*Theme*), hora (*Link > Clock*) |

## Pantalla del tracker (3.5B, 2.8B, 1.69 y AMOLED 2.06)

En las placas pequeñas la pantalla hace de **pantalla en color del tracker**: dibuja ella sus páginas con los datos que le manda (orden `view`, tracker 5.5.3) y pone lo suyo (reloj RTC, red, batería). ◀ / ▶ o deslizar cambia de página, tocar cambia de vista, OK abre el menú de la página.

| Qué | Dónde |
|---|---|
| MAIN, MESSAGES, LAST APRS, STATIONS, GPS con el cielo, COMPASS, ALTIMETER, TELEMETRY con HF, CLOCK con sol, luna y mareas | Las páginas del tracker |
| APRS RADAR, AIS RADAR, WIND, NAVTEX, ROTOR con control, GM (monitor de grupo con GO TO, ping y mensajes rápidos) | Páginas propias o dibujadas aquí |
| SATELLITE (cielo, tramas enteras con `satfr` y su decodificación AX.25 / `T#`, TLE al día por la WiFi de la pantalla), MORSE (decodificador y **manipulador** de la pantalla), DAPNET, FM, BROADCAST, SSDV (imagen recibida y foto de la cámara de la 3.5B-C) | Páginas de los modos |
| RADIO: emisora por CAT (rigctld de Hamlib por la WiFi, p. ej. FT-891; o los pads del UART con FT-817 / 818 / 857 / 897, FT-991A, Icom, Kenwood): frecuencia, banda, modo, VFO | Página propia |
| Luces TX / RX / MSG / EMG, ventana de emergencias, sonido de los avisos, temas (automático, oscuro, claro, nocturno, táctico) | En todas |

Periféricos de cada placa (batería, altavoz o zumbador, botones BOOT / PWR, IMU, microSD, cámara; en la 7B y la LCD-7, NMEA 2000 y RS485): `docs/HARDWARE.md` > *Periféricos*.

## Enlace con el tracker

1. En el tracker: BLE activado (WebUI → Bluetooth) y, mejor, un *Control PIN* propio (por defecto `123456`).
2. La pantalla busca el primer tracker que anuncie el servicio KISS, TNC2 o de control y se empareja con el PIN guardado (Settings). Si el PIN cambia en el tracker: **Forget pairing** y volver a conectar.
3. Si hay varios trackers, escribir su dirección BLE en Settings.

## Red local (pestaña Network)

La misma conectividad que el plotter náutico ([EA7JRS/APRS-LoRa-Plus-Plotter](https://github.com/EA7JRS/APRS-LoRa-Plus-Plotter)): WiFi cliente, **un servidor TCP** y escucha **UDP**, en una tarea aparte (una red caída no para la pantalla).

| Servidor | Puerto | Qué llega |
|---|---|---|
| NMEA 0183 | 10110 | Sentencias NMEA y AIS (`!AIVDM`) de cualquier equipo de la red |
| gpsd | 2947 | NMEA del receptor de gpsd (`?WATCH`) |
| Signal K | 8375 | Deltas del barco propio (suscripción a `vessels.self`); avisos `notifications.*` en estado *alarm* / *emergency* |
| Dirección vacía | 10110 | El móvil que da la WiFi (punto de acceso) con la app APRS LoRa+ y su servidor NMEA encendido |

Por **UDP** (por ejemplo, 10110) entra el NMEA que se difunde en la red, como el del instrumento de viento de 4″. Con una clave de **OpenWeatherMap**, viento, presión y temperatura de internet en la posición del barco (en ámbar: estimado).

Cada dato se toma de la mejor fuente que esté al día: red (LAN), tracker por BLE (TRK, solo la posición, el rumbo y la velocidad de su GNSS) e internet (WEB). A los 10 s sin la fuente mejor entra la siguiente. Los blancos AIS de la red salen con distancia, demora y CPA (riesgo con CPA ≤ 0,5 mn y TCPA ≤ 20 min, en rojo).

**Hora**: el reloj de la pantalla se pone con la del GNSS del tracker (evento `gnss`) o la del GPS que llegue por la red (RMC / ZDA) y, sin GPS, con NTP por la WiFi: `ntp.roa.es`, la hora oficial de España (Real Instituto y Observatorio de la Armada), con `hora.roa.es` y `pool.ntp.org` de reserva. Mientras la del GPS esté al día (6 h), NTP no la sustituye. Settings > Link > *Clock* enseña la hora UTC y de dónde sale.

**Cálculos** (las fórmulas del plotter, las mismas en todos los equipos APRS LoRa+): fuerza **Beaufort** junto al viento real y al de internet, **punto de rocío** y **sensación térmica** junto a la temperatura, **sol** (salida, puesta y crepúsculo civil) y **luna** (fase, iluminada, salida y puesta) del día en la posición, en hora UTC, y rumbo verdadero con la **declinación** del Modelo Magnético Mundial (WMM2025) cuando solo llega un rumbo magnético (HDG / HDM).

**Avisos oficiales** por la misma WiFi: AEMET (con posición, los avisos cuyo polígono la tiene dentro; sin ella, por las palabras de *Alert zones*), MeteoAlarm (*Country (ISO)*), NWS, tsunamis, terremotos y tiempo espacial, con ventana emergente del color del nivel.

La configuración se guarda en la pantalla (WiFi, servidor, puertos, clave). El código común está en `lib/plotter_core` y `lib/aprs_links`, copiado del plotter con `tools/sync_links.sh` (se cambia allí, donde tiene sus pruebas, y se vuelve a copiar). El Bluetooth NMEA del plotter (pasarela XIAO, instrumento de viento) no está activado aquí todavía: la pantalla ya usa el Bluetooth para el tracker.

## Reloj (OpenHamClock)
La 7B también puede ser un reloj de radioaficionado con los datos de [OpenHamClock](https://github.com/accius/openhamclock) por WiFi, con CAT por `rigctld` de Hamlib: entorno `waveshare_lcd7b_hamclock`, ver [docs/HAMCLOCK.md](docs/HAMCLOCK.md).

## Compilar

```
pio run -e waveshare_lcd7b      # o cualquiera de los entornos de la tabla
```

Usa pioarduino (Arduino-ESP32 3.x), LVGL 9.6, NimBLE-Arduino 2.5 y ArduinoJson 7.4. La CI compila en cada subida y ejecuta en el PC las pruebas del protocolo, de la v2, del reloj y del CAT (`test/`).

## Instalar

Desde el instalador web del proyecto (Chrome o Edge, placa por USB): https://ea7jrs.github.io/APRS-LoRa-Plus/install/#display

## Estado

Versión **5.5.3** (con el tracker 5.5.3). La LCD-7 con pestañas está **probada en la placa** (pantalla, imagen y táctil). El resto compila en la CI y pasa sus pruebas en el PC, pero está **sin probar en la placa**: ver `docs/HARDWARE.md` antes del primer arranque. **La 7 y la 7B no son compatibles**: cada una necesita su firmware.

## Interfaz tipo emisora (7B v2 y LCD-7 v2)
`waveshare_lcd7b_v2` y `waveshare_lcd7_v2`: la interfaz de la app Android (radio de dos bandas, teclas [F], estaciones, mensajes, SAT, caja del rotor y CAT, DX Cluster, AIS, configuración y firmware del tracker). Necesita WiFi para el DX Cluster, el tiempo de internet, el mapa, los avisos y el firmware.

Mapa: OpenStreetMap, IGN topográfico y ortofoto, oscuro, Esri (con tu clave ArcGIS) y OpenSeaMap, con las estaciones, los barcos AIS, tu posición y el haz del rotor encima. Con una microSD las zonas ya vistas funcionan sin conexión. Datos: © OpenStreetMap contributors; IGN España (CC BY 4.0); OpenSeaMap; Esri.

Avisos (pantalla *Weather warnings*, tecla WARN): los oficiales de AEMET (con tu clave gratuita de OpenData) o de Meteoalarm, y los que manda el tracker (los baja la app: AEMET, MeteoAlarm, NWS, terremotos, tsunamis…), con ventana emergente del color del nivel; el tiempo espacial del tracker va en la línea de estado.

Rotor (pantallas ROTOR y SAT): la misma esfera que la app, la caja del rotor y sat-aprs (aguja azul = posición, ámbar = objetivo, verde = rumbo del tracker en movimiento, rojo = topes).
