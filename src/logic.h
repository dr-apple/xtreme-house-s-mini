// Tastenmuster ohne Hardware. Frei von Arduino-Aufrufen, damit sie am Rechner testbar sind (test/).
#pragma once
#include <stdint.h>

// ---------------------------------------------------------------- Tastenmuster (wie beim 16-Kanal-Eingang)
static const uint8_t NUM_IN = 2;
static const uint32_t GESTURE_GAP_MS = 400;  // Pause, nach der ein Muster abgeschlossen ist
static const uint32_t KOMBI_WINDOW_MS = 300;

struct Keys {
  // Je Eingang: Taster (sonst Schalter) und mehrere Gesten
  bool taster[NUM_IN] = {false, false};
  bool multi[NUM_IN] = {false, false};
  bool enabled[NUM_IN] = {true, true};
  uint16_t holdMs = 800;
  bool longRelease = false;
  bool on[NUM_IN] = {false, false};  // entprellter Zustand

  void (*edge)(uint8_t i, bool active) = nullptr;
  void (*gesture)(uint8_t i, const char *ev) = nullptr;
  void (*held)(uint8_t i, bool start) = nullptr;  // Haltezeit erreicht bzw. danach losgelassen
  void (*kombi)(uint8_t a, uint8_t b) = nullptr;

  // Beim Start den vorhandenen Pegel übernehmen: ein eingeschalteter Schalter ist kein Tastendruck
  void init(uint8_t in) {
    for (uint8_t i = 0; i < NUM_IN; i++) {
      on[i] = (in >> i) & 1;
      consumed[i] = paired[i] = on[i];
      cnt[i] = clicks[i] = 0;
      holding[i] = false;
    }
  }
  // Diesen Druck nicht weiter auswerten (hat schon etwas ausgelöst)
  void consume(uint8_t i) {
    consumed[i] = true;
    clicks[i] = 0;
  }

  // Alle 10 ms mit dem gelesenen Pegel aufrufen. 5 gleiche Werte hintereinander gelten als stabil
  void step(uint8_t in, uint32_t now) {
    for (uint8_t i = 0; i < NUM_IN; i++) {
      const bool active = (in >> i) & 1;
      if (active != on[i]) {
        if (++cnt[i] >= 5) {
          cnt[i] = 0;
          on[i] = active;
          if (active) press(i, now);
          else release(i, now);
        }
      } else {
        cnt[i] = 0;
      }
      if (!enabled[i] || !taster[i] || !multi[i] || consumed[i]) continue;
      if (on[i] && !holding[i] && now - pressAt[i] >= holdMs) {
        holding[i] = true;
        clicks[i] = 0;
        if (held) held(i, true);
        if (!longRelease) gesture(i, "long");
      }
      if (!on[i] && clicks[i] && now - releaseAt[i] >= GESTURE_GAP_MS) {
        const uint8_t c = clicks[i];
        clicks[i] = 0;
        gesture(i, c == 1 ? "single" : (c == 2 ? "double" : "triple"));
      }
    }
  }

 private:
  uint8_t cnt[NUM_IN] = {0, 0}, clicks[NUM_IN] = {0, 0};
  uint32_t pressAt[NUM_IN] = {0, 0}, releaseAt[NUM_IN] = {0, 0};
  bool holding[NUM_IN] = {false, false}, consumed[NUM_IN] = {false, false};
  bool paired[NUM_IN] = {false, false};  // Druck gehört schon zu einer Kombi

  void press(uint8_t i, uint32_t now) {
    pressAt[i] = now;
    holding[i] = false;
    consumed[i] = paired[i] = false;
    if (enabled[i]) edge(i, true);
    if (!enabled[i] || !taster[i] || consumed[i]) return;
    const uint8_t j = i ^ 1;
    if (on[j] && enabled[j] && taster[j] && !paired[j] && !holding[j] && now - pressAt[j] <= KOMBI_WINDOW_MS) {
      paired[i] = paired[j] = true;
      consume(i);
      consume(j);
      kombi(0, 1);
    }
  }
  void release(uint8_t i, uint32_t now) {
    releaseAt[i] = now;
    if (enabled[i]) edge(i, false);
    if (holding[i]) {
      holding[i] = false;
      clicks[i] = 0;
      if (held) held(i, false);
      if (longRelease && !consumed[i]) gesture(i, "long");
    } else if (enabled[i] && taster[i] && !consumed[i]) {
      if (multi[i]) clicks[i]++;
      else gesture(i, "single");
    }
    consumed[i] = false;
  }
};
