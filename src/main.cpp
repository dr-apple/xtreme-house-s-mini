// xtreme house S-Mini - eigene Firmware für den Sonoff Mini (ESP8285, 1 MB Flash, ein Relais, Schalter-Eingang S1/S2 und Taster)
// Abgeleitet vom xtreme house 1L. Weboberfläche und Update kommen aus xtreme-house-core.

#include <Arduino.h>
#include <EEPROM.h>
#include <flash_hal.h>
#include <Schedule.h>
#include <StackThunk.h>
#include <time.h>
#include <ESP8266WiFi.h>
#include <ESP8266mDNS.h>
#include <host_name.h>
#include <Updater.h>
#include <ESPAsyncTCP.h>
#include <ESPAsyncWebServer.h>
#include <PubSubClient.h>
#include <ArduinoJson.h>
#include "logic.h"
#include "wifi_join.h"
#include "ui_gz.h"  // gepackte Seite aus src/ui.h und xtreme-house-core, erzeugt von tools/ui_gz.py
#include <secure_io.h>
#include <web_auth.h>

// Startwerte für WLAN und MQTT nur im lokalen Build (env:local), nie in der verteilten Firmware
#ifdef USE_SECRETS
#include "secrets.h"
#else
#define WIFI1_SSID ""
#define WIFI1_PASS ""
#define WIFI2_SSID ""
#define WIFI2_PASS ""
#define MQTT_HOST ""
#define MQTT_USER ""
#define MQTT_PASS ""
#endif

#define FW_VERSION "0.1.0"
#define UPD_REPO "dr-apple/xtreme-house-s-mini"
#define FW_USER_AGENT "xhsm-firmware"
// Größerer Stapel für die Verschlüsselung, weil der Hardware-Timer für die Eingänge sie unterbricht
#define UPD_TLS_STACK 7200
#include <github_update.h>
#include <web_update.h>
#include <device_ip.h>
#include <device_button.h>
#include <clock_keep.h>
#include <wifi_rescue.h>
#include <wifi_scan.h>
#include <week_plan.h>
#include <Ticker.h>

static const char *MODEL = "S-Mini Relais";
static const char *EXPORT_FORMAT = "xhsm-config";
static const char *AP_SSID = "XHSM-Setup";
static const uint32_t AP_AFTER_MS = 30000;  // ohne WLAN nach 30 s Setup-Netz öffnen
static const uint8_t NUM_CH = 1;

// ---------------------------------------------------------------- Anschlüsse des Sonoff Mini
static const uint8_t PIN_RELAY[NUM_CH] = {12};
static const uint8_t PIN_INPUT[NUM_IN] = {4, 0};  // Klemmen S1/S2 und Taster am Gehäuse, Low = geschlossen
static const uint8_t PIN_LED = 13;                // blaue LED, aktiv Low

// MQTT-Kennungen: Ausgang xhsm_<id>, Eingänge xhsm_<id>_in, genau wie Relais- und Eingangsmodul
static String gBase, gIn;

// ---------------------------------------------------------------- Gewerke (Reihenfolge = gespeicherter Index)
struct Gewerk { const char *icon; const char *devclass; };  // devclass: nur mit zwei Relais möglich
static const Gewerk GEW_OUT[] = {
    {"mdi:lightbulb", ""}, {"mdi:heat-wave", ""}, {"mdi:radiator", ""}, {"mdi:fan", ""},
    {"mdi:power-socket-de", ""}, {"mdi:pump", ""}, {"mdi:window-shutter", "shutter"}, {"mdi:toggle-switch", ""},
    {"mdi:garage", "garage"}, {"mdi:valve", ""}, {"mdi:alarm-light", ""}, {"mdi:speaker", ""},
    {"mdi:speaker-wireless", ""}, {"mdi:doorbell", ""}, {"mdi:door-open", ""}, {"mdi:projector-screen", "shade"},
    {"mdi:timer-outline", ""},
};
static const uint8_t NUM_GEW = sizeof(GEW_OUT) / sizeof(GEW_OUT[0]);
static const uint8_t G_FREI = 7, G_VENTIL = 9, G_SUMMER = 13, G_TUER = 14, G_ZEIT = 16, G_DIMM = 16;
// Rollladen, Garagentor und Leinwand brauchen zwei Relais. Ihre Nummern bleiben frei, damit die Gewerke wie bei den anderen Modulen zählen
static bool gewOk(uint8_t g) { return g < NUM_GEW && !GEW_OUT[g].devclass[0]; }

enum : uint8_t { TYPE_AUS = 0, TYPE_SCHALTER = 1 };
// Eingänge wie beim 16-Kanal-Eingang, 2 und 5 (Rollladen) entfallen
enum : uint8_t { IN_AUS = 0, IN_SCHALTER = 1, IN_TASTER = 3, IN_MEHR = 4 };
enum : uint8_t { PON_AUS = 0, PON_EIN = 1, PON_LETZTER = 2 };

// ---------------------------------------------------------------- Einstellungen (EEPROM)
struct OutCfg {
  char name[25];
  char room[25];
  uint8_t type;
  uint8_t gewerk;
  uint32_t lz;  // Impuls- bzw. Abschaltzeit in ms (Summer, Zeitschalter)
};
struct InCfg {
  char name[25];
  char room[25];
  uint8_t type;
  uint8_t gewerk;
  uint8_t link;  // 1 = schaltet das eigene Relais direkt im Gerät
};
struct Settings {
  uint32_t magic;
  char gname[25];
  char groom[25];
  OutCfg out[NUM_CH];
  InCfg in[NUM_IN];
  uint8_t powerOn, longRelease;
  uint16_t holdMs;
};
struct NetCfg {
  uint32_t magic;
  char ssid1[33], pass1[65], ssid2[33], pass2[65];
  char mqttHost[65];
  uint16_t mqttPort;
  char mqttUser[33], mqttPass[65];
};
static const uint32_t SET_MAGIC = 0x5848534D;  // "XHSM"
static const uint32_t NET_MAGIC = 0x4E455431;  // "NET1"
static const int SET_OFF = 0, NET_OFF = 800, AUTH_OFF = 1300, PLAN_OFF = 1360, VENT_OFF = 1464, EEPROM_SIZE = 1536;
static_assert(sizeof(Settings) <= 800, "Einstellungen zu groß");
static_assert(sizeof(NetCfg) <= 500, "Netz-Einstellungen zu groß");
static_assert(AUTH_OFF + sizeof(XhWebAuth) <= PLAN_OFF && PLAN_OFF + sizeof(XhPlan) <= VENT_OFF, "Zeitplan passt nicht");

// Maximale Öffnungszeit der Ventile in Minuten
static const uint32_t VENT_MAGIC = 0x564E5431;  // "VNT1"
static const uint16_t VENT_MAX_MIN = 1440, VENT_DEFAULT_MIN = 30;
struct VentCfg {
  uint32_t magic;
  uint16_t min[NUM_CH];
};
static_assert(VENT_OFF + sizeof(VentCfg) <= EEPROM_SIZE, "Ventilzeiten passen nicht");
static VentCfg vent, ventNew;

