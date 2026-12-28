// Web-API. Gleiche Adressen und Formate wie bei den anderen xtreme-house-Modulen.
// Handler laufen im Netzwerk-Kontext: Befehle und Speichern erledigt loop().
#pragma once

#define AUTH_OR_RETURN(req) if (!xhAuthOk(req, auth)) { xhAuthChallenge(req); return; }

template <typename T>
static String jsonStr(const T &doc) {
  String s;
  serializeJson(doc, s);
  return s;
}
static void sendOk(AsyncWebServerRequest *req) { req->send(200, "application/json", "{\"ok\":true}"); }
static void sendErr(AsyncWebServerRequest *req, int code, const char *err) {
  req->send(code, "application/json", String("{\"ok\":false,\"err\":\"") + err + "\"}");
}

// Die TLS-Verbindung der Update-Prüfung braucht fast den ganzen freien Speicher, solange kurz ablehnen
static bool busyChecking(AsyncWebServerRequest *req) {
  if (updState != "checking") return false;
  req->send(503, "application/json", "{\"ok\":false,\"busy\":true}");
  return true;
}

static void sendState(AsyncWebServerRequest *req) {
  AUTH_OR_RETURN(req);
  if (busyChecking(req)) return;
  DynamicJsonDocument d(3072);
  JsonObject sys = d.createNestedObject("sys");
  sys["v"] = FW_VERSION;
  sys["up"] = millis() / 1000;
  sys["heap"] = ESP.getFreeHeap();
  sys["sta"] = WiFi.status() == WL_CONNECTED;
  sys["ip"] = WiFi.localIP().toString();
  sys["ssid"] = WiFi.SSID();
  sys["rssi"] = WiFi.RSSI();
  sys["ap"] = apOn;
  sys["mqtt"] = mqtt.connected();
  sys["reset"] = ESP.getResetReason();
  sys["flash"] = ESP.getFlashChipRealSize() / 1024;
  const time_t t = time(nullptr);
  sys["time"] = t > 1700000000 ? (uint32_t)t : 0;
  JsonArray ch = d.createNestedArray("ch");
  for (uint8_t i = 0; i < NUM_CH; i++) {
    JsonObject o = ch.createNestedObject();
    o["n"] = cfg.out[i].name;
    o["t"] = cfg.out[i].type;
    o["g"] = cfg.out[i].gewerk;
    o["sum"] = isTimed(i);
    o["sw"] = isSwitchLike(i);
    o["on"] = outOn[i];
    if (outOn[i] && valveOpen[i]) {  // Sekunden bis zum Schließen
      const uint32_t el = millis() - valveSince[i], lim = valveLimitMs(i);
      o["left"] = el < lim ? (lim - el + 999) / 1000 : 0;
    }
  }
  JsonArray in = d.createNestedArray("in");
  for (uint8_t i = 0; i < NUM_IN; i++) {
    JsonObject o = in.createNestedObject();
    o["n"] = cfg.in[i].name;
    o["t"] = cfg.in[i].type;
    o["g"] = cfg.in[i].gewerk;
    o["en"] = inEnabled(i);
    o["l"] = inLink(i);
    o["on"] = keys.on[i];
  }
  req->send(200, "application/json", jsonStr(d));
}

static void configJson(JsonObject d, bool withNames) {
  if (withNames) {
    d["name"] = cfg.gname;
    d["groom"] = cfg.groom;
  }
  d["hold"] = cfg.holdMs;
  d["longRelease"] = cfg.longRelease == 1;
  d["pon"] = cfg.powerOn;
  JsonArray ch = d.createNestedArray("ch");
  for (uint8_t i = 0; i < NUM_CH; i++) {
    JsonObject o = ch.createNestedObject();
    o["t"] = cfg.out[i].type;
    o["n"] = cfg.out[i].name;
    o["g"] = cfg.out[i].gewerk;
    o["lz"] = cfg.out[i].lz;
    o["vm"] = vent.min[i];
    o["r"] = cfg.out[i].room;
  }
  JsonArray in = d.createNestedArray("in");
  for (uint8_t i = 0; i < NUM_IN; i++) {
    JsonObject o = in.createNestedObject();
    o["t"] = cfg.in[i].type;
    o["n"] = cfg.in[i].name;
    o["g"] = cfg.in[i].gewerk;
    o["r"] = cfg.in[i].room;
    o["l"] = cfg.in[i].link == 1;
  }
}

