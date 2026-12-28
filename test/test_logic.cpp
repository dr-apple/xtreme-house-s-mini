// Prüft die Tastenmuster am Rechner: c++ -std=c++17 -Wall -Wextra test/test_logic.cpp -o /tmp/t && /tmp/t
#include <cstdio>
#include <cstdlib>
#include <string>
#include <vector>
#include "../src/logic.h"

static int fails = 0, checks = 0;
#define CHECK(c) do { checks++; if (!(c)) { fails++; printf("FEHLER %s:%d: %s\n", __func__, __LINE__, #c); } } while (0)

// ---------------------------------------------------------------- Tasten
static std::vector<std::string> ev;
static std::string joined() { std::string s; for (auto &e : ev) s += (s.empty() ? "" : " ") + e; ev.clear(); return s; }
static Keys *gk;
static bool eatNext = false;
static void onEdge(uint8_t i, bool a) { ev.push_back((a ? "+" : "-") + std::to_string(i + 1)); if (a && eatNext) { eatNext = false; gk->consume(i); } }
static void onGesture(uint8_t i, const char *e) { ev.push_back(std::string(e) + std::to_string(i + 1)); }
static void onHeld(uint8_t i, bool s) { ev.push_back((s ? "halt" : "los") + std::to_string(i + 1)); }
static void onKombi(uint8_t, uint8_t) { ev.push_back("kombi"); }
struct KeyRig {
  Keys k; uint32_t t = 5000;
  KeyRig(bool taster, bool multi) { for (int i = 0; i < 2; i++) { k.taster[i] = taster; k.multi[i] = multi; } k.edge = onEdge; k.gesture = onGesture; k.held = onHeld; k.kombi = onKombi; gk = &k; ev.clear(); }
  void put(uint8_t in, uint32_t ms) { for (uint32_t x = 0; x < ms; x += 10) { k.step(in, t); t += 10; } }
  void clicks(uint8_t in, int n) { while (n--) { put(in, 120); put(0, 150); } put(0, 600); }
};

static void tasten() {
  { KeyRig r(true, true); r.clicks(1, 1); CHECK(joined() == "+1 -1 single1"); r.clicks(1, 2); CHECK(joined() == "+1 -1 +1 -1 double1"); r.clicks(2, 3); CHECK(joined() == "+2 -2 +2 -2 +2 -2 triple2"); }
  { KeyRig r(true, true); r.put(1, 1200); CHECK(joined() == "+1 halt1 long1"); r.put(0, 600); CHECK(joined() == "-1 los1"); }
  { KeyRig r(true, true); r.k.longRelease = true; r.put(1, 1200); CHECK(joined() == "+1 halt1"); r.put(0, 600); CHECK(joined() == "-1 los1 long1"); }
  { KeyRig r(true, false); r.put(1, 100); r.put(0, 60); CHECK(joined() == "+1 -1 single1"); }
  { KeyRig r(true, true); r.put(1, 100); r.put(3, 1500); r.put(2, 100); r.put(0, 800); CHECK(joined() == "+1 +2 kombi -1 -2"); }
  { KeyRig r(true, true); r.put(1, 500); r.put(3, 100); r.put(0, 800); CHECK(joined() == "+1 +2 -1 -2 single1 single2"); }
  { KeyRig r(false, false); r.put(1, 900); r.put(0, 900); CHECK(joined() == "+1 -1"); }
  { KeyRig r(true, true); r.put(1, 30); r.put(0, 100); CHECK(joined() == ""); }  // prellt
  { KeyRig r(true, true); eatNext = true; r.put(1, 1500); r.put(0, 800); CHECK(joined() == "+1 -1"); r.clicks(1, 1); CHECK(joined() == "+1 -1 single1"); }
  { KeyRig r(true, true); eatNext = true; r.put(1, 100); r.put(3, 100); r.put(0, 800); CHECK(joined() == "+1 +2 kombi -1 -2"); r.clicks(2, 1); CHECK(joined() == "+2 -2 single2"); }
  { KeyRig r(true, true); r.k.init(1); r.t = 5; r.put(3, 200); r.put(0, 800); CHECK(joined() == "+2 -1 -2 single2"); }
  { KeyRig r(true, true); r.k.init(1); r.put(1, 2000); CHECK(joined() == ""); r.put(0, 800); CHECK(joined() == "-1"); r.clicks(1, 1); CHECK(joined() == "+1 -1 single1"); }
  { KeyRig r(true, true); r.k.enabled[0] = false; r.clicks(1, 2); r.put(1, 1500); r.put(0, 500); CHECK(joined() == ""); }
}

int main() {
  tasten();
  printf("%d Prüfungen, %d Fehler\n", checks, fails);
  return fails ? 1 : 0;
}
