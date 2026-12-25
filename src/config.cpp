// SPDX-License-Identifier: GPL-3.0-or-later
#include <Preferences.h>
#include "config.h"

Config config;

void loadConfig() {
  Config def;
  Preferences prefs;
  prefs.begin("speedocal", false);
  for (int i = 0; i < POSITIONS; i++) {
    int32_t f = prefs.getInt((String("f") + i).c_str(), def.faktor[i]);
    config.faktor[i] = (f >= FAKTOR_MIN && f <= FAKTOR_MAX) ? f : def.faktor[i];
    config.name[i] = prefs.getString((String("n") + i).c_str(), def.name[i]);
    config.umfang[i] = prefs.getFloat((String("u") + i).c_str(), def.umfang[i]);
  }
  config.achse    = prefs.getFloat("achse", def.achse);
  config.impulse  = prefs.getFloat("impulse", def.impulse);
  config.wegzahl  = prefs.getUInt("wegzahl", def.wegzahl);
  uint32_t strecke = prefs.getUInt("strecke", def.strecke);
  config.strecke  = (strecke >= STRECKE_MIN && strecke <= STRECKE_MAX) ? strecke : def.strecke;
  config.ssid     = prefs.getString("ssid", "");
  config.wifiPass = prefs.getString("wifipass", "");
  config.apPass   = prefs.getString("appass", def.apPass);
  config.webPass  = prefs.getString("webpass", "");
  config.betaUpdates = prefs.getBool("beta", def.betaUpdates);
  prefs.end();
}

void saveConfig() {
  Preferences prefs;
  prefs.begin("speedocal", false);
  for (int i = 0; i < POSITIONS; i++) {
    prefs.putInt((String("f") + i).c_str(), config.faktor[i]);
    prefs.putString((String("n") + i).c_str(), config.name[i]);
    prefs.putFloat((String("u") + i).c_str(), config.umfang[i]);
  }
  prefs.putFloat("achse", config.achse);
  prefs.putFloat("impulse", config.impulse);
  prefs.putUInt("wegzahl", config.wegzahl);
  prefs.putUInt("strecke", config.strecke);
  prefs.putString("ssid", config.ssid);
  prefs.putString("wifipass", config.wifiPass);
  prefs.putString("appass", config.apPass);
  prefs.putString("webpass", config.webPass);
  prefs.putBool("beta", config.betaUpdates);
  prefs.end();
}

void resetConfig() {
  Preferences prefs;
  prefs.begin("speedocal", false);
  prefs.clear();
  prefs.end();
}
