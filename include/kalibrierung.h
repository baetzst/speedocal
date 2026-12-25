// SPDX-License-Identifier: GPL-3.0-or-later
// Kalibrierfahrt: Geberpulse auf einer bekannten Strecke zaehlen und daraus den Faktor bestimmen.
// Ohne Hardwarezugriff, damit auf dem PC testbar.
#pragma once
#include <stdint.h>

static const uint32_t KALIB_MIN_PULSE = 100;  // darunter war es kein ernst gemeinter Lauf

enum class KalibErgebnis { OK, ZU_WENIG_PULSE, KEINE_KZAHL, AUSSERHALB };

// faktor = K-Zahl x Strecke / Pulse, als Promille (Strecke in m, K-Zahl in Impulse/km)
inline KalibErgebnis kalibFaktor(uint32_t pulse, uint32_t wegzahl, uint32_t strecke,
                                 int32_t min, int32_t max, int32_t &faktor) {
  if (!wegzahl) return KalibErgebnis::KEINE_KZAHL;
  if (pulse < KALIB_MIN_PULSE) return KalibErgebnis::ZU_WENIG_PULSE;
  uint64_t f = ((uint64_t)wegzahl * strecke + pulse / 2) / pulse;
  if (f < (uint64_t)min || f > (uint64_t)max) return KalibErgebnis::AUSSERHALB;
  faktor = (int32_t)f;
  return KalibErgebnis::OK;
}

// Ein Taster: kurz druecken = Start/Stopp (beim Loslassen), lang druecken = Abbruch.
// pulse ist der Zaehlerstand im Moment des Drueckens, damit die Haltedauer nichts verfaelscht.
struct Kalibriertaster {
  static const uint32_t ENTPRELLEN_MS = 30;
  static const uint32_t LANG_MS = 2000;
  enum Aktion { NICHTS, KURZ, LANG };

  bool erster = true, roh = false, gedrueckt = false, erledigt = true;
  uint32_t seit = 0, start = 0, pulse = 0;

  Aktion lesen(bool unten, uint32_t ms, uint32_t pulseJetzt) {
    if (erster) {  // ein beim Einschalten gehaltener Taster zaehlt nicht
      erster = false;
      roh = gedrueckt = unten;
    }
    if (unten != roh) {
      roh = unten;
      seit = ms;
    }
    if (roh != gedrueckt && ms - seit >= ENTPRELLEN_MS) {
      gedrueckt = roh;
      if (gedrueckt) {
        start = ms;
        pulse = pulseJetzt;
        erledigt = false;
      } else if (!erledigt) {
        erledigt = true;
        return KURZ;
      }
    }
    if (gedrueckt && !erledigt && ms - start >= LANG_MS) {
      erledigt = true;
      return LANG;
    }
    return NICHTS;
  }
};
