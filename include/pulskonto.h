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
  static const int64_t MIN_PERIODE_US = 200;      // kuerzere Abstaende sind Stoerungen (max. 5 kHz)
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
  int64_t letzteFlanke = 0;  // Zeitpunkt des letzten Flankenwechsels am Ausgang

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
          letzteFlanke = now;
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

// Misst die tatsaechlich ausgegebene Frequenz aus Anzahl und Zeitpunkt der Flanken.
// Etwa einmal pro Sekunde aufrufen.
struct Ausgangsmesser {
  uint32_t flanken = 0;  // Stand beim letzten Aufruf mit neuen Flanken
  int64_t  zeit    = 0;  // Zeitpunkt der letzten davon, 0 = noch keine
  float    hz      = 0;

  float messen(uint32_t flankenAus, int64_t letzteFlanke, int64_t now) {
    if (flankenAus != flanken) {
      // nach laengerem Stillstand erst ab dem zweiten Aufruf wieder gueltig
      bool gueltig = zeit > 0 && letzteFlanke > zeit && letzteFlanke - zeit <= 3000000;
      hz = gueltig ? (flankenAus - flanken) * 0.5e6f / (letzteFlanke - zeit) : 0;
      flanken = flankenAus;
      zeit = letzteFlanke;
    } else if (now - zeit > 2000000) {
      hz = 0;
    } else if (now > zeit) {
      float hoechstens = 0.5e6f / (now - zeit);  // seit der letzten Flanke kam keine neue
      if (hz > hoechstens) hz = hoechstens;
    }
    return hz;
  }
};
