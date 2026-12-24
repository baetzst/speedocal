// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include <Arduino.h>

void updateBegin();
void updateLoop();
void updateCheckNow();
void updateInstall();      // nur im Stand
bool updateAvailable();
String updateJson();       // Zustand fuer das Webinterface