static Settings cfg, cfgNew;
static bool cfgNewPending = false;
static NetCfg net;
static XhWebAuth auth;
static XhPlan plan, planNew;  // Zeitschaltuhr
static bool planNewPending = false, dirtyPlan = false;
static XhPlanClock planClock;
static const char TZ_LOCAL[] = "CET-1CEST,M3.5.0,M10.5.0/3";

static const uint32_t LZ_MIN_MS = 100, LZ_MAX_MS = 3600000UL;
static uint32_t clampU(long v, long lo, long hi) { return v < lo ? lo : (v > hi ? hi : v); }

static void copyStr(char *dst, size_t n, const String &s) {
  memset(dst, 0, n);
  size_t len = min(s.length(), n - 1);
  while (len && ((uint8_t)s[len] & 0xC0) == 0x80) len--;  // Umlaute nicht zerschneiden
  memcpy(dst, s.c_str(), len);
}

static String cleanName(const String &in) {
  String o;
  for (size_t i = 0; i < in.length(); i++) {
    const char c = in[i];
    if (c == '"' || c == '\\' || (uint8_t)c < 32) continue;
    o += c;
  }
  o.trim();
  return o;
}

static const char *const IN_NAME[NUM_IN] = {"Schalter", "Taster"};
static void loadDefaults(Settings &s) {
  memset(&s, 0, sizeof(s));
  s.magic = SET_MAGIC;
  for (uint8_t i = 0; i < NUM_CH; i++) {
    strcpy(s.out[i].name, "Relais");
    s.out[i].type = TYPE_SCHALTER;
    s.out[i].gewerk = G_FREI;
    s.out[i].lz = 5000;
  }
  for (uint8_t i = 0; i < NUM_IN; i++) {
    strcpy(s.in[i].name, IN_NAME[i]);
    s.in[i].type = i ? IN_TASTER : IN_SCHALTER;
    s.in[i].gewerk = G_FREI;
    s.in[i].link = 1;
  }
  s.powerOn = PON_LETZTER;
  s.holdMs = 800;
}

// Alle Werte in gültige Grenzen bringen (Import, alte Stände)
static void sanitize(Settings &s) {
  s.gname[24] = s.groom[24] = 0;
  for (uint8_t i = 0; i < NUM_CH; i++) {
    OutCfg &o = s.out[i];
    o.name[24] = o.room[24] = 0;
    if (!o.name[0]) strcpy(o.name, "Relais");
    if (o.type > TYPE_SCHALTER) o.type = TYPE_SCHALTER;
    if (!gewOk(o.gewerk)) o.gewerk = G_FREI;
    o.lz = clampU(o.lz, LZ_MIN_MS, LZ_MAX_MS);
  }
  for (uint8_t i = 0; i < NUM_IN; i++) {
    InCfg &n = s.in[i];
    n.name[24] = n.room[24] = 0;
    if (!n.name[0]) strcpy(n.name, IN_NAME[i]);
    if (n.type > IN_MEHR || n.type == 2) n.type = IN_TASTER;
    if (!gewOk(n.gewerk)) n.gewerk = G_FREI;
    n.link = n.link ? 1 : 0;
  }
  s.longRelease = s.longRelease ? 1 : 0;
  if (s.powerOn > PON_LETZTER) s.powerOn = PON_LETZTER;
  s.holdMs = clampU(s.holdMs, 100, 5000);
}

static void saveSettings() {
  EEPROM.put(SET_OFF, cfg);
  EEPROM.commit();
}
static void saveVent() {
  EEPROM.put(VENT_OFF, vent);
  EEPROM.commit();
}
static void saveNet() {
  net.magic = NET_MAGIC;
  EEPROM.put(NET_OFF, net);
  EEPROM.commit();
}

// Allererster Start: Der Speicherbereich enthält noch Reste der vorherigen Firmware. Alles verwerfen und sofort anlegen,
// sonst gilt ein zufälliges Byte als gesetztes Passwort und niemand kommt mehr auf das Gerät
static void initStorage() {
  uint32_t set, nw;
  EEPROM.get(SET_OFF, set);
  EEPROM.get(NET_OFF, nw);
  if (set == SET_MAGIC || nw == NET_MAGIC) return;
  for (int k = 0; k < EEPROM_SIZE; k++) EEPROM.write(k, 0xFF);
  loadDefaults(cfg);
  EEPROM.put(SET_OFF, cfg);
  EEPROM.commit();
}

static void loadAll() {
  initStorage();
  EEPROM.get(SET_OFF, cfg);
  if (cfg.magic != SET_MAGIC) loadDefaults(cfg);
  sanitize(cfg);
  EEPROM.get(NET_OFF, net);
  if (net.magic != NET_MAGIC) {
    memset(&net, 0, sizeof(net));
    copyStr(net.ssid1, sizeof(net.ssid1), WIFI1_SSID);
    copyStr(net.pass1, sizeof(net.pass1), WIFI1_PASS);
    copyStr(net.ssid2, sizeof(net.ssid2), WIFI2_SSID);
    copyStr(net.pass2, sizeof(net.pass2), WIFI2_PASS);
    copyStr(net.mqttHost, sizeof(net.mqttHost), MQTT_HOST);
    copyStr(net.mqttUser, sizeof(net.mqttUser), MQTT_USER);
    copyStr(net.mqttPass, sizeof(net.mqttPass), MQTT_PASS);
    net.mqttPort = 1883;
#ifdef USE_SECRETS
    saveNet();  // gleich merken, damit danach die verteilte Firmware ohne Startwerte läuft
#endif
  }
  if (!net.mqttPort) net.mqttPort = 1883;
  EEPROM.get(AUTH_OFF, auth);
  if (auth.enabled != 1) auth.enabled = 0;  // frisches EEPROM ist 0xFF
  EEPROM.get(PLAN_OFF, plan);
  xhPlanCheck(plan, NUM_CH);
  EEPROM.get(VENT_OFF, vent);
  const bool ventOk = vent.magic == VENT_MAGIC;
  vent.magic = VENT_MAGIC;
  for (uint8_t i = 0; i < NUM_CH; i++)
    if (!ventOk || vent.min[i] < 1 || vent.min[i] > VENT_MAX_MIN) vent.min[i] = VENT_DEFAULT_MIN;
}

// ---------------------------------------------------------------- Zustand
WiFiClient wifiClient;
PubSubClient mqtt(wifiClient);
AsyncWebServer server(80);

static bool apOn = false;
static uint32_t wifiLostSince = 0;
static bool restartPending = false;
static uint32_t restartAt = 0;
static bool factoryPending = false;

static bool outOn[NUM_CH];
static uint32_t timedUntil[NUM_CH];
static bool dirtyOut[NUM_CH], dirtyIn[NUM_IN], dirtySet = false;
static bool logDirty = false;  // Relais hat sich geändert: merken
static uint8_t pubStep = 0;    // nächster Schritt der Discovery, 0 = fertig

static Keys keys;

static bool isSwitchLike(uint8_t i) { return cfg.out[i].type == TYPE_SCHALTER; }
static bool isTimed(uint8_t i) {
  return isSwitchLike(i) && (cfg.out[i].gewerk == G_SUMMER || cfg.out[i].gewerk == G_ZEIT);
}
static bool isValve(uint8_t i) { return isSwitchLike(i) && cfg.out[i].gewerk == G_VENTIL; }
static bool inEnabled(uint8_t i) { return cfg.in[i].type != IN_AUS; }
static bool inTaster(uint8_t i) { return cfg.in[i].type >= IN_TASTER; }
static bool inMulti(uint8_t i) { return cfg.in[i].type == IN_MEHR || (cfg.in[i].type == IN_TASTER && cfg.in[i].gewerk == G_DIMM); }
static bool inLink(uint8_t i) { return cfg.in[i].link; }  // beide Eingänge schalten dasselbe Relais

