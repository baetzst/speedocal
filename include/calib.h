// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include <Arduino.h>

void calibBegin();
void calibLoop();    // Taster und LED
void calibStart();
void calibStop();    // Faktor berechnen und speichern
void calibCancel();
bool calibRunning();
String calibText();  // Zustand bzw. letztes Ergebnis fuer das Webinterface
