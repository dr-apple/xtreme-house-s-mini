# xtreme house S-Mini

**English** · [Deutsch](README.de.md)

![xtreme house](brand/logo.png)

Custom firmware for the Sonoff Mini (ESP8285, 1 MB flash): one relay, one switch input (S1/S2) and the button on the case. Not for the Mini R4 (ESP32).
Web interface, update and backup come from [xtreme-house-core](https://github.com/dr-apple/xtreme-house-core) and look the same as on all xtreme house modules.

## Features

- **1 relay** with the same types as the other modules, plus pulse (buzzer) and timer
- **2 inputs**: terminals S1/S2 and the button on the case, configurable as switch, button or multi button. Both switch the relay directly in the device, even without Wi-Fi, or only report to Home Assistant
- **Schedule** with 16 switching times per weekday, runs in the device even without Home Assistant, see [below](#schedule)
- **Valves** close by themselves after a fixed maximum time, see [below](#valves)
- The relay state survives restarts and power failures
- MQTT discovery, the room is passed on as area
- Web interface in German and English, light and dark, optional password
- Reachable in the network by its device name, e.g. `http://kitchen-light.local`, without a name at `http://xhsm-<id>.local`
- Backup of the settings, credentials encrypted

> **Status 0.1.0.** Tested on the Sonoff Mini: change from ESPHome over Wi-Fi, relay, saving, restart, update. Not tested yet: real button and wall switch, connected load. All test cases: [test matrix](docs/testmatrix.md) (German).

The Sonoff Mini measures neither power nor temperature, so there is no consumption, no overload protection and no overheating protection.

## Installation

**Warning: the serial pads carry mains voltage as soon as the device is connected to mains. Always disconnect it completely before flashing.**

You need a 3.3 V USB serial adapter, with the button on the case (GPIO0) held down at power-on. Flash in the browser with the [web installer](https://dr-apple.github.io/xtreme-house-s-mini/) (Chrome or Edge) or on the command line:

```bash
esptool --chip esp8266 write_flash --flash_size 1MB --flash_mode dout 0x0 xhsm.factory.bin
```

`xhsm.factory.bin` is in [docs/firmware](docs/firmware) and only meant for this way.

**Updates are compressed.** 1 MB has no room for a second uncompressed firmware next to the running one. The release file (`xhsm-<version>.bin`) is therefore gzip-compressed, the device unpacks it on restart. It rejects uncompressed files.

**From ESPHome or Tasmota** you do not need to open the device: upload the release file there as an update. This is tested with ESPHome, not with Tasmota. Then enter Wi-Fi and MQTT in the setup network. If the new firmware does not start, only the serial way helps.

Later updates run through the web interface or in Home Assistant with the [xtreme house](https://github.com/dr-apple/xtreme-house-integration) integration 0.1.57 or later.

## Web interface

![Control](docs/images/web-steuerung.jpg)

*Settings → Configuration*:

![Configuration](docs/images/web-konfiguration.jpg)

## First start

1. Without Wi-Fi the device opens the open setup network `XHSM-Setup` (no password) after 30 s. It switches off as soon as a Wi-Fi is connected.
2. Open `http://192.168.4.1` and enter Wi-Fi and MQTT under *Settings → Network*. *Search Wi-Fi* lists nearby networks, tap one to use its name.

**Reset Wi-Fi:** switch the power off and on five times in a row (each time under 10 s). Only the Wi-Fi data is deleted.

**Wi-Fi not found again:** if the module cannot get back into the Wi-Fi for 10 minutes, it restarts by itself, but only while the relay is off. It waits while someone is connected to the setup network. Time and schedule continue across the restart.

## Inputs

| Type | Behaviour |
|---|---|
| Switch | every change toggles |
| Button | toggles when pressed |
| Multi button | single toggles; double, triple and long go to Home Assistant |

By default S1/S2 is a switch and the button on the case a button. With *Controls: Home Assistant only* the input reports everything to Home Assistant and switches nothing itself.

## Schedule

The *Schedule* tab holds up to 16 switching times with time, weekdays and action (on or off). Single times or the whole schedule can be paused.

- The plan is stored in the device and runs without Home Assistant, MQTT and Wi-Fi. It handles daylight saving time itself
- The time comes from the network. After a power failure the plan only resumes once the device has fetched it. Missed times are not made up for
- In Home Assistant: switch *Zeitschaltuhr* and sensor *Nächste Schaltung*. Edit the plan there with the integration: open the device → *Visit*

## Valves

With the type *Valve* the relay closes after the set time at the latest, 1 to 1440 minutes, 30 by default.

- This runs in the device and needs neither Wi-Fi, MQTT, Home Assistant nor the time of day
- The time counts from opening. Another open command does not extend it
- After a restart or power failure the valve stays closed, even with *Power-on behaviour → On* or *Last state*

This does not help against a stuck relay or valve. For water, use a normally closed valve and an additional water sensor.

**Status LED:** off = all fine, fast blinking = no Wi-Fi, slow blinking = no MQTT.

## Home Assistant

The device appears through MQTT discovery as one device with relay, both inputs and settings. Link buttons with the [xtreme house](https://github.com/dr-apple/xtreme-house-integration) integration 0.1.57 or later. Home Assistant only takes over the room when the device is first created, change it there on the device later.

| Topic | Content |
|---|---|
| `xhsm_<id>/ch01/state`, `…/set` | relay `ON`/`OFF` |
| `xhsm_<id>/meas/state` | Wi-Fi signal `rssi` in dBm as JSON, every 30 s |
| `xhsm_<id>/plan/state`, `…/plan/set` | schedule as JSON, see `week_plan.h` in xtreme-house-core |
| `xhsm_<id>/plan_on/set` | schedule `ON`/`OFF` |
| `xhsm_<id>/plan_next/state` | next switching time as text |
| `xhsm_<id>_in/ch01/state` | input `ON`/`OFF` (`ch01`, `ch02`; while linked only with multi button) |
| `xhsm_<id>_in/ch01/event/<gesture>` | `single`, `double`, `triple`, `long` |
| `xhsm_<id>_in/event` | all gestures as JSON |
| `xhsm_<id>/availability` | `online` or `offline` |

## HTTP API

| Endpoint | Method | Purpose |
|---|---|---|
| `/api/state` | GET | state, inputs |
| `/api/relay?ch=1&v=1` | POST | switch the relay |
| `/api/input?ch=1&v=1` | POST | simulate an input: `1`, `0`, `x` ends it |
| `/api/plan` | GET / POST | schedule |
| `/api/config`, `/api/network` | GET / POST, POST | settings, Wi-Fi and MQTT |
| `/api/export`, `/api/import` | POST | backup |
| `/api/update?md5=…` | POST | upload compressed firmware, the checksum is optional |
| `/api/reboot`, `/api/factory?ok=ja` | POST | restart, factory reset |

## Development

- `pio run -e release` builds the firmware for distribution, it never contains credentials.
- `pio run -e local` takes start values from `src/secrets.h` (template: `src/secrets.h.example`). Do not share this build.
- The build compresses the web interface and writes the compressed `firmware.ota.bin` next to `firmware.bin`. It stops if an update would no longer fit next to the running firmware.
- Check the logic on a computer: `c++ -std=c++17 test/test_logic.cpp -o t && ./t`, likewise `test/test_wifi.cpp`.

## License

Free for private use, commercial use only with permission. See [LICENSE](LICENSE). The logo is excluded.
