# APRS LoRa+ Display — manual de usuario

Copyright (C) 2026 Manuel - EA7JRS. GPL-3.0-or-later. Versión **5.5.3**.

APRS LoRa+ Display es una pantalla táctil para el tracker **APRS LoRa+**. No lleva radio LoRa ni GPS: se une al tracker por
Bluetooth LE, enseña lo que oye y lo maneja entero, como la app Android. Con WiFi añade la red del barco, el tiempo de
internet, los avisos oficiales, el DX Cluster, el mapa y la caja del rotor.

Guía rápida: [QUICKSTART_ES.md](QUICKSTART_ES.md). Pines y lo que falta por comprobar de cada placa: [HARDWARE.md](HARDWARE.md).
Reloj OpenHamClock: [HAMCLOCK.md](HAMCLOCK.md).

## 1. Placas y firmware

| Firmware (entorno) | Placa Waveshare | Interfaz |
|---|---|---|
| `waveshare_lcd7b` | ESP32-S3-Touch-LCD-7B (1024×600) | Pestañas |
| `waveshare_lcd7b_v2` | ESP32-S3-Touch-LCD-7B | Tipo emisora (la de la app) |
| `waveshare_lcd7b_hamclock` | ESP32-S3-Touch-LCD-7B | Reloj OpenHamClock ([HAMCLOCK.md](HAMCLOCK.md)) |
| `waveshare_lcd7` | ESP32-S3-Touch-LCD-7, sin B, rev 1.2 (800×480) | Pestañas |
| `waveshare_lcd7_v2` | ESP32-S3-Touch-LCD-7, sin B | Tipo emisora, a escala |
| `waveshare_lcd35b` | ESP32-S3-Touch-LCD-3.5B y 3.5B-C (480×320) | Pestañas |
| `waveshare_lcd28b` | ESP32-S3-Touch-LCD-2.8B (480×640) | Pestañas |
| `waveshare_lcd169` | ESP32-S3-Touch-LCD-1.69 (240×280) | Pestañas (iconos) |
| `waveshare_amoled206` | ESP32-S3-Touch-AMOLED-2.06 (410×502, AMOLED) | Pantalla del tracker (de serie) y pestañas |

**La 7 y la 7B no son la misma placa**: la 7 (800×480, expansor CH422G) no arranca con el firmware de la 7B (la pantalla se
queda negra) y al revés. Mira la serigrafía: la 7B pone «7B».

Estado: la LCD-7 con pestañas está probada en la placa (pantalla, imagen y táctil). El resto compila, pasa sus pruebas en el
PC y está **sin probar en la placa**.

## 2. Instalar

1. Abre **https://ea7jrs.github.io/APRS-LoRa-Plus/install/#display** en Chrome o Edge (ordenador, o Android con cable OTG).
2. Conecta la placa por USB, pulsa *Detectar placa* o elígela a mano, y elige el firmware de la tabla anterior.
3. *Instalar*. La configuración guardada en la placa se conserva.

En la 7B y la 7 el puerto serie es el USB-C de la UART (CH343): usa ese conector. Por USB la placa contesta a `APRS-INFO?`
con `device=display`, que es como la reconoce el instalador.

También se puede compilar con PlatformIO: `pio run -e <entorno> -t upload`.

## 3. Unirla al tracker

1. En el tracker (WebUI > Bluetooth): Bluetooth encendido y, mejor, un *Control PIN* propio (de serie `123456`).
2. En la pantalla: *Settings* (pestañas) o *Settings > TRACKER LINK* (v2): el mismo PIN. La dirección puede quedar vacía:
   se une al primer tracker que anuncie el servicio KISS, TNC2 o de control. Con varios trackers cerca, escribe su
   dirección BLE.
3. La primera vez se empareja con el PIN; después vuelve a unirse sola al arrancar o si se corta.
4. Si cambias el PIN del tracker: *Forget pairing* y volver a unir.

El tracker admite un solo equipo de control a la vez por BLE: si la app del móvil está unida, la pantalla espera.

## 4. Interfaz con pestañas (7B, LCD-7, 3.5B, 2.8B, 1.69)

