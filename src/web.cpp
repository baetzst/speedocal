// SPDX-License-Identifier: GPL-3.0-or-later
// Weboberflaeche mit Reitern: Status, Einstellungen, Firmware.
// Design wie bei logamatic-mqtt und SMA-yasdi-ESP (dort LGPL-2.1-or-later).
#include <Update.h>
#include <WebServer.h>
#include <WiFi.h>
#include "calib.h"
#include "config.h"
#include "net.h"
#include "tachosignal.h"
#include "ota.h"
#include "version.h"

static WebServer server(80);
static uint32_t restartAt = 0;
static bool updateAllowed = false;

static const char CSS[] PROGMEM =
  "body{background:#f8f9fa;color:#212529;font:16px/1.5 -apple-system,'Segoe UI',Roboto,Helvetica,Arial,sans-serif;margin:0}"
  ".wrap{max-width:600px;margin:0 auto;padding:0 12px 24px}.wrap.wide{max-width:1000px}"
  "nav{background:#007bff;border-radius:.25rem;margin:16px 0;padding:6px 12px;display:flex;flex-wrap:wrap;align-items:center}"
  "nav h1{color:#fff;font-size:1.25rem;font-weight:700;margin:0 14px 0 0}"
  "nav a{color:rgba(255,255,255,.7);text-decoration:none;padding:.5rem .6rem}"
  "nav a.on,nav a:hover{color:#fff}"
  ".card{background:#fff;border:1px solid rgba(0,0,0,.125);border-radius:.25rem;margin-bottom:16px}"
  ".card h6{margin:0;background:#6c757d;color:#fff;padding:.7rem 1.25rem;font-size:1rem;font-weight:500;border-radius:.2rem .2rem 0 0}"
  ".card .b{padding:1.25rem 1.25rem .25rem}"
  ".row{display:flex;flex-wrap:wrap;align-items:center;margin-bottom:1rem}"
  ".row>label{flex:0 0 33%;padding-right:12px;box-sizing:border-box}"
  ".row .v{flex:1 1 0;min-width:0}"
  "input,select{width:100%;box-sizing:border-box;height:calc(1.5em + .75rem + 2px);padding:.375rem .75rem;font:inherit;"
  "border:1px solid #ced4da;border-radius:.25rem;background:#fff}"
  "input:disabled{background:#e9ecef}input[type=checkbox],input[type=radio]{width:auto;height:auto;margin-right:.5rem}"
  ".btn{display:inline-block;padding:.375rem .75rem;font:inherit;color:#fff;background:#007bff;border:1px solid #007bff;"
  "border-radius:.25rem;cursor:pointer;margin:0 .5rem 1rem 0;text-decoration:none}"
  ".btn.g{background:#6c757d;border-color:#6c757d}.btn.x{background:#dc3545;border-color:#dc3545}"
  ".btn.w{display:block;width:100%;margin-right:0}.btn:disabled{opacity:.6}"
  ".alert{padding:.75rem 1.25rem;border-radius:.25rem;margin-bottom:1rem}"
  ".ok{background:#d4edda;color:#155724}.er{background:#f8d7da;color:#721c24}.wa{background:#fff3cd;color:#856404}"
  ".bar{position:relative;height:calc(1.5em + .75rem + 2px);background:#e9ecef;border:1px solid #ced4da;border-radius:.25rem;overflow:hidden}"
  ".bar i{display:block;height:100%;background:#007bff}"
  ".bar span{position:absolute;left:0;right:0;top:0;line-height:calc(1.5em + .75rem);text-align:center}"
  "pre{background:#111;color:#ddd;padding:.5rem;height:60vh;overflow:auto;font-size:.8rem;margin:0 0 1rem}"
  "small{color:#6c757d}"
  "@media(max-width:576px){.row>label{flex:0 0 100%;margin-bottom:.3rem}.row .v{flex:0 0 100%}}";

// ---------------------------------------------------------------- Bausteine
static String esc(const String &s) {
  String o;
  for (size_t i = 0; i < s.length(); i++) {
    char c = s[i];
    if (c == '&') o += "&amp;";
    else if (c == '<') o += "&lt;";
    else if (c == '>') o += "&gt;";
    else if (c == '"') o += "&quot;";
    else o += c;
  }
  return o;
}

