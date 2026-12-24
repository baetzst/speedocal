// g++ -Wall -Wextra -Iinclude test/test_pulskonto.cpp -o /tmp/t && /tmp/t
#include <assert.h>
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
      if (periode && now >= naechster) {
        k.puls(now);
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
  l.bis(start + 1000000 + 4 * periode, periode, next);
  assert(l.flanken.size() > n);
}

int main() {
  const int32_t faktoren[] = {200, 722, 838, 1000, 2408, 2796, 5000};
  const double frequenzen[] = {2, 10, 50, 190, 385};
  for (int32_t f : faktoren)
    for (double hz : frequenzen) fahrt(f, hz);

  // Stoerpulse unter 1 ms werden verworfen
  Pulskonto k;
  k.puls(1000);
  k.puls(1500);
  assert(k.pulseEin == 1);

  puts("pulskonto ok");
  return 0;
}
