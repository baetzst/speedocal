// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include <Arduino.h>

static const int POSITIONS = 4;
static const int32_t FAKTOR_MIN = 100;    // 0,1
static const int32_t FAKTOR_MAX = 20000;  // 20,0
static const uint32_t STRECKE_MIN = 50;     // Kalibrierfahrt in m
static const uint32_t STRECKE_MAX = 20000;

struct Config {
  int32_t faktor[POSITIONS] = {2408, 2597, 2730, 2796};  // Promille je Schalterstellung
  String  name[POSITIONS]   = {"510 mm", "550 mm", "578 mm", "592 mm"};
  uint32_t wegzahl = 16676;  // K-Zahl: Impulse/km des Tachos (Faktorrechner und km/h-Anzeige, 0 = aus)
  uint32_t strecke = 500;    // Strecke der Kalibrierfahrt in m
  // nur fuer den Faktorrechner im Webinterface
  float umfang[POSITIONS] = {1.6014f, 1.7270f, 1.8149f, 1.8589f};  // Abrollumfang in m
  float achse = 5.28f;       // EndUebersetzung
  float impulse = 2.1f;      // Impulse je Umdrehung der Kardanwelle
  String ssid;               // leer = nur eigener Access Point
  String wifiPass;
  String apPass = "speedocal";  // WPA2-Passwort des Access Points (mind. 8 Zeichen)
  String webPass;               // leer = kein Login
  bool betaUpdates = true;      // auch Testversionen anbieten (solange es nur Betas gibt)
};

extern Config config;

void loadConfig();
void saveConfig();
void resetConfig();