static void navLink(String &p, const char *href, const char *text, const char *current) {
  p += String("<a href=\"") + href + "\"" + (strcmp(href, current) == 0 ? " class=\"on\"" : "") + ">" + text + "</a>";
}

static void head(String &p, const char *tab) {
  p += "<!DOCTYPE html><html lang=\"de\"><head><meta charset=\"utf-8\">"
       "<meta name=\"viewport\" content=\"width=device-width,initial-scale=1\">"
       "<title>SpeedoCal</title><link rel=\"stylesheet\" href=\"/s.css?v=" FW_VERSION "\"></head><body>"
       "<div class=\"wrap\"><nav><h1>SpeedoCal</h1>";
  navLink(p, "/", "Status", tab);
  navLink(p, "/settings", "Einstellungen", tab);
  navLink(p, "/firmware", updateAvailable() ? "Firmware \xE2\x97\x8F" : "Firmware", tab);
  p += "</nav>";
}

static void sendPage(String &p) {
  p += "</div></body></html>";
  server.sendHeader("Cache-Control", "no-store");
  server.send(200, "text/html; charset=utf-8", p);
}

static void cardOpen(String &p, const String &title) {
  p += "<div class=\"card\"><h6>" + title + "</h6><div class=\"b\">";
}
static void cardClose(String &p) { p += "</div></div>"; }
static void rowOpen(String &p, const char *label) {
  p += String("<div class=\"row\"><label>") + label + "</label><div class=\"v\">";
}
static void rowClose(String &p) { p += "</div></div>"; }

static void rowRO(String &p, const char *label, const String &value, const char *id = "") {
  rowOpen(p, label);
  p += String("<input disabled id=\"") + id + "\" value=\"" + esc(value) + "\">";
  rowClose(p);
}

static void rowInput(String &p, const char *label, const String &attributes) {
  rowOpen(p, label);
  p += "<input " + attributes + ">";
  rowClose(p);
}

// Nach einem Neustart warten, bis das Geraet wieder antwortet
static void messagePage(const char *tab, const char *kind, const char *text) {
  String p;
  head(p, tab);
  p += String("<div class=\"alert ") + kind + "\">" + text + "</div>";
  p += "<script>setTimeout(function w(){fetch('/',{cache:'no-store'}).then(function(){location.href='/'})"
       ".catch(function(){setTimeout(w,2000)})},6000)</script>";
  sendPage(p);
}

static void redirect(const char *to) {
  server.sendHeader("Location", to);
  server.send(303, "text/plain", "");
}

// ---------------------------------------------------------------- Zugriff
static bool authorized() {
  if (!config.webPass.length() || server.authenticate("admin", config.webPass.c_str())) return true;
  server.requestAuthentication();
  return false;
}

// Aendernde Anfragen nicht von fremden Webseiten annehmen
static bool sameOrigin() {
  String origin = server.header("Origin");
  return !origin.length() || origin == "http://" + server.hostHeader();
}

static bool allowPost() {
  if (!authorized()) return false;
  if (sameOrigin()) return true;
  server.send(403, "text/plain", "fremder Ursprung");
  return false;
}

// ---------------------------------------------------------------- Status
static String uptime() {
  uint32_t s = millis() / 1000;
  char b[32];
  snprintf(b, sizeof(b), "%lud %luh %lum %lus", (unsigned long)(s / 86400),
           (unsigned long)(s / 3600 % 24), (unsigned long)(s / 60 % 60), (unsigned long)(s % 60));
  return b;
}

static String jsonString(const String &in) {
  String out = "\"";
  for (size_t i = 0; i < in.length(); i++) {
    char c = in[i];
    if (c == '"' || c == '\\') out += '\\';
    if ((uint8_t)c >= 0x20) out += c;
  }
  return out + "\"";
}

static String de(float value, int digits) {
  String s(value, digits);
  s.replace('.', ',');
  return s;
}