En las pantallas grandes las pestañas llevan texto a la izquierda; en las pequeñas son iconos y las tablas tienen menos columnas.

| Pestaña | Qué hace |
|---|---|
| **Status** | Posición GNSS, modo de radio, perfil, batería. Baliza ahora, digipeater y cambio de modo (el tracker se reinicia) |
| **Heard** | Estaciones oídas por el tracker: distancia desde su GNSS, RSSI, SNR, antigüedad y comentario |
| **Messages** | Mensajes APRS del tracker y envío con el teclado táctil |
| **Sensors** | Batería, temperatura, humedad, presión, QNH, altitud barométrica, rumbo; viento con Beaufort; tarjetas *Official alerts* y *Space weather* |
| **SAT / Rotor** | Satélite en curso (azimut, elevación, distancia) y objetivo del rotor del tracker |
| **Mirror** / **Tracker** | Espejo de la pantalla del tracker; en la 3.5B, 2.8B, 1.69 y AMOLED 2.06 se llama *Tracker* y abre la pantalla del tracker (apartado 4.1) |
| **DAPNET** | Avisos recibidos por el tracker en modo DAPNET |
| **Network** | Red local del barco, internet y avisos (apartado 6) |
| **Settings** | PIN y dirección del tracker, olvidar emparejamiento, luz de fondo, paleta (*Theme*: la de la app o la del rotor, se aplica al reiniciar) y *Link > Clock* (hora UTC y de dónde sale) |

### 4.1 Pantalla del tracker (3.5B, 2.8B, 1.69 y AMOLED 2.06)

En la cabecera, tras la batería del tracker, **dos luces** con las reglas de la app: la de la **radio** (roja emitiendo, verde al oír un paquete) y la de **avisos** (ámbar 1 s cada 5 s con mensajes sin leer; roja parpadeando con una emergencia, con aro blanco si lleva el destello). El título va siempre centrado; en la 1.69 la batería es solo el icono.

Las páginas del tracker, dibujadas por la propia pantalla a su resolución y en color. No es un espejo: el tracker manda solo los datos que la pantalla no tiene (posición, sensores, estaciones oídas, mensajes, avisos, estado de la baliza y de la brújula: orden `view`, firmware con `caps.view`). Lo demás lo pone la pantalla:

- **Hora**: su reloj PCF85063, corregido con el GPS del tracker o con NTP si tiene WiFi.
- **Sol, luna, locator, distancias y rumbos**: los calcula ella.
- **Tiempo de internet o de la red local, avisos y tiempo espacial**: los de su pestaña Network, si el tracker no los tiene.
- **Su propia batería**: abajo a la derecha (3.5B y 1.69).

En la 1.69 y la 2.8B sale sola al arrancar; en la 3.5B, con la pestaña *Tracker*. Se recuerda la última elección.

| Gesto | Qué hace |
|---|---|
| ◀ / ▶, o deslizar | Página anterior / siguiente (solo las que tiene el modo del tracker) |
| Tocar la página | Otra vista: LAST APRS resumen / detalle, GPS datos / cielo, TELEMETRY sensores / avisos / tiempo espacial / HF, CLOCK reloj / sol / luna / mareas. En STATIONS abre la estación tocada |
| OK | Menú de la página: las mismas opciones que la pulsación larga del tracker (`actlist` / `act`) y, al final, *Display theme* |
| Mantener OK | Página de entrada del modo |
| Tocar la cabecera | Vuelve a las pestañas |

**Mareas** (cuarta vista de CLOCK, tras el sol y la luna): altura de ahora y si sube o baja, coeficiente del día (vivas / muertas, con el `ephem` del plotter), curva de 6 h atrás a 18 h adelante con las pleamares y bajamares, y las siguientes. Fuentes, por orden: IHM (pendiente), cálculo armónico propio con el puerto más cercano a menos de 30 km (la tabla de puertos está por llenar, con TICON-3) y Open-Meteo Marine por la WiFi de la pestaña Network (modelo; **no vale para navegar**).

