// SPDX-License-Identifier: GPL-3.0-or-later
// Im Auto laeuft der eigene Access Point. Ist ein WLAN eingetragen und erreichbar (z. B. in der
// Garage), verbindet sich der ESP dorthin; sonst oeffnet er nach 15 s den Access Point.
#include <DNSServer.h>
#include <ESPmDNS.h>
#include <WiFi.h>
#include "config.h"
#include "net.h"

static const IPAddress AP_IP(192, 168, 4, 1);
static DNSServer dns;  // Captive Portal: alle Namen zeigen auf den ESP
static bool apActive = false;
static uint32_t offlineSince = 0;
static char apName[24];

static void startAp() {
  // dauernde Verbindungsversuche wechseln den Funkkanal und stoeren den Access Point
  WiFi.setAutoReconnect(false);
  if (config.ssid.length()) WiFi.disconnect(false);
  WiFi.mode(config.ssid.length() ? WIFI_AP_STA : WIFI_AP);
  WiFi.softAPConfig(AP_IP, AP_IP, IPAddress(255, 255, 255, 0));
  apActive = WiFi.softAP(apName, config.apPass.length() >= 8 ? config.apPass.c_str() : nullptr);
  if (apActive) dns.start(53, "*", AP_IP);
  Serial.printf("Access Point %s, http://%s\n", apName, AP_IP.toString().c_str());
}

static void stopAp() {
  dns.stop();
  WiFi.softAPdisconnect(true);
  apActive = false;
  WiFi.setAutoReconnect(true);
}

void networkBegin() {
  snprintf(apName, sizeof(apName), "SpeedoCal-%04X", (unsigned)(ESP.getEfuseMac() >> 32) & 0xFFFF);
  Network.begin();
  WiFi.persistent(false);
  if (config.ssid.length()) {
    WiFi.mode(WIFI_STA);
    WiFi.setHostname("speedocal");
    WiFi.setAutoReconnect(true);
    WiFi.begin(config.ssid.c_str(), config.wifiPass.c_str());
  } else {
    startAp();
  }
  offlineSince = millis();
}

void networkLoop() {
  static uint32_t lastCheck = 0, lastRetry = 0;
  static bool mdnsStarted = false;
  if (apActive) dns.processNextRequest();
  if (millis() - lastCheck < 1000) return;
  lastCheck = millis();

  if (!mdnsStarted && (apActive || WiFi.status() == WL_CONNECTED) && MDNS.begin("speedocal")) {
    MDNS.addService("http", "tcp", 80);
    mdnsStarted = true;
  }
  if (WiFi.status() == WL_CONNECTED) {
    offlineSince = millis();
    if (apActive) stopAp();
  } else if (!apActive) {
    if (millis() - offlineSince > 15000) {
      startAp();
      lastRetry = millis();
    }
  } else if (config.ssid.length() && WiFi.softAPgetStationNum() == 0 && millis() - lastRetry > 60000) {
    // solange niemand am AP haengt, ab und zu das WLAN erneut versuchen
    lastRetry = millis();
    WiFi.begin(config.ssid.c_str(), config.wifiPass.c_str());
  }
}

String networkStatus() {
  if (WiFi.status() == WL_CONNECTED)
    return "WLAN " + WiFi.SSID() + ", " + WiFi.localIP().toString() + " (" + String(WiFi.RSSI()) + " dBm)";
  if (apActive) return String("Access Point ") + apName + ", " + AP_IP.toString();
  return "nicht verbunden";
}