// ---------------------------------------------------------------- Relais
static uint32_t valveSince[NUM_CH];
static bool valveOpen[NUM_CH];  // Öffnung wird überwacht

static void relayRaw(uint8_t i, bool on) {
  if (outOn[i] == on) return;
  valveOpen[i] = on && isValve(i);
  valveSince[i] = millis();
  digitalWrite(PIN_RELAY[i], on ? HIGH : LOW);
  outOn[i] = on;
  dirtyOut[i] = true;
}

// Ventile schließen spätestens nach der maximalen Öffnungszeit. Läuft über einen Ticker und nicht über loop(): ein
// hängender MQTT-Server hält loop() mehrere Sekunden auf, das Ventil muss trotzdem pünktlich schließen. Die Zeit zählt
// ab dem Öffnen, ein weiteres "Auf" verlängert sie nicht. Uhrzeit, WLAN und Home Assistant werden nicht gebraucht.
static Ticker valveTicker;
static uint32_t valveLimitMs(uint8_t i) { return vent.min[i] * 60000UL; }
static void valveGuard() {
  for (uint8_t i = 0; i < NUM_CH; i++) {
    if (!outOn[i] || !isValve(i)) continue;
    if (!valveOpen[i]) {  // Gewerk bei eingeschaltetem Ausgang auf Ventil gestellt
      valveOpen[i] = true;
      valveSince[i] = millis();
    } else if (millis() - valveSince[i] >= valveLimitMs(i)) {
      relayRaw(i, false);
      logDirty = true;
    }
  }
}

static void allOff() {
  for (uint8_t i = 0; i < NUM_CH; i++) {
    timedUntil[i] = 0;
    relayRaw(i, false);
  }
  logDirty = true;
}

static void switchCmd(uint8_t i, bool on) {
  if (i >= NUM_CH || !isSwitchLike(i)) return;
  dirtyOut[i] = true;
  relayRaw(i, on);
  timedUntil[i] = on && isTimed(i) ? (millis() + cfg.out[i].lz) | 1 : 0;
  logDirty = true;
}

static uint32_t measPubAt = 0;

// ---------------------------------------------------------------- Protokoll im Flash
// Relaiszustand in zwei eigenen Sektoren. Den Platz dafür hält ld/s-mini.flash.1m.ld frei (12 KB vor den Einstellungen).
// Verteilt die Schreibzugriffe und gefährdet bei Stromausfall nicht die Einstellungen
struct Rec {
  uint32_t magic, seq, relays, check;
};
static_assert(sizeof(Rec) == 16, "Rec muss 16 Byte haben");
static const uint32_t REC_MAGIC = 0x52454C31;  // "REL1"
static const uint32_t SECTOR = 4096;
static_assert(EEPROM_SIZE <= SECTOR, "Einstellungen passen nicht in ihren Sektor");
static const uint16_t PER_SECTOR = SECTOR / sizeof(Rec), SLOTS = 2 * PER_SECTOR;
static uint32_t recSeq = 0;
static uint16_t recNext = 0;
static Rec recLast;

static uint32_t recAddr(uint16_t slot) { return FS_PHYS_ADDR + (uint32_t)slot * sizeof(Rec); }
static uint32_t recCheck(const Rec &r) {
  uint32_t h = 2166136261u;  // FNV-1a
  const uint8_t *b = (const uint8_t *)&r;
  for (size_t k = 0; k < sizeof(r) - 4; k++) h = (h ^ b[k]) * 16777619u;
  return h;
}
static bool recRead(uint16_t slot, Rec &r) { return ESP.flashRead(recAddr(slot), (uint32_t *)&r, sizeof(r)); }

static void loadLog() {
  memset(&recLast, 0, sizeof(recLast));
  Rec r;
  for (uint16_t s = 0; s < SLOTS; s++) {
    if (!recRead(s, r) || r.magic != REC_MAGIC || r.check != recCheck(r) || r.seq <= recSeq) continue;
    recSeq = r.seq;
    recNext = (s + 1) % SLOTS;
    recLast = r;
  }
}

// Nur aus loop() aufrufen
static void saveLog() {
  if (!logDirty) return;
  logDirty = false;
  Rec r;
  memset(&r, 0, sizeof(r));
  r.relays = outOn[0] ? 1 : 0;
  if (recSeq && r.relays == recLast.relays) return;
  r.magic = REC_MAGIC;
  r.seq = ++recSeq;
  r.check = recCheck(r);
  recLast = r;
  // Ein abgebrochener Platz ist unbrauchbar, dann den nächsten nehmen. Gelöscht wird nur der ältere Sektor
  for (uint8_t attempt = 0; attempt < 4; attempt++) {
    const uint16_t s = recNext;
    recNext = (recNext + 1) % SLOTS;
    if (s % PER_SECTOR == 0 && !ESP.flashEraseSector(recAddr(s) / SECTOR)) continue;
    Rec back;
    if (!ESP.flashWrite(recAddr(s), (uint32_t *)&r, sizeof(r))) continue;
    if (recRead(s, back) && !memcmp(&back, &r, sizeof(r))) return;
  }
}

// Fünfmal kurz Strom aus und ein: WLAN vergessen, danach öffnet das Gerät sein Setup-Netz.
// Eigener Sektor, jeder Start hängt ein Wort an. So kann das ständige Ausschalten keine Einstellungen beschädigen
static const uint32_t BOOT_ADDR = FS_PHYS_ADDR + 2 * SECTOR;
static const uint32_t BOOT_MARK = 0x424F4F54, BOOT_OK = 0;
static uint32_t bootSlot = 0;
static uint8_t bootCount() {
  uint32_t w = 0;
  uint8_t n = 0;
  for (bootSlot = 0; bootSlot < SECTOR / 4; bootSlot++) {
    if (!ESP.flashRead(BOOT_ADDR + bootSlot * 4, &w, 4) || w == 0xFFFFFFFF) break;
    n = w == BOOT_MARK ? n + 1 : 0;
  }
  const uint32_t reason = ESP.getResetInfoPtr()->reason;
  if (reason != REASON_DEFAULT_RST && reason != REASON_EXT_SYS_RST) return 0;
  if (bootSlot >= SECTOR / 4) {
    ESP.flashEraseSector(BOOT_ADDR / SECTOR);
    bootSlot = 0;
  }
  w = BOOT_MARK;
  ESP.flashWrite(BOOT_ADDR + bootSlot * 4, &w, 4);
  return n + 1;
}
// Läuft das Gerät 10 s, zählt der Start nicht mehr
static void bootDone() {
  static bool done = false;
  if (done || millis() < 10000) return;
  done = true;
  uint32_t w = BOOT_OK;
  if (bootSlot < SECTOR / 4) ESP.flashWrite(BOOT_ADDR + bootSlot * 4, &w, 4);
}