**HF** (última vista de TELEMETRY, con tiempo espacial y posición): LUF, frecuencia óptima y MUF de ahora y estado de las 10 bandas de 160 a 10 m (abierta, regular, mala, absorbida, cerrada), con las fórmulas del tracker: flujo solar (o manchas solares), altura del sol aquí, rayos X, viento solar de L1 y Kp / Hp30. Si la app manda la MUF de la ionosonda, manda esa.

**ROTOR** (con el rotor activado en el tracker): esfera centrada con el objetivo (ámbar) y la aguja del rotor (azul), y en las esquinas el acimut y la elevación del objetivo, la fuente con su distancia y la posición del rotor. Tocar la página abre el control: a mano (acimut ±10°, elevación ±5°; el tracker lo sigue mientras la pantalla lo repite, hasta AUTO o 10 min), PARK, la fuente (APRS, objetivo fijo, última oída, baliza CW, sol, luna) y el objetivo fijo.

**WIND** (propia de la pantalla, tras TELEMETRY; solo sale si hay viento): la rosa del instrumento de viento del plotter con la esfera de COMPASS. Proa arriba, sectores de ceñida en rojo (babor) y verde (estribor), aguja A (aparente, naranja) y R (real, azul), centrada, y en las esquinas AWA, AWS, TWA (con la TWD debajo) y TWS (con la fuerza Beaufort). El viento sale de la red propia (pestaña Network: TCP, UDP, Signal K, la pasarela NMEA 2000); el real se calcula con el aparente, la velocidad y el rumbo (el del tracker si la red no lo da). Sin anemómetro, el viento de internet (OpenWeatherMap de la pantalla o el que manda el tracker), en ámbar y solo real.

**AIS RADAR** (propia de la pantalla, tras STATIONS; sale si hay blancos AIS; con el tracker en modo AIS es su página AIS): como el radar AIS del plotter. Norte arriba, nuestra posición en el centro con el vector de 6 minutos, los grados en la corona y tres anillos de distancia; el alcance (0,75 a 48 mn) se ajusta solo a los seis más cercanos y a los que tienen riesgo. Cada blanco con su número, su vector de 6 min y un triángulo hacia la proa (rombo amarillo = ayuda a la navegación, gris = perdido, rojo con un círculo = riesgo de abordaje). En las esquinas: blancos y cuántos con riesgo, alcance, el más importante (peligroso o el más cercano) con distancia, demora, CPA y TCPA. Tocar la página pasa a la lista (nombre, distancia, demora, CPA / TCPA, los peligrosos primero). Blancos de la red propia (pestaña Network: AIS por TCP / UDP, con el CPA calculado aquí) y los que oye el tracker.

**APRS RADAR** (propia de la pantalla, tras STATIONS; sale si hay estaciones con posición y la nuestra del GNSS del tracker): como AIS RADAR con las estaciones APRS oídas. Norte arriba, nosotros en el centro con el vector de 6 minutos, el símbolo de cada estación con su indicativo y su vector de 6 min si se mueve, y la última oída con un aro verde. El alcance (1 a 1000 km, mi o mn según las unidades del tracker) abarca las tres cuartas partes más cercanas, para que una estación muy lejana no amontone las demás en el centro. Esquinas: estaciones, alcance, la más cercana y la última oída. Tocar la página pasa a la lista por distancia.

**GM** (monitor de grupo; es la página GROUP del tracker, con la vigilancia de grupo activada en su WebUI > Station > Group watch): radar con los miembros numerados (verde = en alcance, rojo hueco = fuera, gris = aún sin saber), la distancia máxima del grupo en rojo y, en las esquinas, cuántos están en alcance, el alcance, el más cercano y cuántos están fuera. Tocar la página pasa a la lista (estado, distancia y demora o cuánto hace que se oyó). **OK** abre las acciones: por miembro, GO TO (el tracker pasa a COMPASS con él de objetivo), PING y mensajes rápidos (QSL, 73, TNX, WAIT, CALL ME, QSY…); y para todos los que están en alcance, PING ALL y los mismos mensajes.

