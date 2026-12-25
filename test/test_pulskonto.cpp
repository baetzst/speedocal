// g++ -Wall -Wextra -Iinclude test/test_pulskonto.cpp -o /tmp/t && /tmp/t
#include <assert.h>
#include <initializer_list>
#include <math.h>
#include <stdio.h>
#include <vector>
#include "pulskonto.h"

static const uint32_t TICK = 50;

struct Lauf {
  Pulskonto k;
  int64_t now = 0;
  std::vector<int64_t> flanken;
  bool last = false;

  void bis(int64_t ende, int64_t periode, int64_t &naechster) {
    for (; now < ende; now += TICK) {
      while (periode && naechster <= now) {
        k.puls(naechster);
        naechster += periode;
      }
      bool p = k.tick(now, TICK);
      if (p != last) {
        flanken.push_back(now);
        last = p;
      }
    }
  }
};

static void fahrt(int32_t faktor, double hz) {
  Lauf l;
  l.k.faktor = faktor;
  int64_t periode = (int64_t)(1e6 / hz), next = 1000000;
  l.bis(1000000, 0, next);
  l.bis(3000000, periode, next);
  size_t a = l.flanken.size();
  l.bis(13000000, periode, next);
  double aus = (l.flanken.size() - a) / 2.0 / 10.0;
  assert(fabs(aus - hz * faktor / 1000.0) <= hz * faktor / 1000.0 * 0.005 + 0.2);

  // Anhalten: Ausgabe endet schnell
  int64_t halt = l.now;
  l.bis(halt + 5000000, 0, next);
  assert(l.flanken.back() - halt < 8 * periode + 100000);
  assert(!l.k.aktiv);

  // Wiederanfahren: erst ab dem zweiten Puls, ohne Altlasten
  size_t n = l.flanken.size();
  next = l.now;
  int64_t start = l.now;
  l.bis(start + periode, periode, next);
  assert(l.flanken.size() == n);
  // bei Faktor 0,1 und 2 Hz dauert eine Flanke 2,5 s
  l.bis(start + 3000000 + 10 * periode, periode, next);
  assert(l.flanken.size() > n);
}

int main() {
  const int32_t faktoren[] = {100, 200, 722, 838, 1000, 2408, 2796, 5000, 20000};
  const double frequenzen[] = {2, 10, 50, 190, 385, 1200, 3151};
  for (int32_t f : faktoren)
    for (double hz : frequenzen)
      if (hz * f / 1000.0 <= 5000) fahrt(f, hz);  // mehr als 5 kHz Ausgang kommt nicht vor

  // Ausrollen von 200 Hz bis zum Stillstand: es gehen keine Pulse verloren
  for (int32_t f : faktoren) {
    Pulskonto a;
    a.faktor = f;
    double hz = 200;
    int64_t next = 1000;
    for (int64_t t = 0; t < 80000000; t += TICK) {
      if (hz > 1 && next <= t) {
        a.puls(next);
        hz -= 3.0 / hz;
        if (hz > 1) next += (int64_t)(1e6 / hz);
      }
      a.tick(t, TICK);
    }
    assert(fabs(a.flankenAus / 2.0 - a.pulseEin * f / 1000.0) <= 2);
  }

  // Messung der Ausgangsfrequenz
  for (double hz : {0.7, 3.0, 100.0, 4000.0}) {
    Pulskonto a;
    Ausgangsmesser m;
    int64_t periode = (int64_t)(1e6 / hz), next = 1000;
    float gemessen = 0;
    for (int64_t t = 0; t < 20000000; t += TICK) {
      while (next <= t) {
        a.puls(next);
        next += periode;
      }
      a.tick(t, TICK);
      if (t % 1000000 == 0) gemessen = m.messen(a.flankenAus, a.letzteFlanke, t);
    }
    assert(fabs(gemessen - hz) <= hz * 0.02);
    for (int64_t t = 20000000; t < 26000000; t += TICK) {
      a.tick(t, TICK);
      if (t % 1000000 == 0) gemessen = m.messen(a.flankenAus, a.letzteFlanke, t);
    }
    assert(gemessen == 0);
  }

  // Stoerpulse unter 0,2 ms werden verworfen
  Pulskonto k;
  k.puls(1000);
  k.puls(1150);
  assert(k.pulseEin == 1);

  puts("pulskonto ok");
  return 0;
}