static void handleStatusJson() {
  if (!authorized()) return;
  SignalStatus s = signalStatus();
  String pos = String(s.position + 1);
  if (config.name[s.position].length()) pos += " (" + config.name[s.position] + ")";
  String speed = config.wegzahl ? de(s.hzOut * 3600 / config.wegzahl, 0) + " km/h" : String("-");
  String json = "{\"pos\":" + jsonString(pos);
  json += ",\"fak\":" + jsonString(de(s.faktor / 1000.0f, 3));
  json += ",\"hzin\":" + jsonString(de(s.hzIn, 1) + " Hz");
  json += ",\"hzout\":" + jsonString(de(s.hzOutMess, 1) + " Hz (Soll " + de(s.hzOut, 1) + ")");
  json += ",\"speed\":" + jsonString(speed);
  json += ",\"pin\":" + jsonString(String(s.pulseIn));
  json += ",\"pout\":" + jsonString(String(s.pulseOut));
  json += ",\"cal\":" + jsonString(calibText());
  json += ",\"calrun\":" + String(calibRunning() ? "true" : "false");
  json += ",\"up\":" + jsonString(uptime());
  json += ",\"heap\":" + jsonString(String(ESP.getFreeHeap()) + " B");
  json += ",\"net\":" + jsonString(networkStatus()) + "}";
  server.sendHeader("Cache-Control", "no-store");
  server.send(200, "application/json", json);
}

static void handleStatusPage() {
  if (!authorized()) return;
  String p;
  head(p, "/");
  cardOpen(p, "Tachosignal");
  rowRO(p, "Schalterstellung", "", "pos");
  rowRO(p, "Faktor", "", "fak");
  rowRO(p, "Eingang", "", "hzin");
  rowRO(p, "Ausgang (gemessen)", "", "hzout");
  rowRO(p, "Angezeigtes Tempo (rechnerisch)", "", "speed");
  rowRO(p, "Pulse Eingang", "", "pin");
  rowRO(p, "Pulse Ausgang", "", "pout");
  cardClose(p);
  cardOpen(p, "Kalibrierfahrt");
  p += "<form method=\"post\" action=\"/calib\">";
  rowInput(p, "Strecke (m)", "id=\"calm\" name=\"strecke\" type=\"number\" min=\"" + String(STRECKE_MIN) + "\" max=\"" +
                                 String(STRECKE_MAX) + "\" required value=\"" + String(config.strecke) + "\"");
  rowOpen(p, "Stand");
  p += "<div id=\"cal\" style=\"margin-bottom:.5rem\">-</div>";
  rowClose(p);
  p += "<button class=\"btn g\" id=\"calsave\" name=\"do\" value=\"save\">Strecke speichern</button>"
       "<button class=\"btn\" id=\"calgo\" name=\"do\" value=\"start\">Start</button>"
       "<button class=\"btn\" id=\"calstop\" name=\"do\" value=\"stop\" formnovalidate style=\"display:none\">Ziel erreicht</button>"
       "<button class=\"btn x\" id=\"calcancel\" name=\"do\" value=\"cancel\" formnovalidate style=\"display:none\">Abbrechen</button>"
       "<p><small>Am Anfang der Strecke <b>Start</b>, am Ende <b>Ziel erreicht</b> (oder jeweils den Taster CALIBRATE "
       "kurz dr&uuml;cken, lang = Abbruch). Der neue Faktor wird f&uuml;r die beim Start aktive Schalterstellung "
       "gespeichert. Am besten aus dem Stand starten und im Stand beenden; nicht w&auml;hrend der Fahrt bedienen.</small></p>"
       "</form>";
  cardClose(p);
  cardOpen(p, "Ger&auml;t");
  rowRO(p, "Version", FW_VERSION);
  rowRO(p, "Uptime", "", "up");
  rowRO(p, "Freier Speicher", "", "heap");
  rowRO(p, "Netzwerk", "", "net");
  cardClose(p);
  p += "<script>function upd(){fetch('/status.json',{cache:'no-store'}).then(function(r){return r.json()})"
       ".then(function(d){for(var k in d){var e=document.getElementById(k);if(e){if(k=='cal')e.textContent=d[k];else e.value=d[k]}}"
       "var r=d.calrun;['calgo','calsave'].forEach(function(i){document.getElementById(i).style.display=r?'none':''});"
       "['calstop','calcancel'].forEach(function(i){document.getElementById(i).style.display=r?'':'none'});"
       "document.getElementById('calm').disabled=r})"
       ".catch(function(){}).then(function(){setTimeout(upd,1000)})}upd();</script>";
  sendPage(p);
}

