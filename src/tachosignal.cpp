// SPDX-License-Identifier: GPL-3.0-or-later
// Anbindung der Kernlogik an Interrupt, Hardware-Timer, Ausgang und Stufenschalter.
#include <Arduino.h>
#include <esp_timer.h>
#include "config.h"
#include "pins.h"
#include "pulskonto.h"
#include "tachosignal.h"

static const uint32_t TICK_US = 50;
static const uint32_t DEBOUNCE_MS = 200;  // Zwischenstellungen beim Drehen ausblenden

static portMUX_TYPE mux = portMUX_INITIALIZER_UNLOCKED;
static Pulskonto konto;
static int position = 0;
static Ausgangsmesser messer;

static void IRAM_ATTR onPulse() {
  portENTER_CRITICAL_ISR(&mux);
  konto.puls(esp_timer_get_time());
  portEXIT_CRITICAL_ISR(&mux);
}

static void IRAM_ATTR onTick() {
  portENTER_CRITICAL_ISR(&mux);
  bool level = konto.tick(esp_timer_get_time(), TICK_US);
  portEXIT_CRITICAL_ISR(&mux);
  digitalWrite(PIN_SIGNAL_OUT, level);
}

// Schalter schliesst gegen GND: geschlossen = 1
static int readSwitch() {
  return (digitalRead(PIN_SWITCH_A) == LOW ? 1 : 0) | (digitalRead(PIN_SWITCH_B) == LOW ? 2 : 0);
}

void signalApplyFactor() {
  portENTER_CRITICAL(&mux);
  konto.faktor = config.faktor[position];
  portEXIT_CRITICAL(&mux);
}

void signalBegin() {
  pinMode(PIN_SIGNAL_OUT, OUTPUT);
  digitalWrite(PIN_SIGNAL_OUT, LOW);
  pinMode(PIN_SIGNAL_IN, INPUT);  // Pull-up und Zenerdiode sind auf der Platine
  pinMode(PIN_SWITCH_A, INPUT_PULLUP);
  pinMode(PIN_SWITCH_B, INPUT_PULLUP);
  delay(5);
  position = readSwitch();
  signalApplyFactor();

  attachInterrupt(digitalPinToInterrupt(PIN_SIGNAL_IN), onPulse, FALLING);
  hw_timer_t *timer = timerBegin(1000000);  // 1 MHz
  timerAttachInterrupt(timer, &onTick);
  timerAlarm(timer, TICK_US, true, 0);
}

void signalLoop() {
  static uint32_t gemessen = 0;
  if (millis() - gemessen >= 1000) {
    gemessen = millis();
    portENTER_CRITICAL(&mux);
    uint32_t flanken = konto.flankenAus;
    int64_t letzte = konto.letzteFlanke;
    int64_t jetzt = esp_timer_get_time();
    portEXIT_CRITICAL(&mux);
    messer.messen(flanken, letzte, jetzt);
  }

  static int candidate = -1;
  static uint32_t since = 0;
  int now = readSwitch();
  if (now != candidate) {
    candidate = now;
    since = millis();
  } else if (now != position && millis() - since >= DEBOUNCE_MS) {
    position = now;
    signalApplyFactor();
    Serial.printf("Schalterstellung %d, Faktor %.3f\n", position + 1, config.faktor[position] / 1000.0f);
  }
}

SignalStatus signalStatus() {
  portENTER_CRITICAL(&mux);
  Pulskonto k = konto;
  portEXIT_CRITICAL(&mux);
  SignalStatus s;
  s.position = position;
  s.faktor = k.faktor;
  int64_t age = esp_timer_get_time() - k.lastEdge;
  int64_t period = age > k.periode ? age : k.periode;
  s.hzIn = (k.aktiv && k.periode > 0) ? 1e6f / period : 0;
  s.hzOut = s.hzIn * k.faktor / 1000.0f;
  s.hzOutMess = messer.hz;
  s.pulseIn = k.pulseEin;
  s.pulseOut = k.flankenAus / 2;
  return s;
}