// Zeitschaltuhr: next = [Schaltzeit, Tage ab heute], wd = heutiger Wochentag (0 = Montag)
static void sendPlan(AsyncWebServerRequest *req) {
  AUTH_OR_RETURN(req);
  if (busyChecking(req)) return;
  const time_t now = time(nullptr);
  String s = xhPlanJson(plan);
  s.remove(s.length() - 1);
  s += "," + planInfo();
  if (now > 1700000000) {
    const int32_t lm = xhLocalMinute(now);
    uint8_t days = 0;
    const int i = xhPlanNext(plan, lm, days, planFits);
    s += ",\"time\":" + String((uint32_t)now) + ",\"wd\":" + String(xhWeekday(lm));
    if (i >= 0) s += ",\"next\":[" + String(i) + "," + String(days) + "]";
  }
  req->send(200, "application/json", s + "}");
}

static void sendConfig(AsyncWebServerRequest *req) {
  AUTH_OR_RETURN(req);
  if (busyChecking(req)) return;
  DynamicJsonDocument d(3072);
  d["id"] = gBase;
  configJson(d.as<JsonObject>(), true);
  JsonObject nw = d.createNestedObject("net");
  nw["ssid1"] = net.ssid1;
  nw["ssid2"] = net.ssid2;
  nw["host"] = net.mqttHost;
  nw["port"] = net.mqttPort;
  nw["user"] = net.mqttUser;
  nw["hasPass1"] = net.pass1[0] != 0;
  nw["hasPass2"] = net.pass2[0] != 0;
  nw["hasMqttPass"] = net.mqttPass[0] != 0;
  req->send(200, "application/json", jsonStr(d));
}

// Body-Puffer für POST mit JSON. Die Bibliothek gibt _tempObject mit free() frei, daher malloc/free
static void bodyCollect(AsyncWebServerRequest *req, uint8_t *data, size_t len, size_t index, size_t total) {
  if (total == 0 || total > 6144 || index + len > total) return;
  if (index == 0) {
    if (req->_tempObject) free(req->_tempObject);
    req->_tempObject = malloc(total + 1);
  }
  if (!req->_tempObject) return;
  memcpy((uint8_t *)req->_tempObject + index, data, len);
  if (index + len >= total) ((char *)req->_tempObject)[total] = 0;
}
static String takeBody(AsyncWebServerRequest *req) {
  String s = req->_tempObject ? String((char *)req->_tempObject) : String();
  if (req->_tempObject) free(req->_tempObject);
  req->_tempObject = nullptr;
  return s;
}

static void jsonName(JsonVariantConst v, char *dst, size_t n) {
  if (v.is<const char *>()) copyStr(dst, n, cleanName(v.as<const char *>()));
}

// Fehlende Felder bleiben unverändert
static void applyConfigJson(JsonObjectConst d) {
  cfgNew = cfg;
  ventNew = vent;
  Settings &s = cfgNew;
  jsonName(d["name"], s.gname, sizeof(s.gname));
  jsonName(d["groom"], s.groom, sizeof(s.groom));
  if (d.containsKey("hold")) s.holdMs = clampU(d["hold"].as<long>(), 100, 5000);
  if (d.containsKey("longRelease")) s.longRelease = d["longRelease"].as<bool>();
  if (d.containsKey("pon")) s.powerOn = clampU(d["pon"].as<long>(), 0, 2);
  uint8_t i = 0;
  for (JsonObjectConst o : d["ch"].as<JsonArrayConst>()) {
    if (i >= NUM_CH) break;
    if (o["vm"].is<float>()) ventNew.min[i] = clampU(o["vm"].as<int>(), 1, VENT_MAX_MIN);
    OutCfg &c = s.out[i++];
    if (o.containsKey("t")) c.type = clampU(o["t"].as<long>(), 0, 1);
    if (o.containsKey("g")) c.gewerk = clampU(o["g"].as<long>(), 0, NUM_GEW - 1);
    if (o.containsKey("lz")) c.lz = clampU(o["lz"].as<long>(), LZ_MIN_MS, LZ_MAX_MS);
    jsonName(o["n"], c.name, sizeof(c.name));
    jsonName(o["r"], c.room, sizeof(c.room));
  }
  i = 0;
  for (JsonObjectConst o : d["in"].as<JsonArrayConst>()) {
    if (i >= NUM_IN) break;
    InCfg &c = s.in[i++];
    if (o.containsKey("t")) c.type = clampU(o["t"].as<long>(), 0, 4);
    if (o.containsKey("g")) c.gewerk = clampU(o["g"].as<long>(), 0, NUM_GEW - 1);
    if (o.containsKey("l")) c.link = o["l"].as<bool>();
    jsonName(o["n"], c.name, sizeof(c.name));
    jsonName(o["r"], c.room, sizeof(c.room));
  }
  sanitize(s);
  cfgNewPending = true;
}

