// SPDX-License-Identifier: GPL-3.0-or-later
// Kernlogik ohne Hardwarezugriff, damit sie auch auf dem PC getestet werden kann.
//
// Jeder Eingangspuls bringt Guthaben in Hoehe des Faktors, jeder ausgegebene Flankenwechsel
// verbraucht 1000 Einheiten. Die Ausgabefrequenz folgt der gemessenen Periode; bleibt der
// naechste Puls aus, wird sie gleitend langsamer. So wird weder beim Anfahren noch beim
// Anhalten ein altes Tempo festgehalten, und die Pulszahl (Kilometerzaehler) bleibt erhalten.
#pragma once
#include <stdint.h>

#define PK_INLINE inline __attribute__((always_inline))

struct Pulskonto {
  static const int64_t MIN_PERIODE_US = 1000;     // kuerzere Abstaende sind Stoerungen
  static const int64_t TIMEOUT_US     = 2000000;  // danach gilt: Fahrzeug steht

  int32_t faktor   = 1000;   // Promille, 1000 = 1:1
  int64_t lastEdge = 0;
  int64_t periode  = 0;      // 0 = noch nicht gemessen
  bool    aktiv    = false;  // schon ein Puls gesehen?
  int32_t guthaben = 0;
  int64_t phase    = 0;
  bool    pegel    = false;  // Sollzustand des Ausgangs
  uint32_t pulseEin = 0;     // gezaehlte Eingangspulse
  uint32_t flankenAus = 0;   // ausgegebene Flankenwechsel (2 je Puls)

  // Flanke am Eingang
  PK_INLINE void puls(int64_t now) {
    int64_t dt = now - lastEdge;
    if (aktiv && dt < MIN_PERIODE_US) return;
    periode  = (aktiv && dt <= TIMEOUT_US) ? dt : 0;
    lastEdge = now;
    aktiv    = true;
    pulseEin++;
    int32_t max = 4 * faktor + 2000;
    guthaben += 2 * faktor;
    if (guthaben > max) guthaben = max;
  }

  // Regelmaessiger Takt; liefert den Sollzustand des Ausgangs
  PK_INLINE bool tick(int64_t now, uint32_t tickUs) {
    int64_t age = now - lastEdge;
    if (aktiv && age > TIMEOUT_US) {  // Stillstand: zuruecksetzen
      aktiv = false;
      periode = 0;
      guthaben = 0;
      phase = 0;                      // Pegel bleibt: keine zusaetzliche Flanke
    } else if (periode > 0) {
      int64_t grenze = (age > periode ? age : periode) * 1000;
      phase += (int64_t)2 * faktor * tickUs;
      if (phase >= grenze) {
        if (guthaben >= 1000) {
          pegel = !pegel;
          flankenAus++;
          guthaben -= 1000;
          phase -= grenze;
          if (phase > grenze) phase = 0;  // nach Tempowechsel nicht nachfeuern
        } else {
          phase = grenze;                 // warten, bis wieder Guthaben da ist
        }
      }
    }
    return pegel;
  }
};
