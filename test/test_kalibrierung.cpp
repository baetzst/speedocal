// g++ -Wall -Wextra -Iinclude test/test_kalibrierung.cpp -o /tmp/t && /tmp/t
#include <assert.h>
#include <stdio.h>
#include "kalibrierung.h"

int main() {
  int32_t f = 0;
  // 500 m mit 3462 Pulsen an einem Tacho mit 16676 Impulsen/km
  assert(kalibFaktor(3462, 16676, 500, 100, 20000, f) == KalibErgebnis::OK && f == 2408);
  // grosse Werte laufen nicht ueber
  assert(kalibFaktor(500000, 100000, 20000, 100, 20000, f) == KalibErgebnis::OK && f == 4000);
  f = 1234;
  assert(kalibFaktor(99, 16676, 500, 100, 20000, f) == KalibErgebnis::ZU_WENIG_PULSE);
  assert(kalibFaktor(3462, 0, 500, 100, 20000, f) == KalibErgebnis::KEINE_KZAHL);
  assert(kalibFaktor(100, 50000, 500, 100, 20000, f) == KalibErgebnis::AUSSERHALB);
  assert(f == 1234);

  typedef Kalibriertaster T;
  auto lauf = [](T &t, bool unten, uint32_t von, uint32_t bis, uint32_t pulse, int &kurz, int &lang) {
    for (uint32_t ms = von; ms < bis; ms += 2) {
      T::Aktion a = t.lesen(unten, ms, pulse);
      kurz += a == T::KURZ;
      lang += a == T::LANG;
    }
  };
  {  // kurzer Druck: genau einmal, mit dem Zaehlerstand vom Druecken
    T t;
    int k = 0, l = 0;
    lauf(t, false, 0, 1000, 0, k, l);
    lauf(t, true, 1000, 1100, 42, k, l);
    lauf(t, true, 1100, 1500, 99, k, l);
    assert(k == 0 && l == 0);
    lauf(t, false, 1500, 2000, 120, k, l);
    assert(k == 1 && l == 0 && t.pulse == 42);
  }
  {  // langer Druck: nur Abbruch, auch beim Loslassen kein kurzer
    T t;
    int k = 0, l = 0;
    lauf(t, false, 0, 100, 0, k, l);
    lauf(t, true, 100, 5000, 0, k, l);
    lauf(t, false, 5000, 6000, 0, k, l);
    assert(k == 0 && l == 1);
  }
  {  // Prellen und beim Einschalten gehaltener Taster zaehlen nicht
    T t;
    int k = 0, l = 0;
    lauf(t, true, 0, 10, 0, k, l);
    lauf(t, false, 10, 500, 0, k, l);
    assert(k == 0 && l == 0);
    T u;
    lauf(u, true, 0, 500, 0, k, l);
    lauf(u, false, 500, 1000, 0, k, l);
    assert(k == 0 && l == 0);
  }
  puts("kalibrierung ok");
  return 0;
}
