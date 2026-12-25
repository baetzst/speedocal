// Tachometer with Calibration for Arduino Nano (ATmega328P)
// Measures Speed via Hall Sensor and Controls LED/Output

#include <EEPROM.h>
#define toggle_led PORTB ^= bit(PORTB5)
#define toggle_output PORTD ^= bit(PORTD7)

//        SPEEDOMETER_PIN  7    // PD7
//        LED_PIN         13    // PB5
//        DIP_PIN1         8    // PB0
//        DIP_PIN2         9    // PB1
//        SOFT_RESET_PIN  10    // PB2
//        POT_PIN         A0    // PC0
const int SENSOR_PIN =     3;   // PD3
const int CAL_BUTTON_PIN = 2;   // PD2

const int debounce = 500;                         // Debounce time in microseconds
unsigned int kFactor;
unsigned int calDistance;
unsigned int Timeout;
unsigned int dipSwitch;
volatile bool softReset;
volatile bool calPinState;
volatile bool calState = false;
volatile unsigned long calCounter = 0;
volatile unsigned long tempCalCounter = 0;
volatile unsigned long currentMicros = 0;
volatile unsigned long previousMicros = 0;
volatile unsigned long currentSpeed = 0;
volatile unsigned long previousSpeed = 0;
volatile unsigned long interval = 0;
unsigned long modInterval = 0;
float calFactor;

void setup() {
  Serial.begin(115200);
  
  // Set pin modes
  DDRB &= ~(1 << 0 | 1 << 1 | 1 << 2);            // Inputs PB0, PB1, PB2
  //DDRC &= ~(1 << 0);                            // Inputs PC0
  DDRD &= ~(1 << 2 | 1 << 3);                     // Inputs PD2, PD3
  DDRD |= 1 << 7;                                 // Output PD7
  DDRB |= 1 << 5;                                 // Output PB5
  
  // Enable pull-up resistors
  PORTB |= 1 << 0 | 1 << 1 | 1 << 2;              // Pull-ups PB0, PB1, PB2
  PORTD |= 1 << 2 | 1 << 3;                       // Pull-ups PD2, PD3
  
  // Read dip switch and soft reset states
  // Dip-Switch: ON = 1 (LOW), OFF = 0 (HIGH) due to pull-ups
  dipSwitch = ~PINB & (1 << 0 | 1 << 1);          // Read PORTB bits 0 & 1
  softReset = !(PINB & 1 << 2);                   // Read PORTB bit 2
  
  // Handle soft reset
  if (softReset) {
    float newVal = 0.5;
    for (int i = 0; i <= 3; i++) {
      EEPROM.put(sizeof(float) * i, newVal);
      newVal += 0.5;
    }
    kFactor = 17251;                              // Required impulses per km of the speedometer
    calDistance = 500;                            // Calibration distance
    Timeout = 250;
    EEPROM.put(sizeof(float) * 4, kFactor);
    EEPROM.put(sizeof(float) * 5, calDistance);
    EEPROM.put(sizeof(float) * 6, Timeout);
    
    Serial.println("EEPROM Reset done, remove jumper and restart");
    while (1); // Halt execution
  }

  // Retrieve values from EEPROM
  EEPROM.get(sizeof(float) * dipSwitch, calFactor);
  EEPROM.get(sizeof(float) * 4, kFactor);
  EEPROM.get(sizeof(float) * 5, calDistance);
  EEPROM.get(sizeof(float) * 6, Timeout);
  
  // Attach interrupts
  attachInterrupt(digitalPinToInterrupt(SENSOR_PIN), speedSensorISR, FALLING);
  attachInterrupt(digitalPinToInterrupt(CAL_BUTTON_PIN), calButtonISR, CHANGE);

  // Print initial values
  Serial.print("Slot: ");
  Serial.println(dipSwitch);
  Serial.print("calFactor: ");
  Serial.println(calFactor);
  Serial.print("Initial kFactor: ");
  Serial.println(kFactor);
  Serial.print("Initial calDistance: ");
  Serial.println(calDistance);
  Serial.print("Initial Timeout: ");
  Serial.println(Timeout);
}

