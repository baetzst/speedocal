// Speedometer             7  PD7
// LED                    13  PB5
// Sensor                  3  PD3
// Calibration button      2  PD2
// Dip                   8&9  PB0 PB1
// SoftReset              10  PB2
// Potentiometer          A0  PC0

#include <EEPROM.h>
#define EESIZE 1024
#define toggle_led PINB = 1 << 5
#define toggle_output PIND = 1 << 7

const unsigned int debounce = 500;
const unsigned int kFactor = 17251;
const unsigned int calDistance = 500;
unsigned int dipSwitch;
bool softReset;
volatile bool calPinState;
volatile bool calState = false;
volatile unsigned long calCounter = 0;
volatile unsigned long currentMicros = 0;
volatile unsigned long previousMicros = 0;
volatile unsigned long currentSpeed = 0;
volatile unsigned long previousSpeed = 0;
volatile unsigned long interval = 0;
unsigned long modInterval = 0;
float calFactor;

void setup() {
  Serial.begin(115200);
  DDRB &= ~(1 << 0 | 1 << 1 | 1 << 2);            // inputs PB0, PB1, PB2
  DDRD &= ~(1 << 2 | 1 << 3);                     // inputs PD2, PD3
  DDRD |= 1 << 7;                                 // output PD7
  DDRB |= 1 << 5;                                 // output PB5
  PORTB |= 1 << 0 | 1 << 1 | 1 << 2;              // pullups PB0, PB1, PB2
  PORTD |= 1 << 2 | 1 << 3;                       // pullups PD2, PD3

  dipSwitch = ~PINB & (1 << 0 | 1 << 1);          // read PORTB bits 0 & 1
  softReset = !(PINB & 1 << 2);                   // read PORTB bit 2

  if (softReset) {
    float newVal = 0.5;
    for (int i = 0; i <= 3; i++) {
      EEPROM.update(sizeof(float) * i, newVal);
      newVal += 0.5;
    }
    Serial.println("EEPROM Reset done, remove jumper and restart");
    while (1);
  }

  EEPROM.get(sizeof(float) * dipSwitch, calFactor);

  attachInterrupt(digitalPinToInterrupt(3), iSr, FALLING);
  attachInterrupt(digitalPinToInterrupt(2), calibrate, CHANGE);
  Serial.print("Slot: ");
  Serial.print(dipSwitch);
  Serial.print("\tcalFactor: ");
  Serial.println(calFactor);
}

void loop() {
  noInterrupts();
  modInterval = interval;
  interrupts();

  currentMicros = micros();
  if (currentMicros - previousSpeed < 100000) {
    if (currentMicros - previousMicros >= ((modInterval / 2) / calFactor)) {
      previousMicros = currentMicros;
      toggle_output;
      toggle_led;
    }
  }
}

void iSr() {
  currentSpeed = micros();
  if ((currentSpeed - previousSpeed) >= debounce) {
    interval = currentSpeed - previousSpeed;
    previousSpeed = currentSpeed;
  }
  calCounter++;
}

void calibrate() {
  calPinState = !(PIND & 1 << 2);
  if (calPinState) {
    calCounter = 0;
    calState = true;
    Serial.println("Calibration started, drive 500m and release button");
  } else if (!calPinState && calState) {
    noInterrupts();
    calFactor = kFactor / (calCounter * (1000.0 / calDistance));
	interrupts();
    EEPROM.update(sizeof(float) * dipSwitch, calFactor);
    calState = false;
    Serial.print("Calibration done, new calFactor: ");
    Serial.println(calFactor);
  }
}