// ---------------------------------------------------------------- Ereignisse an Home Assistant
// Erst merken, loop() sendet sie: Tasten werden auch während der Update-Prüfung ausgewertet, dort ist MQTT nicht erlaubt
struct Ev { uint8_t ch; const char *ev; };
static const uint8_t EV_MAX = 16;
static Ev evq[EV_MAX];
static uint8_t evHead = 0, evCnt = 0;
static uint32_t lastInputAt = 0;

static void queueEvent(uint8_t ch, const char *ev) {
  if (evCnt >= EV_MAX) return;
  evq[(evHead + evCnt++) % EV_MAX] = {ch, ev};
}

// ---------------------------------------------------------------- Eingänge: was ein Druck auslöst
static void onEdge(uint8_t i, bool active) {
  lastInputAt = millis();
  dirtyIn[i] = true;
  if (!inLink(i)) return;
  // Schalter: jede Änderung schaltet um. Einfacher Taster: beim Drücken
  if (!inTaster(i) || (active && !inMulti(i))) switchCmd(0, !outOn[0]);
}

static void onGesture(uint8_t i, const char *ev) {
  if (!inLink(i)) {
    queueEvent(i, ev);
    return;
  }
  if (!inMulti(i)) return;  // schon beim Drücken erledigt
  if (!strcmp(ev, "single")) switchCmd(0, !outOn[0]);
  else queueEvent(i, ev);  // die übrigen Gesten bleiben frei für Home Assistant
}

static void onKombi(uint8_t, uint8_t) {
  if (!inLink(0) || !inLink(1) || (inMulti(0) && inMulti(1))) queueEvent(0, "kombi");
}

static void applyKeys() {
  for (uint8_t i = 0; i < NUM_IN; i++) {
    keys.enabled[i] = inEnabled(i);
    keys.taster[i] = inTaster(i);
    keys.multi[i] = inMulti(i);
  }
  keys.holdMs = cfg.holdMs;
  keys.longRelease = cfg.longRelease;
}

// ---------------------------------------------------------------- Eingänge abtasten (Verfahren vom 16-Kanal-Eingang)
static bool simSet[NUM_IN], simVal[NUM_IN];  // Testeingabe über /api/input
struct TestPulse { uint32_t start; uint16_t on, off; uint8_t ch, n; };
static volatile TestPulse pulse;

static uint8_t IRAM_ATTR readInputs(uint32_t now) {
  const uint32_t g = ~GPI;
  uint8_t in = ((g >> 4) & 1) | ((g & 1) << 1);
  for (uint8_t i = 0; i < NUM_IN; i++)
    if (simSet[i]) in = simVal[i] ? (in | (1 << i)) : (in & ~(1 << i));
  if (pulse.n && (int32_t)(now - pulse.start) >= 0) {
    uint32_t t = now - pulse.start;
    uint8_t k = 0;
    while (k < pulse.n && t >= (uint32_t)pulse.on + pulse.off) {
      t -= (uint32_t)pulse.on + pulse.off;
      k++;
    }
    if (k >= pulse.n) pulse.n = 0;
    else if (t < pulse.on) in |= 1 << pulse.ch;
  }
  return in;
}

// Merkliste der Abtastungen, zwei Hälften: der Timer schreibt in eine, ausgewertet wird die andere
struct Sample { uint32_t first, last; uint16_t in, n; };
static const uint8_t SAMPLES = 32;
static Sample samples[2][SAMPLES];
static volatile uint8_t sampleCnt = 0, sampleBuf = 0;

static void IRAM_ATTR addSample(uint16_t in, uint32_t now) {
  Sample *s = samples[sampleBuf];
  const uint8_t c = sampleCnt;
  if (c && s[c - 1].in == in && s[c - 1].n < 0xFFFF) {
    s[c - 1].last = now;
    s[c - 1].n++;
  } else if (c < SAMPLES) {
    s[c].first = s[c].last = now;
    s[c].in = in;
    s[c].n = 1;
    sampleCnt = c + 1;
  }
}

static void evalSamples() {
  if (!sampleCnt) return;
  noInterrupts();
  const uint8_t buf = sampleBuf, cnt = sampleCnt;
  sampleBuf = buf ^ 1;
  sampleCnt = 0;
  interrupts();
  for (uint8_t k = 0; k < cnt; k++) {
    const Sample &s = samples[buf][k];
    for (uint16_t j = 0; j < s.n; j++)
      keys.step(s.in, s.n < 2 ? s.first : s.first + (uint32_t)((uint64_t)(s.last - s.first) * j / (s.n - 1)));
  }
}

// Die Verschlüsselung der Update-Prüfung rechnet bis zu 0,7 s ohne Pause, solange liest ein Hardware-Timer
static volatile bool isrOn = false;
static void IRAM_ATTR scanIsr() {
  const uint32_t now = millis();
  addSample(readInputs(now), now);
}
static void isrStart() {
  isrOn = true;
  timer1_attachInterrupt(scanIsr);
  timer1_enable(TIM_DIV16, TIM_EDGE, TIM_LOOP);
  timer1_write(50000);  // 10 ms
}
static void isrStop() {
  timer1_disable();
  timer1_detachInterrupt();
  isrOn = false;
}

static void scanInputs() {
  static uint32_t lastScan = 0;
  if (isrOn) isrStop();
  const uint32_t now = millis();
  if (now - lastScan >= 10) {
    lastScan = now;
    addSample(readInputs(now), now);
  }
  evalSamples();
}

// fn auf einem anderen Stapel ausführen
extern "C" void callOnStack(void (*fn)(), uint32_t sp);
__asm__(
    ".section .irom0.text\n"
    ".align 4\n"
    ".global callOnStack\n"
    ".type callOnStack, @function\n"
    "callOnStack:\n"
    "  addi a1, a1, -16\n"
    "  s32i a0, a1, 0\n"
    "  s32i a12, a1, 4\n"
    "  mov a12, a1\n"
    "  mov a1, a3\n"
    "  callx0 a2\n"
    "  mov a1, a12\n"
    "  l32i a12, a1, 4\n"
    "  l32i a0, a1, 0\n"
    "  addi a1, a1, 16\n"
    "  ret\n"
    ".size callOnStack, . - callOnStack\n"
    ".text\n");

static uint32_t checkInputAt = 0;
static void evalWhileChecking() {
  evalSamples();
  if (lastInputAt != checkInputAt) updAbort();
}

static uint32_t loopAt = 0;  // Beginn des letzten loop()-Durchlaufs

// Läuft bei jedem yield(), wenn loop() gerade wartet (WLAN-Suche, Broker nicht erreichbar, Update-Prüfung):
// Tasten bleiben aktiv
static bool whileWaiting() {
  if (updState != "checking") {
    if (millis() - loopAt < 20) return true;
    scanInputs();
    return true;
  }
  if (stack_thunk_get_refcnt()) {
    const uint32_t sp = (uint32_t)__builtin_frame_address(0);
    if (sp >= (uint32_t)stack_thunk_ptr && sp <= (uint32_t)stack_thunk_top) {
      if (isrOn) callOnStack(evalWhileChecking, ((uint32_t)stack_thunk_save - 32) & ~15UL);
      return true;
    }
  }
  if (!isrOn) {
    checkInputAt = lastInputAt;
    isrStart();
  }
  evalWhileChecking();
  return true;
}

