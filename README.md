# SpeedoCal

Tacho-Kalibrierer für PKW mit ESP32-C3. Die Schaltung sitzt in der Leitung zwischen Geber und
Kombiinstrument, liest das 12-V-Rechtecksignal und gibt es mit einem einstellbaren Faktor wieder
als 12-V-Rechteck aus, zum Beispiel nach einem Räder- oder Getriebewechsel.

**Stand:** Beta. Die Pulslogik ist auf dem PC getestet und die Firmware baut; auf Hardware und im
Fahrzeug ist sie noch nicht erprobt.

## Funktionen

- Faktor 0,1 bis 20, getrennt für 4 Schalterstellungen, im Webinterface einstellbar
- Umschalten auch während der Fahrt
- Kalibrierfahrt: Faktor durch Abfahren einer bekannten Strecke, per Taster oder Webinterface
- Kein Festhalten eines alten Tempos beim Anhalten, keine Altlasten beim Anfahren
- Webinterface mit Status, Einstellungen und Firmware-Update (von GitHub oder per Datei)
- Eigener Access Point, optional zusätzlich Anmeldung am WLAN

## Schaltplan

![Schaltplan](docs/schaltplan.png)

[Als PDF](docs/schaltplan.pdf), Platine "Frequenzwandler esp32" mit ESP32-C3 SuperMini.

| GPIO | Funktion |
|---|---|
| 10 | Signaleingang |
| 3 | Signalausgang (treibt T1) |
| 6 | Stufenschalter, Wertigkeit 1 |
| 5 | Stufenschalter, Wertigkeit 2 |
| 1 | Taster CALIBRATE |
| 8 | LED auf dem SuperMini |

| Stellung | GPIO6 | GPIO5 | Voreinstellung |
|---|---|---|---|
| 1 | offen | offen | 2,408 (510 mm) |
| 2 | GND | offen | 2,597 (550 mm) |
| 3 | offen | GND | 2,730 (578 mm) |
| 4 | GND | GND | 2,796 (592 mm) |

Beim Umstecken von einem vorhandenen Schalter: TachoSTG V1.2 (STM32) S2 an GPIO6 und S1 an GPIO5,
Frequenzwandler V2.1 (Nano) D8 an GPIO6 und D9 an GPIO5.

Die Voreinstellungen gelten für einen Tacho mit 16676 Impulsen/km und ein bestimmtes Fahrzeug.
Für andere Fahrzeuge im Webinterface anpassen.

- **Versorgung** an VIN (12 V Bordnetz und Masse), Verpolschutz D1, Überspannungsschutz D2, 5 V aus LM2940.
- **Geber** dreiadrig an SENSOR (12 V, Signal, GND), Versorgung über PTC F1, Pull-up R3 auf der Platine.
- **Tacho** an TACHO (12 V über PTC F2, GND, Signal).
- **Ausgang:** Open Collector mit ca. 14 mA Strombegrenzung und TVS D6. Die Platine hat keinen
  Pull-up am Ausgang, ihn muss der Tachoeingang mitbringen.
- Der OLED-Anschluss ist vorgesehen, die Firmware nutzt ihn noch nicht.
- Nur die Leitung zum Tacho auftrennen. Steuergeräte sollen weiter das Originalsignal bekommen.

## Bauen und Flashen

In VS Code mit der Erweiterung **PlatformIO** (oder **pioarduino**) den Ordner öffnen, oder:

```
pio run -t upload      # erstes Mal per USB
pio device monitor
```

