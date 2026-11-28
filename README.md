<p align="center">
  <picture>
    <source media="(prefers-color-scheme: dark)" srcset="docs/img/logo-dark.svg">
    <img src="docs/img/logo-light.svg" alt="MashTouch" width="460">
  </picture>
</p>

<p align="center">
  <b>A touchscreen brew controller for single-vessel BIAB and RIMS systems.</b><br>
  ESP32‑S3 · 3.5" touch display · web UI on your phone · open hardware and firmware
</p>

<p align="center">
  <a href="LICENSE"><img src="https://img.shields.io/badge/license-GPL--3.0--or--later-c47f17" alt="License: GPL-3.0-or-later"></a>
  <img src="https://img.shields.io/badge/MCU-ESP32--S3-2a77c4" alt="MCU: ESP32-S3">
  <img src="https://img.shields.io/badge/build-PlatformIO-f5822a" alt="Build: PlatformIO">
  <img src="https://img.shields.io/badge/UI-LVGL%209-26864b" alt="UI: LVGL 9">
  <img src="https://img.shields.io/badge/PCB-KiCad%2010-314cb0" alt="PCB: KiCad 10">
  <img src="https://img.shields.io/badge/status-bring--up-a5731a" alt="Status: bring-up">
</p>

---

MashTouch runs a whole brew day on one kettle: it heats the strike water, asks you to add the grain, holds each mash rest with PID control, cycles the pump, tells you when to lift the bag, and runs the boil with hop addition alarms. You control it from the touchscreen and two buttons on the front, or from any phone or PC on your Wi‑Fi.