// Aus loop(): neue Einstellungen übernehmen. Ändert sich die Art des Ausgangs, vorher aus
static void applyPending() {
  if (!cfgNewPending) return;
  cfgNewPending = false;
  if (memcmp(&vent, &ventNew, sizeof(vent))) {
    vent = ventNew;
    saveVent();
    dirtySet = true;
  }
  if (!memcmp(&cfg, &cfgNew, sizeof(cfg))) return;
  bool outputs = false;
  for (uint8_t i = 0; i < NUM_CH; i++)
    outputs |= cfg.out[i].type != cfgNew.out[i].type || (cfg.out[i].gewerk != cfgNew.out[i].gewerk && (isTimed(i) || timedUntil[i] || valveOpen[i]));
  if (outputs) allOff();
  cfg = cfgNew;
  applyKeys();
  saveSettings();
  dirtySet = true;
  pubStep = 1;
}

static void applyConfig(AsyncWebServerRequest *req) {
  const String body = takeBody(req);
  AUTH_OR_RETURN(req);
  if (busyChecking(req)) return;
  DynamicJsonDocument d(3072);
  if (deserializeJson(d, body)) return sendErr(req, 400, "body");
  applyConfigJson(d.as<JsonObjectConst>());
  sendOk(req);
}

static void applyPlan(AsyncWebServerRequest *req) {
  String body = takeBody(req);
  AUTH_OR_RETURN(req);
  if (busyChecking(req)) return;
  DynamicJsonDocument d(3072);
  XhPlan p = planNewPending ? planNew : plan;
  if (deserializeJson(d, &body[0]) || !xhPlanParse(d.as<JsonObjectConst>(), p, NUM_CH)) return sendErr(req, 400, "plan");
  planNew = p;
  planNewPending = true;
  sendOk(req);
}

static void applyNetJson(JsonObjectConst d) {
  auto wifi = [&](const char *ks, const char *kp, char *ssid, char *pass) {
    if (d.containsKey(ks)) {
      const String s = d[ks].as<String>();
      if (s != String(ssid)) pass[0] = 0;  // neues WLAN ohne Passwort: altes nicht übernehmen
      copyStr(ssid, 33, s);
    }
    const String p = d[kp] | "";
    if (p.length()) copyStr(pass, 65, p);
  };
  wifi("ssid1", "pass1", net.ssid1, net.pass1);
  wifi("ssid2", "pass2", net.ssid2, net.pass2);
  if (d.containsKey("host")) copyStr(net.mqttHost, sizeof(net.mqttHost), d["host"].as<String>());
  if (d.containsKey("port")) {
    const int p = d["port"].as<int>();
    net.mqttPort = (p < 1 || p > 65535) ? 1883 : p;
  }
  if (d.containsKey("user")) copyStr(net.mqttUser, sizeof(net.mqttUser), d["user"].as<String>());
  const String mp = d["mqttPass"] | "";
  if (mp.length()) copyStr(net.mqttPass, sizeof(net.mqttPass), mp);
}

static void applyNetwork(AsyncWebServerRequest *req) {
  const String body = takeBody(req);
  AUTH_OR_RETURN(req);
  if (busyChecking(req)) return;
  DynamicJsonDocument d(1024);
  if (deserializeJson(d, body)) return sendErr(req, 400, "body");
  const NetCfg before = net;
  applyNetJson(d.as<JsonObjectConst>());
  saveNet();
  sendOk(req);
  if (memcmp(&before, &net, sizeof(net))) scheduleRestart();
}

static void applyPassword(AsyncWebServerRequest *req) {
  const String body = takeBody(req);
  AUTH_OR_RETURN(req);
  DynamicJsonDocument d(256);
  if (deserializeJson(d, body)) return sendErr(req, 400, "body");
  const String pw = d["pw"] | "";
  if (pw.length() == 0) {
    auth.enabled = 0;
  } else if (pw.length() < 8) {
    return sendErr(req, 400, "short");
  } else {
    if (os_get_random(auth.salt, sizeof(auth.salt)) != 0) return sendErr(req, 500, "rand");
    xhPwHash(pw, auth.salt, auth.hash);
    auth.enabled = 1;
  }
  EEPROM.put(AUTH_OFF, auth);
  EEPROM.commit();
  sendOk(req);
}