// ---------------------------------------------------------------- MQTT-Ausgabe
static String availTopic() { return gBase + "/availability"; }
static String two(const char *kind, uint8_t i) { return String(kind) + "0" + String(i + 1); }

static void pub(const String &topic, const String &payload, bool retain = true) {
  if (topic.startsWith("homeassistant/") && topic.endsWith("/config") && payload.startsWith("{")) {
    const String p = "{\"availability_topic\":\"" + availTopic() + "\"," + payload.substring(1);
    if (!mqtt.publish(topic.c_str(), p.c_str(), retain)) Serial.printf("MQTT zu lang: %s (%u)\n", topic.c_str(), p.length());
    return;
  }
  mqtt.publish(topic.c_str(), payload.c_str(), retain);
}

static void publishOut(uint8_t i) {
  if (isSwitchLike(i)) pub(gBase + "/" + two("ch", i) + "/state", outOn[i] ? "ON" : "OFF");
}

static void publishIn(uint8_t i) {
  if (!inEnabled(i)) return;
  // Gekoppelte Eingänge schalten im Gerät und melden sich nicht, sonst würde HA dasselbe noch einmal auslösen.
  // Ausnahme „Taster mehrfach“: nur der einzelne Druck gehört dem Gerät, zum Halten braucht HA den Tastenzustand
  const bool report = !inLink(i) || inMulti(i);
  pub(gIn + "/" + two("ch", i) + "/state", keys.on[i] && report ? "ON" : "OFF");
}

static void publishEvents() {
  while (evCnt) {
    const Ev e = evq[evHead];
    evHead = (evHead + 1) % EV_MAX;
    evCnt--;
    String all;
    if (!strcmp(e.ev, "kombi")) {
      all = "{\"ch\":1,\"ch2\":2,\"event_type\":\"kombi\"}";
    } else {
      pub(gIn + "/" + two("ch", e.ch) + "/event/" + e.ev, String("{\"event_type\":\"") + e.ev + "\"}", false);
      all = String("{\"ch\":") + (e.ch + 1) + ",\"event_type\":\"" + e.ev + "\"}";
    }
    pub(gIn + "/event", all, false);
  }
}

static const char *PON_TEXT[] = {"Aus", "Ein", "Letzter Zustand"};
static const char *IN_TEXT[] = {"Aus", "Schalter", "-", "Taster", "Taster mehrfach"};

static void publishSettings() {
  pub(gBase + "/power_on/state", PON_TEXT[cfg.powerOn]);
  pub(gIn + "/hold/state", String(cfg.holdMs));
  for (uint8_t i = 0; i < NUM_CH; i++) pub(gBase + "/" + two("ch", i) + "/laufzeit/state", String(cfg.out[i].lz));
  for (uint8_t i = 0; i < NUM_CH; i++)
    if (isValve(i)) pub(gBase + "/" + two("ch", i) + "/max/state", String(vent.min[i]));
  for (uint8_t i = 0; i < NUM_IN; i++) {
    pub(gIn + "/" + two("ch", i) + "/link/state", inLink(i) ? "ON" : "OFF");
    pub(gIn + "/" + two("ch", i) + "/art/state", IN_TEXT[cfg.in[i].type]);
  }
}

static void publishMeas() {
  pub(gBase + "/meas/state", "{\"rssi\":" + String(WiFi.RSSI()) + "}");
  measPubAt = millis();
}

// ---------------------------------------------------------------- Discovery
// Alles in einem Gerät: Relais, beide Eingänge und die Angaben zum Modul. Eigener Name des Relais, sonst der des Geräts
static String devName() {
  const char *n = cfg.out[0].name;
  return strcmp(n, "Relais") || !cfg.gname[0] ? n : cfg.gname;
}
static const char *devRoom() { return cfg.out[0].room[0] ? cfg.out[0].room : cfg.groom; }
static String devInfo() {
  String s = "\"device\":{\"identifiers\":[\"" + gBase + "\"],\"name\":\"" + devName() + "\",\"model\":\"" + MODEL +
             "\",\"manufacturer\":\"xtreme house\",\"sw_version\":\"" FW_VERSION "\"";
  if (devRoom()[0]) s += String(",\"suggested_area\":\"") + devRoom() + "\"";
  return s + "}";
}
// Eine Entität anlegen (want) oder entfernen. body ohne Klammern, Kennung und Gerät
static void ent(const char *comp, const String &uid, bool want, const String &body, const String &dev) {
  const String topic = String("homeassistant/") + comp + "/" + uid + "/config";
  if (want) pub(topic, "{\"unique_id\":\"" + uid + "\"," + body + "," + dev + "}");
  else mqtt.publish(topic.c_str(), "", true);
}
static String sensorBody(const char *name, const char *key, const char *unit, const char *cls, const char *state, uint8_t digits,
                         bool diag) {
  String s = String("\"name\":\"") + name + "\",\"state_topic\":\"" + gBase + "/meas/state\",\"value_template\":\"{{ value_json." + key +
             " }}\",\"unit_of_measurement\":\"" + unit + "\",\"device_class\":\"" + cls + "\",\"state_class\":\"" + state +
             "\",\"suggested_display_precision\":" + digits;
  if (diag) s += ",\"entity_category\":\"diagnostic\"";
  return s;
}
static String topics(const String &base) { return "\"command_topic\":\"" + base + "/set\",\"state_topic\":\"" + base + "/state\""; }

static const char *compType(uint8_t g) {
  if (g == 0) return "light";
  if (g == 3) return "fan";
  if (g == 9) return "valve";
  if (g == 10) return "siren";
  if (g == G_SUMMER || g == G_TUER) return "lock";
  return "switch";
}

static void discOut(uint8_t i) {
  const String id = two("ch", i), uid = gBase + "_" + id, topic = gBase + "/" + id;
  const uint8_t g = cfg.out[i].gewerk;
  const String comp = compType(g);
  for (const char *t : {"switch", "light", "fan", "siren", "valve", "lock"})
    if (comp != t || !isSwitchLike(i)) ent(t, uid, false, "", "");
  if (isSwitchLike(i)) {
    String b = "\"name\":null," + topics(topic) + ",\"icon\":\"" + GEW_OUT[g].icon + "\",";
    if (comp == "valve") b += "\"payload_open\":\"ON\",\"payload_close\":\"OFF\",\"state_open\":\"ON\",\"state_closed\":\"OFF\"";
    else if (comp == "lock") b += "\"payload_unlock\":\"ON\",\"payload_lock\":\"OFF\",\"state_unlocked\":\"ON\",\"state_locked\":\"OFF\"";
    else b += "\"payload_on\":\"ON\",\"payload_off\":\"OFF\"";
    if (comp == "siren") b += ",\"command_template\":\"{{ value }}\",\"support_duration\":false,\"support_volume_set\":false";
    if (g == 4) b += ",\"device_class\":\"outlet\"";
    ent(comp.c_str(), uid, true, b, devInfo());
  }
  ent("number", uid + "_laufzeit", isTimed(i),
      "\"name\":\"Laufzeit\"," + topics(topic + "/laufzeit") +
          ",\"min\":100,\"max\":3600000,\"step\":1,\"unit_of_measurement\":\"ms\",\"mode\":\"box\",\"entity_category\":\"config\"",
      devInfo());
}

