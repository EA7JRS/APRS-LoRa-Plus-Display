# APRS LoRa+ Display — user manual

Copyright (C) 2026 Manuel - EA7JRS. GPL-3.0-or-later. Version **5.5.3**.

APRS LoRa+ Display is a touch screen for the **APRS LoRa+** tracker. It has no LoRa radio and no GPS: it links to the tracker
over Bluetooth LE, shows what the tracker hears and controls all of it, like the Android app. With Wi-Fi it adds the boat
network, internet weather, official alerts, the DX Cluster, the map and the rotor box.

Quick start: [QUICKSTART_EN.md](QUICKSTART_EN.md). Pins and what is still unchecked on each board: [HARDWARE.md](HARDWARE.md)
(Spanish). OpenHamClock clock: [HAMCLOCK.md](HAMCLOCK.md) (Spanish).

## 1. Boards and firmware

| Firmware (environment) | Waveshare board | Interface |
|---|---|---|
| `waveshare_lcd7b` | ESP32-S3-Touch-LCD-7B (1024×600) | Tabs |
| `waveshare_lcd7b_v2` | ESP32-S3-Touch-LCD-7B | Radio style (the app's) |
| `waveshare_lcd7b_hamclock` | ESP32-S3-Touch-LCD-7B | OpenHamClock clock |
| `waveshare_lcd7` | ESP32-S3-Touch-LCD-7, no B, rev 1.2 (800×480) | Tabs |
| `waveshare_lcd7_v2` | ESP32-S3-Touch-LCD-7, no B | Radio style, scaled |
| `waveshare_lcd35b` | ESP32-S3-Touch-LCD-3.5B and 3.5B-C (480×320) | Tabs |
| `waveshare_lcd28b` | ESP32-S3-Touch-LCD-2.8B (480×640) | Tabs |
| `waveshare_lcd169` | ESP32-S3-Touch-LCD-1.69 (240×280) | Tabs (icons) |
| `waveshare_amoled206` | ESP32-S3-Touch-AMOLED-2.06 (410×502, AMOLED) | Tracker screen (default) and tabs |

**The 7 and the 7B are different boards**: the 7 (800×480, CH422G expander) does not start with the 7B firmware (the screen
stays black) and the other way round. Check the silkscreen: the 7B says "7B".

Status: the LCD-7 with tabs has been tried on the board (screen, picture and touch). The rest builds, passes its tests on the
PC and is **untested on the board**.

## 2. Install

1. Open **https://ea7jrs.github.io/APRS-LoRa-Plus/install/#display** in Chrome or Edge (computer, or Android with an OTG cable).
2. Plug the board in over USB, press *Detect board* or pick it by hand, and choose the firmware from the table above.
3. *Install*. The settings stored on the board are kept.

On the 7B and the 7 the serial port is the UART USB-C (CH343): use that connector. Over USB the board answers `APRS-INFO?`
with `device=display`, which is how the installer recognises it.

You can also build with PlatformIO: `pio run -e <environment> -t upload`.

## 3. Link it to the tracker

1. On the tracker (WebUI > Bluetooth): Bluetooth on and, better, your own *Control PIN* (default `123456`).
2. On the display: *Settings* (tabs) or *Settings > TRACKER LINK* (v2): the same PIN. The address can stay empty: it links to
   the first tracker that advertises the KISS, TNC2 or control service. With several trackers around, type its BLE address.
3. The first time it pairs with the PIN; after that it links again by itself at start-up or when the link drops.
4. If you change the tracker PIN: *Forget pairing* and link again.

The tracker takes one control device at a time over BLE: while the phone app is linked, the display waits.

## 4. Tab interface (7B, LCD-7, 3.5B, 2.8B, 1.69)

On the large screens the tabs have text on the left; on the small ones they are icons and tables have fewer columns.

| Tab | What it does |
|---|---|
| **Status** | GNSS position, radio mode, profile, battery. Beacon now, digipeater and mode change (the tracker restarts) |
| **Heard** | Stations heard by the tracker: distance from its GNSS, RSSI, SNR, age and comment |
| **Messages** | The tracker's APRS messages and sending with the touch keyboard |
| **Sensors** | Battery, temperature, humidity, pressure, QNH, barometric altitude, heading; wind with Beaufort; *Official alerts* and *Space weather* cards |
| **SAT / Rotor** | Current satellite (azimuth, elevation, range) and the tracker's rotor target |
| **Mirror** / **Tracker** | Mirror of the tracker screen; on the 3.5B, 2.8B, 1.69 and AMOLED 2.06 it is called *Tracker* and opens the tracker screen (section 4.1) |
| **DAPNET** | Pages received by the tracker in DAPNET mode |
| **Network** | Boat network, internet and alerts (section 6) |
| **Settings** | Tracker PIN and address, forget pairing, backlight, palette (*Theme*: the app's or the rotor's, applied after a restart) and *Link > Clock* (UTC time and where it comes from) |

### 4.1 Tracker screen (3.5B, 2.8B, 1.69 and AMOLED 2.06)

In the header, after the tracker battery, **two lights** with the app's rules: the **radio** one (red transmitting, green on hearing a packet) and the **alerts** one (amber 1 s every 5 s with unread messages; blinking red during an emergency, white ring when it carries the flash). The title is always centred; on the 1.69 the battery is just the icon.

The tracker's pages, drawn by the screen itself at its own resolution and in colour. It is not a mirror: the tracker sends only the data the screen does not have (position, sensors, heard stations, messages, alerts, beacon and compass state: `view` command, firmware with `caps.view`). The screen provides the rest:

- **Time**: its PCF85063 clock, corrected with the tracker's GPS or with NTP when it has Wi-Fi.
- **Sun, moon, locator, distances and bearings**: it computes them.
- **Internet or local network weather, alerts and space weather**: from its Network tab when the tracker has none.
- **Its own battery**: bottom right (3.5B and 1.69).

The 1.69 and the 2.8B open it at start-up; on the 3.5B use the *Tracker* tab. The last choice is remembered.

| Gesture | What it does |
|---|---|
| ◀ / ▶, or swipe | Previous / next page (only those the tracker's mode has) |
| Tap the page | Another view: LAST APRS summary / detail, GPS data / sky, TELEMETRY sensors / alerts / space weather / HF, CLOCK clock / sun / moon / tides. On STATIONS it opens the tapped station |
| OK | Page menu: the same options as the tracker's long press (`actlist` / `act`) and, at the end, *Display theme* |
| Hold OK | The mode's home page |
| Tap the header | Back to the tabs |

**Tides** (fourth CLOCK view, after the sun and the moon): current height and whether it is rising or falling, the day's coefficient (springs / neaps, with the plotter's `ephem`), a curve from 6 h back to 18 h ahead with high and low waters, and the next ones. Sources, in order: IHM (pending), own harmonic computation with the nearest port within 30 km (the port table is still to be filled, with TICON-3) and Open-Meteo Marine over the Network tab Wi-Fi (a model; **not for navigation**).

**HF** (last TELEMETRY view, with space weather and a position): current LUF, optimum working frequency and MUF and the state of the 10 bands from 160 to 10 m (open, fair, poor, absorbed, shut), with the tracker's formulas: solar flux (or sunspots), sun elevation here, X-rays, L1 solar wind and Kp / Hp30. When the app sends the ionosonde MUF, that one is used.

**ROTOR** (with the rotor enabled in the tracker): centred dial with the target (amber) and the rotor needle (blue), and in the corners the target azimuth and elevation, the source with its distance and the rotor position. Tapping the page opens the control: manual (azimuth ±10°, elevation ±5°; the tracker follows while the screen repeats it, until AUTO or 10 min), PARK, the source (APRS, fixed target, last heard, CW beacon, sun, moon) and the fixed target.

**WIND** (the screen's own page, after TELEMETRY; only shown when there is wind): the rose of the plotter's wind instrument with the COMPASS dial. Bow up, close-hauled sectors in red (port) and green (starboard), needle A (apparent, orange) and R (true, blue), centred, and in the corners AWA, AWS, TWA (with TWD below) and TWS (with the Beaufort force). Wind comes from the screen's own network (Network tab: TCP, UDP, Signal K, the NMEA 2000 gateway); true wind is computed from the apparent wind, the speed and the heading (the tracker's if the network has none). Without an anemometer, internet wind (the screen's OpenWeatherMap or the one the tracker sends), in amber and true only.

**AIS RADAR** (the screen's own page, after STATIONS; shown when there are AIS targets; with the tracker in AIS mode it is its AIS page): like the plotter's AIS radar. North up, our position in the centre with the 6-minute vector, the degrees in the outer ring and three range rings; the range (0.75 to 48 nm) adjusts to the six nearest targets and the ones at risk. Each target with its number, its 6-min vector and a triangle towards the bow (yellow diamond = aid to navigation, grey = lost, red with a circle = collision risk). In the corners: targets and how many at risk, range, the most important one (dangerous or nearest) with distance, bearing, CPA and TCPA. Tapping the page switches to the list (name, distance, bearing, CPA / TCPA, dangerous first). Targets from the screen's own network (Network tab: AIS over TCP / UDP, CPA computed here) and those the tracker hears.

**APRS RADAR** (the screen's own page, after STATIONS; shown when there are stations with position and we have our own from the tracker GNSS): like AIS RADAR with the APRS stations heard. North up, us in the centre with the 6-minute vector, each station's symbol with its callsign and its 6-min vector if moving, and the last heard with a green ring. The range (1 to 1000 km, mi or nm per the tracker units) covers the nearest three quarters, so one very distant station does not pile the others up in the centre. Corners: stations, range, the nearest and the last heard. Tapping the page switches to the list by distance.

**GM** (group monitor; it is the tracker's GROUP page, with group watch enabled in its WebUI > Station > Group watch): radar with the members numbered (green = in range, hollow red = out, grey = not known yet), the group's maximum distance in red and, in the corners, how many are in range, the range, the nearest one and how many are out. Tapping the page switches to the list (state, distance and bearing or how long since heard). **OK** opens the actions: per member, GO TO (the tracker goes to COMPASS with it as the target), PING and quick messages (QSL, 73, TNX, WAIT, CALL ME, QSY…); and for everyone in range, PING ALL and the same messages.

**Tracker mode pages** drawn here with their data:
- **SATELLITE**: the sky with the satellite (degrees in the outer ring, 30° and 60° rings) and in the corners elevation, azimuth, range with the radial velocity and the countdown to AOS / LOS; tap = **what was received from the satellite** (telemetry and packets from the Doppler receiver: mode, frequency, level and each text); tap again = **FRAMES**, the whole frames (with tracker 5.5.3, `satfr` command; the display keeps the last 40; also those of the T-TWR, AFSK and 9600): time, source and destination, decoder and level. Tapping one opens it: AX.25 header, decoded telemetry (APRS `T#` telemetry for now; per-satellite decoders are added in `src/satdec.cpp`), text and hex dump, in pages. OK > *Satellite data (WiFi)*: the display downloads the satellite list (`sats_all.txt`, the same one the app and the rotor's Raspberry use: TLE from CelesTrak and transmitters from SatNOGS) with its WiFi, keeps the chosen groups and the tracker's favourites up to what fits and uploads it over BLE; *Update now*, groups and automatic (when the tracker's TLE are older than 2, 3 or 7 days; never while listening). It also answers *Update data* in the tracker's SAT menu. On the 7B v2, DATA tab of the Satellites screen.
- **DAPNET**: the pages received (RIC, how long ago, level and text; own ones in amber, bad ones in red).
- **MORSE**: the tracker's **CW decoder** (text, level with SNR, WPM and frequency); OK > *Listen CW: start / stop*. Second view, **MORSE KEY**: the display's own key (3.5B, 2.8B, 1.69, AMOLED 2.06): paddles or a straight key to GND on GPIO44 (dot) and GPIO43 (dash); on the 3.5B only GPIO43 by default (44 drives the speaker; set another pin for the dash with `KEY PINS` on the USB console). Keying switches to that view: line light, mode, where it goes (to the tracker in MORSE mode, or sidetone only) and what was sent, already decoded, with the current letter in amber. OK > *Key*: on / off, straight / iambic A / iambic B, speed, sidetone (600, 700, 800 Hz or none; AMOLED, 3.5B and 1.69) and swap paddles. For the tracker to transmit, key TX must be on in its WebUI (CW); otherwise it only sounds on the tracker.
- **FM** (T-TWR): frequency, memory, shift, tone, power, S-meter, satellite and ARTS.
- **BROADCAST**: frequency, RDS station, RadioText, level, stereo and volume.
- **SSDV**: **the last image received** (downloaded from the tracker in chunks and fitted to the screen); tap = status (sending, received, packets).

**NAVTEX** (the screen's own page, after WIND / TELEMETRY; shown when there are messages): the messages arriving on the screen's own network in NRX sentences from EA7JRS's **Navtex** receiver, the plotter or the APRS LoRa+ app (Network tab: the screen's UDP as Navtex's UDP destination, or its TCP server as the NMEA server). List with the subject's colour strip (D red: search and rescue; A, B, L amber; E cyan); tap one to open its text, tap to page through it (ZCZC / NNNN dimmed, each line's area —«STRAIT:»— in cyan and gale warnings in amber). With a D message or Navtex's `ALR` alarm: red strip, audible alarm (AMOLED 2.06) and **OK > Acknowledge SAR alarm** (sends `ACK,003` to Navtex's TCP server). Messages cannot be deleted by hand (IMO MSC.508(105)).

**RADIO** (the screen's own page; shown with the radio linked by CAT), styled like the rotor box's CAT screen and the app: a card with the radio, the link light, the frequency and the mode, VFO and RX / TX pills; the IARU coloured S-meter (S1…S9 and +10…+60) and, where they fit, keys on the page itself: **−**, **Step** (10 Hz, 100 Hz, 1 kHz, 10 kHz), **+**, **A / B** and the modes. **OK**: tuning ±10 kHz / 1 kHz / 100 Hz / 10 Hz, bands from 160 m to 70 cm (each one remembers its last frequency; the first time, the FT8 dial), modes LSB / USB / CW / AM / FM / DATA, VFO A / B, and the link (off, UART pads or rigctld over Wi-Fi) with protocol and speed. The rigctld address goes in the Network tab > *Radio CAT* (or on the USB console: `CAT NET <ip> [port]`, `CAT UART`, `CAT OFF`, `CAT?`, `CAT FREQ <Hz>`, `CAT MODE <mode>`). **FT-891**: it only has CAT over USB, so it goes through rigctld on a PC or a Raspberry: `rigctld -m 1036 -r /dev/ttyUSB0 -s 4800 -t 4532`. Pad wiring: `docs/HARDWARE.md` > *Emisora por CAT*. The UART pads serve the key or the CAT, not both.

**Peripherals** (untested on the boards; table in `docs/HARDWARE.md`): the 3.5B plays through its speaker and the 2.8B through its buzzer, like the AMOLED and the 1.69; BOOT and PWR also work on the 3.5B and the 1.69 (and BOOT on the 2.8B); battery of the 2.8B and the 7B; OK > *Display options*: raise to wake (AMOLED, 1.69), tilt to the tracker's rotor (`att`), level, and logging to the microSD (`/aprslora`, one file per day). On the 3.5B-C, SSDV page: OK > *Camera: take a photo*, *Send photo to tracker* and *Transmit it (SSDV)*. On the 7B and the LCD-7, Network > *Boat bus*: NMEA 2000 over CAN and NMEA 0183 / AIS over RS485.

**AMOLED 2.06 (watch style)**: plays alerts with **the tracker's tones** on its speaker (new message, emergency, SOS countdown, group in / out of range, collision risk, low battery) and vibrates for the important ones; OK > *Display sound* picks tracker tones, APRS bells or none, and the volume. Buttons: **BOOT** short = next page, long = OK; **PWR** short = silences an emergency alarm or turns the screen off / on (holding it 6 s powers the board off). A tap or an alert turns the screen on.

**Emergencies**: a window over any screen, also with the tabs and on the 7B / LCD-7, like the plotter's and the app's: APRS emergency beacon or message, man overboard, AIS distress and collision risk (with distance, bearing, position and text; SILENCE silences the tracker's alarm, STATION opens the station, CLOSE closes it and that station does not reopen it for 10 min) and the own emergency (SOS, EAI, man down: I'M OK and STOP).

**Theme** (*Display theme*, in the OK menu): automatic (light with the sun up at the tracker's position, dark at night), dark, light and night / tactical in red, green or blue (everything in shades of one colour on black, symbols and dial included). It is remembered.

Pages drawn here: GM (GROUP), SATELLITE, DAPNET, MORSE, FM, BROADCAST, SSDV, NAVTEX, ROTOR, WIND, APRS RADAR, AIS RADAR (also the AIS page of the AIS mode), MAIN, MESSAGES, LAST APRS, STATIONS, GPS (with the sky and each satellite's signal), COMPASS (sat-aprs style dial, centred, with heading, bearing, distance and ETA in the four corners), ALTIMETER (with the profile), TELEMETRY and CLOCK. The other mode pages (CW BEACON, WSPR, LR-FHSS, RTTY...) show for now as the text of the tracker screen.

## 5. Radio-style interface (7B v2 and LCD-7 v2)

The same way of working as the Android app: a two-band radio screen, touch keys at the bottom and the **[F]** key.

- **RADIO screen**: band A = the tracker (mode, frequency, profile, S-meter of the last station heard, TX / RX / MSG / EMG
  LEDs); band B = the rotor box CAT. Below, BEACON, DIGI, ROTOR and the last stations heard.
- **[F]**: three pages of functions. *APRS*: S.LIST, MSG, BEACON, BCN (beacon now), GPS, WX, MAP, DISP, DAPNET, DIGI,
  WARNINGS. *RADIO*: DX, SAT, ROTOR, AIS, CW RX, MODE. *SYSTEM*: REMOTE, CONFIG, FIRMWARE, SENSORS, SETTINGS, TRACKER,
  REBOOT, ABOUT. Each key shows its state underneath (stations heard, satellite, ships...).
- **Touch keys**: the five at the bottom are chosen by holding down a key of the [F] menu (*Settings > DEFAULT TOUCH KEYS*
  puts back the defaults).
- **Side menu** (☰ button in the header): every screen.

| Screen | What it does |
|---|---|
| **Stations** / **Station** | List of stations heard and a card with a compass (north up or heading up), distance, bearing, signal, APRS weather and ROTOR |
| **Messages** / **Conversation** | Messages by conversation, write and answer |
| **Map** | Map with stations, AIS ships, your position and the rotor beam (section 7) |
| **Weather** | APRS weather stations with wind, Beaufort, dew point, feels-like and pressure trend |
| **Weather warnings** | Official alerts (section 8) |
| **Display** | Compass, GPS sky, altitude or clock (sun and moon) on the whole screen |
| **DX cluster** | Spots from a telnet node (EA4URE by default), with source, band and mode filters, and TUNE to the rotor box CAT |
| **Satellites** | Current pass, list and choice of satellite, with the rotor dial |
| **Rotor box** | APRS LoRa+ Rotor box over Wi-Fi (TCP 4534) or BLE: dial, go to, move, stop, park, follow the tracker or a station, CAT with Doppler |
| **AIS** | Ships sent by the tracker (AIS mode of the T-TWR) with CPA |
| **Tracker**, **Sensors**, **Remote**, **Config**, **Firmware** | As in the app: mode, profiles, sensors, every menu option of the tracker, its whole configuration and its firmware update over BLE |
| **DAPNET** | DAPNET pages |
| **Settings** | Tracker, Wi-Fi, DX Cluster, OpenWeatherMap, display, map, units (metric, nautical, imperial) |

**Rotor dial** (ROTOR and SAT, the same as in the app, the rotor box and sat-aprs): blue needle = position, amber = target,
green = tracker heading when it moves faster than 3 km/h, red = mechanical stops.

**Tracker firmware** (Firmware screen): with Wi-Fi, the display downloads the published version for the tracker's board,
checks its SHA-256 and sends it over Bluetooth; the tracker checks it again before activating it.

## 6. Local network and internet (Network tab on the tab boards)

The same connectivity as the plotter: Wi-Fi client, **one TCP server** and **UDP** listening, in a task of their own (if the
network drops, the screen goes on).

| Server | Port | What comes in |
|---|---|---|
| NMEA 0183 | 10110 | NMEA and AIS sentences from any device on the network |
| gpsd | 2947 | NMEA of the gpsd receiver |
| Signal K | 8375 | Own-boat data; notifications in *alarm* / *emergency* state |
| Empty address | 10110 | The phone giving the Wi-Fi, with the APRS LoRa+ app and its NMEA server on |

- **UDP** brings the NMEA broadcast on the network, such as the 4″ wind instrument's.
- **OpenWeatherMap** (free key): internet wind, pressure and temperature at the position, in amber (estimated).
- Each value comes from the best up-to-date source: network (LAN), tracker (TRK, position, course and speed of its GNSS) and
  internet (WEB). After 10 s without the best one, the next takes over.
- AIS targets of the network with range, bearing and CPA; red with CPA ≤ 0.5 nm and TCPA ≤ 20 min.
- **Calculations** (the same across APRS LoRa+): Beaufort, dew point, feels-like, the day's sun and moon, and true heading
  with the WMM2025 declination when only HDG / HDM arrive.
- **Time**: from the tracker GNSS or the network GPS; without GPS, NTP (`ntp.roa.es`, with `hora.roa.es` and `pool.ntp.org`).
  GPS time rules for 6 h.

On the v2 the Wi-Fi is set in *Settings > WIFI* and is used by the DX Cluster, internet weather (also sent to the tracker and,
the wind, to the rotor box), the map, the alerts and the firmware.

## 7. Map (v2)

Layers: OpenStreetMap, IGN topographic, PNOA orthophoto, dark, Esri (with your ArcGIS key) and radar; OpenSeaMap on top as
an option. Needs Wi-Fi. With a microSD the tiles you have seen are kept in `/maps` and work offline.
Data: © OpenStreetMap contributors; IGN Spain (CC BY 4.0); OpenSeaMap; Esri.

## 8. Official alerts

- **Tab boards** (with Wi-Fi): AEMET in Spain, MeteoAlarm in the rest of Europe (country in *Country (ISO)*), NWS in the US,
  tsunamis, earthquakes (USGS, EMSC, Raspberry Shake ShakeNet) and space weather (SWPC, with the NOAA scale colours: yellow, light orange, orange, red and dark red for levels 1 to 5), every 15 min. AEMET's, with a position (from the tracker or
  the network), are those whose polygon has that position inside; without a position, by the words in *Alert zones*
  ("Huelva, Cádiz"). Pop-up window in the colour of the level and a summary in Sensors.
- **v2**: *Weather warnings* screen (WARN key): AEMET (with your free OpenData key, with polygon and distance) or Meteoalarm
  (country and zone); *POP-UP WINDOW FROM* chooses from which level the window opens (yellow, orange, red or never).
- **All**: the alerts sent by the tracker (the app downloads them: AEMET, MeteoAlarm, NWS, earthquakes, tsunamis, SAME), with
  the space weather.

## 9. Emergency alerts

A centred window over any screen, with the plotter's and the app's design: APRS emergency beacon or message, AIS danger
(DISTRESS, collision risk) and the tracker alarm (EAI, man overboard). SILENCE ALARM, MAP, STATION and CLOSE. The same station
does not open it again for 10 min. The boards have no buzzer.

## 10. Troubleshooting

| What happens | What to check |
|---|---|
| Black screen | Firmware for the right board? (7 against 7B). Serial console at 115200: the start-up log says what fails |
| Does not link to the tracker | Tracker Bluetooth on, same PIN, phone app disconnected; *Forget pairing* after changing the PIN |
| No network data | Wi-Fi and server in Network; the state is at the top of the tab |
| Alerts or map empty | Wi-Fi with internet access and the time set (Settings > Link > Clock) |