Verwendet wird der Arduino-ESP32-Core 3.x aus
[pioarduino](https://github.com/pioarduino/platform-espressif32). Voreingestellt ist
`esp32-c3-devkitm-1` mit USB-CDC (passt auch zum ESP32-C3 SuperMini).

### Updates

Im Webinterface unter **Firmware**, nur im Stand:

- **Von GitHub:** Ist der ESP in einem WLAN mit Internet, prüft er eine Minute nach dem Verbinden
  und danach täglich auf neue Releases ("Jetzt prüfen" sofort). **Installieren** lädt die Datei
  und startet neu; solange ein Tachosignal ankommt, wird nicht installiert. Testversionen (beta)
  sind abwählbar. Die Verbindung ist verschlüsselt, das Zertifikat wird geprüft.
- **Per Datei:** `.pio/build/esp32c3/firmware.bin` hochladen, geht auch ohne Internet.

Releases entstehen, wenn ein Tag gepusht wird, der zu `FW_VERSION` in `include/version.h` passt
(mit `v` davor, z. B. `v0.1.1-beta`). Gezählt wird immer die letzte Stelle um 1 hoch; Testversionen
bekommen zusätzlich `-beta` (z. B. `0.1.1-beta`, `0.1.2`, `0.1.3-beta`). Die Beschreibung kommt
aus `release-notes/v<Version>.md`, sonst aus den Commits. Die Versionsdatei `latest.json` liegt im Branch `updates`.

## Bedienung

1. Mit dem WLAN `SpeedoCal-XXXX` verbinden, Passwort `speedocal`.
2. `http://192.168.4.1` oder `http://speedocal.local` öffnen.
3. Unter **Einstellungen** die vier Faktoren eintragen und das Access-Point-Passwort ändern.

Ist ein WLAN eingetragen und erreichbar, verbindet sich der ESP dorthin. Sonst öffnet er nach
15 s wieder den Access Point.

### Faktor berechnen

Unter **Einstellungen** K-Zahl des Tachos (Impulse/km), Endübersetzung, Impulse je
Kardanwellen-Umdrehung und je Stellung den Abrollumfang eintragen. Der berechnete Faktor wird
sofort angezeigt und mit **Berechnete Faktoren übernehmen** in die Felder kopiert, danach
**Speichern**.

Faktor = K-Zahl × Abrollumfang [m] / (1000 × Endübersetzung × Impulse)

Beispiel: 16676 × 1,6014 / (1000 × 5,28 × 2,1) = 2,408

### Kalibrierfahrt

Eine genau bekannte Strecke abfahren (z. B. zwischen Kilometerschildern), je länger, desto genauer.
Voraussetzung ist die K-Zahl des Tachos unter **Einstellungen**.

1. Gewünschte Schalterstellung wählen.
2. Unter **Status → Kalibrierfahrt** die Strecke in Metern eintragen (Voreinstellung 500) und
   **Strecke speichern**, falls nur mit dem Taster gearbeitet wird.
3. Am Anfang der Strecke den Taster CALIBRATE kurz drücken oder **Start**.
4. Am Ende erneut kurz drücken oder **Ziel erreicht**.

Faktor = K-Zahl × Strecke [m] / (1000 × gezählte Pulse). Er wird sofort für die beim Start aktive
Stellung gespeichert. Taster 2 s halten bricht ab. Läufe mit weniger als 100 Pulsen oder einem
Faktor außerhalb 0,1 bis 20 werden verworfen. Die LED blinkt während der Fahrt langsam, leuchtet
nach Erfolg 2 s und flackert bei Abbruch oder Fehler.

Nicht während der Fahrt am Webinterface bedienen; das ist Sache des Beifahrers.

**Abgleich per GPS:** neuer Faktor = alter Faktor × GPS-Tempo / Tachoanzeige.

## Arbeitsweise

Jeder Eingangspuls bringt Guthaben in Höhe des Faktors, jeder Ausgangspuls verbraucht es. Die
Ausgabefrequenz folgt der gemessenen Periode und wird gleitend langsamer, wenn der nächste Puls
ausbleibt. Nach 2 s ohne Puls gilt das Fahrzeug als stehend. Pulse mit weniger als 0,2 ms Abstand
(über 5 kHz) werden als Störung verworfen. Der Kern steht in `include/pulskonto.h`.

```
g++ -Wall -Wextra -Iinclude test/test_pulskonto.cpp -o /tmp/t && /tmp/t
```

Während Einstellungen gespeichert werden oder ein Update läuft, kann der Ausgang kurz stocken.

## Rechtliches

Meist zählt auch der Kilometerzähler mit diesem Signal. Die Schaltung dient dazu, eine Abweichung
zu **korrigieren**. Das Verfälschen des Kilometerstands ist in Deutschland strafbar (§ 22b StVG),
und der Tacho darf nicht weniger als die tatsächliche Geschwindigkeit anzeigen. Ob der Umbau im
Straßenverkehr eine Abnahme braucht, mit einer Prüfstelle klären. Nutzung auf eigene
Verantwortung, ohne jede Gewährleistung.

## Lizenz

GPL 3.0 oder neuer, siehe [LICENSE](LICENSE).