**Páginas de los modos del tracker** dibujadas aquí con sus datos:
- **SATELLITE**: el cielo con el satélite (grados en la corona, anillos de 30° y 60°) y en las esquinas elevación, acimut, distancia con la velocidad radial y la cuenta hasta AOS / LOS; tocar = **lo recibido del satélite** (telemetría y paquetes del receptor con Doppler: modo, frecuencia, nivel y cada texto); tocar otra vez = **FRAMES**, las tramas enteras (con el tracker 5.5.3, orden `satfr`; la pantalla guarda las 40 últimas; también las de la T-TWR, de AFSK y de 9600): hora, origen y destino, decodificador y nivel. Tocar una la abre: cabecera AX.25, telemetría decodificada (de momento la telemetría APRS `T#`; los decodificadores de cada satélite se añaden en `src/satdec.cpp`), texto y volcado hexadecimal, por páginas. OK > *Satellite data (WiFi)*: la pantalla baja la lista de satélites (`sats_all.txt`, la misma de la app y de la Raspberry del rotor: TLE de CelesTrak y transmisores de SatNOGS) con su WiFi, se queda con los grupos elegidos y los favoritos del tracker hasta lo que le cabe y se la sube por BLE; *Update now*, grupos y automático (cuando los TLE del tracker tengan más de 2, 3 o 7 días; nunca durante una escucha). También contesta a *Update data* del menú SAT del tracker. En la 7B v2, pestaña DATA de la pantalla Satellites.
- **DAPNET**: los avisos recibidos (RIC, hace cuánto, nivel y texto; los propios en ámbar, los erróneos en rojo).
- **MORSE**: el **decodificador CW** del tracker (texto, nivel con SNR, WPM y frecuencia); OK > *Listen CW: start / stop*. Segunda vista, **MORSE KEY**: el manipulador de la pantalla (3.5B, 2.8B, 1.69, AMOLED 2.06): palas o manipulador vertical a masa en GPIO44 (punto) y GPIO43 (raya); en la 3.5B solo GPIO43 de serie (el 44 es el del altavoz; otra patilla para la raya con `KEY PINS` por la consola USB). Al manipular pasa sola a esa vista: luz de la línea, modo, a dónde va (al tracker en modo MORSE, o solo el tono local) y lo manipulado ya decodificado, con la letra en curso en ámbar. OK > *Key*: encender / apagar, vertical / iámbico A / iámbico B, velocidad, tono local (600, 700, 800 Hz o nada; AMOLED, 3.5B y 1.69) e invertir palas. Para que el tracker emita hay que tener activada la emisión del manipulador en su WebUI (CW); si no, solo suena en él.
- **FM** (T-TWR): frecuencia, memoria, desplazamiento, tono, potencia, S-metro, satélite y ARTS.
- **BROADCAST**: frecuencia, emisora RDS, RadioText, nivel, estéreo y volumen.
- **SSDV**: **la última imagen recibida** (se baja del tracker por trozos y se ajusta a la pantalla); tocar = estado (emisión, recibidas, paquetes).

**NAVTEX** (propia de la pantalla, tras WIND / TELEMETRY; sale con mensajes): los mensajes que llegan por la red propia en sentencias NRX desde el receptor **Navtex** de EA7JRS, el plotter o la app APRS LoRa+ (pestaña Network: el UDP de la pantalla como destino UDP de Navtex, o su servidor TCP como servidor NMEA). Lista con la franja del color del asunto (D rojo: búsqueda y salvamento; A, B, L ámbar; E cian); tocar uno abre su texto, que se pasa tocando (ZCZC / NNNN atenuados, la zona de cada línea —«STRAIT:»— en cian y los avisos de temporal en ámbar). Con un mensaje D o la alarma `ALR` de Navtex: franja roja, alarma sonora (AMOLED 2.06) y **OK > Acknowledge SAR alarm** (manda `ACK,003` al servidor TCP de Navtex). Los mensajes no se borran a mano (OMI MSC.508(105)).

