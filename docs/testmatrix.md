# Testmatrix xtreme house S-Mini

**Stand 28.12.2026, Version 0.1.0.** Zuerst auf einem Wemos D1 mini mit derselben 1-MB-Aufteilung geprobt, danach auf dem Sonoff Mini.

| Bereich | Fall | D1 mini | Sonoff Mini |
|---|---|---|---|
| Umstieg | gepackte Firmware per WLAN über eine andere Firmware | OK | OK, von ESPHome 2026.12.2 |
| Erster Start | alte Datenreste im Speicher sperren die Weboberfläche nicht | OK | – |
| Speichern | Name und Raum nach Neustart erhalten | OK | OK |
| Einschaltverhalten | letzter Zustand (an) nach Neustart | OK | OK |
| Relais | an und aus über die Weboberfläche | OK | OK |
| Schalter-Eingang | jede Änderung schaltet um (simuliert) | OK | – |
| Taster | kurzer Druck schaltet um (simuliert) | OK | – |
| Update | Release über sich selbst, Einstellungen bleiben | OK | OK, zweimal |
| Update | falsche Prüfsumme und ungepackte Datei abgelehnt | OK | – |
| Update-Prüfung | GitHub antwortet, Gerät läuft weiter. Etwa 8 s lang beantwortet die Weboberfläche nichts | OK | OK, findet Release 0.1.0 |
| WLAN-Reset | fünfmal kurz neu gestartet: nur WLAN-Daten gelöscht (per Reset-Leitung) | OK | – |
| Rückweg | andere Firmware per WLAN zurückgespielt | OK | – |
| Home Assistant | 16 Entitäten über MQTT-Discovery, Raum übernommen | – | OK |
| Home Assistant | Integration 0.1.57 erkennt das Modul, Firmware-Entität mit Release 0.1.0 | – | OK |
| Zeitschaltuhr | Schaltzeit per MQTT gesetzt, Relais schaltet zur Minute | – | OK |

Tastenmuster und WLAN-Auswahl prüfen zusätzlich `test/test_logic.cpp` (21 Prüfungen) und `test/test_wifi.cpp` (17 Prüfungen) am Rechner.

**29.12.2026:** Das Testgerät ist defekt, die Ursache ist nicht geklärt. Die offenen Fälle bleiben deshalb vorerst ungeprüft.

Noch offen: echter Taster am Gehäuse, Wandschalter an S1/S2, angeschlossene Last, WLAN-Reset durch echtes Aus- und Einschalten, Webinstaller, Umstieg von Tasmota. Auch das Update aus Home Assistant ist noch offen, dafür fehlt eine neuere Version. Ventil-Abschaltung und Sicherung sind mit gleichem Code am [xtreme house 1L](https://github.com/dr-apple/xtreme-house-1l/blob/main/docs/testmatrix.md) geprüft, hier noch nicht.