static void discVent(uint8_t i) {
  const String id = two("ch", i);
  ent("number", gBase + "_" + id + "_max", isValve(i),
      "\"name\":\"Maximale Öffnungszeit\",\"icon\":\"mdi:timer-lock-outline\"," + topics(gBase + "/" + id + "/max") + ",\"min\":1,\"max\":" + VENT_MAX_MIN +
          ",\"step\":1,\"unit_of_measurement\":\"min\",\"mode\":\"box\",\"entity_category\":\"config\"",
      devInfo());
}

static void discMain() {
  const String dev = devInfo();
  ent("sensor", gBase + "_rssi", true, sensorBody("WLAN-Signal", "rssi", "dBm", "signal_strength", "measurement", 0, true), dev);
  ent("switch", gBase + "_plan", true, "\"name\":\"Zeitschaltuhr\",\"icon\":\"mdi:calendar-clock\",\"entity_category\":\"config\"," + topics(gBase + "/plan_on"), dev);
  ent("sensor", gBase + "_plan_next", true, "\"name\":\"Nächste Schaltung\",\"icon\":\"mdi:clock-outline\",\"entity_category\":\"diagnostic\",\"state_topic\":\"" + gBase + "/plan_next/state\"", dev);
  ent("select", gBase + "_power_on", true, "\"name\":\"Einschaltverhalten\",\"icon\":\"mdi:power-settings\",\"entity_category\":\"config\",\"options\":[\"Aus\",\"Ein\",\"Letzter Zustand\"]," + topics(gBase + "/power_on"), dev);
}

static void discIn(uint8_t i) {
  const String id = two("ch", i), uid = gIn + "_" + id, topic = gIn + "/" + id, dev = devInfo();
  const String name = cfg.in[i].name;
  ent("binary_sensor", uid, inEnabled(i),
      "\"name\":\"" + name + "\",\"state_topic\":\"" + topic +
          "/state\",\"payload_on\":\"ON\",\"payload_off\":\"OFF\",\"icon\":\"" +
          (cfg.in[i].gewerk == G_DIMM ? "mdi:lightbulb-on" : GEW_OUT[cfg.in[i].gewerk].icon) + "\"",
      dev);
  static const char *ev[] = {"single", "double", "triple", "long"};
  static const char *label[] = {"Einzel", "Doppel", "Dreifach", "Lang"};
  for (uint8_t k = 0; k < 4; k++)
    ent("event", uid + "_" + ev[k], inTaster(i) && (k == 0 || inMulti(i)),
        "\"name\":\"" + name + " " + label[k] + "\",\"state_topic\":\"" + topic + "/event/" + ev[k] + "\",\"event_types\":[\"" + ev[k] +
            "\"],\"icon\":\"mdi:gesture-tap-button\"",
        dev);
  ent("switch", uid + "_link", true, "\"name\":\"" + name + " Gekoppelt\",\"icon\":\"mdi:link-variant\",\"entity_category\":\"config\"," + topics(topic + "/link"), dev);
  ent("select", uid + "_art", true,
      "\"name\":\"" + name + " Eingangsart\",\"icon\":\"mdi:gesture-tap-button\",\"entity_category\":\"config\",\"options\":[\"Aus\",\"Schalter\",\"Taster\",\"Taster mehrfach\"]," +
          topics(topic + "/art"),
      dev);
}

// Firmware-Stand für HA
static void publishFwState() {
  const String latest = updLatest.length() ? updLatest : String(FW_VERSION);
  pub(gBase + "/fw/state", String("{\"installed_version\":\"") + FW_VERSION + "\",\"latest_version\":\"" + latest +
                               "\",\"release_url\":\"https://github.com/" UPD_REPO "/releases\",\"ip\":\"" + WiFi.localIP().toString() + "\"}");
}
static void discFw() {
  ent("update", gBase + "_fw", true,
      "\"name\":\"Firmware\",\"state_topic\":\"" + gBase +
          "/fw/state\",\"value_template\":\"{{ dict(value_json.items()|rejectattr(0,'eq','ip'))|tojson }}\",\"entity_category\":\"config\",\"device_class\":\"firmware\"",
      devInfo());
  pub(xhIpDiscoveryTopic(gBase), xhIpDiscoveryPayload(gBase, devName(), MODEL, devRoom()));
  pub(xhRebootDiscoveryTopic(gBase), xhRebootDiscoveryPayload(gBase, devName(), MODEL, devRoom(), FW_VERSION));
}

// Ein Schritt je loop()-Durchlauf, damit Taster dabei nicht warten müssen
static void discoveryTick() {
  if (!pubStep || !mqtt.connected()) return;
  switch (pubStep++) {
    case 1: discFw(); break;
    case 2: discMain(); break;
    case 3: discOut(0); discVent(0); break;
    case 4:
      ent("number", gIn + "_hold", true, "\"name\":\"Taster Haltezeit\",\"icon\":\"mdi:timer-outline\",\"entity_category\":\"config\",\"min\":100,\"max\":5000,\"step\":50,\"unit_of_measurement\":\"ms\",\"mode\":\"box\"," + topics(gIn + "/hold"), devInfo());
      break;
    case 5: discIn(0); break;
    case 6: discIn(1); break;
    default:
      pubStep = 0;
      publishFwState();
      publishSettings();
      dirtyPlan = true;
      publishMeas();
      dirtyOut[0] = dirtyIn[0] = dirtyIn[1] = true;
      pub(availTopic(), "online");  // zuletzt, damit HA die Zustände schon kennt
  }
}

// ---------------------------------------------------------------- Zeitschaltuhr
// Passt die Schaltzeit zum Relais? Sonst bleibt sie gespeichert und wird übersprungen
static bool planFits(const XhSlot &s) { return s.act <= XP_ON && s.ch == 1 && isSwitchLike(0); }
static String planWhat(const XhSlot &s) { return s.act == XP_ON ? "An" : "Aus"; }
// Was sich planen lässt, für Weboberfläche und Home Assistant
static String planInfo() {
  String s = "\"max\":" + String(XH_PLAN_MAX) + ",\"ch\":[";
  if (isSwitchLike(0)) s += "{\"c\":1,\"n\":\"" + devName() + "\",\"a\":[\"on\",\"off\"]}";
  return s + "]";
}
static void publishPlan() {
  pub(gBase + "/plan/info", "{" + planInfo() + "}");
  pub(gBase + "/plan/state", xhPlanJson(plan));
  pub(gBase + "/plan_on/state", plan.on ? "ON" : "OFF");
}
static void setPlan(const XhPlan &p) {
  dirtyPlan = true;  // auch ohne Änderung melden, Home Assistant wartet auf die Bestätigung
  if (!memcmp(&plan, &p, sizeof(plan))) return;
  plan = p;
  EEPROM.put(PLAN_OFF, plan);
  EEPROM.commit();
}

// ---------------------------------------------------------------- Befehle
enum Op : uint8_t { OP_SET, OP_PON, OP_LINK, OP_ART, OP_HOLD, OP_LZCH, OP_VENT };
struct Cmd { Op op; uint8_t ch; long v; };