Its brewing logic is based on [Open ArdBir](https://github.com/ArdBir/Open-ArdBir), rewritten for the ESP32‑S3 with a new touch UI, a web interface and a new hardware layer.

<p align="center">
  <img src="docs/img/web-ui.png" alt="MashTouch web UI during a mash rest: temperature, timer, controls, brew plan and temperature chart" width="860">
  <br><sub>The web UI during a mash rest (PC mock, dark theme)</sub>
</p>

> [!NOTE]
> **Project status:** the firmware builds and has had its first run on the panel: display, touch, sound, storage, the Wi‑Fi setup access point and a simulated brew work. Outputs, sensors and the front buttons are not tested yet; they need the I/O backpack, which is routed and ready to order. Details in [PROGRESS.md](PROGRESS.md).

## Features

**Brewing**
- Automatic process: mash in → add grain → any number of rests → mash out → lift the bag → boil with hop additions → cool. Boil-only recipes too.
- Per step: temperature, rest time and pump mode (off, on, or on/off rest cycles).
- Manual mode with setpoint, boil power and countdown timer.
- Recipes on the controller, with **BeerXML import** (Brewfather, BeerSmith...) and a strike temperature calculator.
- Brew plan with "now / next" and the expected end time, "+5 min", skip, and starting a timer by hand.
- Boil-over warning and boil-stall detection.
- Resume after a power cut.
- Brew logs and temperature charts.

**Control and safety**
- PID heater control with relay autotune; up to 4 staged heaters with a mash power limit.
- Heater and pump outputs are off from boot and on any sensor fault; runaway detection, alarm output and a safety relay (contactor) output.
- Sparge water heater with its own sensor.
- Heatsink fan with PWM.
- Every output and sensor is assigned to a role in settings, so you are never limited to one heater, pump or sensor.

**Interfaces**
- 3.5" capacitive touchscreen (LVGL): home, brew dashboard with chart, recipe editor, settings, sensors, tools, output test.
- Front buttons with LED rings: **Start/Pause** and **Pump**.
- Chimes on a small speaker instead of a buzzer.
- **Web UI** at `http://mashtouch.local`, plus a JSON API ([docs/web-api.md](docs/web-api.md)).
- Wi‑Fi setup through an access point with a QR code; firmware updates from the browser or over the air from PlatformIO.
- Serial console for testing (`help`).

## Hardware

```mermaid
flowchart LR
  subgraph Head["MashTouch controller head"]
    Panel["Waveshare ESP32-S3-Touch-LCD-3.5<br/>display · touch · speaker · Wi-Fi"]
    Backpack["I/O backpack (no MCU)<br/>12 V → 5 V · drivers · sensor inputs"]
    Buttons["Start/Pause + Pump<br/>buttons with LED rings"]
    Panel <-- "2×16 header J8" --> Backpack
    Buttons --> Backpack
  end
  Backpack -- "signal outputs" --> SSR["SSRs / relays<br/>heater, sparge, contactor"]
  Backpack -- "12 V PWM outputs" --> Pump["Pump, fan"]
  Sensors["DS18B20 · PT100/PT1000 · level switch"] --> Backpack
  Phone["Phone / PC"] -. "Wi-Fi" .-> Panel
```

| Part | |
|---|---|
| Display panel | [Waveshare ESP32‑S3‑Touch‑LCD‑3.5](https://docs.waveshare.com/ESP32-S3-Touch-LCD-3.5): ESP32‑S3R8 (8 MB PSRAM, 16 MB flash), 3.5" IPS 480×320, ST7796 + FT6336 capacitive touch, ES8311 codec + speaker, front cover frame |
| I/O backpack | MashTouch PCB with no MCU, plugged into the panel's 2×16 header J8 and stacked behind it. KiCad 10, routed, order files for PCBWay: [hardware/backpack](hardware/backpack/README.md) |
| Outputs | 4 signal outputs (SSR/relay drive, 5 or 12 V), 2 × 12 V ~3 A PWM power outputs (pump, fan) |
| Sensors | DS18B20 (any number on one 1‑Wire bus), PT100/PT1000 via 2× MAX31865, level switch |
| Power | 12 V in |

The panel and backpack form the head of an existing controller box, which keeps its SSRs, heatsink, power supply and mains wiring.

<p align="center">
  <img src="docs/img/backpack-pcb.svg" alt="I/O backpack PCB layout" width="560">
  <br><sub>The I/O backpack (72 × 48.5 mm)</sub>
</p>

## Getting started

You only need [PlatformIO Core](https://docs.platformio.org/en/latest/core/installation/index.html); the PlatformIO IDE extension isn't used.

```sh
pio run                        # build (environment ws35)
pio run -t upload              # flash over the panel's USB-C
pio device monitor             # serial console (type "help")
pio run -e ws35_ota -t upload  # flash over Wi-Fi (mashtouch.local)
```

In VS Code: **Terminal → Run Task → PIO: Build / Upload**.

Every build prints its version, for example `MashTouch 0.1.0 build 58 (main@cab04e3+)`. The build number goes up whenever the sources change, `main@cab04e3` is the git branch and commit, and `+` marks uncommitted changes. The same text shows in the serial boot log, under Tools on the touch screen and on the System page of the web UI.

On first start the controller opens a Wi‑Fi access point named `MashTouch-XXXX`. Join it (or scan the QR code under Tools > Wi‑Fi) and pick your home network.

**No hardware yet?** Try the web UI on your PC with a simulated kettle:

```sh
node tools/mock/server.js      # then open http://localhost:8080
```

## Repository layout

| Path | |
|---|---|
| [`src/core/`](src/core) | Brewing logic without hardware calls: PID, autotune, heater, pump, brew process, manual mode, simulator |
| [`src/app/`](src/app) | Controller action layer (safety, buttons, fan, LEDs, sounds), history, serial console |
| [`src/hal/`](src/hal) | Display, touch, I2C bus, expanders, audio, sensors, outputs |
| [`src/ui/`](src/ui) | Touch UI (LVGL) |
| [`src/net/`](src/net), [`web/`](web) | Wi‑Fi, JSON API and the web UI |
| [`src/storage/`](src/storage) | Settings, recipes, BeerXML import and brew logs on LittleFS |
| [`hardware/backpack/`](hardware/backpack) | KiCad project and order files for the I/O backpack |
| [`tools/`](tools) | Web UI mock, web embedding, logo generator, KiCad scripts |

## Documentation

- [Design](docs/design.md): architecture, pin map, backpack PCB and roadmap
- [Bring-up wiring and tests](docs/bringup-wiring.md)
- [Backpack layout](docs/backpack-layout.md): mechanics, J8 use, connector order and zones
- [Touch UI](docs/ui.md) · [Storage and recipe format](docs/storage.md) · [Web API](docs/web-api.md)
- [Open ArdBir analysis](docs/open-ardbir-analysis.md): what is kept from the original and how it maps to MashTouch

## Credits and license

MashTouch is free software under the **GNU General Public License v3.0 or later**: see [LICENSE](LICENSE).

The brewing logic is derived from [Open ArdBir](https://github.com/ArdBir/Open-ArdBir) by Stephen Mathison, Mike Wilson, Massimo Nevi and the Open ArdBir contributors. [NOTICE.md](NOTICE.md) has the origin and the licenses of the third-party libraries (LVGL, LovyanGFX, OneWire, DallasTemperature, ArduinoJson).

The logo's wordmark is set in [Outfit](https://github.com/Outfitio/Outfit-Fonts) (SIL Open Font License 1.1).
