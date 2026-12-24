// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include <Arduino.h>

static const int POSITIONS = 4;
static const int32_t FAKTOR_MIN = 200;   // 0,2
static const int32_t FAKTOR_MAX = 5000;  // 5,0

struct Config {
  int32_t faktor[POSITIONS] = {2408, 2597, 2730, 2796};  // Promille je Schalterstellung
  String  name[POSITIONS]   = {"510 mm", "550 mm", "578 mm", "592 mm"};
  uint32_t wegzahl = 16676;  // Impulse/km des Tachos, nur fuer die km/h-Anzeige (0 = aus)
  String ssid;               // leer = nur eigener Access Point
  String wifiPass;
  String apPass = "speedocal";  // WPA2-Passwort des Access Points (mind. 8 Zeichen)
  String webPass;               // leer = kein Login
};

extern Config config;

void loadConfig();
void saveConfig();
void resetConfig();