static void exec(const Cmd &c) {
  switch (c.op) {
    case OP_SET: switchCmd(c.ch, c.v); return;
    case OP_VENT:
      vent.min[c.ch] = clampU(c.v, 1, VENT_MAX_MIN);
      saveVent();
      dirtySet = true;
      return;
    default: break;
  }
  const Settings before = cfg;
  switch (c.op) {
    case OP_PON: cfg.powerOn = c.v; break;
    case OP_LINK: cfg.in[c.ch].link = c.v; dirtyIn[c.ch] = true; break;
    case OP_ART: cfg.in[c.ch].type = c.v; break;
    case OP_HOLD: cfg.holdMs = clampU(c.v, 100, 5000); break;
    case OP_LZCH: cfg.out[c.ch].lz = c.v; break;
    default: break;
  }
  sanitize(cfg);
  dirtySet = true;
  if (!memcmp(&before, &cfg, sizeof(cfg))) return;
  applyKeys();
  saveSettings();
  if (c.op == OP_ART) pubStep = 1;
}

// Eine fällige Schaltzeit
static void planFire(const XhSlot &s) {
  if (!planFits(s)) return;
  exec({OP_SET, 0, s.act == XP_ON});
}
static void planTick() {
  static uint32_t at = 0;
  static String shown;
  if (planNewPending) {
    planNewPending = false;
    setPlan(planNew);
  }
  const bool dirty = dirtyPlan && mqtt.connected() && !pubStep;
  if (!dirty && millis() - at < 1000) return;
  at = millis();
  const time_t now = time(nullptr);
  planClock.tick(plan, now, planFire);
  if (!mqtt.connected() || pubStep) return;
  if (dirty) {
    dirtyPlan = false;
    publishPlan();
  }
  const String next = xhPlanNextText(plan, now, planFits, planWhat);
  if (!dirty && next == shown) return;
  shown = next;
  pub(gBase + "/plan_next/state", next);
}

// Befehle aus der Weboberfläche: ausgeführt werden sie in loop()
static Cmd cmdq[8];
static volatile uint8_t cmdHead = 0, cmdCnt = 0;
static bool queueCmd(Op op, uint8_t ch = 0, long v = 0) {
  if (cmdCnt >= 8) return false;
  cmdq[(cmdHead + cmdCnt) % 8] = {op, ch, v};
  cmdCnt = cmdCnt + 1;
  return true;
}
static void runCmds() {
  while (cmdCnt) {
    const Cmd c = cmdq[cmdHead];
    cmdHead = (cmdHead + 1) % 8;
    cmdCnt = cmdCnt - 1;
    exec(c);
  }
}

static void scheduleRestart() {
  restartPending = true;
  restartAt = millis() + 1500;
}

static int indexOf(const char *const *list, uint8_t n, const String &s) {
  for (uint8_t k = 0; k < n; k++)
    if (s == list[k]) return k;
  return -1;
}

static void onMessage(char *topic, byte *payload, unsigned int len) {
  const String t(topic);
  String p;
  p.reserve(len);
  for (unsigned int k = 0; k < len; k++) p += (char)payload[k];
  if (t == xhRebootTopic(gBase)) {
    scheduleRestart();
    return;
  }
  const bool isIn = t.startsWith(gIn + "/");
  if (!t.endsWith("/set")) return;
  const String r = t.substring((isIn ? gIn : gBase).length() + 1, t.length() - 4);
  const bool isNum = p.length() && isDigit(p[0]);
  if (isIn) {
    if (r == "hold") {
      if (isNum) exec({OP_HOLD, 0, p.toInt()});
      return;
    }
    const int ch = r.substring(2, 4).toInt() - 1;
    if (!r.startsWith("ch") || ch < 0 || ch >= NUM_IN) return;
    if (r.endsWith("/link")) exec({OP_LINK, (uint8_t)ch, p == "ON"});
    else if (r.endsWith("/art")) {
      const int k = indexOf(IN_TEXT, 5, p);
      if (k >= 0) exec({OP_ART, (uint8_t)ch, k});
    }
    return;
  }
  if (r == "plan") {
    XhPlan np = plan;
    DynamicJsonDocument d(3072);
    if (!deserializeJson(d, p) && xhPlanParse(d.as<JsonObjectConst>(), np, NUM_CH)) setPlan(np);
    else dirtyPlan = true;  // abgelehnt: den gültigen Stand noch einmal melden
  } else if (r == "plan_on") {
    if (p != "ON" && p != "OFF") return;
    XhPlan np = plan;
    np.on = p == "ON";
    setPlan(np);
  } else if (r == "power_on") {
    const int k = indexOf(PON_TEXT, 3, p);
    if (k >= 0) exec({OP_PON, 0, k});
  } else if (r.startsWith("ch")) {
    const int ch = r.substring(2, 4).toInt() - 1;
    if (ch < 0 || ch >= NUM_CH) return;
    if (r.length() == 4 && (p == "ON" || p == "OFF")) exec({OP_SET, (uint8_t)ch, p == "ON"});
    else if (r.endsWith("/laufzeit") && isNum) exec({OP_LZCH, (uint8_t)ch, p.toInt()});
    else if (r.endsWith("/max") && isNum && p.toInt() > 0) exec({OP_VENT, (uint8_t)ch, p.toInt()});
  }
}

// ---------------------------------------------------------------- WLAN, MQTT, LED
static WifiJoin wifiJoin;

static void setupWifi() {
  wifiJoin.have[0] = net.ssid1[0];
  wifiJoin.have[1] = net.ssid2[0];
  wifiJoin.startScan = [] { WiFi.scanNetworks(true); };
  wifiJoin.scanCount = [] { return (int)WiFi.scanComplete(); };
  wifiJoin.endScan = [] { WiFi.scanDelete(); };
  wifiJoin.scanCell = [](int i, WifiCell &c) {
    const String ssid = WiFi.SSID(i);
    if (!ssid.length() || (ssid != net.ssid1 && ssid != net.ssid2)) return false;
    memcpy(c.bssid, WiFi.BSSID(i), 6);
    c.channel = WiFi.channel(i);
    c.rssi = WiFi.RSSI(i);
    c.net = ssid == net.ssid1 ? 0 : 1;
    return true;
  };
  wifiJoin.join = [](const WifiCell &c) {
    const char *pass = c.net ? net.pass2 : net.pass1;
    WiFi.begin(c.net ? net.ssid2 : net.ssid1, pass[0] ? pass : nullptr, c.channel, c.channel ? c.bssid : nullptr);
  };
  wifiJoin.failed = [] {
    const wl_status_t st = WiFi.status();
    return st == WL_CONNECT_FAILED || st == WL_WRONG_PASSWORD || st == WL_NO_SSID_AVAIL;
  };
}

static void wifiTick() {
  if (WiFi.status() == WL_CONNECTED) {
    wifiLostSince = 0;
    wifiJoin.connected(millis());
    if (apOn) {
      WiFi.softAPdisconnect(true);
      WiFi.mode(WIFI_STA);
      apOn = false;
    }
    return;
  }
  if (!wifiLostSince) wifiLostSince = max(1UL, millis());  // nie in der Zukunft, sonst öffnet das Setup-Netz sofort
  if (!apOn && (millis() - wifiLostSince > AP_AFTER_MS || (!net.ssid1[0] && !net.ssid2[0]))) {
    WiFi.mode(WIFI_AP_STA);
    WiFi.softAP(AP_SSID);  // offen, nur solange kein WLAN verbunden ist
    apOn = true;
  }
  if (!xhWifiScanBusy()) wifiJoin.tick(millis(), apOn ? 30000 : 5000);  // im Setup-Netz seltener, die Suche stört dessen Verbindung
}