// ---------------------------------------------------------------- Einstellungen
// Faktorrechner: rechnet beim Tippen mit, uebernommen wird nur auf Knopfdruck
static const char CALC_JS[] PROGMEM = R"JS(<script>
(function(){
  function el(n){return document.getElementsByName(n)[0]}
  function num(n){return parseFloat(el(n).value)}
  function calc(){
    for(var i=0;i<4;i++){
      var f=num('wegzahl')*num('u'+i)/(1000*num('achse')*num('impulse'));
      var out=document.getElementById('c'+i),ok=f>=0.1&&f<=20;
      out.textContent=isFinite(f)&&f>0?f.toFixed(3).replace('.',',')+(ok?'':' (außerhalb 0,1 bis 20)'):'-';
      out.setAttribute('data-v',ok?f.toFixed(3):'');
    }
  }
  document.addEventListener('input',calc);
  document.getElementById('apply').onclick=function(){
    var n=0;
    for(var i=0;i<4;i++){
      var v=document.getElementById('c'+i).getAttribute('data-v');
      if(v){el('f'+i).value=v;n++}
    }
    document.getElementById('hint').textContent=n+' von 4 übernommen, noch nicht gespeichert';
  };
  calc();
})();
</script>)JS";

static void handleSettings() {
  if (!authorized()) return;
  int active = signalStatus().position;
  String p;
  head(p, "/settings");
  if (server.hasArg("ok")) p += "<div class=\"alert ok\">Gespeichert.</div>";

  p += "<form method=\"post\" action=\"/factors\">";
  cardOpen(p, "Faktor berechnen");
  rowInput(p, "K-Zahl Tacho (Impulse/km)", "name=\"wegzahl\" type=\"number\" min=\"0\" max=\"100000\" value=\"" + String(config.wegzahl) + "\"");
  rowInput(p, "End&uuml;bersetzung", "name=\"achse\" type=\"number\" step=\"any\" min=\"0\" max=\"20\" value=\"" + String(config.achse, 3) + "\"");
  rowInput(p, "Impulse je Kardanwellen-Umdrehung", "name=\"impulse\" type=\"number\" step=\"any\" min=\"0\" max=\"100\" value=\"" + String(config.impulse, 3) + "\"");
  p += "<p><small>Der Abrollumfang wird je Stellung unten eingetragen. "
       "Faktor = K-Zahl &times; Abrollumfang / (1000 &times; End&uuml;bersetzung &times; Impulse). "
       "Die K-Zahl dient auch der km/h-Anzeige im Status.</small></p>"
       "<button type=\"button\" class=\"btn g\" id=\"apply\">Berechnete Faktoren &uuml;bernehmen</button> <small id=\"hint\"></small>";
  cardClose(p);

  cardOpen(p, "Faktoren je Schalterstellung");
  for (int i = 0; i < POSITIONS; i++) {
    p += String("<p><b>Stellung ") + (i + 1) + "</b> <small>GPIO6 " + ((i & 1) ? "zu" : "offen") + ", GPIO5 " +
         ((i & 2) ? "zu" : "offen") + (i == active ? " &ndash; <b>aktiv</b>" : "") + "</small></p>";
    rowInput(p, "Bezeichnung", String("name=\"n") + i + "\" maxlength=\"24\" value=\"" + esc(config.name[i]) + "\"");
    rowInput(p, "Abrollumfang (m)", String("name=\"u") + i + "\" type=\"number\" step=\"any\" min=\"0\" max=\"10\" value=\"" +
                                        String(config.umfang[i], 4) + "\"");
    rowOpen(p, "Faktor");
    p += String("<input name=\"f") + i + "\" type=\"number\" step=\"0.001\" min=\"0.1\" max=\"20\" required value=\"" +
         String(config.faktor[i] / 1000.0f, 3) + "\"><small>berechnet: <span id=\"c" + i + "\">-</span></small>";
    rowClose(p);
  }
  p += "<p><small>Ausgangsfrequenz = Eingangsfrequenz &times; Faktor. Feinabgleich nach GPS: "
       "neuer Faktor = alter Faktor &times; GPS-Tempo / Tachoanzeige. Gespeichert wird immer der Wert im Feld "
       "&bdquo;Faktor&ldquo;; &Auml;nderungen gelten sofort.</small></p>"
       "<button class=\"btn w\">Speichern</button>";
  cardClose(p);
  p += "</form>";
  p += FPSTR(CALC_JS);

  p += "<form method=\"post\" action=\"/network\">";
  cardOpen(p, "Netzwerk und Zugriff");
  rowInput(p, "Passwort Access Point", "name=\"appass\" type=\"password\" minlength=\"8\" maxlength=\"63\" autocomplete=\"new-password\" placeholder=\"(unver&auml;ndert)\"");
  rowInput(p, "WLAN (optional)", "name=\"ssid\" maxlength=\"32\" placeholder=\"leer = nur Access Point\" value=\"" + esc(config.ssid) + "\"");
  rowInput(p, "WLAN-Passwort", String("name=\"wifipass\" type=\"password\" maxlength=\"64\" autocomplete=\"new-password\" placeholder=\"") +
                                  (config.wifiPass.length() ? "(unver&auml;ndert)\"" : "\""));
  rowInput(p, "Web-Passwort", String("name=\"webpass\" type=\"password\" maxlength=\"64\" autocomplete=\"new-password\" placeholder=\"") +
                                  (config.webPass.length() ? "(unver&auml;ndert)\"" : "kein Login\""));
  rowOpen(p, "");
  p += "<label><input type=\"checkbox\" name=\"nowebpass\" value=\"1\">Web-Passwort entfernen</label>";
  rowClose(p);
  p += "<p><small>Benutzername f&uuml;r das Web-Passwort: <b>admin</b>.</small></p>"
       "<button class=\"btn w\">Speichern &amp; Neustart</button>";
  cardClose(p);
  p += "</form>";

  cardOpen(p, "Wartung");
  p += "<form method=\"post\" action=\"/reboot\" style=\"display:inline\"><button class=\"btn g\">Neu starten</button></form>"
       "<form method=\"post\" action=\"/reset\" style=\"display:inline\" onsubmit=\"return confirm('Alle Einstellungen zur&uuml;cksetzen?')\">"
       "<button class=\"btn x\">Werkseinstellungen</button></form>";
  cardClose(p);
  sendPage(p);
}