// ---------------------------------------------------------------- Export / Import
static void applyExport(AsyncWebServerRequest *req) {
  const String body = takeBody(req);
  AUTH_OR_RETURN(req);
  if (busyChecking(req)) return;
  DynamicJsonDocument in(512);
  if (deserializeJson(in, body)) return sendErr(req, 400, "body");
  const bool secrets = in["secrets"] | false;
  const String pass = in["pass"] | "";
  if (secrets && pass.length() < 8) return sendErr(req, 400, "pass");
  String plain;
  {
    DynamicJsonDocument d(3072);
    configJson(d.to<JsonObject>(), true);
    if (secrets) {
      JsonObject nw = d.createNestedObject("net");
      nw["ssid1"] = net.ssid1;
      nw["pass1"] = net.pass1;
      nw["ssid2"] = net.ssid2;
      nw["pass2"] = net.pass2;
      nw["host"] = net.mqttHost;
      nw["port"] = net.mqttPort;
      nw["user"] = net.mqttUser;
      nw["mqttPass"] = net.mqttPass;
    }
    plain = jsonStr(d);
  }
  plain.remove(plain.length() - 1);
  plain += ",\"plan\":" + xhPlanJson(plan) + "}";
  const String head = String("{\"format\":\"") + EXPORT_FORMAT + "\",\"version\":1,\"encrypted\":";
  if (!secrets) {
    req->send(200, "application/json", head + "false,\"config\":" + plain + "}");
    return;
  }
  String s, iv, dt, mc;
  if (!sealConfig(pass, (const uint8_t *)plain.c_str(), plain.length(), s, iv, dt, mc)) return sendErr(req, 500, "crypto");
  plain = String();
  req->send(200, "application/json",
            head + "true,\"kdf\":\"PBKDF2-HMAC-SHA256\",\"iter\":" + KDF_ITER + ",\"salt\":\"" + s + "\",\"iv\":\"" + iv +
                "\",\"data\":\"" + dt + "\",\"mac\":\"" + mc + "\"}");
}

static void applyImport(AsyncWebServerRequest *req) {
  String body = takeBody(req);
  AUTH_OR_RETURN(req);
  if (busyChecking(req)) return;
  DynamicJsonDocument d(4096);
  if (deserializeJson(d, &body[0]) || String(d["format"] | "") != EXPORT_FORMAT) return sendErr(req, 400, "format");
  DynamicJsonDocument pd(4608);
  JsonObjectConst root;
  if (d["encrypted"] | false) {
    const size_t cap = 3600;
    uint8_t *buf = (uint8_t *)malloc(cap);
    size_t len = 0;
    if (!buf || !openConfig(d["pass"] | "", d["salt"] | "", d["iv"] | "", d["data"] | "", d["mac"] | "", buf, cap, len)) {
      free(buf);
      return sendErr(req, 403, "pass");
    }
    body = String();  // Speicher frei machen, d wird ab hier nicht mehr gelesen
    const DeserializationError e = deserializeJson(pd, (const uint8_t *)buf, len);
    free(buf);
    if (e) return sendErr(req, 400, "data");
    root = pd.as<JsonObjectConst>();
  } else {
    root = d["config"].as<JsonObjectConst>();
  }
  if (root.isNull()) return sendErr(req, 400, "data");
  if (root.containsKey("plan")) {
    XhPlan p = plan;
    if (!xhPlanParse(root["plan"].as<JsonObjectConst>(), p, NUM_CH)) return sendErr(req, 400, "data");
    planNew = p;
    planNewPending = true;
  }
  applyConfigJson(root);
  bool restart = false;
  if (root.containsKey("net")) {
    const NetCfg before = net;
    applyNetJson(root["net"].as<JsonObjectConst>());
    restart = memcmp(&before, &net, sizeof(net)) != 0;
    if (restart) saveNet();
  }
  req->send(200, "application/json", restart ? "{\"ok\":true,\"restart\":true}" : "{\"ok\":true,\"restart\":false}");
  if (restart) scheduleRestart();
}

// ---------------------------------------------------------------- Routen
static long argInt(AsyncWebServerRequest *req, const char *name, long def) {
  return req->hasParam(name) ? req->getParam(name)->value().toInt() : def;
}
static String argStr(AsyncWebServerRequest *req, const char *name) {
  return req->hasParam(name) ? req->getParam(name)->value() : String();
}
static void queued(AsyncWebServerRequest *req, bool ok) {
  if (ok) sendOk(req);
  else sendErr(req, 503, "busy");
}