void loop() {
  // Handle serial input
  if (Serial.available() > 0) {
    String input = Serial.readStringUntil('\n');
    if (input.startsWith("get")) {
      handleGetCommand();
    } else if (input.startsWith("set")) {
      handleSetCommand(input);
    } else if (input.startsWith("help")) {
      printHelp();
    }
  }

  // Update interval
  noInterrupts();
  modInterval = interval;
  interrupts();

  currentMicros = micros();
  if (currentMicros - previousSpeed < Timeout * 1000UL) {
    if (currentMicros - previousMicros >= ((modInterval / 2) / calFactor)) {
      previousMicros = currentMicros;
      toggle_output;
      toggle_led;
    }
  }
}

void speedSensorISR() {
  // Interrupt Service Routine for speed sensor
  currentSpeed = micros();
  if ((currentSpeed - previousSpeed) >= debounce) {
    interval = currentSpeed - previousSpeed;
    previousSpeed = currentSpeed;
  }
  calCounter++;
}

void calButtonISR() {
  // Interrupt Service Routine for calibration button
  calPinState = !(PIND & 1 << 2);
  if (calPinState) {
    noInterrupts();
    calCounter = 0;
    interrupts();
    calState = true;
    Serial.print("Calibration started, drive ");
    Serial.print(calDistance);
    Serial.println(" meters and release button");
  } else if (!calPinState && calState) {
    noInterrupts();
    tempCalCounter = calCounter;
    interrupts();
    calFactor = kFactor / (tempCalCounter * (1000.0 / calDistance));
    EEPROM.put(sizeof(float) * dipSwitch, calFactor);
    calState = false;
    Serial.print("Calibration done, new calFactor: ");
    Serial.println(calFactor);
  }
}

void handleGetCommand() {
  Serial.println("EEPROM Values:");
  for (int i = 0; i <= 3; i++) {
    float value;
    EEPROM.get(sizeof(float) * i, value);
    Serial.print("Slot ");
    Serial.print(i);
    Serial.print(": ");
    Serial.println(value);
  }
  Serial.print("kFactor: ");
  Serial.println(kFactor);
  Serial.print("calDistance: ");
  Serial.println(calDistance);
  Serial.print("Timeout: ");
  Serial.println(Timeout);
  // Calculate and print minimum speed
  float minSpeed = (3600.0 / kFactor) * (1000.0 / Timeout);
  Serial.print("Minimum detectable speed: ");
  Serial.print(minSpeed);
  Serial.println("km/h");
}

void handleSetCommand(String input) {
  int slot = input.substring(4, 5).toInt();
  String valueStr = input.substring(6);
  float newValue = valueStr.toFloat();
  if (newValue == 0 && valueStr != "0") {
    Serial.println("Invalid value");
    return;
  }
  if (slot >= 0 && slot <= 3) {
    EEPROM.put(sizeof(float) * slot, newValue);
    Serial.print("Slot ");
    Serial.print(slot);
    Serial.print(" updated to: ");
    Serial.println(newValue);
  } else if (slot == 4) {
    kFactor = newValue;
    EEPROM.put(sizeof(float) * 4, kFactor);
    Serial.print("kFactor updated to: ");
    Serial.println(kFactor);
  } else if (slot == 5) {
    calDistance = newValue;
    EEPROM.put(sizeof(float) * 5, calDistance);
    Serial.print("calDistance updated to: ");
    Serial.print(calDistance);
    Serial.println(" meters");
  } else if (slot == 6) {
    Timeout = newValue;
    EEPROM.put(sizeof(float) * 6, Timeout);
    Serial.print("Timeout updated to: ");
    Serial.print(Timeout);
    Serial.println("ms");
  } else {
    Serial.println("Invalid slot number. Use 0-3 for calFactor, 4 for kFactor, 5 for calDistance and 6 for Timeout.");
  }
}

void printHelp() {
  Serial.println("Available commands:");
  Serial.println("get - Retrieves the stored values from EEPROM");
  Serial.println("set <slot> <value> - Sets the value in the specified slot (0-3 for calFactor, 4 for kFactor, 5 for calDistance, 6 for Timeout)");
  Serial.println("help - Displays this help message");
}