static void mqttTick() {
  static uint32_t lastTry = 0;
  if (mqtt.connected() || WiFi.status() != WL_CONNECTED || !net.mqttHost[0]) return;
  if (millis() - lastTry < 5000) return;
  lastTry = millis();
  if (!mqtt.connect((gBase + "-fw").c_str(), net.mqttUser[0] ? net.mqttUser : nullptr, net.mqttPass[0] ? net.mqttPass : nullptr,
                    availTopic().c_str(), 0, true, "offline"))
    return;
  for (const String &b : {gBase, gIn}) {
    mqtt.subscribe((b + "/+/set").c_str());
    mqtt.subscribe((b + "/+/+/set").c_str());
  }
  pubStep = 1;
}

// Leuchtet nicht, wenn alles läuft. Schnell: kein WLAN, langsam: kein MQTT
static void ledTick() {
  bool on = false;
  if (WiFi.status() != WL_CONNECTED) on = (millis() / 150) & 1;
  else if (!mqtt.connected()) on = (millis() / 1000) & 1;
  digitalWrite(PIN_LED, on ? LOW : HIGH);
}

#include "web.h"

// ---------------------------------------------------------------- Setup / Loop
void setup() {
  for (uint8_t i = 0; i < NUM_CH; i++) {
    digitalWrite(PIN_RELAY[i], LOW);
    pinMode(PIN_RELAY[i], OUTPUT);
  }
  for (uint8_t i = 0; i < NUM_IN; i++) pinMode(PIN_INPUT[i], INPUT_PULLUP);
  digitalWrite(PIN_LED, HIGH);
  pinMode(PIN_LED, OUTPUT);

  EEPROM.begin(EEPROM_SIZE);
  loadAll();
  xhClockRestore(TZ_LOCAL, planClock.last);  // läuft nach einem Neustart auch ohne WLAN weiter
  char id[8];
  snprintf(id, sizeof(id), "%06x", ESP.getChipId());
  gBase = String("xhsm_") + id;
  gIn = gBase + "_in";
  loadLog();

  // Einschaltverhalten. Ventile, Impulse und Türöffner laufen nach einem Neustart nie von selbst los
  for (uint8_t i = 0; i < NUM_CH; i++) {
    if (!isSwitchLike(i) || isTimed(i) || isValve(i) || cfg.out[i].gewerk == G_TUER) continue;
    if (cfg.powerOn == PON_EIN || (cfg.powerOn == PON_LETZTER && ((recLast.relays >> i) & 1))) relayRaw(i, true);
  }

  valveTicker.attach_ms(250, valveGuard);

  if (bootCount() >= 5) {
    memset(net.ssid1, 0, sizeof(net.ssid1));
    memset(net.pass1, 0, sizeof(net.pass1));
    memset(net.ssid2, 0, sizeof(net.ssid2));
    memset(net.pass2, 0, sizeof(net.pass2));
    saveNet();
    uint32_t w = BOOT_OK;
    ESP.flashWrite(BOOT_ADDR + bootSlot * 4, &w, 4);
  }

  keys.edge = onEdge;
  keys.gesture = onGesture;
  keys.kombi = onKombi;
  applyKeys();
  delay(50);
  keys.init(readInputs(millis()));
  schedule_recurrent_function_us(whileWaiting, 10000);

  WiFi.persistent(false);
  WiFi.mode(WIFI_STA);
  xhHostBegin(cfg.gname, gBase.c_str());
  WiFi.setAutoReconnect(true);
  WiFi.setSleepMode(WIFI_NONE_SLEEP);  // schnelle Reaktion, wie bei den anderen Modulen mit Neutralleiter
  setupWifi();
  mqtt.setServer(net.mqttHost, net.mqttPort);
  mqtt.setBufferSize(1100);
  mqtt.setSocketTimeout(4);
  mqtt.setCallback(onMessage);
  setupWeb();
}

static void timeTick() {
  xhClockKeep(planClock.last);
  static bool started = false;
  if (started || WiFi.status() != WL_CONNECTED) return;
  started = true;
  static String gw;  // configTime merkt sich nur den Zeiger
  gw = WiFi.gatewayIP().toString();
  configTime(TZ_LOCAL, gw.c_str(), "pool.ntp.org");  // zuerst der Router
}

void loop() {
  loopAt = millis();
  scanInputs();
  runCmds();
  planTick();
  const uint32_t now = millis();
  for (uint8_t i = 0; i < NUM_CH; i++) {
    if (timedUntil[i] && (int32_t)(now - timedUntil[i]) >= 0) {
      timedUntil[i] = 0;
      relayRaw(i, false);
      logDirty = true;
    }
  }
  applyPending();
  ledTick();
  wifiTick();
  xhWifiScanTick(wifiJoin.state != WifiJoin::SCAN);
  timeTick();
  xhHostTick(cfg.gname, gBase.c_str());
  mqttTick();
  mqtt.loop();
  bootDone();

  static uint32_t fwAt = 0;
  saveLog();
  if (mqtt.connected()) {
    if (pubStep) {
      discoveryTick();
    } else {
      publishEvents();
      if (dirtyOut[0]) { dirtyOut[0] = false; publishOut(0); }
      for (uint8_t i = 0; i < NUM_IN; i++) {
        if (dirtyIn[i]) { dirtyIn[i] = false; publishIn(i); }
      }
      if (dirtySet) { dirtySet = false; publishSettings(); }
      if (now - measPubAt > 30000) publishMeas();
      if (now - fwAt > 60000) {
        fwAt = now;
        publishFwState();
        pub(availTopic(), "online");
      }
    }
  } else if (evCnt) {
    evCnt = 0;  // ohne Verbindung verfallen Tastendrücke, sonst kämen sie viel zu spät an
  }
  // Die Prüfung blockiert loop() einige Sekunden: nicht während eines Impulses oder kurz nach einem Druck
  if (!timedUntil[0] && now - lastInputAt > 10000) updateTick();
  // Kein Weg zurück ins WLAN: neu starten, aber nur solange nichts eingeschaltet ist
  const bool quiet = !digitalRead(PIN_RELAY[0]) && now - lastInputAt > 10000;
  if (!restartPending && xhWifiRescue(net.ssid1[0] || net.ssid2[0], quiet)) scheduleRestart();
  if (restartPending && (int32_t)(millis() - restartAt) >= 0) {
    saveLog();
    if (factoryPending) {
      for (int k = 0; k < EEPROM_SIZE; k++) EEPROM.write(k, 0xFF);
      EEPROM.commit();
      for (uint8_t k = 0; k < 3; k++) ESP.flashEraseSector(FS_PHYS_ADDR / SECTOR + k);
    }
    if (mqtt.connected()) pub(availTopic(), "offline");
    mqtt.disconnect();
    delay(50);
    ESP.restart();
  }
  delay(5);  // Prozessor kurz ruhen lassen, hält das kleine Gehäuse kühler
}
