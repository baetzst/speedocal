// SPDX-License-Identifier: GPL-3.0-or-later
// Kalibrierfahrt ueber Taster (GPIO1) oder Webinterface, Rueckmeldung ueber die LED.
#include "calib.h"
#include "config.h"
#include "kalibrierung.h"
#include "pins.h"
#include "tachosignal.h"

static bool running = false;
static int position = 0;       // Schalterstellung beim Start: dorthin wird gespeichert
static uint32_t startPulse = 0;
static String result = "bereit";
static Kalibriertaster button;

// LED-Anzeige: waehrend der Fahrt blinkt sie, danach 2 s an (Erfolg) oder schnell (Fehler)
static uint32_t ledUntil = 0;
static bool ledError = false;

static void showResult(bool error) {
  ledError = error;
  ledUntil = millis() + 2000;
}

static void start(uint32_t pulses) {
  if (running) return;
  if (!config.wegzahl) {
    result = "nicht gestartet: K-Zahl des Tachos fehlt (Einstellungen)";
    showResult(true);
    return;
  }
  position = signalStatus().position;
  startPulse = pulses;
  running = true;
  ledUntil = 0;
  Serial.printf("Kalibrierfahrt gestartet, %u m\n", (unsigned)config.strecke);
}

static void stop(uint32_t pulses) {
  if (!running) return;
  running = false;
  uint32_t n = pulses - startPulse;
  int32_t faktor = 0;
  KalibErgebnis e = kalibFaktor(n, config.wegzahl, config.strecke, FAKTOR_MIN, FAKTOR_MAX, faktor);
  String where = "Stellung " + String(position + 1);
  if (e == KalibErgebnis::OK) {
    String old = String(config.faktor[position] / 1000.0f, 3);
    config.faktor[position] = faktor;
    saveConfig();
    signalApplyFactor();
    result = where + " gespeichert: Faktor " + String(faktor / 1000.0f, 3) + " (vorher " + old + "), " +
             String(n) + " Pulse auf " + String(config.strecke) + " m";
  } else if (e == KalibErgebnis::ZU_WENIG_PULSE) {
    result = "verworfen: nur " + String(n) + " Pulse, " + where + " unveraendert";
  } else if (e == KalibErgebnis::KEINE_KZAHL) {
    result = "verworfen: K-Zahl des Tachos fehlt";
  } else {
    result = "verworfen: Faktor ausserhalb 0,1 bis 20 (" + String(n) + " Pulse), " + where + " unveraendert";
  }
  result.replace('.', ',');
  showResult(e != KalibErgebnis::OK);
  Serial.println("Kalibrierfahrt " + result);
}

void calibStart() { start(signalStatus().pulseIn); }
void calibStop() { stop(signalStatus().pulseIn); }

void calibCancel() {
  if (!running) return;
  running = false;
  result = "abgebrochen, nichts geaendert";
  showResult(true);
}

bool calibRunning() { return running; }

String calibText() {
  if (!running) return result;
  uint32_t n = signalStatus().pulseIn - startPulse;
  String s = "l\xC3\xA4uft (Stellung " + String(position + 1) + "): " + String(n) + " Pulse";
  if (config.wegzahl) {
    uint32_t m = (uint64_t)n * config.faktor[position] / config.wegzahl;
    s += ", ca. " + String(m) + " m nach bisherigem Faktor";
  }
  return s;
}

void calibBegin() {
  pinMode(PIN_BUTTON, INPUT_PULLUP);  // Pull-up und Kondensator sind auch auf der Platine
  pinMode(PIN_LED, OUTPUT);
  digitalWrite(PIN_LED, HIGH);        // LED aus (low-aktiv)
}

void calibLoop() {
  SignalStatus s = signalStatus();
  uint32_t ms = millis();
  switch (button.lesen(digitalRead(PIN_BUTTON) == LOW, ms, s.pulseIn)) {
    case Kalibriertaster::KURZ:
      if (running) stop(button.pulse);
      else start(button.pulse);
      break;
    case Kalibriertaster::LANG:
      calibCancel();
      break;
    default:
      break;
  }

  bool led = false;
  if (running) led = (ms / 500) & 1;
  else if (ledUntil && (int32_t)(ledUntil - ms) > 0) led = !ledError || ((ms / 100) & 1);
  else ledUntil = 0;
  digitalWrite(PIN_LED, led ? LOW : HIGH);
}
