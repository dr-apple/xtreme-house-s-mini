# xtreme house S-Mini

[English](README.md) · **Deutsch**

![xtreme house](brand/logo.png)

Eigene Firmware für den Sonoff Mini (ESP8285, 1 MB Flash): ein Relais, ein Schalter-Eingang (S1/S2) und der Taster am Gehäuse. Nicht für den Mini R4 (ESP32).
Weboberfläche, Update und Sicherung stammen aus [xtreme-house-core](https://github.com/dr-apple/xtreme-house-core) und sehen aus wie bei allen xtreme-house-Modulen.

## Funktionen

- **1 Relais** mit den Gewerken der anderen Module, dazu Impuls (Summer) und Zeitschalter
- **2 Eingänge**: Klemmen S1/S2 und Taster am Gehäuse, einstellbar als Schalter, Taster oder Taster mehrfach. Beide schalten das Relais direkt im Gerät, auch ohne WLAN, oder melden sich nur bei Home Assistant
- **Zeitschaltuhr** mit 16 Schaltzeiten je Wochentag, läuft im Gerät auch ohne Home Assistant, siehe [unten](#zeitschaltuhr)
- **Ventile** schließen nach einer festen Höchstzeit von selbst, siehe [unten](#ventile)
- Der Relaiszustand übersteht Neustart und Stromausfall
- MQTT-Discovery, Raum wird als Bereich übergeben
- Weboberfläche auf Deutsch und Englisch, hell und dunkel, optional mit Passwort
- Im Netzwerk unter dem Gerätenamen erreichbar, z. B. `http://kueche-licht.local`, ohne Namen unter `http://xhsm-<id>.local`
- Sicherung der Einstellungen, Zugangsdaten verschlüsselt

> **Stand 0.1.0.** Am Sonoff Mini geprüft: Umstieg von ESPHome per WLAN, Relais, Speichern, Neustart, Update. Noch nicht geprüft: echter Taster und Wandschalter, angeschlossene Last. Alle Testfälle: [Testmatrix](docs/testmatrix.md).

Der Sonoff Mini misst weder Leistung noch Temperatur, deshalb gibt es hier keinen Verbrauch, keinen Überlastschutz und keinen Temperaturschutz.

## Installation

**Achtung: Die seriellen Anschlüsse führen Netzspannung, sobald das Gerät am Netz hängt. Zum Flashen immer vollständig vom Netz trennen.**

Nötig ist ein serieller USB-Adapter mit 3,3 V, der Taster am Gehäuse (GPIO0) bleibt beim Einschalten gedrückt. Flashen im Browser mit dem [Webinstaller](https://dr-apple.github.io/xtreme-house-s-mini/) (Chrome oder Edge) oder auf der Kommandozeile:

```bash
esptool --chip esp8266 write_flash --flash_size 1MB --flash_mode dout 0x0 xhsm.factory.bin
```

`xhsm.factory.bin` liegt unter [docs/firmware](docs/firmware) und ist nur für diesen Weg.

**Updates sind gepackt.** In 1 MB passt keine zweite ungepackte Firmware neben die laufende. Die Datei im Release (`xhsm-<version>.bin`) ist deshalb mit gzip gepackt, das Gerät entpackt sie beim Neustart selbst. Ungepackte Dateien lehnt es ab.

**Von ESPHome oder Tasmota** geht es ohne Öffnen: die Release-Datei dort als Update hochladen. Mit ESPHome ist das geprüft, mit Tasmota nicht. WLAN und MQTT danach im Setup-Netz eintragen. Startet die neue Firmware nicht, hilft nur der serielle Weg.

Spätere Updates laufen über die Weboberfläche oder in Home Assistant mit der Integration [xtreme house](https://github.com/dr-apple/xtreme-house-integration) ab 0.1.57.

## Weboberfläche

![Steuerung](docs/images/web-steuerung.jpg)

*Einstellungen → Konfiguration*:

![Konfiguration](docs/images/web-konfiguration.jpg)

## Erste Inbetriebnahme

1. Ohne WLAN öffnet das Gerät nach 30 s das offene Setup-Netz `XHSM-Setup` (ohne Passwort). Es schaltet sich ab, sobald ein WLAN verbunden ist.
2. `http://192.168.4.1` öffnen und unter *Einstellungen → Netzwerk* WLAN und MQTT eintragen. *WLAN suchen* zeigt die Netze in der Nähe, antippen übernimmt den Namen.

**WLAN zurücksetzen:** Fünfmal kurz hintereinander den Strom aus- und einschalten (jeweils unter 10 s). Nur die WLAN-Daten werden gelöscht.

**WLAN nicht wiedergefunden:** Findet das Modul 10 Minuten lang nicht ins WLAN zurück, startet es von selbst neu, aber nur solange das Relais aus ist. Ist jemand mit dem Setup-Netz verbunden, wartet es. Uhrzeit und Zeitplan laufen über den Neustart weiter.

## Eingänge

| Art | Verhalten |
|---|---|
| Schalter | jede Änderung schaltet um |
| Taster | schaltet beim Drücken um |
| Taster mehrfach | einzeln schaltet um; doppelt, dreifach und lang gehen an Home Assistant |

Voreingestellt sind S1/S2 als Schalter und der Taster am Gehäuse als Taster. Mit *Schaltet: nur Home Assistant* meldet der Eingang alles an Home Assistant und schaltet nichts selbst.

## Zeitschaltuhr

Der Reiter *Zeitplan* hat bis zu 16 Schaltzeiten mit Uhrzeit, Wochentagen und Aktion (an oder aus). Einzelne Zeiten oder die ganze Zeitschaltuhr lassen sich pausieren.

- Der Plan liegt im Gerät und läuft auch ohne Home Assistant, MQTT und WLAN. Sommer- und Winterzeit stellt es selbst um
- Die Uhrzeit kommt aus dem Netz. Nach einem Stromausfall schaltet der Plan erst wieder, wenn das Gerät sie einmal geholt hat. Verpasstes holt es nicht nach
- In Home Assistant: Schalter *Zeitschaltuhr* und Sensor *Nächste Schaltung*. Bearbeiten lässt sich der Plan dort mit der Integration: Gerät öffnen → *Besuchen*

## Ventile

Mit dem Gewerk *Ventil* schließt das Relais spätestens nach der eingestellten Zeit, 1 bis 1440 Minuten, voreingestellt sind 30.

- Die Abschaltung läuft im Gerät und braucht weder WLAN noch MQTT, Home Assistant oder die Uhrzeit
- Die Zeit zählt ab dem Öffnen. Ein weiterer Befehl zum Öffnen verlängert sie nicht
- Nach einem Neustart oder Stromausfall bleibt das Ventil zu, auch mit *Einschaltverhalten → An* oder *Letzter Zustand*

Gegen ein klemmendes Relais oder Ventil hilft die Abschaltung nicht. Nimm für Wasser ein stromlos geschlossenes Ventil und zusätzlich einen Wassersensor.

**Status-LED:** aus = alles in Ordnung, schnelles Blinken = kein WLAN, langsames Blinken = kein MQTT.

## Home Assistant

Das Gerät erscheint über MQTT-Discovery als ein Gerät mit Relais, beiden Eingängen und Einstellungen. Taster verknüpfst du mit der Integration [xtreme house](https://github.com/dr-apple/xtreme-house-integration) ab 0.1.57. Den Raum übernimmt Home Assistant nur beim ersten Anlegen, später dort am Gerät ändern.

| Topic | Inhalt |
|---|---|
| `xhsm_<id>/ch01/state`, `…/set` | Relais `ON`/`OFF` |
| `xhsm_<id>/meas/state` | WLAN-Signal `rssi` in dBm als JSON, alle 30 s |
| `xhsm_<id>/plan/state`, `…/plan/set` | Zeitplan als JSON, siehe `week_plan.h` in xtreme-house-core |
| `xhsm_<id>/plan_on/set` | Zeitschaltuhr `ON`/`OFF` |
| `xhsm_<id>/plan_next/state` | Nächste Schaltung als Text |
| `xhsm_<id>_in/ch01/state` | Eingang `ON`/`OFF` (`ch01`, `ch02`; gekoppelt nur mit „Taster mehrfach“) |
| `xhsm_<id>_in/ch01/event/<geste>` | `single`, `double`, `triple`, `long` |
| `xhsm_<id>_in/event` | alle Gesten als JSON |
| `xhsm_<id>/availability` | `online` oder `offline` |

## HTTP-API

| Endpunkt | Methode | Zweck |
|---|---|---|
| `/api/state` | GET | Zustand, Eingänge |
| `/api/relay?ch=1&v=1` | POST | Relais schalten |
| `/api/input?ch=1&v=1` | POST | Eingang simulieren: `1`, `0`, `x` beendet |
| `/api/plan` | GET / POST | Zeitplan |
| `/api/config`, `/api/network` | GET / POST, POST | Einstellungen, WLAN und MQTT |
| `/api/export`, `/api/import` | POST | Sicherung |
| `/api/update?md5=…` | POST | gepackte Firmware hochladen, die Prüfsumme ist optional |
| `/api/reboot`, `/api/factory?ok=ja` | POST | Neustart, Werkseinstellungen |

## Entwicklung

- `pio run -e release` baut die Firmware zum Verteilen, sie enthält nie Zugangsdaten.
- `pio run -e local` übernimmt Startwerte aus `src/secrets.h` (Vorlage: `src/secrets.h.example`). Diesen Bau nicht weitergeben.
- Der Bau packt die Weboberfläche und legt neben `firmware.bin` die gepackte `firmware.ota.bin` ab. Er bricht ab, wenn ein Update nicht mehr neben die laufende Firmware passen würde.
- Logik am Rechner prüfen: `c++ -std=c++17 test/test_logic.cpp -o t && ./t`, ebenso `test/test_wifi.cpp`.

## Lizenz

Privat frei nutzbar, kommerzielle Nutzung nur mit Zustimmung. Siehe [LICENSE](LICENSE). Das Logo ist davon ausgenommen.