**RADIO** (propia de la pantalla; sale con la emisora por CAT enlazada), con el aspecto de la pantalla CAT de la caja del rotor y de la app: tarjeta con la emisora, la luz del enlace, la frecuencia y las pastillas de modo, VFO y RX / TX; S-metro IARU de colores (S1…S9 y +10…+60) y, si caben, teclas en la propia página: **−**, **Step** (10 Hz, 100 Hz, 1 kHz, 10 kHz), **+**, **A / B** y los modos. **OK**: sintonía ±10 kHz / 1 kHz / 100 Hz / 10 Hz, bandas de 160 m a 70 cm (cada una recuerda su última frecuencia; la primera vez, el dial de FT8), modos LSB / USB / CW / AM / FM / DATA, VFO A / B, y el enlace (apagado, pads del UART o rigctld por la WiFi) con protocolo y velocidad. La dirección de rigctld se pone en la pestaña Network > *Radio CAT* (o por la consola USB: `CAT NET <ip> [puerto]`, `CAT UART`, `CAT OFF`, `CAT?`, `CAT FREQ <Hz>`, `CAT MODE <modo>`). **FT-891**: solo tiene CAT por USB, así que va por rigctld en un PC o una Raspberry: `rigctld -m 1036 -r /dev/ttyUSB0 -s 4800 -t 4532`. Conexiones de los pads: `docs/HARDWARE.md` > *Emisora por CAT*. Los pads del UART son del manipulador o del CAT, no de los dos.

**Periféricos** (sin probar en las placas; tabla en `docs/HARDWARE.md`): la 3.5B suena por su altavoz y la 2.8B por su zumbador, como la AMOLED y la 1.69; BOOT y PWR funcionan también en la 3.5B y la 1.69 (y BOOT en la 2.8B); batería de la 2.8B y de la 7B; OK > *Display options*: levantar para encender (AMOLED, 1.69), inclinación al rotor del tracker (`att`), nivel, y registro en la microSD (`/aprslora`, un archivo por día). En la 3.5B-C, página SSDV: OK > *Camera: take a photo*, *Send photo to tracker* y *Transmit it (SSDV)*. En la 7B y la LCD-7, Network > *Boat bus*: NMEA 2000 por el CAN y NMEA 0183 / AIS por el RS485.

**AMOLED 2.06 (tipo reloj)**: toca los avisos con **los tonos del tracker** por su altavoz (mensaje nuevo, emergencia, cuenta atrás del SOS, grupo dentro / fuera, riesgo de abordaje, batería baja) y vibra con los importantes; OK > *Display sound* elige tonos del tracker, campanas APRS o nada, y el volumen. Botones: **BOOT** corto = página siguiente, largo = OK; **PWR** corto = calla la alarma de una emergencia o apaga / enciende la pantalla (mantenerlo 6 s apaga la placa). Un toque o un aviso enciende la pantalla.