static void handleFactors() {
  if (!allowPost()) return;
  for (int i = 0; i < POSITIONS; i++) {
    String v = server.arg(String("f") + i);
    v.replace(',', '.');
    long f = lroundf(v.toFloat() * 1000);
    if (f >= FAKTOR_MIN && f <= FAKTOR_MAX) config.faktor[i] = f;
    if (server.hasArg(String("n") + i)) config.name[i] = server.arg(String("n") + i).substring(0, 24);
  }
  // Eingaben des Rechners; leere oder unsinnige Werte lassen den alten Wert stehen
  auto readFloat = [](const String &key, float &target, float max) {
    String v = server.arg(key);
    v.replace(',', '.');
    float x = v.toFloat();
    if (x > 0 && x <= max) target = x;
  };
  for (int i = 0; i < POSITIONS; i++) readFloat(String("u") + i, config.umfang[i], 10);
  readFloat("achse", config.achse, 20);
  readFloat("impulse", config.impulse, 100);
  long w = server.arg("wegzahl").toInt();
  if (w >= 0 && w <= 100000) config.wegzahl = w;
  saveConfig();
  signalApplyFactor();
  redirect("/settings?ok=1");
}

static void handleCalib() {
  if (!allowPost()) return;
  String action = server.arg("do");
  if (action == "stop") {
    calibStop();
  } else if (action == "cancel") {
    calibCancel();
  } else if (!calibRunning()) {
    long m = server.arg("strecke").toInt();
    if (m >= (long)STRECKE_MIN && m <= (long)STRECKE_MAX && (uint32_t)m != config.strecke) {
      config.strecke = m;
      saveConfig();
    }
    if (action == "start") calibStart();
  }
  redirect("/");
}

