# MashTouch design

## Context
The goal is a single-vessel brew controller with a better screen, a better UI and a free license that also allows commercial use. MashTouch is a **new firmware based on Open‑ArdBir** (GPLv3‑or‑later in its source header; the repo LICENSE file says GPL‑2.0), with the missing parts built on top of it.

Decisions made so far:
- **One case for everything.** The user's existing NodeMCU controller box already holds the SSRs, power supply and wiring, and will get an SSR heatsink and a cooling fan. Only the **display / controller / buttons** part gets replaced.
- **The project's hardware scope is the controller head:** a display panel + an I/O backpack PCB + 2 buttons, with output and sensor connectors compatible with the existing box wiring. The rest of the box (SSRs, heatsink, PSU, mains) is the user's own build and is only documented, not designed.
- **Display panel:** **Waveshare ESP32‑S3‑Touch‑LCD‑3.5** (Rev2.0 PCB), chosen for a finished look: a 3.5" IPS 320×480 panel with a front cover frame, and the MCU on board. It has:
  - ESP32‑S3R8 (8 MB PSRAM) + 16 MB flash, native USB‑C
  - ST7796 over SPI + FT6336 touch
  - ES8311 codec + NS4150B amplifier and a speaker connector
  - AXP2101 PMU, PCF85063 RTC, QMI8658 IMU, microphone, microSD
  - a 2×16 2.54 mm header (J8) for expansion

  The unit in use is the -C version (rear case, OV5640 camera connector), which came with a speaker. The camera is not used: its pins are the J8 GPIOs the backpack drives, so no camera may be plugged in.
- **Buttons:** two small 8–12 mm panel-mount momentary buttons with LED rings: **Start/Pause** and **Pump**.
- **PCB:** an **I/O backpack without an MCU** that plugs straight into the panel's J8 header and stacks behind the panel. It carries 12 V input, the 5 V feed for the panel, output drivers, sensor inputs and the button connector.
- **Remote control:** a phone or PC through the web UI. No detachable screen.
- **Sensors:** stay compatible with the existing **DS18B20** (1‑Wire, multiple on one bus) and add more modern sensor options (see below).

## Legal ground rules
- New **separate repository**, licensed GPL‑3.0‑or‑later. Keep the Open‑ArdBir copyright notices (Mathison, Wilson, Nevi) and add a NOTICE file.
- **All code is original or adapted from Open‑ArdBir.** No code, web assets or ported tables come from projects whose license is not GPL‑compatible (for example non-commercial licenses). Common behaviour and the usual brewing workflows may be reproduced, written fresh (functionality and interfaces are not protected in the EU, per CJEU C‑406/10 *SAS Institute*).
- Check every library license: LVGL is MIT, ArduinoJson is MIT, the Arduino core libraries (WebServer, DNSServer, ESPmDNS, Update) are LGPL‑2.1. The PID and autotune are written fresh (no PID library). ESPAsyncWebServer/AsyncTCP were considered and are not used.

