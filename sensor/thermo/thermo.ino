#include "ArduinoGraphics.h"
#include "Arduino_LED_Matrix.h"

ArduinoLEDMatrix matrix;

const int thermo = A0;
const int SIZE = 3;
int buffer[SIZE];
int writeIndex = 0;
int dataCount = 0;
float thermoAverage = 0.0;
int tableTemp = 0;  // 0: COOL, 1: HOT
int displayedTemp = -1;
int rawValue = 0;

unsigned long lastThermoAt = 0;
unsigned long lastPrintAt = 0;
const unsigned long THERMO_INTERVAL = 20;
const unsigned long PRINT_INTERVAL = 100;

void setup() {
  Serial.begin(115200);
  matrix.begin();
  pinMode(thermo, INPUT);
  lastThermoAt = millis() - THERMO_INTERVAL;
}

void loop() {
  unsigned long now = millis();
  if (now - lastThermoAt >= THERMO_INTERVAL) {
    lastThermoAt = now;
    thermoCheck();
  }

  if (dataCount > 0 && now - lastPrintAt >= PRINT_INTERVAL) {
    lastPrintAt = now;
    Serial.print("A0: ");
    Serial.print(rawValue);
    Serial.print("  average: ");
    Serial.print(thermoAverage);
    Serial.print("  result: ");
    Serial.println(tableTemp ? "HOT" : "COOL");
  }
}

void addValue(int newValue) {
  buffer[writeIndex] = newValue;
  writeIndex = (writeIndex + 1) % SIZE;
  if (dataCount < SIZE) {
    dataCount++;
  }
}

float getAverage() {
  if (dataCount == 0) return 0.0;
  long sum = 0;
  for (int i = 0; i < dataCount; i++) {
    sum += buffer[i];
  }
  return (float)sum / dataCount;
}

void LED_print(int x, int y, const char text[], int scroll) {
  matrix.beginDraw();
  matrix.textScrollSpeed(80);
  matrix.stroke(0xFFFFFFFF);
  matrix.textFont(Font_4x6);
  matrix.beginText(x, y, 0xFFFFFF);
  matrix.println(text);
  matrix.endText(scroll);
  matrix.endDraw();
}

void thermoCheck() {
  rawValue = analogRead(thermo);
  addValue(rawValue);
  thermoAverage = getAverage();
  tableTemp = (thermoAverage <= 850) ? 1 : 0;
  if (tableTemp != displayedTemp) {
    LED_print(0, 1, tableTemp ? "HOT" : " 0 ", NO_SCROLL);
    displayedTemp = tableTemp;
  }
}