static void handleNetwork() {
  if (!allowPost()) return;
  String ssid = server.arg("ssid");
  // neues WLAN: altes Passwort nicht weiterverwenden
  if (server.arg("wifipass").length() || ssid != config.ssid) config.wifiPass = server.arg("wifipass");
  config.ssid = ssid;
  if (server.arg("appass").length() >= 8) config.apPass = server.arg("appass");
  if (server.arg("webpass").length()) config.webPass = server.arg("webpass");
  if (server.arg("nowebpass") == "1") config.webPass = "";
  saveConfig();
  messagePage("/settings", "ok", "Gespeichert. Neustart &hellip;");
  restartAt = millis() + 1000;
}

// ---------------------------------------------------------------- Firmware
static void handleFirmware() {
  if (!authorized()) return;
  String p;
  head(p, "/firmware");
  cardOpen(p, "Update von GitHub");
  rowRO(p, "Installierte Version", FW_VERSION);
  rowRO(p, "Neueste Version", "", "u_latest");
  rowOpen(p, "");
  p += String("<label><input type=\"checkbox\" id=\"u_beta\"") + (config.betaUpdates ? " checked" : "") + ">auch Testversionen (beta) anbieten</label>";
  rowClose(p);
  p += "<div id=\"u_msg\"></div>"
       "<div id=\"u_pb\" class=\"bar\" style=\"display:none;margin-bottom:1rem\"><i id=\"u_pi\" style=\"width:0\"></i><span id=\"u_pt\"></span></div>"
       "<button class=\"btn g\" id=\"u_check\">Jetzt pr&uuml;fen</button>"
       "<button class=\"btn\" id=\"u_go\" style=\"display:none\">Installieren</button>"
       "<p><small>Braucht ein WLAN mit Internet (z. B. zu Hause oder Handy-Hotspot). Nur im Stand installieren.</small></p>";
  cardClose(p);
  p += R"JS(<script>
var U=function(i){return document.getElementById(i)};
function umsg(k,t){U('u_msg').innerHTML='<div class="alert '+k+'">'+t+'</div>'}
function ustate(){
  fetch('/update.json',{cache:'no-store'}).then(function(r){return r.json()}).then(function(d){
    U('u_latest').value=d.latest||'-';
    U('u_go').style.display='none';U('u_check').disabled=d.state!=0;
    U('u_pb').style.display=d.state==2?'block':'none';
    if(d.state==1){umsg('wa','Pr\u00fcfe bei GitHub \u2026')}
    else if(d.state==2){U('u_pi').style.width=d.progress+'%';U('u_pt').textContent=d.progress+'%';umsg('wa','Lade und installiere die neue Firmware, bitte nicht ausschalten \u2026')}
    else if(d.error){umsg('er',d.error)}
    else if(d.checked&&d.available){umsg('wa','Neue Version '+d.latest+' verf\u00fcgbar.'+(d.page?' <a href="'+d.page+'" target="_blank" rel="noopener">Release-Seite</a>':''));U('u_go').style.display='inline-block'}
    else if(d.checked){umsg('ok','Die Firmware ist aktuell.')}
    else{umsg('wa','Noch keine Pr\u00fcfung.')}
    if(d.state!=0)setTimeout(ustate,1000);
  }).catch(function(){
    // beim Installieren startet der ESP neu
    umsg('wa','Neustart \u2026');
    setTimeout(function w(){fetch('/',{cache:'no-store'}).then(function(){location.href='/'}).catch(function(){setTimeout(w,2000)})},6000);
  });
}
function ucheck(){fetch('/update/check',{method:'POST'}).then(function(){setTimeout(ustate,300)})}
U('u_check').onclick=ucheck;
U('u_go').onclick=function(){if(confirm('Firmware jetzt installieren? Das Ger\u00e4t startet danach neu.'))fetch('/update/install',{method:'POST'}).then(function(){setTimeout(ustate,500)})};
U('u_beta').onchange=function(){fetch('/update/beta?on='+(U('u_beta').checked?1:0),{method:'POST'}).then(ucheck)};
ucheck();
</script>)JS";
  cardOpen(p, "Firmware-Datei hochladen");
  p += "<p><small>Datei <code>.pio/build/esp32c3/firmware.bin</code> hochladen. Nur im Stand aktualisieren.</small></p>"
       "<form method=\"post\" action=\"/update\" enctype=\"multipart/form-data\">"
       "<p><input type=\"file\" name=\"fw\" accept=\".bin\" required></p>"
       "<button class=\"btn w\">Hochladen und installieren</button></form>";
  cardClose(p);
  sendPage(p);
}

