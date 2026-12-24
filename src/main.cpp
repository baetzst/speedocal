// SPDX-License-Identifier: GPL-3.0-or-later
// SpeedoCal: gleicht das Tachosignal eines PKW ab (ESP32-C3).
#include <Arduino.h>
#include "config.h"
#include "net.h"
#include "tachosignal.h"
#include "update.h"
#include "version.h"

void setup() {
  Serial.begin(115200);
  loadConfig();
  signalBegin();  // zuerst: der Tacho soll sofort laufen, unabhaengig vom WLAN
  Serial.println("SpeedoCal " FW_VERSION);
  networkBegin();
  updateBegin();
  webBegin();
}

void loop() {
  signalLoop();
  networkLoop();
  webLoop();
  updateLoop();
  delay(2);
}