static void setupWeb() {
  server.on("/", HTTP_GET, [](AsyncWebServerRequest *req) {
    AUTH_OR_RETURN(req);
    // Die Seite liegt gepackt im Flash (tools/ui_gz.py), sonst wäre in 1 MB kein Platz für Updates
    AsyncWebServerResponse *res = req->beginResponse_P(200, "text/html; charset=utf-8", UI_GZ, sizeof(UI_GZ));
    res->addHeader("Content-Encoding", "gzip");
    req->send(res);
  });
  server.on("/api/state", HTTP_GET, sendState);
  server.on("/api/config", HTTP_GET, sendConfig);
  server.on("/api/wifi", HTTP_GET, [](AsyncWebServerRequest *req) {
    AUTH_OR_RETURN(req);
    if (busyChecking(req)) return;
    xhWifiScanSend(req);
  });
  server.on("/api/config", HTTP_POST, applyConfig, nullptr, bodyCollect);
  server.on("/api/plan", HTTP_GET, sendPlan);
  server.on("/api/plan", HTTP_POST, applyPlan, nullptr, bodyCollect);
  server.on("/api/network", HTTP_POST, applyNetwork, nullptr, bodyCollect);
  server.on("/api/password", HTTP_POST, applyPassword, nullptr, bodyCollect);
  server.on("/api/export", HTTP_POST, applyExport, nullptr, bodyCollect);
  server.on("/api/import", HTTP_POST, applyImport, nullptr, bodyCollect);
  server.on("/api/reboot", HTTP_POST, [](AsyncWebServerRequest *req) {
    AUTH_OR_RETURN(req);
    sendOk(req);
    scheduleRestart();
  });
  server.on("/api/factory", HTTP_POST, [](AsyncWebServerRequest *req) {
    AUTH_OR_RETURN(req);
    if (argStr(req, "ok") != "ja") return sendErr(req, 400, "confirm");
    sendOk(req);
    factoryPending = true;
    scheduleRestart();
  });
  server.on("/api/relay", HTTP_POST, [](AsyncWebServerRequest *req) {
    AUTH_OR_RETURN(req);
    const long ch = argInt(req, "ch", 0), v = argInt(req, "v", -1);
    if (ch < 1 || ch > NUM_CH || v < 0 || !isSwitchLike(ch - 1)) return sendErr(req, 400, "ch");
    queued(req, queueCmd(OP_SET, ch - 1, v ? 1 : 0));
  });
  // Testeingabe wie beim 16-Kanal-Eingang: v=1 gedrückt, v=0 losgelassen, v=x zurück auf den echten Eingang
  server.on("/api/input", HTTP_POST, [](AsyncWebServerRequest *req) {
    AUTH_OR_RETURN(req);
    const long ch = argInt(req, "ch", 0);
    const String v = argStr(req, "v");
    if (ch < 1 || ch > NUM_IN || !v.length()) return sendErr(req, 400, "ch");
    if (req->hasParam("n")) {  // Klickfolge: v = Beginn in ms, n = Anzahl, on/off = Zeiten in ms
      noInterrupts();
      pulse.ch = ch - 1;
      pulse.on = clampU(argInt(req, "on", 130), 10, 10000);
      pulse.off = clampU(argInt(req, "off", 100), 10, 10000);
      pulse.start = millis() + clampU(v.toInt(), 0, 60000);
      pulse.n = clampU(argInt(req, "n", 1), 1, 10);
      interrupts();
      return sendOk(req);
    }
    simVal[ch - 1] = v == "1";
    simSet[ch - 1] = v != "x";
    sendOk(req);
  });
  server.on("/api/update/check", HTTP_POST, [](AsyncWebServerRequest *req) {
    AUTH_OR_RETURN(req);
    updCheckReq = true;
    sendOk(req);
  });
  server.on("/api/update/info", HTTP_GET, [](AsyncWebServerRequest *req) {
    AUTH_OR_RETURN(req);
    req->send(200, "application/json",
              String("{\"cur\":\"") + FW_VERSION + "\",\"latest\":\"" + updLatest + "\",\"avail\":" + (updAvail ? "true" : "false") +
                  ",\"st\":\"" + updState + "\",\"url\":\"" + updUrl + "\",\"err\":\"" + updErr + "\"}");
  });
  xhUpdateRoute(server, [](AsyncWebServerRequest *req, bool antworten) {
    const bool ok = xhAuthOk(req, auth);
    if (!ok && antworten) xhAuthChallenge(req);
    return ok;
  }, scheduleRestart);
  server.onNotFound([](AsyncWebServerRequest *req) { req->send(404, "text/plain", "Not found"); });
  server.begin();
}