static void handleUpload() {
  HTTPUpload &up = server.upload();
  if (up.status == UPLOAD_FILE_START) {
    updateAllowed = (!config.webPass.length() || server.authenticate("admin", config.webPass.c_str())) && sameOrigin();
    if (updateAllowed) Update.begin(UPDATE_SIZE_UNKNOWN);
  } else if (!updateAllowed) {
    return;
  } else if (up.status == UPLOAD_FILE_WRITE) {
    Update.write(up.buf, up.currentSize);
  } else if (up.status == UPLOAD_FILE_END) {
    Update.end(true);
  } else if (up.status == UPLOAD_FILE_ABORTED) {
    Update.abort();
  }
}

static void handleUpdateDone() {
  if (!allowPost()) return;
  if (updateAllowed && Update.isFinished() && !Update.hasError()) {
    messagePage("/firmware", "ok", "Update installiert. Neustart &hellip;");
    restartAt = millis() + 1000;
  } else {
    messagePage("/firmware", "er", "Update fehlgeschlagen.");
  }
}

void webBegin() {
  static const char *headers[] = {"Origin"};
  server.collectHeaders(headers, 1);
  server.on("/", HTTP_GET, handleStatusPage);
  server.on("/status.json", HTTP_GET, handleStatusJson);
  server.on("/settings", HTTP_GET, handleSettings);
  server.on("/factors", HTTP_POST, handleFactors);
  server.on("/network", HTTP_POST, handleNetwork);
  server.on("/calib", HTTP_POST, handleCalib);
  server.on("/firmware", HTTP_GET, handleFirmware);
  server.on("/update", HTTP_POST, handleUpdateDone, handleUpload);
  server.on("/update.json", HTTP_GET, []() {
    if (!authorized()) return;
    server.sendHeader("Cache-Control", "no-store");
    server.send(200, "application/json", updateJson());
  });
  server.on("/update/check", HTTP_POST, []() {
    if (!allowPost()) return;
    updateCheckNow();
    server.send(204);
  });
  server.on("/update/install", HTTP_POST, []() {
    if (!allowPost()) return;
    updateInstall();
    server.send(204);
  });
  server.on("/update/beta", HTTP_POST, []() {
    if (!allowPost()) return;
    config.betaUpdates = server.arg("on") == "1";
    saveConfig();
    server.send(204);
  });
  server.on("/reboot", HTTP_POST, []() {
    if (!allowPost()) return;
    messagePage("/settings", "ok", "Neustart &hellip;");
    restartAt = millis() + 1000;
  });
  server.on("/reset", HTTP_POST, []() {
    if (!allowPost()) return;
    resetConfig();
    messagePage("/settings", "ok", "Werkseinstellungen geladen. Neustart &hellip;");
    restartAt = millis() + 1000;
  });
  server.on("/s.css", HTTP_GET, []() {
    server.sendHeader("Cache-Control", "max-age=86400");
    server.send_P(200, "text/css", CSS);
  });
  // Captive Portal: unbekannte Adressen auf die Startseite
  server.onNotFound([]() {
    server.sendHeader("Location", String("http://") + server.client().localIP().toString() + "/");
    server.send(302, "text/plain", "");
  });
  server.begin();
}

void webLoop() {
  server.handleClient();
  if (restartAt && (int32_t)(millis() - restartAt) >= 0) ESP.restart();
}
