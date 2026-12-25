// SPDX-License-Identifier: GPL-3.0-or-later
// Belegung der Platine "Frequenzwandler esp32" (ESP32-C3 SuperMini)
#pragma once

#define PIN_SIGNAL_IN  10  // Tachosignal vom Geber (R5/D4, nicht invertiert)
#define PIN_SIGNAL_OUT  3  // treibt T1 (R11), Ausgang invertiert
#define PIN_SWITCH_A    6  // Stufenschalter, Wertigkeit 1 (gegen GND)
#define PIN_SWITCH_B    5  // Stufenschalter, Wertigkeit 2 (gegen GND)
#define PIN_BUTTON      1  // Taster CALIBRATE (gegen GND)
#define PIN_LED         8  // LED auf dem SuperMini, low-aktiv
// nicht genutzt: OLED SDA GPIO20 / SCL GPIO21
