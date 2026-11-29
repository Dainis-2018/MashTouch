# MashTouch: progress

Status on 2026-11-29. ESP32‑S3 touchscreen brew controller for single-vessel (BIAB/RIMS) brewing, GPL‑3.0‑or‑later, based on Open ArdBir behaviour. Rules and hardware decisions: [CLAUDE.md](CLAUDE.md). Full design: [docs/design.md](docs/design.md). Which files changed when is in `git log`; update this file in the same commit as the change it describes.

## Where things stand

- **Hardware:** the controller is built on the **Waveshare ESP32‑S3‑Touch‑LCD‑3.5** panel (the -C version, received 2026‑11‑28), with an MCU-less I/O backpack on its J8 header. The backpack is routed in KiCad (DRC clean) with order files for PCBWay; it is not ordered yet.
- **The firmware builds cleanly** (`pio run`, environment `ws35`: RAM 25 %, flash 25 %). **First run on the panel (2026‑11‑28):** display, touch, start chime, the I2C devices, LittleFS, the Wi‑Fi setup access point and a fake-heating brew over the console all work. Outputs, sensors and the front panel are untested (they need the backpack or bench wiring).
- **The web UI is tested on a PC mock** (`node tools/mock/server.js`, http://localhost:8080) with headless-browser screenshots. The mock is a simplified JavaScript model, not the firmware.
- **The touch UI (LVGL) has never been seen on a screen.** It compiles; layout and touch feel are unverified.

## What is done

| # | Area | Main files |
|---|---|---|
| 1 | Skeleton, display, touch, I/O, DS18B20 | `src/hal/`, `src/board/pins.h` |
| 2 | Brewing core: PID + autotune, heater, pump, automatic process, manual mode, simulator | `src/core/` |
| 3 | Settings, recipes, power-loss resume as JSON on LittleFS | `src/storage/` |
| 4 | Touch UI: home, brew, recipes, settings, sensors, tools, Wi‑Fi | `src/ui/` |
| 5 | Recipe import: BeerXML 1.0 and JSON | `src/storage/beerxml.*`, `textfold.*` |
| 6 | Wi‑Fi (home network or setup access point), JSON API, web UI, firmware update over the network | `src/net/`, `web/index.html` |
| 7 | BIAB UX pass: web UI rewrite, boil-over warning, manual timer start, strike calculator | `web/index.html`, `src/core/brew.*` |
| 8 | Brew history and logs, sparge heater, staged heaters, alarm and safety relay, runaway detection, I2S speaker, NTP clock | `src/app/history.*`, `src/storage/brewlog.*`, `src/hal/audio.*`, `src/app/controller.*` |
| 9 | Waveshare panel as the board: pin map, shared I2C bus, expanders, ES8311 codec, console `i2c` scan | `src/board/pins.h`, `src/hal/i2cbus.*`, `iox.*`, `es8311.*` |
| 10 | PT100/PT1000 via 2× MAX31865 | `src/hal/temp_rtd.*` |
| 11 | I/O backpack PCB: schematic, placement, routing, order files (PCBWay); J8 pin map checked against the panel's sticker | `hardware/backpack/`, `tools/kicad/`, `docs/backpack-layout.md` |
| 12 | Firmware updates from GitHub releases: release workflow, daily check, install from the touch screen or web, SHA‑256 check, rollback if a new firmware fails early | `src/net/updater.*`, `.github/workflows/release.yml`, `tools/embed_ca.py` |

Serial console (`help`), PC mock and docs exist for all of it.

## Key structural decisions

**Code layout**
- `src/core/` has no hardware calls. Time is passed in, so the same code runs on a scaled clock in fake-heating mode.
- `src/app/controller` is the single action layer for the front buttons, touch UI, console and web API. It also holds safety, fan, sparge, LEDs and event sounds.
- Everything runs from `loop()` without blocking (the loop watchdog is on). The only extra tasks are audio playback and the firmware update check and download (`src/net/updater`).
- The toolchain is C++11: structs with default member values cannot be brace-initialised.

**Brewing model**
- **Mash:** fixed *mash in* → add grain → any number of *rests* → fixed *mash out* → lift the bag. A recipe can also have no mash (boil only).
- **Steps:** each has a temperature, a rest time (0 = none) and a pump mode (off / on / rest cycles).
- **Pump:** on/off only, no speed control. Any voltage: 12 V on a PWR output, or 230 V through an SSR or relay on an OUT output.
- **Heaters 1–4** share the demanded power in stages. A mash power limit caps the power while the grain is in.
- **Boil:**
  - full power up to the boil, then the boil power
  - a warning shortly before the boil
  - if the temperature stops rising, the user can start the timer by hand (from 85 °C)
- **Sparge water heater:** a thermostat on its own sensor, independent of the brew; heated automatically when the recipe has a sparge temperature.

**Safety**
- Outputs are off at boot and on a sensor fault. Only kettle, RIMS and heatsink sensors count as critical; *aux* and *sparge* do not stop the brew.
- Heater cut on over-temperature, hot heatsink, level switch, and **runaway** (the kettle heats while the heater is off).
- Optional **safety relay** output: closed only while a mode runs without a fault.

**Storage and formats**
- JSON only. BeerXML is an import format, converted once.
- **After the boil:** hopstands in order (temperature, time, pump, optional heater hold; the brewer chills down to each), additions at a hopstand, then cooling to the recipe's `coolToC`.
- Recipe format v4 (`mashIn`, `rests`, `mashOut`, `spargeTempC`, `hopstands`, `coolToC`); older files convert on load.
- Brew logs are JSON lines in `/logs/NNNN.jsonl`, appended during the brew; the newest 30 are kept.
- Files are written atomically (temp file, then rename).

**Network and web**
- Only libraries from the Arduino core, plus ArduinoJson. The web UI polls `/api/status` once a second; there is no WebSocket.
- The web UI is one file, `web/index.html`, with no framework. It is gzipped into the firmware at build time, so a firmware update also updates it.
- `tools/mock/server.js` must be kept in step with `src/net/web.cpp` when the API changes.
- **Releases** are GitHub releases built from a tag `vX.Y.Z` equal to `custom_version`; controllers read `releases/latest/download/manifest.json` and compare only `X.Y.Z`. The check and download run in their own task. See `docs/web-api.md`, *Releases*.

**Hardware (controller head only)**
- **Board:** Waveshare ESP32‑S3‑Touch‑LCD‑3.5 (ST7796 + FT6336; ES8311 codec and speaker; front cover frame) + an **I/O backpack without an MCU** plugged into its 2×16 header J8. Pin map: `src/board/pins.h`, with the full table in `docs/design.md`.
  - OUT1–4 on GPIO 38–41, PWR1/2 on 42/21, 1‑Wire 17, level 18, MAX31865 on J8's SPI 11/10/9 with CS 47/48.
  - Buttons and LED rings on a TCA9535 (0x22) on the shared I2C bus. Safety I/O is never on an expander.
  - The shared I2C bus (7/8) belongs to `src/hal/i2cbus`, which uses LovyanGFX's driver so the touch driver can share it. Never use `Wire` on it.
- 4 signal outputs (OUT, for SSRs and relay coils) and 2 power outputs (PWR, 12 V loads up to about 3 A), 2 buttons with LED rings, 12 V input.
- Gate pull-downs on every output, and input protection on 12 V and the sensor lines.

## Open next steps

1. **Panel bring-up: done** (2026‑11‑28; results in `docs/design.md`, *Checks on the first panel*): display, touch, chime, `i2c` scan, J8 pin 1, the panel's I2C pull-ups (4.7 kΩ, fitted) and start-up from 5 V on J8. Next on the bench: LEDs on the outputs, a DS18B20 and a TCA9535 on J8 jumper wires ([docs/bringup-wiring.md](docs/bringup-wiring.md), *Test I/O on J8*). No camera may be plugged in (its pins are the J8 GPIOs).
2. Done 2026‑11‑28: `import selftest` passes on the panel (21 checks).
3. **Check on hardware what could only be compiled:**
   - the ES8311 codec setup and the TCA9535 front-panel layout (written from datasheets)
   - the chimes through the speaker
   - the LCD reset through the expander
   - polled touch
   - brew logs on flash
   - NTP time
   - runaway detection, which may need tuning to avoid false alarms
   - firmware update from a GitHub release (needs a first published release and a public repository), and the rollback when a new firmware resets in its first 20 s
4. **Touch UI on the real screen:** the brew screen has a chart page (swipe or tap the rate line; 20 min, 1 h or the whole history). Check the other screens' layout and spacing. Past brew logs are only on the web History page.
5. **PT100/PT1000 via MAX31865** (untested): try it with a breakout (`docs/bringup-wiring.md`, *PT100 check*).
6. **KiCad I/O backpack PCB** (no MCU): `hardware/backpack/` (ERC and DRC clean, order files in `fab/`; see its README and `docs/backpack-layout.md`). Next:
   - **look it over in KiCad**, especially the autorouted signals on the back layer, the ground pour around the buck and the RTD inputs, and the right edge (antenna notch, U.FL cutout, J5)
   - measure the panel's J8 socket depth with calipers, then choose the header's mating-pin length (≤ 4.5 mm) and the 3.5 mm spacers
   - order from PCBWay (turnkey SMD assembly, top side) and the hand-soldered parts (`hardware/backpack/hand-parts.md`)
7. **Smaller open items:**
   - fonts with Latvian letters (imported names are folded to plain Latin letters today)
   - the web chart mixes units if °C/°F is switched mid-brew
   - the time zone setting applies only after a restart
   - microSD is unused
