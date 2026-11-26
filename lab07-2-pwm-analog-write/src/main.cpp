#include <Arduino.h>
#include <Wire.h>

// Analog Write
const int ledPin = 26;

void setup() {
  pinMode(ledPin, OUTPUT);

}

void loop() {

  analogWrite(ledPin, 200);
  delay(50);
}