// SPDX-License-Identifier: GPL-3.0-or-later
// Firmware-Update von GitHub, nach SMA-yasdi-ESP (dort LGPL-2.1-or-later): sucht die neueste
// Version und installiert sie auf Knopfdruck. Braucht ein WLAN mit Internet. Pruefung und
// Download laufen in einem eigenen Task, die Verbindung ist verschluesselt und geprueft.
#include <ArduinoJson.h>
#include <HTTPClient.h>
#include <HTTPUpdate.h>
#include <NetworkClientSecure.h>
#include <WiFi.h>
#include <time.h>
#include "config.h"
#include "tachosignal.h"
#include "update.h"
#include "version.h"
#include "versioncmp.h"

// kleine Versionsdatei im Branch "updates", von .github/workflows/release.yml gepflegt
static const char *INDEX_URL = "https://raw.githubusercontent.com/baetzst/speedocal/updates/latest.json";
static const char *DOWNLOAD_URL = "https://github.com/baetzst/speedocal/releases/download/";
static const char *ASSET_NAME = "firmware-esp32c3.bin";

enum { IDLE = 0, CHECKING = 1, INSTALLING = 2 };

static SemaphoreHandle_t mtx;
static volatile int state = IDLE;
static volatile int progress = 0;
static bool checked = false, available = false;
static String latest, assetUrl, pageUrl, errorText;

struct Lock {
  Lock() { xSemaphoreTake(mtx, portMAX_DELAY); }
  ~Lock() { xSemaphoreGive(mtx); }
};

static bool online() { return WiFi.status() == WL_CONNECTED; }

static void waitForTime() {
  // ohne richtige Uhrzeit schlaegt die Zertifikatspruefung fehl
  for (int i = 0; i < 30 && time(nullptr) < 1700000000; i++) vTaskDelay(pdMS_TO_TICKS(500));
}

static bool checkIndex(String &err, String &tag, String &page) {
  NetworkClientSecure client;
  client.useBuiltinCACertBundle();
  HTTPClient http;
  http.setConnectTimeout(10000);
  http.setTimeout(10000);
  http.setUserAgent("SpeedoCal/" FW_VERSION);
  if (!http.begin(client, INDEX_URL)) {
    err = "Verbindung nicht m\xC3\xB6glich";
    return false;
  }
  int code = http.GET();
  if (code != 200) {
    if (code > 0) err = "Versionsdatei: HTTP " + String(code);
    else if (time(nullptr) < 1700000000) err = "Keine Uhrzeit (NTP nicht erreichbar)";
    else err = "GitHub nicht erreichbar: " + HTTPClient::errorToString(code);
    http.end();
    return false;
  }
  String body = http.getString();
  http.end();
  JsonDocument doc;
  if (body.length() > 2048 || deserializeJson(doc, body)) {
    err = "Versionsdatei nicht lesbar";
    return false;
  }
  JsonObject o = doc[config.betaUpdates ? "beta" : "stable"];
  tag = o["tag"] | "";
  page = o["page"] | "";
  if (!tag.length()) {
    err = config.betaUpdates ? "Noch keine Version ver\xC3\xB6" "ffentlicht" : "Noch keine stabile Version ver\xC3\xB6" "ffentlicht";
    return false;
  }
  if (!parseVersion(tag.c_str()).valid) {
    err = "Versionsdatei ohne g\xC3\xBCltige Version";
    return false;
  }
  return true;
}

static void doCheck() {
  waitForTime();
  String err, tag, page;
  bool ok = checkIndex(err, tag, page);
  Lock l;
  errorText = err;
  if (ok) {
    assetUrl = String(DOWNLOAD_URL) + tag + "/" + ASSET_NAME;
    latest = tag.startsWith("v") ? tag.substring(1) : tag;
    pageUrl = page;
    available = compareVersion(parseVersion(latest.c_str()), parseVersion(FW_VERSION)) > 0;
    checked = true;
  } else {
    checked = false;
    available = false;
    latest = "";
  }
  state = IDLE;
}

static void doInstall() {
  String url;
  {
    Lock l;
    url = assetUrl;
    errorText = "";
    progress = 0;
  }
  waitForTime();
  NetworkClientSecure client;
  client.useBuiltinCACertBundle();
  httpUpdate.rebootOnUpdate(false);
  httpUpdate.setFollowRedirects(HTTPC_FORCE_FOLLOW_REDIRECTS);
  httpUpdate.onProgress([](int cur, int total) { progress = total > 0 ? (int)((int64_t)cur * 100 / total) : 0; });
  Serial.println("Update: lade " + url);
  if (httpUpdate.update(client, url) == HTTP_UPDATE_OK) {
    vTaskDelay(pdMS_TO_TICKS(1500));
    ESP.restart();
  }
  Lock l;
  errorText = "Update fehlgeschlagen: " + httpUpdate.getLastErrorString();
  state = IDLE;
}

static void task(void *arg) {
  if ((intptr_t)arg == INSTALLING) doInstall();
  else doCheck();
  vTaskDelete(nullptr);
}

static void start(int mode) {
  if (state != IDLE) return;
  state = mode;
  if (xTaskCreate(task, "update", 16384, (void *)(intptr_t)mode, 1, nullptr) != pdPASS) state = IDLE;
}

static void setError(const char *text) {
  Lock l;
  errorText = text;
}

void updateBegin() {
  mtx = xSemaphoreCreateMutex();
  configTime(0, 0, "pool.ntp.org", "time.google.com");
}

// eine Minute nach dem Verbinden zum ersten Mal pruefen, danach einmal am Tag
void updateLoop() {
  static bool armed = false;
  static uint32_t nextAuto = 0;
  if (!online()) {
    armed = false;
    return;
  }
  uint32_t now = millis();
  if (!armed) {
    armed = true;
    nextAuto = now + 60000;
  }
  if (state == IDLE && (int32_t)(now - nextAuto) >= 0) {
    nextAuto = now + 24UL * 3600 * 1000;
    start(CHECKING);
  }
}

void updateCheckNow() {
  if (!online()) setError("Kein WLAN mit Internet verbunden (unter Einstellungen eintragen)");
  else start(CHECKING);
}

void updateInstall() {
  bool ok;
  {
    Lock l;
    ok = available;
  }
  if (!ok) return;
  if (!online()) setError("Kein WLAN mit Internet verbunden");
  else if (signalStatus().hzIn > 0) setError("Nur im Stand m\xC3\xB6glich: es kommt ein Tachosignal an");
  else start(INSTALLING);
}

bool updateAvailable() {
  Lock l;
  return available;
}

static String jsonStr(const String &in) {
  String o = "\"";
  for (size_t i = 0; i < in.length(); i++) {
    char c = in[i];
    if (c == '"' || c == '\\') o += '\\';
    if ((uint8_t)c >= 0x20) o += c;
  }
  return o + "\"";
}

String updateJson() {
  Lock l;
  String j = "{\"state\":" + String((int)state) + ",\"progress\":" + String((int)progress);
  j += ",\"latest\":" + jsonStr(latest);
  j += String(",\"checked\":") + (checked ? "true" : "false") + ",\"available\":" + (available ? "true" : "false");
  j += ",\"error\":" + jsonStr(errorText) + ",\"page\":" + jsonStr(pageUrl) + "}";
  return j;
}