## Firmware architecture (PlatformIO, Arduino on ESP32‑S3)
| Module | Contents |
|---|---|
| `core/brew` | the Open‑ArdBir state machine, rewritten to be non-blocking (the original uses `delay()` and LCD loops): manual mode, auto mash steps, boil + hop alarms, delayed start, cooling, pump rest, PID + autotune |
| `hal/outputs` | **generic outputs with assignable roles**: any physical output can be set as heater 1..n, pump 1..n, sparge heater, fan, or alarm light. All safe-off at boot. Inverted logic and PWM (power outputs) configurable per output |
| `hal/sensors` | sensor abstraction (`TempSensor`: read, fault, calibration offset). **Any number of sensors** (DS18B20 bus + MAX31865 channels), each assigned a role: kettle, RIMS/HERMS out, sparge, heatsink, or display only. A PID loop can use any sensor |
| `hal/io`, `hal/iox`, `hal/audio` | outputs, buttons with long-press and LED rings (on the backpack's I2C expander), the I2S speaker through the ES8311 codec |
| `hal/i2cbus` | the Waveshare board's shared I2C bus (touch, expanders, codec, PMU), one driver for all |
| `storage` | LittleFS: settings and recipes as JSON, brew logs. The microSD slot is unused (on the Waveshare board its lines are the sensor SPI bus) |
| `net` | Wi‑Fi STA with setup AP and captive DNS, mDNS, the core `WebServer` (served from `loop()`), JSON API, embedded web UI polling status at 1 Hz, OTA (see `docs/web-api.md`) |
| `ui` | LVGL 9 on ST7796S + FT6336U: dashboard (temp, setpoint, timer, step, heater/pump state, chart), step list, manual control, settings, sensor setup. Large touch targets, hold to confirm for stop/skip, touch lock |

- Physical buttons: **Start/Pause** (short press = pause/resume; long press = stop/skip with on-screen confirmation) and **Pump** (short press = toggle; hold = prime pulse). A manual pump toggle in auto mode overrides until the next step. Screen, buttons and web UI share one action layer.
- **The user's current setup, supported from day one:** 1× DS18B20, heater, pump (the old box's buzzer is replaced by the panel's speaker). Nothing in the firmware or PCB is limited to one sensor or one of each output.
- **Pump:** on/off only, any voltage. A 12 V DC pump connects to a power output (PWR1). A 230 V pump (e.g. KegLand/RoboBrew magnetic drive) or a 24 V pump is switched by an SSR or relay on a signal output, like the heater. Flow is set with a valve on the pump outlet. No speed control: pump models vary too much (AC pumps have no speed input; brushless DC pumps need a separate control wire).
- **Fan control:** on while any SSR is active plus a run-on time. If a heatsink sensor is assigned, use thermostatic control instead, with an over-temperature alarm and heater cut.
- Safety: heater off on boot and on sensor fault, overheat/dry-run limits, and a watchdog. The existing hardware switch in the box stays the independent cut-off.

### Temperature sensors
| Sensor | Interface | Why |
|---|---|---|
| **DS18B20** (existing) | 1‑Wire, several on one bus, 4.7 k pull-up to 3.3 V | must keep working with the existing probes and connector; scan, name and assign roles in the UI |
| **PT100 / PT1000 via MAX31865** | SPI on J8 (the unused SD bus, separate from the LCD), own CS, 2 channels | the modern standard for brewing probes (stainless, tri-clamp, fast and accurate, 2/3/4‑wire); MAX31865 boards are cheap and widely available |
| Thermocouple via **MAX31856** (optional, later) | SPI, own CS | only if someone needs very high temperatures; low priority |

DS18B20 clones are common. Detect them and show read errors and fault counters in the UI, not just a stale value.

## Pin map: Waveshare ESP32‑S3‑Touch‑LCD‑3.5 + backpack
The source of truth is `src/board/pins.h` (build `pio run`, environment `ws35`). Not usable: GPIO 19/20 (native USB), 26–32 (flash), 33–37 (octal PSRAM in the ESP32‑S3R8). Sources:
- the Waveshare Rev2.0 schematic (`reference/waveshare/ESP32-S3-Touch-LCD-3.5_Rev2.0.pdf`): its "PIN_OUT" table and header J8
- the vendor examples [`11_lvgl_arduino_v8`](https://github.com/waveshareteam/ESP32-S3-Touch-LCD-3.5) (LCD defines, TCA9554 at 0x20, LCD reset on EXIO1), `01_audio_out` and `04_es8311_example` (I2S)
- the datasheets on the vendor [Resources page](https://docs.waveshare.com/ESP32-S3-Touch-LCD-3.5/Resources-And-Documents)

**On the panel (fixed):**

| Function | GPIO |
|---|---|
| LCD SPI: SCLK / MOSI / MISO / DC / backlight | 5 / 1 / 2 / 3 / 6. CS is not wired to the MCU |
| LCD reset | TCA9554 EXIO1 (pulsed before the panel init) |
| Shared I2C SCL / SDA | 7 / 8: FT6336 0x38, TCA9554 0x20, ES8311 0x18, AXP2101 0x34, PCF85063 0x51, QMI8658, backpack TCA9535 0x22 |
| TCA9554 interrupt | 4 (unused, polled) |
| TCA9554 EXIO0…7 | CAM_PWDN, LCD_RST, TP_INT, SD_CD (or IMU_INT1, resistor option), RTC_INT, AXP_IRQ, SYS_OUT, PA_CTRL (NS4150B amplifier enable, set high after the codec init) |
| ES8311 I2S: MCLK / BCLK / LRCK / to codec / from codec | 12 / 13 / 15 / 16 / 14 |
| microSD (SD_MMC 1‑bit) CLK / CMD / D0 | 11 / 10 / 9 (unused; the same lines are J8's SPI) |
| USB | 19 / 20 (native USB, console and upload) |

**J8 (2×16, 2.54 mm)**, pin numbers from the official Waveshare pinout image ([ESP32-S3-Touch-LCD-3.5 details](https://docs.waveshare.com/assets/images/ESP32-S3-Touch-LCD-3.5-details-intro-eb9b36264bce6b8cc1ba8c58154ed1ac.webp)). The pinout sticker on the back of the received panel uses the same numbers. The schematic's PinOut sheet has the same pairs but numbers the rows the other way round (its pin 1 is VBUS); MashTouch uses the image's numbers. 5V (VBUS) is the 5 V input (a diode keeps it off the USB‑C port). GPIO 17, 18, 21, 38–42 and 45–48 are the camera pins, free while no camera is plugged in.

| Pin | Net (outer row, board edge) | Pin | Net (inner row) |
|---|---|---|---|
| 1 | BAT (VBAT) | 2 | 5V (VBUS, 5 V in) |
| 3 | GND | 4 | GND |
| 5 | GPIO 21 | 6 | USB D− (GPIO 19) |
| 7 | GPIO 38 | 8 | USB D+ (GPIO 20) |
| 9 | GPIO 39 | 10 | ESP_SCLK (GPIO 11) |
| 11 | GPIO 40 | 12 | ESP_MOSI (GPIO 10) |
| 13 | GPIO 41 | 14 | ESP_MISO (GPIO 9) |
| 15 | GPIO 42 | 16 | GPIO 17 |
| 17 | GPIO 45 | 18 | GPIO 18 |
| 19 | GPIO 46 | 20 | BOOT (GPIO 0) |
| 21 | GPIO 47 | 22 | RST (ESP_EN) |
| 23 | GPIO 48 | 24 | PWR (PWRON) |
| 25 | UART0 TX (GPIO 43) | 26 | I2C SCL (GPIO 7) |
| 27 | UART0 RX (GPIO 44) | 28 | I2C SDA (GPIO 8) |
| 29 | GND | 30 | GND |
| 31 | 3V3 | 32 | 3V3 |

**Position on the board:** the image is the back of the panel turned 90° from the vendor 2D drawing (`reference/waveshare/`). On the drawing's back view (USB‑C on the left, the three buttons on top, microSD top right), **pins 1/2 are at the USB‑C end**, pins 31/32 at the microSD end, and the **odd pins form the outer row** along the board edge, in line with the two nearby holes. Every GPIO the backpack uses for outputs (21, 38–42), the MAX31865 chip selects (47/48) and the UART are on the outer row; 5 V in, the SPI bus (11/10/9), 1‑Wire (17), level (18) and I2C are on the inner row. Component placement for the backpack: `docs/backpack-layout.md`.

**Backpack allocation:** heater and pump outputs and the level switch use direct GPIOs with gate pull-downs. Only the front panel goes through an expander.

| Function | GPIO |
|---|---|
| Signal outputs OUT1–OUT4 | 38 / 39 / 40 / 41 |
| 12 V power outputs PWR1 / PWR2 (PWM) | 42 / 21 |
| 1‑Wire sensors / level sensor | 17 / 18 |
| MAX31865 SPI SCK / MOSI / MISO | 11 / 10 / 9 |
| MAX31865 CS1 / CS2 | 47 / 48 |
| Buttons Start/Pause, Pump and their LED rings | backpack TCA9535 at 0x22, port 0: P00, P01 buttons (to GND, 10 k pull-ups); P02, P03 LEDs (high = on) |
| Spare | 45, 46 (strapping pins: outputs with pull-downs only); 43/44 debug UART |

**The panel in use** (received 2026‑11‑28): the -C version, Rev2.0 PCB. Photos: `reference/waveshare/ESP32-S3-Touch-LCD-3.5_back.jpg` (back with the pinout sticker) and `ESP32-S3-Touch-LCD-3.5_sch.jpg` (board inside the case). The sticker's J8 labels match the table above on all 32 pins.

**Checks on the first panel** (all passed, 2026‑11‑28):
- display orientation and colours with the default build settings; touch in all corners, also after the LCD reset; the start chime (amplifier on EXIO7)
- `i2c` scan: 0x18 ES8311, 0x20 TCA9554, 0x34 AXP2101, 0x38 FT6336, 0x51 PCF85063, 0x6B QMI8658
- J8 pin 1 position measured: matches the sticker and the table above
- **I2C pull-ups:** 4.7 kΩ from J8 pin 26 (SCL) and pin 28 (SDA) to 3V3 (R9/R10 are fitted on this panel), so the backpack needs none
- the panel starts from 5 V on J8 pin 2 (VBUS) without pressing PWR (AXP2101)

**Panels compared (2026‑11):**
- **Guition JC3248W535** (closed case, JST connectors): its AXS15231B QSPI display needs a new driver (none in LovyanGFX), and it has only about 12 GPIOs on cables.
- **OpenNextion ONX3248G035:** 14 GPIOs on a 0.5 mm FPC, all shared with camera, mic or UART1; no documented mounting.
- **Waveshare** won on its stacking header and its ST7796 + FT6336, which LovyanGFX supports.

## I/O backpack PCB (KiCad)
- **No MCU on the backpack.** The ESP32‑S3, USB‑C, Wi‑Fi antenna, display and speaker amplifier are on the Waveshare panel. The backpack plugs into the panel's J8 and stacks behind it. J8 on the panel is a **surface-mount female** 2×16 2.54 mm header (STEP part `HEADER-SMD-F-2_54-2X16PIN`), so the backpack carries a **male** 2×16 pin header.
- Mechanical data is in the vendor 2D/3D files (`ESP32-S3-Touch-LCD-3.5-2Dand3D.zip`, extracted in `reference/waveshare/`; not in git, see `.gitignore`). `ESP32-S3-Touch-LCD-3.5.*` is the bare board with its front frame and `-C.*` is the fully cased version. Both come as `.dwg` and `.pdf`; there is one `.stp` (bare board) to import into KiCad. From the bare-board drawing, seen from the back:
  - **Mounting holes:** 4× **M2**, on a 72.00 × 48.50 mm rectangle. The cased version uses the same pattern.
  - **J8:** along the edge opposite the three side buttons. Its outer row lines up with the two nearby holes, and the header is centred between them (36.00 mm from each). The speaker and battery connectors sit just left of it.
  - **Frame:** 92.44 × 61.00 mm, R6 corners. The cased version is 95.11 × 63.67 × 14.1 mm.
  - **Pin 1:** the drawing draws all 32 pads square and the STEP part is a generic model; the Waveshare pinout image and the sticker on the panel put pin 1 (BAT) at the USB‑C end, on the outer row (see the J8 table).
- **Component placement:** zones, connector order and the to-scale drawing are in `docs/backpack-layout.md`.
- **Build choices (2026‑11‑16):**
  - SMD parts are assembled by the board house, **PCBWay** (turnkey, top side), from the MPNs in `hardware/backpack/parts.csv`; terminals, J7, J8, J9, the jumpers and the fuse holder are hand-soldered (`hardware/backpack/hand-parts.md`).
  - 12 V → 5 V is a synchronous buck IC on the board, not a module.
  - The two MAX31865 chips sit on the board, each with a reference resistor and a 2.54 mm jumper (header + shunt) for 3-wire or 2/4-wire probes; it must match the `rtd.N.wires` setting.
  - The schematic and PCB are a KiCad 10 project in `hardware/backpack/`. Terminals are 3.5 mm pluggable headers (Phoenix MC 1,5/…‑G‑3,5 footprint).
- **Stack (from the STEP):** the panel has 4.0 mm SMT M2 standoffs on its back and a 5.1 mm J8 socket. With a 2.5 mm header body the backpack sits 7.6 mm behind the panel, on the standoffs plus 3.5 mm M2 spacers; the header's mating pins must be 4.5 mm or shorter. The tallest other parts on the panel's back are 3.4 mm. Details in `docs/backpack-layout.md`.
- **Antenna:** the schematic shows a ceramic chip antenna (CA‑C03), plus a U.FL socket selected by a 0 Ω resistor. The STEP places the chip antenna (part `C3`, 9 × 2 mm) in the middle of the microSD-end edge. The backpack has a notch there (no board over the antenna) and keeps copper pour away from it. The **U.FL socket** is on the same edge, below the chip antenna: layout about **(81.2–81.7, 41.4–43.0)** (from the vendor drawing and a photo of the received board; the STEP doesn't name it). The backpack has a cutout over it as well (x 78–90, y 40–48.5), so an external antenna can be plugged in with the backpack fitted. Which antenna is active depends on a 0 Ω resistor on the panel (moving it is a small rework on the panel). Check Wi‑Fi range in the real box early, especially if the box is metal.
- **USB‑C on the panel stays reachable** for flashing and the console, or rely on firmware updates over Wi‑Fi.
- **Power input: 12 V** (the same supply as the pump and fan). A buck converter 12 V → 5 V (at least 1.5 A) feeds J8 VBUS, which powers the panel (through its AXP2101) and the SSR drive. Logic on the backpack (MAX31865, TCA9535, 1‑Wire pull-up) runs from the panel's VCC3V3 on J8, so the logic levels match the ESP32. This allows one 12 V supply in the box instead of separate 5 V and 12 V supplies.
- **Outputs stay off in reset:** every output MOSFET gate has a 10 kΩ pull-down, so heater, pump and the other outputs are off while the MCU is in reset, being flashed or unpowered, and while the panel is unplugged. Each output has an indicator LED.
- **Front panel expander:** a TCA9535 (address 0x22) reads the two buttons (10 k pull-ups, ESD protection) and drives the two LED rings through low-side MOSFETs (Q8/Q9, AO3400A); J7 carries 5 V for the rings. The firmware polls it every 10 ms, and a missing expander only disables the buttons.
- **4 signal outputs (OUT1–OUT4)** for SSRs and other low-current loads: low-side MOSFET (AO3400A) switching to GND, with the + supply on the connector, the same scheme as the current 2N2222 stages. A jumper selects +5 V or +12 V for the SSR supply (SSR inputs typically accept 3–32 V). Up to about 200 mA each. A signal output can also drive a **relay coil** (for example to switch a 230 V pump), so each signal output gets a flyback diode. For a pump on an SSR, add an RC snubber or varistor across the SSR output in the box wiring (motors are inductive loads).
- **2 power outputs (PWR1/PWR2)** for 12 V loads such as the DC pump and fan: logic-level DPAK MOSFET (AOD4184A) driven by a UCC27511A, rated about 3 A continuous, with flyback diode and a 3 A PTC. PWM capable, used for quiet fan control; a 12 V pump on a power output is switched on/off.
- **Sensor inputs:** 1‑Wire bus connector (several DS18B20 in parallel, 4.7 k pull-up to 3.3 V, with ESD protection) and the level sensor input. 2× MAX31865 on board with 2/3/4‑wire PT100/PT1000 terminals.
- Connectors: 3.5 mm pluggable terminal blocks for the field wiring (the user adapts the box wiring to them).
- Buttons: a JST connector to the two panel-mount buttons and their LEDs.
- **Speaker instead of a buzzer:** the panel's ES8311 codec and NS4150B amplifier drive a small 8 Ω speaker of 1–2 W (about 28 mm round or 20×30 mm) on the panel's MX1.25 speaker connector. Mount the speaker on the box wall behind a few sound holes. The firmware synthesises its chimes (`src/hal/audio`), so every event has its own sound; the volume is a setting.
- **Input protection:** a 7.5 A mini blade fuse (F1), a reverse-polarity P‑MOSFET and a TVS diode on the 12 V input. ESD protection on the 1‑Wire and level inputs and the button connector. A 100 Ω series resistor on the 1‑Wire data line.
- **Safety relay (contactor) output:** any output can have the role *Safety relay*. It drives a relay or contactor in the mains feed of the heater SSRs and is closed only while a mode runs without a fault. An SSR that fails closed (their usual failure) can then no longer heat. Fit this relay in the box; an independent thermal cut-out on the kettle is still recommended.
- **Clock:** the time comes from the network (NTP), or from the browser when there is no internet; it is only needed for the dates in the brew history. The panel's PCF85063 RTC is not used yet.

## Outputs and roles
Any output can take any role (Settings > Outputs).

| Role | Behaviour |
|---|---|
| Heater 1…4 | Kettle heaters. The demanded power is shared in stages: with two heaters, 0–50 % switches heater 1 and 50–100 % adds heater 2 on top; their switching windows are offset. A *mash power limit* caps the power while the grain is in the kettle. |
| Pump | On/off. A 12 V pump on PWR1/PWR2, or a 230 V pump through an SSR or relay on OUT1–4. |
| Fan | PWM on a power output; thermostatic with a heatsink sensor, otherwise on while heating plus a run-on time. |
| Sparge water heater | Thermostat on the sensor with the *sparge* role. Switched by hand, or heated with the brew when the recipe has a sparge temperature. |
| Alarm | Light or horn: on at a fault, blinking while a prompt waits. |
| Safety relay | See above. |

**OUT vs PWR:** OUT1–4 only switch a control signal (SSR input, relay coil; up to about 200 mA) and the SSR or relay switches the load at any voltage. PWR1–2 power a 12 V load directly, up to about 3 A.

**Safety in the firmware:**
- Heater, pump and sparge heater go off on a sensor fault.
- The heater is cut on over-temperature, a hot heatsink or the level switch.
- **Runaway detection** cuts everything and opens the safety relay if the kettle keeps getting hotter while the heater is off.
- A watchdog restarts a stalled controller with all outputs off.

## Out of scope (documented only)
- Box mechanics, SSRs, heatsink, fan mounting, PSU, mains wiring: the user's own existing build. The terminal order in `docs/backpack-layout.md` shows how the backpack connects to them.

## Phases
1. [panel received 2026‑11‑28] The Waveshare ESP32‑S3‑Touch‑LCD‑3.5 (with speaker); for bench tests before the backpack: a MAX31865 breakout, a TCA9535 breakout, LEDs, buttons, a DS18B20.
2. [code done, untested on hardware] Firmware bring-up on a breadboard: display, touch, LVGL test screen, outputs, DS18B20, PT100/PT1000 via MAX31865 (`src/hal/temp_rtd`, settings `rtd`).
3. [code done, untested on hardware] The brewing core as non-blocking code (`src/core/`, `src/app/controller`, serial console); settings, recipes and power-loss resume on LittleFS (`src/storage/`, see `docs/storage.md`); the touch UI (`src/ui/`, see `docs/ui.md`); recipe import from BeerXML and JSON (see `docs/storage.md`).
4. [code done, untested on hardware] Brew history and logs, sparge heater, staged heaters, alarm and safety-relay roles, runaway detection, I2S speaker (see `PROGRESS.md`). Network: Wi-Fi with setup access point, mDNS, JSON API, own web UI (written fresh), recipe import, firmware update over the air: upload, or install a GitHub release that the controller finds by itself (see `docs/web-api.md`).
5. [panel checks passed 2026‑11‑28] Waveshare panel support (`ws35` build: pin map, shared I2C bus, expanders, ES8311); results under its pin map.
6. [routed, DRC clean, order files ready] KiCad I/O backpack PCB (`hardware/backpack/`): review in KiCad, order from PCBWay, fit it into the existing box, first real brew.

## Verification
- Each phase builds with `pio run`. Bench tests use LEDs on the outputs, a DS18B20 and a PT100 in the same cup of water, comparing their readings.
- Fake-heating mode for UI/logic tests; then a real water run (mash steps, pump rest, boil alarms, fan), checking the outputs against the screen and the web UI.
- Wi‑Fi RSSI check with the panel and backpack mounted in the closed box.
