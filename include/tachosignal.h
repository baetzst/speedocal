// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include <stdint.h>

struct SignalStatus {
  int position;        // 0..3
  int32_t faktor;      // Promille
  float hzIn, hzOut;   // hzOut = Sollwert aus Eingang und Faktor
  float hzOutMess;     // tatsaechlich ausgegeben
  uint32_t pulseIn, pulseOut;
};

void signalBegin();
void signalLoop();          // Schalter abfragen
void signalApplyFactor();   // nach Aenderung der Einstellungen
SignalStatus signalStatus();