**Emergencias**: ventana sobre cualquier pantalla, también con las pestañas y en la 7B / LCD-7, como la del plotter y la app: baliza o mensaje de emergencia APRS, hombre al agua, socorro y riesgo de abordaje AIS (con distancia, rumbo, posición y texto; SILENCE calla la alarma del tracker, STATION abre la estación, CLOSE la cierra y esa estación no la vuelve a abrir en 10 min) y la emergencia propia (SOS, EAI, hombre caído: I'M OK y STOP).

**Tema** (*Display theme*, en el menú de OK): automático (claro con el sol arriba en la posición del tracker, oscuro de noche), oscuro, claro y nocturno / táctico en rojo, verde o azul (todo en tonos de un color sobre negro, también los símbolos y la esfera). Se recuerda.

Páginas dibujadas aquí: GM (GROUP), SATELLITE, DAPNET, MORSE, FM, BROADCAST, SSDV, NAVTEX, ROTOR, WIND, APRS RADAR, AIS RADAR (y la AIS del modo AIS), MAIN, MESSAGES, LAST APRS, STATIONS, GPS (con el cielo y la señal de cada satélite), COMPASS (esfera como la de sat-aprs, centrada, con rumbo, demora, distancia y llegada en las cuatro esquinas), ALTIMETER (con el perfil), TELEMETRY y CLOCK. El resto de páginas de los modos (CW BEACON, WSPR, LR-FHSS, RTTY...) salen de momento como el texto de la pantalla del tracker.

## 5. Interfaz tipo emisora (7B v2 y LCD-7 v2)

La misma forma de manejo que la app Android: pantalla de radio de dos bandas, teclas táctiles abajo y la tecla **[F]**.

- **Pantalla RADIO**: banda A = el tracker (modo, frecuencia, perfil, S-meter de la última estación oída, LED TX / RX / MSG /
  EMG); banda B = el CAT de la caja del rotor. Debajo, BEACON, DIGI, ROTOR y las últimas estaciones oídas.
- **[F]**: tres páginas de funciones. *APRS*: S.LIST, MSG, BEACON, BCN (baliza ahora), GPS, WX, MAP, DISP, DAPNET, DIGI,
  WARNINGS. *RADIO*: DX, SAT, ROTOR, AIS, CW RX, MODE. *SYSTEM*: REMOTE, CONFIG, FIRMWARE, SENSORS, SETTINGS, TRACKER,
  REBOOT, ABOUT. Cada tecla enseña su estado debajo (estaciones oídas, satélites, barcos…).
- **Teclas táctiles**: las cinco de abajo se eligen manteniendo pulsada una tecla del menú [F] (*Settings > DEFAULT TOUCH
  KEYS* las devuelve a las de serie).
- **Menú lateral** (botón ☰ de la cabecera): todas las pantallas.

| Pantalla | Qué hace |
|---|---|
| **Stations** / **Station** | Lista de estaciones oídas y ficha con brújula (norte arriba o rumbo arriba), distancia, rumbo, señal, tiempo APRS y ROTOR |
| **Messages** / **Conversation** | Mensajes por conversación, escribir y responder |
| **Map** | Mapa con estaciones, barcos AIS, tu posición y el haz del rotor (apartado 7) |
| **Weather** | Estaciones meteorológicas APRS con viento, Beaufort, rocío, sensación y tendencia de la presión |
| **Weather warnings** | Avisos oficiales (apartado 8) |
| **Display** | Brújula, cielo GPS, altitud o reloj (sol y luna) a pantalla completa |
| **DX cluster** | Spots de un nodo telnet (de serie EA4URE), con filtros de origen, banda y modo, y TUNE al CAT de la caja |
| **Satellites** | Paso en curso, lista y elección de satélite, con la esfera del rotor |
| **Rotor box** | Caja APRS LoRa+ Rotor por WiFi (TCP 4534) o BLE: esfera, ir a, mover, parar, aparcar, seguir al tracker o a una estación, CAT con Doppler |
| **AIS** | Barcos que manda el tracker (modo AIS de la T-TWR) con CPA |
| **Tracker**, **Sensors**, **Remote**, **Config**, **Firmware** | Lo mismo que en la app: modo, perfiles, sensores, todas las opciones del menú del tracker, su configuración entera y la actualización de su firmware por BLE |
| **DAPNET** | Avisos DAPNET |
| **Settings** | Tracker, WiFi, DX Cluster, OpenWeatherMap, pantalla, mapa, unidades (métrico, náutico, imperial) |

**Esfera del rotor** (ROTOR y SAT, igual que en la app, la caja del rotor y sat-aprs): aguja azul = posición, ámbar =
objetivo, verde = rumbo del tracker cuando va a más de 3 km/h, rojo = topes mecánicos.

**Firmware del tracker** (pantalla Firmware): con WiFi, la pantalla baja la versión publicada de la placa del tracker,
comprueba su SHA-256 y la envía por Bluetooth; el tracker la vuelve a comprobar antes de activarla.

## 6. Red local e internet (pestaña Network de las placas con pestañas)

La misma conectividad que el plotter: WiFi cliente, **un servidor TCP** y escucha **UDP**, en una tarea aparte (si la red se
cae, la pantalla sigue).

| Servidor | Puerto | Qué llega |
|---|---|---|
| NMEA 0183 | 10110 | Sentencias NMEA y AIS de cualquier equipo de la red |
| gpsd | 2947 | NMEA del receptor de gpsd |
| Signal K | 8375 | Datos del barco propio; avisos en estado *alarm* / *emergency* |
| Dirección vacía | 10110 | El móvil que da la WiFi con la app APRS LoRa+ y su servidor NMEA encendido |

- Por **UDP** entra el NMEA difundido en la red, como el del instrumento de viento de 4″.
- **OpenWeatherMap** (clave gratuita): viento, presión y temperatura de internet en la posición, en ámbar (estimado).
- Cada dato sale de la mejor fuente al día: red (LAN), tracker (TRK, posición, rumbo y velocidad de su GNSS) e internet
  (WEB). A los 10 s sin la mejor entra la siguiente.
- Blancos AIS de la red con distancia, demora y CPA; en rojo con CPA ≤ 0,5 mn y TCPA ≤ 20 min.
- **Cálculos** (los mismos en todo APRS LoRa+): Beaufort, punto de rocío, sensación térmica, sol y luna del día, y rumbo
  verdadero con la declinación del WMM2025 si solo llega HDG / HDM.
- **Hora**: la del GNSS del tracker o del GPS de la red; sin GPS, NTP (`ntp.roa.es`, con `hora.roa.es` y `pool.ntp.org`). La
  del GPS manda durante 6 h.

En la v2 la WiFi se configura en *Settings > WIFI* y la usan el DX Cluster, el tiempo de internet (que también se manda al
tracker y, con viento, a la caja del rotor), el mapa, los avisos y el firmware.

## 7. Mapa (v2)

Capas: OpenStreetMap, IGN topográfico, ortofoto PNOA, oscuro, Esri (con tu clave de ArcGIS) y radar; OpenSeaMap encima
como opción. Necesita WiFi. Con una microSD las teselas vistas se guardan en `/maps` y funcionan sin conexión.
Datos: © OpenStreetMap contributors; IGN España (CC BY 4.0); OpenSeaMap; Esri.

## 8. Avisos oficiales

- **Placas con pestañas** (con WiFi): AEMET en España, MeteoAlarm en el resto de Europa (país en *Country (ISO)*), NWS en
  EE. UU., tsunamis, terremotos (USGS, EMSC, ShakeNet de Raspberry Shake) y tiempo espacial (SWPC, con los colores de las escalas de NOAA: amarillo, naranja claro, naranja, rojo y rojo oscuro para los niveles 1 a 5), cada 15 min. Los de AEMET, con posición (del tracker o
  de la red), son los que tienen dentro esa posición según el polígono de cada aviso; sin posición, por las palabras de
  *Alert zones* («Huelva, Cádiz»). Ventana emergente del color del nivel y resumen en Sensors.
- **v2**: pantalla *Weather warnings* (tecla WARN): AEMET (con tu clave gratuita de OpenData, con polígono y distancia) o
  Meteoalarm (país y zona); *POP-UP WINDOW FROM* elige desde qué nivel salta la ventana (amarillo, naranja, rojo o nunca).
- **En todas**: los avisos que manda el tracker (los baja la app: AEMET, MeteoAlarm, NWS, terremotos, tsunamis, SAME), con
  el tiempo espacial.

## 9. Alertas de emergencia

Ventana centrada sobre cualquier pantalla, con el diseño del plotter y de la app: baliza o mensaje APRS de emergencia,
peligro AIS (DISTRESS, riesgo de abordaje) y la alarma del tracker (EAI, hombre al agua). SILENCE ALARM, MAP, STATION y
CLOSE. La misma estación no vuelve a abrirla en 10 min. Las placas no tienen zumbador.

## 10. Problemas

| Qué pasa | Qué mirar |
|---|---|
| Pantalla negra | ¿Firmware de la placa correcta? (7 frente a 7B). Consola serie a 115200: el arranque dice qué falla |
| No se une al tracker | Bluetooth del tracker encendido, el mismo PIN, la app del móvil desconectada; *Forget pairing* tras cambiar el PIN |
| Sin datos de red | WiFi y servidor en Network; el estado sale arriba de la pestaña |
| Avisos o mapa vacíos | WiFi con salida a internet y hora puesta (Settings > Link > Clock) |
